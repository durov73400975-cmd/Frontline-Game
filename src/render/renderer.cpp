#include "render/renderer.hpp"

#include <cmath>

#include "raymath.h"

namespace lf::render {

void Renderer::DrawWorld(const lf::world::Terrain& terrain,
                         const lf::gameplay::Player& player,
                         const lf::gameplay::WeaponSystem& weapons,
                         float /*elapsed*/) {
    BeginMode3D(player.GetCamera());

    // Рельєф карти 'village'
    if (terrain.HasGraphics()) {
        DrawModel(terrain.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
    }

    // Вода в озерах
    float waterY = terrain.GetWaterLevel();
    for (const auto& lake : terrain.GetLakes()) {
        float lr = (lake.radiusX + lake.radiusZ) * 0.54f;
        DrawCylinder({lake.x, waterY - 0.1f, lake.z}, lr, lr, 0.2f, 28, Color{48, 108, 142, 195});
    }

    // Статичні об'єкти: будинки, укриття, ящики, дерева
    for (const auto& box : terrain.GetBoxes()) {
        DrawCube(box.center, box.size.x, box.size.y, box.size.z, box.color);
        if (!box.isRoof) {
            DrawCubeWires(box.center, box.size.x + 0.02f, box.size.y + 0.02f, box.size.z + 0.02f, Color{40, 40, 38, 120});
        }
    }

    // 8 тактичних мішеней на полігоні (Голова / Торс / Ноги)
    for (const auto& t : weapons.GetTargets()) {
        if (!t.alive) {
            // Повалена мішень
            DrawCube({t.pos.x, t.pos.y + 0.15f, t.pos.z - 0.6f}, 0.55f, 0.22f, 1.4f, Color{95, 85, 72, 200});
            continue;
        }
        Color flash = Color{255, 80, 60, 255};
        Color legCol = (t.hitFlash > 0.0f) ? flash : Color{62, 70, 58, 255};
        Color torsoCol = (t.hitFlash > 0.0f) ? flash : Color{168, 72, 62, 255};
        Color headCol = (t.hitFlash > 0.0f) ? YELLOW : Color{215, 185, 148, 255};

        DrawCube({t.pos.x, t.pos.y + 0.36f, t.pos.z}, 0.54f, 0.72f, 0.34f, legCol);
        DrawCube({t.pos.x, t.pos.y + 1.10f, t.pos.z}, 0.62f, 0.76f, 0.38f, torsoCol);
        DrawCube({t.pos.x, t.pos.y + 1.68f, t.pos.z}, 0.36f, 0.36f, 0.36f, headCol);
        DrawCubeWires({t.pos.x, t.pos.y + 1.10f, t.pos.z}, 0.64f, 0.78f, 0.40f, Color{40, 25, 25, 140});
    }

    // Кулі, трасери та ракети
    for (const auto& p : weapons.GetProjectiles()) {
        if (p.explosive) {
            DrawSphere(p.pos, 0.18f, Color{255, 145, 40, 255});
            DrawLine3D(p.prevPos, p.pos, Color{255, 220, 120, 255});
        } else {
            DrawLine3D(p.prevPos, p.pos, Color{255, 232, 130, 255});
            DrawSphere(p.pos, 0.045f, Color{255, 240, 180, 255});
        }
    }

    // Вибухи (RPG-7)
    for (const auto& fx : weapons.GetExplosions()) {
        float t = fx.timer / fx.maxTime;
        float r = fx.radius * (0.25f + 0.85f * t);
        auto alpha = static_cast<unsigned char>((1.0f - t) * 180.0f);
        DrawSphere(fx.pos, r * 0.55f, Color{255, 135, 35, alpha});
        DrawSphereWires(fx.pos, r, 10, 10, Color{255, 210, 90, alpha});
    }

    // Модель гравця у 3-й особі
    if (player.IsThirdPerson()) {
        Vector3 p = player.GetPosition();
        float bodyH = 1.68f;
        if (player.GetStance() == lf::gameplay::Stance::Crouching) bodyH = 1.08f;
        else if (player.GetStance() == lf::gameplay::Stance::Prone) bodyH = 0.42f;

        DrawCube({p.x, p.y + bodyH * 0.5f, p.z}, 0.65f, bodyH, 0.45f, Color{72, 92, 62, 255});
        DrawCube({p.x, p.y + bodyH + 0.18f, p.z}, 0.36f, 0.36f, 0.36f, Color{198, 162, 130, 255});
    } else {
        // Проста 3D-модель зброї від 1-ї особи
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
