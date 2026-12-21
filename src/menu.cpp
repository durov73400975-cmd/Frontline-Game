#include "ui_font.hpp"
#include <cmath>
#include "menu.hpp"
#include "vehicles.hpp"
#include "i18n.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

#include "raylib.h"

namespace lf::ui {

namespace {

constexpr Color kPanelBg      {10, 15, 22, 238};
constexpr Color kCardBg       {16, 24, 32, 238};
constexpr Color kGold         {245, 198, 86, 255};
constexpr Color kGoldDim      {168, 132, 54, 210};
constexpr Color kBtnBase      {32, 42, 44, 240};
constexpr Color kBtnHover     {48, 66, 68, 255};
constexpr Color kBtnAccent    {124, 86, 28, 248};
constexpr Color kBtnAccHover  {168, 118, 38, 255};
constexpr Color kBtnDanger    {96, 30, 30, 242};
constexpr Color kBtnDangHover {148, 44, 42, 255};
constexpr Color kGreenOk      {86, 214, 128, 255};
constexpr Color kCyan         {88, 198, 232, 255};
constexpr Color kMuted        {158, 170, 172, 230};

bool DrawButton(Rectangle rect, const char* text, Color baseCol, Color hoverCol, int fontSize = 18, Color border = Color{140, 158, 158, 165}) {
    Vector2 m = GetMousePosition();
    bool hover = CheckCollisionPointRec(m, rect);
    // Soft drop shadow
    DrawRectangle(static_cast<int>(rect.x) + 3, static_cast<int>(rect.y) + 4,
                  static_cast<int>(rect.width), static_cast<int>(rect.height), Color{0, 0, 0, 95});
    // Main body
    DrawRectangleRec(rect, hover ? hoverCol : baseCol);
    // Subtle top specular highlight strip for polished AAA look
    DrawRectangle(static_cast<int>(rect.x) + 1, static_cast<int>(rect.y) + 1,
                  static_cast<int>(rect.width) - 2, std::max(2, static_cast<int>(rect.height * 0.28f)),
                  Color{255, 255, 255, hover ? (unsigned char)32 : (unsigned char)16});
    // Animated left tactical accent bar + subtle hover shimmer sweep
    float tNow = static_cast<float>(GetTime());
    if (hover) {
        int shimmerX = static_cast<int>(rect.x + std::fmod(tNow * 240.0f, rect.width + 60.0f) - 30.0f);
        if (shimmerX > rect.x && shimmerX + 24 < rect.x + rect.width) {
            DrawRectangle(shimmerX, static_cast<int>(rect.y) + 1, 24, static_cast<int>(rect.height) - 2, Color{255, 232, 160, 26});
        }
    }
    unsigned char barGlow = static_cast<unsigned char>(hover ? (215 + 40 * std::sin(tNow * 7.0f)) : border.a);
    DrawRectangle(static_cast<int>(rect.x), static_cast<int>(rect.y),
                  hover ? 6 : 3, static_cast<int>(rect.height),
                  hover ? Color{kGold.r, kGold.g, kGold.b, barGlow} : border);
    // Crisp border
    DrawRectangleLinesEx(rect, hover ? 2.0f : 1.0f, hover ? kGold : border);
    int tw = lf::ui::MeasureTextU(text, fontSize);
    int tx = static_cast<int>(rect.x + (rect.width - tw) * 0.5f) + (hover ? 2 : 0);
    int ty = static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f);
    // Text shadow + crisp label
    lf::ui::DrawTextU(text, tx + 1, ty + 1, fontSize, Color{0, 0, 0, 150});
    lf::ui::DrawTextU(text, tx, ty, fontSize, hover ? Color{255, 245, 210, 255} : RAYWHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawStatBar(int x, int y, int w, int h, float ratio, Color fill) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    DrawRectangle(x, y, w, h, Color{34, 40, 42, 240});
    DrawRectangle(x, y, static_cast<int>(w * ratio), h, fill);
}

bool DrawToggleRow(Rectangle rect, const char* label, bool value) {
    const char* txt = value ? "ON" : "OFF";
    DrawRectangleRec(rect, kCardBg);
    DrawRectangleLinesEx(rect, 1.0f, Color{90, 108, 110, 160});
    lf::ui::DrawTextU(label, static_cast<int>(rect.x + 14), static_cast<int>(rect.y + (rect.height - 16) * 0.5f), 16, RAYWHITE);
    Rectangle btn{rect.x + rect.width - 84, rect.y + 5, 76, rect.height - 10};
    return DrawButton(btn, txt, value ? Color{36, 108, 62, 245} : Color{76, 40, 38, 245},
                      value ? Color{48, 142, 82, 255} : Color{112, 54, 52, 255}, 15, value ? kGreenOk : Color{180, 90, 86, 200});
}

} // namespace

MenuAction MenuScreen::Draw(bool isPause,
                            lf::core::GameConfig& cfg,
                            lf::core::PlayerProfile& profile,
                            lf::gameplay::Player& player,
                            lf::gameplay::WeaponSystem& weapons,
                            const lf::world::Terrain& terrain,
                            const lf::gameplay::BotSystem& bots,
                            const lf::net::NetworkClient& net) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    // Modern AAA tactical backdrop: deep gradient vignette + subtle animated radar grid
    DrawRectangleGradientV(0, 0, w, h,
        Color{6, 10, 15, static_cast<unsigned char>(isPause ? 210 : 152)},
        Color{12, 18, 22, static_cast<unsigned char>(isPause ? 228 : 196)});
    // Subtle tactical grid overlay
    for (int gx = 0; gx < w; gx += 72) {
        DrawLine(gx, 60, gx, h - 30, Color{88, 198, 232, 12});
    }
    for (int gy = 60; gy < h - 30; gy += 72) {
        DrawLine(0, gy, w, gy, Color{88, 198, 232, 12});
    }
    // Sweeping horizontal scanner accent line
    int scanY = 62 + static_cast<int>(std::fmod(GetTime() * 48.0, static_cast<double>(std::max(100, h - 110))));
    DrawRectangle(0, scanY, w, 2, Color{245, 198, 86, 24});
    // Sleek top header bar with gold & cyan accent lines
    DrawRectangleGradientH(0, 0, w, 62, Color{10, 14, 20, 248}, Color{16, 24, 30, 242});
    DrawRectangle(0, 62, w, 2, kGold);
    DrawRectangle(0, 64, w, 1, Color{88, 198, 232, 140});

    // Top AAA header bar
    lf::ui::DrawTextU("LINIA FRONTA", 24, 14, 28, kGold);
    lf::ui::DrawTextU("AAA TACTICAL EDITION  |  C++20", 242, 23, 14, kMuted);

    const char* status = TextFormat("MAP (4x): %s   |   SCORE: %d   |   $%d   |   ARSENAL: %d/44",
                                    terrain.GetCurrentMapInfo().displayName,
                                    weapons.GetScore(),
                                    player.GetCredits(),
                                    static_cast<int>(profile.ownedWeapons.size()));
    int sw = lf::ui::MeasureTextU(status, 15);
    lf::ui::DrawTextU(status, std::max(490, w - sw - 24), 22, 15, RAYWHITE);

    // Subtle bottom bar
    DrawRectangle(0, h - 30, w, 30, Color{10, 14, 16, 225});
    lf::ui::DrawTextU("ESC: Pause/Lobby  |  B: Shop  |  I: Inventory  |  E: Vehicle  |  G: FPV Drone  |  R: Reload  |  V: 1P/3P",
             20, h - 22, 13, kMuted);

    activeCfg_ = &cfg;
    MenuAction action = MenuAction::None;
    switch (page_) {
        case MenuPage::Main:      action = DrawMainPage(isPause, terrain, bots, net, profile); break;
        case MenuPage::Maps:      action = DrawMapsPage(terrain); break;
        case MenuPage::Shop:      action = DrawShopPage(profile, player, weapons); break;
        case MenuPage::Inventory: action = DrawInventoryPage(profile, player, weapons); break;
        case MenuPage::Settings:  action = DrawSettingsPage(cfg, net); break;
        case MenuPage::Stats:     action = DrawStatsPage(profile, weapons); break;
    }
    return action;
}

MenuAction MenuScreen::DrawMainPage(bool isPause,
                                    const lf::world::Terrain& terrain,
                                    const lf::gameplay::BotSystem& bots,
                                    const lf::net::NetworkClient& net,
                                    const lf::core::PlayerProfile& profile) {
    int h = GetScreenHeight();
    int panelW = 360;
    int px = 28;
    int py = std::max(74, (h - 540) / 2);

    DrawRectangle(px, py, panelW, 536, kPanelBg);
    DrawRectangleLines(px, py, panelW, 536, kGoldDim);

    // Cinematic atmospheric bars, subtle animated scanline & tactical radar sweep in Lobby
    float animT = static_cast<float>(GetTime());
    int scrW = GetScreenWidth();
    int scrH = GetScreenHeight();
    // Moving horizontal scanline shimmer across viewport
    int scanY = static_cast<int>(std::fmod(animT * 75.0f, static_cast<float>(scrH)));
    DrawRectangle(0, scanY, scrW, 2, Color{230, 195, 95, 22});
    // Top & bottom cinematic dark vignette strips
    DrawRectangle(0, 0, scrW, 34, Color{6, 10, 12, 195});
    DrawRectangle(0, scrH - 32, scrW, 32, Color{6, 10, 12, 210});
    DrawLine(0, 34, scrW, 34, Color{205, 170, 76, 120});
    DrawLine(0, scrH - 32, scrW, scrH - 32, Color{205, 170, 76, 120});
    // Live animated scrolling tactical ticker at bottom
    const char* ticker = TextFormat("LIVE FEED  //  %s (%s)  //  MODE: %s  //  44 WEAPONS  //  4 RECON DRONES  //  7 LANGUAGES",
                                    terrain.GetCurrentMapInfo().displayName, terrain.GetCurrentMapInfo().sizeLabel, bots.GetModeName());
    int tickW = lf::ui::MeasureTextU(ticker, 13);
    int tickX = scrW - static_cast<int>(std::fmod(animT * 58.0f, static_cast<float>(scrW + tickW)));
    lf::ui::DrawTextU(ticker, tickX, scrH - 22, 13, Color{232, 200, 110, 225});

    // Animated tactical radar widget in bottom-right of Lobby
    if (scrW > 880) {
        int radX = scrW - 92;
        int radY = scrH - 118;
        float radR = 54.0f;
        DrawCircle(radX, radY, radR, Color{10, 18, 22, 205});
        DrawCircleLines(radX, radY, radR, Color{90, 215, 145, 175});
        DrawCircleLines(radX, radY, radR * 0.55f, Color{90, 215, 145, 105});
        float swAng = animT * 2.1f;
        DrawLine(radX, radY, radX + static_cast<int>(std::cos(swAng) * radR),
                 radY + static_cast<int>(std::sin(swAng) * radR), Color{95, 250, 150, 235});
        // Pulsing contact blips
        unsigned char bp = static_cast<unsigned char>(130 + 110 * std::sin(animT * 5.0f));
        DrawCircle(radX + 18, radY - 14, 3.0f, Color{250, 92, 82, bp});
        DrawCircle(radX - 22, radY + 12, 3.0f, Color{88, 200, 255, bp});
        DrawCircle(radX + 6, radY + 24, 2.5f, Color{250, 208, 92, bp});
        lf::ui::DrawTextU("RADAR", radX - 20, radY + 58, 10, Color{110, 230, 155, 200});
    }

    // Breathing animated gold divider under title
    float divFrac = 0.55f + 0.45f * std::sin(animT * 2.4f);
    lf::ui::DrawTextU(isPause ? "MATCH PAUSED" : "COMMAND LOBBY", px + 22, py + 18, 22, kGold);
    DrawRectangle(px + 22, py + 42, static_cast<int>((panelW - 44) * divFrac), 2, kGold);
    lf::ui::DrawTextU(TextFormat("ACTIVE MAP: %s  (%s)", terrain.GetCurrentMapInfo().displayName, terrain.GetCurrentMapInfo().sizeLabel),
             px + 22, py + 46, 13, kMuted);

    float bx = static_cast<float>(px + 22);
    float bw = static_cast<float>(panelW - 44);
    float y = static_cast<float>(py + 76);

    if (DrawButton({bx, y, bw, 44}, isPause ? lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Resume) : lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Play), kBtnAccent, kBtnAccHover, 20, kGold)) {
        return MenuAction::StartOrResume;
    }
    y += 52;
    if (DrawButton({bx, y, bw * 0.48f, 38}, TextFormat("%s: %s", lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Mode), bots.GetModeName()), kBtnBase, kBtnHover, 16)) {
        return MenuAction::CycleMode;
    }
    int curFac = activeCfg_ ? activeCfg_->faction : 0;
    Color facAccent = (curFac == 0) ? Color{88, 172, 240, 255} : (curFac == 1 ? Color{220, 194, 72, 255} : Color{220, 88, 76, 255});
    if (DrawButton({bx + bw * 0.52f, y, bw * 0.48f, 38}, TextFormat("%s: %s", lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Faction), lf::core::GetFactionShort(curFac)), Color{32, 40, 48, 240}, Color{48, 60, 72, 255}, 16, facAccent)) {
        return MenuAction::CycleFaction;
    }
    y += 45;
    if (DrawButton({bx, y, bw, 38}, TextFormat("%s (%s)", lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::SelectMap), terrain.GetCurrentMapInfo().displayName), kBtnBase, kBtnHover, 17)) {
        page_ = MenuPage::Maps;
    }
    y += 45;
    if (DrawButton({bx, y, bw, 38}, TextFormat("%s (44 | %d)", lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Shop), static_cast<int>(profile.ownedWeapons.size())), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Shop;
    }
    y += 45;
    if (DrawButton({bx, y, bw, 38}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Inventory), kBtnBase, kBtnHover, 17)) {
        page_ = MenuPage::Inventory;
    }
    y += 45;
    if (DrawButton({bx, y, bw, 38}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Settings), kBtnBase, kBtnHover, 15)) {
        page_ = MenuPage::Settings;
    }
    y += 45;
    if (DrawButton({bx, y, bw, 38}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Stats), kBtnBase, kBtnHover, 17)) {
        page_ = MenuPage::Stats;
    }
    y += 45;
    if (DrawButton({bx, y, bw, 36}, TextFormat("%s: %s", lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Language), lf::core::GetLanguageName(activeCfg_ ? activeCfg_->language : 0)),
                   Color{32, 54, 68, 240}, Color{48, 82, 102, 255}, 15, kCyan)) {
        if (activeCfg_) activeCfg_->language = (activeCfg_->language + 1) % lf::core::kLangCount;
        return MenuAction::ApplyGraphics;
    }
    y += 42;
    if (DrawButton({bx, y, bw, 38}, TextFormat("NET: %s", net.GetModeLabel()), kBtnBase, kBtnHover, 16)) {
        return MenuAction::ToggleOnline;
    }
    y += 48;
    if (isPause) {
        if (DrawButton({bx, y, bw, 38}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::ReturnLobby), Color{74, 58, 30, 240}, Color{112, 86, 42, 255}, 17)) {
            page_ = MenuPage::Main;
            return MenuAction::ReturnToLobby;
        }
        y += 45;
    }
    if (DrawButton({bx, y, bw, 38}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Exit), kBtnDanger, kBtnDangHover, 17)) {
        return MenuAction::ExitGame;
    }

    // Right-side tactical briefing card
    int w = GetScreenWidth();
    if (w > 860) {
        int cw = 370;
        int cx = w - cw - 28;
        int cy = py;
        const auto& info = terrain.GetCurrentMapInfo();
        DrawRectangle(cx, cy, cw, 210, kPanelBg);
        DrawRectangleLines(cx, cy, cw, 210, Color{88, 108, 110, 170});
        lf::ui::DrawTextU(info.displayName, cx + 20, cy + 16, 24, kGold);
        lf::ui::DrawTextU(info.region, cx + 20, cy + 44, 14, kCyan);
        lf::ui::DrawTextU(TextFormat("Scale: %s", info.sizeLabel), cx + 20, cy + 72, 15, RAYWHITE);
        lf::ui::DrawTextU("Key Landmarks:", cx + 20, cy + 98, 14, kMuted);
        lf::ui::DrawTextU(info.landmarks, cx + 20, cy + 118, 13, RAYWHITE);
        lf::ui::DrawTextU(TextFormat("LOD Detail Budget:"), cx + 20, cy + 148, 13, kMuted);
        lf::ui::DrawTextU(TextFormat("Buildings %dK | Vehicles %dK | World %dK",
                            info.buildingDetailBudget / 1000,
                            info.vehicleDetailBudget / 1000,
                            info.worldDetailBudget / 1000),
                 cx + 20, cy + 168, 14, kGreenOk);
    }

    return MenuAction::None;
}

MenuAction MenuScreen::DrawMapsPage(const lf::world::Terrain& terrain) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    int panelW = std::min(1080, w - 56);
    int panelH = std::min(520, h - 130);
    int px = (w - panelW) / 2;
    int py = std::max(72, (h - panelH) / 2);

    DrawRectangle(px, py, panelW, panelH, kPanelBg);
    DrawRectangleLines(px, py, panelW, panelH, kGoldDim);

    lf::ui::DrawTextU("SELECT THEATER OF OPERATIONS", px + 26, py + 20, 24, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 140), static_cast<float>(py + 16), 114, 34}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Back), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Main;
    }

    const auto& maps = lf::world::Terrain::GetAvailableMaps();
    int gap = 18;
    int cardW = (panelW - 52 - gap * 2) / 3;
    int cardH = panelH - 96;

    for (int i = 0; i < 3 && i < static_cast<int>(maps.size()); ++i) {
        const auto& m = maps[i];
        int cx = px + 26 + i * (cardW + gap);
        int cy = py + 72;
        bool active = (terrain.GetMapId() == m.id);

        DrawRectangle(cx, cy, cardW, cardH, active ? Color{28, 38, 36, 245} : kCardBg);
        DrawRectangleLines(cx, cy, cardW, cardH, active ? kGold : Color{90, 108, 110, 170});

        // Stylized tactical map header graphic
        Color skyTone = (i == 0) ? Color{68, 76, 82, 255} : (i == 1 ? Color{54, 86, 108, 255} : Color{78, 74, 68, 255});
        DrawRectangle(cx + 12, cy + 12, cardW - 24, 128, skyTone);
        // Silhouette skyline
        DrawRectangle(cx + 26, cy + 84, 36, 56, Color{34, 38, 40, 255});
        DrawRectangle(cx + 68, cy + 62, 42, 78, Color{28, 32, 34, 255});
        DrawRectangle(cx + 118, cy + 92, 54, 48, Color{42, 42, 40, 255});
        DrawRectangle(cx + cardW - 68, cy + 44, 12, 96, Color{36, 34, 34, 255}); // smokestack
        DrawRectangle(cx + cardW - 68, cy + 48, 12, 6, Color{188, 56, 48, 255});
        if (i == 1) DrawRectangle(cx + 12, cy + 122, cardW - 24, 18, Color{36, 98, 138, 255}); // Azov Sea
        if (i == 0) DrawRectangle(cx + cardW / 2 - 12, cy + 12, 24, 128, Color{46, 94, 118, 200}); // Bakhmutka River

        lf::ui::DrawTextU(m.displayName, cx + 16, cy + 152, 24, active ? kGold : RAYWHITE);
        lf::ui::DrawTextU(m.region, cx + 16, cy + 180, 14, kCyan);
        lf::ui::DrawTextU(TextFormat("Scale: %s", m.sizeLabel), cx + 16, cy + 206, 15, RAYWHITE);
        lf::ui::DrawTextU("Landmarks:", cx + 16, cy + 234, 13, kMuted);
        lf::ui::DrawTextU(m.landmarks, cx + 16, cy + 252, 13, RAYWHITE);

        lf::ui::DrawTextU(TextFormat("Buildings: %dK detail", m.buildingDetailBudget / 1000), cx + 16, cy + 292, 13, kGreenOk);
        lf::ui::DrawTextU(TextFormat("Vehicles:  %dK detail", m.vehicleDetailBudget / 1000), cx + 16, cy + 312, 13, kGreenOk);
        lf::ui::DrawTextU(TextFormat("World:     %dK detail", m.worldDetailBudget / 1000), cx + 16, cy + 332, 13, kGreenOk);

        Rectangle btn{static_cast<float>(cx + 16), static_cast<float>(cy + cardH - 52), static_cast<float>(cardW - 32), 38};
        if (DrawButton(btn, active ? "SELECTED" : "SELECT MAP",
                       active ? kBtnAccent : kBtnBase, kBtnAccHover, 16, active ? kGold : Color{120, 140, 142, 180})) {
            pendingMapId_ = m.id;
            page_ = MenuPage::Main;
            return MenuAction::SelectMap;
        }
    }
    return MenuAction::None;
}

MenuAction MenuScreen::DrawShopPage(lf::core::PlayerProfile& profile,
                                     lf::gameplay::Player& player,
                                     lf::gameplay::WeaponSystem& weapons) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    int panelW = std::min(1120, w - 48);
    int panelH = std::min(560, h - 120);
    int px = (w - panelW) / 2;
    int py = std::max(68, (h - panelH) / 2);

    DrawRectangle(px, py, panelW, panelH, kPanelBg);
    DrawRectangleLines(px, py, panelW, panelH, kGoldDim);

    lf::ui::DrawTextU(TextFormat("ARSENAL SHOP  |  44 WEAPONS  |  CREDITS: $%d", player.GetCredits()), px + 24, py + 18, 22, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 110, 34}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Back), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Main;
    }

    // Category tabs
    const char* cats[7] = {"AR (10)", "SMG (7)", "SG (5)", "SNP (8)", "LMG (5)", "PST (5)", "AT (4)"};
    float tx = static_cast<float>(px + 24);
    float tw = static_cast<float>((panelW - 48 - 6 * 6) / 7);
    for (int i = 0; i < 7; ++i) {
        bool act = (shopCategory_ == i);
        if (DrawButton({tx + i * (tw + 6), static_cast<float>(py + 60), tw, 32},
                       cats[i], act ? kBtnAccent : kBtnBase, act ? kBtnAccHover : kBtnHover, 14, act ? kGold : Color{110, 128, 130, 160})) {
            shopCategory_ = i;
            shopScroll_ = 0;
        }
    }

    // Gather weapons in selected category
    std::vector<const lf::gameplay::WeaponDef*> list;
    for (const auto& d : weapons.GetCatalog()) {
        if (static_cast<int>(d.category) == shopCategory_) list.push_back(&d);
    }

    constexpr int cols = 2;
    constexpr int rows = 3;
    constexpr int perPage = cols * rows;
    int totalPages = std::max(1, (static_cast<int>(list.size()) + perPage - 1) / perPage);
    shopScroll_ = std::clamp(shopScroll_, 0, totalPages - 1);

    int gap = 14;
    int cardW = (panelW - 48 - gap) / cols;
    int cardH = 122;
    int startIdx = shopScroll_ * perPage;

    for (int i = 0; i < perPage && startIdx + i < static_cast<int>(list.size()); ++i) {
        const auto* d = list[startIdx + i];
        int col = i % cols;
        int row = i / cols;
        int cx = px + 24 + col * (cardW + gap);
        int cy = py + 106 + row * (cardH + gap);

        bool owned = profile.OwnsWeapon(d->id);
        int eqSlot = weapons.FindEquippedSlot(d->id);

        DrawRectangle(cx, cy, cardW, cardH, kCardBg);
        DrawRectangleLines(cx, cy, cardW, cardH, eqSlot >= 0 ? kGold : (owned ? kGreenOk : Color{86, 102, 104, 160}));

        lf::ui::DrawTextU(d->name, cx + 14, cy + 10, 19, RAYWHITE);
        const char* badge = eqSlot >= 0 ? TextFormat("SLOT %d", eqSlot + 1) : (owned ? "OWNED" : TextFormat("$%d", d->price));
        Color badgeCol = eqSlot >= 0 ? kGold : (owned ? kGreenOk : kCyan);
        int bw = lf::ui::MeasureTextU(badge, 16);
        lf::ui::DrawTextU(badge, cx + cardW - bw - 14, cy + 12, 16, badgeCol);

        lf::ui::DrawTextU(TextFormat("DMG %.0f   RPM %.0f   MAG %d/%d", d->damage * d->pellets, d->fireRate * 60.0f, d->magSize, d->maxReserve),
                 cx + 14, cy + 36, 13, kMuted);

        lf::ui::DrawTextU("DMG", cx + 14, cy + 58, 12, kMuted);
        DrawStatBar(cx + 52, cy + 60, 140, 8, (d->damage * d->pellets) / 160.0f, Color{230, 124, 62, 255});
        lf::ui::DrawTextU("SPD", cx + 14, cy + 74, 12, kMuted);
        DrawStatBar(cx + 52, cy + 76, 140, 8, d->muzzleSpeed / 420.0f, kCyan);
        lf::ui::DrawTextU("ROF", cx + 14, cy + 90, 12, kMuted);
        DrawStatBar(cx + 52, cy + 92, 140, 8, d->fireRate / 18.0f, kGreenOk);

        Rectangle actionBtn{static_cast<float>(cx + cardW - 150), static_cast<float>(cy + cardH - 42), 136, 30};
        if (!owned) {
            bool canBuy = (player.GetCredits() >= d->price);
            if (DrawButton(actionBtn, TextFormat("BUY $%d", d->price),
                           canBuy ? kBtnAccent : Color{48, 48, 50, 220},
                           canBuy ? kBtnAccHover : Color{58, 58, 60, 220}, 14)) {
                weapons.BuyWeapon(d->id, player, profile);
            }
        } else if (eqSlot < 0) {
            if (DrawButton(actionBtn, "EQUIP TO ACTIVE", kBtnBase, kBtnHover, 13)) {
                weapons.EquipWeaponToSlot(d->id, weapons.GetCurrentIndex(), profile);
            }
        } else {
            DrawButton(actionBtn, "EQUIPPED", Color{36, 82, 54, 230}, Color{36, 82, 54, 230}, 13, kGreenOk);
        }
    }

    // Pagination + quick supply row
    int botY = py + panelH - 46;
    if (DrawButton({static_cast<float>(px + 24), static_cast<float>(botY), 100, 32}, "< PREV", kBtnBase, kBtnHover, 14)) {
        shopScroll_ = std::max(0, shopScroll_ - 1);
    }
    lf::ui::DrawTextU(TextFormat("Page %d / %d", shopScroll_ + 1, totalPages), px + 140, botY + 8, 15, RAYWHITE);
    if (DrawButton({static_cast<float>(px + 230), static_cast<float>(botY), 100, 32}, "NEXT >", kBtnBase, kBtnHover, 14)) {
        shopScroll_ = std::min(totalPages - 1, shopScroll_ + 1);
    }

    if (DrawButton({static_cast<float>(px + panelW - 356), static_cast<float>(botY), 160, 32}, "REFILL AMMO ($100)", kBtnBase, kBtnHover, 13)) {
        if (player.SpendCredits(100)) { weapons.RefillAmmo(); profile.savedCredits = player.GetCredits(); }
    }
    if (DrawButton({static_cast<float>(px + panelW - 184), static_cast<float>(botY), 160, 32}, "MEDKIT ($120)", kBtnBase, kBtnHover, 13)) {
        if (player.BuyMedicalSupplies()) { profile.savedCredits = player.GetCredits(); }
    }
    return MenuAction::None;
}

MenuAction MenuScreen::DrawInventoryPage(lf::core::PlayerProfile& profile,
                                          lf::gameplay::Player& player,
                                          lf::gameplay::WeaponSystem& weapons) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    int panelW = std::min(1080, w - 48);
    int panelH = std::min(540, h - 120);
    int px = (w - panelW) / 2;
    int py = std::max(68, (h - panelH) / 2);

    DrawRectangle(px, py, panelW, panelH, kPanelBg);
    DrawRectangleLines(px, py, panelW, panelH, kGoldDim);

    lf::ui::DrawTextU("INVENTORY & LOADOUT (7 SLOTS)", px + 24, py + 18, 22, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 110, 34}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Back), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Main;
    }

    // Left column: 7 loadout slots
    int leftW = 340;
    lf::ui::DrawTextU("ACTIVE LOADOUT (Select slot to replace):", px + 24, py + 62, 14, kMuted);
    for (int i = 0; i < 7; ++i) {
        bool sel = (selectedSlot_ == i);
        const auto& slot = weapons.GetSlot(i);
        const char* name = slot.def ? slot.def->name : "Empty";
        const char* cat = slot.def ? lf::gameplay::GetCategoryShortName(slot.def->category) : "-";
        Rectangle r{static_cast<float>(px + 24), static_cast<float>(py + 88 + i * 54), static_cast<float>(leftW), 46};
        if (DrawButton(r, TextFormat("[%d] %s  (%s)", i + 1, name, cat), sel ? kBtnAccent : kCardBg, kBtnHover, 15, sel ? kGold : Color{86, 102, 104, 160})) {
            selectedSlot_ = i;
        }
    }

    lf::ui::DrawTextU(TextFormat("Bandages: %d   Morphine: %d   Credits: $%d",
                        player.GetBandages(), player.GetMorphine(), player.GetCredits()),
             px + 24, py + panelH - 40, 15, kGreenOk);

    // Right column: Owned weapons grid
    int rx = px + 24 + leftW + 24;
    int rw = panelW - 48 - leftW - 24;
    lf::ui::DrawTextU(TextFormat("OWNED WEAPONS (%d / 44)  ->  Click to equip in Slot %d",
                        static_cast<int>(profile.ownedWeapons.size()), selectedSlot_ + 1),
             rx, py + 62, 14, kCyan);

    int perPage = 8;
    int totalPages = std::max(1, (static_cast<int>(profile.ownedWeapons.size()) + perPage - 1) / perPage);
    invScroll_ = std::clamp(invScroll_, 0, totalPages - 1);
    int start = invScroll_ * perPage;

    for (int i = 0; i < perPage && start + i < static_cast<int>(profile.ownedWeapons.size()); ++i) {
        const auto* d = weapons.FindWeaponDef(profile.ownedWeapons[start + i]);
        if (!d) continue;
        int col = i % 2;
        int row = i / 2;
        int cw = (rw - 12) / 2;
        int cx = rx + col * (cw + 12);
        int cy = py + 88 + row * 94;
        int eqSlot = weapons.FindEquippedSlot(d->id);

        DrawRectangle(cx, cy, cw, 84, kCardBg);
        DrawRectangleLines(cx, cy, cw, 84, eqSlot >= 0 ? kGold : Color{86, 102, 104, 160});
        lf::ui::DrawTextU(d->name, cx + 12, cy + 10, 18, RAYWHITE);
        lf::ui::DrawTextU(TextFormat("%s | DMG %.0f | MAG %d", lf::gameplay::GetCategoryShortName(d->category), d->damage * d->pellets, d->magSize),
                 cx + 12, cy + 34, 13, kMuted);

        Rectangle eqBtn{static_cast<float>(cx + 12), static_cast<float>(cy + 52), static_cast<float>(cw - 24), 24};
        if (DrawButton(eqBtn, eqSlot == selectedSlot_ ? "EQUIPPED HERE" : TextFormat("EQUIP TO SLOT %d", selectedSlot_ + 1),
                       eqSlot == selectedSlot_ ? Color{36, 82, 54, 240} : kBtnBase, kBtnHover, 12)) {
            weapons.EquipWeaponToSlot(d->id, selectedSlot_, profile);
        }
    }

    int botY = py + panelH - 46;
    // Buyable Observation Drone Fleet bar (non-weaponized recon UAVs)
    {
        int dy = botY + 42;
        lf::ui::DrawTextU("RECON DRONES (BUY / EQUIP):", px + 24, dy + 6, 13, kCyan);
        const auto& dcat = lf::gameplay::GetDroneCatalog();
        float dx = static_cast<float>(px + 250);
        float dw = static_cast<float>((panelW - 274) / static_cast<int>(dcat.size()) - 6);
        for (const auto& dm : dcat) {
            bool owned = profile.OwnsDrone(dm.id);
            bool eq = (profile.selectedDrone == dm.id);
            const char* lbl = eq ? TextFormat("%s [ON]", dm.name)
                            : (owned ? dm.name : TextFormat("%s $%d", dm.name, dm.price));
            if (DrawButton({dx, static_cast<float>(dy), dw, 28}, lbl,
                           eq ? Color{34, 96, 62, 240} : (owned ? kBtnBase : Color{54, 46, 28, 240}),
                           kBtnHover, 11, eq ? kGreenOk : (owned ? kCyan : kGold))) {
                if (!owned && player.SpendCredits(dm.price)) {
                    profile.AddOwnedDrone(dm.id);
                    profile.selectedDrone = dm.id;
                    lf::core::SaveProfile("profile.json", profile);
                } else if (owned) {
                    profile.selectedDrone = dm.id;
                    lf::core::SaveProfile("profile.json", profile);
                }
            }
            dx += dw + 6;
        }
    }

    if (DrawButton({static_cast<float>(rx), static_cast<float>(botY), 96, 32}, "< PREV", kBtnBase, kBtnHover, 14)) {
        invScroll_ = std::max(0, invScroll_ - 1);
    }
    lf::ui::DrawTextU(TextFormat("Page %d / %d", invScroll_ + 1, totalPages), rx + 112, botY + 8, 15, RAYWHITE);
    if (DrawButton({static_cast<float>(rx + 210), static_cast<float>(botY), 96, 32}, "NEXT >", kBtnBase, kBtnHover, 14)) {
        invScroll_ = std::min(totalPages - 1, invScroll_ + 1);
    }
    return MenuAction::None;
}

MenuAction MenuScreen::DrawSettingsPage(lf::core::GameConfig& cfg, const lf::net::NetworkClient& net) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    int panelW = std::min(880, w - 48);
    int panelH = std::min(540, h - 120);
    int px = (w - panelW) / 2;
    int py = std::max(68, (h - panelH) / 2);

    DrawRectangle(px, py, panelW, panelH, kPanelBg);
    DrawRectangleLines(px, py, panelW, panelH, kGoldDim);

    lf::ui::DrawTextU("SETTINGS", px + 26, py + 18, 24, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 110, 34}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Back), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Main;
        return MenuAction::ApplyGraphics;
    }

    // 4 clean tabs
    const char* tabs[4] = {"GRAPHICS", "AUDIO", "CONTROLS", "HUD & GAMEPLAY"};
    float tw = static_cast<float>((panelW - 52 - 18) / 4);
    for (int i = 0; i < 4; ++i) {
        bool act = (settingsTab_ == i);
        if (DrawButton({static_cast<float>(px + 26 + i * (tw + 6)), static_cast<float>(py + 62), tw, 36},
                       tabs[i], act ? kBtnAccent : kBtnBase, act ? kBtnAccHover : kBtnHover, 15, act ? kGold : Color{110, 128, 130, 160})) {
            settingsTab_ = i;
        }
    }

    float lx = static_cast<float>(px + 26);
    float lw = static_cast<float>(panelW - 52);
    float y = static_cast<float>(py + 116);
    MenuAction ret = MenuAction::None;

    if (settingsTab_ == 0) {
        // Graphics
        if (DrawButton({lx, y, lw, 38}, TextFormat("%s:  %s", lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Language), lf::core::GetLanguageName(activeCfg_ ? activeCfg_->language : 0)),
                       Color{32, 54, 68, 240}, Color{48, 82, 102, 255}, 15, kCyan)) {
            cfg.language = (cfg.language + 1) % lf::core::kLangCount;
        }
        y += 44;
        if (DrawButton({lx, y, lw, 40}, TextFormat("GRAPHICS PRESET:  %s  (click to cycle)", cfg.GetPresetName()), kBtnBase, kBtnHover, 16)) {
            cfg.ApplyPreset((cfg.graphicsPreset + 1) % 5);
            ret = MenuAction::ApplyGraphics;
        }
        y += 50;
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 40, kCardBg);
        lf::ui::DrawTextU(TextFormat("FPS Limit: %s", cfg.targetFps == 0 ? "UNCAPPED" : TextFormat("%d FPS", cfg.targetFps)),
                 static_cast<int>(lx + 14), static_cast<int>(y + 11), 16, RAYWHITE);
        if (DrawButton({lx + lw - 190, y + 5, 180, 30}, "CYCLE FPS LIMIT", kBtnBase, kBtnHover, 14)) {
            static const int fpsOpts[] = {30, 60, 120, 144, 0};
            int idx = 1;
            for (int i = 0; i < 5; ++i) if (fpsOpts[i] == cfg.targetFps) idx = i;
            cfg.targetFps = fpsOpts[(idx + 1) % 5];
            ret = MenuAction::ApplyGraphics;
        }
        y += 50;
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 40, kCardBg);
        lf::ui::DrawTextU(TextFormat("Draw Distance: %.0f m", cfg.drawDistance), static_cast<int>(lx + 14), static_cast<int>(y + 11), 16, RAYWHITE);
        if (DrawButton({lx + lw - 150, y + 5, 64, 30}, "-", kBtnBase, kBtnHover, 18)) cfg.drawDistance = std::max(250.0f, cfg.drawDistance - 60.0f);
        if (DrawButton({lx + lw - 76,  y + 5, 64, 30}, "+", kBtnBase, kBtnHover, 18)) cfg.drawDistance = std::min(1500.0f, cfg.drawDistance + 60.0f);
        y += 50;
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 40, kCardBg);
        lf::ui::DrawTextU(TextFormat("Field of View (FOV): %.0f deg", cfg.fov), static_cast<int>(lx + 14), static_cast<int>(y + 11), 16, RAYWHITE);
        if (DrawButton({lx + lw - 150, y + 5, 64, 30}, "-", kBtnBase, kBtnHover, 18)) cfg.fov = std::max(60.0f, cfg.fov - 4.0f);
        if (DrawButton({lx + lw - 76,  y + 5, 64, 30}, "+", kBtnBase, kBtnHover, 18)) cfg.fov = std::min(110.0f, cfg.fov + 4.0f);
        y += 50;
        if (DrawToggleRow({lx, y, lw, 38}, "Dynamic LOD (Recommended for 60 FPS)", cfg.dynamicLod)) cfg.dynamicLod = !cfg.dynamicLod;
        y += 44;
        if (DrawToggleRow({lx, y, lw, 38}, "Atmospheric Fog / Haze", cfg.fogEnabled)) cfg.fogEnabled = !cfg.fogEnabled;
        y += 44;
        if (DrawToggleRow({lx, y, lw, 38}, "Building Outlines / Shadows", cfg.shadowsEnabled)) cfg.shadowsEnabled = !cfg.shadowsEnabled;
        y += 44;
        if (DrawToggleRow({lx, y, lw, 38}, "Show FPS Counter", cfg.showFps)) cfg.showFps = !cfg.showFps;
    } else if (settingsTab_ == 1) {
        // Audio
        auto volRow = [&](const char* name, float& val) {
            DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 46, kCardBg);
            lf::ui::DrawTextU(TextFormat("%s: %.0f%%", name, val * 100.0f), static_cast<int>(lx + 14), static_cast<int>(y + 14), 17, RAYWHITE);
            DrawStatBar(static_cast<int>(lx + 240), static_cast<int>(y + 18), static_cast<int>(lw - 430), 10, val, kGreenOk);
            if (DrawButton({lx + lw - 156, y + 7, 68, 32}, "-", kBtnBase, kBtnHover, 20)) val = std::max(0.0f, val - 0.1f);
            if (DrawButton({lx + lw - 78,  y + 7, 68, 32}, "+", kBtnBase, kBtnHover, 20)) val = std::min(1.0f, val + 0.1f);
            y += 60;
        };
        volRow("Master Volume", cfg.masterVolume);
        volRow("Gunshots / SFX", cfg.sfxVolume);
        volRow("Ambient / Wind", cfg.ambientVolume);
        lf::ui::DrawTextU(TextFormat("Network Broker: %s  |  Topic: %s", net.GetStatus().brokerUrl.c_str(), net.GetStatus().topicPrefix.c_str()),
                 static_cast<int>(lx), static_cast<int>(y + 20), 13, kMuted);
    } else if (settingsTab_ == 2) {
        // Controls
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 44, kCardBg);
        lf::ui::DrawTextU(TextFormat("Mouse Sensitivity: %.4f", cfg.mouseSensitivity), static_cast<int>(lx + 14), static_cast<int>(y + 13), 16, RAYWHITE);
        if (DrawButton({lx + lw - 156, y + 6, 68, 32}, "-", kBtnBase, kBtnHover, 20)) cfg.mouseSensitivity = std::max(0.0005f, cfg.mouseSensitivity - 0.0005f);
        if (DrawButton({lx + lw - 78,  y + 6, 68, 32}, "+", kBtnBase, kBtnHover, 20)) cfg.mouseSensitivity = std::min(0.015f, cfg.mouseSensitivity + 0.0005f);
        y += 54;
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 44, kCardBg);
        lf::ui::DrawTextU(TextFormat("ADS Sensitivity Multiplier: %.2fx", cfg.adsSensitivity), static_cast<int>(lx + 14), static_cast<int>(y + 13), 16, RAYWHITE);
        if (DrawButton({lx + lw - 156, y + 6, 68, 32}, "-", kBtnBase, kBtnHover, 20)) cfg.adsSensitivity = std::max(0.15f, cfg.adsSensitivity - 0.05f);
        if (DrawButton({lx + lw - 78,  y + 6, 68, 32}, "+", kBtnBase, kBtnHover, 20)) cfg.adsSensitivity = std::min(1.50f, cfg.adsSensitivity + 0.05f);
        y += 54;
        if (DrawToggleRow({lx, y, lw, 40}, "Invert Y Axis", cfg.invertY)) cfg.invertY = !cfg.invertY;
        y += 48;
        if (DrawToggleRow({lx, y, lw, 40}, "Auto-Sprint", cfg.autoSprint)) cfg.autoSprint = !cfg.autoSprint;
        y += 48;
        if (DrawToggleRow({lx, y, lw, 40}, "Toggle ADS (Instead of Hold)", cfg.toggleAds)) cfg.toggleAds = !cfg.toggleAds;
        y += 48;
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 44, kCardBg);
        lf::ui::DrawTextU(TextFormat("Mobile Touch Controls Scale: %.1fx", cfg.touchScale), static_cast<int>(lx + 14), static_cast<int>(y + 13), 16, RAYWHITE);
        if (DrawButton({lx + lw - 156, y + 6, 68, 32}, "-", kBtnBase, kBtnHover, 20)) cfg.touchScale = std::max(0.6f, cfg.touchScale - 0.1f);
        if (DrawButton({lx + lw - 78,  y + 6, 68, 32}, "+", kBtnBase, kBtnHover, 20)) cfg.touchScale = std::min(1.5f, cfg.touchScale + 0.1f);
    } else {
        // HUD & Gameplay
        const char* styles[4] = {"CROSS", "DOT", "CIRCLE", "TACTICAL"};
        const char* colors[5] = {"GREEN", "CYAN", "AMBER", "RED", "WHITE"};
        if (DrawButton({lx, y, lw, 42}, TextFormat("Crosshair Style: %s", styles[cfg.crosshairStyle % 4]), kBtnBase, kBtnHover, 16)) {
            cfg.crosshairStyle = (cfg.crosshairStyle + 1) % 4;
        }
        y += 52;
        if (DrawButton({lx, y, lw, 42}, TextFormat("Crosshair Color: %s", colors[cfg.crosshairColor % 5]), kBtnBase, kBtnHover, 16)) {
            cfg.crosshairColor = (cfg.crosshairColor + 1) % 5;
        }
        y += 52;
        if (DrawToggleRow({lx, y, lw, 40}, "Show Tactical Minimap", cfg.showMinimap)) cfg.showMinimap = !cfg.showMinimap;
        y += 48;
        if (DrawToggleRow({lx, y, lw, 40}, "Show Killfeed", cfg.showKillfeed)) cfg.showKillfeed = !cfg.showKillfeed;
        y += 48;
        if (DrawToggleRow({lx, y, lw, 40}, "Show Damage & Score Popups", cfg.showDamageNumbers)) cfg.showDamageNumbers = !cfg.showDamageNumbers;
        y += 48;
        if (DrawToggleRow({lx, y, lw, 40}, "Show Detail / LOD Telemetry Overlay", cfg.showTelemetry)) cfg.showTelemetry = !cfg.showTelemetry;
    }

    return ret;
}

MenuAction MenuScreen::DrawStatsPage(const lf::core::PlayerProfile& profile, const lf::gameplay::WeaponSystem& weapons) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    int panelW = std::min(820, w - 48);
    int panelH = std::min(510, h - 120);
    int px = (w - panelW) / 2;
    int py = std::max(68, (h - panelH) / 2);

    DrawRectangle(px, py, panelW, panelH, kPanelBg);
    DrawRectangleLines(px, py, panelW, panelH, kGoldDim);

    lf::ui::DrawTextU("CAREER STATS & ACHIEVEMENTS", px + 26, py + 18, 22, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 110, 34}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Back), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Main;
    }

    float kd = profile.totalDeaths > 0 ? static_cast<float>(profile.totalKills) / profile.totalDeaths : static_cast<float>(profile.totalKills);
    DrawRectangle(px + 26, py + 68, panelW - 52, 108, kCardBg);
    lf::ui::DrawTextU(TextFormat("Kills: %d      Deaths: %d      K/D: %.2f", profile.totalKills, profile.totalDeaths, kd), px + 44, py + 84, 18, RAYWHITE);
    lf::ui::DrawTextU(TextFormat("Total Score: %d      Best Streak: %d      Matches: %d", profile.totalScore, std::max(profile.bestStreak, weapons.GetBestStreak()), profile.matchesPlayed), px + 44, py + 114, 17, kCyan);
    lf::ui::DrawTextU(TextFormat("Headshots: %d      Credits: $%d      Owned Weapons: %d/44", profile.totalHeadshots, profile.savedCredits, static_cast<int>(profile.ownedWeapons.size())), px + 44, py + 142, 16, kGreenOk);

    auto drawAch = [&](int x, int y, const char* label, bool unlocked) {
        Color c = unlocked ? kGreenOk : Color{110, 118, 120, 180};
        DrawRectangle(x, y, 360, 32, Color{22, 28, 30, 230});
        DrawRectangleLines(x, y, 360, 32, c);
        lf::ui::DrawTextU(unlocked ? "[OK]" : "[  ]", x + 10, y + 8, 14, c);
        lf::ui::DrawTextU(label, x + 56, y + 8, 14, unlocked ? RAYWHITE : kMuted);
    };

    int ay = py + 198;
    drawAch(px + 26,  ay,       "First Blood (1 kill)",         profile.achFirstBlood);
    drawAch(px + 414, ay,       "Sharpshooter (5 headshots)",   profile.achSharpshooter);
    drawAch(px + 26,  ay + 44,  "Veteran (25 kills)",           profile.achVeteran);
    drawAch(px + 414, ay + 44,  "Legend (100 kills)",           profile.achLegend);
    drawAch(px + 26,  ay + 88,  "Wave Survivor (Wave 3+)",      profile.achSurvivor);
    drawAch(px + 414, ay + 88,  "Drone Pilot (1 blast kill)",   profile.achDronePilot);
    drawAch(px + 26,  ay + 132, "Quartermaster ($1000+)",       profile.achQuartermaster);
    drawAch(px + 414, ay + 132, "Arsenal Master (12 weapons)",  profile.achArsenalMaster);
    drawAch(px + 26,  ay + 176, "Collector (25+ weapons)",      profile.achCollector);

    return MenuAction::None;
}

} // namespace lf::ui
