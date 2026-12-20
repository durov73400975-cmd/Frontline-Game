#include "hud.hpp"

#include <algorithm>
#include <cmath>

#include "raylib.h"

namespace lf::ui {

void DrawHud(const lf::world::Terrain& terrain,
             const lf::gameplay::Player& player,
             const lf::gameplay::WeaponSystem& weapons,
             const lf::gameplay::BotSystem& bots,
             const lf::gameplay::VehicleSystem& vehicles,
             bool showScoreboard) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    // Червоний спалах при отриманні шкоди
    if (player.GetDamageFlash() > 0.0f) {
        auto a = static_cast<unsigned char>(player.GetDamageFlash() * 190.0f);
        DrawRectangle(0, 0, w, h, Color{200, 30, 25, a});
    }

    // Етап 8: пульсуюча віньєтка при кровотечі
    if (player.IsBleeding() && !player.IsDead()) {
        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * (3.0f + player.GetBleedRate()));
        auto a = static_cast<unsigned char>(25.0f + pulse * 20.0f * std::min(3.0f, player.GetBleedRate()));
        int edge = h / 7;
        Color c{170, 20, 20, a};
        DrawRectangleGradientV(0, 0, w, edge, c, Color{170, 20, 20, 0});
        DrawRectangleGradientV(0, h - edge, w, edge, Color{170, 20, 20, 0}, c);
        DrawRectangleGradientH(0, 0, edge, h, c, Color{170, 20, 20, 0});
        DrawRectangleGradientH(w - edge, 0, edge, h, Color{170, 20, 20, 0}, c);
    }

    // Етап 10: придушення вогнем — темні краї екрана
    if (player.GetSuppression() > 0.02f && !player.IsDead()) {
        auto a = static_cast<unsigned char>(std::min(1.0f, player.GetSuppression()) * 150.0f);
        int edge = h / 4;
        Color c{0, 0, 0, a};
        Color t{0, 0, 0, 0};
        DrawRectangleGradientV(0, 0, w, edge, c, t);
        DrawRectangleGradientV(0, h - edge, w, edge, t, c);
        DrawRectangleGradientH(0, 0, edge, h, c, t);
        DrawRectangleGradientH(w - edge, 0, edge, h, t, c);
    }

    // Приціл
    int gap = player.IsAiming() ? 4 : 9;
    int len = player.IsAiming() ? 7 : 10;
    Color crossColor = player.IsAiming() ? Color{255, 220, 110, 240} : RAYWHITE;
    DrawLine(w / 2 - gap - len, h / 2, w / 2 - gap, h / 2, crossColor);
    DrawLine(w / 2 + gap, h / 2, w / 2 + gap + len, h / 2, crossColor);
    DrawLine(w / 2, h / 2 - gap - len, w / 2, h / 2 - gap, crossColor);
    DrawLine(w / 2, h / 2 + gap, w / 2, h / 2 + gap + len, crossColor);

    // Хітмаркер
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

    // Верхня ліва панель
    DrawRectangle(12, 12, 340, 88, Color{0, 0, 0, 145});
    DrawText(TextFormat("STAGE 11 | %s | %s", terrain.GetMapId().c_str(), bots.GetModeName()), 22, 20, 18, Color{255, 210, 90, 255});
    DrawText(TextFormat("FPS: %d | K/D: %d/%d | $%d",
                        GetFPS(), weapons.GetKills(), player.GetDeaths(), player.GetCredits()),
             22, 44, 15, RAYWHITE);
    DrawText("F1-F4:mode M:map E:veh G:FPV", 22, 68, 13, Color{190, 220, 195, 255});

    // Верхня центральна панель рахунку команд / хвилі
    if (bots.GetMode() != lf::gameplay::GameMode::Train) {
        int cx = w / 2 - 110;
        DrawRectangle(cx, 12, 220, 48, Color{0, 0, 0, 155});
        if (bots.GetMode() == lf::gameplay::GameMode::Survival) {
            DrawText(TextFormat("WAVE %d", bots.GetWave()), cx + 22, 22, 20, Color{255, 215, 100, 255});
            DrawText(TextFormat("ENEMIES: %d", bots.GetEnemiesAlive()), cx + 114, 26, 14, Color{255, 120, 110, 255});
        } else {
            DrawText(TextFormat("BLUE %d", bots.GetAllyScore()), cx + 18, 18, 18, Color{100, 185, 255, 255});
            DrawText(TextFormat("RED %d", bots.GetEnemyScore()), cx + 128, 18, 18, Color{255, 105, 95, 255});
            if (bots.GetMode() == lf::gameplay::GameMode::Capture12) {
                float p = (bots.GetCaptureProgress() + 1.0f) * 0.5f;
                DrawRectangle(cx + 18, 42, 184, 8, Color{210, 75, 65, 220});
                DrawRectangle(cx + 18, 42, static_cast<int>(184 * p), 8, Color{70, 175, 255, 240});
            }
        }
    }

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

    // Етап 8: медична панель над HP
    {
        int my0 = barY - 70;
        DrawRectangle(barX - 4, my0, barW + 8, 58, Color{0, 0, 0, 145});
        DrawText(TextFormat("H Bandage x%d   J Morphine x%d", player.GetBandages(), player.GetMorphine()),
                 barX, my0 + 6, 13, RAYWHITE);
        DrawText("N: buy medical $60", barX, my0 + 40, 12, LIGHTGRAY);
        if (player.IsBleeding()) {
            DrawText(TextFormat("BLEEDING  -%.1f HP/s", player.GetBleedRate()), barX, my0 + 22, 14,
                     Color{255, 80, 70, 255});
        } else if (player.IsLimping()) {
            DrawText("LEG WOUND (limp)", barX, my0 + 22, 14, Color{255, 170, 60, 255});
        } else if (player.HasLegWound()) {
            DrawText(TextFormat("MORPHINE %.0fs", player.GetMorphineTimer()), barX, my0 + 22, 14,
                     Color{140, 220, 255, 255});
        } else {
            DrawText("STABLE", barX, my0 + 22, 14, Color{120, 220, 130, 255});
        }
    }

    // Прогрес лікування по центру
    if (player.IsTreating()) {
        int bw = 220;
        int bx = w / 2 - bw / 2;
        int by = h / 2 + 70;
        const char* label = player.GetTreatment() == lf::gameplay::Treatment::Bandage ? "BANDAGING..." : "INJECTING MORPHINE...";
        int lw = MeasureText(label, 16);
        DrawText(label, w / 2 - lw / 2, by - 22, 16, RAYWHITE);
        DrawRectangle(bx, by, bw, 12, Color{45, 45, 45, 220});
        DrawRectangle(bx, by, static_cast<int>(bw * player.GetTreatProgress()), 12, Color{235, 235, 235, 240});
        DrawText("Press same key to cancel", w / 2 - 80, by + 18, 12, LIGHTGRAY);
    }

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
        DrawText("B: Ammo $100", wx + 122, wy + 12, 12, LIGHTGRAY);
    }
    // Етап 10: режим вогню, нагрів ствола, заклинювання
    {
        const char* modeName = weapons.GetFireMode() == lf::gameplay::FireMode::Auto ? "AUTO"
                             : (weapons.GetFireMode() == lf::gameplay::FireMode::Burst ? "BURST" : "SEMI");
        DrawText(TextFormat("[X] %s", modeName), wx + 150, wy - 18, 13, Color{255, 215, 100, 255});
        float heat = std::min(1.0f, weapons.GetHeat());
        DrawRectangle(wx + 12, wy + 62, 196, 4, Color{45, 45, 45, 220});
        DrawRectangle(wx + 12, wy + 62, static_cast<int>(196 * heat), 4,
                      heat < 0.6f ? Color{235, 200, 80, 255} : Color{235, 80, 55, 255});
        if (weapons.IsJammed()) {
            const char* msg = weapons.IsClearingJam() ? "CLEARING JAM..." : "WEAPON JAMMED — press R";
            int mw = MeasureText(msg, 20);
            DrawText(msg, w / 2 - mw / 2, h / 2 + 100, 20, Color{255, 90, 70, 255});
        }
    }
    if (player.IsAiming() && (player.GetBreath() < 3.99f || player.IsHoldingBreath())) {
        int bw = 80;
        DrawRectangle(w / 2 - bw / 2, h / 2 + 50, bw, 5, Color{45, 45, 45, 200});
        DrawRectangle(w / 2 - bw / 2, h / 2 + 50, static_cast<int>(bw * player.GetBreath() / 4.0f), 5, Color{150, 210, 255, 230});
    }
    // Етап 9: пристрілка ([ / ]) та дистанція останнього влучання
    DrawText(TextFormat("ZERO %.0fm  [ ]", weapons.GetZeroRange()), wx + 12, wy - 18, 13, Color{190, 220, 195, 255});
    if (hf.timer > 0.0f) {
        DrawText(TextFormat("%.0f m", weapons.GetLastHitDistance()), w / 2 + 18, h / 2 - 40, 14, Color{255, 230, 150, 255});
    }

    // Міні-карта
    int mapSize = 132;
    int mx = w - mapSize - 14;
    int my = 14;
    DrawRectangle(mx, my, mapSize, mapSize, Color{24, 34, 24, 185});
    DrawRectangleLines(mx, my, mapSize, mapSize, Color{200, 210, 190, 180});

    float worldSpan = 320.0f;
    float scale = static_cast<float>(mapSize) / worldSpan;
    auto toMap = [&](float wxp, float wzp) -> Vector2 {
        return {mx + mapSize * 0.5f + wxp * scale, my + mapSize * 0.5f + wzp * scale};
    };

    DrawLine(mx, my + mapSize / 2, mx + mapSize, my + mapSize / 2, Color{130, 125, 110, 180});
    DrawLine(mx + mapSize / 2, my, mx + mapSize / 2, my + mapSize, Color{130, 125, 110, 180});

    if (bots.GetMode() == lf::gameplay::GameMode::Capture12) {
        Vector2 cp = toMap(bots.GetCapturePoint().x, bots.GetCapturePoint().z);
        DrawCircleLines(static_cast<int>(cp.x), static_cast<int>(cp.y),
                        bots.GetCaptureRadius() * scale, Color{255, 220, 100, 200});
    }

    if (bots.GetMode() == lf::gameplay::GameMode::Train) {
        for (const auto& t : weapons.GetTargets()) {
            if (!t.alive) continue;
            Vector2 tp = toMap(t.pos.x, t.pos.z);
            if (tp.x > mx + 2 && tp.x < mx + mapSize - 2 && tp.y > my + 2 && tp.y < my + mapSize - 2) {
                DrawCircleV(tp, 2.5f, Color{240, 80, 70, 255});
            }
        }
    } else {
        for (const auto& b : bots.GetBots()) {
            if (!b.alive) continue;
            Vector2 bp = toMap(b.pos.x, b.pos.z);
            if (bp.x > mx + 2 && bp.x < mx + mapSize - 2 && bp.y > my + 2 && bp.y < my + mapSize - 2) {
                DrawCircleV(bp, 2.6f, (b.team == lf::gameplay::Team::Ally) ? Color{85, 175, 255, 255} : Color{245, 75, 65, 255});
            }
        }
    }

    Vector3 pos = player.GetPosition();
    Vector2 pp = toMap(pos.x, pos.z);
    if (pp.x >= mx && pp.x <= mx + mapSize && pp.y >= my && pp.y <= my + mapSize) {
        float yaw = player.GetYaw();
        Vector2 dirEnd = { pp.x + std::sin(yaw) * 12.0f, pp.y - std::cos(yaw) * 12.0f };
        DrawLineV(pp, dirEnd, Color{255, 230, 80, 255});
        DrawCircleV(pp, 3.8f, Color{90, 240, 120, 255});
    }

    // Таблиця рахунку (клавіша P)
    if (showScoreboard) {
        int sx = w / 2 - 190;
        int sy = h / 2 - 110;
        DrawRectangle(sx, sy, 380, 220, Color{12, 16, 14, 220});
        DrawRectangleLines(sx, sy, 380, 220, Color{220, 195, 110, 220});
        DrawText(TextFormat("SCOREBOARD — %s", bots.GetModeName()), sx + 22, sy + 18, 20, Color{255, 215, 100, 255});
        DrawText(TextFormat("Player Kills: %d   Deaths: %d", weapons.GetKills(), player.GetDeaths()), sx + 22, sy + 58, 16, RAYWHITE);
        DrawText(TextFormat("Credits: $%d   Total Hits: %d", player.GetCredits(), weapons.GetHits()), sx + 22, sy + 86, 16, RAYWHITE);
        DrawText(TextFormat("Allies Alive: %d   Enemies Alive: %d", bots.GetAlliesAlive(), bots.GetEnemiesAlive()), sx + 22, sy + 122, 16, Color{180, 220, 255, 255});
        DrawText(TextFormat("Team Score  BLUE %d  :  %d RED", bots.GetAllyScore(), bots.GetEnemyScore()), sx + 22, sy + 154, 16, RAYWHITE);
        DrawText("Hold P to view scoreboard", sx + 22, sy + 186, 13, LIGHTGRAY);
    }

#if !defined(PLATFORM_ANDROID)
    const char* hint = player.IsCursorLocked()
        ? "LMB/F shoot | R reload/unjam | X mode | Ctrl breath | B ammo($100) | H bandage | J morphine | N medic($60) | 1-7 weapon | F1-F4 mode | P score | TAB mouse"
        : "Press TAB or L to lock mouse and play";
    int tw = MeasureText(hint, 13);
    DrawRectangle(w / 2 - tw / 2 - 8, h - 26, tw + 16, 20, Color{0, 0, 0, 135});
    DrawText(hint, w / 2 - tw / 2, h - 22, 13, LIGHTGRAY);
#endif

    // HUD FPV-дрона (батарея, RSSI, висота, швидкість)
    if (vehicles.IsInDrone()) {
        const auto& d = vehicles.GetDrone();
        DrawRectangleLines(24, 24, w - 48, h - 48, Color{120, 255, 140, 160});
        DrawRectangle(w / 2 - 140, h - 108, 280, 74, Color{0, 0, 0, 165});
        DrawText(TextFormat("FPV CAM  |  BAT: %.0f%%  RSSI: %.0f%%", d.battery, d.rssi),
                 w / 2 - 126, h - 98, 15, Color{120, 255, 140, 255});
        DrawText(TextFormat("ALT: %.1fm   SPD: %.0f m/s", d.pos.y, d.speed),
                 w / 2 - 104, h - 74, 15, RAYWHITE);
        DrawText("LMB / Space: DETONATE | G: EXIT", w / 2 - 114, h - 52, 13, Color{255, 210, 90, 255});
    } else if (vehicles.IsInVehicle()) {
        const auto* v = vehicles.GetActiveVehicle();
        if (v) {
            DrawRectangle(w / 2 - 135, h - 98, 270, 62, Color{0, 0, 0, 165});
            DrawText(TextFormat("%s  |  %.0f km/h", v->name, std::fabs(v->speed) * 3.6f),
                     w / 2 - 110, h - 88, 18, Color{255, 215, 100, 255});
            DrawText(v->hasTurret ? "LMB/F: CANNON | E: EXIT" : "WASD: DRIVE | SPACE: BRAKE | E: EXIT",
                     w / 2 - 118, h - 62, 13, LIGHTGRAY);
        }
    }

#if defined(PLATFORM_ANDROID)
    // Сенсорні кнопки для Android (відображення)
    DrawCircle(w - 92, h - 104, 42.0f, Color{210, 65, 55, 130});
    DrawText("FIRE", w - 114, h - 112, 16, RAYWHITE);
    DrawCircle(w - 178, h - 78, 30.0f, Color{65, 135, 200, 120});
    DrawText("ADS", w - 195, h - 85, 13, RAYWHITE);
    DrawCircle(w - 72, h - 192, 26.0f, Color{90, 95, 90, 130});
    DrawText("R", w - 78, h - 200, 18, RAYWHITE);
#endif

    if (player.IsDead()) {
        DrawRectangle(0, 0, w, h, Color{140, 20, 20, 120});
        const char* deadMsg = "KIA — Press R to Respawn";
        int dw = MeasureText(deadMsg, 28);
        DrawText(deadMsg, w / 2 - dw / 2, h / 2 - 14, 28, RAYWHITE);
    }

    (void)terrain;
}

} // namespace lf::ui
