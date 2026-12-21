#include "character.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace lf::character {

namespace {

inline Color ScaleColor(Color c, float mul) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * mul, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * mul, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * mul, 0.0f, 255.0f)),
        c.a
    };
}

inline Color BlendColor(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

inline float ClampAngleDeg(float deg, float lo, float hi) {
    return std::clamp(deg, lo, hi);
}

inline float WrapAngleRad(float a) {
    while (a > PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}

inline Matrix MakeEulerXYZ(Vector3 deg) {
    return MatrixRotateXYZ({deg.x * DEG2RAD, deg.y * DEG2RAD, deg.z * DEG2RAD});
}

inline Matrix MakeBoneLocal(Vector3 offset, Vector3 rotDeg) {
    Matrix r = MakeEulerXYZ(rotDeg);
    Matrix t = MatrixTranslate(offset.x, offset.y, offset.z);
    return MatrixMultiply(r, t);
}

inline Vector3 MatrixPos(const Matrix& m) {
    return {m.m12, m.m13, m.m14};
}

inline void DrawBoxInBone(const Matrix& boneMat, Vector3 localOffset, Vector3 size, Color col) {
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(boneMat));
    rlTranslatef(localOffset.x, localOffset.y, localOffset.z);
    DrawCube({0.0f, 0.0f, 0.0f}, size.x, size.y, size.z, col);
    rlPopMatrix();
}

inline void DrawSphereInBone(const Matrix& boneMat, Vector3 localOffset, Vector3 scale, Color col) {
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(boneMat));
    rlTranslatef(localOffset.x, localOffset.y, localOffset.z);
    rlScalef(scale.x, scale.y, scale.z);
    DrawSphere({0.0f, 0.0f, 0.0f}, 1.0f, col);
    rlPopMatrix();
}

inline void DrawTexturedBoxInBone(const Matrix& boneMat, Vector3 localOffset, Vector3 size, Texture2D tex, Color tint) {
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(boneMat));
    rlTranslatef(localOffset.x, localOffset.y, localOffset.z);
    float hx = size.x * 0.5f;
    float hy = size.y * 0.5f;
    float hz = size.z * 0.5f;

    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);

    // Front (-Z)
    rlNormal3f(0.0f, 0.0f, -1.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex3f(-hx,  hy, -hz);
    rlTexCoord2f(1.0f, 0.0f); rlVertex3f( hx,  hy, -hz);
    rlTexCoord2f(1.0f, 1.0f); rlVertex3f( hx, -hy, -hz);
    rlTexCoord2f(0.0f, 1.0f); rlVertex3f(-hx, -hy, -hz);

    // Back (+Z)
    rlNormal3f(0.0f, 0.0f, 1.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex3f( hx,  hy,  hz);
    rlTexCoord2f(1.0f, 0.0f); rlVertex3f(-hx,  hy,  hz);
    rlTexCoord2f(1.0f, 1.0f); rlVertex3f(-hx, -hy,  hz);
    rlTexCoord2f(0.0f, 1.0f); rlVertex3f( hx, -hy,  hz);

    // Left (-X)
    rlNormal3f(-1.0f, 0.0f, 0.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex3f(-hx,  hy,  hz);
    rlTexCoord2f(1.0f, 0.0f); rlVertex3f(-hx,  hy, -hz);
    rlTexCoord2f(1.0f, 1.0f); rlVertex3f(-hx, -hy, -hz);
    rlTexCoord2f(0.0f, 1.0f); rlVertex3f(-hx, -hy,  hz);

    // Right (+X)
    rlNormal3f(1.0f, 0.0f, 0.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex3f( hx,  hy, -hz);
    rlTexCoord2f(1.0f, 0.0f); rlVertex3f( hx,  hy,  hz);
    rlTexCoord2f(1.0f, 1.0f); rlVertex3f( hx, -hy,  hz);
    rlTexCoord2f(0.0f, 1.0f); rlVertex3f( hx, -hy, -hz);

    // Top (+Y)
    rlNormal3f(0.0f, 1.0f, 0.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex3f(-hx,  hy,  hz);
    rlTexCoord2f(1.0f, 0.0f); rlVertex3f( hx,  hy,  hz);
    rlTexCoord2f(1.0f, 1.0f); rlVertex3f( hx,  hy, -hz);
    rlTexCoord2f(0.0f, 1.0f); rlVertex3f(-hx,  hy, -hz);

    // Bottom (-Y)
    rlNormal3f(0.0f, -1.0f, 0.0f);
    rlTexCoord2f(0.0f, 0.0f); rlVertex3f(-hx, -hy, -hz);
    rlTexCoord2f(1.0f, 0.0f); rlVertex3f( hx, -hy, -hz);
    rlTexCoord2f(1.0f, 1.0f); rlVertex3f( hx, -hy,  hz);
    rlTexCoord2f(0.0f, 1.0f); rlVertex3f(-hx, -hy,  hz);

    rlEnd();
    rlSetTexture(0);
    rlPopMatrix();
}

inline int Hash2D(int x, int y, int seed) {
    int h = x * 374761393 + y * 668265263 + seed * 1442695041;
    h = (h ^ (h >> 13)) * 1274126177;
    return (h ^ (h >> 16)) & 0x7FFFFFFF;
}

inline int FabricTexIndex(int faction, int gearPreset) {
    if (gearPreset == 4) return 3; // Urban Slate
    if (gearPreset == 5) return 4; // Desert Tan
    if (faction == 2) return 2;    // RF EMR
    if (faction == 1) return 1;    // ATO Woodland
    return 0;                      // ZSU MM-14
}

} // namespace

Texture2D CharacterSystem::GenerateFabricTexture(Color base, Color camoA, Color camoB, Color seamCol, int seed) {
    constexpr int kSize = 64;
    Image img = GenImageColor(kSize, kSize, base);
    auto* pixels = static_cast<Color*>(img.data);

    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            Color c = base;

            // Digital / pixel military camouflage blotches (4x4 macro texels)
            int bx = x / 4;
            int by = y / 4;
            int h = Hash2D(bx, by, seed) % 100;
            if (h < 28) c = BlendColor(c, camoA, 0.72f);
            else if (h < 48) c = BlendColor(c, camoB, 0.65f);

            // Ripstop fabric micro-weave (crosshatch lines)
            bool weaveX = (x % 4 == 0);
            bool weaveY = (y % 4 == 0);
            if (weaveX || weaveY) {
                c = ScaleColor(c, (weaveX && weaveY) ? 0.90f : 0.95f);
            }

            // Diagonal cloth folds / crease shading
            float fold = std::sin((x * 0.21f + y * 0.14f) + seed * 1.1f) * 0.055f +
                         std::sin((x * 0.09f - y * 0.27f)) * 0.045f;
            c = ScaleColor(c, 1.0f + fold);

            // Double-stitched seam edges
            if (x == 2 || x == kSize - 3 || y == 2 || y == kSize - 3) {
                if (((x + y) % 3) != 0) {
                    c = BlendColor(c, seamCol, 0.62f);
                }
            }
            // Pocket/panel seam divider across middle
            if (y == kSize / 2 && (x % 4 != 0)) {
                c = BlendColor(c, seamCol, 0.45f);
            }

            pixels[y * kSize + x] = c;
        }
    }

    Texture2D tex = LoadTextureFromImage(img);
    if (tex.id > 0) {
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    }
    UnloadImage(img);
    return tex;
}

void CharacterSystem::Init() {
    if (initialized_) return;
    // Only generate GPU textures when a graphics context is active
    if (IsWindowReady()) {
        // 0 = ZSU MM-14 Pixel Olive
        fabricTextures_[0] = GenerateFabricTexture({94, 102, 72, 255}, {72, 82, 54, 255}, {122, 118, 86, 255}, {44, 48, 36, 255}, 11);
        // 1 = ATO Woodland
        fabricTextures_[1] = GenerateFabricTexture({86, 98, 64, 255}, {58, 72, 44, 255}, {112, 92, 62, 255}, {38, 42, 32, 255}, 23);
        // 2 = RF EMR Dark Flora
        fabricTextures_[2] = GenerateFabricTexture({56, 68, 52, 255}, {38, 46, 36, 255}, {74, 78, 52, 255}, {26, 30, 24, 255}, 37);
        // 3 = Urban Slate
        fabricTextures_[3] = GenerateFabricTexture({74, 78, 84, 255}, {52, 56, 62, 255}, {98, 102, 108, 255}, {32, 34, 38, 255}, 53);
        // 4 = Desert Tan
        fabricTextures_[4] = GenerateFabricTexture({156, 140, 108, 255}, {128, 112, 84, 255}, {182, 166, 130, 255}, {84, 74, 56, 255}, 71);
        hasTextures_ = true;
    }
    gltf_.Init("assets");
    initialized_ = true;
}

void CharacterSystem::Shutdown() {
    if (hasTextures_) {
        for (auto& t : fabricTextures_) {
            if (t.id > 0) UnloadTexture(t);
            t = {};
        }
        hasTextures_ = false;
    }
    gltf_.Shutdown();
    entityPlaybacks_.clear();
    initialized_ = false;
}

const char* CharacterSystem::GetGearPresetName(int gearPreset) {
    switch (std::clamp(gearPreset, 0, 5)) {
        case 0: return "Rifleman";
        case 1: return "Recon / NVG";
        case 2: return "Combat Medic";
        case 3: return "Heavy Breacher";
        case 4: return "Urban Slate";
        case 5: return "Desert Tan";
        default: return "Rifleman";
    }
}

LoadoutKit CharacterSystem::BuildLoadoutKit(int faction, int gearPreset, bool isAlly, int variant) {
    LoadoutKit kit{};
    int f = ((faction % 3) + 3) % 3;
    int g = std::clamp(gearPreset, 0, 5);
    kit.presetId = g;
    kit.name = GetGearPresetName(g);

    // Faction uniform base colors
    if (f == 0) { // ZSU
        kit.uniformPrimary = {94, 102, 70, 255};
        kit.uniformSecondary = {74, 82, 54, 255};
        kit.uniformShadow = {56, 62, 42, 255};
        kit.vestColor = {68, 76, 52, 255};
        kit.helmetColor = {76, 86, 56, 255};
        kit.backpackColor = {82, 88, 60, 255};
    } else if (f == 1) { // ATO
        kit.uniformPrimary = {98, 106, 68, 255};
        kit.uniformSecondary = {72, 80, 50, 255};
        kit.uniformShadow = {52, 58, 38, 255};
        kit.vestColor = {92, 88, 62, 255};
        kit.helmetColor = {80, 86, 54, 255};
        kit.backpackColor = {86, 82, 58, 255};
    } else { // RF
        kit.uniformPrimary = {56, 68, 52, 255};
        kit.uniformSecondary = {42, 52, 38, 255};
        kit.uniformShadow = {30, 38, 28, 255};
        kit.vestColor = {62, 56, 48, 255};
        kit.helmetColor = {48, 56, 46, 255};
        kit.backpackColor = {54, 52, 44, 255};
    }

    kit.pouchColor = ScaleColor(kit.vestColor, 0.84f);
    kit.gloveColor = {38, 38, 36, 255};
    kit.bootColor = {36, 32, 28, 255};
    kit.kneePadColor = {40, 42, 38, 255};
    kit.balaclavaColor = {46, 50, 44, 255};
    kit.patchColor = isAlly ? Color{48, 132, 212, 255} : Color{188, 54, 48, 255};

    // Apply gear preset overrides
    switch (g) {
        case 0: // Rifleman
            kit.helmet = HelmetStyle::FastHighCut;
            kit.vest = VestStyle::PlateCarrier;
            kit.backpack = BackpackStyle::Assault20L;
            kit.goggles = GoggleStyle::FlippedUp;
            kit.hasRadioAntenna = (std::abs(variant) % 3 == 0);
            kit.magPouchCount = 3;
            break;
        case 1: // Recon / NVG
            kit.helmet = HelmetStyle::FastNVG;
            kit.vest = VestStyle::ChestRig;
            kit.backpack = BackpackStyle::RadioPack;
            kit.goggles = GoggleStyle::Tinted;
            kit.hasRadioAntenna = true;
            kit.magPouchCount = 3;
            break;
        case 2: // Combat Medic
            kit.helmet = HelmetStyle::MichAch;
            kit.vest = VestStyle::PlateCarrier;
            kit.backpack = BackpackStyle::MedicPack;
            kit.goggles = GoggleStyle::Clear;
            kit.hasMedicCross = true;
            kit.magPouchCount = 2;
            break;
        case 3: // Heavy Breacher
            kit.helmet = HelmetStyle::HeavyVisor;
            kit.vest = VestStyle::HeavyIOTV;
            kit.backpack = BackpackStyle::Bergen45L;
            kit.goggles = GoggleStyle::Worn;
            kit.hasShoulderArmor = true;
            kit.magPouchCount = 4;
            break;
        case 4: // Urban Slate
            kit.uniformPrimary = {76, 80, 86, 255};
            kit.uniformSecondary = {56, 60, 66, 255};
            kit.uniformShadow = {40, 42, 46, 255};
            kit.vestColor = {46, 48, 52, 255};
            kit.helmetColor = {48, 52, 56, 255};
            kit.backpackColor = {54, 56, 60, 255};
            kit.pouchColor = {38, 40, 44, 255};
            kit.helmet = HelmetStyle::FastHighCut;
            kit.vest = VestStyle::PlateCarrier;
            kit.backpack = BackpackStyle::Assault20L;
            kit.goggles = GoggleStyle::Tinted;
            kit.magPouchCount = 3;
            break;
        case 5: // Desert Tan
            kit.uniformPrimary = {156, 140, 108, 255};
            kit.uniformSecondary = {132, 118, 90, 255};
            kit.uniformShadow = {104, 92, 68, 255};
            kit.vestColor = {124, 108, 78, 255};
            kit.helmetColor = {136, 120, 88, 255};
            kit.backpackColor = {118, 102, 74, 255};
            kit.pouchColor = {104, 90, 64, 255};
            kit.helmet = HelmetStyle::FastHighCut;
            kit.vest = VestStyle::PlateCarrier;
            kit.backpack = BackpackStyle::Bergen45L;
            kit.goggles = GoggleStyle::Worn;
            kit.magPouchCount = 3;
            break;
    }

    return kit;
}

Vector3 CharacterSystem::SampleNormalFromHeights(float hC, float hL, float hR, float hD, float hU, float step) {
    (void)hC;
    Vector3 n = { hL - hR, 2.0f * step, hD - hU };
    float len = Vector3Length(n);
    if (len < 1e-4f) return {0.0f, 1.0f, 0.0f};
    return Vector3Scale(n, 1.0f / len);
}

uint8_t CharacterSystem::PackAnimPhase(float phaseRad) {
    float wrapped = std::fmod(phaseRad, 2.0f * PI);
    if (wrapped < 0.0f) wrapped += 2.0f * PI;
    return static_cast<uint8_t>(std::clamp((wrapped / (2.0f * PI)) * 255.0f, 0.0f, 255.0f));
}

float CharacterSystem::UnpackAnimPhase(uint8_t packed) {
    return (static_cast<float>(packed) / 255.0f) * 2.0f * PI;
}

SkeletonPose CharacterSystem::EvaluateSkeleton(const CharacterRenderDesc& desc) {
    SkeletonPose pose{};
    const float ph = desc.walkPhase;
    const float s1 = std::sin(ph);
    const float c1 = std::cos(ph);
    const float s2 = std::sin(ph * 2.0f);

    // Determine smooth stance weights from explicit blends or AnimState
    float crouchW = desc.crouchBlend;
    float proneW = desc.proneBlend;
    if (desc.animState == AnimState::CrouchIdle || desc.animState == AnimState::CrouchWalk) {
        crouchW = std::max(crouchW, 1.0f);
    }
    if (desc.animState == AnimState::ProneIdle || desc.animState == AnimState::ProneCrawl) {
        proneW = std::max(proneW, 1.0f);
    }
    pose.stanceBlendCrouch = std::clamp(crouchW, 0.0f, 1.0f);
    pose.stanceBlendProne = std::clamp(proneW, 0.0f, 1.0f);

    const float standW = std::max(0.0f, 1.0f - pose.stanceBlendCrouch - pose.stanceBlendProne);
    const float moveAmp = std::clamp(desc.speed / 5.5f, 0.0f, 1.35f);
    const float sprintBoost = desc.sprinting ? 1.38f : 1.0f;
    const bool isMoving = moveAmp > 0.06f;

    // Breathing & idle weight shift
    const float breath = std::sin(ph * 0.25f) * 0.008f;
    pose.breathOffset = breath;

    // Terrain slope alignment (pitch & roll relative to facing yaw)
    Vector3 n = Vector3Normalize(desc.groundNormal);
    Vector3 fwd = { std::sin(desc.yaw), 0.0f, -std::cos(desc.yaw) };
    Vector3 rgt = { std::cos(desc.yaw), 0.0f,  std::sin(desc.yaw) };
    float slopePitch = ClampAngleDeg(std::asin(std::clamp(-Vector3DotProduct(n, fwd), -0.4f, 0.4f)) * RAD2DEG * 0.55f, -18.0f, 18.0f);
    float slopeRoll  = ClampAngleDeg(std::asin(std::clamp( Vector3DotProduct(n, rgt), -0.4f, 0.4f)) * RAD2DEG * 0.55f, -15.0f, 15.0f);

    // Torso twist & head tracking (independent of legs)
    float relAimYaw = WrapAngleRad(desc.aimYaw - desc.yaw) * RAD2DEG;
    float headYawDeg = ClampAngleDeg(relAimYaw, -68.0f, 68.0f);
    float headPitchDeg = ClampAngleDeg(desc.aimPitch * RAD2DEG, -52.0f, 52.0f);
    float torsoTwist = headYawDeg * 0.35f;
    pose.torsoTwistDeg = torsoTwist;
    pose.headYawDeg = headYawDeg * 0.65f;
    pose.headPitchDeg = headPitchDeg;

    // Local transforms for all 21 bones
    std::array<BoneLocal, kBoneCount> local{};

    // Root in world space
    Matrix rootMat = MatrixMultiply(
        MatrixRotateY(-desc.yaw),
        MatrixTranslate(desc.pos.x, desc.pos.y, desc.pos.z)
    );
    if (desc.dead) {
        // Collapsed prone ragdoll-style resting pose
        rootMat = MatrixMultiply(
            MatrixRotateXYZ({-86.0f * DEG2RAD, -desc.yaw, 8.0f * DEG2RAD}),
            MatrixTranslate(desc.pos.x, desc.pos.y + 0.16f, desc.pos.z)
        );
    }

    // --- Pelvis height & bobbing ---
    float pelvisY = 0.96f * standW + 0.62f * pose.stanceBlendCrouch + 0.20f * pose.stanceBlendProne;
    float bob = isMoving ? std::fabs(s1) * (0.048f * moveAmp * sprintBoost) * (standW + pose.stanceBlendCrouch * 0.6f) : 0.0f;
    if (desc.animState == AnimState::Airborne) {
        pelvisY += 0.08f;
        bob = 0.0f;
    }
    if (desc.inVehicle || desc.animState == AnimState::Seated) {
        pelvisY = 0.56f;
        bob = 0.0f;
    }
    pose.pelvisBob = bob;

    float pelvisPitch = -slopePitch * 0.35f - pose.stanceBlendProne * 82.0f - pose.stanceBlendCrouch * 12.0f;
    float pelvisRoll = slopeRoll * 0.35f + (isMoving ? c1 * 2.8f * moveAmp : 0.0f) + desc.leanAmount * 8.0f;
    float pelvisYaw = isMoving ? s1 * 4.5f * moveAmp : 0.0f;
    local[static_cast<size_t>(BoneId::Pelvis)] = {{0.0f, pelvisY + bob, 0.0f}, {pelvisPitch, pelvisYaw, pelvisRoll}};

    // --- Spine & Chest ---
    float forwardLean = (desc.sprinting ? 14.0f : (desc.holdingWeapon ? 6.0f : 2.0f)) * standW +
                        20.0f * pose.stanceBlendCrouch -
                        6.0f * pose.stanceBlendProne;
    if (desc.aiming) forwardLean += 4.0f;
    if (desc.animState == AnimState::VehicleEnter || desc.animState == AnimState::VehicleExit) {
        forwardLean += std::sin(desc.actionProgress * PI) * 26.0f;
    }
    // Coordinate convention (forward = -Z, up = +Y):
    //   Spine/Neck/Head (+Y): -rx leans forward toward -Z
    //   Arms/Legs (-Y):       +rx swings forward toward -Z, -rx swings backward toward +Z
    local[static_cast<size_t>(BoneId::SpineLower)] = {{0.0f, 0.14f, 0.0f}, {-forwardLean * 0.45f, torsoTwist * 0.4f, desc.leanAmount * 12.0f}};
    local[static_cast<size_t>(BoneId::SpineUpper)] = {{0.0f, 0.16f, 0.0f}, {-forwardLean * 0.35f - breath * 140.0f, torsoTwist * 0.35f, desc.leanAmount * 10.0f}};
    local[static_cast<size_t>(BoneId::Chest)]      = {{0.0f, 0.16f, 0.0f}, {-forwardLean * 0.20f + headPitchDeg * 0.22f, torsoTwist * 0.25f, 0.0f}};

    // --- Neck & Head ---
    local[static_cast<size_t>(BoneId::Neck)] = {{0.0f, 0.15f, 0.0f}, {pose.stanceBlendProne * 68.0f + headPitchDeg * 0.3f, pose.headYawDeg * 0.4f, 0.0f}};
    local[static_cast<size_t>(BoneId::Head)] = {{0.0f, 0.11f, 0.0f}, {headPitchDeg * 0.48f + forwardLean * 0.25f, pose.headYawDeg * 0.6f, 0.0f}};

    // --- Legs (anatomical hip-thigh-shin-foot swing, +rx forward toward -Z) ---
    float strideDeg = isMoving ? (32.0f * moveAmp * sprintBoost) : 0.0f;
    float crouchHipBase = pose.stanceBlendCrouch * 52.0f;
    float crouchKneeBase = pose.stanceBlendCrouch * -82.0f;
    float proneCrawlSwing = (desc.animState == AnimState::ProneCrawl) ? s1 * 18.0f : 0.0f;

    float thighLPitch = s1 * strideDeg + crouchHipBase + proneCrawlSwing;
    float thighRPitch = -s1 * strideDeg + crouchHipBase - proneCrawlSwing;
    float kneeLPitch = -std::max(0.0f,  s1) * (46.0f * moveAmp * sprintBoost) + crouchKneeBase;
    float kneeRPitch = -std::max(0.0f, -s1) * (46.0f * moveAmp * sprintBoost) + crouchKneeBase;
    float footLPitch = -(thighLPitch * 0.45f + kneeLPitch * 0.45f) + pose.stanceBlendProne * 45.0f;
    float footRPitch = -(thighRPitch * 0.45f + kneeRPitch * 0.45f) + pose.stanceBlendProne * 45.0f;

    if (desc.animState == AnimState::Airborne) {
        thighLPitch =  26.0f; kneeLPitch = -42.0f; footLPitch = 12.0f;
        thighRPitch = -12.0f; kneeRPitch = -24.0f; footRPitch =  8.0f;
    } else if (desc.inVehicle || desc.animState == AnimState::Seated) {
        thighLPitch = 82.0f; kneeLPitch = -86.0f; footLPitch = 6.0f;
        thighRPitch = 82.0f; kneeRPitch = -86.0f; footRPitch = 6.0f;
    } else if (desc.animState == AnimState::VehicleEnter || desc.animState == AnimState::VehicleExit) {
        float w = std::sin(desc.actionProgress * PI);
        thighLPitch = 65.0f * w;
        kneeLPitch = -78.0f * w;
    }

    pose.leftFootPlanted = (s1 >= -0.15f);
    pose.rightFootPlanted = (-s1 >= -0.15f);

    local[static_cast<size_t>(BoneId::ThighL)] = {{-0.115f, -0.05f, 0.0f}, {thighLPitch, 0.0f, 0.0f}};
    local[static_cast<size_t>(BoneId::ShinL)]  = {{0.0f, -0.42f, 0.0f}, {kneeLPitch, 0.0f, 0.0f}};
    local[static_cast<size_t>(BoneId::FootL)]  = {{0.0f, -0.41f, 0.0f}, {footLPitch, 0.0f, 0.0f}};

    local[static_cast<size_t>(BoneId::ThighR)] = {{ 0.115f, -0.05f, 0.0f}, {thighRPitch, 0.0f, 0.0f}};
    local[static_cast<size_t>(BoneId::ShinR)]  = {{0.0f, -0.42f, 0.0f}, {kneeRPitch, 0.0f, 0.0f}};
    local[static_cast<size_t>(BoneId::FootR)]  = {{0.0f, -0.41f, 0.0f}, {footRPitch, 0.0f, 0.0f}};

    // --- Arms (weapon-holding, sprint low-ready, reload, interact, or natural swing) ---
    local[static_cast<size_t>(BoneId::ClavicleL)] = {{-0.08f, 0.09f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    local[static_cast<size_t>(BoneId::ClavicleR)] = {{ 0.08f, 0.09f, 0.0f}, {0.0f, 0.0f, 0.0f}};

    const float proneArmComp = pose.stanceBlendProne * 78.0f;
    if (desc.reloading || desc.animState == AnimState::Reload) {
        float rw = std::sin(std::clamp(desc.reloadProgress, 0.0f, 1.0f) * PI);
        local[static_cast<size_t>(BoneId::UpperArmR)] = {{ 0.15f, 0.0f, 0.0f}, {34.0f + rw * 12.0f + proneArmComp,  12.0f, -10.0f}};
        local[static_cast<size_t>(BoneId::ForearmR)]  = {{0.0f, -0.29f, 0.0f}, {38.0f - rw * 16.0f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandR)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};

        local[static_cast<size_t>(BoneId::UpperArmL)] = {{-0.15f, 0.0f, 0.0f}, {46.0f - rw * 24.0f + proneArmComp, -22.0f,  14.0f}};
        local[static_cast<size_t>(BoneId::ForearmL)]  = {{0.0f, -0.29f, 0.0f}, {44.0f + rw * 18.0f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandL)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    } else if (desc.interacting || desc.animState == AnimState::Interact || desc.animState == AnimState::Treating) {
        float iw = (desc.actionProgress > 0.01f) ? std::sin(desc.actionProgress * PI) : (0.5f + 0.5f * s2);
        local[static_cast<size_t>(BoneId::UpperArmR)] = {{ 0.15f, 0.0f, 0.0f}, {52.0f + iw * 14.0f + proneArmComp,  10.0f,  -8.0f}};
        local[static_cast<size_t>(BoneId::ForearmR)]  = {{0.0f, -0.29f, 0.0f}, {30.0f + iw * 14.0f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandR)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};

        local[static_cast<size_t>(BoneId::UpperArmL)] = {{-0.15f, 0.0f, 0.0f}, {44.0f + iw * 12.0f + proneArmComp, -18.0f,  12.0f}};
        local[static_cast<size_t>(BoneId::ForearmL)]  = {{0.0f, -0.29f, 0.0f}, {36.0f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandL)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    } else if (desc.holdingWeapon) {
        float sprintDrop = desc.sprinting ? -10.0f : 0.0f;
        float aimRaise = desc.aiming ? 12.0f : 0.0f;
        float armBob = isMoving ? s2 * 3.0f * moveAmp : 0.0f;
        local[static_cast<size_t>(BoneId::UpperArmR)] = {{ 0.15f, 0.0f, 0.0f}, {30.0f + sprintDrop + aimRaise + armBob + proneArmComp,  10.0f,  -8.0f}};
        local[static_cast<size_t>(BoneId::ForearmR)]  = {{0.0f, -0.29f, 0.0f}, {36.0f + aimRaise * 0.35f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandR)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};

        local[static_cast<size_t>(BoneId::UpperArmL)] = {{-0.15f, 0.0f, 0.0f}, {40.0f + sprintDrop * 0.8f + aimRaise + armBob + proneArmComp, -22.0f,  12.0f}};
        local[static_cast<size_t>(BoneId::ForearmL)]  = {{0.0f, -0.29f, 0.0f}, {32.0f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandL)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    } else {
        // Natural swinging arms (unarmed / patrol / dummies)
        float armSwing = isMoving ? s1 * 24.0f * moveAmp : 0.0f;
        local[static_cast<size_t>(BoneId::UpperArmL)] = {{-0.15f, 0.0f, 0.0f}, {-armSwing + proneArmComp, 0.0f,  4.0f}};
        local[static_cast<size_t>(BoneId::ForearmL)]  = {{0.0f, -0.29f, 0.0f}, {12.0f + std::max(0.0f, -armSwing) * 0.4f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandL)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};

        local[static_cast<size_t>(BoneId::UpperArmR)] = {{ 0.15f, 0.0f, 0.0f}, { armSwing + proneArmComp, 0.0f, -4.0f}};
        local[static_cast<size_t>(BoneId::ForearmR)]  = {{0.0f, -0.29f, 0.0f}, {12.0f + std::max(0.0f,  armSwing) * 0.4f, 0.0f, 0.0f}};
        local[static_cast<size_t>(BoneId::HandR)]     = {{0.0f, -0.26f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    }

    // Forward Kinematics hierarchy evaluation
    auto evalBone = [&](BoneId id, BoneId parent) {
        size_t i = static_cast<size_t>(id);
        size_t p = static_cast<size_t>(parent);
        Matrix m = MakeBoneLocal(local[i].offset, local[i].rotDeg);
        pose.worldMat[i] = MatrixMultiply(m, pose.worldMat[p]);
        pose.worldPos[i] = MatrixPos(pose.worldMat[i]);
    };

    pose.worldMat[static_cast<size_t>(BoneId::Root)] = rootMat;
    pose.worldPos[static_cast<size_t>(BoneId::Root)] = MatrixPos(rootMat);

    evalBone(BoneId::Pelvis,     BoneId::Root);
    evalBone(BoneId::SpineLower, BoneId::Pelvis);
    evalBone(BoneId::SpineUpper, BoneId::SpineLower);
    evalBone(BoneId::Chest,      BoneId::SpineUpper);
    evalBone(BoneId::Neck,       BoneId::Chest);
    evalBone(BoneId::Head,       BoneId::Neck);

    evalBone(BoneId::ClavicleL,  BoneId::Chest);
    evalBone(BoneId::UpperArmL,  BoneId::ClavicleL);
    evalBone(BoneId::ForearmL,   BoneId::UpperArmL);
    evalBone(BoneId::HandL,      BoneId::ForearmL);

    evalBone(BoneId::ClavicleR,  BoneId::Chest);
    evalBone(BoneId::UpperArmR,  BoneId::ClavicleR);
    evalBone(BoneId::ForearmR,   BoneId::UpperArmR);
    evalBone(BoneId::HandR,      BoneId::ForearmR);

    evalBone(BoneId::ThighL,     BoneId::Pelvis);
    evalBone(BoneId::ShinL,      BoneId::ThighL);
    evalBone(BoneId::FootL,      BoneId::ShinL);

    evalBone(BoneId::ThighR,     BoneId::Pelvis);
    evalBone(BoneId::ShinR,      BoneId::ThighR);
    evalBone(BoneId::FootR,      BoneId::ShinR);

    return pose;
}

void CharacterSystem::DrawUniformPart(const Matrix& boneMat, Vector3 localOffset, Vector3 size, Color col, int texIdx, bool useTex) const {
    if (useTex && hasTextures_ && texIdx >= 0 && texIdx < static_cast<int>(fabricTextures_.size()) && fabricTextures_[texIdx].id > 0) {
        DrawTexturedBoxInBone(boneMat, localOffset, size, fabricTextures_[texIdx], col);
    } else {
        DrawBoxInBone(boneMat, localOffset, size, col);
    }
}

void CharacterSystem::DrawArmorPlate(const Matrix& boneMat, Vector3 localOffset, Vector3 size, Color col) const {
    DrawBoxInBone(boneMat, localOffset, size, col);
}

void CharacterSystem::DrawWeapon3P(const Matrix& handMat, int weaponCategory, Color metalDark, Color metalTrim, Color woodOrPoly) const {
    // 0=AR, 1=SMG, 2=SG, 3=Sniper, 4=LMG, 5=Pistol, 6=Heavy
    if (weaponCategory == 5) {
        // Sidearm pistol
        DrawBoxInBone(handMat, {0.0f, -0.02f, -0.10f}, {0.036f, 0.068f, 0.22f}, metalDark);
        DrawBoxInBone(handMat, {0.0f, -0.07f, -0.02f}, {0.032f, 0.095f, 0.048f}, woodOrPoly);
        return;
    }
    if (weaponCategory == 6) {
        // RPG-7 / AT launcher tube
        DrawBoxInBone(handMat, {0.0f, 0.04f, -0.18f}, {0.075f, 0.075f, 0.96f}, woodOrPoly);
        DrawBoxInBone(handMat, {0.0f, 0.04f, -0.72f}, {0.115f, 0.115f, 0.20f}, Color{72, 86, 54, 255});
        return;
    }

    float lenScale = (weaponCategory == 3) ? 1.28f : (weaponCategory == 1 ? 0.78f : (weaponCategory == 4 ? 1.18f : 1.0f));
    DrawBoxInBone(handMat, {0.0f, 0.01f,  0.14f}, {0.055f, 0.092f, 0.24f}, metalDark);                         // buttstock
    DrawBoxInBone(handMat, {0.0f, 0.02f, -0.08f}, {0.062f, 0.105f, 0.28f}, metalTrim);                         // receiver
    DrawBoxInBone(handMat, {0.0f, -0.07f, -0.12f}, {0.048f, 0.155f, 0.072f}, metalDark);                       // magazine
    DrawBoxInBone(handMat, {0.0f, 0.02f, -0.32f}, {0.054f, 0.068f, 0.24f * lenScale}, woodOrPoly);             // handguard
    DrawBoxInBone(handMat, {0.0f, 0.025f, -0.52f * lenScale}, {0.026f, 0.026f, 0.28f * lenScale}, metalDark);  // barrel
    DrawBoxInBone(handMat, {0.0f, 0.025f, -0.66f * lenScale}, {0.036f, 0.036f, 0.06f}, Color{22, 24, 26, 255});// muzzle brake
    // Optic
    DrawBoxInBone(handMat, {0.0f, 0.092f, -0.08f}, {0.044f, 0.052f, (weaponCategory == 3 ? 0.19f : 0.09f)}, Color{26, 28, 32, 255});
}

void CharacterSystem::DrawCharacter3P(const CharacterRenderDesc& desc,
                                      const Vector3& cameraPos,
                                      float lightMul,
                                      int graphicsPreset,
                                      float elapsed) const {
    float dist = Vector3Distance(desc.pos, cameraPos);
    if (dist > 280.0f) return;

    // Automatic LOD selection tuned for Windows + Android FPS stability
    float lod0Dist = (graphicsPreset <= 1) ? 14.0f : (graphicsPreset == 2 ? 20.0f : 28.0f);
    float lod1Dist = (graphicsPreset <= 1) ? 45.0f : (graphicsPreset == 2 ? 62.0f : 85.0f);
    int lod = (dist <= lod0Dist) ? 0 : (dist <= lod1Dist ? 1 : 2);
    if (lod == 0) drawnLod0_++;
    else if (lod == 1) drawnLod1_++;
    else drawnLod2_++;

    // Prefer real GLB/GLTF skeletal rig + animation clips + modular gear when assets exist
    if (gltf_.HasFactionRig(desc.faction)) {
        EquipmentLoadout eq = desc.useCustomEquipment ? desc.customEquipment : PresetToEquipmentLoadout(desc.gearPreset);
        auto& pb = entityPlaybacks_[desc.entityKey != 0 ? desc.entityKey : desc.variant];
        if (gltf_.DrawSoldierGltf(desc.faction, eq, desc.pos, desc.yaw, 1.0f,
                                  static_cast<uint8_t>(desc.animState), desc.speed,
                                  (desc.hitFlash > 0.0f) ? 1.0f : 0.0f,
                                  cameraPos, desc.weaponCategory, lod, pb,
                                  desc.deltaTime > 0.0f ? desc.deltaTime : 0.016f)) {
            return;
        }
    }

    LoadoutKit kit = BuildLoadoutKit(desc.faction, desc.gearPreset, desc.isAlly, desc.variant);
    const Color flashCol{255, 224, 96, 255};
    const bool hit = (desc.hitFlash > 0.0f);

    const Color uniTint = hit ? flashCol : WHITE;
    const Color uniPrimary = hit ? flashCol : ScaleColor(kit.uniformPrimary, lightMul);
    const Color uniSecondary = hit ? flashCol : ScaleColor(kit.uniformSecondary, lightMul);
    const Color uniShadow = ScaleColor(kit.uniformShadow, lightMul);
    const Color vestCol = ScaleColor(kit.vestColor, lightMul);
    const Color pouchCol = ScaleColor(kit.pouchColor, lightMul);
    const Color helmetCol = ScaleColor(kit.helmetColor, lightMul);
    const Color helmetDark = ScaleColor(kit.helmetColor, lightMul * 0.72f);
    const Color packCol = ScaleColor(kit.backpackColor, lightMul);
    const Color gloveCol = ScaleColor(kit.gloveColor, lightMul);
    const Color bootCol = ScaleColor(kit.bootColor, lightMul);
    const Color soleCol = ScaleColor({18, 18, 20, 255}, lightMul);
    const Color kneeCol = ScaleColor(kit.kneePadColor, lightMul);
    const Color balaclavaCol = ScaleColor(kit.balaclavaColor, lightMul);
    const Color metalDark = ScaleColor({32, 34, 38, 255}, lightMul);
    const Color metalTrim = ScaleColor({66, 70, 76, 255}, lightMul);
    const Color patchCol = ScaleColor(kit.patchColor, lightMul);

    const Color skinPalette[3] = {
        {214, 178, 146, 255},
        {194, 156, 124, 255},
        {222, 192, 160, 255}
    };
    const Color skinCol = ScaleColor(skinPalette[std::abs(desc.variant) % 3], lightMul);
    const int texIdx = FabricTexIndex(desc.faction, desc.gearPreset);
    const bool useTex = (lod == 0 && !hit && hasTextures_ && graphicsPreset >= 1);

    SkeletonPose pose = EvaluateSkeleton(desc);

    // Ground contact shadow
    if (!desc.inVehicle) {
        DrawCylinder({desc.pos.x + 0.06f, desc.pos.y + 0.025f, desc.pos.z + 0.06f},
                     0.42f, 0.42f, 0.02f, (lod == 0 ? 12 : 8), Color{16, 18, 20, 88});
    }

    // LOD 2: ultra-lightweight silhouette for distant soldiers
    if (lod == 2) {
        const Matrix& pelvis = pose.worldMat[static_cast<size_t>(BoneId::Pelvis)];
        const Matrix& chest  = pose.worldMat[static_cast<size_t>(BoneId::Chest)];
        const Matrix& head   = pose.worldMat[static_cast<size_t>(BoneId::Head)];
        DrawBoxInBone(pelvis, {0.0f, -0.38f, 0.0f}, {0.34f, 0.78f, 0.24f}, uniShadow);
        DrawBoxInBone(chest,  {0.0f, -0.08f, 0.0f}, {0.48f, 0.56f, 0.30f}, vestCol);
        DrawSphereInBone(head, {0.0f, 0.04f, 0.0f}, {0.155f, 0.165f, 0.165f}, helmetCol);
        return;
    }

    const Matrix& mPelvis = pose.worldMat[static_cast<size_t>(BoneId::Pelvis)];
    const Matrix& mSpineL = pose.worldMat[static_cast<size_t>(BoneId::SpineLower)];
    const Matrix& mChest  = pose.worldMat[static_cast<size_t>(BoneId::Chest)];
    const Matrix& mHead   = pose.worldMat[static_cast<size_t>(BoneId::Head)];
    const Matrix& mThighL = pose.worldMat[static_cast<size_t>(BoneId::ThighL)];
    const Matrix& mShinL  = pose.worldMat[static_cast<size_t>(BoneId::ShinL)];
    const Matrix& mFootL  = pose.worldMat[static_cast<size_t>(BoneId::FootL)];
    const Matrix& mThighR = pose.worldMat[static_cast<size_t>(BoneId::ThighR)];
    const Matrix& mShinR  = pose.worldMat[static_cast<size_t>(BoneId::ShinR)];
    const Matrix& mFootR  = pose.worldMat[static_cast<size_t>(BoneId::FootR)];
    const Matrix& mUpArmL = pose.worldMat[static_cast<size_t>(BoneId::UpperArmL)];
    const Matrix& mForeL  = pose.worldMat[static_cast<size_t>(BoneId::ForearmL)];
    const Matrix& mHandL  = pose.worldMat[static_cast<size_t>(BoneId::HandL)];
    const Matrix& mUpArmR = pose.worldMat[static_cast<size_t>(BoneId::UpperArmR)];
    const Matrix& mForeR  = pose.worldMat[static_cast<size_t>(BoneId::ForearmR)];
    const Matrix& mHandR  = pose.worldMat[static_cast<size_t>(BoneId::HandR)];

    // --- Pelvis, duty belt & drop-leg holster ---
    DrawUniformPart(mPelvis, {0.0f, 0.0f, 0.0f}, {0.42f, 0.17f, 0.25f}, useTex ? uniTint : uniSecondary, texIdx, useTex);
    DrawBoxInBone(mPelvis, {0.0f, 0.06f, 0.0f}, {0.45f, 0.068f, 0.28f}, Color{36, 34, 30, 255});
    if (lod == 0) {
        DrawBoxInBone(mPelvis, {0.0f, 0.06f, -0.145f}, {0.095f, 0.062f, 0.025f}, metalTrim); // buckle
    }

    // --- Articulated Legs ---
    auto drawLeg = [&](const Matrix& mThigh, const Matrix& mShin, const Matrix& mFoot, bool isRight) {
        DrawUniformPart(mThigh, {0.0f, -0.20f, 0.0f}, {0.185f, 0.42f, 0.195f}, useTex ? uniTint : uniSecondary, texIdx, useTex);
        // Knee pad (hard-shell curved guard + straps)
        DrawBoxInBone(mThigh, {0.0f, -0.39f, -0.10f}, {0.138f, 0.125f, 0.055f}, kneeCol);
        DrawUniformPart(mShin, {0.0f, -0.19f, 0.0f}, {0.155f, 0.38f, 0.165f}, useTex ? uniTint : uniSecondary, texIdx, useTex);
        // Combat boot + thick treaded rubber sole
        DrawBoxInBone(mFoot, {0.0f, -0.02f, -0.045f}, {0.145f, 0.13f, 0.24f}, bootCol);
        DrawBoxInBone(mFoot, {0.0f, -0.085f, -0.055f}, {0.155f, 0.045f, 0.27f}, soleCol);
        if (lod == 0) {
            if (isRight && kit.hasDropHolster) {
                DrawBoxInBone(mThigh, { 0.118f, -0.18f, -0.01f}, {0.075f, 0.20f, 0.115f}, Color{42, 42, 38, 255});
            } else if (!isRight) {
                DrawBoxInBone(mThigh, {-0.115f, -0.17f,  0.00f}, {0.068f, 0.16f, 0.135f}, pouchCol);
            }
        }
    };
    drawLeg(mThighL, mShinL, mFootL, false);
    drawLeg(mThighR, mShinR, mFootR, true);

    // --- Torso / Combat Jacket ---
    DrawUniformPart(mSpineL, {0.0f, 0.04f, 0.0f}, {0.42f, 0.24f, 0.24f}, useTex ? uniTint : uniPrimary, texIdx, useTex);
    DrawUniformPart(mChest,  {0.0f, -0.08f, 0.0f}, {0.46f, 0.36f, 0.27f}, useTex ? uniTint : uniPrimary, texIdx, useTex);

    // --- Tactical Armor / Vest ---
    float vestScale = (kit.vest == VestStyle::HeavyIOTV) ? 1.12f : (kit.vest == VestStyle::ChestRig ? 0.78f : 1.0f);
    DrawArmorPlate(mChest, {0.0f, -0.08f, -0.145f}, {0.39f * vestScale, 0.36f * vestScale, 0.075f}, vestCol);
    if (kit.vest != VestStyle::ChestRig) {
        DrawArmorPlate(mChest, {0.0f, -0.08f, 0.145f}, {0.39f * vestScale, 0.36f * vestScale, 0.075f}, vestCol);
    }
    if (lod == 0) {
        // Cummerbund sides + shoulder straps
        DrawArmorPlate(mChest, {-0.235f, -0.12f, 0.0f}, {0.062f, 0.20f, 0.27f}, pouchCol);
        DrawArmorPlate(mChest, { 0.235f, -0.12f, 0.0f}, {0.062f, 0.20f, 0.27f}, pouchCol);
        DrawArmorPlate(mChest, {-0.13f,  0.11f, 0.0f}, {0.085f, 0.055f, 0.30f}, pouchCol);
        DrawArmorPlate(mChest, { 0.13f,  0.11f, 0.0f}, {0.085f, 0.055f, 0.30f}, pouchCol);

        // Magazine pouches across front of carrier
        int mCount = kit.magPouchCount;
        float startX = -0.055f * (mCount - 1);
        for (int i = 0; i < mCount; ++i) {
            DrawBoxInBone(mChest, {startX + i * 0.11f, -0.14f, -0.195f}, {0.084f, 0.165f, 0.058f}, pouchCol);
        }
        // Admin pouch + patch
        DrawBoxInBone(mChest, {0.0f, 0.03f, -0.188f}, {0.18f, 0.082f, 0.038f}, ScaleColor(pouchCol, 0.90f));
        DrawBoxInBone(mChest, {0.0f, 0.03f, -0.210f}, {0.082f, 0.045f, 0.012f}, patchCol);

        // Shoulder armor pads (Heavy Breacher)
        if (kit.hasShoulderArmor) {
            DrawArmorPlate(mChest, {-0.295f, 0.04f, 0.0f}, {0.10f, 0.16f, 0.22f}, pouchCol);
            DrawArmorPlate(mChest, { 0.295f, 0.04f, 0.0f}, {0.10f, 0.16f, 0.22f}, pouchCol);
        }
    }

    // --- Backpacks ---
    if (kit.backpack != BackpackStyle::None) {
        Vector3 pSize{0.34f, 0.40f, 0.18f};
        if (kit.backpack == BackpackStyle::Bergen45L) pSize = {0.40f, 0.50f, 0.24f};
        else if (kit.backpack == BackpackStyle::RadioPack) pSize = {0.30f, 0.38f, 0.17f};
        else if (kit.backpack == BackpackStyle::MedicPack) pSize = {0.35f, 0.42f, 0.20f};

        DrawBoxInBone(mChest, {0.0f, -0.06f, 0.22f + pSize.z * 0.2f}, pSize, packCol);
        if (lod == 0) {
            // Rolled sleeping mat on top + side hydration pouch
            DrawBoxInBone(mChest, {0.0f, 0.16f, 0.25f}, {pSize.x * 0.88f, 0.092f, 0.10f}, ScaleColor(packCol, 0.82f));
            DrawBoxInBone(mChest, {pSize.x * 0.5f + 0.03f, -0.10f, 0.24f}, {0.075f, 0.19f, 0.10f}, pouchCol);
            if (kit.hasMedicCross) {
                DrawBoxInBone(mChest, {0.0f, -0.04f, 0.36f}, {0.115f, 0.032f, 0.018f}, Color{218, 42, 42, 255});
                DrawBoxInBone(mChest, {0.0f, -0.04f, 0.36f}, {0.032f, 0.115f, 0.018f}, Color{218, 42, 42, 255});
            }
        }
    }

    // --- Radio unit & whip antenna ---
    if (kit.hasRadioAntenna) {
        DrawBoxInBone(mChest, {-0.18f, 0.02f, 0.19f}, {0.082f, 0.16f, 0.065f}, metalDark);
        float sway = std::sin(elapsed * 4.5f + desc.walkPhase) * 0.015f;
        DrawBoxInBone(mChest, {-0.18f + sway, 0.34f, 0.19f}, {0.016f, 0.52f, 0.016f}, Color{24, 24, 26, 255});
    }

    // --- Neck gaiter / collar ---
    DrawBoxInBone(mChest, {0.0f, 0.13f, 0.0f}, {0.18f, 0.10f, 0.18f}, balaclavaCol);

    // --- Articulated Arms + Armbands + Gloves ---
    auto drawArm = [&](const Matrix& mUp, const Matrix& mFore, const Matrix& mHand, bool isRight) {
        DrawUniformPart(mUp, {0.0f, -0.14f, 0.0f}, {0.135f, 0.28f, 0.135f}, useTex ? uniTint : uniPrimary, texIdx, useTex);
        // Faction armband on upper arm
        DrawBoxInBone(mUp, {isRight ? 0.012f : -0.012f, -0.10f, 0.0f}, {0.148f, 0.068f, 0.148f}, patchCol);
        // Elbow pad + forearm
        DrawBoxInBone(mFore, {0.0f, -0.02f, 0.055f}, {0.095f, 0.095f, 0.045f}, kneeCol);
        DrawUniformPart(mFore, {0.0f, -0.13f, 0.0f}, {0.115f, 0.26f, 0.115f}, useTex ? uniTint : uniSecondary, texIdx, useTex);
        // Gloved hand
        DrawBoxInBone(mHand, {0.0f, -0.03f, -0.01f}, {0.092f, 0.095f, 0.105f}, gloveCol);
    };
    drawArm(mUpArmL, mForeL, mHandL, false);
    drawArm(mUpArmR, mForeR, mHandR, true);

    // --- Weapon in right hand ---
    if (desc.holdingWeapon && !desc.inVehicle && !desc.dead) {
        DrawWeapon3P(mHandR, desc.weaponCategory, metalDark, metalTrim, ScaleColor(kit.vestColor, 0.75f));
    }

    // --- Detailed Head, Balaclava, Helmet, NVG, Goggles, Headset ---
    DrawSphereInBone(mHead, {0.0f, 0.02f, 0.0f}, {0.128f, 0.148f, 0.138f}, skinCol);
    DrawSphereInBone(mHead, {0.0f, -0.025f, -0.012f}, {0.132f, 0.098f, 0.135f}, balaclavaCol);
    if (lod == 0) {
        DrawBoxInBone(mHead, {-0.044f, 0.042f, -0.132f}, {0.032f, 0.020f, 0.018f}, Color{28, 26, 24, 255});
        DrawBoxInBone(mHead, { 0.044f, 0.042f, -0.132f}, {0.032f, 0.020f, 0.018f}, Color{28, 26, 24, 255});
    }

    // Helmet shell
    float helmScale = (kit.helmet == HelmetStyle::HeavyVisor) ? 1.10f : (kit.helmet == HelmetStyle::MichAch ? 1.05f : 1.0f);
    DrawSphereInBone(mHead, {0.0f, 0.085f, 0.006f}, {0.162f * helmScale, 0.125f * helmScale, 0.172f * helmScale}, helmetCol);
    DrawBoxInBone(mHead, {0.0f, 0.090f, -0.140f}, {0.21f * helmScale, 0.034f, 0.068f}, helmetDark);

    // Goggles
    Color lensCol = (kit.goggles == GoggleStyle::Clear) ? Color{178, 210, 224, 200} :
                    (kit.goggles == GoggleStyle::Tinted ? Color{22, 30, 38, 255} : Color{36, 42, 46, 255});
    float gogY = (kit.goggles == GoggleStyle::FlippedUp) ? 0.118f : 0.042f;
    float gogZ = (kit.goggles == GoggleStyle::FlippedUp) ? -0.155f : -0.148f;
    DrawBoxInBone(mHead, {0.0f, gogY, gogZ}, {0.195f, 0.062f, 0.036f}, Color{32, 32, 30, 255});
    if (lod == 0) {
        DrawBoxInBone(mHead, {-0.048f, gogY, gogZ - 0.015f}, {0.068f, 0.044f, 0.018f}, lensCol);
        DrawBoxInBone(mHead, { 0.048f, gogY, gogZ - 0.015f}, {0.068f, 0.044f, 0.018f}, lensCol);
    }

    // NVG PVS-31 mount & dual tubes (Recon preset)
    if (lod == 0) {
        DrawBoxInBone(mHead, {0.0f, 0.132f, -0.162f}, {0.072f, 0.062f, 0.035f}, metalDark);
        if (kit.helmet == HelmetStyle::FastNVG) {
            DrawBoxInBone(mHead, {-0.040f, 0.055f, -0.188f}, {0.046f, 0.046f, 0.092f}, Color{26, 28, 32, 255});
            DrawBoxInBone(mHead, { 0.040f, 0.055f, -0.188f}, {0.046f, 0.046f, 0.092f}, Color{26, 28, 32, 255});
            DrawBoxInBone(mHead, {-0.040f, 0.055f, -0.236f}, {0.034f, 0.034f, 0.012f}, Color{52, 224, 134, 255});
            DrawBoxInBone(mHead, { 0.040f, 0.055f, -0.236f}, {0.034f, 0.034f, 0.012f}, Color{52, 224, 134, 255});
        }
        if (kit.helmet == HelmetStyle::HeavyVisor) {
            // Heavy armored face shield
            DrawBoxInBone(mHead, {0.0f, 0.03f, -0.168f}, {0.23f, 0.145f, 0.032f}, helmetDark);
            DrawBoxInBone(mHead, {0.0f, 0.042f, -0.185f}, {0.165f, 0.042f, 0.012f}, Color{36, 48, 56, 255});
        }
        // ARC rails + tactical comms headset earcups + mic boom
        for (int s = -1; s <= 1; s += 2) {
            DrawBoxInBone(mHead, {s * 0.162f, 0.072f, 0.0f}, {0.025f, 0.044f, 0.155f}, helmetDark);
            DrawBoxInBone(mHead, {s * 0.158f, 0.010f, 0.01f}, {0.045f, 0.098f, 0.088f}, Color{34, 36, 32, 255});
        }
        DrawBoxInBone(mHead, {-0.105f, -0.028f, -0.102f}, {0.10f, 0.014f, 0.018f}, metalDark);
    }
}

EquipmentLoadout CharacterSystem::PresetToEquipmentLoadout(int gearPreset) {
    EquipmentLoadout eq{};
    switch (std::clamp(gearPreset, 0, 5)) {
        case 0: eq.helmetId = "fast_highcut"; eq.vestId = "plate_carrier"; eq.backpackId = "assault_20l"; eq.gogglesId = "flipped_up"; eq.pouchId = "rifle_mag_3x"; break;
        case 1: eq.helmetId = "fast_nvg";     eq.vestId = "chest_rig";     eq.backpackId = "radio_pack";  eq.gogglesId = "tinted";     eq.pouchId = "rifle_mag_3x"; break;
        case 2: eq.helmetId = "mich_ach";     eq.vestId = "plate_carrier"; eq.backpackId = "medic_pack";  eq.gogglesId = "clear";      eq.pouchId = "medic_ifak";   break;
        case 3: eq.helmetId = "heavy_visor";  eq.vestId = "iotv_heavy";    eq.backpackId = "bergen_45l";  eq.gogglesId = "tinted";     eq.pouchId = "heavy_mag_4x"; break;
        case 4: eq.helmetId = "fast_highcut"; eq.vestId = "plate_carrier"; eq.backpackId = "assault_20l"; eq.gogglesId = "tinted";     eq.pouchId = "rifle_mag_3x"; break;
        case 5: eq.helmetId = "fast_highcut"; eq.vestId = "plate_carrier"; eq.backpackId = "bergen_45l";  eq.gogglesId = "clear";      eq.pouchId = "rifle_mag_3x"; break;
    }
    return eq;
}

void CharacterSystem::DrawFirstPersonArms(const FirstPersonHandsDesc& desc) const {
    if (gltf_.HasFirstPersonRig()) {
        uint8_t fpState = desc.reloading ? static_cast<uint8_t>(AnimState::Reload) :
                          (desc.interacting ? static_cast<uint8_t>(AnimState::Interact) :
                          (desc.sprintBlend > 0.4f ? static_cast<uint8_t>(AnimState::Sprint) : static_cast<uint8_t>(AnimState::Idle)));
        if (gltf_.DrawFirstPersonRigGltf(desc.eyePos, desc.aimDir, fpState, desc.reloadProgress, 0.016f, desc.eyePos, fpPlayback_)) {
            return;
        }
    }
    LoadoutKit kit = BuildLoadoutKit(desc.faction, desc.gearPreset, true, 0);
    const Color sleeveCol = ScaleColor(kit.uniformPrimary, desc.lightMul);
    const Color cuffCol   = ScaleColor(kit.uniformSecondary, desc.lightMul);
    const Color gloveCol  = ScaleColor(kit.gloveColor, desc.lightMul);
    const Color knuckleCol= ScaleColor({24, 24, 26, 255}, desc.lightMul);
    const Color skinCol   = ScaleColor({210, 174, 142, 255}, desc.lightMul);

    Vector3 fwd = Vector3Normalize(desc.aimDir);
    Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, {0.0f, 1.0f, 0.0f}));
    Vector3 up = Vector3CrossProduct(right, fwd);

    const float relW = desc.reloading ? std::sin(std::clamp(desc.reloadProgress, 0.0f, 1.0f) * PI) : 0.0f;
    const float intW = desc.interacting ? std::sin(std::clamp(desc.interactProgress, 0.0f, 1.0f) * PI) : 0.0f;
    const float treatW = desc.treating ? (0.5f + 0.5f * std::sin(desc.walkPhase * 2.0f)) : 0.0f;

    // Left support hand position (follows handguard normally, drops to magazine during reload, reaches forward on interact)
    Vector3 leftHand = Vector3Add(desc.gunCenter,
        Vector3Add(Vector3Scale(fwd, 0.21f - relW * 0.14f + intW * 0.12f),
                   Vector3Add(Vector3Scale(right, -0.015f - relW * 0.04f + intW * 0.08f),
                              Vector3Scale(up, -0.038f - relW * 0.13f + intW * 0.06f + treatW * 0.04f))));
    // Right trigger hand position
    Vector3 rightHand = Vector3Add(desc.gunCenter,
        Vector3Add(Vector3Scale(fwd, -0.11f - desc.recoilKick * 0.015f),
                   Vector3Add(Vector3Scale(right, 0.01f),
                              Vector3Scale(up, -0.068f - treatW * 0.03f))));

    Vector3 leftElbow = Vector3Add(leftHand,
        Vector3Add(Vector3Scale(fwd, -0.27f),
                   Vector3Add(Vector3Scale(right, -0.19f), Vector3Scale(up, -0.145f))));
    Vector3 rightElbow = Vector3Add(rightHand,
        Vector3Add(Vector3Scale(fwd, -0.23f),
                   Vector3Add(Vector3Scale(right, 0.17f), Vector3Scale(up, -0.145f))));

    // Forearm combat sleeves with rolled cuffs
    DrawCylinderEx(leftElbow, leftHand, 0.056f, 0.044f, 10, sleeveCol);
    DrawCylinderEx(rightElbow, rightHand, 0.054f, 0.042f, 10, sleeveCol);

    Vector3 lCuffA = Vector3Lerp(leftElbow, leftHand, 0.72f);
    Vector3 lCuffB = Vector3Lerp(leftElbow, leftHand, 0.84f);
    DrawCylinderEx(lCuffA, lCuffB, 0.048f, 0.047f, 10, cuffCol);
    Vector3 rCuffA = Vector3Lerp(rightElbow, rightHand, 0.72f);
    Vector3 rCuffB = Vector3Lerp(rightElbow, rightHand, 0.84f);
    DrawCylinderEx(rCuffA, rCuffB, 0.046f, 0.045f, 10, cuffCol);

    // Subtle bare wrist strip between cuff and glove
    DrawCylinderEx(lCuffB, Vector3Lerp(leftElbow, leftHand, 0.90f), 0.040f, 0.039f, 8, skinCol);
    DrawCylinderEx(rCuffB, Vector3Lerp(rightElbow, rightHand, 0.90f), 0.039f, 0.038f, 8, skinCol);

    // Tactical wristwatch with illuminated dial on left wrist
    Vector3 watchPos = Vector3Add(lCuffB, Vector3Add(Vector3Scale(fwd, 0.015f), Vector3Scale(up, 0.028f)));
    DrawCylinderEx(Vector3Add(watchPos, Vector3Scale(right, -0.022f)),
                   Vector3Add(watchPos, Vector3Scale(right,  0.022f)),
                   0.023f, 0.023f, 10, Color{24, 26, 28, 255});
    DrawSphere(Vector3Add(watchPos, Vector3Scale(up, 0.018f)), 0.008f, Color{62, 198, 128, 255});

    // Articulated gloved palms + armored knuckle guards + thumb & fingers
    DrawSphere(leftHand, 0.043f, gloveCol);
    DrawSphere(rightHand, 0.041f, gloveCol);
    DrawSphere(Vector3Add(leftHand, Vector3Scale(up, 0.026f)), 0.024f, knuckleCol);
    DrawSphere(Vector3Add(rightHand, Vector3Scale(up, 0.024f)), 0.023f, knuckleCol);

    // Support hand gripping fingers wrapped under handguard
    for (int f = 0; f < 4; ++f) {
        Vector3 fb = Vector3Add(leftHand, Vector3Add(Vector3Scale(fwd, -0.02f + f * 0.016f), Vector3Scale(right, 0.025f)));
        DrawCylinderEx(fb, Vector3Add(fb, Vector3Scale(up, 0.032f)), 0.0095f, 0.0082f, 6, gloveCol);
    }
    // Left thumb wrapping along rail
    DrawCylinderEx(Vector3Add(leftHand, Vector3Scale(right, -0.024f)),
                   Vector3Add(leftHand, Vector3Add(Vector3Scale(fwd, 0.038f), Vector3Scale(up, 0.034f))),
                   0.011f, 0.009f, 6, gloveCol);

    // Right trigger fingers
    for (int f = 0; f < 3; ++f) {
        Vector3 fb = Vector3Add(rightHand, Vector3Add(Vector3Scale(fwd, 0.024f), Vector3Scale(up, 0.012f - f * 0.014f)));
        DrawCylinderEx(fb, Vector3Add(fb, Vector3Scale(right, -0.028f)), 0.009f, 0.0078f, 6, gloveCol);
    }
}

} // namespace lf::character
