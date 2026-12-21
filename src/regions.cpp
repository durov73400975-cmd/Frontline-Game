#include "regions.hpp"
#include "regions_detail.hpp"

#include <algorithm>
#include <cmath>

namespace lf::world::regions {

namespace {

float DistToSeg(float px, float pz, float x1, float z1, float x2, float z2) {
    float dx = x2 - x1;
    float dz = z2 - z1;
    float len2 = dx * dx + dz * dz;
    if (len2 < 1e-4f) return std::hypot(px - x1, pz - z1);
    float t = std::clamp(((px - x1) * dx + (pz - z1) * dz) / len2, 0.0f, 1.0f);
    return std::hypot(px - (x1 + t * dx), pz - (z1 + t * dz));
}

float Hash01(int a, int b, int seed) {
    int h = a * 374761393 + b * 668265263 + seed * 1442695041;
    h = (h ^ (h >> 13)) * 1274126177;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}

void PushBox(std::vector<WorldBox>& boxes, float cx, float baseY, float cz,
             float sx, float sy, float sz, Color col,
             unsigned char lodTier = 1, bool structural = true, bool destructible = false,
             bool isFoliage = false, unsigned char shape = 0, bool decor = false) {
    WorldBox b{};
    b.center = {cx, baseY + sy * 0.5f, cz};
    b.size = {sx, sy, sz};
    b.color = col;
    b.lodTier = lodTier;
    b.structural = structural;
    b.destructible = destructible;
    b.hp = destructible ? 90.0f : 220.0f;
    b.maxHp = b.hp;
    b.isFoliage = isFoliage;
    b.shape = shape;
    b.decor = decor;
    boxes.push_back(b);
}

// Detailed multi-part civilian vehicle (sedan=0, bus=1, truck=2)
void AddCivilianVehicle(std::vector<WorldBox>& boxes, const RegionCallbacks& cb,
                        float x, float z, int type, bool alongX, Color bodyCol) {
    float y = cb.getHeight(x, z);
    float len = (type == 1) ? 7.6f : (type == 2 ? 6.4f : 4.2f);
    float wid = (type == 1) ? 2.4f : (type == 2 ? 2.3f : 1.85f);
    float sx = alongX ? len : wid;
    float sz = alongX ? wid : len;
    Color dark{32, 34, 38, 255};
    Color glass{62, 92, 114, 255};

    if (type == 0) { // Sedan / hatchback
        PushBox(boxes, x, y + 0.25f, z, sx, 0.72f, sz, bodyCol, 2, false, true);
        PushBox(boxes, x, y + 0.96f, z, alongX ? len * 0.55f : wid * 0.88f, 0.55f, alongX ? wid * 0.88f : len * 0.55f, bodyCol, 2, false, true);
        PushBox(boxes, x, y + 1.00f, z, alongX ? len * 0.48f : wid * 0.92f, 0.36f, alongX ? wid * 0.92f : len * 0.48f, glass, 2, false, false, false, 0, true);
        PushBox(boxes, x, y, z, sx * 0.88f, 0.28f, sz * 0.96f, dark, 2, false, false, false, 0, true);
    } else if (type == 1) { // City bus / marshrutka
        PushBox(boxes, x, y + 0.30f, z, sx, 2.25f, sz, bodyCol, 1, false, true);
        PushBox(boxes, x, y + 1.45f, z, alongX ? len * 0.90f : wid * 1.02f, 0.68f, alongX ? wid * 1.02f : len * 0.90f, glass, 2, false, false, false, 0, true);
        PushBox(boxes, x, y, z, sx * 0.85f, 0.32f, sz * 0.95f, dark, 2, false, false, false, 0, true);
    } else { // Civilian cargo truck
        float cabOff = (alongX ? 1.8f : 0.0f);
        float cabOffZ = (alongX ? 0.0f : 1.8f);
        PushBox(boxes, x + cabOff, y + 0.32f, z + cabOffZ, alongX ? 2.1f : wid, 1.85f, alongX ? wid : 2.1f, bodyCol, 1, false, true);
        PushBox(boxes, x - cabOff * 0.55f, y + 0.72f, z - cabOffZ * 0.55f, alongX ? 4.0f : wid * 1.04f, 1.75f, alongX ? wid * 1.04f : 4.0f, Color{138, 134, 118, 255}, 1, false, true);
        PushBox(boxes, x, y, z, sx * 0.85f, 0.34f, sz * 0.92f, dark, 2, false, false, false, 0, true);
    }
}

void AddTree(std::vector<WorldBox>& boxes, const RegionCallbacks& cb, float x, float z, float scale = 1.0f, int variant = 0) {
    float y = cb.getHeight(x, z);
    Color bark{74, 56, 40, 255};
    Color leaf = (variant % 3 == 0) ? Color{62, 92, 46, 255} : (variant % 3 == 1 ? Color{78, 108, 52, 255} : Color{52, 82, 44, 255});
    PushBox(boxes, x, y, z, 0.45f * scale, 3.6f * scale, 0.45f * scale, bark, 2, false, false, true, 1, true);
    PushBox(boxes, x, y + 2.6f * scale, z, 3.2f * scale, 3.4f * scale, 3.2f * scale, leaf, 2, false, false, true, 1, true);
    PushBox(boxes, x, y + 4.8f * scale, z, 2.0f * scale, 2.1f * scale, 2.0f * scale, Color{static_cast<unsigned char>(leaf.r + 12), static_cast<unsigned char>(leaf.g + 12), leaf.b, 255}, 2, false, false, true, 1, true);
}

void AddStreetLamp(std::vector<WorldBox>& boxes, const RegionCallbacks& cb, float x, float z, float armDirX = 1.0f) {
    float y = cb.getHeight(x, z);
    PushBox(boxes, x, y, z, 0.42f, 0.45f, 0.42f, Color{128, 130, 126, 255}, 2, false, false, false, 0, true);
    PushBox(boxes, x, y + 0.45f, z, 0.18f, 5.0f, 0.18f, Color{58, 62, 66, 255}, 2, false, false, false, 1, true);
    PushBox(boxes, x + 0.58f * armDirX, y + 5.30f, z, 1.28f, 0.14f, 0.16f, Color{66, 70, 74, 255}, 2, false, false, false, 0, true);
    PushBox(boxes, x + 1.10f * armDirX, y + 5.14f, z, 0.42f, 0.12f, 0.26f, Color{245, 232, 185, 255}, 2, false, false, false, 0, true);
}

void AddBusStop(std::vector<WorldBox>& boxes, const RegionCallbacks& cb, float x, float z, bool alongX) {
    float y = cb.getHeight(x, z);
    float w = alongX ? 4.2f : 1.8f;
    float d = alongX ? 1.8f : 4.2f;
    PushBox(boxes, x, y + 2.3f, z, w, 0.16f, d, Color{54, 78, 96, 255}, 2, false, false, false, 0, true);
    PushBox(boxes, x, y, z + (alongX ? -d * 0.42f : 0.0f), alongX ? w : 0.12f, 2.3f, alongX ? 0.12f : d, Color{96, 118, 132, 255}, 2, false, false, false, 0, true);
    PushBox(boxes, x, y + 0.42f, z, alongX ? 2.8f : 0.45f, 0.12f, alongX ? 0.45f : 2.8f, Color{118, 86, 56, 255}, 2, false, false, false, 0, true);
}

void AddTrain(std::vector<WorldBox>& boxes, const RegionCallbacks& cb, float x, float z, bool alongX, int cars = 4) {
    float y = cb.getHeight(x, z);
    for (int i = 0; i < cars; ++i) {
        float off = (i - cars * 0.5f) * 12.2f;
        float cx = alongX ? (x + off) : x;
        float cz = alongX ? z : (z + off);
        bool isLoco = (i == 0);
        Color col = isLoco ? Color{48, 84, 138, 255} : Color{76, 108, 72, 255};
        float sx = alongX ? 11.4f : 2.9f;
        float sz = alongX ? 2.9f : 11.4f;
        PushBox(boxes, cx, y + 0.18f, cz, sx, 0.35f, sz, Color{42, 42, 44, 255}, 1, true, false);
        PushBox(boxes, cx, y + 0.52f, cz, sx, 3.1f, sz, col, 0, true, false);
        PushBox(boxes, cx, y + 3.62f, cz, sx * 0.96f, 0.28f, sz * 0.92f, Color{138, 142, 146, 255}, 1, false, false);
    }
}

void AddBridge(std::vector<WorldBox>& boxes, const RegionCallbacks& cb, float x, float z, float len, float wid, bool alongX) {
    float y = std::max(cb.getHeight(x, z), 0.6f);
    float sx = alongX ? len : wid;
    float sz = alongX ? wid : len;
    PushBox(boxes, x, y + 0.2f, z, sx, 0.75f, sz, Color{118, 118, 114, 255}, 0, true, false);
    // Side railings
    if (alongX) {
        PushBox(boxes, x, y + 0.95f, z - wid * 0.48f, len, 0.85f, 0.35f, Color{156, 158, 154, 255}, 1, true, false);
        PushBox(boxes, x, y + 0.95f, z + wid * 0.48f, len, 0.85f, 0.35f, Color{156, 158, 154, 255}, 1, true, false);
    } else {
        PushBox(boxes, x - wid * 0.48f, y + 0.95f, z, 0.35f, 0.85f, len, Color{156, 158, 154, 255}, 1, true, false);
        PushBox(boxes, x + wid * 0.48f, y + 0.95f, z, 0.35f, 0.85f, len, Color{156, 158, 154, 255}, 1, true, false);
    }
}

// Build a satellite settlement (houses, shops, small school/admin, trees, parked car, landmark)
void BuildSettlement(std::vector<WorldBox>& boxes,
                     std::vector<LandmarkMarker>& landmarks,
                     const RegionCallbacks& cb,
                     const SettlementInfo& info,
                     int& gid, int seed) {
    landmarks.push_back({info.name, {info.x, cb.getHeight(info.x, info.z) + 12.0f, info.z}, true});

    const Color wallPal[4] = {
        {194, 186, 168, 255},
        {178, 168, 152, 255},
        {162, 166, 158, 255},
        {186, 174, 156, 255}
    };
    const Color roofPal[3] = {
        {118, 62, 50, 255},
        {78, 86, 92, 255},
        {96, 84, 70, 255}
    };

    // Central small square / village shop + admin/school
    cb.addBuilding(info.x, info.z, info.isCity ? 18.0f : 12.0f, info.isCity ? 14.0f : 10.0f,
                   info.isCity ? 4 : 2, false, {188, 182, 168, 255}, {94, 88, 78, 255}, {76, 82, 88, 255}, gid, seed, true);

    for (int i = 0; i < info.density; ++i) {
        float ang = (static_cast<float>(i) / std::max(1, info.density)) * 6.283185f + Hash01(i, seed, 3) * 0.4f;
        float dist = 16.0f + Hash01(i, seed, 7) * static_cast<float>(info.radius - 16);
        float bx = info.x + std::cos(ang) * dist;
        float bz = info.z + std::sin(ang) * dist;
        int floors = info.isCity ? (3 + (i % 4)) : (1 + (i % 2));
        float w = info.isCity ? (11.0f + (i % 3) * 3.0f) : (7.5f + (i % 3) * 2.0f);
        float d = info.isCity ? (10.0f + (i % 2) * 3.0f) : (7.0f + (i % 2) * 1.8f);
        bool damaged = (Hash01(i, seed, 19) < 0.14f);
        cb.addBuilding(bx, bz, w, d, floors, damaged, wallPal[i % 4], {88, 86, 82, 255}, roofPal[i % 3], gid, seed + i * 7, false);
        AddTree(boxes, cb, bx + w * 0.72f, bz + 2.5f, 0.85f + Hash01(i, seed, 11) * 0.35f, i);
    }

    // Parked civilian vehicles & bus stop
    AddBusStop(boxes, cb, info.x + 12.0f, info.z + 9.0f, true);
    AddCivilianVehicle(boxes, cb, info.x - 10.0f, info.z + 11.0f, 0, true, {182, 186, 192, 255});
    if (info.isCity) {
        AddCivilianVehicle(boxes, cb, info.x + 16.0f, info.z - 12.0f, 1, false, {214, 178, 62, 255});
    }
}

// ---------------------------------------------------------------------------
// Real geographical settlement coordinates for the 3 Ukrainian regions
// (-Z = North, +Z = South, -X = West, +X = East)
// ---------------------------------------------------------------------------

// Real GPS-proportional coordinates at uniform 1:4 tactical regional scale
// (1 real km = 250 game meters; world halfSize = 18000 m => 36 x 36 km = 144 x 144 km theater).
// Axes: -Z = North, +Z = South, -X = West, +X = East.
const std::vector<SettlementInfo> kBerdyanskSettlements = {
    {"Приморськ",     -8350.0f,    725.0f, 64, 10, true},  // 46.730N 36.351E (~33.5 km WSW)
    {"Андріївка",     -3825.0f,  -9425.0f, 48,  7, false}, // 47.095N 36.588E (~40.7 km NNW)
    {"Осипенко",        675.0f,  -4425.0f, 48,  7, false}, // 46.915N 36.824E (~17.9 km NNE)
    {"Нововасилівка",  2375.0f,  -2475.0f, 44,  6, false}, // 46.845N 36.912E (~13.7 km NE)
    {"Чернігівка",   -11200.0f, -12125.0f, 52,  8, false}, // 47.192N 36.200E (~66.0 km NW)
    {"Берестове",      -275.0f, -10575.0f, 46,  6, false}, // 47.136N 36.774E (~42.3 km N)
    {"Мангуш",         9925.0f,  -8400.0f, 56,  8, true},  // 47.058N 37.310E (~52.0 km ENE)
};

const std::vector<SettlementInfo> kKharkivSettlements = {
    {"Дергачі",       -1975.0f,  -3275.0f, 58,  9, true},  // 50.111N 36.120E (~15.3 km NNW)
    {"Люботин",       -5350.0f,   1300.0f, 60,  9, true},  // 49.946N 35.932E (~22.0 km WSW)
    {"Мерефа",        -3050.0f,   4875.0f, 58,  9, true},  // 49.818N 36.060E (~23.0 km SSW)
    {"Чугуїв",         8175.0f,   4400.0f, 62, 10, true},  // 49.835N 36.686E (~37.1 km ESE)
    {"Печеніги",      12725.0f,   3325.0f, 50,  7, false}, // 49.873N 36.939E (~52.6 km ESE)
    {"Старий Салтів",  9650.0f,  -2150.0f, 50,  7, false}, // 50.070N 36.769E (~39.5 km ENE)
    {"Безлюдівка",      700.0f,   3475.0f, 48,  7, false}, // 49.868N 36.269E (~14.2 km S)
};

const std::vector<SettlementInfo> kDonetskSettlements = {
    {"Макіївка",       2300.0f,   -700.0f, 66, 11, true},  // 48.048N 37.926E (~9.6 km ENE)
    {"Горлівка",       4000.0f,  -7700.0f, 62, 10, true},  // 48.300N 38.017E (~34.7 km NNE)
    {"Єнакієве",       7475.0f,  -5800.0f, 58,  9, true},  // 48.232N 38.204E (~37.9 km NE)
    {"Харцизьк",       6350.0f,   -550.0f, 56,  9, true},  // 48.043N 38.144E (~25.5 km E)
    {"Ясинувата",      1100.0f,  -2925.0f, 54,  9, true},  // 48.128N 37.861E (~12.5 km NNE)
    {"Моспине",        4850.0f,   3925.0f, 50,  8, false}, // 47.882N 38.062E (~25.0 km SE)
    {"Амвросіївка",   12600.0f,   6350.0f, 56,  8, true},  // 47.795N 38.477E (~56.4 km ESE)
};

} // namespace

bool IsRegionalMap(const std::string& mapId) {
    return (mapId == "berdyansk" || mapId == "kharkiv" || mapId == "donetsk");
}

Color GetRegionSkyColor(const std::string& mapId) {
    if (mapId == "berdyansk") return Color{114, 152, 192, 255}; // bright Azov coastal sky
    if (mapId == "kharkiv")   return Color{128, 146, 168, 255}; // Slobozhanshchyna daylight
    if (mapId == "donetsk")   return Color{138, 134, 128, 255}; // industrial steppe haze
    return Color{128, 138, 146, 255};
}

Color GetRegionFogColor(const std::string& mapId) {
    if (mapId == "berdyansk") return Color{154, 178, 198, 255};
    if (mapId == "kharkiv")   return Color{148, 160, 172, 255};
    if (mapId == "donetsk")   return Color{152, 144, 136, 255};
    return Color{138, 142, 144, 255};
}

Color GetRegionSunColor(const std::string& mapId) {
    if (mapId == "berdyansk") return Color{255, 244, 212, 255};
    if (mapId == "kharkiv")   return Color{250, 238, 214, 255};
    if (mapId == "donetsk")   return Color{248, 228, 194, 255};
    return Color{245, 232, 202, 255};
}

Color GetRegionGroundColor(const std::string& mapId) {
    if (mapId == "berdyansk") return Color{118, 118, 86, 255}; // coastal golden steppe
    if (mapId == "kharkiv")   return Color{76, 98, 62, 255};   // lush Slobozhanshchyna green
    if (mapId == "donetsk")   return Color{86, 86, 68, 255};   // Donbas steppe
    return Color{82, 86, 68, 255};
}

const std::vector<SettlementInfo>& GetSettlements(const std::string& mapId) {
    static const std::vector<SettlementInfo> kEmpty{};
    if (mapId == "berdyansk") return kBerdyanskSettlements;
    if (mapId == "kharkiv")   return kKharkivSettlements;
    if (mapId == "donetsk")   return kDonetskSettlements;
    return kEmpty;
}

float GetRegionHeightOffset(const std::string& mapId, float x, float z) {
    if (mapId == "berdyansk") {
        // Gentle slope down toward the Sea of Azov in the South (+Z)
        if (z > 140.0f) return -2.8f * std::clamp((z - 140.0f) / 60.0f, 0.0f, 1.0f);
        if (z > 110.0f) return -0.35f * ((z - 110.0f) / 30.0f);
        return std::sin(x * 0.008f) * 0.8f + std::cos(z * 0.008f) * 0.6f;
    }
    if (mapId == "kharkiv") {
        // Gentle rolling hills around Lopan/Kharkiv rivers
        float hill = std::sin(x * 0.006f) * 1.6f + std::cos(z * 0.007f) * 1.4f;
        return hill;
    }
    if (mapId == "donetsk") {
        // Steppe hills & slag-heap contour east/north
        float h = std::sin(x * 0.007f + 0.4f) * 1.5f + std::cos(z * 0.006f) * 1.3f;
        return h;
    }
    return 0.0f;
}

bool IsWaterOnRegion(const std::string& mapId, float x, float z) {
    if (mapId == "berdyansk") {
        // Inner harbor seafront + full-scale Sea of Azov (south), excluding the Berdyansk Spit peninsula
        bool onSpitInner = (z >= 140.0f && z <= 340.0f && std::fabs(x + (z - 140.0f) * 0.14f) < 18.0f);
        if (z > 145.0f && z < 5600.0f && !onSpitInner) return true;
        if (z >= 5600.0f) {
            if (z <= 9400.0f) {
                float spitX = -450.0f - (z - 5600.0f) * 0.22f;
                if (std::fabs(x - spitX) < 260.0f) return false;
            }
            return z > 5800.0f;
        }
        return false;
    }
    if (mapId == "kharkiv") {
        // Lopan/Kharkiv rivers (aligned with BuildRegion rivers)
        if (DistToSeg(x, z, -85.0f, -580.0f, 0.0f, 15.0f) < 14.0f) return true;
        if (DistToSeg(x, z, 0.0f, 15.0f, 55.0f, 590.0f) < 15.0f) return true;
        if (DistToSeg(x, z, 20.0f, -220.0f, 0.0f, 15.0f) < 10.0f) return true;
        // Pechenihy Reservoir at real 1:4 scale (matches BuildRegion lake & LandmarkMarker)
        float rx = (x - 11400.0f) / 720.0f;
        float rz = (z - 600.0f) / 3650.0f;
        if (rx * rx + rz * rz < 1.0f) return true;
        return false;
    }
    if (mapId == "donetsk") {
        // Kalmius River running N-S (inner corridor + outer theater alignment)
        if (DistToSeg(x, z, 22.0f, -240.0f, 28.0f, 240.0f) < 10.5f) return true;
        if (std::fabs(z) > 240.0f && DistToSeg(x, z, 120.0f, -8200.0f, 420.0f, 6800.0f) < 58.0f) return true;
        // Inner & outer Kalmius Reservoir widenings
        float rx = (x - 30.0f) / 22.0f;
        float rz = (z - 45.0f) / 72.0f;
        if (rx * rx + rz * rz < 1.0f) return true;
        float rx2 = (x - 240.0f) / 170.0f;
        float rz2 = (z - 1100.0f) / 720.0f;
        if (rx2 * rx2 + rz2 * rz2 < 1.0f) return true;
        return false;
    }
    return false;
}

bool IsRoadOnRegion(const std::string& mapId, float x, float z) {
    // Radial highways connecting city center (0, 0) to all 7 real satellite settlements (36x36 km)
    if (IsRegionalMap(mapId)) {
        for (const auto& s : GetSettlements(mapId)) {
            if (DistToSeg(x, z, 0.0f, 0.0f, s.x, s.z) < (s.isCity ? 8.5f : 7.0f)) return true;
        }
    }
    if (mapId == "berdyansk") {
        // Inner city avenues + seaside promenade
        if (std::fabs(z - 118.0f) < 6.5f && std::fabs(x) < 260.0f) return true;
        if (std::fabs(z) < 7.5f && std::fabs(x) < 320.0f) return true;
        if (std::fabs(x) < 7.5f && z > -320.0f && z < 130.0f) return true;
        // Ring road connecting northern quarters
        if (std::fabs(z + 78.0f) < 5.5f && std::fabs(x) < 220.0f) return true;
        return false;
    }
    if (mapId == "kharkiv") {
        // Freedom Square boulevards + ring avenue
        if (std::fabs(z) < 8.5f && std::fabs(x) < 340.0f) return true;
        if (std::fabs(x) < 8.5f && std::fabs(z) < 340.0f) return true;
        if (std::fabs(z + 92.0f) < 6.0f && std::fabs(x) < 260.0f) return true;
        if (std::fabs(z - 92.0f) < 6.0f && std::fabs(x) < 260.0f) return true;
        // Chuhuiv <-> Pechenihy <-> Staryi Saltiv eastern connector
        if (DistToSeg(x, z, 8175.0f, 4400.0f, 12725.0f, 3325.0f) < 7.5f) return true;
        if (DistToSeg(x, z, 9650.0f, -2150.0f, 12725.0f, 3325.0f) < 6.5f) return true;
        return false;
    }
    if (mapId == "donetsk") {
        // Wide boulevards + east-west/north-south grid
        if (std::fabs(x) < 8.5f && std::fabs(z) < 340.0f) return true;
        if (std::fabs(z) < 8.5f && std::fabs(x) < 340.0f) return true;
        if (std::fabs(z + 52.0f) < 6.0f && std::fabs(x) < 240.0f) return true;
        if (std::fabs(z - 52.0f) < 6.0f && std::fabs(x) < 240.0f) return true;
        // Makiivka <-> Khartsyzk <-> Horlivka <-> Yenakiieve industrial connectors
        if (DistToSeg(x, z, 2300.0f, -700.0f, 6350.0f, -550.0f) < 8.0f) return true;
        if (DistToSeg(x, z, 2300.0f, -700.0f, 4000.0f, -7700.0f) < 7.5f) return true;
        if (DistToSeg(x, z, 4000.0f, -7700.0f, 7475.0f, -5800.0f) < 7.0f) return true;
        return false;
    }
    return false;
}

void BuildRegion(const std::string& mapId,
                 std::vector<WorldBox>& boxes,
                 std::vector<Lake>& lakes,
                 std::vector<RiverSegment>& rivers,
                 std::vector<LandmarkMarker>& landmarks,
                 const RegionCallbacks& cb) {
    int gid = 1000;

    if (mapId == "berdyansk") {
        landmarks.push_back({"Бердянськ — Центр", {0, 14, 0}, true});
        landmarks.push_back({"Морський порт", {-65, 16, 132}, true});
        landmarks.push_back({"Набережна Азовського моря", {10, 10, 122}, true});
        landmarks.push_back({"Бердянська коса", {-16, 10, 230}, true});

        // Seafront promenade & port quay wall
        PushBox(boxes, 0.0f, cb.getHeight(0, 138), 138.0f, 340.0f, 1.2f, 6.0f, Color{168, 164, 152, 255}, 0, true, false);
        // Port gantry cranes & warehouses
        for (int c = 0; c < 3; ++c) {
            float cx = -90.0f + c * 28.0f;
            float cy = cb.getHeight(cx, 135.0f);
            PushBox(boxes, cx, cy, 135.0f, 2.2f, 18.0f, 2.2f, Color{54, 112, 168, 255}, 0, true, false);
            PushBox(boxes, cx, cy + 16.0f, 142.0f, 1.8f, 1.8f, 18.0f, Color{214, 178, 56, 255}, 0, true, false);
            cb.addBuilding(cx, 110.0f, 20.0f, 12.0f, 2, false, {146, 148, 142, 255}, {72, 74, 78, 255}, {68, 74, 80, 255}, gid, 20 + c, true);
        }

        // High-rise central avenues, waterfront quarter, courtyards, shops
        for (int i = -4; i <= 4; ++i) {
            float ax = i * 28.0f;
            cb.addBuilding(ax, -24.0f, 18.0f, 12.0f, 5 + (std::abs(i) % 4) * 2, false, {196, 190, 174, 255}, {92, 90, 86, 255}, {84, 88, 92, 255}, gid, 100 + i, true);
            cb.addBuilding(ax,  42.0f, 16.0f, 11.0f, 4 + (std::abs(i) % 3), false, {188, 176, 158, 255}, {86, 82, 78, 255}, {122, 68, 56, 255}, gid, 120 + i, false);
            if (std::abs(i) >= 1) {
                cb.addBuilding(ax, -58.0f, 17.0f, 11.5f, 5 + (std::abs(i) % 2) * 2, false, {182, 180, 168, 255}, {86, 88, 84, 255}, {76, 82, 86, 255}, gid, 140 + i, false);
                cb.addBuilding(ax,  78.0f, 15.0f, 10.5f, 3 + (std::abs(i) % 2), false, {198, 186, 166, 255}, {92, 86, 80, 255}, {116, 64, 54, 255}, gid, 160 + i, false);
            }
            AddStreetLamp(boxes, cb, i * 24.0f, 114.0f, (i % 2 == 0) ? 1.0f : -1.0f);
            AddTree(boxes, cb, i * 22.0f + 8.0f, 112.0f, 1.0f, i + 4);
        }
        // Coastal parked civilian cars & bus
        AddCivilianVehicle(boxes, cb, -28.0f, 118.0f, 0, true, {212, 64, 56, 255});
        AddCivilianVehicle(boxes, cb,  14.0f, 118.0f, 0, true, {222, 224, 228, 255});
        AddCivilianVehicle(boxes, cb,  48.0f, 118.0f, 1, true, {218, 182, 58, 255});
        AddBusStop(boxes, cb, 0.0f, 110.0f, true);

        // Build all 7 surrounding settlements
        int seed = 300;
        for (const auto& s : kBerdyanskSettlements) {
            BuildSettlement(boxes, landmarks, cb, s, gid, seed);
            seed += 41;
        }
    }
    else if (mapId == "kharkiv") {
        rivers.push_back({-85.0f, -580.0f, 0.0f, 15.0f, 22.0f});
        rivers.push_back({0.0f, 15.0f, 55.0f, 590.0f, 24.0f});
        rivers.push_back({20.0f, -220.0f, 0.0f, 15.0f, 18.0f});
        lakes.push_back({11400.0f, 600.0f, 680.0f, 3600.0f, 4.8f}); // Pechenihy Reservoir

        landmarks.push_back({"Харків — Майдан Свободи", {0, 18, 0}, true});
        landmarks.push_back({"Держпром", {-28, 26, -32}, true});
        landmarks.push_back({"Південний вокзал", {-68, 16, 18}, true});
        landmarks.push_back({"Метро", {22, 12, -16}, true});
        landmarks.push_back({"Печенізьке водосховище", {11400, 18, 600}, true});

        // Derzhprom monumental constructivist complex
        cb.addBuilding(-28.0f, -32.0f, 36.0f, 18.0f, 9, false, {178, 180, 174, 255}, {92, 96, 94, 255}, {76, 80, 84, 255}, gid, 501, true);
        // Freedom Square paved plaza + Metro entrance pavilion
        PushBox(boxes, 0.0f, cb.getHeight(0, 0), -4.0f, 44.0f, 0.16f, 28.0f, Color{138, 138, 134, 255}, 1, false, false);
        // Metro "M" pavilion with glazed entry, canopy & roof trim
        {
            float my = cb.getHeight(22.0f, -16.0f);
            PushBox(boxes, 22.0f, my, -16.0f, 8.2f, 3.2f, 5.8f, Color{46, 114, 82, 255}, 1, true, false);
            PushBox(boxes, 22.0f, my + 3.2f, -16.0f, 9.0f, 0.48f, 6.6f, Color{216, 220, 218, 255}, 1, true, false);
            PushBox(boxes, 22.0f, my + 0.1f, -13.0f, 4.4f, 2.5f, 0.18f, Color{84, 134, 158, 255}, 2, false, false, false, 0, true);
        }
        // Central Railway Station + train
        cb.addBuilding(-68.0f, 18.0f, 34.0f, 14.0f, 3, false, {192, 186, 170, 255}, {96, 90, 82, 255}, {78, 88, 92, 255}, gid, 508, true);
        AddTrain(boxes, cb, -72.0f, 34.0f, true, 5);
        // River bridges
        AddBridge(boxes, cb, 0.0f, -2.0f, 36.0f, 12.0f, true);
        AddBridge(boxes, cb, 14.0f, 88.0f, 34.0f, 10.0f, true);

        // Saltivka / Oleksiivka high-rise blocks & industrial zone (SE)
        for (int i = 0; i < 6; ++i) {
            cb.addBuilding(52.0f + (i % 3) * 26.0f, -72.0f - (i / 3) * 24.0f, 18.0f, 12.0f, 8 + (i % 2) * 2, false, {184, 182, 172, 255}, {84, 86, 88, 255}, {72, 74, 78, 255}, gid, 540 + i, false);
            cb.addBuilding(-56.0f - (i % 2) * 24.0f, -64.0f - (i / 2) * 22.0f, 16.0f, 11.0f, 6 + (i % 3), false, {178, 172, 160, 255}, {80, 80, 78, 255}, {74, 78, 82, 255}, gid, 560 + i, false);
            AddTree(boxes, cb, -12.0f + i * 7.0f, 28.0f, 1.15f, i);
        }
        // KhTZ-style factory hall + smokestack (SE)
        cb.addBuilding(92.0f, 76.0f, 38.0f, 22.0f, 2, false, {132, 134, 130, 255}, {68, 70, 72, 255}, {58, 60, 62, 255}, gid, 580, false);
        PushBox(boxes, 114.0f, cb.getHeight(114, 76), 76.0f, 4.2f, 38.0f, 4.2f, Color{156, 82, 68, 255}, 0, true, false, false, 1);

        // Civilian transport & bus stop
        AddBusStop(boxes, cb, 16.0f, 10.0f, true);
        AddCivilianVehicle(boxes, cb, 8.0f, 12.0f, 1, true, {54, 118, 186, 255});
        AddCivilianVehicle(boxes, cb, -16.0f, 10.0f, 0, true, {206, 208, 212, 255});
        AddCivilianVehicle(boxes, cb, 42.0f, 68.0f, 2, false, {186, 152, 72, 255});

        int seed = 600;
        for (const auto& s : kKharkivSettlements) {
            BuildSettlement(boxes, landmarks, cb, s, gid, seed);
            seed += 47;
        }
    }
    else if (mapId == "donetsk") {
        rivers.push_back({120.0f, -8200.0f, 420.0f, 6800.0f, 32.0f});
        lakes.push_back({30.0f, 45.0f, 22.0f, 72.0f, 3.8f}); // Kalmius Reservoir

        landmarks.push_back({"Донецьк — Центр", {0, 16, 0}, true});
        landmarks.push_back({"Стадіон", {-42, 22, -46}, true});
        landmarks.push_back({"Річка Кальміус", {28, 10, 45}, true});
        landmarks.push_back({"Промзона / Завод", {-82, 24, 72}, true});

        // Donbas Arena style multi-tier bowl stadium with green pitch & illuminated glass ring
        {
            const float sx = -42.0f, sz = -46.0f;
            float stY = cb.getHeight(sx, sz);
            // Paved oval plaza apron
            PushBox(boxes, sx, stY - 0.05f, sz, 66.0f, 0.25f, 66.0f, Color{144, 146, 148, 255}, 1, false, false, false, 1);
            // Outer glazed facade & steel rib ring
            PushBox(boxes, sx, stY + 0.2f, sz, 54.0f, 4.5f, 54.0f, Color{154, 166, 178, 255}, 0, true, false, false, 1);
            PushBox(boxes, sx, stY + 4.7f, sz, 56.0f, 5.2f, 56.0f, Color{72, 118, 164, 255}, 0, true, false, false, 1);
            PushBox(boxes, sx, stY + 9.9f, sz, 58.0f, 3.0f, 58.0f, Color{198, 208, 218, 255}, 0, true, false, false, 1);
            // Cantilevered metallic roof rim (8 outer ring segments forming open skylight)
            for (int k = 0; k < 8; ++k) {
                float a = k * 0.785398f;
                float rx = sx + std::cos(a) * 23.0f;
                float rz = sz + std::sin(a) * 23.0f;
                PushBox(boxes, rx, stY + 12.9f, rz, 14.5f, 1.4f, 14.5f, Color{208, 216, 224, 255}, 0, true, false);
            }
            // Inner green football pitch visible from aerial view
            PushBox(boxes, sx, stY + 12.95f, sz, 28.0f, 0.3f, 20.0f, Color{54, 126, 58, 255}, 1, false, false);
        }
        // Kalmius river bridges
        AddBridge(boxes, cb, 24.0f, 0.0f, 36.0f, 14.0f, true);
        AddBridge(boxes, cb, 26.0f, -72.0f, 32.0f, 10.0f, true);

        // Wide boulevard residential quarters
        for (int i = -3; i <= 3; ++i) {
            if (i == 0) continue;
            cb.addBuilding(i * 26.0f, -18.0f, 18.0f, 12.0f, 7 + (std::abs(i) % 3) * 2, false, {192, 186, 172, 255}, {88, 86, 82, 255}, {76, 80, 84, 255}, gid, 720 + i, true);
            cb.addBuilding(i * 26.0f,  26.0f, 17.0f, 11.0f, 5 + (std::abs(i) % 2) * 2, false, {182, 174, 158, 255}, {84, 82, 78, 255}, {92, 82, 72, 255}, gid, 740 + i, false);
            AddStreetLamp(boxes, cb, -10.0f, i * 24.0f, 1.0f);
            AddTree(boxes, cb, 11.0f, i * 22.0f, 1.05f, i + 3);
        }
        // Metallurgical plant & railway junction with train
        cb.addBuilding(-82.0f, 72.0f, 40.0f, 24.0f, 3, false, {126, 122, 118, 255}, {62, 62, 64, 255}, {54, 56, 58, 255}, gid, 760, true);
        PushBox(boxes, -104.0f, cb.getHeight(-104, 72), 72.0f, 4.6f, 42.0f, 4.6f, Color{148, 76, 62, 255}, 0, true, false, false, 1);
        AddTrain(boxes, cb, -45.0f, 96.0f, true, 5);

        // Civilian transport along main avenue
        AddBusStop(boxes, cb, -12.0f, 14.0f, false);
        AddCivilianVehicle(boxes, cb, -4.0f, 18.0f, 1, false, {218, 138, 42, 255});
        AddCivilianVehicle(boxes, cb,  4.0f, -14.0f, 0, false, {62, 78, 108, 255});
        AddCivilianVehicle(boxes, cb, -64.0f, 48.0f, 2, true, {138, 142, 136, 255});

        int seed = 800;
        for (const auto& s : kDonetskSettlements) {
            BuildSettlement(boxes, landmarks, cb, s, gid, seed);
            seed += 53;
        }
    }
    // Add enterable civilian interiors (shops, schools, hospitals, private houses) & sidewalks
    BuildRegionInteriors(mapId, boxes, landmarks, cb);
}

} // namespace lf::world::regions
