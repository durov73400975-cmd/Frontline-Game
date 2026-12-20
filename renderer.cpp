#include "renderer.hpp"

#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace lf::render {

namespace {

// Паралелепіпед із різною яскравістю граней (імітація напрямленого світла)
void DrawShadedBox(Vector3 c, Vector3 s, Color col) {
    float x = s.x * 0.5f, y = s.y * 0.5f, z = s.z * 0.5f;
    auto shade = [&](float k) {
        return Color{static_cast<unsigned char>(col.r * k), static_cast<unsigned char>(col.g * k),
                     static_cast<unsigned char>(col.b * k), col.a};
    };
    auto face = [&](Color fc, Vector3 a, Vector3 b, Vector3 cc, Vector3 d) {
        rlColor4ub(fc.r, fc.g, fc.b, fc.a);
        rlVertex3f(c.x + a.x, c.y + a.y, c.z + a.z);
        rlVertex3f(c.x + b.x, c.y + b.y, c.z + b.z);
        rlVertex3f(c.x + cc.x, c.y + cc.y, c.z + cc.z);
        rlVertex3f(c.x + d.x, c.y + d.y, c.z + d.z);
    };
    rlBegin(RL_QUADS);
    face(shade(1.00f), {-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z});       // верх
    face(shade(0.50f), {-x, -y, -z}, {x, -y, -z}, {x, -y, z}, {-x, -y, z});   // низ
    face(shade(0.86f), {-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z});       // +Z
    face(shade(0.76f), {x, -y, -z}, {-x, -y, -z}, {-x, y, -z}, {x, y, -z});   // -Z
    face(shade(0.92f), {x, -y, z}, {x, -y, -z}, {x, y, -z}, {x, y, z});       // +X
    face(shade(0.68f), {-x, -y, -z}, {-x, -y, z}, {-x, y, z}, {-x, y, -z});   // -X
    rlEnd();
}

} // namespace

void Renderer::DrawWorld(const lf::world::Terrain& terrain,
                         const lf::gameplay::Player& player,
                         const lf::gameplay::WeaponSystem& weapons,
                         const lf::gameplay::BotSystem& bots,
                         const lf::gameplay::VehicleSystem& vehicles,
                         float /*elapsed*/) {
    BeginMode3D(vehicles.GetActiveCamera(player));

    // Рельєф карти 'village'
    if (terrain.HasGraphics()) {
        DrawModel(terrain.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
    }

    // Вода (море для isle або озера)
    float waterY = terrain.GetWaterLevel();
    if (terrain.GetMapId() == "isle") {
        DrawPlane({0.0f, waterY, 0.0f}, {terrain.GetHalfSize() * 2.0f, terrain.GetHalfSize() * 2.0f}, Color{34, 118, 168, 200});
    }
    for (const auto& lake : terrain.GetLakes()) {
        float lr = (lake.radiusX + lake.radiusZ) * 0.54f;
        DrawCylinder({lake.x, waterY - 0.1f, lake.z}, lr, lr, 0.2f, 28, Color{48, 108, 142, 195});
    }

    // Об'єкти світу (пропускаємо зруйновані)
    Vector3 camPos = vehicles.GetActiveCamera(player).position;
    for (const auto& box : terrain.GetBoxes()) {
        if (box.destroyed) continue;
        // Інтер'єр і декор рендеримо лише поблизу
        if (box.groupId >= 0 && !box.structural && !box.isRoof) {
            float dx = box.center.x - camPos.x, dz = box.center.z - camPos.z;
            if (dx * dx + dz * dz > 80.0f * 80.0f) continue;
        } else if (box.decor) {
            float dx = box.center.x - camPos.x, dz = box.center.z - camPos.z;
            if (dx * dx + dz * dz > 120.0f * 120.0f) continue;
        }
        Color c = box.color;
        if (box.destructible && box.hp < box.maxHp * 0.6f) {
            // Візуальне потемніння пошкоджених стін
            c = Color{static_cast<unsigned char>(c.r * 0.72f),
                      static_cast<unsigned char>(c.g * 0.70f),
                      static_cast<unsigned char>(c.b * 0.68f), c.a};
        }
        if (box.shape == 1) {
            DrawCylinder({box.center.x, box.center.y - box.size.y * 0.5f, box.center.z},
                         box.size.x * 0.5f, box.size.x * 0.5f, box.size.y, 12, c);
            continue;
        }
        DrawShadedBox(box.center, box.size, c);
        if (!box.isRoof && box.structural) {
            DrawCubeWires(box.center, box.size.x + 0.02f, box.size.y + 0.02f, box.size.z + 0.02f, Color{40, 40, 38, 90});
        }
    }

    // Уламки після руйнування
    for (const auto& d : terrain.GetDebris()) {
        DrawCube(d.pos, d.size.x, d.size.y, d.size.z, d.color);
    }

    // Кільце точки захоплення у режимі 12x12
    if (bots.GetMode() == lf::gameplay::GameMode::Capture12) {
        Vector3 cp = bots.GetCapturePoint();
        float prog = bots.GetCaptureProgress();
        Color ringColor = (prog > 0.35f) ? Color{70, 175, 255, 190}
                        : (prog < -0.35f) ? Color{235, 75, 65, 190}
                        : Color{240, 220, 120, 180};
        DrawCylinderWires({cp.x, cp.y + 0.35f, cp.z}, bots.GetCaptureRadius(), bots.GetCaptureRadius(), 0.5f, 28, ringColor);
        DrawCylinder({cp.x, cp.y + 3.2f, cp.z}, 0.10f, 0.10f, 6.4f, 8, LIGHTGRAY);
        DrawCube({cp.x + 0.8f, cp.y + 5.7f, cp.z}, 1.6f, 0.9f, 0.08f, ringColor);
    }

    // Мішені (режим TRAIN)
    if (bots.GetMode() == lf::gameplay::GameMode::Train) {
        for (const auto& t : weapons.GetTargets()) {
            if (!t.alive) {
                DrawCube({t.pos.x, t.pos.y + 0.15f, t.pos.z - 0.6f}, 0.55f, 0.22f, 1.4f, Color{95, 85, 72, 200});
                continue;
            }
            Color flash = Color{255, 80, 60, 255};
            DrawCube({t.pos.x, t.pos.y + 0.36f, t.pos.z}, 0.54f, 0.72f, 0.34f, (t.hitFlash > 0.0f) ? flash : Color{62, 70, 58, 255});
            DrawCube({t.pos.x, t.pos.y + 1.10f, t.pos.z}, 0.62f, 0.76f, 0.38f, (t.hitFlash > 0.0f) ? flash : Color{168, 72, 62, 255});
            DrawCube({t.pos.x, t.pos.y + 1.68f, t.pos.z}, 0.36f, 0.36f, 0.36f, (t.hitFlash > 0.0f) ? YELLOW : Color{215, 185, 148, 255});
        }
    }

    // AI боти (союзники та вороги)
    for (const auto& b : bots.GetBots()) {
        if (!b.alive) continue;
        bool isAlly = (b.team == lf::gameplay::Team::Ally);
        Color flash = Color{255, 220, 80, 255};
        Color legCol = (b.hitFlash > 0.0f) ? flash : (isAlly ? Color{48, 78, 62, 255} : Color{72, 56, 52, 255});
        Color torsoCol = (b.hitFlash > 0.0f) ? flash : (isAlly ? Color{56, 128, 178, 255} : Color{178, 68, 56, 255});
        Color helmetCol = isAlly ? Color{85, 155, 205, 255} : Color{110, 48, 44, 255};

        DrawCube({b.pos.x, b.pos.y + 0.36f, b.pos.z}, 0.54f, 0.72f, 0.34f, legCol);
        DrawCube({b.pos.x, b.pos.y + 1.10f, b.pos.z}, 0.62f, 0.76f, 0.38f, torsoCol);
        DrawCube({b.pos.x, b.pos.y + 1.68f, b.pos.z}, 0.36f, 0.36f, 0.36f, Color{208, 176, 142, 255});
        DrawCube({b.pos.x, b.pos.y + 1.84f, b.pos.z}, 0.40f, 0.14f, 0.40f, helmetCol);
    }

    // Кулі гравця
    for (const auto& p : weapons.GetProjectiles()) {
        if (p.explosive) {
            DrawSphere(p.pos, 0.18f, Color{255, 145, 40, 255});
            DrawLine3D(p.prevPos, p.pos, Color{255, 220, 120, 255});
        } else {
            DrawLine3D(p.prevPos, p.pos, Color{255, 235, 130, 255});
            DrawSphere(p.pos, 0.045f, Color{255, 240, 180, 255});
        }
    }

    // Кулі ботів
    for (const auto& bb : bots.GetBullets()) {
        Color bc = (bb.team == lf::gameplay::Team::Ally) ? Color{130, 215, 255, 255} : Color{255, 110, 90, 255};
        DrawLine3D(bb.prevPos, bb.pos, bc);
    }

    // Техніка (БТР, джип, квадроцикл, шахед-трак)
    for (const auto& v : vehicles.GetVehicles()) {
        Color c = v.destroyed ? Color{48, 48, 48, 255} : v.bodyColor;
        DrawCube({v.pos.x, v.pos.y + v.size.y * 0.55f, v.pos.z}, v.size.x, v.size.y, v.size.z, c);
        DrawCubeWires({v.pos.x, v.pos.y + v.size.y * 0.55f, v.pos.z}, v.size.x + 0.05f, v.size.y + 0.05f, v.size.z + 0.05f, Color{30, 32, 28, 170});
        if (v.hasTurret) {
            Vector3 fwd = {std::sin(v.yaw), 0.0f, -std::cos(v.yaw)};
            Vector3 tBase = {v.pos.x, v.pos.y + v.size.y + 0.35f, v.pos.z};
            DrawCylinder(tBase, 0.9f, 1.0f, 0.6f, 12, Color{54, 68, 48, 255});
            DrawCylinderEx({tBase.x, tBase.y + 0.2f, tBase.z},
                           {tBase.x + fwd.x * 3.2f, tBase.y + 0.2f, tBase.z + fwd.z * 3.2f},
                           0.11f, 0.09f, 8, DARKGRAY);
        }
    }

    // Вибухи техніки та FPV-дронів
    for (const auto& fx : vehicles.GetBlasts()) {
        float t = fx.timer / fx.maxTime;
        float r = fx.radius * (0.25f + 0.85f * t);
        auto alpha = static_cast<unsigned char>((1.0f - t) * 195.0f);
        DrawSphere(fx.pos, r * 0.55f, Color{255, 130, 30, alpha});
        DrawSphereWires(fx.pos, r, 12, 12, Color{255, 225, 100, alpha});
    }

    // Вибухи (RPG-7)
    for (const auto& fx : weapons.GetExplosions()) {
        float t = fx.timer / fx.maxTime;
        float r = fx.radius * (0.25f + 0.85f * t);
        auto alpha = static_cast<unsigned char>((1.0f - t) * 180.0f);
        DrawSphere(fx.pos, r * 0.55f, Color{255, 135, 35, alpha});
        DrawSphereWires(fx.pos, r, 10, 10, Color{255, 210, 90, alpha});
    }

    // Модель гравця або зброї від 1-ї особи
    if (vehicles.IsInDrone() || vehicles.IsInVehicle()) {
        // У режимі дрона або техніки не малюємо модель зброї від 1-ї особи
    } else if (player.IsThirdPerson()) {
        Vector3 p = player.GetPosition();
        float bodyH = 1.68f;
        if (player.GetStance() == lf::gameplay::Stance::Crouching) bodyH = 1.08f;
        else if (player.GetStance() == lf::gameplay::Stance::Prone) bodyH = 0.42f;
        DrawCube({p.x, p.y + bodyH * 0.5f, p.z}, 0.65f, bodyH, 0.45f, Color{66, 118, 86, 255});
        DrawCube({p.x, p.y + bodyH + 0.18f, p.z}, 0.36f, 0.36f, 0.36f, Color{198, 162, 130, 255});
    } else {
        const auto& def = *weapons.GetCurrentSlot().def;
        Vector3 fwd = Vector3Normalize(player.GetAimDirection());
        Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, {0.0f, 1.0f, 0.0f}));
        Vector3 up = Vector3CrossProduct(right, fwd);

        float sideOff = player.IsAiming() ? 0.0f : 0.24f;
        float downOff = player.IsAiming() ? -0.14f : -0.22f;
        if (weapons.IsReloading()) {
            downOff -= 0.18f * std::sin(weapons.GetReloadProgress() * 3.14159f);
        }
        float fwdOff = 0.48f - weapons.GetRecoilKick() * 0.06f;

        Vector3 gunCenter = Vector3Add(
            player.GetEyePosition(),
            Vector3Add(Vector3Scale(fwd, fwdOff),
                       Vector3Add(Vector3Scale(right, sideOff), Vector3Scale(up, downOff))));

        DrawSphere(gunCenter, 0.055f, def.bodyColor);
        Vector3 barrelEnd = Vector3Add(gunCenter, Vector3Scale(fwd, def.viewScale.z * 0.7f));
        DrawCylinderEx(Vector3Add(gunCenter, Vector3Scale(fwd, -0.18f)), barrelEnd,
                       def.viewScale.x * 0.55f, def.viewScale.x * 0.42f, 8, def.bodyColor);

        if (weapons.GetMuzzleFlash() > 0.0f) {
            DrawSphere(Vector3Add(barrelEnd, Vector3Scale(fwd, 0.06f)), 0.095f, Color{255, 220, 110, 240});
        }
    }

    EndMode3D();
}

} // namespace lf::render
