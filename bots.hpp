#pragma once

#include <string>
#include <vector>

#include "gameplay/player.hpp"
#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::gameplay {

enum class GameMode {
    Train,      // Полігон (8 мішеней, без ботів)
    Skirmish8,  // 8x8 (гравець + 7 союзників vs 8 ворогів)
    Capture12,  // 12x12 із точкою захоплення
    Survival    // Хвилі ворогів із союзниками
};

enum class Team {
    Ally = 0,
    Enemy = 1
};

struct Bot {
    int id = 0;
    Team team = Team::Enemy;
    Vector3 pos{};
    float yaw = 0.0f;
    float hp = 100.0f;
    float maxHp = 100.0f;
    float fireCooldown = 0.6f;
    float strafeTimer = 1.5f;
    float strafeSign = 1.0f;
    float hitFlash = 0.0f;
    float respawnTimer = 0.0f;
    bool alive = true;
    int kills = 0;
    int deaths = 0;
    int targetBotId = -1;
};

struct BotBullet {
    Vector3 pos{};
    Vector3 prevPos{};
    Vector3 vel{};
    Team team = Team::Enemy;
    float damage = 12.0f;
    float life = 0.0f;
    bool active = false;
};

class BotSystem {
public:
    void SetMode(GameMode mode, const lf::world::Terrain& terrain);
    void Update(float dt, const lf::world::Terrain& terrain, Player& player);

    GameMode GetMode() const { return mode_; }
    const char* GetModeName() const;

    std::vector<Bot>& GetBots() { return bots_; }
    const std::vector<Bot>& GetBots() const { return bots_; }
    const std::vector<BotBullet>& GetBullets() const { return bullets_; }

    int GetAllyScore() const { return allyScore_; }
    int GetEnemyScore() const { return enemyScore_; }
    int GetWave() const { return wave_; }
    int GetEnemiesAlive() const;
    int GetAlliesAlive() const;

    // Точка захоплення (для 12x12): -1.0 = ворожа, 0.0 = нейтральна, +1.0 = союзницька
    float GetCaptureProgress() const { return captureProgress_; }
    Vector3 GetCapturePoint() const { return capturePoint_; }
    float GetCaptureRadius() const { return captureRadius_; }

    void OnBotKilled(Team victimTeam, bool byPlayer);
    void OnBotDamagedByPlayer(Bot& bot, float dmg);

    bool HasLineOfSight(const lf::world::Terrain& terrain, Vector3 a, Vector3 b) const;

private:
    void SpawnTeamBot(int id, Team team, const lf::world::Terrain& terrain, int index);
    void SpawnWave(const lf::world::Terrain& terrain, int count);

    GameMode mode_ = GameMode::Skirmish8;
    std::vector<Bot> bots_;
    std::vector<BotBullet> bullets_;

    int nextBotId_ = 1;
    int allyScore_ = 0;
    int enemyScore_ = 0;
    int wave_ = 1;
    float waveBreakTimer_ = 0.0f;

    Vector3 capturePoint_{0.0f, 0.0f, 0.0f};
    float captureRadius_ = 18.0f;
    float captureProgress_ = 0.0f;
    float captureScoreTimer_ = 0.0f;
};

} // namespace lf::gameplay
