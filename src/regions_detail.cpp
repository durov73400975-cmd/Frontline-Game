#include "regions_detail.hpp"

#include <cmath>

namespace lf::world::regions {

namespace {

void PushDetailBox(std::vector<WorldBox>& boxes, float cx, float baseY, float cz,
                   float sx, float sy, float sz, Color col,
                   bool isRoof = false, unsigned char lodTier = 0, bool structural = true) {
    WorldBox b{};
    b.center = {cx, baseY + sy * 0.5f, cz};
    b.size = {sx, sy, sz};
    b.color = col;
    b.isRoof = isRoof;
    b.structural = structural;
    b.decor = !structural;
    b.lodTier = lodTier;
    b.destructible = false;
    b.isReconstruction = false;
    boxes.push_back(b);
}

// Enterable room with doorway opening along +Z (or -Z) so the player can walk inside.
// Wall thickness t = 0.45 m, doorway width = 2.6 m, clear ceiling height = 3.4 m.
void AddEnterableBuilding(std::vector<WorldBox>& boxes, float cx, float cz,
                          float w, float d, float h,
                          Color wallCol, Color floorCol, Color roofCol, Color propCol,
                          int propKind, const std::function<float(float, float)>& getHeight) {
    const float y0 = getHeight(cx, cz);
    const float t = 0.45f;
    const float doorW = 2.6f;
    const float hw = w * 0.5f;
    const float hd = d * 0.5f;

    // Floor slab & ceiling roof
    PushDetailBox(boxes, cx, y0 - 0.10f, cz, w, 0.20f, d, floorCol, false, 1, true);
    PushDetailBox(boxes, cx, y0 + h, cz, w + 0.5f, 0.35f, d + 0.5f, roofCol, true, 0, true);

    // Back wall (-Z), Left wall (-X), Right wall (+X)
    PushDetailBox(boxes, cx, y0, cz - hd + t * 0.5f, w, h, t, wallCol, false, 0, true);
    PushDetailBox(boxes, cx - hw + t * 0.5f, y0, cz, t, h, d - t * 2.0f, wallCol, false, 0, true);
    PushDetailBox(boxes, cx + hw - t * 0.5f, y0, cz, t, h, d - t * 2.0f, wallCol, false, 0, true);

    // Front wall (+Z) split with a wide walkable doorway
    const float sideSegW = (w - doorW) * 0.5f;
    if (sideSegW > 0.3f) {
        PushDetailBox(boxes, cx - (doorW * 0.5f + sideSegW * 0.5f), y0, cz + hd - t * 0.5f,
                      sideSegW, h, t, wallCol, false, 0, true);
        PushDetailBox(boxes, cx + (doorW * 0.5f + sideSegW * 0.5f), y0, cz + hd - t * 0.5f,
                      sideSegW, h, t, wallCol, false, 0, true);
    }
    // Door lintel above doorway (player walks under it)
    PushDetailBox(boxes, cx, y0 + 2.45f, cz + hd - t * 0.5f, doorW, h - 2.45f, t, wallCol, false, 1, true);

    // Interior partition wall with opening (creates 2 rooms)
    const float partW = w * 0.38f;
    PushDetailBox(boxes, cx - hw + partW * 0.5f + t, y0, cz - d * 0.08f,
                  partW, h - 0.1f, 0.25f, Color{216, 212, 202, 255}, false, 2, true);

    // Interior furniture / cover props (LOD 2)
    if (propKind == 0) {
        // Private house: table + crates + bed
        PushDetailBox(boxes, cx - hw + 2.2f, y0, cz - hd + 1.8f, 1.8f, 0.65f, 1.0f, propCol, false, 2, false);
        PushDetailBox(boxes, cx + hw - 2.0f, y0, cz - hd + 2.0f, 1.2f, 0.85f, 2.0f, Color{168, 178, 188, 255}, false, 2, false);
        PushDetailBox(boxes, cx + hw - 1.8f, y0, cz + 1.2f, 0.9f, 0.75f, 0.9f, Color{118, 92, 62, 255}, false, 2, false);
    } else if (propKind == 1) {
        // Shop: shelving aisles + checkout counter
        for (int i = -1; i <= 1; ++i) {
            PushDetailBox(boxes, cx + i * 3.0f, y0, cz - 1.2f, 0.75f, 2.0f, 3.8f, propCol, false, 2, false);
        }
        PushDetailBox(boxes, cx - 2.4f, y0, cz + hd - 2.4f, 3.0f, 1.0f, 0.8f, Color{148, 126, 98, 255}, false, 2, false);
    } else if (propKind == 2) {
        // School: rows of classroom desks + blackboard
        for (int r = 0; r < 2; ++r) {
            for (int c = -1; c <= 1; ++c) {
                PushDetailBox(boxes, cx + c * 2.8f, y0, cz - 1.6f + r * 2.4f,
                              1.4f, 0.78f, 0.65f, propCol, false, 2, false);
            }
        }
        PushDetailBox(boxes, cx, y0 + 1.2f, cz - hd + 0.6f, 4.4f, 1.4f, 0.12f, Color{38, 66, 48, 255}, false, 2, false);
    } else {
        // Hospital: medical beds along walls + reception desk
        for (int i = -1; i <= 1; ++i) {
            PushDetailBox(boxes, cx + i * 3.2f, y0, cz - hd + 1.8f, 1.1f, 0.75f, 2.1f, Color{226, 232, 236, 255}, false, 2, false);
        }
        PushDetailBox(boxes, cx + 2.8f, y0, cz + hd - 2.4f, 2.8f, 1.05f, 0.85f, Color{212, 220, 224, 255}, false, 2, false);
    }
}

void AddSidewalkStrip(std::vector<WorldBox>& boxes, const std::function<float(float, float)>& getHeight,
                      float x0, float z0, float x1, float z1, float width, int steps) {
    for (int i = 0; i < steps; ++i) {
        float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(steps);
        float px = x0 + (x1 - x0) * t;
        float pz = z0 + (z1 - z0) * t;
        float len = std::hypot(x1 - x0, z1 - z0) / static_cast<float>(steps);
        bool alongX = std::fabs(x1 - x0) >= std::fabs(z1 - z0);
        float sx = alongX ? len : width;
        float sz = alongX ? width : len;
        PushDetailBox(boxes, px, getHeight(px, pz) + 0.02f, pz, sx, 0.14f, sz,
                      Color{174, 172, 166, 255}, false, 1, false);
    }
}

void PushModel(std::vector<WorldModelInstance>& out, WorldModelType type,
               float x, float z, float yawDeg, float scale, Color tint,
               unsigned char lodTier, bool nightGlow,
               const std::function<float(float, float)>& getHeight) {
    WorldModelInstance inst{};
    inst.type = type;
    inst.pos = {x, getHeight(x, z), z};
    inst.yawDeg = yawDeg;
    inst.scale = scale;
    inst.tint = tint;
    inst.lodTier = lodTier;
    inst.nightGlow = nightGlow;
    out.push_back(inst);
}

} // namespace

void BuildRegionInteriors(const std::string& mapId,
                          std::vector<WorldBox>& boxes,
                          std::vector<LandmarkMarker>& landmarks,
                          const RegionCallbacks& cb) {
    if (!cb.getHeight) return;

    if (mapId == "berdyansk") {
        AddEnterableBuilding(boxes, -28.0f, 18.0f, 12.0f, 9.0f, 3.6f,
                             {198, 192, 178, 255}, {132, 128, 120, 255}, {118, 66, 56, 255}, {134, 96, 62, 255}, 1, cb.getHeight);
        AddEnterableBuilding(boxes, -48.0f, 16.0f, 14.0f, 10.0f, 3.8f,
                             {218, 222, 224, 255}, {182, 188, 190, 255}, {84, 92, 98, 255}, {200, 212, 218, 255}, 3, cb.getHeight);
        AddEnterableBuilding(boxes, 26.0f, -16.0f, 14.0f, 10.0f, 3.8f,
                             {186, 158, 132, 255}, {154, 142, 124, 255}, {76, 80, 84, 255}, {138, 98, 64, 255}, 2, cb.getHeight);
        AddEnterableBuilding(boxes, -18.0f, -28.0f, 9.5f, 8.0f, 3.4f,
                             {208, 198, 180, 255}, {148, 138, 124, 255}, {122, 64, 54, 255}, {126, 88, 56, 255}, 0, cb.getHeight);
        AddSidewalkStrip(boxes, cb.getHeight, -60.0f, 32.0f, 60.0f, 32.0f, 2.8f, 10);
        landmarks.push_back({"Магазин (вхід)", {-28, 8, 18}, false});
        landmarks.push_back({"Лікарня (вхід)", {-48, 8, 16}, false});
        landmarks.push_back({"Школа (вхід)", {26, 8, -16}, false});
    } else if (mapId == "kharkiv") {
        AddEnterableBuilding(boxes, -34.0f, 26.0f, 13.0f, 9.5f, 3.8f,
                             {204, 196, 182, 255}, {142, 138, 130, 255}, {74, 78, 84, 255}, {128, 96, 62, 255}, 1, cb.getHeight);
        AddEnterableBuilding(boxes, 38.0f, -28.0f, 15.0f, 10.5f, 4.0f,
                             {222, 226, 228, 255}, {188, 194, 198, 255}, {80, 88, 96, 255}, {204, 214, 220, 255}, 3, cb.getHeight);
        AddEnterableBuilding(boxes, -48.0f, -34.0f, 15.0f, 10.5f, 4.0f,
                             {188, 152, 122, 255}, {152, 140, 126, 255}, {72, 76, 80, 255}, {132, 92, 58, 255}, 2, cb.getHeight);
        AddEnterableBuilding(boxes, 18.0f, 38.0f, 9.5f, 8.0f, 3.5f,
                             {206, 196, 182, 255}, {146, 136, 122, 255}, {116, 62, 52, 255}, {122, 84, 52, 255}, 0, cb.getHeight);
        AddSidewalkStrip(boxes, cb.getHeight, -70.0f, 0.0f, 70.0f, 0.0f, 3.2f, 12);
        AddSidewalkStrip(boxes, cb.getHeight, 0.0f, -70.0f, 0.0f, 70.0f, 3.2f, 12);
        landmarks.push_back({"Магазин (вхід)", {-34, 8, 26}, false});
        landmarks.push_back({"Лікарня (вхід)", {38, 8, -28}, false});
        landmarks.push_back({"Школа (вхід)", {-48, 8, -34}, false});
    } else if (mapId == "donetsk") {
        AddEnterableBuilding(boxes, -28.0f, 16.0f, 13.0f, 9.5f, 3.8f,
                             {198, 194, 186, 255}, {136, 134, 128, 255}, {72, 76, 82, 255}, {126, 92, 60, 255}, 1, cb.getHeight);
        AddEnterableBuilding(boxes, -58.0f, 20.0f, 15.0f, 10.5f, 4.0f,
                             {220, 224, 226, 255}, {184, 190, 194, 255}, {80, 88, 96, 255}, {202, 212, 218, 255}, 3, cb.getHeight);
        AddEnterableBuilding(boxes, 48.0f, 18.0f, 15.0f, 10.5f, 4.0f,
                             {186, 154, 128, 255}, {152, 140, 124, 255}, {72, 76, 80, 255}, {130, 90, 56, 255}, 2, cb.getHeight);
        AddEnterableBuilding(boxes, -22.0f, -34.0f, 9.5f, 8.0f, 3.5f,
                             {204, 196, 180, 255}, {148, 138, 124, 255}, {118, 64, 54, 255}, {124, 86, 54, 255}, 0, cb.getHeight);
        AddSidewalkStrip(boxes, cb.getHeight, -68.0f, 0.0f, 68.0f, 0.0f, 3.2f, 12);
        AddSidewalkStrip(boxes, cb.getHeight, 0.0f, -68.0f, 0.0f, 68.0f, 3.2f, 12);
        landmarks.push_back({"Магазин (вхід)", {-28, 8, 16}, false});
        landmarks.push_back({"Лікарня (вхід)", {-58, 8, 20}, false});
        landmarks.push_back({"Школа (вхід)", {48, 8, 18}, false});
    }
}

void PopulateRegionWorldModels(const std::string& mapId,
                               const std::vector<LandmarkMarker>& /*landmarks*/,
                               std::vector<WorldModelInstance>& outModels,
                               const std::function<float(float, float)>& getHeight) {
    outModels.clear();
    if (!IsRegionalMap(mapId) || !getHeight) return;

    auto isSafeDrySpot = [&](float x, float z) -> bool {
        return !IsWaterOnRegion(mapId, x, z);
    };

    // Street lighting lines along main corridors (skip river/water crossings)
    for (int i = -5; i <= 5; ++i) {
        float c = static_cast<float>(i) * 20.0f;
        if (isSafeDrySpot(c, -9.0f)) {
            PushModel(outModels, WorldModelType::StreetLamp, c, -9.0f, 0.0f, 1.0f, WHITE, 1, true, getHeight);
        }
        if (isSafeDrySpot(c, 9.0f)) {
            PushModel(outModels, WorldModelType::StreetLamp, c,  9.0f, 180.0f, 1.0f, WHITE, 1, true, getHeight);
        }
        if (i % 2 == 0 && isSafeDrySpot(c + 4.0f, 11.2f)) {
            PushModel(outModels, WorldModelType::Bench, c + 4.0f, 11.2f, 180.0f, 1.0f, WHITE, 2, false, getHeight);
        }
    }

    // Civilian vehicles & bus stops (verified dry coordinates away from rivers)
    if (isSafeDrySpot(14.0f, 12.0f))
        PushModel(outModels, WorldModelType::BusStop, 14.0f, 12.0f, 180.0f, 1.0f, WHITE, 1, false, getHeight);
    if (isSafeDrySpot(6.0f, 10.5f))
        PushModel(outModels, WorldModelType::CityBus, 6.0f, 10.5f, 90.0f, 1.0f, WHITE, 0, true, getHeight);
    PushModel(outModels, WorldModelType::Sedan, -14.0f, -6.5f, 90.0f, 1.0f, Color{220, 224, 232, 255}, 0, true, getHeight);
    const float eastCarX = (mapId == "donetsk") ? -42.0f : 34.0f;
    if (isSafeDrySpot(eastCarX, -6.5f))
        PushModel(outModels, WorldModelType::Sedan, eastCarX, -6.5f, -90.0f, 1.0f, Color{180, 92, 82, 255}, 0, true, getHeight);
    PushModel(outModels, WorldModelType::CargoTruck, -36.0f, 7.5f, 90.0f, 1.0f, WHITE, 0, true, getHeight);

    // Park & avenue trees (real pine/oak GLBs, never placed in water)
    for (int i = -6; i <= 6; ++i) {
        if (i == 0) continue;
        float pos = static_cast<float>(i) * 16.5f;
        if (isSafeDrySpot(pos, -14.5f)) {
            PushModel(outModels, (i % 2 == 0) ? WorldModelType::TreeOak : WorldModelType::TreePine,
                      pos, -14.5f, static_cast<float>(i * 37), 1.0f + (std::abs(i) % 3) * 0.12f,
                      WHITE, 1, false, getHeight);
        }
        if (isSafeDrySpot(pos, 15.5f) && std::abs(i) >= 2) {
            PushModel(outModels, (i % 2 != 0) ? WorldModelType::TreeOak : WorldModelType::TreePine,
                      pos, 15.5f, static_cast<float>(i * 53), 0.92f + (std::abs(i) % 3) * 0.10f,
                      WHITE, 1, false, getHeight);
        }
    }

    // Region-specific flagship .glb landmarks
    if (mapId == "berdyansk") {
        // Sea port cranes & coastal promenade
        PushModel(outModels, WorldModelType::PortCrane, -48.0f, 134.0f, 180.0f, 1.05f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::PortCrane, -20.0f, 134.0f, 180.0f, 1.05f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::PortCrane,   8.0f, 134.0f, 180.0f, 1.05f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::PanelHouse, -42.0f, -48.0f, 0.0f, 1.0f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::School, 46.0f, -34.0f, 180.0f, 1.0f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::Hospital, -68.0f, 24.0f, 90.0f, 1.0f, WHITE, 0, true, getHeight);
        PushModel(outModels, WorldModelType::Shop, -28.0f, 36.0f, 0.0f, 1.0f, WHITE, 1, true, getHeight);
    } else if (mapId == "kharkiv") {
        // Railway train cars + city blocks + school/hospital
        for (int c = 0; c < 4; ++c) {
            PushModel(outModels, WorldModelType::TrainCar, -96.0f + c * 18.2f, 36.0f, 90.0f, 1.0f, WHITE, 0, true, getHeight);
        }
        PushModel(outModels, WorldModelType::PanelHouse, -68.0f, -62.0f, 0.0f, 1.1f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::PanelHouse, 68.0f, -62.0f, 180.0f, 1.1f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::School, -72.0f, -26.0f, 90.0f, 1.0f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::Hospital, 68.0f, -26.0f, -90.0f, 1.0f, WHITE, 0, true, getHeight);
        PushModel(outModels, WorldModelType::Shop, -34.0f, 44.0f, 0.0f, 1.0f, WHITE, 1, true, getHeight);
    } else if (mapId == "donetsk") {
        // Railway train cars + residential quarters + school/hospital
        for (int c = 0; c < 5; ++c) {
            PushModel(outModels, WorldModelType::TrainCar, -56.0f + c * 18.2f, 96.0f, 90.0f, 1.0f, WHITE, 0, true, getHeight);
        }
        PushModel(outModels, WorldModelType::PanelHouse, 52.0f, -52.0f, 0.0f, 1.08f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::PanelHouse, -62.0f, -18.0f, 90.0f, 1.05f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::School, 72.0f, 24.0f, -90.0f, 1.0f, WHITE, 0, false, getHeight);
        PushModel(outModels, WorldModelType::Hospital, -84.0f, 28.0f, 90.0f, 1.0f, WHITE, 0, true, getHeight);
        PushModel(outModels, WorldModelType::Shop, -28.0f, 34.0f, 0.0f, 1.0f, WHITE, 1, true, getHeight);
    }

    // Surrounding settlements: scatter real private house GLBs & trees at every settlement
    for (const auto& s : GetSettlements(mapId)) {
        PushModel(outModels, WorldModelType::PrivateHouse, s.x - 10.0f, s.z - 8.0f, 0.0f, 1.0f, WHITE, 1, false, getHeight);
        PushModel(outModels, WorldModelType::PrivateHouse, s.x + 11.0f, s.z + 6.0f, 180.0f, 1.0f, WHITE, 1, false, getHeight);
        PushModel(outModels, WorldModelType::Shop, s.x, s.z + 12.0f, 0.0f, 0.9f, WHITE, 1, true, getHeight);
        PushModel(outModels, WorldModelType::TreePine, s.x - 16.0f, s.z + 10.0f, 45.0f, 1.1f, WHITE, 2, false, getHeight);
    }
}

} // namespace lf::world::regions
