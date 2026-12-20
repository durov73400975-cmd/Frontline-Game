#pragma once

#include <string>

namespace lf::core {

struct GameConfig {
    int width = 1280;
    int height = 720;
    int targetFps = 60;
    float mouseSensitivity = 0.003f;
    float masterVolume = 0.8f;
    std::string playerName = "Soldier";
    std::string defaultMap = "village";
    bool lowGraphics = false;
};

// Завантажити або зберегти конфіг у JSON (аналог localStorage 'lf_front_v2')
GameConfig LoadConfig(const std::string& path);
bool SaveConfig(const std::string& path, const GameConfig& cfg);

} // namespace lf::core
