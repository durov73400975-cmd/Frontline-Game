#include "core/config.hpp"

#include <fstream>
#include <nlohmann/json.hpp>

namespace lf::core {

using json = nlohmann::json;

GameConfig LoadConfig(const std::string& path) {
    GameConfig cfg;
    std::ifstream file(path);
    if (!file.is_open()) {
        return cfg;
    }

    try {
        json j;
        file >> j;
        cfg.width = j.value("width", cfg.width);
        cfg.height = j.value("height", cfg.height);
        cfg.targetFps = j.value("targetFps", cfg.targetFps);
        cfg.mouseSensitivity = j.value("mouseSensitivity", cfg.mouseSensitivity);
        cfg.masterVolume = j.value("masterVolume", cfg.masterVolume);
        cfg.playerName = j.value("playerName", cfg.playerName);
        cfg.defaultMap = j.value("defaultMap", cfg.defaultMap);
        cfg.lowGraphics = j.value("lowGraphics", cfg.lowGraphics);
    } catch (...) {
        // Якщо файл пошкоджено — повертаємо дефолтні налаштування
    }
    return cfg;
}

bool SaveConfig(const std::string& path, const GameConfig& cfg) {
    json j = {
        {"width", cfg.width},
        {"height", cfg.height},
        {"targetFps", cfg.targetFps},
        {"mouseSensitivity", cfg.mouseSensitivity},
        {"masterVolume", cfg.masterVolume},
        {"playerName", cfg.playerName},
        {"defaultMap", cfg.defaultMap},
        {"lowGraphics", cfg.lowGraphics}
    };

    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace lf::core
