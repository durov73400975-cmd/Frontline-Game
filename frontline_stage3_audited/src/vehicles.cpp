#include "touch.hpp"
#include "vehicles.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"

namespace lf::gameplay {

const std::vector<DroneModelDef>& GetDroneCatalog() {
    static const std::vector<DroneModelDef> kCatalog = {
        {"scout_mini",   "Scout Mini (Obs)",   0,    24.0f,  460.0f, 1.00f, false, false, Color{34, 38, 42, 255}},
        {"cinewhoop_hd", "CineWhoop HD",       450,  20.0f,  580.0f, 0.85f, true,  false, Color{48, 62, 54, 255}},
        {"long_range",   "Long-Range Recon",   1100, 30.0f, 1100.0f, 0.55f, false, false, Color{58, 54, 44, 255}},
        {"thermal_obs",  "Thermal Observer",   2200, 26.0f, 1600.0f, 0.45f, true,  true,  Color{40, 48, 60, 255}}
    };
    return kCatalog;
}

const DroneModelDef& GetDroneModelById(const std::string& id) {
    const auto& cat = GetDroneCatalog();
    for (const auto& d : cat) if (id == d.id) return d;
    return cat[0];
}

void VehicleSystem::ApplyDroneModel(const std::string& modelId) {
    const auto& def = GetDroneModelById(modelId);
    drone_.modelId = def.id;
    drone_.modelName = def.name;
    drone_.maxSpeed = def.maxSpeed;
    drone_.maxRange = def.maxRange;
    drone_.batteryDrainMul = def.batteryDrainMul;
    drone_.hasPropGuards = def.hasPropGuards;
    drone_.hasThermalFilter = def.hasThermalFilter;
    drone_.frameColor = def.frameColor;
}

void VehicleSystem::SetupSeats(Vehicle& v) {
    v.seats.clear();
    switch (v.type) {
        case VehicleType::Quad:
            v.seats.push_back({"Водій", false, false});
            v.seats.push_back({"Пасажир", false, false});
            break;
        case VehicleType::Jeep:
            v.seats.push_back({"Водій", false, false});
            v.seats.push_back({"Штурман", false, false});
            v.seats.push_back({"Пасажир (Л)", false, false});
            v.seats.push_back({"Пасажир (П)", false, false});
            break;
        case VehicleType::TankT72:
            v.seats.push_back({"Механік-водій", false, false});
            v.seats.push_back({"Навідник", false, false});
            v.seats.push_back({"Командир", false, false});
            break;
        case VehicleType::Btr:
        case VehicleType::Bmp2:
            v.seats.push_back({"Водій", false, false});
            v.seats.push_back({"Навідник", false, false});
            v.seats.push_back({"Командир", false, false});
            v.seats.push_back({"Десант 1", false, false});
            v.seats.push_back({"Десант 2", false, false});
            break;
        case VehicleType::ShahedTruck:
        default:
            v.seats.push_back({"Водій", false, false});
            v.seats.push_back({"Пасажир", false, false});
            break;
    }
}

void VehicleSystem::SpawnDefaults(const lf::world::Terrain& terrain, int faction) {
    vehicles_.clear();
    blasts_.clear();
    activeVehicleIdx_ = -1;
    activeSeatIdx_ = 0;
    vehicleCamMode_ = VehicleCamMode::External3P;
    seatTransition_ = 0.0f;
    drone_ = DroneState{};

    auto addVeh = [&](VehicleType t, const char* name, float x, float z, float yaw,
                      float maxSpd, float mass, float engF, float brkF, float turn,
                      Vector3 size, Color col, float hp, bool turret, bool tracked, bool armored) {
        Vehicle v;
        v.type = t;
        v.name = name;
        v.pos = {x, terrain.GetHeightAt(x, z), z};
        v.yaw = yaw;
        v.maxSpeed = maxSpd;
        v.massKg = mass;
        v.engineForce = engF;
        v.brakeForce = brkF;
        v.turnRate = turn;
        v.size = size;
        v.bodyColor = col;
        v.hp = hp;
        v.maxHp = hp;
        v.hasTurret = turret;
        v.isTracked = tracked;
        v.isArmored = armored;
        SetupSeats(v);
        vehicles_.push_back(v);
    };

    int f = faction % 3;
    if (f < 0) f = 0;
    if (f == 0) {
        // ЗСУ (AFU): сучасний автопарк і бронетехніка
        addVeh(VehicleType::Btr,         "BTR-4E",        -12.0f, 24.0f, 0.0f, 19.5f, 17500.0f, 142000.0f, 175000.0f, 1.42f, {2.9f, 2.3f, 7.2f}, Color{84, 96, 62, 255},  620.0f, true,  false, true);
        addVeh(VehicleType::Jeep,        "HMMWV M1151",    12.0f, 24.0f, 0.0f, 26.5f,  2900.0f,  36000.0f,  46000.0f, 2.10f, {2.2f, 1.85f, 4.6f}, Color{138, 128, 92, 255}, 340.0f, false, false, true);
        addVeh(VehicleType::Quad,        "Tactical Buggy", 19.0f, 28.0f, 0.0f, 30.0f,   480.0f,  10200.0f,  13000.0f, 2.85f, {1.35f, 1.2f, 2.4f}, Color{96, 102, 74, 255},  140.0f, false, false, false);
        addVeh(VehicleType::ShahedTruck, "Kozak-2M",      -22.0f, 34.0f, 0.3f, 21.0f, 12000.0f,  98000.0f, 125000.0f, 1.32f, {2.55f, 2.75f, 6.4f}, Color{92, 100, 68, 255},  520.0f, false, false, true);
        addVeh(VehicleType::TankT72,     "T-64BV",        -28.0f, 14.0f, 0.0f, 15.8f, 42400.0f, 275000.0f, 340000.0f, 1.05f, {3.5f, 2.25f, 7.3f}, Color{72, 86, 56, 255}, 1050.0f, true,  true,  true);
        addVeh(VehicleType::Bmp2,        "BMP-2 ZSU",      28.0f, 16.0f, 0.0f, 19.0f, 14300.0f, 132000.0f, 165000.0f, 1.50f, {3.1f, 2.1f, 6.7f}, Color{80, 92, 60, 255},  640.0f, true,  true,  true);
    } else if (f == 1) {
        // АТО (ATO 2014): класична техніка та волонтерський транспорт
        addVeh(VehicleType::Btr,         "BTR-80 ATO",    -12.0f, 24.0f, 0.0f, 18.0f, 13600.0f, 118000.0f, 145000.0f, 1.36f, {2.8f, 2.2f, 6.8f}, Color{78, 88, 60, 255},  520.0f, true,  false, true);
        addVeh(VehicleType::Jeep,        "UAZ-469 ATO",    12.0f, 24.0f, 0.0f, 23.0f,  1750.0f,  23000.0f,  31000.0f, 2.15f, {1.95f, 1.75f, 4.1f}, Color{102, 108, 70, 255}, 210.0f, false, false, false);
        addVeh(VehicleType::Quad,        "Vol. Pickup",    19.0f, 28.0f, 0.0f, 27.5f,  1450.0f,  21000.0f,  27000.0f, 2.40f, {1.85f, 1.55f, 4.4f}, Color{112, 110, 92, 255}, 190.0f, false, false, false);
        addVeh(VehicleType::ShahedTruck, "KrAZ Spartan",  -22.0f, 34.0f, 0.3f, 19.5f,  8800.0f,  82000.0f, 105000.0f, 1.28f, {2.5f, 2.65f, 6.2f}, Color{86, 94, 62, 255},  450.0f, false, false, true);
        addVeh(VehicleType::TankT72,     "T-64B ATO",     -28.0f, 14.0f, 0.0f, 14.8f, 41500.0f, 255000.0f, 320000.0f, 0.98f, {3.5f, 2.25f, 7.3f}, Color{68, 82, 54, 255},  960.0f, true,  true,  true);
        addVeh(VehicleType::Bmp2,        "BMP-1 ATO",      28.0f, 16.0f, 0.0f, 17.8f, 13200.0f, 120000.0f, 150000.0f, 1.44f, {3.05f, 2.05f, 6.7f}, Color{82, 84, 58, 255},  560.0f, true,  true,  true);
    } else {
        // РФ (RF): окремий парк техніки з власним камуфляжем і ТТХ
        addVeh(VehicleType::Btr,         "BTR-82A",       -12.0f, 24.0f, 0.0f, 18.8f, 15400.0f, 130000.0f, 160000.0f, 1.38f, {2.85f, 2.25f, 7.0f}, Color{56, 68, 52, 255},  580.0f, true,  false, true);
        addVeh(VehicleType::Jeep,        "Tigr-M",         12.0f, 24.0f, 0.0f, 25.5f,  7200.0f,  68000.0f,  86000.0f, 1.85f, {2.35f, 2.15f, 5.2f}, Color{60, 68, 58, 255},  410.0f, false, false, true);
        addVeh(VehicleType::Quad,        "Desertcross",    19.0f, 28.0f, 0.0f, 29.0f,   560.0f,  10500.0f,  13500.0f, 2.75f, {1.4f, 1.25f, 2.5f}, Color{66, 68, 58, 255},  130.0f, false, false, false);
        addVeh(VehicleType::ShahedTruck, "KamAZ 6x6",     -22.0f, 34.0f, 0.3f, 16.5f, 10200.0f,  82000.0f, 106000.0f, 1.12f, {2.6f, 2.95f, 7.6f}, Color{58, 64, 54, 255},  390.0f, false, false, false);
        addVeh(VehicleType::TankT72,     "T-72B3",        -28.0f, 14.0f, 0.0f, 14.5f, 44500.0f, 265000.0f, 330000.0f, 0.96f, {3.6f, 2.3f, 7.5f}, Color{52, 62, 48, 255}, 1020.0f, true,  true,  true);
        addVeh(VehicleType::Bmp2,        "BMP-3",          28.0f, 16.0f, 0.0f, 19.2f, 18700.0f, 152000.0f, 188000.0f, 1.52f, {3.2f, 2.2f, 7.1f}, Color{54, 66, 52, 255},  680.0f, true,  true,  true);
    }

    vehicleCamera_.up = {0.0f, 1.0f, 0.0f};
    vehicleCamera_.fovy = 72.0f;
    vehicleCamera_.projection = CAMERA_PERSPECTIVE;

    drone_.camera.up = {0.0f, 1.0f, 0.0f};
    drone_.camera.fovy = 82.0f;
    drone_.camera.projection = CAMERA_PERSPECTIVE;
}

const Vehicle* VehicleSystem::GetActiveVehicle() const {
    if (activeVehicleIdx_ < 0 || activeVehicleIdx_ >= static_cast<int>(vehicles_.size())) return nullptr;
    return &vehicles_[activeVehicleIdx_];
}

int VehicleSystem::GetNearbyVehicleIndex(const Player& player, float maxDist) const {
    if (drone_.active || activeVehicleIdx_ >= 0 || player.IsDead()) return -1;
    float bestDist = maxDist;
    int bestIdx = -1;
    for (size_t i = 0; i < vehicles_.size(); ++i) {
        if (vehicles_[i].destroyed) continue;
        float d = Vector3Distance(player.GetPosition(), vehicles_[i].pos);
        if (d < bestDist) {
            bestDist = d;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

const char* VehicleSystem::GetSurfaceName(SurfaceType s) const {
    switch (s) {
        case SurfaceType::Asphalt: return "АСФАЛЬТ";
        case SurfaceType::Dirt:    return "ҐРУНТ";
        case SurfaceType::Mud:     return "БРУД";
        case SurfaceType::Puddle:  return "КАЛЮЖА";
        default:                   return "АСФАЛЬТ";
    }
}

SurfaceType VehicleSystem::DetectSurface(const lf::world::Terrain& terrain,
                                         const lf::world::EnvironmentSystem& env,
                                         Vector3 pos) const {
    float wetness = env.GetWetness();
    // Main urban avenues near X=0 or Z=0 are asphalt
    bool onRoad = (std::fabs(pos.z) < 8.5f) || (std::fabs(pos.x) < 7.5f);
    if (onRoad) {
        if (wetness > 0.35f && std::sin(pos.x * 0.14f) * std::cos(pos.z * 0.25f) > 0.55f) {
            return SurfaceType::Puddle;
        }
        return SurfaceType::Asphalt;
    }
    if (wetness > 0.30f || terrain.GetHeightAt(pos.x, pos.z) < terrain.GetWaterLevel() + 1.2f) {
        return SurfaceType::Mud;
    }
    return SurfaceType::Dirt;
}

void VehicleSystem::ToggleVehicle(Player& player, const lf::world::Terrain& terrain) {
    if (drone_.active) return;

    if (activeVehicleIdx_ >= 0) {
        Vehicle& v = vehicles_[activeVehicleIdx_];
        if (activeSeatIdx_ >= 0 && activeSeatIdx_ < static_cast<int>(v.seats.size())) {
            v.seats[activeSeatIdx_].occupied = false;
            v.seats[activeSeatIdx_].isPlayer = false;
        }
        Vector3 right = {std::cos(v.yaw), 0.0f, std::sin(v.yaw)};
        float ex = v.pos.x + right.x * (v.size.x * 0.8f + 1.2f);
        float ez = v.pos.z + right.z * (v.size.x * 0.8f + 1.2f);
        player.SetPosition({ex, terrain.GetHeightAt(ex, ez), ez});
        activeVehicleIdx_ = -1;
        activeSeatIdx_ = 0;
        seatTransition_ = 1.0f;
        return;
    }

    int bestIdx = GetNearbyVehicleIndex(player, 6.2f);
    if (bestIdx >= 0) {
        activeVehicleIdx_ = bestIdx;
        activeSeatIdx_ = 0;
        Vehicle& v = vehicles_[bestIdx];
        if (!v.seats.empty()) {
            v.seats[0].occupied = true;
            v.seats[0].isPlayer = true;
        }
        prevCamPos_ = player.GetEyePosition();
        prevCamTarget_ = Vector3Add(prevCamPos_, Vector3Scale(player.GetAimDirection(), 8.0f));
        seatTransition_ = 1.0f;
    }
}

void VehicleSystem::CycleSeat() {
    if (activeVehicleIdx_ < 0) return;
    Vehicle& v = vehicles_[activeVehicleIdx_];
    if (v.seats.size() <= 1) return;
    v.seats[activeSeatIdx_].occupied = false;
    v.seats[activeSeatIdx_].isPlayer = false;
    activeSeatIdx_ = (activeSeatIdx_ + 1) % static_cast<int>(v.seats.size());
    v.seats[activeSeatIdx_].occupied = true;
    v.seats[activeSeatIdx_].isPlayer = true;
    seatTransition_ = 0.5f;
}

void VehicleSystem::CycleVehicleCamera() {
    if (activeVehicleIdx_ < 0) return;
    int next = (static_cast<int>(vehicleCamMode_) + 1) % 3;
    vehicleCamMode_ = static_cast<VehicleCamMode>(next);
    seatTransition_ = 0.45f;
}

void VehicleSystem::ToggleLights() {
    if (activeVehicleIdx_ < 0) return;
    vehicles_[activeVehicleIdx_].lightsOn = !vehicles_[activeVehicleIdx_].lightsOn;
}

void VehicleSystem::ToggleTurnSignal(int dir) {
    if (activeVehicleIdx_ < 0) return;
    Vehicle& v = vehicles_[activeVehicleIdx_];
    v.turnSignal = (v.turnSignal == dir) ? 0 : dir;
}

void VehicleSystem::ToggleDrone(const Player& player) {
    if (activeVehicleIdx_ >= 0 || player.IsDead()) return;

    if (drone_.active) {
        drone_.active = false;
        return;
    }

    drone_.active = true;
    Vector3 start = player.GetEyePosition();
    Vector3 fwd = player.GetAimDirection();
    drone_.pos = {start.x + fwd.x * 2.4f, start.y + 3.2f, start.z + fwd.z * 2.4f};
    drone_.vel = {0.0f, 0.0f, 0.0f};
    drone_.yaw = player.GetYaw();
    drone_.pitch = -0.15f;
    drone_.roll = 0.0f;
    drone_.visualPitch = 0.0f;
    drone_.battery = 100.0f;
    drone_.rssi = 100.0f;
    drone_.interference = 0.0f;
    drone_.zoomFov = 78.0f;
    drone_.camMode = DroneCamMode::FpvNose;
    drone_.lastMarker.active = false;
}

void VehicleSystem::CycleDroneCamera() {
    if (!drone_.active) return;
    int next = (static_cast<int>(drone_.camMode) + 1) % 3;
    drone_.camMode = static_cast<DroneCamMode>(next);
}

void VehicleSystem::PingReconMarker(const lf::world::Terrain& terrain) {
    if (!drone_.active) return;
    Vector3 dir = {
        std::sin(drone_.yaw) * std::cos(drone_.pitch),
        std::sin(drone_.pitch),
        -std::cos(drone_.yaw) * std::cos(drone_.pitch)
    };
    Vector3 hit = Vector3Add(drone_.pos, Vector3Scale(dir, 140.0f));
    for (float d = 3.0f; d <= 180.0f; d += 2.5f) {
        Vector3 p = Vector3Add(drone_.pos, Vector3Scale(dir, d));
        if (p.y <= terrain.GetHeightAt(p.x, p.z) + 0.2f) {
            hit = p;
            break;
        }
    }
    drone_.lastMarker = {hit, 12.0f, true};
}

void VehicleSystem::FireBtrTurret(Vehicle& v, lf::world::Terrain& terrain, BotSystem& bots, Player& player) {
    Vector3 fwd = {std::sin(v.yaw), 0.0f, -std::cos(v.yaw)};
    Vector3 muzzle = {v.pos.x + fwd.x * 3.8f, v.pos.y + v.size.y + 0.5f, v.pos.z + fwd.z * 3.8f};

    Vector3 hitPos = Vector3Add(muzzle, Vector3Scale(fwd, 120.0f));
    for (float dist = 4.0f; dist <= 120.0f; dist += 2.0f) {
        Vector3 p = Vector3Add(muzzle, Vector3Scale(fwd, dist));
        if (p.y <= terrain.GetHeightAt(p.x, p.z)) {
            hitPos = p;
            break;
        }
        bool hitEnemy = false;
        for (auto& b : bots.GetBots()) {
            if (!b.alive || b.team == Team::Ally) continue;
            if (Vector3Distance(p, {b.pos.x, b.pos.y + 1.0f, b.pos.z}) < 2.2f) {
                hitPos = p;
                hitEnemy = true;
                break;
            }
        }
        if (hitEnemy) break;
    }

    float radius = 6.5f;
    blasts_.push_back({hitPos, radius, 0.0f, 0.45f});
    terrain.ApplyBlastDamage(hitPos, radius, 95.0f);
    for (auto& b : bots.GetBots()) {
        if (!b.alive || b.team == Team::Ally) continue;
        float d = Vector3Distance(hitPos, {b.pos.x, b.pos.y + 1.0f, b.pos.z});
        if (d <= radius) {
            bool wasAlive = b.alive;
            bots.OnBotDamagedByPlayer(b, 120.0f * (1.0f - (d / radius) * 0.65f));
            if (wasAlive && !b.alive) {
                player.AddCredits(120);
            }
        }
    }
    v.fireCooldown = 0.55f;
    v.bodyPitch -= 0.045f; // turret recoil kick on chassis suspension
}

void VehicleSystem::Update(float dt,
                           lf::world::Terrain& terrain,
                           const lf::world::EnvironmentSystem& env,
                           Player& player,
                           BotSystem& bots,
                           const lf::core::GameConfig& cfg,
                           float mouseSensitivity) {
    dt = std::min(dt, 0.05f);
    seatTransition_ = std::max(0.0f, seatTransition_ - dt * 2.8f);

    for (auto& v : vehicles_) {
        v.fireCooldown = std::max(0.0f, v.fireCooldown - dt);
        v.signalTimer += dt;
        if (v.signalTimer >= 0.45f) {
            v.signalTimer = 0.0f;
            v.signalBlinkOn = !v.signalBlinkOn;
        }
        // Passive suspension settling for parked vehicles
        float springK = v.isArmored ? 28.0f : 38.0f;
        float dampK = v.isArmored ? 7.5f : 6.0f;
        float accY = -springK * v.suspHeight - dampK * v.suspVel;
        v.suspVel += accY * dt;
        v.suspHeight += v.suspVel * dt;
        v.bodyPitch *= std::max(0.0f, 1.0f - dt * 5.0f);
        v.bodyRoll *= std::max(0.0f, 1.0f - dt * 5.5f);
    }

    // 1. Active Vehicle Realistic Physics
    if (activeVehicleIdx_ >= 0 && activeVehicleIdx_ < static_cast<int>(vehicles_.size())) {
        Vehicle& v = vehicles_[activeVehicleIdx_];
        if (player.IsDead() || v.destroyed) {
            activeVehicleIdx_ = -1;
        } else {
            bool canDrive = (activeSeatIdx_ == 0);
            float throttle = 0.0f;
            float steerInput = 0.0f;
            bool handbrake = false;

            if (canDrive) {
                if (lf::touch::KeyDown(KEY_W)) throttle += 1.0f;
                if (lf::touch::KeyDown(KEY_S)) throttle -= 1.0f;
                if (lf::touch::KeyDown(KEY_D)) steerInput += 1.0f;
                if (lf::touch::KeyDown(KEY_A)) steerInput -= 1.0f;
                handbrake = lf::touch::KeyDown(cfg.keys.vehBrake);
            }

            v.surface = DetectSurface(terrain, env, v.pos);
            float grip = 1.0f;
            float rollingDrag = 0.42f;
            float bumpAmp = 0.015f;
            if (v.surface == SurfaceType::Dirt)   { grip = 0.80f; rollingDrag = 0.65f; bumpAmp = 0.045f; }
            if (v.surface == SurfaceType::Mud)    { grip = 0.56f; rollingDrag = 1.05f; bumpAmp = 0.075f; }
            if (v.surface == SurfaceType::Puddle) { grip = 0.68f; rollingDrag = 0.80f; bumpAmp = 0.030f; }

            // Smooth steering angle scaled by vehicle sensitivity
            float targetSteer = steerInput * 0.58f * std::clamp(cfg.vehicleSensitivity, 0.5f, 1.8f);
            v.steerAngle += (targetSteer - v.steerAngle) * std::min(1.0f, dt * 8.0f);

            // Force / mass acceleration (real inertia!)
            float driveForce = 0.0f;
            v.braking = handbrake || (throttle < -0.1f && v.speed > 0.8f);
            if (throttle > 0.0f) {
                driveForce = v.engineForce * grip;
            } else if (throttle < 0.0f) {
                driveForce = (v.speed > 0.5f ? -v.brakeForce : -v.engineForce * 0.62f) * grip;
            }
            if (handbrake) {
                driveForce += (v.speed >= 0.0f ? -1.0f : 1.0f) * v.brakeForce * 1.15f;
            }

            float accel = driveForce / std::max(200.0f, v.massKg);
            v.speed += accel * dt;

            // Surface rolling resistance & aero drag
            float drag = rollingDrag + std::fabs(v.speed) * 0.022f;
            if (std::fabs(throttle) < 0.05f) drag += 0.85f;
            v.speed *= std::max(0.0f, 1.0f - drag * dt);
            if (handbrake && std::fabs(v.speed) < 0.4f) v.speed = 0.0f;

            v.speed = std::clamp(v.speed, -v.maxSpeed * 0.42f, v.maxSpeed);

            // Suspension squat/dive on accel/brake
            float targetPitch = std::clamp(-accel * (v.isArmored ? 0.008f : 0.015f), -0.09f, 0.09f);
            v.bodyPitch += (targetPitch - v.bodyPitch) * std::min(1.0f, dt * 7.5f);

            // Steering / turning (tracked armor can pivot slowly even at low speed!)
            float targetAngVel = 0.0f;
            if (v.isTracked && std::fabs(steerInput) > 0.05f) {
                targetAngVel = v.steerAngle * v.turnRate * (std::fabs(v.speed) > 0.6f ? 1.0f : 0.65f);
            } else if (std::fabs(v.speed) > 0.2f) {
                float speedFactor = std::clamp(std::fabs(v.speed) / 6.0f, 0.25f, 1.0f);
                float dirSign = (v.speed >= 0.0f) ? 1.0f : -1.0f;
                targetAngVel = v.steerAngle * 1.85f * v.turnRate * speedFactor * dirSign * grip;
            }
            v.angularVel += (targetAngVel - v.angularVel) * std::min(1.0f, dt * (v.isArmored ? 4.5f : 7.0f));
            v.yaw += v.angularVel * dt;

            // Body roll during cornering
            float targetRoll = std::clamp(-v.angularVel * v.speed * (v.isArmored ? 0.004f : 0.011f), -0.14f, 0.14f);
            v.bodyRoll += (targetRoll - v.bodyRoll) * std::min(1.0f, dt * 6.0f);

            // Forward integration with slight lateral inertia on slippery surfaces
            Vector3 fwd = {std::sin(v.yaw), 0.0f, -std::cos(v.yaw)};
            Vector3 desiredVel = Vector3Scale(fwd, v.speed);
            float lateralFollow = (v.surface == SurfaceType::Asphalt) ? 10.0f : (v.surface == SurfaceType::Mud ? 3.2f : 5.2f);
            v.vel.x += (desiredVel.x - v.vel.x) * std::min(1.0f, dt * lateralFollow);
            v.vel.z += (desiredVel.z - v.vel.z) * std::min(1.0f, dt * lateralFollow);

            float oldX = v.pos.x;
            float oldZ = v.pos.z;
            v.pos.x += v.vel.x * dt;
            v.pos.z += v.vel.z * dt;

            // Solid collision against tree trunks, buildings & non-foliage walls (cannot drive through trees!)
            float colRad = std::max(v.size.x, v.size.z) * 0.36f;
            for (const auto& box : terrain.GetBoxes()) {
                if (box.destroyed || box.decor || box.isFoliage || box.isRoof) continue;
                float boxTop = box.center.y + box.size.y * 0.5f;
                float boxBot = box.center.y - box.size.y * 0.5f;
                if (boxTop < v.pos.y + 0.35f || boxBot > v.pos.y + v.size.y) continue;
                float dx = std::fabs(v.pos.x - box.center.x);
                float dz = std::fabs(v.pos.z - box.center.z);
                if (dx < box.size.x * 0.5f + colRad && dz < box.size.z * 0.5f + colRad) {
                    // Bounce back & dampen speed + subtle suspension jolt
                    v.pos.x = oldX;
                    v.pos.z = oldZ;
                    v.suspVel += std::min(6.0f, std::fabs(v.speed) * 0.35f);
                    v.speed *= -0.22f;
                    v.vel = {0.0f, 0.0f, 0.0f};
                    break;
                }
            }

            float limit = terrain.GetHalfSize() - 18.0f;
            v.pos.x = std::clamp(v.pos.x, -limit, limit);
            v.pos.z = std::clamp(v.pos.z, -limit, limit);
            float nextGround = terrain.GetHeightAt(v.pos.x, v.pos.z);
            float slopeDelta = nextGround - v.pos.y;
            v.pos.y = nextGround;

            // Suspension impulse from road bumps & mud ruts
            float bump = std::sin(v.pos.x * 1.4f + v.pos.z * 1.1f) * bumpAmp * std::clamp(std::fabs(v.speed) / 8.0f, 0.0f, 1.5f);
            v.suspVel += (bump * 18.0f - slopeDelta * 6.0f) * dt * 12.0f;

            // Animated wheel spin & track offset
            v.wheelSpin += (v.speed / 0.44f) * dt;
            v.trackOffset += v.speed * dt * 1.4f;

            // Tire/track marks on dirt/mud/puddle or heavy braking
            trackSpawnAccum_ += std::fabs(v.speed) * dt;
            if (trackSpawnAccum_ > 1.35f && (v.surface != SurfaceType::Asphalt || handbrake)) {
                trackSpawnAccum_ = 0.0f;
                Vector3 right = {std::cos(v.yaw), 0.0f, std::sin(v.yaw)};
                terrain.AddTireTrack({v.pos.x - right.x * v.size.x * 0.44f, v.pos.y + 0.04f, v.pos.z - right.z * v.size.x * 0.44f}, v.yaw);
                terrain.AddTireTrack({v.pos.x + right.x * v.size.x * 0.44f, v.pos.y + 0.04f, v.pos.z + right.z * v.size.x * 0.44f}, v.yaw);
            }

            // Transmission gear & RPM
            float spdAbs = std::fabs(v.speed);
            if (v.speed < -0.5f) {
                v.gear = -1;
                v.rpm = std::clamp(spdAbs / (v.maxSpeed * 0.42f), 0.2f, 0.95f);
            } else if (spdAbs < 0.35f) {
                v.gear = 0;
                v.rpm = 0.16f + (throttle > 0.1f ? 0.32f : 0.0f);
            } else {
                float frac = spdAbs / std::max(1.0f, v.maxSpeed);
                v.gear = std::clamp(static_cast<int>(frac * 5.0f) + 1, 1, 5);
                float gearBase = (v.gear - 1) * 0.2f;
                v.rpm = std::clamp(0.28f + (frac - gearBase) * 3.4f, 0.22f, 0.98f);
            }

            // Turret firing (driver or gunner seat)
            if (v.hasTurret && v.fireCooldown <= 0.0f && (activeSeatIdx_ == 0 || activeSeatIdx_ == 1) &&
                (lf::touch::MouseDown(MOUSE_BUTTON_LEFT) || lf::touch::KeyDown(KEY_F))) {
                FireBtrTurret(v, terrain, bots, player);
            }

            // Camera positioning across 3 modes with smooth transition lerp
            Vector3 right = {std::cos(v.yaw), 0.0f, std::sin(v.yaw)};
            Vector3 desiredCamPos{};
            Vector3 desiredTarget{};
            float desiredFov = 72.0f;

            if (vehicleCamMode_ == VehicleCamMode::InteriorCab) {
                desiredCamPos = Vector3Add(v.pos, Vector3Add(Vector3Scale(fwd, v.size.z * 0.18f),
                                Vector3Add(Vector3Scale(right, -v.size.x * 0.18f), {0.0f, v.size.y * 0.86f + v.suspHeight, 0.0f})));
                desiredTarget = Vector3Add(desiredCamPos, Vector3Add(Vector3Scale(fwd, 18.0f), {0.0f, v.bodyPitch * 12.0f - 0.5f, 0.0f}));
                desiredFov = 76.0f;
            } else if (vehicleCamMode_ == VehicleCamMode::HoodOrTurret) {
                float yOff = v.hasTurret ? v.size.y + 0.95f : v.size.y + 0.15f;
                desiredCamPos = Vector3Add(v.pos, Vector3Add(Vector3Scale(fwd, v.size.z * 0.35f), {0.0f, yOff + v.suspHeight, 0.0f}));
                desiredTarget = Vector3Add(desiredCamPos, Vector3Scale(fwd, 26.0f));
                desiredFov = v.hasTurret ? 58.0f : 74.0f;
            } else {
                float camDist = (v.type == VehicleType::Quad) ? 6.8f : (v.isArmored ? 12.8f : 10.5f);
                desiredTarget = {v.pos.x, v.pos.y + v.size.y * 0.85f, v.pos.z};
                desiredCamPos = {
                    v.pos.x - fwd.x * camDist + right.x * v.bodyRoll * 2.5f,
                    v.pos.y + v.size.y + 3.8f,
                    v.pos.z - fwd.z * camDist + right.z * v.bodyRoll * 2.5f
                };
                float cg = terrain.GetHeightAt(desiredCamPos.x, desiredCamPos.z);
                if (desiredCamPos.y < cg + 1.0f) desiredCamPos.y = cg + 1.0f;
                desiredFov = 72.0f + std::min(10.0f, spdAbs * 0.32f);
            }

            if (seatTransition_ > 0.01f) {
                float t = 1.0f - seatTransition_;
                vehicleCamera_.position = Vector3{prevCamPos_.x + (desiredCamPos.x - prevCamPos_.x) * t, prevCamPos_.y + (desiredCamPos.y - prevCamPos_.y) * t, prevCamPos_.z + (desiredCamPos.z - prevCamPos_.z) * t};
                vehicleCamera_.target = Vector3{prevCamTarget_.x + (desiredTarget.x - prevCamTarget_.x) * t, prevCamTarget_.y + (desiredTarget.y - prevCamTarget_.y) * t, prevCamTarget_.z + (desiredTarget.z - prevCamTarget_.z) * t};
            } else {
                vehicleCamera_.position = desiredCamPos;
                vehicleCamera_.target = desiredTarget;
                prevCamPos_ = desiredCamPos;
                prevCamTarget_ = desiredTarget;
            }
            vehicleCamera_.fovy = desiredFov;
        }
    }

    // 2. Smooth Observation & Exploration Quadcopter Drone (Non-weaponized)
    if (drone_.active) {
        if (player.IsDead()) {
            drone_.active = false;
        } else {
            float sens = cfg.droneSensitivity;
#if !defined(PLATFORM_ANDROID)
            if (player.IsCursorLocked()) {
                Vector2 md = GetMouseDelta();
                drone_.yaw += md.x * mouseSensitivity * 1.1f * sens;
                drone_.pitch -= md.y * mouseSensitivity * 1.1f * sens;
            }
#else
            {
                Vector2 drag = lf::touch::Look();
                drone_.yaw += drag.x * 3.5f * sens;
                drone_.pitch -= drag.y * 3.5f * sens;
            }
#endif
            drone_.pitch = std::clamp(drone_.pitch, -1.35f, 0.90f);

            // Zoom adjustment in Gimbal mode
            if (drone_.camMode == DroneCamMode::GimbalZoom) {
                float mw = GetMouseWheelMove();
                if (std::fabs(mw) > 0.05f) {
                    drone_.zoomFov = std::clamp(drone_.zoomFov - mw * 8.0f, 18.0f, 78.0f);
                }
                if (lf::touch::KeyDown(KEY_Q)) drone_.zoomFov = std::clamp(drone_.zoomFov + 36.0f * dt, 18.0f, 78.0f);
                if (lf::touch::KeyDown(KEY_Z)) drone_.zoomFov = std::clamp(drone_.zoomFov - 36.0f * dt, 18.0f, 78.0f);
            } else {
                drone_.zoomFov += (82.0f - drone_.zoomFov) * std::min(1.0f, dt * 6.0f);
            }

            Vector3 fwdFlat = {std::sin(drone_.yaw), 0.0f, -std::cos(drone_.yaw)};
            Vector3 rightFlat = {std::cos(drone_.yaw), 0.0f, std::sin(drone_.yaw)};

            Vector3 accelInput{0.0f, 0.0f, 0.0f};
            if (lf::touch::KeyDown(KEY_W)) accelInput = Vector3Add(accelInput, fwdFlat);
            if (lf::touch::KeyDown(KEY_S)) accelInput = Vector3Subtract(accelInput, fwdFlat);
            if (lf::touch::KeyDown(KEY_D)) accelInput = Vector3Add(accelInput, rightFlat);
            if (lf::touch::KeyDown(KEY_A)) accelInput = Vector3Subtract(accelInput, rightFlat);
            if (lf::touch::KeyDown(cfg.keys.droneUp))   accelInput.y += 0.95f;
            if (lf::touch::KeyDown(cfg.keys.droneDown)) accelInput.y -= 0.95f;

            float boost = lf::touch::KeyDown(KEY_LEFT_SHIFT) ? 1.45f : 1.0f;
            Vector3 desiredVel = Vector3Scale(accelInput, drone_.maxSpeed * boost);
            // Gentle wind drift
            Vector3 wind = env.GetWindVector();
            desiredVel.x += wind.x * 0.25f;
            desiredVel.z += wind.z * 0.25f;

            // Smooth quadcopter inertia
            drone_.vel.x += (desiredVel.x - drone_.vel.x) * std::min(1.0f, dt * 3.8f);
            drone_.vel.y += (desiredVel.y - drone_.vel.y) * std::min(1.0f, dt * 4.5f);
            drone_.vel.z += (desiredVel.z - drone_.vel.z) * std::min(1.0f, dt * 3.8f);

            drone_.pos = Vector3Add(drone_.pos, Vector3Scale(drone_.vel, dt));

            // Keep inside map bounds & above ground/roofs
            float limit = terrain.GetHalfSize() - 12.0f;
            drone_.pos.x = std::clamp(drone_.pos.x, -limit, limit);
            drone_.pos.z = std::clamp(drone_.pos.z, -limit, limit);
            float groundH = terrain.GetHeightAt(drone_.pos.x, drone_.pos.z);
            if (drone_.pos.y < groundH + 1.2f) {
                drone_.pos.y = groundH + 1.2f;
                if (drone_.vel.y < 0.0f) drone_.vel.y = 0.0f;
            }
            if (drone_.pos.y > groundH + 165.0f) drone_.pos.y = groundH + 165.0f;

            // Visual banking tilt & spinning propellers
            float localFwdSpd = drone_.vel.x * fwdFlat.x + drone_.vel.z * fwdFlat.z;
            float localRightSpd = drone_.vel.x * rightFlat.x + drone_.vel.z * rightFlat.z;
            float targetRoll = std::clamp(-localRightSpd * 0.028f, -0.45f, 0.45f);
            float targetVPitch = std::clamp(localFwdSpd * 0.022f, -0.38f, 0.38f);
            drone_.roll += (targetRoll - drone_.roll) * std::min(1.0f, dt * 6.5f);
            drone_.visualPitch += (targetVPitch - drone_.visualPitch) * std::min(1.0f, dt * 6.5f);

            float speedNorm = std::clamp(Vector3Length(drone_.vel) / drone_.maxSpeed, 0.0f, 1.0f);
            drone_.throttle = 0.25f + speedNorm * 0.75f;
            drone_.propSpin += dt * (28.0f + speedNorm * 42.0f);

            // Battery drain & realistic RSSI signal attenuation
            drone_.battery = std::max(0.0f, drone_.battery - dt * (0.45f + speedNorm * 0.65f) * drone_.batteryDrainMul);
            drone_.distFromOperator = Vector3Distance(drone_.pos, player.GetPosition());
            float distFactor = 1.0f - (drone_.distFromOperator / drone_.maxRange);
            float altBonus = std::clamp((drone_.pos.y - groundH) / 60.0f, 0.0f, 0.14f);
            drone_.rssi = std::clamp((distFactor + altBonus) * 100.0f, 0.0f, 100.0f);
            drone_.interference = std::clamp((65.0f - drone_.rssi) / 65.0f, 0.0f, 1.0f);

            // Recon waypoint ping (Left Click or F)
            if (lf::touch::MousePressed(MOUSE_BUTTON_LEFT) || lf::touch::KeyPressed(KEY_F)) {
                PingReconMarker(terrain);
            }
            if (drone_.lastMarker.active) {
                drone_.lastMarker.life -= dt;
                if (drone_.lastMarker.life <= 0.0f) drone_.lastMarker.active = false;
            }

            // Camera setup
            Vector3 lookDir = {
                std::sin(drone_.yaw) * std::cos(drone_.pitch),
                std::sin(drone_.pitch),
                -std::cos(drone_.yaw) * std::cos(drone_.pitch)
            };
            if (drone_.camMode == DroneCamMode::Chase3P) {
                drone_.camera.position = Vector3Subtract(drone_.pos, Vector3Scale(fwdFlat, 4.2f));
                drone_.camera.position.y += 1.55f;
                drone_.camera.target = drone_.pos;
                drone_.camera.fovy = 72.0f;
            } else {
                drone_.camera.position = drone_.pos;
                drone_.camera.target = Vector3Add(drone_.pos, Vector3Scale(lookDir, 15.0f));
                drone_.camera.fovy = (drone_.camMode == DroneCamMode::GimbalZoom) ? drone_.zoomFov : 84.0f;
            }

            // Return gracefully if battery reaches 0
            if (drone_.battery <= 0.0f) {
                drone_.active = false;
            }
        }
    }

    // 3. Vehicle cannon blast FX
    for (auto& fx : blasts_) fx.timer += dt;
    blasts_.erase(
        std::remove_if(blasts_.begin(), blasts_.end(),
                       [](const DroneBlastFx& fx) { return fx.timer >= fx.maxTime; }),
        blasts_.end());
}

lf::net::VehicleSyncPacket VehicleSystem::BuildVehicleSyncPacket(int idx) const {
    lf::net::VehicleSyncPacket pkt{};
    if (idx < 0 || idx >= static_cast<int>(vehicles_.size())) return pkt;
    const auto& v = vehicles_[idx];
    pkt.vehicleIndex = static_cast<uint8_t>(idx);
    pkt.x = v.pos.x; pkt.y = v.pos.y; pkt.z = v.pos.z;
    pkt.yaw = v.yaw;
    pkt.bodyPitch = v.bodyPitch;
    pkt.bodyRoll = v.bodyRoll;
    pkt.speed = v.speed;
    pkt.steerAngle = v.steerAngle;
    pkt.hp = v.hp;
    for (size_t i = 0; i < v.seats.size() && i < 8; ++i) {
        if (v.seats[i].occupied) pkt.seatMask |= static_cast<uint8_t>(1u << i);
    }
    if (v.lightsOn) pkt.flags |= 1u;
    if (v.braking) pkt.flags |= 2u;
    if (v.turnSignal < 0) pkt.flags |= 4u;
    if (v.turnSignal > 0) pkt.flags |= 8u;
    if (v.destroyed) pkt.flags |= 16u;
    return pkt;
}

lf::net::DroneSyncPacket VehicleSystem::BuildDroneSyncPacket(uint32_t ownerId) const {
    lf::net::DroneSyncPacket pkt{};
    pkt.ownerId = ownerId;
    pkt.x = drone_.pos.x; pkt.y = drone_.pos.y; pkt.z = drone_.pos.z;
    pkt.yaw = drone_.yaw;
    pkt.pitch = drone_.pitch;
    pkt.roll = drone_.roll;
    pkt.battery = static_cast<uint8_t>(std::clamp(drone_.battery, 0.0f, 100.0f));
    pkt.rssi = static_cast<uint8_t>(std::clamp(drone_.rssi, 0.0f, 100.0f));
    pkt.camMode = static_cast<uint8_t>(drone_.camMode);
    pkt.active = drone_.active ? 1u : 0u;
    return pkt;
}

const Camera3D& VehicleSystem::GetActiveCamera(const Player& player) const {
    if (drone_.active) return drone_.camera;
    if (activeVehicleIdx_ >= 0) return vehicleCamera_;
    return player.GetCamera();
}

} // namespace lf::gameplay
