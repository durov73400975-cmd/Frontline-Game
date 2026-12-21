#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "raylib.h"

namespace lf::character {

// Realistic PBR-style material classes used by custom GLSL shader
enum class MaterialClass : uint8_t {
    Fabric = 0,         // Uniform cloth (matte, soft wrap diffuse)
    NylonGear = 1,      // Plate carrier, backpack, pouches (Cordura)
    PaintedMetal = 2,   // Helmet shell, weapon receiver, buckles
    PolymerPlastic = 3, // Handguard, goggles frame, knee pads
    GlassLens = 4,      // Goggle lenses, NVG optics
    Skin = 5            // Face, neck, wrists
};

struct MaterialParams {
    float roughness = 0.85f;
    float metallic = 0.0f;
};

// Individual modular equipment slots (can be replaced independently at runtime)
enum class GearSlot : uint8_t {
    Helmet = 0,
    Vest = 1,
    Backpack = 2,
    Goggles = 3,
    Pouches = 4,
    Gloves = 5,
    Count
};

constexpr size_t kGearSlotCount = static_cast<size_t>(GearSlot::Count);

// Per-character modular equipment selection (by asset ID)
struct EquipmentLoadout {
    std::string helmetId = "fast_highcut";
    std::string vestId = "plate_carrier";
    std::string backpackId = "assault_20l";
    std::string gogglesId = "flipped_up";
    std::string pouchId = "rifle_mag_3x";
    std::string glovesId = "tactical_gloves";

    void SetSlot(GearSlot slot, const std::string& id) {
        switch (slot) {
            case GearSlot::Helmet:   helmetId = id; break;
            case GearSlot::Vest:     vestId = id; break;
            case GearSlot::Backpack: backpackId = id; break;
            case GearSlot::Goggles:  gogglesId = id; break;
            case GearSlot::Pouches:  pouchId = id; break;
            case GearSlot::Gloves:   glovesId = id; break;
            default: break;
        }
    }

    const std::string& GetSlot(GearSlot slot) const {
        switch (slot) {
            case GearSlot::Helmet:   return helmetId;
            case GearSlot::Vest:     return vestId;
            case GearSlot::Backpack: return backpackId;
            case GearSlot::Goggles:  return gogglesId;
            case GearSlot::Pouches:  return pouchId;
            case GearSlot::Gloves:   return glovesId;
            default: return helmetId;
        }
    }
};

// Resolved bone indices inside a loaded GLB/GLTF skeletal rig
struct RigBoneMap {
    int root = -1;
    int pelvis = -1;
    int spine = -1;
    int chest = -1;
    int neck = -1;
    int head = -1;
    int handR = -1;
    int handL = -1;
    int forearmR = -1;
    int forearmL = -1;
    int footL = -1;
    int footR = -1;

    bool IsValid() const { return head >= 0 || chest >= 0 || handR >= 0; }
};

// A loaded GLB/GLTF mesh asset with optional skeletal animations & bone map
struct GltfCharacterAsset {
    std::string path;
    Model model{};
    ModelAnimation* animations = nullptr;
    int animCount = 0;
    RigBoneMap bones{};
    // Maps animation state index (0..15) -> index inside animations[] (-1 if missing)
    std::array<int, 16> stateToClip{};
    bool loaded = false;

    GltfCharacterAsset() { stateToClip.fill(-1); }
};

// A loaded modular gear attachment GLB/GLTF model
struct GltfGearAsset {
    std::string id;
    std::string path;
    GearSlot slot = GearSlot::Helmet;
    MaterialClass matClass = MaterialClass::NylonGear;
    Model model{};
    Vector3 socketOffset{};
    Vector3 socketRotDeg{};
    float scale = 1.0f;
    bool loaded = false;
};

// Lightweight per-character animation clip playback state (for both 1P and 3P)
struct GltfAnimPlayback {
    int activeClipIdx = -1;
    float currentFrame = 0.0f;
    int prevClipIdx = -1;
    float prevFrame = 0.0f;
    float blendWeight = 1.0f;     // 0=previous clip, 1=active clip (smooth cross-fade)
    float blendDuration = 0.18f;  // seconds to cross-fade between clips
    float playbackSpeed = 1.0f;
    uint8_t lastState = 0;
    int frameSkipAccum = 0;
};

// Diagnostic summary of what real assets loaded vs. what files are still missing
struct GltfAssetReport {
    int factionsLoaded = 0;
    int factionsTotal = 3;
    bool fpArmsLoaded = false;
    int totalAnimClips = 0;
    int gearModelsLoaded = 0;
    int gearModelsAttempted = 0;
    bool pbrShaderLoaded = false;
    std::vector<std::string> missingFiles;
};

class GltfCharacterManager {
public:
    void Init(const std::string& assetRoot = "assets");
    void Shutdown();

    bool IsInitialized() const { return initialized_; }
    bool HasFactionRig(int faction) const;
    bool HasFirstPersonRig() const { return fpArms_.loaded; }
    bool HasPbrShader() const { return pbrShaderLoaded_; }
    const GltfAssetReport& GetReport() const { return report_; }

    static MaterialParams GetMaterialParams(MaterialClass mc);

    // Advance clip animation and evaluate animated world-space transform for a specific bone
    void UpdatePlayback(const GltfCharacterAsset& asset,
                        GltfAnimPlayback& playback,
                        uint8_t animState,
                        float speed,
                        float dt,
                        bool loop,
                        int lodTier);

    bool GetAnimatedBoneWorldMatrix(const GltfCharacterAsset& asset,
                                    const GltfAnimPlayback& playback,
                                    int boneIndex,
                                    const Matrix& entityWorldMat,
                                    Matrix& outBoneWorldMat) const;

    // Bind PBR shader uniforms before drawing character/gear meshes
    // Store live scene lighting from EnvironmentSystem so soldiers/gear match world PBR & time-of-day
    void SetSceneLighting(const Vector3& sunDir, Color sunCol, Color ambientCol,
                          Color fogCol, float fogDensity);

    // Store live scene lighting from EnvironmentSystem so soldiers/gear match world PBR & time-of-day
    void SetSceneLighting(const Vector3& sunDir, Color sunCol, Color ambientCol,
                          Color fogCol, float fogDensity);

    void ApplyPbrUniforms(const Vector3& cameraPos,
                          const Vector3& sunDir,
                          Color sunCol,
                          Color ambientCol,
                          Color fogCol,
                          float fogDensity,
                          MaterialClass matClass,
                          float hitFlash) const;

    // Draw a loaded 3P GLB/GLTF character rig with swappable modular gear & weapon socket
    bool DrawSoldierGltf(int faction,
                         const EquipmentLoadout& loadout,
                         const Vector3& pos,
                         float yawRad,
                         float scale,
                         uint8_t animState,
                         float speed,
                         float hitFlash,
                         const Vector3& cameraPos,
                         int weaponCategory,
                         int lodTier,
                         GltfAnimPlayback& playback,
                         float dt);

    // Draw a loaded 1P GLB/GLTF arms rig synced to weapon animation state
    bool DrawFirstPersonRigGltf(const Vector3& eyePos,
                                const Vector3& aimDir,
                                uint8_t animState,
                                float reloadProgress,
                                float dt,
                                const Vector3& cameraPos,
                                GltfAnimPlayback& playback);

    // Draw an individual gear slot model attached to a world matrix (e.g. bone socket)
    bool DrawGearSlotAttachment(GearSlot slot,
                                const std::string& itemId,
                                const Matrix& socketWorldMat,
                                const Vector3& cameraPos,
                                float hitFlash) const;

    const GltfGearAsset* FindGearAsset(GearSlot slot, const std::string& itemId) const;
    std::vector<std::string> GetAvailableGearIds(GearSlot slot) const;

private:
    void LoadShaderAssets(const std::string& assetRoot);
    void LoadRigAsset(GltfCharacterAsset& out, const std::string& path, const std::string& animPath = "");
    void UnloadRigAsset(GltfCharacterAsset& asset);
    void MapBones(GltfCharacterAsset& asset);
    void MapAnimationClips(GltfCharacterAsset& asset);
    void LoadGearCatalog(const std::string& assetRoot);
    void RegisterGearAsset(GearSlot slot,
                           const std::string& id,
                           const std::string& path,
                           MaterialClass matClass,
                           Vector3 offset,
                           Vector3 rotDeg,
                           float scale);

    Vector3 sceneSunDir_{0.4f, 0.8f, -0.35f};
    Color sceneSunCol_{255, 245, 224, 255};
    Color sceneAmbientCol_{118, 130, 148, 255};
    Color sceneFogCol_{152, 164, 178, 255};
    float sceneFogDensity_ = 0.0022f;
    Vector3 sceneSunDir_{0.4f, 0.8f, -0.35f};
    Color sceneSunCol_{255, 245, 224, 255};
    Color sceneAmbientCol_{118, 130, 148, 255};
    Color sceneFogCol_{152, 164, 178, 255};
    float sceneFogDensity_ = 0.0022f;
    bool initialized_ = false;
    std::array<GltfCharacterAsset, 3> factionRigs_{}; // 0=ZSU, 1=ATO, 2=RF
    GltfCharacterAsset fpArms_{};
    std::unordered_map<std::string, GltfGearAsset> gearCache_;

    Shader pbrShader_{};
    bool pbrShaderLoaded_ = false;
    int locViewPos_ = -1;
    int locSunDir_ = -1;
    int locSunColor_ = -1;
    int locAmbientColor_ = -1;
    int locFogColor_ = -1;
    int locFogDensity_ = -1;
    int locRoughness_ = -1;
    int locMetallic_ = -1;
    int locHitFlash_ = -1;

    GltfAssetReport report_{};
};

} // namespace lf::character
