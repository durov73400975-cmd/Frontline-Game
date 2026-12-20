#include "hud.hpp"

#include <algorithm>
#include <cmath>

#include "raylib.h"

namespace lf::ui {

namespace {

Color GetCrosshairColor(int idx) {
    switch (idx % 5) {
        case 0: return Color{90, 240, 120, 235};   // Green
        case 1: return Color{80, 220, 245, 235};   // Cyan
        case 2: return Color{250, 200, 75, 235};   // Amber
        case 3: return Color{245, 80, 70, 235};    // Red
        default: return RAYWHITE;
    }
}

void DrawCrosshair(int cx, int cy, int style, Color col, float spreadPx, bool aiming) {
    int g = static_cast<int>(aiming ? 4 : 6 + spreadPx);
    if (style == 0) { // Cross
        DrawLine(cx - g - 7, cy, cx - g, cy, col);
        DrawLine(cx + g, cy, cx + g + 7, cy, col);
        DrawLine(cx, cy - g - 7, cx, cy - g, col);
        DrawLine(cx, cy + g, cx, cy + g + 7, col);
        DrawPixel(cx, cy, col);
    } else if (style == 1) { // Dot
        DrawCircle(cx, cy, 3.0f, col);
        DrawCircleLines(cx, cy, 5.0f, Color{0, 0, 0, 120});
    } else if (style == 2) { // Circle
        DrawCircleLines(cx, cy, static_cast<float>(g + 6), col);
        DrawCircle(cx, cy, 2.0f, col);
    } else { // Tactical
        DrawLine(cx - g - 10, cy, cx - g, cy, col);
        DrawLine(cx + g, cy, cx + g + 10, cy, col);
        DrawLine(cx, cy + g, cx, cy + g + 10, col);
        DrawCircle(cx, cy, 2.0f, col);
    }
}

void DrawMinimap(const lf::world::Terrain& terrain,
                 const lf::gameplay::Player& player,
                 const lf::gameplay::BotSystem& bots,
                 const lf::gameplay::VehicleSystem& vehicles) {
    const int size = 148;
    const int mx = 16;
    const int my = 16;
    const float scale = 0.36f;

    DrawRectangle(mx, my, size, size, Color{10, 16, 18, 205});
    DrawRectangleLines(mx, my, size, size, Color{205, 170, 76, 200});

    int cx = mx + size / 2;
    int cy = my + size / 2;
    Vector3 pp = player.GetPosition();

    if (terrain.GetMapId() == "bakhmut") {
        int rx = cx + static_cast<int>((48.0f - pp.x) * scale);
        if (rx > mx && rx < mx + size) {
            DrawRectangle(rx - 5, my + 1, 10, size - 2, Color{42, 92, 122, 160});
        }
    } else if (terrain.GetMapId() == "mariupol") {
        int sy = cy + static_cast<int>((218.0f - pp.z) * scale);
        if (sy < my + size) {
            int top = std::max(my + 1, sy);
            DrawRectangle(mx + 1, top, size - 2, my + size - top - 1, Color{36, 98, 138, 175});
        }
    }

    auto toMap = [&](Vector3 wp) -> Vector2 {
        float dx = (wp.x - pp.x) * scale;
        float dz = (wp.z - pp.z) * scale;
        return {
            std::clamp(cx + dx, static_cast<float>(mx + 4), static_cast<float>(mx + size - 4)),
            std::clamp(cy + dz, static_cast<float>(my + 4), static_cast<float>(my + size - 4))
        };
    };

    for (const auto& v : vehicles.GetVehicles()) {
        if (v.destroyed) continue;
        Vector2 mp = toMap(v.pos);
        DrawRectangle(static_cast<int>(mp.x) - 2, static_cast<int>(mp.y) - 2, 5, 5, Color{240, 210, 90, 230});
    }

    for (const auto& b : bots.GetBots()) {
        if (!b.alive) continue;
        Vector2 mp = toMap(b.pos);
        Color c = (b.team == lf::gameplay::Team::Ally) ? Color{80, 185, 255, 240} : Color{245, 75, 65, 240};
        DrawCircle(static_cast<int>(mp.x), static_cast<int>(mp.y), 3.0f, c);
    }

    if (bots.GetMode() == lf::gameplay::GameMode::Capture12) {
        Vector2 cp = toMap(bots.GetCapturePoint());
        DrawCircleLines(static_cast<int>(cp.x), static_cast<int>(cp.y), 7.0f, YELLOW);
    }

    if (vehicles.IsInDrone()) {
        Vector2 dp = toMap(vehicles.GetDrone().pos);
        DrawCircle(static_cast<int>(dp.x), static_cast<int>(dp.y), 3.5f, Color{95, 225, 255, 255});
        if (vehicles.GetDrone().lastMarker.active) {
            Vector2 mk = toMap(vehicles.GetDrone().lastMarker.pos);
            DrawCircleLines(static_cast<int>(mk.x), static_cast<int>(mk.y), 5.0f, Color{95, 225, 255, 255});
        }
    }

    float yaw = player.GetYaw();
    Vector2 tip{cx + std::sin(yaw) * 7.0f, cy - std::cos(yaw) * 7.0f};
    DrawCircle(cx, cy, 3.5f, Color{90, 245, 130, 255});
    DrawLine(cx, cy, static_cast<int>(tip.x), static_cast<int>(tip.y), WHITE);

    DrawText(terrain.GetCurrentMapInfo().displayName, mx + 6, my + size - 15, 11, Color{245, 200, 90, 230});
}

} // namespace

void DrawHud(const lf::world::Terrain& terrain,
             const lf::gameplay::Player& player,
             const lf::gameplay::WeaponSystem& weapons,
             const lf::gameplay::BotSystem& bots,
             const lf::gameplay::VehicleSystem& vehicles,
             const lf::core::GameConfig& cfg,
             int renderedBoxes,
             int culledBoxes,
             bool showScoreboard) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    int cx = w / 2;
    int cy = h / 2;

    if (player.GetDamageFlash() > 0.01f) {
        auto a = static_cast<unsigned char>(std::min(140.0f, player.GetDamageFlash() * 140.0f));
        DrawRectangle(0, 0, w, h, Color{195, 25, 20, a});
    }

    // Observation / Recon Drone video feed overlay (non-weaponized)
    if (vehicles.IsInDrone()) {
        const auto& dr = vehicles.GetDrone();
        for (int y = 0; y < h; y += 6) {
            DrawRectangle(0, y, w, 1, Color{0, 0, 0, 38});
        }
        if (dr.interference > 0.02f) {
            int dots = static_cast<int>(dr.interference * 260.0f);
            for (int i = 0; i < dots; ++i) {
                int sx = GetRandomValue(0, w - 8);
                int sy = GetRandomValue(0, h - 2);
                DrawRectangle(sx, sy, GetRandomValue(3, 14), 2, Color{230, 238, 240, 105});
            }
            if (dr.interference > 0.45f) {
                int barY = GetRandomValue(0, h - 18);
                DrawRectangle(0, barY, w, GetRandomValue(4, 14), Color{220, 230, 235, 36});
            }
        }
        Color hudCol = (dr.rssi < 35.0f) ? Color{255, 110, 80, 230} : Color{110, 235, 255, 225};
        DrawLine(cx - 32, cy, cx - 10, cy, hudCol);
        DrawLine(cx + 10, cy, cx + 32, cy, hudCol);
        DrawLine(cx, cy - 22, cx, cy - 7, hudCol);
        DrawLine(cx, cy + 7, cx, cy + 22, hudCol);
        int pitchOff = static_cast<int>(dr.pitch * 45.0f);
        DrawLine(cx - 70, cy + pitchOff, cx - 44, cy + pitchOff, Color{220, 240, 245, 150});
        DrawLine(cx + 44, cy + pitchOff, cx + 70, cy + pitchOff, Color{220, 240, 245, 150});

        const char* camLabel = (dr.camMode == lf::gameplay::DroneCamMode::FpvNose) ? "FPV WIDE"
                             : (dr.camMode == lf::gameplay::DroneCamMode::GimbalZoom ? "GIMBAL ZOOM" : "CHASE 3P");
        float groundH = terrain.GetHeightAt(dr.pos.x, dr.pos.z);
        float altAgl = std::max(0.0f, dr.pos.y - groundH);
        float spdMs = std::sqrt(dr.vel.x * dr.vel.x + dr.vel.y * dr.vel.y + dr.vel.z * dr.vel.z);

        DrawRectangle(cx - 175, 58, 350, 26, Color{10, 16, 20, 195});
        DrawRectangleLines(cx - 175, 58, 350, 26, hudCol);
        DrawText(TextFormat("RECON CAM [%s]  FOV %.0f", camLabel, dr.zoomFov), cx - 155, 64, 13, hudCol);

        DrawText(TextFormat("ALT %.1fm | SPD %.1f m/s | DIST %.0fm", altAgl, spdMs, dr.distFromOperator),
                 cx - 150, cy + 56, 14, Color{240, 245, 250, 235});
        DrawText(TextFormat("BAT %.0f%%   RSSI %.0f%%%s", dr.battery, dr.rssi,
                            dr.battery < 20.0f ? "  [LOW BAT]" : (dr.rssi < 30.0f ? "  [WEAK SIG]" : "")),
                 cx - 115, cy + 76, 14, (dr.battery < 20.0f || dr.rssi < 30.0f) ? Color{255, 95, 75, 245} : Color{255, 224, 96, 240});
        if (dr.lastMarker.active) {
            DrawText("MARKER PINGED", cx - 58, cy - 52, 14, Color{85, 240, 255, 245});
        }
    }

    // Interior cabin / armored viewport overlay when driving in InteriorCab camera
    if (vehicles.IsInVehicle() && vehicles.GetVehicleCamMode() == lf::gameplay::VehicleCamMode::InteriorCab) {
        DrawRectangle(0, 0, w, static_cast<int>(h * 0.14f), Color{16, 18, 16, 215});
        DrawRectangle(0, static_cast<int>(h * 0.80f), w, static_cast<int>(h * 0.20f), Color{18, 20, 18, 230});
        DrawRectangle(0, 0, static_cast<int>(w * 0.06f), h, Color{16, 18, 16, 195});
        DrawRectangle(static_cast<int>(w * 0.94f), 0, static_cast<int>(w * 0.06f), h, Color{16, 18, 16, 195});
        DrawRectangleLines(static_cast<int>(w * 0.06f), static_cast<int>(h * 0.14f),
                           static_cast<int>(w * 0.88f), static_cast<int>(h * 0.66f), Color{90, 96, 86, 190});
    }

    // Nearby vehicle interaction prompt on foot
    if (!vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
        int nearIdx = vehicles.GetNearbyVehicleIndex(player);
        if (nearIdx >= 0) {
            const auto& nv = vehicles.GetVehicles()[nearIdx];
            DrawRectangle(cx - 145, cy + 88, 290, 32, Color{10, 16, 18, 215});
            DrawRectangleLines(cx - 145, cy + 88, 290, 32, Color{245, 198, 86, 220});
            DrawText(TextFormat("[E] Сісти: %s (%d/%zu)", nv.name, nv.occupiedCount(), nv.seats.size()),
                     cx - 128, cy + 96, 15, Color{255, 214, 98, 255});
        }
    }

    if (cfg.showMinimap) {
        DrawMinimap(terrain, player, bots, vehicles);
    }

    // Top-center match score pill
    int pillW = 310;
    int pillX = cx - pillW / 2;
    DrawRectangle(pillX, 12, pillW, 38, Color{10, 16, 18, 205});
    DrawRectangleLines(pillX, 12, pillW, 38, Color{205, 170, 76, 190});
    DrawText(TextFormat("ALLY %d", bots.GetAllyScore()), pillX + 16, 22, 16, Color{95, 195, 255, 255});
    DrawText(TextFormat("%s", bots.GetModeName()), pillX + 114, 24, 13, LIGHTGRAY);
    DrawText(TextFormat("ENEMY %d", bots.GetEnemyScore()), pillX + 210, 22, 16, Color{250, 95, 80, 255});

    // Top-right Score, Credits, FPS & optional LOD Telemetry
    int rx = w - 210;
    DrawRectangle(rx, 12, 194, 54, Color{10, 16, 18, 205});
    DrawRectangleLines(rx, 12, 194, 54, Color{120, 140, 142, 165});
    DrawText(TextFormat("SCORE: %d", weapons.GetScore()), rx + 10, 18, 15, Color{245, 200, 86, 255});
    DrawText(TextFormat("CREDITS: $%d", player.GetCredits()), rx + 10, 38, 15, Color{90, 230, 128, 255});

    int topRightY = 74;
    if (cfg.showFps) {
        int fps = GetFPS();
        Color fc = fps >= 55 ? Color{90, 240, 120, 255} : (fps >= 30 ? YELLOW : RED);
        DrawText(TextFormat("%d FPS", fps), w - 82, topRightY, 15, fc);
        topRightY += 18;
    }
    if (cfg.showTelemetry) {
        const auto& mi = terrain.GetCurrentMapInfo();
        DrawText(TextFormat("Drawn: %d  Culled: %d", renderedBoxes, culledBoxes), w - 186, topRightY, 12, SKYBLUE);
        topRightY += 15;
        DrawText(TextFormat("LOD Budget: %dK/%dK/%dK", mi.buildingDetailBudget / 1000, mi.vehicleDetailBudget / 1000, mi.worldDetailBudget / 1000),
                 w - 210, topRightY, 11, LIGHTGRAY);
        topRightY += 16;
    }

    if (cfg.showKillfeed) {
        for (const auto& kf : weapons.GetKillFeed()) {
            int tw = MeasureText(kf.text.c_str(), 13);
            DrawRectangle(w - tw - 26, topRightY, tw + 14, 20, Color{10, 16, 18, 175});
            Color tc = kf.headshot ? Color{255, 205, 80, 255} : (kf.explosive ? Color{255, 130, 60, 255} : RAYWHITE);
            DrawText(kf.text.c_str(), w - tw - 19, topRightY + 3, 13, tc);
            topRightY += 23;
        }
    }

    // Crosshair & hitmarker on foot
    if (!vehicles.IsInDrone() && !vehicles.IsInVehicle()) {
        DrawCrosshair(cx, cy, cfg.crosshairStyle, GetCrosshairColor(cfg.crosshairColor),
                      player.IsSprinting() ? 10.0f : 0.0f, player.IsAiming());
        const auto& hf = weapons.GetHitFeedback();
        if (hf.timer > 0.0f) {
            Color hc = hf.killed ? Color{255, 72, 62, 255} : (hf.headshot ? Color{255, 210, 75, 255} : WHITE);
            DrawLine(cx - 10, cy - 10, cx - 4, cy - 4, hc);
            DrawLine(cx + 10, cy - 10, cx + 4, cy - 4, hc);
            DrawLine(cx - 10, cy + 10, cx - 4, cy + 4, hc);
            DrawLine(cx + 10, cy + 10, cx + 4, cy + 4, hc);
            if (cfg.showDamageNumbers) {
                if (hf.killed && hf.lastPoints > 0) {
                    DrawText(TextFormat("+%d%s", hf.lastPoints, hf.headshot ? " HEADSHOT!" : " KILL"),
                             cx + 16, cy - 26, 16, hc);
                } else {
                    DrawText(TextFormat("%.0f", hf.lastDamage), cx + 14, cy - 14, 14, hc);
                }
            }
        }
    }

    // Bottom-left Health / Stamina / Medical
    int hx = 16;
    int hy = h - 78;
    DrawRectangle(hx, hy, 240, 62, Color{10, 16, 18, 215});
    DrawRectangleLines(hx, hy, 240, 62, Color{120, 140, 142, 175});
    float hpFrac = std::clamp(player.GetHealth() / player.GetMaxHealth(), 0.0f, 1.0f);
    float stFrac = std::clamp(player.GetStamina() / player.GetMaxStamina(), 0.0f, 1.0f);
    DrawRectangle(hx + 10, hy + 10, 220, 14, Color{40, 44, 46, 230});
    DrawRectangle(hx + 10, hy + 10, static_cast<int>(220 * hpFrac), 14, hpFrac > 0.35f ? Color{86, 214, 128, 255} : Color{235, 72, 62, 255});
    DrawText(TextFormat("HP %.0f", player.GetHealth()), hx + 16, hy + 11, 12, WHITE);

    DrawRectangle(hx + 10, hy + 28, 220, 9, Color{40, 44, 46, 230});
    DrawRectangle(hx + 10, hy + 28, static_cast<int>(220 * stFrac), 9, Color{88, 198, 232, 255});

    DrawText(TextFormat("Bandages[H]:%d  Morphine[J]:%d", player.GetBandages(), player.GetMorphine()),
             hx + 10, hy + 42, 11, player.IsBleeding() ? Color{255, 90, 80, 255} : LIGHTGRAY);

    // Bottom-right Weapon / Vehicle Cockpit / Observation Drone info
    int wx = w - 280;
    int wy = h - 86;
    DrawRectangle(wx, wy, 264, 70, Color{10, 16, 18, 215});
    DrawRectangleLines(wx, wy, 264, 70, Color{205, 170, 76, 185});

    if (vehicles.IsInDrone()) {
        const auto& dr = vehicles.GetDrone();
        DrawText("RECON DRONE (OBS)", wx + 12, wy + 8, 15, Color{95, 225, 255, 255});
        DrawText(TextFormat("BAT %.0f%%  RSSI %.0f%%", dr.battery, dr.rssi), wx + 12, wy + 30, 14, RAYWHITE);
        DrawText("LMB:Ping V:Cam Q/Z:Zoom G:Exit", wx + 12, wy + 51, 11, LIGHTGRAY);
    } else if (const auto* v = vehicles.GetActiveVehicle()) {
        int vPanelY = wy - 54;
        DrawRectangle(wx, vPanelY, 264, 124, Color{10, 16, 18, 225});
        DrawRectangleLines(wx, vPanelY, 264, 124, Color{205, 170, 76, 195});

        const char* camTxt = (vehicles.GetVehicleCamMode() == lf::gameplay::VehicleCamMode::External3P) ? "EXT"
                           : (vehicles.GetVehicleCamMode() == lf::gameplay::VehicleCamMode::InteriorCab ? "CAB" : "TURRET");
        const char* gearTxt = (v->gear < 0) ? "R" : (v->gear == 0 ? "N" : TextFormat("%d", v->gear));
        float kmh = std::fabs(v->speed) * 3.6f;

        DrawText(TextFormat("%s  [%s]", v->name, camTxt), wx + 12, vPanelY + 8, 16, Color{255, 198, 86, 255});
        DrawText(TextFormat("%.0f km/h  |  G:%s  |  %s", kmh, gearTxt, vehicles.GetSurfaceName(v->surface)),
                 wx + 12, vPanelY + 30, 13, RAYWHITE);

        DrawRectangle(wx + 12, vPanelY + 49, 150, 7, Color{38, 42, 44, 230});
        DrawRectangle(wx + 12, vPanelY + 49, static_cast<int>(150 * std::clamp(v->rpm, 0.0f, 1.0f)), 7,
                      v->rpm > 0.85f ? RED : Color{90, 225, 130, 255});
        DrawText(v->lightsOn ? "LGT" : "---", wx + 170, vPanelY + 46, 11, v->lightsOn ? YELLOW : DARKGRAY);
        DrawText(v->braking ? "BRK" : "---", wx + 198, vPanelY + 46, 11, v->braking ? RED : DARKGRAY);
        const char* sigTxt = (v->turnSignal < 0) ? "<" : (v->turnSignal > 0 ? ">" : "-");
        DrawText(sigTxt, wx + 236, vPanelY + 46, 13, (v->turnSignal != 0 && v->signalBlinkOn) ? Color{255, 175, 28, 255} : DARKGRAY);

        float vhp = std::clamp(v->hp / std::max(1.0f, v->maxHp), 0.0f, 1.0f);
        DrawRectangle(wx + 12, vPanelY + 62, 240, 8, Color{38, 42, 44, 230});
        DrawRectangle(wx + 12, vPanelY + 62, static_cast<int>(240 * vhp), 8, vhp > 0.4f ? Color{86, 214, 128, 255} : RED);

        int seatIdx = vehicles.GetActiveSeatIndex();
        const char* myRole = (seatIdx >= 0 && seatIdx < static_cast<int>(v->seats.size())) ? v->seats[seatIdx].role : "?";
        DrawText(TextFormat("Місце %d/%zu: %s (%d зайнято)", seatIdx + 1, v->seats.size(), myRole, v->occupiedCount()),
                 wx + 12, vPanelY + 76, 12, SKYBLUE);
        DrawText("V:Cam  C:Seat  L:Lights  Q/Z:Sig", wx + 12, vPanelY + 93, 11, LIGHTGRAY);
        DrawText("SPACE:Brake  E:Exit  WASD:Drive", wx + 12, vPanelY + 107, 11, LIGHTGRAY);
    } else {
        const auto& slot = weapons.GetCurrentSlot();
        const char* modeTxt = (slot.mode == lf::gameplay::FireMode::Auto) ? "AUTO"
                            : (slot.mode == lf::gameplay::FireMode::Burst ? "BURST" : "SEMI");
        DrawText(TextFormat("[%s] %s", lf::gameplay::GetCategoryShortName(slot.def->category), slot.def->name),
                 wx + 12, wy + 8, 16, Color{255, 204, 88, 255});
        DrawText(TextFormat("%d / %d", slot.ammoInMag, slot.ammoReserve), wx + 12, wy + 29, 22, RAYWHITE);
        DrawText(TextFormat("%s | %.0fm", modeTxt, slot.zeroRange), wx + 148, wy + 34, 13, SKYBLUE);

        if (slot.jammed) DrawText("JAMMED! Press R", wx + 12, wy + 52, 12, RED);
        else if (weapons.IsReloading()) DrawText(TextFormat("RELOADING %.0f%%", weapons.GetReloadProgress() * 100.0f), wx + 12, wy + 52, 12, YELLOW);
        else DrawText(TextFormat("B:Shop  I:Inv  X:Mode  [/]:Zero"), wx + 12, wy + 52, 11, LIGHTGRAY);
    }

    // Customizable Android touch controls overlay
#if defined(PLATFORM_ANDROID)
    const bool drawTouch = true;
#else
    const bool drawTouch = cfg.touchEditMode;
#endif
    if (drawTouch) {
        float sc = std::clamp(cfg.touchScale, 0.6f, 1.5f);
        int jx = static_cast<int>(w * cfg.touchJoyX);
        int jy = static_cast<int>(h * cfg.touchJoyY);
        int jr = static_cast<int>(54 * sc);
        DrawCircle(jx, jy, static_cast<float>(jr), Color{18, 24, 28, 130});
        DrawCircleLines(jx, jy, static_cast<float>(jr), Color{225, 190, 95, 200});
        DrawCircle(jx, jy, static_cast<float>(jr / 3), Color{225, 190, 95, 175});

        int ex = static_cast<int>(w * cfg.touchBtnEnterX);
        int ey = static_cast<int>(h * cfg.touchBtnEnterY);
        int br = static_cast<int>(28 * sc);
        DrawCircle(ex, ey, static_cast<float>(br), Color{22, 34, 26, 175});
        DrawCircleLines(ex, ey, static_cast<float>(br), Color{90, 235, 130, 220});
        DrawText(vehicles.IsInVehicle() ? "EXIT" : "CAR", ex - 16, ey - 6, 11, WHITE);

        int dx = static_cast<int>(w * cfg.touchBtnDroneX);
        int dy = static_cast<int>(h * cfg.touchBtnDroneY);
        DrawCircle(dx, dy, static_cast<float>(br), Color{18, 28, 38, 175});
        DrawCircleLines(dx, dy, static_cast<float>(br), Color{95, 225, 255, 220});
        DrawText(vehicles.IsInDrone() ? "RET" : "UAV", dx - 13, dy - 6, 11, WHITE);

        if (cfg.touchEditMode) {
            DrawText("TOUCH LAYOUT PREVIEW (configurable in config.json)", cx - 180, 56, 13, YELLOW);
        }
    }

    // Scoreboard overlay (hold P)
    if (showScoreboard) {
        int sw = 440, sh = 240;
        int sx = cx - sw / 2, sy = cy - sh / 2;
        DrawRectangle(sx, sy, sw, sh, Color{10, 14, 16, 235});
        DrawRectangleLines(sx, sy, sw, sh, Color{245, 198, 86, 220});
        DrawText("MATCH SCOREBOARD", sx + 18, sy + 16, 20, Color{245, 198, 86, 255});
        DrawText(TextFormat("Map: %s   |   Mode: %s", terrain.GetCurrentMapInfo().displayName, bots.GetModeName()), sx + 18, sy + 46, 14, SKYBLUE);
        DrawText(TextFormat("Kills: %d    Deaths: %d    Hits: %d", weapons.GetKills(), player.GetDeaths(), weapons.GetHits()), sx + 18, sy + 82, 16, RAYWHITE);
        DrawText(TextFormat("Score: %d    Streak: %d    Best: %d", weapons.GetScore(), weapons.GetStreak(), weapons.GetBestStreak()), sx + 18, sy + 112, 16, Color{90, 230, 128, 255});
        DrawText(TextFormat("Allies Alive: %d    Enemies Alive: %d", bots.GetAlliesAlive(), bots.GetEnemiesAlive()), sx + 18, sy + 148, 15, LIGHTGRAY);
        DrawText(TextFormat("Credits: $%d    Wave: %d", player.GetCredits(), bots.GetWave()), sx + 18, sy + 178, 15, LIGHTGRAY);
    }
}

} // namespace lf::ui
