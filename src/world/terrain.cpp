#include "world/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "raymath.h"

namespace lf::world {

namespace {

float SmoothStep(float edge0, float edge1, float x) {
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Простий детермінований псевдовипадковий генератор для стабільної карти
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

} // namespace

Terrain::Terrain(std::string mapId) : mapId_(std::move(mapId)) {
    GenerateLayout();
}

Terrain::~Terrain() {
    UnloadGraphics();
}

void Terrain::GenerateLayout() {
    // Два озера на карті 'village' (базовий макет до перенесення точних координат із HTML)
    lakes_.clear();
    lakes_.push_back({-260.0f, -190.0f, 98.0f, 98.0f, 4.2f});
    lakes_.push_back({340.0f, 240.0f, 112.0f, 112.0f, 4.6f});

    boxes_.clear();

    auto addHouse = [&](float cx, float cz, float w, float d, float h, Color wallColor) {
        float groundY = GetHeightAt(cx, cz);
        // Стіни (коробка-основа для Етапу 1; інтер'єри та руйнування додамо на Етапі 4)
        boxes_.push_back({{cx, groundY + h * 0.5f, cz}, {w, h, d}, wallColor, false});
        // Дах
        boxes_.push_back({{cx, groundY + h + 0.65f, cz}, {w + 1.0f, 1.3f, d + 1.0f}, Color{118, 56, 44, 255}, true});
    };

    // Центральне село вздовж головних доріг
    addHouse(-28.0f, -24.0f, 11.0f, 8.5f, 4.8f, Color{198, 190, 174, 255});
    addHouse(30.0f, -26.0f, 10.5f, 9.0f, 5.2f, Color{186, 170, 152, 255});
    addHouse(-32.0f, 28.0f, 12.0f, 8.0f, 4.6f, Color{176, 112, 92, 255});
    addHouse(34.0f, 30.0f, 14.0f, 9.5f, 5.8f, Color{204, 196, 182, 255});
    addHouse(-78.0f, -22.0f, 9.5f, 8.0f, 4.4f, Color{190, 182, 168, 255});
    addHouse(82.0f, -24.0f, 11.0f, 8.5f, 4.8f, Color{168, 104, 88, 255});
    addHouse(-84.0f, 34.0f, 10.0f, 8.5f, 4.5f, Color{194, 184, 168, 255});
    addHouse(88.0f, 36.0f, 12.5f, 9.0f, 5.0f, Color{184, 174, 158, 255});
    addHouse(24.0f, -86.0f, 13.0f, 9.5f, 5.4f, Color{196, 186, 170, 255});
    addHouse(-26.0f, 92.0f, 11.5f, 8.5f, 4.9f, Color{174, 108, 86, 255});

    // Блокпости, бетонні блоки та ящики біля перехрестя
    auto addCover = [&](float cx, float cz, float w, float h, float d, Color color) {
        float groundY = GetHeightAt(cx, cz);
        boxes_.push_back({{cx, groundY + h * 0.5f, cz}, {w, h, d}, color, false});
    };

    addCover(-10.0f, -9.0f, 3.2f, 1.15f, 0.7f, Color{130, 130, 126, 255});
    addCover(10.0f, -9.0f, 3.2f, 1.15f, 0.7f, Color{130, 130, 126, 255});
    addCover(-10.0f, 9.0f, 3.2f, 1.15f, 0.7f, Color{130, 130, 126, 255});
    addCover(10.0f, 9.0f, 3.2f, 1.15f, 0.7f, Color{130, 130, 126, 255});
    addCover(-15.0f, 0.0f, 1.6f, 1.2f, 1.6f, Color{140, 106, 62, 255});
    addCover(15.0f, 0.0f, 1.8f, 1.4f, 1.6f, Color{122, 94, 54, 255});
    addCover(0.0f, -18.0f, 2.2f, 0.9f, 1.4f, Color{148, 114, 66, 255});

    // Сходинки/ящики для тестування стрибка та висоти
    addCover(-4.0f, 12.0f, 2.0f, 0.7f, 2.0f, Color{110, 96, 72, 255});
    addCover(-1.8f, 12.0f, 2.0f, 1.4f, 2.0f, Color{110, 96, 72, 255});

    // Розсіяні дерева навколо села (стовбур + крона)
    for (int i = 0; i < 95; ++i) {
        float angle = HashFloat(static_cast<uint32_t>(i * 17 + 3)) * 6.2831853f;
        float dist = 55.0f + HashFloat(static_cast<uint32_t>(i * 31 + 11)) * 420.0f;
        float tx = std::cos(angle) * dist;
        float tz = std::sin(angle) * dist;

        if (IsRoadAt(tx, tz) || IsInWater(tx, tz)) {
            continue;
        }
        float gy = GetHeightAt(tx, tz);
        float trunkH = 3.2f + HashFloat(static_cast<uint32_t>(i * 7 + 5)) * 2.2f;
        float crownW = 3.2f + HashFloat(static_cast<uint32_t>(i * 13 + 9)) * 2.4f;
        boxes_.push_back({{tx, gy + trunkH * 0.5f, tz}, {0.75f, trunkH, 0.75f}, Color{92, 66, 44, 255}, false});
        boxes_.push_back({{tx, gy + trunkH + crownW * 0.35f, tz}, {crownW, crownW * 0.9f, crownW}, Color{56, 86, 46, 255}, true});
    }
}

bool Terrain::IsRoadAt(float x, float z) const {
    float roadCurveZ = std::sin(x * 0.0045f) * 38.0f;
    float roadCurveX = std::sin(z * 0.0040f) * 32.0f;
    bool mainEW = std::fabs(z - roadCurveZ) < 6.5f && std::fabs(x) < 1200.0f;
    bool mainNS = std::fabs(x - roadCurveX) < 6.0f && std::fabs(z) < 1200.0f;
    return mainEW || mainNS;
}

bool Terrain::IsInWater(float x, float z) const {
    return GetHeightAt(x, z) < waterLevel_;
}

float Terrain::GetHeightAt(float x, float z) const {
    // Пологий горбистий ландшафт у масштабі села ±1560м
    float h = 0.0f;
    h += std::sin(x * 0.0065f) * std::cos(z * 0.0058f) * 7.2f;
    h += std::sin((x + z) * 0.012f) * 2.6f;
    h += std::cos((x * 0.021f) - (z * 0.017f)) * 1.1f;

    // Вирівнюємо центр села, щоб будинки та перехрестя стояли рівно
    float distCenter = std::sqrt(x * x + z * z);
    float centerFlat = SmoothStep(35.0f, 175.0f, distCenter);
    h *= (0.12f + 0.88f * centerFlat);

    // Підйом пагорбів до країв карти
    float edgeDist = std::max(std::fabs(x), std::fabs(z));
    float ridge = SmoothStep(550.0f, halfSize_, edgeDist);
    h += ridge * ridge * 28.0f;

    // Чаші двох озер
    for (const auto& lake : lakes_) {
        float dx = (x - lake.x) / lake.radiusX;
        float dz = (z - lake.z) / lake.radiusZ;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d < 1.35f) {
            float carve = 1.0f - SmoothStep(0.35f, 1.30f, d);
            h = h * (1.0f - carve) + (waterLevel_ - lake.depth) * carve;
        }
    }

    // Невелике згладжування вздовж головних доріг
    float roadCurveZ = std::sin(x * 0.0045f) * 38.0f;
    float roadCurveX = std::sin(z * 0.0040f) * 32.0f;
    float dRoad = std::min(std::fabs(z - roadCurveZ), std::fabs(x - roadCurveX));
    if (dRoad < 14.0f) {
        float roadBlend = 1.0f - SmoothStep(5.5f, 14.0f, dRoad);
        h = h * (1.0f - roadBlend * 0.45f) + 0.0f * (roadBlend * 0.45f);
    }

    return h;
}

Color Terrain::SampleTerrainColor(float x, float z, float h) const {
    if (h < waterLevel_ - 0.1f) {
        return Color{86, 98, 72, 255}; // Дно озера
    }
    if (h < waterLevel_ + 0.9f) {
        return Color{162, 146, 110, 255}; // Піщано-муловий берег
    }
    if (IsRoadAt(x, z)) {
        return Color{96, 92, 84, 255}; // Асфальт/ґрунтова дорога
    }
    if (h > 14.0f) {
        return Color{112, 110, 96, 255}; // Височина / камінь
    }
    // Легка варіація трави
    float patch = 0.5f + 0.5f * std::sin(x * 0.04f) * std::cos(z * 0.04f);
    auto r = static_cast<unsigned char>(68 + patch * 24);
    auto g = static_cast<unsigned char>(92 + patch * 26);
    auto b = static_cast<unsigned char>(52 + patch * 12);
    return Color{r, g, b, 255};
}

void Terrain::BuildGraphics() {
    if (hasGraphics_) {
        UnloadGraphics();
    }

    // 128x128 клітинок = 16,641 вершина (< 65,535 ліміт uint16_t для OpenGL ES)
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

            // Нормаль через центральні різниці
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

void Terrain::ResolveHorizontalCollision(Vector3& pos, float radius, float playerHeight) const {
    float footY = pos.y;
    float headY = pos.y + playerHeight;

    for (const auto& box : boxes_) {
        if (box.isRoof) {
            continue;
        }
        float minX = box.center.x - box.size.x * 0.5f;
        float maxX = box.center.x + box.size.x * 0.5f;
        float minY = box.center.y - box.size.y * 0.5f;
        float maxY = box.center.y + box.size.y * 0.5f;
        float minZ = box.center.z - box.size.z * 0.5f;
        float maxZ = box.center.z + box.size.z * 0.5f;

        // Пропускаємо, якщо гравець стоїть на блоці або повністю вище/нижче нього
        if (footY >= maxY - 0.18f || headY <= minY + 0.05f) {
            continue;
        }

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
                // Центр усередині AABB — виштовхуємо до найближчої грані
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

    // Обмеження межами карти
    float limit = halfSize_ - 12.0f;
    pos.x = std::clamp(pos.x, -limit, limit);
    pos.z = std::clamp(pos.z, -limit, limit);
}

float Terrain::GetSupportHeight(float x, float z, float radius, float currentFootY) const {
    float bestY = GetHeightAt(x, z);

    for (const auto& box : boxes_) {
        if (box.isRoof) {
            continue;
        }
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
