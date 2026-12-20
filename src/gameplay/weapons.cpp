#include "gameplay/weapons.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "raymath.h"

namespace lf::gameplay {

namespace {

constexpr float kBallisticGravity = 9.81f;

float RandSigned() {
    return (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
}

Vector3 MakeOrthonormalRight(Vector3 dir) {
    Vector3 up = (std::fabs(dir.y) > 0.92f) ? Vector3{1.0f, 0.0f, 0.0f} : Vector3{0.0f, 1.0f, 0.0f};
    return Vector3Normalize(Vector3CrossProduct(dir, up));
}

} // namespace

WeaponSystem::WeaponSystem() {
    InitCatalog();
}

void WeaponSystem::InitCatalog() {
    catalog_.clear();
    // 7 базових видів зброї (архітектурна основа для перенесення точних цифр з WEAPONS)
    catalog_.push_back({"ar",  "AK-74M", 29.0f, 9.5f,  210.0f, 0.017f, 0.004f, 0.018f, 0.007f, 2.1f, 30, 120, 1, true,  false, 0.0f, Color{58, 60, 62, 255},  {0.075f, 0.11f, 0.56f}});
    catalog_.push_back({"smg", "MP5",    21.0f, 13.0f, 165.0f, 0.022f, 0.006f, 0.013f, 0.009f, 1.7f, 30, 150, 1, true,  false, 0.0f, Color{48, 52, 58, 255},  {0.068f, 0.10f, 0.42f}});
    catalog_.push_back({"sg",  "M870",   16.0f, 1.4f,  135.0f, 0.058f, 0.036f, 0.048f, 0.014f, 2.5f, 8,  32,  7, false, false, 0.0f, Color{88, 62, 42, 255},  {0.085f, 0.11f, 0.62f}});
    catalog_.push_back({"dmr", "SVD",    58.0f, 3.0f,  290.0f, 0.012f, 0.0015f,0.034f, 0.008f, 2.4f, 10, 40,  1, false, false, 0.0f, Color{96, 68, 40, 255},  {0.072f, 0.11f, 0.72f}});
    catalog_.push_back({"pst", "PM",     24.0f, 5.2f,  140.0f, 0.020f, 0.007f, 0.016f, 0.006f, 1.3f, 12, 48,  1, false, false, 0.0f, Color{44, 44, 48, 255},  {0.048f, 0.085f, 0.28f}});
    catalog_.push_back({"snp", "AWM",    95.0f, 0.85f, 360.0f, 0.025f, 0.0006f,0.055f, 0.009f, 2.8f, 5,  20,  1, false, false, 0.0f, Color{62, 78, 56, 255},  {0.078f, 0.12f, 0.78f}});
    catalog_.push_back({"rpg", "RPG-7",  135.0f,0.65f, 62.0f,  0.010f, 0.004f, 0.060f, 0.012f, 3.0f, 1,  4,   1, false, true,  7.5f, Color{72, 78, 52, 255},  {0.10f, 0.13f, 0.86f}});

    slots_.clear();
    for (const auto& def : catalog_) {
        slots_.push_back({&def, def.magSize, def.maxReserve});
    }
}

void WeaponSystem::ResetTargetsAndAmmo(const lf::world::Terrain& terrain) {
    for (auto& slot : slots_) {
        slot.ammoInMag = slot.def->magSize;
        slot.ammoReserve = slot.def->maxReserve;
    }
    reloadTimer_ = 0.0f;
    fireCooldown_ = 0.0f;
    projectiles_.clear();
    explosions_.clear();

    // 8 тактичних мішеней на полігоні перед гравцем
    targets_.clear();
    const Vector2 coords[] = {
        { -6.0f, -12.0f },
        {  0.0f, -14.0f },
        {  6.0f, -12.0f },
        { -14.0f, -28.0f },
        {  0.0f, -34.0f },
        {  14.0f, -28.0f },
        { -8.0f, -56.0f },
        {  10.0f, -72.0f }
    };

    for (const auto& c : coords) {
        TargetDummy t;
        t.pos = { c.x, terrain.GetHeightAt(c.x, c.y), c.y };
        t.hp = t.maxHp;
        t.alive = true;
        targets_.push_back(t);
    }
}

void WeaponSystem::SwitchTo(int index) {
    if (index < 0 || index >= static_cast<int>(slots_.size()) || index == currentIndex_) {
        return;
    }
    currentIndex_ = index;
    reloadTimer_ = 0.0f;
    fireCooldown_ = 0.18f;
}

void WeaponSystem::CycleWeapon(int delta) {
    int n = static_cast<int>(slots_.size());
    int next = (currentIndex_ + delta) % n;
    if (next < 0) next += n;
    SwitchTo(next);
}

float WeaponSystem::GetReloadProgress() const {
    const auto* def = slots_[currentIndex_].def;
    if (reloadTimer_ <= 0.0f || def->reloadTime <= 0.0f) return 0.0f;
    return 1.0f - (reloadTimer_ / def->reloadTime);
}

void WeaponSystem::Update(float dt,
                          const lf::world::Terrain& terrain,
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
                          float& outRecoilYaw) {
    outRecoilPitch = 0.0f;
    outRecoilYaw = 0.0f;

    fireCooldown_ = std::max(0.0f, fireCooldown_ - dt);
    muzzleFlashTimer_ = std::max(0.0f, muzzleFlashTimer_ - dt);
    recoilKick_ = std::max(0.0f, recoilKick_ - dt * 7.5f);
    hitFeedback_.timer = std::max(0.0f, hitFeedback_.timer - dt);

    auto& slot = slots_[currentIndex_];
    const auto* def = slot.def;

    // Перезарядка
    if (allowInput && reloadPressed && reloadTimer_ <= 0.0f &&
        slot.ammoInMag < def->magSize && slot.ammoReserve > 0) {
        reloadTimer_ = def->reloadTime;
    }

    if (reloadTimer_ > 0.0f) {
        reloadTimer_ -= dt;
        if (reloadTimer_ <= 0.0f) {
            int needed = def->magSize - slot.ammoInMag;
            int take = std::min(needed, slot.ammoReserve);
            slot.ammoInMag += take;
            slot.ammoReserve -= take;
            reloadTimer_ = 0.0f;
        }
    }

    // Постріл
    bool wantsFire = def->fullAuto ? fireHeld : firePressed;
    if (allowInput && wantsFire && reloadTimer_ <= 0.0f && fireCooldown_ <= 0.0f) {
        if (slot.ammoInMag > 0) {
            float spread = aiming ? def->adsSpread : def->spread;
            if (prone) spread *= 0.6f;
            else if (crouching) spread *= 0.8f;

            FireOne(muzzlePos, aimDir, spread, outRecoilPitch, outRecoilYaw);
            slot.ammoInMag--;
            fireCooldown_ = 1.0f / def->fireRate;
            muzzleFlashTimer_ = 0.055f;
            recoilKick_ = 1.0f;
        } else if (slot.ammoReserve > 0) {
            // Авто-перезарядка при порожньому магазині
            reloadTimer_ = def->reloadTime;
        }
    }

    // Оновлення куль і ракет
    for (auto& p : projectiles_) {
        if (!p.active) continue;

        p.prevPos = p.pos;
        p.vel.y -= kBallisticGravity * dt;
        p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
        p.life += dt;

        if (p.life > 4.5f) {
            p.active = false;
            continue;
        }

        bool impacted = false;
        Vector3 impactPos = p.pos;

        // 1. Влучання в мішені
        for (auto& t : targets_) {
            if (!t.alive) continue;
            Vector3 hitPos{};
            HitZone zone = RaycastTarget(p.prevPos, p.pos, t, hitPos);
            if (zone != HitZone::None) {
                impacted = true;
                impactPos = hitPos;
                if (p.explosive) {
                    ApplyExplosion(impactPos, p.blastRadius, p.damage);
                } else {
                    float mult = 1.0f;
                    if (zone == HitZone::Head) mult = 2.2f;
                    else if (zone == HitZone::Legs) mult = 0.7f;
                    RegisterHit(t, p.damage * mult, zone);
                }
                break;
            }
        }

        // 2. Влучання в землю
        if (!impacted) {
            float gy = terrain.GetHeightAt(p.pos.x, p.pos.z);
            if (p.pos.y <= gy) {
                impacted = true;
                impactPos = { p.pos.x, gy, p.pos.z };
                if (p.explosive) {
                    ApplyExplosion(impactPos, p.blastRadius, p.damage);
                }
            }
        }

        // 3. Влучання в будинки / укриття / дерева
        if (!impacted) {
            for (const auto& box : terrain.GetBoxes()) {
                if (SegmentHitsBox(p.prevPos, p.pos, box.center, box.size)) {
                    impacted = true;
                    impactPos = p.prevPos;
                    if (p.explosive) {
                        ApplyExplosion(impactPos, p.blastRadius, p.damage);
                    }
                    break;
                }
            }
        }

        if (impacted) {
            p.active = false;
        }
    }

    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
                       [](const Projectile& p) { return !p.active; }),
        projectiles_.end());

    // Оновлення мішеней (відскок/спалахи/відновлення)
    for (auto& t : targets_) {
        t.hitFlash = std::max(0.0f, t.hitFlash - dt);
        if (!t.alive) {
            t.fallAngle = std::min(1.5f, t.fallAngle + dt * 5.0f);
            t.respawnTimer -= dt;
            if (t.respawnTimer <= 0.0f) {
                t.alive = true;
                t.hp = t.maxHp;
                t.fallAngle = 0.0f;
            }
        }
    }

    // Оновлення вибухів
    for (auto& fx : explosions_) {
        fx.timer += dt;
    }
    explosions_.erase(
        std::remove_if(explosions_.begin(), explosions_.end(),
                       [](const ExplosionFx& fx) { return fx.timer >= fx.maxTime; }),
        explosions_.end());
}

void WeaponSystem::FireOne(Vector3 muzzlePos, Vector3 aimDir, float spread,
                           float& outRecoilPitch, float& outRecoilYaw) {
    const auto* def = slots_[currentIndex_].def;
    Vector3 fwd = Vector3Normalize(aimDir);
    Vector3 right = MakeOrthonormalRight(fwd);
    Vector3 up = Vector3CrossProduct(right, fwd);

    for (int i = 0; i < def->pellets; ++i) {
        float sx = RandSigned() * spread;
        float sy = RandSigned() * spread;
        Vector3 dir = Vector3Normalize(Vector3Add(fwd, Vector3Add(Vector3Scale(right, sx), Vector3Scale(up, sy))));

        Projectile p;
        p.pos = muzzlePos;
        p.prevPos = muzzlePos;
        p.vel = Vector3Scale(dir, def->muzzleSpeed);
        p.damage = def->damage;
        p.explosive = def->isExplosive;
        p.blastRadius = def->blastRadius;
        p.active = true;
        projectiles_.push_back(p);
    }

    outRecoilPitch = def->recoilPitch;
    outRecoilYaw = RandSigned() * def->recoilYaw;
}

bool WeaponSystem::SegmentHitsBox(Vector3 a, Vector3 b, Vector3 center, Vector3 size) const {
    Vector3 minB = { center.x - size.x * 0.5f, center.y - size.y * 0.5f, center.z - size.z * 0.5f };
    Vector3 maxB = { center.x + size.x * 0.5f, center.y + size.y * 0.5f, center.z + size.z * 0.5f };

    Vector3 d = Vector3Subtract(b, a);
    float tmin = 0.0f;
    float tmax = 1.0f;

    auto slab = [&](float start, float dir, float lo, float hi) -> bool {
        if (std::fabs(dir) < 1e-6f) {
            return start >= lo && start <= hi;
        }
        float inv = 1.0f / dir;
        float t1 = (lo - start) * inv;
        float t2 = (hi - start) * inv;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        return tmin <= tmax;
    };

    return slab(a.x, d.x, minB.x, maxB.x) &&
           slab(a.y, d.y, minB.y, maxB.y) &&
           slab(a.z, d.z, minB.z, maxB.z);
}

HitZone WeaponSystem::RaycastTarget(Vector3 a, Vector3 b, const TargetDummy& t, Vector3& outHit) const {
    // Голова (y: 1.48 .. 1.88)
    if (SegmentHitsBox(a, b, {t.pos.x, t.pos.y + 1.68f, t.pos.z}, {0.38f, 0.38f, 0.38f})) {
        outHit = {t.pos.x, t.pos.y + 1.68f, t.pos.z};
        return HitZone::Head;
    }
    // Торс (y: 0.72 .. 1.48)
    if (SegmentHitsBox(a, b, {t.pos.x, t.pos.y + 1.10f, t.pos.z}, {0.66f, 0.76f, 0.42f})) {
        outHit = {t.pos.x, t.pos.y + 1.10f, t.pos.z};
        return HitZone::Torso;
    }
    // Ноги (y: 0.0 .. 0.72)
    if (SegmentHitsBox(a, b, {t.pos.x, t.pos.y + 0.36f, t.pos.z}, {0.58f, 0.72f, 0.38f})) {
        outHit = {t.pos.x, t.pos.y + 0.36f, t.pos.z};
        return HitZone::Legs;
    }
    return HitZone::None;
}

void WeaponSystem::ApplyExplosion(Vector3 center, float radius, float baseDamage) {
    explosions_.push_back({center, radius, 0.0f, 0.45f});
    for (auto& t : targets_) {
        if (!t.alive) continue;
        Vector3 tCenter = {t.pos.x, t.pos.y + 1.0f, t.pos.z};
        float dist = Vector3Distance(center, tCenter);
        if (dist <= radius) {
            float falloff = 1.0f - (dist / radius) * 0.75f;
            RegisterHit(t, baseDamage * falloff, HitZone::Torso);
        }
    }
}

void WeaponSystem::RegisterHit(TargetDummy& t, float dmg, HitZone zone) {
    t.hp -= dmg;
    t.hitFlash = 0.2f;
    totalHits_++;

    hitFeedback_.timer = 0.28f;
    hitFeedback_.headshot = (zone == HitZone::Head);
    hitFeedback_.lastDamage = dmg;
    hitFeedback_.killed = false;

    if (t.hp <= 0.0f) {
        t.hp = 0.0f;
        t.alive = false;
        t.respawnTimer = 3.5f;
        hitFeedback_.killed = true;
        totalKills_++;
    }
}

} // namespace lf::gameplay
