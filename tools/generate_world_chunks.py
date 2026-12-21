#!/usr/bin/env python3
"""
Generate complete 36x36 km binary world chunk grids for all 3 Frontline regions:
berdyansk, kharkiv, donetsk.

Binary format matches lf::world::AsyncChunkHeader / AsyncChunkProp in src/async_streaming.hpp:
  Header (<IIiiIf): magic=0x4B4E4843 ('CHNK'), version=1, cx, cz, propCount, baseHeight
  Prop   (<ffffHH): x, y, z, yawDeg, modelType (WorldModelType enum), flags

Sector size = 1500.0 m => 24 x 24 = 576 chunks per region => 1,728 chunks total covering
[-18000, +18000] m on both X and Z with ZERO empty regions.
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


def dist_to_seg(px, pz, x1, z1, x2, z2):
    dx, dz = x2 - x1, z2 - z1
    l2 = dx * dx + dz * dz
    if l2 < 1e-3:
        return math.hypot(px - x1, pz - z1)
    t = max(0.0, min(1.0, ((px - x1) * dx + (pz - z1) * dz) / l2))
    return math.hypot(px - (x1 + t * dx), pz - (z1 + t * dz))


def terrain_height(map_id: str, x: float, z: float) -> float:
    if map_id == "berdyansk":
        if z > 4500.0:
            return -2.8 * min(1.0, (z - 4500.0) / 1800.0)
        return math.sin(x * 0.0007) * 4.5 + math.cos(z * 0.0007) * 3.8
    if map_id == "kharkiv":
        return math.sin(x * 0.0006) * 8.0 + math.cos(z * 0.0005) * 7.2
    return math.sin(x * 0.0008) * 10.5 + math.cos(z * 0.0007) * 8.4


def generate_chunk(map_id: str, cx: int, cz: int, settlements):
    x0 = cx * SECTOR_SIZE
    z0 = cz * SECTOR_SIZE
    mid_x = x0 + SECTOR_SIZE * 0.5
    mid_z = z0 + SECTOR_SIZE * 0.5
    rng = random.Random(hash((map_id, cx, cz)) & 0xFFFFFFFF)

    props = []
    # Check sea water in southern Berdyansk
    is_sea = (map_id == "berdyansk" and mid_z > 5800.0)
    base_h = terrain_height(map_id, mid_x, mid_z)

    if is_sea:
        # Coastal beacons / port cranes near the city harbor line
        if abs(mid_x) < 1800 and mid_z < 7500:
            props.append((mid_x, 0.0, z0 + 220.0, 180.0, M_CRANE, 1))
        return base_h, props

    # Distance to main city center & closest surrounding settlement
    d_city = math.hypot(mid_x, mid_z)
    near_settlement = None
    d_set = 1e9
    for name, sx, sz, is_city in settlements:
        d = math.hypot(mid_x - sx, mid_z - sz)
        if d < d_set:
            d_set = d
            near_settlement = (name, sx, sz, is_city)

    # Check if sector lies along any highway from center to a settlement
    on_highway = False
    for _, sx, sz, _ in settlements:
        if dist_to_seg(mid_x, mid_z, 0.0, 0.0, sx, sz) < 950.0:
            on_highway = True
            break

    # Populate dense urban core / city ring
    if d_city < 2600.0:
        for _ in range(10):
            px = x0 + rng.uniform(120, SECTOR_SIZE - 120)
            pz = z0 + rng.uniform(120, SECTOR_SIZE - 120)
            mt = rng.choice([M_PANEL, M_PANEL, M_SHOP, M_HOUSE, M_SCHOOL, M_HOSPITAL])
            props.append((px, terrain_height(map_id, px, pz), pz, rng.choice([0, 90, 180, 270]), mt, 1))
        for _ in range(8):
            px = x0 + rng.uniform(60, SECTOR_SIZE - 60)
            pz = z0 + rng.uniform(60, SECTOR_SIZE - 60)
            props.append((px, terrain_height(map_id, px, pz), pz, rng.uniform(0, 360), rng.choice([M_LAMP, M_OAK, M_BENCH]), 2))
        props.append((mid_x + 40, base_h, mid_z - 30, 90.0, M_BUS_STOP, 1))
        props.append((mid_x - 35, base_h, mid_z + 25, 0.0, M_SEDAN, 1))
    # Populate surrounding towns & villages (all 21 settlements)
    elif d_set < 1600.0 and near_settlement is not None:
        _, _, _, is_city = near_settlement
        n_bld = 9 if is_city else 5
        for _ in range(n_bld):
            px = x0 + rng.uniform(120, SECTOR_SIZE - 120)
            pz = z0 + rng.uniform(120, SECTOR_SIZE - 120)
            mt = rng.choice([M_PANEL, M_HOUSE, M_SHOP, M_SCHOOL, M_HOSPITAL] if is_city else [M_HOUSE, M_HOUSE, M_SHOP])
            props.append((px, terrain_height(map_id, px, pz), pz, rng.choice([0, 90, 180, 270]), mt, 1))
        for _ in range(6):
            px = x0 + rng.uniform(80, SECTOR_SIZE - 80)
            pz = z0 + rng.uniform(80, SECTOR_SIZE - 80)
            props.append((px, terrain_height(map_id, px, pz), pz, rng.uniform(0, 360), rng.choice([M_PINE, M_OAK, M_LAMP]), 2))
        if is_city:
            props.append((mid_x, base_h, mid_z, 0.0, M_BUS, 1))
        else:
            props.append((mid_x, base_h, mid_z, 90.0, M_TRUCK, 1))
    # Populate highways connecting settlements (lamps, bus stops, roadside trees, houses)
    elif on_highway:
        for _ in range(5):
            px = x0 + rng.uniform(120, SECTOR_SIZE - 120)
            pz = z0 + rng.uniform(120, SECTOR_SIZE - 120)
            props.append((px, terrain_height(map_id, px, pz), pz, rng.uniform(0, 360), rng.choice([M_PINE, M_OAK]), 2))
        props.append((mid_x, base_h, mid_z, rng.choice([0, 90]), M_LAMP, 2))
        if rng.random() < 0.45:
            props.append((mid_x + 120, base_h, mid_z - 80, 0.0, M_HOUSE, 1))
        if rng.random() < 0.25:
            props.append((mid_x - 60, base_h, mid_z + 40, 90.0, M_BUS_STOP, 1))
    # Countryside: forests, shelterbelts, isolated farmsteads
    else:
        n_trees = rng.randint(4, 8)
        for _ in range(n_trees):
            px = x0 + rng.uniform(90, SECTOR_SIZE - 90)
            pz = z0 + rng.uniform(90, SECTOR_SIZE - 90)
            props.append((px, terrain_height(map_id, px, pz), pz, rng.uniform(0, 360), rng.choice([M_PINE, M_OAK]), 2))
        if rng.random() < 0.22:
            px = x0 + rng.uniform(250, SECTOR_SIZE - 250)
            pz = z0 + rng.uniform(250, SECTOR_SIZE - 250)
            props.append((px, terrain_height(map_id, px, pz), pz, rng.choice([0, 90, 180, 270]), M_HOUSE, 1))

    return base_h, props


def main():
    summary = {"sectorSize": SECTOR_SIZE, "gridRange": [-GRID_HALF, GRID_HALF - 1], "regions": {}}
    total_files = 0
    total_props = 0

    for map_id, settlements in REGIONS.items():
        rdir = OUT_DIR / map_id
        rdir.mkdir(parents=True, exist_ok=True)
        r_files = 0
        r_props = 0
        for cz in range(-GRID_HALF, GRID_HALF):
            for cx in range(-GRID_HALF, GRID_HALF):
                base_h, props = generate_chunk(map_id, cx, cz, settlements)
                path = rdir / f"chunk_{cx}_{cz}.bin"
                with open(path, "wb") as f:
                    f.write(struct.pack("<IIiiIf", CHUNK_MAGIC, CHUNK_VERSION, cx, cz, len(props), float(base_h)))
                    for px, py, pz, yaw, mt, flags in props:
                        f.write(struct.pack("<ffffHH", float(px), float(py), float(pz), float(yaw), int(mt), int(flags)))
                r_files += 1
                r_props += len(props)
        summary["regions"][map_id] = {"chunks": r_files, "props": r_props}
        total_files += r_files
        total_props += r_props
        print(f"  {map_id}: {r_files} binary chunks, {r_props:,} world props")

    with open(OUT_DIR / "manifest.json", "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=2, ensure_ascii=False)
    print(f"Total generated: {total_files} chunks, {total_props:,} props covering 36x36 km per region.")


if __name__ == "__main__":
    main()
