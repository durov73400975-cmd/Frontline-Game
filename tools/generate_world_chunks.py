#!/usr/bin/env python3
"""
Generate dense, water-safe, collision-free 36x36 km binary world chunk grids (v3.0)
for all 3 Frontline regions: berdyansk, kharkiv, donetsk.

Key v3.0 upgrades:
- Distinct urban planning per city:
  * Berdyansk: Azov port quay + seaside promenade + resort Spit + southern private suburbs
  * Kharkiv:   Dense Saltivka/Oleksiivka courtyard blocks + oak/pine forest parks +
               KhTZ SE industrial zone + Pechenihy Reservoir dry shoreline cottages
  * Donetsk:   Wide boulevards + heavy metallurgical/warehouse belt + Kalmius embankment +
               connected satellite mining towns (Makiivka, Horlivka, Yenakiieve, Khartsyzk)
- Proper civic zones (schools + hospitals), shops, industrial/warehouses, courtyards,
  shelterbelts (лісосмуги), groves, bus stops, benches, street lamps, parked transport
- Accurate water masks, ZERO floating sea cranes, ZERO overlaps, every chunk < 4096 props

Binary format matches lf::world::AsyncChunkHeader / AsyncChunkProp in src/async_streaming.hpp:
  Header (<IIiiIf): magic=0x4B4E4843 ('CHNK'), version=1, cx, cz, propCount, baseHeight
  Prop   (<ffffHH): x, y, z, yawDeg, modelType (WorldModelType enum), flags
"""
import json
import math
import random
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "assets" / "world_chunks"

SECTOR_SIZE = 1500.0
GRID_HALF = 12  # indices -12..+11 => [-18000, +18000] m
CHUNK_MAGIC = 0x4B4E4843
CHUNK_VERSION = 1

# WorldModelType enum values from src/world_assets.hpp
M_SEDAN = 0
M_BUS = 1
M_TRUCK = 2
M_TRAIN = 3
M_LAMP = 4
M_BUS_STOP = 5
M_PINE = 6
M_OAK = 7
M_BENCH = 8
M_CRANE = 9
M_PANEL = 10
M_HOUSE = 11
M_SHOP = 12
M_SCHOOL = 13
M_HOSPITAL = 14
M_KHRUSH = 15
M_TOWER12 = 16
M_SUPERMARKET = 17
M_GAS = 18
M_GARAGE = 19
M_FIRESTATION = 20
M_BIRCH = 21
M_POPLAR = 22
M_BUSH = 23
M_ROCK = 24
M_FACTORY = 25
M_WAREHOUSE = 26
M_ELEVATOR = 27
M_COOLING = 28
M_SUV = 29
M_PICKUP = 30
M_MINIBUS = 31
M_FIRE_TRUCK = 32
M_AMBULANCE = 33
M_EXCAVATOR = 34
M_TRACTOR = 35
M_DUMP_TRUCK = 36

MIN_RADIUS = {
    M_SEDAN: 4.5, M_BUS: 6.5, M_TRUCK: 6.0, M_TRAIN: 10.5,
    M_LAMP: 3.0, M_BUS_STOP: 4.2, M_PINE: 3.2, M_OAK: 3.6, M_BENCH: 2.8,
    M_CRANE: 16.0, M_PANEL: 16.0, M_HOUSE: 8.5, M_SHOP: 12.0, M_SCHOOL: 18.0, M_HOSPITAL: 18.0,
    M_KHRUSH: 16.0, M_TOWER12: 18.0, M_SUPERMARKET: 19.0, M_GAS: 16.0, M_GARAGE: 11.0, M_FIRESTATION: 16.0,
    M_BIRCH: 3.2, M_POPLAR: 3.2, M_BUSH: 2.6, M_ROCK: 2.8,
    M_FACTORY: 22.0, M_WAREHOUSE: 20.0, M_ELEVATOR: 18.0, M_COOLING: 18.0,
    M_SUV: 5.0, M_PICKUP: 5.2, M_MINIBUS: 6.0, M_FIRE_TRUCK: 7.2,
    M_AMBULANCE: 5.8, M_EXCAVATOR: 7.0, M_TRACTOR: 5.4, M_DUMP_TRUCK: 7.2,
}

REGIONS = {
    "berdyansk": [
        ("Приморськ", -8350, 725, True),
        ("Андріївка", -3825, -9425, False),
        ("Осипенко", 675, -4425, False),
        ("Нововасилівка", 2375, -2475, False),
        ("Чернігівка", -11200, -12125, False),
        ("Берестове", -275, -10575, False),
        ("Мангуш", 9925, -8400, True),
    ],
    "kharkiv": [
        ("Дергачі", -1975, -3275, True),
        ("Люботин", -5350, 1300, True),
        ("Мерефа", -3050, 4875, True),
        ("Чугуїв", 8175, 4400, True),
        ("Печеніги", 12725, 3325, False),
        ("Старий Салтів", 9650, -2150, False),
        ("Безлюдівка", 700, 3475, False),
    ],
    "donetsk": [
        ("Макіївка", 2300, -700, True),
        ("Горлівка", 4000, -7700, True),
        ("Єнакієве", 7475, -5800, True),
        ("Харцизьк", 6350, -550, True),
        ("Ясинувата", 1100, -2925, True),
        ("Моспине", 4850, 3925, False),
        ("Амвросіївка", 12600, 6350, True),
    ],
}

# Secondary regional connector roads (matching src/regions.cpp IsRoadOnRegion)
EXTRA_ROADS = {
    "berdyansk": [],
    "kharkiv": [
        ((8175.0, 4400.0), (12725.0, 3325.0)),
        ((9650.0, -2150.0), (12725.0, 3325.0)),
    ],
    "donetsk": [
        ((2300.0, -700.0), (6350.0, -550.0)),
        ((2300.0, -700.0), (4000.0, -7700.0)),
        ((4000.0, -7700.0), (7475.0, -5800.0)),
    ],
}


def dist_to_seg(px, pz, x1, z1, x2, z2):
    dx, dz = x2 - x1, z2 - z1
    l2 = dx * dx + dz * dz
    if l2 < 1e-3:
        return math.hypot(px - x1, pz - z1)
    t = max(0.0, min(1.0, ((px - x1) * dx + (pz - z1) * dz) / l2))
    return math.hypot(px - (x1 + t * dx), pz - (z1 + t * dz))


def closest_road_info(px, pz, map_id, settlements):
    segs = [((0.0, 0.0), (float(sx), float(sz))) for _, sx, sz, _ in settlements]
    segs.extend(EXTRA_ROADS.get(map_id, ()))
    best_d = 1e9
    best_vec = (1.0, 0.0)
    best_proj = (px, pz)
    for (x1, z1), (x2, z2) in segs:
        dx, dz = x2 - x1, z2 - z1
        l2 = dx * dx + dz * dz
        if l2 < 1e-3:
            continue
        t = max(0.0, min(1.0, ((px - x1) * dx + (pz - z1) * dz) / l2))
        qx, qz = x1 + t * dx, z1 + t * dz
        d = math.hypot(px - qx, pz - qz)
        if d < best_d:
            best_d = d
            l = math.sqrt(l2)
            best_vec = (dx / l, dz / l)
            best_proj = (qx, qz)
    return best_d, best_vec, best_proj


def terrain_height(map_id: str, x: float, z: float) -> float:
    if map_id == "berdyansk":
        if z > 4500.0:
            return -2.8 * min(1.0, (z - 4500.0) / 1800.0)
        return math.sin(x * 0.0007) * 4.5 + math.cos(z * 0.0007) * 3.8
    if map_id == "kharkiv":
        return math.sin(x * 0.0006) * 8.0 + math.cos(z * 0.0005) * 7.2
    return math.sin(x * 0.0008) * 10.5 + math.cos(z * 0.0007) * 8.4


def in_chunk(x, z, x0, z0, pad=22.0):
    return (x0 + pad <= x <= x0 + SECTOR_SIZE - pad) and (z0 + pad <= z <= z0 + SECTOR_SIZE - pad)


def is_water(map_id: str, x: float, z: float) -> bool:
    if map_id == "berdyansk":
        if 5600.0 <= z <= 9400.0:
            spit_x = -450.0 - (z - 5600.0) * 0.22
            if abs(x - spit_x) < 260.0:
                return False
        return z > 5800.0
    if map_id == "kharkiv":
        if dist_to_seg(x, z, -85.0, -580.0, 0.0, 15.0) < 42.0:
            return True
        if dist_to_seg(x, z, 0.0, 15.0, 55.0, 590.0) < 45.0:
            return True
        rx = (x - 11400.0) / 720.0
        rz = (z - 600.0) / 3650.0
        if rx * rx + rz * rz < 1.0:
            return True
        return False
    if map_id == "donetsk":
        if dist_to_seg(x, z, 120.0, -8200.0, 420.0, 6800.0) < 58.0:
            return True
        rx = (x - 240.0) / 170.0
        rz = (z - 1100.0) / 720.0
        if rx * rx + rz * rz < 1.0:
            return True
        return False
    return False


class ChunkBuilder:
    def __init__(self, map_id: str, x0: float, z0: float):
        self.map_id = map_id
        self.x0 = x0
        self.z0 = z0
        self.props = []
        self.buckets = {}

    def _cell(self, x, z):
        return int(math.floor(x / 24.0)), int(math.floor(z / 24.0))

    def add(self, x, z, yaw, mt, flags, allow_water=False):
        if len(self.props) >= 4000:
            return False
        if not in_chunk(x, z, self.x0, self.z0):
            return False
        if not allow_water and is_water(self.map_id, x, z):
            return False
        rad = MIN_RADIUS.get(mt, 3.5)
        cx, cz = self._cell(x, z)
        for dx in (-1, 0, 1):
            for dz in (-1, 0, 1):
                for ox, oz, orad in self.buckets.get((cx + dx, cz + dz), ()):
                    min_d = max(rad, orad) * 0.88
                    if (x - ox) ** 2 + (z - oz) ** 2 < min_d * min_d:
                        return False
        y = 0.0 if (allow_water and is_water(self.map_id, x, z)) else terrain_height(self.map_id, x, z)
        self.props.append((float(x), float(y), float(z), float(yaw), int(mt), int(flags)))
        self.buckets.setdefault((cx, cz), []).append((x, z, rad))
        return True


def add_shelterbelt(cb, sx, sz, dx, dz, length, count, rng, tree_pool):
    perp_x, perp_z = -dz, dx
    for i in range(count):
        t = (i / max(1, count - 1) - 0.5) * length
        lat = rng.uniform(-7.0, 7.0)
        cb.add(sx + dx * t + perp_x * lat, sz + dz * t + perp_z * lat,
               rng.uniform(0, 360), rng.choice(tree_pool), 2)


def add_grove(cb, cx, cz, radius, count, rng, tree_pool):
    for _ in range(count):
        a = rng.uniform(0.0, math.tau)
        r = radius * math.sqrt(rng.random())
        cb.add(cx + math.cos(a) * r, cz + math.sin(a) * r,
               rng.uniform(0, 360), rng.choice(tree_pool), 2)


def add_urban_block(cb, bx, bz, block_size, rng, profile, tree_pool):
    half = block_size * 0.5
    # Perimeter street lighting along block corners & mid-edges
    for lx, lz, lyaw in (
        (bx - half + 8, bz - half + 8, 90.0),
        (bx + half - 8, bz - half + 8, 180.0),
        (bx - half + 8, bz + half - 8, 0.0),
        (bx + half - 8, bz + half - 8, 270.0),
        (bx, bz - half + 6, 180.0),
        (bx, bz + half - 6, 0.0),
    ):
        cb.add(lx, lz, lyaw, M_LAMP, 2)

    if profile == "core":
        # Dense Ukrainian microdistrict: perimeter panel houses + corner shops + green courtyard
        cb.add(bx - half * 0.60, bz - half * 0.62, 0.0, M_PANEL, 1)
        cb.add(bx + half * 0.04, bz - half * 0.62, 0.0, M_PANEL if rng.random() < 0.78 else M_SHOP, 1)
        cb.add(bx + half * 0.62, bz - half * 0.42, 90.0, rng.choice([M_PANEL, M_SHOP]), 1)
        cb.add(bx - half * 0.62, bz + half * 0.40, 270.0, rng.choice([M_PANEL, M_SHOP]), 1)
        cb.add(bx - half * 0.14, bz + half * 0.62, 180.0, M_PANEL, 1)
        cb.add(bx + half * 0.56, bz + half * 0.58, 180.0, M_PANEL if rng.random() < 0.72 else M_SHOP, 1)
        # Inner courtyard park, benches, parked sedans, bus stop
        add_grove(cb, bx, bz, 48.0, 6, rng, tree_pool)
        cb.add(bx - 16, bz + 12, 90.0, M_BENCH, 2)
        cb.add(bx + 16, bz - 12, 270.0, M_BENCH, 2)
        cb.add(bx + 26, bz + 20, rng.choice([0, 90, 180, 270]), M_SEDAN, 1)
        cb.add(bx - 28, bz - 18, rng.choice([0, 90, 180, 270]), M_SEDAN, 1)
        if rng.random() < 0.55:
            cb.add(bx - half + 10, bz, 90.0, M_BUS_STOP, 1)
    elif profile == "civic":
        # School or hospital campus with plaza, shops, benches, trees, and bus stop
        main_bld = rng.choice([M_SCHOOL, M_HOSPITAL])
        cb.add(bx, bz - half * 0.30, 0.0, main_bld, 1)
        cb.add(bx - half * 0.60, bz + half * 0.52, 0.0, M_SHOP, 1)
        cb.add(bx + half * 0.60, bz + half * 0.52, 180.0, M_PANEL, 1)
        cb.add(bx - half * 0.64, bz - half * 0.32, 90.0, M_PANEL, 1)
        cb.add(bx + half * 0.64, bz - half * 0.32, 270.0, M_SHOP, 1)
        add_grove(cb, bx, bz + half * 0.30, 44.0, 6, rng, tree_pool)
        cb.add(bx - 14, bz + half * 0.24, 0.0, M_BENCH, 2)
        cb.add(bx + 14, bz + half * 0.24, 180.0, M_BENCH, 2)
        cb.add(bx + half - 12, bz, 270.0, M_BUS_STOP, 1)
        cb.add(bx - 22, bz + 8, 90.0, rng.choice([M_BUS, M_SEDAN]), 1)
    elif profile == "industrial":
        # Warehouse / factory yards with cargo trucks
        cb.add(bx - half * 0.50, bz - half * 0.44, 0.0, M_PANEL, 1)
        cb.add(bx + half * 0.50, bz - half * 0.44, 0.0, M_PANEL, 1)
        cb.add(bx - half * 0.50, bz + half * 0.42, 180.0, M_SHOP, 1)
        cb.add(bx + half * 0.46, bz + half * 0.40, 180.0, M_PANEL, 1)
        cb.add(bx, bz + 6, 90.0, M_TRUCK, 1)
        cb.add(bx + 28, bz - 10, 0.0, M_TRUCK, 1)
        if rng.random() < 0.6:
            cb.add(bx - 26, bz - 4, 90.0, M_TRUCK, 1)
        cb.add(bx + half - 14, bz - half + 14, rng.uniform(0, 360), rng.choice(tree_pool), 2)
    elif profile == "park":
        # Urban park / embankment green zone with benches, lamps, and dense trees
        add_grove(cb, bx, bz, half * 0.72, 14, rng, tree_pool)
        cb.add(bx - 18, bz, 90.0, M_BENCH, 2)
        cb.add(bx + 18, bz, 270.0, M_BENCH, 2)
        cb.add(bx, bz + 20, 0.0, M_BENCH, 2)
        cb.add(bx, bz - half + 16, 180.0, M_BUS_STOP, 1)
    elif profile == "suburb":
        offsets = [
            (-0.62, -0.58, 0), (0.0, -0.58, 0), (0.62, -0.58, 90),
            (-0.62,  0.58, 270), (0.0,  0.58, 180), (0.62,  0.58, 180),
        ]
        for idx, (ox, oz, yaw) in enumerate(offsets):
            mt = M_SHOP if (idx == 2 and rng.random() < 0.28) else M_HOUSE
            px = bx + ox * half
            pz = bz + oz * half
            cb.add(px, pz, float(yaw), mt, 1)
            cb.add(px + rng.uniform(-16, 16), pz + rng.uniform(-16, 16),
                   rng.uniform(0, 360), rng.choice(tree_pool), 2)
        if rng.random() < 0.55:
            cb.add(bx, bz + 14, rng.choice([0, 90]), M_SEDAN, 1)
        if rng.random() < 0.30:
            cb.add(bx - half + 12, bz - 8, 0.0, M_BUS_STOP, 1)
    else:  # village
        for ox, oz, yaw in (
            (-0.56, -0.44, 0), (0.0, -0.44, 0), (0.56, -0.44, 0),
            (-0.34,  0.44, 180), (0.34,  0.44, 180),
        ):
            mt = M_SHOP if (ox == 0.0 and rng.random() < 0.22) else M_HOUSE
            cb.add(bx + ox * half, bz + oz * half, float(yaw), mt, 1)
        add_grove(cb, bx - half * 0.22, bz + 4, 48.0, 5, rng, tree_pool)
        if rng.random() < 0.35:
            cb.add(bx + 22, bz, 90.0, M_TRUCK, 1)


def generate_chunk(map_id: str, cx: int, cz: int, settlements):
    x0 = cx * SECTOR_SIZE
    z0 = cz * SECTOR_SIZE
    mid_x = x0 + SECTOR_SIZE * 0.5
    mid_z = z0 + SECTOR_SIZE * 0.5
    rng = random.Random(hash((map_id, cx, cz)) & 0xFFFFFFFF)

    cb = ChunkBuilder(map_id, x0, z0)
    base_h = terrain_height(map_id, mid_x, mid_z)

    if map_id == "kharkiv":
        tree_pool = [M_PINE, M_OAK, M_OAK, M_BIRCH, M_BIRCH, M_POPLAR]
    elif map_id == "donetsk":
        tree_pool = [M_OAK, M_POPLAR, M_POPLAR, M_PINE, M_BIRCH]
    else:
        tree_pool = [M_OAK, M_POPLAR, M_PINE, M_BIRCH]

    # Open water check (skip open sea chunks; populate Berdyansk Spit resort strip)
    if is_water(map_id, mid_x, mid_z):
        if map_id == "berdyansk" and 5600.0 <= mid_z <= 9400.0:
            spit_x = -450.0 - (mid_z - 5600.0) * 0.22
            if x0 <= spit_x <= x0 + SECTOR_SIZE:
                for gz in range(3):
                    sz = z0 + 260.0 + gz * 440.0
                    sx = -450.0 - (sz - 5600.0) * 0.22
                    cb.add(sx, sz, 90.0, M_HOUSE, 1)
                    cb.add(sx + 48.0, sz + 22.0, 0.0, M_SHOP, 1)
                    add_grove(cb, sx - 55.0, sz, 95.0, 6, rng, tree_pool)
                    cb.add(sx + 18.0, sz - 42.0, 180.0, M_LAMP, 2)
                    cb.add(sx - 24.0, sz + 36.0, 0.0, M_BENCH, 2)
        return base_h, cb.props

    d_city = math.hypot(mid_x, mid_z)
    near_settlement = None
    d_set = 1e9
    for name, sx, sz, is_city in settlements:
        d = math.hypot(mid_x - sx, mid_z - sz)
        if d < d_set:
            d_set = d
            near_settlement = (name, sx, sz, is_city)

    hw_dist, (hw_dx, hw_dz), (hw_qx, hw_qz) = closest_road_info(mid_x, mid_z, map_id, settlements)

    # 0. Berdyansk Sea Port Quay & Coastal Promenade (strictly dry shoreline z<=5750)
    if map_id == "berdyansk" and z0 <= 5800.0 and (z0 + SECTOR_SIZE) >= 5200.0 and abs(mid_x) < 2600.0:
        for gx in range(3):
            qx = x0 + (gx + 0.5) * (SECTOR_SIZE / 3.0)
            if abs(qx) < 1800.0:
                cb.add(qx - 180.0, 5710.0, 180.0, M_CRANE, 1)
                cb.add(qx + 180.0, 5710.0, 180.0, M_CRANE, 1)
                cb.add(qx, 5580.0, 0.0, M_TRUCK, 1)
            add_grove(cb, qx, 5480.0, 110.0, 7, rng, tree_pool)
            cb.add(qx - 40.0, 5630.0, 0.0, M_BENCH, 2)
            cb.add(qx + 40.0, 5630.0, 0.0, M_LAMP, 2)
            cb.add(qx, 5520.0, 0.0, M_SHOP, 1)

    # 1. Dense Urban Core (3x3 microdistricts, tailored per city!)
    if d_city < 3800.0:
        grid_n = 3
        step = SECTOR_SIZE / grid_n
        for gz in range(grid_n):
            for gx in range(grid_n):
                bx = x0 + (gx + 0.5) * step
                bz = z0 + (gz + 0.5) * step
                if is_water(map_id, bx, bz):
                    continue
                if map_id == "berdyansk" and bz > 5200.0:
                    # Azov coastal port quay & promenade (strictly dry shoreline!)
                    if abs(bx) < 1800.0:
                        cb.add(bx, min(bz + 120.0, 5740.0), 180.0, M_CRANE, 1)
                    add_grove(cb, bx, bz - 65.0, 105.0, 7, rng, tree_pool)
                    cb.add(bx - 38, bz + 35, 0.0, M_BENCH, 2)
                    cb.add(bx + 38, bz + 35, 0.0, M_LAMP, 2)
                    cb.add(bx, bz - 10, 0.0, M_SHOP, 1)
                    continue
                r = rng.random()
                if map_id == "kharkiv":
                    if bx > 900 and bz > 600 and r < 0.55:
                        prof = "industrial"  # KhTZ-style SE industrial belt
                    elif r < 0.14:
                        prof = "civic"
                    elif r < 0.25:
                        prof = "park"
                    elif d_city > 2800.0 and r < 0.52:
                        prof = "suburb"
                    else:
                        prof = "core"
                elif map_id == "donetsk":
                    if bx < -600 and bz > 300 and r < 0.58:
                        prof = "industrial"  # Metallurgical belt
                    elif r < 0.13:
                        prof = "civic"
                    elif r < 0.36:
                        prof = "industrial"
                    elif r < 0.44:
                        prof = "park"
                    else:
                        prof = "core"
                else:  # berdyansk
                    if r < 0.14:
                        prof = "civic"
                    elif r < 0.22:
                        prof = "industrial"
                    elif r < 0.32:
                        prof = "park"
                    elif d_city > 2500.0 and r < 0.60:
                        prof = "suburb"
                    else:
                        prof = "core"
                add_urban_block(cb, bx, bz, step * 0.72, rng, prof, tree_pool)
        cb.add(mid_x + 48, mid_z - 32, 90.0, M_BUS_STOP, 1)
        cb.add(mid_x - 48, mid_z + 32, 270.0, M_BUS_STOP, 1)
        cb.add(mid_x - 36, mid_z + 24, 0.0, M_BUS, 1)
        # Courtyard pocket fill: extra shop, parked sedans, street lamps & shade trees
        cb.add(mid_x + 92, mid_z + 78, 0.0, M_SUPERMARKET if rng.random() < 0.35 else M_SHOP, 1)
        # Region-tailored architectural variety: 5F brick, 12F modern towers, garages & fire stations
        arch_r = rng.random()
        if map_id == "kharkiv":
            b_type = M_TOWER12 if arch_r < 0.34 else (M_KHRUSH if arch_r < 0.72 else M_FIRESTATION)
        elif map_id == "donetsk":
            b_type = M_KHRUSH if arch_r < 0.42 else (M_TOWER12 if arch_r < 0.68 else M_FIRESTATION)
        else:
            b_type = M_KHRUSH if arch_r < 0.56 else (M_TOWER12 if arch_r < 0.74 else M_FIRESTATION)
        cb.add(mid_x - 140, mid_z + 115, rng.choice([0, 90, 180, 270]), b_type, 1)
        cb.add(mid_x + 148, mid_z - 110, rng.choice([0, 90, 180, 270]), M_GARAGE, 1)
        # Region-specific heavy industrial complexes (logical city silhouettes)
        if map_id == "donetsk":
            ind_t = M_FACTORY if rng.random() < 0.42 else (M_COOLING if rng.random() < 0.30 else M_WAREHOUSE)
        elif map_id == "kharkiv":
            ind_t = M_FACTORY if rng.random() < 0.40 else (M_WAREHOUSE if rng.random() < 0.65 else M_COOLING)
        else:
            ind_t = M_ELEVATOR if rng.random() < 0.38 else (M_WAREHOUSE if rng.random() < 0.72 else M_FACTORY)
        cb.add(mid_x - 165, mid_z - 135, rng.choice([0, 90, 180, 270]), ind_t, 1)
        cb.add(mid_x - 86, mid_z - 72, 180.0, M_SEDAN, 2)
        cb.add(mid_x - 74, mid_z - 72, 180.0, M_SEDAN, 2)
        cb.add(mid_x + 76, mid_z + 94, 0.0, M_BENCH, 2)
        cb.add(mid_x + 84, mid_z + 94, 0.0, M_LAMP, 2)
        add_grove(cb, mid_x - 110, mid_z + 96, 62.0, 5, rng, tree_pool)

    # 2. Inner Suburban Ring
    elif d_city < 6500.0:
        grid_n = 3
        step = SECTOR_SIZE / grid_n
        for gz in range(grid_n):
            for gx in range(grid_n):
                bx = x0 + (gx + 0.5) * step
                bz = z0 + (gz + 0.5) * step
                if is_water(map_id, bx, bz):
                    continue
                r = rng.random()
                if map_id == "kharkiv" and r < 0.28:
                    add_grove(cb, bx, bz, 155.0, 11, rng, tree_pool)
                elif map_id == "donetsk" and r < 0.26:
                    add_urban_block(cb, bx, bz, step * 0.68, rng, "industrial", tree_pool)
                elif r < 0.72:
                    add_urban_block(cb, bx, bz, step * 0.68, rng, "suburb", tree_pool)
                else:
                    add_urban_block(cb, bx, bz, step * 0.64, rng, "village", tree_pool)
        add_shelterbelt(cb, mid_x, z0 + 110.0, 1.0, 0.0, 980.0, 13, rng, tree_pool)
        add_shelterbelt(cb, mid_x, z0 + SECTOR_SIZE - 140.0, 1.0, 0.0, 920.0, 10, rng, tree_pool)
        cb.add(mid_x + 56, mid_z - 42, 90.0, M_BUS_STOP, 1)
        cb.add(mid_x - 62, mid_z + 36, 0.0, M_SUPERMARKET if rng.random() < 0.25 else M_SHOP, 1)
        cb.add(mid_x + 118, mid_z + 82, rng.choice([0, 90, 180, 270]), M_GARAGE, 1)
        if rng.random() < 0.32:
            cb.add(mid_x - 118, mid_z - 94, rng.choice([0, 90, 180, 270]), M_GAS, 1)
        if rng.random() < 0.42:
            cb.add(mid_x + 96, mid_z - 122, rng.choice([0, 90, 180, 270]), M_KHRUSH, 1)
        cb.add(mid_x - 42, mid_z + 36, 0.0, rng.choice([M_SEDAN, M_SUV, M_PICKUP, M_MINIBUS]), 2)
        if rng.random() < 0.28:
            cb.add(mid_x + 56, mid_z + 44, rng.choice([0, 90, 180, 270]), rng.choice([M_EXCAVATOR, M_DUMP_TRUCK, M_FIRE_TRUCK, M_AMBULANCE]), 2)
        cb.add(mid_x + 44, mid_z - 28, 90.0, M_LAMP, 2)

    # 3. Surrounding Towns & Villages (all 21 satellite settlements)
    elif near_settlement is not None and d_set < (2700.0 if near_settlement[3] else 2300.0):
        _, _, _, is_city = near_settlement
        grid_n = 3
        step = SECTOR_SIZE / grid_n
        for gz in range(grid_n):
            for gx in range(grid_n):
                bx = x0 + (gx + 0.5) * step
                bz = z0 + (gz + 0.5) * step
                if is_water(map_id, bx, bz):
                    continue
                if is_city:
                    r = rng.random()
                    if r < 0.15:
                        prof = "civic"
                    elif r < 0.44:
                        prof = "core"
                    elif r < (0.66 if map_id == "donetsk" else 0.58):
                        prof = "industrial"
                    else:
                        prof = "suburb"
                else:
                    prof = "suburb" if rng.random() < 0.44 else "village"
                add_urban_block(cb, bx, bz, step * 0.66, rng, prof, tree_pool)
        cb.add(mid_x, mid_z, 0.0 if is_city else 90.0, M_BUS if is_city else M_TRUCK, 1)
        cb.add(mid_x + 42, mid_z - 36, 90.0, M_BUS_STOP, 1)
        cb.add(mid_x - 54, mid_z - 28, 0.0, M_SUPERMARKET if (is_city and rng.random() < 0.35) else M_SHOP, 1)
        if is_city:
            cb.add(mid_x + 112, mid_z + 92, rng.choice([0, 90, 180, 270]), M_KHRUSH if rng.random() < 0.65 else M_FIRESTATION, 1)
            cb.add(mid_x - 108, mid_z + 96, rng.choice([0, 90, 180, 270]), M_GARAGE, 1)
        cb.add(mid_x + 34, mid_z + 28, 180.0, rng.choice([M_SEDAN, M_SUV, M_PICKUP, M_MINIBUS]), 2)
        if is_city:
            cb.add(mid_x - 36, mid_z + 48, 90.0, rng.choice([M_AMBULANCE, M_FIRE_TRUCK, M_DUMP_TRUCK, M_EXCAVATOR]), 2)
        add_grove(cb, mid_x - 88, mid_z + 72, 70.0, 6, rng, tree_pool)

    # 4. Highway & Connector Corridors (lamps cleanly on road shoulders)
    elif hw_dist < 1200.0:
        perp_x, perp_z = -hw_dz, hw_dx
        for side in (-1.0, 1.0):
            add_shelterbelt(
                cb, hw_qx + perp_x * side * 95.0, hw_qz + perp_z * side * 95.0,
                hw_dx, hw_dz, 1250.0, 11, rng, tree_pool
            )
            for k in (-420.0, -140.0, 140.0, 420.0):
                cb.add(hw_qx + hw_dx * k + perp_x * side * 14.0,
                       hw_qz + hw_dz * k + perp_z * side * 14.0,
                       0.0 if side < 0 else 180.0, M_LAMP, 2)
        cb.add(hw_qx + perp_x * 26.0, hw_qz + perp_z * 26.0, 90.0, M_BUS_STOP, 1)
        # Highway rest stop / roadside cafe pocket
        cb.add(hw_qx - perp_x * 38.0, hw_qz - perp_z * 38.0, 0.0, M_GAS if rng.random() < 0.28 else M_SHOP, 1)
        if rng.random() < 0.14:
            cb.add(hw_qx + perp_x * 58.0, hw_qz + perp_z * 58.0, rng.choice([0, 90, 180, 270]),
                   M_ELEVATOR if rng.random() < 0.55 else M_WAREHOUSE, 1)
        cb.add(hw_qx - perp_x * 24.0 + hw_dx * 16.0, hw_qz - perp_z * 24.0 + hw_dz * 16.0, 0.0, rng.choice([M_SEDAN, M_SUV, M_PICKUP, M_MINIBUS]), 2)
        if rng.random() < 0.25:
            cb.add(hw_qx + perp_x * 28.0 - hw_dx * 22.0, hw_qz + perp_z * 28.0 - hw_dz * 22.0, 90.0, rng.choice([M_DUMP_TRUCK, M_TRACTOR]), 2)
        cb.add(hw_qx - perp_x * 24.0 - hw_dx * 18.0, hw_qz - perp_z * 24.0 - hw_dz * 18.0, 0.0, M_TRUCK, 2)
        cb.add(hw_qx - perp_x * 30.0 + hw_dx * 28.0, hw_qz - perp_z * 30.0 + hw_dz * 28.0, 90.0, M_BENCH, 2)
        for _ in range(rng.randint(6, 10)):
            along = rng.uniform(-520.0, 520.0)
            side = rng.choice([-1.0, 1.0])
            off = rng.uniform(55.0, 185.0)
            hx = hw_qx + hw_dx * along + perp_x * side * off
            hz = hw_qz + hw_dz * along + perp_z * side * off
            cb.add(hx, hz, rng.choice([0, 90, 180, 270]), M_SHOP if rng.random() < 0.24 else M_HOUSE, 1)
        for _ in range(2):
            add_grove(cb, x0 + rng.uniform(220, SECTOR_SIZE - 220),
                      z0 + rng.uniform(220, SECTOR_SIZE - 220),
                      rng.uniform(110, 210), rng.randint(6, 11), rng, tree_pool)

    # 5. Open Countryside (fields framed by shelterbelts, forest groves, small farms)
    else:
        if rng.random() < 0.22:
            cb.add(mid_x + rng.uniform(-160, 160), mid_z + rng.uniform(-160, 160), rng.choice([0, 90, 180, 270]), M_TRACTOR, 2)
        add_shelterbelt(cb, mid_x, z0 + rng.uniform(220, 620), 1.0, 0.0, 1280.0, rng.randint(10, 13), rng, tree_pool)
        add_shelterbelt(cb, x0 + rng.uniform(220, 680), mid_z, 0.0, 1.0, 1200.0, rng.randint(9, 12), rng, tree_pool)
        n_groves = 3 if map_id == "kharkiv" else 2
        for _ in range(n_groves):
            add_grove(cb, x0 + rng.uniform(220, SECTOR_SIZE - 220),
                      z0 + rng.uniform(220, SECTOR_SIZE - 220),
                      rng.uniform(130, 250), rng.randint(9, 14), rng, tree_pool)
        if rng.random() < 0.62:
            fx = x0 + rng.uniform(300, SECTOR_SIZE - 300)
            fz = z0 + rng.uniform(300, SECTOR_SIZE - 300)
            cb.add(fx, fz, rng.choice([0, 90, 180, 270]), M_HOUSE, 1)
            cb.add(fx + 38, fz + 18, rng.choice([0, 90, 180, 270]), M_HOUSE, 1)
            cb.add(fx + 18, fz + 36, rng.choice([0, 90, 180, 270]), M_TRUCK if rng.random() < 0.45 else M_SEDAN, 2)
            add_grove(cb, fx + 15, fz - 14, 52.0, 5, rng, tree_pool)
        # Natural undergrowth bushes & weathered boulders per region
        n_bush = 6 if map_id == "kharkiv" else 4
        for _ in range(n_bush):
            cb.add(x0 + rng.uniform(120, SECTOR_SIZE - 120),
                   z0 + rng.uniform(120, SECTOR_SIZE - 120),
                   rng.uniform(0, 360), M_BUSH, 2)
        n_rock = 3 if map_id == "donetsk" else (2 if map_id == "berdyansk" else 2)
        for _ in range(n_rock):
            cb.add(x0 + rng.uniform(140, SECTOR_SIZE - 140),
                   z0 + rng.uniform(140, SECTOR_SIZE - 140),
                   rng.uniform(0, 360), M_ROCK, 2)

    return base_h, cb.props


def main():
    summary = {"version": "7.0", "sectorSize": SECTOR_SIZE, "gridRange": [-GRID_HALF, GRID_HALF - 1], "regions": {}}
    total_files = 0
    total_props = 0

    for map_id, settlements in REGIONS.items():
        rdir = OUT_DIR / map_id
        rdir.mkdir(parents=True, exist_ok=True)
        r_files = 0
        r_props = 0
        r_max_chunk = 0
        r_water = 0
        r_counts = {}
        for cz in range(-GRID_HALF, GRID_HALF):
            for cx in range(-GRID_HALF, GRID_HALF):
                base_h, props = generate_chunk(map_id, cx, cz, settlements)
                path = rdir / f"chunk_{cx}_{cz}.bin"
                with open(path, "wb") as f:
                    f.write(struct.pack("<IIiiIf", CHUNK_MAGIC, CHUNK_VERSION, cx, cz, len(props), float(base_h)))
                    for px, py, pz, yaw, mt, flags in props:
                        f.write(struct.pack("<ffffHH", float(px), float(py), float(pz), float(yaw), int(mt), int(flags)))
                        r_counts[mt] = r_counts.get(mt, 0) + 1
                        if is_water(map_id, px, pz):
                            r_water += 1
                r_files += 1
                r_props += len(props)
                r_max_chunk = max(r_max_chunk, len(props))
        summary["regions"][map_id] = {
            "chunks": r_files,
            "props": r_props,
            "maxPropsPerChunk": r_max_chunk,
            "propsInWater": r_water,
            "byType": {str(k): v for k, v in sorted(r_counts.items())},
        }
        total_files += r_files
        total_props += r_props
        print(f"  {map_id}: {r_files} chunks, {r_props:,} props (max/chunk={r_max_chunk}, in_water={r_water})")

    with open(OUT_DIR / "manifest.json", "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=2, ensure_ascii=False)
    print(f"Total generated: {total_files} chunks, {total_props:,} props covering 36x36 km per region.")


if __name__ == "__main__":
    main()
