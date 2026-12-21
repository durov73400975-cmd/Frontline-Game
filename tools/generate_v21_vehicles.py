#!/usr/bin/env python3
"""Generate 8 distinct v21 ground vehicle GLB models (material-merged, minY=0.0)."""
from pathlib import Path
import math
import struct
import json
import sys

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
OUT_DIR = ROOT / "assets" / "models" / "world" / "vehicles"
OUT_DIR.mkdir(parents=True, exist_ok=True)


class MergedGlbBuilder:
    def __init__(self, name: str):
        self.name = name
        self.materials = []
        self.buckets = {}  # mat_idx -> [pos, nrm, uvs, idx]

    def add_material(self, name: str, base_color, metallic=0.0, roughness=0.75, emissive=None) -> int:
        mat = {
            "name": name,
            "pbrMetallicRoughness": {
                "baseColorFactor": [float(c) for c in base_color],
                "metallicFactor": float(metallic),
                "roughnessFactor": float(roughness),
            },
        }
        if emissive is not None:
            mat["emissiveFactor"] = [float(c) for c in emissive]
        idx = len(self.materials)
        self.materials.append(mat)
        self.buckets[idx] = [[], [], [], []]
        return idx

    def _push(self, mat_idx, pos, nrm, uvs, idx):
        bp, bn, bu, bi = self.buckets[mat_idx]
        off = len(bp)
        bp.extend(pos)
        bn.extend(nrm)
        bu.extend(uvs)
        bi.extend(i + off for i in idx)

    def add_box(self, cx, cy, cz, sx, sy, sz, mat_idx: int):
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
        faces = [
            ((0, 0, 1),  [(-hx,-hy,hz), (hx,-hy,hz), (hx,hy,hz), (-hx,hy,hz)]),
            ((0, 0, -1), [(hx,-hy,-hz), (-hx,-hy,-hz), (-hx,hy,-hz), (hx,hy,-hz)]),
            ((1, 0, 0),  [(hx,-hy,hz), (hx,-hy,-hz), (hx,hy,-hz), (hx,hy,hz)]),
            ((-1, 0, 0), [(-hx,-hy,-hz), (-hx,-hy,hz), (-hx,hy,hz), (-hx,hy,-hz)]),
            ((0, 1, 0),  [(-hx,hy,hz), (hx,hy,hz), (hx,hy,-hz), (-hx,hy,-hz)]),
            ((0, -1, 0), [(-hx,-hy,-hz), (hx,-hy,-hz), (hx,-hy,hz), (-hx,-hy,hz)]),
        ]
        pos, nrm, uvs, idx = [], [], [], []
        for n, verts in faces:
            base = len(pos)
            for v in verts:
                pos.append((cx + v[0], cy + v[1], cz + v[2]))
                nrm.append(n)
            uvs.extend([(0, 0), (1, 0), (1, 1), (0, 1)])
            idx.extend([base, base + 1, base + 2, base, base + 2, base + 3])
        self._push(mat_idx, pos, nrm, uvs, idx)

    def add_wheel(self, cx, cy, cz, radius, width, mat_tire, mat_rim, segs=12):
        # Cylinder oriented along X axis (left-right axle)
        def cyl(r, w, mat):
            pos, nrm, uvs, idx = [], [], [], []
            hw = w * 0.5
            for i in range(segs):
                a0 = 2.0 * math.pi * i / segs
                a1 = 2.0 * math.pi * (i + 1) / segs
                c0, s0 = math.cos(a0), math.sin(a0)
                c1, s1 = math.cos(a1), math.sin(a1)
                b = len(pos)
                pos.extend([
                    (cx - hw, cy + s0 * r, cz + c0 * r),
                    (cx + hw, cy + s0 * r, cz + c0 * r),
                    (cx + hw, cy + s1 * r, cz + c1 * r),
                    (cx - hw, cy + s1 * r, cz + c1 * r),
                ])
                nrm.extend([(0, s0, c0), (0, s0, c0), (0, s1, c1), (0, s1, c1)])
                uvs.extend([(0, i/segs), (1, i/segs), (1, (i+1)/segs), (0, (i+1)/segs)])
                idx.extend([b, b+1, b+2, b, b+2, b+3])
            # Caps
            for side in (-1, 1):
                center_idx = len(pos)
                px = cx + side * hw
                pos.append((px, cy, cz))
                nrm.append((float(side), 0.0, 0.0))
                uvs.append((0.5, 0.5))
                ring_start = len(pos)
                for i in range(segs):
                    a = 2.0 * math.pi * i / segs
                    pos.append((px, cy + math.sin(a) * r, cz + math.cos(a) * r))
                    nrm.append((float(side), 0.0, 0.0))
                    uvs.append((0.5 + 0.5*math.cos(a), 0.5 + 0.5*math.sin(a)))
                for i in range(segs):
                    i0 = ring_start + i
                    i1 = ring_start + (i + 1) % segs
                    if side > 0:
                        idx.extend([center_idx, i1, i0])
                    else:
                        idx.extend([center_idx, i0, i1])
            self._push(mat, pos, nrm, uvs, idx)

        cyl(radius, width, mat_tire)
        cyl(radius * 0.55, width + 0.04, mat_rim)

    def add_beam(self, p1, p2, sx, sy, mat_idx: int):
        dx, dy, dz = p2[0]-p1[0], p2[1]-p1[1], p2[2]-p1[2]
        length = math.sqrt(dx*dx + dy*dy + dz*dz)
        if length < 1e-4:
            return
        fwd = (dx/length, dy/length, dz/length)
        up_ref = (0.0, 1.0, 0.0) if abs(fwd[1]) < 0.92 else (1.0, 0.0, 0.0)
        # right = up_ref x fwd
        rx = up_ref[1]*fwd[2] - up_ref[2]*fwd[1]
        ry = up_ref[2]*fwd[0] - up_ref[0]*fwd[2]
        rz = up_ref[0]*fwd[1] - up_ref[1]*fwd[0]
        rl = math.sqrt(rx*rx + ry*ry + rz*rz)
        right = (rx/rl, ry/rl, rz/rl)
        # up = fwd x right
        ux = fwd[1]*right[2] - fwd[2]*right[1]
        uy = fwd[2]*right[0] - fwd[0]*right[2]
        uz = fwd[0]*right[1] - fwd[1]*right[0]
        up = (ux, uy, uz)
        hx, hy = sx * 0.5, sy * 0.5
        def pt(p, r, u):
            return (p[0] + right[0]*r + up[0]*u, p[1] + right[1]*r + up[1]*u, p[2] + right[2]*r + up[2]*u)
        c000, c100 = pt(p1, -hx, -hy), pt(p1, hx, -hy)
        c110, c010 = pt(p1, hx, hy), pt(p1, -hx, hy)
        c001, c101 = pt(p2, -hx, -hy), pt(p2, hx, -hy)
        c111, c011 = pt(p2, hx, hy), pt(p2, -hx, hy)
        faces = [
            (right, [c100, c101, c111, c110]),
            ((-right[0], -right[1], -right[2]), [c001, c000, c010, c011]),
            (up, [c010, c110, c111, c011]),
            ((-up[0], -up[1], -up[2]), [c001, c101, c100, c000]),
            (fwd, [c001, c011, c111, c101]),
            ((-fwd[0], -fwd[1], -fwd[2]), [c100, c110, c010, c000]),
        ]
        pos, nrm, uvs, idx = [], [], [], []
        for n, verts in faces:
            b = len(pos)
            pos.extend(verts)
            nrm.extend([n]*4)
            uvs.extend([(0,0),(1,0),(1,1),(0,1)])
            idx.extend([b, b+1, b+2, b, b+2, b+3])
        self._push(mat_idx, pos, nrm, uvs, idx)

    def write(self, out_path: Path):
        # Compute global minY and ground to 0.000
        min_y = min(v[1] for bp, _, _, _ in self.buckets.values() for v in bp)
        buf = bytearray()
        buffer_views = []
        accessors = []
        primitives = []

        def align4():
            while len(buf) % 4 != 0:
                buf.append(0)

        def add_bytes(data: bytes, target: int) -> int:
            align4()
            off = len(buf)
            buf.extend(data)
            bv = len(buffer_views)
            buffer_views.append({"buffer": 0, "byteOffset": off, "byteLength": len(data), "target": target})
            return bv

        for mat_idx in sorted(self.buckets.keys()):
            bp, bn, bu, bi = self.buckets[mat_idx]
            if not bp or not bi:
                continue
            bp_g = [(v[0], v[1] - min_y, v[2]) for v in bp]
            pos_b = struct.pack(f"<{len(bp_g)*3}f", *[c for v in bp_g for c in v])
            nrm_b = struct.pack(f"<{len(bn)*3}f", *[c for v in bn for c in v])
            uv_b = struct.pack(f"<{len(bu)*2}f", *[c for v in bu for c in v])
            idx_b = struct.pack(f"<{len(bi)}I", *bi)

            bv_pos = add_bytes(pos_b, 34962)
            bv_nrm = add_bytes(nrm_b, 34962)
            bv_uv = add_bytes(uv_b, 34962)
            bv_idx = add_bytes(idx_b, 34963)

            xs = [v[0] for v in bp_g]
            ys = [v[1] for v in bp_g]
            zs = [v[2] for v in bp_g]

            acc_pos = len(accessors)
            accessors.append({"bufferView": bv_pos, "componentType": 5126, "count": len(bp_g), "type": "VEC3",
                              "min": [min(xs), min(ys), min(zs)], "max": [max(xs), max(ys), max(zs)]})
            acc_nrm = len(accessors)
            accessors.append({"bufferView": bv_nrm, "componentType": 5126, "count": len(bn), "type": "VEC3"})
            acc_uv = len(accessors)
            accessors.append({"bufferView": bv_uv, "componentType": 5126, "count": len(bu), "type": "VEC2"})
            acc_idx = len(accessors)
            accessors.append({"bufferView": bv_idx, "componentType": 5125, "count": len(bi), "type": "SCALAR"})

            primitives.append({
                "attributes": {"POSITION": acc_pos, "NORMAL": acc_nrm, "TEXCOORD_0": acc_uv},
                "indices": acc_idx,
                "material": mat_idx,
            })

        align4()
        gltf = {
            "asset": {"version": "2.0", "generator": "Frontline v21 Vehicle Generator"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"name": self.name, "mesh": 0}],
            "meshes": [{"name": self.name, "primitives": primitives}],
            "materials": self.materials,
            "buffers": [{"byteLength": len(buf)}],
            "bufferViews": buffer_views,
            "accessors": accessors,
        }
        jbytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(jbytes) % 4 != 0:
            jbytes += b" "
        total = 12 + 8 + len(jbytes) + 8 + len(buf)
        with open(out_path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total))
            f.write(struct.pack("<II", len(jbytes), 0x4E4F534A))
            f.write(jbytes)
            f.write(struct.pack("<II", len(buf), 0x004E4942))
            f.write(buf)
        tris = sum(len(bi) // 3 for _, _, _, bi in self.buckets.values())
        print(f"  {out_path.name}: {tris} tris, {len(primitives)} DC, {out_path.stat().st_size} B")


def build_suv_4x4():
    b = MergedGlbBuilder("suv_4x4")
    body = b.add_material("paint_suv", (0.22, 0.30, 0.24, 1.0), metallic=0.35, roughness=0.36)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), metallic=0.0, roughness=0.92)
    metal = b.add_material("metal_trim", (0.58, 0.60, 0.62, 1.0), metallic=0.80, roughness=0.32)
    head = b.add_material("headlight", (1.0, 0.96, 0.84, 1.0), roughness=0.15, emissive=(0.8, 0.75, 0.55))
    tail = b.add_material("taillight", (0.85, 0.12, 0.10, 1.0), roughness=0.22, emissive=(0.6, 0.08, 0.06))
    # Lower chassis & fenders
    b.add_box(0, 0.78, 0, 1.96, 0.62, 4.65, body)
    b.add_box(0, 1.48, -0.32, 1.82, 0.82, 2.95, body)
    # Windows
    b.add_box(0, 1.50, 1.15, 1.66, 0.62, 0.08, glass)
    b.add_box(0, 1.50, -1.78, 1.60, 0.58, 0.08, glass)
    b.add_box(-0.92, 1.50, -0.30, 0.06, 0.56, 2.42, glass)
    b.add_box(0.92, 1.50, -0.30, 0.06, 0.56, 2.42, glass)
    # Roof rack & bull bar
    b.add_box(-0.70, 1.94, -0.38, 0.06, 0.10, 2.15, metal)
    b.add_box(0.70, 1.94, -0.38, 0.06, 0.10, 2.15, metal)
    for z in (-1.2, -0.4, 0.4):
        b.add_box(0, 1.96, z, 1.44, 0.04, 0.06, metal)
    b.add_box(0, 0.62, 2.40, 1.88, 0.24, 0.16, metal)
    b.add_box(0, 0.86, 2.44, 1.10, 0.26, 0.08, metal)
    b.add_box(0, 0.58, -2.38, 1.92, 0.22, 0.14, metal)
    # Side mirrors
    b.add_box(-1.06, 1.24, 0.96, 0.22, 0.14, 0.10, rubber)
    b.add_box(1.06, 1.24, 0.96, 0.22, 0.14, 0.10, rubber)
    # Rear spare tire
    b.add_wheel(0, 1.04, -2.42, 0.40, 0.26, rubber, metal, segs=10)
    # Lights
    for sx in (-0.70, 0.70):
        b.add_box(sx, 0.90, 2.34, 0.34, 0.16, 0.06, head)
        b.add_box(sx, 0.96, -2.34, 0.28, 0.20, 0.06, tail)
    # 4 off-road wheels
    for sx in (-0.98, 0.98):
        for sz in (1.42, -1.42):
            b.add_wheel(sx, 0.44, sz, 0.44, 0.30, rubber, metal, segs=12)
    b.write(OUT_DIR / "suv_4x4.glb")


def build_pickup_truck():
    b = MergedGlbBuilder("pickup_truck")
    body = b.add_material("paint_pickup", (0.64, 0.36, 0.18, 1.0), metallic=0.30, roughness=0.38)
    bed_dark = b.add_material("bed_liner", (0.14, 0.15, 0.16, 1.0), roughness=0.90)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), roughness=0.92)
    metal = b.add_material("metal", (0.62, 0.64, 0.66, 1.0), metallic=0.80, roughness=0.30)
    head = b.add_material("headlight", (1.0, 0.96, 0.84, 1.0), emissive=(0.8, 0.75, 0.55))
    tail = b.add_material("taillight", (0.85, 0.12, 0.10, 1.0), emissive=(0.6, 0.08, 0.06))
    # Frame + lower body
    b.add_box(0, 0.72, 0.65, 1.94, 0.56, 3.30, body)
    # Crew cab
    b.add_box(0, 1.42, 0.55, 1.82, 0.84, 1.85, body)
    b.add_box(0, 1.44, 1.48, 1.66, 0.60, 0.08, glass)
    b.add_box(0, 1.44, -0.38, 1.62, 0.54, 0.08, glass)
    b.add_box(-0.92, 1.44, 0.55, 0.06, 0.54, 1.42, glass)
    b.add_box(0.92, 1.44, 0.55, 0.06, 0.54, 1.42, glass)
    # Open cargo bed
    b.add_box(0, 0.64, -1.48, 1.90, 0.14, 2.08, bed_dark)
    b.add_box(-0.90, 0.92, -1.48, 0.14, 0.54, 2.08, body)
    b.add_box(0.90, 0.92, -1.48, 0.14, 0.54, 2.08, body)
    b.add_box(0, 0.92, -2.46, 1.92, 0.54, 0.12, body)
    # Roll bar
    b.add_beam((-0.78, 1.15, -0.52), (-0.78, 1.84, -0.62), 0.08, 0.08, metal)
    b.add_beam((0.78, 1.15, -0.52), (0.78, 1.84, -0.62), 0.08, 0.08, metal)
    b.add_beam((-0.78, 1.84, -0.62), (0.78, 1.84, -0.62), 0.08, 0.08, metal)
    # Bumpers, mirrors, lights
    b.add_box(0, 0.52, 2.38, 1.98, 0.22, 0.16, metal)
    b.add_box(0, 0.52, -2.56, 1.98, 0.20, 0.14, metal)
    b.add_box(-1.05, 1.22, 1.22, 0.22, 0.14, 0.10, rubber)
    b.add_box(1.05, 1.22, 1.22, 0.22, 0.14, 0.10, rubber)
    for sx in (-0.72, 0.72):
        b.add_box(sx, 0.86, 2.31, 0.34, 0.16, 0.06, head)
        b.add_box(sx, 0.90, -2.53, 0.22, 0.26, 0.06, tail)
    for sx in (-0.98, 0.98):
        for sz in (1.58, -1.52):
            b.add_wheel(sx, 0.43, sz, 0.43, 0.28, rubber, metal, segs=12)
    b.write(OUT_DIR / "pickup_truck.glb")


def build_minibus_van():
    b = MergedGlbBuilder("minibus_van")
    body = b.add_material("paint_van", (0.86, 0.87, 0.88, 1.0), metallic=0.18, roughness=0.40)
    trim = b.add_material("stripe_blue", (0.16, 0.42, 0.72, 1.0), metallic=0.20, roughness=0.42)
    glass = b.add_material("glass", (0.12, 0.18, 0.24, 1.0), metallic=0.25, roughness=0.10)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), roughness=0.92)
    metal = b.add_material("metal", (0.60, 0.62, 0.65, 1.0), metallic=0.75, roughness=0.35)
    head = b.add_material("headlight", (1.0, 0.96, 0.84, 1.0), emissive=(0.8, 0.75, 0.55))
    tail = b.add_material("taillight", (0.85, 0.12, 0.10, 1.0), emissive=(0.6, 0.08, 0.06))
    # Main high-roof body
    b.add_box(0, 1.48, 0, 2.08, 2.02, 5.80, body)
    b.add_box(0, 0.86, 0, 2.12, 0.18, 5.82, trim)
    # Roof AC unit
    b.add_box(0, 2.58, -0.45, 0.92, 0.22, 1.25, body)
    # Panoramic windows
    b.add_box(0, 1.80, 2.91, 1.88, 0.76, 0.06, glass)
    b.add_box(0, 1.80, -2.91, 1.72, 0.68, 0.06, glass)
    b.add_box(-1.05, 1.80, -0.15, 0.06, 0.72, 4.95, glass)
    b.add_box(1.05, 1.80, -0.15, 0.06, 0.72, 4.95, glass)
    # Bumpers, mirrors, lights
    b.add_box(0, 0.52, 2.94, 2.14, 0.24, 0.18, rubber)
    b.add_box(0, 0.52, -2.94, 2.14, 0.24, 0.16, rubber)
    b.add_box(-1.16, 1.44, 2.08, 0.22, 0.30, 0.12, rubber)
    b.add_box(1.16, 1.44, 2.08, 0.22, 0.30, 0.12, rubber)
    for sx in (-0.78, 0.78):
        b.add_box(sx, 0.86, 2.92, 0.34, 0.18, 0.06, head)
        b.add_box(sx, 0.94, -2.92, 0.22, 0.42, 0.06, tail)
    for sx in (-1.02, 1.02):
        for sz in (1.92, -1.82):
            b.add_wheel(sx, 0.42, sz, 0.42, 0.26, rubber, metal, segs=12)
    b.write(OUT_DIR / "minibus_van.glb")


def build_fire_truck():
    b = MergedGlbBuilder("fire_truck")
    red = b.add_material("fire_red", (0.78, 0.12, 0.10, 1.0), metallic=0.25, roughness=0.35)
    white = b.add_material("stripe_white", (0.92, 0.92, 0.92, 1.0), roughness=0.45)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), roughness=0.92)
    metal = b.add_material("metal", (0.64, 0.66, 0.70, 1.0), metallic=0.82, roughness=0.30)
    blue_l = b.add_material("beacon_blue", (0.15, 0.45, 1.0, 1.0), emissive=(0.15, 0.45, 1.0))
    head = b.add_material("headlight", (1.0, 0.96, 0.84, 1.0), emissive=(0.8, 0.75, 0.55))
    # Forward cab
    b.add_box(0, 1.72, 2.55, 2.42, 2.08, 2.15, red)
    b.add_box(0, 1.98, 3.63, 2.18, 0.82, 0.06, glass)
    b.add_box(-1.22, 1.96, 2.75, 0.06, 0.74, 1.25, glass)
    b.add_box(1.22, 1.96, 2.75, 0.06, 0.74, 1.25, glass)
    # Rear equipment / water tank body
    b.add_box(0, 1.80, -1.15, 2.46, 2.18, 4.95, red)
    b.add_box(0, 1.15, -1.15, 2.50, 0.24, 4.98, white)
    # Metallic shutter lockers
    for z in (-2.5, -1.1, 0.3):
        b.add_box(-1.24, 1.65, z, 0.04, 1.15, 1.10, metal)
        b.add_box(1.24, 1.65, z, 0.04, 1.15, 1.10, metal)
    # Roof extendable ladder
    b.add_box(-0.34, 3.02, -1.05, 0.08, 0.14, 5.10, metal)
    b.add_box(0.34, 3.02, -1.05, 0.08, 0.14, 5.10, metal)
    for z in (-3.2, -2.5, -1.8, -1.1, -0.4, 0.3, 1.0):
        b.add_box(0, 3.02, z, 0.68, 0.05, 0.06, metal)
    # Emergency lightbar & bumper
    b.add_box(0, 2.86, 2.95, 1.55, 0.18, 0.28, blue_l)
    b.add_box(0, 0.62, 3.70, 2.48, 0.32, 0.22, metal)
    for sx in (-0.88, 0.88):
        b.add_box(sx, 0.92, 3.64, 0.36, 0.22, 0.06, head)
    # 6 heavy wheels
    for sx in (-1.18, 1.18):
        for sz in (2.55, -1.45, -2.65):
            b.add_wheel(sx, 0.52, sz, 0.52, 0.34, rubber, metal, segs=12)
    b.write(OUT_DIR / "fire_truck.glb")


def build_ambulance_van():
    b = MergedGlbBuilder("ambulance_van")
    white = b.add_material("amb_white", (0.93, 0.94, 0.95, 1.0), metallic=0.12, roughness=0.38)
    red = b.add_material("amb_red", (0.82, 0.14, 0.14, 1.0), roughness=0.40)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), roughness=0.92)
    metal = b.add_material("metal", (0.60, 0.62, 0.65, 1.0), metallic=0.75, roughness=0.35)
    blue_l = b.add_material("beacon_blue", (0.15, 0.45, 1.0, 1.0), emissive=(0.15, 0.45, 1.0))
    head = b.add_material("headlight", (1.0, 0.96, 0.84, 1.0), emissive=(0.8, 0.75, 0.55))
    # Cab + hood
    b.add_box(0, 1.24, 1.75, 2.02, 1.48, 2.05, white)
    b.add_box(0, 1.56, 2.78, 1.82, 0.68, 0.06, glass)
    # Medical box module
    b.add_box(0, 1.62, -1.05, 2.28, 2.18, 3.65, white)
    # Red cross & stripe
    b.add_box(0, 0.96, -1.05, 2.32, 0.20, 3.68, red)
    for sx in (-1.15, 1.15):
        b.add_box(sx, 1.85, -1.05, 0.04, 0.72, 0.22, red)
        b.add_box(sx, 1.85, -1.05, 0.04, 0.22, 0.72, red)
    # Rear windows & lightbar
    b.add_box(-0.52, 1.88, -2.88, 0.56, 0.52, 0.06, glass)
    b.add_box(0.52, 1.88, -2.88, 0.56, 0.52, 0.06, glass)
    b.add_box(0, 2.82, 0.58, 1.48, 0.18, 0.28, blue_l)
    b.add_box(0, 0.52, 2.82, 2.08, 0.22, 0.18, rubber)
    for sx in (-0.78, 0.78):
        b.add_box(sx, 0.84, 2.79, 0.32, 0.16, 0.06, head)
    for sx in (-1.04, 1.04):
        for sz in (1.88, -1.65):
            b.add_wheel(sx, 0.42, sz, 0.42, 0.28, rubber, metal, segs=12)
    b.write(OUT_DIR / "ambulance_van.glb")


def build_excavator_tracked():
    b = MergedGlbBuilder("excavator_tracked")
    yellow = b.add_material("cat_yellow", (0.88, 0.64, 0.10, 1.0), metallic=0.28, roughness=0.44)
    dark = b.add_material("steel_dark", (0.16, 0.17, 0.18, 1.0), metallic=0.65, roughness=0.68)
    metal = b.add_material("chrome", (0.72, 0.74, 0.78, 1.0), metallic=0.90, roughness=0.22)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    # Twin crawler tracks
    for sx in (-1.05, 1.05):
        b.add_box(sx, 0.42, 0, 0.62, 0.76, 4.10, dark)
        b.add_wheel(sx, 0.42, 1.98, 0.38, 0.58, dark, metal, segs=10)
        b.add_wheel(sx, 0.42, -1.98, 0.38, 0.58, dark, metal, segs=10)
    # Cross undercarriage + turntable
    b.add_box(0, 0.52, 0, 1.85, 0.36, 1.90, dark)
    b.add_box(0, 0.90, 0, 1.45, 0.38, 1.45, dark)
    # Upper house & counterweight
    b.add_box(0, 1.62, -0.45, 2.38, 1.15, 3.10, yellow)
    b.add_box(0, 1.62, -2.05, 2.40, 1.12, 0.65, dark)
    # Operator cab
    b.add_box(-0.68, 2.32, 0.55, 1.02, 1.48, 1.42, yellow)
    b.add_box(-0.68, 2.42, 1.27, 0.88, 1.05, 0.06, glass)
    b.add_box(-1.20, 2.42, 0.55, 0.06, 1.05, 1.16, glass)
    # Exhaust pipe
    b.add_box(0.75, 2.55, -1.15, 0.14, 0.95, 0.14, dark)
    # Articulated boom, stick, hydraulic ram, and bucket
    b.add_beam((0.28, 1.85, 0.65), (0.28, 4.35, 3.05), 0.34, 0.46, yellow)
    b.add_beam((0.28, 4.35, 3.05), (0.28, 1.95, 4.95), 0.28, 0.36, yellow)
    b.add_beam((0.28, 1.75, 1.25), (0.28, 3.25, 2.25), 0.12, 0.12, metal)
    b.add_box(0.28, 1.38, 5.15, 1.10, 0.78, 0.92, dark)
    b.write(OUT_DIR / "excavator_tracked.glb")


def build_tractor_agri():
    b = MergedGlbBuilder("tractor_agri")
    green = b.add_material("agri_green", (0.16, 0.48, 0.20, 1.0), metallic=0.22, roughness=0.45)
    yellow = b.add_material("rim_yellow", (0.88, 0.72, 0.14, 1.0), roughness=0.46)
    dark = b.add_material("dark_steel", (0.16, 0.17, 0.18, 1.0), metallic=0.60, roughness=0.65)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), roughness=0.92)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    amber = b.add_material("beacon", (1.0, 0.62, 0.10, 1.0), emissive=(0.9, 0.5, 0.08))
    # Lower frame + engine hood
    b.add_box(0, 0.92, 0.10, 1.15, 0.56, 3.40, dark)
    b.add_box(0, 1.48, 1.05, 1.08, 0.72, 1.95, green)
    # Tall glazed cab
    b.add_box(0, 2.22, -0.78, 1.46, 1.56, 1.62, green)
    b.add_box(0, 2.38, 0.04, 1.32, 0.92, 0.06, glass)
    b.add_box(0, 2.38, -1.60, 1.32, 0.92, 0.06, glass)
    b.add_box(-0.74, 2.38, -0.78, 0.06, 0.92, 1.36, glass)
    b.add_box(0.74, 2.38, -0.78, 0.06, 0.92, 1.36, glass)
    # Exhaust stack + roof beacon + hitch
    b.add_box(0.58, 2.32, 1.18, 0.12, 1.15, 0.12, dark)
    b.add_box(0, 3.12, -0.78, 0.22, 0.22, 0.22, amber)
    b.add_box(0, 0.72, -1.85, 0.95, 0.22, 0.45, dark)
    # Oversized rear wheels & smaller front wheels
    for sx in (-1.08, 1.08):
        b.add_wheel(sx, 0.88, -0.92, 0.88, 0.48, rubber, yellow, segs=14)
    for sx in (-0.88, 0.88):
        b.add_wheel(sx, 0.52, 1.52, 0.52, 0.30, rubber, yellow, segs=12)
    b.write(OUT_DIR / "tractor_agri.glb")


def build_dump_truck():
    b = MergedGlbBuilder("dump_truck")
    cab_c = b.add_material("cab_orange", (0.82, 0.40, 0.12, 1.0), metallic=0.25, roughness=0.42)
    bed_c = b.add_material("bed_steel", (0.34, 0.36, 0.38, 1.0), metallic=0.55, roughness=0.68)
    dark = b.add_material("chassis", (0.14, 0.15, 0.16, 1.0), metallic=0.60, roughness=0.72)
    rubber = b.add_material("rubber", (0.10, 0.10, 0.11, 1.0), roughness=0.92)
    metal = b.add_material("metal", (0.64, 0.66, 0.70, 1.0), metallic=0.82, roughness=0.32)
    glass = b.add_material("glass", (0.14, 0.20, 0.26, 1.0), metallic=0.25, roughness=0.10)
    head = b.add_material("headlight", (1.0, 0.96, 0.84, 1.0), emissive=(0.8, 0.75, 0.55))
    # Heavy chassis frame
    b.add_box(0, 0.92, -0.15, 1.92, 0.34, 6.75, dark)
    # Forward cab
    b.add_box(0, 1.94, 2.25, 2.38, 1.88, 1.95, cab_c)
    b.add_box(0, 2.24, 3.24, 2.16, 0.76, 0.06, glass)
    b.add_box(-1.20, 2.22, 2.40, 0.06, 0.68, 1.15, glass)
    b.add_box(1.20, 2.22, 2.40, 0.06, 0.68, 1.15, glass)
    # Ribbed heavy tipper bed
    b.add_box(0, 1.32, -1.35, 2.46, 0.28, 4.75, bed_c)
    b.add_box(-1.18, 2.08, -1.35, 0.16, 1.48, 4.75, bed_c)
    b.add_box(1.18, 2.08, -1.35, 0.16, 1.48, 4.75, bed_c)
    b.add_box(0, 2.16, 0.98, 2.46, 1.62, 0.16, bed_c)
    b.add_box(0, 2.08, -3.65, 2.44, 1.48, 0.16, bed_c)
    b.add_box(0, 2.98, 1.38, 2.36, 0.10, 0.86, bed_c)  # cab rock guard visor
    # Hydraulic lift cylinder
    b.add_beam((0, 1.05, 0.95), (0, 2.45, 0.95), 0.18, 0.18, metal)
    # Bumper & headlights
    b.add_box(0, 0.74, 3.30, 2.46, 0.28, 0.22, dark)
    for sx in (-0.86, 0.86):
        b.add_box(sx, 0.92, 3.25, 0.34, 0.20, 0.06, head)
    # Twin rear axles (6 heavy wheels)
    for sx in (-1.18, 1.18):
        for sz in (2.32, -1.42, -2.68):
            b.add_wheel(sx, 0.56, sz, 0.56, 0.36, rubber, metal, segs=12)
    b.write(OUT_DIR / "dump_truck.glb")


if __name__ == "__main__":
    print("Generating v21 ground vehicle GLBs...")
    build_suv_4x4()
    build_pickup_truck()
    build_minibus_van()
    build_fire_truck()
    build_ambulance_van()
    build_excavator_tracked()
    build_tractor_agri()
    build_dump_truck()
    print("Done.")
