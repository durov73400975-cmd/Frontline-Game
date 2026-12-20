#include "gameplay/player.hpp"

#include <algorithm>
#include <cmath>

namespace lf::gameplay {

Player::Player() {
    camera_.position = {0.0f, 1.75f, 8.0f};
    camera_.target = {0.0f, 1.75f, 0.0f};
    camera_.up = {0.0f, 1.0f, 0.0f};
    camera_.fovy = 70.0f;
    camera_.projection = CAMERA_PERSPECTIVE;
}

void Player::Update(float dt, const lf::world::Terrain& terrain, float sensitivity) {
#if !defined(PLATFORM_ANDROID)
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_L)) {
        cursorLocked_ = !cursorLocked_;
        if (cursorLocked_) {
            DisableCursor();
        } else {
            EnableCursor();
        }
    }

    if (cursorLocked_) {
        Vector2 delta = GetMouseDelta();
        yaw_ -= delta.x * sensitivity;
        pitch_ -= delta.y * sensitivity;
    }
#else
    // На Android: базовий огляд свайпом по екрану
    if (GetTouchPointCount() > 0) {
        Vector2 drag = GetGestureDragVector();
        yaw_ -= drag.x * 0.02f;
        pitch_ -= drag.y * 0.02f;
    }
#endif

    pitch_ = std::clamp(pitch_, -1.45f, 1.45f);

    Vector3 forward = {
        std::sin(yaw_) * std::cos(pitch_),
        std::sin(pitch_),
        -std::cos(yaw_) * std::cos(pitch_)
    };

    Vector3 flatForward = { std::sin(yaw_), 0.0f, -std::cos(yaw_) };
    Vector3 right = { std::cos(yaw_), 0.0f, std::sin(yaw_) };

    float moveSpeed = speed_ * (IsKeyDown(KEY_LEFT_SHIFT) ? 1.8f : 1.0f);
    if (IsKeyDown(KEY_W)) {
        camera_.position.x += flatForward.x * moveSpeed * dt;
        camera_.position.z += flatForward.z * moveSpeed * dt;
    }
    if (IsKeyDown(KEY_S)) {
        camera_.position.x -= flatForward.x * moveSpeed * dt;
        camera_.position.z -= flatForward.z * moveSpeed * dt;
    }
    if (IsKeyDown(KEY_D)) {
        camera_.position.x += right.x * moveSpeed * dt;
        camera_.position.z += right.z * moveSpeed * dt;
    }
    if (IsKeyDown(KEY_A)) {
        camera_.position.x -= right.x * moveSpeed * dt;
        camera_.position.z -= right.z * moveSpeed * dt;
    }

    float groundY = terrain.GetHeightAt(camera_.position.x, camera_.position.z);
    camera_.position.y = groundY + 1.75f;

    camera_.target = {
        camera_.position.x + forward.x,
        camera_.position.y + forward.y,
        camera_.position.z + forward.z
    };
}

} // namespace lf::gameplay
