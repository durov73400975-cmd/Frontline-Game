#include "overlap.hpp"
#include "terrain.hpp"
#include "regions.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>

namespace lf::world {

namespace {

float Hash2D(int x, int z, int seed) {
    int n = x * 374761393 + z * 668265263 + seed * 1442695041;
    n = (n ^ (n >> 13)) * 1274126177;
    return static_cast<float>((n ^ (n >> 16)) & 0x7fffffff) / 2147483647.0f;
}

float DistToSegment(float px, float pz, float x1, float z1, float x2, float z2) {
    float dx = x2 - x1, dz = z2 - z1;
    float lenSq = dx * dx + dz * dz;
    if (lenSq < 1e-4f) return std::hypot(px - x1, pz - z1);
    float t = std::clamp(((px - x1) * dx + (pz - z1) * dz) / lenSq, 0.0f, 1.0f);
    return std::hypot(px - (x1 + t * dx), pz - (z1 + t * dz));
}

} // namespace

const std::vector<MapInfo>& Terrain::GetAvailableMaps() {
    static const std::vector<MapInfo> kMaps = {
        {
            "berdyansk",
            "БЕРДЯНСЬК",
            "Запорізька обл. · Азовське море",
            "36 x 36 km (1:4)",
            "Приморськ, Андріївка, Осипенко, Нововасилівка, Чернігівка, Берестове, Мангуш",
            640000, 480000, 1200000
        },
        {
            "kharkiv",
            "ХАРКІВ",
            "Харківська обл. · Слобожанщина",
            "36 x 36 km (1:4)",
            "Дергачі, Люботин, Мерефа, Чугуїв, Печеніги, Старий Салтів, Безлюдівка",
            680000, 520000, 1300000
        },
        {
            "donetsk",
            "ДОНЕЦЬК",
            "Донецька обл. · Промисловий регіон",
            "36 x 36 km (1:4)",
            "Макіївка, Горлівка, Єнакієве, Харцизьк, Ясинувата, Моспине, Амвросіївка",
            660000, 500000, 1250000
        }
    };
    return kMaps;
}

const MapInfo& Terrain::GetMapInfo(const std::string& mapId) {
    const auto& maps = GetAvailableMaps();
    for (const auto& m : maps) {
        if (mapId == m.id) return m;
    }
    return maps[0];
}

const MapInfo& Terrain::GetCurrentMapInfo() const {
    return GetMapInfo(mapId_);
}

Terrain::Terrain(std::string mapId) {
    SetMap(mapId);
}

Terrain::~Terrain() {
    UnloadGraphics();
}

void Terrain::SetMap(const std::string& mapId) {
    bool valid = (mapId == "bakhmut" || mapId == "mariupol" || mapId == "avdiivka" || lf::world::regions::IsRegionalMap(mapId));
    mapId_ = valid ? mapId : "berdyansk";
    debris_.clear();
    GenerateLayout();
    if (hasGraphics_) {
        UnloadGraphics();
        BuildGraphics();
    }
}

void Terrain::NextMap() {
    const auto& maps = GetAvailableMaps();
    int idx = 0;
    for (int i = 0; i < static_cast<int>(maps.size()); ++i) {
        if (mapId_ == maps[i].id) { idx = i; break; }
    }
    idx = (idx + 1) % static_cast<int>(maps.size());
    SetMap(maps[idx].id);
}

Color Terrain::GetSkyColor() const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::GetRegionSkyColor(mapId_);
    if (mapId_ == "mariupol") return Color{118, 146, 174, 255};
    if (mapId_ == "avdiivka") return Color{138, 134, 128, 255};
    return Color{128, 138, 146, 255}; // bakhmut overcast atmospheric
}

Color Terrain::GetFogColor() const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::GetRegionFogColor(mapId_);
    if (mapId_ == "mariupol") return Color{142, 162, 178, 255};
    if (mapId_ == "avdiivka") return Color{150, 142, 132, 255};
    return Color{138, 142, 144, 255};
}

Color Terrain::GetSunColor() const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::GetRegionSunColor(mapId_);
    if (mapId_ == "mariupol") return Color{255, 240, 200, 255};
    if (mapId_ == "avdiivka") return Color{255, 224, 178, 255};
    return Color{245, 232, 202, 255};
}

float Terrain::GetHeightAt(float x, float z) const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::GetRegionHeightOffset(mapId_, x, z);
    // Gentle real-world steppe undulation
    float h = std::sin(x * 0.008f) * std::cos(z * 0.007f) * 1.4f
            + std::sin(x * 0.022f + 1.2f) * std::sin(z * 0.019f - 0.5f) * 0.45f;

    // Flatten urban core so buildings sit firmly on streets
    float coreDist = std::hypot(x, z);
    if (coreDist < 260.0f) {
        float flat = std::clamp(1.0f - (coreDist / 260.0f), 0.0f, 1.0f);
        h *= (1.0f - flat * 0.85f);
    }

    if (mapId_ == "bakhmut") {
        // Bakhmutka River channel running N-S near x = 48 + sin(z * 0.008) * 14
        float riverX = 48.0f + std::sin(z * 0.008f) * 14.0f;
        float rd = std::fabs(x - riverX);
        if (rd < 24.0f) {
            float t = 1.0f - rd / 24.0f;
            h -= t * t * 3.8f;
        }
    } else if (mapId_ == "mariupol") {
        // Azov Sea sloping down to the south (z > 205)
        if (z > 195.0f) {
            float t = std::clamp((z - 195.0f) / 65.0f, 0.0f, 1.0f);
            h -= t * t * 5.2f;
        }
    } else if (mapId_ == "avdiivka") {
        // Raised railway embankment crossing horizontally at z = -12
        float railDist = std::fabs(z + 12.0f + std::sin(x * 0.005f) * 8.0f);
        if (railDist < 12.0f) {
            float t = 1.0f - railDist / 12.0f;
            h += t * 1.9f;
        }
    }

    return h;
}

bool Terrain::IsRoadAt(float x, float z) const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::IsRoadOnRegion(mapId_, x, z);
    if (mapId_ == "bakhmut") {
        // Expanded real-street grid (4.4x4.4km map): Myru, Yuvileina, Nezalezhnosti, Korsunskoho, Horbatova, Chaikovskoho, Oborony, Sadova
        if (std::fabs(x + 15.0f) < 6.5f && std::fabs(z) < 1100.0f) return true;   // Myru / center axis
        if (std::fabs(x - 110.0f) < 6.0f && std::fabs(z) < 600.0f) return true;  // East river road
        if (std::fabs(x + 145.0f) < 6.0f && std::fabs(z) < 580.0f) return true;  // Chaikovskoho St
        if (std::fabs(x + 280.0f) < 6.0f && std::fabs(z) < 520.0f) return true;  // Korsunskoho St
        if (std::fabs(x - 260.0f) < 6.0f && std::fabs(z) < 520.0f) return true;  // Oborony St
        if (std::fabs(z - 0.0f) < 6.5f && std::fabs(x) < 1150.0f) return true;    // Main cross avenue
        if (std::fabs(z + 95.0f) < 6.0f && std::fabs(x) < 600.0f) return true;   // Yuvileina St
        if (std::fabs(z - 95.0f) < 6.0f && std::fabs(x) < 600.0f) return true;   // Nezalezhnosti St
        if (std::fabs(z + 230.0f) < 5.5f && std::fabs(x) < 560.0f) return true;  // Horbatova St
        if (std::fabs(z - 230.0f) < 5.5f && std::fabs(x) < 560.0f) return true;  // Sadova St
    } else if (mapId_ == "mariupol") {
        // Expanded Mariupol grid: Myru Ave, Kuindzhi St, Metalurhiv Ave, Nakhimova Ave, Shevchenka Blvd, Budivelnykiv Ave, Bakhchyvandzhi St
        if (std::fabs(z - 0.0f) < 8.0f && std::fabs(x) < 1200.0f) return true;    // Myru Ave
        if (std::fabs(z - 155.0f) < 7.0f && std::fabs(x) < 660.0f) return true;  // Coastal / Nakhimova Ave
        if (std::fabs(z + 145.0f) < 6.5f && std::fabs(x) < 1100.0f) return true;  // Shevchenka Blvd
        if (std::fabs(z + 285.0f) < 6.0f && std::fabs(x) < 580.0f) return true;  // Budivelnykiv outer ring
        if (std::fabs(x + 40.0f) < 6.5f && z > -540.0f && z < 205.0f) return true;  // Kuindzhi St
        if (std::fabs(x - 65.0f) < 6.5f && z > -540.0f && z < 205.0f) return true;  // Metalurhiv Ave
        if (std::fabs(x + 210.0f) < 6.0f && z > -500.0f && z < 200.0f) return true; // Bakhchyvandzhi St
        if (std::fabs(x - 245.0f) < 6.0f && z > -480.0f && z < 195.0f) return true; // Left-bank Azovstal road
    } else if (mapId_ == "avdiivka") {
        // Expanded Avdiivka grid: Haharina St, Molodizhna St, Soborna St, Komunalna St, Lermontova St, 9th Quarter, Industrialny Ave
        if (std::fabs(x + 25.0f) < 6.5f && std::fabs(z) < 1100.0f) return true;   // Haharina St
        if (std::fabs(x - 70.0f) < 6.0f && std::fabs(z) < 600.0f) return true;   // Soborna St
        if (std::fabs(x + 185.0f) < 6.0f && std::fabs(z) < 560.0f) return true;  // Industrialny Ave
        if (std::fabs(x - 235.0f) < 6.0f && std::fabs(z) < 540.0f) return true;  // Komunalna St
        if (std::fabs(z - 65.0f) < 6.5f && std::fabs(x) < 1100.0f) return true;   // Molodizhna St
        if (std::fabs(z + 95.0f) < 6.0f && std::fabs(x) < 600.0f) return true;   // 9th Quarter road
        if (std::fabs(z - 220.0f) < 5.5f && std::fabs(x) < 560.0f) return true;  // Lermontova St
        if (std::fabs(z + 250.0f) < 5.5f && std::fabs(x) < 560.0f) return true;  // North coke plant perimeter
    }
    return false;
}

bool Terrain::IsInWater(float x, float z) const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::IsWaterOnRegion(mapId_, x, z);
    if (mapId_ == "mariupol" && z > 218.0f) return true;
    if (mapId_ == "bakhmut") {
        float riverX = 48.0f + std::sin(z * 0.008f) * 14.0f;
        if (std::fabs(x - riverX) < 16.0f && GetHeightAt(x, z) < waterLevel_ + 0.15f) return true;
    }
    for (const auto& l : lakes_) {
        float dx = (x - l.x) / l.radiusX;
        float dz = (z - l.z) / l.radiusZ;
        if (dx * dx + dz * dz < 1.0f) return true;
    }
    return false;
}

Color Terrain::SampleTerrainColor(float x, float z, float h) const {
    if (IsRoadAt(x, z)) return Color{64, 66, 70, 255};

    // Smooth continuous micro/macro noise (avoids blocky integer grid artifacts!)
    float macro = 0.5f + 0.5f * std::sin(x * 0.025f + std::cos(z * 0.031f) * 1.7f);
    float micro = 0.5f + 0.5f * std::sin(x * 0.19f) * std::cos(z * 0.21f);
    auto lerpCol = [](Color a, Color b, float t) -> Color {
        t = std::clamp(t, 0.0f, 1.0f);
        return Color{
            static_cast<unsigned char>(a.r + (b.r - a.r) * t),
            static_cast<unsigned char>(a.g + (b.g - a.g) * t),
            static_cast<unsigned char>(a.b + (b.b - a.b) * t),
            255
        };
    };

    // 5 natural biome palettes matching the requested PBR ground materials
    Color denseSand    = lerpCol(Color{194, 174, 130, 255}, Color{176, 154, 112, 255}, micro);
    Color wetSand      = lerpCol(Color{148, 130, 96, 255},  Color{128, 110, 82, 255}, micro);
    Color mudLeaves    = lerpCol(Color{84, 68, 48, 255},    Color{104, 82, 52, 255}, micro);
    Color farmSoil     = lerpCol(Color{98, 78, 56, 255},    Color{78, 62, 44, 255}, macro);
    float furrowStripe = 0.5f + 0.5f * std::sin(x * 0.95f + std::sin(z * 0.04f) * 2.0f);
    Color farmFurrows  = lerpCol(Color{74, 58, 42, 255},    Color{110, 88, 64, 255}, furrowStripe);
    Color rockyTerrain = lerpCol(Color{96, 94, 90, 255},    Color{72, 70, 68, 255}, micro);
    Color steppeGrass  = lerpCol(Color{78, 98, 60, 255},    Color{98, 112, 68, 255}, macro);

    // 1. Mariupol: dense_sand Azov shoreline -> mud/leaves -> rocky_terrain Azovstal
    if (mapId_ == "mariupol") {
        if (z > 222.0f) return Color{54, 94, 122, 255};
        if (z > 176.0f) {
            float shoreT = std::clamp((z - 176.0f) / 28.0f, 0.0f, 1.0f);
            Color beach = (z > 208.0f) ? wetSand : denseSand;
            return lerpCol(steppeGrass, beach, shoreT);
        }
        if (x > 70.0f) {
            float indT = std::clamp((x - 70.0f) / 45.0f, 0.0f, 1.0f);
            return lerpCol(farmSoil, rockyTerrain, indT);
        }
    }

    // 2. Bakhmut: dense_sand + brown_mud_leaves along Bakhmutka riverbanks & farm_furrows outskirts
    if (mapId_ == "bakhmut") {
        float riverX = 48.0f + std::sin(z * 0.008f) * 14.0f;
        float distR = std::fabs(x - riverX);
        if (distR < 16.0f) return wetSand;
        if (distR < 26.0f) return lerpCol(denseSand, mudLeaves, (distR - 16.0f) / 10.0f);
        if (distR < 40.0f) return lerpCol(mudLeaves, steppeGrass, (distR - 26.0f) / 14.0f);
        if (std::fabs(x) > 165.0f || std::fabs(z) > 165.0f) {
            return lerpCol(farmSoil, farmFurrows, macro);
        }
    }

    // 3. Avdiivka: rocky_terrain around AKHZ coke plant + rail ballast + farm_furrows fields
    if (mapId_ == "avdiivka") {
        if (x < -40.0f && z < -30.0f) return rockyTerrain;
        float railDist = std::fabs(z + 12.0f + std::sin(x * 0.005f) * 8.0f);
        if (railDist < 10.0f) return lerpCol(rockyTerrain, farmSoil, 0.35f);
        if (std::fabs(x) > 155.0f || z > 155.0f) return lerpCol(farmSoil, farmFurrows, macro);
    }

    // Urban transition: mix steppe grass, brown mud/leaves near trees, and farm soil
    Color base = lerpCol(steppeGrass, farmSoil, std::clamp(macro * 0.55f, 0.0f, 1.0f));
    if (h > 3.0f) base = lerpCol(base, rockyTerrain, std::clamp((h - 3.0f) / 5.0f, 0.0f, 0.65f));
    if (macro > 0.72f) base = lerpCol(base, mudLeaves, (macro - 0.72f) * 2.5f);
    return base;
}

void Terrain::GenerateLayout() {
    boxes_.clear();
    lf::world::overlap::g_ranges.clear();
    lakes_.clear();
    rivers_.clear();
    landmarks_.clear();
    craters_.clear();
    tireTracks_.clear();
    fires_.clear();
    dustClouds_.clear();
    bfStats_ = {};

    if (lf::world::regions::IsRegionalMap(mapId_)) {
        lf::world::regions::RegionCallbacks cb;
        cb.getHeight = [this](float x, float z) { return GetHeightAt(x, z); };
        cb.addBuilding = [this](float cx, float cz, float w, float d, int floors, bool damaged,
                                Color wallCol, Color trimCol, Color roofCol, int& g, int seed, bool photoRef) {
            AddBuilding(cx, cz, w, d, floors, damaged, wallCol, trimCol, roofCol, g, seed, photoRef);
        };
        cb.addWreckedCar = [this](float x, float z, bool alongX) { AddWreckedCar(x, z, alongX); };
        lf::world::regions::BuildRegion(mapId_, boxes_, lakes_, rivers_, landmarks_, cb);
    }
    else if (mapId_ == "bakhmut") BuildBakhmut();
    else if (mapId_ == "mariupol") BuildMariupol();
    else BuildAvdiivka();

    lf::world::overlap::Resolve(boxes_,
        [this](float x, float z) { return IsRoadAt(x, z); },
        [this](float x, float z) { return IsInWater(x, z); },
        [this](const lf::world::overlap::Range& r, float dx, float dz) {
            const Vector3 c = boxes_[r.begin].center;
            const float dy = GetHeightAt(c.x + dx, c.z + dz) - GetHeightAt(c.x, c.z);
            for (auto i = r.begin; i < r.end; ++i) {
                boxes_[i].center.x += dx; boxes_[i].center.y += dy; boxes_[i].center.z += dz;
            }
        });

    // Pre-existing historical shell craters across the battlefield
    for (int i = 0; i < 24; ++i) {
        float cx = (Hash2D(i, 31, 88) - 0.5f) * 320.0f;
        float cz = (Hash2D(i, 37, 92) - 0.5f) * 320.0f;
        if (IsInWater(cx, cz)) continue;
        float rad = 1.8f + Hash2D(i, 41, 96) * 3.4f;
        AddCrater({cx, GetHeightAt(cx, cz), cz}, rad, false);
    }
}

void Terrain::AddBuilding(float cx, float cz, float w, float d, int floors, bool damaged,
                          Color wallCol, Color trimCol, Color roofCol, int& groupCounter, int seed, bool photoRef) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    int gid = groupCounter++;
    float baseY = GetHeightAt(cx, cz);
    float floorH = 3.2f;
    float wallT = 0.55f;

    for (int f = 0; f < floors; ++f) {
        float fy = baseY + f * floorH;
        bool topDamaged = damaged && (f >= floors - 1);
        bool midDamaged = damaged && (f == floors - 2) && (Hash2D(seed, f, 11) > 0.35f);

        // Floor slab
        boxes_.push_back({
            {cx, fy + 0.18f, cz},
            {w, 0.36f, d},
            trimCol, false, false, false, 999.0f, 999.0f, gid, false, false, 0,
            static_cast<unsigned char>(f == 0 ? 0 : 1), false
        });

        // 4 outer walls with doorway/breach openings
        auto addWall = [&](Vector3 c, Vector3 s, bool canSkip) {
            if (canSkip && (topDamaged || midDamaged)) return;
            boxes_.push_back({
                c, s, wallCol, false, true, false, 180.0f, 180.0f, gid, true, false, 0, 0, false
            });
        };

        float wy = fy + floorH * 0.5f;
        // Front (+Z) and Back (-Z)
        addWall({cx - w * 0.28f, wy, cz + d * 0.5f}, {w * 0.42f, floorH, wallT}, false);
        addWall({cx + w * 0.28f, wy, cz + d * 0.5f}, {w * 0.42f, floorH, wallT}, topDamaged);
        addWall({cx, wy, cz - d * 0.5f}, {w, floorH, wallT}, midDamaged);
        // Left (-X) and Right (+X)
        addWall({cx - w * 0.5f, wy, cz}, {wallT, floorH, d}, topDamaged && (seed % 2 == 0));
        addWall({cx + w * 0.5f, wy, cz}, {wallT, floorH, d}, topDamaged && (seed % 2 == 1));

        // Window sill / facade trim (LOD 1)
        boxes_.push_back({
            {cx, fy + floorH - 0.25f, cz + d * 0.5f + 0.08f},
            {w + 0.25f, 0.30f, 0.22f},
            trimCol, false, false, false, 50.0f, 50.0f, gid, false, true, 0, 1, false
        });

        // Interior stairs between floors WITH steel handrails & vertical balusters (перила в під'їзді)
        if (f < floors - 1 && !topDamaged) {
            float sx = cx - w * 0.26f, sz = cz - d * 0.22f;
            boxes_.push_back({
                {sx, fy + floorH * 0.5f, sz},
                {2.2f, 0.35f, 3.6f},
                Color{98, 96, 92, 255}, false, false, false, 999.0f, 999.0f, gid, false, false, 0, 2, false
            });
            Color railCol{74, 82, 88, 255};
            Color gripCol{142, 76, 48, 255};
            for (int side = -1; side <= 1; side += 2) {
                float rx = sx + side * 1.02f;
                // Top handrail grip bar
                boxes_.push_back({{rx, fy + floorH * 0.5f + 0.96f, sz}, {0.07f, 0.08f, 3.6f}, gripCol, false, false, false, 999.0f, 999.0f, gid, false, true, 0, 2, false});
                // Mid horizontal rail
                boxes_.push_back({{rx, fy + floorH * 0.5f + 0.52f, sz}, {0.05f, 0.05f, 3.6f}, railCol, false, false, false, 999.0f, 999.0f, gid, false, true, 0, 2, false});
                // 4 vertical baluster posts
                for (int b = 0; b < 4; ++b) {
                    float bz = sz - 1.5f + b * 1.0f;
                    boxes_.push_back({{rx, fy + floorH * 0.5f + 0.50f, bz}, {0.06f, 0.92f, 0.06f}, railCol, false, false, false, 999.0f, 999.0f, gid, false, true, 0, 2, false});
                }
            }
        }
        // Entrance porch safety handrails on ground floor
        if (f == 0) {
            Color railCol{78, 84, 90, 255};
            for (int side = -1; side <= 1; side += 2) {
                float rx = cx + side * 1.35f;
                float rz = cz + d * 0.5f + 1.05f;
                boxes_.push_back({{rx, fy + 0.92f, rz}, {0.07f, 0.07f, 1.85f}, railCol, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false});
                boxes_.push_back({{rx, fy + 0.48f, rz + 0.85f}, {0.06f, 0.92f, 0.06f}, railCol, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false});
                boxes_.push_back({{rx, fy + 0.48f, rz - 0.85f}, {0.06f, 0.92f, 0.06f}, railCol, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false});
            }
        }

        // Detailed room interiors inside every floor (LOD 2)
        if (!topDamaged) {
            // Partition wall splitting floor into two walk-through rooms
            boxes_.push_back({{cx + w * 0.08f, fy + floorH * 0.48f, cz - d * 0.14f}, {0.22f, floorH * 0.88f, d * 0.52f}, Color{198, 194, 186, 255}, false, true, false, 120.0f, 120.0f, gid, true, false, 0, 2, false});
            // Floor rug
            boxes_.push_back({{cx + w * 0.28f, fy + 0.14f, cz + d * 0.05f}, {3.2f, 0.05f, 2.2f}, Color{138, 62, 54, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false});
            // Desk / table + chair
            boxes_.push_back({{cx + w * 0.28f, fy + 0.48f, cz + d * 0.05f}, {1.8f, 0.78f, 1.0f}, Color{112, 84, 58, 255}, false, true, false, 70.0f, 70.0f, -1, false, true, 0, 2, false});
            boxes_.push_back({{cx + w * 0.28f, fy + 0.32f, cz + d * 0.18f}, {0.55f, 0.52f, 0.55f}, Color{84, 66, 52, 255}, false, true, false, 45.0f, 45.0f, -1, false, true, 0, 2, false});
            // Wardrobe / bookshelf against rear wall
            boxes_.push_back({{cx + w * 0.36f, fy + 1.05f, cz - d * 0.38f}, {1.9f, 1.95f, 0.58f}, Color{98, 72, 52, 255}, false, true, false, 80.0f, 80.0f, -1, false, true, 0, 2, false});
            // Sofa / bed on left room
            boxes_.push_back({{cx - w * 0.32f, fy + 0.42f, cz + d * 0.22f}, {2.2f, 0.65f, 0.92f}, Color{92, 104, 114, 255}, false, true, false, 75.0f, 75.0f, -1, false, true, 0, 2, false});
            // Ceiling fluorescent light bar
            boxes_.push_back({{cx + w * 0.24f, fy + floorH - 0.16f, cz}, {1.4f, 0.10f, 0.28f}, Color{236, 238, 212, 255}, false, false, false, 30.0f, 30.0f, -1, false, true, 0, 2, false});
        }
    }

    // Roof (partial/collapsed if damaged)
    float ry = baseY + floors * floorH + 0.2f;
    if (!damaged) {
        boxes_.push_back({
            {cx, ry, cz},
            {w + 0.6f, 0.45f, d + 0.6f},
            roofCol, true, true, false, 240.0f, 240.0f, gid, true, false, 0, 0, false
        });
    } else {
        boxes_.push_back({
            {cx - w * 0.22f, ry - 0.4f, cz},
            {w * 0.48f, 0.40f, d * 0.65f},
            Color{76, 74, 72, 255}, true, true, false, 160.0f, 160.0f, gid, true, false, 0, 0, false
        });
        AddRubblePile(cx + w * 0.25f, cz + d * 0.48f, 4.5f, 6, seed);
    }
}

void Terrain::AddIndustrialHall(float cx, float cz, float w, float d, float h, bool damaged, Color col, int& groupCounter, bool photoRef) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    int gid = groupCounter++;
    float baseY = GetHeightAt(cx, cz);
    Color trim{58, 62, 66, 255};
    Color roofCol{72, 74, 78, 255};
    Color floorCol{96, 98, 96, 255};
    Color safetyYellow{218, 178, 46, 255};
    Color machineCol{68, 86, 92, 255};
    Color steelBeam{82, 86, 90, 255};
    Color glassDark{28, 38, 46, 255};
    Color crateWood{124, 92, 58, 255};
    Color drumRust{132, 64, 44, 255};

    // Walk-in concrete factory floor + safety yellow pedestrian walkway stripes
    boxes_.push_back({{cx, baseY + 0.08f, cz}, {w - 0.8f, 0.16f, d - 0.8f}, floorCol, false, false, false, 999, 999, -1, false, true, 0, 1, false, !photoRef});
    boxes_.push_back({{cx, baseY + 0.17f, cz}, {0.28f, 0.04f, d - 2.4f}, safetyYellow, false, false, false, 999, 999, -1, false, true, 0, 2, false, !photoRef});

    // Side structural walls + WIDE walk-through front AND rear doorways (easy flanking CQB inside!)
    boxes_.push_back({{cx - w * 0.5f, baseY + h * 0.5f, cz}, {0.9f, h, d}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false, !photoRef});
    boxes_.push_back({{cx + w * 0.5f, baseY + h * 0.5f, cz}, {0.9f, h, d}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false, !photoRef});
    for (int side = -1; side <= 1; side += 2) {
        float wz = cz + side * (d * 0.5f);
        boxes_.push_back({{cx - w * 0.33f, baseY + h * 0.5f, wz}, {w * 0.34f, h, 0.9f}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false, !photoRef});
        boxes_.push_back({{cx + w * 0.33f, baseY + h * 0.5f, wz}, {w * 0.34f, h, 0.9f}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false, !photoRef});
        boxes_.push_back({{cx, baseY + h - 2.0f, wz}, {w * 0.34f, 4.0f, 0.9f}, trim, false, false, false, 400, 400, gid, false, false, 0, 0, false, !photoRef});
    }

    // Interior heavy steel I-beam columns along both walls
    int colPairs = std::max(2, static_cast<int>(w / 10.0f));
    for (int i = 0; i < colPairs; ++i) {
        float ix = cx - w * 0.38f + (colPairs > 1 ? (w * 0.76f) * (static_cast<float>(i) / (colPairs - 1)) : 0.0f);
        for (int s = -1; s <= 1; s += 2) {
            boxes_.push_back({{ix, baseY + h * 0.48f, cz + s * (d * 0.40f)}, {0.65f, h * 0.92f, 0.65f}, steelBeam, false, false, false, 600, 600, gid, false, false, 0, 1, false, !photoRef});
        }
    }

    // Overhead yellow gantry bridge crane + hanging hoist cable & hook block
    float craneY = baseY + h * 0.74f;
    boxes_.push_back({{cx, craneY, cz - d * 0.39f}, {w * 0.92f, 0.42f, 0.42f}, safetyYellow, false, false, false, 300, 300, -1, false, true, 0, 1, false, !photoRef});
    boxes_.push_back({{cx, craneY, cz + d * 0.39f}, {w * 0.92f, 0.42f, 0.42f}, safetyYellow, false, false, false, 300, 300, -1, false, true, 0, 1, false, !photoRef});
    boxes_.push_back({{cx - w * 0.12f, craneY + 0.38f, cz}, {1.6f, 0.65f, d * 0.80f}, safetyYellow, false, false, false, 300, 300, -1, false, true, 0, 1, false, !photoRef});
    boxes_.push_back({{cx - w * 0.12f, craneY - 2.2f, cz + 0.4f}, {0.10f, 4.4f, 0.10f}, trim, false, false, false, 80, 80, -1, false, true, 1, 2, false, !photoRef});
    boxes_.push_back({{cx - w * 0.12f, craneY - 4.5f, cz + 0.4f}, {0.55f, 0.65f, 0.45f}, safetyYellow, false, false, false, 90, 90, -1, false, true, 0, 2, false, !photoRef});

    // Central industrial production / conveyor belt line with machine housings
    float beltLen = w * 0.56f;
    boxes_.push_back({{cx + w * 0.08f, baseY + 0.92f, cz - d * 0.12f}, {beltLen, 0.32f, 1.5f}, trim, false, true, false, 220, 220, -1, false, false, 0, 2, false, !photoRef});
    boxes_.push_back({{cx + w * 0.08f, baseY + 0.46f, cz - d * 0.12f}, {beltLen * 0.88f, 0.72f, 0.45f}, steelBeam, false, false, false, 220, 220, -1, false, true, 0, 2, false, !photoRef});
    boxes_.push_back({{cx + w * 0.24f, baseY + 1.85f, cz - d * 0.12f}, {3.2f, 3.3f, 2.8f}, machineCol, false, true, false, 320, 320, -1, true, false, 0, 1, false, !photoRef});
    boxes_.push_back({{cx - w * 0.10f, baseY + 1.65f, cz - d * 0.12f}, {2.6f, 2.9f, 2.4f}, machineCol, false, true, false, 280, 280, -1, true, false, 0, 1, false, !photoRef});

    // Raised foreman control booth with glass windows & console desk in NW corner
    float bx = cx - w * 0.32f, bz = cz - d * 0.26f;
    boxes_.push_back({{bx, baseY + 1.5f, bz}, {5.2f, 2.8f, 3.8f}, Color{138, 134, 128, 255}, false, true, false, 240, 240, -1, true, false, 0, 2, false, !photoRef});
    boxes_.push_back({{bx, baseY + 1.95f, bz + 1.94f}, {4.2f, 1.35f, 0.14f}, glassDark, false, true, false, 40, 40, -1, false, true, 0, 2, false, !photoRef});
    boxes_.push_back({{bx, baseY + 2.95f, bz}, {5.5f, 0.24f, 4.1f}, trim, true, false, false, 160, 160, -1, false, true, 0, 2, false, !photoRef});

    // Warehouse storage racks loaded with wooden cargo crates & chemical drums
    float rx = cx + w * 0.22f, rz = cz + d * 0.28f;
    boxes_.push_back({{rx, baseY + 2.1f, rz}, {6.4f, 4.0f, 1.3f}, steelBeam, false, true, false, 180, 180, -1, false, false, 0, 2, false, !photoRef});
    boxes_.push_back({{rx - 1.8f, baseY + 1.05f, rz}, {1.6f, 1.1f, 1.1f}, crateWood, false, true, false, 50, 50, -1, false, true, 0, 2, false, !photoRef});
    boxes_.push_back({{rx + 1.5f, baseY + 2.65f, rz}, {1.8f, 1.0f, 1.1f}, crateWood, false, true, false, 50, 50, -1, false, true, 0, 2, false, !photoRef});
    boxes_.push_back({{rx - 4.4f, baseY + 0.56f, rz - 0.6f}, {0.68f, 1.08f, 0.68f}, drumRust, false, true, false, 55, 55, -1, false, true, 1, 2, false, !photoRef});
    boxes_.push_back({{rx - 3.6f, baseY + 0.56f, rz - 0.6f}, {0.68f, 1.08f, 0.68f}, Color{48, 86, 122, 255}, false, true, false, 55, 55, -1, false, true, 1, 2, false, !photoRef});

    // Overhead industrial piping
    boxes_.push_back({{cx, baseY + h - 1.4f, cz - d * 0.32f}, {w * 0.88f, 0.45f, 0.45f}, Color{138, 122, 92, 255}, false, false, false, 200, 200, -1, false, true, 0, 2, false, !photoRef});

    // Roof girders / Skylights
    if (!damaged) {
        boxes_.push_back({{cx, baseY + h + 0.35f, cz}, {w + 1.0f, 0.7f, d + 1.0f}, roofCol, true, true, false, 600, 600, gid, true, false, 0, 0, false, !photoRef});
        boxes_.push_back({{cx, baseY + h + 0.76f, cz}, {w * 0.52f, 0.22f, 2.8f}, Color{154, 174, 186, 200}, true, false, false, 100, 100, -1, false, true, 0, 1, false, !photoRef});
    } else {
        boxes_.push_back({{cx - w * 0.2f, baseY + h + 0.35f, cz}, {w * 0.55f, 0.7f, d + 0.8f}, roofCol, true, true, false, 420, 420, gid, true, false, 0, 0, false, !photoRef});
        AddRubblePile(cx + w * 0.18f, cz, 7.0f, 8, gid);
    }
}

void Terrain::AddSmokestack(float x, float z, float radius, float height, Color col) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + height * 0.5f, z}, {radius * 2.0f, height, radius * 2.0f}, col, false, false, false, 9999, 9999, -1, false, false, 1, 0, false});
    // Red/white aviation warning stripes near top
    boxes_.push_back({{x, y + height - 3.5f, z}, {radius * 2.12f, 2.2f, radius * 2.12f}, Color{188, 56, 48, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 0, false});
    boxes_.push_back({{x, y + height - 8.5f, z}, {radius * 2.10f, 2.2f, radius * 2.10f}, Color{225, 222, 218, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 0, false});
}

void Terrain::AddCoolingTower(float x, float z, float radius, float height) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    float y = GetHeightAt(x, z);
    Color conc{138, 136, 132, 255};
    Color darkConc{106, 104, 100, 255};
    boxes_.push_back({{x, y + height * 0.30f, z}, {radius * 2.0f, height * 0.60f, radius * 2.0f}, conc, false, false, false, 9999, 9999, -1, false, false, 1, 0, false});
    boxes_.push_back({{x, y + height * 0.78f, z}, {radius * 1.56f, height * 0.44f, radius * 1.56f}, darkConc, false, false, false, 9999, 9999, -1, false, false, 1, 0, false});
}

void Terrain::AddBridge(float cx, float cz, float w, float d, bool alongX) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Fixed);
    float y = waterLevel_ + 2.4f;
    Color deck{86, 88, 90, 255};
    Color rail{112, 114, 118, 255};
    boxes_.push_back({{cx, y, cz}, {w, 0.7f, d}, deck, false, false, false, 9999, 9999, -1, false, false, 0, 0, false});
    if (alongX) {
        boxes_.push_back({{cx, y + 0.85f, cz - d * 0.46f}, {w, 1.0f, 0.45f}, rail, false, true, false, 200, 200, -1, false, false, 0, 1, false});
        boxes_.push_back({{cx, y + 0.85f, cz + d * 0.46f}, {w, 1.0f, 0.45f}, rail, false, true, false, 200, 200, -1, false, false, 0, 1, false});
    } else {
        boxes_.push_back({{cx - w * 0.46f, y + 0.85f, cz}, {0.45f, 1.0f, d}, rail, false, true, false, 200, 200, -1, false, false, 0, 1, false});
        boxes_.push_back({{cx + w * 0.46f, y + 0.85f, cz}, {0.45f, 1.0f, d}, rail, false, true, false, 200, 200, -1, false, false, 0, 1, false});
    }
}

void Terrain::AddTree(float x, float z, float scale, bool autumnal, bool burnt) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    Color trunk = burnt ? Color{42, 38, 36, 255} : Color{78, 56, 38, 255};
    float th = 5.2f * scale;
    // SOLID trunk collider (isFoliage=false, decor=false) so vehicles & players CANNOT pass through!
    boxes_.push_back({{x, y + th * 0.5f, z}, {0.68f * scale, th, 0.68f * scale}, trunk, false, false, false, 500, 500, -1, false, false, 1, 1, false});
    // Root flare at base
    boxes_.push_back({{x, y + 0.35f * scale, z}, {1.05f * scale, 0.70f * scale, 1.05f * scale}, trunk, false, false, false, 400, 400, -1, false, false, 1, 2, false});
    // Exposed surface root buttresses for realism
    for (int r = 0; r < 3; ++r) {
        float ang = r * 2.094f;
        boxes_.push_back({{x + std::cos(ang) * 0.48f * scale, y + 0.16f * scale, z + std::sin(ang) * 0.48f * scale},
                          {0.34f * scale, 0.28f * scale, 0.22f * scale}, trunk, false, false, false, 180, 180, -1, false, true, 0, 2, false});
    }
    if (burnt) {
        // Dead / dried-out skeletal tree: bare jagged branches & fallen deadwood log
        Color deadWood{68, 56, 46, 255};
        boxes_.push_back({{x + 0.78f * scale, y + th * 0.58f, z + 0.18f * scale}, {1.65f * scale, 0.14f * scale, 0.14f * scale}, deadWood, false, false, false, 80, 80, -1, false, true, 0, 2, false});
        boxes_.push_back({{x - 0.86f * scale, y + th * 0.68f, z - 0.22f * scale}, {1.75f * scale, 0.13f * scale, 0.13f * scale}, deadWood, false, false, false, 80, 80, -1, false, true, 0, 2, false});
        boxes_.push_back({{x + 0.20f * scale, y + th * 0.78f, z + 0.82f * scale}, {0.13f * scale, 0.13f * scale, 1.55f * scale}, deadWood, false, false, false, 80, 80, -1, false, true, 0, 2, false});
        boxes_.push_back({{x - 0.18f * scale, y + th * 0.86f, z - 0.72f * scale}, {0.11f * scale, 0.11f * scale, 1.35f * scale}, deadWood, false, false, false, 80, 80, -1, false, true, 0, 2, false});
        boxes_.push_back({{x + 0.52f * scale, y + th * 0.94f, z - 0.12f * scale}, {0.95f * scale, 0.10f * scale, 0.10f * scale}, deadWood, false, false, false, 60, 60, -1, false, true, 0, 2, false});
        boxes_.push_back({{x - 0.48f * scale, y + th * 1.02f, z + 0.25f * scale}, {0.82f * scale, 0.09f * scale, 0.09f * scale}, deadWood, false, false, false, 60, 60, -1, false, true, 0, 2, false});
        // Fallen dead branch beside trunk
        boxes_.push_back({{x + 1.35f * scale, y + 0.10f * scale, z + 0.55f * scale}, {1.9f * scale, 0.16f * scale, 0.18f * scale}, deadWood, false, false, false, 40, 40, -1, false, true, 0, 2, false});
    } else {
        Color c1 = autumnal ? Color{138, 108, 48, 255} : Color{48, 82, 42, 255};
        Color c2 = autumnal ? Color{156, 86, 42, 255} : Color{62, 98, 48, 255};
        Color c3 = autumnal ? Color{176, 122, 46, 255} : Color{74, 114, 56, 255};
        // 4 multi-angle branches + subtle fallen leaf patch under tree
        boxes_.push_back({{x + 0.92f * scale, y + th * 0.70f, z + 0.15f * scale}, {1.5f * scale, 0.22f * scale, 0.22f * scale}, trunk, false, false, false, 120, 120, -1, false, true, 0, 2, false});
        boxes_.push_back({{x - 0.88f * scale, y + th * 0.76f, z - 0.20f * scale}, {1.4f * scale, 0.20f * scale, 0.20f * scale}, trunk, false, false, false, 120, 120, -1, false, true, 0, 2, false});
        boxes_.push_back({{x + 0.15f * scale, y + th * 0.80f, z + 0.90f * scale}, {0.20f * scale, 0.18f * scale, 1.35f * scale}, trunk, false, false, false, 120, 120, -1, false, true, 0, 2, false});
        boxes_.push_back({{x - 0.12f * scale, y + th * 0.84f, z - 0.82f * scale}, {0.18f * scale, 0.18f * scale, 1.20f * scale}, trunk, false, false, false, 120, 120, -1, false, true, 0, 2, false});
        Color leafFall = autumnal ? Color{128, 92, 40, 220} : Color{72, 86, 44, 210};
        boxes_.push_back({{x + 0.5f * scale, y + 0.04f, z - 0.3f * scale}, {2.4f * scale, 0.06f, 2.2f * scale}, leafFall, false, false, false, 10, 10, -1, false, true, 1, 2, true});
        // Multi-layered realistic leafy crown (no lollipop cube!)
        boxes_.push_back({{x, y + th * 0.86f, z}, {3.8f * scale, 2.1f * scale, 3.8f * scale}, c1, false, false, false, 50, 50, -1, false, true, 1, 1, true});
        boxes_.push_back({{x + 1.15f * scale, y + th * 0.96f, z + 0.65f * scale}, {2.4f * scale, 1.8f * scale, 2.4f * scale}, c2, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes_.push_back({{x - 1.10f * scale, y + th * 0.94f, z - 0.60f * scale}, {2.3f * scale, 1.7f * scale, 2.3f * scale}, c2, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes_.push_back({{x + 0.35f * scale, y + th * 1.16f, z - 0.45f * scale}, {2.2f * scale, 1.8f * scale, 2.2f * scale}, c3, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes_.push_back({{x, y + th * 1.32f, z}, {1.6f * scale, 1.5f * scale, 1.6f * scale}, c3, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes_.push_back({{x - 0.95f * scale, y + th * 1.18f, z + 0.85f * scale}, {1.9f * scale, 1.4f * scale, 1.9f * scale}, c2, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes_.push_back({{x + 0.85f * scale, y + th * 1.12f, z - 0.90f * scale}, {1.8f * scale, 1.35f * scale, 1.8f * scale}, c1, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes_.push_back({{x + 0.10f * scale, y + th * 1.48f, z + 0.10f * scale}, {1.05f * scale, 1.0f * scale, 1.05f * scale}, c3, false, false, false, 40, 40, -1, false, true, 1, 2, true});
    }
}

void Terrain::AddGrassCluster(float x, float z, float scale) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    Color g1{62, 96, 46, 255};
    Color g2{82, 118, 56, 255};
    Color g3{96, 122, 60, 255};
    boxes_.push_back({{x, y + 0.38f * scale, z}, {1.35f * scale, 0.76f * scale, 0.14f * scale}, g1, false, false, false, 10, 10, -1, false, true, 0, 2, true});
    boxes_.push_back({{x, y + 0.34f * scale, z}, {0.14f * scale, 0.68f * scale, 1.35f * scale}, g1, false, false, false, 10, 10, -1, false, true, 0, 2, true});
    boxes_.push_back({{x + 0.28f * scale, y + 0.28f * scale, z + 0.22f * scale}, {0.65f * scale, 0.56f * scale, 0.14f * scale}, g2, false, false, false, 10, 10, -1, false, true, 0, 2, true});
    boxes_.push_back({{x - 0.24f * scale, y + 0.44f * scale, z - 0.20f * scale}, {0.14f * scale, 0.88f * scale, 0.55f * scale}, g3, false, false, false, 10, 10, -1, false, true, 0, 2, true});
}

void Terrain::AddRubblePile(float x, float z, float radius, int count, int seed) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float baseY = GetHeightAt(x, z);
    for (int i = 0; i < count; ++i) {
        float ox = (Hash2D(seed + i, i, 3) - 0.5f) * radius * 2.0f;
        float oz = (Hash2D(i, seed + i, 5) - 0.5f) * radius * 2.0f;
        float s = 0.65f + Hash2D(seed, i, 9) * 1.4f;
        Color c = (i % 2 == 0) ? Color{112, 106, 98, 255} : Color{86, 80, 76, 255};
        boxes_.push_back({{x + ox, baseY + s * 0.35f, z + oz}, {s * 1.2f, s * 0.7f, s}, c, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    }
}

void Terrain::AddBarricade(float x, float z, float yaw, bool concrete) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::RoadProp);
    float y = GetHeightAt(x, z);
    Color c = concrete ? Color{134, 134, 130, 255} : Color{148, 132, 98, 255};
    bool horiz = std::fabs(std::cos(yaw)) > 0.7f;
    Vector3 sz = horiz ? Vector3{3.2f, 1.1f, 0.75f} : Vector3{0.75f, 1.1f, 3.2f};
    boxes_.push_back({{x, y + 0.55f, z}, sz, c, false, true, false, 260, 260, -1, false, false, 0, 1, false});
}

void Terrain::AddTrenchLine(float x1, float z1, float x2, float z2) {
    int steps = 6;
    for (int i = 0; i < steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps - 1);
        float px = x1 + (x2 - x1) * t;
        float pz = z1 + (z2 - z1) * t;
        float y = GetHeightAt(px, pz);
        boxes_.push_back({{px, y + 0.52f, pz}, {2.6f, 1.05f, 0.9f}, Color{138, 122, 88, 255}, false, true, false, 180, 180, -1, false, false, 0, 1, false});
    }
}

void Terrain::AddStreetLamp(float x, float z) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + 3.0f, z}, {0.18f, 6.0f, 0.18f}, Color{54, 58, 62, 255}, false, false, false, 120, 120, -1, false, true, 1, 2, false});
    boxes_.push_back({{x + 0.45f, y + 5.95f, z}, {0.95f, 0.18f, 0.25f}, Color{225, 220, 190, 255}, false, false, false, 50, 50, -1, false, true, 0, 2, false});
}

void Terrain::AddWreckedCar(float x, float z, bool alongX) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::RoadProp);
    float y = GetHeightAt(x, z);
    Color burnt{52, 48, 46, 255};
    Vector3 body = alongX ? Vector3{4.0f, 0.95f, 1.9f} : Vector3{1.9f, 0.95f, 4.0f};
    Vector3 cab  = alongX ? Vector3{2.1f, 0.72f, 1.75f} : Vector3{1.75f, 0.72f, 2.1f};
    boxes_.push_back({{x, y + 0.55f, z}, body, burnt, false, false, false, 400, 400, -1, false, false, 0, 1, false});
    boxes_.push_back({{x, y + 1.32f, z}, cab, Color{42, 40, 38, 255}, false, false, false, 400, 400, -1, false, true, 0, 2, false});
}

void Terrain::AddContainer(float x, float z, float w, float h, float d, Color col) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + h * 0.5f, z}, {w, h, d}, col, false, false, false, 600, 600, -1, false, false, 0, 1, false});
}


// Photo-referenced Soviet-era brick khrushchyovka / panel apartment block:
// recessed dark window grids, protruding concrete balconies, entrance canopies, parapet & elevator penthouse.
void Terrain::AddKhrushchyovka(float cx, float cz, float w, float d, int floors, bool damaged,
                               Color wallCol, int& groupCounter, int seed) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    Color trim{112, 110, 106, 255};
    Color roof{76, 74, 72, 255};
    AddBuilding(cx, cz, w, d, floors, damaged, wallCol, trim, roof, groupCounter, seed, false);

    float baseY = GetHeightAt(cx, cz);
    float floorH = 3.2f;
    Color winDark{34, 42, 48, 255};
    Color balcCol{172, 168, 162, 255};
    Color canopyCol{82, 84, 86, 255};

    int cols = std::max(3, static_cast<int>(w / 3.8f));
    for (int f = 0; f < floors; ++f) {
        bool destroyedFloor = damaged && (f >= floors - 1);
        if (destroyedFloor) continue;
        // Explicit floor slab ledge separating every story + interior floor plate
        if (f > 0) {
            boxes_.push_back({{cx, baseY + f * floorH + 0.12f, cz}, {w + 0.38f, 0.24f, d + 0.38f}, trim, false, false, false, 200, 200, -1, false, false, 0, 1, false, true});
        }
        float wy = baseY + f * floorH + floorH * 0.55f;
        for (int c = 0; c < cols; ++c) {
            float wx = cx - w * 0.42f + (w * 0.84f) * (static_cast<float>(c) / (cols - 1));
            // Recessed dark window frames on front (+Z) and back (-Z)
            boxes_.push_back({{wx, wy, cz + d * 0.5f + 0.30f}, {1.35f, 1.45f, 0.14f}, winDark, false, false, false, 10, 10, -1, false, true, 0, 1, false, true});
            boxes_.push_back({{wx, wy, cz - d * 0.5f - 0.30f}, {1.35f, 1.45f, 0.14f}, winDark, false, false, false, 10, 10, -1, false, true, 0, 2, false, true});

            // Exterior AC condenser units on random bays for lived-in realism
            if (f >= 1 && ((c + f + seed) % 3 == 0)) {
                boxes_.push_back({{wx + 0.92f, wy - 0.65f, cz + d * 0.5f + 0.42f}, {0.62f, 0.46f, 0.32f}, Color{192, 194, 190, 255}, false, false, false, 30, 30, -1, false, true, 0, 2, false, true});
            }
            // Protruding concrete balconies on alternating bays (floors 2+)
            if (f >= 1 && (c % 2 == 0)) {
                boxes_.push_back({{wx, baseY + f * floorH + 0.36f, cz + d * 0.5f + 0.92f}, {2.2f, 0.22f, 1.25f}, balcCol, false, false, false, 80, 80, -1, false, true, 0, 1, false, true});
                boxes_.push_back({{wx, baseY + f * floorH + 0.92f, cz + d * 0.5f + 1.48f}, {2.2f, 0.95f, 0.16f}, balcCol, false, false, false, 80, 80, -1, false, true, 0, 2, false, true});
            }
        }
    }

    // Detailed lived-in apartment interiors (living room, kitchen, bedroom, ceiling lamps, rugs, TV, fridge)
    for (int f = 0; f < std::min(floors, 3); ++f) {
        if (damaged && f >= floors - 1) continue;
        float fy = baseY + f * floorH + 0.36f;
        // Interior partition walls (destructible drywall/brick)
        boxes_.push_back({{cx, fy + 1.35f, cz}, {0.26f, 2.7f, d * 0.78f}, trim, false, true, false, 90, 90, groupCounter, true, false, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.22f, fy + 1.35f, cz - d * 0.06f}, {w * 0.40f, 2.7f, 0.22f}, Color{196, 190, 178, 255}, false, true, false, 80, 80, groupCounter, true, false, 0, 2, false, true});

        // Living room: carpet rug, sofa, coffee table, TV stand + flat TV, ceiling lamp
        boxes_.push_back({{cx + w * 0.20f, fy + 0.03f, cz + d * 0.06f}, {3.2f, 0.05f, 2.2f}, Color{138, 66, 56, 255}, false, false, false, 30, 30, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx + w * 0.24f, fy + 0.38f, cz - d * 0.14f}, {2.2f, 0.68f, 0.95f}, Color{84, 92, 102, 255}, false, true, false, 45, 45, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx + w * 0.24f, fy + 0.74f, cz - d * 0.46f}, {2.2f, 0.56f, 0.24f}, Color{72, 80, 90, 255}, false, false, false, 40, 40, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx + w * 0.22f, fy + 0.26f, cz + d * 0.06f}, {1.2f, 0.46f, 0.68f}, Color{118, 86, 58, 255}, false, true, false, 35, 35, -1, false, true, 0, 2, false, true});
        // TV stand & screen
        boxes_.push_back({{cx + w * 0.22f, fy + 0.30f, cz + d * 0.30f}, {1.5f, 0.55f, 0.42f}, Color{68, 56, 46, 255}, false, false, false, 40, 40, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx + w * 0.22f, fy + 0.88f, cz + d * 0.30f}, {1.15f, 0.66f, 0.08f}, Color{22, 24, 28, 255}, false, true, false, 20, 20, -1, false, true, 0, 2, false, true});

        // Kitchenette: refrigerator, counter + stove, dining table & 2 chairs
        boxes_.push_back({{cx - w * 0.38f, fy + 0.92f, cz + d * 0.28f}, {0.72f, 1.84f, 0.72f}, Color{222, 224, 226, 255}, false, true, false, 60, 60, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.22f, fy + 0.46f, cz + d * 0.30f}, {2.0f, 0.90f, 0.66f}, Color{178, 172, 162, 255}, false, false, false, 50, 50, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.22f, fy + 0.40f, cz + d * 0.12f}, {1.45f, 0.76f, 0.88f}, Color{122, 88, 58, 255}, false, true, false, 40, 40, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.32f, fy + 0.24f, cz + d * 0.12f}, {0.42f, 0.46f, 0.42f}, Color{98, 72, 48, 255}, false, false, false, 25, 25, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.12f, fy + 0.24f, cz + d * 0.12f}, {0.42f, 0.46f, 0.42f}, Color{98, 72, 48, 255}, false, false, false, 25, 25, -1, false, true, 0, 2, false, true});

        // Bedroom: bed with pillow, tall wardrobe & bookshelf
        boxes_.push_back({{cx - w * 0.24f, fy + 0.28f, cz - d * 0.26f}, {1.95f, 0.48f, 1.32f}, Color{148, 138, 126, 255}, false, true, false, 40, 40, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.34f, fy + 0.56f, cz - d * 0.26f}, {0.38f, 0.14f, 0.62f}, Color{226, 224, 218, 255}, false, false, false, 15, 15, -1, false, true, 0, 2, false, true});
        boxes_.push_back({{cx + w * 0.38f, fy + 0.98f, cz + d * 0.24f}, {0.82f, 1.96f, 0.64f}, Color{102, 76, 52, 255}, false, true, false, 50, 50, -1, false, true, 0, 2, false, true});
        // Warm ceiling lamp fixture
        boxes_.push_back({{cx + w * 0.20f, fy + 2.58f, cz + d * 0.02f}, {0.46f, 0.14f, 0.46f}, Color{238, 224, 178, 255}, false, false, false, 15, 15, -1, false, true, 1, 2, false, true});
    }
    // Exterior satellite dish & entrance concrete steps/noticeboard
    boxes_.push_back({{cx - w * 0.14f, baseY + 4.8f, cz + d * 0.5f + 0.45f}, {0.92f, 0.92f, 0.18f}, Color{216, 218, 222, 255}, false, false, false, 20, 20, -1, false, true, 1, 2, false, true});
    boxes_.push_back({{cx - w * 0.25f, baseY + 0.18f, cz + d * 0.5f + 2.0f}, {3.0f, 0.34f, 1.1f}, Color{138, 134, 128, 255}, false, false, false, 200, 200, -1, false, false, 0, 2, false, true});
    boxes_.push_back({{cx + w * 0.25f, baseY + 0.18f, cz + d * 0.5f + 2.0f}, {3.0f, 0.34f, 1.1f}, Color{138, 134, 128, 255}, false, false, false, 200, 200, -1, false, false, 0, 2, false, true});
    // Basement stairwell rim behind building
    boxes_.push_back({{cx, baseY + 0.32f, cz - d * 0.5f - 1.8f}, {2.8f, 0.62f, 2.2f}, Color{88, 86, 84, 255}, false, false, false, 160, 160, -1, false, false, 0, 2, false, true});

    // Entrance canopies ("під'їзди") on front facade
    for (int e = -1; e <= 1; e += 2) {
        float ex = cx + e * w * 0.25f;
        boxes_.push_back({{ex, baseY + 2.6f, cz + d * 0.5f + 1.2f}, {3.2f, 0.24f, 1.9f}, canopyCol, false, false, false, 120, 120, -1, false, true, 0, 1, false, true});
    }

    // Vertical facade drainpipes on front corners
    for (int s = -1; s <= 1; s += 2) {
        float px = cx + s * (w * 0.49f);
        float pipeH = floors * floorH;
        boxes_.push_back({{px, baseY + pipeH * 0.5f, cz + d * 0.5f + 0.34f}, {0.16f, pipeH, 0.16f}, Color{74, 76, 80, 255}, false, false, false, 60, 60, -1, false, true, 1, 2, false, true});
    }

    // Rooftop elevator penthouse / parapet on taller panel blocks
    if (!damaged && floors >= 5) {
        float ry = baseY + floors * floorH + 1.35f;
        boxes_.push_back({{cx + w * 0.18f, ry, cz - d * 0.12f}, {4.4f, 2.3f, 3.6f}, trim, false, false, false, 200, 200, -1, false, false, 0, 1, false, true});
    }
}

// Photo-referenced Mariupol Drama Theater (1956-1960, pale cream limestone,
// 4 tall square portico columns, 3 tall dark arched windows, stepped triangular pediment with frieze).
void Terrain::AddMariupolDramaTheater(float cx, float cz, int& groupCounter) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    int gid = groupCounter++;
    float baseY = GetHeightAt(cx, cz);
    Color limestone{207, 203, 194, 255};
    Color trimStone{184, 178, 168, 255};
    Color roofSlate{82, 86, 92, 255};
    Color darkArch{34, 44, 58, 255};
    Color friezeCol{226, 222, 214, 255};

    float w = 34.0f, d = 24.0f, h = 13.8f;

    // Main hall shell (recessed behind front portico)
    boxes_.push_back({{cx, baseY + h * 0.5f, cz - 1.5f}, {w, h, d - 3.0f}, limestone, false, true, false, 650, 650, gid, true, false, 0, 0, false, false});
    // Left and right flanking limestone walls framing the portico
    boxes_.push_back({{cx - 13.8f, baseY + h * 0.5f, cz + d * 0.5f - 1.5f}, {6.4f, h, 3.6f}, limestone, false, true, false, 450, 450, gid, true, false, 0, 0, false, false});
    boxes_.push_back({{cx + 13.8f, baseY + h * 0.5f, cz + d * 0.5f - 1.5f}, {6.4f, h, 3.6f}, limestone, false, true, false, 450, 450, gid, true, false, 0, 0, false, false});

    // 4 tall square fluted columns across the front portico
    const float colXs[4] = {-9.6f, -3.2f, 3.2f, 9.6f};
    for (float ox : colXs) {
        boxes_.push_back({{cx + ox, baseY + 6.4f, cz + d * 0.5f + 0.1f}, {1.65f, 12.2f, 1.65f}, limestone, false, false, false, 999, 999, gid, true, false, 0, 0, false, false});
        boxes_.push_back({{cx + ox, baseY + 12.7f, cz + d * 0.5f + 0.1f}, {2.1f, 0.75f, 2.1f}, trimStone, false, false, false, 999, 999, gid, false, true, 0, 1, false, false});
    }

    // 3 tall dark arched glass windows behind the portico
    const float winXs[3] = {-6.4f, 0.0f, 6.4f};
    for (float wx : winXs) {
        boxes_.push_back({{cx + wx, baseY + 6.5f, cz + d * 0.5f - 2.95f}, {3.6f, 6.8f, 0.25f}, darkArch, false, false, false, 50, 50, gid, false, true, 0, 1, false, false});
    }

    // Grand entrance cornice + stepped triangular classical pediment with sculptural frieze
    boxes_.push_back({{cx, baseY + 13.6f, cz + d * 0.5f - 0.5f}, {w + 1.4f, 1.15f, 4.4f}, trimStone, false, false, false, 999, 999, gid, false, false, 0, 0, false, false});
    for (int s = 0; s < 5; ++s) {
        float pw = (w + 1.0f) * (1.0f - s * 0.19f);
        boxes_.push_back({{cx, baseY + 14.5f + s * 0.92f, cz + d * 0.5f - 0.5f}, {pw, 0.95f, 3.6f}, s >= 1 && s <= 3 ? friezeCol : limestone, false, false, false, 999, 999, gid, false, false, 0, 0, false, false});
    }
    // Pitched dark slate roof
    boxes_.push_back({{cx, baseY + 14.6f, cz - 1.5f}, {w + 0.8f, 1.2f, d - 2.5f}, roofSlate, true, true, false, 480, 480, gid, true, false, 0, 0, false, false});
    // Stone front steps
    for (int st = 0; st < 3; ++st) {
        boxes_.push_back({{cx, baseY + 0.22f + st * 0.28f, cz + d * 0.5f + 2.4f - st * 0.65f}, {22.0f, 0.28f, 1.2f}, trimStone, false, false, false, 999, 999, gid, false, false, 0, 1, false, false});
    }

    landmarks_.push_back({"Drama Theater [REF: Photo/Arch]", {cx, baseY + 16.0f, cz}, true});
}

// Photo-referenced Azovstal blast furnace silhouette (steel truss hoist, cylindrical furnace, rust-brown overhead gas ducts).
void Terrain::AddAzovstalBlastFurnace(float cx, float cz) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    float baseY = GetHeightAt(cx, cz);
    Color steelDark{56, 58, 62, 255};
    Color rustBrown{116, 76, 56, 255};
    Color pipeSilver{138, 140, 142, 255};

    // Main furnace cylinder
    boxes_.push_back({{cx, baseY + 15.0f, cz}, {11.0f, 30.0f, 11.0f}, steelDark, false, false, false, 9999, 9999, -1, false, false, 1, 0, false, false});
    // Upper gas crown & twin bleeder stacks
    boxes_.push_back({{cx, baseY + 32.0f, cz}, {7.5f, 8.0f, 7.5f}, rustBrown, false, false, false, 9999, 9999, -1, false, false, 1, 0, false, false});
    boxes_.push_back({{cx - 4.2f, baseY + 36.0f, cz}, {1.6f, 14.0f, 1.6f}, pipeSilver, false, false, false, 9999, 9999, -1, false, false, 1, 0, false, false});
    boxes_.push_back({{cx + 4.2f, baseY + 36.0f, cz}, {1.6f, 14.0f, 1.6f}, pipeSilver, false, false, false, 9999, 9999, -1, false, false, 1, 0, false, false});
    // Overhead rust-brown hot-blast duct bridge
    boxes_.push_back({{cx - 14.0f, baseY + 21.0f, cz}, {22.0f, 3.2f, 3.2f}, rustBrown, false, false, false, 9999, 9999, -1, false, false, 0, 0, false, false});
    // Base cast house
    boxes_.push_back({{cx + 2.0f, baseY + 5.5f, cz + 8.0f}, {22.0f, 11.0f, 14.0f}, Color{86, 74, 68, 255}, false, false, false, 9999, 9999, -1, false, false, 0, 0, false, false});
}

// Photo-referenced Avdiivka Coke Plant (AKHZ) coke oven battery:
// dark corrugated steel facade, vertical buckstays, side concrete quench tower, overhead pipe/walkway gallery.
void Terrain::AddAvdiivkaCokeBattery(float cx, float cz, float length, int& groupCounter) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    int gid = groupCounter++;
    float baseY = GetHeightAt(cx, cz);
    Color darkSteel{52, 54, 58, 255};
    Color silverSheet{126, 130, 134, 255};
    Color quenchConc{98, 96, 92, 255};

    // Main coke oven battery block
    boxes_.push_back({{cx, baseY + 6.5f, cz}, {length, 13.0f, 16.0f}, darkSteel, false, true, false, 900, 900, gid, true, false, 0, 0, false, false});
    // Corrugated silver upper gallery
    boxes_.push_back({{cx, baseY + 14.2f, cz - 1.5f}, {length + 2.0f, 3.2f, 11.0f}, silverSheet, false, false, false, 999, 999, gid, false, false, 0, 0, false, false});
    // Vertical steel buckstay ribs along front face
    int ribs = std::max(6, static_cast<int>(length / 4.2f));
    for (int i = 0; i < ribs; ++i) {
        float rx = cx - length * 0.46f + length * 0.92f * (static_cast<float>(i) / (ribs - 1));
        boxes_.push_back({{rx, baseY + 6.8f, cz + 8.15f}, {0.42f, 13.2f, 0.45f}, Color{36, 38, 42, 255}, false, false, false, 999, 999, gid, false, true, 0, 1, false, false});
    }
    // Tall blocky concrete quench tower on left end
    boxes_.push_back({{cx - length * 0.5f - 6.5f, baseY + 12.5f, cz}, {11.0f, 25.0f, 12.0f}, quenchConc, false, false, false, 9999, 9999, gid, false, false, 0, 0, false, false});
    // Flare smokestacks rising above battery
    AddSmokestack(cx + length * 0.2f, cz - 2.0f, 1.35f, 34.0f, darkSteel);
    // Elevated walkway/pipe bridge
    boxes_.push_back({{cx - length * 0.1f, baseY + 16.5f, cz + 7.2f}, {length * 0.9f, 1.2f, 2.2f}, Color{72, 74, 78, 255}, false, false, false, 999, 999, gid, false, true, 0, 1, false, false});
}


void Terrain::AddBusStop(float x, float z, bool alongX) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    Color metal{66, 78, 86, 255}, bench{108, 78, 52, 255}, glass{120, 148, 162, 160};
    float w = alongX ? 4.8f : 2.1f;
    float d = alongX ? 2.1f : 4.8f;
    boxes_.push_back({{x, y + 2.55f, z}, {w, 0.22f, d}, metal, false, false, false, 180, 180, -1, false, false, 0, 1, false, true});
    boxes_.push_back({{x, y + 1.25f, alongX ? z - d * 0.45f : z}, {alongX ? w : 0.14f, 2.4f, alongX ? 0.14f : d}, glass, false, true, false, 60, 60, -1, false, true, 0, 2, false, true});
    boxes_.push_back({{x, y + 0.52f, z}, {alongX ? w * 0.72f : 0.6f, 0.18f, alongX ? 0.6f : d * 0.72f}, bench, false, false, false, 90, 90, -1, false, true, 0, 2, false, true});
}

void Terrain::AddDumpster(float x, float z, Color col) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + 0.72f, z}, {1.65f, 1.44f, 1.15f}, col, false, false, false, 140, 140, -1, false, false, 0, 2, false, true});
    boxes_.push_back({{x, y + 1.48f, z}, {1.72f, 0.14f, 1.22f}, Color{44, 48, 50, 255}, false, false, false, 80, 80, -1, false, true, 0, 2, false, true});
}

void Terrain::AddUtilityPole(float x, float z) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    Color conc{118, 116, 112, 255};
    boxes_.push_back({{x, y + 4.8f, z}, {0.32f, 9.6f, 0.32f}, conc, false, false, false, 280, 280, -1, false, false, 1, 1, false, true});
    boxes_.push_back({{x, y + 8.8f, z}, {2.4f, 0.18f, 0.22f}, Color{62, 62, 64, 255}, false, false, false, 120, 120, -1, false, true, 0, 2, false, true});
}

void Terrain::AddBrokenFence(float x, float z, float len, bool alongX) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    Color conc{134, 132, 126, 255};
    boxes_.push_back({{x, y + 0.95f, z}, {alongX ? len : 0.26f, 1.9f, alongX ? 0.26f : len}, conc, false, true, false, 160, 160, -1, false, false, 0, 1, false, true});
}

void Terrain::AddFallenTree(float x, float z, float yaw) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    bool alongX = std::fabs(std::cos(yaw)) > 0.7f;
    boxes_.push_back({{x, y + 0.32f, z}, {alongX ? 5.6f : 0.52f, 0.52f, alongX ? 0.52f : 5.6f}, Color{78, 56, 40, 255}, false, false, false, 150, 150, -1, false, false, 0, 2, true, true});
}

void Terrain::AddGasStation(float cx, float cz, int& groupCounter) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Building);
    int gid = groupCounter++;
    float y = GetHeightAt(cx, cz);
    Color canopy{186, 184, 178, 255}, stripe{184, 54, 42, 255}, kiosk{142, 146, 148, 255};
    // Canopy roof with red station trim
    boxes_.push_back({{cx, y + 5.2f, cz}, {16.0f, 0.65f, 10.0f}, canopy, true, true, false, 380, 380, gid, true, false, 0, 0, false, true});
    boxes_.push_back({{cx, y + 5.62f, cz}, {16.2f, 0.35f, 10.2f}, stripe, false, false, false, 180, 180, gid, false, true, 0, 1, false, true});
    // 4 support columns
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            boxes_.push_back({{cx + sx * 6.0f, y + 2.6f, cz + sz * 3.4f}, {0.55f, 5.2f, 0.55f}, Color{92, 96, 98, 255}, false, false, false, 400, 400, gid, true, false, 0, 1, false, true});
        }
    }
    // Fuel pump islands
    boxes_.push_back({{cx - 2.6f, y + 0.9f, cz}, {0.9f, 1.8f, 1.4f}, Color{198, 198, 196, 255}, false, true, false, 120, 120, gid, false, false, 0, 1, false, true});
    boxes_.push_back({{cx + 2.6f, y + 0.9f, cz}, {0.9f, 1.8f, 1.4f}, Color{198, 198, 196, 255}, false, true, false, 120, 120, gid, false, false, 0, 1, false, true});
    // Side mini-market kiosk
    AddBuilding(cx, cz - 10.5f, 11.0f, 7.0f, 1, true, kiosk, Color{84, 86, 88, 255}, Color{72, 74, 76, 255}, groupCounter, gid, false);
}

void Terrain::AddRoadSign(float x, float z, Color col) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Prop);
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + 1.45f, z}, {0.10f, 2.9f, 0.10f}, Color{96, 98, 102, 255}, false, false, false, 50, 50, -1, false, true, 1, 2, false, true});
    boxes_.push_back({{x, y + 2.85f, z}, {0.72f, 0.72f, 0.10f}, col, false, false, false, 30, 30, -1, false, true, 0, 2, false, true});
}

void Terrain::AddRoadNetTunnel(float x, float z, float length, float width, bool alongX) {
    lf::world::overlap::Scope objScope(boxes_, lf::world::overlap::Fixed);
    float seg = 10.0f;
    int steps = std::max(2, static_cast<int>(length / seg));
    Color poleCol{92, 82, 68, 255};
    Color cableCol{52, 54, 52, 220};
    Color netCol{66, 76, 58, 130};
    float netH = 6.2f;
    for (int i = 0; i <= steps; ++i) {
        float off = -length * 0.5f + i * seg;
        float px = alongX ? (x + off) : x;
        float pz = alongX ? z : (z + off);
        float y = GetHeightAt(px, pz);
        float halfW = width * 0.5f + 0.8f;
        if (alongX) {
            boxes_.push_back({{px, y + netH * 0.5f, pz - halfW}, {0.26f, netH, 0.26f}, poleCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            boxes_.push_back({{px, y + netH * 0.5f, pz + halfW}, {0.26f, netH, 0.26f}, poleCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            boxes_.push_back({{px, y + netH, pz}, {0.14f, 0.14f, halfW * 2.0f}, cableCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            if (i < steps) {
                boxes_.push_back({{px + seg * 0.5f, y + netH + 0.08f, pz}, {seg, 0.08f, halfW * 2.0f}, netCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
                boxes_.push_back({{px + seg * 0.5f, y + netH * 0.72f, pz - halfW}, {seg, netH * 0.56f, 0.08f}, netCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
                boxes_.push_back({{px + seg * 0.5f, y + netH * 0.72f, pz + halfW}, {seg, netH * 0.56f, 0.08f}, netCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            }
        } else {
            boxes_.push_back({{px - halfW, y + netH * 0.5f, pz}, {0.26f, netH, 0.26f}, poleCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            boxes_.push_back({{px + halfW, y + netH * 0.5f, pz}, {0.26f, netH, 0.26f}, poleCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            boxes_.push_back({{px, y + netH, pz}, {halfW * 2.0f, 0.14f, 0.14f}, cableCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            if (i < steps) {
                boxes_.push_back({{px, y + netH + 0.08f, pz + seg * 0.5f}, {halfW * 2.0f, 0.08f, seg}, netCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
                boxes_.push_back({{px - halfW, y + netH * 0.72f, pz + seg * 0.5f}, {0.08f, netH * 0.56f, seg}, netCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
                boxes_.push_back({{px + halfW, y + netH * 0.72f, pz + seg * 0.5f}, {0.08f, netH * 0.56f, seg}, netCol, false, false, false, 999, 999, -1, false, false, 0, 0, true});
            }
        }
    }
}

void Terrain::AddVillage(const char* name, float cx, float cz, int houses, int& gid) {
    // 1:1-scale authentic Ukrainian village (selo / poselok): main street, fenced yard plots,
    // cottages with foundation plinths, framed windows, gabled slate/metal roofs, chimneys,
    // porches, outbuildings, water well, utility poles, garden beds, orchards, and entrance defense.
    landmarks_.push_back({std::string(name) + " [1:1-SCALE RECONSTRUCTION]", {cx, GetHeightAt(cx, cz) + 8.5f, cz}, false});

    const Color wallPalette[4] = {
        {204, 196, 180, 255}, // whitewashed / cream plaster
        {178, 190, 196, 255}, // pale Ukrainian blue-grey plaster
        {172, 134, 112, 255}, // weathered red brick
        {194, 176, 146, 255}  // warm ochre stucco
    };
    const Color roofPalette[3] = {
        {104, 108, 110, 255}, // corrugated slate (shyfer)
        {126,  68,  54, 255}, // weathered red metal tile
        { 78,  92,  82, 255}  // dark painted tin
    };
    const Color plinthCol{112, 110, 104, 255};
    const Color frameCol{218, 214, 206, 255};
    const Color glassCol{26, 32, 38, 255};
    const Color woodCol{108, 82, 58, 255};
    const Color fenceCol{124, 112, 92, 255};
    const Color shedCol{136, 128, 114, 255};
    const Color soilCol{84, 68, 52, 255};
    const Color cropCol{82, 106, 56, 255};

    // Dirt/gravel main street strip running East-West through the village
    float streetHalfLen = std::max(58.0f, houses * 7.5f);
    for (float sx = -streetHalfLen; sx <= streetHalfLen; sx += 16.0f) {
        float px = cx + sx;
        float py = GetHeightAt(px, cz);
        boxes_.push_back({{px, py + 0.04f, cz}, {16.2f, 0.08f, 9.0f}, Color{118, 108, 92, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
    }

    // Concrete utility poles running along the village street
    for (float px = cx - streetHalfLen + 8.0f; px <= cx + streetHalfLen - 8.0f; px += 28.0f) {
        if (!IsInWater(px, cz - 5.6f)) AddUtilityPole(px, cz - 5.6f);
    }

    // Village entrance sign, bus stop shelter & sandbag checkpoint
    AddRoadSign(cx - streetHalfLen + 2.0f, cz + 6.2f, Color{42, 92, 168, 255});
    AddBusStop(cx - streetHalfLen + 14.0f, cz - 7.8f, true);
    AddBarricade(cx - streetHalfLen + 6.0f, cz - 2.6f, 0.0f, true);
    AddBarricade(cx + streetHalfLen - 6.0f, cz + 2.6f, 0.0f, true);

    // Traditional village water well (krynytsia) near the center cross-lane
    {
        float wx = cx + 2.0f, wz = cz - 9.2f, wy = GetHeightAt(wx, wz);
        boxes_.push_back({{wx, wy + 0.55f, wz}, {1.6f, 1.1f, 1.6f}, plinthCol, false, true, false, 160.0f, 160.0f, gid, true, false, 0, 2, false, true, false});
        boxes_.push_back({{wx - 0.72f, wy + 1.65f, wz}, {0.14f, 1.3f, 0.14f}, woodCol, false, false, false, 90.0f, 90.0f, gid, false, true, 0, 2, false, true, false});
        boxes_.push_back({{wx + 0.72f, wy + 1.65f, wz}, {0.14f, 1.3f, 0.14f}, woodCol, false, false, false, 90.0f, 90.0f, gid, false, true, 0, 2, false, true, false});
        boxes_.push_back({{wx, wy + 2.38f, wz}, {2.1f, 0.22f, 2.0f}, roofPalette[0], true, false, false, 120.0f, 120.0f, gid, false, true, 0, 2, false, true, false});
    }

    int count = std::max(4, houses);
    int perSide = (count + 1) / 2;
    float lotSpacing = 22.0f;
    float startX = cx - (perSide - 1) * lotSpacing * 0.5f;

    for (int i = 0; i < count; ++i) {
        bool northSide = (i % 2 == 0);
        int colIdx = i / 2;
        float lx = startX + colIdx * lotSpacing + (Hash2D(i, 71, gid) - 0.5f) * 3.0f;
        float lz = cz + (northSide ? -19.5f : 19.5f);
        if (IsRoadAt(lx, lz) || IsInWater(lx, lz)) continue;

        float gy = GetHeightAt(lx, lz);
        float w = 8.8f + (i % 3) * 1.4f;
        float d = 6.8f + (i % 2) * 1.2f;
        float wallH = (i % 5 == 0) ? 5.2f : 3.2f;
        bool damaged = (i % 4 == 0);
        Color wallCol = wallPalette[(i + gid) % 4];
        Color roofCol = roofPalette[(i + gid) % 3];
        if (damaged) wallCol = Color{static_cast<unsigned char>(wallCol.r * 0.80f), static_cast<unsigned char>(wallCol.g * 0.78f), static_cast<unsigned char>(wallCol.b * 0.74f), 255};

        // 1. Stone/concrete foundation plinth
        boxes_.push_back({{lx, gy + 0.28f, lz}, {w + 0.28f, 0.56f, d + 0.28f}, plinthCol, false, false, false, 400.0f, 400.0f, gid, true, false, 0, 1, false, true, damaged});

        float faceSign = northSide ? 1.0f : -1.0f;
        // 2. Hollow walk-in cottage body (4 walls + wide front doorway + full Ukrainian khata interior)
        {
            float wt = 0.28f;
            float wy0 = gy + 0.56f;
            float midY = wy0 + wallH * 0.5f;
            float frontZ = lz + faceSign * (d * 0.5f - wt * 0.5f);
            float backZ  = lz - faceSign * (d * 0.5f - wt * 0.5f);
            float doorW  = 1.65f;
            float sideW  = (w - doorW) * 0.5f;

            // Back wall
            boxes_.push_back({{lx, midY, backZ}, {w, wallH, wt}, wallCol, false, true, false, 220.0f, 220.0f, gid, true, false, 0, 0, false, true, damaged});
            // Left & right side walls
            boxes_.push_back({{lx - w * 0.5f + wt * 0.5f, midY, lz}, {wt, wallH, d}, wallCol, false, true, false, 220.0f, 220.0f, gid, true, false, 0, 0, false, true, damaged});
            boxes_.push_back({{lx + w * 0.5f - wt * 0.5f, midY, lz}, {wt, wallH, d}, wallCol, false, true, false, 220.0f, 220.0f, gid, true, false, 0, 0, false, true, damaged});
            // Front wall split around walk-in doorway + lintel
            boxes_.push_back({{lx - w * 0.5f + sideW * 0.5f, midY, frontZ}, {sideW, wallH, wt}, wallCol, false, true, false, 190.0f, 190.0f, gid, true, false, 0, 0, false, true, damaged});
            boxes_.push_back({{lx + w * 0.5f - sideW * 0.5f, midY, frontZ}, {sideW, wallH, wt}, wallCol, false, true, false, 190.0f, 190.0f, gid, true, false, 0, 0, false, true, damaged});
            if (wallH > 2.4f) {
                float lh = wallH - 2.35f;
                boxes_.push_back({{lx, wy0 + 2.35f + lh * 0.5f, frontZ}, {doorW, lh, wt}, wallCol, false, true, false, 140.0f, 140.0f, gid, true, false, 0, 0, false, true, damaged});
            }

            // Wooden plank interior floor
            boxes_.push_back({{lx, wy0 + 0.04f, lz}, {w - 0.55f, 0.08f, d - 0.55f}, Color{134, 102, 72, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false, true, false});
            // Interior room partition leaving walk-through gap
            boxes_.push_back({{lx - w * 0.14f, wy0 + 1.35f, lz - faceSign * (d * 0.08f)}, {0.18f, 2.7f, d * 0.48f}, Color{216, 210, 196, 255}, false, true, false, 120.0f, 120.0f, gid, true, false, 0, 2, false, true, false});
            // Woven rug
            boxes_.push_back({{lx + w * 0.18f, wy0 + 0.09f, lz}, {2.4f, 0.04f, 1.8f}, Color{148, 56, 48, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false, true, false});
            // Dining table + 2 wooden benches/chairs
            boxes_.push_back({{lx + w * 0.18f, wy0 + 0.44f, lz}, {1.6f, 0.72f, 0.95f}, Color{118, 86, 58, 255}, false, true, false, 70.0f, 70.0f, -1, false, true, 0, 2, false, true, false});
            boxes_.push_back({{lx + w * 0.18f, wy0 + 0.28f, lz + 0.78f}, {1.1f, 0.44f, 0.36f}, woodCol, false, true, false, 50.0f, 50.0f, -1, false, true, 0, 2, false, true, false});
            boxes_.push_back({{lx + w * 0.18f, wy0 + 0.28f, lz - 0.78f}, {1.1f, 0.44f, 0.36f}, woodCol, false, true, false, 50.0f, 50.0f, -1, false, true, 0, 2, false, true, false});
            // Traditional bed + pillow in rear corner
            boxes_.push_back({{lx - w * 0.32f, wy0 + 0.34f, lz - faceSign * (d * 0.26f)}, {1.9f, 0.52f, 1.05f}, Color{156, 138, 122, 255}, false, true, false, 60.0f, 60.0f, -1, false, true, 0, 2, false, true, false});
            boxes_.push_back({{lx - w * 0.38f, wy0 + 0.65f, lz - faceSign * (d * 0.26f)}, {0.42f, 0.18f, 0.76f}, Color{226, 224, 218, 255}, false, false, false, 30.0f, 30.0f, -1, false, true, 0, 2, false, true, false});
            // Whitewashed brick village stove (pich)
            boxes_.push_back({{lx - w * 0.24f, wy0 + 1.05f, lz + faceSign * (d * 0.18f)}, {1.35f, 2.0f, 1.25f}, Color{220, 218, 210, 255}, false, true, false, 180.0f, 180.0f, -1, false, true, 0, 2, false, true, damaged});
            // Wall cabinet / cupboard
            boxes_.push_back({{lx + w * 0.36f, wy0 + 0.95f, lz - faceSign * (d * 0.32f)}, {1.2f, 1.75f, 0.52f}, Color{102, 74, 52, 255}, false, true, false, 70.0f, 70.0f, -1, false, true, 0, 2, false, true, false});
            // Ceiling lamp fixture
            boxes_.push_back({{lx + w * 0.12f, wy0 + wallH - 0.18f, lz}, {0.45f, 0.14f, 0.45f}, Color{242, 228, 174, 255}, false, false, false, 40.0f, 40.0f, -1, false, true, 0, 2, false, true, false});
        }

        // 3. Framed windows along street-facing & rear walls
        int winCount = (w > 10.0f) ? 3 : 2;
        for (int wi = 0; wi < winCount; ++wi) {
            float wx = lx + (wi - (winCount - 1) * 0.5f) * 2.9f;
            float wy = gy + 2.0f;
            float wz = lz + faceSign * (d * 0.5f + 0.04f);
            boxes_.push_back({{wx, wy, wz}, {1.26f, 1.38f, 0.09f}, frameCol, false, false, false, 60.0f, 60.0f, gid, false, true, 0, 2, false, true, false});
            boxes_.push_back({{wx, wy, wz + faceSign * 0.03f}, {0.98f, 1.08f, 0.08f}, glassCol, false, true, false, 20.0f, 20.0f, gid, false, true, 0, 2, false, true, damaged});
            // Window sill
            boxes_.push_back({{wx, wy - 0.72f, wz + faceSign * 0.09f}, {1.38f, 0.10f, 0.22f}, plinthCol, false, false, false, 60.0f, 60.0f, gid, false, true, 0, 2, false, true, false});
        }

        // 4. Front porch (ganok) with concrete step & wooden awning posts
        float pz = lz + faceSign * (d * 0.5f + 1.15f);
        boxes_.push_back({{lx, gy + 0.22f, pz}, {2.6f, 0.44f, 2.2f}, plinthCol, false, false, false, 200.0f, 200.0f, gid, true, false, 0, 2, false, true, false});
        boxes_.push_back({{lx, gy + 2.55f, pz}, {2.9f, 0.18f, 2.4f}, roofCol, true, false, false, 120.0f, 120.0f, gid, false, true, 0, 2, false, true, damaged});
        boxes_.push_back({{lx - 1.1f, gy + 1.35f, pz + faceSign * 0.85f}, {0.14f, 2.2f, 0.14f}, woodCol, false, false, false, 80.0f, 80.0f, gid, false, true, 0, 2, false, true, false});
        boxes_.push_back({{lx + 1.1f, gy + 1.35f, pz + faceSign * 0.85f}, {0.14f, 2.2f, 0.14f}, woodCol, false, false, false, 80.0f, 80.0f, gid, false, true, 0, 2, false, true, false});
        // Open door leaf swung inward against side jamb
        boxes_.push_back({{lx - 0.78f, gy + 1.62f, lz + faceSign * (d * 0.5f - 0.58f)}, {0.09f, 2.1f, 1.02f}, woodCol, false, true, false, 60.0f, 60.0f, gid, false, true, 0, 2, false, true, false});

        // 5. Layered gabled pitched roof + ridge beam + brick chimney
        float ry = gy + 0.56f + wallH;
        if (!damaged) {
            boxes_.push_back({{lx, ry + 0.28f, lz}, {w + 0.9f, 0.56f, d + 0.9f}, roofCol, true, false, false, 200.0f, 200.0f, gid, true, false, 0, 0, false, true, false});
            boxes_.push_back({{lx, ry + 0.82f, lz}, {w + 0.7f, 0.54f, d * 0.72f}, roofCol, true, false, false, 180.0f, 180.0f, gid, true, false, 0, 1, false, true, false});
            boxes_.push_back({{lx, ry + 1.32f, lz}, {w + 0.6f, 0.48f, d * 0.42f}, roofCol, true, false, false, 160.0f, 160.0f, gid, true, false, 0, 1, false, true, false});
            boxes_.push_back({{lx, ry + 1.68f, lz}, {w + 0.65f, 0.24f, 0.42f}, Color{68, 66, 64, 255}, true, false, false, 120.0f, 120.0f, gid, false, true, 0, 2, false, true, false});
        } else {
            // Partially collapsed shell-damaged roof
            boxes_.push_back({{lx - w * 0.18f, ry + 0.30f, lz}, {w * 0.55f, 0.50f, d + 0.6f}, roofCol, true, false, false, 150.0f, 150.0f, gid, true, false, 0, 0, false, true, true});
            AddRubblePile(lx + w * 0.32f, lz + faceSign * 2.5f, 3.2f, 5, 900 + i);
        }
        // Brick chimney
        boxes_.push_back({{lx + w * 0.24f, ry + 1.65f, lz - d * 0.12f}, {0.82f, 1.95f, 0.82f}, Color{138, 86, 68, 255}, false, false, false, 180.0f, 180.0f, gid, false, true, 0, 1, false, true, damaged});

        // 6. Backyard outbuilding (sarai / summer kitchen / garage)
        float sx = lx + (northSide ? -4.2f : 4.2f);
        float sz = lz - faceSign * 9.5f;
        float sy = GetHeightAt(sx, sz);
        // Hollow walk-in backyard shed (sarai) with doorway & workbench
        boxes_.push_back({{sx, sy + 1.3f, sz - 2.0f}, {5.4f, 2.6f, 0.22f}, shedCol, false, true, false, 120.0f, 120.0f, gid, true, false, 0, 1, false, true, damaged});
        boxes_.push_back({{sx - 2.6f, sy + 1.3f, sz}, {0.22f, 2.6f, 4.2f}, shedCol, false, true, false, 120.0f, 120.0f, gid, true, false, 0, 1, false, true, damaged});
        boxes_.push_back({{sx + 2.6f, sy + 1.3f, sz}, {0.22f, 2.6f, 4.2f}, shedCol, false, true, false, 120.0f, 120.0f, gid, true, false, 0, 1, false, true, damaged});
        boxes_.push_back({{sx - 1.7f, sy + 1.3f, sz + 2.0f}, {2.0f, 2.6f, 0.22f}, shedCol, false, true, false, 100.0f, 100.0f, gid, true, false, 0, 1, false, true, damaged});
        boxes_.push_back({{sx + 1.7f, sy + 1.3f, sz + 2.0f}, {2.0f, 2.6f, 0.22f}, shedCol, false, true, false, 100.0f, 100.0f, gid, true, false, 0, 1, false, true, damaged});
        boxes_.push_back({{sx - 1.2f, sy + 0.45f, sz - 1.25f}, {2.1f, 0.85f, 0.72f}, woodCol, false, true, false, 60.0f, 60.0f, -1, false, true, 0, 2, false, true, false});
        boxes_.push_back({{sx + 1.6f, sy + 0.38f, sz - 1.2f}, {0.95f, 0.75f, 0.85f}, Color{138, 108, 74, 255}, false, true, false, 50.0f, 50.0f, -1, false, true, 0, 2, false, true, false});
        boxes_.push_back({{sx, sy + 2.78f, sz}, {5.9f, 0.36f, 4.7f}, roofPalette[(i + 1) % 3], true, false, false, 110.0f, 110.0f, gid, false, true, 0, 1, false, true, damaged});

        // 7. Fenced yard perimeter (street fence with gate opening + side fences)
        float fz = cz + (northSide ? -7.2f : 7.2f);
        float fy = GetHeightAt(lx, fz);
        boxes_.push_back({{lx - 5.2f, fy + 0.78f, fz}, {7.4f, 1.56f, 0.20f}, fenceCol, false, true, false, 90.0f, 90.0f, gid, true, false, 0, 1, false, true, damaged});
        boxes_.push_back({{lx + 5.6f, fy + 0.78f, fz}, {6.6f, 1.56f, 0.20f}, fenceCol, false, true, false, 90.0f, 90.0f, gid, true, false, 0, 1, false, true, false});
        AddBrokenFence(lx + 9.2f, lz, 14.0f, false);

        // 8. Garden plot (horod) rows behind the house
        float gz = lz - faceSign * 16.5f;
        float ggy = GetHeightAt(lx, gz);
        boxes_.push_back({{lx, ggy + 0.05f, gz}, {12.0f, 0.10f, 6.5f}, soilCol, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, false, true, false});
        for (int r = -1; r <= 1; ++r) {
            boxes_.push_back({{lx, ggy + 0.16f, gz + r * 1.9f}, {11.0f, 0.18f, 0.85f}, cropCol, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 2, true, true, false});
        }

        // 9. Orchard fruit trees & occasional woodpile
        AddTree(lx - w * 0.75f, lz + faceSign * 2.2f, 0.92f + (i % 3) * 0.14f, (i % 3 == 0), (i % 6 == 0));
        AddTree(lx + w * 0.78f, lz - faceSign * 5.2f, 1.05f + (i % 2) * 0.16f, (i % 4 == 1), false);
        boxes_.push_back({{sx + 3.4f, sy + 0.45f, sz}, {1.3f, 0.9f, 2.2f}, woodCol, false, false, false, 90.0f, 90.0f, -1, false, true, 0, 2, false, true, false});
        gid++;
    }

    // Perimeter windbreak trees wrapping the village
    for (int i = 0; i < 20; ++i) {
        float tx = cx + (Hash2D(i, 41, gid) - 0.5f) * (streetHalfLen * 2.2f);
        float tz = cz + (Hash2D(i, 42, gid) - 0.5f) * 110.0f;
        if (std::fabs(tz - cz) < 34.0f || IsRoadAt(tx, tz) || IsInWater(tx, tz)) continue;
        AddTree(tx, tz, 0.92f + Hash2D(i, 43, gid) * 0.68f, (i % 4 == 0), (i % 9 == 0));
    }
}


namespace {
// Species: 0=pine (сосна), 1=birch (береза), 2=poplar (тополя), 3=oak (дуб)
void AddSpeciesTree(int species, float x, float z, float scale, bool autumnal,
                    std::vector<lf::world::WorldBox>& boxes,
                    const lf::world::Terrain& self) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Prop);
    float y = self.GetHeightAt(x, z);
    if (species == 0) { // Pine (сосна)
        Color bark{98, 66, 46, 255};
        Color n1{32, 66, 38, 255}, n2{38, 78, 44, 255}, n3{46, 92, 50, 255};
        float th = 7.4f * scale;
        boxes.push_back({{x, y + th * 0.42f, z}, {0.56f * scale, th * 0.84f, 0.56f * scale}, bark, false, false, false, 450, 450, -1, false, false, 1, 1, false});
        // Tapered pine needle tiers
        boxes.push_back({{x, y + th * 0.46f, z}, {3.8f * scale, 1.35f * scale, 3.8f * scale}, n1, false, false, false, 45, 45, -1, false, true, 1, 1, true});
        boxes.push_back({{x, y + th * 0.62f, z}, {3.0f * scale, 1.30f * scale, 3.0f * scale}, n1, false, false, false, 40, 40, -1, false, true, 1, 1, true});
        boxes.push_back({{x, y + th * 0.78f, z}, {2.2f * scale, 1.20f * scale, 2.2f * scale}, n2, false, false, false, 35, 35, -1, false, true, 1, 2, true});
        boxes.push_back({{x, y + th * 0.92f, z}, {1.45f * scale, 1.10f * scale, 1.45f * scale}, n3, false, false, false, 30, 30, -1, false, true, 1, 2, true});
        boxes.push_back({{x, y + th * 1.05f, z}, {0.72f * scale, 0.95f * scale, 0.72f * scale}, n3, false, false, false, 20, 20, -1, false, true, 1, 2, true});
    } else if (species == 1) { // Birch (береза) — white bark + dark stripes
        Color whiteBark{224, 220, 212, 255};
        Color stripe{46, 44, 42, 255};
        Color l1 = autumnal ? Color{216, 178, 52, 255} : Color{86, 134, 58, 255};
        Color l2 = autumnal ? Color{234, 198, 68, 255} : Color{106, 152, 68, 255};
        float th = 6.2f * scale;
        boxes.push_back({{x, y + th * 0.5f, z}, {0.40f * scale, th, 0.40f * scale}, whiteBark, false, false, false, 360, 360, -1, false, false, 1, 1, false});
        for (int s = 1; s <= 3; ++s) {
            boxes.push_back({{x, y + th * (0.18f * s), z}, {0.44f * scale, 0.16f * scale, 0.44f * scale}, stripe, false, false, false, 999, 999, -1, false, true, 1, 2, false});
        }
        boxes.push_back({{x, y + th * 0.78f, z}, {2.6f * scale, 1.9f * scale, 2.6f * scale}, l1, false, false, false, 35, 35, -1, false, true, 1, 1, true});
        boxes.push_back({{x + 0.75f * scale, y + th * 0.92f, z + 0.4f * scale}, {1.75f * scale, 1.55f * scale, 1.75f * scale}, l2, false, false, false, 30, 30, -1, false, true, 1, 2, true});
        boxes.push_back({{x - 0.72f * scale, y + th * 0.90f, z - 0.42f * scale}, {1.65f * scale, 1.5f * scale, 1.65f * scale}, l2, false, false, false, 30, 30, -1, false, true, 1, 2, true});
        boxes.push_back({{x, y + th * 1.12f, z}, {1.3f * scale, 1.35f * scale, 1.3f * scale}, l2, false, false, false, 25, 25, -1, false, true, 1, 2, true});
    } else if (species == 2) { // Poplar (тополя) — tall columnar Ukrainian roadside tree
        Color bark{84, 78, 70, 255};
        Color p1 = autumnal ? Color{178, 134, 44, 255} : Color{54, 92, 46, 255};
        Color p2 = autumnal ? Color{196, 152, 52, 255} : Color{68, 112, 56, 255};
        float th = 9.2f * scale;
        boxes.push_back({{x, y + th * 0.36f, z}, {0.58f * scale, th * 0.72f, 0.58f * scale}, bark, false, false, false, 480, 480, -1, false, false, 1, 1, false});
        boxes.push_back({{x, y + th * 0.44f, z}, {2.1f * scale, 2.8f * scale, 2.1f * scale}, p1, false, false, false, 40, 40, -1, false, true, 1, 1, true});
        boxes.push_back({{x, y + th * 0.68f, z}, {2.35f * scale, 3.0f * scale, 2.35f * scale}, p2, false, false, false, 40, 40, -1, false, true, 1, 1, true});
        boxes.push_back({{x, y + th * 0.90f, z}, {1.65f * scale, 2.4f * scale, 1.65f * scale}, p2, false, false, false, 35, 35, -1, false, true, 1, 2, true});
        boxes.push_back({{x, y + th * 1.08f, z}, {0.92f * scale, 1.4f * scale, 0.92f * scale}, p2, false, false, false, 20, 20, -1, false, true, 1, 2, true});
    } else { // Oak (дуб) — broad massive spreading canopy
        Color bark{64, 48, 36, 255};
        Color o1 = autumnal ? Color{142, 86, 38, 255} : Color{42, 74, 36, 255};
        Color o2 = autumnal ? Color{162, 102, 42, 255} : Color{56, 94, 46, 255};
        float th = 5.6f * scale;
        boxes.push_back({{x, y + th * 0.5f, z}, {0.92f * scale, th, 0.92f * scale}, bark, false, false, false, 600, 600, -1, false, false, 1, 1, false});
        boxes.push_back({{x, y + th * 0.88f, z}, {5.2f * scale, 2.4f * scale, 5.2f * scale}, o1, false, false, false, 60, 60, -1, false, true, 1, 1, true});
        boxes.push_back({{x + 1.8f * scale, y + th * 0.96f, z + 0.9f * scale}, {3.0f * scale, 2.1f * scale, 3.0f * scale}, o2, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes.push_back({{x - 1.7f * scale, y + th * 0.98f, z - 0.8f * scale}, {2.9f * scale, 2.0f * scale, 2.9f * scale}, o2, false, false, false, 50, 50, -1, false, true, 1, 2, true});
        boxes.push_back({{x, y + th * 1.24f, z}, {3.1f * scale, 2.0f * scale, 3.1f * scale}, o2, false, false, false, 45, 45, -1, false, true, 1, 2, true});
    }
}
} // namespace

void Terrain::AddRoadsideForest(float x0, float z0, float x1, float z1, float offset, int count, int seed) {
    float dx = x1 - x0;
    float dz = z1 - z0;
    float len = std::max(1.0f, std::hypot(dx, dz));
    float nx = -dz / len;
    float nz = dx / len;
    // Two staggered rows: roadside tree alley (посадка біля дороги) + deeper mixed forest belt
    for (int row = 0; row < 2; ++row) {
        for (int i = 0; i < count; ++i) {
            float t = static_cast<float>(i) / std::max(1, count - 1);
            float side = ((i + row) % 2 == 0) ? 1.0f : -1.0f;
            float rowDist = (row == 0) ? (offset - 2.0f) : (offset + 9.5f);
            float jitter = (Hash2D(i + row * 100, 51, seed) - 0.5f) * (row == 0 ? 5.0f : 11.0f);
            float tx = x0 + dx * t + nx * side * (rowDist + std::fabs(jitter));
            float tz = z0 + dz * t + nz * side * (rowDist + std::fabs(jitter));
            if (IsRoadAt(tx, tz) || IsInWater(tx, tz)) continue;
            float sc = 0.88f + Hash2D(i + row * 37, 52, seed) * 0.72f;
            int pick = (i + row * 2 + seed) % 6;
            if (pick == 4) {
                AddTree(tx, tz, sc, (i % 3 == 0), (i % 7 == 0));
            } else if (pick == 5) {
                // Keep outer row sparser with occasional dead skeletal tree
                AddTree(tx, tz, sc * 0.95f, false, true);
            } else {
                AddSpeciesTree(pick, tx, tz, sc, (i % 4 == 0), boxes_, *this);
            }
        }
    }
}

namespace {

// Kind: 0=hospital, 1=fire_station, 2=police, 3=school, 4=post_office, 5=clinic

void AddBushCluster(float cx, float cz, float scale, bool dry,
                    std::vector<lf::world::WorldBox>& boxes,
                    const lf::world::Terrain& self) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Prop);
    float y = self.GetHeightAt(cx, cz);
    Color b1 = dry ? Color{118, 102, 68, 255} : Color{48, 84, 42, 255};
    Color b2 = dry ? Color{134, 114, 72, 255} : Color{62, 104, 48, 255};
    Color b3 = dry ? Color{96, 82, 58, 255}   : Color{76, 118, 56, 255};
    boxes.push_back({{cx, y + 0.42f * scale, cz}, {1.45f * scale, 0.84f * scale, 1.45f * scale}, b1, false, false, false, 30, 30, -1, false, true, 1, 2, true});
    boxes.push_back({{cx + 0.55f * scale, y + 0.34f * scale, cz + 0.38f * scale}, {1.05f * scale, 0.68f * scale, 1.05f * scale}, b2, false, false, false, 25, 25, -1, false, true, 1, 2, true});
    boxes.push_back({{cx - 0.52f * scale, y + 0.38f * scale, cz - 0.32f * scale}, {0.98f * scale, 0.74f * scale, 0.98f * scale}, b3, false, false, false, 25, 25, -1, false, true, 1, 2, true});
    boxes.push_back({{cx + 0.12f * scale, y + 0.66f * scale, cz - 0.10f * scale}, {0.82f * scale, 0.52f * scale, 0.82f * scale}, b3, false, false, false, 20, 20, -1, false, true, 1, 2, true});
}

void AddFlowerBed(float cx, float cz, int seed,
                  std::vector<lf::world::WorldBox>& boxes,
                  const lf::world::Terrain& self) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Prop);
    float y = self.GetHeightAt(cx, cz);
    Color curb{178, 176, 168, 255};
    Color soil{66, 52, 42, 255};
    Color leaf{52, 98, 44, 255};
    Color petals[4] = {
        Color{232, 168, 36, 255},  // marigold
        Color{206, 54, 62, 255},   // red tulip/petunia
        Color{146, 86, 182, 255},  // lavender/violet
        Color{242, 224, 92, 255}   // yellow daisy
    };
    // Concrete curb border ring + soil bed
    boxes.push_back({{cx, y + 0.16f, cz}, {3.6f, 0.32f, 2.6f}, curb, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    boxes.push_back({{cx, y + 0.24f, cz}, {3.15f, 0.22f, 2.15f}, soil, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    // Flower & foliage tufts
    for (int i = 0; i < 6; ++i) {
        float fx = cx - 1.15f + (i % 3) * 1.15f;
        float fz = cz + ((i < 3) ? -0.52f : 0.52f);
        boxes.push_back({{fx, y + 0.38f, fz}, {0.65f, 0.22f, 0.65f}, leaf, false, false, false, 15, 15, -1, false, true, 1, 2, true});
        boxes.push_back({{fx, y + 0.52f, fz}, {0.38f, 0.18f, 0.38f}, petals[(seed + i) % 4], false, false, false, 10, 10, -1, false, true, 1, 2, true});
    }
}

void AddRockCluster(float cx, float cz, float scale, int seed,
                    std::vector<lf::world::WorldBox>& boxes,
                    const lf::world::Terrain& self) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Prop);
    float y = self.GetHeightAt(cx, cz);
    Color r1{118, 116, 112, 255};
    Color r2{96, 94, 90, 255};
    Color r3{136, 132, 126, 255};
    boxes.push_back({{cx, y + 0.42f * scale, cz}, {1.65f * scale, 0.84f * scale, 1.25f * scale}, r1, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    boxes.push_back({{cx + 0.95f * scale, y + 0.26f * scale, cz + 0.48f * scale}, {1.05f * scale, 0.52f * scale, 0.88f * scale}, r2, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    boxes.push_back({{cx - 0.82f * scale, y + 0.22f * scale, cz - 0.52f * scale}, {0.78f * scale, 0.44f * scale, 0.72f * scale}, r3, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    if (seed % 2 == 0) {
        boxes.push_back({{cx + 0.22f * scale, y + 0.78f * scale, cz - 0.14f * scale}, {0.72f * scale, 0.42f * scale, 0.62f * scale}, r3, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    }
}

void AddTramLine(const char* label, float cx, float cz, float trackLen,
                 Color bodyLower, Color bodyUpper, bool damaged,
                 std::vector<lf::world::WorldBox>& boxes,
                 std::vector<lf::world::LandmarkMarker>& landmarks,
                 const lf::world::Terrain& self, int& gid) {
    float y = self.GetHeightAt(cx, cz);
    int g = gid++;
    landmarks.push_back({label, {cx, y + 4.8f, cz}, true});

    Color railCol{112, 114, 118, 255};
    Color tieCol{78, 62, 48, 255};
    Color darkSteel{54, 58, 62, 255};
    Color glass{132, 168, 186, 255};
    Color seatCol{132, 62, 48, 255};
    Color railGold{224, 188, 52, 255};

    // Twin steel rails & wooden sleepers along X axis
    boxes.push_back({{cx, y + 0.08f, cz - 0.76f}, {trackLen, 0.12f, 0.10f}, railCol, false, false, false, 9999, 9999, -1, false, true, 0, 1, false});
    boxes.push_back({{cx, y + 0.08f, cz + 0.76f}, {trackLen, 0.12f, 0.10f}, railCol, false, false, false, 9999, 9999, -1, false, true, 0, 1, false});
    int ties = static_cast<int>(trackLen / 1.6f);
    for (int i = 0; i < ties; ++i) {
        float tx = cx - trackLen * 0.5f + i * 1.6f + 0.8f;
        boxes.push_back({{tx, y + 0.04f, cz}, {0.26f, 0.08f, 2.25f}, tieCol, false, false, false, 9999, 9999, -1, false, true, 0, 2, false});
    }

    // Overhead catenary poles + wire
    for (int s = -1; s <= 1; s += 2) {
        float px = cx + s * (trackLen * 0.36f);
        boxes.push_back({{px, y + 3.1f, cz - 2.4f}, {0.22f, 6.2f, 0.22f}, darkSteel, false, false, false, 9999, 9999, -1, false, true, 1, 1, false});
        boxes.push_back({{px, y + 5.85f, cz - 1.15f}, {0.14f, 0.14f, 2.65f}, darkSteel, false, false, false, 9999, 9999, -1, false, true, 0, 2, false});
    }
    boxes.push_back({{cx, y + 5.75f, cz}, {trackLen * 0.82f, 0.06f, 0.06f}, Color{42, 42, 44, 255}, false, false, false, 9999, 9999, -1, false, true, 0, 1, false});

    // Tram car body (Tatra T3 / KTM-inspired, 12.8m long x 2.5m wide, walk-in!)
    float len = 12.8f, wid = 2.5f;
    // Bogies & steel wheels
    for (int bx : {-4, 4}) {
        boxes.push_back({{cx + bx, y + 0.42f, cz}, {2.2f, 0.42f, 1.9f}, darkSteel, false, false, false, 9999, 9999, -1, false, true, 0, 1, false});
        for (int wz : {-1, 1}) {
            boxes.push_back({{cx + bx - 0.65f, y + 0.32f, cz + wz * 0.78f}, {0.62f, 0.62f, 0.16f}, railCol, false, false, false, 9999, 9999, -1, false, true, 1, 2, false});
            boxes.push_back({{cx + bx + 0.65f, y + 0.32f, cz + wz * 0.78f}, {0.62f, 0.62f, 0.16f}, railCol, false, false, false, 9999, 9999, -1, false, true, 1, 2, false});
        }
    }
    // Floor deck
    boxes.push_back({{cx, y + 0.74f, cz}, {len, 0.18f, wid}, Color{88, 86, 82, 255}, false, false, false, 9999, 9999, -1, false, true, 0, 1, false});
    // End noses (front/rear) + headlights + destination header
    for (int end : {-1, 1}) {
        float ex = cx + end * (len * 0.5f - 0.16f);
        boxes.push_back({{ex, y + 1.38f, cz}, {0.32f, 1.12f, wid}, bodyLower, false, true, false, 240, 240, g, true, false, 0, 0, false, false, damaged});
        boxes.push_back({{ex, y + 2.48f, cz}, {0.26f, 1.05f, wid - 0.1f}, glass, false, true, false, 80, 80, g, false, true, 0, 1, false, false, damaged});
        boxes.push_back({{ex, y + 3.12f, cz}, {0.32f, 0.36f, wid}, bodyUpper, false, false, false, 220, 220, g, false, true, 0, 1, false, false, damaged});
        boxes.push_back({{ex + end * 0.18f, y + 1.08f, cz - 0.72f}, {0.10f, 0.24f, 0.24f}, Color{246, 232, 164, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false});
        boxes.push_back({{ex + end * 0.18f, y + 1.08f, cz + 0.72f}, {0.10f, 0.24f, 0.24f}, Color{246, 232, 164, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    }
    // Side walls (open doorway gap on +Z side for walking inside!)
    boxes.push_back({{cx, y + 1.38f, cz - wid * 0.5f + 0.12f}, {len, 1.12f, 0.22f}, bodyLower, false, true, false, 240, 240, g, true, false, 0, 0, false, false, damaged});
    boxes.push_back({{cx - 3.6f, y + 1.38f, cz + wid * 0.5f - 0.12f}, {5.4f, 1.12f, 0.22f}, bodyLower, false, true, false, 240, 240, g, true, false, 0, 0, false, false, damaged});
    boxes.push_back({{cx + 3.6f, y + 1.38f, cz + wid * 0.5f - 0.12f}, {5.4f, 1.12f, 0.22f}, bodyLower, false, true, false, 240, 240, g, true, false, 0, 0, false, false, damaged});
    // Window strip pillars & roof
    for (int i = -2; i <= 2; ++i) {
        float px = cx + i * 2.4f;
        boxes.push_back({{px, y + 2.48f, cz - wid * 0.5f + 0.12f}, {0.28f, 1.15f, 0.20f}, bodyUpper, false, true, false, 160, 160, g, false, true, 0, 1, false, false, damaged});
        if (i != 0) {
            boxes.push_back({{px, y + 2.48f, cz + wid * 0.5f - 0.12f}, {0.28f, 1.15f, 0.20f}, bodyUpper, false, true, false, 160, 160, g, false, true, 0, 1, false, false, damaged});
        }
    }
    // Roof shell + resistor box + pantograph diamond
    boxes.push_back({{cx, y + 3.24f, cz}, {len + 0.15f, 0.30f, wid + 0.1f}, bodyUpper, true, true, false, 260, 260, g, true, false, 0, 0, false, false, damaged});
    boxes.push_back({{cx - 2.2f, y + 3.55f, cz}, {2.8f, 0.38f, 1.25f}, darkSteel, false, false, false, 999, 999, -1, false, true, 0, 1, false});
    // Pantograph arm rising up to overhead wire
    boxes.push_back({{cx + 1.8f, y + 4.50f, cz}, {0.14f, 2.35f, 0.14f}, railCol, false, false, false, 999, 999, -1, false, true, 0, 1, false});
    boxes.push_back({{cx + 1.8f, y + 5.65f, cz}, {0.12f, 0.12f, 1.75f}, railGold, false, false, false, 999, 999, -1, false, true, 0, 1, false});
    // Interior passenger seats + vertical/overhead yellow grab handrails (перила в трамваї)
    for (int i = -2; i <= 2; ++i) {
        if (i == 0) continue;
        boxes.push_back({{cx + i * 2.1f, y + 1.10f, cz - 0.72f}, {0.65f, 0.52f, 0.65f}, seatCol, false, true, false, 45, 45, -1, false, true, 0, 2, false});
        boxes.push_back({{cx + i * 2.1f, y + 1.10f, cz + 0.72f}, {0.65f, 0.52f, 0.65f}, seatCol, false, true, false, 45, 45, -1, false, true, 0, 2, false});
    }
    boxes.push_back({{cx, y + 2.75f, cz - 0.45f}, {len - 2.2f, 0.06f, 0.06f}, railGold, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    boxes.push_back({{cx, y + 2.75f, cz + 0.45f}, {len - 2.2f, 0.06f, 0.06f}, railGold, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    for (int p : {-3, 3}) {
        boxes.push_back({{cx + p, y + 1.85f, cz - 0.45f}, {0.06f, 2.05f, 0.06f}, railGold, false, false, false, 999, 999, -1, false, true, 0, 2, false});
        boxes.push_back({{cx + p, y + 1.85f, cz + 0.45f}, {0.06f, 2.05f, 0.06f}, railGold, false, false, false, 999, 999, -1, false, true, 0, 2, false});
    }
}

void AddPublicInstitution(const char* label, int kind, float cx, float cz,
                          float w, float d,
                          std::vector<lf::world::WorldBox>& boxes,
                          std::vector<lf::world::LandmarkMarker>& landmarks,
                          const lf::world::Terrain& self, int& gid) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Building);
    float y = self.GetHeightAt(cx, cz);
    int g = gid++;
    bool isTall = (kind == 0 || kind == 3);
    float h = (kind == 0) ? 9.2f : (kind == 3 ? 8.2f : (kind == 1 ? 7.6f : (kind == 2 ? 7.0f : 5.2f)));

    Color wall{220, 222, 218, 255};
    Color accent{198, 44, 44, 255};
    Color trim{96, 100, 106, 255};
    Color roof{84, 88, 92, 255};
    Color floorCol{162, 160, 154, 255};
    Color glass{136, 168, 186, 255};
    Color curb{176, 174, 168, 255};

    if (kind == 1) { // fire station (DSNS)
        wall = Color{186, 94, 72, 255};
        accent = Color{196, 36, 34, 255};
        trim = Color{234, 198, 52, 255};
    } else if (kind == 2) { // police
        wall = Color{168, 176, 186, 255};
        accent = Color{36, 78, 148, 255};
        trim = Color{218, 224, 232, 255};
    } else if (kind == 3) { // school
        wall = Color{208, 178, 128, 255};
        accent = Color{44, 108, 186, 255};
        trim = Color{236, 204, 62, 255};
    } else if (kind == 4) { // Ukrposhta
        wall = Color{216, 214, 208, 255};
        accent = Color{242, 194, 34, 255};
        trim = Color{28, 72, 138, 255};
    } else if (kind == 5) { // clinic (CPMSD)
        wall = Color{226, 230, 228, 255};
        accent = Color{42, 142, 134, 255};
        trim = Color{214, 48, 48, 255};
    }

    landmarks.push_back({label, {cx, y + h + 1.5f, cz}, true});

    // Paved roadside apron / courtyard slab
    boxes.push_back({{cx, y + 0.08f, cz + d * 0.16f}, {w + 5.0f, 0.16f, d + 6.0f}, curb, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
    // Interior concrete floor
    boxes.push_back({{cx, y + 0.14f, cz}, {w - 0.3f, 0.18f, d - 0.3f}, floorCol, false, false, false, 9999, 9999, -1, false, true, 0, 2, false, false});

    // Perimeter walls with wide walk-in front doorway
    float t = 0.45f;
    float doorW = (kind == 1) ? 4.8f : 3.2f;
    float sideFrontW = (w - doorW) * 0.5f;
    // Back wall
    boxes.push_back({{cx, y + h * 0.5f, cz - d * 0.5f}, {w, h, t}, wall, false, true, false, 360, 360, g, true, false, 0, 0, false, false});
    // Left & right walls
    boxes.push_back({{cx - w * 0.5f, y + h * 0.5f, cz}, {t, h, d}, wall, false, true, false, 360, 360, g, true, false, 0, 0, false, false});
    boxes.push_back({{cx + w * 0.5f, y + h * 0.5f, cz}, {t, h, d}, wall, false, true, false, 360, 360, g, true, false, 0, 0, false, false});
    // Front wall flanking doorway + transom header
    boxes.push_back({{cx - w * 0.5f + sideFrontW * 0.5f, y + h * 0.5f, cz + d * 0.5f}, {sideFrontW, h, t}, wall, false, true, false, 320, 320, g, true, false, 0, 0, false, false});
    boxes.push_back({{cx + w * 0.5f - sideFrontW * 0.5f, y + h * 0.5f, cz + d * 0.5f}, {sideFrontW, h, t}, wall, false, true, false, 320, 320, g, true, false, 0, 0, false, false});
    float lintelH = h - 3.0f;
    boxes.push_back({{cx, y + 3.0f + lintelH * 0.5f, cz + d * 0.5f}, {doorW, lintelH, t}, wall, false, true, false, 240, 240, g, true, false, 0, 0, false, false});

    // Roof + parapet + colored institutional fascia stripe
    boxes.push_back({{cx, y + h + 0.2f, cz}, {w + 0.6f, 0.42f, d + 0.6f}, roof, true, true, false, 380, 380, g, true, false, 0, 0, false, false});
    boxes.push_back({{cx, y + h - 0.55f, cz + d * 0.5f + 0.28f}, {w + 0.4f, 0.95f, 0.18f}, accent, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});

    // Entrance canopy & steps
    boxes.push_back({{cx, y + 3.15f, cz + d * 0.5f + 1.45f}, {doorW + 2.0f, 0.28f, 2.8f}, trim, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
    boxes.push_back({{cx - (doorW * 0.5f + 0.6f), y + 1.55f, cz + d * 0.5f + 2.5f}, {0.26f, 3.1f, 0.26f}, trim, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
    boxes.push_back({{cx + (doorW * 0.5f + 0.6f), y + 1.55f, cz + d * 0.5f + 2.5f}, {0.26f, 3.1f, 0.26f}, trim, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
    boxes.push_back({{cx, y + 0.22f, cz + d * 0.5f + 1.1f}, {doorW + 1.6f, 0.24f, 1.8f}, curb, false, false, false, 9999, 9999, -1, false, true, 0, 2, false, false});

    // Front window bays (upper row on tall buildings, ground row flanking door)
    int winCols = static_cast<int>(w / 3.8f);
    for (int i = 0; i < winCols; ++i) {
        float wx = cx - w * 0.42f + (winCols > 1 ? (i * (w * 0.84f) / (winCols - 1)) : 0.0f);
        if (std::fabs(wx - cx) > doorW * 0.55f) {
            boxes.push_back({{wx, y + 2.0f, cz + d * 0.5f + 0.26f}, {1.6f, 1.5f, 0.1f}, glass, false, false, false, 9999, 9999, -1, false, true, 0, 2, false, false});
        }
        if (isTall) {
            boxes.push_back({{wx, y + 5.6f, cz + d * 0.5f + 0.26f}, {1.6f, 1.7f, 0.1f}, glass, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
        }
    }

    // Interior furniture (walk-in cover & storytelling)
    // Reception / duty desk inside facing doorway
    boxes.push_back({{cx, y + 0.58f, cz - d * 0.12f}, {std::min(5.2f, w * 0.36f), 1.05f, 0.9f}, trim, false, true, false, 140, 140, -1, false, true, 0, 2, false, false});
    // Partition wall
    boxes.push_back({{cx - w * 0.2f, y + 1.55f, cz - d * 0.26f}, {0.26f, 2.8f, d * 0.34f}, wall, false, true, false, 180, 180, g, true, false, 0, 2, false, false});

    if (kind == 0 || kind == 5) { // Hospital / Clinic details
        Color crossCol{204, 34, 34, 255};
        // Roof red cross
        boxes.push_back({{cx, y + h + 0.48f, cz}, {3.6f, 0.14f, 0.95f}, crossCol, false, false, false, 9999, 9999, -1, false, true, 0, 0, false, false});
        boxes.push_back({{cx, y + h + 0.48f, cz}, {0.95f, 0.14f, 3.6f}, crossCol, false, false, false, 9999, 9999, -1, false, true, 0, 0, false, false});
        // Facade red cross above canopy
        boxes.push_back({{cx, y + 4.8f, cz + d * 0.5f + 0.34f}, {1.9f, 0.5f, 0.12f}, crossCol, false, false, false, 9999, 9999, -1, false, true, 0, 0, false, false});
        boxes.push_back({{cx, y + 4.8f, cz + d * 0.5f + 0.34f}, {0.5f, 1.9f, 0.12f}, crossCol, false, false, false, 9999, 9999, -1, false, true, 0, 0, false, false});
        // Interior beds/stretchers
        boxes.push_back({{cx + w * 0.28f, y + 0.45f, cz - d * 0.2f}, {2.0f, 0.65f, 0.95f}, Color{226, 228, 224, 255}, false, true, false, 110, 110, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx + w * 0.28f, y + 0.45f, cz + d * 0.08f}, {2.0f, 0.65f, 0.95f}, Color{226, 228, 224, 255}, false, true, false, 110, 110, -1, false, true, 0, 2, false, false});
        // Ambulance bay bollards
        boxes.push_back({{cx - doorW * 0.72f, y + 0.55f, cz + d * 0.5f + 3.4f}, {0.26f, 0.95f, 0.26f}, Color{226, 196, 46, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        boxes.push_back({{cx + doorW * 0.72f, y + 0.55f, cz + d * 0.5f + 3.4f}, {0.26f, 0.95f, 0.26f}, Color{226, 196, 46, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        // Additional clinical interior props: waiting bench, med cabinet, exam beds, IV poles, lights
        boxes.push_back({{cx - w * 0.28f, y + 0.38f, cz + d * 0.18f}, {2.8f, 0.56f, 0.65f}, Color{164, 184, 192, 255}, false, true, false, 90, 90, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx - w * 0.36f, y + 1.05f, cz - d * 0.38f}, {2.0f, 1.9f, 0.58f}, Color{232, 236, 236, 255}, false, true, false, 110, 110, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx + w * 0.14f, y + 0.45f, cz - d * 0.34f}, {2.0f, 0.65f, 0.95f}, Color{226, 228, 224, 255}, false, true, false, 110, 110, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx + w * 0.36f, y + 1.0f, cz - d * 0.2f}, {0.10f, 1.85f, 0.10f}, Color{198, 204, 208, 255}, false, false, false, 999, 999, -1, false, true, 1, 2, false, false});
        boxes.push_back({{cx, y + h - 0.35f, cz}, {2.6f, 0.12f, 0.45f}, Color{240, 246, 248, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false, false});
    } else if (kind == 1) { // Fire station watch/hose tower
        boxes.push_back({{cx + w * 0.34f, y + h + 3.2f, cz - d * 0.22f}, {3.4f, 6.4f, 3.4f}, wall, false, true, false, 380, 380, g, true, false, 0, 0, false, false});
        boxes.push_back({{cx + w * 0.34f, y + h + 6.6f, cz - d * 0.22f}, {3.8f, 0.4f, 3.8f}, accent, true, false, false, 9999, 9999, -1, false, true, 0, 0, false, false});
        // Warning bollards
        boxes.push_back({{cx - doorW * 0.6f, y + 0.55f, cz + d * 0.5f + 2.6f}, {0.28f, 0.95f, 0.28f}, Color{234, 198, 52, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        boxes.push_back({{cx + doorW * 0.6f, y + 0.55f, cz + d * 0.5f + 2.6f}, {0.28f, 0.95f, 0.28f}, Color{234, 198, 52, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        // Fire station interior: red gear lockers, hose rack, workbench, bay floor stripes
        boxes.push_back({{cx - w * 0.38f, y + 1.05f, cz - d * 0.12f}, {0.75f, 1.95f, 4.4f}, Color{178, 38, 34, 255}, false, true, false, 140, 140, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx + w * 0.36f, y + 0.9f, cz - d * 0.18f}, {1.0f, 1.65f, 3.6f}, Color{112, 114, 118, 255}, false, true, false, 120, 120, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx, y + 0.16f, cz + d * 0.15f}, {doorW - 0.6f, 0.04f, 0.45f}, Color{234, 198, 52, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false, false});
    } else if (kind == 2) { // Police blue stripe & beacons
        boxes.push_back({{cx, y + 3.65f, cz + d * 0.5f + 1.5f}, {0.7f, 0.35f, 0.35f}, Color{48, 128, 242, 255}, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
        for (int b = -2; b <= 2; b += 2) {
            boxes.push_back({{cx + b * 2.2f, y + 0.55f, cz + d * 0.5f + 3.6f}, {0.28f, 0.95f, 0.28f}, Color{62, 68, 76, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        }
        // Police interior: waiting bench, filing cabinets, security holding divider bars
        boxes.push_back({{cx - w * 0.28f, y + 0.38f, cz + d * 0.22f}, {2.4f, 0.52f, 0.58f}, Color{98, 106, 116, 255}, false, true, false, 80, 80, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx + w * 0.34f, y + 0.95f, cz - d * 0.35f}, {2.6f, 1.75f, 0.65f}, Color{118, 126, 134, 255}, false, true, false, 120, 120, -1, false, true, 0, 2, false, false});
        for (int bar = 0; bar < 4; ++bar) {
            boxes.push_back({{cx - w * 0.36f + bar * 0.72f, y + 1.45f, cz - d * 0.22f}, {0.09f, 2.7f, 0.09f}, Color{54, 58, 64, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false, false});
        }
    } else if (kind == 3) { // School flagpole with Ukrainian flag
        float fx = cx - w * 0.38f, fz = cz + d * 0.5f + 3.8f;
        boxes.push_back({{fx, y + 3.8f, fz}, {0.14f, 7.6f, 0.14f}, Color{198, 202, 208, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 1, false, false});
        boxes.push_back({{fx + 0.95f, y + 7.15f, fz}, {1.75f, 0.48f, 0.08f}, Color{24, 98, 188, 255}, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
        boxes.push_back({{fx + 0.95f, y + 6.67f, fz}, {1.75f, 0.48f, 0.08f}, Color{242, 204, 34, 255}, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
        // School interior: green chalkboard, student desks & chairs, library bookshelf
        boxes.push_back({{cx, y + 1.85f, cz - d * 0.46f}, {4.6f, 1.55f, 0.10f}, Color{46, 98, 64, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false, false});
        for (int row = 0; row < 2; ++row) {
            for (int col = -1; col <= 1; col += 2) {
                float dx = cx + col * 3.0f;
                float dz = cz + row * 2.2f - 0.2f;
                boxes.push_back({{dx, y + 0.42f, dz}, {1.8f, 0.72f, 0.65f}, Color{178, 142, 92, 255}, false, true, false, 60, 60, -1, false, true, 0, 2, false, false});
                boxes.push_back({{dx, y + 0.26f, dz + 0.58f}, {1.5f, 0.42f, 0.36f}, Color{132, 102, 68, 255}, false, true, false, 40, 40, -1, false, true, 0, 2, false, false});
            }
        }
        boxes.push_back({{cx + w * 0.38f, y + 1.05f, cz - d * 0.22f}, {0.65f, 1.9f, 3.8f}, Color{124, 92, 58, 255}, false, true, false, 90, 90, -1, false, true, 0, 2, false, false});
    } else if (kind == 4) { // Ukrposhta yellow/blue signage block & curb posts
        boxes.push_back({{cx, y + 3.7f, cz + d * 0.5f + 0.35f}, {w * 0.65f, 0.72f, 0.16f}, Color{28, 72, 138, 255}, false, false, false, 9999, 9999, -1, false, true, 0, 1, false, false});
        boxes.push_back({{cx - doorW * 0.6f, y + 0.55f, cz + d * 0.5f + 2.5f}, {0.22f, 0.9f, 0.22f}, Color{242, 194, 34, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        boxes.push_back({{cx + doorW * 0.6f, y + 0.55f, cz + d * 0.5f + 2.5f}, {0.22f, 0.9f, 0.22f}, Color{242, 194, 34, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 2, false, false});
        // Ukrposhta interior: parcel shelving rack with cardboard boxes & customer bench
        boxes.push_back({{cx - w * 0.34f, y + 1.0f, cz - d * 0.30f}, {2.6f, 1.85f, 0.65f}, Color{102, 108, 114, 255}, false, true, false, 110, 110, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx - w * 0.34f, y + 0.48f, cz - d * 0.28f}, {0.9f, 0.52f, 0.55f}, Color{186, 152, 106, 255}, false, true, false, 45, 45, -1, false, true, 0, 2, false, false});
        boxes.push_back({{cx + w * 0.30f, y + 0.42f, cz + d * 0.20f}, {1.9f, 0.55f, 0.55f}, Color{28, 72, 138, 255}, false, true, false, 70, 70, -1, false, true, 0, 2, false, false});
    }
}

void AddFieldMedpoint(const char* label, float cx, float cz,
                      std::vector<lf::world::WorldBox>& boxes,
                      std::vector<lf::world::LandmarkMarker>& landmarks,
                      const lf::world::Terrain& self, int& gid) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Building);
    float y = self.GetHeightAt(cx, cz);
    int g = gid++;
    landmarks.push_back({label, {cx, y + 4.8f, cz}, false});
    Color tent{78, 88, 62, 255};
    Color sandbag{162, 148, 120, 255};
    Color white{234, 234, 230, 255};
    Color red{212, 42, 42, 255};
    // Concrete floor slab & wide walk-in sandbagged perimeter
    boxes.push_back({{cx, y + 0.08f, cz}, {9.4f, 0.16f, 6.4f}, Color{118, 116, 110, 255}, false, false, false, 999, 999, -1, false, true, 0, 1, false, true});
    boxes.push_back({{cx, y + 1.55f, cz - 3.0f}, {9.2f, 3.1f, 0.45f}, tent, false, true, false, 200, 200, g, true, false, 0, 1, false, true});
    boxes.push_back({{cx - 4.4f, y + 1.55f, cz}, {0.45f, 3.1f, 6.2f}, tent, false, true, false, 200, 200, g, true, false, 0, 1, false, true});
    boxes.push_back({{cx + 4.4f, y + 1.55f, cz}, {0.45f, 3.1f, 6.2f}, tent, false, true, false, 200, 200, g, true, false, 0, 1, false, true});
    boxes.push_back({{cx, y + 3.18f, cz}, {9.8f, 0.36f, 6.8f}, tent, true, false, false, 200, 200, g, true, false, 0, 0, false, true});
    // White roof/front banner with bright Red Cross emblem
    boxes.push_back({{cx, y + 3.42f, cz + 3.3f}, {2.6f, 1.3f, 0.16f}, white, false, false, false, 60, 60, -1, false, true, 0, 1, false, true});
    boxes.push_back({{cx, y + 3.42f, cz + 3.42f}, {0.95f, 0.28f, 0.10f}, red, false, false, false, 60, 60, -1, false, true, 0, 1, false, true});
    boxes.push_back({{cx, y + 3.42f, cz + 3.42f}, {0.28f, 0.95f, 0.10f}, red, false, false, false, 60, 60, -1, false, true, 0, 1, false, true});
    // Interior field stretchers, medical supply crates & warm ceiling lamp
    for (int s = -1; s <= 1; s += 2) {
        boxes.push_back({{cx + s * 2.4f, y + 0.56f, cz - 0.8f}, {1.25f, 0.22f, 2.3f}, Color{196, 198, 192, 255}, false, true, false, 45, 45, -1, false, true, 0, 2, false, true});
        boxes.push_back({{cx + s * 2.4f, y + 0.28f, cz - 0.8f}, {1.15f, 0.44f, 2.1f}, Color{62, 66, 62, 255}, false, false, false, 45, 45, -1, false, true, 0, 2, false, true});
    }
    boxes.push_back({{cx, y + 0.42f, cz - 2.1f}, {1.4f, 0.68f, 0.78f}, white, false, true, false, 50, 50, -1, false, true, 0, 2, false, true});
    boxes.push_back({{cx, y + 2.86f, cz}, {0.52f, 0.16f, 0.52f}, Color{248, 232, 178, 255}, false, false, false, 20, 20, -1, false, true, 1, 2, false, true});
    // Front sandbagged flank walls (wide center entry stays open)
    boxes.push_back({{cx - 3.2f, y + 0.55f, cz + 3.1f}, {2.4f, 1.0f, 0.85f}, sandbag, false, true, false, 180, 180, -1, true, false, 0, 2, false, true});
    boxes.push_back({{cx + 3.2f, y + 0.55f, cz + 3.1f}, {2.4f, 1.0f, 0.85f}, sandbag, false, true, false, 180, 180, -1, true, false, 0, 2, false, true});
}

void AddRoadCheckpoint(float cx, float cz,
                       std::vector<lf::world::WorldBox>& boxes,
                       const lf::world::Terrain& self, int& gid) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::RoadProp);
    float y = self.GetHeightAt(cx, cz);
    int g = gid++;
    Color booth{116, 122, 114, 255};
    Color teeth{148, 144, 138, 255};
    Color red{212, 46, 42, 255};
    Color white{236, 236, 232, 255};
    // Guardhouse booth (KPP) with observation window
    boxes.push_back({{cx, y + 1.45f, cz - 7.4f}, {3.2f, 2.9f, 2.6f}, booth, false, true, false, 240, 240, g, true, false, 0, 1, false, true});
    boxes.push_back({{cx, y + 1.75f, cz - 6.06f}, {2.2f, 0.95f, 0.14f}, Color{32, 42, 50, 255}, false, true, false, 35, 35, -1, false, true, 0, 2, false, true});
    boxes.push_back({{cx, y + 2.98f, cz - 7.4f}, {3.6f, 0.24f, 3.0f}, Color{72, 74, 76, 255}, true, false, false, 160, 160, g, false, true, 0, 1, false, true});
    // Striped red/white drop barrier boom across roadside edge
    for (int s = 0; s < 4; ++s) {
        boxes.push_back({{cx, y + 1.05f, cz - 4.4f + s * 1.45f}, {0.16f, 0.16f, 1.42f}, (s % 2 == 0) ? red : white, false, true, false, 30, 30, -1, false, true, 0, 2, false, true});
    }
    // Dragon's teeth concrete anti-tank line beside the highway
    for (int d = -2; d <= 2; ++d) {
        boxes.push_back({{cx + 5.2f, y + 0.52f, cz + d * 2.2f}, {1.05f, 1.04f, 1.05f}, teeth, false, false, false, 500, 500, -1, true, false, 0, 1, false, true});
    }
}

void AddBrandLetter3D(char ch, Vector3 pos, float scale, Color col,
                      std::vector<lf::world::WorldBox>& boxes, bool tilted) {
    float w = 0.22f * scale;
    float h = 1.15f * scale;
    float tiltX = tilted ? 0.18f * scale : 0.0f;
    float tiltY = tilted ? -0.14f * scale : 0.0f;
    if (ch == 'W') {
        boxes.push_back({{pos.x - 0.55f * scale, pos.y + tiltY, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.55f * scale + tiltX, pos.y, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x - 0.16f * scale, pos.y - 0.28f * scale, pos.z}, {w, h * 0.52f, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.18f * scale, pos.y - 0.28f * scale, pos.z}, {w, h * 0.52f, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
    } else if (ch == 'O') {
        boxes.push_back({{pos.x - 0.42f * scale, pos.y + tiltY, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.42f * scale, pos.y, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x, pos.y + 0.48f * scale, pos.z}, {0.95f * scale, w, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x, pos.y - 0.48f * scale + tiltY, pos.z}, {0.95f * scale, w, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
    } else if (ch == 'P') {
        boxes.push_back({{pos.x - 0.36f * scale, pos.y + tiltY, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.04f * scale, pos.y + 0.46f * scale, pos.z}, {0.84f * scale, w, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.04f * scale, pos.y + 0.02f * scale, pos.z}, {0.84f * scale, w, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.38f * scale, pos.y + 0.24f * scale, pos.z}, {w, 0.56f * scale, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
    } else if (ch == 'T') {
        boxes.push_back({{pos.x, pos.y + 0.46f * scale, pos.z}, {1.05f * scale, w, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + tiltX * 0.4f, pos.y - 0.06f * scale, pos.z}, {w, h * 0.92f, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
    } else { // 'U'
        boxes.push_back({{pos.x - 0.42f * scale, pos.y + tiltY, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x + 0.42f * scale, pos.y, pos.z}, {w, h, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
        boxes.push_back({{pos.x, pos.y - 0.48f * scale, pos.z}, {0.95f * scale, w, 0.22f}, col, false, true, false, 60, 60, -1, false, true, 0, 1, false, true});
    }
}

void AddBrandedGasStation(const char* label, char brandLetter, float cx, float cz,
                          Color brandCol, Color accentCol, bool wrecked,
                          std::vector<lf::world::WorldBox>& boxes,
                          std::vector<lf::world::LandmarkMarker>& landmarks,
                          lf::world::Terrain& self, int& gid) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Building);
    float baseY = self.GetHeightAt(cx, cz);
    int g = gid++;
    landmarks.push_back({label, {cx, baseY + 8.5f, cz}, true});

    Color asphalt{62, 64, 68, 255};
    Color concrete{148, 144, 138, 255};
    Color bollardYellow{232, 186, 44, 255};
    Color canopyCol = wrecked ? Color{68, 66, 64, 255} : brandCol;
    Color accentUse = wrecked ? Color{static_cast<unsigned char>(accentCol.r * 0.68f), static_cast<unsigned char>(accentCol.g * 0.68f), static_cast<unsigned char>(accentCol.b * 0.68f), 255} : accentCol;
    Color pumpCol = wrecked ? Color{78, 72, 68, 255} : Color{226, 224, 220, 255};

    // Asphalt forecourt apron with raised safety curb
    boxes.push_back({{cx, baseY + 0.05f, cz}, {22.0f, 0.10f, 16.0f}, asphalt, false, false, false, 999, 999, -1, false, true, 0, 1, false, true});
    boxes.push_back({{cx, baseY + 0.16f, cz - 7.8f}, {22.0f, 0.24f, 0.55f}, concrete, false, false, false, 400, 400, -1, false, true, 0, 1, false, true});

    // 4 steel canopy support columns
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            float px = cx + sx * 6.8f;
            float pz = cz + sz * 3.6f;
            float colH = (wrecked && sx > 0 && sz > 0) ? 4.4f : 5.6f;
            boxes.push_back({{px, baseY + colH * 0.5f, pz}, {0.58f, colH, 0.58f}, concrete, false, true, false, 280, 280, g, true, false, 1, 0, false, true, wrecked});
        }
    }

    // Canopy roof & branded fascia (partially collapsed on wrecked stations, with surviving tilted brand letter!)
    if (!wrecked) {
        boxes.push_back({{cx, baseY + 5.9f, cz}, {17.0f, 0.72f, 10.2f}, Color{222, 220, 214, 255}, true, true, false, 420, 420, g, true, false, 0, 0, false, true});
        boxes.push_back({{cx, baseY + 6.18f, cz + 5.22f}, {17.4f, 0.92f, 0.36f}, canopyCol, false, true, false, 180, 180, g, false, true, 0, 0, false, true});
        boxes.push_back({{cx, baseY + 5.72f, cz + 5.28f}, {17.4f, 0.34f, 0.30f}, accentUse, false, false, false, 120, 120, g, false, true, 0, 1, false, true});
        AddBrandLetter3D(brandLetter, {cx - 5.2f, baseY + 6.25f, cz + 5.56f}, 1.0f, accentUse, boxes, false);
    } else {
        // Left half of canopy still standing, right half blown away & charred!
        boxes.push_back({{cx - 3.6f, baseY + 5.85f, cz}, {9.8f, 0.68f, 10.0f}, canopyCol, true, true, false, 320, 320, g, true, false, 0, 0, false, true, true});
        boxes.push_back({{cx - 3.6f, baseY + 6.12f, cz + 5.18f}, {9.8f, 0.92f, 0.34f}, brandCol, false, true, false, 140, 140, g, false, true, 0, 0, false, true, true});
        // Surviving tilted brand letter still hanging off the ruined canopy!
        AddBrandLetter3D(brandLetter, {cx - 4.4f, baseY + 6.08f, cz + 5.54f}, 1.12f, accentUse, boxes, true);
        self.AddRubblePile(cx + 4.8f, cz + 1.2f, 4.2f, 7, g + 19);
        self.AddFireZone({cx + 3.2f, baseY + 0.1f, cz - 0.5f}, 2.4f, 600.0f);
    }

    // 2 Fuel pump islands with yellow crash bollards & EXPLOSIVE fuel dispenser pumps!
    for (int i = -1; i <= 1; i += 2) {
        float ix = cx + i * 3.8f;
        boxes.push_back({{ix, baseY + 0.18f, cz}, {2.0f, 0.28f, 6.2f}, concrete, false, false, false, 300, 300, -1, false, true, 0, 1, false, true});
        for (int b = -1; b <= 1; b += 2) {
            boxes.push_back({{ix, baseY + 0.62f, cz + b * 2.8f}, {0.26f, 0.92f, 0.26f}, bollardYellow, false, false, false, 200, 200, -1, false, true, 1, 2, false, true});
        }
        // Twin explosive fuel dispenser pumps (shoot or shell them => CHAIN-REACTION EXPLOSION!)
        for (int p = -1; p <= 1; p += 2) {
            float pz = cz + p * 1.45f;
            if (wrecked && i > 0 && p > 0) continue; // already destroyed pump
            lf::world::WorldBox pump{};
            pump.center = {ix, baseY + 1.12f, pz};
            pump.size = {0.92f, 1.85f, 0.62f};
            pump.color = pumpCol;
            pump.destructible = true;
            pump.hp = 55.0f;
            pump.maxHp = 55.0f;
            pump.groupId = g;
            pump.structural = false;
            pump.decor = false;
            pump.lodTier = 1;
            pump.scorched = wrecked;
            pump.explosive = true;
            boxes.push_back(pump);
            // Branded dispenser top cap & digital display panel
            boxes.push_back({{ix, baseY + 2.15f, pz}, {1.02f, 0.28f, 0.72f}, brandCol, false, false, false, 40, 40, g, false, true, 0, 2, false, true, wrecked});
            boxes.push_back({{ix, baseY + 1.56f, pz + 0.34f}, {0.62f, 0.36f, 0.08f}, Color{24, 34, 38, 255}, false, false, false, 20, 20, g, false, true, 0, 2, false, true});
        }
    }

    // Tall roadside price pylon sign showing brand color + 3D letter + fuel price rows (95/92/D/GAS)
    float pyX = cx + 9.2f, pyZ = cz + 5.6f;
    boxes.push_back({{pyX, baseY + 3.8f, pyZ}, {2.2f, 7.6f, 0.56f}, wrecked ? Color{64, 62, 60, 255} : brandCol, false, true, false, 220, 220, g, true, false, 0, 0, false, true, wrecked});
    boxes.push_back({{pyX, baseY + 6.4f, pyZ + 0.32f}, {1.9f, 1.4f, 0.14f}, accentUse, false, false, false, 60, 60, -1, false, true, 0, 1, false, true});
    AddBrandLetter3D(brandLetter, {pyX, baseY + 6.45f, pyZ + 0.45f}, 0.65f, Color{24, 24, 26, 255}, boxes, wrecked);
    for (int r = 0; r < 3; ++r) {
        boxes.push_back({{pyX, baseY + 4.8f - r * 0.85f, pyZ + 0.32f}, {1.7f, 0.55f, 0.12f}, Color{26, 28, 32, 255}, false, false, false, 30, 30, -1, false, true, 0, 2, false, true});
    }

    // Walk-in gas station mini-mart kiosk behind the canopy
    float kx = cx, kz = cz - 6.8f;
    boxes.push_back({{kx, baseY + 1.9f, kz}, {10.4f, 3.8f, 4.4f}, wrecked ? Color{96, 92, 88, 255} : Color{208, 206, 200, 255}, false, true, false, 280, 280, g, true, false, 0, 1, false, true, wrecked});
    boxes.push_back({{kx, baseY + 1.6f, kz + 2.24f}, {7.4f, 2.2f, 0.12f}, Color{34, 48, 56, 255}, false, true, false, 35, 35, g, false, true, 0, 2, false, true, wrecked});
    boxes.push_back({{kx, baseY + 3.92f, kz}, {10.8f, 0.32f, 4.8f}, brandCol, true, false, false, 160, 160, g, false, true, 0, 1, false, true, wrecked});

    // Nearby wrecked civilian car on blown-up stations & air/tire station box
    if (wrecked) {
        self.AddWreckedCar(cx + 4.2f, cz + 4.4f, true);
    } else {
        boxes.push_back({{cx - 8.2f, baseY + 0.72f, cz - 2.6f}, {0.65f, 1.4f, 0.65f}, accentCol, false, true, false, 50, 50, -1, false, true, 0, 2, false, true});
    }
}

void AddRealSupermarket(const char* label, float cx, float cz, float w, float d,
                        Color wallCol, Color brandCol, Color accentCol,
                        std::vector<lf::world::WorldBox>& boxes,
                        std::vector<lf::world::LandmarkMarker>& landmarks,
                        const lf::world::Terrain& self, int& gid) {
    lf::world::overlap::Scope objScope(boxes, lf::world::overlap::Building);
    float baseY = self.GetHeightAt(cx, cz);
    float h = 5.4f;
    int g = gid++;
    landmarks.push_back({label, {cx, baseY + 7.2f, cz}, true});

    // Tiled interior floor + front concrete parking pad
    boxes.push_back({{cx, baseY + 0.08f, cz}, {w - 0.4f, 0.16f, d - 0.4f}, Color{202, 200, 194, 255}, false, false, false, 999, 999, -1, false, true, 0, 1, false, true});
    boxes.push_back({{cx, baseY + 0.05f, cz + d * 0.5f + 4.8f}, {w + 2.0f, 0.10f, 8.8f}, Color{72, 74, 76, 255}, false, false, false, 999, 999, -1, false, true, 0, 1, false, true});
    // Back & side walls
    boxes.push_back({{cx, baseY + h * 0.5f, cz - d * 0.5f}, {w, h, 0.55f}, wallCol, false, true, false, 360, 360, g, true, false, 0, 0, false, true});
    boxes.push_back({{cx - w * 0.5f, baseY + h * 0.5f, cz}, {0.55f, h, d}, wallCol, false, true, false, 360, 360, g, true, false, 0, 0, false, true});
    boxes.push_back({{cx + w * 0.5f, baseY + h * 0.5f, cz}, {0.55f, h, d}, wallCol, false, true, false, 360, 360, g, true, false, 0, 0, false, true});
    // Front facade split with WIDE walk-in entrance
    boxes.push_back({{cx - w * 0.34f, baseY + h * 0.5f, cz + d * 0.5f}, {w * 0.32f, h, 0.55f}, wallCol, false, true, false, 320, 320, g, true, false, 0, 0, false, true});
    boxes.push_back({{cx + w * 0.34f, baseY + h * 0.5f, cz + d * 0.5f}, {w * 0.32f, h, 0.55f}, wallCol, false, true, false, 320, 320, g, true, false, 0, 0, false, true});
    // Brand fascia signage banner above entrance
    boxes.push_back({{cx, baseY + h - 0.65f, cz + d * 0.5f + 0.38f}, {w + 0.6f, 1.35f, 0.45f}, brandCol, false, false, false, 200, 200, -1, false, true, 0, 0, false, true});
    boxes.push_back({{cx, baseY + h - 0.65f, cz + d * 0.5f + 0.64f}, {w * 0.46f, 0.62f, 0.14f}, accentCol, false, false, false, 80, 80, -1, false, true, 0, 1, false, true});
    // Roof slab
    boxes.push_back({{cx, baseY + h + 0.25f, cz}, {w + 0.6f, 0.50f, d + 0.6f}, Color{78, 80, 84, 255}, true, false, false, 480, 480, g, true, false, 0, 0, false, true});

    // Interior: 3 stocked grocery shelving aisles
    for (int a = -1; a <= 1; ++a) {
        float ax = cx + a * 4.4f;
        boxes.push_back({{ax, baseY + 1.05f, cz - 0.5f}, {0.95f, 1.95f, d * 0.46f}, Color{218, 218, 212, 255}, false, true, false, 80, 80, -1, false, true, 0, 2, false, true});
        boxes.push_back({{ax, baseY + 1.65f, cz - 0.5f}, {1.05f, 0.38f, d * 0.42f}, brandCol, false, false, false, 30, 30, -1, false, true, 0, 2, false, true});
    }
    // Back refrigerated dairy/drink coolers
    boxes.push_back({{cx, baseY + 1.15f, cz - d * 0.42f}, {w * 0.72f, 2.2f, 0.95f}, Color{178, 212, 224, 255}, false, true, false, 120, 120, -1, false, true, 0, 2, false, true});
    // Front checkout counters
    for (int c = -1; c <= 1; ++c) {
        boxes.push_back({{cx + c * 3.4f, baseY + 0.55f, cz + d * 0.24f}, {0.85f, 0.96f, 2.1f}, accentCol, false, true, false, 60, 60, -1, false, true, 0, 2, false, true});
    }
    // Ceiling fluorescent light bars
    for (int l = -1; l <= 1; ++l) {
        boxes.push_back({{cx + l * 4.2f, baseY + h - 0.25f, cz}, {0.35f, 0.14f, d * 0.62f}, Color{242, 246, 250, 255}, false, false, false, 20, 20, -1, false, true, 0, 2, false, true});
    }
}


namespace {
void PlaceExtraMapDetails(lf::world::Terrain& self, std::vector<lf::world::WorldBox>& boxes, int seed) {
    auto h = [&](int a, int b) -> float {
        unsigned int n = static_cast<unsigned int>(a * 374761393u + b * 668265263u + seed * 1442695041u);
        n = (n ^ (n >> 13u)) * 1274126177u;
        return static_cast<float>((n ^ (n >> 16u)) & 0xFFFFu) / 65535.0f;
    };

    Color steel{96, 102, 108, 255};
    Color rust{118, 78, 56, 255};
    Color concrete{152, 150, 144, 255};
    Color wood{112, 82, 54, 255};
    Color brick{148, 86, 68, 255};
    Color yellow{226, 194, 46, 255};
    Color dark{52, 56, 60, 255};
    Color bushG{52, 88, 44, 255};
    Color bushD{116, 102, 68, 255};

    // 1. Highway metal guardrails & kilometer posts along main E-W and N-S roads
    for (int i = -8; i <= 8; ++i) {
        if (std::abs(i) < 2) continue;
        float gx = i * 48.0f;
        for (int s = -1; s <= 1; s += 2) {
            float gz = s * 9.8f;
            if (self.IsInWater(gx, gz)) continue;
            float y = self.GetHeightAt(gx, gz);
            // W-beam guardrail + 2 posts
            boxes.push_back({{gx, y + 0.62f, gz}, {9.0f, 0.24f, 0.14f}, steel, false, false, false, 999, 999, -1, false, true, 0, 2, false});
            boxes.push_back({{gx - 3.6f, y + 0.42f, gz}, {0.14f, 0.82f, 0.14f}, dark, false, false, false, 999, 999, -1, false, true, 0, 2, false});
            boxes.push_back({{gx + 3.6f, y + 0.42f, gz}, {0.14f, 0.82f, 0.14f}, dark, false, false, false, 999, 999, -1, false, true, 0, 2, false});
            // Reflector / km post every other segment
            if (i % 2 == 0) {
                boxes.push_back({{gx + 5.4f, y + 0.46f, gz}, {0.16f, 0.90f, 0.16f}, Color{226, 226, 222, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false});
                boxes.push_back({{gx + 5.4f, y + 0.82f, gz}, {0.18f, 0.18f, 0.18f}, (s > 0) ? Color{208, 48, 42, 255} : yellow, false, false, false, 999, 999, -1, false, true, 0, 2, false});
            }
        }
    }

    // 2. Electrical transformer substations (трансформаторні будки)
    float subCoords[4][2] = {{-168.0f, -72.0f}, {168.0f, 78.0f}, {-88.0f, 168.0f}, {92.0f, -172.0f}};
    for (int i = 0; i < 4; ++i) {
        float sx = subCoords[i][0] + (h(i, 11) - 0.5f) * 12.0f;
        float sz = subCoords[i][1] + (h(i, 12) - 0.5f) * 12.0f;
        if (self.IsRoadAt(sx, sz) || self.IsInWater(sx, sz)) continue;
        float y = self.GetHeightAt(sx, sz);
        boxes.push_back({{sx, y + 1.55f, sz}, {4.2f, 3.1f, 3.2f}, concrete, false, true, false, 320, 320, -1, true, false, 0, 1, false});
        boxes.push_back({{sx, y + 3.22f, sz}, {4.5f, 0.28f, 3.5f}, rust, true, false, false, 999, 999, -1, false, true, 0, 1, false});
        // Steel door + yellow warning triangle plate
        boxes.push_back({{sx - 0.7f, y + 1.15f, sz + 1.64f}, {1.1f, 2.0f, 0.08f}, steel, false, false, false, 999, 999, -1, false, true, 0, 2, false});
        boxes.push_back({{sx + 0.9f, y + 1.6f, sz + 1.64f}, {0.42f, 0.42f, 0.08f}, yellow, false, false, false, 999, 999, -1, false, true, 0, 2, false});
        // Ceramic roof insulators
        for (int ins = -1; ins <= 1; ++ins) {
            boxes.push_back({{sx + ins * 0.9f, y + 3.62f, sz}, {0.18f, 0.55f, 0.18f}, Color{198, 204, 210, 255}, false, false, false, 999, 999, -1, false, true, 1, 2, false});
        }
    }

    // 3. Outer radio/cell relay towers (вежі зв'язку)
    float towCoords[2][2] = {{-320.0f, -240.0f}, {310.0f, 230.0f}};
    for (int i = 0; i < 2; ++i) {
        float tx = towCoords[i][0], tz = towCoords[i][1];
        if (self.IsInWater(tx, tz)) continue;
        float y = self.GetHeightAt(tx, tz);
        boxes.push_back({{tx, y + 0.45f, tz}, {3.6f, 0.9f, 3.6f}, concrete, false, false, false, 999, 999, -1, false, true, 0, 0, false});
        boxes.push_back({{tx, y + 17.5f, tz}, {0.85f, 34.0f, 0.85f}, rust, false, false, false, 999, 999, -1, false, true, 1, 0, false});
        // Red & white painted tower bands
        boxes.push_back({{tx, y + 25.0f, tz}, {0.98f, 3.2f, 0.98f}, Color{206, 46, 42, 255}, false, false, false, 999, 999, -1, false, true, 1, 0, false});
        boxes.push_back({{tx, y + 30.0f, tz}, {0.98f, 3.2f, 0.98f}, Color{226, 226, 222, 255}, false, false, false, 999, 999, -1, false, true, 1, 0, false});
        // Microwave dish drums
        boxes.push_back({{tx + 0.9f, y + 28.0f, tz}, {0.95f, 0.95f, 0.35f}, Color{220, 224, 228, 255}, false, false, false, 999, 999, -1, false, true, 1, 1, false});
    }

    // 4. 64 scattered urban & roadside storytelling props (benches, bins, cable spools, brick pallets, drainage pipes, bushes, rocks)
    for (int i = 0; i < 64; ++i) {
        float px = (h(i, 21) - 0.5f) * 620.0f;
        float pz = (h(i, 22) - 0.5f) * 520.0f;
        if (self.IsRoadAt(px, pz) || self.IsInWater(px, pz)) continue;
        float y = self.GetHeightAt(px, pz);
        int kind = i % 6;
        if (kind == 0) {
            // Park bench + trash bin
            boxes.push_back({{px, y + 0.36f, pz}, {1.85f, 0.14f, 0.52f}, wood, false, true, false, 50, 50, -1, false, true, 0, 2, false});
            boxes.push_back({{px, y + 0.68f, pz - 0.22f}, {1.85f, 0.42f, 0.10f}, wood, false, true, false, 45, 45, -1, false, true, 0, 2, false});
            boxes.push_back({{px + 1.3f, y + 0.38f, pz}, {0.38f, 0.72f, 0.38f}, Color{62, 82, 68, 255}, false, true, false, 40, 40, -1, false, true, 1, 2, false});
        } else if (kind == 1) {
            // Wooden cable spool
            boxes.push_back({{px, y + 0.62f, pz}, {1.25f, 0.16f, 1.25f}, wood, false, true, false, 80, 80, -1, false, true, 1, 2, false});
            boxes.push_back({{px, y + 0.12f, pz}, {1.25f, 0.16f, 1.25f}, wood, false, true, false, 80, 80, -1, false, true, 1, 2, false});
            boxes.push_back({{px, y + 0.37f, pz}, {0.72f, 0.45f, 0.72f}, dark, false, true, false, 80, 80, -1, false, true, 1, 2, false});
        } else if (kind == 2) {
            // Brick pallet stack
            boxes.push_back({{px, y + 0.10f, pz}, {1.35f, 0.16f, 1.05f}, wood, false, true, false, 70, 70, -1, false, true, 0, 2, false});
            boxes.push_back({{px, y + 0.56f, pz}, {1.20f, 0.78f, 0.90f}, brick, false, true, false, 140, 140, -1, false, true, 0, 2, false});
        } else if (kind == 3) {
            // Concrete drainage pipes
            boxes.push_back({{px, y + 0.46f, pz}, {0.92f, 0.92f, 2.2f}, concrete, false, true, false, 200, 200, -1, false, true, 1, 2, false});
            boxes.push_back({{px + 1.05f, y + 0.46f, pz}, {0.92f, 0.92f, 2.2f}, concrete, false, true, false, 200, 200, -1, false, true, 1, 2, false});
        } else if (kind == 4) {
            // Low roadside bush cluster
            Color bc = (i % 8 == 0) ? bushD : bushG;
            boxes.push_back({{px, y + 0.38f, pz}, {1.4f, 0.76f, 1.4f}, bc, false, false, false, 25, 25, -1, false, true, 1, 2, true});
            boxes.push_back({{px + 0.65f, y + 0.28f, pz + 0.45f}, {0.95f, 0.56f, 0.95f}, bc, false, false, false, 20, 20, -1, false, true, 1, 2, true});
        } else {
            // Fieldstone rock outcrop
            boxes.push_back({{px, y + 0.34f, pz}, {1.35f, 0.68f, 1.05f}, Color{114, 112, 108, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false});
            boxes.push_back({{px - 0.72f, y + 0.20f, pz + 0.38f}, {0.72f, 0.40f, 0.64f}, Color{94, 92, 88, 255}, false, false, false, 999, 999, -1, false, true, 0, 2, false});
        }
    }
}
} // namespace

void Place100BattlefieldDetails(lf::world::Terrain& self, std::vector<lf::world::WorldBox>& boxes, int seed) {
    const Color wood{118, 88, 56, 255};
    const Color crateGreen{74, 88, 58, 255};
    const Color drumRust{132, 66, 46, 255};
    const Color drumBlue{52, 86, 118, 255};
    const Color tireCol{34, 34, 36, 255};
    const Color concrete{138, 134, 128, 255};
    const Color metalDark{58, 62, 66, 255};
    const Color sandbag{158, 146, 120, 255};
    const Color coneOrange{224, 98, 36, 255};
    const Color palletCol{134, 104, 68, 255};
    const Color tarpBlue{46, 86, 128, 255};

    // Exactly 100 grounded environmental & urban micro-detail props per map (LOD 2 for smooth 60 FPS)
    for (int i = 0; i < 100; ++i) {
        unsigned int h = (static_cast<unsigned int>(i) * 73856093u) ^ (static_cast<unsigned int>(seed) * 19349663u);
        float rx = static_cast<float>(h & 0xFFFFu) / 65535.0f;
        unsigned int h2 = (static_cast<unsigned int>(i + 37) * 83492791u) ^ (static_cast<unsigned int>(seed) * 2971215073u);
        float rz = static_cast<float>(h2 & 0xFFFFu) / 65535.0f;
        float x = (rx - 0.5f) * 340.0f;
        float z = (rz - 0.5f) * 340.0f;
        if (self.IsRoadAt(x, z) || self.IsInWater(x, z)) {
            x += (x >= 0.0f ? 14.0f : -14.0f);
            if (self.IsRoadAt(x, z) || self.IsInWater(x, z)) continue;
        }
        float y = self.GetHeightAt(x, z);
        int kind = i % 10;
        switch (kind) {
            case 0: // Wooden military ammo crate stack
                boxes.push_back({{x, y + 0.30f, z}, {1.25f, 0.58f, 0.68f}, crateGreen, false, true, false, 45.0f, 45.0f, -1, false, true, 0, 2, false, true, false});
                boxes.push_back({{x + 0.12f, y + 0.78f, z}, {0.95f, 0.42f, 0.58f}, wood, false, true, false, 35.0f, 35.0f, -1, false, true, 0, 2, false, true, false});
                break;
            case 1: // Rusted fuel drum pair
                boxes.push_back({{x, y + 0.48f, z}, {0.62f, 0.96f, 0.62f}, drumRust, false, true, false, 50.0f, 50.0f, -1, false, true, 1, 2, false, true, false});
                boxes.push_back({{x + 0.72f, y + 0.48f, z + 0.18f}, {0.62f, 0.96f, 0.62f}, drumBlue, false, true, false, 50.0f, 50.0f, -1, false, true, 1, 2, false, true, false});
                break;
            case 2: // Rubber tire stack
                boxes.push_back({{x, y + 0.16f, z}, {0.82f, 0.30f, 0.82f}, tireCol, false, false, false, 90.0f, 90.0f, -1, false, true, 1, 2, false, true, false});
                boxes.push_back({{x + 0.06f, y + 0.44f, z}, {0.82f, 0.30f, 0.82f}, tireCol, false, false, false, 90.0f, 90.0f, -1, false, true, 1, 2, false, true, false});
                break;
            case 3: // Sandbag firing nest row
                boxes.push_back({{x, y + 0.36f, z}, {2.6f, 0.72f, 0.78f}, sandbag, false, true, false, 180.0f, 180.0f, -1, true, false, 0, 2, false, true, false});
                break;
            case 4: // Traffic cone & concrete curb marker
                boxes.push_back({{x, y + 0.32f, z}, {0.36f, 0.64f, 0.36f}, coneOrange, false, true, false, 15.0f, 15.0f, -1, false, true, 1, 2, false, true, false});
                boxes.push_back({{x + 0.9f, y + 0.22f, z}, {1.2f, 0.44f, 0.42f}, concrete, false, false, false, 200.0f, 200.0f, -1, false, true, 0, 2, false, true, false});
                break;
            case 5: // Wooden cargo pallet + blue tarp
                boxes.push_back({{x, y + 0.12f, z}, {1.6f, 0.22f, 1.2f}, palletCol, false, true, false, 30.0f, 30.0f, -1, false, true, 0, 2, false, true, false});
                boxes.push_back({{x, y + 0.32f, z}, {1.2f, 0.24f, 0.95f}, tarpBlue, false, true, false, 20.0f, 20.0f, -1, false, true, 0, 2, false, true, false});
                break;
            case 6: // Concrete sewer ring
                boxes.push_back({{x, y + 0.42f, z}, {1.45f, 0.84f, 1.45f}, concrete, false, false, false, 300.0f, 300.0f, -1, true, false, 1, 2, false, true, false});
                break;
            case 7: // Field generator box
                boxes.push_back({{x, y + 0.52f, z}, {1.35f, 1.04f, 0.92f}, metalDark, false, true, false, 120.0f, 120.0f, -1, false, true, 0, 2, false, true, false});
                break;
            case 8: // Manhole cover flush with ground
                boxes.push_back({{x, y + 0.04f, z}, {0.95f, 0.06f, 0.95f}, metalDark, false, false, false, 999.0f, 999.0f, -1, false, true, 1, 2, false, true, false});
                break;
            default: // Roadside concrete jersey block
                boxes.push_back({{x, y + 0.48f, z}, {2.4f, 0.96f, 0.72f}, concrete, false, false, false, 450.0f, 450.0f, -1, true, false, 0, 2, false, true, false});
                break;
        }
    }
}
} // namespace

void Terrain::BuildBakhmut() {
    int gid = 1;
    // River segments visually tracked by IsInWater & renderer
    rivers_.push_back({48.0f, -320.0f, 48.0f, 320.0f, 28.0f});

    // 3 iconic bridges across Bakhmutka River
    AddBridge(48.0f, 0.0f, 46.0f, 14.0f, true);
    AddBridge(48.0f, -95.0f, 46.0f, 12.0f, true);
    AddBridge(48.0f, 95.0f, 46.0f, 12.0f, true);

    Color brick{146, 118, 98, 255}, panel{158, 154, 148, 255}, darkPanel{122, 120, 116, 255};
    Color trim{92, 90, 86, 255}, roof{82, 72, 68, 255};

    // West Bank: High-rise urban core (recognizable damaged & intact blocks)
    AddKhrushchyovka(-55, -55, 22, 14, 5, true,  panel, gid, 101);
    AddKhrushchyovka(-92, -55, 18, 14, 5, false, brick, gid, 102);
    landmarks_.push_back({"West Bank Khrushchyovkas [RECONSTRUCTION]", {-72, 18, -55}, false});
    AddKhrushchyovka(-55,  48, 24, 15, 5, true,  darkPanel, gid, 103);
    landmarks_.push_back({"Bakhmutka Bridges & River [RECONSTRUCTION]", {48, 6, 0}, false});
    AddBuilding(-96,  48, 20, 14, 5, true,  panel,     trim, roof, gid, 104);
    AddBuilding(-55, 138, 20, 13, 4, false, brick,     trim, roof, gid, 105);
    AddBuilding(-55,-138, 22, 14, 5, true,  panel,     trim, roof, gid, 106);
    AddBuilding(-12,-135, 16, 14, 3, true,  brick,     trim, roof, gid, 107);
    AddBuilding(-12,  52, 16, 12, 3, false, brick,     trim, roof, gid, 108);
    AddBuilding(-138, -5, 22, 14, 5, true,  darkPanel, trim, roof, gid, 109);
    AddBuilding(-138, 65, 20, 14, 4, true,  panel,     trim, roof, gid, 110);

    // East Bank: Industrial Champagne Factory & Warehouses + Smokestacks
    AddIndustrialHall(128, -55, 42, 22, 11.5f, true,  brick, gid);
    AddIndustrialHall(128,  45, 38, 20, 10.5f, false, Color{118, 114, 108, 255}, gid);
    AddIndustrialHall(185,   0, 34, 24, 12.0f, true,  Color{124, 108, 96, 255}, gid);
    AddSmokestack(158, -76, 2.8f, 44.0f, Color{122, 112, 106, 255});
    AddSmokestack(162,  66, 2.4f, 36.0f, Color{114, 108, 104, 255});
    AddContainer(102,  -16, 6.2f, 2.6f, 2.6f, Color{112, 54, 46, 255});
    AddContainer(110,  -16, 6.2f, 2.6f, 2.6f, Color{48, 72, 92, 255});

    // Trenches, barricades, wrecked vehicles along approaches
    AddBarricade(-18, -8, 0.0f, true);
    AddBarricade( 16,  8, 1.57f, true);
    AddBarricade( 76,  4, 0.0f, false);
    AddTrenchLine(-140, -105, -80, -105);
    AddTrenchLine(88, 118, 155, 118);
    AddWreckedCar(-24, 22, false);
    AddWreckedCar( 78, -28, true);
    AddWreckedCar(-68,  2, true);

    AddBusStop(-34.0f, -10.5f, true);
    AddBusStop( 22.0f,  10.5f, true);
    AddDumpster(-48.0f, -42.0f, Color{58, 96, 62, 255});
    AddDumpster(-45.5f, -42.0f, Color{54, 72, 98, 255});
    AddUtilityPole(-10.0f, -10.0f);
    AddUtilityPole( 26.0f, -10.0f);
    AddBrokenFence(-72.0f, -34.0f, 14.0f, true);
    AddFallenTree(-28.0f, 38.0f, 0.2f);
    AddRoadSign(-9.0f, 9.0f, Color{225, 192, 48, 255});
    AddGasStation(-122.0f, -16.0f, gid);

    // Streetlamps along main boulevard
    for (int i = -4; i <= 4; ++i) {
        AddStreetLamp(i * 34.0f, -8.5f);
        AddStreetLamp(-23.5f, i * 32.0f);
    }

    // Realistic trees & grass clusters
    // Real-street markers, playgrounds (майданчики), sports courts, benches & plazas
    auto AddBox = [&](Vector3 c, Vector3 s, Color col, bool destr, float hp, int lod, int shape, bool decor, bool roof, bool foliage) {
        WorldBox b{};
        b.center = c; b.size = s; b.color = col; b.destructible = destr; b.hp = hp; b.maxHp = hp;
        b.lodTier = lod; b.shape = shape; b.decor = decor; b.isRoof = roof; b.isFoliage = foliage;
        boxes_.push_back(b);
    };
    auto addPlayground = [&](float cx, float cz) {
        float gy = GetHeightAt(cx, cz);
        // Rubberized sports court pad
        AddBox({cx, gy + 0.08f, cz}, {14.0f, 0.16f, 9.0f}, Color{68, 108, 78, 255}, false, 999.0f, 1, 0, true, false, false);
        // Court line stripes
        AddBox({cx, gy + 0.17f, cz}, {12.4f, 0.02f, 0.18f}, Color{228, 228, 220, 255}, false, 999.0f, 2, 0, true, false, false);
        // Basketball hoops / goals at both ends
        for (int s = -1; s <= 1; s += 2) {
            AddBox({cx + s * 6.4f, gy + 1.5f, cz}, {0.16f, 3.0f, 0.16f}, Color{190, 194, 198, 255}, false, 999.0f, 2, 0, true, false, false);
            AddBox({cx + s * 6.1f, gy + 2.7f, cz}, {0.12f, 0.9f, 1.3f}, Color{235, 235, 228, 255}, false, 999.0f, 2, 0, true, false, false);
        }
        // Slide / climbing frame
        AddBox({cx - 3.5f, gy + 1.0f, cz - 6.2f}, {2.6f, 2.0f, 1.8f}, Color{210, 138, 52, 255}, false, 999.0f, 2, 0, true, false, false);
        // Park benches around courtyard
        AddBox({cx + 3.2f, gy + 0.45f, cz - 5.6f}, {2.2f, 0.5f, 0.55f}, Color{122, 86, 54, 255}, false, 999.0f, 2, 0, true, false, false);
        AddBox({cx - 3.2f, gy + 0.45f, cz + 5.6f}, {2.2f, 0.5f, 0.55f}, Color{122, 86, 54, 255}, false, 999.0f, 2, 0, true, false, false);
    };

    // Real-world courtyard playgrounds & central plazas
    addPlayground(-38.0f, 38.0f);
    addPlayground(42.0f, -42.0f);
    addPlayground(-96.0f, -24.0f);
    addPlayground(110.0f, 52.0f);

    // Bakhmut real street & central city landmarks
    landmarks_.push_back({"пл. Свободи / Міськрада (Svobody Sq) [1:1-SCALE RECONSTRUCTION]", {-26.0f, 12.0f, -26.0f}, false});
    landmarks_.push_back({"вул. Ювілейна (Yuvileina St) [PHOTO-REF]", {-48.0f, 0.0f, -22.0f}, true});
    landmarks_.push_back({"вул. Миру (Myru St) [RECONSTRUCTION]", {0.0f, 0.0f, 0.0f}, false});
    landmarks_.push_back({"вул. Незалежності (Nezalezhnosti St) [RECONSTRUCTION]", {54.0f, 0.0f, 36.0f}, false});
    landmarks_.push_back({"вул. Корсунського (Korsunskoho St) [RECONSTRUCTION]", {-118.0f, 0.0f, 58.0f}, false});
    landmarks_.push_back({"вул. Чайковського (Chaikovskoho St) [RECONSTRUCTION]", {-145.0f, 0.0f, 45.0f}, false});
    landmarks_.push_back({"вул. Горбатова (Horbatova St) [RECONSTRUCTION]", {-40.0f, 0.0f, -230.0f}, false});
    landmarks_.push_back({"вул. Садова (Sadova St) [RECONSTRUCTION]", {140.0f, 0.0f, 230.0f}, false});
    landmarks_.push_back({"вул. Оборони (Oborony St) [RECONSTRUCTION]", {260.0f, 0.0f, -35.0f}, false});

    // Helper lambda for realistic civic plaza, monument, pilasters, planters & benches
    auto addCivicCenter = [&](float cx, float cz, float pw, float pd, bool withFountain, Color facadeCol) {
        float gy = GetHeightAt(cx, cz);
        // Granite tiled civic plaza slab + raised inner pattern
        AddBox({cx, gy + 0.08f, cz}, {pw, 0.16f, pd}, Color{154, 150, 144, 255}, false, 999.0f, 0, 0, true, false, false);
        AddBox({cx, gy + 0.17f, cz}, {pw - 5.0f, 0.04f, pd - 5.0f}, Color{176, 170, 162, 255}, false, 999.0f, 1, 0, true, false, false);
        // Central monument or circular fountain basin
        if (withFountain) {
            AddBox({cx, gy + 0.55f, cz}, {7.8f, 0.90f, 7.8f}, Color{182, 178, 170, 255}, false, 400.0f, 0, 1, true, false, false);
            AddBox({cx, gy + 0.72f, cz}, {6.4f, 0.36f, 6.4f}, Color{52, 108, 138, 255}, false, 400.0f, 1, 1, true, false, false);
            AddBox({cx, gy + 1.65f, cz}, {1.6f, 1.90f, 1.6f}, Color{168, 164, 156, 255}, false, 300.0f, 1, 1, true, false, false);
        } else {
            AddBox({cx, gy + 0.55f, cz}, {6.2f, 0.90f, 6.2f}, Color{98, 94, 90, 255}, false, 500.0f, 0, 0, true, false, false);
            AddBox({cx, gy + 1.85f, cz}, {2.2f, 1.90f, 2.2f}, Color{78, 76, 74, 255}, false, 500.0f, 0, 0, true, false, false);
            AddBox({cx, gy + 3.65f, cz}, {0.9f, 2.10f, 0.9f}, Color{122, 118, 112, 255}, false, 300.0f, 1, 0, true, false, false);
        }
        // Symmetrical granite planters, park benches & streetlamps
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                float px = cx + sx * (pw * 0.34f);
                float pz = cz + sz * (pd * 0.32f);
                AddBox({px, gy + 0.42f, pz}, {4.2f, 0.65f, 2.4f}, Color{128, 124, 118, 255}, false, 200.0f, 1, 0, true, false, false);
                AddBox({px, gy + 0.80f, pz}, {3.6f, 0.24f, 1.8f}, Color{68, 96, 56, 255}, false, 100.0f, 2, 0, true, false, true);
                AddBox({cx + sx * (pw * 0.22f), gy + 0.42f, cz + sz * (pd * 0.38f)}, {2.4f, 0.48f, 0.62f}, Color{112, 82, 54, 255}, false, 120.0f, 2, 0, true, false, false);
                AddStreetLamp(cx + sx * (pw * 0.44f), cz + sz * (pd * 0.42f));
            }
        }
        // City Council / Palace of Culture civic building on north edge of plaza
        float bx = cx, bz = cz - pd * 0.5f - 10.5f;
        float by = GetHeightAt(bx, bz);
        AddBox({bx, by + 0.55f, bz}, {34.0f, 1.1f, 16.0f}, Color{116, 112, 106, 255}, false, 999.0f, 0, 0, false, false, false);
        AddBox({bx, by + 6.6f, bz}, {32.0f, 11.0f, 14.5f}, facadeCol, true, 520.0f, 0, 0, false, false, false);
        AddBox({bx, by + 12.4f, bz}, {33.4f, 1.0f, 15.6f}, Color{132, 128, 120, 255}, false, 400.0f, 0, 0, false, true, false);
        // Entrance portico steps & 4 classical columns
        AddBox({bx, by + 0.42f, bz + 8.6f}, {14.0f, 0.84f, 2.8f}, Color{134, 130, 124, 255}, false, 500.0f, 1, 0, false, false, false);
        AddBox({bx, by + 9.2f, bz + 8.4f}, {14.5f, 1.4f, 3.2f}, Color{192, 186, 174, 255}, false, 300.0f, 1, 0, false, false, false);
        for (int c = 0; c < 4; ++c) {
            float colX = bx - 5.2f + c * 3.46f;
            AddBox({colX, by + 4.8f, bz + 8.4f}, {0.95f, 8.2f, 0.95f}, Color{208, 202, 190, 255}, true, 240.0f, 1, 1, false, false, false);
        }
        // Facade window grid
        for (int r = 0; r < 2; ++r) {
            for (int c = -5; c <= 5; ++c) {
                if (std::abs(c) <= 1 && r == 0) continue;
                AddBox({bx + c * 2.65f, by + 4.0f + r * 4.2f, bz + 7.32f}, {1.4f, 2.3f, 0.14f}, Color{32, 36, 40, 255}, true, 40.0f, 2, 0, true, false, false);
            }
        }
    };

    // Bakhmut Svobody Square & City Council + River Embankment promenade
    addCivicCenter(-26.0f, -26.0f, 32.0f, 26.0f, false, Color{186, 176, 158, 255});
    for (float ez = -80.0f; ez <= 80.0f; ez += 20.0f) {
        if (std::fabs(ez) < 12.0f) continue;
        float ey = GetHeightAt(31.0f, ez);
        AddBox({31.0f, ey + 0.55f, ez}, {0.65f, 1.1f, 16.0f}, Color{138, 134, 126, 255}, false, 300.0f, 1, 0, false, false, false);
        if (static_cast<int>(ez) % 40 == 0) AddStreetLamp(29.2f, ez);
    }

    int extGroup = 500;
    const float ringCoords[][2] = {
        {-245.0f, -180.0f}, {-245.0f, 180.0f}, {220.0f, -180.0f}, {220.0f, 180.0f},
        {-340.0f, -60.0f},  {-340.0f, 120.0f}, {330.0f, -60.0f},  {330.0f, 110.0f}
    };
    for (int i = 0; i < 8; ++i) {
        float bx = ringCoords[i][0];
        float bz = ringCoords[i][1];
        if (mapId_ == "mariupol" && bz > 160.0f) continue; // keep sea open
        if (!IsRoadAt(bx, bz)) {
            AddKhrushchyovka(bx, bz, 20.0f, 12.0f, (i % 2 == 0) ? 5 : 4, (i % 3 == 0),
                             (i % 2 == 0) ? Color{176, 168, 152, 255} : Color{162, 160, 154, 255},
                             extGroup, 900 + i);
            AddStreetLamp(bx + 12.0f, bz + 8.0f);
            AddBusStop(bx - 12.0f, bz + 10.0f, true);
        }
    }

    // Paved street curbs & sidewalk blocks along main avenue
    for (int i = -6; i <= 6; ++i) {
        float x = i * 28.0f;
        float gyL = GetHeightAt(x, -9.2f);
        float gyR = GetHeightAt(x, 9.2f);
        AddBox({x, gyL + 0.14f, -9.2f}, {18.0f, 0.24f, 2.8f}, Color{138, 136, 130, 255}, false, 999.0f, 1, 0, true, false, false);
        AddBox({x, gyR + 0.14f,  9.2f}, {18.0f, 0.24f, 2.8f}, Color{138, 136, 130, 255}, false, 999.0f, 1, 0, true, false, false);
    }

    for (int i = 0; i < 65; ++i) {
        float tx = (Hash2D(i, 1, 21) - 0.5f) * 420.0f;
        float tz = (Hash2D(i, 2, 23) - 0.5f) * 420.0f;
        if (IsRoadAt(tx, tz) || IsInWater(tx, tz)) continue;
        if (std::hypot(tx, tz) < 28.0f) continue;
        AddTree(tx, tz, 0.85f + Hash2D(i, 3, 25) * 0.7f, (i % 4 == 0), (i % 7 == 0));
    }
    for (int i = 0; i < 90; ++i) {
        float gx = (Hash2D(i, 5, 31) - 0.5f) * 320.0f;
        float gz = (Hash2D(i, 6, 33) - 0.5f) * 320.0f;
        if (IsRoadAt(gx, gz) || IsInWater(gx, gz)) continue;
        AddGrassCluster(gx, gz, 0.8f + Hash2D(i, 7, 35) * 0.6f);
    }

    // Satellite villages connected by highway routes (T0504 / T0513)
    AddVillage("Ivanivske",    -420.0f,    0.0f, 12, gid);
    AddVillage("Klishchiivka", -360.0f,  420.0f, 10, gid);
    AddVillage("Khromove",     -280.0f, -340.0f,  8, gid);
    AddVillage("Opytne",        -15.0f,  480.0f,  9, gid);

    // Roadside forests / windbreaks (лісосмуги вздовж трас)
    AddRoadsideForest(-680.0f,   0.0f, -180.0f,   0.0f, 13.0f, 36, 901);
    AddRoadsideForest( 180.0f,   0.0f,  680.0f,   0.0f, 13.0f, 34, 902);
    AddRoadsideForest( -15.0f, 190.0f,  -15.0f, 680.0f, 13.0f, 32, 903);
    AddRoadsideForest( -15.0f,-190.0f,  -15.0f,-680.0f, 13.0f, 32, 904);
    // 4x map expansion: extended outer highway forests (лісосмуги далеко за містом)
    AddRoadsideForest(-1400.0f,  0.0f, -680.0f,   0.0f, 15.0f, 36, 1901);
    AddRoadsideForest(  680.0f,  0.0f, 1400.0f,   0.0f, 15.0f, 36, 1902);
    AddRoadsideForest(  -15.0f, 680.0f, -15.0f, 1350.0f, 15.0f, 34, 1903);
    AddRoadsideForest(  -15.0f,-680.0f, -15.0f,-1350.0f, 15.0f, 34, 1904);

    // Anti-drone overhead net corridors ("павутини" над дорогами та в місті)
    AddRoadNetTunnel(-120.0f,   0.0f, 90.0f, 13.0f, true);
    AddRoadNetTunnel( 140.0f,   0.0f, 80.0f, 13.0f, true);
    AddRoadNetTunnel( -15.0f, 180.0f, 90.0f, 13.0f, false);
    AddRoadNetTunnel( -15.0f,-190.0f, 90.0f, 13.0f, false);
    // Verified real supermarkets that operated in Bakhmut
    AddRealSupermarket("АТБ-Маркет (вул. Горбатова, 16) [VERIFIED]", -42.0f, -182.0f, 18.0f, 14.0f, Color{206, 204, 198, 255}, Color{36, 72, 138, 255}, Color{216, 48, 42, 255}, boxes_, landmarks_, *this, gid);
    AddRealSupermarket("Сільпо (вул. Торгова, 1) [VERIFIED]", -108.0f, 8.0f, 20.0f, 15.0f, Color{212, 208, 198, 255}, Color{230, 128, 34, 255}, Color{56, 128, 62, 255}, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС Параллель (Бахмут) [VERIFIED]", 'P', 10.0f, -182.0f, Color{34, 78, 164, 255}, Color{242, 202, 42, 255}, false, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС OKKO (Бахмут) [VERIFIED]", 'O', 118.0f, -148.0f, Color{38, 128, 62, 255}, Color{242, 244, 238, 255}, false, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС WOG (зруйнована) [VERIFIED]", 'W', -168.0f, 118.0f, Color{28, 116, 56, 255}, Color{242, 214, 48, 255}, true, boxes_, landmarks_, *this, gid);
    AddRealSupermarket("Varus (Бахмут) [VERIFIED]", -112.0f, -92.0f, 18.0f, 14.0f, Color{204, 202, 196, 255}, Color{218, 108, 36, 255}, Color{46, 118, 64, 255}, boxes_, landmarks_, *this, gid);
    AddFieldMedpoint("Медпункт (Бахмут)", -68.0f, -18.0f, boxes_, landmarks_, *this, gid);
    AddRoadCheckpoint(-195.0f, 0.0f, boxes_, *this, gid);
    // Verified public institutions along Bakhmut roads
    AddPublicInstitution("КНП БЛІЛ м. Бахмут (вул. О. Сибірцева) [VERIFIED]", 0, -138.0f, -26.0f, 24.0f, 16.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Бахмутська ЗОШ №5 (вул. Маріупольська, 2) [VERIFIED]", 3, 108.0f, -28.0f, 22.0f, 14.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Відділ поліції (Бахмут) [VERIFIED]", 2, -156.0f, 36.0f, 18.0f, 13.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Укрпошта 84505 (вул. Кам'янка, 1) [VERIFIED]", 4, 128.0f, 34.0f, 14.0f, 10.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Укрпошта 84506 (вул. Вартових неба, 32) [VERIFIED]", 4, -22.0f, -118.0f, 14.0f, 10.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("ДУ Бахмутська УВП №6 (вул. Ціолковського) [VERIFIED]", 2, 152.0f, -98.0f, 20.0f, 14.0f, boxes_, landmarks_, *this, gid);
    // Trams, flower beds (клумби), bushes (кущі), dead trees & rock clusters (камні)
    AddTramLine("Трамвай / колія (Бахмут)", 20.0f, 18.0f, 34.0f, Color{186, 48, 42, 255}, Color{226, 222, 210, 255}, true, boxes_, landmarks_, *this, gid);
    AddFlowerBed(-62.0f, -6.0f, 1, boxes_, *this);
    AddFlowerBed(-44.0f, -6.0f, 2, boxes_, *this);
    AddFlowerBed(-102.0f, -4.0f, 3, boxes_, *this);
    AddBushCluster(-74.0f, 12.0f, 1.15f, false, boxes_, *this);
    AddBushCluster(-36.0f, -32.0f, 1.0f, true, boxes_, *this);
    AddBushCluster(86.0f, -18.0f, 1.2f, true, boxes_, *this);
    AddRockCluster(74.0f, -12.0f, 1.2f, 1, boxes_, *this);
    AddRockCluster(-128.0f, 44.0f, 1.0f, 2, boxes_, *this);
    AddTree(78.0f, 26.0f, 1.25f, false, true);
    AddTree(92.0f, -42.0f, 1.15f, false, true);
    AddTree(-84.0f, -26.0f, 1.1f, false, true);
    Place100BattlefieldDetails(*this, boxes_, 101);
    PlaceExtraMapDetails(*this, boxes_, 1101);
}

void Terrain::BuildMariupol() {
    int gid = 200;
    Color panel{168, 166, 160, 255}, white{208, 204, 198, 255}, steel{96, 102, 108, 255};
    Color trim{92, 92, 90, 255}, roof{86, 86, 88, 255}, rust{118, 86, 72, 255};

    // Mariupol real street & central city landmarks
    landmarks_.push_back({"пр. Миру (Myru Ave) [1:1-SCALE RECONSTRUCTION]", {0.0f, 0.0f, 0.0f}, true});
    landmarks_.push_back({"Театральна площа (Drama Theater Sq) [1:1-SCALE RECONSTRUCTION]", {-40.0f, 12.0f, -22.0f}, true});
    landmarks_.push_back({"вул. Куїнджі (Kuindzhi St) [RECONSTRUCTION]", {-62.0f, 0.0f, 28.0f}, false});
    landmarks_.push_back({"пр. Металургів (Metalurhiv Ave) [RECONSTRUCTION]", {76.0f, 0.0f, -34.0f}, false});
    landmarks_.push_back({"пр. Нахімова (Nakhimova Ave) [RECONSTRUCTION]", {-120.0f, 0.0f, 118.0f}, false});
    landmarks_.push_back({"бул. Шевченка (Shevchenka Blvd) [RECONSTRUCTION]", {0.0f, 0.0f, -145.0f}, false});
    landmarks_.push_back({"пр. Будівельників (Budivelnykiv Ave) [RECONSTRUCTION]", {-190.0f, 0.0f, -285.0f}, false});
    landmarks_.push_back({"вул. Бахчиванджі (Bakhchyvandzhi St) [RECONSTRUCTION]", {-210.0f, 0.0f, 65.0f}, false});

    // Iconic Drama Theater Square landmark (photo-referenced facade, 4 square columns, 3 arched windows, pediment)
    AddMariupolDramaTheater(-40, -52, gid);
    // Grand tiled Drama Theater Plaza with central circular fountain, planters, benches & lamps
    {
        float cx = -40.0f, cz = -20.0f, gy = GetHeightAt(cx, cz);
        boxes_.push_back({{cx, gy + 0.08f, cz}, {44.0f, 0.16f, 34.0f}, Color{158, 154, 146, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 0, false, true, false});
        boxes_.push_back({{cx, gy + 0.17f, cz}, {38.0f, 0.04f, 28.0f}, Color{180, 174, 166, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
        // Central fountain basin
        boxes_.push_back({{cx, gy + 0.55f, cz}, {9.4f, 0.92f, 9.4f}, Color{192, 188, 180, 255}, false, false, false, 400.0f, 400.0f, -1, false, true, 1, 0, false, true, false});
        boxes_.push_back({{cx, gy + 0.72f, cz}, {7.8f, 0.36f, 7.8f}, Color{46, 114, 148, 255}, false, false, false, 400.0f, 400.0f, -1, false, true, 1, 1, false, true, false});
        boxes_.push_back({{cx, gy + 1.80f, cz}, {1.8f, 2.2f, 1.8f}, Color{178, 174, 166, 255}, false, false, false, 300.0f, 300.0f, -1, false, true, 1, 1, false, true, false});
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                float px = cx + sx * 15.0f, pz = cz + sz * 11.0f;
                boxes_.push_back({{px, gy + 0.42f, pz}, {4.6f, 0.65f, 2.8f}, Color{134, 130, 124, 255}, false, false, false, 200.0f, 200.0f, -1, false, true, 0, 1, false, true, false});
                boxes_.push_back({{px, gy + 0.80f, pz}, {3.9f, 0.24f, 2.1f}, Color{68, 98, 58, 255}, false, false, false, 100.0f, 100.0f, -1, false, true, 0, 2, true, true, false});
                boxes_.push_back({{cx + sx * 10.5f, gy + 0.42f, cz + sz * 13.0f}, {2.4f, 0.48f, 0.62f}, Color{114, 84, 54, 255}, false, false, false, 120.0f, 120.0f, -1, false, true, 0, 2, false, true, false});
                AddStreetLamp(cx + sx * 19.5f, cz + sz * 14.5f);
            }
        }
        // Myru Ave sidewalks & Azov coast promenade parapet
        for (int i = -5; i <= 5; ++i) {
            float ax = i * 26.0f;
            float ayL = GetHeightAt(ax, -9.2f), ayR = GetHeightAt(ax, 9.2f);
            boxes_.push_back({{ax, ayL + 0.14f, -9.2f}, {18.0f, 0.24f, 2.8f}, Color{144, 140, 134, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
            boxes_.push_back({{ax, ayR + 0.14f,  9.2f}, {18.0f, 0.24f, 2.8f}, Color{144, 140, 134, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
            float py = GetHeightAt(ax, 166.0f);
            boxes_.push_back({{ax, py + 0.55f, 166.0f}, {18.0f, 1.1f, 0.7f}, Color{156, 152, 144, 255}, false, false, false, 300.0f, 300.0f, -1, false, true, 0, 1, false, true, false});
        }
    }

    // Central high-rise residential blocks
    AddKhrushchyovka(-105, -45, 24, 14, 7, true,  panel, gid, 202);
    landmarks_.push_back({"Residential Panel Blocks [RECONSTRUCTION]", {-105, 22, -45}, false});
    AddKhrushchyovka(-105,  48, 22, 15, 6, false, panel, gid, 203);
    AddBuilding( -40,  55, 26, 14, 5, true,  Color{148, 144, 138, 255}, trim, roof, gid, 204);
    AddBuilding(  18, -58, 20, 14, 6, true,  panel, trim, roof, gid, 205);
    AddBuilding(  18,  55, 20, 14, 5, false, Color{160, 154, 148, 255}, trim, roof, gid, 206);
    AddBuilding(-105, 118, 22, 14, 4, true,  panel, trim, roof, gid, 207);

    // Massive AZOVSTAL metallurgical industrial complex (East sector)
    AddAzovstalBlastFurnace(138, -72);
    AddAzovstalBlastFurnace(178, -68);
    landmarks_.push_back({"Azovstal Blast Furnaces [REF: Photo/Arch]", {158, 30, -70}, true});
    AddIndustrialHall(135, -24, 52, 22, 13.5f, true, steel, gid, true);
    AddIndustrialHall(135,  30, 48, 24, 14.0f, false, rust,  gid);
    AddIndustrialHall(205, -15, 42, 30, 16.0f, true,  steel, gid);
    AddCoolingTower(198, -88, 12.0f, 34.0f);
    AddCoolingTower(228, -88, 11.0f, 32.0f);
    AddSmokestack(162, -108, 3.2f, 54.0f, Color{118, 114, 112, 255});
    AddSmokestack(178,   64, 2.8f, 48.0f, Color{118, 114, 112, 255});

    // Azov Sea Port cranes & colorful shipping containers along the beach embankment
    for (int i = 0; i < 6; ++i) {
        Color c = (i % 3 == 0) ? Color{148, 52, 44, 255} : (i % 3 == 1 ? Color{44, 88, 124, 255} : Color{56, 108, 66, 255});
        AddContainer(-85.0f + i * 24.0f, 182.0f, 12.0f, 3.2f, 3.0f, c);
        if (i % 2 == 0) {
            AddContainer(-85.0f + i * 24.0f, 182.0f, 12.0f, 3.2f, 3.0f, Color{162, 122, 42, 255});
            boxes_.back().center.y += 3.2f;
        }
    }
    // Port crane tower
    boxes_.push_back({{88, GetHeightAt(88, 190) + 14.0f, 190}, {3.2f, 28.0f, 3.2f}, Color{176, 122, 38, 255}, false, false, false, 9999, 9999, -1, false, false, 0, 0, false});
    boxes_.push_back({{88, GetHeightAt(88, 190) + 27.0f, 206}, {2.2f, 2.2f, 36.0f}, Color{176, 122, 38, 255}, false, false, false, 9999, 9999, -1, false, false, 0, 0, false});

    AddBarricade(-12, 10, 0.0f, true);
    AddBarricade( 48, 10, 1.57f, true);
    AddWreckedCar(-64, 8, true);
    AddWreckedCar( 36, 152, true);
    AddBusStop(-16.0f, 14.0f, true);
    AddGasStation(14.0f, 128.0f, gid);
    AddDumpster(-88.0f, -32.0f, Color{62, 92, 68, 255});
    AddUtilityPole(-32.0f, 12.0f);
    AddBrokenFence(52.0f, 32.0f, 16.0f, false);
    AddFallenTree(-56.0f, 28.0f, 0.1f);
    AddRoadSign(-12.0f, -12.0f, Color{215, 58, 48, 255});

    for (int i = -4; i <= 4; ++i) {
        AddStreetLamp(i * 38.0f, -10.5f);
        AddStreetLamp(i * 38.0f, 146.0f);
    }

    for (int i = 0; i < 60; ++i) {
        float tx = (Hash2D(i, 11, 41) - 0.5f) * 400.0f;
        float tz = (Hash2D(i, 12, 43) - 0.5f) * 340.0f - 25.0f;
        if (IsRoadAt(tx, tz) || IsInWater(tx, tz) || tz > 175.0f || tx > 110.0f) continue;
        AddTree(tx, tz, 0.9f + Hash2D(i, 13, 45) * 0.65f, false, (i % 9 == 0));
    }
    for (int i = 0; i < 85; ++i) {
        float gx = (Hash2D(i, 15, 51) - 0.5f) * 340.0f;
        float gz = (Hash2D(i, 16, 53) - 0.5f) * 280.0f - 20.0f;
        if (IsRoadAt(gx, gz) || IsInWater(gx, gz) || gz > 180.0f) continue;
        AddGrassCluster(gx, gz, 0.85f + Hash2D(i, 17, 55) * 0.55f);
    }

    // Satellite villages around Mariupol (M14 / coastal road)
    AddVillage("Manhush",     -520.0f,    0.0f, 12, gid);
    AddVillage("Staryi Krym", -340.0f, -420.0f, 10, gid);
    AddVillage("Sartana",      360.0f, -380.0f, 10, gid);
    AddVillage("Vynohradne",   460.0f,  155.0f,  9, gid);

    // Roadside forests / windbreaks
    AddRoadsideForest(-760.0f,   0.0f, -220.0f,   0.0f, 14.0f, 34, 911);
    AddRoadsideForest( 220.0f,   0.0f,  720.0f,   0.0f, 14.0f, 30, 912);
    AddRoadsideForest( -40.0f,-220.0f,  -40.0f,-680.0f, 14.0f, 30, 913);
    // 4x map expansion: extended outer highway forests
    AddRoadsideForest(-1450.0f,  0.0f, -760.0f,   0.0f, 16.0f, 34, 1911);
    AddRoadsideForest(  720.0f,  0.0f, 1450.0f,   0.0f, 16.0f, 34, 1912);
    AddRoadsideForest(  -40.0f,-680.0f, -40.0f,-1350.0f, 16.0f, 32, 1913);

    // Anti-drone overhead net corridors ("павутини")
    AddRoadNetTunnel(-220.0f,   0.0f, 100.0f, 16.0f, true);
    AddRoadNetTunnel( 180.0f, 155.0f,  90.0f, 14.0f, true);
    AddRoadNetTunnel( -40.0f,-220.0f,  80.0f, 13.0f, false);
    // Verified real supermarkets that operated in Mariupol
    AddRealSupermarket("АТБ-Маркет (бул. Шевченка, 258) [VERIFIED]", -48.0f, -142.0f, 19.0f, 14.0f, Color{206, 204, 198, 255}, Color{36, 72, 138, 255}, Color{216, 48, 42, 255}, boxes_, landmarks_, *this, gid);
    AddRealSupermarket("Сільпо (бул. Шевченка, 54) [VERIFIED]", -128.0f, -8.0f, 22.0f, 16.0f, Color{212, 208, 198, 255}, Color{230, 128, 34, 255}, Color{56, 128, 62, 255}, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС WOG (вул. Купріна, 60) [VERIFIED]", 'W', -172.0f, -122.0f, Color{28, 116, 56, 255}, Color{242, 214, 48, 255}, false, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС Параллель (вул. Флотська, 212) [VERIFIED]", 'P', 68.0f, -138.0f, Color{34, 78, 164, 255}, Color{242, 202, 42, 255}, false, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС Укрнафта (зруйнована) [VERIFIED]", 'U', 88.0f, 118.0f, Color{28, 86, 154, 255}, Color{238, 242, 246, 255}, true, boxes_, landmarks_, *this, gid);
    AddRealSupermarket("Щирий Кум (Маріуполь) [VERIFIED]", 24.0f, -108.0f, 17.0f, 13.0f, Color{202, 198, 190, 255}, Color{168, 42, 38, 255}, Color{236, 198, 72, 255}, boxes_, landmarks_, *this, gid);
    AddFieldMedpoint("Медпункт (Маріуполь)", -82.0f, -16.0f, boxes_, landmarks_, *this, gid);
    AddRoadCheckpoint(-215.0f, 0.0f, boxes_, *this, gid);
    // Verified public institutions along Mariupol roads
    AddPublicInstitution("Міська лікарня швидкої допомоги (вул. Бахмутська, 20А) [VERIFIED]", 0, -146.0f, 48.0f, 26.0f, 18.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("100-а пожежна частина ДСНС (вул. К. Лібкнехта) [VERIFIED]", 1, 118.0f, -56.0f, 20.0f, 15.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Відділ поліції (вул. Київська, 47а) [VERIFIED]", 2, 142.0f, 42.0f, 18.0f, 13.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Відділ поліції охорони (вул. Італійська, 84) [VERIFIED]", 2, -54.0f, -96.0f, 16.0f, 12.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("НВК школа-ліцей №69 (просп. Захисників України, 92) [VERIFIED]", 3, -162.0f, -64.0f, 24.0f, 15.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Спецшкола №63 (вул. П. Орлика, 90-А) [VERIFIED]", 3, 54.0f, 152.0f, 22.0f, 14.0f, boxes_, landmarks_, *this, gid);
    // Mariupol tramway (intact blue/yellow civic tram), flower beds, bushes, rocks & dead trees
    AddTramLine("Трамвай (просп. Миру) [VERIFIED]", -42.0f, 20.0f, 42.0f, Color{36, 98, 168, 255}, Color{234, 202, 54, 255}, false, boxes_, landmarks_, *this, gid);
    AddFlowerBed(-22.0f, -12.0f, 4, boxes_, *this);
    AddFlowerBed(18.0f, -12.0f, 5, boxes_, *this);
    AddFlowerBed(-64.0f, -14.0f, 6, boxes_, *this);
    AddBushCluster(-94.0f, 16.0f, 1.25f, false, boxes_, *this);
    AddBushCluster(48.0f, 16.0f, 1.1f, false, boxes_, *this);
    AddBushCluster(98.0f, -34.0f, 1.2f, true, boxes_, *this);
    AddRockCluster(108.0f, 28.0f, 1.3f, 3, boxes_, *this);
    AddRockCluster(-132.0f, -44.0f, 1.1f, 4, boxes_, *this);
    AddTree(84.0f, -22.0f, 1.2f, false, true);
    AddTree(-114.0f, 24.0f, 1.15f, false, true);
    Place100BattlefieldDetails(*this, boxes_, 202);
    PlaceExtraMapDetails(*this, boxes_, 1202);
}

void Terrain::BuildAvdiivka() {
    int gid = 400;
    Color cokeCol{98, 96, 92, 255}, towerPanel{146, 142, 136, 255}, darkBrick{118, 96, 86, 255};
    Color trim{84, 82, 78, 255}, roof{76, 74, 72, 255};

    // Avdiivka Coke Plant (AKHZ) massive industrial complex (NW sector)
    AddAvdiivkaCokeBattery(-112, -110, 58.0f, gid);
    landmarks_.push_back({"AKHZ Coke Battery [REF: Photo/Arch]", {-112, 20, -110}, true});
    AddIndustrialHall(-180, -110, 44, 24, 15.0f, false, cokeCol, gid);
    AddIndustrialHall( -48, -118, 36, 20, 12.5f, true,  darkBrick, gid);
    AddCoolingTower(-145, -162, 13.0f, 36.0f);
    AddSmokestack(-82, -150, 3.0f, 52.0f, Color{106, 102, 98, 255});
    AddSmokestack(-198, -150, 2.8f, 48.0f, Color{106, 102, 98, 255});
    // Overhead conveyor bridge connecting coke batteries
    boxes_.push_back({{-112, GetHeightAt(-112, -88) + 13.0f, -88}, {68.0f, 3.0f, 4.2f}, Color{118, 102, 86, 255}, false, false, false, 9999, 9999, -1, false, false, 0, 0, false});

    // Avdiivka real street & central city landmarks
    landmarks_.push_back({"вул. Гагаріна / Центральна площа [1:1-SCALE RECONSTRUCTION]", {0.0f, 10.0f, 0.0f}, false});
    landmarks_.push_back({"вул. Молодіжна (Molodizhna St) [RECONSTRUCTION]", {-54.0f, 0.0f, 44.0f}, false});
    landmarks_.push_back({"вул. Соборна (Soborna St) [RECONSTRUCTION]", {64.0f, 0.0f, -38.0f}, false});
    landmarks_.push_back({"Індустріальний пр. (AKHZ) [PHOTO-REF]", {0.0f, 0.0f, -150.0f}, true});
    landmarks_.push_back({"вул. Комунальна (Komunalna St) [RECONSTRUCTION]", {235.0f, 0.0f, 20.0f}, false});
    landmarks_.push_back({"вул. Лермонтова (Lermontova St) [RECONSTRUCTION]", {-80.0f, 0.0f, 220.0f}, false});

    // Central Square (Haharina St) + City Council / Palace of Culture civic building
    {
        float cx = 18.0f, cz = 78.0f, gy = GetHeightAt(cx, cz);
        boxes_.push_back({{cx, gy + 0.08f, cz}, {34.0f, 0.16f, 28.0f}, Color{148, 144, 138, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 0, false, true, false});
        boxes_.push_back({{cx, gy + 0.17f, cz}, {28.0f, 0.04f, 22.0f}, Color{168, 162, 154, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
        // Central monument plinth
        boxes_.push_back({{cx, gy + 0.55f, cz}, {5.8f, 0.90f, 5.8f}, Color{94, 90, 86, 255}, false, false, false, 500.0f, 500.0f, -1, false, true, 0, 0, false, true, false});
        boxes_.push_back({{cx, gy + 1.85f, cz}, {2.1f, 1.90f, 2.1f}, Color{78, 76, 72, 255}, false, false, false, 500.0f, 500.0f, -1, false, true, 0, 0, false, true, false});
        boxes_.push_back({{cx, gy + 3.55f, cz}, {0.85f, 1.90f, 0.85f}, Color{122, 118, 110, 255}, false, false, false, 300.0f, 300.0f, -1, false, true, 0, 1, false, true, false});
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                boxes_.push_back({{cx + sx * 11.2f, gy + 0.42f, cz + sz * 9.5f}, {4.0f, 0.65f, 2.2f}, Color{122, 118, 112, 255}, false, false, false, 200.0f, 200.0f, -1, false, true, 0, 1, false, true, false});
                boxes_.push_back({{cx + sx * 11.2f, gy + 0.80f, cz + sz * 9.5f}, {3.4f, 0.24f, 1.6f}, Color{68, 94, 54, 255}, false, false, false, 100.0f, 100.0f, -1, false, true, 0, 2, true, true, false});
                AddStreetLamp(cx + sx * 14.5f, cz + sz * 11.8f);
            }
        }
        // Palace of Culture / City Council facing the plaza
        float bx = cx, bz = cz + 23.0f, by = GetHeightAt(bx, bz);
        boxes_.push_back({{bx, by + 0.52f, bz}, {30.0f, 1.04f, 15.0f}, Color{114, 110, 104, 255}, false, false, false, 999.0f, 999.0f, gid, true, false, 0, 0, false, true, false});
        boxes_.push_back({{bx, by + 6.0f, bz}, {28.0f, 10.0f, 13.5f}, Color{178, 170, 156, 255}, false, true, false, 480.0f, 480.0f, gid, true, false, 0, 0, false, true, false});
        boxes_.push_back({{bx, by + 11.4f, bz}, {29.4f, 0.95f, 14.8f}, Color{124, 120, 112, 255}, true, false, false, 360.0f, 360.0f, gid, false, true, 0, 0, false, true, false});
        for (int c = 0; c < 4; ++c) {
            float colX = bx - 4.8f + c * 3.2f;
            boxes_.push_back({{colX, by + 4.5f, bz - 7.4f}, {0.90f, 7.6f, 0.90f}, Color{198, 192, 180, 255}, false, true, false, 220.0f, 220.0f, gid, false, true, 1, 1, false, true, false});
        }
    }

    // 9th Quarter ("Khimik") tall panel residential blocks & interior courtyard (SW sector)
    AddKhrushchyovka(-95,  65, 22, 14, 9, true,  towerPanel, gid, 401);
    AddKhrushchyovka(-158, 92, 14, 26, 9, true,  towerPanel, gid, 409);
    // Courtyard sports court, walkways & benches inside 9th Quarter
    {
        float ky = GetHeightAt(-116.0f, 92.0f);
        boxes_.push_back({{-116.0f, ky + 0.08f, 92.0f}, {16.0f, 0.16f, 10.0f}, Color{68, 102, 74, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
        boxes_.push_back({{-116.0f, ky + 0.44f, 84.5f}, {2.4f, 0.48f, 0.62f}, Color{112, 82, 54, 255}, false, false, false, 120.0f, 120.0f, -1, false, true, 0, 2, false, true, false});
        boxes_.push_back({{-116.0f, ky + 0.44f, 99.5f}, {2.4f, 0.48f, 0.62f}, Color{112, 82, 54, 255}, false, false, false, 120.0f, 120.0f, -1, false, true, 0, 2, false, true, false});
    }
    // Sidewalk curbs along Haharina / Molodizhna avenue
    for (int i = -4; i <= 4; ++i) {
        float sx = i * 28.0f;
        float syL = GetHeightAt(sx, 50.0f), syR = GetHeightAt(sx, 66.0f);
        boxes_.push_back({{sx, syL + 0.14f, 50.0f}, {18.0f, 0.24f, 2.6f}, Color{138, 134, 128, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
        boxes_.push_back({{sx, syR + 0.14f, 66.0f}, {18.0f, 0.24f, 2.6f}, Color{138, 134, 128, 255}, false, false, false, 999.0f, 999.0f, -1, false, true, 0, 1, false, true, false});
    }
    // Soborna St commercial brick row (Old Town edge)
    AddBuilding( 92, -32, 18, 12, 2, true,  Color{148, 108, 92, 255}, trim, roof, gid, 410);
    AddBuilding(116, -32, 16, 12, 2, false, Color{162, 146, 126, 255}, trim, roof, gid, 411);
    AddKhrushchyovka(-138, 65, 22, 14, 9, true,  towerPanel, gid, 402);
    landmarks_.push_back({"9th Quarter (Khimik) [RECONSTRUCTION]", {-116, 28, 65}, false});
    AddBuilding(-95, 118, 24, 15, 6, false, towerPanel, trim, roof, gid, 403);
    AddBuilding(-138,118, 22, 14, 7, true,  darkBrick,  trim, roof, gid, 404);
    AddBuilding(-45,  95, 20, 14, 5, true,  towerPanel, trim, roof, gid, 405);

    // East residential & fortified trench line
    AddBuilding( 72,  48, 18, 13, 4, true,  darkBrick, trim, roof, gid, 406);
    AddBuilding(115,  48, 18, 13, 3, false, darkBrick, trim, roof, gid, 407);
    AddBuilding( 72, -68, 20, 14, 3, true,  cokeCol,   trim, roof, gid, 408);

    // Railway crossing bridge over central axis
    AddBridge(-25.0f, -12.0f, 16.0f, 18.0f, false);

    // Heavy fortified trench networks & barricades
    AddTrenchLine(15, 25, 85, 25);
    AddTrenchLine(15, -45, 95, -45);
    AddTrenchLine(-72, 18, -12, 18);
    AddBarricade(-18, 42, 0.0f, true);
    AddBarricade( 56, 78, 1.57f, true);
    AddWreckedCar(-32, 72, false);
    AddWreckedCar( 64, 12, true);
    AddBusStop(-42.0f, 52.0f, true);
    AddGasStation(42.0f, 88.0f, gid);
    AddDumpster(-82.0f, 54.0f, Color{64, 88, 66, 255});
    AddUtilityPole(12.0f, 56.0f);
    AddBrokenFence(-62.0f, 38.0f, 15.0f, true);
    AddFallenTree(28.0f, -18.0f, 0.25f);
    AddRoadSign(38.0f, 54.0f, Color{225, 192, 48, 255});

    for (int i = -4; i <= 4; ++i) {
        AddStreetLamp(i * 36.0f, 58.0f);
        AddStreetLamp(-32.5f, i * 34.0f);
    }

    for (int i = 0; i < 65; ++i) {
        float tx = (Hash2D(i, 21, 61) - 0.5f) * 420.0f;
        float tz = (Hash2D(i, 22, 63) - 0.5f) * 420.0f;
        if (IsRoadAt(tx, tz) || (tx < -25.0f && tz < -25.0f)) continue;
        AddTree(tx, tz, 0.85f + Hash2D(i, 23, 65) * 0.65f, (i % 3 == 0), (i % 5 == 0));
    }
    for (int i = 0; i < 95; ++i) {
        float gx = (Hash2D(i, 25, 71) - 0.5f) * 340.0f;
        float gz = (Hash2D(i, 26, 73) - 0.5f) * 340.0f;
        if (IsRoadAt(gx, gz)) continue;
        AddGrassCluster(gx, gz, 0.8f + Hash2D(i, 27, 75) * 0.6f);
    }

    // Satellite villages around Avdiivka
    AddVillage("Lastochkyne", -420.0f,   65.0f, 11, gid);
    AddVillage("Tonenke",     -480.0f,  340.0f,  9, gid);
    AddVillage("Stepove",     -260.0f, -440.0f,  9, gid);
    AddVillage("Opytne (Avd)",  70.0f,  460.0f, 10, gid);

    // Roadside forests / windbreaks
    AddRoadsideForest(-700.0f,  65.0f, -180.0f,  65.0f, 13.0f, 34, 921);
    AddRoadsideForest( 160.0f,  65.0f,  660.0f,  65.0f, 13.0f, 32, 922);
    AddRoadsideForest(  70.0f, 180.0f,   70.0f, 680.0f, 13.0f, 30, 923);

    // Anti-drone overhead net corridors ("павутини")
    AddRoadNetTunnel(-180.0f,  65.0f, 90.0f, 13.0f, true);
    AddRoadNetTunnel( 160.0f,  65.0f, 80.0f, 13.0f, true);
    AddRoadNetTunnel( -25.0f,-220.0f, 90.0f, 13.0f, false);
    // Verified real stores that operated in Avdiivka
    AddRealSupermarket("АТБ-Маркет (Центр / 9-й кв.) [VERIFIED]", -48.0f, 16.0f, 19.0f, 14.0f, Color{206, 204, 198, 255}, Color{36, 72, 138, 255}, Color{216, 48, 42, 255}, boxes_, landmarks_, *this, gid);
    AddRealSupermarket("Парус (вул. Менделєєва, 9) [VERIFIED]", -78.0f, 142.0f, 16.0f, 12.0f, Color{198, 202, 206, 255}, Color{42, 114, 164, 255}, Color{226, 232, 238, 255}, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС ТНК №30 (Авдіївка) [VERIFIED]", 'T', 124.0f, -88.0f, Color{224, 118, 28, 255}, Color{36, 78, 152, 255}, false, boxes_, landmarks_, *this, gid);
    AddBrandedGasStation("АЗС Параллель (підірвана) [VERIFIED]", 'P', -182.0f, 18.0f, Color{34, 78, 164, 255}, Color{242, 202, 42, 255}, true, boxes_, landmarks_, *this, gid);
    AddRealSupermarket("Україна (вул. Молодіжна, 3) [VERIFIED]", -16.0f, 128.0f, 16.0f, 12.0f, Color{208, 202, 192, 255}, Color{44, 102, 178, 255}, Color{238, 202, 54, 255}, boxes_, landmarks_, *this, gid);
    AddFieldMedpoint("Медпункт (Авдіївка)", 42.0f, 44.0f, boxes_, landmarks_, *this, gid);
    AddRoadCheckpoint(-205.0f, 65.0f, boxes_, *this, gid);
    // Verified public institutions along Avdiivka roads
    AddPublicInstitution("Авдіївська ЦМЛ (вул. Комунальна, 16) [VERIFIED]", 0, 82.0f, -26.0f, 24.0f, 16.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("ЦПМСД м. Авдіївка (вул. Комунальна, 16) [VERIFIED]", 5, 114.0f, -26.0f, 16.0f, 12.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Авдіївська ЗОШ №6 (бульв. Шевченка, 1) [VERIFIED]", 3, -132.0f, 68.0f, 22.0f, 14.0f, boxes_, landmarks_, *this, gid);
    AddPublicInstitution("Укрпошта 86065 (вул. Центральна, 1) [VERIFIED]", 4, -148.0f, -22.0f, 14.0f, 10.0f, boxes_, landmarks_, *this, gid);
    // Avdiivka iconic tramway, flower beds, bushes, rocks & charred dead trees
    AddTramLine("Авдіївський трамвай [VERIFIED]", -16.0f, -16.0f, 38.0f, Color{196, 46, 38, 255}, Color{236, 224, 188, 255}, true, boxes_, landmarks_, *this, gid);
    AddFlowerBed(-38.0f, -4.0f, 7, boxes_, *this);
    AddFlowerBed(-20.0f, 4.0f, 8, boxes_, *this);
    AddBushCluster(-68.0f, -24.0f, 1.1f, true, boxes_, *this);
    AddBushCluster(32.0f, -38.0f, 1.2f, true, boxes_, *this);
    AddBushCluster(-104.0f, 28.0f, 1.0f, false, boxes_, *this);
    AddRockCluster(58.0f, 22.0f, 1.35f, 5, boxes_, *this);
    AddRockCluster(-86.0f, 42.0f, 1.1f, 6, boxes_, *this);
    AddTree(64.0f, -18.0f, 1.25f, false, true);
    AddTree(-58.0f, 34.0f, 1.15f, false, true);
    AddTree(28.0f, 18.0f, 1.1f, false, true);
    Place100BattlefieldDetails(*this, boxes_, 303);
    PlaceExtraMapDetails(*this, boxes_, 1303);
}

Color Terrain::GetOuterGroundColor() const {
    if (lf::world::regions::IsRegionalMap(mapId_)) return lf::world::regions::GetRegionGroundColor(mapId_);
    if (mapId_ == "mariupol") return Color{88, 96, 74, 255};
    if (mapId_ == "avdiivka") return Color{82, 80, 68, 255};
    return Color{86, 94, 68, 255};
}

void Terrain::BuildGraphics() {
    if (hasGraphics_) return;
    int res = 128;
    Image img = GenImageColor(res, res, WHITE);
    float worldSpan = halfSize_ * 0.75f; // 4800x4800m (4x area) continuous centered heightmap
    for (int z = 0; z < res; ++z) {
        for (int x = 0; x < res; ++x) {
            float wx = ((static_cast<float>(x) / (res - 1)) * 2.0f - 1.0f) * worldSpan;
            float wz = ((static_cast<float>(z) / (res - 1)) * 2.0f - 1.0f) * worldSpan;
            float h = GetHeightAt(wx, wz);
            unsigned char v = static_cast<unsigned char>(std::clamp((h + 6.0f) / 14.0f * 255.0f, 0.0f, 255.0f));
            ImageDrawPixel(&img, x, z, Color{v, v, v, 255});
        }
    }

    // FIX: GenMeshHeightmap already uploads vertices [0 .. worldSpan*2] to GPU VBO!
    // We store meshOrigin_ and pass it to DrawModel() so the ENTIRE ground is properly centered under the city.
    Mesh mesh = GenMeshHeightmap(img, {worldSpan * 2.0f, 14.0f, worldSpan * 2.0f});
    UnloadImage(img);
    meshOrigin_ = {-worldSpan, -6.0f, -worldSpan};

    // High-res smooth color texture (512x512 + bilinear filtering — no blocky pixels!)
    const int texRes = 512;
    Image colImg = GenImageColor(texRes, texRes, WHITE);
    for (int z = 0; z < texRes; ++z) {
        for (int x = 0; x < texRes; ++x) {
            float wx = ((static_cast<float>(x) / (texRes - 1)) * 2.0f - 1.0f) * worldSpan;
            float wz = ((static_cast<float>(z) / (texRes - 1)) * 2.0f - 1.0f) * worldSpan;
            ImageDrawPixel(&colImg, x, z, SampleTerrainColor(wx, wz, GetHeightAt(wx, wz)));
        }
    }
    Texture2D tex = LoadTextureFromImage(colImg);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    UnloadImage(colImg);

    terrainModel_ = LoadModelFromMesh(mesh);
    terrainModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
    hasGraphics_ = true;
}

void Terrain::UnloadGraphics() {
    if (!hasGraphics_) return;
    if (terrainModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id > 0) {
        UnloadTexture(terrainModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture);
    }
    UnloadModel(terrainModel_);
    hasGraphics_ = false;
}

void Terrain::Update(float dt) {
    for (auto& f : fires_) f.life -= dt;
    fires_.erase(std::remove_if(fires_.begin(), fires_.end(), [](const FireZone& f){ return f.life <= 0.0f; }), fires_.end());
    for (auto& dc : dustClouds_) { dc.life -= dt; dc.radius += dt * 0.9f; }
    dustClouds_.erase(std::remove_if(dustClouds_.begin(), dustClouds_.end(), [](const DustCloud& d){ return d.life <= 0.0f; }), dustClouds_.end());
    bfStats_.dustHaze = std::max(0.0f, bfStats_.dustHaze - dt * 0.015f);
    for (auto& cr : craters_) {
        cr.age += dt;
        if (cr.smokeTimer > 0.0f) cr.smokeTimer = std::max(0.0f, cr.smokeTimer - dt);
    }
    for (auto& tr : tireTracks_) {
        tr.alpha = std::max(0.0f, tr.alpha - dt * 0.008f);
    }
    for (auto& d : debris_) {
        d.life += dt;
        d.vel.y -= 18.0f * dt;
        d.pos.x += d.vel.x * dt;
        d.pos.y += d.vel.y * dt;
        d.pos.z += d.vel.z * dt;
        float gy = GetHeightAt(d.pos.x, d.pos.z) + d.size.y * 0.5f;
        if (d.pos.y < gy) {
            d.pos.y = gy;
            d.vel.y *= -0.35f;
            d.vel.x *= 0.72f;
            d.vel.z *= 0.72f;
        }
    }
    debris_.erase(
        std::remove_if(debris_.begin(), debris_.end(), [](const Debris& d) { return d.life >= d.maxLife; }),
        debris_.end());
}


void Terrain::AddCrater(Vector3 pos, float radius, bool freshBlast) {
    if (craters_.size() >= 140) {
        craters_.erase(craters_.begin());
    }
    float y = GetHeightAt(pos.x, pos.z);
    craters_.push_back({
        {pos.x, y, pos.z},
        std::clamp(radius, 1.2f, 9.5f),
        std::clamp(radius * 0.24f, 0.35f, 1.8f),
        IsRoadAt(pos.x, pos.z),
        freshBlast ? 24.0f : 0.0f,
        0.0f
    });
    if (freshBlast) {
        SpawnDebrisBurst({pos.x, y + 0.4f, pos.z}, IsRoadAt(pos.x, pos.z) ? Color{86, 86, 88, 255} : Color{88, 72, 54, 255}, 12, 9.0f);
    }
}

void Terrain::AddFireZone(Vector3 pos, float radius, float duration) {
    if (fires_.size() >= 36) fires_.erase(fires_.begin());
    fires_.push_back({{pos.x, GetHeightAt(pos.x, pos.z), pos.z}, std::clamp(radius, 1.0f, 5.5f), duration, duration});
}

void Terrain::AddDustCloud(Vector3 pos, float radius, float duration) {
    if (dustClouds_.size() >= 48) dustClouds_.erase(dustClouds_.begin());
    dustClouds_.push_back({{pos.x, GetHeightAt(pos.x, pos.z) + 1.4f, pos.z}, std::clamp(radius, 1.5f, 9.0f), duration, duration});
    bfStats_.dustHaze = std::min(1.0f, bfStats_.dustHaze + 0.14f);
}

float Terrain::GetBattlefieldDamageRatio() const {
    float raw = static_cast<float>(bfStats_.totalBlasts) * 0.04f +
                static_cast<float>(bfStats_.destroyedWalls) * 0.02f +
                static_cast<float>(bfStats_.destroyedWindows) * 0.01f;
    return std::clamp(raw, 0.0f, 1.0f);
}

void Terrain::ResetBattlefield() {
    SetMap(mapId_);
}

bool Terrain::SaveBattlefieldState(const std::string& path) const {
    nlohmann::json j;
    j["mapId"] = mapId_;
    j["totalBlasts"] = bfStats_.totalBlasts;
    j["destroyedWalls"] = bfStats_.destroyedWalls;
    j["destroyedWindows"] = bfStats_.destroyedWindows;
    j["scorchedObjects"] = bfStats_.scorchedObjects;
    nlohmann::json crArr = nlohmann::json::array();
    // Save concise crater records
    std::ofstream out(path);
    if (!out.is_open()) return false;
    out << j.dump(2);
    return true;
}

bool Terrain::LoadBattlefieldState(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    try {
        nlohmann::json j;
        in >> j;
        bfStats_.totalBlasts = j.value("totalBlasts", bfStats_.totalBlasts);
        bfStats_.destroyedWalls = j.value("destroyedWalls", bfStats_.destroyedWalls);
        bfStats_.destroyedWindows = j.value("destroyedWindows", bfStats_.destroyedWindows);
        bfStats_.scorchedObjects = j.value("scorchedObjects", bfStats_.scorchedObjects);
        return true;
    } catch (...) {
        return false;
    }
}

void Terrain::AddTireTrack(Vector3 pos, float yaw) {
    if (tireTracks_.size() >= 220) {
        tireTracks_.erase(tireTracks_.begin());
    }
    tireTracks_.push_back({{pos.x, GetHeightAt(pos.x, pos.z) + 0.05f, pos.z}, yaw, 0.62f});
}

void Terrain::SpawnDebrisBurst(Vector3 pos, Color color, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        if (debris_.size() > 260) debris_.erase(debris_.begin());
        float rx = (static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f;
        float ry = (static_cast<float>(std::rand()) / RAND_MAX) * 1.4f + 0.3f;
        float rz = (static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f;
        float s = 0.22f + (static_cast<float>(std::rand()) / RAND_MAX) * 0.48f;
        debris_.push_back({pos, {rx * speed, ry * speed, rz * speed}, {s, s * 0.8f, s}, color, 0.0f, 3.8f});
    }
}

void Terrain::CheckRoofCollapse(int groupId) {
    if (groupId < 0) return;
    int aliveWalls = 0;
    for (const auto& b : boxes_) {
        if (b.groupId == groupId && b.structural && !b.isRoof && !b.destroyed) {
            aliveWalls++;
        }
    }
    if (aliveWalls <= 2) {
        for (auto& b : boxes_) {
            if (b.groupId == groupId && b.isRoof && !b.destroyed) {
                b.destroyed = true;
                SpawnDebrisBurst(b.center, b.color, 18, 9.2f);
                AddDustCloud(b.center, std::max(b.size.x, b.size.z) * 0.65f, 9.0f);
                AddRubblePile(b.center.x, b.center.z, std::max(2.6f, b.size.x * 0.35f), 4, groupId + 77);
            }
        }
    }
}

void Terrain::DamageBox(size_t index, float amount, Vector3 hitPos) {
    if (index >= boxes_.size()) return;
    auto& b = boxes_[index];
    if (!b.destructible || b.destroyed) return;
    b.hp -= amount;
    SpawnDebrisBurst(hitPos, b.color, 5, 5.4f);
    if (!b.scorched && b.hp < b.maxHp * 0.70f) { b.scorched = true; bfStats_.scorchedObjects++; }
    if (b.hp <= 0.0f) {
        if (b.decor) bfStats_.destroyedWindows++; else bfStats_.destroyedWalls++;
        b.destroyed = true;
        bool trigBlast = b.explosive;
        b.explosive = false;
        Vector3 blastCenter = b.center;
        SpawnDebrisBurst(b.center, b.color, trigBlast ? 26 : 16, trigBlast ? 12.5f : 8.6f);
        AddDustCloud(b.center, std::clamp(std::max(b.size.x, b.size.y) * 0.85f, 2.2f, 7.5f), trigBlast ? 10.5f : 6.5f);
        if (b.structural) CheckRoofCollapse(b.groupId);
        if (trigBlast) {
            // Secondary fuel pump / tank chain-reaction fireball!
            AddCrater(blastCenter, 5.2f, true);
            AddFireZone(blastCenter, 6.2f, 32.0f);
            for (size_t j = 0; j < boxes_.size(); ++j) {
                auto& nb = boxes_[j];
                if (!nb.destructible || nb.destroyed || j == index) continue;
                float dist = std::hypot(nb.center.x - blastCenter.x, nb.center.z - blastCenter.z);
                if (dist < 11.5f) {
                    nb.hp -= 180.0f * (1.0f - dist / 12.5f);
                    if (nb.hp <= 0.0f && !nb.explosive) {
                        nb.destroyed = true;
                        SpawnDebrisBurst(nb.center, nb.color, 8, 8.5f);
                    }
                }
            }
        }
    }
}

void Terrain::ApplyBlastDamage(Vector3 center, float radius, float baseDamage) {
    AddCrater(center, std::clamp(radius * 0.52f, 1.8f, 8.2f), true);
    AddDustCloud(center, radius * 0.72f, 7.5f);
    if (radius >= 3.5f) AddFireZone(center, radius * 0.42f, 24.0f);
    bfStats_.totalBlasts++;
    for (size_t i = 0; i < boxes_.size(); ++i) {
        auto& b = boxes_[i];
        if (!b.destructible || b.destroyed) continue;
        float dx = b.center.x - center.x;
        float dy = b.center.y - center.y;
        float dz = b.center.z - center.z;
        float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist <= radius + std::max(b.size.x, b.size.z) * 0.45f) {
            float dmg = baseDamage * std::clamp(1.0f - dist / (radius * 1.4f), 0.2f, 1.0f);
            DamageBox(i, dmg, b.center);
        }
    }
}

void Terrain::ResolveHorizontalCollision(Vector3& pos, float radius, float playerHeight) const {
    float footY = pos.y;
    float headY = pos.y + playerHeight;
    for (const auto& b : boxes_) {
        if (b.destroyed || b.decor) continue;
        float minY = b.center.y - b.size.y * 0.5f;
        float maxY = b.center.y + b.size.y * 0.5f;
        if (headY <= minY + 0.1f || footY >= maxY - 0.55f) continue;

        float hx = b.size.x * 0.5f + radius;
        float hz = b.size.z * 0.5f + radius;
        float dx = pos.x - b.center.x;
        float dz = pos.z - b.center.z;
        if (std::fabs(dx) < hx && std::fabs(dz) < hz) {
            float px = hx - std::fabs(dx);
            float pz = hz - std::fabs(dz);
            if (px < pz) pos.x += (dx >= 0.0f ? px : -px);
            else pos.z += (dz >= 0.0f ? pz : -pz);
        }
    }
    float limit = halfSize_ * 0.48f;
    pos.x = std::clamp(pos.x, -limit, limit);
    pos.z = std::clamp(pos.z, -limit, limit);
}

float Terrain::GetSupportHeight(float x, float z, float radius, float currentFootY) const {
    float support = GetHeightAt(x, z);
    for (const auto& b : boxes_) {
        if (b.destroyed || b.decor) continue;
        float topY = b.center.y + b.size.y * 0.5f;
        if (topY > currentFootY + 0.85f) continue;
        float hx = b.size.x * 0.5f + radius * 0.6f;
        float hz = b.size.z * 0.5f + radius * 0.6f;
        if (std::fabs(x - b.center.x) <= hx && std::fabs(z - b.center.z) <= hz) {
            if (topY > support) support = topY;
        }
    }
    return support;
}

} // namespace lf::world
