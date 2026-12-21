#!/usr/bin/env python3
"""
Frontline v25 — 3D Prop Library & PBR Material Generator.
Generates 52 distinct multi-part binary glTF 2.0 (.glb) prop models across 7 categories
(household, electronics, furniture, street, medical, industrial, public) plus 6 seamless
512x512 PBR material texture sets (albedo, normal, roughness = 18 PNG files) and a
complete manifest.json with bounds, collisions, draw-call stats, and interactivity flags.

Requires only Python stdlib + Pillow (PIL).
Every model is automatically grounded so min.y == 0.0 (no floating or clipping).
"""
import json
import math
import random
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "assets" / "models" / "props_v25"
TEX_DIR = ROOT / "assets" / "textures" / "props_v25"


class PropGlbBuilder:
    def __init__(self, name: str):
        self.name = name
        self.primitives = []
        self.materials = []
        self.bin_data = bytearray()
        self.buffer_views = []
        self.accessors = []
        self._meshes = []  # defer packing until ground() shifts min.y -> 0

    def add_mat(self, name: str, rgba, metallic: float = 0.0,
                roughness: float = 0.85, emissive=None) -> int:
        mat = {
            "name": name,
            "pbrMetallicRoughness": {
                "baseColorFactor": [float(c) for c in rgba],
                "metallicFactor": float(metallic),
                "roughnessFactor": float(roughness),
            },
        }
        if rgba[3] < 0.99:
            mat["alphaMode"] = "BLEND"
        if emissive is not None:
            mat["emissiveFactor"] = [float(c) for c in emissive]
        idx = len(self.materials)
        self.materials.append(mat)
        return idx

    def _push(self, pos, nrm, uvs, idx, mat_idx: int):
        if not pos or not idx:
            return
        self._meshes.append((pos, nrm, uvs, idx, mat_idx))

    def box(self, cx, cy, cz, sx, sy, sz, mat: int, uv_scale: float = 1.0):
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
        faces = [
            ((0, 0, 1),  [(-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)], (sx, sy)),
            ((0, 0, -1), [(hx, -hy, -hz), (-hx, -hy, -hz), (-hx, hy, -hz), (hx, hy, -hz)], (sx, sy)),
            ((1, 0, 0),  [(hx, -hy, hz), (hx, -hy, -hz), (hx, hy, -hz), (hx, hy, hz)], (sz, sy)),
            ((-1, 0, 0), [(-hx, -hy, -hz), (-hx, -hy, hz), (-hx, hy, hz), (-hx, hy, -hz)], (sz, sy)),
            ((0, 1, 0),  [(-hx, hy, hz), (hx, hy, hz), (hx, hy, -hz), (-hx, hy, -hz)], (sx, sz)),
            ((0, -1, 0), [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, -hy, hz), (-hx, -hy, hz)], (sx, sz)),
        ]
        pos, nrm, uvs, idx = [], [], [], []
        for n, verts, (su, sv) in faces:
            b = len(pos)
            for v in verts:
                pos.append((cx + v[0], cy + v[1], cz + v[2]))
                nrm.append(n)
            u, w = max(0.25, su * uv_scale), max(0.25, sv * uv_scale)
            uvs.extend([(0, 0), (u, 0), (u, w), (0, w)])
            idx.extend([b, b + 1, b + 2, b, b + 2, b + 3])
        self._push(pos, nrm, uvs, idx, mat)

    def rbox(self, cx, cy, cz, sx, sy, sz, mat: int, bevel: float = 0.015):
        """Chamfered/stepped look box built from inner core + 3 orthogonal slabs (clean, low-poly)."""
        b = min(bevel, sx * 0.2, sy * 0.2, sz * 0.2)
        if b < 0.002:
            self.box(cx, cy, cz, sx, sy, sz, mat)
            return
        self.box(cx, cy, cz, sx - 2 * b, sy, sz - 2 * b, mat)
        self.box(cx, cy, cz, sx, sy - 2 * b, sz - 2 * b, mat)
        self.box(cx, cy, cz, sx - 2 * b, sy - 2 * b, sz, mat)

    def cyl(self, cx, cy, cz, r_bot, r_top, h, segs, mat: int, axis='y', caps=True):
        pos, nrm, uvs, idx = [], [], [], []
        hy = h * 0.5
        slope = (r_bot - r_top) / max(h, 1e-4)
        for i in range(segs + 1):
            t = i / segs
            a = t * math.tau
            ca, sa = math.cos(a), math.sin(a)
            nl = math.sqrt(1.0 + slope * slope)
            if axis == 'y':
                p0 = (cx + ca * r_bot, cy - hy, cz + sa * r_bot)
                p1 = (cx + ca * r_top, cy + hy, cz + sa * r_top)
                n = (ca / nl, slope / nl, sa / nl)
            elif axis == 'x':
                p0 = (cx - hy, cy + ca * r_bot, cz + sa * r_bot)
                p1 = (cx + hy, cy + ca * r_top, cz + sa * r_top)
                n = (slope / nl, ca / nl, sa / nl)
            else:
                p0 = (cx + ca * r_bot, cy + sa * r_bot, cz - hy)
                p1 = (cx + ca * r_top, cy + sa * r_top, cz + hy)
                n = (ca / nl, sa / nl, slope / nl)
            pos.extend([p0, p1])
            nrm.extend([n, n])
            uvs.extend([(t, 0), (t, 1)])
        for i in range(segs):
            b = i * 2
            idx.extend([b, b + 1, b + 3, b, b + 3, b + 2])
        if caps:
            def cap(y_off, rad, sign):
                if rad < 1e-4:
                    return
                if axis == 'y':
                    c_pt = (cx, cy + y_off, cz)
                    nn = (0, sign, 0)
                elif axis == 'x':
                    c_pt = (cx + y_off, cy, cz)
                    nn = (sign, 0, 0)
                else:
                    c_pt = (cx, cy, cz + y_off)
                    nn = (0, 0, sign)
                c_idx = len(pos)
                pos.append(c_pt)
                nrm.append(nn)
                uvs.append((0.5, 0.5))
                ring_start = len(pos)
                for i in range(segs):
                    a = (i / segs) * math.tau
                    ca, sa = math.cos(a), math.sin(a)
                    if axis == 'y':
                        pos.append((cx + ca * rad, cy + y_off, cz + sa * rad))
                    elif axis == 'x':
                        pos.append((cx + y_off, cy + ca * rad, cz + sa * rad))
                    else:
                        pos.append((cx + ca * rad, cy + sa * rad, cz + y_off))
                    nrm.append(nn)
                    uvs.append((0.5 + 0.5 * ca, 0.5 + 0.5 * sa))
                for i in range(segs):
                    nxt = (i + 1) % segs
                    if sign > 0:
                        idx.extend([c_idx, ring_start + nxt, ring_start + i])
                    else:
                        idx.extend([c_idx, ring_start + i, ring_start + nxt])
            cap(hy, r_top, 1.0)
            cap(-hy, r_bot, -1.0)
        self._push(pos, nrm, uvs, idx, mat)

    def sphere(self, cx, cy, cz, rx, ry, rz, rings, segs, mat: int):
        pos, nrm, uvs, idx = [], [], [], []
        for r in range(rings + 1):
            v = r / rings
            phi = v * math.pi
            sp, cp = math.sin(phi), math.cos(phi)
            for s in range(segs + 1):
                u = s / segs
                th = u * math.tau
                ct, st = math.cos(th), math.sin(th)
                nx, ny, nz = sp * ct, cp, sp * st
                pos.append((cx + nx * rx, cy + ny * ry, cz + nz * rz))
                l = math.sqrt((nx / rx) ** 2 + (ny / ry) ** 2 + (nz / rz) ** 2) or 1.0
                nrm.append((nx / (rx * l), ny / (ry * l), nz / (rz * l)))
                uvs.append((u, v))
        row = segs + 1
        for r in range(rings):
            for s in range(segs):
                a = r * row + s
                b = a + 1
                c = a + row
                d = c + 1
                idx.extend([a, c, b, b, c, d])
        self._push(pos, nrm, uvs, idx, mat)

    def beam(self, p1, p2, thick: float, mat: int):
        x1, y1, z1 = p1
        x2, y2, z2 = p2
        dx, dy, dz = x2 - x1, y2 - y1, z2 - z1
        L = math.sqrt(dx * dx + dy * dy + dz * dz)
        if L < 1e-4:
            return
        fx, fy, fz = dx / L, dy / L, dz / L
        ux, uy, uz = (0.0, 1.0, 0.0) if abs(fy) < 0.9 else (1.0, 0.0, 0.0)
        sx = fy * uz - fz * uy
        sy = fz * ux - fx * uz
        sz = fx * uy - fy * ux
        sl = max(1e-6, math.sqrt(sx * sx + sy * sy + sz * sz))
        hs = thick * 0.5
        sx, sy, sz = sx / sl * hs, sy / sl * hs, sz / sl * hs
        px = sy * fz - sz * fy
        py = sz * fx - sx * fz
        pz = sx * fy - sy * fx
        pl = max(1e-6, math.sqrt(px * px + py * py + pz * pz))
        px, py, pz = px / pl * hs, py / pl * hs, pz / pl * hs
        ca = [
            (x1 - sx - px, y1 - sy - py, z1 - sz - pz),
            (x1 + sx - px, y1 + sy - py, z1 + sz - pz),
            (x1 + sx + px, y1 + sy + py, z1 + sz + pz),
            (x1 - sx + px, y1 - sy + py, z1 - sz + pz),
        ]
        cb = [(c[0] + dx, c[1] + dy, c[2] + dz) for c in ca]
        pos, nrm, uvs, idx = [], [], [], []
        for i0, i1 in ((0, 1), (1, 2), (2, 3), (3, 0)):
            a, b, c, d = ca[i0], ca[i1], cb[i1], cb[i0]
            ux_, uy_, uz_ = b[0] - a[0], b[1] - a[1], b[2] - a[2]
            vx_, vy_, vz_ = c[0] - a[0], c[1] - a[1], c[2] - a[2]
            nx = uy_ * vz_ - uz_ * vy_
            ny = uz_ * vx_ - ux_ * vz_
            nz = ux_ * vy_ - uy_ * vx_
            nl = max(1e-6, math.sqrt(nx * nx + ny * ny + nz * nz))
            n = (nx / nl, ny / nl, nz / nl)
            base = len(pos)
            pos.extend([a, b, c, d])
            nrm.extend([n, n, n, n])
            uvs.extend([(0, 0), (1, 0), (1, 1), (0, 1)])
            idx.extend([base, base + 1, base + 2, base, base + 2, base + 3])
        self._push(pos, nrm, uvs, idx, mat)

    def arc_handle(self, cx, cy, cz, rx, ry, thick, segs, mat: int, plane='xy', start=0.0, end=math.pi):
        pts = []
        for i in range(segs + 1):
            a = start + (end - start) * (i / segs)
            if plane == 'xy':
                pts.append((cx + math.cos(a) * rx, cy + math.sin(a) * ry, cz))
            elif plane == 'yz':
                pts.append((cx, cy + math.sin(a) * ry, cz + math.cos(a) * rx))
            else:
                pts.append((cx + math.cos(a) * rx, cy, cz + math.sin(a) * ry))
        for i in range(len(pts) - 1):
            self.beam(pts[i], pts[i + 1], thick, mat)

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

    def write(self, out_path: Path):
        # Compute bounds & ground min.y -> 0.0
        min_x = min_y = min_z = 1e9
        max_x = max_y = max_z = -1e9
        for pos, _, _, _, _ in self._meshes:
            for x, y, z in pos:
                if x < min_x: min_x = x
                if y < min_y: min_y = y
                if z < min_z: min_z = z
                if x > max_x: max_x = x
                if y > max_y: max_y = y
                if z > max_z: max_z = z
        dy = -min_y
        total_verts = 0
        total_tris = 0

        for pos, nrm, uvs, idx, mat_idx in self._meshes:
            shifted = [(x, y + dy, z) for (x, y, z) in pos]
            total_verts += len(shifted)
            total_tris += len(idx) // 3
            pos_b = struct.pack(f"<{len(shifted)*3}f", *[c for v in shifted for c in v])
            nrm_b = struct.pack(f"<{len(nrm)*3}f", *[c for v in nrm for c in v])
            uv_b = struct.pack(f"<{len(uvs)*2}f", *[c for v in uvs for c in v])
            idx_b = struct.pack(f"<{len(idx)}I", *idx)
            bv_p = self._add_bytes(pos_b, 34962)
            bv_n = self._add_bytes(nrm_b, 34962)
            bv_u = self._add_bytes(uv_b, 34962)
            bv_i = self._add_bytes(idx_b, 34963)
            xs = [v[0] for v in shifted]
            ys = [v[1] for v in shifted]
            zs = [v[2] for v in shifted]
            acc_p = len(self.accessors)
            self.accessors.append({
                "bufferView": bv_p, "componentType": 5126, "count": len(shifted),
                "type": "VEC3", "min": [min(xs), min(ys), min(zs)], "max": [max(xs), max(ys), max(zs)],
            })
            acc_n = len(self.accessors)
            self.accessors.append({
                "bufferView": bv_n, "componentType": 5126, "count": len(nrm), "type": "VEC3",
            })
            acc_u = len(self.accessors)
            self.accessors.append({
                "bufferView": bv_u, "componentType": 5126, "count": len(uvs), "type": "VEC2",
            })
            acc_i = len(self.accessors)
            self.accessors.append({
                "bufferView": bv_i, "componentType": 5125, "count": len(idx), "type": "SCALAR",
            })
            self.primitives.append({
                "attributes": {"POSITION": acc_p, "NORMAL": acc_n, "TEXCOORD_0": acc_u},
                "indices": acc_i, "material": mat_idx,
            })

        out_path.parent.mkdir(parents=True, exist_ok=True)
        self._align4()
        gltf = {
            "asset": {"version": "2.0", "generator": "Frontline v25 Prop Library Generator"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0, "name": self.name}],
            "meshes": [{"name": self.name, "primitives": self.primitives}],
            "materials": self.materials,
            "buffers": [{"byteLength": len(self.bin_data)}],
            "bufferViews": self.buffer_views,
            "accessors": self.accessors,
        }
        jbytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(jbytes) % 4 != 0:
            jbytes += b" "
        total_len = 12 + 8 + len(jbytes) + 8 + len(self.bin_data)
        with open(out_path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total_len))
            f.write(struct.pack("<II", len(jbytes), 0x4E4F534A))
            f.write(jbytes)
            f.write(struct.pack("<II", len(self.bin_data), 0x004E4942))
            f.write(self.bin_data)

        sx = round(max_x - min_x, 3)
        sy = round(max_y - min_y, 3)
        sz = round(max_z - min_z, 3)
        return {
            "bytes": total_len,
            "verts": total_verts,
            "tris": total_tris,
            "drawCalls": len(self.primitives),
            "size": [sx, sy, sz],
            "bboxMin": [round(min_x, 3), 0.0, round(min_z, 3)],
            "bboxMax": [round(max_x, 3), sy, round(max_z, 3)],
        }


# ---------------------------------------------------------------------------
# Material Palette Helpers (Realistic PBR factors)
# ---------------------------------------------------------------------------
def m_wood(b, name="wood_oak", rgb=(0.56, 0.39, 0.24)):
    return b.add_mat(name, (*rgb, 1.0), 0.0, 0.72)

def m_wood_dark(b):
    return b.add_mat("wood_walnut", (0.31, 0.20, 0.12, 1.0), 0.0, 0.68)

def m_plastic(b, name="plastic", rgb=(0.22, 0.24, 0.27)):
    return b.add_mat(name, (*rgb, 1.0), 0.0, 0.45)

def m_glass(b, rgb=(0.68, 0.84, 0.90), alpha=0.55):
    return b.add_mat("glass_tinted", (*rgb, alpha), 0.1, 0.08)

def m_fabric(b, name="fabric", rgb=(0.35, 0.42, 0.50)):
    return b.add_mat(name, (*rgb, 1.0), 0.0, 0.94)

def m_concrete(b, rgb=(0.64, 0.64, 0.62)):
    return b.add_mat("concrete", (*rgb, 1.0), 0.0, 0.92)

def m_metal(b, name="metal", rgb=(0.58, 0.60, 0.63), rough=0.35):
    return b.add_mat(name, (*rgb, 1.0), 0.88, rough)

def m_metal_dark(b):
    return b.add_mat("metal_dark", (0.18, 0.20, 0.22, 1.0), 0.82, 0.42)

def m_screen(b, emissive=(0.06, 0.18, 0.28)):
    return b.add_mat("screen_glow", (0.08, 0.12, 0.16, 1.0), 0.15, 0.12, emissive=emissive)

def m_ceramic(b, rgb=(0.90, 0.89, 0.86)):
    return b.add_mat("ceramic", (*rgb, 1.0), 0.0, 0.22)

def m_rubber(b):
    return b.add_mat("rubber", (0.10, 0.10, 0.11, 1.0), 0.0, 0.86)


# ---------------------------------------------------------------------------
# 1. HOUSEHOLD (10 distinct models)
# ---------------------------------------------------------------------------
def build_kettle():
    b = PropGlbBuilder("kettle")
    st = m_metal(b, "steel", (0.76, 0.78, 0.80), 0.24)
    pl = m_plastic(b, "bakelite", (0.14, 0.14, 0.16))
    led = b.add_mat("led_power", (0.15, 0.65, 0.95, 1.0), 0.0, 0.2, emissive=(0.1, 0.5, 0.9))
    b.cyl(0, 0.015, 0, 0.095, 0.092, 0.03, 16, pl)            # power base
    b.cyl(0, 0.115, 0, 0.085, 0.068, 0.17, 16, st)            # tapered kettle body
    b.cyl(0, 0.205, 0, 0.068, 0.045, 0.02, 16, pl)            # lid
    b.sphere(0, 0.225, 0, 0.016, 0.012, 0.016, 6, 8, pl)      # lid knob
    b.beam((0.062, 0.145, 0), (0.125, 0.195, 0), 0.028, st)   # spout
    b.arc_handle(-0.082, 0.12, 0, 0.045, 0.065, 0.018, 8, pl, 'xy', math.pi * 0.5, math.pi * 1.5)
    b.box(0.0, 0.018, 0.09, 0.022, 0.010, 0.012, led)         # indicator
    return b

def build_pot_pan_set():
    b = PropGlbBuilder("pot_pan_set")
    st = m_metal(b, "steel", (0.72, 0.74, 0.76), 0.28)
    bk = m_plastic(b, "handle_bk", (0.12, 0.12, 0.14))
    gl = m_glass(b, (0.75, 0.85, 0.88), 0.55)
    # Soup pot
    b.cyl(-0.14, 0.075, 0, 0.11, 0.115, 0.15, 16, st)
    b.cyl(-0.14, 0.155, 0, 0.112, 0.098, 0.016, 16, gl)
    b.cyl(-0.14, 0.172, 0, 0.018, 0.022, 0.022, 10, bk)
    b.box(-0.265, 0.115, 0, 0.035, 0.014, 0.055, bk)
    b.box(-0.015, 0.115, 0, 0.035, 0.014, 0.055, bk)
    # Frying pan
    b.cyl(0.16, 0.025, 0.02, 0.125, 0.14, 0.048, 16, bk)
    b.cyl(0.16, 0.030, 0.02, 0.112, 0.122, 0.040, 16, m_metal_dark(b))
    b.beam((0.28, 0.042, 0.02), (0.44, 0.068, 0.02), 0.022, bk)
    return b

def build_dinner_plates():
    b = PropGlbBuilder("dinner_plates")
    cer = m_ceramic(b, (0.92, 0.90, 0.85))
    rim = m_ceramic(b, (0.28, 0.44, 0.62))
    for i in range(4):
        y = 0.012 + i * 0.018
        b.cyl(-0.08, y, 0, 0.095, 0.125, 0.016, 16, cer)
        b.cyl(-0.08, y + 0.008, 0, 0.122, 0.126, 0.004, 16, rim)
    # Bowl next to stack
    b.cyl(0.16, 0.035, 0.04, 0.052, 0.088, 0.068, 14, cer)
    return b

def build_mug_cup():
    b = PropGlbBuilder("mug_cup")
    cer = m_ceramic(b, (0.88, 0.84, 0.76))
    cof = m_plastic(b, "coffee", (0.18, 0.10, 0.06))
    b.cyl(0, 0.052, 0, 0.038, 0.042, 0.104, 14, cer)
    b.cyl(0, 0.096, 0, 0.036, 0.036, 0.008, 14, cof)
    b.arc_handle(0.040, 0.052, 0, 0.026, 0.032, 0.010, 8, cer, 'xy', -math.pi * 0.5, math.pi * 0.5)
    return b

def build_microwave():
    b = PropGlbBuilder("microwave")
    body = m_plastic(b, "mw_body", (0.86, 0.87, 0.88))
    dk = m_metal_dark(b)
    gl = m_glass(b, (0.12, 0.16, 0.20), 0.75)
    led = b.add_mat("mw_led", (0.2, 0.9, 0.4, 1.0), 0.0, 0.3, emissive=(0.15, 0.8, 0.3))
    b.box(0, 0.165, 0, 0.52, 0.31, 0.36, body)
    b.box(-0.07, 0.165, 0.182, 0.34, 0.24, 0.012, dk)        # door frame
    b.box(-0.07, 0.165, 0.189, 0.28, 0.18, 0.006, gl)        # window
    b.box(0.08, 0.165, 0.202, 0.016, 0.18, 0.018, m_metal(b)) # handle
    b.box(0.185, 0.165, 0.183, 0.11, 0.24, 0.010, dk)        # control panel
    b.box(0.185, 0.245, 0.190, 0.075, 0.034, 0.006, led)     # clock
    for i in range(6):
        b.box(0.165 + (i % 2) * 0.04, 0.19 - (i // 2) * 0.032, 0.190, 0.025, 0.018, 0.006, body)
    for sx in (-0.21, 0.21):
        for sz in (-0.13, 0.13):
            b.cyl(sx, 0.01, sz, 0.018, 0.018, 0.02, 8, m_rubber(b))
    return b

def build_fridge():
    b = PropGlbBuilder("fridge")
    en = m_plastic(b, "enamel_white", (0.88, 0.90, 0.91))
    st = m_metal(b, "trim", (0.68, 0.71, 0.74), 0.28)
    bk = m_rubber(b)
    b.box(0, 0.92, 0, 0.70, 1.80, 0.68, en)                  # cabinet
    b.box(0, 1.24, 0.355, 0.68, 1.12, 0.045, en)             # upper door
    b.box(0, 0.35, 0.355, 0.68, 0.62, 0.045, en)             # freezer door
    b.box(0, 0.67, 0.345, 0.69, 0.022, 0.035, bk)            # seal gap
    b.box(-0.28, 1.05, 0.395, 0.026, 0.38, 0.028, st)        # upper handle
    b.box(-0.28, 0.50, 0.395, 0.026, 0.26, 0.028, st)        # lower handle
    b.box(0, 1.56, 0.380, 0.12, 0.045, 0.008, m_screen(b))   # temp display
    for sx in (-0.28, 0.28):
        for sz in (-0.26, 0.26):
            b.cyl(sx, 0.015, sz, 0.028, 0.028, 0.03, 8, bk)
    return b

def build_washing_machine():
    b = PropGlbBuilder("washing_machine")
    wh = m_plastic(b, "wm_white", (0.90, 0.91, 0.92))
    dk = m_metal_dark(b)
    gl = m_glass(b, (0.20, 0.28, 0.34), 0.7)
    st = m_metal(b, "drum", (0.64, 0.66, 0.68), 0.30)
    b.box(0, 0.43, 0, 0.60, 0.84, 0.56, wh)
    b.box(0, 0.77, 0.286, 0.58, 0.14, 0.018, wh)             # control bezel
    b.box(-0.20, 0.77, 0.298, 0.14, 0.08, 0.012, m_plastic(b, "det", (0.80, 0.82, 0.84)))
    b.cyl(0.02, 0.77, 0.306, 0.030, 0.028, 0.022, 12, st, axis='z') # dial
    b.box(0.18, 0.77, 0.298, 0.14, 0.06, 0.010, m_screen(b))
    b.cyl(0, 0.38, 0.292, 0.21, 0.21, 0.04, 18, dk, axis='z')       # door ring
    b.cyl(0, 0.38, 0.305, 0.16, 0.16, 0.02, 18, gl, axis='z')       # porthole glass
    for sx in (-0.24, 0.24):
        for sz in (-0.22, 0.22):
            b.cyl(sx, 0.012, sz, 0.024, 0.024, 0.024, 8, m_rubber(b))
    return b

def build_toolbox():
    b = PropGlbBuilder("toolbox")
    rd = m_metal(b, "red_paint", (0.68, 0.14, 0.12), 0.42)
    st = m_metal(b, "latch", (0.78, 0.80, 0.82), 0.28)
    bk = m_plastic(b, "grip", (0.14, 0.14, 0.16))
    b.box(0, 0.085, 0, 0.48, 0.17, 0.22, rd)                 # lower tray
    b.box(0, 0.20, 0, 0.485, 0.06, 0.225, rd)                # lid
    b.box(-0.14, 0.17, 0.116, 0.045, 0.042, 0.014, st)       # left latch
    b.box(0.14, 0.17, 0.116, 0.045, 0.042, 0.014, st)        # right latch
    b.box(-0.12, 0.245, 0, 0.024, 0.036, 0.024, st)
    b.box(0.12, 0.245, 0, 0.024, 0.036, 0.024, st)
    b.beam((-0.12, 0.262, 0), (0.12, 0.262, 0), 0.026, bk)   # handle
    return b

def build_hammer_wrench():
    b = PropGlbBuilder("hammer_wrench")
    wd = m_wood(b, "ash_wood", (0.68, 0.52, 0.34))
    st = m_metal(b, "forged_steel", (0.52, 0.54, 0.58), 0.36)
    # Hammer lying flat
    b.box(-0.08, 0.016, 0, 0.32, 0.022, 0.030, wd)
    b.box(0.065, 0.018, 0, 0.034, 0.034, 0.125, st)
    b.beam((0.065, 0.018, -0.062), (0.045, 0.018, -0.095), 0.018, st)
    # Wrench beside hammer
    b.box(-0.04, 0.010, 0.10, 0.24, 0.012, 0.024, st)
    b.cyl(0.085, 0.010, 0.10, 0.028, 0.028, 0.013, 10, st)
    b.cyl(-0.165, 0.010, 0.10, 0.022, 0.022, 0.013, 10, st)
    return b

def build_floor_lamp():
    b = PropGlbBuilder("floor_lamp")
    br = m_metal(b, "brass", (0.72, 0.62, 0.36), 0.32)
    sh = b.add_mat("shade_linen", (0.94, 0.89, 0.78, 1.0), 0.0, 0.88, emissive=(0.25, 0.20, 0.12))
    b.cyl(0, 0.018, 0, 0.19, 0.16, 0.036, 16, br)
    b.cyl(0, 0.82, 0, 0.018, 0.015, 1.56, 10, br)
    b.cyl(0, 1.56, 0, 0.24, 0.15, 0.30, 16, sh, caps=False)
    b.sphere(0, 1.53, 0, 0.045, 0.055, 0.045, 6, 8, sh)
    return b


# ---------------------------------------------------------------------------
# 2. ELECTRONICS (7 distinct models)
# ---------------------------------------------------------------------------
def build_smartphone():
    b = PropGlbBuilder("smartphone")
    al = m_metal(b, "aluminum", (0.20, 0.22, 0.26), 0.28)
    sc = m_screen(b, (0.08, 0.22, 0.38))
    b.rbox(0, 0.008, 0, 0.076, 0.010, 0.158, al, 0.004)
    b.box(0, 0.0135, 0, 0.068, 0.002, 0.144, sc)
    b.box(-0.018, 0.002, -0.055, 0.024, 0.003, 0.036, m_metal_dark(b)) # camera bump
    return b

def build_landline_phone():
    b = PropGlbBuilder("landline_phone")
    pl = m_plastic(b, "phone_gray", (0.24, 0.26, 0.28))
    bt = m_plastic(b, "phone_keys", (0.72, 0.74, 0.76))
    b.box(0, 0.042, 0, 0.18, 0.080, 0.21, pl)
    b.box(0.035, 0.086, 0.02, 0.075, 0.012, 0.095, pl)
    for r in range(4):
        for c in range(3):
            b.box(0.01 + c * 0.024, 0.094, -0.015 + r * 0.022, 0.016, 0.008, 0.014, bt)
    # Handset
    b.box(-0.052, 0.104, 0, 0.048, 0.034, 0.225, pl)
    b.box(-0.052, 0.092, -0.085, 0.052, 0.028, 0.052, pl)
    b.box(-0.052, 0.092, 0.085, 0.052, 0.028, 0.052, pl)
    return b

def build_laptop():
    b = PropGlbBuilder("laptop")
    al = m_metal(b, "laptop_alu", (0.48, 0.50, 0.54), 0.30)
    kb = m_plastic(b, "keys", (0.12, 0.13, 0.15))
    sc = m_screen(b, (0.10, 0.26, 0.42))
    b.box(0, 0.009, 0.05, 0.35, 0.018, 0.24, al)           # base
    b.box(0, 0.019, 0.015, 0.30, 0.004, 0.12, kb)          # keyboard
    b.box(0, 0.019, 0.115, 0.105, 0.002, 0.068, m_metal_dark(b)) # trackpad
    b.box(0, 0.128, -0.072, 0.35, 0.23, 0.012, al)         # lid
    b.box(0, 0.128, -0.065, 0.32, 0.20, 0.004, sc)         # screen
    return b

def build_desktop_monitor():
    b = PropGlbBuilder("desktop_monitor")
    bk = m_plastic(b, "mon_dark", (0.14, 0.15, 0.17))
    sc = m_screen(b, (0.08, 0.20, 0.34))
    b.box(0, 0.009, 0, 0.22, 0.016, 0.18, bk)              # stand base
    b.box(0, 0.14, -0.05, 0.055, 0.25, 0.032, bk)          # stand neck
    b.box(0, 0.29, -0.02, 0.62, 0.37, 0.034, bk)           # bezel
    b.box(0, 0.29, -0.001, 0.59, 0.34, 0.004, sc)          # LCD
    return b

def build_crt_tv():
    b = PropGlbBuilder("crt_tv")
    cs = m_plastic(b, "crt_case", (0.28, 0.28, 0.30))
    sc = m_screen(b, (0.05, 0.10, 0.16))
    sp = m_metal_dark(b)
    b.box(0, 0.24, -0.04, 0.58, 0.46, 0.36, cs)            # front cabinet
    b.box(0, 0.24, -0.26, 0.42, 0.34, 0.20, cs)            # rear CRT bulge
    b.box(-0.04, 0.25, 0.145, 0.42, 0.33, 0.016, sc)       # curved glass tube
    b.box(0.225, 0.25, 0.144, 0.08, 0.33, 0.012, sp)       # speaker grill
    for i in range(4):
        b.cyl(0.225, 0.36 - i * 0.055, 0.155, 0.014, 0.014, 0.014, 10, cs, axis='z')
    b.beam((-0.08, 0.47, -0.08), (-0.20, 0.72, -0.10), 0.008, m_metal(b))
    b.beam((0.08, 0.47, -0.08), (0.20, 0.72, -0.10), 0.008, m_metal(b))
    return b

def build_flat_tv():
    b = PropGlbBuilder("flat_tv")
    bk = m_plastic(b, "tv_black", (0.10, 0.11, 0.12))
    sc = m_screen(b, (0.08, 0.18, 0.30))
    st = m_metal(b, "tv_feet", (0.30, 0.32, 0.35), 0.35)
    b.box(0, 0.38, 0, 1.18, 0.68, 0.048, bk)
    b.box(0, 0.38, 0.026, 1.14, 0.64, 0.004, sc)
    for sx in (-0.42, 0.42):
        b.beam((sx, 0.05, 0), (sx, 0.008, 0.12), 0.022, st)
        b.beam((sx, 0.05, 0), (sx, 0.008, -0.12), 0.022, st)
    return b

def build_radio_receiver():
    b = PropGlbBuilder("radio_receiver")
    wd = m_wood(b, "radio_wood", (0.44, 0.28, 0.16))
    st = m_metal(b, "brushed_face", (0.66, 0.64, 0.60), 0.34)
    dk = m_metal_dark(b)
    dl = b.add_mat("dial_warm", (0.95, 0.78, 0.36, 1.0), 0.0, 0.35, emissive=(0.45, 0.32, 0.10))
    b.box(0, 0.095, 0, 0.32, 0.18, 0.15, wd)
    b.box(-0.04, 0.095, 0.078, 0.18, 0.12, 0.008, dk)      # speaker grill
    b.box(0.095, 0.125, 0.079, 0.09, 0.055, 0.006, dl)     # illuminated tuning dial
    b.cyl(0.07, 0.062, 0.088, 0.018, 0.018, 0.020, 12, st, axis='z')
    b.cyl(0.12, 0.062, 0.088, 0.018, 0.018, 0.020, 12, st, axis='z')
    b.beam((0.12, 0.185, -0.04), (-0.10, 0.42, -0.06), 0.007, st) # whip antenna
    return b


# ---------------------------------------------------------------------------
# 3. INTERIOR FURNITURE (10 distinct models)
# ---------------------------------------------------------------------------
def build_dining_table():
    b = PropGlbBuilder("dining_table")
    wd = m_wood(b, "oak_top", (0.58, 0.41, 0.25))
    wk = m_wood_dark(b)
    b.box(0, 0.75, 0, 1.65, 0.055, 0.90, wd)
    b.box(0, 0.70, 0, 1.48, 0.06, 0.74, wk)
    for sx in (-0.70, 0.70):
        for sz in (-0.34, 0.34):
            b.box(sx, 0.36, sz, 0.07, 0.72, 0.07, wk)
    return b

def build_office_desk():
    b = PropGlbBuilder("office_desk")
    top = m_wood(b, "desk_laminate", (0.64, 0.56, 0.44))
    mt = m_metal_dark(b)
    st = m_metal(b, "pull", (0.72, 0.74, 0.76), 0.32)
    b.box(0, 0.74, 0, 1.50, 0.045, 0.76, top)
    b.box(-0.70, 0.36, 0, 0.05, 0.72, 0.70, mt)            # left frame leg
    b.box(0.49, 0.36, 0, 0.44, 0.72, 0.70, mt)             # right drawer pedestal
    for i in range(3):
        y = 0.16 + i * 0.20
        b.box(0.49, y, 0.355, 0.40, 0.17, 0.018, top)
        b.box(0.49, y, 0.372, 0.12, 0.014, 0.016, st)
    b.box(-0.12, 0.48, -0.30, 1.12, 0.46, 0.024, mt)       # modesty panel
    return b

def build_wooden_chair():
    b = PropGlbBuilder("wooden_chair")
    wd = m_wood(b, "birch_wood", (0.54, 0.38, 0.23))
    for sx in (-0.19, 0.19):
        b.box(sx, 0.22, 0.18, 0.042, 0.44, 0.042, wd)
        b.box(sx, 0.46, -0.19, 0.042, 0.92, 0.042, wd)
    b.box(0, 0.455, 0, 0.44, 0.036, 0.44, wd)
    b.box(0, 0.68, -0.19, 0.38, 0.06, 0.024, wd)
    b.box(0, 0.84, -0.19, 0.38, 0.08, 0.024, wd)
    return b

def build_office_chair():
    b = PropGlbBuilder("office_chair")
    mt = m_metal_dark(b)
    fb = m_fabric(b, "mesh_charcoal", (0.20, 0.22, 0.26))
    for i in range(5):
        a = i * math.tau / 5.0
        tx, tz = math.cos(a) * 0.28, math.sin(a) * 0.28
        b.beam((0, 0.08, 0), (tx, 0.05, tz), 0.032, mt)
        b.cyl(tx, 0.025, tz, 0.026, 0.026, 0.022, 8, m_rubber(b), axis='x')
    b.cyl(0, 0.26, 0, 0.028, 0.028, 0.36, 10, mt)          # gas lift
    b.rbox(0, 0.46, 0, 0.50, 0.075, 0.48, fb, 0.016)       # seat cushion
    b.box(-0.26, 0.56, 0, 0.035, 0.20, 0.035, mt)
    b.box(0.26, 0.56, 0, 0.035, 0.20, 0.035, mt)
    b.box(-0.26, 0.66, 0.02, 0.06, 0.028, 0.28, mt)
    b.box(0.26, 0.66, 0.02, 0.06, 0.028, 0.28, mt)
    b.rbox(0, 0.78, -0.22, 0.46, 0.56, 0.07, fb, 0.018)    # backrest
    return b

def build_wardrobe():
    b = PropGlbBuilder("wardrobe")
    wd = m_wood(b, "wardrobe_oak", (0.50, 0.34, 0.20))
    wk = m_wood_dark(b)
    st = m_metal(b, "brass_knob", (0.74, 0.64, 0.38), 0.30)
    b.box(0, 0.98, 0, 1.30, 1.92, 0.58, wd)
    b.box(0, 1.96, 0.01, 1.36, 0.055, 0.62, wk)            # crown molding
    b.box(0, 0.04, 0, 1.24, 0.08, 0.54, wk)                # plinth
    b.box(-0.32, 1.00, 0.302, 0.61, 1.78, 0.028, wd)       # left door
    b.box(0.32, 1.00, 0.302, 0.61, 1.78, 0.028, wd)        # right door
    b.sphere(-0.06, 1.02, 0.328, 0.018, 0.018, 0.018, 6, 8, st)
    b.sphere(0.06, 1.02, 0.328, 0.018, 0.018, 0.018, 6, 8, st)
    return b

def build_sofa_3seat():
    b = PropGlbBuilder("sofa_3seat")
    fb = m_fabric(b, "sofa_bluegray", (0.32, 0.39, 0.46))
    cu = m_fabric(b, "cushion_lt", (0.42, 0.49, 0.56))
    wd = m_wood_dark(b)
    for sx in (-0.98, 0.98):
        for sz in (-0.36, 0.36):
            b.box(sx, 0.055, sz, 0.065, 0.11, 0.065, wd)
    b.box(0, 0.24, 0, 2.15, 0.26, 0.88, fb)                # base frame
    b.rbox(-0.98, 0.52, 0, 0.20, 0.38, 0.88, fb, 0.025)    # left arm
    b.rbox(0.98, 0.52, 0, 0.20, 0.38, 0.88, fb, 0.025)     # right arm
    b.rbox(0, 0.66, -0.34, 2.10, 0.58, 0.22, fb, 0.03)     # back frame
    for i in (-1, 0, 1):
        b.rbox(i * 0.59, 0.42, 0.06, 0.57, 0.14, 0.66, cu, 0.025)
        b.rbox(i * 0.59, 0.70, -0.18, 0.56, 0.42, 0.15, cu, 0.025)
    return b

def build_armchair():
    b = PropGlbBuilder("armchair")
    fb = m_fabric(b, "armchair_olive", (0.36, 0.42, 0.32))
    wd = m_wood_dark(b)
    for sx in (-0.34, 0.34):
        for sz in (-0.32, 0.32):
            b.box(sx, 0.06, sz, 0.055, 0.12, 0.055, wd)
    b.box(0, 0.24, 0, 0.86, 0.24, 0.82, fb)
    b.rbox(-0.36, 0.50, 0, 0.16, 0.36, 0.82, fb, 0.022)
    b.rbox(0.36, 0.50, 0, 0.16, 0.36, 0.82, fb, 0.022)
    b.rbox(0, 0.66, -0.30, 0.82, 0.56, 0.20, fb, 0.025)
    b.rbox(0, 0.42, 0.05, 0.58, 0.15, 0.64, fb, 0.025)
    return b

def build_bed_double():
    b = PropGlbBuilder("bed_double")
    wd = m_wood(b, "bed_frame", (0.46, 0.31, 0.19))
    mt = m_fabric(b, "mattress", (0.88, 0.87, 0.84))
    bl = m_fabric(b, "blanket", (0.36, 0.46, 0.58))
    b.box(0, 0.18, 0, 1.72, 0.22, 2.12, wd)
    b.box(0, 0.56, -1.03, 1.74, 1.06, 0.08, wd)            # headboard
    b.box(0, 0.30, 1.03, 1.74, 0.48, 0.07, wd)             # footboard
    b.rbox(0, 0.39, 0, 1.60, 0.22, 1.98, mt, 0.03)         # mattress
    b.rbox(0, 0.46, 0.26, 1.62, 0.14, 1.44, bl, 0.03)      # duvet
    b.rbox(-0.40, 0.56, -0.74, 0.62, 0.12, 0.36, mt, 0.035) # pillow L
    b.rbox(0.40, 0.56, -0.74, 0.62, 0.12, 0.36, mt, 0.035)  # pillow R
    return b

def build_bookshelf():
    b = PropGlbBuilder("bookshelf")
    wd = m_wood(b, "shelf_pine", (0.55, 0.39, 0.24))
    b.box(-0.48, 0.92, 0, 0.04, 1.84, 0.34, wd)
    b.box(0.48, 0.92, 0, 0.04, 1.84, 0.34, wd)
    b.box(0, 0.92, -0.155, 0.96, 1.84, 0.024, m_wood_dark(b))
    for i in range(6):
        y = 0.06 + i * 0.34
        b.box(0, y, 0, 0.96, 0.032, 0.33, wd)
    # A few colorful books for silhouette richness
    colors = [(0.62, 0.18, 0.18), (0.20, 0.38, 0.58), (0.26, 0.48, 0.30), (0.72, 0.58, 0.24)]
    rng = random.Random(42)
    for row in range(1, 5):
        by = 0.076 + row * 0.34
        x = -0.38
        while x < 0.34:
            bw = rng.uniform(0.035, 0.065)
            bh = rng.uniform(0.18, 0.25)
            c = rng.choice(colors)
            b.box(x, by + bh * 0.5, 0.02, bw, bh, 0.22, b.add_mat(f"bk_{row}_{x:.2f}", (*c, 1.0), 0.0, 0.82))
            x += bw + rng.uniform(0.01, 0.04)
    return b

def build_nightstand():
    b = PropGlbBuilder("nightstand")
    wd = m_wood(b, "ns_wood", (0.50, 0.35, 0.22))
    st = m_metal(b, "knob", (0.72, 0.64, 0.42), 0.30)
    b.box(0, 0.28, 0, 0.52, 0.48, 0.44, wd)
    b.box(0, 0.535, 0, 0.56, 0.034, 0.48, wd)
    for sx in (-0.21, 0.21):
        for sz in (-0.17, 0.17):
            b.box(sx, 0.02, sz, 0.045, 0.04, 0.045, m_wood_dark(b))
    for i, y in enumerate((0.18, 0.39)):
        b.box(0, y, 0.228, 0.46, 0.17, 0.018, wd)
        b.sphere(0, y, 0.248, 0.016, 0.016, 0.016, 6, 8, st)
    return b


# ---------------------------------------------------------------------------
# 4. STREET & URBAN (8 distinct models)
# ---------------------------------------------------------------------------
def build_trash_bin():
    b = PropGlbBuilder("trash_bin")
    mt = m_metal(b, "bin_green", (0.20, 0.36, 0.26), 0.52)
    dk = m_metal_dark(b)
    b.box(-0.24, 0.42, 0, 0.04, 0.84, 0.04, dk)
    b.box(0.24, 0.42, 0, 0.04, 0.84, 0.04, dk)
    b.cyl(0, 0.48, 0, 0.17, 0.20, 0.52, 12, mt)
    b.cyl(0, 0.745, 0, 0.205, 0.205, 0.025, 12, dk)
    return b

def build_park_lamp_ornate():
    b = PropGlbBuilder("park_lamp_ornate")
    ir = m_metal(b, "cast_iron", (0.14, 0.16, 0.17), 0.48)
    gl = b.add_mat("lantern_glow", (1.0, 0.94, 0.74, 0.85), 0.0, 0.15, emissive=(0.95, 0.82, 0.48))
    b.cyl(0, 0.22, 0, 0.22, 0.14, 0.44, 10, ir)
    b.cyl(0, 1.85, 0, 0.075, 0.048, 2.86, 10, ir)
    b.cyl(0, 3.30, 0, 0.10, 0.14, 0.12, 8, ir)
    b.cyl(0, 3.55, 0, 0.12, 0.18, 0.38, 6, gl)
    b.cyl(0, 3.82, 0, 0.24, 0.02, 0.18, 6, ir)
    return b

def build_road_sign_stop():
    b = PropGlbBuilder("road_sign_stop")
    st = m_metal(b, "pole_galv", (0.64, 0.66, 0.68), 0.40)
    rd = b.add_mat("sign_red", (0.76, 0.12, 0.12, 1.0), 0.0, 0.42)
    wh = b.add_mat("sign_white", (0.94, 0.94, 0.94, 1.0), 0.0, 0.45)
    b.cyl(0, 1.25, 0, 0.036, 0.036, 2.50, 10, st)
    b.cyl(0, 2.28, 0.04, 0.36, 0.36, 0.025, 8, wh, axis='z')
    b.cyl(0, 2.28, 0.056, 0.32, 0.32, 0.012, 8, rd, axis='z')
    return b

def build_road_sign_info():
    b = PropGlbBuilder("road_sign_info")
    st = m_metal(b, "pole_galv", (0.64, 0.66, 0.68), 0.40)
    bl = b.add_mat("sign_blue", (0.10, 0.32, 0.66, 1.0), 0.0, 0.40)
    wh = b.add_mat("sign_white", (0.94, 0.94, 0.94, 1.0), 0.0, 0.45)
    b.cyl(0, 1.28, 0, 0.036, 0.036, 2.56, 10, st)
    b.box(0, 2.30, 0.04, 0.62, 0.62, 0.025, wh)
    b.box(0, 2.30, 0.056, 0.56, 0.56, 0.010, bl)
    b.box(0, 2.30, 0.064, 0.24, 0.32, 0.008, wh)
    return b

def build_fence_metal_panel():
    b = PropGlbBuilder("fence_metal_panel")
    ir = m_metal(b, "fence_iron", (0.18, 0.20, 0.22), 0.52)
    b.box(-1.2, 0.85, 0, 0.08, 1.70, 0.08, ir)
    b.box(1.2, 0.85, 0, 0.08, 1.70, 0.08, ir)
    b.box(0, 0.28, 0, 2.40, 0.05, 0.05, ir)
    b.box(0, 1.48, 0, 2.40, 0.05, 0.05, ir)
    for i in range(11):
        x = -1.0 + i * 0.20
        b.box(x, 0.90, 0, 0.028, 1.45, 0.028, ir)
    return b

def build_fence_concrete():
    b = PropGlbBuilder("fence_concrete")
    cn = m_concrete(b, (0.64, 0.63, 0.60))
    cd = m_concrete(b, (0.52, 0.52, 0.50))
    b.box(-1.45, 1.05, 0, 0.22, 2.10, 0.24, cd)
    b.box(1.45, 1.05, 0, 0.22, 2.10, 0.24, cd)
    b.box(0, 0.95, 0, 2.74, 1.70, 0.14, cn)
    b.box(0, 1.88, 0, 2.86, 0.16, 0.20, cd)
    for x in (-0.85, 0.0, 0.85):
        b.box(x, 0.95, 0.075, 0.68, 1.24, 0.03, cd)
    return b

def build_bus_shelter_v25():
    b = PropGlbBuilder("bus_shelter_v25")
    st = m_metal(b, "shelter_steel", (0.28, 0.34, 0.40), 0.42)
    gl = m_glass(b, (0.68, 0.82, 0.90), 0.48)
    wd = m_wood(b, "bench_slats", (0.56, 0.39, 0.24))
    for sx in (-1.9, 1.9):
        b.box(sx, 1.25, -0.78, 0.09, 2.50, 0.09, st)
        b.box(sx, 1.25, 0.62, 0.09, 2.50, 0.09, st)
        b.box(sx, 1.20, -0.08, 0.03, 2.00, 1.32, gl)
    b.box(0, 2.54, -0.06, 4.18, 0.10, 1.74, st)            # roof canopy
    b.box(0, 1.25, -0.78, 3.74, 2.06, 0.03, gl)            # rear glass
    b.box(0, 0.46, -0.45, 2.80, 0.06, 0.44, wd)            # wooden bench
    b.box(-1.1, 0.22, -0.45, 0.06, 0.44, 0.36, st)
    b.box(1.1, 0.22, -0.45, 0.06, 0.44, 0.36, st)
    return b

def build_fire_hydrant():
    b = PropGlbBuilder("fire_hydrant")
    rd = m_metal(b, "hydrant_red", (0.76, 0.14, 0.12), 0.38)
    st = m_metal(b, "brass_cap", (0.74, 0.66, 0.38), 0.30)
    b.cyl(0, 0.06, 0, 0.16, 0.14, 0.12, 10, rd)
    b.cyl(0, 0.36, 0, 0.11, 0.11, 0.48, 12, rd)
    b.cyl(0, 0.62, 0, 0.135, 0.135, 0.05, 12, rd)
    b.sphere(0, 0.68, 0, 0.11, 0.08, 0.11, 6, 10, rd)
    b.cyl(0, 0.77, 0, 0.032, 0.032, 0.05, 6, st)
    b.cyl(0, 0.48, 0.12, 0.048, 0.048, 0.07, 8, st, axis='z')
    b.cyl(-0.12, 0.48, 0, 0.038, 0.038, 0.06, 8, st, axis='x')
    b.cyl(0.12, 0.48, 0, 0.038, 0.038, 0.06, 8, st, axis='x')
    return b


# ---------------------------------------------------------------------------
# 5. MEDICAL (5 distinct models)
# ---------------------------------------------------------------------------
def build_stretcher():
    b = PropGlbBuilder("stretcher")
    al = m_metal(b, "alu_frame", (0.72, 0.75, 0.78), 0.28)
    cv = m_fabric(b, "canvas_orange", (0.82, 0.34, 0.14))
    rb = m_rubber(b)
    b.box(0, 0.78, 0, 0.68, 0.06, 2.02, cv)
    for sx in (-0.34, 0.34):
        b.cyl(sx, 0.78, 0, 0.022, 0.022, 2.28, 8, al, axis='z')
        b.beam((sx, 0.76, -0.78), (sx, 0.14, -0.58), 0.032, al)
        b.beam((sx, 0.76, 0.78), (sx, 0.14, 0.58), 0.032, al)
        for sz in (-0.58, 0.58):
            b.cyl(sx, 0.07, sz, 0.07, 0.07, 0.038, 12, rb, axis='x')
    return b

def build_medicine_cabinet():
    b = PropGlbBuilder("medicine_cabinet")
    wh = m_metal(b, "med_white", (0.90, 0.93, 0.94), 0.28)
    gl = m_glass(b, (0.78, 0.90, 0.92), 0.45)
    rd = b.add_mat("med_cross", (0.82, 0.12, 0.12, 1.0), 0.0, 0.38)
    b.box(0, 0.92, 0, 0.98, 1.76, 0.46, wh)
    b.box(-0.24, 1.24, 0.236, 0.42, 0.92, 0.014, gl)
    b.box(0.24, 1.24, 0.236, 0.42, 0.92, 0.014, gl)
    for y in (0.95, 1.25, 1.55):
        b.box(0, y, 0.02, 0.92, 0.022, 0.38, wh)
    b.box(0, 0.42, 0.242, 0.06, 0.18, 0.010, rd)
    b.box(0, 0.42, 0.242, 0.18, 0.06, 0.010, rd)
    return b

def build_hospital_bed():
    b = PropGlbBuilder("hospital_bed")
    wh = m_metal(b, "frame_white", (0.86, 0.89, 0.90), 0.30)
    mt = m_fabric(b, "sheet_blue", (0.68, 0.80, 0.88))
    rb = m_rubber(b)
    b.box(0, 0.54, 0, 1.04, 0.08, 2.08, wh)
    b.rbox(0, 0.68, 0, 0.98, 0.20, 1.96, mt, 0.03)
    b.rbox(0, 0.82, -0.74, 0.72, 0.12, 0.36, m_fabric(b, "pillow", (0.94, 0.94, 0.94)), 0.03)
    b.box(0, 0.84, -1.04, 1.04, 0.62, 0.06, wh)
    b.box(0, 0.70, 1.04, 1.04, 0.44, 0.06, wh)
    for sx in (-0.52, 0.52):
        b.box(sx, 0.86, 0.0, 0.03, 0.26, 1.24, wh)          # side guardrails
        for sz in (-0.90, 0.90):
            b.box(sx * 0.9, 0.30, sz, 0.055, 0.44, 0.055, wh)
            b.cyl(sx * 0.9, 0.06, sz, 0.06, 0.06, 0.035, 10, rb, axis='x')
    return b

def build_iv_drip_stand():
    b = PropGlbBuilder("iv_drip_stand")
    st = m_metal(b, "chrome", (0.82, 0.84, 0.86), 0.18)
    bg = m_glass(b, (0.82, 0.92, 0.96), 0.60)
    for i in range(5):
        a = i * math.tau / 5.0
        tx, tz = math.cos(a) * 0.28, math.sin(a) * 0.28
        b.beam((0, 0.10, 0), (tx, 0.05, tz), 0.024, st)
        b.cyl(tx, 0.025, tz, 0.025, 0.025, 0.020, 8, m_rubber(b), axis='x')
    b.cyl(0, 0.98, 0, 0.016, 0.014, 1.80, 10, st)
    b.beam((-0.18, 1.88, 0), (0.18, 1.88, 0), 0.012, st)
    b.box(-0.14, 1.66, 0, 0.08, 0.20, 0.04, bg)            # saline bag
    return b

def build_ecg_monitor():
    b = PropGlbBuilder("ecg_monitor")
    wh = m_plastic(b, "med_plastic", (0.86, 0.88, 0.90))
    mt = m_metal(b, "stand", (0.64, 0.67, 0.70), 0.30)
    sc = b.add_mat("ecg_screen", (0.04, 0.10, 0.08, 1.0), 0.1, 0.12, emissive=(0.10, 0.72, 0.32))
    for sx in (-0.22, 0.22):
        for sz in (-0.22, 0.22):
            b.cyl(sx, 0.03, sz, 0.03, 0.03, 0.024, 8, m_rubber(b), axis='x')
    b.box(0, 0.08, 0, 0.50, 0.04, 0.50, mt)
    b.cyl(0, 0.62, 0, 0.026, 0.026, 1.08, 10, mt)
    b.box(0, 1.24, 0, 0.38, 0.28, 0.22, wh)
    b.box(0, 1.25, 0.114, 0.30, 0.20, 0.008, sc)
    return b


# ---------------------------------------------------------------------------
# 6. INDUSTRIAL (6 distinct models)
# ---------------------------------------------------------------------------
def build_wooden_crate():
    b = PropGlbBuilder("wooden_crate")
    wd = m_wood(b, "crate_pine", (0.60, 0.45, 0.27))
    wk = m_wood_dark(b)
    b.box(0, 0.42, 0, 0.92, 0.80, 0.92, wd)
    for sx in (-0.43, 0.43):
        for sz in (-0.43, 0.43):
            b.box(sx, 0.42, sz, 0.09, 0.84, 0.09, wk)
    for z in (-0.465, 0.465):
        b.beam((-0.38, 0.08, z), (0.38, 0.76, z), 0.055, wk)
    b.box(0, 0.845, 0, 0.94, 0.045, 0.94, wk)
    return b

def build_shipping_container():
    b = PropGlbBuilder("shipping_container")
    bl = m_metal(b, "cont_blue", (0.16, 0.34, 0.52), 0.58)
    dk = m_metal_dark(b)
    b.box(0, 1.30, 0, 2.44, 2.58, 6.06, bl)
    for z in (-2.7, -2.1, -1.5, -0.9, -0.3, 0.3, 0.9, 1.5, 2.1, 2.7):
        b.box(1.23, 1.30, z, 0.04, 2.32, 0.14, bl)
        b.box(-1.23, 1.30, z, 0.04, 2.32, 0.14, bl)
    for sx in (-1.21, 1.21):
        for sz in (-3.02, 3.02):
            b.box(sx, 1.30, sz, 0.14, 2.60, 0.14, dk)
    b.box(-0.45, 1.30, 3.05, 0.04, 2.20, 0.04, dk)
    b.box(0.45, 1.30, 3.05, 0.04, 2.20, 0.04, dk)
    return b

def build_wooden_pallet():
    b = PropGlbBuilder("wooden_pallet")
    wd = m_wood(b, "pallet_wood", (0.64, 0.50, 0.32))
    for x in (-0.52, 0.0, 0.52):
        b.box(x, 0.055, 0, 0.12, 0.09, 1.00, wd)
    for i in range(6):
        z = -0.44 + i * 0.176
        b.box(0, 0.115, z, 1.20, 0.026, 0.11, wd)
    for z in (-0.44, 0.0, 0.44):
        b.box(0, 0.012, z, 1.20, 0.022, 0.11, wd)
    return b

def build_oil_barrel():
    b = PropGlbBuilder("oil_barrel")
    bl = m_metal(b, "drum_steel", (0.20, 0.38, 0.54), 0.46)
    b.cyl(0, 0.44, 0, 0.29, 0.29, 0.88, 18, bl)
    for y in (0.18, 0.44, 0.70, 0.87, 0.01):
        b.cyl(0, y, 0, 0.305, 0.305, 0.026, 18, bl)
    b.cyl(0.12, 0.89, 0.08, 0.032, 0.032, 0.024, 8, m_metal_dark(b))
    return b

def build_generator_unit():
    b = PropGlbBuilder("generator_unit")
    yw = m_metal(b, "gen_yellow", (0.80, 0.62, 0.14), 0.45)
    dk = m_metal_dark(b)
    b.box(0, 0.10, 0, 1.80, 0.18, 0.92, dk)                # skid base
    b.box(0, 0.64, 0, 1.66, 0.90, 0.82, yw)                # housing
    b.box(0.84, 0.66, 0, 0.04, 0.54, 0.56, dk)             # control panel
    b.box(-0.42, 0.64, 0.42, 0.54, 0.46, 0.02, dk)         # louver vent
    b.cyl(0.28, 1.24, -0.14, 0.055, 0.055, 0.36, 10, dk)   # exhaust stack
    return b

def build_forklift_pallet_jack():
    b = PropGlbBuilder("forklift_pallet_jack")
    orng = m_metal(b, "jack_orange", (0.86, 0.38, 0.10), 0.42)
    dk = m_metal_dark(b)
    rb = m_rubber(b)
    for sx in (-0.20, 0.20):
        b.box(sx, 0.08, 0.38, 0.16, 0.055, 1.15, orng)     # forks
        b.cyl(sx, 0.042, 0.86, 0.042, 0.042, 0.08, 10, rb, axis='x')
    b.box(0, 0.26, -0.26, 0.54, 0.38, 0.28, orng)          # pump housing
    b.cyl(0, 0.09, -0.34, 0.09, 0.09, 0.06, 12, rb, axis='x')
    b.beam((0, 0.36, -0.36), (0, 1.12, -0.44), 0.036, dk)  # steering handle
    b.beam((-0.14, 1.12, -0.44), (0.14, 1.12, -0.44), 0.032, orng)
    return b


# ---------------------------------------------------------------------------
# 7. PUBLIC / SHOP / SCHOOL / OFFICE / DECOR (6 distinct models)
# ---------------------------------------------------------------------------
def build_shop_shelf():
    b = PropGlbBuilder("shop_shelf")
    mt = m_metal(b, "shelf_white", (0.84, 0.86, 0.88), 0.38)
    b.box(0, 0.98, -0.02, 1.80, 1.96, 0.04, mt)
    for i in range(5):
        y = 0.14 + i * 0.42
        b.box(0, y, 0.20, 1.80, 0.035, 0.42, mt)
        b.box(0, y, -0.24, 1.80, 0.035, 0.42, mt)
    return b

def build_checkout_counter():
    b = PropGlbBuilder("checkout_counter")
    bl = m_plastic(b, "counter_blue", (0.18, 0.34, 0.54))
    bt = m_rubber(b)
    st = m_metal(b, "chrome", (0.76, 0.78, 0.80), 0.22)
    b.box(0, 0.44, 0, 2.20, 0.88, 0.78, bl)
    b.box(-0.32, 0.895, 0, 1.38, 0.03, 0.58, bt)           # conveyor belt
    b.box(0.76, 1.04, 0, 0.40, 0.32, 0.34, m_plastic(b, "pos", (0.16, 0.18, 0.20)))
    b.box(0.76, 1.24, 0, 0.26, 0.20, 0.04, m_screen(b))    # POS display
    b.box(-1.02, 0.89, 0, 0.14, 0.04, 0.68, st)
    return b

def build_school_desk():
    b = PropGlbBuilder("school_desk")
    wd = m_wood(b, "desk_beech", (0.68, 0.54, 0.36))
    mt = m_metal(b, "frame_green", (0.28, 0.40, 0.34), 0.48)
    b.box(0, 0.74, 0, 1.20, 0.036, 0.52, wd)
    b.box(0, 0.64, -0.04, 1.08, 0.03, 0.34, mt)            # book shelf
    for sx in (-0.52, 0.52):
        b.box(sx, 0.37, -0.20, 0.035, 0.74, 0.035, mt)
        b.box(sx, 0.37, 0.20, 0.035, 0.74, 0.035, mt)
    return b

def build_chalkboard():
    b = PropGlbBuilder("chalkboard")
    wd = m_wood(b, "frame_oak", (0.52, 0.36, 0.22))
    gn = b.add_mat("slate_green", (0.14, 0.28, 0.20, 1.0), 0.0, 0.90)
    b.box(0, 1.45, 0, 3.20, 1.26, 0.055, wd)
    b.box(0, 1.45, 0.032, 3.04, 1.10, 0.012, gn)
    b.box(0, 0.81, 0.08, 3.12, 0.04, 0.12, wd)             # chalk tray
    return b

def build_filing_cabinet():
    b = PropGlbBuilder("filing_cabinet")
    mt = m_metal(b, "cab_gray", (0.52, 0.55, 0.58), 0.40)
    st = m_metal(b, "handle", (0.78, 0.80, 0.82), 0.26)
    b.box(0, 0.66, 0, 0.48, 1.32, 0.62, mt)
    for i in range(4):
        y = 0.18 + i * 0.32
        b.box(0, y, 0.318, 0.42, 0.27, 0.016, mt)
        b.box(0, y + 0.04, 0.335, 0.14, 0.022, 0.018, st)
    return b

def build_park_fountain():
    b = PropGlbBuilder("park_fountain")
    cn = m_concrete(b, (0.68, 0.66, 0.62))
    wt = m_glass(b, (0.28, 0.62, 0.78), 0.72)
    b.cyl(0, 0.28, 0, 1.85, 1.92, 0.56, 16, cn)            # outer basin
    b.cyl(0, 0.52, 0, 1.72, 1.72, 0.04, 16, wt)            # water surface
    b.cyl(0, 0.88, 0, 0.32, 0.26, 0.96, 12, cn)            # central column
    b.cyl(0, 1.38, 0, 0.56, 0.74, 0.18, 14, cn)            # upper bowl
    b.cyl(0, 1.46, 0, 0.66, 0.66, 0.03, 14, wt)            # upper water
    b.sphere(0, 1.66, 0, 0.14, 0.22, 0.14, 6, 10, cn)      # finial
    return b


# ---------------------------------------------------------------------------
# Procedural 512x512 Seamless PBR Texture Sets (6 materials = 18 PNG files)
# ---------------------------------------------------------------------------
def _make_normal_from_height(h_img: Image.Image, strength: float = 2.4) -> Image.Image:
    w, h = h_img.size
    src = h_img.load()
    nrm = Image.new("RGB", (w, h))
    dst = nrm.load()
    for y in range(h):
        ym = (y - 1) % h
        yp = (y + 1) % h
        for x in range(w):
            xm = (x - 1) % w
            xp = (x + 1) % w
            dx = (src[xp, y] - src[xm, y]) * strength / 255.0
            dy = (src[x, yp] - src[x, ym]) * strength / 255.0
            nx, ny, nz = -dx, -dy, 1.0
            inv = 1.0 / math.sqrt(nx * nx + ny * ny + nz * nz)
            dst[x, y] = (
                int((nx * inv * 0.5 + 0.5) * 255),
                int((ny * inv * 0.5 + 0.5) * 255),
                int((nz * inv * 0.5 + 0.5) * 255),
            )
    return nrm

def generate_pbr_sets():
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    S = 512
    specs = {
        "wood_oak":        ((146, 104, 64), 178, 3.0),
        "plastic_matte":   ((122, 126, 132), 118, 1.2),
        "glass_tinted":    ((178, 214, 224), 24,  0.6),
        "fabric_weave":    ((102, 114, 128), 238, 2.8),
        "concrete_smooth": ((164, 162, 156), 226, 2.4),
        "metal_brushed":   ((158, 162, 168), 88,  1.8),
    }
    for name, (base_rgb, rough_base, n_str) in specs.items():
        rng = random.Random(hash(name) & 0xFFFF)
        alb = Image.new("RGB", (S, S), base_rgb)
        hgt = Image.new("L", (S, S), 128)
        rgh = Image.new("L", (S, S), rough_base)
        da, dh, dr = ImageDraw.Draw(alb), ImageDraw.Draw(hgt), ImageDraw.Draw(rgh)

        if name == "wood_oak":
            for y in range(0, S, 3):
                dv = rng.randint(-20, 20)
                c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                da.line([(0, y), (S, y)], fill=c, width=3)
                dh.line([(0, y), (S, y)], fill=max(0, min(255, 128 + dv * 2)), width=2)
                dr.line([(0, y), (S, y)], fill=max(0, min(255, rough_base + dv)), width=2)
        elif name == "fabric_weave":
            for y in range(0, S, 8):
                for x in range(0, S, 8):
                    alt = ((x // 8) + (y // 8)) % 2 == 0
                    dv = 14 if alt else -14
                    c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                    da.rectangle([x, y, x + 7, y + 7], fill=c)
                    dh.rectangle([x, y, x + 7, y + 7], fill=148 if alt else 108)
        elif name == "metal_brushed":
            for y in range(S):
                dv = rng.randint(-12, 12)
                c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                da.line([(0, y), (S, y)], fill=c, width=1)
                dh.line([(0, y), (S, y)], fill=128 + dv * 2, width=1)
                dr.line([(0, y), (S, y)], fill=max(0, min(255, rough_base + dv)), width=1)
        elif name == "concrete_smooth":
            for _ in range(900):
                px, py = rng.randint(0, S - 1), rng.randint(0, S - 1)
                rad = rng.randint(3, 18)
                dv = rng.randint(-18, 18)
                c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                da.ellipse([px - rad, py - rad, px + rad, py + rad], fill=c)
                dh.ellipse([px - rad, py - rad, px + rad, py + rad], fill=max(0, min(255, 128 + dv)))
            alb = alb.filter(ImageFilter.GaussianBlur(1.2))
            hgt = hgt.filter(ImageFilter.GaussianBlur(1.5))
        elif name == "plastic_matte":
            for _ in range(1800):
                px, py = rng.randint(0, S - 1), rng.randint(0, S - 1)
                dv = rng.randint(-8, 8)
                c = tuple(max(0, min(255, base_rgb[i] + dv)) for i in range(3))
                da.point((px, py), fill=c)
                dh.point((px, py), fill=128 + dv * 2)
        else:  # glass_tinted
            for i in range(0, S, 64):
                da.line([(i, 0), (i + 64, S)], fill=(196, 226, 234), width=18)
            alb = alb.filter(ImageFilter.GaussianBlur(6.0))

        nrm = _make_normal_from_height(hgt, n_str)
        alb.save(TEX_DIR / f"{name}_albedo.png")
        nrm.save(TEX_DIR / f"{name}_normal.png")
        rgh.save(TEX_DIR / f"{name}_roughness.png")
    print(f"Generated 6 PBR texture sets (18 PNGs) in {TEX_DIR}")


# ---------------------------------------------------------------------------
# Catalog: (category, id, builder_fn, material_tag, flags_list)
# ---------------------------------------------------------------------------
CATALOG = [
    # Household (10)
    ("household", "kettle",          build_kettle,          "metal_brushed",   ["inspect", "move", "use"]),
    ("household", "pot_pan_set",     build_pot_pan_set,     "metal_brushed",   ["inspect", "move"]),
    ("household", "dinner_plates",   build_dinner_plates,   "plastic_matte",   ["inspect", "move"]),
    ("household", "mug_cup",         build_mug_cup,         "plastic_matte",   ["inspect", "move", "use"]),
    ("household", "microwave",       build_microwave,       "metal_brushed",   ["inspect", "open", "use"]),
    ("household", "fridge",          build_fridge,          "metal_brushed",   ["inspect", "open", "use"]),
    ("household", "washing_machine", build_washing_machine, "metal_brushed",   ["inspect", "open", "use"]),
    ("household", "toolbox",         build_toolbox,         "metal_brushed",   ["inspect", "open", "move"]),
    ("household", "hammer_wrench",   build_hammer_wrench,   "metal_brushed",   ["inspect", "move", "use"]),
    ("household", "floor_lamp",      build_floor_lamp,      "fabric_weave",    ["inspect", "use"]),
    # Electronics (7)
    ("electronics", "smartphone",      build_smartphone,      "glass_tinted",  ["inspect", "move", "use"]),
    ("electronics", "landline_phone",  build_landline_phone,  "plastic_matte", ["inspect", "use"]),
    ("electronics", "laptop",          build_laptop,          "metal_brushed", ["inspect", "open", "move", "use"]),
    ("electronics", "desktop_monitor", build_desktop_monitor, "plastic_matte", ["inspect", "use"]),
    ("electronics", "crt_tv",          build_crt_tv,          "plastic_matte", ["inspect", "use"]),
    ("electronics", "flat_tv",         build_flat_tv,         "glass_tinted",  ["inspect", "use"]),
    ("electronics", "radio_receiver",  build_radio_receiver,  "wood_oak",      ["inspect", "move", "use"]),
    # Furniture (10)
    ("furniture", "dining_table",  build_dining_table,  "wood_oak",     ["inspect"]),
    ("furniture", "office_desk",   build_office_desk,   "wood_oak",     ["inspect", "open"]),
    ("furniture", "wooden_chair",  build_wooden_chair,  "wood_oak",     ["inspect", "move"]),
    ("furniture", "office_chair",  build_office_chair,  "fabric_weave", ["inspect", "move"]),
    ("furniture", "wardrobe",      build_wardrobe,      "wood_oak",     ["inspect", "open"]),
    ("furniture", "sofa_3seat",    build_sofa_3seat,    "fabric_weave", ["inspect"]),
    ("furniture", "armchair",      build_armchair,      "fabric_weave", ["inspect", "move"]),
    ("furniture", "bed_double",    build_bed_double,    "fabric_weave", ["inspect"]),
    ("furniture", "bookshelf",     build_bookshelf,     "wood_oak",     ["inspect"]),
    ("furniture", "nightstand",    build_nightstand,    "wood_oak",     ["inspect", "open"]),
    # Street & Urban (8)
    ("street", "trash_bin",         build_trash_bin,         "metal_brushed",   ["inspect", "open"]),
    ("street", "park_lamp_ornate",  build_park_lamp_ornate,  "metal_brushed",   ["inspect", "use"]),
    ("street", "road_sign_stop",    build_road_sign_stop,    "metal_brushed",   ["inspect"]),
    ("street", "road_sign_info",    build_road_sign_info,    "metal_brushed",   ["inspect"]),
    ("street", "fence_metal_panel", build_fence_metal_panel, "metal_brushed",   ["inspect"]),
    ("street", "fence_concrete",    build_fence_concrete,    "concrete_smooth", ["inspect"]),
    ("street", "bus_shelter_v25",   build_bus_shelter_v25,   "glass_tinted",    ["inspect"]),
    ("street", "fire_hydrant",      build_fire_hydrant,      "metal_brushed",   ["inspect"]),
    # Medical (5)
    ("medical", "stretcher",        build_stretcher,        "metal_brushed", ["inspect", "move"]),
    ("medical", "medicine_cabinet", build_medicine_cabinet, "glass_tinted",  ["inspect", "open", "use"]),
    ("medical", "hospital_bed",     build_hospital_bed,     "fabric_weave",  ["inspect"]),
    ("medical", "iv_drip_stand",    build_iv_drip_stand,    "metal_brushed", ["inspect", "move"]),
    ("medical", "ecg_monitor",      build_ecg_monitor,      "plastic_matte", ["inspect", "use"]),
    # Industrial (6)
    ("industrial", "wooden_crate",        build_wooden_crate,        "wood_oak",      ["inspect", "open", "move"]),
    ("industrial", "shipping_container",  build_shipping_container,  "metal_brushed", ["inspect", "open"]),
    ("industrial", "wooden_pallet",       build_wooden_pallet,       "wood_oak",      ["inspect", "move"]),
    ("industrial", "oil_barrel",          build_oil_barrel,          "metal_brushed", ["inspect", "move"]),
    ("industrial", "generator_unit",      build_generator_unit,      "metal_brushed", ["inspect", "use"]),
    ("industrial", "forklift_pallet_jack",build_forklift_pallet_jack,"metal_brushed", ["inspect", "move"]),
    # Public / Shop / School / Office / Decor (6)
    ("public", "shop_shelf",       build_shop_shelf,       "metal_brushed",   ["inspect"]),
    ("public", "checkout_counter", build_checkout_counter, "plastic_matte",   ["inspect", "use"]),
    ("public", "school_desk",      build_school_desk,      "wood_oak",        ["inspect"]),
    ("public", "chalkboard",       build_chalkboard,       "wood_oak",        ["inspect"]),
    ("public", "filing_cabinet",   build_filing_cabinet,   "metal_brushed",   ["inspect", "open"]),
    ("public", "park_fountain",    build_park_fountain,    "concrete_smooth", ["inspect", "use"]),
]


def main():
    generate_pbr_sets()
    entries = []
    total_bytes = 0
    total_tris = 0
    for cat, pid, fn, mat_tag, flags in CATALOG:
        builder = fn()
        rel = f"assets/models/props_v25/{cat}/{pid}.glb"
        out_path = ROOT / rel
        stats = builder.write(out_path)
        total_bytes += stats["bytes"]
        total_tris += stats["tris"]
        entries.append({
            "id": pid,
            "category": cat,
            "file": rel,
            "material": mat_tag,
            "interactive": flags,
            **stats,
        })
    manifest = {
        "version": "25.0",
        "propCount": len(entries),
        "pbrTextureSets": 6,
        "totalBytes": total_bytes,
        "totalTris": total_tris,
        "props": entries,
    }
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    with open(OUT_DIR / "manifest.json", "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2, ensure_ascii=False)
    print(f"Generated {len(entries)} GLB prop models | {total_tris:,} tris | {total_bytes/1024:.1f} KB total")


if __name__ == "__main__":
    main()
