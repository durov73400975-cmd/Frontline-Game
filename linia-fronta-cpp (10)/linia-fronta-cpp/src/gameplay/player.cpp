#include "gameplay/player.hpp"

#include <algorithm>
#include <cmath>

namespace lf::gameplay {

Player::Player() {
    camera_.up = {0.0f, 1.0f, 0.0f};
    camera_.fovy = 70.0f;
    camera_.projection = CAMERA_PERSPECTIVE;
}

void Player::Respawn(const lf::world::Terrain& terrain) {
    feetPos_ = {0.0f, terrain.GetHeightAt(0.0f, 34.0f), 34.0f};
    verticalVel_ = 0.0f;
    airbornePeakY_ = feetPos_.y;
    grounded_ = true;
    stance_ = Stance::Standing;
    health_ = maxHealth_;
    stamina_ = maxStamina_;
    yaw_ = 0.0f;
    pitch_ = 0.0f;
    currentEyeHeight_ = 1.75f;
    damageFlash_ = 0.0f;
}

void Player::ApplyRecoil(float pitchKick, float yawKick) {
    pitch_ = std::clamp(pitch_ + pitchKick, -1.45f, 1.45f);
    yaw_ += yawKick;
}

void Player::TakeDamage(float amount) {
    if (IsDead() || amount <= 0.0f) return;
    health_ = std::max(0.0f, health_ - amount);
    damageFlash_ = 0.35f;
    if (health_ <= 0.0f) {
        deaths_++;
    }
}

void Player::SetCursorLocked(bool locked) {
#if !defined(PLATFORM_ANDROID)
    cursorLocked_ = locked;
    if (cursorLocked_) DisableCursor();
    else EnableCursor();
#else
    (void)locked;
#endif
}

void Player::Heal(float amount) {
    if (IsDead() || amount <= 0.0f) return;
    health_ = std::min(maxHealth_, health_ + amount);
}

bool Player::SpendCredits(int amount) {
    if (credits_ < amount) return false;
    credits_ -= amount;
    return true;
}

void Player::Update(float dt, const lf::world::Terrain& terrain, float sensitivity) {
    dt = std::min(dt, 0.05f);

    if (IsKeyPressed(KEY_R) && IsDead()) {
        Respawn(terrain);
    }

#if !defined(PLATFORM_ANDROID)
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_L)) {
        cursorLocked_ = !cursorLocked_;
        if (cursorLocked_) DisableCursor();
        else EnableCursor();
    }

    if (cursorLocked_ && !IsDead()) {
        Vector2 delta = GetMouseDelta();
        float sensScale = aiming_ ? 0.55f : 1.0f;
        yaw_ += delta.x * sensitivity * sensScale;
        pitch_ -= delta.y * sensitivity * sensScale;
    }
#else
    if (GetTouchPointCount() > 0 && !IsDead()) {
        Vector2 drag = GetGestureDragVector();
        yaw_ += drag.x * 0.018f;
        pitch_ -= drag.y * 0.018f;
    }
#endif

    pitch_ = std::clamp(pitch_, -1.45f, 1.45f);

    if (IsKeyPressed(KEY_V)) {
        thirdPerson_ = !thirdPerson_;
    }

    aiming_ = !IsDead() && (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsKeyDown(KEY_Q));

    if (!IsDead()) {
        if (IsKeyPressed(KEY_C)) {
            stance_ = (stance_ == Stance::Crouching) ? Stance::Standing : Stance::Crouching;
        }
        if (IsKeyPressed(KEY_Z)) {
            stance_ = (stance_ == Stance::Prone) ? Stance::Standing : Stance::Prone;
        }
    }

    float moveForward = 0.0f;
    float moveRight = 0.0f;
    if (!IsDead()) {
        if (IsKeyDown(KEY_W)) moveForward += 1.0f;
        if (IsKeyDown(KEY_S)) moveForward -= 1.0f;
        if (IsKeyDown(KEY_D)) moveRight += 1.0f;
        if (IsKeyDown(KEY_A)) moveRight -= 1.0f;
    }

    float inputLen = std::sqrt(moveForward * moveForward + moveRight * moveRight);
    bool isMoving = inputLen > 0.01f;
    if (inputLen > 1.0f) {
        moveForward /= inputLen;
        moveRight /= inputLen;
    }

    bool wantsSprint = IsKeyDown(KEY_LEFT_SHIFT) && isMoving && !aiming_ && stance_ == Stance::Standing;
    if (wantsSprint && stamina_ > 1.0f) {
        sprinting_ = true;
        stamina_ = std::max(0.0f, stamina_ - 22.0f * dt);
    } else {
        sprinting_ = false;
        float regen = isMoving ? 10.0f : 19.0f;
        stamina_ = std::min(maxStamina_, stamina_ + regen * dt);
    }

    float baseSpeed = 5.8f;
    if (stance_ == Stance::Crouching) baseSpeed = 3.2f;
    else if (stance_ == Stance::Prone) baseSpeed = 1.6f;
    else if (sprinting_) baseSpeed = 9.4f;
    if (aiming_) baseSpeed *= 0.65f;

    Vector3 flatForward = { std::sin(yaw_), 0.0f, -std::cos(yaw_) };
    Vector3 right = { std::cos(yaw_), 0.0f, std::sin(yaw_) };

    feetPos_.x += (flatForward.x * moveForward + right.x * moveRight) * baseSpeed * dt;
    feetPos_.z += (flatForward.z * moveForward + right.z * moveRight) * baseSpeed * dt;

    float targetEyeH = 1.75f;
    if (stance_ == Stance::Crouching) targetEyeH = 1.12f;
    else if (stance_ == Stance::Prone) targetEyeH = 0.45f;
    currentEyeHeight_ += (targetEyeH - currentEyeHeight_) * std::min(1.0f, dt * 10.0f);

    terrain.ResolveHorizontalCollision(feetPos_, 0.45f, currentEyeHeight_ + 0.15f);

    if (!IsDead() && grounded_ && IsKeyPressed(KEY_SPACE)) {
        if (stance_ == Stance::Prone) {
            stance_ = Stance::Crouching;
        } else {
            stance_ = Stance::Standing;
            verticalVel_ = 7.4f;
            grounded_ = false;
            airbornePeakY_ = feetPos_.y;
            stamina_ = std::max(0.0f, stamina_ - 8.0f);
        }
    }

    constexpr float gravity = 19.6f;
    if (!grounded_) {
        verticalVel_ -= gravity * dt;
        feetPos_.y += verticalVel_ * dt;
        airbornePeakY_ = std::max(airbornePeakY_, feetPos_.y);
    }

    float supportY = terrain.GetSupportHeight(feetPos_.x, feetPos_.z, 0.45f, feetPos_.y);
    if (feetPos_.y <= supportY + 0.02f && verticalVel_ <= 0.0f) {
        if (!grounded_) {
            float fallHeight = airbornePeakY_ - supportY;
            if (fallHeight > 4.5f) {
                TakeDamage((fallHeight - 4.5f) * 9.0f);
            }
        }
        feetPos_.y = supportY;
        verticalVel_ = 0.0f;
        grounded_ = true;
    } else if (feetPos_.y > supportY + 0.16f) {
        if (grounded_) airbornePeakY_ = feetPos_.y;
        grounded_ = false;
    }

    damageFlash_ = std::max(0.0f, damageFlash_ - dt);

    float bobOffsetY = 0.0f;
    if (grounded_ && isMoving && !IsDead()) {
        bobTimer_ += dt * (sprinting_ ? 13.0f : 8.5f);
        bobOffsetY = std::sin(bobTimer_) * (sprinting_ ? 0.065f : 0.032f);
    }

    float targetFov = aiming_ ? 42.0f : (sprinting_ ? 76.0f : 70.0f);
    currentFov_ += (targetFov - currentFov_) * std::min(1.0f, dt * 12.0f);
    camera_.fovy = currentFov_;

    lookDir_ = {
        std::sin(yaw_) * std::cos(pitch_),
        std::sin(pitch_),
        -std::cos(yaw_) * std::cos(pitch_)
    };

    eyePos_ = { feetPos_.x, feetPos_.y + currentEyeHeight_ + bobOffsetY, feetPos_.z };

    if (thirdPerson_) {
        Vector3 camPos = {
            eyePos_.x - lookDir_.x * 4.2f + right.x * 0.65f,
            eyePos_.y - lookDir_.y * 4.2f + 0.75f,
            eyePos_.z - lookDir_.z * 4.2f + right.z * 0.65f
        };
        float camGround = terrain.GetHeightAt(camPos.x, camPos.z);
        if (camPos.y < camGround + 0.45f) camPos.y = camGround + 0.45f;
        camera_.position = camPos;
        camera_.target = { eyePos_.x + lookDir_.x * 12.0f, eyePos_.y + lookDir_.y * 12.0f, eyePos_.z + lookDir_.z * 12.0f };
    } else {
        camera_.position = eyePos_;
        camera_.target = { eyePos_.x + lookDir_.x, eyePos_.y + lookDir_.y, eyePos_.z + lookDir_.z };
    }
}

} // namespace lf::gameplay
