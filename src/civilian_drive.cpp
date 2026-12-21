#include "civilian_drive.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

#include "touch.hpp"

namespace lf::world {

namespace {

constexpr float kDegToRad = 0.0174532925f;
constexpr float kRadToDeg = 57.2957795f;

const std::array<CivVehicleSpec, 11> kSpecs = {{
    // Cars & Light 4x4
    {WorldModelType::Sedan,            CivVehicleClass::Car,            "Седан",                1350.0f,  9.2f, 16.0f, 40.0f, 11.0f, 33.0f, 3.6f, 2.68f, 1.60f, 0.33f, 0.26f, 44.0f, 7.0f, 5, 0, {-0.38f, 1.20f,  0.18f}, {-0.96f, 0.80f, 0.30f}, {0.94f, 0.72f, 2.25f}, false, false},
    {WorldModelType::Suv4x4,           CivVehicleClass::Car,            "Позашляховик 4x4",     2100.0f,  8.2f, 14.5f, 36.0f, 10.0f, 31.0f, 3.2f, 2.82f, 1.74f, 0.40f, 0.34f, 40.0f, 6.4f, 5, 1, {-0.42f, 1.48f,  0.22f}, {-1.04f, 1.00f, 0.35f}, {1.02f, 0.92f, 2.38f}, false, false},
    {WorldModelType::PickupTruck,      CivVehicleClass::Car,            "Пікап",                2250.0f,  7.8f, 14.0f, 34.0f,  9.5f, 30.0f, 3.0f, 3.10f, 1.76f, 0.40f, 0.32f, 42.0f, 6.5f, 5, 1, {-0.42f, 1.46f,  0.48f}, {-1.04f, 1.00f, 0.55f}, {1.02f, 0.90f, 2.62f}, false, false},
    // Transit
    {WorldModelType::MinibusVan,       CivVehicleClass::Transit,        "Мікроавтобус",         2450.0f,  7.2f, 13.0f, 32.0f,  9.0f, 30.0f, 2.9f, 3.25f, 1.80f, 0.36f, 0.28f, 38.0f, 6.2f, 5, 1, {-0.48f, 1.62f,  1.45f}, {-1.08f, 1.05f, 1.25f}, {1.04f, 1.15f, 2.85f}, false, false},
    {WorldModelType::CityBus,          CivVehicleClass::Transit,        "Міський автобус",      9800.0f,  4.4f,  9.5f, 24.0f,  6.5f, 28.0f, 2.1f, 5.40f, 2.24f, 0.48f, 0.32f, 32.0f, 5.4f, 6, 2, {-0.62f, 1.92f,  3.80f}, {-1.34f, 1.20f, 3.60f}, {1.30f, 1.55f, 5.20f}, false, false},
    // Heavy Trucks & Emergency
    {WorldModelType::CargoTruck,       CivVehicleClass::Truck,          "Вантажівка",           6800.0f,  5.0f, 10.5f, 27.0f,  7.5f, 28.0f, 2.3f, 4.30f, 2.10f, 0.46f, 0.34f, 34.0f, 5.8f, 6, 2, {-0.54f, 1.96f,  2.10f}, {-1.26f, 1.22f, 2.00f}, {1.24f, 1.48f, 3.85f}, false, false},
    {WorldModelType::DumpTruck,        CivVehicleClass::Truck,          "Самоскид",             8600.0f,  4.5f,  9.8f, 24.0f,  6.8f, 26.0f, 2.1f, 4.20f, 2.20f, 0.50f, 0.36f, 34.0f, 5.6f, 6, 2, {-0.56f, 2.05f,  2.20f}, {-1.28f, 1.25f, 2.05f}, {1.28f, 1.52f, 3.90f}, false, false},
    {WorldModelType::FireTruck,        CivVehicleClass::Truck,          "Пожежна машина",       8200.0f,  5.4f, 11.0f, 29.0f,  7.8f, 28.0f, 2.4f, 4.35f, 2.16f, 0.46f, 0.34f, 36.0f, 6.0f, 6, 2, {-0.56f, 1.98f,  2.40f}, {-1.26f, 1.24f, 2.25f}, {1.25f, 1.50f, 4.05f}, true,  false},
    {WorldModelType::AmbulanceVan,     CivVehicleClass::Truck,          "Швидка допомога",      2950.0f,  7.8f, 14.0f, 34.0f,  9.5f, 31.0f, 3.1f, 3.30f, 1.84f, 0.38f, 0.30f, 40.0f, 6.6f, 5, 1, {-0.48f, 1.66f,  1.25f}, {-1.08f, 1.05f, 1.15f}, {1.06f, 1.24f, 2.95f}, true,  false},
    // Construction & Agriculture
    {WorldModelType::ExcavatorTracked, CivVehicleClass::HeavyMachinery, "Екскаватор",           14500.0f, 3.1f,  8.5f, 11.0f,  5.0f, 24.0f, 1.8f, 2.90f, 2.15f, 0.44f, 0.22f, 46.0f, 7.6f, 4, 2, {-0.45f, 2.12f,  0.40f}, {-1.22f, 1.38f, 0.35f}, {1.35f, 1.55f, 2.65f}, true,  true},
    {WorldModelType::TractorAgri,      CivVehicleClass::HeavyMachinery, "Трактор",              4600.0f,  4.2f, 10.0f, 16.0f,  6.5f, 34.0f, 2.6f, 2.55f, 1.86f, 0.56f, 0.32f, 42.0f, 7.2f, 5, 2, { 0.00f, 1.98f, -0.35f}, {-1.08f, 1.20f, -0.30f},{1.12f, 1.38f, 2.20f}, true,  false},
}};

Vector3 LocalToWorld(const Vector3& base, float yawDeg, const Vector3& local) {
    float r = yawDeg * kDegToRad;
    float cy = std::cos(r), sy = std::sin(r);
    return {base.x + local.x * cy + local.z * sy, base.y + local.y, base.z - local.x * sy + local.z * cy};
}

} // namespace

const CivVehicleSpec& CivilianDriveSystem::GetSpec(WorldModelType type) {
    for (const auto& s : kSpecs) {
        if (s.modelType == type) return s;
    }
    return kSpecs[0];
}

const char* CivilianDriveSystem::GetSurfaceName(RoadSurface s) {
    switch (s) {
        case RoadSurface::Asphalt: return "Асфальт";
        case RoadSurface::Dirt:    return "Ґрунт";
        case RoadSurface::Sand:    return "Пісок";
        case RoadSurface::Wet:     return "Мокра дорога";
    }
    return "Асфальт";
}

const char* CivilianDriveSystem::GetCamModeName(VehicleCamMode m) {
    switch (m) {
        case VehicleCamMode::FirstPerson: return "1-ша особа";
        case VehicleCamMode::ThirdPerson: return "3-тя особа";
        case VehicleCamMode::FreeOrbit:   return "Вільна камера";
    }
    return "3-тя особа";
}

const char* CivilianDriveSystem::GetMobileLayoutName(MobileLayoutPreset p) {
    switch (p) {
        case MobileLayoutPreset::Default:        return "Стандарт";
        case MobileLayoutPreset::Compact:        return "Компакт";
        case MobileLayoutPreset::SplitLeftRight: return "Розділена";
    }
    return "Стандарт";
}

void CivilianDriveSystem::BuildForRegion(const std::string& mapId,
                                         const std::function<float(float, float)>& getHeight) {
    regionId_ = mapId;
    vehicles_.clear();
    activeIdx_ = -1;
    animState_ = EntryAnimState::None;
    camInitialized_ = false;

    auto add = [&](int id, WorldModelType type, float x, float z, float yawDeg, Color tint = WHITE) {
        DrivableVehicle v{};
        v.id = id;
        v.modelType = type;
        float gy = getHeight ? getHeight(x, z) : 0.0f;
        v.pos = {x, gy, z};
        v.yawDeg = yawDeg;
        v.parkedPos = v.pos;
        v.parkedYawDeg = yawDeg;
        v.tint = tint;
        v.handbrake = true;
        v.parked = true;
        vehicles_.push_back(v);
    };

    // Place all 11 drivable civilian vehicle types logically near central districts
    add(1,  WorldModelType::Sedan,            -6.0f,  16.0f,  90.0f, Color{215, 220, 228, 255});
    add(2,  WorldModelType::Suv4x4,            6.0f,  16.0f, -90.0f, Color{ 68,  92,  76, 255});
    add(3,  WorldModelType::PickupTruck,     -12.0f,  24.0f,   0.0f, Color{150,  58,  46, 255});
    add(4,  WorldModelType::MinibusVan,       12.0f,  24.0f, 180.0f, Color{236, 206,  82, 255});
    add(5,  WorldModelType::CityBus,         -16.0f,  11.0f,  90.0f, WHITE);
    add(6,  WorldModelType::CargoTruck,      -36.0f, -20.0f,   0.0f, WHITE);
    add(7,  WorldModelType::DumpTruck,       -40.0f, -32.0f,  90.0f, Color{216, 152,  46, 255});
    add(8,  WorldModelType::FireTruck,        22.0f,  -8.0f, -90.0f, WHITE);
    add(9,  WorldModelType::AmbulanceVan,    -24.0f, -26.0f,   0.0f, WHITE);
    add(10, WorldModelType::ExcavatorTracked,-46.0f, -12.0f,  45.0f, Color{226, 178,  42, 255});
    add(11, WorldModelType::TractorAgri,      38.0f, -20.0f, -45.0f, Color{ 62, 128,  72, 255});

    LoadParkingState();
}

void CivilianDriveSystem::Clear() {
    vehicles_.clear();
    activeIdx_ = -1;
    animState_ = EntryAnimState::None;
    camInitialized_ = false;
    regionId_.clear();
}

RoadSurface CivilianDriveSystem::SampleSurface(const Vector3& pos, float wetness) const {
    if (wetness > 0.35f) return RoadSurface::Wet;
    // Main central avenues / plazas = Asphalt
    if (std::fabs(pos.x) < 28.0f && std::fabs(pos.z) < 34.0f) return RoadSurface::Asphalt;
    // Coastal Berdyansk sandy outskirts
    if (regionId_ == "berdyansk" && (pos.z > 42.0f || std::fabs(pos.x) > 55.0f)) return RoadSurface::Sand;
    // Rural/industrial edges = Dirt
    return RoadSurface::Dirt;
}

void CivilianDriveSystem::ReadActiveInputs(float& throttle, float& brake, float& steer,
                                           bool& handbrake, bool& shiftUp, bool& shiftDown,
                                           bool& horn, bool& toggleLights) {
    throttle = 0.0f;
    brake = 0.0f;
    steer = 0.0f;
    handbrake = false;
    shiftUp = false;
    shiftDown = false;
    horn = false;
    toggleLights = false;

    // Keyboard & Touch unified keys
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP) || lf::touch::KeyDown(KEY_W)) throttle = 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN) || lf::touch::KeyDown(KEY_S)) brake = 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT) || lf::touch::KeyDown(KEY_A)) steer -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT) || lf::touch::KeyDown(KEY_D)) steer += 1.0f;
    handbrake = IsKeyDown(KEY_SPACE) || lf::touch::KeyDown(KEY_SPACE);
    shiftUp = IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_PAGE_UP);
    shiftDown = IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_PAGE_DOWN);
    horn = IsKeyPressed(KEY_H) || lf::touch::KeyPressed(KEY_H);
    toggleLights = IsKeyPressed(KEY_L);

    // Gamepad support (Desktop & Android controllers)
    if (IsGamepadAvailable(0)) {
        float lx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        float rt = (GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_TRIGGER) + 1.0f) * 0.5f;
        float lt = (GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_TRIGGER) + 1.0f) * 0.5f;
        if (std::fabs(lx) > 0.12f) steer = std::clamp(steer + lx, -1.0f, 1.0f);
        if (rt > 0.08f) throttle = std::max(throttle, rt);
        if (lt > 0.08f) brake = std::max(brake, lt);
        if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) handbrake = true;
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) shiftUp = true;
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) shiftDown = true;
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) toggleLights = true;
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_THUMB)) horn = true;
    }

    steer = std::clamp(steer * settings_.steerSensitivity, -1.0f, 1.0f);
}

void CivilianDriveSystem::UpdatePhysics(DrivableVehicle& v, float dt,
                                        const std::function<float(float, float)>& getHeight,
                                        const std::function<bool(Vector3&, float)>& resolveObstacle,
                                        float wetness, bool isActive) {
    const auto& spec = GetSpec(v.modelType);
    float throttle = 0.0f, brake = 0.0f, steerIn = 0.0f;
    bool handbrake = v.handbrake;
    bool shiftUp = false, shiftDown = false, horn = false, toggleLights = false;

    if (isActive && animState_ == EntryAnimState::None) {
        ReadActiveInputs(throttle, brake, steerIn, handbrake, shiftUp, shiftDown, horn, toggleLights);
        if (toggleLights) v.headlightsOn = !v.headlightsOn;
        if (horn) audioEvents_.hornPressed = true;
        if (shiftUp) ShiftGear(1);
        if (shiftDown) ShiftGear(-1);
        v.handbrake = handbrake;
        if (throttle > 0.05f || brake > 0.05f) v.parked = false;
    }

    // Surface parameters: grip, rolling resistance, micro-bump roughness
    v.surface = SampleSurface(v.pos, wetness);
    float grip = 1.0f, rollRes = 0.38f, bumpAmp = 0.004f;
    switch (v.surface) {
        case RoadSurface::Asphalt: grip = 1.00f; rollRes = 0.36f; bumpAmp = 0.003f; break;
        case RoadSurface::Dirt:    grip = 0.78f; rollRes = 0.62f; bumpAmp = 0.018f; break;
        case RoadSurface::Sand:    grip = 0.60f; rollRes = 0.95f; bumpAmp = 0.024f; break;
        case RoadSurface::Wet:     grip = 0.70f; rollRes = 0.44f; bumpAmp = 0.006f; break;
    }

    // Smooth steering input & wheel angle
    v.steerNorm += (steerIn - v.steerNorm) * std::min(1.0f, dt * spec.steerRate * 2.2f);
    v.steeringWheelDeg = v.steerNorm * 270.0f;
    v.throttle = throttle;
    v.brake = brake;

    // Automatic transmission shifting
    if (!v.manualTransmission && isActive) {
        float absS = std::fabs(v.speedMs);
        int desiredGear = v.gear;
        if (brake > 0.3f && v.speedMs <= 0.35f) {
            desiredGear = -1;
        } else if (throttle > 0.1f && v.speedMs >= -0.35f) {
            float ratio = absS / std::max(1.0f, spec.maxSpeedMs);
            desiredGear = std::clamp(1 + static_cast<int>(ratio * spec.gearCount), 1, spec.gearCount);
        }
        if (desiredGear != v.gear) {
            v.gear = desiredGear;
            audioEvents_.gearChanged = true;
        }
    }

    // Longitudinal acceleration, braking, reverse, drag
    float gearMul = (v.gear == 0) ? 0.0f : (v.gear < 0 ? -0.68f : (1.18f - 0.12f * (v.gear - 1)));
    float accel = 0.0f;
    if (v.gear == -1) {
        if (brake > 0.01f) accel = -brake * spec.maxEngineAccel * 0.68f * grip;
        else if (throttle > 0.01f && v.speedMs < -0.2f) accel = throttle * spec.brakeDecel * grip;
    } else {
        if (throttle > 0.01f) accel = throttle * spec.maxEngineAccel * std::max(0.35f, gearMul) * grip;
        if (brake > 0.01f) {
            if (v.speedMs > 0.25f) accel -= brake * spec.brakeDecel * grip;
            else if (!v.manualTransmission) accel -= brake * spec.maxEngineAccel * 0.55f * grip;
        }
    }
    if (v.handbrake) {
        float decel = spec.brakeDecel * 1.15f * grip;
        if (std::fabs(v.speedMs) <= decel * dt) v.speedMs = 0.0f;
        else v.speedMs -= (v.speedMs > 0.0f ? decel : -decel) * dt;
    } else {
        v.speedMs += accel * dt;
    }

    // Rolling resistance + aerodynamic drag
    float drag = rollRes + 0.014f * v.speedMs * v.speedMs;
    if (std::fabs(v.speedMs) > 0.01f) {
        float sgn = v.speedMs > 0.0f ? 1.0f : -1.0f;
        float loss = drag * dt;
        if (std::fabs(v.speedMs) <= loss) v.speedMs = 0.0f;
        else v.speedMs -= sgn * loss;
    }
    v.speedMs = std::clamp(v.speedMs, -spec.maxReverseMs, spec.maxSpeedMs);

    // Turning / yaw dynamics (excavator supports pivot-steer!)
    float steerRad = v.steerNorm * spec.maxSteerDeg * kDegToRad;
    float speedFactor = spec.isTracked ? 1.0f : std::clamp(std::fabs(v.speedMs) / 2.2f, 0.0f, 1.0f);
    float yawRate = spec.isTracked
        ? (v.steerNorm * 1.25f)
        : ((v.speedMs / std::max(1.2f, spec.wheelBase)) * std::tan(steerRad) * (0.65f + 0.35f * grip) * speedFactor);
    // Damp extreme spin at high speed
    yawRate = std::clamp(yawRate, -2.2f, 2.2f);
    v.yawDeg += yawRate * kRadToDeg * dt;

    // Move vehicle
    float yr = v.yawDeg * kDegToRad;
    Vector3 fwd{std::sin(yr), 0.0f, std::cos(yr)};
    v.vel = {fwd.x * v.speedMs, 0.0f, fwd.z * v.speedMs};
    v.pos.x += v.vel.x * dt;
    v.pos.z += v.vel.z * dt;

    // Collision prevention against buildings, trees, props
    float colRad = std::max(spec.halfExtents.x, spec.halfExtents.z * 0.65f);
    if (resolveObstacle && resolveObstacle(v.pos, colRad)) {
        v.speedMs *= -0.25f; // gentle bounce, no clipping through walls!
        audioEvents_.suspensionThudIntensity = std::max(audioEvents_.suspensionThudIntensity, 0.7f);
    }

    // Independent 4-wheel suspension sampling
    float hx = spec.trackWidth * 0.5f;
    float hz = spec.wheelBase * 0.5f;
    const Vector3 wOffsets[4] = {
        {-hx, 0.0f,  hz}, // FL
        { hx, 0.0f,  hz}, // FR
        {-hx, 0.0f, -hz}, // RL
        { hx, 0.0f, -hz}, // RR
    };
    float avgGround = 0.0f;
    float maxCompDelta = 0.0f;
    for (int i = 0; i < 4; ++i) {
        Vector3 wp = LocalToWorld(v.pos, v.yawDeg, wOffsets[i]);
        float gy = getHeight ? getHeight(wp.x, wp.z) : 0.0f;
        float bump = (std::fabs(v.speedMs) > 0.5f)
            ? std::sin(v.wheelSpinDeg * 0.06f + i * 1.7f) * bumpAmp * std::clamp(std::fabs(v.speedMs) / 10.0f, 0.0f, 1.0f)
            : 0.0f;
        v.wheels[i].worldY = gy + bump;
        v.wheels[i].prevCompression = v.wheels[i].compression;
        float targetComp = std::clamp((gy + bump - v.pos.y) / std::max(0.12f, spec.suspRest) + 0.35f, 0.0f, 1.0f);
        v.wheels[i].compression += (targetComp - v.wheels[i].compression) * std::min(1.0f, dt * 14.0f);
        v.wheels[i].grounded = true;
        maxCompDelta = std::max(maxCompDelta, std::fabs(v.wheels[i].compression - v.wheels[i].prevCompression));
        avgGround += gy;
    }
    avgGround *= 0.25f;
    v.pos.y += (avgGround - v.pos.y) * std::min(1.0f, dt * 12.0f);

    // Body pitch (accel squat / brake dive + front-rear terrain slope) & roll (cornering lean + left-right slope)
    float terrainPitch = ((v.wheels[0].worldY + v.wheels[1].worldY) - (v.wheels[2].worldY + v.wheels[3].worldY)) * 8.0f;
    float terrainRoll  = ((v.wheels[1].worldY + v.wheels[3].worldY) - (v.wheels[0].worldY + v.wheels[2].worldY)) * 10.0f;
    float dynPitch = (brake * 2.8f - throttle * 2.0f) * std::clamp(std::fabs(v.speedMs) / 8.0f, 0.0f, 1.0f);
    float dynRoll  = -yawRate * v.speedMs * 0.22f;
    v.bodyPitchDeg += (std::clamp(terrainPitch + dynPitch, -9.0f, 9.0f) - v.bodyPitchDeg) * std::min(1.0f, dt * 8.5f);
    v.bodyRollDeg  += (std::clamp(terrainRoll + dynRoll,  -10.0f, 10.0f) - v.bodyRollDeg) * std::min(1.0f, dt * 8.5f);

    // Wheel spin & RPM
    v.wheelSpinDeg += (v.speedMs / std::max(0.2f, spec.wheelRadius)) * kRadToDeg * dt;
    float gearMax = std::max(4.0f, spec.maxSpeedMs * (std::max(1, std::abs(v.gear)) / static_cast<float>(spec.gearCount)));
    float targetRpm = std::clamp(0.14f + (std::fabs(v.speedMs) / gearMax) * 0.80f + throttle * 0.08f, 0.14f, 1.0f);
    v.rpmNorm += (targetRpm - v.rpmNorm) * std::min(1.0f, dt * 7.0f);

    // Consume slight fuel when driving
    if (isActive && throttle > 0.1f) {
        v.fuelPct = std::max(0.0f, v.fuelPct - dt * 0.04f);
    }

    // Smooth door swing animation
    float targetDoor = v.doorTargetOpen ? 1.0f : 0.0f;
    v.doorOpenAmt += (targetDoor - v.doorOpenAmt) * std::min(1.0f, dt * 6.5f);

    // Emergency beacon flash phase
    if (spec.hasBeacon) v.beaconPhase += dt * 7.5f;

    // Audio event aggregation for active vehicle
    if (isActive) {
        audioEvents_.engineRpmNorm = v.rpmNorm;
        audioEvents_.engineAudioClass = spec.engineAudioClass;
        audioEvents_.isWetSurface = (v.surface == RoadSurface::Wet);
        if ((v.handbrake || (std::fabs(yawRate) > 0.65f && std::fabs(v.speedMs) > 9.0f)) && std::fabs(v.speedMs) > 3.5f) {
            audioEvents_.tireScreechIntensity = std::max(audioEvents_.tireScreechIntensity,
                                                         std::clamp(std::fabs(v.speedMs) / 22.0f, 0.2f, 1.0f));
        }
        if (maxCompDelta > 0.22f && std::fabs(v.speedMs) > 4.0f) {
            audioEvents_.suspensionThudIntensity = std::max(audioEvents_.suspensionThudIntensity,
                                                            std::clamp(maxCompDelta * 2.2f, 0.2f, 1.0f));
        }
    }
}

void CivilianDriveSystem::ResolveVehicleToVehicle(size_t idx) {
    auto& a = vehicles_[idx];
    float ra = std::max(GetSpec(a.modelType).halfExtents.x, GetSpec(a.modelType).halfExtents.z * 0.65f);
    for (size_t j = 0; j < vehicles_.size(); ++j) {
        if (j == idx) continue;
        auto& b = vehicles_[j];
        float rb = std::max(GetSpec(b.modelType).halfExtents.x, GetSpec(b.modelType).halfExtents.z * 0.65f);
        float dx = a.pos.x - b.pos.x;
        float dz = a.pos.z - b.pos.z;
        float minD = ra + rb;
        float d2 = dx * dx + dz * dz;
        if (d2 < minD * minD && d2 > 1e-4f) {
            float d = std::sqrt(d2);
            float push = (minD - d) * 0.5f;
            float nx = dx / d, nz = dz / d;
            a.pos.x += nx * push;
            a.pos.z += nz * push;
            b.pos.x -= nx * push;
            b.pos.z -= nz * push;
            a.speedMs *= 0.45f;
        }
    }
}

void CivilianDriveSystem::Update(float dt,
                                 const std::function<float(float, float)>& getHeight,
                                 const std::function<bool(Vector3&, float)>& resolveObstacle,
                                 float wetness,
                                 bool isNight,
                                 Vector3 playerPos,
                                 Vector2 lookDelta,
                                 float scrollDelta) {
    (void)playerPos;
    isNightCached_ = isNight;
    if (dt <= 0.0f) return;
    dt = std::min(dt, 0.05f); // stable physics step

    // Update entry/exit animation
    if (animState_ != EntryAnimState::None && activeIdx_ >= 0) {
        animTimer_ += dt;
        float t = std::clamp(animTimer_ / kAnimDuration, 0.0f, 1.0f);
        vehicles_[activeIdx_].doorTargetOpen = (t < 0.72f);
        if (t >= 1.0f) {
            vehicles_[activeIdx_].doorTargetOpen = false;
            audioEvents_.doorClosed = true;
            if (animState_ == EntryAnimState::Exiting) {
                activeIdx_ = -1;
                camInitialized_ = false;
            }
            animState_ = EntryAnimState::None;
        }
    }

    // Update look & zoom for active camera
    if (activeIdx_ >= 0) {
        float sens = settings_.cameraSensitivity;
        float pitchSign = settings_.invertPitch ? 1.0f : -1.0f;
        orbitYawOffset_ -= lookDelta.x * 0.22f * sens;
        orbitPitchDeg_ = std::clamp(orbitPitchDeg_ - lookDelta.y * 0.16f * sens * pitchSign, -8.0f, 52.0f);
        if (std::fabs(scrollDelta) > 0.01f) {
            orbitDist_ = std::clamp(orbitDist_ - scrollDelta * 0.65f, 3.8f, 16.0f);
        }
        // Gamepad right stick look & camera/exit buttons
        if (IsGamepadAvailable(0)) {
            float rx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X);
            float ry = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y);
            if (std::fabs(rx) > 0.12f) orbitYawOffset_ -= rx * 110.0f * sens * dt;
            if (std::fabs(ry) > 0.12f) orbitPitchDeg_ = std::clamp(orbitPitchDeg_ + ry * 65.0f * sens * dt, -8.0f, 52.0f);
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) CycleCameraMode();
        }
        if (camMode_ == VehicleCamMode::ThirdPerson) {
            // Gently re-center behind car when moving
            if (std::fabs(lookDelta.x) < 0.1f && std::fabs(vehicles_[activeIdx_].speedMs) > 1.5f) {
                orbitYawOffset_ *= std::max(0.0f, 1.0f - dt * 2.2f);
            }
        }
    }

    for (size_t i = 0; i < vehicles_.size(); ++i) {
        bool isActive = (static_cast<int>(i) == activeIdx_);
        UpdatePhysics(vehicles_[i], dt, getHeight, resolveObstacle, wetness, isActive);
        if (isActive || std::fabs(vehicles_[i].speedMs) > 0.1f) {
            ResolveVehicleToVehicle(i);
        }
    }
}

bool CivilianDriveSystem::TryToggleEnterExit(Vector3 playerPos, Vector3& outExitPos, float maxDist) {
    if (animState_ != EntryAnimState::None) return false;
    if (activeIdx_ >= 0) {
        auto& v = vehicles_[activeIdx_];
        const auto& spec = GetSpec(v.modelType);
        animState_ = EntryAnimState::Exiting;
        animTimer_ = 0.0f;
        animStartPos_ = LocalToWorld(v.pos, v.yawDeg, spec.cabinEyeLocal);
        animEndPos_ = LocalToWorld(v.pos, v.yawDeg, {spec.driverDoorLocal.x - 1.15f, 1.65f, spec.driverDoorLocal.z});
        v.doorTargetOpen = true;
        v.handbrake = true;
        v.parked = true;
        v.parkedPos = v.pos;
        v.parkedYawDeg = v.yawDeg;
        audioEvents_.doorOpened = true;
        outExitPos = {animEndPos_.x, v.pos.y, animEndPos_.z};
        SaveParkingState();
        return true;
    }

    float bestD2 = maxDist * maxDist;
    int best = -1;
    for (int i = 0; i < static_cast<int>(vehicles_.size()); ++i) {
        float dx = vehicles_[i].pos.x - playerPos.x;
        float dz = vehicles_[i].pos.z - playerPos.z;
        float d2 = dx * dx + dz * dz;
        if (d2 <= bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    if (best < 0) return false;

    activeIdx_ = best;
    auto& v = vehicles_[best];
    const auto& spec = GetSpec(v.modelType);
    animState_ = EntryAnimState::Entering;
    animTimer_ = 0.0f;
    animStartPos_ = {playerPos.x, playerPos.y + 1.6f, playerPos.z};
    animEndPos_ = LocalToWorld(v.pos, v.yawDeg, spec.cabinEyeLocal);
    v.doorTargetOpen = true;
    v.handbrake = false;
    v.parked = false;
    audioEvents_.doorOpened = true;
    camInitialized_ = false;
    return true;
}

void CivilianDriveSystem::CycleCameraMode() {
    camMode_ = static_cast<VehicleCamMode>((static_cast<int>(camMode_) + 1) % 3);
    orbitYawOffset_ = 0.0f;
}

void CivilianDriveSystem::CycleSensitivityPreset() {
    if (settings_.steerSensitivity < 0.9f) {
        settings_.steerSensitivity = 1.0f;
        settings_.cameraSensitivity = 1.0f;
    } else if (settings_.steerSensitivity < 1.35f) {
        settings_.steerSensitivity = 1.45f;
        settings_.cameraSensitivity = 1.40f;
    } else {
        settings_.steerSensitivity = 0.70f;
        settings_.cameraSensitivity = 0.75f;
    }
}

void CivilianDriveSystem::CycleMobileLayout() {
    settings_.mobileLayout = static_cast<MobileLayoutPreset>((static_cast<int>(settings_.mobileLayout) + 1) % 3);
}

void CivilianDriveSystem::ToggleHeadlights() {
    if (activeIdx_ >= 0) vehicles_[activeIdx_].headlightsOn = !vehicles_[activeIdx_].headlightsOn;
}

void CivilianDriveSystem::ToggleManualTransmission() {
    if (activeIdx_ >= 0) vehicles_[activeIdx_].manualTransmission = !vehicles_[activeIdx_].manualTransmission;
}

void CivilianDriveSystem::ToggleParkMode() {
    if (activeIdx_ < 0) return;
    auto& v = vehicles_[activeIdx_];
    v.parked = !v.parked;
    v.handbrake = v.parked;
    if (v.parked) {
        v.parkedPos = v.pos;
        v.parkedYawDeg = v.yawDeg;
        SaveParkingState();
    }
}

void CivilianDriveSystem::ShiftGear(int delta) {
    if (activeIdx_ < 0) return;
    auto& v = vehicles_[activeIdx_];
    const auto& spec = GetSpec(v.modelType);
    int ng = std::clamp(v.gear + delta, -1, spec.gearCount);
    if (ng != v.gear) {
        v.gear = ng;
        audioEvents_.gearChanged = true;
    }
}

bool CivilianDriveSystem::GetActiveCamera(Camera3D& outCam) const {
    if (activeIdx_ < 0) return false;
    const auto& v = vehicles_[activeIdx_];
    const auto& spec = GetSpec(v.modelType);

    if (animState_ != EntryAnimState::None) {
        float t = std::clamp(animTimer_ / kAnimDuration, 0.0f, 1.0f);
        float s = t * t * (3.0f - 2.0f * t); // smoothstep
        outCam.position = {
            animStartPos_.x + (animEndPos_.x - animStartPos_.x) * s,
            animStartPos_.y + (animEndPos_.y - animStartPos_.y) * s,
            animStartPos_.z + (animEndPos_.z - animStartPos_.z) * s,
        };
        outCam.target = LocalToWorld(v.pos, v.yawDeg, {0.0f, spec.cabinEyeLocal.y - 0.1f, 6.0f});
        outCam.up = {0.0f, 1.0f, 0.0f};
        outCam.fovy = 68.0f;
        outCam.projection = CAMERA_PERSPECTIVE;
        return true;
    }

    if (camMode_ == VehicleCamMode::FirstPerson) {
        Vector3 eye = LocalToWorld(v.pos, v.yawDeg, spec.cabinEyeLocal);
        eye.y += (v.wheels[0].compression - 0.35f) * 0.05f;
        Vector3 lookTarget = LocalToWorld(v.pos, v.yawDeg + orbitYawOffset_ * 0.45f,
                                          {0.0f, spec.cabinEyeLocal.y - 0.08f, 18.0f});
        outCam.position = eye;
        outCam.target = lookTarget;
        outCam.up = {0.0f, 1.0f, 0.0f};
        outCam.fovy = 72.0f;
        outCam.projection = CAMERA_PERSPECTIVE;
        return true;
    }

    // ThirdPerson & FreeOrbit
    float camYaw = (v.yawDeg + 180.0f + orbitYawOffset_) * kDegToRad;
    float pitchR = orbitPitchDeg_ * kDegToRad;
    float dist = (camMode_ == VehicleCamMode::FreeOrbit) ? orbitDist_ : (spec.halfExtents.z * 2.2f + 3.4f);
    Vector3 pivot{v.pos.x, v.pos.y + spec.halfExtents.y + 0.85f, v.pos.z};
    Vector3 desired{
        pivot.x + std::sin(camYaw) * std::cos(pitchR) * dist,
        pivot.y + std::sin(pitchR) * dist,
        pivot.z + std::cos(camYaw) * std::cos(pitchR) * dist,
    };
    if (!camInitialized_) {
        outCam.position = desired;
        outCam.target = pivot;
    } else {
        outCam.position = {
            smoothCamPos_.x + (desired.x - smoothCamPos_.x) * 0.25f,
            smoothCamPos_.y + (desired.y - smoothCamPos_.y) * 0.25f,
            smoothCamPos_.z + (desired.z - smoothCamPos_.z) * 0.25f,
        };
        outCam.target = pivot;
    }
    outCam.up = {0.0f, 1.0f, 0.0f};
    outCam.fovy = 65.0f;
    outCam.projection = CAMERA_PERSPECTIVE;
    return true;
}

const DrivableVehicle* CivilianDriveSystem::GetActiveVehicle() const {
    if (activeIdx_ < 0 || activeIdx_ >= static_cast<int>(vehicles_.size())) return nullptr;
    return &vehicles_[activeIdx_];
}

VehicleAudioEvents CivilianDriveSystem::ConsumeAudioEvents() {
    VehicleAudioEvents e = audioEvents_;
    audioEvents_ = VehicleAudioEvents{};
    return e;
}

void CivilianDriveSystem::Render(const WorldAssetManager& assets, float lightMul, bool isNight,
                                 Vector3 camPos, float maxDist) const {
    const float maxD2 = maxDist * maxDist;
    for (int i = 0; i < static_cast<int>(vehicles_.size()); ++i) {
        const auto& v = vehicles_[i];
        float dx = v.pos.x - camPos.x;
        float dz = v.pos.z - camPos.z;
        if (dx * dx + dz * dz > maxD2) continue;

        // Skip exterior model when inside first-person cabin to avoid clipping dashboard
        if (i == activeIdx_ && animState_ == EntryAnimState::None && camMode_ == VehicleCamMode::FirstPerson) {
            continue;
        }

        const auto& spec = GetSpec(v.modelType);
        WorldModelInstance inst{};
        inst.type = v.modelType;
        inst.pos = v.pos;
        inst.yawDeg = v.yawDeg;
        inst.scale = 1.0f;
        inst.tint = v.tint;
        inst.nightGlow = isNight || v.headlightsOn;
        assets.DrawInstance(inst, lightMul, isNight || v.headlightsOn);

        // Animated driver door indicator slab (smoothly swings open on entry/exit)
        if (v.doorOpenAmt > 0.02f) {
            Vector3 dLocal = spec.driverDoorLocal;
            dLocal.x -= v.doorOpenAmt * 0.42f;
            Vector3 dp = LocalToWorld(v.pos, v.yawDeg, dLocal);
            DrawCube(dp, 0.08f, 0.72f, 0.92f, Color{90, 96, 108, 255});
        }

        // Animated headlights & brake taillights
        if (v.headlightsOn || isNight) {
            Vector3 hlL = LocalToWorld(v.pos, v.yawDeg, {-spec.halfExtents.x * 0.68f, 0.76f, spec.halfExtents.z + 0.06f});
            Vector3 hlR = LocalToWorld(v.pos, v.yawDeg, { spec.halfExtents.x * 0.68f, 0.76f, spec.halfExtents.z + 0.06f});
            DrawSphereEx(hlL, 0.16f, 4, 6, Color{255, 245, 200, 220});
            DrawSphereEx(hlR, 0.16f, 4, 6, Color{255, 245, 200, 220});
        }
        if (v.brake > 0.05f || v.handbrake) {
            Vector3 tlL = LocalToWorld(v.pos, v.yawDeg, {-spec.halfExtents.x * 0.68f, 0.78f, -spec.halfExtents.z - 0.06f});
            Vector3 tlR = LocalToWorld(v.pos, v.yawDeg, { spec.halfExtents.x * 0.68f, 0.78f, -spec.halfExtents.z - 0.06f});
            DrawSphereEx(tlL, 0.13f, 4, 6, Color{255, 48, 40, 235});
            DrawSphereEx(tlR, 0.13f, 4, 6, Color{255, 48, 40, 235});
        }
        // Flashing beacons on FireTruck / Ambulance / Excavator / Tractor
        if (spec.hasBeacon) {
            bool flash = std::sin(v.beaconPhase) > 0.0f;
            Vector3 bp = LocalToWorld(v.pos, v.yawDeg, {0.0f, spec.halfExtents.y * 2.0f + 0.12f, spec.halfExtents.z * 0.45f});
            Color bc = (v.modelType == WorldModelType::AmbulanceVan || v.modelType == WorldModelType::FireTruck)
                ? (flash ? Color{40, 130, 255, 220} : Color{255, 50, 40, 220})
                : (flash ? Color{255, 190, 40, 220} : Color{110, 72, 16, 120});
            DrawSphereEx(bp, 0.18f, 4, 6, bc);
        }
    }
}

void CivilianDriveSystem::DrawCockpitOverlay(int screenW, int screenH, const DrivableVehicle& v) const {
    // Detailed first-person cabin frame, windshield pillars, animated steering wheel & live gauges
    int dashY = screenH - 140;
    DrawRectangle(0, dashY, screenW, 140, Color{22, 24, 28, 235});
    DrawRectangle(0, dashY, screenW, 6, Color{58, 62, 70, 255});
    // Left / Right A-pillars
    DrawTriangle({0, 0}, {0, static_cast<float>(dashY)}, {54, static_cast<float>(dashY)}, Color{18, 20, 24, 220});
    DrawTriangle({static_cast<float>(screenW), 0}, {static_cast<float>(screenW - 54), static_cast<float>(dashY)},
                 {static_cast<float>(screenW), static_cast<float>(dashY)}, Color{18, 20, 24, 220});

    // Animated steering wheel ring synced to live steering angle
    int wx = screenW / 2 - 140;
    int wy = screenH - 58;
    float wr = 74.0f;
    DrawRing({static_cast<float>(wx), static_cast<float>(wy)}, wr - 10.0f, wr, 0, 360, 28, Color{38, 40, 44, 255});
    float sa = v.steeringWheelDeg * kDegToRad;
    Vector2 hub{static_cast<float>(wx), static_cast<float>(wy)};
    DrawLineEx(hub, {wx + std::cos(sa) * wr, wy + std::sin(sa) * wr}, 8.0f, Color{52, 56, 62, 255});
    DrawLineEx(hub, {wx - std::cos(sa) * wr, wy - std::sin(sa) * wr}, 8.0f, Color{52, 56, 62, 255});
    DrawCircle(wx, wy, 18.0f, Color{48, 52, 58, 255});

    // Working digital/analog instrument cluster right in front of the driver
    int gx = screenW / 2 + 20;
    int gy = dashY + 26;
    DrawRectangleRounded({static_cast<float>(gx), static_cast<float>(gy), 240, 86}, 0.14f, 6, Color{12, 16, 20, 245});
    int kmh = static_cast<int>(std::fabs(v.speedMs) * 3.6f + 0.5f);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%03d km/h", kmh);
    DrawText(buf, gx + 16, gy + 12, 28, Color{110, 235, 165, 255});
    std::snprintf(buf, sizeof(buf), "G:%s %s", v.gear == -1 ? "R" : (v.gear == 0 ? "N" : std::to_string(v.gear).c_str()),
                  v.manualTransmission ? "MAN" : "AUT");
    DrawText(buf, gx + 152, gy + 18, 18, Color{250, 210, 95, 255});
    // Live RPM bar
    DrawRectangle(gx + 16, gy + 52, 208, 10, Color{38, 42, 48, 255});
    Color rpmCol = v.rpmNorm > 0.85f ? Color{240, 62, 52, 255} : Color{80, 210, 255, 255};
    DrawRectangle(gx + 16, gy + 52, static_cast<int>(208 * v.rpmNorm), 10, rpmCol);
    // Indicator LEDs
    DrawText(v.headlightsOn ? "LIGHTS" : "lights", gx + 16, gy + 66, 12, v.headlightsOn ? YELLOW : DARKGRAY);
    DrawText(v.handbrake ? "PARK" : "park", gx + 80, gy + 66, 12, v.handbrake ? RED : DARKGRAY);
    DrawText(GetSurfaceName(v.surface), gx + 132, gy + 66, 12, Color{180, 205, 225, 255});
}

void CivilianDriveSystem::DrawMobileControls(int screenW, int screenH, const DrivableVehicle& v) const {
    if (!lf::touch::Enabled()) return;
    int btn = (settings_.mobileLayout == MobileLayoutPreset::Compact) ? 58 : 72;
    int pad = 18;
    int ly = screenH - btn - pad;
    int lx = (settings_.mobileLayout == MobileLayoutPreset::SplitLeftRight) ? pad : pad + 8;
    DrawRectangleRounded({static_cast<float>(lx), static_cast<float>(ly), static_cast<float>(btn), static_cast<float>(btn)}, 0.2f, 4, Color{25, 30, 38, 165});
    DrawText("<", lx + btn / 2 - 6, ly + btn / 2 - 10, 24, WHITE);
    DrawRectangleRounded({static_cast<float>(lx + btn + 10), static_cast<float>(ly), static_cast<float>(btn), static_cast<float>(btn)}, 0.2f, 4, Color{25, 30, 38, 165});
    DrawText(">", lx + btn + 10 + btn / 2 - 6, ly + btn / 2 - 10, 24, WHITE);

    int rx = screenW - pad - btn;
    DrawRectangleRounded({static_cast<float>(rx), static_cast<float>(ly), static_cast<float>(btn), static_cast<float>(btn)}, 0.2f, 4, Color{35, 110, 55, 175});
    DrawText("GAS", rx + 10, ly + btn / 2 - 8, 16, WHITE);
    DrawRectangleRounded({static_cast<float>(rx - btn - 10), static_cast<float>(ly), static_cast<float>(btn), static_cast<float>(btn)}, 0.2f, 4, Color{150, 42, 38, 175});
    DrawText(v.handbrake ? "PARK" : "BRK", rx - btn - 2, ly + btn / 2 - 8, 15, WHITE);
}

void CivilianDriveSystem::RenderDashboardAndHud(int screenW, int screenH) const {
    const auto* v = GetActiveVehicle();
    if (!v) return;
    const auto& spec = GetSpec(v->modelType);

    if (camMode_ == VehicleCamMode::FirstPerson && animState_ == EntryAnimState::None) {
        DrawCockpitOverlay(screenW, screenH, *v);
    } else {
        // Compact sleek driving HUD for 3rd-person & free-orbit cameras
        int w = 264, h = 92;
        int x = screenW - w - 18;
        int y = screenH - h - 18;
        DrawRectangleRounded({static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)}, 0.14f, 6, Color{16, 20, 26, 215});
        int kmh = static_cast<int>(std::fabs(v->speedMs) * 3.6f + 0.5f);
        char buf[96];
        std::snprintf(buf, sizeof(buf), "%s  |  %03d km/h", spec.displayName, kmh);
        DrawText(buf, x + 12, y + 10, 16, WHITE);
        std::snprintf(buf, sizeof(buf), "Gear: %s  RPM: %d%%  Fuel: %d%%",
                      v->gear == -1 ? "R" : (v->gear == 0 ? "N" : std::to_string(v->gear).c_str()),
                      static_cast<int>(v->rpmNorm * 100.0f),
                      static_cast<int>(v->fuelPct));
        DrawText(buf, x + 12, y + 34, 14, Color{250, 210, 100, 255});
        std::snprintf(buf, sizeof(buf), "%s | %s | %s",
                      GetSurfaceName(v->surface),
                      GetCamModeName(camMode_),
                      v->parked ? "PARK" : "DRIVE");
        DrawText(buf, x + 12, y + 58, 13, Color{165, 205, 230, 255});
    }
    DrawMobileControls(screenW, screenH, *v);
}

bool CivilianDriveSystem::SaveParkingState(const std::string& path) const {
    nlohmann::json j;
    j["region"] = regionId_;
    j["vehicles"] = nlohmann::json::array();
    for (const auto& v : vehicles_) {
        j["vehicles"].push_back({
            {"id", v.id},
            {"x", v.parkedPos.x}, {"y", v.parkedPos.y}, {"z", v.parkedPos.z},
            {"yaw", v.parkedYawDeg}, {"fuel", v.fuelPct}, {"lights", v.headlightsOn}
        });
    }
    std::ofstream f(path);
    if (!f.is_open()) return false;
    f << j.dump(2);
    return true;
}

bool CivilianDriveSystem::LoadParkingState(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return false;
    nlohmann::json j = nlohmann::json::parse(f, nullptr, false);
    if (j.is_discarded() || j.value("region", "") != regionId_) return false;
    for (const auto& item : j.value("vehicles", nlohmann::json::array())) {
        int id = item.value("id", -1);
        for (auto& v : vehicles_) {
            if (v.id == id) {
                v.pos = {item.value("x", v.pos.x), item.value("y", v.pos.y), item.value("z", v.pos.z)};
                v.yawDeg = item.value("yaw", v.yawDeg);
                v.parkedPos = v.pos;
                v.parkedYawDeg = v.yawDeg;
                v.fuelPct = item.value("fuel", 100.0f);
                v.headlightsOn = item.value("lights", false);
                break;
            }
        }
    }
    return true;
}

bool CivilianDriveSystem::ResolveCircleCollision(Vector3& pos, float radius) const {
    bool hit = false;
    for (int i = 0; i < static_cast<int>(vehicles_.size()); ++i) {
        if (i == activeIdx_) continue;
        const auto& v = vehicles_[i];
        const auto& spec = GetSpec(v.modelType);
        float dx = pos.x - v.pos.x;
        float dz = pos.z - v.pos.z;
        float minR = std::max(spec.halfExtents.x, spec.halfExtents.z * 0.65f) + radius;
        float d2 = dx * dx + dz * dz;
        if (d2 < minR * minR && d2 > 1e-4f) {
            float d = std::sqrt(d2);
            float push = minR - d;
            pos.x += (dx / d) * push;
            pos.z += (dz / d) * push;
            hit = true;
        }
    }
    return hit;
}

std::string CivilianDriveSystem::GetNearestPrompt(Vector3 playerPos, float maxDist) const {
    if (activeIdx_ >= 0) {
        return "[E] Вийти  [C] Камера  [L] Фари  [H] Сигнал  [M] КПП  [P] Паркінг  [V] Чутливість";
    }
    float bestD2 = maxDist * maxDist;
    int best = -1;
    for (int i = 0; i < static_cast<int>(vehicles_.size()); ++i) {
        float dx = vehicles_[i].pos.x - playerPos.x;
        float dz = vehicles_[i].pos.z - playerPos.z;
        float d2 = dx * dx + dz * dz;
        if (d2 <= bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    if (best < 0) return {};
    return std::string("[E] Сісти в ") + GetSpec(vehicles_[best].modelType).displayName;
}

} // namespace lf::world
