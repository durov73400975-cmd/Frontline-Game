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
    // v27: Player identity, avatar & level progression
    std::string callsign = "Operator";
    int avatarId = 0; // 0..5 tactical emblem avatars
    int xp = 0;
    // v24: Saved custom per-slot appearance loadout
    std::string customHelmetId = "fast_highcut";
    std::string customVestId = "plate_carrier";
    std::string customBackpackId = "assault_20l";
    std::string customGogglesId = "flipped_up";
    std::string customPouchId = "rifle_mag_3x";
    std::string customGlovesId = "tactical_gloves";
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
    int GetLevel() const;
    float GetLevelProgress() const;
    const char* GetRankTitle() const;
    void RecordSession(const std::string& mapName, const std::string& modeName,
                       int kills, int deaths, int score, int wave);
};

PlayerProfile LoadProfile(const std::string& path);
bool SaveProfile(const std::string& path, const PlayerProfile& profile);

} // namespace lf::core
