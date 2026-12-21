#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "raylib.h"
#include "world_assets.hpp"

namespace lf::world {

enum class CivVehicleClass : uint8_t {
    Car = 0,          // Sedan, SUV 4x4, Pickup
    Transit,          // Minibus, CityBus
    Truck,            // Cargo, Dump, Fire, Ambulance
    HeavyMachinery,   // Excavator, Tractor
};

enum class RoadSurface : uint8_t {
    Asphalt = 0,
    Dirt,
    Sand,
    Wet,
};

enum class VehicleCamMode : uint8_t {
    FirstPerson = 0,
    ThirdPerson,
    FreeOrbit,
};

enum class MobileLayoutPreset : uint8_t {
    Default = 0,
    Compact,
    SplitLeftRight,
};

enum class EntryAnimState : uint8_t {
    None = 0,
    Entering,
    Exiting,
};

struct CivVehicleSpec {
    WorldModelType modelType = WorldModelType::Sedan;
    CivVehicleClass vClass = CivVehicleClass::Car;
    const char* displayName = "Легковий автомобіль";
    float massKg = 1450.0f;
    float maxEngineAccel = 8.4f;
    float brakeDecel = 14.5f;
    float maxSpeedMs = 38.0f;      // ~137 km/h
    float maxReverseMs = 10.0f;
    float maxSteerDeg = 32.0f;
    float steerRate = 3.2f;
    float wheelBase = 2.65f;
    float trackWidth = 1.62f;
    float wheelRadius = 0.34f;
    float suspRest = 0.28f;
    float suspStiff = 42.0f;
    float suspDamp = 6.8f;
    int gearCount = 5;
    int engineAudioClass = 0;      // 0=light, 1=mid, 2=heavy
    Vector3 cabinEyeLocal{ -0.38f, 1.24f, 0.20f };
    Vector3 driverDoorLocal{ -0.96f, 0.85f, 0.35f };
    Vector3 halfExtents{ 0.95f, 0.78f, 2.25f };
    bool hasBeacon = false;
    bool isTracked = false;
};

struct WheelState {
    float compression = 0.0f;      // 0..1 normalized suspension compression
    float prevCompression = 0.0f;
    float worldY = 0.0f;
    float slip = 0.0f;
    bool grounded = true;
};

struct DrivableVehicle {
    int id = 0;
    WorldModelType modelType = WorldModelType::Sedan;
    Vector3 pos{};
    Vector3 vel{};
    float yawDeg = 0.0f;
    float bodyPitchDeg = 0.0f;
    float bodyRollDeg = 0.0f;
    float speedMs = 0.0f;
    float steerNorm = 0.0f;        // -1..1
    float steeringWheelDeg = 0.0f;
    float wheelSpinDeg = 0.0f;
    float throttle = 0.0f;         // 0..1
    float brake = 0.0f;            // 0..1
    float rpmNorm = 0.14f;         // 0..1 (idle ~0.14)
    int gear = 1;                  // -1=R, 0=N, 1..gearCount
    bool manualTransmission = false;
    bool handbrake = true;
    bool parked = true;
    bool headlightsOn = false;
    float doorOpenAmt = 0.0f;      // 0..1 smooth driver door swing
    bool doorTargetOpen = false;
    float fuelPct = 100.0f;
    float healthPct = 100.0f;
    float beaconPhase = 0.0f;
    RoadSurface surface = RoadSurface::Asphalt;
    Color tint = WHITE;
    std::array<WheelState, 4> wheels{}; // FL, FR, RL, RR
    Vector3 parkedPos{};
    float parkedYawDeg = 0.0f;
};

struct VehicleInputSettings {
    float steerSensitivity = 1.0f;   // 0.5..2.0
    float cameraSensitivity = 1.0f;  // 0.5..2.0
    MobileLayoutPreset mobileLayout = MobileLayoutPreset::Default;
    bool invertPitch = false;
};

struct VehicleAudioEvents {
    bool gearChanged = false;
    bool doorOpened = false;
    bool doorClosed = false;
    bool hornPressed = false;
    float tireScreechIntensity = 0.0f;
    float suspensionThudIntensity = 0.0f;
    bool isWetSurface = false;
    float engineRpmNorm = 0.0f;
    int engineAudioClass = 0;
};

class CivilianDriveSystem {
public:
    void BuildForRegion(const std::string& mapId,
                        const std::function<float(float, float)>& getHeight);
    void Clear();

    // Update all vehicles (physics, 4-wheel suspension, collisions, entry/exit animations, audio events)
    void Update(float dt,
                const std::function<float(float, float)>& getHeight,
                const std::function<bool(Vector3&, float)>& resolveObstacle,
                float wetness,
                bool isNight,
                Vector3 playerPos,
                Vector2 lookDelta,
                float scrollDelta);

    // Render vehicles with animated wheels, steering wheel, doors, headlights, beacons & 3D cockpit
    void Render(const WorldAssetManager& assets, float lightMul, bool isNight,
                Vector3 camPos, float maxDist) const;
    // Render live dashboard instruments, speedometer, gear, surface, state & mobile touch controls
    void RenderDashboardAndHud(int screenW, int screenH) const;

    // Player enter/exit & vehicle controls
    bool TryToggleEnterExit(Vector3 playerPos, Vector3& outExitPos, float maxDist = 4.2f);
    void CycleCameraMode();
    void CycleSensitivityPreset();
    void CycleMobileLayout();
    void ToggleHeadlights();
    void ToggleManualTransmission();
    void ToggleParkMode();
    void ShiftGear(int delta);

    // Camera computation when driving or in entry/exit animation
    bool GetActiveCamera(Camera3D& outCam) const;
    bool IsDriving() const { return activeIdx_ >= 0 && animState_ == EntryAnimState::None; }
    bool IsInTransition() const { return animState_ != EntryAnimState::None; }
    bool OccupiesPlayer() const { return activeIdx_ >= 0; }
    int GetActiveVehicleIndex() const { return activeIdx_; }
    VehicleCamMode GetCameraMode() const { return camMode_; }
    const DrivableVehicle* GetActiveVehicle() const;
    const std::vector<DrivableVehicle>& GetVehicles() const { return vehicles_; }
    VehicleInputSettings& Settings() { return settings_; }
    const VehicleInputSettings& Settings() const { return settings_; }
    VehicleAudioEvents ConsumeAudioEvents();

    // Persistent parking save/load (preserves parked positions & headings)
    bool SaveParkingState(const std::string& path = "frontline_v26_parking.json") const;
    bool LoadParkingState(const std::string& path = "frontline_v26_parking.json");

    // Collision helper for player walking around parked vehicles
    bool ResolveCircleCollision(Vector3& pos, float radius) const;
    std::string GetNearestPrompt(Vector3 playerPos, float maxDist = 4.2f) const;

    static const CivVehicleSpec& GetSpec(WorldModelType type);
    static const char* GetSurfaceName(RoadSurface s);
    static const char* GetCamModeName(VehicleCamMode m);
    static const char* GetMobileLayoutName(MobileLayoutPreset p);

private:
    void ReadActiveInputs(float& throttle, float& brake, float& steer, bool& handbrake,
                          bool& shiftUp, bool& shiftDown, bool& horn, bool& toggleLights);
    RoadSurface SampleSurface(const Vector3& pos, float wetness) const;
    void UpdatePhysics(DrivableVehicle& v, float dt,
                       const std::function<float(float, float)>& getHeight,
                       const std::function<bool(Vector3&, float)>& resolveObstacle,
                       float wetness, bool isActive);
    void ResolveVehicleToVehicle(size_t idx);
    void DrawCockpitOverlay(int screenW, int screenH, const DrivableVehicle& v) const;
    void DrawMobileControls(int screenW, int screenH, const DrivableVehicle& v) const;

    std::string regionId_;
    std::vector<DrivableVehicle> vehicles_;
    int activeIdx_ = -1;
    VehicleCamMode camMode_ = VehicleCamMode::ThirdPerson;
    VehicleInputSettings settings_{};
    VehicleAudioEvents audioEvents_{};

    // Smooth entry/exit animation state
    EntryAnimState animState_ = EntryAnimState::None;
    float animTimer_ = 0.0f;
    static constexpr float kAnimDuration = 0.52f;
    Vector3 animStartPos_{};
    Vector3 animEndPos_{};

    // Orbit / look camera offsets
    float orbitYawOffset_ = 0.0f;
    float orbitPitchDeg_ = 16.0f;
    float orbitDist_ = 7.4f;
    Vector3 smoothCamPos_{};
    Vector3 smoothCamTarget_{};
    bool camInitialized_ = false;
    bool isNightCached_ = false;
};

} // namespace lf::world
