#include "world/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>

#include "raymath.h"

namespace lf::world {

namespace {

const char* kMapIds[] = {
    "village", "desert", "mount", "isle", "snow", "forest", "city", "farm", "canyon"
};
constexpr int kMapCount = 9;

float SmoothStep(float edge0, float edge1, float x) {
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint32_t HashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float HashFloat(uint32_t seed) {
    return static_cast<float>(HashU32(seed) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float RandSigned() {
    return (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
}

} // namespace

Terrain::Terrain(std::string mapId) : mapId_(std::move(mapId)) {
    GenerateLayout();
}

Terrain::~Terrain() {
    UnloadGraphics();
}

void Terrain::SetMap(const std::string& mapId) {
    mapId_ = mapId;
    debris_.clear();
    GenerateLayout();
    BuildGraphics();
}

void Terrain::NextMap() {
    int cur = 0;
    for (int i = 0; i < kMapCount; ++i) {
        if (mapId_ == kMapIds[i]) {
            cur = i;
            break;
        }
    }
    SetMap(kMapIds[(cur + 1) % kMapCount]);
}

Color Terrain::GetSkyColor() const {
    if (mapId_ == "desert") return Color{216, 194, 152, 255};
    if (mapId_ == "snow")   return Color{186, 206, 224, 255};
    if (mapId_ == "canyon") return Color{212, 168, 134, 255};
    if (mapId_ == "isle")   return Color{112, 184, 232, 255};
    if (mapId_ == "city")   return Color{154, 166, 180, 255};
    if (mapId_ == "forest") return Color{118, 156, 178, 255};
    if (mapId_ == "mount")  return Color{144, 178, 212, 255};
    return Color{132, 174, 214, 255}; // village, farm
}

void Terrain::GenerateLayout() {
    lakes_.clear();
    boxes_.clear();
    debris_.clear();

    if (mapId_ == "village" || mapId_ == "farm") {
        waterLevel_ = -1.2f;
        lakes_.push_back({-260.0f, -190.0f, 98.0f, 98.0f, 4.2f});
        lakes_.push_back({340.0f, 240.0f, 112.0f, 112.0f, 4.6f});
    } else if (mapId_ == "isle") {
        waterLevel_ = 0.0f;
    } else if (mapId_ == "snow" || mapId_ == "forest") {
        waterLevel_ = -2.2f;
        lakes_.push_back({-240.0f, 160.0f, 105.0f, 105.0f, 3.8f});
    } else {
        waterLevel_ = -20.0f; // Сухі карти
    }

    int nextGroupId = 1;

    // Будинок із 4 окремими руйнівними стінами + дахом (падає, коли знесені всі стіни)
    auto addDestructibleHouse = [&](float cx, float cz, float w, float d, float h, Color wallColor, Color roofColor) {
        float gy = GetHeightAt(cx, cz);
        float thick = 0.7f;
        int gid = nextGroupId++;
        float wallHp = (mapId_ == "city") ? 220.0f : 140.0f;

        // Передня/задня/ліва/права стіни (з невеликим проходом спереду)
        boxes_.push_back({{cx, gy + h * 0.5f, cz - d * 0.5f}, {w, h, thick}, wallColor, false, true, false, wallHp, wallHp, gid});
        boxes_.push_back({{cx - w * 0.5f, gy + h * 0.5f, cz}, {thick, h, d}, wallColor, false, true, false, wallHp, wallHp, gid});
        boxes_.push_back({{cx + w * 0.5f, gy + h * 0.5f, cz}, {thick, h, d}, wallColor, false, true, false, wallHp, wallHp, gid});
        boxes_.push_back({{cx - w * 0.28f, gy + h * 0.5f, cz + d * 0.5f}, {w * 0.44f, h, thick}, wallColor, false, true, false, wallHp, wallHp, gid});
        boxes_.push_back({{cx + w * 0.28f, gy + h * 0.5f, cz + d * 0.5f}, {w * 0.44f, h, thick}, wallColor, false, true, false, wallHp, wallHp, gid});

        // Дах
        boxes_.push_back({{cx, gy + h + 0.55f, cz}, {w + 1.0f, 1.1f, d + 1.0f}, roofColor, true, true, false, 180.0f, 180.0f, gid});
    };

    auto addCover = [&](float cx, float cz, float w, float h, float d, Color color, float hp = 90.0f) {
        float gy = GetHeightAt(cx, cz);
        boxes_.push_back({{cx, gy + h * 0.5f, cz}, {w, h, d}, color, false, true, false, hp, hp, -1});
    };

    Color roofCol = (mapId_ == "snow") ? Color{198, 206, 214, 255}
                  : (mapId_ == "desert" || mapId_ == "canyon") ? Color{168, 134, 96, 255}
                  : (mapId_ == "city") ? Color{88, 92, 96, 255}
                  : Color{118, 56, 44, 255};

    Color wallA = (mapId_ == "desert" || mapId_ == "canyon") ? Color{212, 188, 146, 255}
                : (mapId_ == "snow") ? Color{182, 188, 194, 255}
                : (mapId_ == "city") ? Color{144, 148, 152, 255}
                : Color{198, 190, 174, 255};

    Color wallB = (mapId_ == "city") ? Color{122, 126, 132, 255} : Color{176, 118, 96, 255};

    int houseCount = (mapId_ == "city") ? 14 : (mapId_ == "forest" ? 6 : 9);
    const Vector2 slots[] = {
        {-28.0f, -24.0f}, {30.0f, -26.0f}, {-32.0f, 28.0f}, {34.0f, 30.0f},
        {-76.0f, -22.0f}, {78.0f, -24.0f}, {-80.0f, 36.0f}, {84.0f, 36.0f},
        {24.0f, -84.0f}, {-26.0f, 90.0f}, {-64.0f, -72.0f}, {68.0f, -76.0f},
        {-64.0f, 82.0f}, {68.0f, 86.0f}
    };

    for (int i = 0; i < houseCount; ++i) {
        float h = (mapId_ == "city") ? (7.0f + (i % 3) * 3.0f) : (4.4f + (i % 2) * 0.8f);
        float w = 10.0f + (i % 3) * 1.8f;
        float d = 8.2f + (i % 2) * 1.5f;
        addDestructibleHouse(slots[i].x, slots[i].y, w, d, h, (i % 2 == 0) ? wallA : wallB, roofCol);
    }

    // Руйнівні бетонні блоки та ящики біля перехрестя
    Color concrete = Color{130, 130, 126, 255};
    Color crate = Color{140, 106, 62, 255};
    addCover(-10.0f, -9.0f, 3.2f, 1.15f, 0.7f, concrete, 160.0f);
    addCover(10.0f, -9.0f, 3.2f, 1.15f, 0.7f, concrete, 160.0f);
    addCover(-10.0f, 9.0f, 3.2f, 1.15f, 0.7f, concrete, 160.0f);
    addCover(10.0f, 9.0f, 3.2f, 1.15f, 0.7f, concrete, 160.0f);
    addCover(-15.0f, 0.0f, 1.6f, 1.2f, 1.6f, crate, 70.0f);
    addCover(15.0f, 0.0f, 1.8f, 1.4f, 1.6f, crate, 70.0f);
    addCover(0.0f, -18.0f, 2.2f, 0.9f, 1.4f, crate, 70.0f);

    // Сходинки/ящики
    addCover(-4.0f, 12.0f, 2.0f, 0.7f, 2.0f, crate, 80.0f);
    addCover(-1.8f, 12.0f, 2.0f, 1.4f, 2.0f, crate, 80.0f);

    // Дерева / кактуси / скелі залежно від карти
    int treeCount = (mapId_ == "forest") ? 180 : (mapId_ == "desert" || mapId_ == "canyon" || mapId_ == "city" ? 35 : 95);
    Color crownCol = (mapId_ == "snow") ? Color{198, 212, 218, 255}
                   : (mapId_ == "desert" || mapId_ == "canyon") ? Color{96, 118, 62, 255}
                   : (mapId_ == "isle") ? Color{52, 118, 52, 255}
                   : Color{56, 86, 46, 255};

    for (int i = 0; i < treeCount; ++i) {
        float angle = HashFloat(static_cast<uint32_t>(i * 17 + 3)) * 6.2831853f;
        float dist = 52.0f + HashFloat(static_cast<uint32_t>(i * 31 + 11)) * 410.0f;
        float tx = std::cos(angle) * dist;
        float tz = std::sin(angle) * dist;
        if (IsRoadAt(tx, tz) || IsInWater(tx, tz)) continue;

        float gy = GetHeightAt(tx, tz);
        float trunkH = 3.2f + HashFloat(static_cast<uint32_t>(i * 7 + 5)) * 2.4f;
        float crownW = 3.0f + HashFloat(static_cast<uint32_t>(i * 13 + 9)) * 2.5f;
        boxes_.push_back({{tx, gy + trunkH * 0.5f, tz}, {0.75f, trunkH, 0.75f}, Color{92, 66, 44, 255}, false, true, false, 95.0f, 95.0f, -1});
        boxes_.push_back({{tx, gy + trunkH + crownW * 0.35f, tz}, {crownW, crownW * 0.9f, crownW}, crownCol, true, false, false, 999.0f, 999.0f, -1});
    }
}

bool Terrain::IsRoadAt(float x, float z) const {
    if (mapId_ == "isle" || mapId_ == "mount") return false;
    float roadCurveZ = (mapId_ == "city") ? 0.0f : std::sin(x * 0.0045f) * 38.0f;
    float roadCurveX = (mapId_ == "city") ? 0.0f : std::sin(z * 0.0040f) * 32.0f;
    bool mainEW = std::fabs(z - roadCurveZ) < 6.5f && std::fabs(x) < 1200.0f;
    bool mainNS = std::fabs(x - roadCurveX) < 6.0f && std::fabs(z) < 1200.0f;
    return mainEW || mainNS;
}

bool Terrain::IsInWater(float x, float z) const {
    return GetHeightAt(x, z) < waterLevel_;
}

float Terrain::GetHeightAt(float x, float z) const {
    float h = 0.0f;
    float distCenter = std::sqrt(x * x + z * z);

    if (mapId_ == "city") {
        // Майже рівне місто з плавними пагорбами на околиці
        float edge = SmoothStep(380.0f, halfSize_, distCenter);
        h = edge * edge * 14.0f;
    } else if (mapId_ == "desert") {
        h = std::sin(x * 0.0055f) * std::cos(z * 0.0050f) * 9.0f
          + std::sin(x * 0.014f + z * 0.004f) * 3.8f;
        h *= (0.15f + 0.85f * SmoothStep(45.0f, 180.0f, distCenter));
    } else if (mapId_ == "mount") {
        h = std::sin(x * 0.0048f) * std::cos(z * 0.0045f) * 26.0f
          + std::fabs(std::sin((x - z) * 0.008f)) * 12.0f;
        h *= (0.08f + 0.92f * SmoothStep(55.0f, 220.0f, distCenter));
    } else if (mapId_ == "isle") {
        float island = 1.0f - SmoothStep(180.0f, 430.0f, distCenter);
        h = -4.5f + island * 11.5f + std::sin(x * 0.012f) * std::cos(z * 0.012f) * 2.2f * island;
    } else if (mapId_ == "canyon") {
        float ridge = SmoothStep(58.0f, 185.0f, std::fabs(x));
        h = ridge * 26.0f + std::sin(z * 0.009f) * 3.5f + std::cos(x * 0.018f) * 1.8f;
    } else if (mapId_ == "snow") {
        h = std::sin(x * 0.0058f) * std::cos(z * 0.0052f) * 10.5f
          + std::sin((x + z) * 0.011f) * 3.2f;
        h *= (0.10f + 0.90f * SmoothStep(40.0f, 180.0f, distCenter));
    } else {
        // village, farm, forest
        float amp = (mapId_ == "farm") ? 4.2f : (mapId_ == "forest" ? 9.5f : 7.2f);
        h = std::sin(x * 0.0065f) * std::cos(z * 0.0058f) * amp
          + std::sin((x + z) * 0.012f) * 2.6f
          + std::cos((x * 0.021f) - (z * 0.017f)) * 1.1f;
        h *= (0.12f + 0.88f * SmoothStep(35.0f, 175.0f, distCenter));
        float edgeDist = std::max(std::fabs(x), std::fabs(z));
        float ridge = SmoothStep(550.0f, halfSize_, edgeDist);
        h += ridge * ridge * 28.0f;
    }

    for (const auto& lake : lakes_) {
        float dx = (x - lake.x) / lake.radiusX;
        float dz = (z - lake.z) / lake.radiusZ;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d < 1.35f) {
            float carve = 1.0f - SmoothStep(0.35f, 1.30f, d);
            h = h * (1.0f - carve) + (waterLevel_ - lake.depth) * carve;
        }
    }

    return h;
}

Color Terrain::SampleTerrainColor(float x, float z, float h) const {
    if (h < waterLevel_ - 0.1f) return Color{72, 92, 82, 255};
    if (IsRoadAt(x, z)) return Color{92, 88, 82, 255};

    float patch = 0.5f + 0.5f * std::sin(x * 0.04f) * std::cos(z * 0.04f);

    if (mapId_ == "desert") {
        return Color{static_cast<unsigned char>(198 + patch * 22), static_cast<unsigned char>(166 + patch * 20), static_cast<unsigned char>(108 + patch * 16), 255};
    }
    if (mapId_ == "canyon") {
        return (h > 10.0f)
            ? Color{static_cast<unsigned char>(168 + patch * 24), static_cast<unsigned char>(96 + patch * 18), static_cast<unsigned char>(68 + patch * 12), 255}
            : Color{static_cast<unsigned char>(188 + patch * 18), static_cast<unsigned char>(132 + patch * 16), static_cast<unsigned char>(86 + patch * 12), 255};
    }
    if (mapId_ == "snow") {
        return Color{static_cast<unsigned char>(214 + patch * 22), static_cast<unsigned char>(224 + patch * 18), static_cast<unsigned char>(234 + patch * 14), 255};
    }
    if (mapId_ == "city") {
        return Color{static_cast<unsigned char>(104 + patch * 18), static_cast<unsigned char>(106 + patch * 18), static_cast<unsigned char>(108 + patch * 16), 255};
    }
    if (mapId_ == "isle" && h < waterLevel_ + 1.8f) {
        return Color{208, 192, 138, 255};
    }
    if (h > 14.0f) {
        return Color{116, 114, 100, 255};
    }
    return Color{static_cast<unsigned char>(68 + patch * 24), static_cast<unsigned char>(92 + patch * 26), static_cast<unsigned char>(52 + patch * 12), 255};
}

void Terrain::BuildGraphics() {
    if (hasGraphics_) {
        UnloadGraphics();
    }

    constexpr int segs = 128;
    constexpr int vertsPerSide = segs + 1;
    constexpr int vertexCount = vertsPerSide * vertsPerSide;
    constexpr int triangleCount = segs * segs * 2;
    const float size = halfSize_ * 2.0f;
    const float step = size / static_cast<float>(segs);

    Mesh mesh{};
    mesh.vertexCount = vertexCount;
    mesh.triangleCount = triangleCount;
    mesh.vertices = static_cast<float*>(MemAlloc(vertexCount * 3 * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(vertexCount * 3 * sizeof(float)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(vertexCount * 4 * sizeof(unsigned char)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(triangleCount * 3 * sizeof(unsigned short)));

    for (int gz = 0; gz < vertsPerSide; ++gz) {
        for (int gx = 0; gx < vertsPerSide; ++gx) {
            int idx = gz * vertsPerSide + gx;
            float x = -halfSize_ + static_cast<float>(gx) * step;
            float z = -halfSize_ + static_cast<float>(gz) * step;
            float y = GetHeightAt(x, z);

            mesh.vertices[idx * 3 + 0] = x;
            mesh.vertices[idx * 3 + 1] = y;
            mesh.vertices[idx * 3 + 2] = z;

            float hl = GetHeightAt(x - 2.0f, z);
            float hr = GetHeightAt(x + 2.0f, z);
            float hd = GetHeightAt(x, z - 2.0f);
            float hu = GetHeightAt(x, z + 2.0f);
            Vector3 n = Vector3Normalize({hl - hr, 4.0f, hd - hu});
            mesh.normals[idx * 3 + 0] = n.x;
            mesh.normals[idx * 3 + 1] = n.y;
            mesh.normals[idx * 3 + 2] = n.z;

            Color c = SampleTerrainColor(x, z, y);
            mesh.colors[idx * 4 + 0] = c.r;
            mesh.colors[idx * 4 + 1] = c.g;
            mesh.colors[idx * 4 + 2] = c.b;
            mesh.colors[idx * 4 + 3] = 255;
        }
    }

    int k = 0;
    for (int gz = 0; gz < segs; ++gz) {
        for (int gx = 0; gx < segs; ++gx) {
            auto i0 = static_cast<unsigned short>(gz * vertsPerSide + gx);
            auto i1 = static_cast<unsigned short>(i0 + 1);
            auto i2 = static_cast<unsigned short>(i0 + vertsPerSide);
            auto i3 = static_cast<unsigned short>(i2 + 1);

            mesh.indices[k++] = i0;
            mesh.indices[k++] = i2;
            mesh.indices[k++] = i1;

            mesh.indices[k++] = i1;
            mesh.indices[k++] = i2;
            mesh.indices[k++] = i3;
        }
    }

    UploadMesh(&mesh, false);
    terrainModel_ = LoadModelFromMesh(mesh);
    hasGraphics_ = true;
}

void Terrain::UnloadGraphics() {
    if (hasGraphics_) {
        UnloadModel(terrainModel_);
        terrainModel_ = {};
        hasGraphics_ = false;
    }
}

void Terrain::SpawnDebrisBurst(Vector3 pos, Color color, int count, float speed) {
    if (debris_.size() > 260) return;
    for (int i = 0; i < count; ++i) {
        Debris d;
        d.pos = {pos.x + RandSigned() * 1.2f, pos.y + RandSigned() * 0.8f, pos.z + RandSigned() * 1.2f};
        d.vel = {RandSigned() * speed, 2.5f + std::fabs(RandSigned()) * speed * 0.85f, RandSigned() * speed};
        float s = 0.25f + std::fabs(RandSigned()) * 0.55f;
        d.size = {s, s * 0.75f, s};
        d.color = color;
        d.maxLife = 3.5f + std::fabs(RandSigned()) * 1.8f;
        debris_.push_back(d);
    }
}

void Terrain::CheckRoofCollapse(int groupId) {
    if (groupId < 0) return;
    int wallsAlive = 0;
    for (const auto& b : boxes_) {
        if (b.groupId == groupId && !b.isRoof && !b.destroyed) {
            wallsAlive++;
        }
    }
    if (wallsAlive <= 1) {
        for (auto& b : boxes_) {
            if (b.groupId == groupId && b.isRoof && !b.destroyed) {
                b.destroyed = true;
                SpawnDebrisBurst(b.center, b.color, 14, 7.5f);
            }
        }
    }
}

void Terrain::DamageBox(size_t index, float amount, Vector3 hitPos) {
    if (index >= boxes_.size()) return;
    WorldBox& b = boxes_[index];
    if (!b.destructible || b.destroyed) return;

    b.hp -= amount;
    SpawnDebrisBurst(hitPos, b.color, 2, 4.0f);

    if (b.hp <= 0.0f) {
        b.hp = 0.0f;
        b.destroyed = true;
        SpawnDebrisBurst(b.center, b.color, 10, 6.8f);
        if (!b.isRoof && b.groupId >= 0) {
            CheckRoofCollapse(b.groupId);
        }
    }
}

void Terrain::ApplyBlastDamage(Vector3 center, float radius, float baseDamage) {
    for (size_t i = 0; i < boxes_.size(); ++i) {
        WorldBox& b = boxes_[i];
        if (!b.destructible || b.destroyed) continue;
        float dist = Vector3Distance(center, b.center);
        float effectiveR = radius + std::max(b.size.x, b.size.z) * 0.45f;
        if (dist <= effectiveR) {
            float falloff = std::clamp(1.0f - (dist / effectiveR) * 0.7f, 0.25f, 1.0f);
            DamageBox(i, baseDamage * falloff * 1.4f, b.center);
        }
    }
}

void Terrain::Update(float dt) {
    dt = std::min(dt, 0.05f);
    for (auto& d : debris_) {
        d.life += dt;
        d.vel.y -= 19.6f * dt;
        d.pos = Vector3Add(d.pos, Vector3Scale(d.vel, dt));

        float gy = GetHeightAt(d.pos.x, d.pos.z) + d.size.y * 0.5f;
        if (d.pos.y < gy) {
            d.pos.y = gy;
            d.vel.y = -d.vel.y * 0.35f;
            d.vel.x *= 0.78f;
            d.vel.z *= 0.78f;
        }
    }
    debris_.erase(
        std::remove_if(debris_.begin(), debris_.end(),
                       [](const Debris& d) { return d.life >= d.maxLife; }),
        debris_.end());
}

void Terrain::ResolveHorizontalCollision(Vector3& pos, float radius, float playerHeight) const {
    float footY = pos.y;
    float headY = pos.y + playerHeight;

    for (const auto& box : boxes_) {
        if (box.isRoof || box.destroyed) continue;

        float minX = box.center.x - box.size.x * 0.5f;
        float maxX = box.center.x + box.size.x * 0.5f;
        float minY = box.center.y - box.size.y * 0.5f;
        float maxY = box.center.y + box.size.y * 0.5f;
        float minZ = box.center.z - box.size.z * 0.5f;
        float maxZ = box.center.z + box.size.z * 0.5f;

        if (footY >= maxY - 0.18f || headY <= minY + 0.05f) continue;

        float closestX = std::clamp(pos.x, minX, maxX);
        float closestZ = std::clamp(pos.z, minZ, maxZ);
        float dx = pos.x - closestX;
        float dz = pos.z - closestZ;
        float distSq = dx * dx + dz * dz;

        if (distSq < radius * radius) {
            if (distSq > 0.0001f) {
                float dist = std::sqrt(distSq);
                float push = radius - dist;
                pos.x += (dx / dist) * push;
                pos.z += (dz / dist) * push;
            } else {
                float penLeft = std::fabs(pos.x - minX);
                float penRight = std::fabs(maxX - pos.x);
                float penFront = std::fabs(pos.z - minZ);
                float penBack = std::fabs(maxZ - pos.z);
                float minPen = std::min({penLeft, penRight, penFront, penBack});
                if (minPen == penLeft) pos.x = minX - radius;
                else if (minPen == penRight) pos.x = maxX + radius;
                else if (minPen == penFront) pos.z = minZ - radius;
                else pos.z = maxZ + radius;
            }
        }
    }

    float limit = halfSize_ - 12.0f;
    pos.x = std::clamp(pos.x, -limit, limit);
    pos.z = std::clamp(pos.z, -limit, limit);
}

float Terrain::GetSupportHeight(float x, float z, float radius, float currentFootY) const {
    float bestY = GetHeightAt(x, z);

    for (const auto& box : boxes_) {
        if (box.isRoof || box.destroyed) continue;
        float minX = box.center.x - box.size.x * 0.5f - radius * 0.7f;
        float maxX = box.center.x + box.size.x * 0.5f + radius * 0.7f;
        float minZ = box.center.z - box.size.z * 0.5f - radius * 0.7f;
        float maxZ = box.center.z + box.size.z * 0.5f + radius * 0.7f;
        float topY = box.center.y + box.size.y * 0.5f;

        if (x >= minX && x <= maxX && z >= minZ && z <= maxZ) {
            if (currentFootY >= topY - 0.55f && topY > bestY) {
                bestY = topY;
            }
        }
    }

    return bestY;
}

} // namespace lf::world
