#include "character_gltf.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace lf::character {

namespace {

std::string ToLowerAscii(const char* s) {
    std::string out;
    if (!s) return out;
    out.reserve(64);
    for (const char* p = s; *p != '\0'; ++p) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*p))));
    }
    return out;
}

bool ContainsAny(const std::string& hay, std::initializer_list<const char*> needles) {
    for (const char* n : needles) {
        if (hay.find(n) != std::string::npos) return true;
    }
    return false;
}

std::string MakeGearKey(GearSlot slot, const std::string& id) {
    return std::to_string(static_cast<int>(slot)) + ":" + id;
}

Matrix TransformToMatrix(const Transform& tr) {
    Matrix s = MatrixScale(tr.scale.x, tr.scale.y, tr.scale.z);
    Matrix r = QuaternionToMatrix(tr.rotation);
    Matrix t = MatrixTranslate(tr.translation.x, tr.translation.y, tr.translation.z);
    return MatrixMultiply(MatrixMultiply(s, r), t);
}

void DrawModelWithMatrix(const Model& model, const Matrix& worldMat, Color tint) {
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(worldMat));
    DrawModel(model, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
    rlPopMatrix();
}

} // namespace

MaterialParams GltfCharacterManager::GetMaterialParams(MaterialClass mc) {
    switch (mc) {
        case MaterialClass::Fabric:         return {0.88f, 0.00f};
        case MaterialClass::NylonGear:      return {0.78f, 0.04f};
        case MaterialClass::PaintedMetal:   return {0.38f, 0.72f};
        case MaterialClass::PolymerPlastic: return {0.46f, 0.08f};
        case MaterialClass::GlassLens:      return {0.08f, 0.15f};
        case MaterialClass::Skin:           return {0.68f, 0.00f};
    }
    return {0.82f, 0.0f};
}

void GltfCharacterManager::LoadShaderAssets(const std::string& assetRoot) {
#if defined(PLATFORM_ANDROID)
    const std::string vsPath = assetRoot + "/shaders/character_pbr_es2.vs";
    const std::string fsPath = assetRoot + "/shaders/character_pbr_es2.fs";
#else
    const std::string vsPath = assetRoot + "/shaders/character_pbr.vs";
    const std::string fsPath = assetRoot + "/shaders/character_pbr.fs";
#endif

    if (!FileExists(vsPath.c_str()) || !FileExists(fsPath.c_str())) {
        if (!FileExists(vsPath.c_str())) report_.missingFiles.push_back(vsPath);
        if (!FileExists(fsPath.c_str())) report_.missingFiles.push_back(fsPath);
        pbrShaderLoaded_ = false;
        return;
    }

    pbrShader_ = LoadShader(vsPath.c_str(), fsPath.c_str());
    pbrShaderLoaded_ = (pbrShader_.id > 0);
    if (pbrShaderLoaded_) {
        locViewPos_      = GetShaderLocation(pbrShader_, "viewPos");
        locSunDir_       = GetShaderLocation(pbrShader_, "sunDir");
        locSunColor_     = GetShaderLocation(pbrShader_, "sunColor");
        locAmbientColor_ = GetShaderLocation(pbrShader_, "ambientColor");
        locFogColor_     = GetShaderLocation(pbrShader_, "fogColor");
        locFogDensity_   = GetShaderLocation(pbrShader_, "fogDensity");
        locRoughness_    = GetShaderLocation(pbrShader_, "uRoughness");
        locMetallic_     = GetShaderLocation(pbrShader_, "uMetallic");
        locHitFlash_     = GetShaderLocation(pbrShader_, "uHitFlash");
        report_.pbrShaderLoaded = true;
    }
}

void GltfCharacterManager::MapBones(GltfCharacterAsset& asset) {
    asset.bones = {};
    if (!asset.loaded || asset.model.boneCount <= 0 || asset.model.bones == nullptr) return;

    for (int i = 0; i < asset.model.boneCount; ++i) {
        std::string n = ToLowerAscii(asset.model.bones[i].name);
        if (asset.bones.root < 0 && ContainsAny(n, {"root", "armature"})) asset.bones.root = i;
        else if (asset.bones.pelvis < 0 && ContainsAny(n, {"hips", "pelvis"})) asset.bones.pelvis = i;
        else if (asset.bones.chest < 0 && ContainsAny(n, {"chest", "upperchest", "spineupper", "spine2", "spine_03"})) asset.bones.chest = i;
        else if (asset.bones.spine < 0 && ContainsAny(n, {"spinelower", "spine1", "spine_02", "spine"})) asset.bones.spine = i;
        else if (asset.bones.neck < 0 && ContainsAny(n, {"neck"})) asset.bones.neck = i;
        else if (asset.bones.head < 0 && ContainsAny(n, {"head"})) asset.bones.head = i;
        else if (asset.bones.handR < 0 && ContainsAny(n, {"righthand", "handr", "hand_r", "hand.r", "wrist_r"})) asset.bones.handR = i;
        else if (asset.bones.handL < 0 && ContainsAny(n, {"lefthand", "handl", "hand_l", "hand.l", "wrist_l"})) asset.bones.handL = i;
        else if (asset.bones.forearmR < 0 && ContainsAny(n, {"rightforearm", "forearmr", "lowerarm_r", "forearm.r"})) asset.bones.forearmR = i;
        else if (asset.bones.forearmL < 0 && ContainsAny(n, {"leftforearm", "forearml", "lowerarm_l", "forearm.l"})) asset.bones.forearmL = i;
        else if (asset.bones.footL < 0 && ContainsAny(n, {"leftfoot", "footl", "foot_l", "foot.l"})) asset.bones.footL = i;
        else if (asset.bones.footR < 0 && ContainsAny(n, {"rightfoot", "footr", "foot_r", "foot.r"})) asset.bones.footR = i;
    }
}

void GltfCharacterManager::MapAnimationClips(GltfCharacterAsset& asset) {
    asset.stateToClip.fill(-1);
    if (!asset.animations || asset.animCount <= 0) return;

    auto match = [&](int stateIdx, std::initializer_list<const char*> keys) {
        for (int i = 0; i < asset.animCount; ++i) {
            std::string n = ToLowerAscii(asset.animations[i].name);
            if (ContainsAny(n, keys)) {
                asset.stateToClip[stateIdx] = i;
                return;
            }
        }
    };

    // Match AnimState enum values (0..15)
    match(0,  {"idle", "stand_idle", "rifle_idle"});
    match(1,  {"walk_fwd", "walk", "patrol"});
    match(2,  {"jog", "run_fwd", "run"});
    match(3,  {"sprint", "fast_run"});
    match(4,  {"crouch_idle", "crouching_idle"});
    match(5,  {"crouch_walk", "crouch_run", "crouch_fwd"});
    match(6,  {"prone_idle", "prone"});
    match(7,  {"prone_crawl", "crawl"});
    match(8,  {"jump", "air", "fall"});
    match(9,  {"reload"});
    match(10, {"interact", "pickup", "use"});
    match(11, {"enter_vehicle", "vehicle_enter", "mount"});
    match(12, {"exit_vehicle", "vehicle_exit", "dismount"});
    match(13, {"seated", "sit", "drive"});
    match(14, {"treat", "heal", "bandage"});
    match(15, {"dead", "death", "die"});

    // Ensure every state has at least Idle (or clip 0) fallback so no character freezes in T-pose
    int fallback = (asset.stateToClip[0] >= 0) ? asset.stateToClip[0] : 0;
    for (int& idx : asset.stateToClip) {
        if (idx < 0) idx = fallback;
    }
}

void GltfCharacterManager::LoadRigAsset(GltfCharacterAsset& out, const std::string& path, const std::string& animPath) {
    out = GltfCharacterAsset{};
    out.path = path;

    if (!FileExists(path.c_str())) {
        report_.missingFiles.push_back(path);
        return;
    }

    out.model = LoadModel(path.c_str());
    if (out.model.meshCount <= 0) {
        report_.missingFiles.push_back(path);
        return;
    }
    out.loaded = true;

    // Bind PBR shader to all materials on the loaded model
    if (pbrShaderLoaded_ && out.model.materials != nullptr) {
        for (int m = 0; m < out.model.materialCount; ++m) {
            out.model.materials[m].shader = pbrShader_;
        }
    }

    // Load skeletal animation clips from separate anim file if provided, else from the GLB itself
    const std::string& clipSrc = (!animPath.empty() && FileExists(animPath.c_str())) ? animPath : path;
    int animCount = 0;
    out.animations = LoadModelAnimations(clipSrc.c_str(), &animCount);
    out.animCount = (out.animations != nullptr) ? animCount : 0;
    report_.totalAnimClips += out.animCount;

    MapBones(out);
    MapAnimationClips(out);
}

void GltfCharacterManager::UnloadRigAsset(GltfCharacterAsset& asset) {
    if (asset.animations != nullptr && asset.animCount > 0) {
        UnloadModelAnimations(asset.animations, asset.animCount);
        asset.animations = nullptr;
        asset.animCount = 0;
    }
    if (asset.loaded) {
        UnloadModel(asset.model);
        asset.model = {};
        asset.loaded = false;
    }
}

void GltfCharacterManager::RegisterGearAsset(GearSlot slot,
                                             const std::string& id,
                                             const std::string& path,
                                             MaterialClass matClass,
                                             Vector3 offset,
                                             Vector3 rotDeg,
                                             float scale) {
    report_.gearModelsAttempted++;
    GltfGearAsset gear{};
    gear.id = id;
    gear.path = path;
    gear.slot = slot;
    gear.matClass = matClass;
    gear.socketOffset = offset;
    gear.socketRotDeg = rotDeg;
    gear.scale = scale;

    if (FileExists(path.c_str())) {
        gear.model = LoadModel(path.c_str());
        if (gear.model.meshCount > 0) {
            if (pbrShaderLoaded_ && gear.model.materials != nullptr) {
                for (int m = 0; m < gear.model.materialCount; ++m) {
                    gear.model.materials[m].shader = pbrShader_;
                }
            }
            gear.loaded = true;
            report_.gearModelsLoaded++;
        }
    } else {
        report_.missingFiles.push_back(path);
    }

    gearCache_[MakeGearKey(slot, id)] = std::move(gear);
}

void GltfCharacterManager::LoadGearCatalog(const std::string& assetRoot) {
    const std::string g = assetRoot + "/models/gear/";
    // Helmets (attached to Head bone)
    RegisterGearAsset(GearSlot::Helmet, "fast_highcut", g + "helmets/fast_highcut.glb", MaterialClass::PaintedMetal, {0.0f, 0.08f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Helmet, "fast_nvg",     g + "helmets/fast_nvg.glb",     MaterialClass::PaintedMetal, {0.0f, 0.08f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Helmet, "mich_ach",     g + "helmets/mich_ach.glb",     MaterialClass::PaintedMetal, {0.0f, 0.08f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Helmet, "heavy_visor",  g + "helmets/heavy_visor.glb",  MaterialClass::PaintedMetal, {0.0f, 0.08f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Helmet, "cap_civilian", g + "helmets/cap_civilian.glb", MaterialClass::Fabric, {0.0f, 0.09f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Helmet, "beanie_knit",  g + "helmets/beanie_knit.glb",  MaterialClass::Fabric, {0.0f, 0.08f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Helmet, "boonie_hat",   g + "helmets/boonie_hat.glb",   MaterialClass::Fabric, {0.0f, 0.09f, 0.0f}, {0,0,0}, 1.0f);

    // Body armor / plate carriers (attached to Chest bone)
    RegisterGearAsset(GearSlot::Vest, "plate_carrier",  g + "vests/plate_carrier.glb",  MaterialClass::NylonGear, {0.0f, -0.04f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Vest, "chest_rig",      g + "vests/chest_rig.glb",      MaterialClass::NylonGear, {0.0f, -0.04f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Vest, "iotv_heavy",     g + "vests/iotv_heavy.glb",     MaterialClass::NylonGear, {0.0f, -0.04f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Vest, "winter_jacket",  g + "vests/winter_jacket.glb",  MaterialClass::Fabric, {0.0f, -0.04f, 0.0f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Vest, "field_hoodie",   g + "vests/field_hoodie.glb",   MaterialClass::Fabric, {0.0f, -0.04f, 0.0f}, {0,0,0}, 1.0f);

    // Backpacks (attached to Chest bone rear)
    RegisterGearAsset(GearSlot::Backpack, "assault_20l", g + "backpacks/assault_20l.glb", MaterialClass::NylonGear, {0.0f, -0.02f, 0.18f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Backpack, "radio_pack",  g + "backpacks/radio_pack.glb",  MaterialClass::NylonGear, {0.0f, -0.02f, 0.18f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Backpack, "medic_pack",  g + "backpacks/medic_pack.glb",  MaterialClass::NylonGear, {0.0f, -0.02f, 0.18f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Backpack, "bergen_45l",  g + "backpacks/bergen_45l.glb",  MaterialClass::NylonGear, {0.0f, -0.02f, 0.21f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Backpack, "urban_daypack", g + "backpacks/urban_daypack.glb", MaterialClass::Fabric, {0.0f, -0.02f, 0.16f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Backpack, "duffel_bag",    g + "backpacks/duffel_bag.glb",    MaterialClass::Fabric, {0.0f, -0.02f, 0.18f}, {0,0,0}, 1.0f);

    // Goggles / Eyewear (attached to Head bone)
    RegisterGearAsset(GearSlot::Goggles, "flipped_up", g + "goggles/flipped_up.glb", MaterialClass::GlassLens, {0.0f, 0.11f, -0.14f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Goggles, "tinted",     g + "goggles/tinted.glb",     MaterialClass::GlassLens, {0.0f, 0.04f, -0.14f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Goggles, "clear",      g + "goggles/clear.glb",      MaterialClass::GlassLens, {0.0f, 0.04f, -0.14f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Goggles, "sunglasses_aviator", g + "goggles/sunglasses_aviator.glb", MaterialClass::GlassLens, {0.0f, 0.04f, -0.135f}, {0,0,0}, 1.0f);

    // Magazine & utility pouches (attached to Chest front)
    RegisterGearAsset(GearSlot::Pouches, "rifle_mag_3x", g + "pouches/rifle_mag_3x.glb", MaterialClass::NylonGear, {0.0f, -0.10f, -0.16f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Pouches, "heavy_mag_4x", g + "pouches/heavy_mag_4x.glb", MaterialClass::NylonGear, {0.0f, -0.10f, -0.17f}, {0,0,0}, 1.0f);
    RegisterGearAsset(GearSlot::Pouches, "medic_ifak",   g + "pouches/medic_ifak.glb",   MaterialClass::NylonGear, {0.0f, -0.10f, -0.16f}, {0,0,0}, 1.0f);

    // Tactical gloves (attached to HandL / HandR)
    RegisterGearAsset(GearSlot::Gloves, "tactical_gloves", g + "gloves/tactical_gloves.glb", MaterialClass::PolymerPlastic, {0.0f, 0.0f, 0.0f}, {0,0,0}, 1.0f);
}

void GltfCharacterManager::Init(const std::string& assetRoot) {
    if (initialized_) return;
    report_ = {};

    if (!IsWindowReady()) {
        initialized_ = true;
        return;
    }

    LoadShaderAssets(assetRoot);

    const std::string cDir = assetRoot + "/models/characters/";
    const std::string animShared = assetRoot + "/animations/humanoid/soldier_anims.glb";

    LoadRigAsset(factionRigs_[0], cDir + "zsu_soldier.glb", animShared);
    LoadRigAsset(factionRigs_[1], cDir + "ato_soldier.glb", animShared);
    LoadRigAsset(factionRigs_[2], cDir + "rf_soldier.glb",  animShared);

    report_.factionsLoaded = 0;
    for (const auto& r : factionRigs_) {
        if (r.loaded) report_.factionsLoaded++;
    }

    LoadRigAsset(fpArms_, cDir + "fp_arms.glb", assetRoot + "/animations/humanoid/fp_arms_anims.glb");
    report_.fpArmsLoaded = fpArms_.loaded;

    LoadGearCatalog(assetRoot);
    initialized_ = true;
}

void GltfCharacterManager::Shutdown() {
    for (auto& r : factionRigs_) UnloadRigAsset(r);
    UnloadRigAsset(fpArms_);

    for (auto& kv : gearCache_) {
        if (kv.second.loaded) {
            UnloadModel(kv.second.model);
            kv.second.loaded = false;
        }
    }
    gearCache_.clear();

    if (pbrShaderLoaded_) {
        UnloadShader(pbrShader_);
        pbrShader_ = {};
        pbrShaderLoaded_ = false;
    }
    initialized_ = false;
}

bool GltfCharacterManager::HasFactionRig(int faction) const {
    int f = ((faction % 3) + 3) % 3;
    return factionRigs_[f].loaded;
}

void GltfCharacterManager::UpdatePlayback(const GltfCharacterAsset& asset,
                                          GltfAnimPlayback& playback,
                                          uint8_t animState,
                                          float speed,
                                          float dt,
                                          bool loop,
                                          int lodTier) {
    if (!asset.loaded || asset.animations == nullptr || asset.animCount <= 0) return;

    int targetClip = (animState < asset.stateToClip.size()) ? asset.stateToClip[animState] : 0;
    if (targetClip < 0 || targetClip >= asset.animCount) targetClip = 0;

    if (targetClip != playback.activeClipIdx) {
        playback.prevClipIdx = playback.activeClipIdx;
        playback.prevFrame = playback.currentFrame;
        playback.activeClipIdx = targetClip;
        playback.currentFrame = 0.0f;
        playback.blendWeight = (playback.prevClipIdx >= 0) ? 0.0f : 1.0f;
        // Snappier cross-fades for combat/jump/death, smoother for relaxed locomotion
        const bool snappy = (animState == 8 || animState == 9 || animState == 10 || animState == 15);
        playback.blendDuration = snappy ? 0.11f : 0.22f;
        playback.lastState = animState;
    }

    const ModelAnimation& anim = asset.animations[targetClip];
    if (anim.frameCount <= 0) return;

    // Distance-based animation throttling for Windows + Android FPS stability
    playback.frameSkipAccum++;
    int skipStep = (lodTier <= 0) ? 1 : (lodTier == 1 ? 2 : (lodTier == 2 ? 4 : 6));
    float strideMul = 1.0f;
    if (animState == 1 || animState == 2 || animState == 3 || animState == 5 || animState == 7) {
        strideMul = std::clamp(speed > 0.15f ? (0.68f + speed * 0.16f) : 0.85f, 0.55f, 2.35f);
    }
    float fps = 30.0f * strideMul;
    playback.currentFrame += dt * fps;

    if (loop) {
        while (playback.currentFrame >= static_cast<float>(anim.frameCount)) {
            playback.currentFrame -= static_cast<float>(anim.frameCount);
        }
    } else {
        playback.currentFrame = std::min(playback.currentFrame, static_cast<float>(anim.frameCount - 1));
    }

    // Advance cross-fade blend weight
    if (playback.blendWeight < 1.0f) {
        playback.blendWeight = std::min(1.0f, playback.blendWeight + dt / std::max(0.05f, playback.blendDuration));
    }

    if ((playback.frameSkipAccum % skipStep) == 0) {
        UpdateModelAnimation(asset.model, anim, static_cast<int>(playback.currentFrame));
    }
}

bool GltfCharacterManager::GetAnimatedBoneWorldMatrix(const GltfCharacterAsset& asset,
                                                      const GltfAnimPlayback& playback,
                                                      int boneIndex,
                                                      const Matrix& entityWorldMat,
                                                      Matrix& outBoneWorldMat) const {
    if (!asset.loaded || boneIndex < 0 || boneIndex >= asset.model.boneCount) return false;
    if (asset.animations == nullptr || playback.activeClipIdx < 0 || playback.activeClipIdx >= asset.animCount) {
        outBoneWorldMat = entityWorldMat;
        return true;
    }
    const ModelAnimation& anim = asset.animations[playback.activeClipIdx];
    if (anim.frameCount <= 0 || anim.framePoses == nullptr) {
        outBoneWorldMat = entityWorldMat;
        return true;
    }
    int frame = std::clamp(static_cast<int>(playback.currentFrame), 0, anim.frameCount - 1);
    Transform finalTr = anim.framePoses[frame][boneIndex];

    // Smooth cross-fade interpolation (Vector3Lerp + QuaternionSlerp) for socket attachments
    if (playback.blendWeight < 0.999f && playback.prevClipIdx >= 0 && playback.prevClipIdx < asset.animCount) {
        const ModelAnimation& prevAnim = asset.animations[playback.prevClipIdx];
        if (prevAnim.frameCount > 0 && prevAnim.framePoses != nullptr && boneIndex < prevAnim.boneCount) {
            int pFrame = std::clamp(static_cast<int>(playback.prevFrame), 0, prevAnim.frameCount - 1);
            const Transform& prevTr = prevAnim.framePoses[pFrame][boneIndex];
            float w = playback.blendWeight;
            finalTr.translation = Vector3Lerp(prevTr.translation, finalTr.translation, w);
            finalTr.rotation = QuaternionSlerp(prevTr.rotation, finalTr.rotation, w);
            finalTr.scale = Vector3Lerp(prevTr.scale, finalTr.scale, w);
        }
    }

    Matrix boneLocal = TransformToMatrix(finalTr);
    outBoneWorldMat = MatrixMultiply(boneLocal, entityWorldMat);
    return true;
}

void GltfCharacterManager::SetSceneLighting(const Vector3& sunDir, Color sunCol, Color ambientCol,
                                            Color fogCol, float fogDensity) {
    float len = std::sqrt(sunDir.x * sunDir.x + sunDir.y * sunDir.y + sunDir.z * sunDir.z);
    sceneSunDir_ = (len > 1e-4f) ? Vector3{sunDir.x / len, sunDir.y / len, sunDir.z / len}
                                 : Vector3{0.4f, 0.8f, -0.35f};
    sceneSunCol_ = sunCol;
    sceneAmbientCol_ = ambientCol;
    sceneFogCol_ = fogCol;
    sceneFogDensity_ = fogDensity;
}

void GltfCharacterManager::ApplyPbrUniforms(const Vector3& cameraPos,
                                            const Vector3& sunDir,
                                            Color sunCol,
                                            Color ambientCol,
                                            Color fogCol,
                                            float fogDensity,
                                            MaterialClass matClass,
                                            float hitFlash) const {
    if (!pbrShaderLoaded_) return;
    MaterialParams mp = GetMaterialParams(matClass);
    float vPos[3] = {cameraPos.x, cameraPos.y, cameraPos.z};
    float sDir[3] = {sunDir.x, sunDir.y, sunDir.z};
    float sCol[3] = {sunCol.r / 255.0f, sunCol.g / 255.0f, sunCol.b / 255.0f};
    float aCol[3] = {ambientCol.r / 255.0f, ambientCol.g / 255.0f, ambientCol.b / 255.0f};
    float fCol[3] = {fogCol.r / 255.0f, fogCol.g / 255.0f, fogCol.b / 255.0f};

    if (locViewPos_ >= 0)      SetShaderValue(pbrShader_, locViewPos_, vPos, SHADER_UNIFORM_VEC3);
    if (locSunDir_ >= 0)       SetShaderValue(pbrShader_, locSunDir_, sDir, SHADER_UNIFORM_VEC3);
    if (locSunColor_ >= 0)     SetShaderValue(pbrShader_, locSunColor_, sCol, SHADER_UNIFORM_VEC3);
    if (locAmbientColor_ >= 0) SetShaderValue(pbrShader_, locAmbientColor_, aCol, SHADER_UNIFORM_VEC3);
    if (locFogColor_ >= 0)     SetShaderValue(pbrShader_, locFogColor_, fCol, SHADER_UNIFORM_VEC3);
    if (locFogDensity_ >= 0)   SetShaderValue(pbrShader_, locFogDensity_, &fogDensity, SHADER_UNIFORM_FLOAT);
    if (locRoughness_ >= 0)    SetShaderValue(pbrShader_, locRoughness_, &mp.roughness, SHADER_UNIFORM_FLOAT);
    if (locMetallic_ >= 0)     SetShaderValue(pbrShader_, locMetallic_, &mp.metallic, SHADER_UNIFORM_FLOAT);
    if (locHitFlash_ >= 0)     SetShaderValue(pbrShader_, locHitFlash_, &hitFlash, SHADER_UNIFORM_FLOAT);
}

const GltfGearAsset* GltfCharacterManager::FindGearAsset(GearSlot slot, const std::string& itemId) const {
    auto it = gearCache_.find(MakeGearKey(slot, itemId));
    if (it == gearCache_.end() || !it->second.loaded) return nullptr;
    return &it->second;
}

std::vector<std::string> GltfCharacterManager::GetAvailableGearIds(GearSlot slot) const {
    std::vector<std::string> ids;
    for (const auto& kv : gearCache_) {
        if (kv.second.slot == slot) {
            ids.push_back(kv.second.id);
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

bool GltfCharacterManager::DrawGearSlotAttachment(GearSlot slot,
                                                   const std::string& itemId,
                                                   const Matrix& socketWorldMat,
                                                   const Vector3& cameraPos,
                                                   float hitFlash) const {
    const GltfGearAsset* gear = FindGearAsset(slot, itemId);
    if (gear == nullptr) return false;

    ApplyPbrUniforms(cameraPos, sceneSunDir_, sceneSunCol_, sceneAmbientCol_,
                     sceneFogCol_, sceneFogDensity_, gear->matClass, hitFlash);

    Matrix local = MatrixMultiply(
        MatrixMultiply(MatrixScale(gear->scale, gear->scale, gear->scale),
                       MatrixRotateXYZ({gear->socketRotDeg.x * DEG2RAD, gear->socketRotDeg.y * DEG2RAD, gear->socketRotDeg.z * DEG2RAD})),
        MatrixTranslate(gear->socketOffset.x, gear->socketOffset.y, gear->socketOffset.z)
    );
    DrawModelWithMatrix(gear->model, MatrixMultiply(local, socketWorldMat), WHITE);
    return true;
}

bool GltfCharacterManager::DrawSoldierGltf(int faction,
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
                                           float dt) {
    (void)weaponCategory;
    int f = ((faction % 3) + 3) % 3;
    const GltfCharacterAsset& asset = factionRigs_[f];
    if (!asset.loaded) return false;

    bool loop = (animState != 8 && animState != 9 && animState != 10 && animState != 11 && animState != 12 && animState != 15);
    UpdatePlayback(asset, playback, animState, speed, dt, loop, lodTier);

    Matrix entityWorld = MatrixMultiply(
        MatrixMultiply(MatrixScale(scale, scale, scale), MatrixRotateY(-yawRad)),
        MatrixTranslate(pos.x, pos.y, pos.z)
    );

    int ph = static_cast<int>(std::floor(pos.x * 3.1f + pos.z * 2.7f + yawRad * 11.0f));
    unsigned char vTint = static_cast<unsigned char>(236 + (std::abs(ph) % 20));
    Color soldierTint = (hitFlash > 0.05f) ? WHITE : Color{vTint, vTint, static_cast<unsigned char>(std::max(218, vTint - 4)), 255};
    ApplyPbrUniforms(cameraPos, sceneSunDir_, sceneSunCol_, sceneAmbientCol_,
                     sceneFogCol_, sceneFogDensity_, MaterialClass::Fabric, hitFlash);
    DrawModelWithMatrix(asset.model, entityWorld, soldierTint);

    // Attach individually swappable modular gear models to animated bone sockets
    if (lodTier <= 1) {
        Matrix headMat = entityWorld;
        Matrix chestMat = entityWorld;
        if (asset.bones.head >= 0) GetAnimatedBoneWorldMatrix(asset, playback, asset.bones.head, entityWorld, headMat);
        if (asset.bones.chest >= 0) GetAnimatedBoneWorldMatrix(asset, playback, asset.bones.chest, entityWorld, chestMat);

        DrawGearSlotAttachment(GearSlot::Helmet,   loadout.helmetId,   headMat,  cameraPos, hitFlash);
        DrawGearSlotAttachment(GearSlot::Goggles,  loadout.gogglesId,  headMat,  cameraPos, hitFlash);
        DrawGearSlotAttachment(GearSlot::Vest,     loadout.vestId,     chestMat, cameraPos, hitFlash);
        DrawGearSlotAttachment(GearSlot::Backpack, loadout.backpackId, chestMat, cameraPos, hitFlash);
        if (lodTier == 0) {
            DrawGearSlotAttachment(GearSlot::Pouches, loadout.pouchId, chestMat, cameraPos, hitFlash);
            if (!loadout.glovesId.empty()) {
                Matrix handLMat = entityWorld;
                Matrix handRMat = entityWorld;
                if (asset.bones.handL >= 0 && GetAnimatedBoneWorldMatrix(asset, playback, asset.bones.handL, entityWorld, handLMat)) {
                    DrawGearSlotAttachment(GearSlot::Gloves, loadout.glovesId, handLMat, cameraPos, hitFlash);
                }
                if (asset.bones.handR >= 0 && GetAnimatedBoneWorldMatrix(asset, playback, asset.bones.handR, entityWorld, handRMat)) {
                    DrawGearSlotAttachment(GearSlot::Gloves, loadout.glovesId, handRMat, cameraPos, hitFlash);
                }
            }
        }
    }
    return true;
}

bool GltfCharacterManager::DrawFirstPersonRigGltf(const Vector3& eyePos,
                                                  const Vector3& aimDir,
                                                  uint8_t animState,
                                                  float reloadProgress,
                                                  float dt,
                                                  const Vector3& cameraPos,
                                                  GltfAnimPlayback& playback) {
    (void)reloadProgress;
    if (!fpArms_.loaded) return false;

    bool loop = (animState != 9 && animState != 10);
    UpdatePlayback(fpArms_, playback, animState, 1.0f, dt, loop, 0);

    Vector3 fwd = Vector3Normalize(aimDir);
    float yaw = std::atan2(fwd.x, -fwd.z);
    float pitch = std::asin(std::clamp(fwd.y, -0.98f, 0.98f));

    Matrix fpWorld = MatrixMultiply(
        MatrixRotateXYZ({pitch, -yaw, 0.0f}),
        MatrixTranslate(eyePos.x, eyePos.y - 0.14f, eyePos.z)
    );

    ApplyPbrUniforms(cameraPos, sceneSunDir_, sceneSunCol_, sceneAmbientCol_,
                     sceneFogCol_, sceneFogDensity_ * 0.5f, MaterialClass::Fabric, 0.0f);
    DrawModelWithMatrix(fpArms_.model, fpWorld, WHITE);
    return true;
}

} // namespace lf::character
