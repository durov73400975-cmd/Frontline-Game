#include "profile.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

namespace lf::core {

using json = nlohmann::json;

bool PlayerProfile::OwnsWeapon(const std::string& id) const {
    return std::find(ownedWeapons.begin(), ownedWeapons.end(), id) != ownedWeapons.end();
}

void PlayerProfile::AddOwnedWeapon(const std::string& id) {
    if (!OwnsWeapon(id)) {
        ownedWeapons.push_back(id);
    }
}

bool PlayerProfile::OwnsDrone(const std::string& id) const {
    return std::find(ownedDrones.begin(), ownedDrones.end(), id) != ownedDrones.end();
}

void PlayerProfile::AddOwnedDrone(const std::string& id) {
    if (!OwnsDrone(id)) ownedDrones.push_back(id);
}

int PlayerProfile::GetLevel() const {
    const int effXp = std::max(xp, totalScore + totalKills * 40 + matchesPlayed * 80);
    return 1 + std::min(99, effXp / 500);
}

float PlayerProfile::GetLevelProgress() const {
    const int effXp = std::max(xp, totalScore + totalKills * 40 + matchesPlayed * 80);
    return static_cast<float>(effXp % 500) / 500.0f;
}

const char* PlayerProfile::GetRankTitle() const {
    int lvl = GetLevel();
    if (lvl < 3) return "Рекрут";
    if (lvl < 6) return "Стрілець";
    if (lvl < 10) return "Спеціаліст";
    if (lvl < 16) return "Сержант";
    if (lvl < 25) return "Лейтенант";
    if (lvl < 40) return "Капітан";
    if (lvl < 60) return "Майор";
    return "Полковник";
}

void PlayerProfile::RecordSession(const std::string& mapName, const std::string& modeName,
                                  int kills, int deaths, int score, int wave) {
    char buf[160]{};
    std::snprintf(buf, sizeof(buf), "%s | %s | K:%d D:%d | %d очк. | Хв.%d",
                  mapName.c_str(), modeName.c_str(), kills, deaths, score, wave);
    matchHistory.insert(matchHistory.begin(), std::string(buf));
    if (matchHistory.size() > 20) matchHistory.resize(20);
    xp += std::max(25, score + kills * 40 + wave * 30);
    RefreshAchievements();
}

void PlayerProfile::RefreshAchievements() {
    if (totalKills >= 1) achFirstBlood = true;
    if (totalHeadshots >= 5) achSharpshooter = true;
    if (totalKills >= 25) achVeteran = true;
    if (totalKills >= 100) achLegend = true;
    if (bestWave >= 3) achSurvivor = true;
    if (totalExplosiveKills >= 1) achDronePilot = true;
    if (savedCredits >= 1000) achQuartermaster = true;
    if (static_cast<int>(ownedWeapons.size()) >= 12) achArsenalMaster = true;
    if (static_cast<int>(ownedWeapons.size()) >= 25) achCollector = true;
}

PlayerProfile LoadProfile(const std::string& path) {
    PlayerProfile p;
    std::ifstream file(path);
    if (!file.is_open()) return p;

    try {
        json j;
        file >> j;
        p.totalKills = j.value("totalKills", p.totalKills);
        p.totalDeaths = j.value("totalDeaths", p.totalDeaths);
        p.totalHits = j.value("totalHits", p.totalHits);
        p.totalHeadshots = j.value("totalHeadshots", p.totalHeadshots);
        p.totalExplosiveKills = j.value("totalExplosiveKills", p.totalExplosiveKills);
        p.totalVehiclesDestroyed = j.value("totalVehiclesDestroyed", p.totalVehiclesDestroyed);
        p.totalScore = j.value("totalScore", p.totalScore);
        p.bestStreak = j.value("bestStreak", p.bestStreak);
        p.bestWave = j.value("bestWave", p.bestWave);
        p.savedCredits = j.value("savedCredits", p.savedCredits);
        p.matchesPlayed = j.value("matchesPlayed", p.matchesPlayed);
        p.gearPreset = std::clamp(j.value("gearPreset", p.gearPreset), 0, 5);
        p.callsign = j.value("callsign", p.callsign);
        p.avatarId = std::clamp(j.value("avatarId", p.avatarId), 0, 5);
        p.xp = std::max(0, j.value("xp", p.xp));
        p.customHelmetId = j.value("customHelmetId", p.customHelmetId);
        p.customVestId = j.value("customVestId", p.customVestId);
        p.customBackpackId = j.value("customBackpackId", p.customBackpackId);
        p.customGogglesId = j.value("customGogglesId", p.customGogglesId);
        p.customPouchId = j.value("customPouchId", p.customPouchId);
        p.customGlovesId = j.value("customGlovesId", p.customGlovesId);
        if (j.contains("matchHistory") && j["matchHistory"].is_array()) {
            p.matchHistory = j["matchHistory"].get<std::vector<std::string>>();
        }

        if (j.contains("ownedWeapons") && j["ownedWeapons"].is_array()) {
            p.ownedWeapons = j["ownedWeapons"].get<std::vector<std::string>>();
        }
        if (j.contains("loadoutSlots") && j["loadoutSlots"].is_array()) {
            auto slots = j["loadoutSlots"].get<std::vector<std::string>>();
            if (slots.size() == 7) p.loadoutSlots = std::move(slots);
        }
        // Guarantee starter weapons always owned
        if (j.contains("ownedDrones") && j["ownedDrones"].is_array()) {
            p.ownedDrones = j["ownedDrones"].get<std::vector<std::string>>();
        }
        p.AddOwnedDrone("scout_mini");
        p.selectedDrone = j.value("selectedDrone", p.selectedDrone);
        if (!p.OwnsDrone(p.selectedDrone)) p.selectedDrone = "scout_mini";
        const char* starters[] = {"ak74m", "mp5", "m870", "svd", "pm", "awm", "rpg7"};
        for (const char* sid : starters) p.AddOwnedWeapon(sid);

        p.achFirstBlood = j.value("achFirstBlood", p.achFirstBlood);
        p.achSharpshooter = j.value("achSharpshooter", p.achSharpshooter);
        p.achVeteran = j.value("achVeteran", p.achVeteran);
        p.achLegend = j.value("achLegend", p.achLegend);
        p.achSurvivor = j.value("achSurvivor", p.achSurvivor);
        p.achDronePilot = j.value("achDronePilot", p.achDronePilot);
        p.achQuartermaster = j.value("achQuartermaster", p.achQuartermaster);
        p.achArsenalMaster = j.value("achArsenalMaster", p.achArsenalMaster);
        p.achCollector = j.value("achCollector", p.achCollector);
    } catch (...) {
    }
    p.RefreshAchievements();
    return p;
}

bool SaveProfile(const std::string& path, const PlayerProfile& p) {
    json j = {
        {"totalKills", p.totalKills},
        {"totalDeaths", p.totalDeaths},
        {"totalHits", p.totalHits},
        {"totalHeadshots", p.totalHeadshots},
        {"totalExplosiveKills", p.totalExplosiveKills},
        {"totalVehiclesDestroyed", p.totalVehiclesDestroyed},
        {"totalScore", p.totalScore},
        {"bestStreak", p.bestStreak},
        {"bestWave", p.bestWave},
        {"savedCredits", p.savedCredits},
        {"matchesPlayed", p.matchesPlayed},
        {"gearPreset", p.gearPreset},
        {"callsign", p.callsign},
        {"avatarId", p.avatarId},
        {"xp", p.xp},
        {"customHelmetId", p.customHelmetId},
        {"customVestId", p.customVestId},
        {"customBackpackId", p.customBackpackId},
        {"customGogglesId", p.customGogglesId},
        {"customPouchId", p.customPouchId},
        {"customGlovesId", p.customGlovesId},
        {"matchHistory", p.matchHistory},
        {"ownedWeapons", p.ownedWeapons},
        {"loadoutSlots", p.loadoutSlots},
        {"ownedDrones", p.ownedDrones},
        {"selectedDrone", p.selectedDrone},
        {"achFirstBlood", p.achFirstBlood},
        {"achSharpshooter", p.achSharpshooter},
        {"achVeteran", p.achVeteran},
        {"achLegend", p.achLegend},
        {"achSurvivor", p.achSurvivor},
        {"achDronePilot", p.achDronePilot},
        {"achQuartermaster", p.achQuartermaster},
        {"achArsenalMaster", p.achArsenalMaster},
        {"achCollector", p.achCollector}
    };
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << j.dump(2);
    return true;
}

} // namespace lf::core
