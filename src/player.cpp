#include "touch.hpp"
#include "player.hpp"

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

    bleedRate_ = 0.0f;
    legWound_ = false;
    morphineTimer_ = 0.0f;
    sinceDamage_ = 99.0f;
    bandages_ = 3;
    morphine_ = 1;
    treatment_ = Treatment::None;
    treatTimer_ = 0.0f;
    treatDuration_ = 0.0f;
    suppression_ = 0.0f;
    breath_ = 4.0f;
    holdingBreath_ = false;
    breathExhausted_ = false;
}

void Player::ApplyRecoil(float pitchKick, float yawKick) {
    pitch_ = std::clamp(pitch_ + pitchKick, -1.45f, 1.45f);
    yaw_ += yawKick;
}

void Player::TakeDamage(float amount, BodyPart part) {
    if (IsDead() || amount <= 0.0f) return;
    health_ = std::max(0.0f, health_ - amount);
    damageFlash_ = 0.35f;
    sinceDamage_ = 0.0f;

    // Кровотеча: шанс залежить від частини тіла, інтенсивність — від шкоди
    if (amount >= 8.0f && health_ > 0.0f) {
        float chance = 0.5f;
        if (part == BodyPart::Torso) chance = 0.55f;
        else if (part == BodyPart::Legs) chance = 0.5f;
        else if (part == BodyPart::Arms) chance = 0.4f;
        else if (part == BodyPart::Head) chance = 0.7f;
        if (static_cast<float>(GetRandomValue(0, 999)) / 1000.0f < chance) {
            bleedRate_ = std::min(6.0f, bleedRate_ + 0.8f + amount * 0.04f);
        }
        if (part == BodyPart::Legs) legWound_ = true;
    }

    if (health_ <= 0.0f) {
        deaths_++;
        treatment_ = Treatment::None;
    }
}

void Player::TakeFallDamage(float amount) {
    if (IsDead() || amount <= 0.0f) return;
    health_ = std::max(0.0f, health_ - amount);
    damageFlash_ = 0.35f;
    sinceDamage_ = 0.0f;
    if (amount >= 15.0f) legWound_ = true;  // тяжке приземлення = травма ноги
    if (health_ <= 0.0f) deaths_++;
}

void Player::StartTreatment(Treatment t) {
    if (IsDead() || t == Treatment::None) return;
    if (treatment_ == t) {          // повторне натискання скасовує
        CancelTreatment();
        return;
    }
    if (t == Treatment::Bandage) {
        if (bandages_ <= 0 || !IsBleeding()) return;
        treatment_ = t;
        treatDuration_ = 4.0f;
    } else {
        if (morphine_ <= 0 || !legWound_ || morphineTimer_ > 0.0f) return;
        treatment_ = t;
        treatDuration_ = 2.0f;
    }
    treatTimer_ = treatDuration_;
}

void Player::CancelTreatment() {
    treatment_ = Treatment::None;
    treatTimer_ = 0.0f;
    treatDuration_ = 0.0f;
}

bool Player::BuyMedicalSupplies() {
    if (IsDead() || (bandages_ >= 6 && morphine_ >= 3)) return false;
    if (!SpendCredits(60)) return false;
    bandages_ = std::min(6, bandages_ + 2);
    morphine_ = std::min(3, morphine_ + 1);
    return true;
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

    if (lf::touch::KeyPressed(KEY_R) && IsDead()) {
        Respawn(terrain);
    }

#if !defined(PLATFORM_ANDROID)
    if (lf::touch::KeyPressed(KEY_TAB) || lf::touch::KeyPressed(KEY_L)) {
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
    if (!IsDead()) {
        Vector2 drag = lf::touch::Look();
        yaw_ += drag.x * 3.5f;
        pitch_ -= drag.y * 3.5f;
    }
#endif

    pitch_ = std::clamp(pitch_, -1.45f, 1.45f);

    // --- Етап 8: кровотеча, регенерація, лікування ---
    if (!IsDead()) {
        sinceDamage_ += dt;
        if (bleedRate_ > 0.0f) {
            health_ = std::max(0.0f, health_ - bleedRate_ * dt);
            if (health_ <= 0.0f) {
                deaths_++;
                treatment_ = Treatment::None;
            }
        } else if (sinceDamage_ > 8.0f && health_ < maxHealth_) {
            health_ = std::min(maxHealth_, health_ + 0.5f * dt);  // повільне відновлення
        }
        morphineTimer_ = std::max(0.0f, morphineTimer_ - dt);

        if (lf::touch::KeyPressed(KEY_H)) StartTreatment(Treatment::Bandage);
        if (lf::touch::KeyPressed(KEY_J)) StartTreatment(Treatment::Morphine);

        if (treatment_ != Treatment::None) {
            treatTimer_ -= dt;
            if (treatTimer_ <= 0.0f) {
                if (treatment_ == Treatment::Bandage) {
                    bandages_--;
                    bleedRate_ = 0.0f;
                    sinceDamage_ = 0.0f;
                } else {
                    morphine_--;
                    morphineTimer_ = 60.0f;
                }
                CancelTreatment();
            }
        }
    }

    if (lf::touch::KeyPressed(KEY_V)) {
        thirdPerson_ = !thirdPerson_;
    }

    aiming_ = !IsDead() && (lf::touch::MouseDown(MOUSE_BUTTON_RIGHT) || lf::touch::KeyDown(KEY_Q));

    if (!IsDead()) {
        if (lf::touch::KeyPressed(KEY_C)) {
            stance_ = (stance_ == Stance::Crouching) ? Stance::Standing : Stance::Crouching;
        }
        if (lf::touch::KeyPressed(KEY_Z)) {
            stance_ = (stance_ == Stance::Prone) ? Stance::Standing : Stance::Prone;
        }
    }

    float moveForward = 0.0f;
    float moveRight = 0.0f;
    if (!IsDead()) {
        if (lf::touch::KeyDown(KEY_W)) moveForward += 1.0f;
        if (lf::touch::KeyDown(KEY_S)) moveForward -= 1.0f;
        if (lf::touch::KeyDown(KEY_D)) moveRight += 1.0f;
        if (lf::touch::KeyDown(KEY_A)) moveRight -= 1.0f;
    }

    float inputLen = std::sqrt(moveForward * moveForward + moveRight * moveRight);
    bool isMoving = inputLen > 0.01f;
    if (inputLen > 1.0f) {
        moveForward /= inputLen;
        moveRight /= inputLen;
    }

    bool wantsSprint = lf::touch::KeyDown(KEY_LEFT_SHIFT) && isMoving && !aiming_ && stance_ == Stance::Standing &&
                       !IsLimping() && !IsTreating();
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
    if (IsLimping()) baseSpeed *= 0.6f;
    if (IsTreating()) baseSpeed *= 0.5f;

    Vector3 flatForward = { std::sin(yaw_), 0.0f, -std::cos(yaw_) };
    Vector3 right = { std::cos(yaw_), 0.0f, std::sin(yaw_) };

    feetPos_.x += (flatForward.x * moveForward + right.x * moveRight) * baseSpeed * dt;
    feetPos_.z += (flatForward.z * moveForward + right.z * moveRight) * baseSpeed * dt;

    float targetEyeH = 1.75f;
    if (stance_ == Stance::Crouching) targetEyeH = 1.12f;
    else if (stance_ == Stance::Prone) targetEyeH = 0.45f;
    currentEyeHeight_ += (targetEyeH - currentEyeHeight_) * std::min(1.0f, dt * 10.0f);

    terrain.ResolveHorizontalCollision(feetPos_, 0.45f, currentEyeHeight_ + 0.15f);

    if (!IsDead() && grounded_ && lf::touch::KeyPressed(KEY_SPACE)) {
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
                TakeFallDamage((fallHeight - 4.5f) * 9.0f);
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

    // --- Етап 10: хитання зброї, дихання, придушення ---
    suppression_ = std::max(0.0f, suppression_ - 0.35f * dt);
    swayTime_ += dt;
    holdingBreath_ = false;
    if (aiming_ && !IsDead() && lf::touch::KeyDown(KEY_LEFT_CONTROL) && !breathExhausted_ && breath_ > 0.0f) {
        holdingBreath_ = true;
        breath_ -= dt;
        if (breath_ <= 0.0f) { breath_ = 0.0f; breathExhausted_ = true; }
    } else {
        breath_ = std::min(4.0f, breath_ + 0.8f * dt);
        if (breathExhausted_ && breath_ > 1.5f) breathExhausted_ = false;
    }

    float swayAmp = 0.0016f;
    if (stance_ == Stance::Crouching) swayAmp *= 0.7f;
    else if (stance_ == Stance::Prone) swayAmp *= 0.4f;
    swayAmp *= 1.0f + (1.0f - stamina_ / maxStamina_) * 1.8f;   // втома
    if (isMoving) swayAmp *= 1.6f;
    if (aiming_) swayAmp *= 0.6f;
    if (IsLimping()) swayAmp *= 1.3f;
    swayAmp *= 1.0f + 0.1f * bleedRate_;
    swayAmp *= 1.0f + suppression_ * 2.5f;
    if (holdingBreath_) swayAmp *= 0.15f;
    else if (breathExhausted_) swayAmp *= 1.5f;
    if (IsDead()) swayAmp = 0.0f;
    swayYaw_ = swayAmp * (std::sin(swayTime_ * 1.1f) + 0.6f * std::sin(swayTime_ * 2.3f + 1.0f));
    swayPitch_ = swayAmp * (std::sin(swayTime_ * 0.9f + 2.0f) + 0.6f * std::sin(swayTime_ * 1.9f));

    float lookYaw = yaw_ + swayYaw_;
    float lookPitch = pitch_ + swayPitch_;
    lookDir_ = {
        std::sin(lookYaw) * std::cos(lookPitch),
        std::sin(lookPitch),
        -std::cos(lookYaw) * std::cos(lookPitch)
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
