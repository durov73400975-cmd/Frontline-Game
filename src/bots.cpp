#include "bots.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "raymath.h"

namespace lf::gameplay {

namespace {

float Rand01() {
    return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
}

float RandRange(float lo, float hi) {
    return lo + (hi - lo) * Rand01();
}

bool SegmentHitsBoxSimple(Vector3 a, Vector3 b, Vector3 center, Vector3 size) {
    Vector3 minB = {center.x - size.x * 0.5f, center.y - size.y * 0.5f, center.z - size.z * 0.5f};
    Vector3 maxB = {center.x + size.x * 0.5f, center.y + size.y * 0.5f, center.z + size.z * 0.5f};
    Vector3 d = Vector3Subtract(b, a);
    float tmin = 0.0f;
    float tmax = 1.0f;

    auto slab = [&](float s, float dir, float lo, float hi) -> bool {
        if (std::fabs(dir) < 1e-6f) return s >= lo && s <= hi;
        float inv = 1.0f / dir;
        float t1 = (lo - s) * inv;
        float t2 = (hi - s) * inv;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        return tmin <= tmax;
    };

    return slab(a.x, d.x, minB.x, maxB.x) &&
           slab(a.y, d.y, minB.y, maxB.y) &&
           slab(a.z, d.z, minB.z, maxB.z);
}

} // namespace

const char* BotSystem::GetModeName() const {
    switch (mode_) {
        case GameMode::Train:     return "TRAIN";
        case GameMode::Skirmish8: return "8v8";
        case GameMode::Capture12: return "12v12";
        case GameMode::Survival:  return "SURV";
    }
    return "8v8";
}

void BotSystem::SetMode(GameMode mode, const lf::world::Terrain& terrain) {
    mode_ = mode;
    bots_.clear();
    bullets_.clear();
    nextBotId_ = 1;
    allyScore_ = 0;
    enemyScore_ = 0;
    wave_ = 1;
    waveBreakTimer_ = 0.0f;
    captureProgress_ = 0.0f;
    captureScoreTimer_ = 0.0f;
    capturePoint_ = {0.0f, terrain.GetHeightAt(0.0f, 0.0f), 0.0f};

    if (mode_ == GameMode::Train) {
        return;
    }

    if (mode_ == GameMode::Skirmish8) {
        for (int i = 0; i < 7; ++i) SpawnTeamBot(nextBotId_++, Team::Ally, terrain, i);
        for (int i = 0; i < 8; ++i) SpawnTeamBot(nextBotId_++, Team::Enemy, terrain, i);
    } else if (mode_ == GameMode::Capture12) {
        for (int i = 0; i < 11; ++i) SpawnTeamBot(nextBotId_++, Team::Ally, terrain, i);
        for (int i = 0; i < 12; ++i) SpawnTeamBot(nextBotId_++, Team::Enemy, terrain, i);
    } else if (mode_ == GameMode::Survival) {
        for (int i = 0; i < 3; ++i) SpawnTeamBot(nextBotId_++, Team::Ally, terrain, i);
        SpawnWave(terrain, 5);
    }
}

void BotSystem::SpawnTeamBot(int id, Team team, const lf::world::Terrain& terrain, int index) {
    Bot b;
    b.id = id;
    b.team = team;
    float spreadX = (static_cast<float>(index % 6) - 2.5f) * 10.5f + RandRange(-2.5f, 2.5f);
    float rowZ = (team == Team::Ally) ? (46.0f + (index / 6) * 10.0f) : (-54.0f - (index / 6) * 10.0f);
    b.pos = {spreadX, terrain.GetHeightAt(spreadX, rowZ), rowZ};
    b.yaw = (team == Team::Ally) ? 0.0f : 3.14159f;
    b.maxHp = (team == Team::Enemy && mode_ == GameMode::Survival) ? (85.0f + wave_ * 10.0f) : 100.0f;
    b.hp = b.maxHp;
    b.fireCooldown = RandRange(0.4f, 1.3f);
    b.strafeTimer = RandRange(0.8f, 2.4f);
    b.strafeSign = (Rand01() > 0.5f) ? 1.0f : -1.0f;
    b.alive = true;
    bots_.push_back(b);
}

void BotSystem::SpawnWave(const lf::world::Terrain& terrain, int count) {
    // Видаляємо старих мертвих ворогів
    bots_.erase(
        std::remove_if(bots_.begin(), bots_.end(),
                       [](const Bot& b) { return b.team == Team::Enemy; }),
        bots_.end());

    for (int i = 0; i < count; ++i) {
        float angle = RandRange(0.0f, 6.28318f);
        float dist = RandRange(55.0f, 92.0f);
        float x = std::cos(angle) * dist;
        float z = std::sin(angle) * dist;
        Bot b;
        b.id = nextBotId_++;
        b.team = Team::Enemy;
        b.pos = {x, terrain.GetHeightAt(x, z), z};
        b.yaw = std::atan2(-x, z);
        b.maxHp = 80.0f + static_cast<float>(wave_) * 12.0f;
        b.hp = b.maxHp;
        b.fireCooldown = RandRange(0.6f, 1.5f);
        b.strafeTimer = RandRange(1.0f, 2.5f);
        b.strafeSign = (Rand01() > 0.5f) ? 1.0f : -1.0f;
        b.alive = true;
        bots_.push_back(b);
    }
}

bool BotSystem::HasLineOfSight(const lf::world::Terrain& terrain, Vector3 a, Vector3 b) const {
    for (const auto& box : terrain.GetBoxes()) {
        if (box.isRoof || box.destroyed) continue;
        if (SegmentHitsBoxSimple(a, b, box.center, box.size)) {
            return false;
        }
    }
    return true;
}

int BotSystem::GetEnemiesAlive() const {
    int c = 0;
    for (const auto& b : bots_) {
        if (b.alive && b.team == Team::Enemy) ++c;
    }
    return c;
}

int BotSystem::GetAlliesAlive() const {
    int c = 0;
    for (const auto& b : bots_) {
        if (b.alive && b.team == Team::Ally) ++c;
    }
    return c;
}

void BotSystem::OnBotDamagedByPlayer(Bot& bot, float dmg) {
    if (!bot.alive) return;
    bot.hp -= dmg;
    bot.hitFlash = 0.2f;
    if (bot.hp <= 0.0f) {
        bot.hp = 0.0f;
        bot.alive = false;
        bot.deaths++;
        bot.respawnTimer = (mode_ == GameMode::Survival && bot.team == Team::Enemy) ? 999.0f : 4.5f;
        OnBotKilled(bot.team, true);
    }
}

void BotSystem::OnBotKilled(Team victimTeam, bool /*byPlayer*/) {
    if (victimTeam == Team::Enemy) allyScore_++;
    else enemyScore_++;
}

void BotSystem::Update(float dt, const lf::world::Terrain& terrain, Player& player) {
    dt = std::min(dt, 0.05f);

    if (mode_ == GameMode::Train) {
        return;
    }

    // Логіка хвиль у режимі Survival
    if (mode_ == GameMode::Survival) {
        if (GetEnemiesAlive() == 0) {
            waveBreakTimer_ += dt;
            if (waveBreakTimer_ > 2.8f) {
                waveBreakTimer_ = 0.0f;
                wave_++;
                player.AddCredits(250);
                player.Heal(35.0f);
                SpawnWave(terrain, 4 + wave_ * 2);
            }
        }
    }

    // Логіка точки захоплення у 12x12
    if (mode_ == GameMode::Capture12) {
        int alliesIn = 0;
        int enemiesIn = 0;
        if (!player.IsDead() && Vector3Distance(player.GetPosition(), capturePoint_) < captureRadius_) {
            alliesIn++;
        }
        for (const auto& b : bots_) {
            if (!b.alive) continue;
            if (Vector3Distance(b.pos, capturePoint_) < captureRadius_) {
                if (b.team == Team::Ally) alliesIn++;
                else enemiesIn++;
            }
        }
        float diff = static_cast<float>(alliesIn - enemiesIn);
        if (std::fabs(diff) > 0.01f) {
            captureProgress_ = std::clamp(captureProgress_ + diff * dt * 0.07f, -1.0f, 1.0f);
        }
        captureScoreTimer_ += dt;
        if (captureScoreTimer_ >= 2.0f) {
            captureScoreTimer_ = 0.0f;
            if (captureProgress_ > 0.65f) allyScore_++;
            else if (captureProgress_ < -0.65f) enemyScore_++;
        }
    }

    // AI для кожного бота
    for (size_t i = 0; i < bots_.size(); ++i) {
        Bot& b = bots_[i];
        b.hitFlash = std::max(0.0f, b.hitFlash - dt);

        if (!b.alive) {
            if (mode_ == GameMode::Survival && b.team == Team::Enemy) {
                continue;
            }
            b.respawnTimer -= dt;
            if (b.respawnTimer <= 0.0f) {
                float spreadX = (static_cast<float>(i % 6) - 2.5f) * 10.5f + RandRange(-2.5f, 2.5f);
                float rowZ = (b.team == Team::Ally) ? (46.0f + (i / 6) * 10.0f) : (-54.0f - (i / 6) * 10.0f);
                b.pos = {spreadX, terrain.GetHeightAt(spreadX, rowZ), rowZ};
                b.yaw = (b.team == Team::Ally) ? 0.0f : 3.14159f;
                b.maxHp = 100.0f;
                b.hp = b.maxHp;
                b.fireCooldown = RandRange(0.4f, 1.3f);
                b.strafeTimer = RandRange(0.8f, 2.4f);
                b.strafeSign = (Rand01() > 0.5f) ? 1.0f : -1.0f;
                b.hitFlash = 0.0f;
                b.alive = true;
            }
            continue;
        }

        Vector3 eye = {b.pos.x, b.pos.y + 1.55f, b.pos.z};

        // Пошук найближчої ворожої цілі
        float bestDist = 140.0f;
        bool hasTarget = false;
        Vector3 targetPos{};
        bool targetIsPlayer = false;
        int targetIdx = -1;

        if (b.team == Team::Enemy && !player.IsDead()) {
            float d = Vector3Distance(b.pos, player.GetPosition());
            if (d < bestDist) {
                bestDist = d;
                hasTarget = true;
                targetPos = player.GetEyePosition();
                targetIsPlayer = true;
            }
        }

        for (size_t j = 0; j < bots_.size(); ++j) {
            const Bot& other = bots_[j];
            if (!other.alive || other.team == b.team) continue;
            float d = Vector3Distance(b.pos, other.pos);
            if (d < bestDist) {
                bestDist = d;
                hasTarget = true;
                targetPos = {other.pos.x, other.pos.y + 1.25f, other.pos.z};
                targetIsPlayer = false;
                targetIdx = static_cast<int>(j);
            }
        }

        Vector3 moveDir = {0.0f, 0.0f, 0.0f};
        bool canSee = false;

        if (hasTarget) {
            Vector3 toTarget = Vector3Subtract(targetPos, eye);
            float distXZ = std::sqrt(toTarget.x * toTarget.x + toTarget.z * toTarget.z);
            b.yaw = std::atan2(toTarget.x, -toTarget.z);
            canSee = (distXZ < 95.0f) && HasLineOfSight(terrain, eye, targetPos);

            b.strafeTimer -= dt;
            if (b.strafeTimer <= 0.0f) {
                b.strafeTimer = RandRange(1.0f, 2.5f);
                b.strafeSign = -b.strafeSign;
            }

            Vector3 fwdXZ = (distXZ > 0.1f) ? Vector3{toTarget.x / distXZ, 0.0f, toTarget.z / distXZ} : Vector3{0.0f, 0.0f, 0.0f};
            Vector3 sideXZ = {-fwdXZ.z * b.strafeSign, 0.0f, fwdXZ.x * b.strafeSign};

            float preferredDist = (mode_ == GameMode::Capture12) ? 16.0f : 24.0f;
            if (distXZ > preferredDist || !canSee) {
                moveDir = Vector3Add(fwdXZ, Vector3Scale(sideXZ, 0.35f));
            } else if (distXZ < 9.0f) {
                moveDir = Vector3Add(Vector3Scale(fwdXZ, -0.6f), Vector3Scale(sideXZ, 0.7f));
            } else {
                moveDir = Vector3Scale(sideXZ, 0.75f);
            }
        } else if (mode_ == GameMode::Capture12) {
            Vector3 toCap = Vector3Subtract(capturePoint_, b.pos);
            float d = std::sqrt(toCap.x * toCap.x + toCap.z * toCap.z);
            if (d > captureRadius_ * 0.5f) {
                moveDir = {toCap.x / d, 0.0f, toCap.z / d};
                b.yaw = std::atan2(toCap.x, -toCap.z);
            }
        }

        // Відштовхування від інших ботів (уникання злипання)
        for (size_t j = 0; j < bots_.size(); ++j) {
            if (i == j || !bots_[j].alive) continue;
            float dx = b.pos.x - bots_[j].pos.x;
            float dz = b.pos.z - bots_[j].pos.z;
            float d2 = dx * dx + dz * dz;
            if (d2 > 0.001f && d2 < 6.25f) {
                float d = std::sqrt(d2);
                moveDir.x += (dx / d) * (1.0f - d / 2.5f) * 1.4f;
                moveDir.z += (dz / d) * (1.0f - d / 2.5f) * 1.4f;
            }
        }

        float mLen = std::sqrt(moveDir.x * moveDir.x + moveDir.z * moveDir.z);
        if (mLen > 0.01f) {
            float speed = (b.team == Team::Enemy && mode_ == GameMode::Survival) ? 4.4f : 4.0f;
            b.pos.x += (moveDir.x / mLen) * speed * dt;
            b.pos.z += (moveDir.z / mLen) * speed * dt;
        }

        terrain.ResolveHorizontalCollision(b.pos, 0.5f, 1.8f);
        b.pos.y = terrain.GetHeightAt(b.pos.x, b.pos.z);

        // Стрільба бота
        b.fireCooldown -= dt;
        if (hasTarget && canSee && b.fireCooldown <= 0.0f) {
            Vector3 shotDir = Vector3Normalize(Vector3Subtract(targetPos, eye));
            // Невеликий реалістичний розкид AI
            shotDir.x += RandRange(-0.045f, 0.045f);
            shotDir.y += RandRange(-0.032f, 0.032f);
            shotDir.z += RandRange(-0.045f, 0.045f);
            shotDir = Vector3Normalize(shotDir);

            BotBullet bb;
            bb.pos = Vector3Add(eye, Vector3Scale(shotDir, 0.7f));
            bb.prevPos = eye;
            bb.vel = Vector3Scale(shotDir, 125.0f);
            bb.team = b.team;
            bb.damage = targetIsPlayer ? 10.0f : 18.0f;
            bb.active = true;
            bullets_.push_back(bb);

            b.fireCooldown = RandRange(0.45f, 1.15f);
        }

        (void)targetIdx;
    }

    // Оновлення куль ботів
    for (auto& bb : bullets_) {
        if (!bb.active) continue;
        bb.prevPos = bb.pos;
        bb.vel.y -= 9.81f * dt;
        bb.pos = Vector3Add(bb.pos, Vector3Scale(bb.vel, dt));
        bb.life += dt;

        if (bb.life > 2.4f || bb.pos.y <= terrain.GetHeightAt(bb.pos.x, bb.pos.z)) {
            bb.active = false;
            continue;
        }

        // Влучання в укриття
        bool hitWall = false;
        for (const auto& box : terrain.GetBoxes()) {
            if (box.isRoof || box.destroyed) continue;
            if (std::fabs(bb.pos.x - box.center.x) > box.size.x * 0.5f + 8.0f ||
                std::fabs(bb.pos.z - box.center.z) > box.size.z * 0.5f + 8.0f) continue;
            if (SegmentHitsBoxSimple(bb.prevPos, bb.pos, box.center, box.size)) {
                hitWall = true;
                break;
            }
        }
        if (hitWall) {
            bb.active = false;
            continue;
        }

        // Влучання в гравця
        if (bb.team == Team::Enemy && !player.IsDead()) {
            Vector3 p = player.GetPosition();
            if (SegmentHitsBoxSimple(bb.prevPos, bb.pos, {p.x, p.y + 0.95f, p.z}, {0.75f, 1.85f, 0.75f})) {
                // Частина тіла за висотою влучання
                float relY = bb.pos.y - p.y;
                lf::gameplay::BodyPart part = lf::gameplay::BodyPart::Torso;
                if (relY < 0.75f) part = lf::gameplay::BodyPart::Legs;
                else if (relY > 1.55f) part = lf::gameplay::BodyPart::Head;
                player.TakeDamage(bb.damage, part);
                bb.active = false;
                continue;
            }

            // Етап 10: куля свистить повз — придушення вогнем
            Vector3 chest{p.x, p.y + 1.2f, p.z};
            Vector3 ab{bb.pos.x - bb.prevPos.x, bb.pos.y - bb.prevPos.y, bb.pos.z - bb.prevPos.z};
            float len2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
            float tt = 0.0f;
            if (len2 > 1e-6f) {
                tt = ((chest.x - bb.prevPos.x) * ab.x + (chest.y - bb.prevPos.y) * ab.y + (chest.z - bb.prevPos.z) * ab.z) / len2;
                tt = std::clamp(tt, 0.0f, 1.0f);
            }
            float cx = bb.prevPos.x + ab.x * tt - chest.x;
            float cy = bb.prevPos.y + ab.y * tt - chest.y;
            float cz = bb.prevPos.z + ab.z * tt - chest.z;
            float dist = std::sqrt(cx * cx + cy * cy + cz * cz);
            if (dist < 3.5f) player.AddSuppression((1.0f - dist / 3.5f) * 0.10f);
        }

        // Влучання в інших ботів
        for (auto& victim : bots_) {
            if (!victim.alive || victim.team == bb.team) continue;
            if (SegmentHitsBoxSimple(bb.prevPos, bb.pos, {victim.pos.x, victim.pos.y + 0.95f, victim.pos.z}, {0.72f, 1.82f, 0.72f})) {
                victim.hp -= bb.damage;
                victim.hitFlash = 0.16f;
                if (victim.hp <= 0.0f) {
                    victim.hp = 0.0f;
                    victim.alive = false;
                    victim.deaths++;
                    victim.respawnTimer = (mode_ == GameMode::Survival && victim.team == Team::Enemy) ? 999.0f : 4.5f;
                    OnBotKilled(victim.team, false);
                }
                bb.active = false;
                break;
            }
        }
    }

    bullets_.erase(
        std::remove_if(bullets_.begin(), bullets_.end(),
                       [](const BotBullet& bb) { return !bb.active; }),
        bullets_.end());
}

} // namespace lf::gameplay
