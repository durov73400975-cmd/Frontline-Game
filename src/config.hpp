#pragma once

#include <string>
#include <thread>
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
    bool autoQuality = false;     // v20: adaptive FPS quality governor
    bool occlusionCulling = true; // v20: angular occluder culling
    bool gpuInstancing = true;    // v20: sorted batch submission & state caching
    int shadowQuality = 2;        // v20: 0=Off, 1=Low, 2=Medium, 3=High
    int pbrQuality = 2;           // v20: 0=Minimal, 1=Standard, 2=High
    int textureQuality = 2;       // v28: 0=Low, 1=Medium, 2=High
    int lightingQuality = 2;      // v28: 0=Low, 1=Medium, 2=High
    int reflectionQuality = 1;    // v28: 0=Off, 1=Low, 2=High
    int modelDetail = 2;          // v28: 0=Low, 1=Medium, 2=High
    bool antiAliasing = true;     // v28
    bool postProcessing = true;   // v28
    bool lowEndMode = false;      // v28
    float resolutionScale = 1.0f; // v20: 0.5..1.0 render scale
    int maxResidentSectors = 9;   // v20: 5..25 streamed 1500m sectors in RAM
    int maxChunkUploadsPerFrame = 2; // v20: 1..6 frame-paced chunk ingest
    float drawDistance = 680.0f;  // 250..1800m
    float foliageDensity = 1.0f;  // 0.2..1.5
    float fov = 74.0f;            // 60..110
    bool showFps = true;
    bool showTelemetry = false;

    // Audio
    float masterVolume = 0.8f;
    float musicVolume = 0.55f;
    float sfxVolume = 0.9f;
    float ambientVolume = 0.45f;
    float vehicleVolume = 0.80f;  // v28
    float uiVolume = 0.70f;       // v28

    // Controls
    float mouseSensitivity = 0.003f;
    float adsSensitivity = 0.55f;
    float vehicleSensitivity = 1.0f;
    float droneSensitivity = 1.1f;
    bool invertY = false;
    bool autoSprint = false;
    bool toggleAds = false;
    bool gamepadEnabled = true;      // v28
    float gamepadSensitivity = 1.0f; // v28
    int mobileLayoutPreset = 0;      // v28: 0=Default, 1=Compact, 2=Split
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
    float uiScale = 1.0f;          // v28: 0.75..1.35
    float brightness = 1.0f;       // v28: 0.70..1.40
    float cameraSensitivity = 1.0f;// v28: 0.40..2.20
    float thirdPersonDist = 6.5f;  // v28: 3.5..12.0
    bool autosaveEnabled = true;   // v28
    int autosaveIntervalSec = 60;  // v28: 30, 60, 120, 300

    // Identity / Default Map
    std::string playerName = "Soldier";
    std::string defaultMap = "bakhmut";
    int language = 0; // 0=UK, 1=EN, 2=RU, 3=PL, 4=DE, 5=FR, 6=ES
    int faction = 0;  // 0=ZSU, 1=ATO, 2=RF

    void ResetToDefaults() {
        *this = GameConfig{};
        ApplyPreset(AutoDetectDevicePreset());
    }

    void ApplyPreset(int preset) {
        graphicsPreset = preset;
        if (preset <= 0) {
            lowGraphics = true;
            drawDistance = 300.0f;
            foliageDensity = 0.25f;
            shadowsEnabled = false;
            fogEnabled = false;
            dynamicLod = true;
            occlusionCulling = true;
            gpuInstancing = true;
            shadowQuality = 0;
            pbrQuality = 0;
            resolutionScale = 0.70f;
            maxResidentSectors = 5;
            maxChunkUploadsPerFrame = 1;
            textureQuality = 0;
            lightingQuality = 0;
            reflectionQuality = 0;
            modelDetail = 0;
            antiAliasing = false;
            postProcessing = false;
            lowEndMode = true;
            targetFps = 60;
        } else if (preset == 1) {
            lowGraphics = true;
            drawDistance = 420.0f;
            foliageDensity = 0.5f;
            shadowsEnabled = false;
            fogEnabled = true;
            dynamicLod = true;
            occlusionCulling = true;
            gpuInstancing = true;
            shadowQuality = 1;
            pbrQuality = 1;
            resolutionScale = 0.85f;
            maxResidentSectors = 7;
            maxChunkUploadsPerFrame = 1;
            textureQuality = 0;
            lightingQuality = 1;
            reflectionQuality = 0;
            modelDetail = 1;
            antiAliasing = false;
            postProcessing = false;
            lowEndMode = true;
        } else if (preset == 2) {
            lowGraphics = false;
            drawDistance = 580.0f;
            foliageDensity = 0.8f;
            shadowsEnabled = true;
            fogEnabled = true;
            dynamicLod = true;
            occlusionCulling = true;
            gpuInstancing = true;
            shadowQuality = 2;
            pbrQuality = 1;
            resolutionScale = 1.0f;
            maxResidentSectors = 9;
            maxChunkUploadsPerFrame = 2;
            textureQuality = 1;
            lightingQuality = 1;
            reflectionQuality = 1;
            modelDetail = 1;
            antiAliasing = true;
            postProcessing = false;
            lowEndMode = false;
        } else if (preset == 3) {
            lowGraphics = false;
            drawDistance = 760.0f;
            foliageDensity = 1.0f;
            shadowsEnabled = true;
            fogEnabled = true;
            dynamicLod = true;
            occlusionCulling = true;
            gpuInstancing = true;
            shadowQuality = 2;
            pbrQuality = 2;
            resolutionScale = 1.0f;
            maxResidentSectors = 12;
            maxChunkUploadsPerFrame = 3;
            textureQuality = 2;
            lightingQuality = 2;
            reflectionQuality = 1;
            modelDetail = 2;
            antiAliasing = true;
            postProcessing = true;
            lowEndMode = false;
        } else {
            lowGraphics = false;
            drawDistance = 1150.0f;
            foliageDensity = 1.35f;
            shadowsEnabled = true;
            fogEnabled = true;
            dynamicLod = true;
            occlusionCulling = true;
            gpuInstancing = true;
            shadowQuality = 3;
            pbrQuality = 2;
            resolutionScale = 1.0f;
            maxResidentSectors = 16;
            maxChunkUploadsPerFrame = 4;
            textureQuality = 2;
            lightingQuality = 2;
            reflectionQuality = 2;
            modelDetail = 2;
            antiAliasing = true;
            postProcessing = true;
            lowEndMode = false;
        }
    }

    static int AutoDetectDevicePreset() {
        const unsigned int cores = std::thread::hardware_concurrency();
#if defined(PLATFORM_ANDROID)
        if (cores >= 8) return static_cast<int>(GraphicsPreset::Medium);
        if (cores >= 4) return static_cast<int>(GraphicsPreset::Low);
        return static_cast<int>(GraphicsPreset::Potato60);
#else
        if (cores >= 12) return static_cast<int>(GraphicsPreset::Ultra);
        if (cores >= 6) return static_cast<int>(GraphicsPreset::High);
        if (cores >= 4) return static_cast<int>(GraphicsPreset::Medium);
        return static_cast<int>(GraphicsPreset::Low);
#endif
    }

    const char* GetPresetName() const {
        switch (graphicsPreset) {
            case 0: return "Мінімальна";
            case 1: return "Низька";
            case 2: return "Середня";
            case 3: return "Висока";
            case 4: return "Ультра";
            default: return "Висока";
        }
    }
};

GameConfig LoadConfig(const std::string& path);
bool SaveConfig(const std::string& path, const GameConfig& cfg);

} // namespace lf::core
