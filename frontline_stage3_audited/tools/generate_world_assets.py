#!/usr/bin/env python3
"""
Generate real binary glTF 2.0 (.glb) world models and 512x512 seamless PBR textures
(albedo, normal, roughness) for Frontline Stage 3 regions (Berdyansk, Kharkiv, Donetsk).

Requires only Python stdlib + Pillow (PIL).
"""
import json
import math
import os
import random
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
MODELS_DIR = ROOT / "assets" / "models" / "world"
TEX_DIR = ROOT / "assets" / "textures" / "world"


# ---------------------------------------------------------------------------
# Minimal glTF 2.0 Binary (.glb) builder with positions, normals, UVs, PBR
# ---------------------------------------------------------------------------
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
        # Caps
        for cap_i, (r, y_off, sign) in enumerate([(r_bot, -hy, -1), (r_top, hy, 1)]):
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

    def add_gable_roof(self, cx, base_y, cz, w, d, ridge_h, mat_idx: int):
        hw, hd = w * 0.5, d * 0.5
        # Left slope, right slope, front/back gables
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
            "asset": {"version": "2.0", "generator": "Frontline World Asset Generator v1.0"},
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
# Build real world .glb models
# ---------------------------------------------------------------------------
def build_sedan():
    g = GlbBuilder("sedan")
    body = g.add_material("car_paint", (0.24, 0.34, 0.46, 1.0), 0.55, 0.32)
    glass = g.add_material("glass", (0.12, 0.17, 0.22, 1.0), 0.1, 0.1)
    tire = g.add_material("tire", (0.09, 0.09, 0.10, 1.0), 0.0, 0.92)
    rim = g.add_material("rim", (0.72, 0.74, 0.76, 1.0), 0.85, 0.28)
    head = g.add_material("headlight", (1.0, 0.96, 0.82, 1.0), 0.0, 0.2, (0.9, 0.85, 0.6))
    tail = g.add_material("taillight", (0.85, 0.12, 0.10, 1.0), 0.0, 0.25, (0.7, 0.05, 0.05))
    g.add_box(0, 0.62, 0, 1.85, 0.62, 4.35, body)
    g.add_box(0, 1.18, -0.22, 1.60, 0.54, 2.15, body)
    g.add_box(0, 1.17, -0.22, 1.62, 0.38, 1.92, glass)
    g.add_box(0, 0.42, 2.20, 1.82, 0.24, 0.18, tire)
    g.add_box(0, 0.42, -2.20, 1.82, 0.24, 0.18, tire)
    g.add_box(-0.62, 0.68, 2.18, 0.34, 0.16, 0.06, head)
    g.add_box(0.62, 0.68, 2.18, 0.34, 0.16, 0.06, head)
    g.add_box(-0.62, 0.68, -2.18, 0.34, 0.15, 0.06, tail)
    g.add_box(0.62, 0.68, -2.18, 0.34, 0.15, 0.06, tail)
    for wx in (-0.90, 0.90):
        for wz in (-1.35, 1.35):
            g.add_cylinder(wx, 0.34, wz, 0.34, 0.34, 0.24, 14, tire, 'x')
            g.add_cylinder(wx + (0.04 if wx > 0 else -0.04), 0.34, wz, 0.18, 0.18, 0.20, 10, rim, 'x')
    return g.write(MODELS_DIR / "vehicles" / "sedan.glb")


def build_city_bus():
    g = GlbBuilder("city_bus")
    yellow = g.add_material("bus_body", (0.86, 0.66, 0.16, 1.0), 0.25, 0.42)
    stripe = g.add_material("bus_stripe", (0.14, 0.32, 0.56, 1.0), 0.2, 0.45)
    glass = g.add_material("bus_glass", (0.10, 0.14, 0.19, 1.0), 0.1, 0.12)
    tire = g.add_material("tire", (0.08, 0.08, 0.09, 1.0), 0.0, 0.92)
    roof = g.add_material("roof", (0.88, 0.88, 0.86, 1.0), 0.15, 0.65)
    head = g.add_material("headlight", (1.0, 0.96, 0.82, 1.0), 0.0, 0.2, (0.9, 0.85, 0.6))
    g.add_box(0, 1.65, 0, 2.55, 2.45, 9.6, yellow)
    g.add_box(0, 0.88, 0, 2.58, 0.42, 9.62, stripe)
    g.add_box(0, 2.02, 0, 2.58, 0.92, 8.8, glass)
    g.add_box(0, 2.92, 0, 2.46, 0.14, 9.4, roof)
    g.add_box(0, 3.12, -1.2, 1.4, 0.28, 2.1, roof) # AC unit
    g.add_box(-0.9, 0.82, 4.82, 0.36, 0.2, 0.08, head)
    g.add_box(0.9, 0.82, 4.82, 0.36, 0.2, 0.08, head)
    for wx in (-1.22, 1.22):
        for wz in (-3.1, 2.9):
            g.add_cylinder(wx, 0.48, wz, 0.48, 0.48, 0.32, 14, tire, 'x')
    return g.write(MODELS_DIR / "vehicles" / "city_bus.glb")


def build_cargo_truck():
    g = GlbBuilder("cargo_truck")
    cab = g.add_material("cab_paint", (0.30, 0.37, 0.27, 1.0), 0.25, 0.58)
    tarp = g.add_material("cargo_tarp", (0.36, 0.34, 0.26, 1.0), 0.0, 0.88)
    chassis = g.add_material("chassis", (0.14, 0.14, 0.15, 1.0), 0.55, 0.65)
    glass = g.add_material("glass", (0.10, 0.15, 0.18, 1.0), 0.1, 0.12)
    tire = g.add_material("tire", (0.08, 0.08, 0.09, 1.0), 0.0, 0.94)
    g.add_box(0, 0.78, 0, 2.35, 0.42, 7.6, chassis)
    g.add_box(0, 1.85, 2.55, 2.38, 1.75, 2.25, cab)
    g.add_box(0, 2.15, 3.68, 2.02, 0.66, 0.08, glass)
    g.add_box(0, 2.28, -1.25, 2.48, 2.55, 4.95, tarp)
    for wx in (-1.15, 1.15):
        for wz in (-2.6, -1.2, 2.55):
            g.add_cylinder(wx, 0.52, wz, 0.52, 0.52, 0.34, 14, tire, 'x')
    return g.write(MODELS_DIR / "vehicles" / "cargo_truck.glb")


def build_train_car():
    g = GlbBuilder("train_car")
    body = g.add_material("rail_body", (0.18, 0.32, 0.48, 1.0), 0.35, 0.48)
    stripe = g.add_material("rail_stripe", (0.86, 0.78, 0.24, 1.0), 0.15, 0.45)
    roof = g.add_material("rail_roof", (0.34, 0.35, 0.37, 1.0), 0.45, 0.60)
    win = g.add_material("rail_win", (0.14, 0.18, 0.22, 1.0), 0.1, 0.15)
    bogie = g.add_material("bogie", (0.12, 0.12, 0.13, 1.0), 0.7, 0.72)
    g.add_box(0, 2.45, 0, 3.15, 2.95, 16.0, body)
    g.add_box(0, 1.92, 0, 3.18, 0.22, 16.02, stripe)
    g.add_box(0, 4.02, 0, 3.05, 0.34, 15.8, roof)
    for wz in (-6.0, -4.0, -2.0, 0.0, 2.0, 4.0, 6.0):
        g.add_box(0, 2.75, wz, 3.20, 0.85, 1.15, win)
    g.add_box(0, 0.75, -5.2, 2.4, 0.55, 2.6, bogie)
    g.add_box(0, 0.75, 5.2, 2.4, 0.55, 2.6, bogie)
    return g.write(MODELS_DIR / "vehicles" / "train_car.glb")


def build_street_lamp():
    g = GlbBuilder("street_lamp")
    metal = g.add_material("pole_metal", (0.24, 0.26, 0.28, 1.0), 0.78, 0.42)
    bulb = g.add_material("lamp_bulb", (1.0, 0.90, 0.64, 1.0), 0.0, 0.2, (1.0, 0.86, 0.50))
    g.add_cylinder(0, 0.35, 0, 0.18, 0.14, 0.7, 10, metal)
    g.add_cylinder(0, 3.6, 0, 0.08, 0.06, 6.2, 10, metal)
    g.add_box(0, 6.65, 0.55, 0.12, 0.12, 1.35, metal)
    g.add_box(0, 6.56, 1.12, 0.28, 0.10, 0.42, bulb)
    return g.write(MODELS_DIR / "props" / "street_lamp.glb")


def build_bus_stop():
    g = GlbBuilder("bus_stop")
    metal = g.add_material("frame", (0.22, 0.26, 0.30, 1.0), 0.75, 0.45)
    glass = g.add_material("glass", (0.58, 0.72, 0.78, 0.55), 0.1, 0.15)
    wood = g.add_material("bench_wood", (0.52, 0.34, 0.20, 1.0), 0.0, 0.82)
    g.add_box(0, 2.55, 0, 4.4, 0.14, 1.9, metal)
    g.add_box(-2.05, 1.25, -0.78, 0.10, 2.5, 0.10, metal)
    g.add_box(2.05, 1.25, -0.78, 0.10, 2.5, 0.10, metal)
    g.add_box(-2.05, 1.25, 0.78, 0.10, 2.5, 0.10, metal)
    g.add_box(2.05, 1.25, 0.78, 0.10, 2.5, 0.10, metal)
    g.add_box(0, 1.35, -0.78, 3.9, 1.95, 0.06, glass)
    g.add_box(0, 0.52, -0.25, 2.6, 0.10, 0.48, wood)
    return g.write(MODELS_DIR / "props" / "bus_stop.glb")


def build_tree_pine():
    g = GlbBuilder("tree_pine")
    bark = g.add_material("bark", (0.30, 0.21, 0.14, 1.0), 0.0, 0.94)
    needle1 = g.add_material("pine_dark", (0.14, 0.28, 0.16, 1.0), 0.0, 0.86)
    needle2 = g.add_material("pine_mid", (0.18, 0.34, 0.19, 1.0), 0.0, 0.86)
    g.add_cylinder(0, 2.2, 0, 0.30, 0.18, 4.4, 8, bark)
    g.add_cylinder(0, 4.0, 0, 2.35, 0.15, 3.2, 9, needle1)
    g.add_cylinder(0, 6.0, 0, 1.85, 0.10, 2.8, 9, needle2)
    g.add_cylinder(0, 7.8, 0, 1.25, 0.04, 2.3, 9, needle1)
    return g.write(MODELS_DIR / "props" / "tree_pine.glb")


def build_tree_oak():
    g = GlbBuilder("tree_oak")
    bark = g.add_material("bark", (0.34, 0.25, 0.18, 1.0), 0.0, 0.95)
    leaf1 = g.add_material("leaf_main", (0.24, 0.40, 0.18, 1.0), 0.0, 0.88)
    leaf2 = g.add_material("leaf_top", (0.30, 0.48, 0.22, 1.0), 0.0, 0.88)
    g.add_cylinder(0, 1.9, 0, 0.38, 0.26, 3.8, 9, bark)
    g.add_box(0, 4.6, 0, 3.2, 2.4, 3.0, leaf1)
    g.add_box(1.1, 4.9, 0.8, 2.1, 1.9, 2.1, leaf2)
    g.add_box(-1.0, 4.8, -0.7, 2.0, 1.8, 2.0, leaf1)
    g.add_box(0, 6.2, 0, 2.1, 1.6, 2.0, leaf2)
    return g.write(MODELS_DIR / "props" / "tree_oak.glb")


def build_bench():
    g = GlbBuilder("bench")
    wood = g.add_material("wood", (0.50, 0.33, 0.18, 1.0), 0.0, 0.82)
    iron = g.add_material("iron", (0.16, 0.16, 0.18, 1.0), 0.8, 0.45)
    g.add_box(0, 0.46, 0, 2.1, 0.08, 0.50, wood)
    g.add_box(0, 0.82, -0.22, 2.1, 0.36, 0.07, wood)
    g.add_box(-0.85, 0.24, 0, 0.10, 0.48, 0.46, iron)
    g.add_box(0.85, 0.24, 0, 0.10, 0.48, 0.46, iron)
    return g.write(MODELS_DIR / "props" / "bench.glb")


def build_port_crane():
    g = GlbBuilder("port_crane")
    steel = g.add_material("crane_steel", (0.72, 0.36, 0.16, 1.0), 0.65, 0.48)
    dark = g.add_material("crane_dark", (0.20, 0.22, 0.24, 1.0), 0.72, 0.52)
    cab = g.add_material("crane_cab", (0.86, 0.86, 0.84, 1.0), 0.25, 0.45)
    for lx in (-4.2, 4.2):
        for lz in (-3.2, 3.2):
            g.add_box(lx, 7.5, lz, 0.9, 15.0, 0.9, steel)
    g.add_box(0, 15.2, 0, 10.2, 1.2, 7.6, steel)
    g.add_box(0, 16.4, 4.2, 1.2, 1.0, 24.0, steel) # boom
    g.add_box(0, 20.5, -1.5, 1.4, 9.2, 1.4, dark)
    g.add_box(2.2, 15.9, 4.2, 2.1, 2.2, 2.4, cab)
    return g.write(MODELS_DIR / "props" / "port_crane.glb")


def build_panel_house():
    g = GlbBuilder("panel_house")
    conc = g.add_material("concrete", (0.64, 0.64, 0.61, 1.0), 0.0, 0.88)
    trim = g.add_material("trim", (0.48, 0.49, 0.47, 1.0), 0.0, 0.85)
    win = g.add_material("window", (0.16, 0.22, 0.28, 1.0), 0.2, 0.18)
    roof = g.add_material("roof", (0.28, 0.29, 0.30, 1.0), 0.0, 0.92)
    g.add_box(0, 9.0, 0, 24.0, 18.0, 10.0, conc)
    g.add_box(0, 18.25, 0, 24.4, 0.5, 10.4, roof)
    g.add_box(0, 1.0, 0, 24.3, 2.0, 10.3, trim)
    for f in range(5):
        y = 3.2 + f * 3.1
        for x in (-9.0, -5.4, -1.8, 1.8, 5.4, 9.0):
            g.add_box(x, y, 5.04, 1.6, 1.4, 0.10, win)
            g.add_box(x, y, -5.04, 1.6, 1.4, 0.10, win)
    return g.write(MODELS_DIR / "buildings" / "panel_house.glb")


def build_private_house():
    g = GlbBuilder("private_house")
    wall = g.add_material("plaster", (0.78, 0.74, 0.66, 1.0), 0.0, 0.90)
    roof = g.add_material("slate", (0.46, 0.24, 0.20, 1.0), 0.0, 0.84)
    win = g.add_material("window", (0.16, 0.22, 0.26, 1.0), 0.1, 0.2)
    door = g.add_material("door", (0.34, 0.22, 0.14, 1.0), 0.0, 0.82)
    g.add_box(0, 2.1, 0, 8.8, 4.2, 7.2, wall)
    g.add_gable_roof(0, 4.2, 0, 9.4, 7.8, 2.6, roof)
    g.add_box(0, 1.15, 3.63, 1.15, 2.3, 0.10, door)
    g.add_box(-2.4, 2.2, 3.63, 1.3, 1.2, 0.10, win)
    g.add_box(2.4, 2.2, 3.63, 1.3, 1.2, 0.10, win)
    g.add_box(1.9, 5.8, -1.2, 0.8, 2.1, 0.8, wall) # chimney
    return g.write(MODELS_DIR / "buildings" / "private_house.glb")


def build_shop():
    g = GlbBuilder("shop")
    wall = g.add_material("shop_wall", (0.72, 0.70, 0.65, 1.0), 0.0, 0.86)
    sign = g.add_material("shop_sign", (0.16, 0.44, 0.68, 1.0), 0.15, 0.42, (0.08, 0.22, 0.36))
    glass = g.add_material("shop_glass", (0.20, 0.28, 0.34, 1.0), 0.25, 0.12)
    roof = g.add_material("shop_roof", (0.30, 0.31, 0.33, 1.0), 0.0, 0.90)
    g.add_box(0, 2.8, 0, 14.0, 5.6, 10.0, wall)
    g.add_box(0, 5.8, 0, 14.4, 0.4, 10.4, roof)
    g.add_box(0, 4.75, 5.15, 13.6, 1.15, 0.35, sign)
    g.add_box(-3.8, 2.0, 5.04, 4.2, 2.6, 0.08, glass)
    g.add_box(3.8, 2.0, 5.04, 4.2, 2.6, 0.08, glass)
    return g.write(MODELS_DIR / "buildings" / "shop.glb")


def build_school():
    g = GlbBuilder("school")
    brick = g.add_material("school_brick", (0.68, 0.56, 0.44, 1.0), 0.0, 0.88)
    trim = g.add_material("school_trim", (0.86, 0.84, 0.78, 1.0), 0.0, 0.84)
    win = g.add_material("school_win", (0.16, 0.22, 0.28, 1.0), 0.15, 0.18)
    roof = g.add_material("school_roof", (0.32, 0.35, 0.38, 1.0), 0.0, 0.88)
    g.add_box(0, 6.0, 0, 28.0, 12.0, 12.0, brick)
    g.add_box(0, 12.2, 0, 28.6, 0.45, 12.6, roof)
    g.add_box(0, 2.4, 6.8, 7.6, 4.8, 2.2, trim)
    for f in range(3):
        y = 2.6 + f * 3.4
        for x in range(-11, 12, 3):
            g.add_box(float(x), y, 6.04, 1.8, 1.6, 0.08, win)
            g.add_box(float(x), y, -6.04, 1.8, 1.6, 0.08, win)
    return g.write(MODELS_DIR / "buildings" / "school.glb")


def build_hospital():
    g = GlbBuilder("hospital")
    white = g.add_material("hosp_white", (0.86, 0.88, 0.89, 1.0), 0.0, 0.82)
    red = g.add_material("hosp_cross", (0.82, 0.16, 0.16, 1.0), 0.0, 0.55)
    win = g.add_material("hosp_win", (0.18, 0.26, 0.34, 1.0), 0.2, 0.15)
    roof = g.add_material("hosp_roof", (0.36, 0.39, 0.42, 1.0), 0.0, 0.88)
    g.add_box(0, 7.5, 0, 26.0, 15.0, 13.0, white)
    g.add_box(0, 15.2, 0, 26.4, 0.45, 13.4, roof)
    g.add_box(0, 12.8, 6.58, 0.75, 2.4, 0.12, red)
    g.add_box(0, 12.8, 6.58, 2.4, 0.75, 0.12, red)
    for f in range(4):
        y = 2.5 + f * 3.2
        for x in (-9.6, -6.4, -3.2, 0.0, 3.2, 6.4, 9.6):
            g.add_box(x, y, 6.54, 1.9, 1.4, 0.08, win)
            g.add_box(x, y, -6.54, 1.9, 1.4, 0.08, win)
    return g.write(MODELS_DIR / "buildings" / "hospital.glb")


# ---------------------------------------------------------------------------
# Procedural 512x512 seamless PBR texture sets (albedo + normal + roughness)
# ---------------------------------------------------------------------------
def height_to_normal(height_img: Image.Image, strength: float = 2.2) -> Image.Image:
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
    n1 = make_noise_layer(size, seed, 8)
    n2 = make_noise_layer(size, seed + 17, 2)
    alb = Image.new("RGB", (size, size), base_rgb)
    hgt = Image.new("L", (size, size), 128)
    rgh = Image.new("L", (size, size), 210)
    ad = ImageDraw.Draw(alb)
    hd = ImageDraw.Draw(hgt)
    rd = ImageDraw.Draw(rgh)

    if pattern == "concrete_panel":
        for y in range(0, size, 128):
            ad.line([(0, y), (size, y)], fill=(96, 96, 92), width=4)
            hd.line([(0, y), (size, y)], fill=60, width=4)
            rd.line([(0, y), (size, y)], fill=240, width=4)
        for x in range(0, size, 128):
            ad.line([(x, 0), (x, size)], fill=(96, 96, 92), width=4)
            hd.line([(x, 0), (x, size)], fill=60, width=4)
    elif pattern == "brick_wall":
        for row in range(16):
            y0 = row * 32
            off = 32 if (row % 2) else 0
            for col in range(-1, 9):
                x0 = col * 64 + off
                ad.rectangle([x0 + 2, y0 + 2, x0 + 60, y0 + 28], outline=(110, 98, 86), width=2)
                hd.rectangle([x0 + 2, y0 + 2, x0 + 60, y0 + 28], fill=165, outline=70, width=2)
                rd.rectangle([x0 + 2, y0 + 2, x0 + 60, y0 + 28], fill=205)
    elif pattern == "asphalt_road":
        for x in (252, 256):
            for y in range(0, size, 96):
                ad.rectangle([x, y, x + 5, y + 48], fill=(224, 218, 198))
                rd.rectangle([x, y, x + 5, y + 48], fill=165)
    elif pattern == "sidewalk_tile":
        for y in range(0, size, 64):
            ad.line([(0, y), (size, y)], fill=(120, 118, 112), width=2)
            hd.line([(0, y), (size, y)], fill=70, width=2)
        for x in range(0, size, 64):
            ad.line([(x, 0), (x, size)], fill=(120, 118, 112), width=2)
            hd.line([(x, 0), (x, size)], fill=70, width=2)
    elif pattern == "roof_slate":
        for y in range(0, size, 32):
            ad.line([(0, y), (size, y)], fill=(68, 42, 36), width=3)
            hd.line([(0, y), (size, y)], fill=85, width=3)
    elif pattern == "metal_industrial":
        for x in range(0, size, 24):
            ad.line([(x, 0), (x, size)], fill=(86, 92, 98), width=3)
            hd.line([(x, 0), (x, size)], fill=185, width=6)
            rd.line([(x, 0), (x, size)], fill=118, width=4)

    # Blend subtle surface noise into albedo & height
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

    norm = height_to_normal(hgt.filter(ImageFilter.GaussianBlur(0.6)), 2.0)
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
        ("brick_wall", (168, 126, 98), "brick_wall", 23),
        ("asphalt_road", (62, 64, 68), "asphalt_road", 37),
        ("sidewalk_tile", (176, 174, 168), "sidewalk_tile", 49),
        ("roof_slate", (118, 66, 56), "roof_slate", 61),
        ("grass_field", (96, 118, 72), "grass", 73),
        ("plaster_wall", (196, 188, 172), "plaster", 89),
        ("metal_industrial", (128, 134, 140), "metal_industrial", 101),
    ]
    tex_stats = [generate_pbr_set(*s) for s in tex_specs]

    manifest = {
        "version": "1.0",
        "models": model_stats,
        "textures": tex_stats,
    }
    MODELS_DIR.mkdir(parents=True, exist_ok=True)
    with open(MODELS_DIR / "manifest.json", "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2, ensure_ascii=False)

    print(f"Generated {len(model_stats)} GLB models and {len(tex_stats)*3} PBR textures:")
    for m in model_stats:
        print(f"  {m['file']}: {m['bytes']} B, {m['verts']} verts, {m['tris']} tris")


if __name__ == "__main__":
    main()
