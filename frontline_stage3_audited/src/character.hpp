#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "character_gltf.hpp"
#include "raylib.h"

namespace lf::character {

// Surface types for realistic footstep audio & ground response
enum class TerrainSurface : int {
    Asphalt = 0,
    Dirt = 1,
    Grass = 2,
    Mud = 3,
    Water = 4,
    Rubble = 5
};

// High-level character animation state (synced over network as uint8_t)
enum class AnimState : uint8_t {
    Idle = 0,
    Walk = 1,
    Jog = 2,
    Sprint = 3,
    CrouchIdle = 4,
    CrouchWalk = 5,
    ProneIdle = 6,
    ProneCrawl = 7,
    Airborne = 8,
    Reload = 9,
    Interact = 10,
    VehicleEnter = 11,
    VehicleExit = 12,
    Seated = 13,
    Treating = 14,
    Dead = 15
};

// Movement speed tiers
enum class SpeedTier : uint8_t {
    SlowWalk = 0,
    Walk = 1,
    Jog = 2,
    Sprint = 3
};

// 21-bone anatomical humanoid skeleton (1.78m standing height)
enum class BoneId : uint8_t {
    Root = 0,
    Pelvis,
    SpineLower,
    SpineUpper,
    Chest,
    Neck,
    Head,
    ClavicleL,
    UpperArmL,
    ForearmL,
    HandL,
    ClavicleR,
    UpperArmR,
    ForearmR,
    HandR,
    ThighL,
    ShinL,
    FootL,
    ThighR,
    ShinR,
    FootR,
    Count
};

constexpr size_t kBoneCount = static_cast<size_t>(BoneId::Count);

enum class HelmetStyle : uint8_t {
    FastHighCut = 0,
    FastNVG = 1,
    MichAch = 2,
    HeavyVisor = 3
};

enum class VestStyle : uint8_t {
    PlateCarrier = 0,
    ChestRig = 1,
    HeavyIOTV = 2
};

enum class BackpackStyle : uint8_t {
    None = 0,
    Assault20L = 1,
    RadioPack = 2,
    MedicPack = 3,
    Bergen45L = 4
};

enum class GoggleStyle : uint8_t {
    FlippedUp = 0,
    Tinted = 1,
    Clear = 2,
    Worn = 3
};

// Modular equipment / uniform preset (6 presets, synced via profile & network)
struct LoadoutKit {
    int presetId = 0;
    const char* name = "Rifleman";
    Color uniformPrimary{};
    Color uniformSecondary{};
    Color uniformShadow{};
    Color vestColor{};
    Color pouchColor{};
    Color helmetColor{};
    Color backpackColor{};
    Color gloveColor{};
    Color bootColor{};
    Color kneePadColor{};
    Color balaclavaColor{};
    Color patchColor{};
    HelmetStyle helmet = HelmetStyle::FastHighCut;
    VestStyle vest = VestStyle::PlateCarrier;
    BackpackStyle backpack = BackpackStyle::Assault20L;
    GoggleStyle goggles = GoggleStyle::FlippedUp;
    bool hasRadioAntenna = false;
    bool hasMedicCross = false;
    bool hasShoulderArmor = false;
    bool hasDropHolster = true;
    int magPouchCount = 3;
};

// Local bone rotation (Euler degrees: X=pitch, Y=yaw, Z=roll) + offset
struct BoneLocal {
    Vector3 offset{};
    Vector3 rotDeg{};
};

// Evaluated world-space pose of a character skeleton
struct SkeletonPose {
    std::array<Vector3, kBoneCount> worldPos{};
    std::array<Matrix, kBoneCount> worldMat{};
    float pelvisBob = 0.0f;
    float stanceBlendCrouch = 0.0f;  // 0=standing, 1=crouching
    float stanceBlendProne = 0.0f;   // 0=upright, 1=prone
    float breathOffset = 0.0f;
    float torsoTwistDeg = 0.0f;
    float headPitchDeg = 0.0f;
    float headYawDeg = 0.0f;
    bool leftFootPlanted = true;
    bool rightFootPlanted = true;
};

// Full render descriptor for a character in 3P (bots, player 3P, remote players, dummies)
struct CharacterRenderDesc {
    Vector3 pos{};
    Vector3 groundNormal{0.0f, 1.0f, 0.0f};
    float yaw = 0.0f;           // body facing yaw (radians)
    float aimYaw = 0.0f;        // head/upper torso look yaw (radians)
    float aimPitch = 0.0f;      // head/upper torso look pitch (radians)
    float walkPhase = 0.0f;     // locomotion cycle phase
    float speed = 0.0f;         // current horizontal speed (m/s)
    float leanAmount = 0.0f;    // -1..+1 tactical lean
    float reloadProgress = 0.0f;// 0..1 when reloading
    float actionProgress = 0.0f;// 0..1 for interact / vehicle enter-exit
    float crouchBlend = 0.0f;   // 0..1 smooth transition
    float proneBlend = 0.0f;    // 0..1 smooth transition
    float hitFlash = 0.0f;      // >0 flashes hit tint
    float hpNorm = 1.0f;        // 0..1 health ratio
    int faction = 0;            // 0=ZSU, 1=ATO, 2=RF
    int gearPreset = 0;         // 0..5
    int variant = 0;            // visual seed for skin tone & subtle kit variation
    int weaponCategory = 0;     // 0=AR, 1=SMG, 2=SG, 3=Sniper, 4=LMG, 5=Pistol, 6=Heavy
    AnimState animState = AnimState::Idle;
    bool isAlly = true;
    bool holdingWeapon = true;
    bool aiming = false;
    bool sprinting = false;
    bool reloading = false;
    bool interacting = false;
    bool inVehicle = false;
    bool dead = false;
    bool useCustomEquipment = false;
    EquipmentLoadout customEquipment{};
    float deltaTime = 0.016f;
    int entityKey = 0; // unique key for per-entity GLTF animation clip playback state
};

// Render descriptor for detailed 1P arms & hands
struct FirstPersonHandsDesc {
    Vector3 eyePos{};
    Vector3 aimDir{0.0f, 0.0f, -1.0f};
    Vector3 gunCenter{};
    float leanAmount = 0.0f;
    float walkPhase = 0.0f;
    float sprintBlend = 0.0f;
    float reloadProgress = 0.0f;
    float interactProgress = 0.0f;
    float inspectWeight = 0.0f;
    float recoilKick = 0.0f;
    float lightMul = 1.0f;
    int faction = 0;
    int gearPreset = 0;
    int weaponCategory = 0;
    bool aiming = false;
    bool reloading = false;
    bool interacting = false;
    bool treating = false;
};

class CharacterSystem {
public:
    void Init();
    void Shutdown();
    bool IsInitialized() const { return initialized_; }

    // Resolve modular loadout kit for a faction (0=ZSU, 1=ATO, 2=RF) and preset (0..5)
    static LoadoutKit BuildLoadoutKit(int faction, int gearPreset, bool isAlly, int variant = 0);
    static const char* GetGearPresetName(int gearPreset);
    static constexpr int GetGearPresetCount() { return 6; }

    // Evaluate anatomical 21-bone skeleton via Forward Kinematics with smooth blending
    static SkeletonPose EvaluateSkeleton(const CharacterRenderDesc& desc);

    // Draw full 3P character with automatic LOD tier selection based on distance & graphicsPreset
    void DrawCharacter3P(const CharacterRenderDesc& desc,
                         const Vector3& cameraPos,
                         float lightMul,
                         int graphicsPreset,
                         float elapsed) const;

    // Draw detailed 1P tactical arms, forearms, stitching cuffs, wristwatch, articulated gloved hands
    void DrawFirstPersonArms(const FirstPersonHandsDesc& desc) const;

    // Compute terrain surface normal for ground slope alignment
    static Vector3 SampleNormalFromHeights(float hC, float hL, float hR, float hD, float hU, float step = 0.55f);

    // Quantize / dequantize animation phase for compact network sync
    static uint8_t PackAnimPhase(float phaseRad);
    static float UnpackAnimPhase(uint8_t packed);

    // Performance counters
    void ResetFrameStats() { drawnLod0_ = drawnLod1_ = drawnLod2_ = 0; }
    int GetDrawnLod0() const { return drawnLod0_; }
    int GetDrawnLod1() const { return drawnLod1_; }
    int GetDrawnLod2() const { return drawnLod2_; }

    // Real GLB/GLTF rig & modular gear accessors
    bool IsUsingGltfRig(int faction) const { return gltf_.HasFactionRig(faction); }
    bool IsUsingFirstPersonGltfRig() const { return gltf_.HasFirstPersonRig(); }
    const GltfAssetReport& GetGltfAssetReport() const { return gltf_.GetReport(); }
    GltfCharacterManager& GetGltfManager() { return gltf_; }
    const GltfCharacterManager& GetGltfManager() const { return gltf_; }
    static EquipmentLoadout PresetToEquipmentLoadout(int gearPreset);

private:
    static Texture2D GenerateFabricTexture(Color base, Color camoA, Color camoB, Color seamCol, int seed);
    void DrawUniformPart(const Matrix& boneMat, Vector3 localOffset, Vector3 size, Color col, int texIdx, bool useTex) const;
    void DrawArmorPlate(const Matrix& boneMat, Vector3 localOffset, Vector3 size, Color col) const;
    void DrawWeapon3P(const Matrix& handMat, int weaponCategory, Color metalDark, Color metalTrim, Color woodOrPoly) const;

    bool initialized_ = false;
    // 0=ZSU, 1=ATO, 2=RF, 3=Urban, 4=Desert
    std::array<Texture2D, 5> fabricTextures_{};
    bool hasTextures_ = false;

    mutable int drawnLod0_ = 0;
    mutable int drawnLod1_ = 0;
    mutable int drawnLod2_ = 0;
    mutable GltfCharacterManager gltf_{};
    mutable std::unordered_map<int, GltfAnimPlayback> entityPlaybacks_{};
    mutable GltfAnimPlayback fpPlayback_{};
};

} // namespace lf::character
