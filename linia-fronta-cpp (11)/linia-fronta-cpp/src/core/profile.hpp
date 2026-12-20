#pragma once

#include <string>

namespace lf::core {

// Профіль гравця, статистика та досягнення (аналог localStorage 'lf_front_v2')
struct PlayerProfile {
    int totalKills = 0;
    int totalDeaths = 0;
    int totalHits = 0;
    int totalHeadshots = 0;
    int totalExplosiveKills = 0;
    int bestWave = 1;
    int savedCredits = 250;
    int matchesPlayed = 0;

    bool achFirstBlood = false;
    bool achSharpshooter = false;
    bool achVeteran = false;
    bool achSurvivor = false;
    bool achDronePilot = false;
    bool achQuartermaster = false;

    void RefreshAchievements();
};

PlayerProfile LoadProfile(const std::string& path);
bool SaveProfile(const std::string& path, const PlayerProfile& profile);

} // namespace lf::core
