#pragma once

#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::gameplay {

class Player {
public:
    Player();

    void Update(float dt, const lf::world::Terrain& terrain, float sensitivity);
    const Camera3D& GetCamera() const { return camera_; }
    bool IsCursorLocked() const { return cursorLocked_; }

private:
    Camera3D camera_{};
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float speed_ = 6.5f;
    bool cursorLocked_ = false;
};

} // namespace lf::gameplay
