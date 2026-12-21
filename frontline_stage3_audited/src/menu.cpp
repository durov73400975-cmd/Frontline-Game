#include "ui_font.hpp"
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
    static std::map<int, float> anim;   // плавне підсвічування кожної кнопки
    const bool hover = CheckCollisionPointRec(GetMousePosition(), rect);
    float& t = anim[static_cast<int>(rect.x) * 4096 + static_cast<int>(rect.y)];
    t += ((hover ? 1.0f : 0.0f) - t) * std::min(1.0f, GetFrameTime() * 12.0f);

    Rectangle r{rect.x + t * 6.0f, rect.y, rect.width, rect.height};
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

MenuAction MenuScreen::Draw(bool isPause,
                            lf::core::GameConfig& cfg,
                            lf::core::PlayerProfile& profile,
                            lf::gameplay::Player& player,
                            lf::gameplay::WeaponSystem& weapons,
                            const lf::world::Terrain& terrain,
                            const lf::gameplay::BotSystem& bots,
                            const lf::net::NetworkClient& net) {
    g_uiScale = std::max(0.5f, std::min(GetScreenHeight() / 720.0f, GetScreenWidth() / 1100.0f));
    Camera2D cam{};
    cam.zoom = g_uiScale;
    SetMouseScale(1.0f / g_uiScale, 1.0f / g_uiScale);
    BeginMode2D(cam);
    const int w = ViewW();
    DrawBackdrop(isPause, page_ == MenuPage::Main);
    if (page_ != MenuPage::Main) {
        DrawRectangleGradientH(0, 0, w, 62, Color{14, 20, 34, 250}, Color{30, 40, 62, 230});
        DrawRectangleGradientH(0, 62, w, 3, kGold, kCyan);
        lf::ui::DrawTextU("LINIA FRONTA", 24, 16, 30, kGold);
        const char* status = TextFormat("$%d   |   %d", player.GetCredits(), weapons.GetScore());
        lf::ui::DrawTextU(status, w - lf::ui::MeasureTextU(status, 18) - 24, 22, 18, RAYWHITE);
    }

    activeCfg_ = &cfg;
    activeCredits_ = player.GetCredits();
    MenuAction action = MenuAction::None;
    switch (page_) {
        case MenuPage::Main:      action = DrawMainPage(isPause, terrain, bots, net, profile); break;
        case MenuPage::Maps:      action = DrawMapsPage(terrain); break;
        case MenuPage::Shop:      action = DrawShopPage(profile, player, weapons); break;
        case MenuPage::Inventory: action = DrawInventoryPage(profile, player, weapons); break;
        case MenuPage::Settings:  action = DrawSettingsPage(cfg, net); break;
        case MenuPage::Stats:     action = DrawStatsPage(profile, weapons); break;
    }
    EndMode2D();
    SetMouseScale(1.0f, 1.0f);
    return action;
}

MenuAction MenuScreen::DrawMainPage(bool isPause,
                                    const lf::world::Terrain& terrain,
                                    const lf::gameplay::BotSystem& bots,
                                    const lf::net::NetworkClient& net,
                                    const lf::core::PlayerProfile& profile) {
    using lf::core::Txt;
    const int lang = activeCfg_ ? activeCfg_->language : 0;
    auto say = [lang](const char* ua, const char* en, const char* ru) { return lang == 0 ? ua : (lang == 2 ? ru : en); };
    static double opened = 0.0, lastSeen = -1.0;
    const double now = GetTime();
    if (now - lastSeen > 0.2) opened = now;
    lastSeen = now;
    const float age = static_cast<float>(now - opened);
    const int w = ViewW(), h = ViewH();
    const Color orange{240, 138, 40, 255};

    // Увесь лівий блок трохи нахилений, як на афіші
    const Vector2 origin{80.0f, 390.0f};
    const float tilt = -5.0f;
    const Vector2 mouse = Vector2Rotate(Vector2Subtract(GetMousePosition(), origin), -tilt * DEG2RAD);
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    rlPushMatrix();
    rlTranslatef(origin.x, origin.y, 0.0f);
    rlRotatef(tilt, 0.0f, 0.0f, 1.0f);

    auto ribbon = [](float x, float y, float height, const char* text) {   // вертикальна смуга з підписом
        DrawRectangleRec({x - 34, y, 26, height}, Color{12, 10, 9, 220});
        DrawRectangleRec({x, y, 50, height}, Color{12, 10, 9, 235});
        int size = 22;
        while (size > 10 && lf::ui::MeasureTextU(text, size) > height - 16) --size;
        rlPushMatrix();
        rlTranslatef(x + 25 + size * 0.5f, y + (height - lf::ui::MeasureTextU(text, size)) * 0.5f, 0.0f);
        rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
        lf::ui::DrawTextU(text, 0, 0, size, Color{235, 228, 214, 255});
        rlPopMatrix();
    };

    // Картка вибраної карти
    const auto& map = terrain.GetCurrentMapInfo();
    const Rectangle card{74, -278, 330, 128};
    const bool onCard = CheckCollisionPointRec(mouse, card);
    ribbon(0, card.y, card.height, say("КАРТА", "MAP", "КАРТА"));
    DrawRectangleRec(card, onCard ? Color{255, 250, 240, 250} : Color{240, 234, 222, 235});
    DrawRectangleRec({card.x, card.y + 94, card.width, 34}, Color{20, 17, 15, 245});
    lf::ui::DrawTextU(map.displayName, 90, -262, 34, Color{30, 24, 20, 255});
    lf::ui::DrawTextU(map.region, 90, -222, 15, Color{150, 70, 20, 255});
    lf::ui::DrawTextU(map.sizeLabel, 90, -202, 14, Color{70, 60, 52, 255});
    lf::ui::DrawTextU(say("Змінити карту", "Change map", "Сменить карту"), 90, -176, 16, RAYWHITE);

    static float anim[10] = {};
    static int selected = 0;
    int hit = -1;
    const char* items[] = {
        lf::core::Tr(lang, isPause ? Txt::Resume : Txt::Play),
        lf::core::Tr(lang, Txt::Shop),
        lf::core::Tr(lang, Txt::Inventory),
        lf::core::Tr(lang, Txt::Settings),
        lf::core::Tr(lang, Txt::Stats),
        isPause ? lf::core::Tr(lang, Txt::ReturnLobby) : nullptr,
        lf::core::Tr(lang, Txt::Exit)};
    float y = -116.0f;
    ribbon(0, y, isPause ? 366.0f : 318.0f, say("ОСНОВНЕ МЕНЮ", "MAIN MENU", "ОСНОВНОЕ МЕНЮ"));
    for (int i = 0; i < 7; ++i) {
        if (!items[i]) continue;
        const float rowH = i == 0 ? 66.0f : 48.0f;
        const Rectangle row{64, y, 400, rowH};
        const bool hover = CheckCollisionPointRec(mouse, row);
        if (hover) selected = i;
        anim[i] += ((selected == i ? 1.0f : 0.0f) - anim[i]) * std::min(1.0f, GetFrameTime() * 14.0f);
        const float k = std::clamp((age - i * 0.05f) / 0.3f, 0.0f, 1.0f);
        const float x = 76.0f - (1.0f - k) * (1.0f - k) * 120.0f + anim[i] * 10.0f;
        int size = i == 0 ? 50 : 36;
        while (size > 18 && lf::ui::MeasureTextU(items[i], size) > 370) --size;
        const float tw = static_cast<float>(lf::ui::MeasureTextU(items[i], size));
        if (anim[i] > 0.02f) DrawRectangleRec({x - 12, y + 3, (tw + 58) * anim[i], rowH - 6}, Fade(orange, anim[i]));
        const int ty = static_cast<int>(y + (rowH - size) * 0.5f);
        if (selected != i) lf::ui::DrawTextU(items[i], static_cast<int>(x) + 2, ty + 3, size, Fade(BLACK, 0.6f * k));
        lf::ui::DrawTextU(items[i], static_cast<int>(x), ty, size, Fade(selected == i ? Color{32, 20, 10, 255} : Color{240, 232, 218, 255}, k));
        if (selected == i) {
            const float ax = x + tw + 18, ay = y + rowH * 0.5f;
            DrawLineEx({ax, ay - 11}, {ax + 11, ay}, 5.0f, RAYWHITE);
            DrawLineEx({ax + 11, ay}, {ax, ay + 11}, 5.0f, RAYWHITE);
        }
        if (hover && click) hit = i;
        y += rowH;
    }
    rlPopMatrix();

    if (click && onCard) page_ = MenuPage::Maps;
    if (hit == 0) return MenuAction::StartOrResume;
    if (hit == 1) page_ = MenuPage::Shop;
    if (hit == 2) page_ = MenuPage::Inventory;
    if (hit == 3) page_ = MenuPage::Settings;
    if (hit == 4) page_ = MenuPage::Stats;
    if (hit == 5) return MenuAction::ReturnToLobby;
    if (hit == 6) return MenuAction::ExitGame;

    lf::ui::DrawTextU("LINIA FRONTA", w - lf::ui::MeasureTextU("LINIA FRONTA", 46) - 48, 40, 46, Color{255, 244, 222, 255});
    const char* info = TextFormat("$%d   •   %d/44", activeCredits_, static_cast<int>(profile.ownedWeapons.size()));
    lf::ui::DrawTextU(info, w - lf::ui::MeasureTextU(info, 20) - 48, 92, 20, Color{255, 220, 160, 255});

    // Режим, сторона, мова та мережа внизу праворуч
    const float bw = 190.0f, x1 = w - bw * 2 - 58, x2 = w - bw - 48, y1 = h - 118.0f, y2 = h - 66.0f;
    const Color base{22, 16, 12, 215}, over{120, 70, 28, 245};
    if (DrawButton({x1, y1, bw, 42}, TextFormat("%s: %s", lf::core::Tr(lang, Txt::Mode), bots.GetModeName()), base, over, 16, orange))
        return MenuAction::CycleMode;
    if (DrawButton({x2, y1, bw, 42}, TextFormat("%s: %s", lf::core::Tr(lang, Txt::Faction), lf::core::GetFactionShort(activeCfg_ ? activeCfg_->faction : 0)), base, over, 16, orange))
        return MenuAction::CycleFaction;
    if (DrawButton({x1, y2, bw, 42}, lf::core::GetLanguageName(lang), base, over, 16, orange)) {
        if (activeCfg_) activeCfg_->language = (lang + 1) % lf::core::kLangCount;
        return MenuAction::ApplyGraphics;
    }
    if (DrawButton({x2, y2, bw, 42}, TextFormat("NET: %s", net.GetModeLabel()), base, over, 16, orange))
        return MenuAction::ToggleOnline;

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
    int w = ViewW();
    int h = ViewH();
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
    int w = ViewW();
    int h = ViewH();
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
