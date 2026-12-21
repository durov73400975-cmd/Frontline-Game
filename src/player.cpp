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
    feetPos_ = {0.0f, terrain.GetHeightAt(0.0f, 34.0f) + 0.25f, 34.0f};
    terrain.ResolveHorizontalCollision(feetPos_, 0.55f, 1.85f);
    feetPos_.y = terrain.GetHeightAt(feetPos_.x, feetPos_.z) + 0.25f;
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
    velocity_ = {0.0f, 0.0f, 0.0f};
    groundNormal_ = {0.0f, 1.0f, 0.0f};
    walkPhase_ = 0.0f;
    lastStepHalfCycle_ = 0.0f;
    crouchBlend_ = 0.0f;
    proneBlend_ = 0.0f;
    interactTimer_ = 0.0f;
    interactDuration_ = 0.0f;
    vehicleAnimTimer_ = 0.0f;
    vehicleAnimDuration_ = 0.0f;
    footstepPending_ = false;
    animState_ = lf::character::AnimState::Idle;
    speedTier_ = lf::character::SpeedTier::Jog;
}

void Player::TriggerInteract(float duration) {
    if (IsDead()) return;
    interactDuration_ = std::max(0.25f, duration);
    interactTimer_ = interactDuration_;
}

void Player::TriggerVehicleTransition(bool entering, float duration) {
    vehicleEntering_ = entering;
    vehicleAnimDuration_ = std::max(0.25f, duration);
    vehicleAnimTimer_ = vehicleAnimDuration_;
}

float Player::GetHorizontalSpeed() const {
    return std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z);
}

bool Player::ConsumeFootstepEvent(int& outSurface, float& outIntensity) {
    if (!footstepPending_) return false;
    footstepPending_ = false;
    outSurface = static_cast<int>(currentSurface_);
    outIntensity = footstepIntensity_;
    return true;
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

    // Sample terrain surface normal for realistic slope response & uphill drag
    constexpr float kNormalStep = 0.60f;
    float hC = terrain.GetHeightAt(feetPos_.x, feetPos_.z);
    float hL = terrain.GetHeightAt(feetPos_.x - kNormalStep, feetPos_.z);
    float hR = terrain.GetHeightAt(feetPos_.x + kNormalStep, feetPos_.z);
    float hD = terrain.GetHeightAt(feetPos_.x, feetPos_.z - kNormalStep);
    float hU = terrain.GetHeightAt(feetPos_.x, feetPos_.z + kNormalStep);
    groundNormal_ = lf::character::CharacterSystem::SampleNormalFromHeights(hC, hL, hR, hD, hU, kNormalStep);

    // Detect current ground surface for footstep audio & mud/water drag
    if (terrain.IsInWater(feetPos_.x, feetPos_.z)) {
        currentSurface_ = lf::character::TerrainSurface::Water;
    } else if (terrain.IsRoadAt(feetPos_.x, feetPos_.z)) {
        currentSurface_ = lf::character::TerrainSurface::Asphalt;
    } else if (groundNormal_.y < 0.88f) {
        currentSurface_ = lf::character::TerrainSurface::Rubble;
    } else {
        // Alternate gently between dirt & grass across terrain regions
        int patch = static_cast<int>(std::floor(feetPos_.x * 0.04f)) + static_cast<int>(std::floor(feetPos_.z * 0.04f));
        currentSurface_ = ((patch & 1) == 0) ? lf::character::TerrainSurface::Dirt : lf::character::TerrainSurface::Grass;
    }

    // Speed tier calculation (SlowWalk when aiming/holding Ctrl, Walk, Jog, Sprint)
    float baseSpeed = 5.6f;
    if (stance_ == Stance::Crouching) {
        baseSpeed = 3.0f;
        speedTier_ = lf::character::SpeedTier::Walk;
    } else if (stance_ == Stance::Prone) {
        baseSpeed = 1.45f;
        speedTier_ = lf::character::SpeedTier::SlowWalk;
    } else if (sprinting_) {
        baseSpeed = 9.0f;
        speedTier_ = lf::character::SpeedTier::Sprint;
    } else if (aiming_) {
        baseSpeed = 3.4f;
        speedTier_ = lf::character::SpeedTier::SlowWalk;
    } else {
        speedTier_ = lf::character::SpeedTier::Jog;
    }
    if (IsLimping()) baseSpeed *= 0.6f;
    if (IsTreating()) baseSpeed *= 0.5f;
    if (currentSurface_ == lf::character::TerrainSurface::Water) baseSpeed *= 0.72f;
    else if (currentSurface_ == lf::character::TerrainSurface::Mud) baseSpeed *= 0.78f;

    Vector3 flatForward = { std::sin(yaw_), 0.0f, -std::cos(yaw_) };
    Vector3 right = { std::cos(yaw_), 0.0f, std::sin(yaw_) };

    Vector3 desiredVel{
        (flatForward.x * moveForward + right.x * moveRight) * baseSpeed,
        0.0f,
        (flatForward.z * moveForward + right.z * moveRight) * baseSpeed
    };

    // Realistic acceleration/deceleration inertia (lower traction in water/air)
    float accelRate = grounded_ ? (isMoving ? 10.5f : 12.5f) : 2.8f;
    if (currentSurface_ == lf::character::TerrainSurface::Water) accelRate *= 0.72f;
    if (stance_ == Stance::Prone) accelRate *= 0.75f;
    float blend = std::min(1.0f, dt * accelRate);
    velocity_.x += (desiredVel.x - velocity_.x) * blend;
    velocity_.z += (desiredVel.z - velocity_.z) * blend;

    // Slight uphill speed penalty based on slope normal
    float horizSpd = GetHorizontalSpeed();
    if (horizSpd > 0.1f && groundNormal_.y < 0.96f) {
        float uphill = -(velocity_.x / horizSpd) * groundNormal_.x - (velocity_.z / horizSpd) * groundNormal_.z;
        if (uphill > 0.08f) {
            float slopeScale = std::clamp(1.0f - uphill * 0.45f, 0.55f, 1.0f);
            velocity_.x *= slopeScale;
            velocity_.z *= slopeScale;
        }
    }

    feetPos_.x += velocity_.x * dt;
    feetPos_.z += velocity_.z * dt;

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

    // Smooth stance transition blends for skeletal interpolation
    float targetCrouch = (stance_ == Stance::Crouching) ? 1.0f : 0.0f;
    float targetProne  = (stance_ == Stance::Prone) ? 1.0f : 0.0f;
    crouchBlend_ += (targetCrouch - crouchBlend_) * std::min(1.0f, dt * 8.5f);
    proneBlend_  += (targetProne  - proneBlend_)  * std::min(1.0f, dt * 6.5f);

    if (interactTimer_ > 0.0f) interactTimer_ = std::max(0.0f, interactTimer_ - dt);
    if (vehicleAnimTimer_ > 0.0f) vehicleAnimTimer_ = std::max(0.0f, vehicleAnimTimer_ - dt);

    float horizSpeedNow = GetHorizontalSpeed();
    float bobOffsetY = 0.0f;
    if (grounded_ && horizSpeedNow > 0.25f && !IsDead()) {
        float cadence = (stance_ == Stance::Prone) ? 3.8f :
                        (stance_ == Stance::Crouching ? 6.2f :
                        (sprinting_ ? 12.2f : 8.4f));
        walkPhase_ += dt * cadence * std::clamp(horizSpeedNow / std::max(1.2f, baseSpeed), 0.45f, 1.35f);
        bobTimer_ = walkPhase_;
        bobOffsetY = std::sin(walkPhase_ * 2.0f) * (sprinting_ ? 0.058f : (stance_ == Stance::Prone ? 0.015f : 0.028f));

        // Emit surface footstep events on every half-cycle crossing
        float halfCycle = std::floor(walkPhase_ / 3.14159265f);
        if (halfCycle != lastStepHalfCycle_) {
            lastStepHalfCycle_ = halfCycle;
            footstepPending_ = true;
            footstepIntensity_ = sprinting_ ? 1.15f : (stance_ == Stance::Crouching ? 0.55f : (stance_ == Stance::Prone ? 0.35f : 0.85f));
        }
    } else if (!IsDead()) {
        walkPhase_ += dt * 1.4f; // subtle idle breathing phase
        lastStepHalfCycle_ = std::floor(walkPhase_ / 3.14159265f);
    }

    // Update high-level skeletal animation state
    if (IsDead()) animState_ = lf::character::AnimState::Dead;
    else if (vehicleAnimTimer_ > 0.0f) animState_ = vehicleEntering_ ? lf::character::AnimState::VehicleEnter : lf::character::AnimState::VehicleExit;
    else if (IsTreating()) animState_ = lf::character::AnimState::Treating;
    else if (interactTimer_ > 0.0f) animState_ = lf::character::AnimState::Interact;
    else if (!grounded_) animState_ = lf::character::AnimState::Airborne;
    else if (stance_ == Stance::Prone) animState_ = (horizSpeedNow > 0.25f) ? lf::character::AnimState::ProneCrawl : lf::character::AnimState::ProneIdle;
    else if (stance_ == Stance::Crouching) animState_ = (horizSpeedNow > 0.25f) ? lf::character::AnimState::CrouchWalk : lf::character::AnimState::CrouchIdle;
    else if (sprinting_ && horizSpeedNow > 1.5f) animState_ = lf::character::AnimState::Sprint;
    else if (horizSpeedNow > 4.2f) animState_ = lf::character::AnimState::Jog;
    else if (horizSpeedNow > 0.25f) animState_ = lf::character::AnimState::Walk;
    else animState_ = lf::character::AnimState::Idle;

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
