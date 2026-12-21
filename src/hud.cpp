#include "touch.hpp"
#include "ui_font.hpp"
#include "hud.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "raylib.h"
#include "raymath.h"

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

static bool sWaypointActive = false;
static Vector2 sWaypointXZ{0.0f, 0.0f};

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
    float mpPulse = 4.0f + std::fmod(static_cast<float>(GetTime()) * 14.0f, 12.0f);
    DrawCircleLines(cx, cy, mpPulse, Color{90, 245, 130, static_cast<unsigned char>((1.0f - (mpPulse - 4.0f) / 12.0f) * 165.0f)});
    DrawCircle(cx, cy, 3.5f, Color{90, 245, 130, 255});
    DrawLine(cx, cy, static_cast<int>(tip.x), static_cast<int>(tip.y), WHITE);

    // Draw nearby village/district labels directly on the minimap
    int labelsShown = 0;
    for (const auto& lm : terrain.GetLandmarks()) {
        if (labelsShown >= 3) break;
        float dx = (lm.pos.x - pp.x) * scale;
        float dz = (lm.pos.z - pp.z) * scale;
        if (std::fabs(dx) > size * 0.44f || std::fabs(dz) > size * 0.44f) continue;
        std::string shortName = lm.name;
        auto bpos = shortName.find(" [");
        if (bpos != std::string::npos) shortName = shortName.substr(0, bpos);
        if (shortName.size() > 14) shortName = shortName.substr(0, 14) + ".";
        int lx = cx + static_cast<int>(dx);
        int ly = cy + static_cast<int>(dz);
        DrawCircle(lx, ly, 2.2f, lm.photoReferenced ? Color{255, 210, 90, 240} : Color{180, 225, 240, 220});
        lf::ui::DrawTextU(shortName.c_str(), lx + 4, ly - 5, 9, Color{232, 236, 228, 225});
        labelsShown++;
    }

    if (sWaypointActive) {
        Vector2 wp = toMap({sWaypointXZ.x, 0.0f, sWaypointXZ.y});
        DrawCircleLines(static_cast<int>(wp.x), static_cast<int>(wp.y), 5.0f, Color{255, 184, 52, 245});
        DrawCircle(static_cast<int>(wp.x), static_cast<int>(wp.y), 2.5f, Color{255, 224, 96, 255});
    }
    lf::ui::DrawTextU(terrain.GetCurrentMapInfo().displayName, mx + 6, my + size - 15, 11, Color{245, 200, 90, 230});
    lf::ui::DrawTextU("[K] MAP", mx + size - 48, my + size - 14, 9, Color{180, 210, 220, 215});
}

void DrawFullTacticalMap(const lf::world::Terrain& terrain,
                         const lf::gameplay::Player& player,
                         const lf::gameplay::BotSystem& bots,
                         const lf::gameplay::VehicleSystem& vehicles) {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, Color{4, 8, 10, 196});

    int pw = static_cast<int>(sw * 0.86f);
    int ph = static_cast<int>(sh * 0.84f);
    int px = (sw - pw) / 2;
    int py = (sh - ph) / 2;

    DrawRectangle(px, py, pw, ph, Color{14, 20, 22, 246});
    DrawRectangleLines(px, py, pw, ph, Color{205, 170, 76, 235});

    // Header bar
    DrawRectangle(px, py, pw, 36, Color{20, 28, 30, 255});
    const auto& info = terrain.GetCurrentMapInfo();
    lf::ui::DrawTextU(TextFormat("TACTICAL MAP  |  %s (%s)  |  %s", info.displayName, info.region, info.sizeLabel),
             px + 14, py + 10, 16, Color{245, 208, 96, 255});
    lf::ui::DrawTextU("[K] / [TAB] CLOSE", px + pw - 148, py + 11, 13, Color{200, 210, 215, 220});
    // Color-coded legend strip at bottom of tactical map window
    {
        int ly = py + ph - 24;
        int lx = px + 18;
        auto leg = [&](Color c, const char* txt) {
            DrawCircle(lx + 5, ly + 6, 4.0f, c);
            lf::ui::DrawTextU(txt, lx + 14, ly, 12, Color{215, 224, 228, 235});
            lx += lf::ui::MeasureTextU(txt, 12) + 32;
        };
        leg(Color{82, 190, 255, 255}, "Союзн.");
        leg(Color{250, 76, 68, 255}, "Вороги");
        leg(Color{248, 214, 88, 255}, "Техніка");
        leg(Color{62, 208, 108, 255}, "Магазини");
        leg(Color{242, 146, 44, 255}, "АЗС");
        leg(Color{235, 92, 92, 255}, "Лікарні / Установи");
        leg(Color{198, 126, 242, 255}, "Трамвай / Орієнтири");
    }

    int mx = px + 14;
    int my = py + 44;
    int mw = pw - 28;
    int mh = ph - 78;
    int mcx = mx + mw / 2;
    int mcy = my + mh / 2;

    // World span shown on tactical map (~1200 x 1100 m covering central city + all satellite villages)
    float spanX = 1220.0f;
    float spanZ = 1100.0f;
    float scaleX = static_cast<float>(mw) / spanX;
    float scaleZ = static_cast<float>(mh) / spanZ;
    float scale = std::min(scaleX, scaleZ);

    auto worldToMap = [&](float wx, float wz) -> Vector2 {
        return {
            std::clamp(mcx + wx * scale, static_cast<float>(mx + 6), static_cast<float>(mx + mw - 6)),
            std::clamp(mcy + wz * scale, static_cast<float>(my + 6), static_cast<float>(my + mh - 6))
        };
    };

    DrawRectangle(mx, my, mw, mh, Color{22, 30, 26, 255});

    // Coordinate grid (every 100 m)
    for (int g = -600; g <= 600; g += 100) {
        Vector2 p1 = worldToMap(static_cast<float>(g), -550.0f);
        Vector2 p2 = worldToMap(static_cast<float>(g),  550.0f);
        DrawLine(static_cast<int>(p1.x), static_cast<int>(p1.y), static_cast<int>(p2.x), static_cast<int>(p2.y),
                 Color{58, 72, 62, static_cast<unsigned char>((g == 0) ? 140 : 65)});
        if (g % 200 == 0) {
            lf::ui::DrawTextU(TextFormat("%+d", g), static_cast<int>(p1.x) + 2, my + 3, 9, Color{130, 150, 138, 160});
        }
    }
    for (int g = -500; g <= 500; g += 100) {
        Vector2 p1 = worldToMap(-610.0f, static_cast<float>(g));
        Vector2 p2 = worldToMap( 610.0f, static_cast<float>(g));
        DrawLine(static_cast<int>(p1.x), static_cast<int>(p1.y), static_cast<int>(p2.x), static_cast<int>(p2.y),
                 Color{58, 72, 62, static_cast<unsigned char>((g == 0) ? 140 : 65)});
    }

    // Water bodies (river / sea / lakes)
    if (terrain.GetMapId() == "bakhmut") {
        Vector2 rTop = worldToMap(48.0f, -520.0f);
        Vector2 rBot = worldToMap(48.0f,  520.0f);
        DrawLineEx(rTop, rBot, std::max(4.0f, 28.0f * scale), Color{42, 102, 138, 220});
    } else if (terrain.GetMapId() == "mariupol") {
        Vector2 seaL = worldToMap(-610.0f, 218.0f);
        int topY = static_cast<int>(seaL.y);
        DrawRectangle(mx + 1, topY, mw - 2, std::max(0, my + mh - topY - 1), Color{34, 96, 138, 215});
        lf::ui::DrawTextU("AZOV SEA", mcx - 32, std::min(my + mh - 20, topY + 14), 12, Color{180, 220, 245, 220});
    }
    for (const auto& lk : terrain.GetLakes()) {
        Vector2 lp = worldToMap(lk.x, lk.z);
        DrawEllipse(static_cast<int>(lp.x), static_cast<int>(lp.y),
                    std::max(4.0f, lk.radiusX * scale), std::max(4.0f, lk.radiusZ * scale), Color{44, 112, 148, 210});
    }

    // Major highway corridors + secondary city streets + dashed centerline
    DrawLineEx(worldToMap(-600.0f, 0.0f), worldToMap(600.0f, 0.0f), 4.0f, Color{118, 114, 102, 215});
    DrawLineEx(worldToMap(-15.0f, -540.0f), worldToMap(-15.0f, 540.0f), 4.0f, Color{118, 114, 102, 215});
    DrawLineEx(worldToMap(-320.0f, -120.0f), worldToMap(320.0f, -120.0f), 2.0f, Color{88, 86, 78, 175});
    DrawLineEx(worldToMap(-320.0f, 120.0f), worldToMap(320.0f, 120.0f), 2.0f, Color{88, 86, 78, 175});
    DrawLineEx(worldToMap(-160.0f, -320.0f), worldToMap(-160.0f, 320.0f), 2.0f, Color{88, 86, 78, 175});
    DrawLineEx(worldToMap(160.0f, -320.0f), worldToMap(160.0f, 320.0f), 2.0f, Color{88, 86, 78, 175});
    // Compass rose (N / Пн) top-right inside map
    {
        int crx = mx + mw - 38, cry = my + 38;
        DrawCircle(crx, cry, 22.0f, Color{12, 18, 22, 210});
        DrawCircleLines(crx, cry, 22.0f, Color{205, 170, 76, 200});
        DrawTriangle({static_cast<float>(crx), static_cast<float>(cry - 16)},
                     {static_cast<float>(crx - 5), static_cast<float>(cry)},
                     {static_cast<float>(crx + 5), static_cast<float>(cry)}, Color{240, 82, 72, 240});
        lf::ui::DrawTextU("N", crx - 4, cry - 30, 11, Color{245, 208, 96, 255});
    }
    // Scale bar bottom-left inside map
    {
        int sbX = mx + 18, sbY = my + mh - 24;
        int sbLen = std::max(40, static_cast<int>(200.0f * scale));
        DrawRectangle(sbX - 4, sbY - 14, sbLen + 28, 22, Color{12, 18, 22, 195});
        DrawLine(sbX, sbY, sbX + sbLen, sbY, Color{245, 208, 96, 240});
        DrawLine(sbX, sbY - 5, sbX, sbY + 4, Color{245, 208, 96, 240});
        DrawLine(sbX + sbLen / 2, sbY - 3, sbX + sbLen / 2, sbY + 3, Color{245, 208, 96, 240});
        DrawLine(sbX + sbLen, sbY - 5, sbX + sbLen, sbY + 4, Color{245, 208, 96, 240});
        lf::ui::DrawTextU("0", sbX - 2, sbY - 13, 9, RAYWHITE);
        lf::ui::DrawTextU("200m", sbX + sbLen - 16, sbY - 13, 9, Color{245, 208, 96, 240});
    }

    // Building footprint dots for recognizable city center & villages
    for (const auto& box : terrain.GetBoxes()) {
        if (box.destroyed || box.decor || !box.structural || box.isFoliage) continue;
        if (box.size.x < 4.5f && box.size.z < 4.5f) continue;
        Vector2 bp = worldToMap(box.center.x, box.center.z);
        int bw = std::max(2, static_cast<int>(box.size.x * scale));
        int bh = std::max(2, static_cast<int>(box.size.z * scale));
        Color bc = box.isRoof ? Color{122, 112, 98, 200} : Color{148, 144, 134, 190};
        DrawRectangle(static_cast<int>(bp.x) - bw / 2, static_cast<int>(bp.y) - bh / 2, bw, bh, bc);
    }

    // Vehicles
    for (const auto& v : vehicles.GetVehicles()) {
        if (v.destroyed) continue;
        Vector2 vp = worldToMap(v.pos.x, v.pos.z);
        DrawRectangle(static_cast<int>(vp.x) - 3, static_cast<int>(vp.y) - 3, 6, 6, Color{248, 214, 88, 240});
    }

    // Bots (allies blue, enemies red)
    for (const auto& b : bots.GetBots()) {
        if (!b.alive) continue;
        Vector2 bp = worldToMap(b.pos.x, b.pos.z);
        DrawCircle(static_cast<int>(bp.x), static_cast<int>(bp.y), 3.6f,
                   (b.team == lf::gameplay::Team::Ally) ? Color{82, 190, 255, 245} : Color{250, 76, 68, 245});
    }

    // Capture point
    if (bots.GetMode() == lf::gameplay::GameMode::Capture12) {
        Vector2 cp = worldToMap(bots.GetCapturePoint().x, bots.GetCapturePoint().z);
        DrawCircleLines(static_cast<int>(cp.x), static_cast<int>(cp.y), 12.0f, YELLOW);
        lf::ui::DrawTextU("OBJ", static_cast<int>(cp.x) - 10, static_cast<int>(cp.y) - 22, 10, YELLOW);
    }

    // ALL villages, city districts, streets & photo-ref landmarks
    for (const auto& lm : terrain.GetLandmarks()) {
        Vector2 lp = worldToMap(lm.pos.x, lm.pos.z);
        std::string label = lm.name;
        auto bpos = label.find(" [");
        if (bpos != std::string::npos) label = label.substr(0, bpos);
        bool isVillage = (lm.name.find("1:1-SCALE") != std::string::npos && !lm.photoReferenced) ||
                         (std::hypot(lm.pos.x, lm.pos.z) > 260.0f);
        Color dotCol = lm.photoReferenced ? Color{255, 212, 78, 255}
                     : (isVillage ? Color{96, 224, 192, 255} : Color{226, 232, 228, 235});
        int fontSize = (lm.photoReferenced || isVillage) ? 12 : 10;
        DrawCircle(static_cast<int>(lp.x), static_cast<int>(lp.y), lm.photoReferenced ? 4.5f : 3.5f, dotCol);
        int tw = lf::ui::MeasureTextU(label.c_str(), fontSize);
        int tx = std::clamp(static_cast<int>(lp.x) - tw / 2, mx + 4, mx + mw - tw - 4);
        int ty = std::clamp(static_cast<int>(lp.y) - 16, my + 4, my + mh - fontSize - 4);
        DrawRectangle(tx - 3, ty - 1, tw + 6, fontSize + 2, Color{10, 14, 16, 185});
        lf::ui::DrawTextU(label.c_str(), tx, ty, fontSize, dotCol);
    }

    // Player marker with directional arrow
    Vector3 pp = player.GetPosition();
    Vector2 mp = worldToMap(pp.x, pp.z);
    float yaw = player.GetYaw();
    Vector2 tip{mp.x + std::sin(yaw) * 14.0f, mp.y - std::cos(yaw) * 14.0f};
    DrawCircle(static_cast<int>(mp.x), static_cast<int>(mp.y), 5.5f, Color{92, 250, 134, 255});
    DrawLineEx(mp, tip, 2.5f, WHITE);

    // Interactive left-click waypoint ping on tactical map (right-click clears)
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 mpos = GetMousePosition();
        if (mpos.x >= mx && mpos.x <= mx + mw && mpos.y >= my && mpos.y <= my + mh) {
            sWaypointXZ = {(mpos.x - mcx) / scale, (mpos.y - mcy) / scale};
            sWaypointActive = true;
        }
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        sWaypointActive = false;
    }
    if (sWaypointActive) {
        Vector2 wp = worldToMap(sWaypointXZ.x, sWaypointXZ.y);
        float distWp = std::hypot(sWaypointXZ.x - player.GetPosition().x, sWaypointXZ.y - player.GetPosition().z);
        DrawCircleLines(static_cast<int>(wp.x), static_cast<int>(wp.y), 10.0f, Color{255, 186, 52, 245});
        DrawCircle(static_cast<int>(wp.x), static_cast<int>(wp.y), 3.8f, Color{255, 224, 96, 255});
        lf::ui::DrawTextU(TextFormat("PING (%dm)", static_cast<int>(distWp)), static_cast<int>(wp.x) + 12, static_cast<int>(wp.y) - 6, 11, Color{255, 214, 88, 255});
    }

    // Compass rose
    lf::ui::DrawTextU("N", mx + mw - 22, my + 10, 14, Color{245, 208, 96, 235});
    lf::ui::DrawTextU("S", mx + mw - 22, my + mh - 24, 14, Color{180, 190, 185, 190});
    lf::ui::DrawTextU("W", mx + 10, mcy - 7, 14, Color{180, 190, 185, 190});
    lf::ui::DrawTextU("E", mx + mw - 22, mcy - 7, 14, Color{180, 190, 185, 190});

    // Footer legend
    int fy = py + ph - 26;
    DrawCircle(mx + 10, fy + 8, 4.0f, Color{92, 250, 134, 255});   lf::ui::DrawTextU("You", mx + 19, fy + 2, 12, WHITE);
    DrawCircle(mx + 62, fy + 8, 4.0f, Color{82, 190, 255, 255});   lf::ui::DrawTextU("Ally", mx + 71, fy + 2, 12, Color{175, 220, 255, 255});
    DrawCircle(mx + 118, fy + 8, 4.0f, Color{250, 76, 68, 255});   lf::ui::DrawTextU("Enemy", mx + 127, fy + 2, 12, Color{255, 175, 170, 255});
    DrawCircle(mx + 188, fy + 8, 4.0f, Color{255, 212, 78, 255});  lf::ui::DrawTextU("Landmark / Square", mx + 197, fy + 2, 12, Color{255, 228, 145, 255});
    DrawCircle(mx + 332, fy + 8, 4.0f, Color{96, 224, 192, 255});  lf::ui::DrawTextU("Village (Selo)", mx + 341, fy + 2, 12, Color{168, 240, 220, 255});
    DrawRectangle(mx + 448, fy + 4, 8, 8, Color{248, 214, 88, 255}); lf::ui::DrawTextU("Vehicle", mx + 462, fy + 2, 12, Color{248, 232, 160, 255});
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

    // Dynamic speed lines when sprinting or driving fast (> 60 km/h)
    bool highSpeed = player.IsSprinting() || (vehicles.IsInVehicle() && std::fabs(vehicles.GetActiveVehicle()->speed) > 16.5f);
    if (highSpeed && !vehicles.IsInDrone()) {
        for (int i = 0; i < 6; ++i) {
            int ly = GetRandomValue(40, h - 40);
            int len = GetRandomValue(35, 85);
            DrawLine(0, ly, len, ly, Color{255, 255, 255, 34});
            DrawLine(w - len, ly, w, ly, Color{255, 255, 255, 34});
        }
    }

    if (player.GetDamageFlash() > 0.01f) {
        float df = player.GetDamageFlash();
        auto a = static_cast<unsigned char>(std::min(140.0f, df * 140.0f));
        DrawRectangle(0, 0, w, h, Color{195, 25, 20, a});
        // Expanding radial hit-impact shockwave ring from screen center
        float ringR = (1.0f - std::clamp(df, 0.0f, 1.0f)) * std::min(w, h) * 0.46f + 42.0f;
        DrawCircleLines(cx, cy, ringR, Color{255, 86, 68, static_cast<unsigned char>(std::clamp(df * 210.0f, 0.0f, 210.0f))});
        DrawCircleLines(cx, cy, ringR + 6.0f, Color{255, 160, 120, static_cast<unsigned char>(std::clamp(df * 130.0f, 0.0f, 130.0f))});
    }

    // Pulsing low-health edge vignette when HP < 40
    if (player.GetHealth() > 0.0f && player.GetHealth() < 40.0f) {
        float lowT = 1.0f - (player.GetHealth() / 40.0f);
        float pulse = 0.65f + 0.35f * std::sin(static_cast<float>(GetTime()) * (4.5f + lowT * 4.0f));
        unsigned char va = static_cast<unsigned char>(std::clamp(lowT * pulse * 105.0f, 0.0f, 115.0f));
        int band = std::max(28, h / 12);
        DrawRectangle(0, 0, w, band, Color{165, 18, 18, va});
        DrawRectangle(0, h - band, w, band, Color{165, 18, 18, va});
        DrawRectangle(0, band, band, h - band * 2, Color{165, 18, 18, static_cast<unsigned char>(va * 0.78f)});
        DrawRectangle(w - band, band, band, h - band * 2, Color{165, 18, 18, static_cast<unsigned char>(va * 0.78f)});
    }

    // High-Quality Realistic ADS Optics (Sniper Mil-Dot Scope vs Holographic Sight)
    if (player.IsAiming() && !vehicles.IsInDrone() && !vehicles.IsInVehicle()) {
        const auto* curDef = weapons.GetCurrentSlot().def;
        bool isSniper = curDef && (curDef->category == lf::gameplay::WeaponCategory::Sniper);
        if (isSniper) {
            float rad = std::min(w, h) * 0.36f;
            // Thick darkened scope eye-cup surround
            int sideW = std::max(0, static_cast<int>(cx - rad));
            int topH = std::max(0, static_cast<int>(cy - rad));
            DrawRectangle(0, 0, sideW, h, Color{4, 6, 8, 228});
            DrawRectangle(w - sideW, 0, sideW, h, Color{4, 6, 8, 228});
            DrawRectangle(sideW, 0, w - sideW * 2, topH, Color{4, 6, 8, 228});
            DrawRectangle(sideW, h - topH, w - sideW * 2, topH, Color{4, 6, 8, 228});
            // Layered circular lens housing
            DrawCircleLines(cx, cy, rad, Color{18, 20, 22, 255});
            DrawCircleLines(cx, cy, rad + 2.0f, Color{42, 46, 50, 210});
            // Ultra-fine Mil-Dot crosshair + ballistic elevation holdover stadia ticks
            DrawLine(static_cast<int>(cx - rad), cy, cx - 10, cy, Color{12, 14, 16, 235});
            DrawLine(cx + 10, cy, static_cast<int>(cx + rad), cy, Color{12, 14, 16, 235});
            DrawLine(cx, static_cast<int>(cy - rad), cx, cy - 10, Color{12, 14, 16, 235});
            DrawLine(cx, cy + 10, cx, static_cast<int>(cy + rad), Color{12, 14, 16, 235});
            for (int t = 1; t <= 4; ++t) {
                int off = t * 24;
                int tw = (t % 2 == 0) ? 10 : 6;
                DrawLine(cx - tw, cy + off, cx + tw, cy + off, Color{18, 20, 22, 230});
                DrawLine(cx + off, cy - 4, cx + off, cy + 4, Color{18, 20, 22, 210});
                DrawLine(cx - off, cy - 4, cx - off, cy + 4, Color{18, 20, 22, 210});
            }
            lf::ui::DrawTextU("200", cx + 14, cy + 20, 9, Color{220, 226, 220, 175});
            lf::ui::DrawTextU("400", cx + 14, cy + 44, 9, Color{220, 226, 220, 175});
            lf::ui::DrawTextU("600", cx + 14, cy + 68, 9, Color{220, 226, 220, 175});
            // Illuminated red center dot
            DrawCircle(cx, cy, 2.5f, Color{255, 52, 48, 255});
        } else {
            // Subtle edge vignette + crisp EOTech-style holographic sight ring
            int vb = std::max(24, h / 14);
            DrawRectangle(0, 0, w, vb, Color{4, 6, 8, 96});
            DrawRectangle(0, h - vb, w, vb, Color{4, 6, 8, 96});
            DrawRectangle(0, vb, vb, h - vb * 2, Color{4, 6, 8, 76});
            DrawRectangle(w - vb, vb, vb, h - vb * 2, Color{4, 6, 8, 76});
            // Holo housing frame hint & illuminated circle-dot reticle
            DrawRectangleLines(cx - 58, cy - 40, 116, 80, Color{26, 30, 32, 130});
            DrawCircleLines(cx, cy, 17.0f, Color{84, 255, 126, 175});
            DrawLine(cx - 22, cy, cx - 14, cy, Color{84, 255, 126, 205});
            DrawLine(cx + 14, cy, cx + 22, cy, Color{84, 255, 126, 205});
            DrawLine(cx, cy - 22, cx, cy - 14, Color{84, 255, 126, 205});
            DrawLine(cx, cy + 14, cx, cy + 22, Color{84, 255, 126, 205});
            DrawCircle(cx, cy, 2.2f, Color{118, 255, 148, 245});
        }
    }

    // Corner Lean posture indicator (Alt+A/D or ,/.)
    {
        bool altH = lf::touch::KeyDown(KEY_LEFT_ALT) || lf::touch::KeyDown(KEY_RIGHT_ALT);
        bool leanL = !vehicles.IsInVehicle() && !vehicles.IsInDrone() && ((altH && lf::touch::KeyDown(KEY_A)) || lf::touch::KeyDown(KEY_COMMA));
        bool leanR = !vehicles.IsInVehicle() && !vehicles.IsInDrone() && ((altH && lf::touch::KeyDown(KEY_D)) || lf::touch::KeyDown(KEY_PERIOD));
        if (leanL || leanR) {
            const char* lTxt = leanL ? "< PEEK LEFT" : "PEEK RIGHT >";
            int lw = lf::ui::MeasureTextU(lTxt, 12);
            DrawRectangle(cx - lw / 2 - 8, h - 54, lw + 16, 18, Color{12, 18, 20, 200});
            lf::ui::DrawTextU(lTxt, cx - lw / 2, h - 51, 12, Color{245, 208, 96, 245});
        }
    }

    // Live nearest village / district / street indicator at top-center
    if (!vehicles.IsInDrone()) {
        float bestDistSq = 1e12f;
        std::string bestName;
        Vector3 pp = player.GetPosition();
        for (const auto& lm : terrain.GetLandmarks()) {
            float dx = lm.pos.x - pp.x;
            float dz = lm.pos.z - pp.z;
            float dSq = dx * dx + dz * dz;
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                bestName = lm.name;
            }
        }
        if (!bestName.empty()) {
            auto bpos = bestName.find(" [");
            if (bpos != std::string::npos) bestName = bestName.substr(0, bpos);
            int distM = static_cast<int>(std::sqrt(bestDistSq));
            const char* locTxt = TextFormat("%s  •  %d m", bestName.c_str(), distM);
            int tw = lf::ui::MeasureTextU(locTxt, 13);
            DrawRectangle(cx - tw / 2 - 10, 48, tw + 20, 20, Color{10, 16, 18, 175});
            DrawRectangleLines(cx - tw / 2 - 10, 48, tw + 20, 20, Color{205, 170, 76, 165});
            lf::ui::DrawTextU(locTxt, cx - tw / 2, 52, 13, Color{240, 224, 162, 240});
        }
    }

    // Observation / Recon Drone video feed overlay (non-weaponized)
    if (vehicles.IsInDrone()) {
        const auto& dr = vehicles.GetDrone();
        if (dr.hasThermalFilter) {
            DrawRectangle(0, 0, w, h, Color{35, 110, 65, 48});
        }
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
        lf::ui::DrawTextU(TextFormat("%s [%s]  FOV %.0f", dr.modelName, camLabel, dr.zoomFov), cx - 160, 64, 13, hudCol);

        lf::ui::DrawTextU(TextFormat("ALT %.1fm | SPD %.1f m/s | DIST %.0fm", altAgl, spdMs, dr.distFromOperator),
                 cx - 150, cy + 56, 14, Color{240, 245, 250, 235});
        lf::ui::DrawTextU(TextFormat("BAT %.0f%%   RSSI %.0f%%%s", dr.battery, dr.rssi,
                            dr.battery < 20.0f ? "  [LOW BAT]" : (dr.rssi < 30.0f ? "  [WEAK SIG]" : "")),
                 cx - 115, cy + 76, 14, (dr.battery < 20.0f || dr.rssi < 30.0f) ? Color{255, 95, 75, 245} : Color{255, 224, 96, 240});
        if (dr.lastMarker.active) {
            lf::ui::DrawTextU("MARKER PINGED", cx - 58, cy - 52, 14, Color{85, 240, 255, 245});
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
            lf::ui::DrawTextU(TextFormat("[E] Сісти: %s (%d/%zu)", nv.name, nv.occupiedCount(), nv.seats.size()),
                     cx - 128, cy + 96, 15, Color{255, 214, 98, 255});
        }
    }

    // Low-HP pulsing heartbeat vignette
    if (player.GetHealth() > 0.0f && player.GetHealth() < 35.0f) {
        float pulse = 0.5f + 0.5f * std::sin(GetTime() * 7.5f);
        auto ha = static_cast<unsigned char>((1.0f - player.GetHealth() / 35.0f) * (65.0f + 55.0f * pulse));
        DrawRectangle(0, 0, w, 18, Color{190, 20, 20, ha});
        DrawRectangle(0, h - 18, w, 18, Color{190, 20, 20, ha});
        DrawRectangle(0, 0, 18, h, Color{190, 20, 20, ha});
        DrawRectangle(w - 18, 0, 18, h, Color{190, 20, 20, ha});
    }

    // Tactical Compass Tape (N / NE / E / SE / S / SW / W / NW + degrees)
    {
        float yawDeg = std::fmod(player.GetYaw() * 57.29578f, 360.0f);
        if (yawDeg < 0.0f) yawDeg += 360.0f;
        int cw = 320, cxL = cx - cw / 2, cyT = 54;
        DrawRectangle(cxL, cyT, cw, 20, Color{10, 16, 18, 175});
        DrawRectangleLines(cxL, cyT, cw, 20, Color{205, 170, 76, 150});
        const char* dirs[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        for (int i = 0; i < 8; ++i) {
            float deg = i * 45.0f;
            float diff = deg - yawDeg;
            while (diff > 180.0f) diff -= 360.0f;
            while (diff < -180.0f) diff += 360.0f;
            if (std::fabs(diff) <= 65.0f) {
                int tx = cx + static_cast<int>((diff / 65.0f) * (cw * 0.45f));
                lf::ui::DrawTextU(dirs[i], tx - lf::ui::MeasureTextU(dirs[i], 11) / 2, cyT + 4, 11, (i == 0) ? Color{255, 110, 90, 255} : RAYWHITE);
            }
        }
        int totalSec = static_cast<int>(GetTime());
        lf::ui::DrawTextU(TextFormat("%03.0f  |  %02d:%02d", yawDeg, totalSec / 60, totalSec % 60), cx - 32, cyT + 22, 10, Color{245, 205, 95, 225});
    }

    // Active Fire Hazard Warning if standing near a burning FireZone
    for (const auto& fz : terrain.GetFires()) {
        float dx = player.GetPosition().x - fz.pos.x;
        float dz = player.GetPosition().z - fz.pos.z;
        if (dx * dx + dz * dz < (fz.radius + 5.5f) * (fz.radius + 5.5f)) {
            DrawRectangle(cx - 110, cy - 110, 220, 26, Color{140, 32, 16, 210});
            lf::ui::DrawTextU("WARNING: FIRE ZONE!", cx - 78, cy - 104, 14, YELLOW);
            break;
        }
    }

    // Killstreak Banner Popup (DOUBLE / TRIPLE / RAMPAGE!)
    if (weapons.GetStreak() >= 2 && weapons.GetHitFeedback().timer > 0.0f && weapons.GetHitFeedback().killed) {
        const char* banner = (weapons.GetStreak() >= 5) ? "RAMPAGE!"
                           : (weapons.GetStreak() == 4 ? "QUAD KILL!"
                           : (weapons.GetStreak() == 3 ? "TRIPLE KILL!" : "DOUBLE KILL!"));
        int bw = lf::ui::MeasureTextU(banner, 22);
        lf::ui::DrawTextU(banner, cx - bw / 2 + 1, 96 + 1, 22, Color{0, 0, 0, 180});
        lf::ui::DrawTextU(banner, cx - bw / 2, 96, 22, Color{255, 204, 72, 255});
    }

    // Nearest Landmark Direction & Distance Indicator
    if (!terrain.GetLandmarks().empty()) {
        float bestD = 99999.0f;
        const char* bestName = "";
        for (const auto& lm : terrain.GetLandmarks()) {
            float dx = lm.pos.x - player.GetPosition().x;
            float dz = lm.pos.z - player.GetPosition().z;
            float d = std::sqrt(dx * dx + dz * dz);
            if (d < bestD) { bestD = d; bestName = lm.name.c_str(); }
        }
        if (bestD < 1500.0f) {
            lf::ui::DrawTextU(TextFormat("%s  (%.0fm)", bestName, bestD), 16, 170, 12, Color{225, 202, 130, 225});
        }
    }

    static bool sFullMapOpen = false;
    static bool sNvgOn = false;
    static bool sThermalOn = false;
    static bool sRangefinderOn = false;
    static bool sHelpOpen = false;
    if (lf::touch::KeyPressed(KEY_K) || (lf::touch::KeyPressed(KEY_TAB) && !showScoreboard)) sFullMapOpen = !sFullMapOpen;
    if (lf::touch::KeyPressed(KEY_V)) { sNvgOn = !sNvgOn; if (sNvgOn) sThermalOn = false; }
    if (lf::touch::KeyPressed(KEY_Y)) { sThermalOn = !sThermalOn; if (sThermalOn) sNvgOn = false; }
    if (lf::touch::KeyPressed(KEY_Q)) sRangefinderOn = !sRangefinderOn;
    if (lf::touch::KeyPressed(KEY_O)) sHelpOpen = !sHelpOpen;

    // FLIR Thermal Vision Mode [Y] (white-hot slate filter + temp scale bar)
    if (sThermalOn && !sFullMapOpen) {
        DrawRectangle(0, 0, w, h, Color{24, 34, 48, 86});
        for (int y = 0; y < h; y += 4) {
            DrawRectangle(0, y, w, 1, Color{14, 18, 28, 38});
        }
        // Highlight hot targets (bots & active vehicles) with subtle white-hot corner brackets
        DrawRectangle(w - 168, 16, 152, 24, Color{16, 22, 32, 218});
        DrawRectangleLines(w - 168, 16, 152, 24, Color{230, 242, 255, 220});
        lf::ui::DrawTextU("FLIR W-HOT [Y]", w - 154, 22, 11, Color{245, 250, 255, 255});
        // Vertical temperature gradient bar on right edge
        int tx = w - 26, ty = h / 2 - 70;
        DrawRectangle(tx - 2, ty - 2, 14, 144, Color{10, 14, 20, 200});
        for (int s = 0; s < 14; ++s) {
            unsigned char v = static_cast<unsigned char>(255 - s * 16);
            DrawRectangle(tx, ty + s * 10, 10, 10, Color{v, static_cast<unsigned char>(std::max(0, v - 10)), static_cast<unsigned char>(std::min(255, v + 12)), 235});
        }
        lf::ui::DrawTextU("42C", tx - 26, ty - 2, 9, Color{240, 248, 255, 220});
        lf::ui::DrawTextU(" 6C", tx - 26, ty + 132, 9, Color{170, 198, 225, 220});
    }

    // Night Vision Goggles (NVG) phosphor-green overlay [V]
    if (sNvgOn && !sFullMapOpen) {
        DrawRectangle(0, 0, w, h, Color{18, 92, 34, 62});
        for (int y = 0; y < h; y += 5) {
            DrawRectangle(0, y, w, 1, Color{6, 24, 10, 44});
        }
        int bar = std::max(32, w / 10);
        DrawRectangle(0, 0, bar, h, Color{4, 10, 6, 118});
        DrawRectangle(w - bar, 0, bar, h, Color{4, 10, 6, 118});
        DrawRectangle(w - 156, 16, 140, 24, Color{10, 28, 14, 210});
        DrawRectangleLines(w - 156, 16, 140, 24, Color{92, 245, 118, 220});
        lf::ui::DrawTextU("NVG ON  [V]  94%", w - 146, 22, 11, Color{128, 255, 148, 255});
    }

    // Tactical Laser Rangefinder [Q]: measures distance to nearest target along crosshair ray
    if (sRangefinderOn && !sFullMapOpen && !vehicles.IsInDrone()) {
        Vector3 eye = player.GetEyePosition();
        Vector3 dir = Vector3Normalize(player.GetAimDirection());
        float bestRange = 9999.0f;
        const char* targetKind = "CLEAR";
        for (const auto& b : bots.GetBots()) {
            if (!b.alive) continue;
            Vector3 toB = Vector3Subtract({b.pos.x, b.pos.y + 1.1f, b.pos.z}, eye);
            float proj = Vector3DotProduct(toB, dir);
            if (proj > 2.0f && proj < bestRange) {
                Vector3 closest = Vector3Add(eye, Vector3Scale(dir, proj));
                float perp = Vector3Distance(closest, {b.pos.x, b.pos.y + 1.1f, b.pos.z});
                if (perp < 2.2f) {
                    bestRange = proj;
                    targetKind = (b.team == lf::gameplay::Team::Ally) ? "ALLY" : "HOSTILE";
                }
            }
        }
        for (const auto& v : vehicles.GetVehicles()) {
            if (v.destroyed) continue;
            Vector3 toV = Vector3Subtract({v.pos.x, v.pos.y + 1.2f, v.pos.z}, eye);
            float proj = Vector3DotProduct(toV, dir);
            if (proj > 3.0f && proj < bestRange) {
                Vector3 closest = Vector3Add(eye, Vector3Scale(dir, proj));
                if (Vector3Distance(closest, {v.pos.x, v.pos.y + 1.2f, v.pos.z}) < 3.6f) {
                    bestRange = proj;
                    targetKind = "VEHICLE";
                }
            }
        }
        const char* rngTxt = (bestRange < 9000.0f)
            ? TextFormat("LRF: %.0f m [%s]", bestRange, targetKind)
            : "LRF: > 600 m [CLEAR]";
        int rw = lf::ui::MeasureTextU(rngTxt, 12);
        DrawRectangle(cx - rw / 2 - 8, cy + 36, rw + 16, 18, Color{10, 18, 16, 190});
        DrawRectangleLines(cx - rw / 2 - 8, cy + 36, rw + 16, 18, Color{92, 232, 164, 190});
        lf::ui::DrawTextU(rngTxt, cx - rw / 2, cy + 39, 12,
                 (std::string(targetKind) == "HOSTILE") ? Color{255, 118, 98, 255} : Color{118, 248, 178, 255});
    }

    // Live Allies / Enemies Alive Counter & Waypoint Distance Badge
    if (!sFullMapOpen) {
        int alliesAlive = 0, enemiesAlive = 0;
        for (const auto& b : bots.GetBots()) {
            if (!b.alive) continue;
            if (b.team == lf::gameplay::Team::Ally) alliesAlive++;
            else enemiesAlive++;
        }
        DrawRectangle(16, 170, 148, 22, Color{10, 16, 18, 195});
        DrawRectangleLines(16, 170, 148, 22, Color{118, 134, 128, 180});
        lf::ui::DrawTextU(TextFormat("ALLY %d  |  ENEMY %d", alliesAlive, enemiesAlive), 24, 175, 11, Color{226, 232, 228, 235});
        if (sWaypointActive) {
            float dWp = std::hypot(sWaypointXZ.x - player.GetPosition().x, sWaypointXZ.y - player.GetPosition().z);
            DrawRectangle(16, 196, 148, 18, Color{28, 22, 10, 195});
            lf::ui::DrawTextU(TextFormat("PING: %.0f m", dWp), 24, 200, 10, Color{255, 212, 86, 255});
            // Top-center directional compass cue toward active map ping
            float targetYaw = std::atan2(sWaypointXZ.x - player.GetPosition().x, -(sWaypointXZ.y - player.GetPosition().z));
            float diff = targetYaw - player.GetYaw();
            while (diff > 3.14159f) diff -= 6.28318f;
            while (diff < -3.14159f) diff += 6.28318f;
            const char* pTxt = (diff < -0.22f) ? TextFormat("< PING %.0fm", dWp)
                             : (diff >  0.22f) ? TextFormat("PING %.0fm >", dWp)
                             : TextFormat("^ PING %.0fm ^", dWp);
            int pw = lf::ui::MeasureTextU(pTxt, 11);
            DrawRectangle(cx - pw / 2 - 6, 72, pw + 12, 16, Color{28, 22, 10, 190});
            lf::ui::DrawTextU(pTxt, cx - pw / 2, 75, 11, Color{255, 214, 86, 255});
        }
        lf::ui::DrawTextU("[O] HELP  [V] NVG  [Y] FLIR  [Q] LRF  [U] LIGHT", 16, h - 22, 10, Color{205, 215, 212, 175});
        const char* radioLines[] = {
            "HQ: Recon UAV active over central sector",
            "HQ: Hold key intersections & watch rooftops",
            "HQ: Press [K] for full village & district map",
            "HQ: Clear line of sight along main highway",
            "HQ: Supply vehicles available near base edge"
        };
        int rIdx = (static_cast<int>(GetTime() / 12.0) % 5);
        const char* rTxt = radioLines[rIdx];
        int rw = lf::ui::MeasureTextU(rTxt, 11);
        DrawRectangle(cx - rw / 2 - 10, h - 30, rw + 20, 19, Color{10, 16, 18, 155});
        lf::ui::DrawTextU(rTxt, cx - rw / 2, h - 26, 11, Color{198, 226, 206, 220});
    }

    if (cfg.showMinimap && !sFullMapOpen) {
        DrawMinimap(terrain, player, bots, vehicles);
    }
    if (sFullMapOpen) {
        DrawFullTacticalMap(terrain, player, bots, vehicles);
    }

    // Compact Top-Right Active Systems Strip (shows which optics/tools are active)
    if (!sFullMapOpen && !sHelpOpen) {
        std::string sysStr = "SYS:";
        if (sNvgOn) sysStr += " NVG";
        if (sThermalOn) sysStr += " FLIR";
        if (sRangefinderOn) sysStr += " LRF";
        if (!sNvgOn && !sThermalOn && !sRangefinderOn) sysStr += " NORM";
        int sw2 = lf::ui::MeasureTextU(sysStr.c_str(), 10);
        int sx2 = w - sw2 - 22;
        int sy2 = (sNvgOn || sThermalOn) ? 46 : 16;
        DrawRectangle(sx2 - 6, sy2 - 2, sw2 + 12, 17, Color{10, 16, 18, 175});
        lf::ui::DrawTextU(sysStr.c_str(), sx2, sy2 + 1, 10, Color{182, 224, 206, 225});
    }

    // Quick Tactical Controls Cheat-Sheet [O]
    if (sHelpOpen) {
        int bw = 356, bh = 314;
        int bx = w - bw - 18, by = 52;
        DrawRectangle(bx, by, bw, bh, Color{12, 18, 20, 238});
        DrawRectangleLines(bx, by, bw, bh, Color{205, 170, 76, 230});
        lf::ui::DrawTextU("CONTROLS & FEATURES [O]", bx + 14, by + 10, 14, Color{245, 208, 96, 255});
        const char* lines[] = {
            "K / TAB   - Full Tactical Map (LMB Ping)",
            "V         - Night Vision Goggles (NVG)",
            "Q         - Laser Rangefinder (LRF)",
            "Y         - FLIR Thermal Vision (White-Hot)",
            "U         - Tactical Flashlight Beam",
            "Alt+A/D   - Lean / Peek (, / . keys)",
            "F8        - Inspect Weapon Animation",
            "B / I     - Weapon Shop / Inventory",
            "E / G     - Enter Vehicle / FPV Drone",
            "M         - Switch City (Berdyansk/Kharkiv/Donetsk)",
            "F5 / F6   - Cycle Weather / Time of Day",
            "F1 - F4   - TRAIN / 8v8 / 12v12 / SURVIVAL",
            "H / J / N - Bandage / Morphine / Buy Meds"
        };
        for (int i = 0; i < 13; ++i) {
            lf::ui::DrawTextU(lines[i], bx + 14, by + 36 + i * 20, 11, Color{226, 232, 228, 240});
        }
    }

    // Top-center match score pill
    int pillW = 310;
    int pillX = cx - pillW / 2;
    DrawRectangle(pillX, 12, pillW, 38, Color{10, 16, 18, 205});
    DrawRectangleLines(pillX, 12, pillW, 38, Color{205, 170, 76, 190});
    lf::ui::DrawTextU(TextFormat("ALLY %d", bots.GetAllyScore()), pillX + 16, 22, 16, Color{95, 195, 255, 255});
    lf::ui::DrawTextU(TextFormat("%s", bots.GetModeName()), pillX + 114, 24, 13, LIGHTGRAY);
    lf::ui::DrawTextU(TextFormat("ENEMY %d", bots.GetEnemyScore()), pillX + 210, 22, 16, Color{250, 95, 80, 255});
    DrawRectangle(pillX, 50, static_cast<int>(pillW * 0.5f * std::clamp(bots.GetAlliesAlive() / 12.0f, 0.05f, 1.0f)), 3, Color{85, 195, 255, 235});
    int enBarW = static_cast<int>(pillW * 0.5f * std::clamp(bots.GetEnemiesAlive() / 12.0f, 0.05f, 1.0f));
    DrawRectangle(pillX + pillW - enBarW, 50, enBarW, 3, Color{250, 88, 72, 235});

    // Top-right Score, Credits, FPS & optional LOD Telemetry
    int rx = w - 210;
    DrawRectangle(rx, 12, 194, 54, Color{10, 16, 18, 205});
    DrawRectangleLines(rx, 12, 194, 54, Color{120, 140, 142, 165});
    lf::ui::DrawTextU(TextFormat("SCORE: %d", weapons.GetScore()), rx + 10, 18, 15, Color{245, 200, 86, 255});
    lf::ui::DrawTextU(TextFormat("CREDITS: $%d", player.GetCredits()), rx + 10, 38, 15, Color{90, 230, 128, 255});

    int topRightY = 74;
    if (cfg.showFps) {
        int fps = GetFPS();
        Color fc = fps >= 55 ? Color{90, 240, 120, 255} : (fps >= 30 ? YELLOW : RED);
        lf::ui::DrawTextU(TextFormat("%d FPS", fps), w - 82, topRightY, 15, fc);
        topRightY += 18;
    }
    if (cfg.showTelemetry) {
        const auto& mi = terrain.GetCurrentMapInfo();
        lf::ui::DrawTextU(TextFormat("Drawn: %d  Culled: %d", renderedBoxes, culledBoxes), w - 186, topRightY, 12, SKYBLUE);
        topRightY += 15;
        lf::ui::DrawTextU(TextFormat("LOD Budget: %dK/%dK/%dK", mi.buildingDetailBudget / 1000, mi.vehicleDetailBudget / 1000, mi.worldDetailBudget / 1000),
                 w - 210, topRightY, 11, LIGHTGRAY);
        topRightY += 16;
    }

    if (cfg.showKillfeed) {
        for (const auto& kf : weapons.GetKillFeed()) {
            int tw = lf::ui::MeasureTextU(kf.text.c_str(), 13);
            DrawRectangle(w - tw - 26, topRightY, tw + 14, 20, Color{10, 16, 18, 175});
            Color tc = kf.headshot ? Color{255, 205, 80, 255} : (kf.explosive ? Color{255, 130, 60, 255} : RAYWHITE);
            lf::ui::DrawTextU(kf.text.c_str(), w - tw - 19, topRightY + 3, 13, tc);
            topRightY += 23;
        }
    }

    // Crosshair & hitmarker on foot
    if (player.GetDamageFlash() > 0.05f) {
        auto da = static_cast<unsigned char>(std::min(220.0f, player.GetDamageFlash() * 220.0f));
        DrawLine(cx - 56, cy - 28, cx - 36, cy - 42, Color{255, 52, 46, da});
        DrawLine(cx + 56, cy - 28, cx + 36, cy - 42, Color{255, 52, 46, da});
        DrawLine(cx - 56, cy + 28, cx - 36, cy + 42, Color{255, 52, 46, da});
        DrawLine(cx + 56, cy + 28, cx + 36, cy + 42, Color{255, 52, 46, da});
    }

    if (!vehicles.IsInDrone() && !vehicles.IsInVehicle()) {
        DrawCrosshair(cx, cy, cfg.crosshairStyle, GetCrosshairColor(cfg.crosshairColor),
                      player.IsSprinting() ? 10.0f : 0.0f, player.IsAiming());
        const auto& hf = weapons.GetHitFeedback();
        if (weapons.IsReloading()) {
            int rw = 76;
            DrawRectangle(cx - rw / 2, cy + 28, rw, 5, Color{20, 24, 26, 210});
            DrawRectangle(cx - rw / 2, cy + 28, static_cast<int>(rw * std::clamp(weapons.GetReloadProgress(), 0.0f, 1.0f)), 5, YELLOW);
        }
        if (hf.timer > 0.0f) {
            Color hc = hf.killed ? Color{255, 72, 62, 255} : (hf.headshot ? Color{255, 210, 75, 255} : WHITE);
            DrawLine(cx - 10, cy - 10, cx - 4, cy - 4, hc);
            DrawLine(cx + 10, cy - 10, cx + 4, cy - 4, hc);
            DrawLine(cx - 10, cy + 10, cx - 4, cy + 4, hc);
            DrawLine(cx + 10, cy + 10, cx + 4, cy + 4, hc);
            if (cfg.showDamageNumbers) {
                if (hf.killed && hf.lastPoints > 0) {
                    int lift = static_cast<int>((0.65f - std::min(0.65f, hf.timer)) * 38.0f);
                    lf::ui::DrawTextU(TextFormat("+%d%s", hf.lastPoints, hf.headshot ? " HEADSHOT!" : " KILL"),
                             cx + 16, cy - 26 - lift, 16, hc);
                } else {
                    int lift = static_cast<int>((0.45f - std::min(0.45f, hf.timer)) * 28.0f);
                    lf::ui::DrawTextU(TextFormat("%.0f", hf.lastDamage), cx + 14, cy - 14 - lift, 14, hc);
                }
            }
        }
    }

    // Tactical Stance indicator (STAND / CROUCH / PRONE) + Weather/Time hint
    {
        const char* stLbl = (player.GetStance() == lf::gameplay::Stance::Prone) ? "PRONE [Z]"
                          : (player.GetStance() == lf::gameplay::Stance::Crouching ? "CROUCH [C]" : "STAND");
        DrawRectangle(16, h - 102, 118, 20, Color{10, 16, 18, 205});
        DrawRectangleLines(16, h - 102, 118, 20, Color{120, 140, 142, 165});
        lf::ui::DrawTextU(stLbl, 24, h - 98, 12, Color{240, 205, 95, 245});
        DrawRectangle(140, h - 102, 116, 20, Color{10, 16, 18, 190});
        lf::ui::DrawTextU("F5:WX  F6:TIME", 148, h - 98, 11, SKYBLUE);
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
    lf::ui::DrawTextU(TextFormat("HP %.0f", player.GetHealth()), hx + 16, hy + 11, 12, WHITE);

    DrawRectangle(hx + 10, hy + 28, 220, 9, Color{40, 44, 46, 230});
    DrawRectangle(hx + 10, hy + 28, static_cast<int>(220 * stFrac), 9, Color{88, 198, 232, 255});

    lf::ui::DrawTextU(TextFormat("Bandages[H]:%d  Morphine[J]:%d", player.GetBandages(), player.GetMorphine()),
             hx + 10, hy + 42, 11, player.IsBleeding() ? Color{255, 90, 80, 255} : LIGHTGRAY);

    // Bottom-right Weapon / Vehicle Cockpit / Observation Drone info
    int wx = w - 280;
    int wy = h - 86;
    DrawRectangle(wx, wy, 264, 70, Color{10, 16, 18, 215});
    DrawRectangleLines(wx, wy, 264, 70, Color{205, 170, 76, 185});

    if (vehicles.IsInDrone()) {
        const auto& dr = vehicles.GetDrone();
        lf::ui::DrawTextU("RECON DRONE (OBS)", wx + 12, wy + 8, 15, Color{95, 225, 255, 255});
        lf::ui::DrawTextU(TextFormat("BAT %.0f%%  RSSI %.0f%%", dr.battery, dr.rssi), wx + 12, wy + 30, 14, RAYWHITE);
        lf::ui::DrawTextU("LMB:Ping V:Cam Q/Z:Zoom G:Exit", wx + 12, wy + 51, 11, LIGHTGRAY);
    } else if (const auto* v = vehicles.GetActiveVehicle()) {
        int vPanelY = wy - 54;
        DrawRectangle(wx, vPanelY, 264, 124, Color{10, 16, 18, 225});
        DrawRectangleLines(wx, vPanelY, 264, 124, Color{205, 170, 76, 195});

        const char* camTxt = (vehicles.GetVehicleCamMode() == lf::gameplay::VehicleCamMode::External3P) ? "EXT"
                           : (vehicles.GetVehicleCamMode() == lf::gameplay::VehicleCamMode::InteriorCab ? "CAB" : "TURRET");
        const char* gearTxt = (v->gear < 0) ? "R" : (v->gear == 0 ? "N" : TextFormat("%d", v->gear));
        float kmh = std::fabs(v->speed) * 3.6f;

        lf::ui::DrawTextU(TextFormat("%s  [%s]", v->name, camTxt), wx + 12, vPanelY + 8, 16, Color{255, 198, 86, 255});
        lf::ui::DrawTextU(TextFormat("%.0f km/h  |  G:%s  |  %s", kmh, gearTxt, vehicles.GetSurfaceName(v->surface)),
                 wx + 12, vPanelY + 30, 13, RAYWHITE);

        DrawRectangle(wx + 12, vPanelY + 49, 150, 7, Color{38, 42, 44, 230});
        DrawRectangle(wx + 12, vPanelY + 49, static_cast<int>(150 * std::clamp(v->rpm, 0.0f, 1.0f)), 7,
                      v->rpm > 0.85f ? RED : Color{90, 225, 130, 255});
        lf::ui::DrawTextU(v->lightsOn ? "LGT" : "---", wx + 170, vPanelY + 46, 11, v->lightsOn ? YELLOW : DARKGRAY);
        lf::ui::DrawTextU(v->braking ? "BRK" : "---", wx + 198, vPanelY + 46, 11, v->braking ? RED : DARKGRAY);
        const char* sigTxt = (v->turnSignal < 0) ? "<" : (v->turnSignal > 0 ? ">" : "-");
        lf::ui::DrawTextU(sigTxt, wx + 236, vPanelY + 46, 13, (v->turnSignal != 0 && v->signalBlinkOn) ? Color{255, 175, 28, 255} : DARKGRAY);

        float vhp = std::clamp(v->hp / std::max(1.0f, v->maxHp), 0.0f, 1.0f);
        DrawRectangle(wx + 12, vPanelY + 62, 240, 8, Color{38, 42, 44, 230});
        DrawRectangle(wx + 12, vPanelY + 62, static_cast<int>(240 * vhp), 8, vhp > 0.4f ? Color{86, 214, 128, 255} : RED);

        int seatIdx = vehicles.GetActiveSeatIndex();
        const char* myRole = (seatIdx >= 0 && seatIdx < static_cast<int>(v->seats.size())) ? v->seats[seatIdx].role : "?";
        lf::ui::DrawTextU(TextFormat("Місце %d/%zu: %s (%d зайнято)", seatIdx + 1, v->seats.size(), myRole, v->occupiedCount()),
                 wx + 12, vPanelY + 76, 12, SKYBLUE);
        lf::ui::DrawTextU("V:Cam  C:Seat  L:Lights  Q/Z:Sig", wx + 12, vPanelY + 93, 11, LIGHTGRAY);
        lf::ui::DrawTextU("SPACE:Brake  E:Exit  WASD:Drive", wx + 12, vPanelY + 107, 11, LIGHTGRAY);
    } else {
        const auto& slot = weapons.GetCurrentSlot();
        const char* modeTxt = (slot.mode == lf::gameplay::FireMode::Auto) ? "AUTO"
                            : (slot.mode == lf::gameplay::FireMode::Burst ? "BURST" : "SEMI");
        // Crisp 2D weapon silhouette icon so equipped gun is always recognizable at a glance
        {
            int ix = wx + 150, iy = wy + 34;
            Color sil{230, 212, 165, 220};
            auto cat = slot.def->category;
            if (cat == lf::gameplay::WeaponCategory::Pistol) {
                DrawRectangle(ix + 18, iy + 2, 22, 6, sil);
                DrawRectangle(ix + 18, iy + 7, 7, 10, sil);
            } else if (cat == lf::gameplay::WeaponCategory::Sniper) {
                DrawRectangle(ix, iy + 4, 86, 4, sil);
                DrawRectangle(ix + 24, iy - 1, 24, 4, Color{110, 215, 245, 230}); // scope
                DrawRectangle(ix + 28, iy + 8, 6, 8, sil);
            } else if (cat == lf::gameplay::WeaponCategory::Heavy) {
                DrawRectangle(ix + 2, iy + 1, 78, 9, sil);
                DrawRectangle(ix + 26, iy + 9, 8, 8, sil);
            } else {
                DrawRectangle(ix + 6, iy + 3, 62, 6, sil);
                DrawRectangle(ix + 34, iy + 9, 6, 10, sil); // mag
                DrawRectangle(ix + 6, iy + 4, 14, 9, sil);  // stock
            }
        }
        lf::ui::DrawTextU(TextFormat("[%s] %s", lf::gameplay::GetCategoryShortName(slot.def->category), slot.def->name),
                 wx + 12, wy + 8, 16, Color{255, 204, 88, 255});
        lf::ui::DrawTextU(TextFormat("%d / %d", slot.ammoInMag, slot.ammoReserve), wx + 12, wy + 29, 22, RAYWHITE);
        lf::ui::DrawTextU(TextFormat("%s | %.0fm", modeTxt, slot.zeroRange), wx + 148, wy + 34, 13, SKYBLUE);

        if (slot.jammed) lf::ui::DrawTextU("JAMMED! Press R", wx + 12, wy + 52, 12, RED);
        else if (!weapons.IsReloading() && slot.def->magSize > 0 && slot.ammoInMag <= std::max(1, slot.def->magSize / 4))
            lf::ui::DrawTextU("LOW AMMO [R]", wx + 12, wy + 52, 12, (std::fmod(GetTime(), 0.5) < 0.25) ? RED : YELLOW);
        else if (weapons.IsReloading()) lf::ui::DrawTextU(TextFormat("RELOADING %.0f%%", weapons.GetReloadProgress() * 100.0f), wx + 12, wy + 52, 12, YELLOW);
        else lf::ui::DrawTextU(TextFormat("B:Shop  I:Inv  X:Mode  [/]:Zero"), wx + 12, wy + 52, 11, LIGHTGRAY);
    }

    // Customizable Android touch controls overlay
#if defined(PLATFORM_ANDROID)
    const bool drawTouch = false;  // малює lf::touch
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
        lf::ui::DrawTextU(vehicles.IsInVehicle() ? "EXIT" : "CAR", ex - 16, ey - 6, 11, WHITE);

        int dx = static_cast<int>(w * cfg.touchBtnDroneX);
        int dy = static_cast<int>(h * cfg.touchBtnDroneY);
        DrawCircle(dx, dy, static_cast<float>(br), Color{18, 28, 38, 175});
        DrawCircleLines(dx, dy, static_cast<float>(br), Color{95, 225, 255, 220});
        lf::ui::DrawTextU(vehicles.IsInDrone() ? "RET" : "UAV", dx - 13, dy - 6, 11, WHITE);

        if (cfg.touchEditMode) {
            lf::ui::DrawTextU("TOUCH LAYOUT PREVIEW (configurable in config.json)", cx - 180, 56, 13, YELLOW);
        }
    }

    // Scoreboard overlay (hold P)
    if (showScoreboard) {
        int sw = 440, sh = 240;
        int sx = cx - sw / 2, sy = cy - sh / 2;
        DrawRectangle(sx, sy, sw, sh, Color{10, 14, 16, 235});
        unsigned char sbGlow = static_cast<unsigned char>(175 + 75 * std::sin(GetTime() * 4.2));
        DrawRectangleLines(sx, sy, sw, sh, Color{245, 198, 86, sbGlow});
        lf::ui::DrawTextU("MATCH SCOREBOARD", sx + 18, sy + 16, 20, Color{245, 198, 86, 255});
        lf::ui::DrawTextU(TextFormat("Map: %s   |   Mode: %s", terrain.GetCurrentMapInfo().displayName, bots.GetModeName()), sx + 18, sy + 46, 14, SKYBLUE);
        lf::ui::DrawTextU(TextFormat("Kills: %d    Deaths: %d    Hits: %d", weapons.GetKills(), player.GetDeaths(), weapons.GetHits()), sx + 18, sy + 82, 16, RAYWHITE);
        lf::ui::DrawTextU(TextFormat("Score: %d    Streak: %d    Best: %d", weapons.GetScore(), weapons.GetStreak(), weapons.GetBestStreak()), sx + 18, sy + 112, 16, Color{90, 230, 128, 255});
        lf::ui::DrawTextU(TextFormat("Allies Alive: %d    Enemies Alive: %d", bots.GetAlliesAlive(), bots.GetEnemiesAlive()), sx + 18, sy + 148, 15, LIGHTGRAY);
        lf::ui::DrawTextU(TextFormat("Credits: $%d    Wave: %d", player.GetCredits(), bots.GetWave()), sx + 18, sy + 178, 15, LIGHTGRAY);
        lf::ui::DrawTextU(TextFormat("Battlefield Destruction: %.0f%%  |  Craters: %zu",
                            terrain.GetBattlefieldDamageRatio() * 100.0f, terrain.GetCraters().size()),
                 sx + 18, sy + 206, 13, Color{255, 168, 82, 245});
    }
}

} // namespace lf::ui
