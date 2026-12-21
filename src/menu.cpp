#include "ui_font.hpp"
#include "ui_system_v32.hpp"
#include <cmath>
#include "menu.hpp"
#include "vehicles.hpp"
#include "i18n.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>
#include <map>
#include "raymath.h"
#include "rlgl.h"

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

float g_uiScale = 1.0f;   // усе меню малюється у віртуальній висоті 720
int ViewW() { return static_cast<int>(GetScreenWidth() / g_uiScale); }
int ViewH() { return static_cast<int>(GetScreenHeight() / g_uiScale); }

bool DrawButton(Rectangle rect, const char* text, Color baseCol, Color hoverCol, int fontSize = 18, Color border = Color{90, 170, 255, 200}) {
    static std::map<uint64_t, float> anim;   // плавне підсвічування кожної кнопки
    if (anim.size() > 256) anim.clear();
    const uint64_t key = (static_cast<uint64_t>(static_cast<int>(rect.x)) << 32) ^
                         (static_cast<uint64_t>(static_cast<int>(rect.y)) << 16) ^
                         static_cast<uint64_t>(std::hash<std::string_view>{}(text ? text : ""));
    const Vector2 mp = lf::ui::UiSystemV32::GetMousePos();
    const bool hover = CheckCollisionPointRec(mp, rect);
    const bool pressed = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    float& t = anim[key];
    t += ((hover ? 1.0f : 0.0f) - t) * std::min(1.0f, GetFrameTime() * 14.0f);

    const float scale = pressed ? 0.985f : 1.0f;
    const float rw = rect.width * scale;
    const float rh = rect.height * scale;
    Rectangle r{rect.x + (rect.width - rw) * 0.5f, rect.y + (rect.height - rh) * 0.5f, rw, rh};
    DrawRectangleRounded({r.x, r.y + 4, r.width, r.height}, 0.3f, 12, Color{0, 0, 0, 90});
    if (t > 0.02f) DrawRectangleRounded({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.34f, 12, Fade(border, 0.22f * t));
    DrawRectangleRounded(r, 0.14f, 8, ColorLerp(baseCol, hoverCol, t));
    DrawRectangleGradientV(static_cast<int>(r.x + 8), static_cast<int>(r.y + 2), static_cast<int>(r.width - 16),
                           static_cast<int>(r.height * 0.45f), Color{255, 255, 255, 30}, Color{255, 255, 255, 0});
    DrawRectangleRoundedLinesEx(r, 0.3f, 12, 1.5f, ColorLerp(Fade(border, 0.25f), border, t));
    DrawRectangleRounded({r.x + 6, r.y + r.height * 0.22f, 3.0f + 2.0f * t, r.height * 0.56f}, 1.0f, 6, border);

    int size = fontSize;
    while (size > 10 && lf::ui::MeasureTextU(text, size) > r.width - 24) --size;
    const int tx = static_cast<int>(r.x + (r.width - lf::ui::MeasureTextU(text, size)) * 0.5f);
    const int ty = static_cast<int>(r.y + (r.height - size) * 0.5f);
    lf::ui::DrawTextU(text, tx + 1, ty + 2, size, Color{0, 0, 0, 150});
    lf::ui::DrawTextU(text, tx, ty, size, RAYWHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// Фон: наша карта в теплому світлі заходу сонця
void DrawBackdrop(bool isPause, bool mainPage) {
    const int w = ViewW(), h = ViewH();
    const float pulse = 1.0f + 0.04f * std::sin(static_cast<float>(GetTime()) * 0.7f);
    DrawRectangle(0, 0, w, h, Color{40, 16, 4, static_cast<unsigned char>(isPause ? 120 : 30)});
    DrawCircleGradient(static_cast<int>(w * 0.68f), static_cast<int>(h * 0.16f), h * 0.85f * pulse,
                       Color{255, 214, 120, 130}, Color{255, 140, 40, 0});
    DrawRectangleGradientH(0, 0, w, h, Color{22, 10, 4, 190}, Color{22, 10, 4, static_cast<unsigned char>(mainPage ? 0 : 170)});
    DrawRectangleGradientV(0, h - 240, w, 240, Color{14, 6, 2, 0}, Color{14, 6, 2, 225});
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

void MenuScreen::SetPage(MenuPage p) {
    if (page_ != p) {
        page_ = p;
        pageAnim_ = 0.0f;
        uiClickPending_ = true;
        if (p == MenuPage::Inventory) inventoryV29_.OnOpen();
        if (p == MenuPage::Shop) shopV30_.OnOpen();
        if (p == MenuPage::CharacterEditor) charEditorV31_.OnOpen();
    }
}

bool MenuScreen::ConsumeUiAudio(bool& outHover, bool& outClick, bool& outBack) {
    outHover = uiHoverPending_;
    outClick = uiClickPending_;
    outBack = uiBackPending_;
    uiHoverPending_ = false;
    uiClickPending_ = false;
    uiBackPending_ = false;
    return outHover || outClick || outBack;
}

void MenuScreen::DrawTacticalAvatar(int x, int y, int size, int avatarId) const {
    static constexpr Color kBgCols[6] = {
        {34, 52, 42, 255}, {32, 48, 66, 255}, {58, 44, 30, 255},
        {48, 34, 48, 255}, {38, 46, 52, 255}, {62, 48, 34, 255}
    };
    static constexpr Color kAccCols[6] = {
        {126, 214, 134, 255}, {92, 198, 238, 255}, {245, 196, 86, 255},
        {222, 136, 176, 255}, {198, 212, 224, 255}, {240, 148, 68, 255}
    };
    int id = std::clamp(avatarId, 0, 5);
    Color bg = kBgCols[id];
    Color acc = kAccCols[id];
    DrawRectangleRounded({static_cast<float>(x), static_cast<float>(y), static_cast<float>(size), static_cast<float>(size)}, 0.16f, 8, bg);
    DrawRectangleRoundedLinesEx({static_cast<float>(x), static_cast<float>(y), static_cast<float>(size), static_cast<float>(size)}, 0.16f, 8, 2.0f, acc);
    float cx = x + size * 0.5f;
    float cy = y + size * 0.5f;
    float r = size * 0.30f;
    if (id == 0) {
        // Shield / chevron
        DrawTriangle({cx, cy - r}, {cx - r, cy + r * 0.5f}, {cx + r, cy + r * 0.5f}, acc);
        DrawCircle(static_cast<int>(cx), static_cast<int>(cy + r * 0.15f), r * 0.25f, bg);
    } else if (id == 1) {
        // Crosshair
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), r, acc);
        DrawLine(static_cast<int>(cx - r * 1.2f), static_cast<int>(cy), static_cast<int>(cx + r * 1.2f), static_cast<int>(cy), acc);
        DrawLine(static_cast<int>(cx), static_cast<int>(cy - r * 1.2f), static_cast<int>(cx), static_cast<int>(cy + r * 1.2f), acc);
    } else if (id == 2) {
        // Twin chevrons
        DrawLineEx({cx - r, cy + r * 0.2f}, {cx, cy - r * 0.6f}, 4.0f, acc);
        DrawLineEx({cx, cy - r * 0.6f}, {cx + r, cy + r * 0.2f}, 4.0f, acc);
        DrawLineEx({cx - r, cy + r * 0.7f}, {cx, cy - r * 0.1f}, 4.0f, acc);
        DrawLineEx({cx, cy - r * 0.1f}, {cx + r, cy + r * 0.7f}, 4.0f, acc);
    } else if (id == 3) {
        // Diamond
        DrawTriangle({cx, cy - r}, {cx - r, cy}, {cx + r, cy}, acc);
        DrawTriangle({cx, cy + r}, {cx + r, cy}, {cx - r, cy}, Fade(acc, 0.75f));
    } else if (id == 4) {
        // Radar ring
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), r, acc);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), r * 0.55f, Fade(acc, 0.7f));
        DrawLineEx({cx, cy}, {cx + r * 0.78f, cy - r * 0.55f}, 3.0f, acc);
    } else {
        // Wings / bar
        DrawRectangle(static_cast<int>(cx - r), static_cast<int>(cy - 5), static_cast<int>(r * 2), 10, acc);
        DrawCircle(static_cast<int>(cx), static_cast<int>(cy - r * 0.55f), r * 0.30f, acc);
        DrawCircle(static_cast<int>(cx), static_cast<int>(cy + r * 0.55f), r * 0.24f, Fade(acc, 0.8f));
    }
}

MenuAction MenuScreen::Draw(bool isPause,
                            lf::core::GameConfig& cfg,
                            lf::core::PlayerProfile& profile,
                            lf::gameplay::Player& player,
                            lf::gameplay::WeaponSystem& weapons,
                            const lf::world::Terrain& terrain,
                            const lf::gameplay::BotSystem& bots,
                            const lf::net::NetworkClient& net) {
    g_uiScale = UiSystemV32::ComputeResponsiveScale(GetScreenWidth(), GetScreenHeight(), cfg.uiScale);
    Camera2D cam{};
    cam.zoom = g_uiScale;
    UiSystemV32::SetActiveMouseScale(g_uiScale);
    BeginMode2D(cam);
    const int w = ViewW();
    // Smooth animated transition between pages
    pageAnim_ = std::min(1.0f, pageAnim_ + std::min(0.05f, GetFrameTime()) * 5.5f);
    const float ease = 1.0f - (1.0f - pageAnim_) * (1.0f - pageAnim_);

    // Sync lobby host identity
    lobby_.SyncHostPlayer(profile.callsign.empty() ? cfg.playerName : profile.callsign,
                          profile.GetLevel(), profile.avatarId);

    DrawBackdrop(isPause, page_ == MenuPage::Main);
    if (page_ != MenuPage::Main) {
        DrawRectangleGradientH(0, 0, w, 62, Color{10, 16, 24, 248}, Color{20, 32, 42, 232});
        DrawRectangleGradientH(0, 62, w, 3, kGold, kCyan);
        lf::ui::DrawTextU("FRONTLINE  //  v32", 24, 17, 26, kGold);
        const char* status = TextFormat("%s  •  Рів.%d  •  $%d  •  %s",
                                        profile.callsign.c_str(), profile.GetLevel(),
                                        player.GetCredits(), lobby_.GetServerStatusLabel());
        lf::ui::DrawTextU(status, w - lf::ui::MeasureTextU(status, 15) - 24, 23, 15, RAYWHITE);
    }

    activeCfg_ = &cfg;
    activeCredits_ = player.GetCredits();
    rlPushMatrix();
    // Keep exact 1:1 hitbox alignment during page fade transition
    MenuAction action = MenuAction::None;
    switch (page_) {
        case MenuPage::Main:      action = DrawMainPage(isPause, terrain, bots, net, profile); break;
        case MenuPage::Lobby:     action = DrawLobbyPage(cfg, profile, terrain); break;
        case MenuPage::Online:    action = DrawOnlinePage(cfg, profile, terrain, net); break;
        case MenuPage::Maps:      action = DrawMapsPage(terrain); break;
        case MenuPage::Shop: {
            bool backReq = false, weapShopReq = false, profChanged = false;
            int cred = player.GetCredits();
            shopV30_.Draw(ViewW(), ViewH(), profile, cred, inventoryV29_, backReq, weapShopReq, profChanged);
            if (cred != player.GetCredits()) player.SetCredits(cred);
            if (profChanged) action = MenuAction::SaveProfile;
            if (weapShopReq) SetPage(MenuPage::ClassicWeaponShop);
            else if (backReq) { SetPage(MenuPage::Main); action = MenuAction::SaveProfile; }
            break;
        }
        case MenuPage::ClassicWeaponShop: action = DrawShopPage(profile, player, weapons); break;
        case MenuPage::Inventory: {
            bool backReq = false, classicReq = false;
            inventoryV29_.Draw(ViewW(), ViewH(), profile, backReq, classicReq);
            if (classicReq) SetPage(MenuPage::ClassicLoadout);
            else if (backReq) { SetPage(MenuPage::Main); action = MenuAction::SaveProfile; }
            break;
        }
        case MenuPage::ClassicLoadout: action = DrawInventoryPage(profile, player, weapons); break;
        case MenuPage::Settings:  action = DrawSettingsPage(cfg, net); break;
        case MenuPage::Stats:     action = DrawStatsPage(profile, weapons); break;
        case MenuPage::CharacterEditor: {
            bool backReq = false, profChanged = false;
            charEditorV31_.Draw(ViewW(), ViewH(), profile, backReq, profChanged);
            if (profChanged) action = MenuAction::SaveProfile;
            if (backReq) SetPage(MenuPage::Stats);
            break;
        }
    }
    rlPopMatrix();
    if (ease < 0.99f) {
        DrawRectangle(0, 0, w, ViewH(), Fade(Color{6, 10, 14, 255}, (1.0f - ease) * 0.45f));
    }
    EndMode2D();
    UiSystemV32::SetActiveMouseScale(1.0f);
    return action;
}

MenuAction MenuScreen::DrawMainPage(bool isPause,
                                    const lf::world::Terrain& terrain,
                                    const lf::gameplay::BotSystem& bots,
                                    const lf::net::NetworkClient& net,
                                    const lf::core::PlayerProfile& profile) {
    (void)net;
    const int w = ViewW(), h = ViewH();
    const float t = static_cast<float>(GetTime());
    const float pulse = 0.5f + 0.5f * std::sin(t * 2.2f);
    const bool isMobile =
#if defined(PLATFORM_ANDROID)
        true;
#else
        (w < 960);
#endif

    // Subtle tactical scanlines & corner vignette
    for (int sy = 0; sy < h; sy += 6) {
        DrawRectangle(0, sy, w, 1, Color{0, 0, 0, 18});
    }
    DrawRectangleGradientH(0, 0, std::min(460, w), h, Color{8, 12, 18, 228}, Color{8, 12, 18, 0});

    // Left glassmorphic tactical sidebar
    const float sbX = 28.0f;
    const float sbW = isMobile ? 350.0f : 372.0f;
    const float sbY = 24.0f;
    const float sbH = static_cast<float>(h - 48);
    DrawRectangleRounded({sbX, sbY, sbW, sbH}, 0.04f, 10, Color{10, 16, 22, 222});
    DrawRectangleRoundedLinesEx({sbX, sbY, sbW, sbH}, 0.04f, 10, 1.5f, Fade(kGoldDim, 0.72f));
    DrawRectangle(static_cast<int>(sbX), static_cast<int>(sbY + 12), 4, static_cast<int>(sbH - 24), kGold);

    // Branding header
    lf::ui::DrawTextU("FRONTLINE", static_cast<int>(sbX + 22), static_cast<int>(sbY + 18), 40, Color{248, 240, 224, 255});
    lf::ui::DrawTextU("TACTICAL SIMULATOR  //  v27", static_cast<int>(sbX + 24), static_cast<int>(sbY + 62), 13, kGold);
    DrawRectangle(static_cast<int>(sbX + 22), static_cast<int>(sbY + 84), static_cast<int>(sbW - 44), 2, Fade(kGoldDim, 0.55f));

    // Honest online status pill
    Color stCol = (lobby_.GetServerState() == ServerInfraState::Connected) ? kGreenOk : Color{235, 164, 62, 255};
    DrawRectangleRounded({sbX + 22, sbY + 96, sbW - 44, 26}, 0.35f, 8, Color{18, 24, 30, 235});
    DrawCircle(static_cast<int>(sbX + 36), static_cast<int>(sbY + 109), 5.0f, Fade(stCol, 0.65f + 0.35f * pulse));
    lf::ui::DrawTextU(lobby_.GetServerStatusLabel(), static_cast<int>(sbX + 48), static_cast<int>(sbY + 102), 12, stCol);

    // Primary 6 buttons (exact requested set)
    const float btnX = sbX + 22;
    const float btnW = sbW - 44;
    const float btnH = isMobile ? 54.0f : 49.0f;
    const float gap = isMobile ? 9.0f : 8.0f;
    float y = sbY + 136.0f;

    if (isPause) {
        if (DrawButton({btnX, y, btnW, btnH + 4}, "ПРОДОВЖИТИ БІЙ", kBtnAccent, kBtnAccHover, 20, kGold)) {
            uiClickPending_ = true;
            return MenuAction::StartOrResume;
        }
        y += btnH + gap + 4;
    }

    if (DrawButton({btnX, y, btnW, isPause ? btnH : btnH + 5},
                   isPause ? "ЛОБІ / ОПЕРАЦІЯ" : "ГРАТИ",
                   isPause ? kBtnBase : kBtnAccent,
                   isPause ? kBtnHover : kBtnAccHover,
                   isPause ? 18 : 22, kGold)) {
        SetPage(MenuPage::Lobby);
        return MenuAction::None;
    }
    y += (isPause ? btnH : btnH + 5) + gap;

    if (DrawButton({btnX, y, btnW, btnH}, "ОНЛАЙН", Color{24, 46, 58, 242}, Color{36, 72, 92, 255}, 18, kCyan)) {
        SetPage(MenuPage::Online);
        return MenuAction::None;
    }
    y += btnH + gap;

    if (DrawButton({btnX, y, btnW, btnH}, "НАВЧАННЯ", Color{28, 56, 40, 242}, Color{40, 84, 58, 255}, 18, kGreenOk)) {
        uiClickPending_ = true;
        return MenuAction::StartTraining;
    }
    y += btnH + gap;

    if (DrawButton({btnX, y, btnW, btnH}, "НАЛАШТУВАННЯ", kBtnBase, kBtnHover, 18, Color{140, 170, 195, 220})) {
        SetPage(MenuPage::Settings);
        return MenuAction::None;
    }
    y += btnH + gap;

    if (DrawButton({btnX, y, btnW, btnH}, "ПРОФІЛЬ", kBtnBase, kBtnHover, 18, Color{180, 190, 200, 220})) {
        SetPage(MenuPage::Stats);
        return MenuAction::None;
    }
    y += btnH + gap;

    // Compact secondary row preserving Maps / Shop / Arsenal
    const float subW = (btnW - 12.0f) / 3.0f;
    if (DrawButton({btnX, y, subW, 38}, "КАРТИ", Color{22, 30, 38, 236}, Color{38, 52, 66, 255}, 14, kGoldDim)) {
        SetPage(MenuPage::Maps);
        return MenuAction::None;
    }
    if (DrawButton({btnX + subW + 6, y, subW, 38}, "МАГАЗИН", Color{22, 30, 38, 236}, Color{38, 52, 66, 255}, 14, kGoldDim)) {
        SetPage(MenuPage::Shop);
        return MenuAction::None;
    }
    if (DrawButton({btnX + (subW + 6) * 2, y, subW, 38}, "АРСЕНАЛ", Color{22, 30, 38, 236}, Color{38, 52, 66, 255}, 14, kGoldDim)) {
        SetPage(MenuPage::Inventory);
        return MenuAction::None;
    }
    y += 46.0f;

    if (isPause) {
        if (DrawButton({btnX, y, btnW, 38}, "ГОЛОВНЕ МЕНЮ", kBtnBase, kBtnHover, 15, Color{185, 160, 110, 220})) {
            uiBackPending_ = true;
            return MenuAction::ReturnToLobby;
        }
        y += 44.0f;
    }

    const float exitY = std::max(y, sbY + sbH - 58.0f);
    if (DrawButton({btnX, exitY, btnW, 44}, "ВИХІД", kBtnDanger, kBtnDangHover, 17, Color{225, 92, 86, 220})) {
        uiBackPending_ = true;
        return MenuAction::ExitGame;
    }

    // Top-right floating Operator Card
    const float cardW = 310.0f;
    const float cardX = static_cast<float>(w) - cardW - 28.0f;
    const float cardY = 24.0f;
    DrawRectangleRounded({cardX, cardY, cardW, 92}, 0.08f, 10, Color{10, 16, 22, 214});
    DrawRectangleRoundedLinesEx({cardX, cardY, cardW, 92}, 0.08f, 10, 1.5f, Fade(kCyan, 0.55f));
    DrawTacticalAvatar(static_cast<int>(cardX + 14), static_cast<int>(cardY + 14), 64, profile.avatarId);
    lf::ui::DrawTextU(profile.callsign.c_str(), static_cast<int>(cardX + 90), static_cast<int>(cardY + 14), 20, RAYWHITE);
    lf::ui::DrawTextU(TextFormat("Рів.%d • %s", profile.GetLevel(), profile.GetRankTitle()),
                      static_cast<int>(cardX + 90), static_cast<int>(cardY + 38), 14, kGold);
    DrawStatBar(static_cast<int>(cardX + 90), static_cast<int>(cardY + 60), 198, 8, profile.GetLevelProgress(), kCyan);
    lf::ui::DrawTextU(TextFormat("$%d   •   Арсенал: %d", activeCredits_, static_cast<int>(profile.ownedWeapons.size())),
                      static_cast<int>(cardX + 90), static_cast<int>(cardY + 72), 12, kMuted);

    // Bottom-right Active Operation Card
    const auto& map = terrain.GetCurrentMapInfo();
    const float opW = 340.0f;
    const float opH = 148.0f;
    const float opX = static_cast<float>(w) - opW - 28.0f;
    const float opY = static_cast<float>(h) - opH - 24.0f;
    DrawRectangleRounded({opX, opY, opW, opH}, 0.07f, 10, Color{10, 16, 22, 220});
    DrawRectangleRoundedLinesEx({opX, opY, opW, opH}, 0.07f, 10, 1.5f, Fade(kGoldDim, 0.65f));
    lf::ui::DrawTextU("АКТИВНА ОПЕРАЦІЯ", static_cast<int>(opX + 16), static_cast<int>(opY + 12), 12, kGold);
    lf::ui::DrawTextU(map.displayName, static_cast<int>(opX + 16), static_cast<int>(opY + 30), 26, RAYWHITE);
    lf::ui::DrawTextU(TextFormat("%s  •  %s", map.region, bots.GetModeName()),
                      static_cast<int>(opX + 16), static_cast<int>(opY + 62), 14, kCyan);
    lf::ui::DrawTextU(TextFormat("Час: %s  •  Погода: %s",
                                 LobbySystem::GetTimeOfDayLabel(lobby_.Settings().timeOfDay),
                                 LobbySystem::GetWeatherLabel(lobby_.Settings().weather)),
                      static_cast<int>(opX + 16), static_cast<int>(opY + 82), 13, kMuted);
    if (DrawButton({opX + 16, opY + 104, 150, 32}, "ШВИДКИЙ СТАРТ", kBtnAccent, kBtnAccHover, 14, kGold)) {
        uiClickPending_ = true;
        return MenuAction::StartOrResume;
    }
    if (DrawButton({opX + 174, opY + 104, 150, 32}, "ЗМІНИТИ КАРТУ", kBtnBase, kBtnHover, 14, kCyan)) {
        SetPage(MenuPage::Maps);
        return MenuAction::None;
    }

    return MenuAction::None;
}

MenuAction MenuScreen::DrawLobbyPage(lf::core::GameConfig& cfg,
                                     lf::core::PlayerProfile& profile,
                                     const lf::world::Terrain& terrain) {
    (void)terrain;
    const int w = ViewW(), h = ViewH();
    const int panelW = std::min(1140, w - 48);
    const int panelH = std::min(585, h - 98);
    const int px = (w - panelW) / 2;
    const int py = std::max(72, (h - panelH) / 2);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kPanelBg);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kGoldDim);

    const auto* room = lobby_.GetActiveRoom();
    // Top lobby header bar with live tactical accent & status pill
    DrawRectangleGradientH(px, py, panelW, 64, Color{14, 24, 34, 250}, Color{22, 34, 46, 238});
    DrawRectangleGradientH(px, py + 62, panelW, 2, kGold, kCyan);
    lf::ui::DrawTextU("ТАКТИЧНЕ ЛОБІ", px + 24, py + 13, 24, kGold);
    const char* roomTag = TextFormat("КІМНАТА: %s", room ? room->code.c_str() : "ЛОКАЛЬНА");
    DrawRectangleRounded({static_cast<float>(px + 258), static_cast<float>(py + 16), 190, 26}, 0.45f, 8, Color{24, 40, 54, 240});
    DrawRectangleRoundedLinesEx({static_cast<float>(px + 258), static_cast<float>(py + 16), 190, 26}, 0.45f, 8, 1.0f, Fade(kCyan, 0.7f));
    lf::ui::DrawTextU(roomTag, px + 272, py + 22, 13, kCyan);
    lf::ui::DrawTextU(lobby_.GetServerStatusLabel(), px + 462, py + 22, 13, kMuted);

    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 112, 34}, "НАЗАД", kBtnBase, kBtnHover, 15)) {
        uiBackPending_ = true;
        SetPage(MenuPage::Main);
        return MenuAction::None;
    }

    // Left column: Operation card + Region selector + Match parameters
    const float lx = static_cast<float>(px + 24);
    const float lw = static_cast<float>(panelW * 0.41f);
    float y = static_cast<float>(py + 78);

    // Operation preview banner card
    const float cardH = 82.0f;
    DrawRectangleRounded({lx, y, lw, cardH}, 0.12f, 8, Color{18, 28, 38, 240});
    DrawRectangleGradientH(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), static_cast<int>(cardH),
                           Fade(kGold, 0.14f), Fade(kCyan, 0.06f));
    DrawRectangleRoundedLinesEx({lx, y, lw, cardH}, 0.12f, 8, 1.2f, Fade(kGold, 0.55f));
    DrawRectangle(static_cast<int>(lx + 6), static_cast<int>(y + 10), 4, static_cast<int>(cardH - 20), kGold);
    lf::ui::DrawTextU("ПОТОЧНА ОПЕРАЦІЯ", static_cast<int>(lx + 20), static_cast<int>(y + 10), 11, kMuted);
    lf::ui::DrawTextU(LobbySystem::GetRegionLabel(lobby_.Settings().regionId.c_str()),
                      static_cast<int>(lx + 20), static_cast<int>(y + 26), 22, RAYWHITE);
    const char* opMeta = TextFormat("%s  •  %s  •  %s",
                                    LobbySystem::GetModeLabel(lobby_.Settings().mode),
                                    LobbySystem::GetTimeOfDayLabel(lobby_.Settings().timeOfDay),
                                    LobbySystem::GetWeatherLabel(lobby_.Settings().weather));
    lf::ui::DrawTextU(opMeta, static_cast<int>(lx + 20), static_cast<int>(y + 55), 13, kCyan);
    y += cardH + 12.0f;

    lf::ui::DrawTextU("ВИБІР РЕГІОНУ", static_cast<int>(lx), static_cast<int>(y), 12, kGold);
    y += 18;
    const char* regions[3] = {"berdyansk", "kharkiv", "donetsk"};
    const float rw = (lw - 12.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        bool sel = (lobby_.Settings().regionId == regions[i]);
        if (DrawButton({lx + i * (rw + 6), y, rw, 34},
                       LobbySystem::GetRegionLabel(regions[i]),
                       sel ? kBtnAccent : kBtnBase, sel ? kBtnAccHover : kBtnHover, 13,
                       sel ? kGold : Color{90, 120, 140, 180})) {
            lobby_.Settings().regionId = regions[i];
            lobby_.RebuildParticipants();
            pendingMapId_ = regions[i];
            return MenuAction::SelectMap;
        }
    }
    y += 42;

    auto paramRow = [&](const char* label, const char* val) -> bool {
        DrawRectangleRounded({lx, y, lw, 32.0f}, 0.14f, 6, kCardBg);
        DrawRectangleRoundedLinesEx({lx, y, lw, 32.0f}, 0.14f, 6, 1.0f, Color{72, 92, 108, 150});
        lf::ui::DrawTextU(label, static_cast<int>(lx + 12), static_cast<int>(y + 9), 13, kMuted);
        bool clicked = DrawButton({lx + lw - 178, y + 3, 174, 26}, val, kBtnBase, kBtnHover, 13, kCyan);
        y += 37;
        return clicked;
    };

    if (paramRow("Режим гри", LobbySystem::GetModeLabel(lobby_.Settings().mode))) lobby_.CycleMode();
    if (paramRow("Кількість ботів", TextFormat("%d ботів", lobby_.Settings().botCount))) lobby_.CycleBotCount();
    if (paramRow("Ліміт часу", TextFormat("%d хв", lobby_.Settings().timeLimitMin))) lobby_.CycleTimeLimit();
    if (paramRow("Ліміт очок", TextFormat("%d очк.", lobby_.Settings().scoreLimit))) lobby_.CycleScoreLimit();
    if (paramRow("Складність AI", LobbySystem::GetDifficultyLabel(lobby_.Settings().difficulty))) lobby_.CycleDifficulty();
    if (paramRow("Час доби", LobbySystem::GetTimeOfDayLabel(lobby_.Settings().timeOfDay))) lobby_.CycleTimeOfDay();
    if (paramRow("Погода", LobbySystem::GetWeatherLabel(lobby_.Settings().weather))) lobby_.CycleWeather();
    if (paramRow("Сторона", lf::core::GetFactionShort(cfg.faction))) return MenuAction::CycleFaction;

    // Right column: Split two-team squad roster (АЛЬФА vs БРАВО)
    const float rx = lx + lw + 22;
    const float rwPanel = static_cast<float>(panelW) - lw - 70;
    const float teamGap = 14.0f;
    const float teamW = (rwPanel - teamGap) * 0.5f;
    float ry = static_cast<float>(py + 78);
    const auto& parts = lobby_.GetParticipants();
    const float listH = static_cast<float>(panelH - 204);

    auto drawTeamCol = [&](int teamIdx, float colX, const char* title, Color teamCol) {
        DrawRectangleRounded({colX, ry, teamW, listH + 22}, 0.08f, 8, Color{12, 18, 26, 232});
        DrawRectangleRoundedLinesEx({colX, ry, teamW, listH + 22}, 0.08f, 8, 1.2f, Fade(teamCol, 0.55f));
        DrawRectangleGradientH(static_cast<int>(colX), static_cast<int>(ry), static_cast<int>(teamW), 32,
                               Fade(teamCol, 0.25f), Fade(teamCol, 0.04f));
        int count = 0;
        for (const auto& p : parts) if (p.team == teamIdx) ++count;
        lf::ui::DrawTextU(TextFormat("%s  (%d)", title, count), static_cast<int>(colX + 12), static_cast<int>(ry + 8), 14, teamCol);

        float rowY = ry + 40;
        int shown = 0;
        const int maxPerTeam = std::max(1, static_cast<int>((listH - 28) / 38));
        for (const auto& pt : parts) {
            if (pt.team != teamIdx) continue;
            if (shown >= maxPerTeam) break;
            DrawRectangleRounded({colX + 8, rowY, teamW - 16, 33}, 0.16f, 6,
                                 pt.isHost ? Color{36, 52, 42, 240} : Color{20, 28, 36, 225});
            DrawRectangle(static_cast<int>(colX + 8), static_cast<int>(rowY + 4), 3, 25, pt.isHost ? kGold : teamCol);
            DrawTacticalAvatar(static_cast<int>(colX + 16), static_cast<int>(rowY + 4), 24, pt.avatarId);
            lf::ui::DrawTextU(pt.name.c_str(), static_cast<int>(colX + 46), static_cast<int>(rowY + 4), 13, pt.isHost ? kGold : RAYWHITE);
            lf::ui::DrawTextU(TextFormat("Рів.%d%s", pt.level, pt.isHost ? " • ЛІДЕР" : ""),
                              static_cast<int>(colX + 46), static_cast<int>(rowY + 19), 10, kMuted);
            // Status badge
            Color stCol = pt.ready ? kGreenOk : kGold;
            const char* stTxt = pt.ready ? "ГОТОВ" : "ОЧІК.";
            DrawRectangleRounded({colX + teamW - 60, rowY + 8, 46, 17}, 0.4f, 4, Fade(stCol, 0.22f));
            lf::ui::DrawTextU(stTxt, static_cast<int>(colX + teamW - 55), static_cast<int>(rowY + 11), 10, stCol);
            rowY += 38;
            ++shown;
        }
    };

    drawTeamCol(0, rx, "КОМАНДА АЛЬФА", kGreenOk);
    drawTeamCol(1, rx + teamW + teamGap, "КОМАНДА БРАВО", Color{232, 104, 88, 255});

    // Footer action bar
    const float fy = static_cast<float>(py + panelH - 68);
    DrawRectangleGradientH(px + 24, static_cast<int>(fy - 10), panelW - 48, 1, Fade(kGold, 0.4f), Fade(kCyan, 0.4f));
    lf::ui::DrawTextU(lobby_.GetLastNotice().c_str(), px + 24, static_cast<int>(fy - 26), 12, kMuted);
    charEditorV31_.DrawMiniSummary(static_cast<int>(lx), static_cast<int>(fy), static_cast<int>(lw), 48);
    if (DrawButton({rx, fy, 165, 48}, "ГОТОВНІСТЬ", kBtnBase, kBtnHover, 15, kGreenOk)) {
        lobby_.ToggleHostReady();
    }
    if (DrawButton({rx + 175, fy, 175, 48}, "ЗАПРОСИТИ ДРУГА", Color{28, 44, 58, 240}, Color{42, 68, 92, 255}, 14, kCyan)) {
        lobby_.QueueFriendInvite(inviteInput_);
    }
    if (DrawButton({rx + rwPanel - 224, fy, 224, 48}, "ПОЧАТИ МАТЧ", kBtnAccent, kBtnAccHover, 19, kGold)) {
        uiClickPending_ = true;
        profile.matchesPlayed++;
        return MenuAction::LaunchLobbyMatch;
    }

    return MenuAction::None;
}

MenuAction MenuScreen::DrawOnlinePage(lf::core::GameConfig& cfg,
                                      lf::core::PlayerProfile& profile,
                                      const lf::world::Terrain& terrain,
                                      const lf::net::NetworkClient& net) {
    (void)terrain;
    (void)net;
    const int w = ViewW(), h = ViewH();
    const int panelW = std::min(1060, w - 48);
    const int panelH = std::min(560, h - 102);
    const int px = (w - panelW) / 2;
    const int py = std::max(72, (h - panelH) / 2);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kPanelBg);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kCyan);

    lf::ui::DrawTextU("ОНЛАЙН ТА КІМНАТИ", px + 24, py + 16, 24, kCyan);
    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 112, 34}, "НАЗАД", kBtnBase, kBtnHover, 15)) {
        uiBackPending_ = true;
        SetPage(MenuPage::Main);
        return MenuAction::None;
    }

    // Honest server status banner
    DrawRectangleRounded({static_cast<float>(px + 24), static_cast<float>(py + 58), static_cast<float>(panelW - 48), 54}, 0.12f, 8, Color{58, 36, 18, 235});
    DrawRectangleRoundedLinesEx({static_cast<float>(px + 24), static_cast<float>(py + 58), static_cast<float>(panelW - 48), 54}, 0.12f, 8, 1.5f, kGold);
    lf::ui::DrawTextU("СТАТУС СЕРВЕРА: ОФЛАЙН  (ПОТРЕБУЄ ВИДІЛЕНОГО СЕРВЕРА)", px + 40, py + 68, 16, kGold);
    lf::ui::DrawTextU("Ми не імітуємо справжній онлайн: створення та приєднання до кімнат нижче працює локально з ботами.",
                      px + 40, py + 90, 13, RAYWHITE);

    const float lx = static_cast<float>(px + 24);
    const float lw = static_cast<float>(panelW - 48);
    float y = static_cast<float>(py + 128);

    // Actions row: Create room / Join by code / Invite friend
    if (DrawButton({lx, y, 250, 44}, "+ СТВОРИТИ ЛОКАЛЬНУ КІМНАТУ", kBtnAccent, kBtnAccHover, 14, kGold)) {
        std::string code = lobby_.CreateLocalRoom(profile.callsign.empty() ? cfg.playerName : profile.callsign, "");
        joinCodeInput_ = code;
        SetPage(MenuPage::Lobby);
        return MenuAction::None;
    }

    // Editable room code box
    Rectangle codeBox{lx + 266, y, 180, 44};
    bool codeClick = CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), codeBox) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (codeClick) { editingRoomCode_ = true; editingInvite_ = false; }
    DrawRectangleRec(codeBox, editingRoomCode_ ? Color{28, 42, 56, 255} : kCardBg);
    DrawRectangleLinesEx(codeBox, 1.5f, editingRoomCode_ ? kCyan : Color{90, 110, 128, 180});
    lf::ui::DrawTextU(joinCodeInput_.c_str(), static_cast<int>(codeBox.x + 12), static_cast<int>(codeBox.y + 13), 16, RAYWHITE);
    if (editingRoomCode_) {
        int ch = GetCharPressed();
        while (ch > 0) {
            if (ch >= 32 && ch <= 125 && joinCodeInput_.size() < 12) joinCodeInput_.push_back(static_cast<char>(ch));
            ch = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !joinCodeInput_.empty()) joinCodeInput_.pop_back();
    }
    if (DrawButton({lx + 454, y, 170, 44}, "ПРИЄДНАТИСЯ", Color{26, 56, 72, 240}, Color{38, 82, 108, 255}, 15, kCyan)) {
        if (lobby_.JoinRoomByCode(joinCodeInput_, profile.callsign)) {
            SetPage(MenuPage::Lobby);
            return MenuAction::None;
        }
    }

    if (DrawButton({lx + 636, y, lw - 636, 44}, "ЗАПРОСИТИ [ПОТРЕБУЄ СЕРВЕРА]", Color{42, 38, 46, 235}, Color{62, 52, 68, 255}, 13, Color{190, 150, 100, 220})) {
        lobby_.QueueFriendInvite(inviteInput_);
    }
    y += 60;

    // Available rooms table
    lf::ui::DrawTextU("ДОСТУПНІ КІМНАТИ (ЛОКАЛЬНИЙ СПИСОК)", static_cast<int>(lx), static_cast<int>(y), 14, kGold);
    y += 24;
    const auto& rooms = lobby_.GetRooms();
    for (size_t i = 0; i < rooms.size() && i < 6; ++i) {
        const auto& r = rooms[i];
        DrawRectangle(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 44, kCardBg);
        DrawRectangleLines(static_cast<int>(lx), static_cast<int>(y), static_cast<int>(lw), 44, Color{70, 92, 110, 180});
        lf::ui::DrawTextU(r.code.c_str(), static_cast<int>(lx + 14), static_cast<int>(y + 14), 15, kGold);
        lf::ui::DrawTextU(r.name.c_str(), static_cast<int>(lx + 110), static_cast<int>(y + 14), 15, RAYWHITE);
        lf::ui::DrawTextU(TextFormat("%s • %s • %d/%d",
                                     LobbySystem::GetRegionLabel(r.regionId),
                                     LobbySystem::GetModeLabel(r.mode),
                                     r.currentPlayers, r.maxPlayers),
                          static_cast<int>(lx + 420), static_cast<int>(y + 14), 14, kMuted);
        if (DrawButton({lx + lw - 148, y + 6, 138, 32}, "ВІДКРИТИ", kBtnBase, kBtnHover, 14, kGreenOk)) {
            lobby_.JoinRoomByCode(r.code, profile.callsign);
            SetPage(MenuPage::Lobby);
            return MenuAction::None;
        }
        y += 50;
    }

    // Notice footer
    lf::ui::DrawTextU(lobby_.GetLastNotice().c_str(), static_cast<int>(lx), py + panelH - 36, 14, kCyan);
    return MenuAction::None;
}

MenuAction MenuScreen::DrawMapsPage(const lf::world::Terrain& terrain) {
    int w = ViewW();
    int h = ViewH();
    int panelW = std::min(1080, w - 56);
    int panelH = std::min(520, h - 130);
    int px = (w - panelW) / 2;
    int py = std::max(72, (h - panelH) / 2);

    DrawRectangle(px, py, panelW, panelH, kPanelBg);
    DrawRectangleLines(px, py, panelW, panelH, kGoldDim);

    lf::ui::DrawTextU("ОБЕРІТЬ РЕГІОН УКРАЇНИ", px + 26, py + 20, 24, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 140), static_cast<float>(py + 16), 114, 34}, lf::core::Tr(activeCfg_ ? activeCfg_->language : 0, lf::core::Txt::Back), kBtnBase, kBtnHover, 16)) {
        page_ = MenuPage::Main;
    }

    const auto& maps = lf::world::Terrain::GetAvailableMaps();
    int gap = 18;
    int cardW = (panelW - 52 - gap * 2) / 3;
    int cardH = panelH - 96;

    static Texture2D sPreviewTex[3]{};
    static bool sPreviewLoaded = false;
    if (!sPreviewLoaded && IsWindowReady()) {
        const char* pPaths[3] = {
            "assets/textures/maps/berdyansk.png",
            "assets/textures/maps/kharkiv.png",
            "assets/textures/maps/donetsk.png"
        };
        for (int p = 0; p < 3; ++p) {
            if (FileExists(pPaths[p])) sPreviewTex[p] = LoadTexture(pPaths[p]);
        }
        sPreviewLoaded = true;
    }
    for (int i = 0; i < 3 && i < static_cast<int>(maps.size()); ++i) {
        const auto& m = maps[i];
        int cx = px + 26 + i * (cardW + gap);
        int cy = py + 72;
        bool active = (terrain.GetMapId() == m.id);

        DrawRectangle(cx, cy, cardW, cardH, active ? Color{28, 38, 36, 245} : kCardBg);
        DrawRectangleLines(cx, cy, cardW, cardH, active ? kGold : Color{90, 108, 110, 170});

        if (sPreviewTex[i].id > 0) {
            DrawTexturePro(sPreviewTex[i],
                           {0.0f, 0.0f, static_cast<float>(sPreviewTex[i].width), static_cast<float>(sPreviewTex[i].height)},
                           {static_cast<float>(cx + 12), static_cast<float>(cy + 12), static_cast<float>(cardW - 24), 148.0f},
                           {0.0f, 0.0f}, 0.0f, WHITE);
            DrawRectangleLines(cx + 12, cy + 12, cardW - 24, 148, Color{90, 108, 110, 180});
        } else {
            Color skyTone = (i == 0) ? Color{54, 96, 128, 255} : (i == 1 ? Color{68, 82, 88, 255} : Color{82, 74, 68, 255});
            DrawRectangle(cx + 12, cy + 12, cardW - 24, 148, skyTone);
        }

        lf::ui::DrawTextU(m.displayName, cx + 16, cy + 172, 24, active ? kGold : RAYWHITE);
        lf::ui::DrawTextU(m.region, cx + 16, cy + 200, 14, kCyan);
        lf::ui::DrawTextU(TextFormat("Масштаб: %s", m.sizeLabel), cx + 16, cy + 226, 15, RAYWHITE);
        lf::ui::DrawTextU("Населені пункти:", cx + 16, cy + 254, 13, kMuted);
        lf::ui::DrawTextU(m.landmarks, cx + 16, cy + 272, 12, RAYWHITE);

        lf::ui::DrawTextU(TextFormat("Будівлі: %dK деталей", m.buildingDetailBudget / 1000), cx + 16, cy + 312, 13, kGreenOk);
        lf::ui::DrawTextU(TextFormat("Транспорт: %dK деталей", m.vehicleDetailBudget / 1000), cx + 16, cy + 332, 13, kGreenOk);
        lf::ui::DrawTextU(TextFormat("Світ: %dK деталей", m.worldDetailBudget / 1000), cx + 16, cy + 352, 13, kGreenOk);

        Rectangle btn{static_cast<float>(cx + 16), static_cast<float>(cy + cardH - 52), static_cast<float>(cardW - 32), 38};
        if (DrawButton(btn, active ? "ОБРАНО" : "ОБРАТИ КАРТУ",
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
    int w = ViewW();
    int h = ViewH();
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
    int w = ViewW();
    int h = ViewH();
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
    (void)net;
    const int w = ViewW();
    const int h = ViewH();
    const int panelW = std::min(1120, w - 44);
    const int panelH = std::min(600, h - 92);
    const int px = (w - panelW) / 2;
    const int py = std::max(68, (h - panelH) / 2);

    settingsAnim_ = std::min(1.0f, settingsAnim_ + std::min(0.05f, GetFrameTime()) * 7.5f);
    const float tEase = 1.0f - (1.0f - settingsAnim_) * (1.0f - settingsAnim_);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kPanelBg);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kGoldDim);

    // Header
    lf::ui::DrawTextU("НАЛАШТУВАННЯ ГРИ", px + 24, py + 15, 24, kGold);
    lf::ui::DrawTextU(
#if defined(PLATFORM_ANDROID)
        "Режим платформи: Android (сенсорне керування + мобільні оптимізації)",
#else
        "Режим платформи: ПК (повна роздільна здатність, клавіатура, миша, геймпад)",
#endif
        px + 24, py + 43, 12, kCyan);

    // 6 Category Tabs on left sidebar
    static constexpr const char* kTabs[6] = {
        "ГРАФІКА", "ПРОДУКТИВНІСТЬ", "ЗВУК", "КЕРУВАННЯ", "ІНТЕРФЕЙС", "ІГРОВІ"
    };
    const float tabX = static_cast<float>(px + 20);
    const float tabW = 196.0f;
    float tabY = static_cast<float>(py + 70);
    for (int i = 0; i < 6; ++i) {
        bool sel = (settingsTab_ == i);
        if (DrawButton({tabX, tabY, tabW, 44}, kTabs[i],
                       sel ? kBtnAccent : kCardBg,
                       sel ? kBtnAccHover : kBtnHover, 14,
                       sel ? kGold : Color{76, 98, 114, 180})) {
            if (settingsTab_ != i) {
                settingsTab_ = i;
                settingsAnim_ = 0.0f;
                rebindingKeyIdx_ = -1;
                uiClickPending_ = true;
            }
        }
        tabY += 52.0f;
    }

    // Interactive content pane
    const float lx = tabX + tabW + 20.0f;
    const float lw = static_cast<float>(panelW) - tabW - 60.0f;
    const float paneTop = static_cast<float>(py + 70);
    const float paneH = static_cast<float>(panelH - 144);
    DrawRectangleRounded({lx - 10, paneTop - 4, lw + 20, paneH + 8}, 0.02f, 8, Color{12, 18, 26, 220});
    DrawRectangleRoundedLinesEx({lx - 10, paneTop - 4, lw + 20, paneH + 8}, 0.02f, 8, 1.0f, Color{62, 82, 98, 165});

    // Helper: real clickable & draggable slider row
    auto sliderRow = [&](float& yRef, const char* label, float& val, float minV, float maxV, const char* valText) {
        const float rowH = 38.0f;
        Rectangle row{lx, yRef, lw, rowH};
        DrawRectangleRec(row, kCardBg);
        DrawRectangleLinesEx(row, 1.0f, Color{68, 88, 102, 150});
        lf::ui::DrawTextU(label, static_cast<int>(lx + 12), static_cast<int>(yRef + 11), 14, RAYWHITE);
        const float trX = lx + lw * 0.44f;
        const float trW = lw * 0.36f;
        const float trY = yRef + rowH * 0.5f - 4.0f;
        Rectangle hit{trX - 6.0f, yRef + 4.0f, trW + 12.0f, rowH - 8.0f};
        float norm = (maxV > minV) ? std::clamp((val - minV) / (maxV - minV), 0.0f, 1.0f) : 0.0f;
        Vector2 mp = lf::ui::UiSystemV32::GetMousePos();
        if (CheckCollisionPointRec(mp, hit) && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            norm = std::clamp((mp.x - trX) / trW, 0.0f, 1.0f);
            val = minV + norm * (maxV - minV);
        }
        DrawRectangleRounded({trX, trY, trW, 8.0f}, 0.5f, 6, Color{34, 44, 52, 240});
        DrawRectangleRounded({trX, trY, std::max(4.0f, trW * norm), 8.0f}, 0.5f, 6, kCyan);
        DrawCircle(static_cast<int>(trX + trW * norm), static_cast<int>(trY + 4.0f), 7.5f, kGold);
        lf::ui::DrawTextU(valText, static_cast<int>(trX + trW + 16), static_cast<int>(yRef + 11), 14, kGold);
        yRef += 43.0f;
    };

    auto cycleRow = [&](float& yRef, const char* label, const char* valText) -> bool {
        const float rowH = 38.0f;
        DrawRectangle(static_cast<int>(lx), static_cast<int>(yRef), static_cast<int>(lw), static_cast<int>(rowH), kCardBg);
        DrawRectangleLines(static_cast<int>(lx), static_cast<int>(yRef), static_cast<int>(lw), static_cast<int>(rowH), Color{68, 88, 102, 150});
        lf::ui::DrawTextU(label, static_cast<int>(lx + 12), static_cast<int>(yRef + 11), 14, RAYWHITE);
        bool hit = DrawButton({lx + lw - 220, yRef + 4, 210, 30}, valText, kBtnBase, kBtnHover, 14, kCyan);
        yRef += 43.0f;
        return hit;
    };

    auto toggleRow = [&](float& yRef, const char* label, bool& flag) {
        if (DrawToggleRow({lx, yRef, lw, 38.0f}, label, flag)) {
            flag = !flag;
            uiClickPending_ = true;
        }
        yRef += 43.0f;
    };

    static constexpr const char* kQual3[3] = {"Низька", "Середня", "Висока"};
    static constexpr const char* kRefl3[3] = {"Вимк.", "Низька", "Висока"};
    static constexpr const char* kShad4[4] = {"Вимк.", "Низька", "Середня", "Висока"};

    rlPushMatrix();
    rlTranslatef((1.0f - tEase) * 18.0f, 0.0f, 0.0f);
    float y = paneTop + 4.0f;
    MenuAction ret = MenuAction::None;

    if (settingsTab_ == 0) {
        // 1. Графіка
        if (cycleRow(y, "Якість графіки (пресет)", cfg.GetPresetName())) {
            cfg.ApplyPreset((cfg.graphicsPreset + 1) % 5);
        }
#if !defined(PLATFORM_ANDROID)
        if (cycleRow(y, "Роздільна здатність екрана", TextFormat("%d × %d", cfg.width, cfg.height))) {
            static constexpr int kW[4] = {1280, 1600, 1920, 2560};
            static constexpr int kH[4] = {720, 900, 1080, 1440};
            int idx = 0;
            for (int i = 0; i < 4; ++i) if (kW[i] == cfg.width) idx = i;
            idx = (idx + 1) % 4;
            cfg.width = kW[idx];
            cfg.height = kH[idx];
        }
#else
        sliderRow(y, "Масштаб рендеру (Android)", cfg.resolutionScale, 0.50f, 1.00f, TextFormat("%.0f%%", cfg.resolutionScale * 100.0f));
#endif
        if (cycleRow(y, "Якість текстур", kQual3[cfg.textureQuality % 3])) cfg.textureQuality = (cfg.textureQuality + 1) % 3;
        if (cycleRow(y, "Якість тіней", kShad4[cfg.shadowQuality % 4])) {
            cfg.shadowQuality = (cfg.shadowQuality + 1) % 4;
            cfg.shadowsEnabled = (cfg.shadowQuality > 0);
        }
        if (cycleRow(y, "Якість освітлення", kQual3[cfg.lightingQuality % 3])) cfg.lightingQuality = (cfg.lightingQuality + 1) % 3;
        if (cycleRow(y, "Відображення", kRefl3[cfg.reflectionQuality % 3])) cfg.reflectionQuality = (cfg.reflectionQuality + 1) % 3;
        sliderRow(y, "Дальність промальовування", cfg.drawDistance, 250.0f, 1500.0f, TextFormat("%.0f м", cfg.drawDistance));
        sliderRow(y, "Якість рослинності", cfg.foliageDensity, 0.2f, 1.5f, TextFormat("%.0f%%", cfg.foliageDensity * 100.0f));
        if (cycleRow(y, "Деталізація моделей (LOD)", kQual3[cfg.modelDetail % 3])) cfg.modelDetail = (cfg.modelDetail + 1) % 3;
        toggleRow(y, "Згладжування (AA) / Постобробка", cfg.antiAliasing);
        cfg.postProcessing = cfg.antiAliasing;
    } else if (settingsTab_ == 1) {
        // 2. Продуктивність
        if (cycleRow(y, "Обмеження FPS", cfg.targetFps == 0 ? "Без ліміту" : TextFormat("%d FPS", cfg.targetFps))) {
            static constexpr int kFps[5] = {30, 60, 120, 144, 0};
            int idx = 1;
            for (int i = 0; i < 5; ++i) if (kFps[i] == cfg.targetFps) idx = i;
            cfg.targetFps = kFps[(idx + 1) % 5];
        }
        toggleRow(y, "Лічильник FPS на екрані", cfg.showFps);
        toggleRow(y, "Динамічна якість графіки (Auto-Quality)", cfg.autoQuality);
        float memSectors = static_cast<float>(cfg.maxResidentSectors);
        sliderRow(y, "Пам’ять (активні сектори)", memSectors, 5.0f, 25.0f, TextFormat("%d сек.", static_cast<int>(memSectors)));
        cfg.maxResidentSectors = static_cast<int>(memSectors);
        float uploads = static_cast<float>(cfg.maxChunkUploadsPerFrame);
        sliderRow(y, "Завантаження чанків/кадр", uploads, 1.0f, 6.0f, TextFormat("%d", static_cast<int>(uploads)));
        cfg.maxChunkUploadsPerFrame = static_cast<int>(uploads);
        sliderRow(y, "Масштаб рендеру", cfg.resolutionScale, 0.50f, 1.00f, TextFormat("%.0f%%", cfg.resolutionScale * 100.0f));
        toggleRow(y, "Оптимізація для слабких пристроїв", cfg.lowEndMode);
        toggleRow(y, "Атмосферний туман (Fog)", cfg.fogEnabled);
        toggleRow(y, "Оклюзійний кулінг перешкод", cfg.occlusionCulling);
    } else if (settingsTab_ == 2) {
        // 3. Звук
        sliderRow(y, "Загальна гучність", cfg.masterVolume, 0.0f, 1.0f, TextFormat("%.0f%%", cfg.masterVolume * 100.0f));
        sliderRow(y, "Музика меню", cfg.musicVolume, 0.0f, 1.0f, TextFormat("%.0f%%", cfg.musicVolume * 100.0f));
        sliderRow(y, "Звуки навколишнього світу", cfg.ambientVolume, 0.0f, 1.0f, TextFormat("%.0f%%", cfg.ambientVolume * 100.0f));
        sliderRow(y, "Звуки транспорту", cfg.vehicleVolume, 0.0f, 1.0f, TextFormat("%.0f%%", cfg.vehicleVolume * 100.0f));
        sliderRow(y, "Ефекти та стрільба (SFX)", cfg.sfxVolume, 0.0f, 1.0f, TextFormat("%.0f%%", cfg.sfxVolume * 100.0f));
        sliderRow(y, "Звуки інтерфейсу (UI)", cfg.uiVolume, 0.0f, 1.0f, TextFormat("%.0f%%", cfg.uiVolume * 100.0f));
    } else if (settingsTab_ == 3) {
        // 4. Керування
        sliderRow(y, "Чутливість миші", cfg.mouseSensitivity, 0.0005f, 0.012f, TextFormat("%.4f", cfg.mouseSensitivity));
        sliderRow(y, "Множник чутливості в прицілі (ADS)", cfg.adsSensitivity, 0.15f, 1.50f, TextFormat("%.2fx", cfg.adsSensitivity));
        toggleRow(y, "Інверсія осі Y / Підтримка геймпада", cfg.gamepadEnabled);
        sliderRow(y, "Чутливість геймпада", cfg.gamepadSensitivity, 0.30f, 2.50f, TextFormat("%.2fx", cfg.gamepadSensitivity));
        toggleRow(y, "Автобіг (Auto-Sprint)", cfg.autoSprint);

        // Key bindings (interactive rebind)
        const char* kBindLabels[4] = {"Вхід у транспорт", "Фари авто", "Камера транспорту", "Запуск дрона"};
        int* kBindPtrs[4] = {&cfg.keys.vehEnterExit, &cfg.keys.vehLights, &cfg.keys.vehCamera, &cfg.keys.droneToggle};
        if (rebindingKeyIdx_ >= 0 && rebindingKeyIdx_ < 4) {
            int pk = GetKeyPressed();
            if (pk > 0 && pk != KEY_ESCAPE) {
                *kBindPtrs[rebindingKeyIdx_] = pk;
                settingsNotice_ = "Клавішу перепризначено. Натисніть «Застосувати» для збереження.";
                rebindingKeyIdx_ = -1;
            } else if (pk == KEY_ESCAPE) {
                rebindingKeyIdx_ = -1;
            }
        }
        const float kw = (lw - 12.0f) * 0.5f;
        for (int ki = 0; ki < 4; ++ki) {
            float bx = lx + (ki % 2) * (kw + 12.0f);
            float by = y + (ki / 2) * 40.0f;
            const char* lbl = (rebindingKeyIdx_ == ki)
                ? TextFormat("%s: [натисніть...]", kBindLabels[ki])
                : TextFormat("%s: [%c]", kBindLabels[ki], (*kBindPtrs[ki] >= 32 && *kBindPtrs[ki] <= 126) ? static_cast<char>(*kBindPtrs[ki]) : '?');
            if (DrawButton({bx, by, kw, 34}, lbl,
                           (rebindingKeyIdx_ == ki) ? kBtnAccent : kCardBg, kBtnHover, 13,
                           (rebindingKeyIdx_ == ki) ? kGold : kCyan)) {
                rebindingKeyIdx_ = ki;
            }
        }
        y += 86.0f;

        // Mobile touch controls & button position
        static constexpr const char* kMobLayouts[3] = {"Стандартна", "Компактна", "Розділена"};
        if (cycleRow(y, "Розкладка мобільних кнопок", kMobLayouts[cfg.mobileLayoutPreset % 3])) {
            cfg.mobileLayoutPreset = (cfg.mobileLayoutPreset + 1) % 3;
        }
        sliderRow(y, "Масштаб мобільних кнопок", cfg.touchScale, 0.60f, 1.50f, TextFormat("%.0f%%", cfg.touchScale * 100.0f));
        sliderRow(y, "Позиція джойстика (X)", cfg.touchJoyX, 0.06f, 0.40f, TextFormat("%.0f%%", cfg.touchJoyX * 100.0f));
    } else if (settingsTab_ == 4) {
        // 5. Інтерфейс
        sliderRow(y, "Масштаб інтерфейсу", cfg.uiScale, 0.75f, 1.35f, TextFormat("%.0f%%", cfg.uiScale * 100.0f));
        if (cycleRow(y, "Мова гри", lf::core::GetLanguageName(cfg.language))) {
            cfg.language = (cfg.language + 1) % lf::core::kLangCount;
        }
        sliderRow(y, "Яскравість зображення", cfg.brightness, 0.70f, 1.40f, TextFormat("%.0f%%", cfg.brightness * 100.0f));
        static constexpr const char* kStyles[4] = {"Хрестик", "Крапка", "Коло", "Тактичний"};
        static constexpr const char* kColors[5] = {"Зелений", "Блакитний", "Бурштин", "Червоний", "Білий"};
        if (cycleRow(y, "Стиль прицілу", kStyles[cfg.crosshairStyle % 4])) cfg.crosshairStyle = (cfg.crosshairStyle + 1) % 4;
        if (cycleRow(y, "Колір прицілу", kColors[cfg.crosshairColor % 5])) cfg.crosshairColor = (cfg.crosshairColor + 1) % 5;
        toggleRow(y, "Показувати міні-карту", cfg.showMinimap);
        toggleRow(y, "Показувати стрічку ліквідацій (Killfeed)", cfg.showKillfeed);
        toggleRow(y, "Показувати цифри шкоди та очок", cfg.showDamageNumbers);
        toggleRow(y, "Розширена телеметрія / LOD", cfg.showTelemetry);
    } else {
        // 6. Ігрові параметри
        sliderRow(y, "Чутливість камери", cfg.cameraSensitivity, 0.40f, 2.20f, TextFormat("%.2fx", cfg.cameraSensitivity));
        sliderRow(y, "Кут огляду 1-ї особи (FOV)", cfg.fov, 60.0f, 110.0f, TextFormat("%.0f°", cfg.fov));
        sliderRow(y, "Дистанція камери 3-ї особи", cfg.thirdPersonDist, 3.5f, 12.0f, TextFormat("%.1f м", cfg.thirdPersonDist));
        sliderRow(y, "Чутливість транспорту", cfg.vehicleSensitivity, 0.30f, 2.50f, TextFormat("%.2fx", cfg.vehicleSensitivity));
        sliderRow(y, "Чутливість дрона", cfg.droneSensitivity, 0.30f, 2.50f, TextFormat("%.2fx", cfg.droneSensitivity));
        toggleRow(y, "Перемикання ADS (замість утримання)", cfg.toggleAds);
        toggleRow(y, "Автозбереження профілю та позицій", cfg.autosaveEnabled);
        if (cycleRow(y, "Інтервал автозбереження", TextFormat("%d сек.", cfg.autosaveIntervalSec))) {
            static constexpr int kIntv[4] = {30, 60, 120, 300};
            int idx = 1;
            for (int i = 0; i < 4; ++i) if (kIntv[i] == cfg.autosaveIntervalSec) idx = i;
            cfg.autosaveIntervalSec = kIntv[(idx + 1) % 4];
        }
    }
    rlPopMatrix();

    // Bottom action bar: Apply / Reset / Back
    const float barY = static_cast<float>(py + panelH - 58);
    if (!settingsNotice_.empty()) {
        lf::ui::DrawTextU(settingsNotice_.c_str(), px + 24, static_cast<int>(barY + 14), 13, kGreenOk);
    }
    if (DrawButton({static_cast<float>(px + panelW - 446), barY, 138, 42}, "ЗАСТОСУВАТИ", kBtnAccent, kBtnAccHover, 14, kGold)) {
        uiClickPending_ = true;
        settingsNotice_ = "Налаштування застосовано та збережено.";
        ret = MenuAction::ApplyGraphics;
    }
    if (DrawButton({static_cast<float>(px + panelW - 298), barY, 138, 42}, "СКИНУТИ", kBtnDanger, kBtnDangHover, 14, Color{225, 92, 86, 220})) {
        uiClickPending_ = true;
        cfg.ResetToDefaults();
        settingsNotice_ = "Скинуто до рекомендованих значень.";
        ret = MenuAction::ApplyGraphics;
    }
    if (DrawButton({static_cast<float>(px + panelW - 150), barY, 128, 42}, "НАЗАД", kBtnBase, kBtnHover, 15, kCyan)) {
        uiBackPending_ = true;
        rebindingKeyIdx_ = -1;
        settingsNotice_.clear();
        SetPage(MenuPage::Main);
    }
    return ret;
}

MenuAction MenuScreen::DrawStatsPage(lf::core::PlayerProfile& profile, const lf::gameplay::WeaponSystem& weapons) {
    int w = ViewW();
    int h = ViewH();
    int panelW = std::min(920, w - 48);
    int panelH = std::min(550, h - 102);
    int px = (w - panelW) / 2;
    int py = std::max(70, (h - panelH) / 2);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kPanelBg);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kGoldDim);

    lf::ui::DrawTextU("ПРОФІЛЬ ОПЕРАТОРА, ІСТОРІЯ ТА ДОСЯГНЕННЯ", px + 24, py + 16, 21, kGold);
    if (DrawButton({static_cast<float>(px + panelW - 134), static_cast<float>(py + 14), 110, 34}, "НАЗАД", kBtnBase, kBtnHover, 15)) {
        uiBackPending_ = true;
        SetPage(MenuPage::Main);
        return MenuAction::SaveProfile;
    }

    // Identity Header Card (Avatar + Callsign + Level/XP)
    DrawRectangle(px + 24, py + 60, panelW - 48, 92, kCardBg);
    DrawRectangleLines(px + 24, py + 60, panelW - 48, 92, Color{72, 92, 108, 190});
    DrawTacticalAvatar(px + 38, py + 72, 68, profile.avatarId);
    if (DrawButton({static_cast<float>(px + 118), static_cast<float>(py + 114), 120, 26}, "АВАТАР ↻", kBtnBase, kBtnHover, 13, kCyan)) {
        profile.avatarId = (profile.avatarId + 1) % 6;
    }

    Rectangle nameBox{static_cast<float>(px + 118), static_cast<float>(py + 72), 230, 34};
    if (CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), nameBox) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        editingCallsign_ = true;
    }
    DrawRectangleRec(nameBox, editingCallsign_ ? Color{28, 42, 58, 255} : Color{18, 24, 30, 235});
    DrawRectangleLinesEx(nameBox, 1.5f, editingCallsign_ ? kGold : Color{90, 110, 128, 180});
    lf::ui::DrawTextU(profile.callsign.c_str(), static_cast<int>(nameBox.x + 10), static_cast<int>(nameBox.y + 8), 18, RAYWHITE);
    if (editingCallsign_) {
        int ch = GetCharPressed();
        while (ch > 0) {
            if (ch >= 32 && ch <= 125 && profile.callsign.size() < 16) profile.callsign.push_back(static_cast<char>(ch));
            ch = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !profile.callsign.empty()) profile.callsign.pop_back();
    }

    lf::ui::DrawTextU(TextFormat("Рівень %d  •  %s", profile.GetLevel(), profile.GetRankTitle()), px + 368, py + 72, 18, kGold);
    DrawStatBar(px + 368, py + 100, panelW - 418, 12, profile.GetLevelProgress(), kCyan);
    float kd = profile.totalDeaths > 0 ? static_cast<float>(profile.totalKills) / profile.totalDeaths : static_cast<float>(profile.totalKills);
    lf::ui::DrawTextU(TextFormat("K:%d  D:%d  K/D:%.2f  •  Хедшоти:%d  •  Матчі:%d  •  $%d",
                                 profile.totalKills, profile.totalDeaths, kd,
                                 profile.totalHeadshots, profile.matchesPlayed, profile.savedCredits),
                      px + 368, py + 120, 14, kGreenOk);

    // Sub-tabs: Overview/Achievements vs Session History
    if (DrawButton({static_cast<float>(px + 24), static_cast<float>(py + 164), 220, 34}, "ДОСЯГНЕННЯ",
                   profileTab_ == 0 ? kBtnAccent : kBtnBase, kBtnAccHover, 15, kGold)) {
        profileTab_ = 0;
    }
    if (DrawButton({static_cast<float>(px + 252), static_cast<float>(py + 164), 220, 34}, "ІСТОРІЯ СЕСІЙ",
                   profileTab_ == 1 ? kBtnAccent : kBtnBase, kBtnAccHover, 15, kCyan)) {
        profileTab_ = 1;
    }
    if (DrawButton({static_cast<float>(px + 480), static_cast<float>(py + 164), 230, 34}, "РЕДАКТОР ПЕРСОНАЖА 3D",
                   kBtnBase, kBtnHover, 14, kGreenOk)) {
        SetPage(MenuPage::CharacterEditor);
    }
    charEditorV31_.DrawMiniSummary(px + 718, py + 158, panelW - 742, 46);

    if (profileTab_ == 0) {
        auto drawAch = [&](int x, int y, const char* label, bool unlocked) {
            Color c = unlocked ? kGreenOk : Color{110, 118, 120, 180};
            DrawRectangle(x, y, 420, 36, Color{20, 26, 32, 232});
            DrawRectangleLines(x, y, 420, 36, c);
            lf::ui::DrawTextU(unlocked ? "[✓]" : "[ ]", x + 12, y + 10, 15, c);
            lf::ui::DrawTextU(label, x + 54, y + 10, 15, unlocked ? RAYWHITE : kMuted);
        };
        int ay = py + 214;
        drawAch(px + 24,  ay,       "Перша кров (1 ліквідація)",          profile.achFirstBlood);
        drawAch(px + 468, ay,       "Снайпер (5 влучень у голову)",       profile.achSharpshooter);
        drawAch(px + 24,  ay + 46,  "Ветеран (25 ліквідацій)",            profile.achVeteran);
        drawAch(px + 468, ay + 46,  "Легенда (100 ліквідацій)",           profile.achLegend);
        drawAch(px + 24,  ay + 92,  "Незламний (Хвиля 3+)",               profile.achSurvivor);
        drawAch(px + 468, ay + 92,  "Оператор дрона (1 вибуховий фраг)",  profile.achDronePilot);
        drawAch(px + 24,  ay + 138, "Інтендант ($1000+)",                 profile.achQuartermaster);
        drawAch(px + 468, ay + 138, "Майстер арсеналу (12+ видів зброї)", profile.achArsenalMaster);
        drawAch(px + 24,  ay + 184, "Колекціонер (25+ видів зброї)",      profile.achCollector);
        lf::ui::DrawTextU(TextFormat("Найкраща серія: %d   •   Очки: %d   •   Зброя: %d/44",
                                     std::max(profile.bestStreak, weapons.GetBestStreak()),
                                     profile.totalScore,
                                     static_cast<int>(profile.ownedWeapons.size())),
                          px + 24, py + panelH - 36, 14, kCyan);
    } else {
        int hy = py + 214;
        DrawRectangle(px + 24, hy, panelW - 48, panelH - 246, Color{12, 18, 26, 235});
        DrawRectangleLines(px + 24, hy, panelW - 48, panelH - 246, Color{72, 92, 108, 180});
        if (profile.matchHistory.empty()) {
            lf::ui::DrawTextU("Історія сесій поки порожня. Завершіть бій, щоб зберегти результат.",
                              px + 44, hy + 28, 16, kMuted);
        } else {
            int maxItems = std::min(static_cast<int>(profile.matchHistory.size()), 9);
            for (int i = 0; i < maxItems; ++i) {
                int iy = hy + 10 + i * 32;
                DrawRectangle(px + 34, iy, panelW - 68, 28, (i % 2 == 0) ? Color{20, 28, 36, 225} : Color{16, 22, 30, 225});
                lf::ui::DrawTextU(profile.matchHistory[i].c_str(), px + 46, iy + 6, 14, RAYWHITE);
            }
        }
    }

    return MenuAction::None;
}

} // namespace lf::ui
