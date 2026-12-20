#include "gameplay/vehicles.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"

namespace lf::gameplay {

void VehicleSystem::SpawnDefaults(const lf::world::Terrain& terrain) {
    vehicles_.clear();
    blasts_.clear();
    activeVehicleIdx_ = -1;
    drone_.active = false;

    auto addVeh = [&](VehicleType t, const char* name, float x, float z, float yaw,
                      float maxSpd, float acc, float turn, Vector3 size, Color col, float hp, bool turret) {
        Vehicle v;
        v.type = t;
        v.name = name;
        v.pos = {x, terrain.GetHeightAt(x, z), z};
        v.yaw = yaw;
        v.maxSpeed = maxSpd;
        v.accel = acc;
        v.turnRate = turn;
        v.size = size;
        v.bodyColor = col;
        v.hp = hp;
        v.maxHp = hp;
        v.hasTurret = turret;
        vehicles_.push_back(v);
    };

    addVeh(VehicleType::Btr,         "BTR-80",       -12.0f, 24.0f, 0.0f, 16.5f, 8.5f,  1.45f, {2.8f, 2.2f, 6.8f}, Color{68, 84, 58, 255},  520.0f, true);
    addVeh(VehicleType::Jeep,        "Jeep",          12.0f, 24.0f, 0.0f, 23.0f, 13.0f, 2.05f, {2.1f, 1.7f, 4.3f}, Color{98, 102, 72, 255}, 240.0f, false);
    addVeh(VehicleType::Quad,        "Quad",          19.0f, 28.0f, 0.0f, 27.5f, 18.0f, 2.65f, {1.25f, 1.15f, 2.2f}, Color{84, 78, 62, 255}, 120.0f, false);
    addVeh(VehicleType::ShahedTruck, "Shahed Truck", -22.0f, 34.0f, 0.3f, 15.0f, 7.0f,  1.20f, {2.6f, 2.9f, 7.4f}, Color{78, 82, 72, 255},  360.0f, false);

    vehicleCamera_.up = {0.0f, 1.0f, 0.0f};
    vehicleCamera_.fovy = 72.0f;
    vehicleCamera_.projection = CAMERA_PERSPECTIVE;

    drone_.camera.up = {0.0f, 1.0f, 0.0f};
    drone_.camera.fovy = 86.0f;
    drone_.camera.projection = CAMERA_PERSPECTIVE;
}

const Vehicle* VehicleSystem::GetActiveVehicle() const {
    if (activeVehicleIdx_ < 0 || activeVehicleIdx_ >= static_cast<int>(vehicles_.size())) return nullptr;
    return &vehicles_[activeVehicleIdx_];
}

void VehicleSystem::ToggleVehicle(Player& player) {
    if (drone_.active) return;

    if (activeVehicleIdx_ >= 0) {
        const auto& v = vehicles_[activeVehicleIdx_];
        // Виходимо поруч із машиною (без застрягання на старому місці)
        Vector3 right = {std::cos(v.yaw), 0.0f, std::sin(v.yaw)};
        player.SetPosition({v.pos.x + right.x * (v.size.x * 0.8f + 1.1f), v.pos.y, v.pos.z + right.z * (v.size.x * 0.8f + 1.1f)});
        activeVehicleIdx_ = -1;
        return;
    }

    if (player.IsDead()) return;

    float bestDist = 5.5f;
    int bestIdx = -1;
    for (size_t i = 0; i < vehicles_.size(); ++i) {
        if (vehicles_[i].destroyed) continue;
        float d = Vector3Distance(player.GetPosition(), vehicles_[i].pos);
        if (d < bestDist) {
            bestDist = d;
            bestIdx = static_cast<int>(i);
        }
    }
    if (bestIdx >= 0) {
        activeVehicleIdx_ = bestIdx;
    }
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
    drone_.pos = {start.x + fwd.x * 2.0f, start.y + 3.5f, start.z + fwd.z * 2.0f};
    drone_.yaw = player.GetYaw();
    drone_.pitch = -0.10f;
    drone_.battery = 100.0f;
    drone_.rssi = 100.0f;
    drone_.speed = 28.0f;
}

void VehicleSystem::DetonateDrone(lf::world::Terrain& terrain, BotSystem& bots, Player& player) {
    Vector3 c = drone_.pos;
    float radius = 10.5f;
    blasts_.push_back({c, radius, 0.0f, 0.65f});
    terrain.ApplyBlastDamage(c, radius, 165.0f);

    for (auto& b : bots.GetBots()) {
        if (!b.alive) continue;
        float d = Vector3Distance(c, {b.pos.x, b.pos.y + 1.0f, b.pos.z});
        if (d <= radius) {
            float dmg = 170.0f * (1.0f - (d / radius) * 0.7f);
            if (b.team == Team::Enemy) {
                bool wasAlive = b.alive;
                bots.OnBotDamagedByPlayer(b, dmg);
                if (wasAlive && !b.alive) {
                    player.AddCredits(160);
                }
            }
        }
    }

    drone_.active = false;
}

void VehicleSystem::FireBtrTurret(Vehicle& v, lf::world::Terrain& terrain, BotSystem& bots, Player& player) {
    Vector3 fwd = {std::sin(v.yaw), 0.0f, -std::cos(v.yaw)};
    Vector3 muzzle = {v.pos.x + fwd.x * 3.8f, v.pos.y + v.size.y + 0.5f, v.pos.z + fwd.z * 3.8f};

    // Швидкий промінь-постріл із вибухом у точці влучання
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
}

void VehicleSystem::Update(float dt,
                           lf::world::Terrain& terrain,
                           Player& player,
                           BotSystem& bots,
                           float mouseSensitivity) {
    dt = std::min(dt, 0.05f);

    for (auto& v : vehicles_) {
        v.fireCooldown = std::max(0.0f, v.fireCooldown - dt);
    }

    // 1. Керування активною технікою
    if (activeVehicleIdx_ >= 0 && activeVehicleIdx_ < static_cast<int>(vehicles_.size())) {
        Vehicle& v = vehicles_[activeVehicleIdx_];
        if (player.IsDead() || v.destroyed) {
            activeVehicleIdx_ = -1;
        } else {
            float throttle = 0.0f;
            if (IsKeyDown(KEY_W)) throttle += 1.0f;
            if (IsKeyDown(KEY_S)) throttle -= 1.0f;

            float steer = 0.0f;
            if (IsKeyDown(KEY_D)) steer += 1.0f;
            if (IsKeyDown(KEY_A)) steer -= 1.0f;

            if (throttle > 0.0f) v.speed += v.accel * dt;
            else if (throttle < 0.0f) v.speed -= v.accel * 1.15f * dt;
            else v.speed *= std::max(0.0f, 1.0f - dt * 2.8f);

            if (IsKeyDown(KEY_SPACE)) {
                v.speed *= std::max(0.0f, 1.0f - dt * 6.5f);
            }

            v.speed = std::clamp(v.speed, -v.maxSpeed * 0.45f, v.maxSpeed);

            if (std::fabs(v.speed) > 0.25f) {
                float dirSign = (v.speed >= 0.0f) ? 1.0f : -1.0f;
                v.yaw += steer * v.turnRate * dirSign * dt;
            }

            Vector3 fwd = {std::sin(v.yaw), 0.0f, -std::cos(v.yaw)};
            v.pos.x += fwd.x * v.speed * dt;
            v.pos.z += fwd.z * v.speed * dt;

            float limit = terrain.GetHalfSize() - 16.0f;
            v.pos.x = std::clamp(v.pos.x, -limit, limit);
            v.pos.z = std::clamp(v.pos.z, -limit, limit);
            v.pos.y = terrain.GetHeightAt(v.pos.x, v.pos.z);

            // Постріл із башти БТР-80
            if (v.hasTurret && v.fireCooldown <= 0.0f &&
                (IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_F))) {
                FireBtrTurret(v, terrain, bots, player);
            }

            // Камера від 3-ї особи позаду техніки
            Vector3 camTarget = {v.pos.x, v.pos.y + v.size.y * 0.85f, v.pos.z};
            float camDist = (v.type == VehicleType::Quad) ? 6.5f : 11.5f;
            Vector3 camPos = {
                v.pos.x - fwd.x * camDist,
                v.pos.y + v.size.y + 4.2f,
                v.pos.z - fwd.z * camDist
            };
            float cg = terrain.GetHeightAt(camPos.x, camPos.z);
            if (camPos.y < cg + 1.0f) camPos.y = cg + 1.0f;
            vehicleCamera_.position = camPos;
            vehicleCamera_.target = camTarget;
        }
    }

    // 2. Політ FPV-дрона
    if (drone_.active) {
        if (player.IsDead()) {
            drone_.active = false;
        } else {
#if !defined(PLATFORM_ANDROID)
            if (player.IsCursorLocked()) {
                Vector2 md = GetMouseDelta();
                drone_.yaw += md.x * mouseSensitivity * 1.15f;
                drone_.pitch -= md.y * mouseSensitivity * 1.15f;
            }
#else
            if (GetTouchPointCount() > 0) {
                Vector2 drag = GetGestureDragVector();
                drone_.yaw += drag.x * 0.02f;
                drone_.pitch -= drag.y * 0.02f;
            }
#endif
            if (IsKeyDown(KEY_A)) drone_.yaw -= 2.1f * dt;
            if (IsKeyDown(KEY_D)) drone_.yaw += 2.1f * dt;
            if (IsKeyDown(KEY_LEFT_SHIFT)) drone_.speed = std::min(46.0f, drone_.speed + 22.0f * dt);
            else if (IsKeyDown(KEY_S)) drone_.speed = std::max(10.0f, drone_.speed - 22.0f * dt);
            else drone_.speed += (28.0f - drone_.speed) * std::min(1.0f, dt * 2.5f);

            drone_.pitch = std::clamp(drone_.pitch, -1.25f, 1.05f);

            Vector3 dir = {
                std::sin(drone_.yaw) * std::cos(drone_.pitch),
                std::sin(drone_.pitch),
                -std::cos(drone_.yaw) * std::cos(drone_.pitch)
            };

            drone_.pos = Vector3Add(drone_.pos, Vector3Scale(dir, drone_.speed * dt));
            drone_.battery = std::max(0.0f, drone_.battery - dt * 2.8f);

            float distFromPlayer = Vector3Distance(drone_.pos, player.GetPosition());
            drone_.rssi = std::clamp(100.0f * (1.0f - (distFromPlayer / drone_.maxRange)), 0.0f, 100.0f);

            drone_.camera.position = drone_.pos;
            drone_.camera.target = Vector3Add(drone_.pos, Vector3Scale(dir, 10.0f));

            bool detonate = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                            IsKeyPressed(KEY_SPACE) ||
                            IsKeyPressed(KEY_F) ||
                            drone_.battery <= 0.0f ||
                            drone_.rssi <= 0.0f ||
                            drone_.pos.y <= terrain.GetHeightAt(drone_.pos.x, drone_.pos.z) + 0.35f;

            if (!detonate) {
                for (const auto& box : terrain.GetBoxes()) {
                    if (box.destroyed) continue;
                    float dx = std::fabs(drone_.pos.x - box.center.x);
                    float dy = std::fabs(drone_.pos.y - box.center.y);
                    float dz = std::fabs(drone_.pos.z - box.center.z);
                    if (dx < box.size.x * 0.5f + 0.45f &&
                        dy < box.size.y * 0.5f + 0.45f &&
                        dz < box.size.z * 0.5f + 0.45f) {
                        detonate = true;
                        break;
                    }
                }
            }

            if (detonate) {
                DetonateDrone(terrain, bots, player);
            }
        }
    }

    // 3. Вибухи техніки та дронів
    for (auto& fx : blasts_) fx.timer += dt;
    blasts_.erase(
        std::remove_if(blasts_.begin(), blasts_.end(),
                       [](const DroneBlastFx& fx) { return fx.timer >= fx.maxTime; }),
        blasts_.end());
}

const Camera3D& VehicleSystem::GetActiveCamera(const Player& player) const {
    if (drone_.active) return drone_.camera;
    if (activeVehicleIdx_ >= 0) return vehicleCamera_;
    return player.GetCamera();
}

} // namespace lf::gameplay
