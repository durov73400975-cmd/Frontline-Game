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
    Khrushchevka5F,
    ModernTower12F,
    Supermarket,
    GasStation,
    GarageRow,
    FireStation,
    TreeBirch,
    TreePoplar,
    BushCluster,
    RockBoulder,
    FactoryHall,
    WarehouseDepot,
    GrainElevator,
    CoolingTower,
    Suv4x4,
    PickupTruck,
    MinibusVan,
    FireTruck,
    AmbulanceVan,
    ExcavatorTracked,
    TractorAgri,
    DumpTruck,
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

    // Load all 37 world GLB models and PBR textures from assets/ (Windows & Android)
    void LoadAll();
    void UnloadAll();

    bool IsLoaded() const { return initialized_; }
    int GetLoadedModelCount() const { return loadedModelCount_; }
    int GetLoadedTextureSetCount() const { return loadedTexSetCount_; }
    float GetEstimatedVramMB() const { return estimatedVramMB_; }
    int GetLastStateSwitches() const { return lastStateSwitches_; }

    const Model* GetModel(WorldModelType type) const;
    const WorldPbrTextureSet* GetTextureSet(const std::string& name) const;

    static const char* GetModelPath(WorldModelType type);
    static const char* GetModelDisplayName(WorldModelType type);
    static float GetModelRadius(WorldModelType type);
    static bool IsOccluderType(WorldModelType type);

    // Draw a single world model instance if loaded
    void UpdatePbrUniforms(Vector3 sunDir, Color sunColor, Color ambientColor,
                           Vector3 viewPos, Color fogColor, float fogDensity, float wetness);
    bool HasPbrShader() const { return pbrLoaded_; }
    Shader GetPbrShader() const { return pbrShader_; }
    void SetActiveRegion(const std::string& mapId);
    void SetQuality(int pbrQuality, int shadowQuality);
    void InvalidateShaderCache() const { lastRoughness_ = -1.0f; lastPbrSetIdx_ = -2; }
    void SetDefaultRoughness(float rough) const;
    void DisablePbrMaps() const;
    void DrawInstance(const WorldModelInstance& inst, float lightMul, bool isNight) const;
    // Batched submission sorted by WorldModelType to minimize shader/texture state changes.
    void DrawBatch(std::vector<WorldModelInstance>& batch, float lightMul, bool isNight, bool sortByType = true) const;

private:
    std::array<Model, static_cast<size_t>(WorldModelType::Count)> models_{};
    std::array<bool, static_cast<size_t>(WorldModelType::Count)> modelLoaded_{};

    std::array<WorldPbrTextureSet, 8> pbrSets_{};
    int loadedModelCount_ = 0;
    int loadedTexSetCount_ = 0;
    float estimatedVramMB_ = 0.0f;
    uint8_t regionIdx_ = 0; // 0 = berdyansk (warm coastal), 1 = kharkiv (brick/ochre), 2 = donetsk (limestone/slate)
    int pbrQuality_ = 2;    // 0=Minimal, 1=Standard, 2=High
    int shadowQuality_ = 2; // 0=Off, 1=Low, 2=Medium, 3=High
    Shader pbrShader_{};
    int locSunDir_ = -1, locSunColor_ = -1, locAmbient_ = -1;
    int locViewPos_ = -1, locFogColor_ = -1, locFogDensity_ = -1;
    int locWetness_ = -1, locRoughness_ = -1;
    int locAlbedoMap_ = -1, locNormalMap_ = -1, locRoughnessMap_ = -1;
    int locUsePbrMaps_ = -1, locPbrUvScale_ = -1, locPbrBlend_ = -1;
    mutable float lastRoughness_ = -1.0f;
    mutable int lastPbrSetIdx_ = -2;
    mutable int lastStateSwitches_ = 0;
    bool pbrLoaded_ = false;
    bool initialized_ = false;
};

} // namespace lf::world
