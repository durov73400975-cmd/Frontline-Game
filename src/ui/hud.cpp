#include "ui/hud.hpp"

#include <cmath>

#include "raylib.h"

namespace lf::ui {

void DrawHud(const lf::world::Terrain& terrain,
             const lf::gameplay::Player& player,
             const lf::gameplay::WeaponSystem& weapons) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    // Приціл (звужується під час ADS)
    int gap = player.IsAiming() ? 4 : 9;
    int len = player.IsAiming() ? 7 : 10;
    Color crossColor = player.IsAiming() ? Color{255, 220, 110, 240} : RAYWHITE;
    DrawLine(w / 2 - gap - len, h / 2, w / 2 - gap, h / 2, crossColor);
    DrawLine(w / 2 + gap, h / 2, w / 2 + gap + len, h / 2, crossColor);
    DrawLine(w / 2, h / 2 - gap - len, w / 2, h / 2 - gap, crossColor);
    DrawLine(w / 2, h / 2 + gap, w / 2, h / 2 + gap + len, crossColor);

    // Хітмаркер при влучанні в мішень
    const auto& hf = weapons.GetHitFeedback();
    if (hf.timer > 0.0f) {
        Color hc = hf.headshot ? Color{255, 70, 55, 255} : (hf.killed ? Color{255, 210, 60, 255} : RAYWHITE);
        DrawLine(w / 2 - 12, h / 2 - 12, w / 2 - 5, h / 2 - 5, hc);
        DrawLine(w / 2 + 12, h / 2 - 12, w / 2 + 5, h / 2 - 5, hc);
        DrawLine(w / 2 - 12, h / 2 + 12, w / 2 - 5, h / 2 + 5, hc);
        DrawLine(w / 2 + 12, h / 2 + 12, w / 2 + 5, h / 2 + 5, hc);

        const char* dmgTxt = hf.headshot
            ? TextFormat("HEAD -%.0f", hf.lastDamage)
            : (hf.killed ? TextFormat("KIA -%.0f", hf.lastDamage) : TextFormat("-%.0f", hf.lastDamage));
        DrawText(dmgTxt, w / 2 + 18, h / 2 - 22, 16, hc);
    }

    // Верхня ліва панель статусу
    DrawRectangle(12, 12, 360, 88, Color{0, 0, 0, 145});
    DrawText("LINIA FRONTA C++ | STAGE 2", 22, 20, 18, Color{255, 210, 90, 255});
    Vector3 pos = player.GetPosition();
    DrawText(TextFormat("Map: %s | FPS: %d | Pos: %.0f, %.1f, %.0f",
                        terrain.GetMapId().c_str(), GetFPS(), pos.x, pos.y, pos.z),
             22, 44, 14, RAYWHITE);

    const char* stanceText = "STAND";
    if (player.GetStance() == lf::gameplay::Stance::Crouching) stanceText = "CROUCH";
    else if (player.GetStance() == lf::gameplay::Stance::Prone) stanceText = "PRONE";
    DrawText(TextFormat("Stance: %s | Hits: %d | Kills: %d",
                        stanceText, weapons.GetHits(), weapons.GetKills()),
             22, 66, 14, Color{200, 220, 200, 255});

    // Нижня ліва панель: HP та стаміна
    int barX = 16;
    int barY = h - 72;
    int barW = 220;
    DrawRectangle(barX - 4, barY - 6, barW + 8, 56, Color{0, 0, 0, 145});

    float hpRatio = player.GetHealth() / player.GetMaxHealth();
    DrawText(TextFormat("HP: %.0f", player.GetHealth()), barX, barY, 14, RAYWHITE);
    DrawRectangle(barX + 64, barY + 2, barW - 64, 14, Color{45, 45, 45, 220});
    DrawRectangle(barX + 64, barY + 2, static_cast<int>((barW - 64) * hpRatio), 14,
                  hpRatio > 0.35f ? Color{76, 185, 86, 255} : Color{215, 65, 58, 255});

    float stRatio = player.GetStamina() / player.GetMaxStamina();
    DrawText("STAM", barX, barY + 24, 14, RAYWHITE);
    DrawRectangle(barX + 64, barY + 26, barW - 64, 12, Color{45, 45, 45, 220});
    DrawRectangle(barX + 64, barY + 26, static_cast<int>((barW - 64) * stRatio), 12, Color{235, 198, 72, 255});

    // Нижня права панель: зброя та патрони
    const auto& slot = weapons.GetCurrentSlot();
    int wx = w - 236;
    int wy = h - 86;
    DrawRectangle(wx, wy, 220, 68, Color{0, 0, 0, 155});
    DrawText(TextFormat("[%d] %s", weapons.GetCurrentIndex() + 1, slot.def->name),
             wx + 12, wy + 8, 20, Color{255, 215, 100, 255});
    DrawText(TextFormat("%d / %d", slot.ammoInMag, slot.ammoReserve),
             wx + 12, wy + 34, 24, slot.ammoInMag == 0 ? Color{255, 85, 70, 255} : RAYWHITE);

    if (weapons.IsReloading()) {
        float rp = weapons.GetReloadProgress();
        DrawRectangle(wx + 112, wy + 40, 96, 12, Color{45, 45, 45, 220});
        DrawRectangle(wx + 112, wy + 40, static_cast<int>(96 * rp), 12, Color{110, 205, 255, 255});
        DrawText("RELOAD", wx + 122, wy + 22, 13, Color{150, 220, 255, 255});
    } else {
        DrawText(slot.def->fullAuto ? "AUTO" : "SEMI", wx + 158, wy + 12, 13, LIGHTGRAY);
    }

    // Міні-карта (верхній правий кут)
    int mapSize = 132;
    int mx = w - mapSize - 14;
    int my = 14;
    DrawRectangle(mx, my, mapSize, mapSize, Color{24, 34, 24, 185});
    DrawRectangleLines(mx, my, mapSize, mapSize, Color{200, 210, 190, 180});

    float worldSpan = 900.0f;
    float scale = static_cast<float>(mapSize) / worldSpan;
    auto toMap = [&](float wxp, float wzp) -> Vector2 {
        return {mx + mapSize * 0.5f + wxp * scale, my + mapSize * 0.5f + wzp * scale};
    };

    for (const auto& lake : terrain.GetLakes()) {
        Vector2 lp = toMap(lake.x, lake.z);
        DrawEllipse(static_cast<int>(lp.x), static_cast<int>(lp.y),
                    lake.radiusX * scale, lake.radiusZ * scale, Color{48, 118, 165, 210});
    }

    DrawLine(mx, my + mapSize / 2, mx + mapSize, my + mapSize / 2, Color{130, 125, 110, 200});
    DrawLine(mx + mapSize / 2, my, mx + mapSize / 2, my + mapSize, Color{130, 125, 110, 200});

    for (const auto& box : terrain.GetBoxes()) {
        if (box.isRoof && box.size.x > 6.0f) {
            Vector2 bp = toMap(box.center.x, box.center.z);
            if (bp.x > mx + 2 && bp.x < mx + mapSize - 2 && bp.y > my + 2 && bp.y < my + mapSize - 2) {
                DrawRectangle(static_cast<int>(bp.x - 2), static_cast<int>(bp.y - 2), 4, 4, Color{220, 185, 145, 255});
            }
        }
    }

    // Мішені на міні-карті
    for (const auto& t : weapons.GetTargets()) {
        if (!t.alive) continue;
        Vector2 tp = toMap(t.pos.x, t.pos.z);
        if (tp.x > mx + 2 && tp.x < mx + mapSize - 2 && tp.y > my + 2 && tp.y < my + mapSize - 2) {
            DrawCircleV(tp, 2.2f, Color{240, 80, 70, 255});
        }
    }

    Vector2 pp = toMap(pos.x, pos.z);
    if (pp.x >= mx && pp.x <= mx + mapSize && pp.y >= my && pp.y <= my + mapSize) {
        float yaw = player.GetYaw();
        Vector2 dirEnd = { pp.x + std::sin(yaw) * 12.0f, pp.y - std::cos(yaw) * 12.0f };
        DrawLineV(pp, dirEnd, Color{255, 230, 80, 255});
        DrawCircleV(pp, 3.5f, Color{90, 240, 120, 255});
    }

#if !defined(PLATFORM_ANDROID)
    const char* hint = player.IsCursorLocked()
        ? "LMB/F shoot | R reload | 1-7/Wheel weapon | RMB/Q ADS | C/Z stance | T reset | TAB mouse"
        : "Press TAB or L to lock mouse and aim";
    int tw = MeasureText(hint, 13);
    DrawRectangle(w / 2 - tw / 2 - 8, h - 26, tw + 16, 20, Color{0, 0, 0, 135});
    DrawText(hint, w / 2 - tw / 2, h - 22, 13, LIGHTGRAY);
#endif

    if (player.IsDead()) {
        DrawRectangle(0, 0, w, h, Color{140, 20, 20, 110});
        const char* deadMsg = "KIA — Press R to Respawn";
        int dw = MeasureText(deadMsg, 28);
        DrawText(deadMsg, w / 2 - dw / 2, h / 2 - 14, 28, RAYWHITE);
    }
}

} // namespace lf::ui
