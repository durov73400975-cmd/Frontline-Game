#pragma once

#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::gameplay {

enum class Stance {
    Standing,
    Crouching,
    Prone
};

class Player {
public:
    Player();

    void Respawn(const lf::world::Terrain& terrain);
    void Update(float dt, const lf::world::Terrain& terrain, float sensitivity);
    void ApplyRecoil(float pitchKick, float yawKick);
    void TakeDamage(float amount);
    void Heal(float amount);
    void SetPosition(Vector3 pos) { feetPos_ = pos; }
    void SetCursorLocked(bool locked);
    void AddCredits(int amount) { credits_ += amount; }
    bool SpendCredits(int amount);

    const Camera3D& GetCamera() const { return camera_; }
    Vector3 GetPosition() const { return feetPos_; }
    Vector3 GetEyePosition() const { return eyePos_; }
    Vector3 GetAimDirection() const { return lookDir_; }
    float GetYaw() const { return yaw_; }
    float GetPitch() const { return pitch_; }
    float GetHealth() const { return health_; }
    float GetMaxHealth() const { return maxHealth_; }
    float GetStamina() const { return stamina_; }
    float GetMaxStamina() const { return maxStamina_; }
    float GetDamageFlash() const { return damageFlash_; }
    int GetCredits() const { return credits_; }
    int GetDeaths() const { return deaths_; }
    Stance GetStance() const { return stance_; }
    bool IsGrounded() const { return grounded_; }
    bool IsAiming() const { return aiming_; }
    bool IsThirdPerson() const { return thirdPerson_; }
    bool IsCursorLocked() const { return cursorLocked_; }
    bool IsSprinting() const { return sprinting_; }
    bool IsDead() const { return health_ <= 0.0f; }

private:
    Vector3 feetPos_{0.0f, 0.0f, 38.0f};
    Vector3 eyePos_{0.0f, 1.75f, 38.0f};
    Vector3 lookDir_{0.0f, 0.0f, -1.0f};
    float verticalVel_ = 0.0f;
    float airbornePeakY_ = 0.0f;
    bool grounded_ = true;

    Camera3D camera_{};
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float currentEyeHeight_ = 1.75f;
    float currentFov_ = 70.0f;
    float bobTimer_ = 0.0f;

    Stance stance_ = Stance::Standing;
    bool sprinting_ = false;
    bool aiming_ = false;
    bool thirdPerson_ = false;
    bool cursorLocked_ = false;

    float health_ = 100.0f;
    float maxHealth_ = 100.0f;
    float stamina_ = 100.0f;
    float maxStamina_ = 100.0f;
    float damageFlash_ = 0.0f;
    int credits_ = 250;
    int deaths_ = 0;
};

} // namespace lf::gameplay
