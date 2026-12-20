#include "weapons.hpp"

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
    catalog_.push_back({"ar",  "AK-74M", 29.0f, 9.5f,  210.0f, 0.017f, 0.004f, 0.018f, 0.007f, 2.1f, 30, 120, 1, true,  false, 0.0f, Color{58, 60, 62, 255},  {0.075f, 0.11f, 0.56f}});
    catalog_.push_back({"smg", "MP5",    21.0f, 13.0f, 165.0f, 0.022f, 0.006f, 0.013f, 0.009f, 1.7f, 30, 150, 1, true,  false, 0.0f, Color{48, 52, 58, 255},  {0.068f, 0.10f, 0.42f}});
    catalog_.push_back({"sg",  "M870",   16.0f, 1.4f,  135.0f, 0.058f, 0.036f, 0.048f, 0.014f, 2.5f, 8,  32,  7, false, false, 0.0f, Color{88, 62, 42, 255},  {0.085f, 0.11f, 0.62f}});
    catalog_.push_back({"dmr", "SVD",    58.0f, 3.0f,  290.0f, 0.012f, 0.0015f,0.034f, 0.008f, 2.4f, 10, 40,  1, false, false, 0.0f, Color{96, 68, 40, 255},  {0.072f, 0.11f, 0.72f}});
    catalog_.push_back({"pst", "PM",     24.0f, 5.2f,  140.0f, 0.020f, 0.007f, 0.016f, 0.006f, 1.3f, 12, 48,  1, false, false, 0.0f, Color{44, 44, 48, 255},  {0.048f, 0.085f, 0.28f}});
    catalog_.push_back({"snp", "AWM",    95.0f, 0.85f, 360.0f, 0.025f, 0.0006f,0.055f, 0.009f, 2.8f, 5,  20,  1, false, false, 0.0f, Color{62, 78, 56, 255},  {0.078f, 0.12f, 0.78f}});
    catalog_.push_back({"rpg", "RPG-7",  135.0f,0.65f, 62.0f,  0.010f, 0.004f, 0.060f, 0.012f, 3.0f, 1,  4,   1, false, true,  7.5f, Color{72, 78, 52, 255},  {0.10f, 0.13f, 0.86f}});

    // Етап 9: опір повітря та пристрілка (drag у 1/м, zero у м)
    struct Ballistics { const char* id; float drag; float zero; float heat; int modes; };
    const Ballistics table[] = {
        {"ar", 0.0012f, 100.0f, 0.028f, 7}, {"smg", 0.0025f, 50.0f, 0.030f, 5}, {"sg", 0.0040f, 40.0f, 0.050f, 1},
        {"dmr", 0.0008f, 300.0f, 0.060f, 1}, {"pst", 0.0030f, 25.0f, 0.020f, 1}, {"snp", 0.0005f, 300.0f, 0.120f, 1},
        {"rpg", 0.0000f, 50.0f, 0.0f, 1},
    };
    for (auto& def : catalog_) {
        for (const auto& b : table) {
            if (TextIsEqual(def.id, b.id)) {
                def.drag = b.drag; def.defaultZero = b.zero; def.heatPerShot = b.heat; def.modeMask = b.modes;
            }
        }
    }

    slots_.clear();
    for (const auto& def : catalog_) {
        WeaponSlot s{&def, def.magSize, def.maxReserve, def.defaultZero};
        s.mode = def.fullAuto ? FireMode::Auto : FireMode::Semi;
        slots_.push_back(s);
    }
}

void WeaponSystem::CycleFireMode() {
    auto& slot = slots_[currentIndex_];
    int cur = static_cast<int>(slot.mode);
    for (int i = 1; i <= 3; ++i) {
        int next = (cur + i) % 3;
        if (slot.def->modeMask & (1 << next)) { slot.mode = static_cast<FireMode>(next); break; }
    }
    burstLeft_ = 0;
}

void WeaponSystem::AdjustZero(int dir) {
    static const float steps[] = {25, 50, 100, 150, 200, 300, 400, 500, 600};
    constexpr int n = sizeof(steps) / sizeof(steps[0]);
    auto& slot = slots_[currentIndex_];
    int idx = 0;
    for (int i = 0; i < n; ++i) if (steps[i] <= slot.zeroRange + 0.5f) idx = i;
    idx = std::clamp(idx + dir, 0, n - 1);
    slot.zeroRange = steps[idx];
}

void WeaponSystem::RefillAmmo() {
    for (auto& slot : slots_) {
        slot.ammoInMag = slot.def->magSize;
        slot.ammoReserve = slot.def->maxReserve;
    }
    reloadTimer_ = 0.0f;
}

void WeaponSystem::ResetTargetsAndAmmo(const lf::world::Terrain& terrain) {
    RefillAmmo();
    fireCooldown_ = 0.0f;
    projectiles_.clear();
    explosions_.clear();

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
    jamClearTimer_ = 0.0f;
    burstLeft_ = 0;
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
                          float& outRecoilYaw) {
    outRecoilPitch = 0.0f;
    outRecoilYaw = 0.0f;

    fireCooldown_ = std::max(0.0f, fireCooldown_ - dt);
    muzzleFlashTimer_ = std::max(0.0f, muzzleFlashTimer_ - dt);
    recoilKick_ = std::max(0.0f, recoilKick_ - dt * 7.5f);
    hitFeedback_.timer = std::max(0.0f, hitFeedback_.timer - dt);

    auto& slot = slots_[currentIndex_];
    const auto* def = slot.def;

    // Етап 10: охолодження стволів і усунення заклинювання
    for (auto& s : slots_) s.heat = std::max(0.0f, s.heat - 0.10f * dt);
    if (allowInput && reloadPressed && slot.jammed && jamClearTimer_ <= 0.0f && reloadTimer_ <= 0.0f) {
        jamClearTimer_ = 1.6f;
        reloadEvent_ = true;
        reloadPressed = false;
    }
    if (jamClearTimer_ > 0.0f) {
        jamClearTimer_ -= dt;
        if (jamClearTimer_ <= 0.0f) {
            jamClearTimer_ = 0.0f;
            slot.jammed = false;
            slot.heat *= 0.6f;
        }
    }

    if (allowInput && reloadPressed && reloadTimer_ <= 0.0f && !slot.jammed &&
        slot.ammoInMag < def->magSize && slot.ammoReserve > 0) {
        reloadTimer_ = def->reloadTime;
        reloadEvent_ = true;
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

    bool wantsFire = (slot.mode == FireMode::Auto) ? fireHeld : firePressed;
    if (slot.mode == FireMode::Burst) {
        if (firePressed && burstLeft_ == 0 && fireCooldown_ <= 0.0f) burstLeft_ = 3;
        wantsFire = burstLeft_ > 0;
    } else {
        burstLeft_ = 0;
    }
    if (allowInput && wantsFire && !slot.jammed && jamClearTimer_ <= 0.0f &&
        reloadTimer_ <= 0.0f && fireCooldown_ <= 0.0f) {
        if (slot.ammoInMag > 0) {
            float spread = aiming ? def->adsSpread : def->spread;
            if (prone) spread *= 0.6f;
            else if (crouching) spread *= 0.8f;

            FireOne(muzzlePos, aimDir, spread, outRecoilPitch, outRecoilYaw);
            slot.ammoInMag--;
            fireCooldown_ = 1.0f / def->fireRate;
            muzzleFlashTimer_ = 0.055f;
            recoilKick_ = 1.0f;
            shotEvent_ = true;
            if (burstLeft_ > 0) burstLeft_--;

            // Етап 10: нагрів і шанс заклинювання (росте після 60% нагріву)
            if (def->heatPerShot > 0.0f) {
                slot.heat = std::min(1.2f, slot.heat + def->heatPerShot);
                float jamChance = 0.0015f + std::max(0.0f, slot.heat - 0.6f) * 0.25f;
                if (static_cast<float>(GetRandomValue(0, 9999)) / 10000.0f < jamChance) {
                    slot.jammed = true;
                    burstLeft_ = 0;
                    jamEvent_ = true;
                }
            }
        } else if (slot.ammoReserve > 0) {
            reloadTimer_ = def->reloadTime;
            burstLeft_ = 0;
        }
    }

    bool dummiesActive = (bots.GetMode() == GameMode::Train);

    for (auto& p : projectiles_) {
        if (!p.active) continue;

        p.prevPos = p.pos;
        p.vel.y -= kBallisticGravity * dt;
        if (p.drag > 0.0f) {
            // Етап 9: квадратичний опір повітря (інтегрується точно: v' = v / (1 + k*v*dt))
            float speed = Vector3Length(p.vel);
            p.vel = Vector3Scale(p.vel, 1.0f / (1.0f + p.drag * speed * dt));
        }
        Vector3 step = Vector3Scale(p.vel, dt);
        p.pos = Vector3Add(p.pos, step);
        p.travel += Vector3Length(step);
        p.life += dt;

        // Втрата енергії зі швидкістю: шкода ~ (v / v0)^2, не менше 30%
        float speedNow = Vector3Length(p.vel);
        float ratio = speedNow / std::max(1.0f, p.muzzleSpeed);
        float energy = p.explosive ? 1.0f : std::clamp(ratio * ratio, 0.3f, 1.0f);
        float dmgNow = p.damage * energy;

        if (p.life > 4.5f) {
            p.active = false;
            continue;
        }

        bool impacted = false;
        Vector3 impactPos = p.pos;

        // 1. Влучання в мішені (режим TRAIN)
        if (dummiesActive) {
            for (auto& t : targets_) {
                if (!t.alive) continue;
                Vector3 hitPos{};
                HitZone zone = RaycastHuman(p.prevPos, p.pos, t.pos, hitPos);
                if (zone != HitZone::None) {
                    impacted = true;
                    impactPos = hitPos;
                    if (p.explosive) {
                        ApplyExplosion(impactPos, p.blastRadius, p.damage, terrain, bots, player);
                    } else {
                        float mult = (zone == HitZone::Head) ? 2.2f : ((zone == HitZone::Legs) ? 0.7f : 1.0f);
                        lastHitDistance_ = p.travel;
                        RegisterDummyHit(t, dmgNow * mult, zone, player);
                    }
                    break;
                }
            }
        }

        // 2. Влучання у ворожих ботів
        if (!impacted && !dummiesActive) {
            for (auto& b : bots.GetBots()) {
                if (!b.alive || b.team == Team::Ally) continue;
                Vector3 hitPos{};
                HitZone zone = RaycastHuman(p.prevPos, p.pos, b.pos, hitPos);
                if (zone != HitZone::None) {
                    impacted = true;
                    impactPos = hitPos;
                    if (p.explosive) {
                        ApplyExplosion(impactPos, p.blastRadius, p.damage, terrain, bots, player);
                    } else {
                        float mult = (zone == HitZone::Head) ? 2.2f : ((zone == HitZone::Legs) ? 0.7f : 1.0f);
                        lastHitDistance_ = p.travel;
                        RegisterBotHit(b, dmgNow * mult, zone, bots, player);
                    }
                    break;
                }
            }
        }

        // 3. Влучання в землю
        if (!impacted) {
            float gy = terrain.GetHeightAt(p.pos.x, p.pos.z);
            if (p.pos.y <= gy) {
                impacted = true;
                impactPos = { p.pos.x, gy, p.pos.z };
                if (p.explosive) {
                    ApplyExplosion(impactPos, p.blastRadius, p.damage, terrain, bots, player);
                }
            }
        }

        // 4. Влучання в будинки / укриття (з руйнуванням)
        if (!impacted) {
            const auto& boxes = terrain.GetBoxes();
            for (size_t bi = 0; bi < boxes.size(); ++bi) {
                const auto& box = boxes[bi];
                if (box.destroyed || box.decor) continue;
                if (std::fabs(p.pos.x - box.center.x) > box.size.x * 0.5f + 8.0f ||
                    std::fabs(p.pos.z - box.center.z) > box.size.z * 0.5f + 8.0f) continue;
                if (static_cast<int>(bi) == p.ignoreBox) {
                    if (SegmentHitsBox(p.prevPos, p.pos, box.center, box.size)) continue;
                    p.ignoreBox = -1;
                }
                if (SegmentHitsBox(p.prevPos, p.pos, box.center, box.size)) {
                    impactPos = p.prevPos;
                    // Етап 9: пробиття тонких руйнівних стін, якщо вистачає енергії
                    if (!p.explosive && box.destructible && dmgNow >= 25.0f && p.penetrations < 2) {
                        terrain.DamageBox(bi, dmgNow * 0.65f, impactPos);
                        p.damage *= 0.55f;
                        p.vel = Vector3Scale(p.vel, 0.75f);
                        p.penetrations++;
                        p.ignoreBox = static_cast<int>(bi);
                        break;
                    }
                    impacted = true;
                    if (p.explosive) {
                        ApplyExplosion(impactPos, p.blastRadius, p.damage, terrain, bots, player);
                    } else if (box.destructible) {
                        terrain.DamageBox(bi, dmgNow * 0.65f, impactPos);
                    }
                    break;
                }
            }
        }

        if (impacted) p.active = false;
    }

    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
                       [](const Projectile& p) { return !p.active; }),
        projectiles_.end());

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

    for (auto& fx : explosions_) fx.timer += dt;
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

    // Етап 9: кут піднесення, щоб куля перетинала лінію прицілювання на дистанції пристрілки
    float zero = slots_[currentIndex_].zeroRange;
    float v0 = def->muzzleSpeed;
    float tZero = (def->drag > 1e-7f) ? (std::exp(def->drag * zero) - 1.0f) / (def->drag * v0) : zero / v0;
    float elevation = 0.5f * kBallisticGravity * tZero * tZero / std::max(1.0f, zero);

    for (int i = 0; i < def->pellets; ++i) {
        float sx = RandSigned() * spread;
        float sy = RandSigned() * spread;
        Vector3 dir = Vector3Normalize(Vector3Add(Vector3Add(fwd, Vector3Scale(up, elevation)),
                                                  Vector3Add(Vector3Scale(right, sx), Vector3Scale(up, sy))));

        Projectile p;
        p.pos = muzzlePos;
        p.prevPos = muzzlePos;
        p.vel = Vector3Scale(dir, def->muzzleSpeed);
        p.damage = def->damage;
        p.explosive = def->isExplosive;
        p.blastRadius = def->blastRadius;
        p.muzzleSpeed = def->muzzleSpeed;
        p.drag = def->drag;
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
        if (std::fabs(dir) < 1e-6f) return start >= lo && start <= hi;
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

HitZone WeaponSystem::RaycastHuman(Vector3 a, Vector3 b, Vector3 footPos, Vector3& outHit) const {
    if (SegmentHitsBox(a, b, {footPos.x, footPos.y + 1.68f, footPos.z}, {0.42f, 0.40f, 0.42f})) {
        outHit = {footPos.x, footPos.y + 1.68f, footPos.z};
        return HitZone::Head;
    }
    if (SegmentHitsBox(a, b, {footPos.x, footPos.y + 1.10f, footPos.z}, {0.68f, 0.76f, 0.44f})) {
        outHit = {footPos.x, footPos.y + 1.10f, footPos.z};
        return HitZone::Torso;
    }
    if (SegmentHitsBox(a, b, {footPos.x, footPos.y + 0.36f, footPos.z}, {0.58f, 0.72f, 0.40f})) {
        outHit = {footPos.x, footPos.y + 0.36f, footPos.z};
        return HitZone::Legs;
    }
    return HitZone::None;
}

void WeaponSystem::ApplyExplosion(Vector3 center, float radius, float baseDamage,
                                  lf::world::Terrain& terrain, BotSystem& bots, Player& player) {
    explosions_.push_back({center, radius, 0.0f, 0.45f});
    terrain.ApplyBlastDamage(center, radius, baseDamage);
    if (bots.GetMode() == GameMode::Train) {
        for (auto& t : targets_) {
            if (!t.alive) continue;
            float dist = Vector3Distance(center, {t.pos.x, t.pos.y + 1.0f, t.pos.z});
            if (dist <= radius) {
                RegisterDummyHit(t, baseDamage * (1.0f - (dist / radius) * 0.75f), HitZone::Torso, player);
            }
        }
    } else {
        for (auto& b : bots.GetBots()) {
            if (!b.alive || b.team == Team::Ally) continue;
            float dist = Vector3Distance(center, {b.pos.x, b.pos.y + 1.0f, b.pos.z});
            if (dist <= radius) {
                RegisterBotHit(b, baseDamage * (1.0f - (dist / radius) * 0.75f), HitZone::Torso, bots, player);
            }
        }
    }
}

void WeaponSystem::RegisterDummyHit(TargetDummy& t, float dmg, HitZone zone, Player& player) {
    t.hp -= dmg;
    t.hitFlash = 0.2f;
    totalHits_++;
    player.AddCredits(10);

    hitFeedback_.timer = 0.28f;
    hitFeedback_.headshot = (zone == HitZone::Head);
    hitEvent_ = true;
    hitEventHead_ = (zone == HitZone::Head);
    hitFeedback_.lastDamage = dmg;
    hitFeedback_.killed = false;

    if (t.hp <= 0.0f) {
        t.hp = 0.0f;
        t.alive = false;
        t.respawnTimer = 3.5f;
        hitFeedback_.killed = true;
        totalKills_++;
        player.AddCredits(zone == HitZone::Head ? 80 : 50);
    }
}

void WeaponSystem::RegisterBotHit(Bot& b, float dmg, HitZone zone, BotSystem& bots, Player& player) {
    bool wasAlive = b.alive;
    bots.OnBotDamagedByPlayer(b, dmg);
    totalHits_++;
    player.AddCredits(15);

    hitFeedback_.timer = 0.28f;
    hitFeedback_.headshot = (zone == HitZone::Head);
    hitEvent_ = true;
    hitEventHead_ = (zone == HitZone::Head);
    hitFeedback_.lastDamage = dmg;
    hitFeedback_.killed = wasAlive && !b.alive;

    if (hitFeedback_.killed) {
        totalKills_++;
        player.AddCredits(zone == HitZone::Head ? 180 : 120);
    }
}

} // namespace lf::gameplay
