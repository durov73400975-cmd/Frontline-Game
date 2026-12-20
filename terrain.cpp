#include "terrain.hpp"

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
            "bakhmut",
            "BAKHMUT",
            "Donetsk Oblast",
            "3.2 x 3.2 km",
            "Bakhmutka River, 3 Bridges, Champagne Factory, West High-Rises",
            590000, 430000, 980000
        },
        {
            "mariupol",
            "MARIUPOL",
            "Azov Coast, Donetsk Oblast",
            "3.2 x 3.2 km",
            "Azovstal Steel Plant, Drama Theater Square, Azov Sea Port & Cranes",
            590000, 430000, 980000
        },
        {
            "avdiivka",
            "AVDIIVKA",
            "Donetsk Oblast",
            "3.2 x 3.2 km",
            "AKHZ Coke Plant, 9th Quarter Towers, Rail Overpass & Trenches",
            590000, 430000, 980000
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
    bool valid = (mapId == "bakhmut" || mapId == "mariupol" || mapId == "avdiivka");
    mapId_ = valid ? mapId : "bakhmut";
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
    if (mapId_ == "mariupol") return Color{118, 146, 174, 255};
    if (mapId_ == "avdiivka") return Color{138, 134, 128, 255};
    return Color{128, 138, 146, 255}; // bakhmut overcast atmospheric
}

Color Terrain::GetFogColor() const {
    if (mapId_ == "mariupol") return Color{142, 162, 178, 255};
    if (mapId_ == "avdiivka") return Color{150, 142, 132, 255};
    return Color{138, 142, 144, 255};
}

Color Terrain::GetSunColor() const {
    if (mapId_ == "mariupol") return Color{255, 240, 200, 255};
    if (mapId_ == "avdiivka") return Color{255, 224, 178, 255};
    return Color{245, 232, 202, 255};
}

float Terrain::GetHeightAt(float x, float z) const {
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
    if (mapId_ == "bakhmut") {
        if (std::fabs(x + 15.0f) < 6.0f && std::fabs(z) < 320.0f) return true;
        if (std::fabs(x - 110.0f) < 5.5f && std::fabs(z) < 300.0f) return true;
        if (std::fabs(z - 0.0f) < 6.0f && std::fabs(x) < 320.0f) return true;
        if (std::fabs(z + 95.0f) < 5.5f && std::fabs(x) < 300.0f) return true;
        if (std::fabs(z - 95.0f) < 5.5f && std::fabs(x) < 300.0f) return true;
    } else if (mapId_ == "mariupol") {
        // Wide boulevard near Drama Theater & coastal avenue
        if (std::fabs(z - 0.0f) < 7.5f && std::fabs(x) < 360.0f) return true;
        if (std::fabs(z - 155.0f) < 6.5f && std::fabs(x) < 360.0f) return true;
        if (std::fabs(x + 40.0f) < 6.5f && z > -260.0f && z < 200.0f) return true;
        if (std::fabs(x - 65.0f) < 6.0f && z > -260.0f && z < 200.0f) return true;
    } else if (mapId_ == "avdiivka") {
        if (std::fabs(x + 25.0f) < 6.5f && std::fabs(z) < 320.0f) return true;
        if (std::fabs(x - 70.0f) < 5.5f && std::fabs(z) < 320.0f) return true;
        if (std::fabs(z - 65.0f) < 6.0f && std::fabs(x) < 320.0f) return true;
        if (std::fabs(z + 95.0f) < 6.0f && std::fabs(x) < 320.0f) return true;
    }
    return false;
}

bool Terrain::IsInWater(float x, float z) const {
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
    if (IsRoadAt(x, z)) return Color{66, 68, 70, 255};

    float noise = Hash2D(static_cast<int>(x * 0.18f), static_cast<int>(z * 0.18f), 7);
    if (mapId_ == "mariupol") {
        if (z > 188.0f && z <= 222.0f) return Color{192, 174, 134, 255}; // sandy Azov beach
        if (z > 222.0f) return Color{62, 102, 128, 255};                 // seabed
        if (x > 80.0f) return Color{static_cast<unsigned char>(92 + noise * 18), static_cast<unsigned char>(86 + noise * 16), static_cast<unsigned char>(82 + noise * 14), 255}; // industrial slag
    }
    if (mapId_ == "avdiivka") {
        if (x < -45.0f && z < -35.0f) {
            return Color{static_cast<unsigned char>(74 + noise * 18), static_cast<unsigned char>(72 + noise * 18), static_cast<unsigned char>(70 + noise * 16), 255}; // coke plant concrete/coal
        }
        float railDist = std::fabs(z + 12.0f + std::sin(x * 0.005f) * 8.0f);
        if (railDist < 8.5f) return Color{98, 86, 74, 255}; // gravel ballast
    }
    if (mapId_ == "bakhmut") {
        float riverX = 48.0f + std::sin(z * 0.008f) * 14.0f;
        if (std::fabs(x - riverX) < 19.0f) return Color{78, 86, 72, 255}; // muddy riverbanks
    }

    // Steppe grass + urban dirt patches
    unsigned char r = static_cast<unsigned char>(82 + noise * 26 + std::clamp(h * 3.0f, -8.0f, 14.0f));
    unsigned char g = static_cast<unsigned char>(94 + noise * 24 + std::clamp(h * 2.5f, -8.0f, 12.0f));
    unsigned char b = static_cast<unsigned char>(64 + noise * 18);
    return Color{r, g, b, 255};
}

void Terrain::GenerateLayout() {
    boxes_.clear();
    lakes_.clear();
    rivers_.clear();
    landmarks_.clear();
    craters_.clear();
    tireTracks_.clear();
    fires_.clear();
    dustClouds_.clear();
    bfStats_ = {};

    if (mapId_ == "bakhmut") BuildBakhmut();
    else if (mapId_ == "mariupol") BuildMariupol();
    else BuildAvdiivka();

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

        // Interior stairs between floors
        if (f < floors - 1 && !topDamaged) {
            boxes_.push_back({
                {cx - w * 0.26f, fy + floorH * 0.5f, cz - d * 0.22f},
                {2.2f, 0.35f, 3.6f},
                Color{98, 96, 92, 255}, false, false, false, 999.0f, 999.0f, gid, false, false, 0, 2, false
            });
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
    int gid = groupCounter++;
    float baseY = GetHeightAt(cx, cz);
    Color trim{58, 62, 66, 255};
    Color roofCol{72, 74, 78, 255};

    // Heavy structural pillars/walls
    boxes_.push_back({{cx, baseY + h * 0.5f, cz - d * 0.5f}, {w, h, 0.9f}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false});
    boxes_.push_back({{cx - w * 0.5f, baseY + h * 0.5f, cz}, {0.9f, h, d}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false});
    boxes_.push_back({{cx + w * 0.5f, baseY + h * 0.5f, cz}, {0.9f, h, d}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false});
    // Front doorway split
    boxes_.push_back({{cx - w * 0.30f, baseY + h * 0.5f, cz + d * 0.5f}, {w * 0.40f, h, 0.9f}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false});
    boxes_.push_back({{cx + w * 0.30f, baseY + h * 0.5f, cz + d * 0.5f}, {w * 0.40f, h, 0.9f}, col, false, true, false, 520, 520, gid, true, false, 0, 0, false});
    boxes_.push_back({{cx, baseY + h - 1.2f, cz + d * 0.5f}, {w * 0.24f, 2.4f, 0.9f}, trim, false, false, false, 400, 400, gid, false, false, 0, 0, false});

    // Roof girders
    if (!damaged) {
        boxes_.push_back({{cx, baseY + h + 0.35f, cz}, {w + 1.0f, 0.7f, d + 1.0f}, roofCol, true, true, false, 600, 600, gid, true, false, 0, 0, false});
    } else {
        boxes_.push_back({{cx - w * 0.2f, baseY + h + 0.35f, cz}, {w * 0.55f, 0.7f, d + 0.8f}, roofCol, true, true, false, 420, 420, gid, true, false, 0, 0, false});
        AddRubblePile(cx + w * 0.18f, cz, 7.0f, 8, gid);
    }
}

void Terrain::AddSmokestack(float x, float z, float radius, float height, Color col) {
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + height * 0.5f, z}, {radius * 2.0f, height, radius * 2.0f}, col, false, false, false, 9999, 9999, -1, false, false, 1, 0, false});
    // Red/white aviation warning stripes near top
    boxes_.push_back({{x, y + height - 3.5f, z}, {radius * 2.12f, 2.2f, radius * 2.12f}, Color{188, 56, 48, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 0, false});
    boxes_.push_back({{x, y + height - 8.5f, z}, {radius * 2.10f, 2.2f, radius * 2.10f}, Color{225, 222, 218, 255}, false, false, false, 9999, 9999, -1, false, true, 1, 0, false});
}

void Terrain::AddCoolingTower(float x, float z, float radius, float height) {
    float y = GetHeightAt(x, z);
    Color conc{138, 136, 132, 255};
    Color darkConc{106, 104, 100, 255};
    boxes_.push_back({{x, y + height * 0.30f, z}, {radius * 2.0f, height * 0.60f, radius * 2.0f}, conc, false, false, false, 9999, 9999, -1, false, false, 1, 0, false});
    boxes_.push_back({{x, y + height * 0.78f, z}, {radius * 1.56f, height * 0.44f, radius * 1.56f}, darkConc, false, false, false, 9999, 9999, -1, false, false, 1, 0, false});
}

void Terrain::AddBridge(float cx, float cz, float w, float d, bool alongX) {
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
    float y = GetHeightAt(x, z);
    Color trunk = burnt ? Color{42, 38, 36, 255} : Color{86, 62, 44, 255};
    float th = 4.6f * scale;
    boxes_.push_back({{x, y + th * 0.5f, z}, {0.55f * scale, th, 0.55f * scale}, trunk, false, false, false, 200, 200, -1, false, false, 1, 1, true});
    if (!burnt) {
        Color c1 = autumnal ? Color{138, 108, 48, 255} : Color{54, 88, 46, 255};
        Color c2 = autumnal ? Color{156, 86, 42, 255} : Color{68, 106, 52, 255};
        boxes_.push_back({{x, y + th * 0.92f, z}, {3.6f * scale, 2.8f * scale, 3.6f * scale}, c1, false, false, false, 50, 50, -1, false, true, 1, 1, true});
        boxes_.push_back({{x, y + th * 1.24f, z}, {2.4f * scale, 2.2f * scale, 2.4f * scale}, c2, false, false, false, 50, 50, -1, false, true, 1, 2, true});
    }
}

void Terrain::AddGrassCluster(float x, float z, float scale) {
    float y = GetHeightAt(x, z);
    Color gCol{74, 106, 54, 255};
    boxes_.push_back({{x, y + 0.35f * scale, z}, {1.2f * scale, 0.7f * scale, 0.16f * scale}, gCol, false, false, false, 10, 10, -1, false, true, 0, 2, true});
    boxes_.push_back({{x, y + 0.32f * scale, z}, {0.16f * scale, 0.65f * scale, 1.2f * scale}, gCol, false, false, false, 10, 10, -1, false, true, 0, 2, true});
}

void Terrain::AddRubblePile(float x, float z, float radius, int count, int seed) {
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
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + 3.0f, z}, {0.18f, 6.0f, 0.18f}, Color{54, 58, 62, 255}, false, false, false, 120, 120, -1, false, true, 1, 2, false});
    boxes_.push_back({{x + 0.45f, y + 5.95f, z}, {0.95f, 0.18f, 0.25f}, Color{225, 220, 190, 255}, false, false, false, 50, 50, -1, false, true, 0, 2, false});
}

void Terrain::AddWreckedCar(float x, float z, bool alongX) {
    float y = GetHeightAt(x, z);
    Color burnt{52, 48, 46, 255};
    Vector3 body = alongX ? Vector3{4.0f, 0.95f, 1.9f} : Vector3{1.9f, 0.95f, 4.0f};
    Vector3 cab  = alongX ? Vector3{2.1f, 0.72f, 1.75f} : Vector3{1.75f, 0.72f, 2.1f};
    boxes_.push_back({{x, y + 0.55f, z}, body, burnt, false, false, false, 400, 400, -1, false, false, 0, 1, false});
    boxes_.push_back({{x, y + 1.32f, z}, cab, Color{42, 40, 38, 255}, false, false, false, 400, 400, -1, false, true, 0, 2, false});
}

void Terrain::AddContainer(float x, float z, float w, float h, float d, Color col) {
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + h * 0.5f, z}, {w, h, d}, col, false, false, false, 600, 600, -1, false, false, 0, 1, false});
}


// Photo-referenced Soviet-era brick khrushchyovka / panel apartment block:
// recessed dark window grids, protruding concrete balconies, entrance canopies, parapet & elevator penthouse.
void Terrain::AddKhrushchyovka(float cx, float cz, float w, float d, int floors, bool damaged,
                               Color wallCol, int& groupCounter, int seed) {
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
        float wy = baseY + f * floorH + floorH * 0.55f;
        for (int c = 0; c < cols; ++c) {
            float wx = cx - w * 0.42f + (w * 0.84f) * (static_cast<float>(c) / (cols - 1));
            // Recessed dark window frames on front (+Z) and back (-Z)
            boxes_.push_back({{wx, wy, cz + d * 0.5f + 0.30f}, {1.35f, 1.45f, 0.14f}, winDark, false, false, false, 10, 10, -1, false, true, 0, 1, false, true});
            boxes_.push_back({{wx, wy, cz - d * 0.5f - 0.30f}, {1.35f, 1.45f, 0.14f}, winDark, false, false, false, 10, 10, -1, false, true, 0, 2, false, true});

            // Protruding concrete balconies on alternating bays (floors 2+)
            if (f >= 1 && (c % 2 == 0)) {
                boxes_.push_back({{wx, baseY + f * floorH + 0.36f, cz + d * 0.5f + 0.92f}, {2.2f, 0.22f, 1.25f}, balcCol, false, false, false, 80, 80, -1, false, true, 0, 1, false, true});
                boxes_.push_back({{wx, baseY + f * floorH + 0.92f, cz + d * 0.5f + 1.48f}, {2.2f, 0.95f, 0.16f}, balcCol, false, false, false, 80, 80, -1, false, true, 0, 2, false, true});
            }
        }
    }

    // Interior apartment partition wall & furniture props (visible up close, LOD 2)
    for (int f = 0; f < std::min(floors, 3); ++f) {
        if (damaged && f >= floors - 1) continue;
        float fy = baseY + f * floorH + 0.36f;
        boxes_.push_back({{cx, fy + 1.35f, cz}, {0.26f, 2.7f, d * 0.76f}, trim, false, true, false, 90, 90, -1, false, false, 0, 2, false, true});
        boxes_.push_back({{cx - w * 0.22f, fy + 0.42f, cz + d * 0.14f}, {1.6f, 0.78f, 0.9f}, Color{118, 86, 58, 255}, false, false, false, 40, 40, -1, false, true, 0, 2, false, true}); // table
        boxes_.push_back({{cx + w * 0.24f, fy + 0.36f, cz - d * 0.14f}, {2.1f, 0.65f, 1.0f}, Color{88, 92, 98, 255}, false, false, false, 40, 40, -1, false, true, 0, 2, false, true});  // sofa/bed
        boxes_.push_back({{cx + w * 0.36f, fy + 0.95f, cz + d * 0.22f}, {0.8f, 1.85f, 0.6f}, Color{102, 78, 56, 255}, false, false, false, 40, 40, -1, false, true, 0, 2, false, true}); // cabinet
    }
    // Basement stairwell rim behind building
    boxes_.push_back({{cx, baseY + 0.32f, cz - d * 0.5f - 1.8f}, {2.8f, 0.62f, 2.2f}, Color{88, 86, 84, 255}, false, false, false, 160, 160, -1, false, false, 0, 2, false, true});

    // Entrance canopies ("під'їзди") on front facade
    for (int e = -1; e <= 1; e += 2) {
        float ex = cx + e * w * 0.25f;
        boxes_.push_back({{ex, baseY + 2.6f, cz + d * 0.5f + 1.2f}, {3.2f, 0.24f, 1.9f}, canopyCol, false, false, false, 120, 120, -1, false, true, 0, 1, false, true});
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
    float y = GetHeightAt(x, z);
    Color metal{66, 78, 86, 255}, bench{108, 78, 52, 255}, glass{120, 148, 162, 160};
    float w = alongX ? 4.8f : 2.1f;
    float d = alongX ? 2.1f : 4.8f;
    boxes_.push_back({{x, y + 2.55f, z}, {w, 0.22f, d}, metal, false, false, false, 180, 180, -1, false, false, 0, 1, false, true});
    boxes_.push_back({{x, y + 1.25f, alongX ? z - d * 0.45f : z}, {alongX ? w : 0.14f, 2.4f, alongX ? 0.14f : d}, glass, false, true, false, 60, 60, -1, false, true, 0, 2, false, true});
    boxes_.push_back({{x, y + 0.52f, z}, {alongX ? w * 0.72f : 0.6f, 0.18f, alongX ? 0.6f : d * 0.72f}, bench, false, false, false, 90, 90, -1, false, true, 0, 2, false, true});
}

void Terrain::AddDumpster(float x, float z, Color col) {
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + 0.72f, z}, {1.65f, 1.44f, 1.15f}, col, false, false, false, 140, 140, -1, false, false, 0, 2, false, true});
    boxes_.push_back({{x, y + 1.48f, z}, {1.72f, 0.14f, 1.22f}, Color{44, 48, 50, 255}, false, false, false, 80, 80, -1, false, true, 0, 2, false, true});
}

void Terrain::AddUtilityPole(float x, float z) {
    float y = GetHeightAt(x, z);
    Color conc{118, 116, 112, 255};
    boxes_.push_back({{x, y + 4.8f, z}, {0.32f, 9.6f, 0.32f}, conc, false, false, false, 280, 280, -1, false, false, 1, 1, false, true});
    boxes_.push_back({{x, y + 8.8f, z}, {2.4f, 0.18f, 0.22f}, Color{62, 62, 64, 255}, false, false, false, 120, 120, -1, false, true, 0, 2, false, true});
}

void Terrain::AddBrokenFence(float x, float z, float len, bool alongX) {
    float y = GetHeightAt(x, z);
    Color conc{134, 132, 126, 255};
    boxes_.push_back({{x, y + 0.95f, z}, {alongX ? len : 0.26f, 1.9f, alongX ? 0.26f : len}, conc, false, true, false, 160, 160, -1, false, false, 0, 1, false, true});
}

void Terrain::AddFallenTree(float x, float z, float yaw) {
    float y = GetHeightAt(x, z);
    bool alongX = std::fabs(std::cos(yaw)) > 0.7f;
    boxes_.push_back({{x, y + 0.32f, z}, {alongX ? 5.6f : 0.52f, 0.52f, alongX ? 0.52f : 5.6f}, Color{78, 56, 40, 255}, false, false, false, 150, 150, -1, false, false, 0, 2, true, true});
}

void Terrain::AddGasStation(float cx, float cz, int& groupCounter) {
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
    float y = GetHeightAt(x, z);
    boxes_.push_back({{x, y + 1.45f, z}, {0.10f, 2.9f, 0.10f}, Color{96, 98, 102, 255}, false, false, false, 50, 50, -1, false, true, 1, 2, false, true});
    boxes_.push_back({{x, y + 2.85f, z}, {0.72f, 0.72f, 0.10f}, col, false, false, false, 30, 30, -1, false, true, 0, 2, false, true});
}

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
}

void Terrain::BuildMariupol() {
    int gid = 200;
    Color panel{168, 166, 160, 255}, white{208, 204, 198, 255}, steel{96, 102, 108, 255};
    Color trim{92, 92, 90, 255}, roof{86, 86, 88, 255}, rust{118, 86, 72, 255};

    // Iconic Drama Theater Square landmark (photo-referenced facade, 4 square columns, 3 arched windows, pediment)
    AddMariupolDramaTheater(-40, -52, gid);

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

    // 9th Quarter ("Khimik") tall panel residential blocks (SW sector)
    AddKhrushchyovka(-95,  65, 22, 14, 9, true,  towerPanel, gid, 401);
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
}

void Terrain::BuildGraphics() {
    if (hasGraphics_) return;
    int res = 128;
    Image img = GenImageColor(res, res, WHITE);
    float worldSpan = halfSize_ * 0.5f; // high-detail core heightmap (800x800m centered)
    for (int z = 0; z < res; ++z) {
        for (int x = 0; x < res; ++x) {
            float wx = ((static_cast<float>(x) / (res - 1)) * 2.0f - 1.0f) * worldSpan;
            float wz = ((static_cast<float>(z) / (res - 1)) * 2.0f - 1.0f) * worldSpan;
            float h = GetHeightAt(wx, wz);
            unsigned char v = static_cast<unsigned char>(std::clamp((h + 6.0f) / 14.0f * 255.0f, 0.0f, 255.0f));
            ImageDrawPixel(&img, x, z, Color{v, v, v, 255});
        }
    }

    Mesh mesh = GenMeshHeightmap(img, {worldSpan * 2.0f, 14.0f, worldSpan * 2.0f});
    UnloadImage(img);

    // Offset mesh so centered at origin and matches GetHeightAt(x,z)
    for (int i = 0; i < mesh.vertexCount; ++i) {
        mesh.vertices[i * 3 + 0] -= worldSpan;
        mesh.vertices[i * 3 + 1] -= 6.0f;
        mesh.vertices[i * 3 + 2] -= worldSpan;
    }

    // Color texture
    Image colImg = GenImageColor(256, 256, WHITE);
    for (int z = 0; z < 256; ++z) {
        for (int x = 0; x < 256; ++x) {
            float wx = ((static_cast<float>(x) / 255.0f) * 2.0f - 1.0f) * worldSpan;
            float wz = ((static_cast<float>(z) / 255.0f) * 2.0f - 1.0f) * worldSpan;
            ImageDrawPixel(&colImg, x, z, SampleTerrainColor(wx, wz, GetHeightAt(wx, wz)));
        }
    }
    Texture2D tex = LoadTextureFromImage(colImg);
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
    if (aliveWalls <= 1) {
        for (auto& b : boxes_) {
            if (b.groupId == groupId && b.isRoof && !b.destroyed) {
                b.destroyed = true;
                SpawnDebrisBurst(b.center, b.color, 10, 7.5f);
            }
        }
    }
}

void Terrain::DamageBox(size_t index, float amount, Vector3 hitPos) {
    if (index >= boxes_.size()) return;
    auto& b = boxes_[index];
    if (!b.destructible || b.destroyed) return;
    b.hp -= amount;
    SpawnDebrisBurst(hitPos, b.color, 2, 4.2f);
    if (!b.scorched && b.hp < b.maxHp * 0.65f) { b.scorched = true; bfStats_.scorchedObjects++; }
    if (b.hp <= 0.0f) {
        if (b.decor) bfStats_.destroyedWindows++; else bfStats_.destroyedWalls++;
        b.destroyed = true;
        SpawnDebrisBurst(b.center, b.color, 8, 6.8f);
        if (b.structural) CheckRoofCollapse(b.groupId);
    }
}

void Terrain::ApplyBlastDamage(Vector3 center, float radius, float baseDamage) {
    AddCrater(center, std::clamp(radius * 0.52f, 1.8f, 8.2f), true);
    AddDustCloud(center, radius * 0.72f, 7.5f);
    if (radius >= 5.0f) AddFireZone(center, radius * 0.36f, 22.0f);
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
