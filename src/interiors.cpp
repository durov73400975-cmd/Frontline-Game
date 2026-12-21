#include "interiors.hpp"

#include <algorithm>
#include <cmath>

namespace lf::world {

namespace {
Color ScaleC(Color c, float k) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * k, 8.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * k, 8.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * k, 8.0f, 255.0f)),
        c.a
    };
}

// Helper: places a PropInstance cleanly in world coordinates on top of floorY + supportY
void PlaceProp(BuildingInterior& r, PropId id, float lx, float supportY, float lz,
               float yawDeg = 0.0f, float scale = 1.0f, Color tint = WHITE) {
    PropInstance p{};
    p.id = id;
    p.pos = {r.origin.x + lx, r.origin.y + 0.08f + supportY, r.origin.z + lz};
    p.restPos = p.pos;
    p.yawDeg = yawDeg;
    p.baseYawDeg = yawDeg;
    p.scale = scale;
    p.tint = tint;
    p.collidable = true;
    r.v25Props.push_back(p);
}

BuildingInterior MakeRoom(int id, InteriorKind kind, Vector3 origin, const std::string& mapId) {
    BuildingInterior r{};
    r.id = id;
    r.kind = kind;
    r.origin = origin;
    r.lightsOn = true;

    Color floorTint = (mapId == "berdyansk") ? Color{198, 184, 158, 255} :
                      (mapId == "donetsk"   ? Color{148, 150, 154, 255} :
                                              Color{174, 166, 152, 255});

    // Exact surface heights from assets/models/props_v25/manifest.json
    constexpr float kTableH      = 0.777f;
    constexpr float kDeskH       = 0.762f;
    constexpr float kNightstandH = 0.552f;
    constexpr float kWasherH     = 0.850f;
    constexpr float kFloorSlab   = 0.080f;

    switch (kind) {
        case InteriorKind::Apartment:
            r.size = {9.0f, 3.2f, 7.2f};
            r.props = {
                {{0.0f, 0.04f, 0.0f},  {8.8f, kFloorSlab, 7.0f}, floorTint},           // Floor slab
                {{3.2f, 0.55f, 1.8f},  {1.4f, 1.10f, 0.55f}, Color{186, 178, 162, 255}}, // Stair landing
            };
            // Bedroom corner
            PlaceProp(r, PropId::BedDouble,      -2.7f, 0.0f, -1.9f, 90.0f);
            PlaceProp(r, PropId::Nightstand,     -3.8f, 0.0f, -0.55f, 90.0f);
            PlaceProp(r, PropId::RadioReceiver,  -3.8f, kNightstandH, -0.55f, 70.0f);
            PlaceProp(r, PropId::Smartphone,     -3.7f, kNightstandH, -0.35f, 15.0f);
            PlaceProp(r, PropId::Wardrobe,       -3.8f, 0.0f,  1.6f, 90.0f);
            PlaceProp(r, PropId::FloorLamp,      -1.2f, 0.0f, -2.8f, 0.0f);
            // Living area
            PlaceProp(r, PropId::Sofa3Seat,       0.4f, 0.0f, -2.6f, 0.0f);
            PlaceProp(r, PropId::Armchair,       -0.9f, 0.0f, -1.1f, 35.0f);
            PlaceProp(r, PropId::FlatTv,          0.4f, 0.0f,  2.7f, 180.0f);
            PlaceProp(r, PropId::Bookshelf,       2.1f, 0.0f, -3.1f, 0.0f);
            // Kitchen / Dining corner
            PlaceProp(r, PropId::DiningTable,     2.3f, 0.0f, -0.4f, 0.0f);
            PlaceProp(r, PropId::WoodenChair,     2.3f, 0.0f,  0.35f, 180.0f);
            PlaceProp(r, PropId::WoodenChair,     2.3f, 0.0f, -1.15f, 0.0f);
            PlaceProp(r, PropId::Kettle,          2.0f, kTableH, -0.45f, 20.0f);
            PlaceProp(r, PropId::DinnerPlates,    2.6f, kTableH, -0.30f, 0.0f);
            PlaceProp(r, PropId::MugCup,          2.2f, kTableH, -0.15f, -30.0f);
            PlaceProp(r, PropId::PotPanSet,       2.7f, kTableH, -0.65f, 12.0f);
            PlaceProp(r, PropId::Fridge,          3.85f, 0.0f, -2.6f, -90.0f);
            PlaceProp(r, PropId::WashingMachine,  3.85f, 0.0f, -1.6f, -90.0f);
            PlaceProp(r, PropId::Microwave,       3.85f, kWasherH, -1.6f, -90.0f);
            PlaceProp(r, PropId::Toolbox,         1.5f, 0.0f,  2.6f, 10.0f);
            PlaceProp(r, PropId::HammerWrench,    1.9f, 0.0f,  2.8f, -18.0f);
            r.doors.push_back({{origin.x - 0.5f, origin.y, origin.z + 3.55f}, 1.05f, 2.15f, 0.0f, 0.0f, false, Color{118, 78, 46, 255}});
            break;

        case InteriorKind::Shop:
            r.size = {10.4f, 3.6f, 8.2f};
            r.props = {
                {{0.0f, 0.04f, 0.0f}, {10.2f, kFloorSlab, 8.0f}, Color{186, 186, 182, 255}},
            };
            PlaceProp(r, PropId::ShopShelf,       -2.8f, 0.0f, -1.2f, 90.0f);
            PlaceProp(r, PropId::ShopShelf,        0.0f, 0.0f, -1.2f, 90.0f);
            PlaceProp(r, PropId::ShopShelf,        2.8f, 0.0f, -1.2f, 90.0f);
            PlaceProp(r, PropId::Fridge,           4.2f, 0.0f, -2.6f, -90.0f, 1.0f, Color{215, 232, 244, 255});
            PlaceProp(r, PropId::CheckoutCounter, -2.2f, 0.0f,  2.4f, 0.0f);
            PlaceProp(r, PropId::TrashBin,        -4.1f, 0.0f,  2.6f, 0.0f);
            PlaceProp(r, PropId::WoodenPallet,     3.6f, 0.0f,  2.2f, 0.0f);
            PlaceProp(r, PropId::WoodenCrate,      3.6f, 0.127f, 2.2f, 8.0f, 0.9f);
            PlaceProp(r, PropId::ForkliftPalletJack, 2.5f, 0.0f, 2.6f, 110.0f);
            r.doors.push_back({{origin.x + 1.8f, origin.y, origin.z + 4.05f}, 1.20f, 2.25f, 0.0f, 0.0f, false, Color{72, 112, 152, 255}});
            break;

        case InteriorKind::Hospital:
            r.size = {11.0f, 3.6f, 8.6f};
            r.props = {
                {{0.0f, 0.04f, 0.0f}, {10.8f, kFloorSlab, 8.4f}, Color{216, 224, 226, 255}},
            };
            PlaceProp(r, PropId::HospitalBed,     -3.3f, 0.0f, -2.0f, 0.0f);
            PlaceProp(r, PropId::HospitalBed,      0.0f, 0.0f, -2.0f, 0.0f);
            PlaceProp(r, PropId::HospitalBed,      3.3f, 0.0f, -2.0f, 0.0f);
            PlaceProp(r, PropId::IvDripStand,     -2.4f, 0.0f, -2.4f, 0.0f);
            PlaceProp(r, PropId::IvDripStand,      0.9f, 0.0f, -2.4f, 0.0f);
            PlaceProp(r, PropId::EcgMonitor,      -2.3f, 0.0f, -1.3f, -25.0f);
            PlaceProp(r, PropId::MedicineCabinet,  4.4f, 0.0f,  1.6f, -90.0f);
            PlaceProp(r, PropId::Stretcher,        1.6f, 0.0f,  2.3f, 90.0f);
            PlaceProp(r, PropId::OfficeDesk,      -3.4f, 0.0f,  2.2f, 0.0f);
            PlaceProp(r, PropId::OfficeChair,     -3.4f, 0.0f,  2.9f, 180.0f);
            PlaceProp(r, PropId::DesktopMonitor,  -3.5f, kDeskH, 2.0f, 0.0f);
            PlaceProp(r, PropId::LandlinePhone,   -2.9f, kDeskH, 2.15f, -15.0f);
            r.doors.push_back({{origin.x - 0.6f, origin.y, origin.z + 4.25f}, 1.30f, 2.25f, 0.0f, 0.0f, false, Color{202, 218, 222, 255}});
            break;

        case InteriorKind::School:
            r.size = {10.0f, 3.5f, 8.0f};
            r.props = {
                {{0.0f, 0.04f, 0.0f}, {9.8f, kFloorSlab, 7.8f}, Color{184, 166, 134, 255}},
            };
            PlaceProp(r, PropId::Chalkboard,       0.0f, 0.60f, -3.72f, 0.0f); // mounted on rear wall
            PlaceProp(r, PropId::OfficeDesk,       0.0f, 0.0f, -2.5f, 0.0f);
            PlaceProp(r, PropId::OfficeChair,      0.0f, 0.0f, -3.15f, 0.0f);
            PlaceProp(r, PropId::Laptop,          -0.2f, kDeskH, -2.45f, 0.0f);
            PlaceProp(r, PropId::MugCup,           0.45f, kDeskH, -2.45f, 0.0f);
            PlaceProp(r, PropId::SchoolDesk,      -2.2f, 0.0f, -0.4f, 0.0f);
            PlaceProp(r, PropId::WoodenChair,     -2.2f, 0.0f,  0.15f, 180.0f);
            PlaceProp(r, PropId::SchoolDesk,       2.2f, 0.0f, -0.4f, 0.0f);
            PlaceProp(r, PropId::WoodenChair,      2.2f, 0.0f,  0.15f, 180.0f);
            PlaceProp(r, PropId::SchoolDesk,      -2.2f, 0.0f,  1.6f, 0.0f);
            PlaceProp(r, PropId::WoodenChair,     -2.2f, 0.0f,  2.15f, 180.0f);
            PlaceProp(r, PropId::SchoolDesk,       2.2f, 0.0f,  1.6f, 0.0f);
            PlaceProp(r, PropId::WoodenChair,      2.2f, 0.0f,  2.15f, 180.0f);
            PlaceProp(r, PropId::Bookshelf,       -4.1f, 0.0f, -2.0f, 90.0f);
            PlaceProp(r, PropId::TrashBin,         4.1f, 0.0f,  2.6f, 0.0f);
            r.doors.push_back({{origin.x - 0.5f, origin.y, origin.z + 3.95f}, 1.15f, 2.20f, 0.0f, 0.0f, false, Color{136, 98, 62, 255}});
            break;

        case InteriorKind::Office:
            r.size = {9.4f, 3.4f, 7.6f};
            r.props = {
                {{0.0f, 0.04f, 0.0f}, {9.2f, kFloorSlab, 7.4f}, Color{154, 158, 166, 255}},
            };
            PlaceProp(r, PropId::OfficeDesk,      -2.1f, 0.0f, -1.2f, 0.0f);
            PlaceProp(r, PropId::OfficeChair,     -2.1f, 0.0f, -0.45f, 180.0f);
            PlaceProp(r, PropId::DesktopMonitor,  -2.2f, kDeskH, -1.35f, 0.0f);
            PlaceProp(r, PropId::LandlinePhone,   -1.6f, kDeskH, -1.20f, -20.0f);
            PlaceProp(r, PropId::OfficeDesk,       2.1f, 0.0f, -1.2f, 0.0f);
            PlaceProp(r, PropId::OfficeChair,      2.1f, 0.0f, -0.45f, 180.0f);
            PlaceProp(r, PropId::Laptop,           2.0f, kDeskH, -1.20f, 5.0f);
            PlaceProp(r, PropId::Smartphone,       2.5f, kDeskH, -1.15f, -12.0f);
            PlaceProp(r, PropId::FilingCabinet,   -0.9f, 0.0f, -3.1f, 0.0f);
            PlaceProp(r, PropId::FilingCabinet,    0.0f, 0.0f, -3.1f, 0.0f);
            PlaceProp(r, PropId::FilingCabinet,    0.9f, 0.0f, -3.1f, 0.0f);
            PlaceProp(r, PropId::CrtTv,            3.6f, 0.0f, -2.8f, -35.0f);
            PlaceProp(r, PropId::Bookshelf,       -3.9f, 0.0f,  1.2f, 90.0f);
            PlaceProp(r, PropId::Armchair,         2.9f, 0.0f,  1.8f, -135.0f);
            PlaceProp(r, PropId::FloorLamp,        3.7f, 0.0f,  2.6f, 0.0f);
            PlaceProp(r, PropId::TrashBin,        -3.5f, 0.0f,  2.8f, 0.0f);
            r.doors.push_back({{origin.x - 0.5f, origin.y, origin.z + 3.75f}, 1.05f, 2.15f, 0.0f, 0.0f, false, Color{84, 92, 104, 255}});
            break;
    }
    return r;
}
} // namespace

void InteriorSystem::BuildForRegion(const std::string& mapId, float baseY) {
    interiors_.clear();
    regionId_ = mapId;
    interiors_.push_back(MakeRoom(1, InteriorKind::Apartment, {-28.0f, baseY,  24.0f}, mapId));
    interiors_.push_back(MakeRoom(2, InteriorKind::Shop,      { 30.0f, baseY,  24.0f}, mapId));
    interiors_.push_back(MakeRoom(3, InteriorKind::Hospital,  {-32.0f, baseY, -28.0f}, mapId));
    interiors_.push_back(MakeRoom(4, InteriorKind::School,    { 34.0f, baseY, -28.0f}, mapId));
    interiors_.push_back(MakeRoom(5, InteriorKind::Office,    {  0.0f, baseY, -44.0f}, mapId));
}

void InteriorSystem::Clear() {
    interiors_.clear();
    regionId_.clear();
}

void InteriorSystem::Update(float dt, Vector3 playerPos, Vector3 camForward,
                            PropLibraryManager* propLib) {
    if (dt <= 0.0f) return;
    for (auto& r : interiors_) {
        float dx = r.origin.x - playerPos.x;
        float dz = r.origin.z - playerPos.z;
        if (dx * dx + dz * dz > 65.0f * 65.0f) continue;
        for (auto& d : r.doors) {
            float target = d.targetOpen ? 1.0f : 0.0f;
            d.openAmt += (target - d.openAmt) * std::min(1.0f, dt * 6.5f);
        }
        if (propLib) {
            const float floorY = r.origin.y + 0.08f;
            propLib->UpdateProps(r.v25Props, dt, playerPos, camForward,
                                 [floorY](float, float) { return floorY; });
        }
    }
}

bool InteriorSystem::InteractNearest(Vector3 playerPos, float maxDist,
                                     PropLibraryManager* propLib) {
    const float maxD2 = maxDist * maxDist;
    // 1. Check doors first
    for (auto& r : interiors_) {
        for (auto& d : r.doors) {
            float dx = d.hingePos.x - playerPos.x;
            float dz = d.hingePos.z - playerPos.z;
            if (dx * dx + dz * dz <= maxD2) {
                d.targetOpen = !d.targetOpen;
                return true;
            }
        }
    }
    // 2. Check openable v25 props (wardrobe, fridge, microwave, toolbox, laptop, filing/medicine cabinet, nightstand)
    if (propLib) {
        for (auto& r : interiors_) {
            if (propLib->ToggleOpenNearest(r.v25Props, playerPos, maxDist)) return true;
        }
    }
    // 3. Fallback: toggle room ceiling light when standing inside
    for (auto& r : interiors_) {
        if (std::fabs(playerPos.x - r.origin.x) < r.size.x * 0.45f &&
            std::fabs(playerPos.z - r.origin.z) < r.size.z * 0.45f) {
            r.lightsOn = !r.lightsOn;
            return true;
        }
    }
    return false;
}

bool InteriorSystem::InteractInspectNearest(Vector3 playerPos, float maxDist,
                                            PropLibraryManager* propLib) {
    if (!propLib) return false;
    for (auto& r : interiors_) {
        if (propLib->ToggleInspectNearest(r.v25Props, playerPos, maxDist)) return true;
    }
    return false;
}

bool InteriorSystem::InteractUseNearest(Vector3 playerPos, float maxDist,
                                        PropLibraryManager* propLib) {
    if (!propLib) return false;
    for (auto& r : interiors_) {
        if (propLib->ToggleUseNearest(r.v25Props, playerPos, maxDist)) return true;
    }
    return false;
}

bool InteriorSystem::InteractCarryNearest(Vector3 playerPos, float maxDist,
                                          PropLibraryManager* propLib) {
    if (!propLib) return false;
    for (auto& r : interiors_) {
        const float floorY = r.origin.y + 0.08f;
        if (propLib->ToggleCarryNearest(r.v25Props, playerPos, maxDist,
                                        [floorY](float, float) { return floorY; })) {
            return true;
        }
    }
    return false;
}

std::string InteriorSystem::GetNearestPropPrompt(Vector3 playerPos, float maxDist,
                                                 const PropLibraryManager* propLib) const {
    if (!propLib) return {};
    for (const auto& r : interiors_) {
        std::string s = propLib->GetNearestPrompt(r.v25Props, playerPos, maxDist);
        if (!s.empty()) return s;
    }
    return {};
}

int InteriorSystem::GetOpenDoorCount() const {
    int count = 0;
    for (const auto& r : interiors_) {
        for (const auto& d : r.doors) {
            if (d.targetOpen) count++;
        }
    }
    return count;
}

int InteriorSystem::GetTotalV25PropCount() const {
    int count = 0;
    for (const auto& r : interiors_) count += static_cast<int>(r.v25Props.size());
    return count;
}

void InteriorSystem::Render(Vector3 camPos, float maxDist, float worldLightMul,
                            const PropLibraryManager* propLib, bool isNight) const {
    const float maxD2 = maxDist * maxDist;
    for (const auto& r : interiors_) {
        float dx = r.origin.x - camPos.x;
        float dz = r.origin.z - camPos.z;
        if (dx * dx + dz * dz > maxD2) continue;

        float roomLight = r.lightsOn ? std::max(0.88f, worldLightMul) : std::max(0.28f, worldLightMul * 0.5f);
        // Structural floor slabs
        for (const auto& p : r.props) {
            Vector3 wp{r.origin.x + p.localPos.x, r.origin.y + p.localPos.y, r.origin.z + p.localPos.z};
            DrawCube(wp, p.size.x, p.size.y, p.size.z, ScaleC(p.color, roomLight));
        }
        // Render grounded 3D GLB props via PropLibraryManager
        if (propLib) {
            propLib->RenderProps(r.v25Props, camPos, roomLight, isNight || !r.lightsOn);
        }
        // Ceiling light fixture
        Color bulbC = r.lightsOn ? Color{255, 240, 198, 255} : Color{72, 76, 82, 255};
        DrawCube({r.origin.x, r.origin.y + r.size.y - 0.14f, r.origin.z}, 1.35f, 0.10f, 0.36f, bulbC);

        // Hinged animated doors (smooth 90 deg swing)
        for (const auto& d : r.doors) {
            float yawRad = (d.baseYawDeg + d.openAmt * 88.0f) * 0.0174532925f;
            float cx = d.hingePos.x + std::cos(yawRad) * (d.width * 0.5f);
            float cz = d.hingePos.z - std::sin(yawRad) * (d.width * 0.5f);
            Vector3 center{cx, d.hingePos.y + d.height * 0.5f, cz};
            Color dc = ScaleC(d.color, roomLight);
            if (std::fabs(std::cos(yawRad)) > std::fabs(std::sin(yawRad))) {
                DrawCube(center, d.width, d.height, 0.10f, dc);
            } else {
                DrawCube(center, 0.10f, d.height, d.width, dc);
            }
        }
    }
}

} // namespace lf::world
