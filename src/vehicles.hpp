#pragma once
#include <algorithm>

#include <string>
#include <vector>

#include "bots.hpp"
#include "config.hpp"
#include "environment.hpp"
#include "network.hpp"
#include "player.hpp"
#include "raylib.h"
#include "terrain.hpp"

namespace lf::gameplay {

enum class VehicleType {
    Btr,
    Jeep,
    Quad,
    ShahedTruck,
    TankT72,
    Bmp2
};

enum class SurfaceType : int {
    Asphalt = 0,
    Dirt = 1,
    Mud = 2,
    Puddle = 3
};

enum class VehicleCamMode : int {
    External3P = 0,
    InteriorCab = 1,
    HoodOrTurret = 2
};

enum class DroneCamMode : int {
    FpvNose = 0,
    GimbalZoom = 1,
    Chase3P = 2
};

struct VehicleSeat {
    const char* role = "Passenger";
    bool occupied = false;
    bool isPlayer = false;
};

struct Vehicle {
    VehicleType type = VehicleType::Jeep;
    const char* name = "Jeep";
    Vector3 pos{};
    Vector3 vel{};
    float yaw = 0.0f;
    float angularVel = 0.0f;
    float speed = 0.0f;
    float maxSpeed = 18.0f;
    float massKg = 1800.0f;
    float engineForce = 16000.0f;
    float brakeForce = 22000.0f;
    float turnRate = 1.9f;
    float steerAngle = 0.0f;
    Vector3 size{2.2f, 1.7f, 4.4f};
    Color bodyColor{};
    float hp = 260.0f;
    float maxHp = 260.0f;
    float fireCooldown = 0.0f;
    bool hasTurret = false;
    bool isTracked = false;
    bool isArmored = false;
    bool destroyed = false;

    // Suspension & visual motion
    float suspHeight = 0.0f;
    float suspVel = 0.0f;
    float bodyPitch = 0.0f;
    float bodyRoll = 0.0f;
    float wheelSpin = 0.0f;
    float trackOffset = 0.0f;

    // Engine & transmission
    int gear = 1;               // -1=R, 0=N, 1..5
    float rpm = 0.15f;          // normalized 0..1
    SurfaceType surface = SurfaceType::Asphalt;

    // Lights & signals
    bool lightsOn = true;
    bool braking = false;
    int turnSignal = 0;         // -1=Left, 0=Off, 1=Right
    float signalTimer = 0.0f;
    bool signalBlinkOn = false;

    // Seats
    std::vector<VehicleSeat> seats;
    int occupiedCount() const {
        int c = 0;
        for (const auto& s : seats) if (s.occupied) ++c;
        return c;
    }
    int damageStage() const {
        if (destroyed || hp <= 0.0f) return 3;
        float frac = hp / std::max(1.0f, maxHp);
        if (frac < 0.35f) return 2;
        if (frac < 0.70f) return 1;
        return 0;
    }
};

struct ReconMarker {
    Vector3 pos{};
    float life = 0.0f;
    bool active = false;
};

struct DroneModelDef {
    const char* id;
    const char* name;
    int price;
    float maxSpeed;
    float maxRange;
    float batteryDrainMul;
    bool hasPropGuards;
    bool hasThermalFilter;
    Color frameColor;
};

const std::vector<DroneModelDef>& GetDroneCatalog();
const DroneModelDef& GetDroneModelById(const std::string& id);

struct DroneState {
    bool active = false;
    Vector3 pos{};
    Vector3 vel{};
    float yaw = 0.0f;
    float pitch = -0.18f;
    float roll = 0.0f;
    float visualPitch = 0.0f;
    float propSpin = 0.0f;
    float throttle = 0.0f;
    float maxSpeed = 24.0f;
    float battery = 100.0f;
    float rssi = 100.0f;
    float interference = 0.0f;
    float maxRange = 460.0f;
    float zoomFov = 78.0f;
    float distFromOperator = 0.0f;
    DroneCamMode camMode = DroneCamMode::FpvNose;
    std::string modelId = "scout_mini";
    const char* modelName = "Scout Mini";
    bool hasPropGuards = false;
    bool hasThermalFilter = false;
    float batteryDrainMul = 1.0f;
    Color frameColor{34, 38, 42, 255};
    ReconMarker lastMarker{};
    Camera3D camera{};
};

struct DroneBlastFx {
    Vector3 pos{};
    float radius = 9.0f;
    float timer = 0.0f;
    float maxTime = 0.65f;
};

class VehicleSystem {
public:
    void SpawnDefaults(const lf::world::Terrain& terrain, int faction = 0);

    void Update(float dt,
                lf::world::Terrain& terrain,
                const lf::world::EnvironmentSystem& env,
                Player& player,
                BotSystem& bots,
                const lf::core::GameConfig& cfg,
                float mouseSensitivity);

    // Interaction & seating
    void ToggleVehicle(Player& player, const lf::world::Terrain& terrain);
    void CycleSeat();
    void CycleVehicleCamera();
    void ToggleLights();
    void ToggleTurnSignal(int dir);

    // Observation drone (non-weaponized reconnaissance & map exploration)
    void ApplyDroneModel(const std::string& modelId);
    void ToggleDrone(const Player& player);
    void CycleDroneCamera();
    void PingReconMarker(const lf::world::Terrain& terrain);

    bool IsInVehicle() const { return activeVehicleIdx_ >= 0; }
    int GetActiveVehicleIndex() const { return activeVehicleIdx_; }
    int GetActiveSeatIndex() const { return activeSeatIdx_; }
    VehicleCamMode GetVehicleCamMode() const { return vehicleCamMode_; }
    const Vehicle* GetActiveVehicle() const;
    const std::vector<Vehicle>& GetVehicles() const { return vehicles_; }
    int GetNearbyVehicleIndex(const Player& player, float maxDist = 6.2f) const;
    float GetSeatTransition() const { return seatTransition_; }
    const char* GetSurfaceName(SurfaceType s) const;

    bool IsInDrone() const { return drone_.active; }
    const DroneState& GetDrone() const { return drone_; }
    const std::vector<DroneBlastFx>& GetBlasts() const { return blasts_; }

    lf::net::VehicleSyncPacket BuildVehicleSyncPacket(int idx) const;
    lf::net::DroneSyncPacket BuildDroneSyncPacket(uint32_t ownerId) const;
    const Camera3D& GetActiveCamera(const Player& player) const;

private:
    SurfaceType DetectSurface(const lf::world::Terrain& terrain,
                              const lf::world::EnvironmentSystem& env,
                              Vector3 pos) const;
    void FireBtrTurret(Vehicle& v, lf::world::Terrain& terrain, BotSystem& bots, Player& player);
    void SetupSeats(Vehicle& v);

    std::vector<Vehicle> vehicles_;
    std::vector<DroneBlastFx> blasts_;
    int activeVehicleIdx_ = -1;
    int activeSeatIdx_ = 0;
    VehicleCamMode vehicleCamMode_ = VehicleCamMode::External3P;
    float seatTransition_ = 0.0f; // 0=foot/done, >0 smooth transition
    float trackSpawnAccum_ = 0.0f;
    DroneState drone_{};
    Camera3D vehicleCamera_{};
    Vector3 prevCamPos_{};
    Vector3 prevCamTarget_{};
};

} // namespace lf::gameplay
