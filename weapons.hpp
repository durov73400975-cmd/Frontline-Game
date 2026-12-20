#pragma once

#include <string>
#include <vector>

#include "bots.hpp"
#include "raylib.h"
#include "terrain.hpp"

namespace lf::gameplay {

enum class FireMode { Semi = 0, Burst = 1, Auto = 2 };

enum class HitZone {
    None,
    Legs,
    Torso,
    Head
};

struct WeaponDef {
    const char* id = "";
    const char* name = "";
    float damage = 28.0f;
    float fireRate = 9.0f;
    float muzzleSpeed = 180.0f;
    float spread = 0.015f;
    float adsSpread = 0.003f;
    float recoilPitch = 0.018f;
    float recoilYaw = 0.008f;
    float reloadTime = 2.0f;
    int magSize = 30;
    int maxReserve = 90;
    int pellets = 1;
    bool fullAuto = true;
    bool isExplosive = false;
    float blastRadius = 0.0f;
    Color bodyColor{};
    Vector3 viewScale{0.08f, 0.11f, 0.52f};
    float drag = 0.001f;       // Етап 9: опір повітря, dv/dt = -drag * v^2 (1/м)
    float defaultZero = 100.0f; // дистанція пристрілки за замовчуванням, м
    float heatPerShot = 0.03f;  // Етап 10: нагрів за постріл (1.0 = перегрів)
    int modeMask = 1;           // доступні режими: 1=Semi, 2=Burst, 4=Auto
};

struct WeaponSlot {
    const WeaponDef* def = nullptr;
    int ammoInMag = 0;
    int ammoReserve = 0;
    float zeroRange = 100.0f;  // пристрілка прицілу, м
    FireMode mode = FireMode::Semi;
    float heat = 0.0f;
    bool jammed = false;
};

struct Projectile {
    Vector3 pos{};
    Vector3 prevPos{};
    Vector3 vel{};
    float damage = 25.0f;
    float life = 0.0f;
    bool explosive = false;
    float blastRadius = 0.0f;
    bool active = false;
    float muzzleSpeed = 1.0f;  // Етап 9: початкова швидкість (для втрати енергії)
    float drag = 0.0f;
    float travel = 0.0f;       // пройдена дистанція, м
    int penetrations = 0;
    int ignoreBox = -1;        // коробка, яку куля щойно пробила
};

struct ExplosionFx {
    Vector3 pos{};
    float radius = 5.0f;
    float timer = 0.0f;
    float maxTime = 0.45f;
};

struct TargetDummy {
    Vector3 pos{};
    float hp = 100.0f;
    float maxHp = 100.0f;
    float hitFlash = 0.0f;
    float respawnTimer = 0.0f;
    float fallAngle = 0.0f;
    bool alive = true;
};

struct HitFeedback {
    float timer = 0.0f;
    bool headshot = false;
    bool killed = false;
    float lastDamage = 0.0f;
};

class WeaponSystem {
public:
    WeaponSystem();

    void ResetTargetsAndAmmo(const lf::world::Terrain& terrain);
    void RefillAmmo();
    void Update(float dt,
                lf::world::Terrain& terrain,
                BotSystem& bots,
                Player& player,
                Vector3 muzzlePos,
                Vector3 aimDir,
                bool fireHeld,
                bool firePressed,
                bool aiming,
                bool crouching,
                bool prone,
                bool reloadPressed,
                bool allowInput,
                float& outRecoilPitch,
                float& outRecoilYaw);

    void SwitchTo(int index);
    void CycleWeapon(int delta);
    void CycleFireMode();      // Етап 10: X
    FireMode GetFireMode() const { return slots_[currentIndex_].mode; }
    float GetHeat() const { return slots_[currentIndex_].heat; }
    bool IsJammed() const { return slots_[currentIndex_].jammed; }
    bool IsClearingJam() const { return jamClearTimer_ > 0.0f; }
    bool ConsumeJamEvent() { bool v = jamEvent_; jamEvent_ = false; return v; }
    void AdjustZero(int dir);  // Етап 9: [ / ] змінюють пристрілку
    float GetZeroRange() const { return slots_[currentIndex_].zeroRange; }
    float GetLastHitDistance() const { return lastHitDistance_; }

    int GetCurrentIndex() const { return currentIndex_; }
    const WeaponSlot& GetCurrentSlot() const { return slots_[currentIndex_]; }
    int GetWeaponCount() const { return static_cast<int>(slots_.size()); }
    const WeaponSlot& GetSlot(int i) const { return slots_[i]; }

    bool IsReloading() const { return reloadTimer_ > 0.0f; }
    float GetReloadProgress() const;
    float GetMuzzleFlash() const { return muzzleFlashTimer_; }
    float GetRecoilKick() const { return recoilKick_; }
    int GetHits() const { return totalHits_; }
    int GetKills() const { return totalKills_; }
    const HitFeedback& GetHitFeedback() const { return hitFeedback_; }
    bool ConsumeShotEvent() { bool v = shotEvent_; shotEvent_ = false; return v; }
    bool ConsumeReloadEvent() { bool v = reloadEvent_; reloadEvent_ = false; return v; }
    bool ConsumeHitEvent(bool& outHeadshot) { bool v = hitEvent_; outHeadshot = hitEventHead_; hitEvent_ = false; return v; }

    const std::vector<Projectile>& GetProjectiles() const { return projectiles_; }
    const std::vector<TargetDummy>& GetTargets() const { return targets_; }
    const std::vector<ExplosionFx>& GetExplosions() const { return explosions_; }

private:
    void InitCatalog();
    void FireOne(Vector3 muzzlePos, Vector3 aimDir, float spread, float& outRecoilPitch, float& outRecoilYaw);
    HitZone RaycastHuman(Vector3 a, Vector3 b, Vector3 footPos, Vector3& outHit) const;
    bool SegmentHitsBox(Vector3 a, Vector3 b, Vector3 center, Vector3 size) const;
    void ApplyExplosion(Vector3 center, float radius, float baseDamage, lf::world::Terrain& terrain, BotSystem& bots, Player& player);
    void RegisterDummyHit(TargetDummy& t, float dmg, HitZone zone, Player& player);
    void RegisterBotHit(Bot& b, float dmg, HitZone zone, BotSystem& bots, Player& player);

    std::vector<WeaponDef> catalog_;
    std::vector<WeaponSlot> slots_;
    int currentIndex_ = 0;

    float fireCooldown_ = 0.0f;
    float reloadTimer_ = 0.0f;
    float muzzleFlashTimer_ = 0.0f;
    float recoilKick_ = 0.0f;

    std::vector<Projectile> projectiles_;
    std::vector<TargetDummy> targets_;
    std::vector<ExplosionFx> explosions_;

    HitFeedback hitFeedback_{};
    bool shotEvent_ = false;
    bool reloadEvent_ = false;
    bool hitEvent_ = false;
    bool hitEventHead_ = false;
    float lastHitDistance_ = 0.0f;
    float jamClearTimer_ = 0.0f;
    int burstLeft_ = 0;
    bool jamEvent_ = false;
    int totalHits_ = 0;
    int totalKills_ = 0;
};

} // namespace lf::gameplay
