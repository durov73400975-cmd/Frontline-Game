#pragma once

#include <string>
#include <vector>

namespace lf::core {

struct PlayerProfile {
    int totalKills = 0;
    int totalDeaths = 0;
    int totalHits = 0;
    int totalHeadshots = 0;
    int totalExplosiveKills = 0;
    int totalVehiclesDestroyed = 0;
    int totalScore = 0;
    int bestStreak = 0;
    int bestWave = 1;
    int savedCredits = 600;
    int matchesPlayed = 0;
    int gearPreset = 0; // 0=Olive, 1=Urban Slate, 2=Desert Tan, 3=Night Ops
    std::vector<std::string> matchHistory;

    std::vector<std::string> ownedWeapons = {"ak74m", "mp5", "m870", "svd", "pm", "awm", "rpg7"};
    std::vector<std::string> loadoutSlots = {"ak74m", "mp5", "m870", "svd", "pm", "awm", "rpg7"};
    std::vector<std::string> ownedDrones = {"scout_mini"};
    std::string selectedDrone = "scout_mini";

    bool achFirstBlood = false;
    bool achSharpshooter = false;
    bool achVeteran = false;
    bool achLegend = false;
    bool achSurvivor = false;
    bool achDronePilot = false;
    bool achQuartermaster = false;
    bool achArsenalMaster = false;
    bool achCollector = false;

    bool OwnsWeapon(const std::string& id) const;
    void AddOwnedWeapon(const std::string& id);
    bool OwnsDrone(const std::string& id) const;
    void AddOwnedDrone(const std::string& id);
    void RefreshAchievements();
};

PlayerProfile LoadProfile(const std::string& path);
bool SaveProfile(const std::string& path, const PlayerProfile& profile);

} // namespace lf::core
