#!/usr/bin/env python3
"""Generate 8 distinct v24 civilian clothing, headwear, bag & accessory GLBs."""
from pathlib import Path
import json
import math
import struct

ROOT = Path(__file__).resolve().parent.parent
GEAR_DIR = ROOT / "assets" / "models" / "gear"


class GearGlbBuilder:
    def __init__(self, name: str):
        self.name = name
        self.materials = []
        self.buckets = {}

    def add_material(self, name: str, base_color, metallic=0.0, roughness=0.80) -> int:
        mat = {
            "name": name,
            "pbrMetallicRoughness": {
                "baseColorFactor": [float(c) for c in base_color],
                "metallicFactor": float(metallic),
                "roughnessFactor": float(roughness),
            },
        }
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
            b = len(pos)
            for v in verts:
                pos.append((cx + v[0], cy + v[1], cz + v[2]))
                nrm.append(n)
            uvs.extend([(0, 0), (1, 0), (1, 1), (0, 1)])
            idx.extend([b, b + 1, b + 2, b, b + 2, b + 3])
        self._push(mat_idx, pos, nrm, uvs, idx)

    def add_cylinder_y(self, cx, cy, cz, r_bot, r_top, h, segs, mat_idx: int):
        hy = h * 0.5
        pos, nrm, uvs, idx = [], [], [], []
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            b = len(pos)
            pos.extend([
                (cx + c0*r_bot, cy - hy, cz + s0*r_bot),
                (cx + c1*r_bot, cy - hy, cz + s1*r_bot),
                (cx + c1*r_top, cy + hy, cz + s1*r_top),
                (cx + c0*r_top, cy + hy, cz + s0*r_top),
            ])
            nrm.extend([(c0, 0.2, s0), (c1, 0.2, s1), (c1, 0.2, s1), (c0, 0.2, s0)])
            # Normalize normals
            for k in range(4):
                nx, ny, nz = nrm[b + k]
                l = math.sqrt(nx*nx + ny*ny + nz*nz)
                nrm[b + k] = (nx/l, ny/l, nz/l)
            uvs.extend([(i/segs, 0), ((i+1)/segs, 0), ((i+1)/segs, 1), (i/segs, 1)])
            idx.extend([b, b+2, b+1, b, b+3, b+2])
        # Top and bottom caps
        for side, y, r in ((1, cy + hy, r_top), (-1, cy - hy, r_bot)):
            ci = len(pos)
            pos.append((cx, y, cz))
            nrm.append((0.0, float(side), 0.0))
            uvs.append((0.5, 0.5))
            rs = len(pos)
            for i in range(segs):
                a = 2.0 * math.pi * i / segs
                pos.append((cx + math.cos(a)*r, y, cz + math.sin(a)*r))
                nrm.append((0.0, float(side), 0.0))
                uvs.append((0.5 + 0.5*math.cos(a), 0.5 + 0.5*math.sin(a)))
            for i in range(segs):
                i0 = rs + i
                i1 = rs + (i + 1) % segs
                if side > 0:
                    idx.extend([ci, i1, i0])
                else:
                    idx.extend([ci, i0, i1])
        self._push(mat_idx, pos, nrm, uvs, idx)

    def add_cylinder_x(self, cx, cy, cz, r, w, segs, mat_idx: int):
        hw = w * 0.5
        pos, nrm, uvs, idx = [], [], [], []
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            b = len(pos)
            pos.extend([
                (cx - hw, cy + s0*r, cz + c0*r),
                (cx + hw, cy + s0*r, cz + c0*r),
                (cx + hw, cy + s1*r, cz + c1*r),
                (cx - hw, cy + s1*r, cz + c1*r),
            ])
            nrm.extend([(0, s0, c0), (0, s0, c0), (0, s1, c1), (0, s1, c1)])
            uvs.extend([(0, i/segs), (1, i/segs), (1, (i+1)/segs), (0, (i+1)/segs)])
            idx.extend([b, b+1, b+2, b, b+2, b+3])
        for side in (-1, 1):
            ci = len(pos)
            px = cx + side * hw
            pos.append((px, cy, cz))
            nrm.append((float(side), 0.0, 0.0))
            uvs.append((0.5, 0.5))
            rs = len(pos)
            for i in range(segs):
                a = 2.0 * math.pi * i / segs
                pos.append((px, cy + math.sin(a)*r, cz + math.cos(a)*r))
                nrm.append((float(side), 0.0, 0.0))
                uvs.append((0.5 + 0.5*math.cos(a), 0.5 + 0.5*math.sin(a)))
            for i in range(segs):
                i0 = rs + i
                i1 = rs + (i + 1) % segs
                if side > 0:
                    idx.extend([ci, i1, i0])
                else:
                    idx.extend([ci, i0, i1])
        self._push(mat_idx, pos, nrm, uvs, idx)

    def write(self, out_path: Path):
        out_path.parent.mkdir(parents=True, exist_ok=True)
        buf = bytearray()
        buffer_views, accessors, primitives = [], [], []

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
            pos_b = struct.pack(f"<{len(bp)*3}f", *[c for v in bp for c in v])
            nrm_b = struct.pack(f"<{len(bn)*3}f", *[c for v in bn for c in v])
            uv_b = struct.pack(f"<{len(bu)*2}f", *[c for v in bu for c in v])
            idx_b = struct.pack(f"<{len(bi)}I", *bi)

            bv_pos = add_bytes(pos_b, 34962)
            bv_nrm = add_bytes(nrm_b, 34962)
            bv_uv = add_bytes(uv_b, 34962)
            bv_idx = add_bytes(idx_b, 34963)

            xs = [v[0] for v in bp]
            ys = [v[1] for v in bp]
            zs = [v[2] for v in bp]
            acc_pos = len(accessors)
            accessors.append({"bufferView": bv_pos, "componentType": 5126, "count": len(bp), "type": "VEC3",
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
            "asset": {"version": "2.0", "generator": "Frontline v24 Clothing Generator"},
            "scene": 0, "scenes": [{"nodes": [0]}],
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
        print(f"  {out_path.relative_to(ROOT)}: {tris} tris, {len(primitives)} DC, {out_path.stat().st_size} B")


def build_all():
    # 1. Baseball Cap
    g = GearGlbBuilder("cap_civilian")
    fabric = g.add_material("cap_navy", (0.16, 0.22, 0.34, 1.0), roughness=0.88)
    trim = g.add_material("cap_trim", (0.10, 0.14, 0.22, 1.0), roughness=0.85)
    g.add_cylinder_y(0, 0.02, 0, 0.125, 0.105, 0.10, 12, fabric)
    g.add_cylinder_y(0, 0.075, 0, 0.015, 0.015, 0.015, 8, trim)
    g.add_box(0, -0.025, -0.145, 0.18, 0.014, 0.12, trim)  # curved front visor
    g.add_box(0, -0.020, 0.122, 0.09, 0.022, 0.015, trim)   # rear strap
    g.write(GEAR_DIR / "helmets" / "cap_civilian.glb")

    # 2. Ribbed Knit Beanie
    g = GearGlbBuilder("beanie_knit")
    knit = g.add_material("knit_charcoal", (0.20, 0.21, 0.23, 1.0), roughness=0.95)
    cuff = g.add_material("knit_cuff", (0.15, 0.16, 0.18, 1.0), roughness=0.96)
    g.add_cylinder_y(0, -0.015, 0, 0.130, 0.128, 0.055, 14, cuff)
    g.add_cylinder_y(0, 0.040, 0, 0.122, 0.088, 0.075, 14, knit)
    g.add_cylinder_y(0, 0.092, 0, 0.086, 0.036, 0.035, 12, knit)
    g.write(GEAR_DIR / "helmets" / "beanie_knit.glb")

    # 3. Boonie Hat
    g = GearGlbBuilder("boonie_hat")
    olive = g.add_material("boonie_olive", (0.30, 0.34, 0.24, 1.0), roughness=0.92)
    band = g.add_material("boonie_band", (0.20, 0.22, 0.16, 1.0), roughness=0.90)
    g.add_cylinder_y(0, -0.015, 0, 0.215, 0.205, 0.016, 16, olive)  # wide brim
    g.add_cylinder_y(0, 0.042, 0, 0.122, 0.108, 0.105, 14, olive)   # crown
    g.add_cylinder_y(0, 0.010, 0, 0.126, 0.126, 0.022, 14, band)    # webbing band
    g.write(GEAR_DIR / "helmets" / "boonie_hat.glb")

    # 4. Puffy Winter Jacket (chest socket)
    g = GearGlbBuilder("winter_jacket")
    shell = g.add_material("jacket_parka", (0.20, 0.28, 0.32, 1.0), roughness=0.72)
    lining = g.add_material("jacket_trim", (0.12, 0.15, 0.18, 1.0), roughness=0.80)
    g.add_box(0, 0.00, 0, 0.48, 0.50, 0.28, shell)
    g.add_box(0, 0.27, 0, 0.24, 0.10, 0.22, lining)   # stand-up collar
    g.add_box(0, 0.00, -0.145, 0.05, 0.50, 0.02, lining)  # zip flap
    g.add_box(-0.13, -0.11, -0.148, 0.12, 0.14, 0.03, shell)  # pocket L
    g.add_box(0.13, -0.11, -0.148, 0.12, 0.14, 0.03, shell)   # pocket R
    g.add_box(0, -0.24, 0, 0.50, 0.06, 0.30, lining)  # hem band
    g.write(GEAR_DIR / "vests" / "winter_jacket.glb")

    # 5. Field Hoodie (chest socket)
    g = GearGlbBuilder("field_hoodie")
    fleece = g.add_material("hoodie_fleece", (0.34, 0.36, 0.32, 1.0), roughness=0.92)
    rib = g.add_material("hoodie_rib", (0.24, 0.25, 0.22, 1.0), roughness=0.95)
    g.add_box(0, 0.00, 0, 0.46, 0.46, 0.26, fleece)
    g.add_box(0, 0.24, 0.14, 0.26, 0.14, 0.14, fleece)  # folded hood behind neck
    g.add_box(0, -0.10, -0.138, 0.26, 0.13, 0.03, fleece)  # kangaroo pocket
    g.add_box(0, -0.22, 0, 0.47, 0.05, 0.27, rib)       # waist ribbing
    g.write(GEAR_DIR / "vests" / "field_hoodie.glb")

    # 6. Urban Daypack (chest back socket)
    g = GearGlbBuilder("urban_daypack")
    pack = g.add_material("daypack_canvas", (0.22, 0.24, 0.28, 1.0), roughness=0.86)
    acc = g.add_material("daypack_accent", (0.58, 0.34, 0.16, 1.0), roughness=0.72)
    g.add_box(0, 0.00, 0.02, 0.30, 0.42, 0.15, pack)
    g.add_box(0, -0.05, 0.105, 0.24, 0.24, 0.05, pack)   # front organizer pocket
    g.add_box(0, 0.06, 0.132, 0.18, 0.03, 0.015, acc)    # zipper flap
    g.add_box(0.165, -0.08, 0.02, 0.05, 0.16, 0.09, acc) # side bottle pouch
    g.add_box(0, 0.225, 0.00, 0.10, 0.03, 0.04, acc)     # carry handle
    g.write(GEAR_DIR / "backpacks" / "urban_daypack.glb")

    # 7. Utility Duffel Bag (chest back socket)
    g = GearGlbBuilder("duffel_bag")
    bag = g.add_material("duffel_olive", (0.32, 0.34, 0.26, 1.0), roughness=0.90)
    strap = g.add_material("duffel_strap", (0.14, 0.14, 0.14, 1.0), roughness=0.82)
    g.add_cylinder_x(0, -0.02, 0.06, 0.14, 0.48, 12, bag)
    g.add_box(-0.14, -0.02, 0.06, 0.04, 0.30, 0.30, strap)
    g.add_box(0.14, -0.02, 0.06, 0.04, 0.30, 0.30, strap)
    g.add_box(0, 0.13, 0.06, 0.22, 0.03, 0.04, strap)
    g.write(GEAR_DIR / "backpacks" / "duffel_bag.glb")

    # 8. Aviator Sunglasses (head socket)
    g = GearGlbBuilder("sunglasses_aviator")
    frame = g.add_material("metal_frame", (0.72, 0.68, 0.56, 1.0), metallic=0.88, roughness=0.22)
    lens = g.add_material("dark_lens", (0.06, 0.08, 0.10, 1.0), metallic=0.45, roughness=0.06)
    g.add_box(-0.045, 0, -0.005, 0.056, 0.042, 0.010, lens)
    g.add_box(0.045, 0, -0.005, 0.056, 0.042, 0.010, lens)
    g.add_box(0, 0.012, -0.006, 0.036, 0.006, 0.008, frame)   # bridge
    g.add_box(0, 0.022, -0.006, 0.145, 0.005, 0.008, frame)   # brow bar
    g.add_box(-0.075, 0.008, 0.055, 0.006, 0.006, 0.12, frame) # temple L
    g.add_box(0.075, 0.008, 0.055, 0.006, 0.006, 0.12, frame)  # temple R
    g.write(GEAR_DIR / "goggles" / "sunglasses_aviator.glb")


if __name__ == "__main__":
    print("Generating v24 clothing & accessory GLBs...")
    build_all()
    print("Done.")
