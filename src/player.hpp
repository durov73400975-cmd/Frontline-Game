#pragma once

#include <algorithm>
#include "raylib.h"
#include "character.hpp"
#include "terrain.hpp"

namespace lf::gameplay {

enum class Stance {
    Standing,
    Crouching,
    Prone
};

// Частина тіла, у яку влучила куля (для медичної системи)
enum class BodyPart {
    Head,
    Torso,
    Arms,
    Legs
};

// Що гравець зараз застосовує на собі
enum class Treatment {
    None,
    Bandage,
    Morphine
};

class Player {
public:
    Player();

    void Respawn(const lf::world::Terrain& terrain);
    void Update(float dt, const lf::world::Terrain& terrain, float sensitivity);
    void ApplyRecoil(float pitchKick, float yawKick);
    void TakeDamage(float amount, BodyPart part = BodyPart::Torso);
    void TakeFallDamage(float amount);
    void Heal(float amount);
    void SetPosition(Vector3 pos) { feetPos_ = pos; }
    void SetCursorLocked(bool locked);
    void AddCredits(int amount) { credits_ += amount; }
    void SetCredits(int amount) { credits_ = amount < 0 ? 0 : amount; }
    bool SpendCredits(int amount);

    // Етап 8: медична система (кровотеча, бинти, морфін, поранення ніг)
    void StartTreatment(Treatment t);
    void CancelTreatment();
    bool BuyMedicalSupplies();

    // Етап 10: придушення вогнем, хитання зброї, затримка дихання
    void AddSuppression(float amount) { suppression_ = std::min(1.0f, suppression_ + amount); }
    float GetSuppression() const { return suppression_; }
    float GetBreath() const { return breath_; }
    bool IsHoldingBreath() const { return holdingBreath_; }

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

    float GetBleedRate() const { return bleedRate_; }
    bool IsBleeding() const { return bleedRate_ > 0.01f; }
    bool HasLegWound() const { return legWound_; }
    bool IsLimping() const { return legWound_ && morphineTimer_ <= 0.0f; }
    float GetMorphineTimer() const { return morphineTimer_; }
    int GetBandages() const { return bandages_; }
    int GetMorphine() const { return morphine_; }
    bool IsTreating() const { return treatment_ != Treatment::None; }
    Treatment GetTreatment() const { return treatment_; }
    float GetTreatProgress() const { return treatDuration_ > 0.0f ? 1.0f - treatTimer_ / treatDuration_ : 0.0f; }

    // Реалістичний рух, скелетні стани, взаємодія та кроки по поверхні
    void TriggerInteract(float duration = 0.9f);
    void TriggerVehicleTransition(bool entering, float duration = 0.65f);
    Vector3 GetVelocity() const { return velocity_; }
    float GetHorizontalSpeed() const;
    Vector3 GetGroundNormal() const { return groundNormal_; }
    float GetWalkPhase() const { return walkPhase_; }
    float GetCrouchBlend() const { return crouchBlend_; }
    float GetProneBlend() const { return proneBlend_; }
    lf::character::AnimState GetAnimState() const { return animState_; }
    lf::character::SpeedTier GetSpeedTier() const { return speedTier_; }
    lf::character::TerrainSurface GetSurface() const { return currentSurface_; }
    bool IsInteracting() const { return interactTimer_ > 0.0f; }
    float GetInteractProgress() const { return interactDuration_ > 0.0f ? 1.0f - interactTimer_ / interactDuration_ : 0.0f; }
    bool ConsumeFootstepEvent(int& outSurface, float& outIntensity);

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

    // Етап 8: медичний стан
    float bleedRate_ = 0.0f;      // втрата HP за секунду
    bool legWound_ = false;       // поранена нога: кульгання, немає спринту
    float morphineTimer_ = 0.0f;  // дія морфіну (прибирає кульгання)
    float sinceDamage_ = 99.0f;   // секунди без шкоди (для регенерації)
    int bandages_ = 3;
    int morphine_ = 1;
    Treatment treatment_ = Treatment::None;
    float treatTimer_ = 0.0f;
    float treatDuration_ = 0.0f;

    // Етап 10
    float suppression_ = 0.0f;
    float breath_ = 4.0f;          // секунд затримки дихання
    bool holdingBreath_ = false;
    bool breathExhausted_ = false;
    float swayTime_ = 0.0f;
    float swayYaw_ = 0.0f;
    float swayPitch_ = 0.0f;

    // Реалістична фізика руху, поверхня, фази кроків та анімації
    Vector3 velocity_{0.0f, 0.0f, 0.0f};
    Vector3 groundNormal_{0.0f, 1.0f, 0.0f};
    float walkPhase_ = 0.0f;
    float lastStepHalfCycle_ = 0.0f;
    float crouchBlend_ = 0.0f;
    float proneBlend_ = 0.0f;
    float interactTimer_ = 0.0f;
    float interactDuration_ = 0.0f;
    float vehicleAnimTimer_ = 0.0f;
    float vehicleAnimDuration_ = 0.0f;
    bool vehicleEntering_ = false;
    bool footstepPending_ = false;
    float footstepIntensity_ = 0.0f;
    lf::character::AnimState animState_ = lf::character::AnimState::Idle;
    lf::character::SpeedTier speedTier_ = lf::character::SpeedTier::Jog;
    lf::character::TerrainSurface currentSurface_ = lf::character::TerrainSurface::Dirt;
};

} // namespace lf::gameplay
