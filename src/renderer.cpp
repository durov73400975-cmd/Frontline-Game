#include "touch.hpp"
#include "renderer.hpp"
#include "streets.hpp"
#include "world_assets.hpp"
#include "world_streaming.hpp"
#include "civilian_traffic.hpp"
#include "civilian_drive.hpp"
#include "interiors.hpp"
#include "prop_library.hpp"
#include "async_streaming.hpp"
#include "regions.hpp"
#include "regions_detail.hpp"

#include <algorithm>
#include <unordered_map>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace lf::render {

namespace {

static float sLeanAmt = 0.0f;      // -1 = lean left, +1 = lean right
static float sInspectTimer = 0.0f; // > 0 during weapon inspect animation [F8]
static float sSprintBlend = 0.0f;  // 0..1 smooth sprint cant blend

static lf::world::WorldAssetManager sWorldAssets;
static lf::world::WorldStreamer sWorldStreamer(64.0f);
static lf::world::CivilianTrafficSystem sTraffic;
static lf::world::CivilianDriveSystem sCivDrive;
static lf::world::InteriorSystem sInteriors;
static lf::world::PropLibraryManager sPropLibrary;
static lf::world::AsyncChunkLoader sAsyncLoader;
static std::unordered_map<uint64_t, lf::world::LoadedChunkData> sStreamedSectors;
static inline uint64_t PackSectorKey(int cx, int cz) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(cx)) << 32) | static_cast<uint32_t>(cz);
}
static std::vector<lf::world::WorldModelInstance> sRegionModels;
static std::vector<lf::world::WorldModelInstance> sVisibleWorldBatch;
struct OccluderWedge {
    float dx = 0.0f;
    float dz = 0.0f;
    float dist = 0.0f;
    float sinHalfAng = 0.0f;
    float radius = 0.0f;
};
static std::vector<OccluderWedge> sOccluders;
static std::string sLoadedRegionId;

void EnsureRegionModelsAndChunks(const lf::world::Terrain& terrain) {
    if (!sWorldAssets.IsLoaded()) {
        sWorldAssets.LoadAll();
        sPropLibrary.LoadAll(sWorldAssets.GetPbrShader(), sWorldAssets.HasPbrShader());
    }
    const std::string& id = terrain.GetMapId();
    if (sLoadedRegionId != id) {
        sLoadedRegionId = id;
        sWorldAssets.SetActiveRegion(id);
        sRegionModels.clear();
        sStreamedSectors.clear();
        sAsyncLoader.ClearRequested();
        if (lf::world::regions::IsRegionalMap(id)) {
            lf::world::regions::PopulateRegionWorldModels(
                id, terrain.GetLandmarks(), sRegionModels,
                [&](float x, float z) { return terrain.GetHeightAt(x, z); }
            );
        }
        sWorldStreamer.Rebuild(terrain.GetBoxes(), sRegionModels);
        sTraffic.BuildForRegion(id, [&](float x, float z) { return terrain.GetHeightAt(x, z); });
        sCivDrive.BuildForRegion(id, [&](float x, float z) { return terrain.GetHeightAt(x, z); });
        sInteriors.BuildForRegion(id, terrain.GetHeightAt(0.0f, 0.0f));
        sPropLibrary.PopulateWorldProps(id, [&](float x, float z) { return terrain.GetHeightAt(x, z); });
        if (!sAsyncLoader.IsRunning()) sAsyncLoader.Start("assets/world_chunks");
    }
}

Color ScaleLight(Color c, float k) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * k, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * k, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * k, 0.0f, 255.0f)),
        c.a
    };
}

Color BlendFog(Color c, Color fog, float t) {
    t = std::clamp(t, 0.0f, 0.90f);
    return Color{
        static_cast<unsigned char>(c.r + (fog.r - c.r) * t),
        static_cast<unsigned char>(c.g + (fog.g - c.g) * t),
        static_cast<unsigned char>(c.b + (fog.b - c.b) * t),
        c.a
    };
}

Color TintDirectional(Color c, float rMul, float gMul, float bMul) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * rMul, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * gMul, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * bMul, 0.0f, 255.0f)),
        c.a
    };
}

void DrawShadedBox(Vector3 c, Vector3 s, Color col) {
    float x = s.x * 0.5f, y = s.y * 0.5f, z = s.z * 0.5f;
    auto face = [&](Color fc, Vector3 a, Vector3 b, Vector3 cc, Vector3 d) {
        rlColor4ub(fc.r, fc.g, fc.b, fc.a);
        rlVertex3f(c.x + a.x, c.y + a.y, c.z + a.z);
        rlVertex3f(c.x + b.x, c.y + b.y, c.z + b.z);
        rlVertex3f(c.x + cc.x, c.y + cc.y, c.z + cc.z);
        rlVertex3f(c.x + d.x, c.y + d.y, c.z + d.z);
    };
    // Warm sunlit key-light faces (top/right) + cool sky-ambient shadow fill (left/back/bottom)
    rlBegin(RL_QUADS);
    face(TintDirectional(col, 1.05f, 1.03f, 0.98f), {-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z});
    face(TintDirectional(col, 0.44f, 0.46f, 0.52f), {-x, -y, -z}, {x, -y, -z}, {x, -y, z}, {-x, -y, z});
    face(TintDirectional(col, 0.90f, 0.89f, 0.86f), {-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z});
    face(TintDirectional(col, 0.68f, 0.71f, 0.78f), {x, -y, -z}, {-x, -y, -z}, {-x, y, -z}, {x, y, -z});
    face(TintDirectional(col, 0.98f, 0.95f, 0.89f), {x, -y, z}, {x, -y, -z}, {x, y, -z}, {x, y, z});
    face(TintDirectional(col, 0.60f, 0.63f, 0.71f), {-x, -y, -z}, {-x, -y, z}, {-x, y, z}, {-x, y, -z});
    rlEnd();
}

void DrawOrientedPart(Vector3 origin, float yawRad, Vector3 localOffset, Vector3 size, float localPitchDeg, Color col) {
    rlPushMatrix();
    rlTranslatef(origin.x, origin.y, origin.z);
    rlRotatef(-yawRad * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlTranslatef(localOffset.x, localOffset.y, localOffset.z);
    if (std::fabs(localPitchDeg) > 0.01f) {
        rlRotatef(localPitchDeg, 1.0f, 0.0f, 0.0f);
    }
    DrawShadedBox({0.0f, 0.0f, 0.0f}, size, col);
    rlPopMatrix();
}

void DrawOrientedSphere(Vector3 origin, float yawRad, Vector3 localOffset, Vector3 scale, Color col) {
    rlPushMatrix();
    rlTranslatef(origin.x, origin.y, origin.z);
    rlRotatef(-yawRad * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlTranslatef(localOffset.x, localOffset.y, localOffset.z);
    rlScalef(scale.x, scale.y, scale.z);
    DrawSphere({0.0f, 0.0f, 0.0f}, 1.0f, col);
    rlPopMatrix();
}

void DrawDetailedSoldier(Vector3 pos, float yaw, Color uniformCol, Color vestCol, Color helmetCol, float walkPhase,
                         bool holdingWeapon = true, bool isAlly = true, int variant = 0) {
    const float stride = std::sin(walkPhase);
    const float strideOpp = -stride;
    const float bob = std::fabs(std::sin(walkPhase)) * 0.045f;
    const float breath = std::sin(walkPhase * 0.35f) * 0.010f;
    const float lean = holdingWeapon ? 4.0f : 0.0f;

    const Color uniDark = ScaleLight(uniformCol, 0.78f);
    const Color uniLight = ScaleLight(uniformCol, 1.08f);
    const Color vestDark = ScaleLight(vestCol, 0.72f);
    const Color gearOlive = ScaleLight(vestCol, 0.88f);
    const Color helmetDark = ScaleLight(helmetCol, 0.72f);
    const Color bootCol = Color{36, 33, 29, 255};
    const Color bootSole = Color{20, 20, 22, 255};
    const Color kneePadCol = Color{40, 42, 38, 255};
    const Color gloveCol = Color{38, 38, 36, 255};
    const Color skinPalette[3] = {
        {214, 178, 146, 255},
        {196, 158, 126, 255},
        {222, 190, 158, 255}
    };
    const Color skinCol = skinPalette[std::abs(variant) % 3];
    const int role = std::abs(variant) % 4; // 0=Radio, 1=Pointman/NVG, 2=Medic, 3=Breacher
    const Color balaclavaCol = Color{48, 52, 46, 255};
    const Color metalDark = Color{34, 36, 39, 255};
    const Color metalTrim = Color{66, 70, 74, 255};
    const Color lensCol = Color{24, 34, 42, 255};
    const Color patchCol = isAlly ? Color{48, 128, 208, 255} : Color{186, 54, 48, 255};

    // Soft ground contact shadow directly under soldier
    DrawCylinder({pos.x + 0.08f, pos.y + 0.025f, pos.z + 0.08f}, 0.44f, 0.44f, 0.02f, 14, Color{16, 18, 20, 96});

    // Articulated legs: boots + soles + shins + knee pads + thighs
    for (int side = -1; side <= 1; side += 2) {
        float sx = side * 0.135f;
        float sw = (side < 0) ? stride : strideOpp;
        float thighPitch = sw * 22.0f;
        float shinPitch = std::max(0.0f, -sw) * 26.0f + sw * 8.0f;
        float legFwd = sw * 0.16f;
        float footLift = std::max(0.0f, sw) * 0.045f;

        // Thigh
        DrawOrientedPart(pos, yaw, {sx, 0.68f + bob * 0.5f, -legFwd * 0.45f}, {0.205f, 0.38f, 0.215f}, thighPitch, uniDark);
        // Knee pad
        DrawOrientedPart(pos, yaw, {sx, 0.48f + bob * 0.4f, -legFwd * 0.72f - 0.115f}, {0.145f, 0.13f, 0.075f}, thighPitch * 0.6f, kneePadCol);
        // Shin / tactical pants cuff
        DrawOrientedPart(pos, yaw, {sx, 0.30f + footLift, -legFwd * 0.90f}, {0.175f, 0.34f, 0.185f}, shinPitch, uniDark);
        // Combat boot + thick rubber sole + toe cap
        DrawOrientedPart(pos, yaw, {sx, 0.125f + footLift, -legFwd - 0.03f}, {0.165f, 0.19f, 0.23f}, shinPitch * 0.4f, bootCol);
        DrawOrientedPart(pos, yaw, {sx, 0.045f + footLift, -legFwd - 0.05f}, {0.175f, 0.06f, 0.29f}, shinPitch * 0.3f, bootSole);
    }

    // Tactical drop-leg holster (right thigh) & utility pouch (left thigh)
    DrawOrientedPart(pos, yaw, { 0.255f, 0.66f + bob * 0.5f, -0.02f}, {0.09f, 0.22f, 0.13f}, 0.0f, Color{44, 44, 40, 255});
    DrawOrientedPart(pos, yaw, {-0.250f, 0.68f + bob * 0.5f,  0.00f}, {0.08f, 0.18f, 0.15f}, 0.0f, vestDark);

    // Pelvis & tactical duty belt with metallic buckle
    DrawOrientedPart(pos, yaw, {0.0f, 0.87f + bob, 0.0f}, {0.47f, 0.16f, 0.28f}, 0.0f, uniDark);
    DrawOrientedPart(pos, yaw, {0.0f, 0.93f + bob, 0.0f}, {0.50f, 0.075f, 0.31f}, 0.0f, Color{38, 36, 30, 255});
    DrawOrientedPart(pos, yaw, {0.0f, 0.93f + bob, -0.162f}, {0.10f, 0.07f, 0.03f}, 0.0f, metalTrim);

    // Torso (combat jacket)
    float ty = 1.21f + bob + breath;
    DrawOrientedPart(pos, yaw, {0.0f, ty, 0.0f}, {0.50f, 0.56f, 0.29f}, lean, uniformCol);

    // Layered tactical plate carrier vest (front + rear armor plates + cummerbund)
    DrawOrientedPart(pos, yaw, {0.0f, ty + 0.02f, -0.145f}, {0.42f, 0.44f, 0.09f}, lean, vestCol);
    DrawOrientedPart(pos, yaw, {0.0f, ty + 0.02f,  0.145f}, {0.42f, 0.44f, 0.09f}, lean, vestCol);
    DrawOrientedPart(pos, yaw, {-0.25f, ty - 0.03f, 0.0f}, {0.07f, 0.24f, 0.28f}, lean, vestDark);
    DrawOrientedPart(pos, yaw, { 0.25f, ty - 0.03f, 0.0f}, {0.07f, 0.24f, 0.28f}, lean, vestDark);

    // 3 chest rifle magazine pouches + admin pouch + shoulder straps
    for (int m = -1; m <= 1; ++m) {
        DrawOrientedPart(pos, yaw, {m * 0.115f, ty - 0.06f, -0.205f}, {0.092f, 0.18f, 0.065f}, lean, gearOlive);
    }
    DrawOrientedPart(pos, yaw, {0.0f, ty + 0.13f, -0.198f}, {0.20f, 0.09f, 0.045f}, lean, vestDark);
    DrawOrientedPart(pos, yaw, {-0.14f, ty + 0.24f, 0.0f}, {0.095f, 0.07f, 0.32f}, lean, vestDark);
    DrawOrientedPart(pos, yaw, { 0.14f, ty + 0.24f, 0.0f}, {0.095f, 0.07f, 0.32f}, lean, vestDark);

    // Shoulder radio unit + whip antenna rising past helmet
    DrawOrientedPart(pos, yaw, {-0.20f, ty + 0.10f, 0.18f}, {0.09f, 0.18f, 0.07f}, 0.0f, metalDark);
    DrawOrientedPart(pos, yaw, {-0.20f, ty + 0.42f, 0.18f}, {0.018f, 0.56f, 0.018f}, -4.0f, Color{24, 24, 26, 255});

    // Assault backpack + rolled sleeping mat + side hydration pouch
    DrawOrientedPart(pos, yaw, {0.0f, ty + 0.02f, 0.25f}, {0.36f, 0.44f, 0.19f}, lean, gearOlive);
    DrawOrientedPart(pos, yaw, {0.0f, ty + 0.27f, 0.24f}, {0.32f, 0.10f, 0.11f}, 0.0f, Color{72, 78, 56, 255});
    DrawOrientedPart(pos, yaw, {0.20f, ty - 0.02f, 0.23f}, {0.09f, 0.22f, 0.11f}, 0.0f, vestDark);

    // Shoulder armor pads & faction recognition armbands
    for (int side = -1; side <= 1; side += 2) {
        DrawOrientedPart(pos, yaw, {side * 0.295f, ty + 0.20f, 0.0f}, {0.14f, 0.15f, 0.20f}, lean, uniLight);
        DrawOrientedPart(pos, yaw, {side * 0.315f, ty + 0.14f, 0.0f}, {0.16f, 0.075f, 0.21f}, lean, patchCol);
    }

    // Neck collar / balaclava neck gaiter
    DrawOrientedPart(pos, yaw, {0.0f, ty + 0.31f, 0.0f}, {0.20f, 0.11f, 0.20f}, 0.0f, balaclavaCol);

    // Arms (upper arm, elbow pad, forearm, tactical gloves)
    if (holdingWeapon) {
        // Right arm (trigger hand)
        DrawOrientedPart(pos, yaw, { 0.30f, ty + 0.06f, -0.04f}, {0.145f, 0.27f, 0.145f}, 24.0f, uniformCol);
        DrawOrientedPart(pos, yaw, { 0.27f, ty - 0.04f, -0.17f}, {0.13f, 0.13f, 0.22f}, -8.0f, uniDark);
        DrawOrientedPart(pos, yaw, { 0.20f, ty - 0.02f, -0.30f}, {0.11f, 0.11f, 0.12f}, 0.0f, gloveCol);
        // Left arm (support hand reaching forward to rifle handguard)
        DrawOrientedPart(pos, yaw, {-0.28f, ty + 0.07f, -0.08f}, {0.145f, 0.27f, 0.145f}, 36.0f, uniformCol);
        DrawOrientedPart(pos, yaw, {-0.14f, ty - 0.02f, -0.29f}, {0.125f, 0.12f, 0.25f}, -10.0f, uniDark);
        DrawOrientedPart(pos, yaw, { 0.06f, ty - 0.01f, -0.45f}, {0.105f, 0.105f, 0.12f}, 0.0f, gloveCol);

        // Tactical assault rifle held in ready stance
        float wy = ty + 0.015f;
        DrawOrientedPart(pos, yaw, {0.16f, wy + 0.00f, -0.26f}, {0.07f, 0.10f, 0.24f}, 0.0f, metalDark); // buttstock
        DrawOrientedPart(pos, yaw, {0.15f, wy + 0.02f, -0.42f}, {0.075f, 0.11f, 0.30f}, 0.0f, metalTrim); // receiver
        DrawOrientedPart(pos, yaw, {0.15f, wy - 0.06f, -0.46f}, {0.055f, 0.15f, 0.08f}, 14.0f, metalDark); // curved magazine
        DrawOrientedPart(pos, yaw, {0.15f, wy + 0.02f, -0.64f}, {0.062f, 0.072f, 0.22f}, 0.0f, Color{48, 52, 46, 255}); // handguard
        DrawOrientedPart(pos, yaw, {0.15f, wy + 0.025f, -0.84f}, {0.028f, 0.028f, 0.26f}, 0.0f, metalDark); // barrel
        DrawOrientedPart(pos, yaw, {0.15f, wy + 0.025f, -0.97f}, {0.038f, 0.038f, 0.055f}, 0.0f, Color{22, 22, 24, 255}); // muzzle brake
        DrawOrientedPart(pos, yaw, {0.15f, wy + 0.10f, -0.43f}, {0.048f, 0.055f, 0.095f}, 0.0f, Color{28, 30, 32, 255}); // red-dot optic
    } else {
        // Natural swinging idle/patrol arms (used on training dummies)
        for (int side = -1; side <= 1; side += 2) {
            float sw = (side < 0) ? strideOpp : stride;
            DrawOrientedPart(pos, yaw, {side * 0.32f, ty + 0.04f, -sw * 0.05f}, {0.15f, 0.28f, 0.15f}, sw * 14.0f, uniformCol);
            DrawOrientedPart(pos, yaw, {side * 0.32f, ty - 0.18f, -sw * 0.12f}, {0.125f, 0.24f, 0.125f}, sw * 18.0f, uniDark);
            DrawOrientedPart(pos, yaw, {side * 0.32f, ty - 0.32f, -sw * 0.14f}, {0.11f, 0.11f, 0.11f}, 0.0f, gloveCol);
        }
    }

    // Detailed Head: skull, balaclava mask, eyes/brow band, rounded FAST helmet, rails, NVG mount, goggles, headset
    float hy = 1.65f + bob * 1.1f + breath * 0.8f;
    DrawOrientedSphere(pos, yaw, {0.0f, hy, 0.0f}, {0.135f, 0.155f, 0.145f}, skinCol);
    // Lower face balaclava mask
    DrawOrientedSphere(pos, yaw, {0.0f, hy - 0.045f, -0.015f}, {0.138f, 0.105f, 0.142f}, balaclavaCol);
    // Brow + dark eyes
    DrawOrientedPart(pos, yaw, {-0.048f, hy + 0.025f, -0.138f}, {0.036f, 0.022f, 0.022f}, 0.0f, Color{30, 28, 26, 255});
    DrawOrientedPart(pos, yaw, { 0.048f, hy + 0.025f, -0.138f}, {0.036f, 0.022f, 0.022f}, 0.0f, Color{30, 28, 26, 255});

    // High-cut ballistic FAST/MICH helmet shell + front brim
    DrawOrientedSphere(pos, yaw, {0.0f, hy + 0.068f, 0.008f}, {0.168f, 0.128f, 0.178f}, helmetCol);
    DrawOrientedPart(pos, yaw, {0.0f, hy + 0.072f, -0.145f}, {0.22f, 0.036f, 0.075f}, -8.0f, helmetDark);
    // NVG mount shroud (flipped down dual-tube PVS-31 on Pointman role)
    DrawOrientedPart(pos, yaw, {0.0f, hy + 0.115f, -0.168f}, {0.075f, 0.068f, 0.038f}, -16.0f, metalDark);
    if (role == 1) {
        DrawOrientedPart(pos, yaw, {-0.042f, hy + 0.038f, -0.195f}, {0.048f, 0.048f, 0.095f}, 0.0f, Color{28, 30, 34, 255});
        DrawOrientedPart(pos, yaw, { 0.042f, hy + 0.038f, -0.195f}, {0.048f, 0.048f, 0.095f}, 0.0f, Color{28, 30, 34, 255});
        DrawOrientedPart(pos, yaw, {-0.042f, hy + 0.038f, -0.244f}, {0.036f, 0.036f, 0.012f}, 0.0f, Color{48, 210, 128, 255});
        DrawOrientedPart(pos, yaw, { 0.042f, hy + 0.038f, -0.244f}, {0.036f, 0.036f, 0.012f}, 0.0f, Color{48, 210, 128, 255});
    } else if (role == 2) {
        // Combat Medic pouch cross badge on backpack & shoulder
        DrawOrientedPart(pos, yaw, {0.0f, ty + 0.04f, 0.352f}, {0.11f, 0.032f, 0.018f}, lean, Color{215, 42, 42, 255});
        DrawOrientedPart(pos, yaw, {0.0f, ty + 0.04f, 0.352f}, {0.032f, 0.11f, 0.018f}, lean, Color{215, 42, 42, 255});
    } else if (role == 3) {
        // Heavy breacher extra neck & shoulder armor pads
        DrawOrientedPart(pos, yaw, {-0.34f, ty + 0.24f, 0.0f}, {0.12f, 0.16f, 0.24f}, lean, vestDark);
        DrawOrientedPart(pos, yaw, { 0.34f, ty + 0.24f, 0.0f}, {0.12f, 0.16f, 0.24f}, lean, vestDark);
    }
    // Flipped-up tactical goggles with dark glossy lenses
    DrawOrientedPart(pos, yaw, {0.0f, hy + 0.095f, -0.162f}, {0.205f, 0.072f, 0.042f}, -10.0f, Color{34, 34, 32, 255});
    DrawOrientedPart(pos, yaw, {-0.052f, hy + 0.095f, -0.178f}, {0.072f, 0.048f, 0.022f}, -10.0f, lensCol);
    DrawOrientedPart(pos, yaw, { 0.052f, hy + 0.095f, -0.178f}, {0.072f, 0.048f, 0.022f}, -10.0f, lensCol);
    // Side accessory rails & tactical comms headset earcups + mic boom
    for (int side = -1; side <= 1; side += 2) {
        DrawOrientedPart(pos, yaw, {side * 0.168f, hy + 0.055f, 0.0f}, {0.028f, 0.048f, 0.16f}, 0.0f, helmetDark);
        DrawOrientedPart(pos, yaw, {side * 0.162f, hy - 0.01f, 0.01f}, {0.048f, 0.105f, 0.095f}, 0.0f, Color{36, 38, 34, 255});
    }
    DrawOrientedPart(pos, yaw, {-0.115f, hy - 0.05f, -0.11f}, {0.11f, 0.016f, 0.02f}, 0.0f, metalDark);
}

void DrawDetailedVehicle(const lf::gameplay::Vehicle& v, Color fog, float fogFactor, float lightMul, float elapsed) {
    int dmg = v.damageStage();
    float dmgDark = (dmg == 3) ? 0.42f : (dmg == 2 ? 0.68f : (dmg == 1 ? 0.86f : 1.0f));
    Color base = v.destroyed ? Color{44, 42, 40, 255} : ScaleLight(v.bodyColor, dmgDark);
    base = BlendFog(ScaleLight(base, lightMul), fog, fogFactor);
    Color dark = BlendFog(ScaleLight(Color{28, 30, 28, 255}, lightMul), fog, fogFactor);
    Color trim = BlendFog(ScaleLight(Color{54, 58, 52, 255}, lightMul), fog, fogFactor);
    Color glass = BlendFog(Color{62, 84, 96, 175}, fog, fogFactor);
    Color seatCol = BlendFog(ScaleLight(Color{48, 44, 38, 255}, lightMul), fog, fogFactor);

    Vector3 fwd = {std::sin(v.yaw), 0.0f, -std::cos(v.yaw)};
    Vector3 right = {std::cos(v.yaw), 0.0f, std::sin(v.yaw)};
    // Suspension spring-damper height + acceleration/brake pitch + cornering roll
    float susp = v.suspHeight + std::sin(elapsed * 14.0f) * std::min(0.05f, std::fabs(v.speed) * 0.0028f);
    Vector3 center = {v.pos.x + right.x * (v.bodyRoll * 0.45f), v.pos.y + v.size.y * 0.55f + susp, v.pos.z + right.z * (v.bodyRoll * 0.45f)};

    DrawCylinder({v.pos.x + 0.35f, v.pos.y + 0.03f, v.pos.z + 0.35f}, std::max(v.size.x, v.size.z) * 0.62f, std::max(v.size.x, v.size.z) * 0.62f, 0.02f, 16, Color{14, 16, 18, 92});
    DrawShadedBox(center, v.size, base);
    DrawCubeWires(center, v.size.x + 0.04f, v.size.y + 0.04f, v.size.z + 0.04f, Color{22, 24, 22, 145});

    // Interior cabin detail (dashboard, steering wheel, seats)
    if (!v.destroyed) {
        Vector3 dashPos = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.28f), {0.0f, v.size.y * 0.14f, 0.0f}));
        DrawCube(dashPos, v.size.x * 0.72f, 0.28f, 0.34f, dark);
        Vector3 steerPos = Vector3Add(dashPos, Vector3Add(Vector3Scale(right, -v.size.x * 0.20f), {0.0f, 0.16f, 0.0f}));
        DrawCylinder(steerPos, 0.17f, 0.17f, 0.04f, 10, trim);
        float stCos = std::cos(v.steerAngle * 2.2f);
        float stSin = std::sin(v.steerAngle * 2.2f);
        DrawLine3D({steerPos.x - right.x * stCos * 0.16f, steerPos.y + stSin * 0.16f + 0.03f, steerPos.z - right.z * stCos * 0.16f},
                   {steerPos.x + right.x * stCos * 0.16f, steerPos.y - stSin * 0.16f + 0.03f, steerPos.z + right.z * stCos * 0.16f}, Color{210, 178, 86, 235});
        for (int s = -1; s <= 1; s += 2) {
            Vector3 sp = Vector3Add(center, Vector3Add(Vector3Scale(right, s * v.size.x * 0.20f), {0.0f, -0.05f, 0.0f}));
            DrawCube(sp, 0.44f, 0.52f, 0.44f, seatCol);
        }
    }

    // High-detail military exterior: sloped glacis/hood, bumpers, fenders, spare wheel, exhaust, fuel drums, mirrors
    if (!v.destroyed) {
        // Sloped front hood / armor glacis plate (breaks up rectangular box silhouette)
        Vector3 hoodBase = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.44f), {0.0f, -v.size.y * 0.08f + v.bodyPitch * 1.4f, 0.0f}));
        Vector3 hoodTip  = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.56f), {0.0f, -v.size.y * 0.28f + v.bodyPitch * 1.4f, 0.0f}));
        DrawCylinderEx(hoodBase, hoodTip, v.size.x * 0.38f, v.size.x * 0.28f, 6, base);

        // Front & rear heavy steel bumpers + tow hooks
        Vector3 fBump = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.53f), {0.0f, -v.size.y * 0.34f, 0.0f}));
        Vector3 rBump = Vector3Add(center, Vector3Add(Vector3Scale(fwd, -v.size.z * 0.52f), {0.0f, -v.size.y * 0.34f, 0.0f}));
        DrawCylinderEx(Vector3Subtract(fBump, Vector3Scale(right, v.size.x * 0.48f)),
                       Vector3Add(fBump, Vector3Scale(right, v.size.x * 0.48f)), 0.11f, 0.11f, 8, dark);
        DrawCylinderEx(Vector3Subtract(rBump, Vector3Scale(right, v.size.x * 0.48f)),
                       Vector3Add(rBump, Vector3Scale(right, v.size.x * 0.48f)), 0.10f, 0.10f, 8, dark);

        // Rear cylindrical fuel drums & vertical exhaust stack
        Vector3 drumL = Vector3Add(center, Vector3Add(Vector3Scale(fwd, -v.size.z * 0.54f), Vector3Scale(right, -v.size.x * 0.24f)));
        Vector3 drumR = Vector3Add(center, Vector3Add(Vector3Scale(fwd, -v.size.z * 0.54f), Vector3Scale(right,  v.size.x * 0.24f)));
        DrawCylinderEx(Vector3Subtract(drumL, Vector3Scale(right, 0.22f)), Vector3Add(drumL, Vector3Scale(right, 0.22f)), 0.22f, 0.22f, 10, trim);
        DrawCylinderEx(Vector3Subtract(drumR, Vector3Scale(right, 0.22f)), Vector3Add(drumR, Vector3Scale(right, 0.22f)), 0.22f, 0.22f, 10, trim);

        Vector3 exhBase = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.08f), Vector3Scale(right, v.size.x * 0.52f)));
        DrawCylinderEx(exhBase, {exhBase.x, exhBase.y + v.size.y * 0.62f, exhBase.z}, 0.06f, 0.07f, 8, dark);

        // Side mirrors & fender flares
        for (int s = -1; s <= 1; s += 2) {
            Vector3 mir = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.32f), Vector3Scale(right, s * (v.size.x * 0.58f))));
            mir.y += v.size.y * 0.24f;
            DrawLine3D(Vector3Subtract(mir, Vector3Scale(right, s * 0.18f)), mir, dark);
            DrawCube(mir, 0.08f, 0.24f, 0.14f, dark);
        }

        // Spare wheel mounted on rear for Jeep / BTR / Truck
        if (!v.isTracked && v.type != lf::gameplay::VehicleType::Quad) {
            Vector3 spare = Vector3Add(center, Vector3Add(Vector3Scale(fwd, -v.size.z * 0.54f), {0.0f, 0.18f, 0.0f}));
            DrawSphere(spare, 0.34f, dark);
            DrawSphere(spare, 0.16f, trim);
        }

        // Commander hatch cupola & optics periscope on turret vehicles
        if (v.hasTurret) {
            Vector3 cupola = {v.pos.x + right.x * 0.36f, v.pos.y + v.size.y + 1.02f + susp, v.pos.z + right.z * 0.36f};
            DrawCylinder(cupola, 0.28f, 0.30f, 0.22f, 10, trim);
            DrawSphere({cupola.x + fwd.x * 0.22f, cupola.y + 0.18f, cupola.z + fwd.z * 0.22f}, 0.08f, Color{40, 145, 195, 255});
        }
    }

    // Armored side skirts, ERA Kontakt reactive armor bricks & waving radio whip antenna
    if (v.isArmored) {
        Vector3 armL = Vector3Add(center, Vector3Scale(right, -v.size.x * 0.52f));
        Vector3 armR = Vector3Add(center, Vector3Scale(right,  v.size.x * 0.52f));
        DrawShadedBox({armL.x, center.y - 0.15f + v.bodyRoll * 0.6f, armL.z}, {0.22f, v.size.y * 0.55f, v.size.z * 0.88f}, trim);
        DrawShadedBox({armR.x, center.y - 0.15f - v.bodyRoll * 0.6f, armR.z}, {0.22f, v.size.y * 0.55f, v.size.z * 0.88f}, trim);
        for (int e = -2; e <= 2; ++e) {
            Vector3 brickL = Vector3Add(armL, Vector3Scale(fwd, e * (v.size.z * 0.16f)));
            Vector3 brickR = Vector3Add(armR, Vector3Scale(fwd, e * (v.size.z * 0.16f)));
            DrawShadedBox({brickL.x - right.x * 0.12f, brickL.y + 0.08f, brickL.z - right.z * 0.12f}, {0.10f, 0.24f, 0.34f}, dark);
            DrawShadedBox({brickR.x + right.x * 0.12f, brickR.y + 0.08f, brickR.z + right.z * 0.12f}, {0.10f, 0.24f, 0.34f}, dark);
        }
        // Flexible waving vehicle radio antenna
        Vector3 antBase = Vector3Add(center, Vector3Add(Vector3Scale(fwd, -v.size.z * 0.34f), Vector3Scale(right, -v.size.x * 0.34f)));
        antBase.y += v.size.y * 0.50f;
        float swayA = std::sin(elapsed * 7.5f + v.pos.x) * (0.14f + std::fabs(v.speed) * 0.02f);
        Vector3 antTip{antBase.x - fwd.x * swayA, antBase.y + 2.35f, antBase.z - fwd.z * swayA};
        DrawLine3D(antBase, antTip, Color{24, 24, 28, 255});
    }
    // Off-road dust plumes kicking up behind moving vehicles
    if (!v.destroyed && std::fabs(v.speed) > 5.5f) {
        for (int p = 0; p < 3; ++p) {
            float drift = std::fmod(elapsed * 4.5f + p * 0.9f + v.pos.x * 0.1f, 2.4f);
            Vector3 dustP = Vector3Add(v.pos, Vector3Scale(fwd, -(v.size.z * 0.55f + drift * 2.2f)));
            dustP.y += 0.35f + drift * 0.55f;
            unsigned char da = static_cast<unsigned char>((1.0f - drift / 2.4f) * 110.0f);
            DrawSphere(dustP, 0.42f + drift * 0.46f, ScaleLight(Color{174, 158, 134, da}, lightMul));
        }
    }
    // Engine compartment black smoke & flicker flame when heavily damaged (stage >= 2)
    if (dmg >= 2) {
        Vector3 eng = Vector3Add(center, Vector3Scale(fwd, v.size.z * 0.34f));
        float rise = std::fmod(elapsed * 3.0f + v.pos.x, 4.2f);
        unsigned char sa = static_cast<unsigned char>((1.0f - rise / 4.2f) * 160.0f);
        DrawSphere({eng.x, eng.y + 0.45f + rise, eng.z}, 0.55f + rise * 0.28f, Color{38, 36, 36, sa});
        if (dmg == 3) {
            float fl = 0.75f + 0.25f * std::sin(elapsed * 18.0f + v.pos.z);
            DrawSphere({eng.x, eng.y + 0.52f, eng.z}, 0.52f * fl, Color{255, 132, 32, 210});
        }
    }

    // Animated tracks (T-72 / BMP-2) or rotating wheels with tread/spoke indicators
    if (v.isTracked) {
        for (int s = -1; s <= 1; s += 2) {
            Vector3 trackCenter = Vector3Add(v.pos, Vector3Scale(right, s * v.size.x * 0.51f));
            DrawCube({trackCenter.x, trackCenter.y + 0.46f, trackCenter.z}, 0.56f, 0.72f, v.size.z * 0.90f, dark);
            // Moving tread cleats
            int links = 9;
            for (int k = 0; k < links; ++k) {
                float u = std::fmod((static_cast<float>(k) / links) + v.trackOffset * 0.12f, 1.0f);
                if (u < 0.0f) u += 1.0f;
                float zOff = (u - 0.5f) * v.size.z * 0.86f;
                Vector3 lp = Vector3Add(v.pos, Vector3Add(Vector3Scale(fwd, zOff), Vector3Scale(right, s * v.size.x * 0.51f)));
                DrawCube({lp.x, lp.y + 0.84f, lp.z}, 0.60f, 0.08f, 0.20f, trim);
                DrawCube({lp.x, lp.y + 0.10f, lp.z}, 0.60f, 0.08f, 0.20f, trim);
            }
            // Road wheels inside track
            for (int r = 0; r < 6; ++r) {
                float t = (static_cast<float>(r) / 5.0f) * 2.0f - 1.0f;
                Vector3 rp = Vector3Add(v.pos, Vector3Add(Vector3Scale(fwd, t * v.size.z * 0.36f), Vector3Scale(right, s * v.size.x * 0.52f)));
                DrawSphere({rp.x, rp.y + 0.40f, rp.z}, 0.34f, trim);
            }
        }
    } else {
        int wheelPairs = (v.type == lf::gameplay::VehicleType::Quad) ? 2 : (v.type == lf::gameplay::VehicleType::Jeep ? 2 : 4);
        float wRad = (v.type == lf::gameplay::VehicleType::Quad) ? 0.32f : 0.44f;
        for (int i = 0; i < wheelPairs; ++i) {
            float t = (wheelPairs == 1) ? 0.0f : (static_cast<float>(i) / (wheelPairs - 1)) * 2.0f - 1.0f;
            float zOff = t * v.size.z * 0.36f;
            for (int s = -1; s <= 1; s += 2) {
                Vector3 wp = Vector3Add(v.pos, Vector3Add(Vector3Scale(fwd, zOff), Vector3Scale(right, s * v.size.x * 0.52f)));
                wp.y += wRad;
                DrawSphere(wp, wRad, dark);
                // Rotating lug/spoke marker showing wheel spin
                float sx = std::sin(v.wheelSpin) * (wRad * 0.62f);
                float sy = std::cos(v.wheelSpin) * (wRad * 0.62f);
                DrawSphere({wp.x + fwd.x * sx + right.x * s * 0.25f, wp.y + sy, wp.z + fwd.z * sx + right.z * s * 0.25f}, 0.09f, trim);
            }
        }
    }

    // Windshield
    Vector3 winPos = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.36f), {0.0f, v.size.y * 0.32f + v.bodyPitch * 1.4f, 0.0f}));
    DrawCube(winPos, v.size.x * 0.72f, 0.42f, 0.18f, glass);

    // Working headlights, brake lights & blinking turn signals
    if (!v.destroyed) {
        bool flickerOut = (dmg >= 2 && std::sin(elapsed * 23.0f) < -0.25f);
        for (int s = -1; s <= 1; s += 2) {
            // Headlights
            Vector3 hl = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.51f), Vector3Scale(right, s * v.size.x * 0.32f)));
            hl.y += -v.size.y * 0.10f + v.bodyPitch * 2.0f;
            Color hlCol = (v.lightsOn && !flickerOut) ? Color{255, 245, 200, 255} : Color{72, 72, 68, 255};
            DrawSphere(hl, 0.15f, hlCol);
            if (v.lightsOn && !flickerOut) {
                DrawSphere(Vector3Add(hl, Vector3Scale(fwd, 1.4f)), 0.55f, Color{255, 240, 175, 42});
                Vector3 pool = Vector3Add(v.pos, Vector3Scale(fwd, v.size.z * 0.5f + 5.8f));
                DrawCylinder({pool.x, v.pos.y + 0.05f, pool.z}, 2.4f, 2.4f, 0.02f, 10, Color{255, 242, 185, 28});
            }
            // Brake lights
            Vector3 bl = Vector3Add(center, Vector3Add(Vector3Scale(fwd, -v.size.z * 0.51f), Vector3Scale(right, s * v.size.x * 0.32f)));
            bl.y += -v.size.y * 0.10f - v.bodyPitch * 2.0f;
            Color blCol = v.braking ? Color{255, 42, 36, 255} : Color{112, 24, 24, 255};
            DrawSphere(bl, v.braking ? 0.16f : 0.11f, blCol);
            // Blinking amber turn signals
            bool sigOn = v.signalBlinkOn && ((s < 0 && v.turnSignal < 0) || (s > 0 && v.turnSignal > 0));
            if (sigOn) {
                Vector3 tf = Vector3Add(hl, Vector3Scale(right, s * 0.16f));
                Vector3 tr = Vector3Add(bl, Vector3Scale(right, s * 0.16f));
                DrawSphere(tf, 0.12f, Color{255, 175, 28, 255});
                DrawSphere(tr, 0.12f, Color{255, 175, 28, 255});
            }
        }
    }

    if (v.hasTurret) {
        bool isTank = (v.type == lf::gameplay::VehicleType::TankT72);
        Vector3 tBase = {v.pos.x, v.pos.y + v.size.y + 0.30f + susp, v.pos.z};
        float tRad = isTank ? 1.25f : 0.88f;
        float tH = isTank ? 0.72f : 0.56f;
        DrawCylinder(tBase, tRad, tRad * 1.12f, tH, 12, BlendFog(ScaleLight(Color{56, 68, 48, 255}, lightMul * dmgDark), fog, fogFactor));
        DrawCylinderEx({tBase.x - 0.6f, tBase.y + tH, tBase.z}, {tBase.x - 0.6f, tBase.y + tH + 2.1f, tBase.z}, 0.03f, 0.015f, 4, dark);
        float barrelLen = isTank ? 4.8f : 3.2f;
        float barrelRad = isTank ? 0.16f : 0.10f;
        DrawCylinderEx({tBase.x, tBase.y + tH * 0.45f, tBase.z},
                       {tBase.x + fwd.x * barrelLen, tBase.y + tH * 0.45f + v.bodyPitch * 1.8f, tBase.z + fwd.z * barrelLen},
                       barrelRad, barrelRad * 0.85f, 8, dark);
    }

    // Engine exhaust or damage smoke
    if (v.destroyed || dmg >= 1 || std::fabs(v.speed) > 1.0f) {
        int puffs = v.destroyed ? 4 : (dmg >= 2 ? 3 : 2);
        for (int s = 0; s < puffs; ++s) {
            float rise = std::fmod(elapsed * (v.destroyed ? 2.8f : 1.6f) + s * 1.2f, 4.2f);
            unsigned char a = static_cast<unsigned char>((1.0f - rise / 4.2f) * (v.destroyed ? 165.0f : (dmg >= 2 ? 120.0f : 70.0f)));
            if (dmg >= 2 || v.destroyed) {
                float spY = v.pos.y + v.size.y + std::fmod(elapsed * 5.2f + s * 0.9f, 2.6f);
                DrawSphere({v.pos.x + std::sin(elapsed * 13.0f + s) * 0.7f, spY, v.pos.z + std::cos(elapsed * 11.0f + s) * 0.7f}, 0.08f, Color{255, 190, 62, 230});
            }
            DrawSphere({v.pos.x + std::sin(elapsed + s) * 0.4f, v.pos.y + v.size.y + rise, v.pos.z},
                       0.45f + rise * 0.30f, Color{42, 42, 42, a});
        }
    }
}

void DrawDetailedDrone(const lf::gameplay::DroneState& d, float lightMul) {
    Color carbon = ScaleLight(d.frameColor, lightMul);
    Color armCol = ScaleLight(Color{56, 62, 68, 255}, lightMul);
    Color lensCol = Color{40, 165, 220, 255};
    Color ledCol = (d.battery > 25.0f) ? Color{80, 250, 120, 255} : Color{255, 72, 60, 255};

    Vector3 fwd = {std::sin(d.yaw), 0.0f, -std::cos(d.yaw)};
    Vector3 right = {std::cos(d.yaw), 0.0f, std::sin(d.yaw)};

    // Central chassis
    DrawCube(d.pos, 0.38f, 0.14f, 0.52f, carbon);
    // Stabilized gimbal camera dome underneath
    DrawSphere({d.pos.x + fwd.x * 0.18f, d.pos.y - 0.12f, d.pos.z + fwd.z * 0.18f}, 0.09f, lensCol);
    // Rear status LED
    DrawSphere({d.pos.x - fwd.x * 0.28f, d.pos.y + 0.02f, d.pos.z - fwd.z * 0.28f}, 0.045f, ledCol);

    // 4 arms + brushless motors + spinning propeller discs & blades
    const float sx[4] = {-1.0f, 1.0f, -1.0f, 1.0f};
    const float sz[4] = { 1.0f, 1.0f, -1.0f, -1.0f};
    for (int i = 0; i < 4; ++i) {
        Vector3 motor = Vector3Add(d.pos, Vector3Add(Vector3Scale(right, sx[i] * 0.44f), Vector3Scale(fwd, sz[i] * 0.40f)));
        motor.y += d.roll * sx[i] * 0.45f - d.visualPitch * sz[i] * 0.40f;
        DrawLine3D(d.pos, motor, armCol);
        DrawCylinder({motor.x, motor.y - 0.04f, motor.z}, 0.06f, 0.06f, 0.09f, 8, carbon);
        // Spinning propeller blur disc + rotating blade line
        DrawCylinder({motor.x, motor.y + 0.05f, motor.z}, 0.26f, 0.26f, 0.01f, 10, Color{205, 215, 220, 88});
        if (d.hasPropGuards) DrawCylinderWires({motor.x, motor.y + 0.05f, motor.z}, 0.29f, 0.29f, 0.06f, 10, armCol);
        float ang = d.propSpin + i * 1.1f;
        Vector3 bOff = {std::cos(ang) * 0.25f, 0.055f, std::sin(ang) * 0.25f};
        DrawLine3D(Vector3Subtract(motor, bOff), Vector3Add(motor, bOff), Color{24, 26, 28, 235});
    }
}

void DrawDetailedWeaponViewModel(const lf::character::CharacterSystem& chars,
                                 const lf::gameplay::Player& player,
                                 const lf::gameplay::WeaponSystem& weapons,
                                 int faction,
                                 int gearPreset,
                                 float lightMul,
                                 float elapsed) {
    const auto& def = *weapons.GetCurrentSlot().def;
    Vector3 fwd = Vector3Normalize(player.GetAimDirection());
    Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, {0.0f, 1.0f, 0.0f}));
    Vector3 up = Vector3CrossProduct(right, fwd);

    float breath = std::sin(elapsed * 2.1f) * (player.IsAiming() ? 0.0018f : 0.0045f);
    float swaySpd = player.IsSprinting() ? 13.0f : 5.8f;
    float swayAmp = player.IsSprinting() ? 0.016f : 0.009f;
    float bobX = player.IsAiming() ? 0.0f : std::cos(elapsed * swaySpd) * swayAmp;
    float bobY = player.IsAiming() ? breath : (std::fabs(std::sin(elapsed * swaySpd)) * (swayAmp * 1.15f) + breath);

    float sideOff = (player.IsAiming() ? 0.0f : 0.24f) + bobX + sLeanAmt * 0.18f;
    float downOff = (player.IsAiming() ? -0.135f : -0.22f) - bobY - std::fabs(sLeanAmt) * 0.025f;
    float relProg = weapons.IsReloading() ? weapons.GetReloadProgress() : 0.0f;
    float boltSnap = 0.0f;
    if (weapons.IsReloading()) {
        downOff -= 0.17f * std::sin(relProg * 3.14159f);
        sideOff -= 0.06f * std::sin(relProg * 3.14159f); // cant weapon inward during reload
        if (relProg > 0.72f) {
            boltSnap = std::sin(((relProg - 0.72f) / 0.28f) * 3.14159f) * 0.045f; // charging handle rack
        }
    }
    // Smooth tactical low-ready sprint cant
    downOff -= sSprintBlend * 0.08f;
    sideOff -= sSprintBlend * 0.07f;
    // Weapon inspect pose [F8]: raises & shifts rifle smoothly to admire details
    float inspectW = (sInspectTimer > 0.0f) ? std::sin(std::clamp(sInspectTimer / 2.6f, 0.0f, 1.0f) * 3.14159f) : 0.0f;
    sideOff -= inspectW * 0.14f;
    downOff += inspectW * 0.07f;
    float fwdOff = 0.48f - weapons.GetRecoilKick() * 0.075f - boltSnap * 0.6f + inspectW * 0.04f;

    Vector3 gunBaseEye = player.GetEyePosition();
    if (std::fabs(sLeanAmt) > 0.005f) {
        gunBaseEye = Vector3Add(gunBaseEye, Vector3Scale(right, sLeanAmt * 0.56f));
        gunBaseEye.y -= std::fabs(sLeanAmt) * 0.08f;
    }
    Vector3 gunCenter = Vector3Add(
        gunBaseEye,
        Vector3Add(Vector3Scale(fwd, fwdOff),
                   Vector3Add(Vector3Scale(right, sideOff), Vector3Scale(up, downOff))));

    Color body = ScaleLight(def.bodyColor, lightMul);
    Color accent = ScaleLight(def.accentColor, lightMul);
    Color glove = ScaleLight(Color{58, 62, 56, 255}, lightMul);
    Color metalDark = ScaleLight(Color{32, 34, 38, 255}, lightMul);

    Color sleeveCol = ScaleLight(Color{74, 82, 58, 255}, lightMul);
    Color metalSheen = ScaleLight(Color{84, 88, 94, 255}, lightMul);
    Color peqCol = ScaleLight(Color{62, 58, 48, 255}, lightMul);

    // Detailed 1P articulated gloved hands, forearm sleeves, stitching cuffs & illuminated wristwatch
    lf::character::FirstPersonHandsDesc handsDesc{};
    handsDesc.eyePos = gunBaseEye;
    handsDesc.aimDir = fwd;
    handsDesc.gunCenter = gunCenter;
    handsDesc.leanAmount = sLeanAmt;
    handsDesc.walkPhase = player.GetWalkPhase();
    handsDesc.sprintBlend = sSprintBlend;
    handsDesc.reloadProgress = relProg;
    handsDesc.interactProgress = player.GetInteractProgress();
    handsDesc.inspectWeight = inspectW;
    handsDesc.recoilKick = weapons.GetRecoilKick();
    handsDesc.lightMul = lightMul;
    handsDesc.faction = faction;
    handsDesc.gearPreset = gearPreset;
    handsDesc.weaponCategory = static_cast<int>(def.category);
    handsDesc.aiming = player.IsAiming();
    handsDesc.reloading = weapons.IsReloading();
    handsDesc.interacting = player.IsInteracting();
    handsDesc.treating = player.IsTreating();
    chars.DrawFirstPersonArms(handsDesc);
    (void)glove;
    (void)sleeveCol;

    // Buttstock with rubber recoil pad & angled pistol grip
    if (def.category != lf::gameplay::WeaponCategory::Pistol) {
        DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, -0.46f)),
                       Vector3Add(gunCenter, Vector3Scale(fwd, -0.18f)),
                       def.viewScale.x * 0.56f, def.viewScale.x * 0.44f, 6, accent);
        DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, -0.48f)),
                       Vector3Add(gunCenter, Vector3Scale(fwd, -0.45f)),
                       def.viewScale.x * 0.62f, def.viewScale.x * 0.58f, 6, metalDark);
    }
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, -0.09f), Vector3Scale(up, -0.03f))),
                   Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, -0.15f), Vector3Scale(up, -0.16f))),
                   0.022f, 0.020f, 6, metalDark);

    // Upper & lower receiver + top Picatinny rail + ejection port + charging handle
    DrawSphere(gunCenter, 0.046f, body);
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, -0.22f)),
                   Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.40f)),
                   def.viewScale.x * 0.66f, def.viewScale.x * 0.56f, 8, body);
    // Top Picatinny rail strip
    Vector3 railStart = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, -0.18f), Vector3Scale(up, 0.044f)));
    Vector3 railEnd = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, def.viewScale.z * 0.44f), Vector3Scale(up, 0.044f)));
    DrawCylinderEx(railStart, railEnd, 0.014f, 0.014f, 6, metalSheen);
    // Side charging handle (right side)
    Vector3 chBase = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, 0.04f - boltSnap * 1.8f), Vector3Scale(right, 0.034f)));
    DrawCylinderEx(chBase, Vector3Add(chBase, Vector3Scale(right, 0.032f)), 0.010f, 0.012f, 6, metalSheen);

    // Free-float handguard + gas tube + front iron sight post
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, 0.02f)),
                   Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.50f)),
                   def.viewScale.x * 0.52f, def.viewScale.x * 0.46f, 8, accent);
    // Gas block & front iron sight
    Vector3 gbPos = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, def.viewScale.z * 0.54f), Vector3Scale(up, 0.018f)));
    DrawCylinderEx(gbPos, Vector3Add(gbPos, Vector3Scale(up, 0.062f)), 0.012f, 0.008f, 6, metalDark);

    // Side-mounted PEQ-15 tactical laser/flashlight box on rifles & SMGs
    if (def.category == lf::gameplay::WeaponCategory::AR || def.category == lf::gameplay::WeaponCategory::SMG) {
        Vector3 peqA = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, 0.24f), Vector3Add(Vector3Scale(right, 0.042f), Vector3Scale(up, 0.016f))));
        Vector3 peqB = Vector3Add(peqA, Vector3Scale(fwd, 0.085f));
        DrawCylinderEx(peqA, peqB, 0.018f, 0.018f, 6, peqCol);
        DrawSphere(peqB, 0.007f, Color{92, 255, 110, 235});
    }

    // Heavy barrel + compensator / suppressor
    Vector3 barrelEnd = Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.80f));
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.34f)),
                   barrelEnd, def.viewScale.x * 0.31f, def.viewScale.x * 0.24f, 8, metalDark);
    float muzRad = (def.category == lf::gameplay::WeaponCategory::Sniper) ? 0.026f : 0.018f;
    float muzLen = (def.category == lf::gameplay::WeaponCategory::Sniper) ? 0.14f : 0.055f;
    DrawCylinderEx(barrelEnd, Vector3Add(barrelEnd, Vector3Scale(fwd, muzLen)), muzRad, muzRad, 8, Color{24, 26, 30, 255});

    // Curved magazine with baseplate (drops smoothly downward during reload animation!)
    if (def.category != lf::gameplay::WeaponCategory::Heavy) {
        float magDrop = weapons.IsReloading() ? std::sin(relProg * 3.14159f) * 0.16f : 0.0f;
        Vector3 magTop = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, 0.04f), Vector3Scale(up, -0.04f - magDrop)));
        Vector3 magMid = Vector3Add(magTop, Vector3Add(Vector3Scale(fwd, 0.025f), Vector3Scale(up, -0.075f)));
        Vector3 magBot = Vector3Add(magMid, Vector3Add(Vector3Scale(fwd, 0.048f), Vector3Scale(up, -0.075f)));
        DrawCylinderEx(magTop, magMid, def.viewScale.x * 0.34f, def.viewScale.x * 0.31f, 6, metalDark);
        DrawCylinderEx(magMid, magBot, def.viewScale.x * 0.31f, def.viewScale.x * 0.28f, 6, metalSheen);
    }

    // 3D Muzzle flash bloom & spinning brass shell casing when firing
    if (weapons.GetRecoilKick() > 0.35f) {
        float mf = std::min(1.0f, weapons.GetRecoilKick() * 1.4f);
        Vector3 mfPos = Vector3Add(barrelEnd, Vector3Scale(fwd, muzLen));
        DrawSphere(mfPos, 0.095f * mf, Color{255, 224, 128, 235});
        DrawSphere(mfPos, 0.175f * mf, Color{255, 148, 42, 120});
        Vector3 casing = Vector3Add(gunCenter, Vector3Add(Vector3Scale(right, 0.14f + (1.0f - mf) * 0.24f), Vector3Scale(up, 0.06f - (1.0f - mf) * 0.12f)));
        DrawCube(casing, 0.015f, 0.015f, 0.042f, Color{234, 196, 80, 255});
    }

    // Optic / holographic red-dot / magnified sniper scope with glowing reticle & coated lens
    if (def.category == lf::gameplay::WeaponCategory::Sniper || def.category == lf::gameplay::WeaponCategory::AR ||
        def.category == lf::gameplay::WeaponCategory::SMG) {
        Vector3 optStart = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, -0.06f), Vector3Scale(up, 0.076f)));
        Vector3 optEnd = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, (def.category == lf::gameplay::WeaponCategory::Sniper) ? 0.18f : 0.09f), Vector3Scale(up, 0.076f)));
        float optRad = (def.category == lf::gameplay::WeaponCategory::Sniper) ? 0.032f : 0.022f;
        DrawCylinderEx(optStart, optEnd, optRad, optRad * 1.08f, 10, Color{24, 26, 30, 255});
        // Blue-coated glass objective lens & glowing red/green dot
        DrawSphere(optStart, optRad * 0.65f, (def.category == lf::gameplay::WeaponCategory::Sniper) ? Color{56, 124, 168, 175} : Color{40, 88, 108, 130});
        DrawSphere(Vector3Add(optStart, Vector3Scale(fwd, 0.01f)), 0.0055f, (def.category == lf::gameplay::WeaponCategory::Sniper) ? Color{255, 62, 62, 255} : Color{72, 255, 118, 255});
    }

    // Muzzle flash
    if (weapons.GetMuzzleFlash() > 0.0f) {
        Vector3 flashPos = Vector3Add(barrelEnd, Vector3Scale(fwd, 0.08f));
        DrawSphere(flashPos, 0.085f, Color{255, 226, 118, 245});
        DrawSphere(flashPos, 0.145f, Color{255, 148, 36, 120});
    }
}

} // namespace

void Renderer::DrawWorld(const lf::world::Terrain& terrain,
                         const lf::world::EnvironmentSystem& env,
                         const lf::gameplay::Player& player,
                         const lf::gameplay::WeaponSystem& weapons,
                         const lf::gameplay::BotSystem& bots,
                         const lf::gameplay::VehicleSystem& vehicles,
                         const lf::core::GameConfig& cfg,
                         float elapsed,
                         int playerGearPreset,
                         const lf::net::NetworkClient* net) {
    if (!characters_.IsInitialized()) characters_.Init();
    characters_.ResetFrameStats();
    float dtCiv = std::min(0.05f, GetFrameTime());
    const bool isNightPre = env.GetLightMultiplier() < 0.72f;
    // v26: Civilian vehicle camera / input / physics update before camera setup
    {
        auto resolveCivObstacle = [&](Vector3& pos, float radius) -> bool {
            bool hit = false;
            if (sPropLibrary.ResolveCircleCollision(pos, radius)) hit = true;
            const auto& boxes = terrain.GetBoxes();
            for (const auto& b : boxes) {
                if (b.isRoof || b.destroyed || b.decor) continue;
                if (b.center.y + b.size.y * 0.5f < pos.y + 0.1f) continue;
                if (b.center.y - b.size.y * 0.5f > pos.y + 2.8f) continue;
                if (b.shape == 1) {
                    float minD = radius + b.size.x * 0.5f;
                    float dx = pos.x - b.center.x;
                    float dz = pos.z - b.center.z;
                    float d2 = dx * dx + dz * dz;
                    if (d2 < minD * minD && d2 > 1e-6f) {
                        float d = std::sqrt(d2);
                        float push = minD - d;
                        pos.x += (dx / d) * push;
                        pos.z += (dz / d) * push;
                        hit = true;
                    }
                } else {
                    float hx = b.size.x * 0.5f;
                    float hz = b.size.z * 0.5f;
                    float cx = std::clamp(pos.x, b.center.x - hx, b.center.x + hx);
                    float cz = std::clamp(pos.z, b.center.z - hz, b.center.z + hz);
                    float dx = pos.x - cx;
                    float dz = pos.z - cz;
                    float d2 = dx * dx + dz * dz;
                    if (d2 < radius * radius && d2 > 1e-6f) {
                        float d = std::sqrt(d2);
                        float push = radius - d;
                        pos.x += (dx / d) * push;
                        pos.z += (dz / d) * push;
                        hit = true;
                    }
                }
            }
            return hit;
        };
        if (sCivDrive.OccupiesPlayer()) {
            if (lf::touch::KeyPressed(KEY_C)) sCivDrive.CycleCameraMode();
            if (lf::touch::KeyPressed(KEY_V)) sCivDrive.CycleSensitivityPreset();
            if (lf::touch::KeyPressed(KEY_O)) sCivDrive.CycleMobileLayout();
            if (lf::touch::KeyPressed(KEY_L)) sCivDrive.ToggleHeadlights();
            if (lf::touch::KeyPressed(KEY_N)) sCivDrive.ToggleManualTransmission();
            if (lf::touch::KeyPressed(KEY_J)) sCivDrive.ToggleParkMode();
        }
        Vector2 lookDelta = GetMouseDelta();
        if (lf::touch::Enabled()) {
            Vector2 tl = lf::touch::Look();
            lookDelta.x += tl.x * 1.4f;
            lookDelta.y += tl.y * 1.4f;
        }
        float scrollDelta = GetMouseWheelMove();
        sCivDrive.Update(dtCiv,
                         [&](float x, float z) { return terrain.GetHeightAt(x, z); },
                         resolveCivObstacle,
                         env.GetWetness(),
                         isNightPre,
                         player.GetPosition(),
                         lookDelta,
                         scrollDelta);
    }
    Camera3D cam = vehicles.GetActiveCamera(player);
    Camera3D civCam{};
    const bool usingCivCam = !vehicles.IsInDrone() && sCivDrive.GetActiveCamera(civCam);
    if (usingCivCam) {
        cam = civCam;
    } else if (!vehicles.IsInDrone() && !vehicles.IsInVehicle() && !player.IsAiming()) {
        cam.fovy = cfg.fov;
    }

    if (shakeAmt_ > 0.002f) {
        cam.target.x += std::sin(elapsed * 58.0f) * shakeAmt_;
        cam.target.y += std::cos(elapsed * 64.0f) * shakeAmt_ * 0.8f;
        shakeAmt_ *= 0.88f;
    } else {
        shakeAmt_ = 0.0f;
    }
    // Smooth Corner Leaning / Peeking (hold Alt+A / , for left, Alt+D / . for right)
    float dt = std::min(0.05f, GetFrameTime());
    float targetLean = 0.0f;
    bool altHeld = lf::touch::KeyDown(KEY_LEFT_ALT) || lf::touch::KeyDown(KEY_RIGHT_ALT);
    if (!vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
        if ((altHeld && lf::touch::KeyDown(KEY_A)) || lf::touch::KeyDown(KEY_COMMA)) targetLean = -1.0f;
        else if ((altHeld && lf::touch::KeyDown(KEY_D)) || lf::touch::KeyDown(KEY_PERIOD)) targetLean = 1.0f;
    }
    sLeanAmt += (targetLean - sLeanAmt) * std::clamp(dt * 11.0f, 0.0f, 1.0f);
    if (lf::touch::KeyPressed(KEY_F8) && !weapons.IsReloading() && !player.IsAiming()) {
        sInspectTimer = 2.6f;
    }
    if (sInspectTimer > 0.0f) {
        sInspectTimer = std::max(0.0f, sInspectTimer - dt);
        if (player.IsAiming() || weapons.IsReloading()) sInspectTimer = 0.0f;
    }
    float sprintTarget = (player.IsSprinting() && !player.IsAiming() && !weapons.IsReloading()) ? 1.0f : 0.0f;
    sSprintBlend += (sprintTarget - sSprintBlend) * std::clamp(dt * 8.0f, 0.0f, 1.0f);

    // Apply lateral lean offset & camera roll tilt
    Camera3D shakeCam = cam;
    if (std::fabs(sLeanAmt) > 0.005f) {
        Vector3 cFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
        Vector3 cRight = Vector3Normalize(Vector3CrossProduct(cFwd, {0.0f, 1.0f, 0.0f}));
        Vector3 lShift = Vector3Scale(cRight, sLeanAmt * 0.62f);
        lShift.y -= std::fabs(sLeanAmt) * 0.08f;
        shakeCam.position = Vector3Add(shakeCam.position, lShift);
        shakeCam.target = Vector3Add(shakeCam.target, lShift);
        float rollRad = sLeanAmt * 0.165f; // ~9.5 degrees peek roll
        shakeCam.up = Vector3Normalize({cRight.x * std::sin(rollRad), std::cos(rollRad), cRight.z * std::sin(rollRad)});
    }

    // Realistic 3D camera shake when getting hit or firing heavy weapons
    float shakeAmt = player.GetDamageFlash() * 0.22f + std::max(0.0f, weapons.GetRecoilKick() - 0.18f) * 0.08f;
    if (shakeAmt > 0.005f) {
        float sx = std::sin(elapsed * 58.0f) * shakeAmt;
        float sy = std::cos(elapsed * 64.0f) * shakeAmt * 0.85f;
        shakeCam.position.x += sx;
        shakeCam.position.y += sy;
        shakeCam.target.x += sx * 1.4f;
        shakeCam.target.y += sy * 1.4f;
    }
    BeginMode3D(shakeCam);

    float lightMul = env.GetLightMultiplier();
    Color fogCol = env.GetFogColor(terrain.GetFogColor());
    Vector3 wind = env.GetWindVector();
    float maxDist = cfg.drawDistance / env.GetFogDensityMultiplier();
    maxDist = std::max(180.0f, maxDist);
    // Стабільний FPS: якщо кадр не встигає, плавно зменшуємо дальність деталей
    static float quality = 1.0f, avgFrame = 0.016f;
    const float goal = 1.0f / static_cast<float>(cfg.targetFps > 0 ? cfg.targetFps : 60);
    avgFrame += (GetFrameTime() - avgFrame) * 0.08f;
    if (avgFrame > goal * 1.12f) quality -= 0.20f * GetFrameTime();
    else if (avgFrame < goal * 1.03f) quality += 0.06f * GetFrameTime();
    quality = std::clamp(quality, 0.45f, 1.0f);
    maxDist *= 0.4f + 0.6f * quality;
    float maxDistSq = maxDist * maxDist;
    float lod2Dist = cfg.dynamicLod ? std::min(150.0f, maxDist * 0.28f) : 160.0f;
    float lod1Dist = cfg.dynamicLod ? std::min(380.0f, maxDist * 0.62f) : 420.0f;
    lod1Dist *= quality;
    lod2Dist *= quality;
    float foliageDist = lod1Dist * std::clamp(cfg.foliageDensity, 0.25f, 1.4f);
    const Vector3 viewDir = Vector3Normalize(Vector3Subtract(cam.target, cam.position));

    // Atmospheric Sun / Moon disc with soft scattering corona
    Vector3 sunPos = Vector3Add(cam.position, env.GetSunDirection());
    Color sunCol = env.GetSunColor();
    DrawSphere(sunPos, 68.0f, Color{sunCol.r, sunCol.g, sunCol.b, 26});
    DrawSphere(sunPos, 44.0f, Color{sunCol.r, sunCol.g, sunCol.b, 64});
    DrawSphere(sunPos, 26.0f, sunCol);

    // Subtle horizon atmospheric haze belt
    Color hzCol = BlendFog(fogCol, sunCol, 0.18f);
    DrawCylinderWires({cam.position.x, 4.0f, cam.position.z}, 960.0f, 960.0f, 18.0f, 32, Color{hzCol.r, hzCol.g, hzCol.b, 40});

    // Soft multi-puff volumetric clouds tinted by daylight
    if (cfg.graphicsPreset >= 1) {
        Color cloudTop = ScaleLight(Color{236, 238, 240, 148}, std::max(0.35f, lightMul));
        Color cloudBase = ScaleLight(Color{174, 182, 192, 118}, std::max(0.35f, lightMul));
        for (const auto& cl : env.GetClouds()) {
            rlPushMatrix();
            rlTranslatef(cl.pos.x, cl.pos.y, cl.pos.z);
            rlScalef(cl.scale.x * 0.55f, cl.scale.y * 0.65f, cl.scale.z * 0.55f);
            DrawSphere({0.0f, 0.18f, 0.0f}, 0.92f, cloudTop);
            DrawSphere({-0.62f, -0.05f, 0.15f}, 0.72f, cloudBase);
            DrawSphere({ 0.60f, -0.02f, -0.10f}, 0.76f, cloudTop);
            rlPopMatrix();
        }
    }

    // Terrain heightmap tinted by time-of-day/weather light
    // Seamless vast outer ground plane so there is NEVER empty sky underneath the map
    DrawPlane({0.0f, -0.45f, 0.0f}, {6400.0f, 6400.0f}, ScaleLight(terrain.GetOuterGroundColor(), lightMul));
    if (terrain.HasGraphics()) {
        DrawModel(terrain.GetModel(), terrain.GetMeshOrigin(), 1.0f, ScaleLight(WHITE, lightMul));
    }

    // Water planes
    float waterY = terrain.GetWaterLevel();
    if (terrain.GetMapId() == "mariupol") {
        DrawPlane({0.0f, waterY, 520.0f}, {1600.0f, 640.0f}, ScaleLight(Color{36, 98, 138, 215}, lightMul));
        float waveShift = std::sin(elapsed * 1.4f) * 2.2f;
        DrawPlane({0.0f, waterY + 0.06f, 202.0f + waveShift}, {1400.0f, 4.5f}, ScaleLight(Color{212, 228, 238, 135}, lightMul));
        DrawPlane({0.0f, waterY + 0.04f, 218.0f - waveShift * 0.7f}, {1400.0f, 2.8f}, ScaleLight(Color{192, 218, 232, 95}, lightMul));
    } else if (terrain.GetMapId() == "bakhmut") {
        for (int s = -16; s <= 16; ++s) {
            float z = s * 22.0f;
            float rx = 48.0f + std::sin(z * 0.008f) * 14.0f;
            DrawPlane({rx, waterY, z}, {34.0f, 26.0f}, ScaleLight(Color{46, 94, 118, 200}, lightMul));
        }
    }
    for (const auto& lake : terrain.GetLakes()) {
        float lr = (lake.radiusX + lake.radiusZ) * 0.54f;
        DrawCylinder({lake.x, waterY - 0.1f, lake.z}, lr, lr, 0.2f, 24, ScaleLight(Color{48, 108, 142, 195}, lightMul));
    }

    // Wet puddles shimmering on roads during/after rain
    if (env.GetWetness() > 0.25f) {
        unsigned char pa = static_cast<unsigned char>(env.GetWetness() * 110.0f);
        Color puddle = ScaleLight(Color{132, 152, 168, pa}, lightMul);
        for (int i = -4; i <= 4; ++i) {
            float px = i * 28.0f;
            float pz = (i % 2 == 0) ? 2.0f : -2.0f;
            DrawCylinder({px, terrain.GetHeightAt(px, pz) + 0.03f, pz}, 3.4f, 3.4f, 0.02f, 10, puddle);
            if (env.GetWeather() == lf::world::WeatherType::Rain) {
                float rip = std::fmod(elapsed * 2.4f + i * 0.37f, 1.0f);
                DrawCylinderWires({px + std::sin(i * 2.1f) * 1.1f, terrain.GetHeightAt(px, pz) + 0.05f, pz},
                                  0.2f + rip * 1.6f, 0.2f + rip * 1.6f, 0.02f, 10, Color{215, 232, 245, static_cast<unsigned char>((1.0f - rip) * 150.0f)});
            }
        }
    }

    // Persistent tire tracks
    for (const auto& tr : terrain.GetTireTracks()) {
        if (tr.alpha <= 0.05f) continue;
        unsigned char ta = static_cast<unsigned char>(tr.alpha * 150.0f);
        DrawCube(tr.pos, 0.35f, 0.03f, 0.9f, Color{38, 34, 30, ta});
    }

    // Persistent craters & rising blast smoke
    for (const auto& cr : terrain.GetCraters()) {
        float dx = cr.pos.x - cam.position.x;
        float dz = cr.pos.z - cam.position.z;
        if (dx * dx + dz * dz > maxDistSq) continue;
        // Scorched crater pit + raised dirt/concrete rim
        Color pit = ScaleLight(cr.isRoad ? Color{36, 36, 38, 240} : Color{42, 34, 28, 240}, lightMul);
        Color rim = ScaleLight(cr.isRoad ? Color{92, 92, 94, 220} : Color{96, 78, 58, 220}, lightMul);
        DrawCylinder({cr.pos.x, cr.pos.y + 0.04f, cr.pos.z}, cr.radius * 1.18f, cr.radius * 0.96f, 0.22f, 12, rim);
        DrawCylinder({cr.pos.x, cr.pos.y + 0.06f, cr.pos.z}, cr.radius * 0.78f, cr.radius * 0.78f, 0.24f, 12, pit);
        // Persistent smoke drifting with wind after fresh explosions
        if (cr.smokeTimer > 12.0f && dx * dx + dz * dz < 160.0f * 160.0f) {
            float fl = 0.7f + 0.3f * std::sin(elapsed * 14.0f + cr.pos.x);
            DrawSphere({cr.pos.x, cr.pos.y + 0.16f, cr.pos.z}, cr.radius * 0.24f * fl, Color{255, 118, 28, 165});
        }
        if (cr.smokeTimer > 0.0f && dx * dx + dz * dz < 260.0f * 260.0f) {
            float fade = std::clamp(cr.smokeTimer / 18.0f, 0.0f, 1.0f);
            for (int s = 0; s < 3; ++s) {
                float rise = std::fmod(elapsed * 2.2f + s * 2.1f, 6.5f);
                unsigned char sa = static_cast<unsigned char>((1.0f - rise / 6.5f) * 120.0f * fade);
                DrawSphere({cr.pos.x + wind.x * rise * 0.18f, cr.pos.y + 0.6f + rise, cr.pos.z + wind.z * rise * 0.18f},
                           0.75f + rise * 0.35f, Color{58, 58, 60, sa});
            }
        }
    }

    // v20: Auto-quality FPS governor (smoothly adjusts effective draw distance/LOD budget)
    {
        const float rawDt = std::min(GetFrameTime(), 0.05f);
        fpsAccumTime_ += rawDt;
        fpsAccumFrames_++;
        if (fpsAccumTime_ >= 2.0f) {
            const float avgFps = static_cast<float>(fpsAccumFrames_) / fpsAccumTime_;
            if (cfg.autoQuality) {
                const float target = (cfg.targetFps > 0) ? static_cast<float>(cfg.targetFps) : 60.0f;
                if (avgFps < target * 0.80f && autoQualityScale_ > 0.70f) {
                    autoQualityScale_ = std::max(0.70f, autoQualityScale_ - 0.06f);
                } else if (avgFps > target * 0.96f && autoQualityScale_ < 1.0f) {
                    autoQualityScale_ = std::min(1.0f, autoQualityScale_ + 0.04f);
                }
            } else {
                autoQualityScale_ = 1.0f;
            }
            fpsAccumTime_ = 0.0f;
            fpsAccumFrames_ = 0;
        }
    }
    const float effMaxDist = maxDist * autoQualityScale_;
    const float effMaxDistSq = effMaxDist * effMaxDist;
    const float effFoliageMul = std::clamp(cfg.foliageDensity * autoQualityScale_, 0.35f, 1.4f);

    // Streamed chunk-based GLB world models (civilian vehicles, trains, streetlamps, trees, schools, hospitals)
    EnsureRegionModelsAndChunks(terrain);
    sWorldAssets.SetQuality(cfg.pbrQuality, cfg.shadowQuality);
    const bool isNightOrDusk = (env.GetTimeOfDay() == lf::world::TimeOfDay::Night ||
                                env.GetTimeOfDay() == lf::world::TimeOfDay::Dusk);
    sWorldStreamer.Update(cam.position, effMaxDist);
    sWorldStreamer.ResetStats();
    // Update PBR shader uniforms (sun, sky ambient, fog, rain wetness)
    const Vector3 sunDirLive = env.GetSunDirection();
    const Color sunColLive = env.GetSunColor();
    const Color skyColLive = env.GetSkyColor(terrain.GetSkyColor());
    const Color fogColLive = env.GetFogColor(terrain.GetFogColor());
    const float fogDensLive = 0.0022f * env.GetFogDensityMultiplier();
    sWorldAssets.UpdatePbrUniforms(
        sunDirLive, sunColLive, skyColLive,
        cam.position, fogColLive, fogDensLive, env.GetWetness()
    );
    characters_.GetGltfManager().SetSceneLighting(
        sunDirLive, sunColLive, skyColLive, fogColLive, fogDensLive
    );
    // Stream 1500x1500 m binary disk sectors around player (3x3 active ring) + frame-paced ingest + RAM budget eviction
    const int pSecX = static_cast<int>(std::floor(cam.position.x / 1500.0f));
    const int pSecZ = static_cast<int>(std::floor(cam.position.z / 1500.0f));
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            int sx = pSecX + dx;
            int sz = pSecZ + dz;
            if (sx >= -12 && sx <= 11 && sz >= -12 && sz <= 11) {
                uint64_t key = PackSectorKey(sx, sz);
                if (sStreamedSectors.find(key) == sStreamedSectors.end()) {
                    sAsyncLoader.RequestChunk(terrain.GetMapId(), sx, sz);
                }
            }
        }
    }
    const size_t ingestBudget = static_cast<size_t>(std::clamp(cfg.maxChunkUploadsPerFrame, 1, 6));
    for (auto& chunkData : sAsyncLoader.ConsumeReadyChunks(ingestBudget)) {
        if (chunkData.mapId == terrain.GetMapId() && chunkData.loadedFromDisk) {
            sStreamedSectors[PackSectorKey(chunkData.cx, chunkData.cz)] = std::move(chunkData);
        }
    }
    for (auto it = sStreamedSectors.begin(); it != sStreamedSectors.end(); ) {
        if (std::abs(it->second.cx - pSecX) > 2 || std::abs(it->second.cz - pSecZ) > 2) {
            sAsyncLoader.ForgetChunk(terrain.GetMapId(), it->second.cx, it->second.cz);
            it = sStreamedSectors.erase(it);
        } else {
            ++it;
        }
    }
    const size_t maxSectors = static_cast<size_t>(std::clamp(cfg.maxResidentSectors, 5, 25));
    while (sStreamedSectors.size() > maxSectors) {
        auto farthest = sStreamedSectors.end();
        int bestDist2 = -1;
        for (auto it = sStreamedSectors.begin(); it != sStreamedSectors.end(); ++it) {
            int ddx = it->second.cx - pSecX;
            int ddz = it->second.cz - pSecZ;
            int d2s = ddx * ddx + ddz * ddz;
            if (d2s > bestDist2) {
                bestDist2 = d2s;
                farthest = it;
            }
        }
        if (farthest == sStreamedSectors.end()) break;
        sAsyncLoader.ForgetChunk(terrain.GetMapId(), farthest->second.cx, farthest->second.cz);
        sStreamedSectors.erase(farthest);
    }
    const auto HashProp = [](float x, float z, uint16_t mt) -> uint32_t {
        uint32_t hx = static_cast<uint32_t>(static_cast<int32_t>(std::floor(x * 0.5f))) * 73856093u;
        uint32_t hz = static_cast<uint32_t>(static_cast<int32_t>(std::floor(z * 0.5f))) * 19349663u;
        uint32_t hm = static_cast<uint32_t>(mt) * 83492791u;
        uint32_t h = hx ^ hz ^ hm;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    };
    const bool isBerdyansk = (terrain.GetMapId() == "berdyansk");
    const float aspect = (GetScreenHeight() > 0) ? (static_cast<float>(GetScreenWidth()) / static_cast<float>(GetScreenHeight())) : 1.7778f;
    const float halfVFovRad = (cam.fovy * 0.5f) * DEG2RAD;
    const float halfHFovRad = std::atan(std::tan(halfVFovRad) * aspect) + 0.22f; // slight margin for large roofs
    const float cosHalfHFov = std::cos(std::min(halfHFovRad, 1.48f));
    const float viewXZLen = std::sqrt(viewDir.x * viewDir.x + viewDir.z * viewDir.z);
    const float vfx = (viewXZLen > 1e-4f) ? (viewDir.x / viewXZLen) : 0.0f;
    const float vfz = (viewXZLen > 1e-4f) ? (viewDir.z / viewXZLen) : -1.0f;

    // Pass 1: Build lightweight angular occluder wedges from nearby large solid buildings
    sOccluders.clear();
    if (sOccluders.capacity() < 64) sOccluders.reserve(64);
    if (cfg.occlusionCulling) {
        constexpr float kOccMaxDistSq = 140.0f * 140.0f;
        for (const auto& [k, sec] : sStreamedSectors) {
            (void)k;
            for (const auto& p : sec.props) {
                auto mtype = static_cast<lf::world::WorldModelType>(p.modelType);
                if (!lf::world::WorldAssetManager::IsOccluderType(mtype)) continue;
                float pdx = p.x - cam.position.x;
                float pdz = p.z - cam.position.z;
                float d2 = pdx * pdx + pdz * pdz;
                if (d2 < 100.0f || d2 > kOccMaxDistSq) continue;
                float d = std::sqrt(d2);
                if ((pdx * vfx + pdz * vfz) < d * cosHalfHFov) continue;
                float occRad = lf::world::WorldAssetManager::GetModelRadius(mtype) * 0.55f;
                sOccluders.push_back(OccluderWedge{pdx / d, pdz / d, d, std::clamp(occRad / d, 0.02f, 0.55f), occRad});
                if (sOccluders.size() >= 64) break;
            }
            if (sOccluders.size() >= 64) break;
        }
    }

    // Pass 2: Frustum cull, occlusion cull, distance LOD, and collect into reusable batch
    sVisibleWorldBatch.clear();
    if (sVisibleWorldBatch.capacity() < 512) sVisibleWorldBatch.reserve(512);
    int culledModels = 0;
    int occludedModels = 0;
    const float benchLodSq = (140.0f * effFoliageMul) * (140.0f * effFoliageMul);
    const float bushLodSq = (175.0f * effFoliageMul) * (175.0f * effFoliageMul);
    const float lampLodSq = (260.0f * autoQualityScale_) * (260.0f * autoQualityScale_);
    const float treeMidLodSq = (320.0f * effFoliageMul) * (320.0f * effFoliageMul);

    for (const auto& [k, sec] : sStreamedSectors) {
        (void)k;
        for (const auto& p : sec.props) {
            float pdx = p.x - cam.position.x;
            float pdz = p.z - cam.position.z;
            float d2 = pdx * pdx + pdz * pdz;
            if (d2 > effMaxDistSq) { culledModels++; continue; }

            auto mtype = static_cast<lf::world::WorldModelType>(p.modelType);
            const float propRad = lf::world::WorldAssetManager::GetModelRadius(mtype);

            // Real FOV-cone frustum cull (keep nearby props within 28 m regardless of angle)
            if (d2 > 784.0f) {
                float fwdDot = pdx * vfx + pdz * vfz;
                if (fwdDot < -propRad) { culledModels++; continue; }
                float distXZ = std::sqrt(d2);
                if (fwdDot < distXZ * cosHalfHFov - propRad) { culledModels++; continue; }
            }

            // Distance-tier LOD for small street props & dense flora (scaled by preset/auto-quality)
            if (mtype == lf::world::WorldModelType::Bench && d2 > benchLodSq) { culledModels++; continue; }
            if ((mtype == lf::world::WorldModelType::BushCluster || mtype == lf::world::WorldModelType::RockBoulder) &&
                d2 > bushLodSq) { culledModels++; continue; }
            if ((mtype == lf::world::WorldModelType::StreetLamp || mtype == lf::world::WorldModelType::BusStop) &&
                d2 > lampLodSq) { culledModels++; continue; }
            if (cfg.lowGraphics && (mtype == lf::world::WorldModelType::TreeBirch || mtype == lf::world::WorldModelType::TreePoplar) &&
                d2 > treeMidLodSq) { culledModels++; continue; }

            // Angular occlusion culling for small/medium objects hidden behind nearby solid buildings
            if (cfg.occlusionCulling && !sOccluders.empty() && d2 > 625.0f &&
                !lf::world::WorldAssetManager::IsOccluderType(mtype)) {
                float distXZ = std::sqrt(d2);
                float nx = pdx / distXZ;
                float nz = pdz / distXZ;
                bool hidden = false;
                for (const auto& occ : sOccluders) {
                    if (distXZ <= occ.dist + occ.radius + 4.0f) continue;
                    float dot = nx * occ.dx + nz * occ.dz;
                    if (dot > 0.90f) {
                        float crossAbs = std::fabs(nx * occ.dz - nz * occ.dx);
                        if (crossAbs + (propRad / distXZ) * 0.65f < occ.sinHalfAng) {
                            hidden = true;
                            break;
                        }
                    }
                }
                if (hidden) { occludedModels++; culledModels++; continue; }
            }

            uint32_t h = HashProp(p.x, p.z, p.modelType);
            float h01 = static_cast<float>(h & 0xFFFFu) / 65535.0f;
            float scale = 1.0f;
            Color tint = WHITE;

            switch (mtype) {
                case lf::world::WorldModelType::PanelHouse: {
                    static constexpr Color kPanelTints[] = {
                        {242, 238, 228, 255}, {222, 226, 230, 255},
                        {232, 222, 206, 255}, {214, 220, 212, 255}, {228, 218, 212, 255}
                    };
                    tint = kPanelTints[h % 5];
                    scale = 0.88f + h01 * 0.28f;
                    break;
                }
                case lf::world::WorldModelType::PrivateHouse: {
                    static constexpr Color kHouseTints[] = {
                        {246, 238, 222, 255}, {226, 208, 192, 255},
                        {238, 236, 230, 255}, {216, 224, 214, 255}, {236, 218, 198, 255}
                    };
                    tint = kHouseTints[h % 5];
                    scale = 0.88f + h01 * 0.26f;
                    break;
                }
                case lf::world::WorldModelType::Shop: {
                    static constexpr Color kShopTints[] = {
                        {238, 234, 224, 255}, {210, 222, 234, 255},
                        {236, 216, 206, 255}, {220, 228, 214, 255}
                    };
                    tint = kShopTints[h % 4];
                    scale = 0.92f + h01 * 0.18f;
                    break;
                }
                case lf::world::WorldModelType::TreePine:
                case lf::world::WorldModelType::TreeOak: {
                    static constexpr Color kTreeTints[] = {
                        {240, 248, 232, 255}, {218, 236, 206, 255},
                        {232, 238, 200, 255}, {204, 226, 198, 255}
                    };
                    tint = kTreeTints[h % 4];
                    scale = 0.78f + h01 * 0.56f;
                    break;
                }
                case lf::world::WorldModelType::Sedan: {
                    static constexpr Color kCarTints[] = {
                        {224, 226, 230, 255}, {182, 192, 204, 255}, {112, 132, 158, 255},
                        {168, 92, 86, 255},   {96, 102, 108, 255},  {196, 184, 158, 255}
                    };
                    tint = kCarTints[h % 6];
                    break;
                }
                case lf::world::WorldModelType::CityBus: {
                    static constexpr Color kBusTints[] = {
                        {236, 208, 118, 255}, {216, 226, 236, 255}, {236, 234, 226, 255}
                    };
                    tint = kBusTints[h % 3];
                    break;
                }
                case lf::world::WorldModelType::CargoTruck: {
                    static constexpr Color kTruckTints[] = {
                        {222, 224, 220, 255}, {182, 192, 174, 255}, {178, 194, 212, 255}
                    };
                    tint = kTruckTints[h % 3];
                    break;
                }
                default:
                    break;
            }

            float py = terrain.GetHeightAt(p.x, p.z);
            if (isBerdyansk && mtype == lf::world::WorldModelType::PortCrane && p.z > 4800.0f) {
                py = std::max(py, 0.0f);
            }

            lf::world::WorldModelInstance inst{};
            inst.type = mtype;
            inst.pos = {p.x, py, p.z};
            inst.yawDeg = p.yawDeg;
            inst.scale = scale;
            inst.tint = tint;
            inst.nightGlow = (inst.type == lf::world::WorldModelType::StreetLamp ||
                              inst.type == lf::world::WorldModelType::Shop ||
                              inst.type == lf::world::WorldModelType::Hospital ||
                              inst.type == lf::world::WorldModelType::Supermarket ||
                              inst.type == lf::world::WorldModelType::GasStation ||
                              inst.type == lf::world::WorldModelType::FireStation ||
                              inst.type == lf::world::WorldModelType::ModernTower12F);
            inst.lodTier = (d2 > 220.0f * 220.0f) ? 2 : ((d2 > 95.0f * 95.0f) ? 1 : 0);
            sVisibleWorldBatch.push_back(inst);
        }
    }
    sWorldAssets.DrawBatch(sVisibleWorldBatch, lightMul, isNightOrDusk, cfg.gpuInstancing);
    lastRenderedModels_ = static_cast<int>(sVisibleWorldBatch.size());
    lastCulledModels_ = culledModels;
    lastOccludedModels_ = occludedModels;
    // Update & render moving civilian vehicles + multi-car trains
    sTraffic.Update(GetFrameTime(), [&](float x, float z) { return terrain.GetHeightAt(x, z); });
    const float dtProp = GetFrameTime();
    const Vector3 camFwdProp = {cam.target.x - cam.position.x, cam.target.y - cam.position.y, cam.target.z - cam.position.z};
    if (lf::touch::KeyPressed(KEY_E)) {
        Vector3 civExitPos = player.GetPosition();
        if (!sCivDrive.TryToggleEnterExit(player.GetPosition(), civExitPos, 4.5f)) {
            if (!sInteriors.InteractNearest(cam.position, 3.6f, &sPropLibrary)) {
                sPropLibrary.ToggleOpenNearest(sPropLibrary.GetWorldProps(), cam.position, 3.6f);
            }
        }
    }
    if (IsKeyPressed(KEY_F)) {
        if (!sInteriors.InteractInspectNearest(cam.position, 3.6f, &sPropLibrary)) {
            sPropLibrary.ToggleInspectNearest(sPropLibrary.GetWorldProps(), cam.position, 3.6f);
        }
    }
    if (IsKeyPressed(KEY_R)) {
        if (!sInteriors.InteractUseNearest(cam.position, 3.6f, &sPropLibrary)) {
            sPropLibrary.ToggleUseNearest(sPropLibrary.GetWorldProps(), cam.position, 3.6f);
        }
    }
    if (IsKeyPressed(KEY_G)) {
        if (!sInteriors.InteractCarryNearest(cam.position, 3.6f, &sPropLibrary)) {
            sPropLibrary.ToggleCarryNearest(sPropLibrary.GetWorldProps(), cam.position, 3.6f,
                                            [&](float x, float z) { return terrain.GetHeightAt(x, z); });
        }
    }
    sInteriors.Update(dtProp, cam.position, camFwdProp, &sPropLibrary);
    sPropLibrary.Update(dtProp, cam.position, camFwdProp, [&](float x, float z) { return terrain.GetHeightAt(x, z); });
    sInteriors.Render(cam.position, 48.0f, lightMul, &sPropLibrary, isNightOrDusk);
    sPropLibrary.Render(cam.position, lightMul, isNightOrDusk);
    sTraffic.Render(sWorldAssets, lightMul, isNightOrDusk, cam.position, maxDist);
    sCivDrive.Render(sWorldAssets, lightMul, isNightOrDusk, cam.position, maxDist);
    // Dynamic rain puddles reflecting sky color around player when ground wetness > 0.35
    if (env.GetWetness() > 0.35f) {
        const float pudAlphaF = std::clamp((env.GetWetness() - 0.35f) / 0.65f, 0.0f, 1.0f);
        const unsigned char pudA = static_cast<unsigned char>(36.0f + pudAlphaF * 68.0f);
        const Color pudCol{
            static_cast<unsigned char>(std::clamp(skyColLive.r * 0.72f + 18.0f, 20.0f, 220.0f)),
            static_cast<unsigned char>(std::clamp(skyColLive.g * 0.76f + 22.0f, 24.0f, 228.0f)),
            static_cast<unsigned char>(std::clamp(skyColLive.b * 0.85f + 28.0f, 30.0f, 240.0f)),
            pudA
        };
        const int baseGx = static_cast<int>(std::floor(cam.position.x / 22.0f));
        const int baseGz = static_cast<int>(std::floor(cam.position.z / 22.0f));
        for (int dz = -1; dz <= 2; ++dz) {
            for (int dx = -1; dx <= 2; ++dx) {
                int gx = baseGx + dx;
                int gz = baseGz + dz;
                uint32_t ph = static_cast<uint32_t>(gx * 73856093 ^ gz * 19349663);
                if ((ph & 3u) != 0u) continue;
                float px = (static_cast<float>(gx) + 0.25f + 0.5f * ((ph >> 4) & 0xFF) / 255.0f) * 22.0f;
                float pz = (static_cast<float>(gz) + 0.25f + 0.5f * ((ph >> 12) & 0xFF) / 255.0f) * 22.0f;
                float rad = 1.6f + 1.9f * ((ph >> 20) & 0xFF) / 255.0f;
                float py = terrain.GetHeightAt(px, pz) + 0.045f;
                DrawCylinder({px, py, pz}, rad, rad * 0.96f, 0.02f, 10, pudCol);
            }
        }
    }
    // Sun / Moon disc aligned with smooth EnvironmentSystem direction + lightning bolt during storms
    {
        float sl = std::sqrt(sunDirLive.x * sunDirLive.x + sunDirLive.y * sunDirLive.y + sunDirLive.z * sunDirLive.z);
        if (sl > 1e-3f) {
            Vector3 orbPos{
                cam.position.x + (sunDirLive.x / sl) * 340.0f,
                cam.position.y + (sunDirLive.y / sl) * 340.0f,
                cam.position.z + (sunDirLive.z / sl) * 340.0f
            };
            float orbRad = (env.GetTimeOfDay() == lf::world::TimeOfDay::Night) ? 7.5f : 11.5f;
            DrawSphereEx(orbPos, orbRad, 6, 8, sunColLive);
        }
        if (env.HasActiveLightningBolt()) {
            float az = env.GetLightningAzimuth();
            float bx = cam.position.x + std::cos(az) * 260.0f;
            float bz = cam.position.z + std::sin(az) * 260.0f;
            Vector3 top{bx, cam.position.y + 185.0f, bz};
            Vector3 mid{bx + 14.0f, cam.position.y + 92.0f, bz - 10.0f};
            Vector3 bot{bx - 8.0f, terrain.GetHeightAt(bx, bz), bz + 6.0f};
            Color boltC{235, 242, 255, 255};
            DrawLine3D(top, mid, boltC);
            DrawLine3D(mid, bot, boltC);
        }
    }
    if (isNightOrDusk && env.GetWeather() != lf::world::WeatherType::Rain &&
        env.GetWeather() != lf::world::WeatherType::Thunderstorm &&
        env.GetWeather() != lf::world::WeatherType::Fog) {
        // Subtle night starfield dome above player
        for (int si = 0; si < 32; ++si) {
            float ang = static_cast<float>(si) * 2.39996f;
            float elev = 0.25f + static_cast<float>(si % 7) * 0.09f;
            float rad = 320.0f;
            Vector3 sp = {
                cam.position.x + std::cos(ang) * std::cos(elev) * rad,
                cam.position.y + std::sin(elev) * rad,
                cam.position.z + std::sin(ang) * std::cos(elev) * rad
            };
            DrawSphereEx(sp, 0.75f, 4, 6, Color{230, 236, 255, 190});
        }
    }
    if (!sRegionModels.empty()) {
        for (const auto& chunk : sWorldStreamer.GetChunks()) {
            if (!chunk.active) continue;
            for (size_t mi : chunk.modelIndices) {
                const auto& inst = sRegionModels[mi];
                if (inst.lodTier > 0 && chunk.lodTier > inst.lodTier) continue;
                float mdx = inst.pos.x - cam.position.x;
                float mdz = inst.pos.z - cam.position.z;
                if (mdx * mdx + mdz * mdz > maxDistSq) continue;
                sWorldAssets.DrawInstance(inst, lightMul, isNightOrDusk);
                sWorldStreamer.RecordVisibleModel();
            }
        }
    }

    // World objects with Dynamic LOD, wind sway on foliage & fog blending
    const bool useWorldPbr = sWorldAssets.HasPbrShader();
    if (useWorldPbr) {
        sWorldAssets.DisablePbrMaps();
        sWorldAssets.SetDefaultRoughness(0.78f);
        BeginShaderMode(sWorldAssets.GetPbrShader());
    }
    int rendered = 0, culled = 0;
    Vector3 camPos = cam.position;
    for (const auto& box : terrain.GetBoxes()) {
        if (box.destroyed) continue;
        float dx = box.center.x - camPos.x;
        float dz = box.center.z - camPos.z;
        float distSq = dx * dx + dz * dz;

        if (distSq > maxDistSq) { culled++; continue; }
        if (box.isFoliage && distSq > foliageDist * foliageDist) { culled++; continue; }
        if (box.lodTier == 2 && distSq > lod2Dist * lod2Dist) { culled++; continue; }
        if (box.lodTier == 1 && distSq > lod1Dist * lod1Dist) { culled++; continue; }

        // Не малюємо те, що позаду камери або менше кількох пікселів
        const float radius = 0.5f * (box.size.x + box.size.y + box.size.z);
        if (Vector3DotProduct(Vector3Subtract(box.center, camPos), viewDir) < -radius) { culled++; continue; }
        const float biggest = std::max({box.size.x, box.size.y, box.size.z});
        if (biggest * biggest < distSq * 0.000016f) { culled++; continue; }

        rendered++;
        float dist = std::sqrt(distSq);
        float fogT = cfg.fogEnabled ? std::clamp((dist - maxDist * 0.24f) / (maxDist * 0.76f), 0.0f, 0.84f) : 0.0f;

        Color c = box.color;
        if (box.scorched || (box.destructible && box.hp < box.maxHp * 0.6f)) c = ScaleLight(c, 0.64f);
        c = BlendFog(ScaleLight(c, lightMul), fogCol, fogT);

        // Wind sway for tree canopies and grass clusters
        Vector3 drawPos = box.center;
        if (box.isFoliage && box.decor) {
            float sway = std::sin(elapsed * 2.2f + box.center.x * 0.17f + box.center.z * 0.13f) * env.GetWindStrength() * 0.22f;
            drawPos.x += sway;
            drawPos.z += sway * 0.6f;
        }

        if (box.shape == 1) {
            int slices = (dist < 90.0f && cfg.graphicsPreset >= 2) ? 12 : 8;
            DrawCylinder({drawPos.x, drawPos.y - box.size.y * 0.5f, drawPos.z},
                         box.size.x * 0.5f, box.size.x * 0.5f, box.size.y, slices, c);
            // Blinking red aviation warning strobes atop tall smokestacks & cooling towers
            if (box.size.y > 28.0f && dist < 720.0f) {
                bool strobe = std::fmod(elapsed + box.center.x * 0.13f, 1.4f) < 0.36f;
                Vector3 topPos{drawPos.x, drawPos.y + box.size.y * 0.5f + 0.6f, drawPos.z};
                DrawSphere(topPos, strobe ? 1.15f : 0.45f, strobe ? Color{255, 42, 36, 255} : Color{92, 22, 22, 210});
                if (strobe) {
                    DrawSphere(topPos, 3.2f, Color{255, 48, 42, 58});
                }
            }
            continue;
        }
        DrawShadedBox(drawPos, box.size, c);
        // Деталі стін зблизька: цоколь, карниз і поясок між поверхами
        if (box.structural && !box.isRoof && !box.decor && dist < 70.0f * quality &&
            box.size.y > 2.2f && std::max(box.size.x, box.size.z) > 2.0f && std::min(box.size.x, box.size.z) < 1.2f) {
            const float bottom = drawPos.y - box.size.y * 0.5f;
            const float w = box.size.x + 0.14f, d = box.size.z + 0.14f;
            DrawShadedBox({drawPos.x, bottom + 0.22f, drawPos.z}, {w, 0.44f, d}, ScaleLight(c, 0.62f));
            DrawShadedBox({drawPos.x, bottom + box.size.y - 0.09f, drawPos.z}, {w, 0.18f, d}, ScaleLight(c, 1.18f));
            for (float fy = 3.0f; fy < box.size.y - 1.0f; fy += 3.0f)
                DrawShadedBox({drawPos.x, bottom + fy, drawPos.z}, {w, 0.10f, d}, ScaleLight(c, 0.82f));
        }
        const float thin = std::min(box.size.x, box.size.z), wide = std::max(box.size.x, box.size.z);
        const bool alongX = box.size.x >= box.size.z;
        // Деталь на стіні: u - уздовж стіни, out - товщина разом із виступом
        auto part = [&](float u, float v, float pw, float ph, float out, Color col) {
            DrawShadedBox({drawPos.x + (alongX ? u : 0.0f), drawPos.y + v, drawPos.z + (alongX ? 0.0f : u)},
                          {alongX ? pw : out, ph, alongX ? out : pw}, col);
        };
        // Вікна: рама, перехрестя, підвіконня, карниз і тепле світло в частині квартир
        if (!box.structural && box.decor && dist < 95.0f * quality && thin <= 0.2f && wide >= 0.8f && wide <= 3.0f &&
            box.size.y >= 0.9f && box.size.y <= 2.5f && box.color.r < 90 && box.color.b >= box.color.r) {
            const unsigned pane = static_cast<unsigned>(std::fabs(box.center.x * 7.0f + box.center.y * 13.0f + box.center.z * 3.0f));
            if (pane % 6u == 0u) part(0, 0, wide * 0.94f, box.size.y * 0.94f, thin + 0.01f, Color{232, 184, 104, 255});
            const Color frame = ScaleLight(Color{214, 208, 196, 255}, lightMul);
            const float hw = wide * 0.5f, hh = box.size.y * 0.5f, out = thin + 0.08f;
            part(-hw, 0, 0.09f, box.size.y, out, frame);
            part(hw, 0, 0.09f, box.size.y, out, frame);
            part(0, hh, wide + 0.09f, 0.09f, out, frame);
            part(0, -hh, wide + 0.3f, 0.12f, thin + 0.26f, frame);      // підвіконня
            part(0, hh + 0.16f, wide + 0.22f, 0.1f, thin + 0.16f, ScaleLight(c, 2.2f));
            if (dist < 55.0f * quality) {
                part(0, 0, 0.06f, box.size.y, thin + 0.04f, frame);
                part(0, hh * 0.3f, wide, 0.06f, thin + 0.04f, frame);
            }
        }
        // Шви панелей і кутові пілястри на стінах
        if (box.structural && !box.isRoof && !box.decor && dist < 55.0f * quality && box.size.y > 2.2f &&
            wide > 2.0f && thin < 1.2f) {
            for (float u = -wide * 0.5f + 2.4f; u < wide * 0.5f - 1.0f; u += 2.4f)
                part(u, 0, 0.05f, box.size.y, thin + 0.02f, ScaleLight(c, 0.8f));
            part(-wide * 0.5f + 0.12f, 0, 0.24f, box.size.y, thin + 0.12f, ScaleLight(c, 1.1f));
            part(wide * 0.5f - 0.12f, 0, 0.24f, box.size.y, thin + 0.12f, ScaleLight(c, 1.1f));
        }
        // Дах: парапет, вентиляційні блоки та антена
        if (box.isRoof && dist < 160.0f * quality && thin > 4.0f && box.size.y < 1.0f) {
            const float top = drawPos.y + box.size.y * 0.5f, hx = box.size.x * 0.5f, hz = box.size.z * 0.5f;
            const Color edge = ScaleLight(c, 1.2f), metal = ScaleLight(c, 0.75f);
            for (float side : {-1.0f, 1.0f}) {
                DrawShadedBox({drawPos.x, top + 0.25f, drawPos.z + side * (hz - 0.1f)}, {box.size.x, 0.5f, 0.2f}, edge);
                DrawShadedBox({drawPos.x + side * (hx - 0.1f), top + 0.25f, drawPos.z}, {0.2f, 0.5f, box.size.z - 0.4f}, edge);
                DrawShadedBox({drawPos.x + side * hx * 0.45f, top + 0.4f, drawPos.z}, {1.4f, 0.8f, 1.1f}, metal);
            }
            DrawShadedBox({drawPos.x, top + 1.6f, drawPos.z - hz * 0.4f}, {0.08f, 3.2f, 0.08f}, metal);
            DrawShadedBox({drawPos.x, top + 2.8f, drawPos.z - hz * 0.4f}, {1.2f, 0.06f, 0.06f}, metal);
        }
        // Контури ламають пакетну відмальовку, тому лише зовсім поруч
        if (cfg.shadowsEnabled && !box.isRoof && box.structural && dist < 40.0f) {
            DrawCubeWires(drawPos, box.size.x + 0.02f, box.size.y + 0.02f, box.size.z + 0.02f, Color{34, 34, 32, 75});
        }
    }
    if (useWorldPbr) EndShaderMode();
    // Трава, камінці та уламки навколо гравця (лише картинка, без колізій)
    const float cell = 3.0f, reach = 45.0f * quality * std::clamp(cfg.foliageDensity, 0.25f, 1.2f);
    const int cx = static_cast<int>(std::floor(camPos.x / cell)), cz = static_cast<int>(std::floor(camPos.z / cell));
    const int steps = static_cast<int>(reach / cell);
    for (int ix = -steps; ix <= steps; ++ix)
        for (int iz = -steps; iz <= steps; ++iz) {
            if (ix * ix + iz * iz > steps * steps) continue;
            unsigned int n = static_cast<unsigned int>(cx + ix) * 73856093u ^ static_cast<unsigned int>(cz + iz) * 19349663u;
            n ^= n >> 13;
            if (n % 3u == 0u) continue;
            const float x = (cx + ix) * cell + (n % 97u) / 97.0f * cell;
            const float z = (cz + iz) * cell + ((n >> 8) % 89u) / 89.0f * cell;
            if ((x - camPos.x) * viewDir.x + (z - camPos.z) * viewDir.z < -3.0f) continue;
            if (terrain.IsRoadAt(x, z) || terrain.IsInWater(x, z)) continue;
            const float y = terrain.GetHeightAt(x, z);
            if ((n & 7u) < 5u) {
                const Color grass = ScaleLight(Color{96, 112, 58, 255}, lightMul);
                for (int blade = 0; blade < 3; ++blade) {
                    const float h = 0.22f + ((n >> (blade * 3)) & 7u) * 0.04f;
                    DrawShadedBox({x + blade * 0.13f, y + h * 0.5f, z + (blade % 2) * 0.12f}, {0.05f, h, 0.05f}, grass);
                }
            } else {
                const float sz = 0.12f + ((n >> 5) & 7u) * 0.035f;
                DrawShadedBox({x, y + sz * 0.3f, z}, {sz * 1.6f, sz * 0.7f, sz}, ScaleLight(Color{122, 112, 102, 255}, lightMul));
            }
        }

    lf::world::DrawStreets(terrain, camPos, 60.0f + 120.0f * quality, lightMul);

    lastRenderedBoxes_ = rendered;
    lastCulledBoxes_ = culled;


    // Dynamic animated fires & soot smoke zones (created by explosions during the match)
    for (const auto& fz : terrain.GetFires()) {
        float fade = std::clamp(fz.life / std::max(1.0f, fz.maxLife), 0.0f, 1.0f);
        float flicker = 0.85f + 0.25f * std::sin(elapsed * 16.0f + fz.pos.x);
        unsigned char fa = static_cast<unsigned char>(fade * 195.0f);
        DrawSphere({fz.pos.x, fz.pos.y + 0.45f * flicker, fz.pos.z}, fz.radius * 0.42f * flicker, Color{255, 138, 32, fa});
        DrawSphere({fz.pos.x, fz.pos.y + 0.85f * flicker, fz.pos.z}, fz.radius * 0.24f * flicker, Color{255, 224, 108, fa});
        float rise = std::fmod(elapsed * 2.4f + fz.pos.z, 5.5f);
        unsigned char sa = static_cast<unsigned char>((1.0f - rise / 5.5f) * 115.0f * fade);
        DrawSphere({fz.pos.x + wind.x * rise * 0.2f, fz.pos.y + 1.0f + rise, fz.pos.z + wind.z * rise * 0.2f},
                   fz.radius * 0.52f + rise * 0.25f, Color{48, 46, 44, sa});
        // Glowing embers spiraling upward from active fires
        for (int e = 0; e < 4; ++e) {
            float er = std::fmod(elapsed * (3.2f + e * 0.4f) + e * 1.4f + fz.pos.x, 7.2f);
            float ex = fz.pos.x + std::sin(elapsed * 5.0f + e * 2.1f) * (0.4f + er * 0.16f) + wind.x * er * 0.18f;
            float ez = fz.pos.z + std::cos(elapsed * 4.4f + e * 1.7f) * (0.4f + er * 0.16f) + wind.z * er * 0.18f;
            unsigned char ea = static_cast<unsigned char>((1.0f - er / 7.2f) * 235.0f * fade);
            DrawSphere({ex, fz.pos.y + 0.6f + er, ez}, 0.08f, Color{255, 198, 72, ea});
        }
    }

    // Settling airborne dust clouds after blasts
    for (const auto& dc : terrain.GetDustClouds()) {
        float fade = std::clamp(dc.life / std::max(1.0f, dc.maxLife), 0.0f, 1.0f);
        unsigned char da = static_cast<unsigned char>(fade * 78.0f);
        DrawSphere(dc.pos, dc.radius, ScaleLight(Color{176, 162, 140, da}, lightMul));
    }

    // Debris
    for (const auto& d : terrain.GetDebris()) {
        DrawCube(d.pos, d.size.x, d.size.y, d.size.z, ScaleLight(d.color, lightMul));
    }

    // Capture point (12v12)
    if (bots.GetMode() == lf::gameplay::GameMode::Capture12) {
        Vector3 cp = bots.GetCapturePoint();
        float prog = bots.GetCaptureProgress();
        Color ringColor = (prog > 0.35f) ? Color{70, 175, 255, 195}
                        : (prog < -0.35f) ? Color{235, 75, 65, 195}
                        : Color{240, 220, 120, 190};
        DrawCylinderWires({cp.x, cp.y + 0.35f, cp.z}, bots.GetCaptureRadius(), bots.GetCaptureRadius(), 0.5f, 28, ringColor);
        float pulseR = bots.GetCaptureRadius() * (0.2f + 0.8f * std::fmod(elapsed * 0.55f, 1.0f));
        DrawCylinderWires({cp.x, cp.y + 0.28f, cp.z}, pulseR, pulseR, 0.15f, 20, Color{ringColor.r, ringColor.g, ringColor.b, 120});
        DrawCylinder({cp.x, cp.y + 3.2f, cp.z}, 0.10f, 0.10f, 6.4f, 8, LIGHTGRAY);
        DrawCube({cp.x + 0.8f + wind.x * 0.12f, cp.y + 5.7f, cp.z + std::sin(elapsed * 5.0f) * 0.18f}, 1.75f, 0.92f, 0.09f, ringColor);
        DrawCylinder({cp.x, cp.y + 0.5f, cp.z}, 0.45f, 0.18f, 68.0f, 10, Color{ringColor.r, ringColor.g, ringColor.b, 38});
    }

    // Training dummies
    if (bots.GetMode() == lf::gameplay::GameMode::Train) {
        for (const auto& t : weapons.GetTargets()) {
            if (!t.alive) {
                DrawCube({t.pos.x, t.pos.y + 0.15f, t.pos.z - 0.6f}, 0.55f, 0.22f, 1.4f, Color{95, 85, 72, 200});
                continue;
            }
            lf::character::CharacterRenderDesc dDesc{};
            dDesc.pos = t.pos;
            dDesc.yaw = 0.0f;
            dDesc.aimYaw = 0.0f;
            dDesc.hitFlash = t.hitFlash;
            dDesc.faction = 2;
            dDesc.gearPreset = 0;
            dDesc.isAlly = false;
            dDesc.holdingWeapon = false;
            characters_.DrawCharacter3P(dDesc, camPos, lightMul, cfg.graphicsPreset, elapsed);
        }
    }

    // Detailed multi-part military bots
    int botIdx = 0;
    for (const auto& b : bots.GetBots()) {
        botIdx++;
        if (!b.alive) continue;
        bool isAlly = (b.team == lf::gameplay::Team::Ally);
        int f = isAlly ? (cfg.faction % 3) : ((cfg.faction % 3 == 2) ? 0 : 2);
        Color fUni = (f == 0) ? Color{92, 100, 68, 255} : (f == 1 ? Color{102, 108, 72, 255} : Color{54, 66, 52, 255});
        Color fVest = (f == 0) ? Color{58, 122, 178, 255} : (f == 1 ? Color{186, 166, 62, 255} : Color{154, 56, 48, 255});
        Color fHelm = (f == 0) ? Color{76, 90, 58, 255} : (f == 1 ? Color{86, 92, 58, 255} : Color{48, 54, 46, 255});
        Color flash = Color{255, 220, 80, 255};
        Color uni = (b.hitFlash > 0.0f) ? flash : ScaleLight(fUni, lightMul);
        Color vest = ScaleLight(fVest, lightMul);
        Color helm = ScaleLight(fHelm, lightMul);
        (void)uni; (void)vest; (void)helm; (void)flash;
        lf::character::CharacterRenderDesc bDesc{};
        bDesc.pos = b.pos;
        float bHStep = 0.55f;
        float bhC = terrain.GetHeightAt(b.pos.x, b.pos.z);
        bDesc.groundNormal = lf::character::CharacterSystem::SampleNormalFromHeights(
            bhC,
            terrain.GetHeightAt(b.pos.x - bHStep, b.pos.z),
            terrain.GetHeightAt(b.pos.x + bHStep, b.pos.z),
            terrain.GetHeightAt(b.pos.x, b.pos.z - bHStep),
            terrain.GetHeightAt(b.pos.x, b.pos.z + bHStep),
            bHStep);
        bDesc.yaw = b.yaw;
        bDesc.aimYaw = b.targetYaw;
        bDesc.walkPhase = b.walkPhase;
        bDesc.speed = std::sqrt(b.vel.x * b.vel.x + b.vel.z * b.vel.z);
        bDesc.hitFlash = b.hitFlash;
        bDesc.hpNorm = std::clamp(b.hp / 100.0f, 0.0f, 1.0f);
        bDesc.faction = f;
        bDesc.gearPreset = b.gearPreset;
        bDesc.variant = botIdx;
        bDesc.entityKey = 1000 + b.id;
        bDesc.deltaTime = dt;
        bDesc.weaponCategory = b.weaponCategory;
        bDesc.animState = static_cast<lf::character::AnimState>(b.animState);
        bDesc.isAlly = isAlly;
        bDesc.holdingWeapon = true;
        bDesc.aiming = (b.state == lf::gameplay::BotState::Engage);
        characters_.DrawCharacter3P(bDesc, camPos, lightMul, cfg.graphicsPreset, elapsed);
        float bDist = Vector3Distance(b.pos, camPos);
        if (isAlly && bDist < 110.0f) {
            float bobC = std::sin(elapsed * 3.0f + botIdx) * 0.06f;
            DrawSphere({b.pos.x, b.pos.y + 2.38f + bobC, b.pos.z}, 0.08f, Color{82, 196, 255, 235});
        }
        if (b.hp < 40.0f && bDist < 75.0f) {
            float rise = std::fmod(elapsed * 1.6f + botIdx * 0.7f, 1.8f);
            unsigned char sa = static_cast<unsigned char>((1.0f - rise / 1.8f) * 95.0f);
            DrawSphere({b.pos.x, b.pos.y + 0.9f + rise, b.pos.z}, 0.24f + rise * 0.14f, Color{150, 146, 138, sa});
        }
        if (bDist < 38.0f) {
            float hpR = std::clamp(b.hp / 100.0f, 0.0f, 1.0f);
            Color barCol = isAlly ? Color{85, 195, 255, 225} : Color{250, 82, 68, 225};
            DrawCube({b.pos.x, b.pos.y + 2.18f, b.pos.z}, 0.72f * hpR, 0.07f, 0.06f, barCol);
        }
    }

    // Projectiles
    for (const auto& p : weapons.GetProjectiles()) {
        if (p.explosive) {
            DrawSphere(p.pos, 0.18f, Color{255, 145, 40, 255});
            DrawLine3D(p.prevPos, p.pos, Color{255, 220, 120, 255});
        } else {
            DrawLine3D(p.prevPos, p.pos, Color{255, 235, 130, 255});
            DrawSphere(p.pos, 0.055f, Color{255, 240, 180, 255}); DrawSphere(p.pos, 0.12f, Color{255, 170, 50, 75});
        }
        // Water impact splash plume & expanding ripple rings
        if (terrain.IsInWater(p.pos.x, p.pos.z) && p.pos.y <= terrain.GetWaterLevel() + 1.8f) {
            float wy = terrain.GetWaterLevel() + 0.08f;
            float rip = std::fmod(elapsed * 3.8f + p.pos.x * 0.2f, 1.0f);
            unsigned char wa = static_cast<unsigned char>((1.0f - rip) * 215.0f);
            DrawCylinderWires({p.pos.x, wy, p.pos.z}, 0.45f + rip * 2.8f, 0.45f + rip * 2.8f, 0.06f, 14, Color{225, 242, 255, wa});
            DrawCylinderWires({p.pos.x, wy, p.pos.z}, 0.20f + rip * 1.4f, 0.20f + rip * 1.4f, 0.05f, 12, Color{240, 248, 255, wa});
            DrawSphere({p.pos.x, wy + 0.45f + (1.0f - rip) * 0.9f, p.pos.z}, 0.36f + rip * 0.24f, Color{228, 244, 255, static_cast<unsigned char>(wa * 0.85f)});
        }
    }
    for (const auto& bb : bots.GetBullets()) {
        DrawLine3D(bb.prevPos, bb.pos, (bb.team == lf::gameplay::Team::Ally) ? Color{130, 215, 255, 255} : Color{255, 110, 90, 255});
    }

    // Detailed multi-part vehicles
    for (const auto& v : vehicles.GetVehicles()) {
        float dist = Vector3Distance(v.pos, camPos);
        if (dist > maxDist) continue;
        float fogT = cfg.fogEnabled ? std::clamp((dist - maxDist * 0.28f) / (maxDist * 0.72f), 0.0f, 0.76f) : 0.0f;
        DrawDetailedVehicle(v, fogCol, fogT, lightMul, elapsed);
    }

    // Active observation drone 3D model (visible in Chase 3P or from ground) & Recon marker beacon
    if (vehicles.IsInDrone()) {
        DrawDetailedDrone(vehicles.GetDrone(), lightMul);
        const auto& mk = vehicles.GetDrone().lastMarker;
        if (mk.active) {
            DrawCylinder({mk.pos.x, mk.pos.y, mk.pos.z}, 0.14f, 0.14f, 18.0f, 8, Color{72, 225, 255, 190});
            DrawSphere({mk.pos.x, mk.pos.y + 18.2f, mk.pos.z}, 0.65f, Color{72, 225, 255, 240});
        }
    }

    // Blasts
    for (const auto& fx : vehicles.GetBlasts()) {
        float t = fx.timer / fx.maxTime;
        float r = fx.radius * (0.25f + 0.85f * t);
        auto alpha = static_cast<unsigned char>((1.0f - t) * 205.0f);
        DrawSphere(fx.pos, r * 0.55f, Color{255, 130, 30, alpha});
        DrawSphereWires(fx.pos, r, 12, 12, Color{255, 225, 100, alpha});
        DrawCylinderWires({fx.pos.x, fx.pos.y + 0.15f, fx.pos.z}, r * 1.45f, r * 1.45f, 0.12f, 16, Color{255, 235, 175, static_cast<unsigned char>(alpha * 0.65f)});
    }
    for (const auto& fx : weapons.GetExplosions()) {
        float t = fx.timer / fx.maxTime;
        float r = fx.radius * (0.25f + 0.85f * t);
        auto alpha = static_cast<unsigned char>((1.0f - t) * 190.0f);
        DrawSphere(fx.pos, r * 0.55f, Color{255, 135, 35, alpha});
        DrawSphereWires(fx.pos, r, 10, 10, Color{255, 210, 90, alpha});
    }

    // Rain streaks & falling snow particles
    if (env.GetWeather() == lf::world::WeatherType::Rain) {
        Color rCol = ScaleLight(Color{190, 210, 228, 155}, std::max(0.5f, lightMul));
        for (const auto& p : env.GetParticles()) {
            DrawLine3D(p.pos, {p.pos.x + p.vel.x * 0.03f, p.pos.y - p.len, p.pos.z + p.vel.z * 0.03f}, rCol);
        }
    } else if (env.GetWeather() == lf::world::WeatherType::Snow) {
        Color sCol = ScaleLight(Color{242, 246, 250, 210}, std::max(0.5f, lightMul));
        for (const auto& p : env.GetParticles()) {
            DrawSphere(p.pos, p.len, sCol);
        }
    }

    // Player / 1P detailed gloved weapon viewmodel
    if (!vehicles.IsInDrone() && !vehicles.IsInVehicle()) {
        if (player.IsThirdPerson()) {
            lf::character::CharacterRenderDesc pDesc{};
            pDesc.pos = player.GetPosition();
            pDesc.groundNormal = player.GetGroundNormal();
            pDesc.yaw = player.GetYaw();
            pDesc.aimYaw = player.GetYaw();
            pDesc.aimPitch = player.GetPitch();
            pDesc.walkPhase = player.GetWalkPhase();
            pDesc.speed = player.GetHorizontalSpeed();
            pDesc.leanAmount = sLeanAmt;
            pDesc.reloadProgress = weapons.GetReloadProgress();
            pDesc.actionProgress = player.GetInteractProgress();
            pDesc.crouchBlend = player.GetCrouchBlend();
            pDesc.proneBlend = player.GetProneBlend();
            pDesc.hitFlash = (player.GetDamageFlash() > 0.2f) ? 0.1f : 0.0f;
            pDesc.hpNorm = std::clamp(player.GetHealth() / std::max(1.0f, player.GetMaxHealth()), 0.0f, 1.0f);
            pDesc.faction = cfg.faction;
            pDesc.gearPreset = playerGearPreset;
            pDesc.variant = 0;
            pDesc.entityKey = 1;
            pDesc.deltaTime = dt;
            pDesc.weaponCategory = static_cast<int>(weapons.GetCurrentSlot().def->category);
            pDesc.animState = player.GetAnimState();
            pDesc.isAlly = true;
            pDesc.holdingWeapon = true;
            pDesc.aiming = player.IsAiming();
            pDesc.sprinting = player.IsSprinting();
            pDesc.reloading = weapons.IsReloading();
            pDesc.interacting = player.IsInteracting();
            pDesc.dead = player.IsDead();
            characters_.DrawCharacter3P(pDesc, camPos, lightMul, cfg.graphicsPreset, elapsed);
        } else {
            DrawDetailedWeaponViewModel(characters_, player, weapons, cfg.faction, playerGearPreset, lightMul, elapsed);
        }
    }



    // Remote networked players with synced gear loadouts & interpolated skeletal animations
    if (net != nullptr && net->GetStatus().mode != lf::net::NetMode::Offline) {
        double renderT = net->GetSimTime();
        for (uint32_t rid : net->GetRemotePlayerIds()) {
            if (rid == 0) continue; // skip local loopback echo
            lf::net::PlayerStatePacket rState{};
            if (!net->SampleInterpolatedPlayer(rid, renderT, rState)) continue;
            lf::character::CharacterRenderDesc rDesc{};
            rDesc.pos = {rState.x, rState.y, rState.z};
            rDesc.yaw = rState.yaw;
            rDesc.aimYaw = rState.yaw;
            rDesc.aimPitch = rState.pitch;
            rDesc.walkPhase = lf::character::CharacterSystem::UnpackAnimPhase(rState.animPhase);
            rDesc.speed = std::sqrt(rState.vx * rState.vx + rState.vz * rState.vz);
            rDesc.hpNorm = std::clamp(rState.hp / 100.0f, 0.0f, 1.0f);
            rDesc.faction = (rState.team == 0) ? (cfg.faction % 3) : ((cfg.faction % 3 == 2) ? 0 : 2);
            rDesc.gearPreset = rState.gearPreset;
            rDesc.variant = static_cast<int>(rid);
            rDesc.entityKey = 10000 + static_cast<int>(rid);
            rDesc.deltaTime = dt;
            rDesc.weaponCategory = rState.weaponCat;
            rDesc.animState = static_cast<lf::character::AnimState>(rState.animState);
            rDesc.isAlly = (rState.team == 0);
            rDesc.holdingWeapon = true;
            rDesc.aiming = (rState.flags & 0x01) != 0;
            rDesc.sprinting = (rState.flags & 0x02) != 0;
            rDesc.reloading = (rState.flags & 0x04) != 0;
            rDesc.interacting = (rState.flags & 0x08) != 0;
            rDesc.inVehicle = (rState.flags & 0x10) != 0;
            rDesc.dead = (rState.flags & 0x20) != 0;
            characters_.DrawCharacter3P(rDesc, camPos, lightMul, cfg.graphicsPreset, elapsed);
        }
    }

    // Living world: flock of birds circling overhead
    if (env.GetTimeOfDay() != lf::world::TimeOfDay::Night && cfg.graphicsPreset >= 1) {
        Color birdCol = ScaleLight(Color{34, 34, 38, 220}, std::max(0.4f, lightMul));
        for (int i = 0; i < 10; ++i) {
            float ang = elapsed * (0.28f + (i % 3) * 0.04f) + i * 0.62f;
            float rad = 65.0f + (i % 4) * 18.0f;
            Vector3 bp{std::cos(ang) * rad, 58.0f + std::sin(elapsed * 2.0f + i) * 3.0f, std::sin(ang) * rad};
            float flap = std::sin(elapsed * 9.0f + i * 1.7f) * 0.45f;
            DrawLine3D({bp.x - 1.2f, bp.y + flap, bp.z}, bp, birdCol);
            DrawLine3D(bp, {bp.x + 1.2f, bp.y + flap, bp.z}, birdCol);
        }
    }

    // Distant battlefield smoke plumes (constant living war-zone atmosphere)
    const Vector3 plumeLocs[3] = {{-140.0f, 0.0f, -120.0f}, {165.0f, 0.0f, -55.0f}, {80.0f, 0.0f, 130.0f}};
    for (int p = 0; p < 3; ++p) {
        for (int s = 0; s < 5; ++s) {
            float rise = std::fmod(elapsed * 2.6f + s * 6.5f + p * 3.1f, 34.0f);
            unsigned char sa = static_cast<unsigned char>((1.0f - rise / 34.0f) * 105.0f);
            DrawSphere({plumeLocs[p].x + wind.x * rise * 0.35f,
                        terrain.GetHeightAt(plumeLocs[p].x, plumeLocs[p].z) + 4.0f + rise,
                        plumeLocs[p].z + wind.z * rise * 0.35f},
                       2.8f + rise * 0.22f, Color{48, 48, 52, sa});
        }
    }

    // Night/Dusk flickering streetlamp light glow cones (simulating power outages)
    if (env.GetTimeOfDay() == lf::world::TimeOfDay::Night || env.GetTimeOfDay() == lf::world::TimeOfDay::Dusk) {
        for (int i = -3; i <= 3; ++i) {
            float flicker = std::sin(elapsed * 19.0f + i * 7.3f);
            if (i == 1 && flicker < -0.2f) continue; // power flicker outage!
            float lx = i * 34.0f;
            float ly = terrain.GetHeightAt(lx, -8.5f) + 5.6f;
            DrawSphere({lx, ly, -8.5f}, 0.85f, Color{255, 224, 148, 220});
            DrawSphere({lx, ly - 1.2f, -8.5f}, 3.6f, Color{255, 210, 120, 32});
            DrawCylinder({lx, terrain.GetHeightAt(lx, -8.5f) + 0.05f, -8.5f}, 5.8f, 5.8f, 0.02f, 14, Color{255, 216, 134, 34});
        }
    }

    // Animated rotating tactical radar dish overlooking the map
    {
        Vector3 rdPos{0.0f, terrain.GetHeightAt(0.0f, -65.0f) + 22.0f, -65.0f};
        float ang = elapsed * 1.8f;
        DrawCylinder({rdPos.x, rdPos.y - 3.0f, rdPos.z}, 0.5f, 0.7f, 6.0f, 8, ScaleLight(Color{84, 90, 94, 255}, lightMul));
        DrawLine3D({rdPos.x - std::cos(ang) * 3.8f, rdPos.y + 0.4f, rdPos.z - std::sin(ang) * 3.8f},
                   {rdPos.x + std::cos(ang) * 3.8f, rdPos.y + 0.4f, rdPos.z + std::sin(ang) * 3.8f}, Color{190, 198, 204, 255});
        DrawSphere({rdPos.x + std::cos(ang) * 3.8f, rdPos.y + 0.4f, rdPos.z + std::sin(ang) * 3.8f}, 0.25f,
                   (std::fmod(elapsed, 0.8f) < 0.25f) ? RED : DARKGRAY);
    }

    // Distant ambient battlefield tracer arcs sweeping across the far horizon
    for (int t = 0; t < 2; ++t) {
        float phase = std::fmod(elapsed * (0.42f + t * 0.14f) + t * 0.55f, 1.0f);
        if (phase < 0.38f) {
            float u = phase / 0.38f;
            float baseZ = (t == 0) ? -340.0f : 310.0f;
            float xA = (t == 0 ? -240.0f : 220.0f) + (t == 0 ? u : -u) * 260.0f;
            float yA = 18.0f + std::sin(u * 3.14159f) * 62.0f;
            float xB = xA + (t == 0 ? 18.0f : -18.0f);
            float yB = 18.0f + std::sin(std::min(1.0f, u + 0.08f) * 3.14159f) * 62.0f;
            DrawLine3D({xA, yA, baseZ}, {xB, yB, baseZ}, Color{255, 198, 92, 185});
        }
    }

    // Occasional distant horizon flash (atmospheric battlefield depth)
    if (std::fmod(elapsed, 9.5f) < 0.22f) {
        DrawSphere({-380.0f, 22.0f, -420.0f}, 95.0f, Color{255, 185, 92, 34});
        DrawSphere({ 340.0f, 18.0f, -380.0f}, 75.0f, Color{255, 162, 74, 24});
    }

    // Distant high-altitude patrol aircraft flyover with blinking navigation strobes
    {
        float jetX = std::fmod(elapsed * 42.0f, 1400.0f) - 700.0f;
        float jetZ = -260.0f + std::sin(elapsed * 0.12f) * 90.0f;
        float jetY = 148.0f;
        Vector3 jPos{jetX, jetY, jetZ};
        Color jCol = ScaleLight(Color{62, 68, 72, 240}, std::max(0.45f, lightMul));
        DrawCylinderEx({jPos.x - 5.5f, jPos.y, jPos.z}, {jPos.x + 6.5f, jPos.y, jPos.z}, 1.0f, 0.45f, 8, jCol);
        DrawCube(jPos, 3.0f, 0.25f, 13.5f, jCol); // swept wings
        DrawCube({jPos.x - 4.8f, jPos.y + 1.1f, jPos.z}, 2.2f, 2.0f, 0.25f, jCol); // tail fin
        // Blinking red/green/white nav strobes
        bool blink = std::fmod(elapsed, 0.9f) < 0.18f;
        if (blink) DrawSphere({jPos.x + 6.6f, jPos.y, jPos.z}, 0.55f, WHITE);
        DrawSphere({jPos.x, jPos.y, jPos.z - 6.8f}, 0.42f, Color{255, 65, 55, 245});
        DrawSphere({jPos.x, jPos.y, jPos.z + 6.8f}, 0.42f, Color{85, 250, 115, 245});
        // Subtle contrail
        for (int c = 1; c <= 5; ++c) {
            unsigned char ca = static_cast<unsigned char>((6 - c) * 18);
            DrawSphere({jPos.x - 6.0f - c * 11.0f, jPos.y, jPos.z}, 0.8f + c * 0.45f, Color{235, 240, 245, ca});
        }
    }

    // Toggleable Tactical Flashlight Beam [U] for night/CQB sweeps
    static bool sFlashlightOn = false;
    if (lf::touch::KeyPressed(KEY_U)) sFlashlightOn = !sFlashlightOn;
    if (sFlashlightOn && !vehicles.IsInDrone()) {
        Vector3 eyeP = player.GetEyePosition();
        Vector3 aimD = Vector3Normalize(player.GetAimDirection());
        Vector3 beamStart = Vector3Add(eyeP, Vector3Scale(aimD, 0.55f));
        Vector3 beamEnd = Vector3Add(eyeP, Vector3Scale(aimD, 16.0f));
        DrawCylinderEx(beamStart, beamEnd, 0.14f, 2.6f, 10, Color{255, 246, 208, 26});
        DrawSphere(beamEnd, 2.8f, Color{255, 244, 198, 30});
    }

    // Subtle close-range atmospheric dust motes / ash embers catching light
    if (cfg.graphicsPreset >= 2) {
        Color moteCol = ScaleLight(Color{214, 206, 188, 108}, std::max(0.4f, lightMul));
        for (int i = 0; i < 24; ++i) {
            float fi = static_cast<float>(i);
            float mx = cam.position.x + std::sin(elapsed * 0.25f + fi * 1.93f) * 14.0f + std::fmod(wind.x * elapsed * 0.8f + fi * 2.1f, 20.0f) - 10.0f;
            float my = cam.position.y - 1.5f + std::fmod(fi * 0.77f + elapsed * 0.22f, 6.0f);
            float mz = cam.position.z + std::cos(elapsed * 0.21f + fi * 2.37f) * 14.0f;
            DrawSphere({mx, my, mz}, 0.028f + (i % 3) * 0.012f, moteCol);
        }
    }

    // Orbiting high-altitude recon UAV overhead with navigation strobe
    {
        float uavAng = elapsed * 0.22f;
        float uavRad = 185.0f;
        Vector3 uPos{std::cos(uavAng) * uavRad, 96.0f + std::sin(elapsed * 0.9f) * 2.5f, std::sin(uavAng) * uavRad};
        float uYaw = -uavAng;
        DrawOrientedPart(uPos, uYaw, {0.0f, 0.0f, 0.0f}, {0.75f, 0.32f, 2.8f}, 0.0f, Color{212, 216, 220, 240});
        DrawOrientedPart(uPos, uYaw, {0.0f, 0.05f, 0.2f}, {5.4f, 0.10f, 0.65f}, 0.0f, Color{186, 192, 198, 240});
        bool uBlink = std::fmod(elapsed * 2.2f, 1.0f) < 0.25f;
        if (uBlink) DrawSphere({uPos.x, uPos.y + 0.35f, uPos.z}, 0.38f, Color{255, 198, 64, 255});
    }

    // Bobbing sea channel navigation buoys on Mariupol Azov Sea
    if (terrain.GetMapId() == "mariupol") {
        for (int b = -2; b <= 2; ++b) {
            float bx = b * 75.0f;
            float bz = 248.0f + (b % 2) * 32.0f;
            float bobY = terrain.GetWaterLevel() + 0.5f + std::sin(elapsed * 2.1f + b * 1.4f) * 0.18f;
            Color bCol = (b % 2 == 0) ? Color{215, 52, 46, 255} : Color{48, 178, 88, 255};
            DrawCylinder({bx, bobY - 0.3f, bz}, 0.72f, 0.35f, 1.6f, 8, bCol);
            bool bLight = std::fmod(elapsed + b * 0.5f, 1.6f) < 0.35f;
            if (bLight) DrawSphere({bx, bobY + 1.55f, bz}, 0.28f, bCol);
        }
    }

    // Mid-altitude military transport helicopter flyover with spinning main & tail rotors
    {
        float hAng = elapsed * 0.16f + 1.8f;
        float hRad = 240.0f;
        Vector3 hPos{std::cos(hAng) * hRad, 62.0f + std::sin(elapsed * 1.4f) * 2.0f, std::sin(hAng) * hRad};
        float hYaw = -hAng;
        Color hOlive = ScaleLight(Color{68, 76, 58, 255}, std::max(0.45f, lightMul));
        DrawOrientedPart(hPos, hYaw, {0.0f, 0.0f, 0.0f}, {2.4f, 2.0f, 6.2f}, 0.0f, hOlive); // fuselage
        DrawOrientedPart(hPos, hYaw, {0.0f, 0.2f, 4.6f}, {0.65f, 0.65f, 4.4f}, 0.0f, hOlive); // tail boom
        DrawOrientedPart(hPos, hYaw, {0.0f, 0.8f, 6.6f}, {0.28f, 1.5f, 0.9f}, 0.0f, hOlive); // vertical fin
        DrawOrientedPart(hPos, hYaw, {0.0f, 0.3f, -3.2f}, {1.8f, 1.0f, 0.8f}, 0.0f, Color{36, 48, 56, 235}); // cockpit glass
        // Spinning main rotor blades
        float rSpin = elapsed * 24.0f;
        DrawLine3D({hPos.x - std::cos(rSpin) * 6.5f, hPos.y + 1.55f, hPos.z - std::sin(rSpin) * 6.5f},
                   {hPos.x + std::cos(rSpin) * 6.5f, hPos.y + 1.55f, hPos.z + std::sin(rSpin) * 6.5f}, Color{34, 34, 36, 230});
        DrawLine3D({hPos.x - std::sin(rSpin) * 6.5f, hPos.y + 1.55f, hPos.z + std::cos(rSpin) * 6.5f},
                   {hPos.x + std::sin(rSpin) * 6.5f, hPos.y + 1.55f, hPos.z - std::cos(rSpin) * 6.5f}, Color{34, 34, 36, 230});
        if (std::fmod(elapsed * 2.0f, 1.0f) < 0.25f) {
            DrawSphere({hPos.x, hPos.y - 1.15f, hPos.z}, 0.35f, Color{255, 58, 48, 255});
        }
    }

    EndMode3D();
}


void Renderer::OnPause() {
    sAsyncLoader.SetPaused(true);
}

void Renderer::OnResume() {
    sWorldAssets.InvalidateShaderCache();
    sAsyncLoader.SetPaused(false);
}

int Renderer::GetResidentSectorCount() const {
    return static_cast<int>(sStreamedSectors.size());
}

float Renderer::GetEstimatedVramMB() const {
    return sWorldAssets.GetEstimatedVramMB();
}

void Renderer::DrawVehicleHud(int screenW, int screenH) const {
    sCivDrive.RenderDashboardAndHud(screenW, screenH);
}

bool Renderer::ConsumeCivilianAudioEvents(float& outRpm, int& outEngCls,
                                          bool& outGearShift, bool& outDoorOpen,
                                          bool& outDoorClose, bool& outHorn,
                                          float& outScreech, float& outThud,
                                          bool& outWet) {
    auto ev = sCivDrive.ConsumeAudioEvents();
    outRpm = ev.engineRpmNorm;
    outEngCls = ev.engineAudioClass;
    outGearShift = ev.gearChanged;
    outDoorOpen = ev.doorOpened;
    outDoorClose = ev.doorClosed;
    outHorn = ev.hornPressed;
    outScreech = ev.tireScreechIntensity;
    outThud = ev.suspensionThudIntensity;
    outWet = ev.isWetSurface;
    return sCivDrive.IsDriving() || ev.doorOpened || ev.doorClosed || ev.gearChanged ||
           ev.hornPressed || ev.tireScreechIntensity > 0.05f || ev.suspensionThudIntensity > 0.05f;
}

void Renderer::Shutdown() {
    sCivDrive.SaveParkingState();
    sCivDrive.Clear();
    sAsyncLoader.Stop();
    sStreamedSectors.clear();
    sVisibleWorldBatch.clear();
    sOccluders.clear();
    sRegionModels.clear();
    sLoadedRegionId.clear();
    sInteriors.Clear();
    sPropLibrary.UnloadAll();
    sWorldAssets.UnloadAll();
    characters_.Shutdown();
}

} // namespace lf::render
