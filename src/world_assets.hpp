#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "raylib.h"

namespace lf::world {

enum class WorldModelType : uint8_t {
    Sedan = 0,
    CityBus,
    CargoTruck,
    TrainCar,
    StreetLamp,
    BusStop,
    TreePine,
    TreeOak,
    Bench,
    PortCrane,
    PanelHouse,
    PrivateHouse,
    Shop,
    School,
    Hospital,
    Count
};

struct WorldModelInstance {
    WorldModelType type = WorldModelType::Sedan;
    Vector3 pos{};
    float yawDeg = 0.0f;
    float scale = 1.0f;
    Color tint = WHITE;
    unsigned char lodTier = 0; // 0 = high detail, 1 = mid, 2 = far landmark
    bool nightGlow = false;    // emits warm light halo at Dusk/Night
    int chunkId = -1;
};

struct WorldPbrTextureSet {
    Texture2D albedo{};
    Texture2D normal{};
    Texture2D roughness{};
    bool loaded = false;
};

class WorldAssetManager {
public:
    WorldAssetManager() = default;
    ~WorldAssetManager();

    WorldAssetManager(const WorldAssetManager&) = delete;
    WorldAssetManager& operator=(const WorldAssetManager&) = delete;

    // Load all 15 world GLB models and PBR textures from assets/ (Windows & Android)
    void LoadAll();
    void UnloadAll();

    bool IsLoaded() const { return initialized_; }
    int GetLoadedModelCount() const { return loadedModelCount_; }
    int GetLoadedTextureSetCount() const { return loadedTexSetCount_; }

    const Model* GetModel(WorldModelType type) const;
    const WorldPbrTextureSet* GetTextureSet(const std::string& name) const;

    static const char* GetModelPath(WorldModelType type);
    static const char* GetModelDisplayName(WorldModelType type);

    // Draw a single world model instance if loaded
    void UpdatePbrUniforms(Vector3 sunDir, Color sunColor, Color ambientColor,
                           Vector3 viewPos, Color fogColor, float fogDensity, float wetness);
    bool HasPbrShader() const { return pbrLoaded_; }
    Shader GetPbrShader() const { return pbrShader_; }
    void DrawInstance(const WorldModelInstance& inst, float lightMul, bool isNight) const;

private:
    std::array<Model, static_cast<size_t>(WorldModelType::Count)> models_{};
    std::array<bool, static_cast<size_t>(WorldModelType::Count)> modelLoaded_{};

    std::array<WorldPbrTextureSet, 8> pbrSets_{};
    int loadedModelCount_ = 0;
    int loadedTexSetCount_ = 0;
    Shader pbrShader_{};
    int locSunDir_ = -1, locSunColor_ = -1, locAmbient_ = -1;
    int locViewPos_ = -1, locFogColor_ = -1, locFogDensity_ = -1;
    int locWetness_ = -1, locRoughness_ = -1;
    bool pbrLoaded_ = false;
    bool initialized_ = false;
};

} // namespace lf::world
