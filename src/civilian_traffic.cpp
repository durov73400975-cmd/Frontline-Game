#include "civilian_traffic.hpp"

#include <cmath>

namespace lf::world {

namespace {
constexpr float kRadToDeg = 57.2957795f;

TrafficAgent MakeRoadAgent(WorldModelType type, std::vector<Vector2> pts,
                           float speed, Color tint,
                           const std::function<float(float, float)>& getHeight) {
    TrafficAgent a{};
    a.modelType = type;
    a.waypoints = std::move(pts);
    a.speed = speed;
    a.tint = tint;
    a.loop = true;
    if (!a.waypoints.empty()) {
        float y = getHeight ? getHeight(a.waypoints[0].x, a.waypoints[0].y) : 0.0f;
        a.pos = {a.waypoints[0].x, y, a.waypoints[0].y};
        if (a.waypoints.size() > 1) {
            float dx = a.waypoints[1].x - a.waypoints[0].x;
            float dz = a.waypoints[1].y - a.waypoints[0].y;
            a.yawDeg = std::atan2(dx, dz) * kRadToDeg;
        }
    }
    return a;
}

TrafficAgent MakeTrainAgent(std::vector<Vector2> pts, float speed, int cars,
                            const std::function<float(float, float)>& getHeight) {
    TrafficAgent a = MakeRoadAgent(WorldModelType::TrainCar, std::move(pts), speed, WHITE, getHeight);
    a.isTrain = true;
    a.loop = false;
    a.carCount = cars;
    a.carSpacing = 18.2f;
    return a;
}
} // namespace

void CivilianTrafficSystem::BuildForRegion(const std::string& mapId,
                                           const std::function<float(float, float)>& getHeight) {
    agents_.clear();
    mapId_ = mapId;

    if (mapId == "berdyansk") {
        // Coastal highway loop (Berdyansk -> Primorsk direction -> North bypass -> Berdyansk)
        agents_.push_back(MakeRoadAgent(WorldModelType::CityBus,
            {{-180, 12}, {180, 12}, {180, 56}, {-180, 56}},
            11.5f, WHITE, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{-260, -8}, {240, -8}, {240, 26}, {-260, 26}},
            15.5f, Color{218, 224, 232, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{280, -14}, {-280, -14}, {-280, -48}, {280, -48}},
            9.5f, WHITE, getHeight));
        // Long-distance coastal express toward Primorsk
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{-120, 8}, {-1200, 180}, {-2400, 340}, {-1200, 195}},
            18.0f, Color{186, 86, 78, 255}, getHeight));
        // Port rail cargo train
        agents_.push_back(MakeTrainAgent({{-320, 86}, {320, 86}}, 10.5f, 4, getHeight));
        // v21: coastal SUV patrol & ambulance shuttle
        agents_.push_back(MakeRoadAgent(WorldModelType::Suv4x4,
            {{-260, -180}, {460, -180}, {460, 220}, {-260, 220}},
            14.2f, WHITE, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::AmbulanceVan,
            {{-120, -340}, {280, -340}, {280, 140}, {-120, 140}},
            13.6f, WHITE, getHeight));
    } else if (mapId == "kharkiv") {
        // Freedom Square / main avenue ring
        agents_.push_back(MakeRoadAgent(WorldModelType::CityBus,
            {{-160, 10}, {160, 10}, {160, -54}, {-160, -54}},
            11.0f, WHITE, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{220, -10}, {-220, -10}, {-220, 48}, {220, 48}},
            16.0f, Color{102, 148, 196, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{-240, 68}, {260, 68}, {260, 12}, {-240, 12}},
            9.8f, WHITE, getHeight));
        // Regional highway traffic toward Liubotyn / Chuhuiv
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{-200, 14}, {-1400, 120}, {-2600, 260}, {-1400, 136}},
            19.0f, Color{226, 226, 218, 255}, getHeight));
        // Kharkiv railway station passenger train
        agents_.push_back(MakeTrainAgent({{-420, 36}, {420, 36}}, 14.0f, 5, getHeight));
        // v21: commuter minibus & fire engine response route
        agents_.push_back(MakeRoadAgent(WorldModelType::MinibusVan,
            {{-380, -140}, {520, -140}, {520, 180}, {-380, 180}},
            12.8f, WHITE, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::FireTruck,
            {{240, -420}, {760, -420}, {760, 60}, {240, 60}},
            11.8f, WHITE, getHeight));
    } else if (mapId == "donetsk") {
        // Wide boulevard loop
        agents_.push_back(MakeRoadAgent(WorldModelType::CityBus,
            {{-150, 12}, {150, 12}, {150, -48}, {-150, -48}},
            11.2f, WHITE, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{190, -8}, {-190, -8}, {-190, 42}, {190, 42}},
            16.5f, Color{212, 186, 128, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{-220, 56}, {220, 56}, {220, -18}, {-220, -18}},
            9.6f, WHITE, getHeight));
        // Highway link toward Makiivka
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{140, -12}, {1100, -340}, {2200, -680}, {1100, -320}},
            18.5f, Color{192, 94, 84, 255}, getHeight));
        // Donetsk rail hub express train
        agents_.push_back(MakeTrainAgent({{-480, 96}, {-40, 96}}, 13.5f, 6, getHeight));
        // Secondary regional cargo link toward Yasynuvata
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{260, -140}, {680, -1200}, {1080, -2800}, {640, -1180}},
            11.0f, Color{186, 192, 178, 255}, getHeight));
    }
    // Add a second commuter car on suburban loop for Berdyansk & Kharkiv
    if (mapId == "berdyansk") {
        agents_.push_back(MakeRoadAgent(WorldModelType::CityBus,
            {{-620, 48}, {640, 48}, {640, -140}, {-620, -140}},
            10.8f, Color{236, 208, 118, 255}, getHeight));
        // Azov port cargo shuttle & coastal promenade sedan
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{-520, 5540}, {520, 5540}, {520, 5600}, {-520, 5600}},
            9.2f, Color{198, 206, 196, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{-380, 5500}, {420, 5500}, {420, 5450}, {-380, 5450}},
            14.2f, Color{228, 214, 178, 255}, getHeight));
    } else if (mapId == "kharkiv") {
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{120, -160}, {1800, -40}, {3200, 120}, {1800, -10}},
            11.5f, Color{182, 194, 212, 255}, getHeight));
        // Saltivka residential avenue bus & KhTZ SE industrial shuttle
        agents_.push_back(MakeRoadAgent(WorldModelType::CityBus,
            {{420, -340}, {1280, -340}, {1280, 120}, {420, 120}},
            11.4f, Color{222, 230, 238, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{920, 620}, {2100, 620}, {2100, 1220}, {920, 1220}},
            9.6f, Color{178, 188, 172, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{-480, -220}, {340, -220}, {340, 260}, {-480, 260}},
            15.8f, Color{168, 92, 86, 255}, getHeight));
    } else if (mapId == "donetsk") {
        // Kalmius embankment sedan, metallurgical belt truck & secondary city bus
        agents_.push_back(MakeRoadAgent(WorldModelType::Sedan,
            {{320, -420}, {320, 460}, {390, 460}, {390, -420}},
            15.4f, Color{186, 206, 224, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::CargoTruck,
            {{-1180, 360}, {-620, 360}, {-620, 980}, {-1180, 980}},
            9.1f, Color{172, 176, 182, 255}, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::CityBus,
            {{-340, -280}, {480, -280}, {480, 220}, {-340, 220}},
            11.0f, Color{236, 208, 118, 255}, getHeight));
        // v21: pickup utility route & heavy industrial dump truck
        agents_.push_back(MakeRoadAgent(WorldModelType::PickupTruck,
            {{-220, -360}, {440, -360}, {440, 160}, {-220, 160}},
            14.4f, WHITE, getHeight));
        agents_.push_back(MakeRoadAgent(WorldModelType::DumpTruck,
            {{-920, 260}, {-340, 260}, {-340, 780}, {-920, 780}},
            9.2f, WHITE, getHeight));
    }
}

void CivilianTrafficSystem::Update(float dt, const std::function<float(float, float)>& getHeight) {
    if (dt <= 0.0f) return;

    for (auto& a : agents_) {
        if (a.waypoints.size() < 2) continue;
        Vector2 tgt = a.waypoints[a.targetIdx];
        float dx = tgt.x - a.pos.x;
        float dz = tgt.y - a.pos.z;
        float dist = std::hypot(dx, dz);

        if (dist <= a.speed * dt + 0.5f) {
            a.pos.x = tgt.x;
            a.pos.z = tgt.y;
            if (a.loop) {
                a.targetIdx = (a.targetIdx + 1) % a.waypoints.size();
            } else {
                // Smooth ping-pong reversal along rail corridor so trains never stall or disappear
                a.targetIdx = (a.targetIdx == 0) ? (a.waypoints.size() - 1) : 0;
            }
        } else {
            float nx = dx / dist;
            float nz = dz / dist;
            a.pos.x += nx * a.speed * dt;
            a.pos.z += nz * a.speed * dt;
            a.yawDeg = std::atan2(nx, nz) * kRadToDeg;
        }
        a.pos.y = getHeight ? getHeight(a.pos.x, a.pos.z) : 0.0f;
    }
}

void CivilianTrafficSystem::Render(const WorldAssetManager& assets, float lightMul, bool isNight,
                                   Vector3 camPos, float maxDist) const {
    const float maxDistSq = maxDist * maxDist;
    for (const auto& a : agents_) {
        float dx = a.pos.x - camPos.x;
        float dz = a.pos.z - camPos.z;
        if (dx * dx + dz * dz > maxDistSq) continue;

        if (!a.isTrain) {
            WorldModelInstance inst{};
            inst.type = a.modelType;
            inst.pos = a.pos;
            inst.yawDeg = a.yawDeg;
            inst.scale = a.scale;
            inst.tint = a.tint;
            inst.nightGlow = true;
            assets.DrawInstance(inst, lightMul, isNight);
        } else {
            // Render trailing train cars behind lead car along heading vector
            float rad = a.yawDeg / kRadToDeg;
            float bx = -std::sin(rad);
            float bz = -std::cos(rad);
            for (int c = 0; c < a.carCount; ++c) {
                WorldModelInstance inst{};
                inst.type = WorldModelType::TrainCar;
                inst.pos = {
                    a.pos.x + bx * (static_cast<float>(c) * a.carSpacing),
                    a.pos.y,
                    a.pos.z + bz * (static_cast<float>(c) * a.carSpacing)
                };
                inst.yawDeg = a.yawDeg;
                inst.scale = a.scale;
                inst.tint = (c == 0) ? Color{210, 224, 240, 255} : WHITE;
                inst.nightGlow = true;
                assets.DrawInstance(inst, lightMul, isNight);
            }
        }
    }
}

} // namespace lf::world
