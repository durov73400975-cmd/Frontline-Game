#include "renderer.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace lf::render {

namespace {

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

void DrawShadedBox(Vector3 c, Vector3 s, Color col) {
    float x = s.x * 0.5f, y = s.y * 0.5f, z = s.z * 0.5f;
    auto shade = [&](float k) { return ScaleLight(col, k); };
    auto face = [&](Color fc, Vector3 a, Vector3 b, Vector3 cc, Vector3 d) {
        rlColor4ub(fc.r, fc.g, fc.b, fc.a);
        rlVertex3f(c.x + a.x, c.y + a.y, c.z + a.z);
        rlVertex3f(c.x + b.x, c.y + b.y, c.z + b.z);
        rlVertex3f(c.x + cc.x, c.y + cc.y, c.z + cc.z);
        rlVertex3f(c.x + d.x, c.y + d.y, c.z + d.z);
    };
    rlBegin(RL_QUADS);
    face(shade(1.00f), {-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z});
    face(shade(0.50f), {-x, -y, -z}, {x, -y, -z}, {x, -y, z}, {-x, -y, z});
    face(shade(0.88f), {-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z});
    face(shade(0.74f), {x, -y, -z}, {-x, -y, -z}, {-x, y, -z}, {x, y, -z});
    face(shade(0.94f), {x, -y, z}, {x, -y, -z}, {x, y, -z}, {x, y, z});
    face(shade(0.66f), {-x, -y, -z}, {-x, -y, z}, {-x, y, z}, {-x, y, -z});
    rlEnd();
}

void DrawDetailedSoldier(Vector3 pos, float yaw, Color uniformCol, Color vestCol, Color helmetCol, float walkPhase) {
    float swing = std::sin(walkPhase) * 0.14f;
    Vector3 right = {std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 fwd = {std::sin(yaw), 0.0f, -std::cos(yaw)};
    // Boots & legs
    DrawCube({pos.x - right.x * 0.14f + fwd.x * swing, pos.y + 0.36f, pos.z - right.z * 0.14f + fwd.z * swing}, 0.22f, 0.72f, 0.24f, ScaleLight(uniformCol, 0.78f));
    DrawCube({pos.x + right.x * 0.14f - fwd.x * swing, pos.y + 0.36f, pos.z + right.z * 0.14f - fwd.z * swing}, 0.22f, 0.72f, 0.24f, ScaleLight(uniformCol, 0.78f));
    // Torso & tactical plate carrier vest
    DrawCube({pos.x, pos.y + 1.08f, pos.z}, 0.56f, 0.72f, 0.34f, uniformCol);
    DrawCube({pos.x, pos.y + 1.12f, pos.z}, 0.50f, 0.52f, 0.40f, vestCol);
    // Backpack
    DrawCube({pos.x - fwd.x * 0.24f, pos.y + 1.12f, pos.z - fwd.z * 0.24f}, 0.38f, 0.48f, 0.20f, ScaleLight(vestCol, 0.85f));
    // Arms
    DrawCube({pos.x - right.x * 0.36f - fwd.x * swing, pos.y + 1.06f, pos.z - right.z * 0.36f - fwd.z * swing}, 0.18f, 0.62f, 0.18f, uniformCol);
    DrawCube({pos.x + right.x * 0.36f + fwd.x * swing, pos.y + 1.06f, pos.z + right.z * 0.36f + fwd.z * swing}, 0.18f, 0.62f, 0.18f, uniformCol);
    // Head & tactical helmet
    DrawCube({pos.x, pos.y + 1.64f, pos.z}, 0.32f, 0.34f, 0.32f, Color{206, 174, 140, 255});
    DrawCube({pos.x, pos.y + 1.80f, pos.z}, 0.38f, 0.16f, 0.38f, helmetCol);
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

    DrawShadedBox(center, v.size, base);
    DrawCubeWires(center, v.size.x + 0.04f, v.size.y + 0.04f, v.size.z + 0.04f, Color{22, 24, 22, 145});

    // Interior cabin detail (dashboard, steering wheel, seats)
    if (!v.destroyed) {
        Vector3 dashPos = Vector3Add(center, Vector3Add(Vector3Scale(fwd, v.size.z * 0.28f), {0.0f, v.size.y * 0.14f, 0.0f}));
        DrawCube(dashPos, v.size.x * 0.72f, 0.28f, 0.34f, dark);
        Vector3 steerPos = Vector3Add(dashPos, Vector3Add(Vector3Scale(right, -v.size.x * 0.20f), {0.0f, 0.16f, 0.0f}));
        DrawCylinder(steerPos, 0.16f, 0.16f, 0.04f, 8, trim);
        for (int s = -1; s <= 1; s += 2) {
            Vector3 sp = Vector3Add(center, Vector3Add(Vector3Scale(right, s * v.size.x * 0.20f), {0.0f, -0.05f, 0.0f}));
            DrawCube(sp, 0.44f, 0.52f, 0.44f, seatCol);
        }
    }

    // Armored side skirts / reactive armor plates
    if (v.isArmored) {
        Vector3 armL = Vector3Add(center, Vector3Scale(right, -v.size.x * 0.52f));
        Vector3 armR = Vector3Add(center, Vector3Scale(right,  v.size.x * 0.52f));
        DrawShadedBox({armL.x, center.y - 0.15f + v.bodyRoll * 0.6f, armL.z}, {0.22f, v.size.y * 0.55f, v.size.z * 0.88f}, trim);
        DrawShadedBox({armR.x, center.y - 0.15f - v.bodyRoll * 0.6f, armR.z}, {0.22f, v.size.y * 0.55f, v.size.z * 0.88f}, trim);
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
            DrawSphere({v.pos.x + std::sin(elapsed + s) * 0.4f, v.pos.y + v.size.y + rise, v.pos.z},
                       0.45f + rise * 0.30f, Color{42, 42, 42, a});
        }
    }
}

void DrawDetailedDrone(const lf::gameplay::DroneState& d, float lightMul) {
    Color carbon = ScaleLight(Color{34, 38, 42, 255}, lightMul);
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
        float ang = d.propSpin + i * 1.1f;
        Vector3 bOff = {std::cos(ang) * 0.25f, 0.055f, std::sin(ang) * 0.25f};
        DrawLine3D(Vector3Subtract(motor, bOff), Vector3Add(motor, bOff), Color{24, 26, 28, 235});
    }
}

void DrawDetailedWeaponViewModel(const lf::gameplay::Player& player,
                                 const lf::gameplay::WeaponSystem& weapons,
                                 float lightMul,
                                 float elapsed) {
    const auto& def = *weapons.GetCurrentSlot().def;
    Vector3 fwd = Vector3Normalize(player.GetAimDirection());
    Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, {0.0f, 1.0f, 0.0f}));
    Vector3 up = Vector3CrossProduct(right, fwd);

    float bobX = player.IsAiming() ? 0.0f : std::cos(elapsed * (player.IsSprinting() ? 12.0f : 5.5f)) * 0.008f;
    float bobY = player.IsAiming() ? 0.0f : std::fabs(std::sin(elapsed * (player.IsSprinting() ? 12.0f : 5.5f))) * 0.010f;

    float sideOff = (player.IsAiming() ? 0.0f : 0.24f) + bobX;
    float downOff = (player.IsAiming() ? -0.135f : -0.22f) - bobY;
    float relProg = weapons.IsReloading() ? weapons.GetReloadProgress() : 0.0f;
    if (weapons.IsReloading()) {
        downOff -= 0.19f * std::sin(relProg * 3.14159f);
    }
    float fwdOff = 0.48f - weapons.GetRecoilKick() * 0.07f;

    Vector3 gunCenter = Vector3Add(
        player.GetEyePosition(),
        Vector3Add(Vector3Scale(fwd, fwdOff),
                   Vector3Add(Vector3Scale(right, sideOff), Vector3Scale(up, downOff))));

    Color body = ScaleLight(def.bodyColor, lightMul);
    Color accent = ScaleLight(def.accentColor, lightMul);
    Color glove = ScaleLight(Color{58, 62, 56, 255}, lightMul);
    Color metalDark = ScaleLight(Color{32, 34, 38, 255}, lightMul);

    // Gloved tactical hands gripping handguard & pistol grip
    Vector3 leftHand = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, 0.18f), Vector3Scale(up, -0.04f)));
    Vector3 rightHand = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, -0.12f), Vector3Scale(up, -0.07f)));
    DrawSphere(leftHand, 0.044f, glove);
    DrawSphere(rightHand, 0.042f, glove);

    // Receiver
    DrawSphere(gunCenter, 0.048f, body);
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, -0.22f)),
                   Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.38f)),
                   def.viewScale.x * 0.65f, def.viewScale.x * 0.56f, 8, body);

    // Barrel + muzzle brake
    Vector3 barrelEnd = Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.78f));
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.32f)),
                   barrelEnd, def.viewScale.x * 0.32f, def.viewScale.x * 0.26f, 8, metalDark);

    // Handguard / rail
    DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, 0.02f)),
                   Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.48f)),
                   def.viewScale.x * 0.50f, def.viewScale.x * 0.46f, 6, accent);

    // Magazine (drops smoothly downward during reload animation!)
    if (def.category != lf::gameplay::WeaponCategory::Heavy) {
        float magDrop = weapons.IsReloading() ? std::sin(relProg * 3.14159f) * 0.16f : 0.0f;
        Vector3 magTop = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, 0.04f), Vector3Scale(up, -0.04f - magDrop)));
        Vector3 magBot = Vector3Add(magTop, Vector3Add(Vector3Scale(fwd, 0.04f), Vector3Scale(up, -0.14f)));
        DrawCylinderEx(magTop, magBot, def.viewScale.x * 0.34f, def.viewScale.x * 0.30f, 6, metalDark);
    }

    // Optic / scope with tinted glass
    if (def.category == lf::gameplay::WeaponCategory::Sniper || def.category == lf::gameplay::WeaponCategory::AR) {
        Vector3 optStart = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, -0.06f), Vector3Scale(up, 0.075f)));
        Vector3 optEnd = Vector3Add(gunCenter, Vector3Add(Vector3Scale(fwd, 0.14f), Vector3Scale(up, 0.075f)));
        float optRad = (def.category == lf::gameplay::WeaponCategory::Sniper) ? 0.032f : 0.020f;
        DrawCylinderEx(optStart, optEnd, optRad, optRad * 1.08f, 8, Color{26, 28, 32, 255});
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
                         float elapsed) {
    Camera3D cam = vehicles.GetActiveCamera(player);
    if (!vehicles.IsInDrone() && !vehicles.IsInVehicle() && !player.IsAiming()) {
        cam.fovy = cfg.fov;
    }

    BeginMode3D(cam);

    float lightMul = env.GetLightMultiplier();
    Color fogCol = env.GetFogColor(terrain.GetFogColor());
    Vector3 wind = env.GetWindVector();
    float maxDist = cfg.drawDistance / env.GetFogDensityMultiplier();
    maxDist = std::max(180.0f, maxDist);
    float maxDistSq = maxDist * maxDist;
    float lod2Dist = cfg.dynamicLod ? std::min(150.0f, maxDist * 0.28f) : 160.0f;
    float lod1Dist = cfg.dynamicLod ? std::min(380.0f, maxDist * 0.62f) : 420.0f;
    float foliageDist = lod1Dist * std::clamp(cfg.foliageDensity, 0.25f, 1.4f);

    // Sun / Moon disc
    Vector3 sunPos = Vector3Add(cam.position, env.GetSunDirection());
    DrawSphere(sunPos, 28.0f, env.GetSunColor());

    // Dynamic moving clouds
    if (cfg.graphicsPreset >= 1) {
        Color cloudCol = ScaleLight(Color{225, 228, 232, 165}, std::max(0.35f, lightMul));
        for (const auto& cl : env.GetClouds()) {
            DrawCube(cl.pos, cl.scale.x, cl.scale.y, cl.scale.z, cloudCol);
        }
    }

    // Terrain heightmap tinted by time-of-day/weather light
    if (terrain.HasGraphics()) {
        DrawModel(terrain.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, ScaleLight(WHITE, lightMul));
    }

    // Water planes
    float waterY = terrain.GetWaterLevel();
    if (terrain.GetMapId() == "mariupol") {
        DrawPlane({0.0f, waterY, 520.0f}, {1600.0f, 640.0f}, ScaleLight(Color{36, 98, 138, 215}, lightMul));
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

    // World objects with Dynamic LOD, wind sway on foliage & fog blending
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
            continue;
        }
        DrawShadedBox(drawPos, box.size, c);
        if (cfg.shadowsEnabled && !box.isRoof && box.structural && dist < 140.0f) {
            DrawCubeWires(drawPos, box.size.x + 0.02f, box.size.y + 0.02f, box.size.z + 0.02f, Color{34, 34, 32, 75});
        }
    }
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
        DrawCylinder({cp.x, cp.y + 3.2f, cp.z}, 0.10f, 0.10f, 6.4f, 8, LIGHTGRAY);
        DrawCube({cp.x + 0.8f, cp.y + 5.7f, cp.z}, 1.6f, 0.9f, 0.08f, ringColor);
    }

    // Training dummies
    if (bots.GetMode() == lf::gameplay::GameMode::Train) {
        for (const auto& t : weapons.GetTargets()) {
            if (!t.alive) {
                DrawCube({t.pos.x, t.pos.y + 0.15f, t.pos.z - 0.6f}, 0.55f, 0.22f, 1.4f, Color{95, 85, 72, 200});
                continue;
            }
            DrawDetailedSoldier(t.pos, 0.0f, (t.hitFlash > 0.0f) ? YELLOW : Color{168, 72, 62, 255},
                                Color{68, 62, 54, 255}, Color{96, 48, 42, 255}, 0.0f);
        }
    }

    // Detailed multi-part military bots
    for (const auto& b : bots.GetBots()) {
        if (!b.alive) continue;
        bool isAlly = (b.team == lf::gameplay::Team::Ally);
        Color flash = Color{255, 220, 80, 255};
        Color uni = (b.hitFlash > 0.0f) ? flash : ScaleLight(isAlly ? Color{68, 92, 72, 255} : Color{84, 62, 56, 255}, lightMul);
        Color vest = ScaleLight(isAlly ? Color{54, 118, 162, 255} : Color{148, 58, 48, 255}, lightMul);
        Color helm = ScaleLight(isAlly ? Color{78, 138, 182, 255} : Color{96, 44, 40, 255}, lightMul);
        DrawDetailedSoldier(b.pos, b.yaw, uni, vest, helm, elapsed * 5.0f + b.id);
    }

    // Projectiles
    for (const auto& p : weapons.GetProjectiles()) {
        if (p.explosive) {
            DrawSphere(p.pos, 0.18f, Color{255, 145, 40, 255});
            DrawLine3D(p.prevPos, p.pos, Color{255, 220, 120, 255});
        } else {
            DrawLine3D(p.prevPos, p.pos, Color{255, 235, 130, 255});
            DrawSphere(p.pos, 0.045f, Color{255, 240, 180, 255});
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
            DrawDetailedSoldier(player.GetPosition(), player.GetYaw(),
                                ScaleLight(Color{66, 118, 86, 255}, lightMul),
                                ScaleLight(Color{52, 62, 48, 255}, lightMul),
                                ScaleLight(Color{58, 74, 52, 255}, lightMul),
                                elapsed * 5.0f);
        } else {
            DrawDetailedWeaponViewModel(player, weapons, lightMul, elapsed);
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
        }
    }

    EndMode3D();
}

} // namespace lf::render
