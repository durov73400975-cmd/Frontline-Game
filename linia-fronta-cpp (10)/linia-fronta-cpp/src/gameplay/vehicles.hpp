#pragma once

#include <string>
#include <vector>

#include "gameplay/bots.hpp"
#include "gameplay/player.hpp"
#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::gameplay {

enum class VehicleType {
    Btr,
    Jeep,
    Quad,
    ShahedTruck
};

struct Vehicle {
    VehicleType type = VehicleType::Jeep;
    const char* name = "Jeep";
    Vector3 pos{};
    float yaw = 0.0f;
    float speed = 0.0f;
    float maxSpeed = 18.0f;
    float accel = 11.0f;
    float turnRate = 1.9f;
    Vector3 size{2.2f, 1.7f, 4.4f};
    Color bodyColor{};
    float hp = 260.0f;
    float maxHp = 260.0f;
    float fireCooldown = 0.0f;
    bool hasTurret = false;
    bool destroyed = false;
};

struct DroneState {
    bool active = false;
    Vector3 pos{};
    float yaw = 0.0f;
    float pitch = -0.15f;
    float speed = 26.0f;
    float battery = 100.0f;
    float rssi = 100.0f;
    float maxRange = 420.0f;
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
    void SpawnDefaults(const lf::world::Terrain& terrain);

    void Update(float dt,
                lf::world::Terrain& terrain,
                Player& player,
                BotSystem& bots,
                float mouseSensitivity);

    // Керування посадкою / запуском дрона
    void ToggleVehicle(Player& player);
    void ToggleDrone(const Player& player);

    bool IsInVehicle() const { return activeVehicleIdx_ >= 0; }
    int GetActiveVehicleIndex() const { return activeVehicleIdx_; }
    const Vehicle* GetActiveVehicle() const;
    const std::vector<Vehicle>& GetVehicles() const { return vehicles_; }

    bool IsInDrone() const { return drone_.active; }
    const DroneState& GetDrone() const { return drone_; }
    const std::vector<DroneBlastFx>& GetBlasts() const { return blasts_; }

    const Camera3D& GetActiveCamera(const Player& player) const;

private:
    void DetonateDrone(lf::world::Terrain& terrain, BotSystem& bots, Player& player);
    void FireBtrTurret(Vehicle& v, lf::world::Terrain& terrain, BotSystem& bots, Player& player);

    std::vector<Vehicle> vehicles_;
    std::vector<DroneBlastFx> blasts_;
    int activeVehicleIdx_ = -1;
    DroneState drone_{};
    Camera3D vehicleCamera_{};
};

} // namespace lf::gameplay
