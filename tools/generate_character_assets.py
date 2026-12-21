#!/usr/bin/env python3
"""
Frontline Stage 2 — Real glTF 2.0 (.glb) Military Character & Modular Gear Generator
Generates:
  - 512x512 military ripstop camo PNG textures with weave, pockets, seams, and cloth folds
  - Rigged & skinned 21-bone humanoid .glb models (zsu_soldier, ato_soldier, rf_soldier, fp_arms)
    with sculpted anatomical cross-sections, facial contour, and articulated fingers
  - 16 embedded glTF skeletal animation clips (idle, walk, jog, sprint, crouch_idle, crouch_walk,
    prone_idle, prone_crawl, jump, reload, interact, enter_vehicle, exit_vehicle, seated, treat, death)
  - 18 separate modular .glb gear attachments (helmets, vests, backpacks, goggles, pouches, gloves)
All outputs are valid binary glTF 2.0 compatible with Raylib 5.5 (Windows OpenGL 3.3 & Android GLESv2).
"""

import io
import json
import math
import os
import random
import struct
from PIL import Image, ImageDraw

# ---------------------------------------------------------------------------
# Math helpers
# ---------------------------------------------------------------------------

def v3_add(a, b): return (a[0]+b[0], a[1]+b[1], a[2]+b[2])
def v3_sub(a, b): return (a[0]-b[0], a[1]-b[1], a[2]-b[2])
def v3_cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def v3_norm(a):
    l = math.sqrt(a[0]*a[0] + a[1]*a[1] + a[2]*a[2])
    return (a[0]/l, a[1]/l, a[2]/l) if l > 1e-8 else (0.0, 1.0, 0.0)

def quat_from_euler_deg(rx, ry, rz):
    """XYZ Euler degrees -> (x, y, z, w) normalized quaternion."""
    hx = math.radians(rx) * 0.5
    hy = math.radians(ry) * 0.5
    hz = math.radians(rz) * 0.5
    cx, sx = math.cos(hx), math.sin(hx)
    cy, sy = math.cos(hy), math.sin(hy)
    cz, sz = math.cos(hz), math.sin(hz)
    x = sx*cy*cz - cx*sy*sz
    y = cx*sy*cz + sx*cy*sz
    z = cx*cy*sz - sx*sy*cz
    w = cx*cy*cz + sx*sy*sz
    l = math.sqrt(x*x + y*y + z*z + w*w)
    return (x/l, y/l, z/l, w/l)

def mat4_identity():
    return [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]

def mat4_translate_col(tx, ty, tz):
    return [1,0,0,0, 0,1,0,0, 0,0,1,0, tx,ty,tz,1]

def mat4_mul_col(a, b):
    # Column-major 4x4 multiply: a * b
    out = [0.0]*16
    for col in range(4):
        for row in range(4):
            out[col*4 + row] = sum(a[k*4 + row] * b[col*4 + k] for k in range(4))
    return out

def mat4_inv_translation(tx, ty, tz):
    return [1,0,0,0, 0,1,0,0, 0,0,1,0, -tx,-ty,-tz,1]

# ---------------------------------------------------------------------------
# High-res 512x512 procedural uniform texture generator (PIL)
# ---------------------------------------------------------------------------

def clamp_u8(v): return max(0, min(255, int(v)))

def make_uniform_png_bytes(base, camo_a, camo_b, seam_col, seed, size=512, out_path=None):
    rng = random.Random(seed)
    img = Image.new("RGBA", (size, size), (*base, 255))
    draw = ImageDraw.Draw(img)

    # Pixel / digital camo blotches (multi-scale tactical pattern)
    for step, prob_a, prob_b in ((24, 0.28, 0.16), (12, 0.22, 0.14), (6, 0.14, 0.10)):
        for y in range(0, size, step):
            for x in range(0, size, step):
                r = rng.random()
                if r < prob_a:
                    draw.rectangle([x, y, x+step-1, y+step-1], fill=(*camo_a, 255))
                elif r < prob_a + prob_b:
                    draw.rectangle([x, y, x+step-1, y+step-1], fill=(*camo_b, 255))

    # Ripstop crosshatch weave + diagonal fabric folds
    px = img.load()
    for y in range(size):
        fy = math.sin(y * 0.045 + seed) * 0.06
        for x in range(size):
            r, g, b, a = px[x, y]
            fold = 1.0 + math.sin(x * 0.032 + y * 0.025 + seed) * 0.07 + fy * math.cos(x * 0.021)
            if (x % 8 == 0) or (y % 8 == 0):
                fold *= 0.92
            elif (x % 4 == 0) and (y % 4 == 0):
                fold *= 0.96
            px[x, y] = (clamp_u8(r * fold), clamp_u8(g * fold), clamp_u8(b * fold), 255)

    # Double-stitched seams, pocket outlines & button/velcro panels
    for offset in (8, size - 9):
        for i in range(0, size, 6):
            draw.line([(i, offset), (i+3, offset)], fill=(*seam_col, 255), width=2)
            draw.line([(offset, i), (offset, i+3)], fill=(*seam_col, 255), width=2)
    # Cargo/chest pocket rectangles
    for (x0, y0, x1, y1) in ((64, 96, 176, 224), (336, 96, 448, 224), (192, 288, 320, 416)):
        draw.rectangle([x0, y0, x1, y1], outline=(*seam_col, 255), width=3)
        draw.rectangle([x0+4, y0+4, x1-4, y0+34], outline=(*seam_col, 255), width=2)
        draw.line([(x0+6, y0+38), (x1-6, y0+38)], fill=(clamp_u8(seam_col[0]*0.8), clamp_u8(seam_col[1]*0.8), clamp_u8(seam_col[2]*0.8), 255), width=2)

    if out_path:
        os.makedirs(os.path.dirname(out_path), exist_ok=True)
        img.save(out_path, "PNG")

    buf = io.BytesIO()
    img.save(buf, "PNG")
    return buf.getvalue()

# ---------------------------------------------------------------------------
# Mesh Builder (smooth contoured anatomical geometry + skinning)
# ---------------------------------------------------------------------------

class MeshBuilder:
    def __init__(self):
        self.pos = []
        self.norm = []
        self.uv = []
        self.joints = []
        self.weights = []
        self.idx = []

    def add_loft(self, rings, joint_a, joint_b=None, close_caps=True, smooth_split=True):
        """
        rings: list of (center_xyz, rx, rz, segs, v_coord, weight_b)
        Builds a smooth contoured tubular/anatomical surface between cross-section rings.
        """
        base = len(self.pos)
        segs = rings[0][3]
        for r_idx, (c, rx, rz, s, v, wb) in enumerate(rings):
            wa = 1.0 - wb
            jb = joint_b if joint_b is not None else joint_a
            for i in range(segs + 1):
                u = i / float(segs)
                ang = u * math.tau
                ca, sa = math.cos(ang), math.sin(ang)
                px = c[0] + ca * rx
                py = c[1]
                pz = c[2] + sa * rz
                nx, ny, nz = ca / max(rx, 1e-4), 0.0, sa / max(rz, 1e-4)
                # Slight vertical normal bias at ends
                if r_idx == 0: ny = -0.35
                elif r_idx == len(rings) - 1: ny = 0.35
                n = v3_norm((nx, ny, nz))
                self.pos.append((px, py, pz))
                self.norm.append(n)
                self.uv.append((u, v))
                self.joints.append((joint_a, jb, 0, 0))
                self.weights.append((wa, wb, 0.0, 0.0))

        stride = segs + 1
        for r in range(len(rings) - 1):
            for i in range(segs):
                a = base + r * stride + i
                b = a + 1
                c = base + (r + 1) * stride + i
                d = c + 1
                self.idx.extend([a, b, d, a, d, c])

        if close_caps:
            # Bottom cap
            bc = rings[0][0]
            bi = len(self.pos)
            self.pos.append(bc); self.norm.append((0.0, -1.0, 0.0)); self.uv.append((0.5, 0.5))
            self.joints.append((joint_a, joint_a, 0, 0)); self.weights.append((1.0, 0.0, 0.0, 0.0))
            for i in range(segs):
                self.idx.extend([bi, base + i + 1, base + i])
            # Top cap
            tc = rings[-1][0]
            ti = len(self.pos)
            top_base = base + (len(rings) - 1) * stride
            self.pos.append(tc); self.norm.append((0.0, 1.0, 0.0)); self.uv.append((0.5, 0.5))
            jb = joint_b if joint_b is not None else joint_a
            self.joints.append((jb, jb, 0, 0)); self.weights.append((1.0, 0.0, 0.0, 0.0))
            for i in range(segs):
                self.idx.extend([ti, top_base + i, top_base + i + 1])

    def add_ellipsoid(self, center, rx, ry, rz, lat=8, lon=14, joint=0):
        base = len(self.pos)
        for i in range(lat + 1):
            v = i / float(lat)
            phi = v * math.pi
            sp, cp = math.sin(phi), math.cos(phi)
            for j in range(lon + 1):
                u = j / float(lon)
                theta = u * math.tau
                st, ct = math.sin(theta), math.cos(theta)
                nx, ny, nz = sp * ct, cp, sp * st
                self.pos.append((center[0] + nx * rx, center[1] + ny * ry, center[2] + nz * rz))
                self.norm.append(v3_norm((nx / max(rx, 1e-4), ny / max(ry, 1e-4), nz / max(rz, 1e-4))))
                self.uv.append((u, v))
                self.joints.append((joint, joint, 0, 0))
                self.weights.append((1.0, 0.0, 0.0, 0.0))
        stride = lon + 1
        for i in range(lat):
            for j in range(lon):
                a = base + i * stride + j
                b = a + 1
                c = base + (i + 1) * stride + j
                d = c + 1
                if i > 0:
                    self.idx.extend([a, b, d])
                if i < lat - 1:
                    self.idx.extend([a, d, c])

    def add_box(self, center, size, joint=0):
        hx, hy, hz = size[0]*0.5, size[1]*0.5, size[2]*0.5
        cx, cy, cz = center
        faces = [
            ((0,0,-1), [(-hx,hy,-hz),(hx,hy,-hz),(hx,-hy,-hz),(-hx,-hy,-hz)]),
            ((0,0, 1), [(hx,hy,hz),(-hx,hy,hz),(-hx,-hy,hz),(hx,-hy,hz)]),
            ((-1,0,0), [(-hx,hy,hz),(-hx,hy,-hz),(-hx,-hy,-hz),(-hx,-hy,hz)]),
            (( 1,0,0), [(hx,hy,-hz),(hx,hy,hz),(hx,-hy,hz),(hx,-hy,-hz)]),
            ((0, 1,0), [(-hx,hy,hz),(hx,hy,hz),(hx,hy,-hz),(-hx,hy,-hz)]),
            ((0,-1,0), [(-hx,-hy,-hz),(hx,-hy,-hz),(hx,-hy,hz),(-hx,-hy,hz)]),
        ]
        for n, corners in faces:
            base = len(self.pos)
            for (dx, dy, dz), uv in zip(corners, ((0,0),(1,0),(1,1),(0,1))):
                self.pos.append((cx+dx, cy+dy, cz+dz))
                self.norm.append(n)
                self.uv.append(uv)
                self.joints.append((joint, joint, 0, 0))
                self.weights.append((1.0, 0.0, 0.0, 0.0))
            self.idx.extend([base, base+1, base+2, base, base+2, base+3])

    def bounds(self):
        xs = [p[0] for p in self.pos]
        ys = [p[1] for p in self.pos]
        zs = [p[2] for p in self.pos]
        return [min(xs), min(ys), min(zs)], [max(xs), max(ys), max(zs)]

# ---------------------------------------------------------------------------
# Binary glTF 2.0 (.glb) Writer
# ---------------------------------------------------------------------------

class GlbWriter:
    def __init__(self):
        self.buf = bytearray()
        self.buffer_views = []
        self.accessors = []

    def _align4(self):
        while len(self.buf) % 4 != 0:
            self.buf.append(0)

    def add_bytes(self, data, target=None):
        self._align4()
        offset = len(self.buf)
        self.buf.extend(data)
        bv = {"buffer": 0, "byteOffset": offset, "byteLength": len(data)}
        if target is not None:
            bv["target"] = target
        idx = len(self.buffer_views)
        self.buffer_views.append(bv)
        return idx

    def add_accessor(self, bv_idx, comp_type, count, acc_type, min_v=None, max_v=None):
        acc = {
            "bufferView": bv_idx,
            "componentType": comp_type,
            "count": count,
            "type": acc_type,
        }
        if min_v is not None: acc["min"] = min_v
        if max_v is not None: acc["max"] = max_v
        idx = len(self.accessors)
        self.accessors.append(acc)
        return idx

    def pack_vec3(self, arr, target=34962, with_bounds=False):
        data = struct.pack(f"<{len(arr)*3}f", *[c for v in arr for c in v])
        bv = self.add_bytes(data, target)
        mn = mx = None
        if with_bounds:
            xs = [v[0] for v in arr]; ys = [v[1] for v in arr]; zs = [v[2] for v in arr]
            mn = [min(xs), min(ys), min(zs)]
            mx = [max(xs), max(ys), max(zs)]
        return self.add_accessor(bv, 5126, len(arr), "VEC3", mn, mx)

    def pack_vec2(self, arr, target=34962):
        data = struct.pack(f"<{len(arr)*2}f", *[c for v in arr for c in v])
        bv = self.add_bytes(data, target)
        return self.add_accessor(bv, 5126, len(arr), "VEC2")

    def pack_vec4_f(self, arr, target=34962):
        data = struct.pack(f"<{len(arr)*4}f", *[c for v in arr for c in v])
        bv = self.add_bytes(data, target)
        return self.add_accessor(bv, 5126, len(arr), "VEC4")

    def pack_vec4_u8(self, arr, target=34962):
        data = struct.pack(f"<{len(arr)*4}B", *[c for v in arr for c in v])
        bv = self.add_bytes(data, target)
        return self.add_accessor(bv, 5121, len(arr), "VEC4")

    def pack_indices(self, arr):
        use_u32 = max(arr) > 65535
        fmt = "I" if use_u32 else "H"
        comp = 5125 if use_u32 else 5123
        data = struct.pack(f"<{len(arr)}{fmt}", *arr)
        bv = self.add_bytes(data, 34963)
        return self.add_accessor(bv, comp, len(arr), "SCALAR", [min(arr)], [max(arr)])

    def pack_floats(self, arr, with_bounds=True):
        data = struct.pack(f"<{len(arr)}f", *arr)
        bv = self.add_bytes(data)
        return self.add_accessor(bv, 5126, len(arr), "SCALAR",
                                 [min(arr)] if with_bounds else None,
                                 [max(arr)] if with_bounds else None)

    def pack_mat4s(self, mats):
        data = struct.pack(f"<{len(mats)*16}f", *[c for m in mats for c in m])
        bv = self.add_bytes(data)
        return self.add_accessor(bv, 5126, len(mats), "MAT4")

    def write(self, path, gltf_dict):
        self._align4()
        gltf_dict["buffers"] = [{"byteLength": len(self.buf)}]
        gltf_dict["bufferViews"] = self.buffer_views
        gltf_dict["accessors"] = self.accessors

        json_bytes = json.dumps(gltf_dict, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "

        total_len = 12 + 8 + len(json_bytes) + 8 + len(self.buf)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total_len))
            f.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
            f.write(json_bytes)
            f.write(struct.pack("<II", len(self.buf), 0x004E4942))
            f.write(self.buf)

# ---------------------------------------------------------------------------
# 21-Bone Humanoid Rig & 16 Real Animation Clips
# ---------------------------------------------------------------------------

BONES = [
    # (name, parent_idx, local_translation)
    ("Root",        -1, (0.0, 0.0, 0.0)),
    ("Pelvis",       0, (0.0, 0.96, 0.0)),
    ("SpineLower",   1, (0.0, 0.14, 0.0)),
    ("SpineUpper",   2, (0.0, 0.16, 0.0)),
    ("Chest",        3, (0.0, 0.16, 0.0)),
    ("Neck",         4, (0.0, 0.15, 0.0)),
    ("Head",         5, (0.0, 0.11, 0.0)),
    ("ClavicleL",    4, (-0.08, 0.09, 0.0)),
    ("UpperArmL",    7, (-0.15, 0.0, 0.0)),
    ("ForearmL",     8, (0.0, -0.29, 0.0)),
    ("HandL",        9, (0.0, -0.26, 0.0)),
    ("ClavicleR",    4, ( 0.08, 0.09, 0.0)),
    ("UpperArmR",   11, ( 0.15, 0.0, 0.0)),
    ("ForearmR",    12, (0.0, -0.29, 0.0)),
    ("HandR",       13, (0.0, -0.26, 0.0)),
    ("ThighL",       1, (-0.115, -0.05, 0.0)),
    ("ShinL",       15, (0.0, -0.42, 0.0)),
    ("FootL",       16, (0.0, -0.41, 0.0)),
    ("ThighR",       1, ( 0.115, -0.05, 0.0)),
    ("ShinR",       18, (0.0, -0.42, 0.0)),
    ("FootR",       19, (0.0, -0.41, 0.0)),
]

def compute_world_bone_positions():
    wp = []
    for i, (_, p, t) in enumerate(BONES):
        if p < 0: wp.append(t)
        else: wp.append(v3_add(wp[p], t))
    return wp

WORLD_BONES = compute_world_bone_positions()

ANIM_CLIPS = [
    ("idle",          1.6,  12),
    ("walk",          1.0,  16),
    ("jog",           0.75, 16),
    ("sprint",        0.55, 16),
    ("crouch_idle",   1.6,  12),
    ("crouch_walk",   1.05, 16),
    ("prone_idle",    1.8,  10),
    ("prone_crawl",   1.3,  16),
    ("jump",          0.8,  10),
    ("reload",        1.8,  16),
    ("interact",      1.0,  12),
    ("enter_vehicle", 0.85, 12),
    ("exit_vehicle",  0.85, 12),
    ("seated",        1.4,  8),
    ("treat",         1.6,  12),
    ("death",         0.9,  10),
]

def eval_clip_pose(clip_name, t01):
    """Returns dict bone_idx -> (tx,ty,tz) optional override, plus bone_idx -> (rx,ry,rz) deg.
    Coordinate convention (character forward = -Z, up = +Y, right = +X):
      - Limbs extending along -Y (UpperArm, Forearm, Thigh, Shin):
          +rx swings forward toward -Z, -rx swings backward toward +Z.
      - Spine/Torso/Pelvis/Head extending along +Y:
          -rx leans forward toward -Z, +rx leans backward toward +Z.
      - Arm inward yaw/roll toward centerline:
          Left arm (x < 0):  ry < 0, rz > 0 brings hand inward (+X).
          Right arm (x > 0): ry > 0, rz < 0 brings hand inward (-X).
    """
    ang = t01 * math.tau
    s = math.sin(ang)
    c = math.cos(ang)
    rots = {i: (0.0, 0.0, 0.0) for i in range(len(BONES))}
    trans = {}

    if clip_name == "idle":
        # Natural relaxed standing / low-ready tactical pose (arms slightly forward & down)
        rots[4]  = (-2.0 - s * 1.5, 0.0, 0.0)
        rots[12] = ( 28.0,  10.0,  -8.0); rots[13] = ( 36.0, 0.0, 0.0)
        rots[8]  = ( 38.0, -22.0,  12.0); rots[9]  = ( 32.0, 0.0, 0.0)
    elif clip_name in ("walk", "jog", "sprint"):
        amp = 22.0 if clip_name == "walk" else (32.0 if clip_name == "jog" else 42.0)
        lean = 5.0 if clip_name == "walk" else (10.0 if clip_name == "jog" else 18.0)
        bob = abs(s) * (0.03 if clip_name == "walk" else (0.055 if clip_name == "jog" else 0.075))
        trans[1] = (0.0, 0.96 + bob, 0.0)
        rots[2]  = (-lean * 0.6, s * 4.0, c * 2.0)
        rots[4]  = (-lean * 0.4, -s * 4.0, 0.0)
        # Legs: +rx raises thigh forward (-Z), -rx bends knee backward (+Z)
        rots[15] = ( s * amp, 0.0, 0.0); rots[16] = (-max(0.0,  s) * amp * 1.25, 0.0, 0.0)
        rots[18] = (-s * amp, 0.0, 0.0); rots[19] = (-max(0.0, -s) * amp * 1.25, 0.0, 0.0)
        # Arms: held forward (+rx) with natural stride bounce
        sprint_drop = -10.0 if clip_name == "sprint" else 0.0
        rots[12] = ( 32.0 + sprint_drop - s * 4.0,  10.0,  -8.0); rots[13] = ( 38.0, 0.0, 0.0)
        rots[8]  = ( 42.0 + sprint_drop + s * 4.0, -22.0,  12.0); rots[9]  = ( 34.0, 0.0, 0.0)
    elif clip_name in ("crouch_idle", "crouch_walk"):
        sw = s * 18.0 if clip_name == "crouch_walk" else 0.0
        trans[1] = (0.0, 0.62 + abs(s) * 0.025 if clip_name == "crouch_walk" else 0.62, 0.0)
        rots[1]  = (-14.0, 0.0, 0.0)
        rots[2]  = (-16.0, 0.0, 0.0)
        rots[15] = ( 52.0 + sw, 0.0, 0.0); rots[16] = (-82.0, 0.0, 0.0)
        rots[18] = ( 52.0 - sw, 0.0, 0.0); rots[19] = (-82.0, 0.0, 0.0)
        rots[12] = ( 36.0,  10.0,  -8.0); rots[13] = ( 38.0, 0.0, 0.0)
        rots[8]  = ( 46.0, -22.0,  12.0); rots[9]  = ( 32.0, 0.0, 0.0)
    elif clip_name in ("prone_idle", "prone_crawl"):
        sw = s * 20.0 if clip_name == "prone_crawl" else 0.0
        trans[1] = (0.0, 0.22, 0.0)
        rots[1]  = (-82.0, 0.0, 0.0)  # pitch forward face-down (-Z)
        rots[5]  = ( 68.0, 0.0, 0.0)  # lift head up to look forward
        rots[15] = (sw, 0.0, 0.0); rots[18] = (-sw, 0.0, 0.0)
        # Pelvis is pitched -82° forward, so +132°..+138° extends arms forward past the head
        rots[8]  = (138.0 + sw, -14.0,  12.0); rots[9]  = ( 22.0, 0.0, 0.0)
        rots[12] = (132.0 - sw,  14.0, -12.0); rots[13] = ( 22.0, 0.0, 0.0)
    elif clip_name == "jump":
        trans[1] = (0.0, 1.06, 0.0)
        rots[15] = ( 26.0, 0.0, 0.0); rots[16] = (-44.0, 0.0, 0.0)
        rots[18] = (-14.0, 0.0, 0.0); rots[19] = (-26.0, 0.0, 0.0)
        rots[12] = ( 36.0,  10.0, -10.0); rots[13] = ( 34.0, 0.0, 0.0)
        rots[8]  = ( 42.0, -18.0,  12.0); rots[9]  = ( 30.0, 0.0, 0.0)
    elif clip_name == "reload":
        rw = math.sin(t01 * math.pi)
        rots[12] = ( 34.0 + rw * 12.0,  12.0, -10.0); rots[13] = ( 38.0 - rw * 16.0, 0.0, 0.0)
        rots[8]  = ( 46.0 - rw * 24.0, -22.0,  14.0); rots[9]  = ( 44.0 + rw * 18.0, 0.0, 0.0)
    elif clip_name in ("interact", "treat"):
        iw = math.sin(t01 * math.pi)
        rots[12] = ( 52.0 + iw * 14.0,  10.0,  -8.0); rots[13] = ( 30.0 + iw * 14.0, 0.0, 0.0)
        rots[8]  = ( 44.0 + iw * 12.0, -18.0,  12.0); rots[9]  = ( 36.0, 0.0, 0.0)
    elif clip_name in ("enter_vehicle", "exit_vehicle"):
        w = math.sin(t01 * math.pi)
        rots[2]  = (-24.0 * w, 0.0, 0.0)
        rots[15] = ( 66.0 * w, 0.0, 0.0); rots[16] = (-78.0 * w, 0.0, 0.0)
        rots[12] = ( 34.0,  10.0,  -8.0); rots[13] = ( 34.0, 0.0, 0.0)
        rots[8]  = ( 40.0, -18.0,  12.0); rots[9]  = ( 30.0, 0.0, 0.0)
    elif clip_name == "seated":
        trans[1] = (0.0, 0.56, 0.0)
        rots[15] = ( 84.0, 0.0, 0.0); rots[16] = (-88.0, 0.0, 0.0)
        rots[18] = ( 84.0, 0.0, 0.0); rots[19] = (-88.0, 0.0, 0.0)
        rots[12] = ( 44.0,   8.0,  -8.0); rots[13] = ( 36.0, 0.0, 0.0)
        rots[8]  = ( 44.0,  -8.0,   8.0); rots[9]  = ( 36.0, 0.0, 0.0)
    elif clip_name == "death":
        p = min(1.0, t01 * 1.15)
        trans[1] = (0.0, 0.96 * (1.0 - p) + 0.16 * p, 0.0)
        rots[1]  = (-86.0 * p, 0.0, 10.0 * p)

    return trans, rots

def build_soldier_mesh():
    mb = MeshBuilder()
    # Pelvis & waist (contoured anatomical shape)
    mb.add_loft([
        ((0, 0.86, 0), 0.195, 0.125, 14, 0.0, 0.0),
        ((0, 0.96, 0), 0.215, 0.135, 14, 0.5, 0.0),
        ((0, 1.08, 0), 0.190, 0.125, 14, 1.0, 0.8),
    ], 1, 2)
    # Torso (tapered abdomen -> broad chest -> shoulders)
    mb.add_loft([
        ((0, 1.08, 0), 0.188, 0.122, 16, 0.0, 0.0),
        ((0, 1.24, 0), 0.218, 0.138, 16, 0.45, 0.5),
        ((0, 1.40, 0), 0.242, 0.146, 16, 0.82, 0.9),
        ((0, 1.49, 0), 0.180, 0.118, 16, 1.0, 1.0),
    ], 2, 4)
    # Neck
    mb.add_loft([
        ((0, 1.49, 0), 0.078, 0.078, 12, 0.0, 0.0),
        ((0, 1.59, 0), 0.070, 0.070, 12, 1.0, 1.0),
    ], 5, 6)
    # Contoured Head (skull + jaw + nose bridge + ears)
    mb.add_ellipsoid((0, 1.69, 0.0), 0.115, 0.138, 0.128, lat=10, lon=16, joint=6)
    mb.add_ellipsoid((0, 1.62, -0.028), 0.095, 0.078, 0.105, lat=6, lon=12, joint=6) # jaw/chin
    mb.add_ellipsoid((0, 1.675, -0.124), 0.018, 0.028, 0.024, lat=4, lon=8, joint=6) # nose
    mb.add_ellipsoid((-0.116, 1.68, 0.006), 0.018, 0.032, 0.020, lat=4, lon=6, joint=6) # L ear
    mb.add_ellipsoid(( 0.116, 1.68, 0.006), 0.018, 0.032, 0.020, lat=4, lon=6, joint=6) # R ear

    # Legs (contoured thighs, knee caps, calves, ankles, combat boots)
    for sx, j_th, j_sh, j_ft in ((-0.115, 15, 16, 17), (0.115, 18, 19, 20)):
        mb.add_loft([
            ((sx, 0.91, 0), 0.102, 0.106, 12, 0.0, 0.0),
            ((sx, 0.72, 0), 0.092, 0.098, 12, 0.5, 0.25),
            ((sx, 0.50, 0), 0.076, 0.080, 12, 1.0, 0.9),
        ], j_th, j_sh)
        mb.add_ellipsoid((sx, 0.49, -0.068), 0.056, 0.058, 0.036, lat=6, lon=8, joint=j_sh) # knee pad
        mb.add_loft([
            ((sx, 0.49, 0), 0.076, 0.080, 12, 0.0, 0.0),
            ((sx, 0.30, 0.01), 0.078, 0.084, 12, 0.5, 0.1),
            ((sx, 0.10, 0), 0.058, 0.062, 12, 1.0, 0.85),
        ], j_sh, j_ft)
        # Sculpted boot
        mb.add_loft([
            ((sx, 0.01, -0.045), 0.068, 0.135, 12, 0.0, 0.0),
            ((sx, 0.07, -0.035), 0.064, 0.120, 12, 0.6, 0.0),
            ((sx, 0.14,  0.000), 0.060, 0.072, 12, 1.0, 0.0),
        ], j_ft, j_ft)

    # Arms (shoulders, biceps, forearms, wrists, palms + articulated thumbs & fingers)
    for sx, j_up, j_fa, j_hd in ((-0.23, 8, 9, 10), (0.23, 12, 13, 14)):
        mb.add_ellipsoid((sx, 1.43, 0.0), 0.078, 0.076, 0.078, lat=6, lon=10, joint=j_up)
        mb.add_loft([
            ((sx, 1.43, 0), 0.072, 0.072, 12, 0.0, 0.0),
            ((sx, 1.28, 0), 0.064, 0.064, 12, 0.5, 0.2),
            ((sx, 1.14, 0), 0.056, 0.056, 12, 1.0, 0.85),
        ], j_up, j_fa)
        mb.add_loft([
            ((sx, 1.14, 0), 0.056, 0.056, 12, 0.0, 0.0),
            ((sx, 1.01, 0), 0.050, 0.050, 12, 0.5, 0.2),
            ((sx, 0.88, 0), 0.038, 0.038, 12, 1.0, 0.9),
        ], j_fa, j_hd)
        # Palm + 4 fingers + thumb
        mb.add_ellipsoid((sx, 0.835, 0.0), 0.038, 0.048, 0.026, lat=5, lon=8, joint=j_hd)
        sign = -1.0 if sx < 0 else 1.0
        for fi, dz in enumerate((-0.022, -0.008, 0.007, 0.021)):
            flen = 0.052 if fi in (1, 2) else 0.044
            mb.add_loft([
                ((sx, 0.80, dz), 0.0085, 0.0085, 6, 0.0, 0.0),
                ((sx, 0.80 - flen, dz), 0.0068, 0.0068, 6, 1.0, 0.0),
            ], j_hd, j_hd)
        mb.add_loft([
            ((sx - sign*0.022, 0.835, -0.022), 0.0095, 0.0095, 6, 0.0, 0.0),
            ((sx - sign*0.028, 0.798, -0.042), 0.0075, 0.0075, 6, 1.0, 0.0),
        ], j_hd, j_hd)

    return mb

def write_rigged_glb(out_path, mb, png_bytes, metallic=0.0, roughness=0.88, include_anims=True):
    w = GlbWriter()
    pos_acc  = w.pack_vec3(mb.pos, with_bounds=True)
    nrm_acc  = w.pack_vec3(mb.norm)
    uv_acc   = w.pack_vec2(mb.uv)
    jnt_acc  = w.pack_vec4_u8(mb.joints)
    wgt_acc  = w.pack_vec4_f(mb.weights)
    idx_acc  = w.pack_indices(mb.idx)

    img_bv = w.add_bytes(png_bytes)
    ibm_mats = [mat4_inv_translation(*wp) for wp in WORLD_BONES]
    ibm_acc = w.pack_mat4s(ibm_mats)

    nodes = []
    # 0..20 are skeleton joints
    for i, (name, parent, trans) in enumerate(BONES):
        node = {"name": name, "translation": list(trans)}
        children = [j for j, (_, p, _) in enumerate(BONES) if p == i]
        if children:
            node["children"] = children
        nodes.append(node)
    # node 21 is skinned mesh node
    mesh_node_idx = len(nodes)
    nodes.append({"name": "SoldierBody", "mesh": 0, "skin": 0})

    animations = []
    if include_anims:
        for clip_name, dur, n_frames in ANIM_CLIPS:
            times = [dur * (f / float(n_frames - 1)) for f in range(n_frames)]
            t_acc = w.pack_floats(times)
            samplers = []
            channels = []
            bone_rots = {b: [] for b in range(len(BONES))}
            bone_tr = {1: []}
            for f in range(n_frames):
                t01 = f / float(n_frames - 1)
                tr_ov, r_ov = eval_clip_pose(clip_name, t01)
                for b in range(len(BONES)):
                    bone_rots[b].append(quat_from_euler_deg(*r_ov[b]))
                bone_tr[1].append(tr_ov.get(1, BONES[1][2]))

            # Pelvis translation channel
            p_acc = w.pack_vec3(bone_tr[1], target=None)
            samplers.append({"input": t_acc, "interpolation": "LINEAR", "output": p_acc})
            channels.append({"sampler": len(samplers)-1, "target": {"node": 1, "path": "translation"}})

            # Rotation channels for active bones
            for b in (1, 2, 4, 5, 6, 8, 9, 12, 13, 15, 16, 18, 19):
                q_acc = w.pack_vec4_f(bone_rots[b], target=None)
                samplers.append({"input": t_acc, "interpolation": "LINEAR", "output": q_acc})
                channels.append({"sampler": len(samplers)-1, "target": {"node": b, "path": "rotation"}})

            animations.append({"name": clip_name, "samplers": samplers, "channels": channels})

    gltf = {
        "asset": {"version": "2.0", "generator": "Frontline Asset Generator v2.0"},
        "scene": 0,
        "scenes": [{"nodes": [0, mesh_node_idx]}],
        "nodes": nodes,
        "skins": [{"inverseBindMatrices": ibm_acc, "joints": list(range(len(BONES)))}],
        "images": [{"bufferView": img_bv, "mimeType": "image/png"}],
        "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
        "textures": [{"sampler": 0, "source": 0}],
        "materials": [{
            "name": "UniformPBR",
            "pbrMetallicRoughness": {
                "baseColorTexture": {"index": 0},
                "metallicFactor": metallic,
                "roughnessFactor": roughness
            }
        }],
        "meshes": [{
            "name": "SoldierMesh",
            "primitives": [{
                "attributes": {
                    "POSITION": pos_acc,
                    "NORMAL": nrm_acc,
                    "TEXCOORD_0": uv_acc,
                    "JOINTS_0": jnt_acc,
                    "WEIGHTS_0": wgt_acc,
                },
                "indices": idx_acc,
                "material": 0
            }]
        }],
    }
    if animations:
        gltf["animations"] = animations
    w.write(out_path, gltf)

def write_static_glb(out_path, mb, base_rgba, metallic=0.1, roughness=0.72):
    w = GlbWriter()
    pos_acc = w.pack_vec3(mb.pos, with_bounds=True)
    nrm_acc = w.pack_vec3(mb.norm)
    uv_acc  = w.pack_vec2(mb.uv)
    idx_acc = w.pack_indices(mb.idx)
    gltf = {
        "asset": {"version": "2.0", "generator": "Frontline Asset Generator v2.0"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": os.path.basename(out_path), "mesh": 0}],
        "materials": [{
            "name": "GearPBR",
            "pbrMetallicRoughness": {
                "baseColorFactor": [base_rgba[0]/255.0, base_rgba[1]/255.0, base_rgba[2]/255.0, base_rgba[3]/255.0],
                "metallicFactor": metallic,
                "roughnessFactor": roughness
            }
        }],
        "meshes": [{
            "name": "GearMesh",
            "primitives": [{
                "attributes": {"POSITION": pos_acc, "NORMAL": nrm_acc, "TEXCOORD_0": uv_acc},
                "indices": idx_acc,
                "material": 0
            }]
        }]
    }
    w.write(out_path, gltf)

def build_fp_arms_mesh():
    mb = MeshBuilder()
    for sx, j_fa, j_hd in ((-0.16, 9, 10), (0.16, 13, 14)):
        # Rolled combat sleeve forearm extending forward along -Z
        mb.add_loft([
            ((sx, -0.10,  0.02), 0.058, 0.058, 14, 0.0, 0.0),
            ((sx, -0.06, -0.14), 0.050, 0.050, 14, 0.5, 0.1),
            ((sx, -0.04, -0.28), 0.042, 0.042, 14, 1.0, 0.8),
        ], j_fa, j_hd)
        # Palm + 5 contoured fingers
        mb.add_ellipsoid((sx, -0.038, -0.32), 0.042, 0.028, 0.052, lat=6, lon=10, joint=j_hd)
        for fi, dx in enumerate((-0.028, -0.010, 0.008, 0.026)):
            mb.add_loft([
                ((sx + dx, -0.034, -0.365), 0.009, 0.009, 6, 0.0, 0.0),
                ((sx + dx, -0.024, -0.415), 0.007, 0.007, 6, 1.0, 0.0),
            ], j_hd, j_hd)
        mb.add_loft([
            ((sx + (0.036 if sx < 0 else -0.036), -0.030, -0.335), 0.010, 0.010, 6, 0.0, 0.0),
            ((sx + (0.046 if sx < 0 else -0.046), -0.018, -0.375), 0.008, 0.008, 6, 1.0, 0.0),
        ], j_hd, j_hd)
    return mb

def main():
    os.makedirs("assets/textures/uniforms", exist_ok=True)
    os.makedirs("assets/models/characters", exist_ok=True)

    # 1. Generate crisp 512x512 military fabric textures
    tex_zsu = make_uniform_png_bytes((94, 102, 70), (68, 78, 50), (124, 118, 86), (42, 46, 34), 11, 512, "assets/textures/uniforms/zsu_mm14.png")
    tex_ato = make_uniform_png_bytes((86, 98, 62), (56, 70, 42), (112, 92, 60), (38, 42, 30), 23, 512, "assets/textures/uniforms/ato_woodland.png")
    tex_rf  = make_uniform_png_bytes((56, 68, 50), (36, 46, 34), (76, 80, 52),  (24, 28, 22), 37, 512, "assets/textures/uniforms/rf_emr.png")
    make_uniform_png_bytes((74, 78, 84), (50, 54, 60), (98, 102, 108), (30, 32, 36), 53, 512, "assets/textures/uniforms/urban_slate.png")
    make_uniform_png_bytes((156, 140, 108), (128, 112, 82), (182, 166, 132), (82, 72, 54), 71, 512, "assets/textures/uniforms/desert_tan.png")

    # 2. Generate rigged & animated 3P soldier GLB models
    soldier_mb = build_soldier_mesh()
    write_rigged_glb("assets/models/characters/zsu_soldier.glb", soldier_mb, tex_zsu, 0.02, 0.88, True)
    write_rigged_glb("assets/models/characters/ato_soldier.glb", soldier_mb, tex_ato, 0.02, 0.88, True)
    write_rigged_glb("assets/models/characters/rf_soldier.glb",  soldier_mb, tex_rf,  0.02, 0.88, True)

    # 3. Generate dedicated rigged & animated 1P arms GLB model
    fp_mb = build_fp_arms_mesh()
    write_rigged_glb("assets/models/characters/fp_arms.glb", fp_mb, tex_zsu, 0.02, 0.86, True)

    # 4. Generate modular GLB gear attachments
    g = "assets/models/gear/"
    # Helmets
    for hid, sc, col, has_nvg, has_visor in (
        ("fast_highcut", 1.00, (76, 86, 56, 255), False, False),
        ("fast_nvg",     1.00, (66, 74, 52, 255), True,  False),
        ("mich_ach",     1.06, (82, 88, 58, 255), False, False),
        ("heavy_visor",  1.12, (56, 60, 56, 255), False, True),
    ):
        hm = MeshBuilder()
        hm.add_ellipsoid((0, 0.03, 0.0), 0.148*sc, 0.118*sc, 0.158*sc, lat=8, lon=14)
        hm.add_box((0, 0.025, -0.14*sc), (0.18*sc, 0.028, 0.055))
        hm.add_box((-0.152*sc, 0.01, 0.0), (0.022, 0.038, 0.13)) # left ARC rail
        hm.add_box(( 0.152*sc, 0.01, 0.0), (0.022, 0.038, 0.13)) # right ARC rail
        if has_nvg:
            hm.add_box((0, 0.06, -0.16), (0.065, 0.055, 0.032))
            hm.add_ellipsoid((-0.038, -0.02, -0.19), 0.026, 0.026, 0.052, lat=5, lon=8)
            hm.add_ellipsoid(( 0.038, -0.02, -0.19), 0.026, 0.026, 0.052, lat=5, lon=8)
        if has_visor:
            hm.add_box((0, -0.05, -0.165), (0.22, 0.135, 0.028))
        write_static_glb(f"{g}helmets/{hid}.glb", hm, col, metallic=0.65, roughness=0.40)

    # Vests / Plate Carriers
    for vid, sc, col, full_sides in (
        ("plate_carrier", 1.00, (70, 78, 52, 255), True),
        ("chest_rig",     0.82, (86, 84, 58, 255), False),
        ("iotv_heavy",    1.14, (58, 64, 48, 255), True),
    ):
        vm = MeshBuilder()
        vm.add_box((0, 0, -0.135), (0.36*sc, 0.34*sc, 0.068))
        if full_sides:
            vm.add_box((0, 0,  0.135), (0.36*sc, 0.34*sc, 0.068))
            vm.add_box((-0.21*sc, -0.04, 0), (0.055, 0.19*sc, 0.25))
            vm.add_box(( 0.21*sc, -0.04, 0), (0.055, 0.19*sc, 0.25))
        vm.add_box((-0.12*sc, 0.17*sc, 0), (0.075, 0.045, 0.28))
        vm.add_box(( 0.12*sc, 0.17*sc, 0), (0.075, 0.045, 0.28))
        write_static_glb(f"{g}vests/{vid}.glb", vm, col, metallic=0.05, roughness=0.78)

    # Backpacks
    for bid, sz, col, ant, cross in (
        ("assault_20l", (0.32, 0.38, 0.16), (78, 84, 58, 255), False, False),
        ("radio_pack",  (0.28, 0.36, 0.15), (62, 68, 52, 255), True,  False),
        ("medic_pack",  (0.34, 0.40, 0.18), (84, 88, 62, 255), False, True),
        ("bergen_45l",  (0.39, 0.48, 0.22), (72, 76, 52, 255), False, False),
    ):
        bm = MeshBuilder()
        bm.add_box((0, 0, 0.06), sz)
        bm.add_ellipsoid((0, sz[1]*0.5 + 0.03, 0.05), sz[0]*0.42, 0.045, 0.055, lat=5, lon=8) # bedroll
        if ant:
            bm.add_box((-0.12, 0.34, 0.06), (0.014, 0.50, 0.014))
        if cross:
            bm.add_box((0, 0.02, sz[2]*0.5 + 0.07), (0.11, 0.03, 0.016))
            bm.add_box((0, 0.02, sz[2]*0.5 + 0.07), (0.03, 0.11, 0.016))
        write_static_glb(f"{g}backpacks/{bid}.glb", bm, col, metallic=0.04, roughness=0.80)

    # Goggles
    for gid, col in (
        ("flipped_up", (36, 40, 44, 255)),
        ("tinted",     (22, 28, 36, 255)),
        ("clear",      (182, 212, 224, 210)),
    ):
        gm = MeshBuilder()
        gm.add_box((0, 0, 0), (0.19, 0.058, 0.032))
        gm.add_box((-0.046, 0, -0.014), (0.066, 0.042, 0.016))
        gm.add_box(( 0.046, 0, -0.014), (0.066, 0.042, 0.016))
        write_static_glb(f"{g}goggles/{gid}.glb", gm, col, metallic=0.18, roughness=0.12)

    # Pouches
    for pid, cnt, col in (
        ("rifle_mag_3x", 3, (64, 70, 48, 255)),
        ("heavy_mag_4x", 4, (58, 62, 46, 255)),
        ("medic_ifak",   2, (88, 72, 58, 255)),
    ):
        pm = MeshBuilder()
        sx0 = -0.052 * (cnt - 1)
        for i in range(cnt):
            pm.add_box((sx0 + i*0.104, 0, 0), (0.082, 0.155, 0.055))
        write_static_glb(f"{g}pouches/{pid}.glb", pm, col, metallic=0.04, roughness=0.78)

    # Tactical gloves
    gl = MeshBuilder()
    gl.add_ellipsoid((0, 0, 0), 0.045, 0.050, 0.032, lat=6, lon=10)
    write_static_glb(f"{g}gloves/tactical_gloves.glb", gl, (38, 38, 36, 255), metallic=0.08, roughness=0.52)

    print("Generated all Frontline Stage 2 .glb models and 512x512 PNG textures successfully.")

if __name__ == "__main__":
    main()
