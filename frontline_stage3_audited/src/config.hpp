#pragma once

#include <string>
#include "raylib.h"

namespace lf::core {

enum class GraphicsPreset : int {
    Potato60 = 0,
    Low = 1,
    Medium = 2,
    High = 3,
    Ultra = 4
};

struct KeyBindings {
    int vehEnterExit = KEY_E;
    int vehCamera = KEY_V;
    int vehLights = KEY_L;
    int vehSignalLeft = KEY_Q;
    int vehSignalRight = KEY_Z;
    int vehSeatNext = KEY_C;
    int vehBrake = KEY_SPACE;
    int droneToggle = KEY_G;
    int droneCamera = KEY_V;
    int droneUp = KEY_SPACE;
    int droneDown = KEY_LEFT_CONTROL;
};

struct GameConfig {
    // Window / Performance
    int width = 1280;
    int height = 720;
    int targetFps = 60;           // 30, 60, 120, 144, 0=uncapped
    int graphicsPreset = 3;       // 0=Potato60, 1=Low, 2=Medium, 3=High, 4=Ultra
    bool lowGraphics = false;     // legacy alias kept in sync
    bool dynamicLod = true;
    bool shadowsEnabled = true;
    bool fogEnabled = true;
    float drawDistance = 680.0f;  // 250..1800m
    float foliageDensity = 1.0f;  // 0.2..1.5
    float fov = 74.0f;            // 60..110
    bool showFps = true;
    bool showTelemetry = false;

    // Audio
    float masterVolume = 0.8f;
    float sfxVolume = 0.9f;
    float ambientVolume = 0.45f;

    // Controls
    float mouseSensitivity = 0.003f;
    float adsSensitivity = 0.55f;
    float vehicleSensitivity = 1.0f;
    float droneSensitivity = 1.1f;
    bool invertY = false;
    bool autoSprint = false;
    bool toggleAds = false;
    KeyBindings keys{};

    // Android Touch Layout (normalized screen coordinates 0..1)
    float touchScale = 1.0f;
    float touchJoyX = 0.13f;
    float touchJoyY = 0.74f;
    float touchBtnEnterX = 0.84f;
    float touchBtnEnterY = 0.62f;
    float touchBtnDroneX = 0.92f;
    float touchBtnDroneY = 0.50f;
    bool touchEditMode = false;

    // HUD / Gameplay
    int crosshairStyle = 0;       // 0=Cross, 1=Dot, 2=Circle, 3=Tactical
    int crosshairColor = 0;       // 0=Green, 1=Cyan, 2=Amber, 3=Red, 4=White
    bool showMinimap = true;
    bool showKillfeed = true;
    bool showDamageNumbers = true;

    // Identity / Default Map
    std::string playerName = "Soldier";
    std::string defaultMap = "bakhmut";
    int language = 0; // 0=UK, 1=EN, 2=RU, 3=PL, 4=DE, 5=FR, 6=ES
    int faction = 0;  // 0=ZSU, 1=ATO, 2=RF

    void ApplyPreset(int preset) {
        graphicsPreset = preset;
        if (preset <= 0) {
            lowGraphics = true;
            drawDistance = 300.0f;
            foliageDensity = 0.25f;
            shadowsEnabled = false;
            fogEnabled = false;
            dynamicLod = true;
            targetFps = 60;
        } else if (preset == 1) {
            lowGraphics = true;
            drawDistance = 420.0f;
            foliageDensity = 0.5f;
            shadowsEnabled = false;
            fogEnabled = true;
            dynamicLod = true;
        } else if (preset == 2) {
            lowGraphics = false;
            drawDistance = 580.0f;
            foliageDensity = 0.8f;
            shadowsEnabled = true;
            fogEnabled = true;
            dynamicLod = true;
        } else if (preset == 3) {
            lowGraphics = false;
            drawDistance = 760.0f;
            foliageDensity = 1.0f;
            shadowsEnabled = true;
            fogEnabled = true;
            dynamicLod = true;
        } else {
            lowGraphics = false;
            drawDistance = 1150.0f;
            foliageDensity = 1.35f;
            shadowsEnabled = true;
            fogEnabled = true;
            dynamicLod = true;
        }
    }

    const char* GetPresetName() const {
        switch (graphicsPreset) {
            case 0: return "POTATO 60FPS";
            case 1: return "LOW";
            case 2: return "MEDIUM";
            case 3: return "HIGH";
            case 4: return "ULTRA";
            default: return "HIGH";
        }
    }
};

GameConfig LoadConfig(const std::string& path);
bool SaveConfig(const std::string& path, const GameConfig& cfg);

} // namespace lf::core
