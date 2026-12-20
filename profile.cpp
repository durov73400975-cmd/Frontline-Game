#include "core/profile.hpp"

#include <fstream>
#include <nlohmann/json.hpp>

namespace lf::core {

using json = nlohmann::json;

void PlayerProfile::RefreshAchievements() {
    if (totalKills >= 1) achFirstBlood = true;
    if (totalHeadshots >= 5) achSharpshooter = true;
    if (totalKills >= 25) achVeteran = true;
    if (bestWave >= 3) achSurvivor = true;
    if (totalExplosiveKills >= 1) achDronePilot = true;
    if (savedCredits >= 500) achQuartermaster = true;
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
        p.bestWave = j.value("bestWave", p.bestWave);
        p.savedCredits = j.value("savedCredits", p.savedCredits);
        p.matchesPlayed = j.value("matchesPlayed", p.matchesPlayed);
        p.achFirstBlood = j.value("achFirstBlood", p.achFirstBlood);
        p.achSharpshooter = j.value("achSharpshooter", p.achSharpshooter);
        p.achVeteran = j.value("achVeteran", p.achVeteran);
        p.achSurvivor = j.value("achSurvivor", p.achSurvivor);
        p.achDronePilot = j.value("achDronePilot", p.achDronePilot);
        p.achQuartermaster = j.value("achQuartermaster", p.achQuartermaster);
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
        {"bestWave", p.bestWave},
        {"savedCredits", p.savedCredits},
        {"matchesPlayed", p.matchesPlayed},
        {"achFirstBlood", p.achFirstBlood},
        {"achSharpshooter", p.achSharpshooter},
        {"achVeteran", p.achVeteran},
        {"achSurvivor", p.achSurvivor},
        {"achDronePilot", p.achDronePilot},
        {"achQuartermaster", p.achQuartermaster}
    };
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << j.dump(2);
    return true;
}

} // namespace lf::core
