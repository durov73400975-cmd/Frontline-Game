#include "profile.hpp"

#include <algorithm>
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
        p.gearPreset = std::clamp(j.value("gearPreset", p.gearPreset), 0, 3);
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
