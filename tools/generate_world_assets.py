#!/usr/bin/env python3
"""
Generate high-detail binary glTF 2.0 (.glb) world models and 512x512 seamless PBR
textures (albedo, normal, roughness) for Frontline regions (Berdyansk, Kharkiv, Donetsk).

Upgraded v2.0:
- Organic multi-lobed foliage spheres for oak trees & drooping multi-tier pines (no cube trees!)
- Detailed vehicles: sloped cabins, grilles, bumpers, mirrors, wheel arches, bogies, gangways
- Detailed buildings: balconies, entrance canopies, window frames/sills, roof parapets, penthouses, AC units
- Truss-braced port crane with counterweight, trolley, cables & container spreader
- Rich 512x512 PBR textures with real grass blades, stucco trowel relief, asphalt tire wear & weathered panels

Requires only Python stdlib + Pillow (PIL).
"""
import json
import math
import random
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
MODELS_DIR = ROOT / "assets" / "models" / "world"
TEX_DIR = ROOT / "assets" / "textures" / "world"


class GlbBuilder:
    def __init__(self, name: str):
        self.name = name
        self.primitives = []
        self.materials = []
        self.bin_data = bytearray()
        self.buffer_views = []
        self.accessors = []

    def _align4(self):
        while len(self.bin_data) % 4 != 0:
            self.bin_data.append(0)

    def _add_bytes(self, data: bytes, target: int = None) -> int:
        self._align4()
        offset = len(self.bin_data)
        self.bin_data.extend(data)
        bv = {"buffer": 0, "byteOffset": offset, "byteLength": len(data)}
        if target is not None:
            bv["target"] = target
        idx = len(self.buffer_views)
        self.buffer_views.append(bv)
        return idx

    def add_material(self, name: str, base_color, metallic: float = 0.0,
                     roughness: float = 0.85, emissive=None) -> int:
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
        return idx

    def add_mesh_data(self, positions, normals, uvs, indices, material_idx: int):
        pos_bytes = struct.pack(f"<{len(positions)*3}f", *[c for v in positions for c in v])
        nrm_bytes = struct.pack(f"<{len(normals)*3}f", *[c for v in normals for c in v])
        uv_bytes = struct.pack(f"<{len(uvs)*2}f", *[c for v in uvs for c in v])
        idx_bytes = struct.pack(f"<{len(indices)}I", *indices)

        bv_pos = self._add_bytes(pos_bytes, 34962)
        bv_nrm = self._add_bytes(nrm_bytes, 34962)
        bv_uv = self._add_bytes(uv_bytes, 34962)
        bv_idx = self._add_bytes(idx_bytes, 34963)

        xs = [v[0] for v in positions]
        ys = [v[1] for v in positions]
        zs = [v[2] for v in positions]

        acc_pos = len(self.accessors)
        self.accessors.append({
            "bufferView": bv_pos, "componentType": 5126, "count": len(positions),
            "type": "VEC3",
            "min": [min(xs), min(ys), min(zs)],
            "max": [max(xs), max(ys), max(zs)],
        })
        acc_nrm = len(self.accessors)
        self.accessors.append({
            "bufferView": bv_nrm, "componentType": 5126, "count": len(normals), "type": "VEC3"
        })
        acc_uv = len(self.accessors)
        self.accessors.append({
            "bufferView": bv_uv, "componentType": 5126, "count": len(uvs), "type": "VEC2"
        })
        acc_idx = len(self.accessors)
        self.accessors.append({
            "bufferView": bv_idx, "componentType": 5125, "count": len(indices), "type": "SCALAR"
        })

        self.primitives.append({
            "attributes": {"POSITION": acc_pos, "NORMAL": acc_nrm, "TEXCOORD_0": acc_uv},
            "indices": acc_idx,
            "material": material_idx,
        })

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
        self.add_mesh_data(pos, nrm, uvs, idx, mat_idx)

    def add_cylinder(self, cx, cy, cz, r_bot, r_top, h, segs, mat_idx: int, axis='y'):
        pos, nrm, uvs, idx = [], [], [], []
        hy = h * 0.5
        for i in range(segs + 1):
            t = i / segs
            a = t * math.tau
            ca, sa = math.cos(a), math.sin(a)
            if axis == 'y':
                p0 = (cx + ca * r_bot, cy - hy, cz + sa * r_bot)
                p1 = (cx + ca * r_top, cy + hy, cz + sa * r_top)
                n = (ca, 0.0, sa)
            elif axis == 'x':
                p0 = (cx - hy, cy + ca * r_bot, cz + sa * r_bot)
                p1 = (cx + hy, cy + ca * r_top, cz + sa * r_top)
                n = (0.0, ca, sa)
            else:
                p0 = (cx + ca * r_bot, cy + sa * r_bot, cz - hy)
                p1 = (cx + ca * r_top, cy + sa * r_top, cz + hy)
                n = (ca, sa, 0.0)
            pos.extend([p0, p1])
            nrm.extend([n, n])
            uvs.extend([(t, 0.0), (t, 1.0)])
        for i in range(segs):
            b = i * 2
            idx.extend([b, b + 2, b + 3, b, b + 3, b + 1])
        for r, y_off, sign in [(r_bot, -hy, -1), (r_top, hy, 1)]:
            if r <= 1e-4:
                continue
            center_idx = len(pos)
            if axis == 'y':
                pos.append((cx, cy + y_off, cz))
                nrm.append((0.0, float(sign), 0.0))
            elif axis == 'x':
                pos.append((cx + y_off, cy, cz))
                nrm.append((float(sign), 0.0, 0.0))
            else:
                pos.append((cx, cy, cz + y_off))
                nrm.append((0.0, 0.0, float(sign)))
            uvs.append((0.5, 0.5))
            ring_start = len(pos)
            for i in range(segs):
                a = (i / segs) * math.tau
                ca, sa = math.cos(a), math.sin(a)
                if axis == 'y':
                    pos.append((cx + ca * r, cy + y_off, cz + sa * r))
                    nrm.append((0.0, float(sign), 0.0))
                elif axis == 'x':
                    pos.append((cx + y_off, cy + ca * r, cz + sa * r))
                    nrm.append((float(sign), 0.0, 0.0))
                else:
                    pos.append((cx + ca * r, cy + sa * r, cz + y_off))
                    nrm.append((0.0, 0.0, float(sign)))
                uvs.append((0.5 + 0.5 * ca, 0.5 + 0.5 * sa))
            for i in range(segs):
                ni = (i + 1) % segs
                if sign > 0:
                    idx.extend([center_idx, ring_start + ni, ring_start + i])
                else:
                    idx.extend([center_idx, ring_start + i, ring_start + ni])
        self.add_mesh_data(pos, nrm, uvs, idx, mat_idx)

    def add_sphere_blob(self, cx, cy, cz, rx, ry, rz, rings, segs, mat_idx: int, jitter=0.0, seed=1):
        """Organic ellipsoid blob for realistic tree crowns (no floating cubes!)."""
        rng = random.Random(seed)
        pos, nrm, uvs, idx = [], [], [], []
        for r in range(rings + 1):
            v = r / rings
            phi = v * math.pi
            sp, cp = math.sin(phi), math.cos(phi)
            for s in range(segs + 1):
                u = s / segs
                theta = u * math.tau
                ct, st = math.cos(theta), math.sin(theta)
                j = 1.0
                if jitter > 0.0 and 0 < r < rings and s < segs:
                    j = 1.0 + rng.uniform(-jitter, jitter)
                nx, ny, nz = sp * ct, cp, sp * st
                pos.append((cx + nx * rx * j, cy + ny * ry * j, cz + nz * rz * j))
                nl = max(1e-6, math.sqrt((nx/rx)**2 + (ny/ry)**2 + (nz/rz)**2))
                nrm.append(((nx/rx)/nl, (ny/ry)/nl, (nz/rz)/nl))
                uvs.append((u, v))
        stride = segs + 1
        for r in range(rings):
            for s in range(segs):
                a = r * stride + s
                b = a + 1
                c = (r + 1) * stride + s
                d = c + 1
                if r > 0:
                    idx.extend([a, b, d])
                if r < rings - 1:
                    idx.extend([a, d, c])
        self.add_mesh_data(pos, nrm, uvs, idx, mat_idx)

    def add_beam(self, p1, p2, thickness, mat_idx: int):
        """Oriented rectangular strut between two 3D points (for crane trusses/branches)."""
        x1, y1, z1 = p1
        x2, y2, z2 = p2
        dx, dy, dz = x2 - x1, y2 - y1, z2 - z1
        L = math.sqrt(dx*dx + dy*dy + dz*dz)
        if L < 1e-4:
            return
        fx, fy, fz = dx/L, dy/L, dz/L
        ux, uy, uz = (0.0, 1.0, 0.0) if abs(fy) < 0.9 else (1.0, 0.0, 0.0)
        # side = fwd x up
        sx = fy*uz - fz*uy
        sy = fz*ux - fx*uz
        sz = fx*uy - fy*ux
        sl = max(1e-6, math.sqrt(sx*sx + sy*sy + sz*sz))
        sx, sy, sz = sx/sl * thickness*0.5, sy/sl * thickness*0.5, sz/sl * thickness*0.5
        # perp = side x fwd
        px = sy*fz - sz*fy
        py = sz*fx - sx*fz
        pz = sx*fy - sy*fx
        pl = max(1e-6, math.sqrt(px*px + py*py + pz*pz))
        px, py, pz = px/pl * thickness*0.5, py/pl * thickness*0.5, pz/pl * thickness*0.5

        corners_a = [
            (x1-sx-px, y1-sy-py, z1-sz-pz),
            (x1+sx-px, y1+sy-py, z1+sz-pz),
            (x1+sx+px, y1+sy+py, z1+sz+pz),
            (x1-sx+px, y1-sy+py, z1-sz+pz),
        ]
        corners_b = [(c[0]+dx, c[1]+dy, c[2]+dz) for c in corners_a]
        pos, nrm, uvs, idx = [], [], [], []
        side_defs = [
            (0,1,1,0), (1,2,2,1), (2,3,3,2), (3,0,0,3)
        ]
        for i0, i1, _, _ in side_defs:
            a, b, c, d = corners_a[i0], corners_a[i1], corners_b[i1], corners_b[i0]
            ux_, uy_, uz_ = b[0]-a[0], b[1]-a[1], b[2]-a[2]
            vx_, vy_, vz_ = c[0]-a[0], c[1]-a[1], c[2]-a[2]
            nx = uy_*vz_ - uz_*vy_
            ny = uz_*vx_ - ux_*vz_
            nz = ux_*vy_ - uy_*vx_
            nl = max(1e-6, math.sqrt(nx*nx + ny*ny + nz*nz))
            n = (nx/nl, ny/nl, nz/nl)
            base = len(pos)
            pos.extend([a, b, c, d])
            nrm.extend([n, n, n, n])
            uvs.extend([(0,0),(1,0),(1,1),(0,1)])
            idx.extend([base, base+1, base+2, base, base+2, base+3])
        self.add_mesh_data(pos, nrm, uvs, idx, mat_idx)

    def add_gable_roof(self, cx, base_y, cz, w, d, ridge_h, mat_idx: int):
        hw, hd = w * 0.5, d * 0.5
        p_fl = (cx - hw, base_y, cz + hd)
        p_fr = (cx + hw, base_y, cz + hd)
        p_bl = (cx - hw, base_y, cz - hd)
        p_br = (cx + hw, base_y, cz - hd)
        p_tf = (cx, base_y + ridge_h, cz + hd)
        p_tb = (cx, base_y + ridge_h, cz - hd)

        def tri(a, b, c):
            ux, uy, uz = b[0]-a[0], b[1]-a[1], b[2]-a[2]
            vx, vy, vz = c[0]-a[0], c[1]-a[1], c[2]-a[2]
            nx = uy*vz - uz*vy
            ny = uz*vx - ux*vz
            nz = ux*vy - uy*vx
            l = max(1e-6, math.sqrt(nx*nx + ny*ny + nz*nz))
            n = (nx/l, ny/l, nz/l)
            return [a, b, c], [n, n, n]

        pos, nrm, uvs, idx = [], [], [], []
        for a, b, c in [
            (p_fl, p_tf, p_tb), (p_fl, p_tb, p_bl),
            (p_fr, p_br, p_tb), (p_fr, p_tb, p_tf),
            (p_fl, p_fr, p_tf), (p_br, p_bl, p_tb),
        ]:
            ps, ns = tri(a, b, c)
            base = len(pos)
            pos.extend(ps)
            nrm.extend(ns)
            uvs.extend([(0,0), (1,0), (0.5,1)])
            idx.extend([base, base+1, base+2])
        self.add_mesh_data(pos, nrm, uvs, idx, mat_idx)

    def write(self, out_path: Path):
        out_path.parent.mkdir(parents=True, exist_ok=True)
        self._align4()
        gltf = {
            "asset": {"version": "2.0", "generator": "Frontline World Asset Generator v2.0"},
            "scene": 0,
            "scenes": [{"name": self.name, "nodes": [0]}],
            "nodes": [{"name": self.name, "mesh": 0}],
            "meshes": [{"name": self.name, "primitives": self.primitives}],
            "materials": self.materials,
            "buffers": [{"byteLength": len(self.bin_data)}],
            "bufferViews": self.buffer_views,
            "accessors": self.accessors,
        }
        json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "

        total_len = 12 + 8 + len(json_bytes) + 8 + len(self.bin_data)
        with open(out_path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total_len))
            f.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
            f.write(json_bytes)
            f.write(struct.pack("<II", len(self.bin_data), 0x004E4942))
            f.write(self.bin_data)

        verts = sum(self.accessors[p["attributes"]["POSITION"]]["count"] for p in self.primitives)
        tris = sum(self.accessors[p["indices"]]["count"] // 3 for p in self.primitives)
        return {"file": str(out_path.relative_to(ROOT)), "bytes": total_len, "verts": verts, "tris": tris}


# ---------------------------------------------------------------------------
# Vehicles (detailed silhouettes, lights, trim, mirrors, wheels)
# ---------------------------------------------------------------------------
def build_sedan():
    g = GlbBuilder("sedan")
    body = g.add_material("car_paint", (0.24, 0.36, 0.50, 1.0), 0.58, 0.28)
    trim = g.add_material("dark_trim", (0.14, 0.15, 0.17, 1.0), 0.25, 0.65)
    glass = g.add_material("glass", (0.11, 0.17, 0.23, 1.0), 0.15, 0.08)
    tire = g.add_material("tire", (0.08, 0.08, 0.09, 1.0), 0.0, 0.92)
    rim = g.add_material("rim", (0.76, 0.78, 0.80, 1.0), 0.88, 0.24)
    head = g.add_material("headlight", (1.0, 0.96, 0.82, 1.0), 0.0, 0.18, (0.95, 0.88, 0.62))
    tail = g.add_material("taillight", (0.86, 0.12, 0.10, 1.0), 0.0, 0.22, (0.78, 0.06, 0.06))
    plate = g.add_material("plate", (0.92, 0.92, 0.90, 1.0), 0.0, 0.55)

    # Underbody + lower chassis + hood + trunk
    g.add_box(0, 0.34, 0, 1.78, 0.14, 4.10, trim)
    g.add_box(0, 0.64, 0, 1.88, 0.54, 4.38, body)
    g.add_box(0, 0.93, 1.38, 1.76, 0.10, 1.32, body)   # sculpted hood
    g.add_box(0, 0.91, -1.55, 1.76, 0.10, 0.98, body)  # trunk lid
    # Cabin + roof + sloped pillars
    g.add_box(0, 1.24, -0.22, 1.58, 0.48, 2.02, body)
    g.add_box(0, 1.49, -0.24, 1.50, 0.08, 1.78, body)
    g.add_box(0, 1.21, -0.22, 1.60, 0.36, 1.86, glass)
    # Windshield / rear window sloped glass
    g.add_beam((-0.72, 0.96, 0.98), (-0.72, 1.46, 0.66), 0.09, body)
    g.add_beam(( 0.72, 0.96, 0.98), ( 0.72, 1.46, 0.66), 0.09, body)
    g.add_beam((-0.72, 0.94, -1.32), (-0.72, 1.46, -1.04), 0.09, body)
    g.add_beam(( 0.72, 0.94, -1.32), ( 0.72, 1.46, -1.04), 0.09, body)
    # Side mirrors
    g.add_box(-1.01, 0.98, 0.68, 0.18, 0.12, 0.12, body)
    g.add_box( 1.01, 0.98, 0.68, 0.18, 0.12, 0.12, body)
    # Bumpers, grille, license plates
    g.add_box(0, 0.44,  2.22, 1.88, 0.24, 0.18, trim)
    g.add_box(0, 0.44, -2.22, 1.88, 0.24, 0.18, trim)
    g.add_box(0, 0.68,  2.20, 0.78, 0.20, 0.06, trim)
    g.add_box(0, 0.46,  2.32, 0.50, 0.12, 0.03, plate)
    g.add_box(0, 0.48, -2.32, 0.50, 0.12, 0.03, plate)
    # Headlights & taillights
    for sx in (-0.64, 0.64):
        g.add_box(sx, 0.71,  2.20, 0.36, 0.14, 0.06, head)
        g.add_box(sx, 0.71, -2.20, 0.40, 0.14, 0.06, tail)
    # Wheel arches + wheels + rims
    for wx in (-0.90, 0.90):
        for wz in (-1.36, 1.36):
            g.add_cylinder(wx, 0.34, wz, 0.34, 0.34, 0.24, 16, tire, 'x')
            g.add_cylinder(wx + (0.04 if wx > 0 else -0.04), 0.34, wz, 0.20, 0.20, 0.20, 12, rim, 'x')
            g.add_box(wx, 0.68, wz, 0.16, 0.08, 0.84, trim)
    return g.write(MODELS_DIR / "vehicles" / "sedan.glb")


def build_city_bus():
    g = GlbBuilder("city_bus")
    yellow = g.add_material("bus_body", (0.86, 0.66, 0.16, 1.0), 0.22, 0.40)
    stripe = g.add_material("bus_stripe", (0.12, 0.32, 0.58, 1.0), 0.20, 0.44)
    glass = g.add_material("bus_glass", (0.10, 0.15, 0.20, 1.0), 0.12, 0.10)
    trim = g.add_material("trim", (0.16, 0.17, 0.18, 1.0), 0.3, 0.65)
    tire = g.add_material("tire", (0.08, 0.08, 0.09, 1.0), 0.0, 0.92)
    rim = g.add_material("rim", (0.70, 0.72, 0.74, 1.0), 0.82, 0.28)
    roof = g.add_material("roof", (0.90, 0.90, 0.88, 1.0), 0.15, 0.60)
    head = g.add_material("headlight", (1.0, 0.96, 0.82, 1.0), 0.0, 0.18, (0.95, 0.86, 0.60))
    tail = g.add_material("taillight", (0.85, 0.12, 0.10, 1.0), 0.0, 0.22, (0.75, 0.05, 0.05))
    sign = g.add_material("route_sign", (0.08, 0.09, 0.10, 1.0), 0.0, 0.3, (0.95, 0.72, 0.20))

    g.add_box(0, 1.66, 0, 2.55, 2.42, 9.8, yellow)
    g.add_box(0, 0.88, 0, 2.58, 0.40, 9.82, stripe)
    g.add_box(0, 0.42, 0, 2.48, 0.22, 9.72, trim)
    # Recessed side window bands + mullions
    g.add_box(0, 2.04, 0, 2.58, 0.96, 9.10, glass)
    for wz in (-3.6, -2.1, -0.6, 0.9, 2.4, 3.8):
        g.add_box(0, 2.04, wz, 2.60, 0.98, 0.12, yellow)
    # Front windshield + destination board + mirrors
    g.add_box(0, 2.02, 4.92, 2.34, 1.18, 0.08, glass)
    g.add_box(0, 2.74, 4.93, 1.56, 0.26, 0.08, sign)
    g.add_box(-1.42, 2.18, 4.65, 0.14, 0.38, 0.16, trim)
    g.add_box( 1.42, 2.18, 4.65, 0.14, 0.38, 0.16, trim)
    # Roof + AC units + hatches
    g.add_box(0, 2.94, 0, 2.48, 0.14, 9.65, roof)
    g.add_box(0, 3.16, -1.6, 1.45, 0.30, 2.2, roof)
    g.add_box(0, 3.10, 2.2, 0.92, 0.16, 0.92, trim)
    # Lights + bumpers
    g.add_box(0, 0.56,  4.94, 2.56, 0.28, 0.16, trim)
    g.add_box(0, 0.56, -4.94, 2.56, 0.28, 0.16, trim)
    for sx in (-0.92, 0.92):
        g.add_box(sx, 0.86,  4.92, 0.36, 0.20, 0.08, head)
        g.add_box(sx, 0.88, -4.92, 0.34, 0.22, 0.08, tail)
    # Wheels
    for wx in (-1.22, 1.22):
        for wz in (-3.15, 2.95):
            g.add_cylinder(wx, 0.48, wz, 0.48, 0.48, 0.34, 16, tire, 'x')
            g.add_cylinder(wx + (0.04 if wx > 0 else -0.04), 0.48, wz, 0.26, 0.26, 0.28, 10, rim, 'x')
    return g.write(MODELS_DIR / "vehicles" / "city_bus.glb")


def build_cargo_truck():
    g = GlbBuilder("cargo_truck")
    cab = g.add_material("cab_paint", (0.28, 0.36, 0.26, 1.0), 0.25, 0.56)
    tarp = g.add_material("cargo_tarp", (0.36, 0.34, 0.26, 1.0), 0.0, 0.88)
    wood = g.add_material("bed_wood", (0.38, 0.26, 0.16, 1.0), 0.0, 0.88)
    chassis = g.add_material("chassis", (0.14, 0.14, 0.15, 1.0), 0.58, 0.62)
    glass = g.add_material("glass", (0.10, 0.15, 0.19, 1.0), 0.12, 0.10)
    tire = g.add_material("tire", (0.08, 0.08, 0.09, 1.0), 0.0, 0.94)
    head = g.add_material("headlight", (1.0, 0.95, 0.80, 1.0), 0.0, 0.2, (0.9, 0.85, 0.6))
    tail = g.add_material("taillight", (0.85, 0.12, 0.10, 1.0), 0.0, 0.25, (0.7, 0.05, 0.05))

    g.add_box(0, 0.78, 0, 2.34, 0.42, 7.8, chassis)
    g.add_box(0, 0.62, 0.75, 1.92, 0.36, 0.95, chassis)  # side fuel tanks
    # Cab + hood + windshield + side windows + mirrors
    g.add_box(0, 1.86, 2.65, 2.38, 1.76, 2.20, cab)
    g.add_box(0, 1.24, 3.88, 2.12, 0.74, 0.35, cab)
    g.add_box(0, 2.16, 3.76, 2.04, 0.68, 0.08, glass)
    g.add_box(0, 2.16, 2.75, 2.40, 0.60, 1.25, glass)
    g.add_box(-1.32, 2.08, 3.15, 0.12, 0.34, 0.16, chassis)
    g.add_box( 1.32, 2.08, 3.15, 0.12, 0.34, 0.16, chassis)
    # Bumper + grille + lights
    g.add_box(0, 0.76, 4.02, 2.42, 0.34, 0.20, chassis)
    g.add_box(0, 1.32, 4.06, 1.30, 0.46, 0.06, chassis)
    for sx in (-0.88, 0.88):
        g.add_box(sx, 1.12, 4.04, 0.28, 0.20, 0.08, head)
        g.add_box(sx, 0.82, -3.92, 0.26, 0.16, 0.08, tail)
    # Wooden cargo bed + arched canvas tarp + ribs
    g.add_box(0, 1.12, -1.25, 2.52, 0.32, 5.15, wood)
    g.add_box(0, 2.18, -1.25, 2.48, 1.85, 5.00, tarp)
    g.add_cylinder(0, 3.10, -1.25, 1.22, 1.22, 4.98, 12, tarp, 'z')
    for rz in (-3.2, -2.0, -0.8, 0.4):
        g.add_box(0, 2.18, rz, 2.54, 1.88, 0.10, wood)
    # 6 wheels
    for wx in (-1.15, 1.15):
        for wz in (-2.65, -1.15, 2.65):
            g.add_cylinder(wx, 0.52, wz, 0.52, 0.52, 0.34, 16, tire, 'x')
    return g.write(MODELS_DIR / "vehicles" / "cargo_truck.glb")


def build_train_car():
    g = GlbBuilder("train_car")
    body = g.add_material("rail_body", (0.16, 0.32, 0.50, 1.0), 0.35, 0.46)
    stripe = g.add_material("rail_stripe", (0.90, 0.78, 0.22, 1.0), 0.15, 0.42)
    roof = g.add_material("rail_roof", (0.34, 0.36, 0.38, 1.0), 0.48, 0.58)
    win = g.add_material("rail_win", (0.12, 0.18, 0.24, 1.0), 0.18, 0.12)
    bogie = g.add_material("bogie", (0.12, 0.12, 0.14, 1.0), 0.72, 0.68)
    gangway = g.add_material("gangway", (0.18, 0.18, 0.19, 1.0), 0.1, 0.90)

    g.add_box(0, 2.48, 0, 3.16, 2.92, 16.0, body)
    g.add_box(0, 1.88, 0, 3.20, 0.22, 16.04, stripe)
    g.add_box(0, 3.88, 0, 3.20, 0.14, 16.04, stripe)
    g.add_box(0, 4.04, 0, 3.08, 0.36, 15.85, roof)
    # Roof ventilators
    for vz in (-5.5, -2.8, 0.0, 2.8, 5.5):
        g.add_box(0, 4.30, vz, 0.75, 0.18, 0.95, roof)
    # Windows with recessed look & frames
    for wz in (-6.2, -4.4, -2.6, -0.8, 1.0, 2.8, 4.6, 6.2):
        g.add_box(0, 2.74, wz, 3.22, 0.88, 1.18, win)
    # Gangway vestibules & couplers at both ends
    for sz in (-8.25, 8.25):
        g.add_box(0, 2.35, sz, 1.65, 2.25, 0.55, gangway)
        g.add_box(0, 1.05, sz + (0.35 if sz > 0 else -0.35), 0.42, 0.28, 0.55, bogie)
        for bx in (-0.85, 0.85):
            g.add_cylinder(bx, 1.12, sz + (0.28 if sz > 0 else -0.28), 0.16, 0.16, 0.45, 10, bogie, 'z')
    # Underframe battery/air tanks
    g.add_box(0, 0.92, 0, 2.2, 0.56, 3.4, bogie)
    # Bogies & flanged steel wheelsets sitting flush at y=0
    for bz in (-5.4, 5.4):
        g.add_box(0, 0.72, bz, 2.55, 0.52, 2.8, bogie)
        for dz in (-0.85, 0.85):
            for wx in (-0.82, 0.82):
                g.add_cylinder(wx, 0.48, bz + dz, 0.48, 0.48, 0.18, 14, bogie, 'x')
    return g.write(MODELS_DIR / "vehicles" / "train_car.glb")


# ---------------------------------------------------------------------------
# Props & Nature (NO floating cube trees! Real organic blobs & crane trusses)
# ---------------------------------------------------------------------------
def build_street_lamp():
    g = GlbBuilder("street_lamp")
    conc = g.add_material("base_conc", (0.52, 0.52, 0.50, 1.0), 0.0, 0.90)
    metal = g.add_material("pole_metal", (0.22, 0.24, 0.27, 1.0), 0.80, 0.40)
    bulb = g.add_material("lamp_bulb", (1.0, 0.91, 0.66, 1.0), 0.0, 0.18, (1.0, 0.86, 0.52))
    g.add_cylinder(0, 0.22, 0, 0.26, 0.22, 0.44, 10, conc)
    g.add_cylinder(0, 0.72, 0, 0.18, 0.14, 0.60, 10, metal)
    g.add_cylinder(0, 3.70, 0, 0.09, 0.06, 5.60, 12, metal)
    g.add_beam((0, 6.22, 0), (0, 6.66, 0.98), 0.10, metal)
    g.add_box(0, 6.66, 1.12, 0.34, 0.14, 0.52, metal)
    g.add_box(0, 6.56, 1.12, 0.28, 0.08, 0.44, bulb)
    return g.write(MODELS_DIR / "props" / "street_lamp.glb")


def build_bus_stop():
    g = GlbBuilder("bus_stop")
    conc = g.add_material("curb", (0.58, 0.57, 0.55, 1.0), 0.0, 0.90)
    metal = g.add_material("frame", (0.20, 0.25, 0.30, 1.0), 0.78, 0.42)
    glass = g.add_material("glass", (0.58, 0.74, 0.80, 0.55), 0.15, 0.12)
    wood = g.add_material("bench_wood", (0.52, 0.34, 0.20, 1.0), 0.0, 0.82)
    sign = g.add_material("stop_sign", (0.14, 0.46, 0.78, 1.0), 0.1, 0.40)
    g.add_box(0, 0.08, 0, 4.9, 0.16, 2.3, conc)
    g.add_box(0, 2.58, 0, 4.6, 0.14, 2.05, metal)
    for px in (-2.12, 2.12):
        for pz in (-0.82, 0.82):
            g.add_box(px, 1.32, pz, 0.10, 2.52, 0.10, metal)
    g.add_box(0, 1.38, -0.82, 4.05, 1.98, 0.06, glass)
    g.add_box(-2.12, 1.38, 0, 0.06, 1.98, 1.54, glass)
    g.add_box(0, 0.56, -0.32, 2.8, 0.09, 0.46, wood)
    g.add_box(-1.05, 0.32, -0.32, 0.08, 0.44, 0.38, metal)
    g.add_box( 1.05, 0.32, -0.32, 0.08, 0.44, 0.38, metal)
    g.add_box(1.55, 1.48, -0.76, 0.52, 0.70, 0.05, sign)  # timetable
    g.add_cylinder(2.58, 1.65, 0.78, 0.05, 0.05, 3.1, 8, metal)
    g.add_box(2.58, 3.05, 0.78, 0.42, 0.55, 0.06, sign)
    g.add_box(0.0, 1.38, -0.82, 0.08, 1.98, 0.10, metal)             # glass center mullion
    g.add_cylinder(2.05, 0.52, -0.45, 0.24, 0.21, 0.76, 8, metal)    # roadside trash bin
    return g.write(MODELS_DIR / "props" / "bus_stop.glb")


def build_tree_pine():
    g = GlbBuilder("tree_pine")
    bark = g.add_material("bark", (0.31, 0.21, 0.14, 1.0), 0.0, 0.94)
    n1 = g.add_material("pine_dark", (0.13, 0.27, 0.15, 1.0), 0.0, 0.86)
    n2 = g.add_material("pine_mid", (0.17, 0.33, 0.18, 1.0), 0.0, 0.86)
    n3 = g.add_material("pine_tip", (0.21, 0.38, 0.21, 1.0), 0.0, 0.86)
    g.add_cylinder(0, 0.45, 0, 0.42, 0.30, 0.9, 8, bark)
    g.add_cylinder(0, 3.80, 0, 0.28, 0.10, 6.8, 8, bark)
    tiers = [
        (3.4, 2.55, 0.18, 2.4, n1),
        (4.8, 2.15, 0.14, 2.2, n2),
        (6.2, 1.72, 0.10, 2.0, n1),
        (7.4, 1.28, 0.06, 1.8, n2),
        (8.5, 0.84, 0.02, 1.5, n3),
    ]
    for cy, rb, rt, h, mat in tiers:
        g.add_cylinder(0, cy, 0, rb, rt, h, 11, mat)
    return g.write(MODELS_DIR / "props" / "tree_pine.glb")


def build_tree_oak():
    g = GlbBuilder("tree_oak")
    bark = g.add_material("bark", (0.34, 0.24, 0.17, 1.0), 0.0, 0.95)
    leaf1 = g.add_material("leaf_deep", (0.19, 0.35, 0.15, 1.0), 0.0, 0.88)
    leaf2 = g.add_material("leaf_mid", (0.25, 0.43, 0.19, 1.0), 0.0, 0.88)
    leaf3 = g.add_material("leaf_sun", (0.32, 0.50, 0.22, 1.0), 0.0, 0.86)
    # Tapered trunk + root flare + forked limbs
    g.add_cylinder(0, 0.45, 0, 0.58, 0.38, 0.9, 10, bark)
    g.add_cylinder(0, 2.25, 0, 0.36, 0.22, 3.4, 10, bark)
    g.add_beam((0, 3.1, 0), (1.15, 4.5, 0.75), 0.22, bark)
    g.add_beam((0, 3.2, 0), (-1.10, 4.6, -0.65), 0.22, bark)
    g.add_beam((0, 3.3, 0), (0.35, 4.9, -0.95), 0.18, bark)
    # Multi-lobed organic foliage crown (zero floating cubes!)
    g.add_sphere_blob(0.0, 5.2, 0.0, 2.35, 1.85, 2.20, 7, 10, leaf2, jitter=0.14, seed=11)
    g.add_sphere_blob(1.45, 4.85, 0.95, 1.60, 1.35, 1.50, 6, 9, leaf3, jitter=0.15, seed=22)
    g.add_sphere_blob(-1.35, 4.95, -0.80, 1.65, 1.35, 1.55, 6, 9, leaf1, jitter=0.15, seed=33)
    g.add_sphere_blob(0.45, 5.35, -1.25, 1.50, 1.25, 1.45, 6, 9, leaf2, jitter=0.14, seed=44)
    g.add_sphere_blob(-0.65, 5.15, 1.20, 1.45, 1.20, 1.40, 6, 9, leaf1, jitter=0.14, seed=55)
    g.add_sphere_blob(0.1, 6.45, 0.1, 1.55, 1.25, 1.50, 6, 9, leaf3, jitter=0.15, seed=66)
    return g.write(MODELS_DIR / "props" / "tree_oak.glb")


def build_bench():
    g = GlbBuilder("bench")
    wood = g.add_material("wood", (0.50, 0.32, 0.17, 1.0), 0.0, 0.82)
    iron = g.add_material("iron", (0.14, 0.15, 0.17, 1.0), 0.82, 0.42)
    # Multi-slat seat & angled backrest
    for sz in (-0.16, 0.0, 0.16):
        g.add_box(0, 0.46, sz, 2.15, 0.05, 0.12, wood)
    for sy, sz in [(0.68, -0.24), (0.82, -0.27), (0.96, -0.30)]:
        g.add_box(0, sy, sz, 2.15, 0.10, 0.05, wood)
    # Cast-iron legs + armrests
    for lx in (-0.88, 0.88):
        g.add_box(lx, 0.23, -0.18, 0.08, 0.46, 0.08, iron)
        g.add_box(lx, 0.23,  0.18, 0.08, 0.46, 0.08, iron)
        g.add_box(lx, 0.44,  0.00, 0.07, 0.06, 0.46, iron)
        g.add_box(lx, 0.72, -0.24, 0.07, 0.54, 0.07, iron)
        g.add_box(lx, 0.64,  0.00, 0.07, 0.05, 0.46, iron)
    return g.write(MODELS_DIR / "props" / "bench.glb")


def build_port_crane():
    g = GlbBuilder("port_crane")
    steel = g.add_material("crane_steel", (0.74, 0.34, 0.14, 1.0), 0.65, 0.46)
    dark = g.add_material("crane_dark", (0.18, 0.20, 0.23, 1.0), 0.75, 0.50)
    cab = g.add_material("crane_cab", (0.90, 0.90, 0.88, 1.0), 0.22, 0.42)
    yellow = g.add_material("crane_warn", (0.92, 0.72, 0.14, 1.0), 0.15, 0.48)
    cable = g.add_material("cable", (0.12, 0.12, 0.13, 1.0), 0.85, 0.35)

    # Twin A-frame gantry legs + cross bracing
    for lx in (-4.4, 4.4):
        g.add_box(lx, 0.55, 0, 1.1, 1.1, 7.6, dark)
        g.add_beam((lx, 1.0, -3.2), (lx, 15.6, -1.2), 0.72, steel)
        g.add_beam((lx, 1.0,  3.2), (lx, 15.6,  1.2), 0.72, steel)
        g.add_beam((lx, 6.0, -2.5), (lx, 6.0, 2.5), 0.45, steel)
        g.add_beam((lx, 11.0, -1.9), (lx, 11.0, 1.9), 0.45, steel)
        g.add_beam((lx, 6.0, -2.5), (lx, 11.0, 1.9), 0.30, steel)
        g.add_beam((lx, 6.0,  2.5), (lx, 11.0, -1.9), 0.30, steel)
    # Upper portal beam + machinery house + counterweight
    g.add_box(0, 15.8, 0, 10.6, 1.25, 3.8, steel)
    g.add_box(0, 17.6, -3.6, 4.2, 2.4, 4.4, cab)
    g.add_box(0, 17.4, -6.2, 4.4, 2.0, 1.8, yellow)
    # Boom truss + forestay cables
    g.add_box(0, 16.6, 4.8, 1.25, 0.85, 25.0, steel)
    g.add_box(0, 17.5, 4.8, 0.85, 0.35, 24.5, steel)
    for tz in (-4.0, 0.0, 4.0, 8.0, 12.0, 16.0):
        g.add_beam((-0.55, 16.6, tz), (0.55, 17.5, tz + 2.0), 0.16, dark)
    g.add_box(0, 21.8, -1.4, 1.4, 9.6, 1.4, dark)
    g.add_beam((0, 26.2, -1.4), (0, 17.5, 15.5), 0.16, cable)
    g.add_beam((0, 26.2, -1.4), (0, 18.0, -6.2), 0.18, cable)
    # Operator cab + trolley + hanging container spreader
    g.add_box(2.15, 15.6, 4.6, 2.1, 2.3, 2.4, cab)
    g.add_box(0, 15.8, 11.5, 2.2, 0.65, 2.2, dark)
    g.add_beam((-0.7, 15.5, 11.5), (-0.7, 9.2, 11.5), 0.09, cable)
    g.add_beam(( 0.7, 15.5, 11.5), ( 0.7, 9.2, 11.5), 0.09, cable)
    g.add_box(0, 9.0, 11.5, 2.6, 0.55, 5.2, yellow)
    return g.write(MODELS_DIR / "props" / "port_crane.glb")


# ---------------------------------------------------------------------------
# Buildings (balconies, entrance canopies, roof parapets, AC units, frames)
# ---------------------------------------------------------------------------
def build_panel_house():
    g = GlbBuilder("panel_house")
    conc = g.add_material("concrete", (0.66, 0.65, 0.62, 1.0), 0.0, 0.88)
    trim = g.add_material("trim", (0.48, 0.49, 0.48, 1.0), 0.0, 0.85)
    balc = g.add_material("balcony", (0.76, 0.76, 0.72, 1.0), 0.0, 0.84)
    win = g.add_material("window", (0.14, 0.21, 0.28, 1.0), 0.22, 0.14)
    roof = g.add_material("roof", (0.28, 0.29, 0.30, 1.0), 0.0, 0.92)
    door = g.add_material("entry", (0.24, 0.28, 0.30, 1.0), 0.3, 0.65)

    g.add_box(0, 9.0, 0, 24.0, 18.0, 10.0, conc)
    g.add_box(0, 0.85, 0, 24.3, 1.7, 10.3, trim)   # foundation plinth
    # Roof parapet + elevator penthouse + AC/vent blocks
    g.add_box(0, 18.25, 0, 24.4, 0.55, 10.4, roof)
    g.add_box(0, 18.70, 5.05, 24.4, 0.45, 0.35, trim)
    g.add_box(0, 18.70, -5.05, 24.4, 0.45, 0.35, trim)
    g.add_box(-5.5, 19.35, -0.5, 4.2, 2.0, 3.6, trim)
    g.add_box( 5.5, 19.35, -0.5, 4.2, 2.0, 3.6, trim)
    # Two entrance canopies & doors (front +Z)
    for ex in (-6.0, 6.0):
        g.add_box(ex, 1.25, 5.08, 1.8, 2.5, 0.18, door)
        g.add_box(ex, 2.75, 5.85, 3.2, 0.22, 1.85, trim)
    # Windows + sills + balconies on floors 2..5
    for f in range(5):
        y = 3.2 + f * 3.1
        for x in (-9.0, -5.4, -1.8, 1.8, 5.4, 9.0):
            for sgn in (1.0, -1.0):
                g.add_box(x, y, sgn * 5.04, 1.65, 1.42, 0.10, win)
                g.add_box(x, y - 0.74, sgn * 5.10, 1.80, 0.10, 0.16, trim)
            # Add realistic Soviet-style protruding balconies on alternating columns
            if f >= 1 and x in (-5.4, 1.8, 9.0):
                g.add_box(x, y - 0.78, 5.58, 2.85, 0.16, 1.15, trim)
                g.add_box(x, y - 0.22, 6.10, 2.85, 0.96, 0.14, balc)
                g.add_box(x - 1.36, y - 0.22, 5.58, 0.14, 0.96, 1.15, balc)
                g.add_box(x + 1.36, y - 0.22, 5.58, 0.14, 0.96, 1.15, balc)
        # Side end-wall stairwell windows
        for sgn in (-1.0, 1.0):
            g.add_box(sgn * 12.04, y, -1.8, 0.10, 1.4, 1.4, win)
            g.add_box(sgn * 12.04, y,  1.8, 0.10, 1.4, 1.4, win)
    return g.write(MODELS_DIR / "buildings" / "panel_house.glb")


def build_private_house():
    g = GlbBuilder("private_house")
    plinth = g.add_material("plinth", (0.46, 0.44, 0.42, 1.0), 0.0, 0.92)
    wall = g.add_material("plaster", (0.80, 0.76, 0.68, 1.0), 0.0, 0.90)
    roof = g.add_material("slate", (0.46, 0.23, 0.19, 1.0), 0.0, 0.84)
    trim = g.add_material("trim", (0.90, 0.88, 0.84, 1.0), 0.0, 0.78)
    win = g.add_material("window", (0.14, 0.22, 0.27, 1.0), 0.14, 0.16)
    door = g.add_material("door", (0.34, 0.21, 0.13, 1.0), 0.0, 0.82)

    g.add_box(0, 0.30, 0, 9.1, 0.60, 7.5, plinth)
    g.add_box(0, 2.50, 0, 8.8, 3.80, 7.2, wall)
    g.add_gable_roof(0, 4.40, 0, 9.8, 8.2, 2.7, roof)
    # Porch steps & canopy
    g.add_box(0, 0.25, 4.15, 2.6, 0.50, 1.35, plinth)
    g.add_box(0, 2.70, 4.25, 2.8, 0.14, 1.45, roof)
    g.add_box(0, 1.55, 3.63, 1.15, 2.15, 0.10, door)
    # Front & back windows with white frames/sills
    for sx in (-2.55, 2.55):
        for sgn in (1.0, -1.0):
            g.add_box(sx, 2.40, sgn * 3.63, 1.40, 1.25, 0.08, trim)
            g.add_box(sx, 2.40, sgn * 3.66, 1.20, 1.05, 0.06, win)
    # Side windows
    for sgn in (-1.0, 1.0):
        g.add_box(sgn * 4.43, 2.40, 0.0, 0.08, 1.25, 1.45, trim)
        g.add_box(sgn * 4.46, 2.40, 0.0, 0.06, 1.05, 1.25, win)
    # Porch railing posts, step, window mullions, eaves fascia, rain downspout
    for px in (-1.22, 1.22):
        g.add_box(px, 1.60, 4.78, 0.12, 2.20, 0.12, trim)
    g.add_box(0, 0.10, 4.92, 2.1, 0.20, 0.42, plinth)
    for sx in (-2.55, 2.55):
        for sgn in (1.0, -1.0):
            g.add_box(sx, 2.40, sgn * 3.69, 0.06, 1.05, 0.04, trim)  # vertical mullion
            g.add_box(sx, 2.40, sgn * 3.69, 1.20, 0.06, 0.04, trim)  # horizontal mullion
            g.add_box(sx, 1.76, sgn * 3.70, 1.48, 0.10, 0.18, trim)  # windowsill
    g.add_box(4.48, 2.20, 3.55, 0.10, 4.30, 0.10, plinth)            # rain downspout
    g.add_box(0, 4.32,  4.08, 9.85, 0.16, 0.10, trim)                # front eave fascia
    g.add_box(0, 4.32, -4.08, 9.85, 0.16, 0.10, trim)                # rear eave fascia
    # Brick chimney with cap
    g.add_box(1.9, 5.95, -1.2, 0.86, 2.25, 0.86, roof)
    g.add_box(1.9, 7.12, -1.2, 1.05, 0.14, 1.05, plinth)
    return g.write(MODELS_DIR / "buildings" / "private_house.glb")


def build_shop():
    g = GlbBuilder("shop")
    wall = g.add_material("shop_wall", (0.76, 0.73, 0.68, 1.0), 0.0, 0.86)
    sign = g.add_material("shop_sign", (0.14, 0.44, 0.70, 1.0), 0.15, 0.40, (0.08, 0.22, 0.36))
    awning = g.add_material("awning", (0.18, 0.48, 0.74, 1.0), 0.0, 0.72)
    glass = g.add_material("shop_glass", (0.18, 0.28, 0.35, 1.0), 0.28, 0.10)
    roof = g.add_material("shop_roof", (0.30, 0.31, 0.33, 1.0), 0.0, 0.90)
    trim = g.add_material("trim", (0.52, 0.52, 0.50, 1.0), 0.0, 0.85)

    g.add_box(0, 2.8, 0, 14.0, 5.6, 10.0, wall)
    g.add_box(0, 5.8, 0, 14.4, 0.42, 10.4, roof)
    g.add_box(0, 6.22, 4.98, 14.4, 0.42, 0.32, trim)
    g.add_box(0, 4.80, 5.16, 13.8, 1.15, 0.34, sign)
    # Central entrance door + canopy awning + flanking display windows
    g.add_box(0, 1.45, 5.04, 2.0, 2.9, 0.10, glass)
    g.add_box(0, 3.22, 5.75, 13.4, 0.18, 1.55, awning)
    g.add_box(-4.2, 2.05, 5.04, 4.4, 2.6, 0.08, glass)
    g.add_box( 4.2, 2.05, 5.04, 4.4, 2.6, 0.08, glass)
    # Doorway frame, awning brackets, side display windows, rear service door, bollards
    g.add_box(-1.05, 1.48, 5.08, 0.14, 2.96, 0.14, trim)
    g.add_box( 1.05, 1.48, 5.08, 0.14, 2.96, 0.14, trim)
    g.add_box(0.0, 2.98, 5.08, 2.24, 0.14, 0.14, trim)
    for ax in (-5.6, -2.8, 2.8, 5.6):
        g.add_box(ax, 2.88, 5.38, 0.12, 0.72, 0.12, trim)            # awning bracket
    for sgn in (-1.0, 1.0):
        g.add_box(sgn * 7.04, 2.15, 1.2, 0.08, 2.2, 3.6, glass)      # side window
        g.add_box(sgn * 7.06, 2.15, 1.2, 0.05, 2.2, 0.08, trim)      # side mullion
        g.add_box(sgn * 2.4, 0.48, 6.25, 0.16, 0.96, 0.16, trim)     # entry bollard
    g.add_box(-2.2, 1.15, -5.04, 1.1, 2.2, 0.10, trim)               # rear service door
    # Roof AC units
    g.add_box(-3.8, 6.38, -2.0, 1.4, 0.85, 1.1, trim)
    g.add_box( 2.8, 6.38, -1.6, 1.4, 0.85, 1.1, trim)
    return g.write(MODELS_DIR / "buildings" / "shop.glb")


def build_school():
    g = GlbBuilder("school")
    brick = g.add_material("school_brick", (0.68, 0.54, 0.42, 1.0), 0.0, 0.88)
    trim = g.add_material("school_trim", (0.88, 0.86, 0.80, 1.0), 0.0, 0.82)
    win = g.add_material("school_win", (0.14, 0.21, 0.28, 1.0), 0.18, 0.16)
    roof = g.add_material("school_roof", (0.31, 0.34, 0.38, 1.0), 0.0, 0.88)
    door = g.add_material("door", (0.28, 0.22, 0.18, 1.0), 0.0, 0.80)

    g.add_box(0, 6.0, 0, 28.0, 12.0, 12.0, brick)
    g.add_box(0, 12.22, 0, 28.8, 0.48, 12.8, roof)
    g.add_box(0, 12.66, 0, 29.0, 0.32, 13.0, trim)  # cornice
    # Columned entrance portico & steps
    g.add_box(0, 0.28, 7.6, 8.8, 0.56, 3.4, trim)
    g.add_box(0, 4.95, 7.4, 8.6, 0.55, 3.2, trim)
    for cx in (-3.6, -1.2, 1.2, 3.6):
        g.add_cylinder(cx, 2.75, 8.5, 0.26, 0.24, 4.4, 10, trim)
    g.add_box(0, 1.75, 6.05, 3.0, 2.8, 0.16, door)
    # Windows with sills on all 4 walls
    for f in range(3):
        y = 2.6 + f * 3.4
        for x in range(-11, 12, 3):
            for sgn in (1.0, -1.0):
                g.add_box(float(x), y, sgn * 6.04, 1.85, 1.65, 0.08, win)
                g.add_box(float(x), y - 0.86, sgn * 6.10, 2.0, 0.10, 0.16, trim)
        for sgn in (-1.0, 1.0):
            for wz in (-3.4, 0.0, 3.4):
                g.add_box(sgn * 14.04, y, wz, 0.08, 1.65, 1.75, win)
    return g.write(MODELS_DIR / "buildings" / "school.glb")


def build_hospital():
    g = GlbBuilder("hospital")
    white = g.add_material("hosp_white", (0.87, 0.89, 0.90, 1.0), 0.0, 0.82)
    trim = g.add_material("hosp_trim", (0.62, 0.68, 0.72, 1.0), 0.0, 0.84)
    red = g.add_material("hosp_cross", (0.84, 0.14, 0.14, 1.0), 0.0, 0.50, (0.35, 0.03, 0.03))
    win = g.add_material("hosp_win", (0.16, 0.25, 0.34, 1.0), 0.22, 0.12)
    roof = g.add_material("hosp_roof", (0.35, 0.38, 0.42, 1.0), 0.0, 0.88)

    g.add_box(0, 7.5, 0, 26.0, 15.0, 13.0, white)
    g.add_box(0, 15.22, 0, 26.6, 0.48, 13.6, roof)
    g.add_box(0, 16.35, -1.8, 7.5, 1.85, 5.2, trim)  # roof mechanical penthouse
    # Ambulance canopy / portico
    g.add_box(0, 3.85, 8.6, 9.4, 0.42, 4.4, trim)
    g.add_box(-4.2, 1.9, 10.4, 0.42, 3.8, 0.42, trim)
    g.add_box( 4.2, 1.9, 10.4, 0.42, 3.8, 0.42, trim)
    g.add_box(0, 1.65, 6.55, 4.6, 3.1, 0.16, win)
    # Red cross emblem
    g.add_box(0, 12.8, 6.58, 0.78, 2.55, 0.14, red)
    g.add_box(0, 12.8, 6.58, 2.55, 0.78, 0.14, red)
    # Windows + sills on all 4 facades
    for f in range(4):
        y = 2.5 + f * 3.2
        for x in (-9.6, -6.4, -3.2, 0.0, 3.2, 6.4, 9.6):
            for sgn in (1.0, -1.0):
                g.add_box(x, y, sgn * 6.54, 1.92, 1.44, 0.08, win)
                g.add_box(x, y - 0.76, sgn * 6.60, 2.05, 0.10, 0.16, trim)
        for sgn in (-1.0, 1.0):
            for wz in (-3.6, 0.0, 3.6):
                g.add_box(sgn * 13.04, y, wz, 0.08, 1.44, 1.85, win)
    return g.write(MODELS_DIR / "buildings" / "hospital.glb")


# ---------------------------------------------------------------------------
# Upgraded 512x512 seamless PBR texture sets (albedo + normal + roughness)
# ---------------------------------------------------------------------------
def height_to_normal(height_img: Image.Image, strength: float = 2.4) -> Image.Image:
    w, h = height_img.size
    hpix = height_img.load()
    norm = Image.new("RGB", (w, h))
    npix = norm.load()
    for y in range(h):
        ym = (y - 1) % h
        yp = (y + 1) % h
        for x in range(w):
            xm = (x - 1) % w
            xp = (x + 1) % w
            dx = (hpix[xp, y] - hpix[xm, y]) * strength / 255.0
            dy = (hpix[x, yp] - hpix[x, ym]) * strength / 255.0
            nx, ny, nz = -dx, -dy, 1.0
            l = math.sqrt(nx*nx + ny*ny + nz*nz)
            npix[x, y] = (
                int((nx / l * 0.5 + 0.5) * 255),
                int((ny / l * 0.5 + 0.5) * 255),
                int((nz / l * 0.5 + 0.5) * 255),
            )
    return norm


def make_noise_layer(size: int, seed: int, scale: int = 8) -> Image.Image:
    rng = random.Random(seed)
    small = size // scale
    img = Image.new("L", (small, small))
    px = img.load()
    for y in range(small):
        for x in range(small):
            px[x, y] = rng.randint(0, 255)
    return img.resize((size, size), Image.BICUBIC)


def generate_pbr_set(name: str, base_rgb, pattern: str, seed: int):
    size = 512
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    rng = random.Random(seed)
    n1 = make_noise_layer(size, seed, 8)
    n2 = make_noise_layer(size, seed + 17, 2)
    alb = Image.new("RGB", (size, size), base_rgb)
    hgt = Image.new("L", (size, size), 128)
    rgh = Image.new("L", (size, size), 210)
    ad = ImageDraw.Draw(alb)
    hd = ImageDraw.Draw(hgt)
    rd = ImageDraw.Draw(rgh)

    if pattern == "concrete_panel":
        for py in range(4):
            for px in range(4):
                x0, y0 = px * 128, py * 128
                dv = rng.randint(-12, 12)
                c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                ad.rectangle([x0 + 3, y0 + 3, x0 + 125, y0 + 125], fill=c)
                hd.rectangle([x0 + 3, y0 + 3, x0 + 125, y0 + 125], fill=136 + dv // 2)
        for p in range(0, size, 128):
            ad.line([(0, p), (size, p)], fill=(86, 86, 82), width=5)
            ad.line([(p, 0), (p, size)], fill=(86, 86, 82), width=5)
            hd.line([(0, p), (size, p)], fill=48, width=5)
            hd.line([(p, 0), (p, size)], fill=48, width=5)
            rd.line([(0, p), (size, p)], fill=244, width=5)
    elif pattern == "brick_wall":
        for row in range(16):
            y0 = row * 32
            off = 32 if (row % 2) else 0
            for col in range(-1, 9):
                x0 = col * 64 + off
                dv = rng.randint(-18, 16)
                bc = (
                    max(0, min(255, base_rgb[0] + dv)),
                    max(0, min(255, base_rgb[1] + dv // 2)),
                    max(0, min(255, base_rgb[2] + dv // 3)),
                )
                ad.rectangle([x0 + 2, y0 + 2, x0 + 60, y0 + 28], fill=bc, outline=(104, 94, 82), width=2)
                hd.rectangle([x0 + 2, y0 + 2, x0 + 60, y0 + 28], fill=168 + dv // 4, outline=62, width=2)
                rd.rectangle([x0 + 2, y0 + 2, x0 + 60, y0 + 28], fill=202)
    elif pattern == "asphalt_road":
        # Subtle darker tire-wear tracks + center dashed lane lines + aggregate speckle
        for tx in (110, 175, 336, 402):
            ad.rectangle([tx - 18, 0, tx + 18, size], fill=(52, 54, 58))
            rd.rectangle([tx - 18, 0, tx + 18, size], fill=172)
        for y in range(0, size, 96):
            ad.rectangle([252, y, 258, y + 52], fill=(228, 222, 198))
            rd.rectangle([252, y, 258, y + 52], fill=158)
        for _ in range(1200):
            x, y = rng.randint(0, size - 1), rng.randint(0, size - 1)
            v = rng.randint(44, 86)
            ad.point((x, y), fill=(v, v + 1, v + 3))
            hd.point((x, y), fill=rng.randint(105, 165))
    elif pattern == "sidewalk_tile":
        for py in range(8):
            for px in range(8):
                x0, y0 = px * 64, py * 64
                dv = rng.randint(-10, 10)
                c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                ad.rectangle([x0 + 2, y0 + 2, x0 + 62, y0 + 62], fill=c)
                hd.rectangle([x0 + 2, y0 + 2, x0 + 62, y0 + 62], fill=142)
        for p in range(0, size, 64):
            ad.line([(0, p), (size, p)], fill=(112, 110, 104), width=3)
            ad.line([(p, 0), (p, size)], fill=(112, 110, 104), width=3)
            hd.line([(0, p), (size, p)], fill=62, width=3)
            hd.line([(p, 0), (p, size)], fill=62, width=3)
    elif pattern == "roof_slate":
        for y in range(0, size, 32):
            dv = rng.randint(-6, 6)
            c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
            ad.rectangle([0, y, size, y + 29], fill=c)
            ad.line([(0, y), (size, y)], fill=(62, 36, 30), width=3)
            hd.line([(0, y), (size, y)], fill=72, width=3)
    elif pattern == "grass":
        # Real layered grass blades + clover/soil mottling
        for _ in range(3600):
            x, y = rng.randint(0, size - 1), rng.randint(0, size - 1)
            dx = rng.randint(-3, 3)
            dy = rng.randint(-11, -5)
            g_col = (
                rng.randint(66, 116),
                rng.randint(96, 148),
                rng.randint(46, 82),
            )
            ad.line([(x, y), (x + dx, y + dy)], fill=g_col, width=1)
            hd.line([(x, y), (x + dx, y + dy)], fill=rng.randint(135, 195), width=1)
            rd.point((x, y), fill=rng.randint(205, 240))
    elif pattern == "plaster":
        # Stucco trowel relief & subtle vertical weathering
        for _ in range(650):
            x, y = rng.randint(0, size - 1), rng.randint(0, size - 1)
            r = rng.randint(6, 22)
            dv = rng.randint(-12, 12)
            c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
            ad.ellipse([x - r, y - r, x + r, y + r], fill=c)
            hd.ellipse([x - r, y - r, x + r, y + r], fill=128 + dv * 2)
    elif pattern == "metal_industrial":
        for x in range(0, size, 24):
            ad.line([(x, 0), (x, size)], fill=(82, 88, 94), width=3)
            ad.line([(x + 8, 0), (x + 8, size)], fill=(144, 150, 156), width=2)
            hd.line([(x, 0), (x, size)], fill=192, width=6)
            rd.line([(x, 0), (x, size)], fill=112, width=4)

    apx, n1p, n2p, hpx = alb.load(), n1.load(), n2.load(), hgt.load()
    for y in range(size):
        for x in range(size):
            dv = int(((n1p[x, y] - 128) * 0.14) + ((n2p[x, y] - 128) * 0.08))
            r, g, b = apx[x, y]
            apx[x, y] = (
                max(0, min(255, r + dv)),
                max(0, min(255, g + dv)),
                max(0, min(255, b + dv)),
            )
            hpx[x, y] = max(0, min(255, hpx[x, y] + dv // 2))

    norm = height_to_normal(hgt.filter(ImageFilter.GaussianBlur(0.6)), 2.2)
    alb.save(TEX_DIR / f"{name}_albedo.png")
    norm.save(TEX_DIR / f"{name}_normal.png")
    rgh.save(TEX_DIR / f"{name}_roughness.png")
    return f"{name}: albedo/normal/roughness (512x512)"


def main():
    builders = [
        build_sedan, build_city_bus, build_cargo_truck, build_train_car,
        build_street_lamp, build_bus_stop, build_tree_pine, build_tree_oak,
        build_bench, build_port_crane,
        build_panel_house, build_private_house, build_shop, build_school, build_hospital,
    ]
    model_stats = [fn() for fn in builders]

    tex_specs = [
        ("concrete_panel", (166, 166, 158), "concrete_panel", 11),
        ("brick_wall", (168, 122, 92), "brick_wall", 23),
        ("asphalt_road", (62, 64, 68), "asphalt_road", 37),
        ("sidewalk_tile", (176, 174, 168), "sidewalk_tile", 49),
        ("roof_slate", (118, 64, 54), "roof_slate", 61),
        ("grass_field", (92, 118, 68), "grass", 73),
        ("plaster_wall", (198, 190, 174), "plaster", 89),
        ("metal_industrial", (128, 134, 140), "metal_industrial", 101),
    ]
    tex_stats = [generate_pbr_set(*s) for s in tex_specs]

    manifest = {
        "version": "2.0",
        "models": model_stats,
        "textures": tex_stats,
    }
    MODELS_DIR.mkdir(parents=True, exist_ok=True)
    with open(MODELS_DIR / "manifest.json", "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2, ensure_ascii=False)

    print(f"Generated {len(model_stats)} upgraded GLB models and {len(tex_stats)*3} PBR textures:")
    for m in model_stats:
        print(f"  {m['file']}: {m['bytes']} B, {m['verts']} verts, {m['tris']} tris")


if __name__ == "__main__":
    main()
