#include "config.hpp"

#include <algorithm>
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
        cfg.graphicsPreset = std::clamp(j.value("graphicsPreset", cfg.graphicsPreset), 0, 4);
        cfg.lowGraphics = j.value("lowGraphics", cfg.graphicsPreset <= 1);
        cfg.dynamicLod = j.value("dynamicLod", cfg.dynamicLod);
        cfg.shadowsEnabled = j.value("shadowsEnabled", cfg.shadowsEnabled);
        cfg.fogEnabled = j.value("fogEnabled", cfg.fogEnabled);
        cfg.drawDistance = std::clamp(j.value("drawDistance", cfg.drawDistance), 250.0f, 1800.0f);
        cfg.foliageDensity = std::clamp(j.value("foliageDensity", cfg.foliageDensity), 0.2f, 1.5f);
        cfg.fov = std::clamp(j.value("fov", cfg.fov), 60.0f, 110.0f);
        cfg.showFps = j.value("showFps", cfg.showFps);
        cfg.showTelemetry = j.value("showTelemetry", cfg.showTelemetry);

        cfg.masterVolume = std::clamp(j.value("masterVolume", cfg.masterVolume), 0.0f, 1.0f);
        cfg.sfxVolume = std::clamp(j.value("sfxVolume", cfg.sfxVolume), 0.0f, 1.0f);
        cfg.ambientVolume = std::clamp(j.value("ambientVolume", cfg.ambientVolume), 0.0f, 1.0f);

        cfg.mouseSensitivity = std::clamp(j.value("mouseSensitivity", cfg.mouseSensitivity), 0.0005f, 0.015f);
        cfg.adsSensitivity = std::clamp(j.value("adsSensitivity", cfg.adsSensitivity), 0.15f, 1.5f);
        cfg.vehicleSensitivity = std::clamp(j.value("vehicleSensitivity", cfg.vehicleSensitivity), 0.3f, 2.5f);
        cfg.droneSensitivity = std::clamp(j.value("droneSensitivity", cfg.droneSensitivity), 0.3f, 2.5f);
        cfg.invertY = j.value("invertY", cfg.invertY);
        cfg.autoSprint = j.value("autoSprint", cfg.autoSprint);
        cfg.toggleAds = j.value("toggleAds", cfg.toggleAds);

        // Keybindings
        cfg.keys.vehEnterExit = j.value("key_vehEnterExit", cfg.keys.vehEnterExit);
        cfg.keys.vehCamera = j.value("key_vehCamera", cfg.keys.vehCamera);
        cfg.keys.vehLights = j.value("key_vehLights", cfg.keys.vehLights);
        cfg.keys.vehSignalLeft = j.value("key_vehSignalLeft", cfg.keys.vehSignalLeft);
        cfg.keys.vehSignalRight = j.value("key_vehSignalRight", cfg.keys.vehSignalRight);
        cfg.keys.vehSeatNext = j.value("key_vehSeatNext", cfg.keys.vehSeatNext);
        cfg.keys.vehBrake = j.value("key_vehBrake", cfg.keys.vehBrake);
        cfg.keys.droneToggle = j.value("key_droneToggle", cfg.keys.droneToggle);
        cfg.keys.droneCamera = j.value("key_droneCamera", cfg.keys.droneCamera);
        cfg.keys.droneUp = j.value("key_droneUp", cfg.keys.droneUp);
        cfg.keys.droneDown = j.value("key_droneDown", cfg.keys.droneDown);

        // Android Touch Layout
        cfg.touchScale = std::clamp(j.value("touchScale", cfg.touchScale), 0.6f, 1.5f);
        cfg.touchJoyX = std::clamp(j.value("touchJoyX", cfg.touchJoyX), 0.05f, 0.45f);
        cfg.touchJoyY = std::clamp(j.value("touchJoyY", cfg.touchJoyY), 0.45f, 0.92f);
        cfg.touchBtnEnterX = std::clamp(j.value("touchBtnEnterX", cfg.touchBtnEnterX), 0.55f, 0.95f);
        cfg.touchBtnEnterY = std::clamp(j.value("touchBtnEnterY", cfg.touchBtnEnterY), 0.25f, 0.90f);
        cfg.touchBtnDroneX = std::clamp(j.value("touchBtnDroneX", cfg.touchBtnDroneX), 0.55f, 0.95f);
        cfg.touchBtnDroneY = std::clamp(j.value("touchBtnDroneY", cfg.touchBtnDroneY), 0.20f, 0.90f);

        cfg.crosshairStyle = std::clamp(j.value("crosshairStyle", cfg.crosshairStyle), 0, 3);
        cfg.crosshairColor = std::clamp(j.value("crosshairColor", cfg.crosshairColor), 0, 4);
        cfg.showMinimap = j.value("showMinimap", cfg.showMinimap);
        cfg.showKillfeed = j.value("showKillfeed", cfg.showKillfeed);
        cfg.showDamageNumbers = j.value("showDamageNumbers", cfg.showDamageNumbers);

        cfg.playerName = j.value("playerName", cfg.playerName);
        cfg.defaultMap = j.value("defaultMap", cfg.defaultMap);
        cfg.language = std::clamp(j.value("language", cfg.language), 0, 6);
        cfg.faction = std::clamp(j.value("faction", cfg.faction), 0, 2);
    } catch (...) {
    }
    return cfg;
}

bool SaveConfig(const std::string& path, const GameConfig& cfg) {
    json j = {
        {"width", cfg.width},
        {"height", cfg.height},
        {"targetFps", cfg.targetFps},
        {"graphicsPreset", cfg.graphicsPreset},
        {"lowGraphics", cfg.lowGraphics},
        {"dynamicLod", cfg.dynamicLod},
        {"shadowsEnabled", cfg.shadowsEnabled},
        {"fogEnabled", cfg.fogEnabled},
        {"drawDistance", cfg.drawDistance},
        {"foliageDensity", cfg.foliageDensity},
        {"fov", cfg.fov},
        {"showFps", cfg.showFps},
        {"showTelemetry", cfg.showTelemetry},
        {"masterVolume", cfg.masterVolume},
        {"sfxVolume", cfg.sfxVolume},
        {"ambientVolume", cfg.ambientVolume},
        {"mouseSensitivity", cfg.mouseSensitivity},
        {"adsSensitivity", cfg.adsSensitivity},
        {"vehicleSensitivity", cfg.vehicleSensitivity},
        {"droneSensitivity", cfg.droneSensitivity},
        {"invertY", cfg.invertY},
        {"autoSprint", cfg.autoSprint},
        {"toggleAds", cfg.toggleAds},
        {"key_vehEnterExit", cfg.keys.vehEnterExit},
        {"key_vehCamera", cfg.keys.vehCamera},
        {"key_vehLights", cfg.keys.vehLights},
        {"key_vehSignalLeft", cfg.keys.vehSignalLeft},
        {"key_vehSignalRight", cfg.keys.vehSignalRight},
        {"key_vehSeatNext", cfg.keys.vehSeatNext},
        {"key_vehBrake", cfg.keys.vehBrake},
        {"key_droneToggle", cfg.keys.droneToggle},
        {"key_droneCamera", cfg.keys.droneCamera},
        {"key_droneUp", cfg.keys.droneUp},
        {"key_droneDown", cfg.keys.droneDown},
        {"touchScale", cfg.touchScale},
        {"touchJoyX", cfg.touchJoyX},
        {"touchJoyY", cfg.touchJoyY},
        {"touchBtnEnterX", cfg.touchBtnEnterX},
        {"touchBtnEnterY", cfg.touchBtnEnterY},
        {"touchBtnDroneX", cfg.touchBtnDroneX},
        {"touchBtnDroneY", cfg.touchBtnDroneY},
        {"crosshairStyle", cfg.crosshairStyle},
        {"crosshairColor", cfg.crosshairColor},
        {"showMinimap", cfg.showMinimap},
        {"showKillfeed", cfg.showKillfeed},
        {"showDamageNumbers", cfg.showDamageNumbers},
        {"playerName", cfg.playerName},
        {"defaultMap", cfg.defaultMap},
        {"language", cfg.language},
        {"faction", cfg.faction}
    };

    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace lf::core
