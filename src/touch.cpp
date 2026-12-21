#include "touch.hpp"
#include "ui_font.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#if defined(__ANDROID__)
#include <android_native_app_glue.h>
extern "C" struct android_app* GetAndroidApp(void);
#endif

namespace lf::touch {
namespace {

constexpr int kFire = -1;   // ліва кнопка миші
constexpr int kEdit = -2;
constexpr int kJoy = 1000, kLook = 1001, kNone = 1002;

struct Button { const char* label; int key; float x, y, r; bool down = false, prev = false; };

// x, y — частки екрана; r — частка висоти
const std::vector<Button> kDefaults = {
    {"ВОГОНЬ", kFire, .87f, .73f, .095f},
    {"ПРИЦІЛ", KEY_Q, .95f, .52f, .060f},
    {"СТРИБОК", KEY_SPACE, .73f, .86f, .065f},
    {"СІСТИ", KEY_C, .64f, .88f, .052f},
    {"ЛЯГТИ", KEY_Z, .56f, .88f, .052f},
    {"ЗАРЯД", KEY_R, .77f, .64f, .058f},
    {"АВТО", KEY_E, .72f, .48f, .052f},
    {"ДРОН", KEY_G, .80f, .40f, .052f},
    {"ВНИЗ", KEY_LEFT_CONTROL, .65f, .70f, .048f},
    {"БИНТ", KEY_H, .36f, .88f, .048f},
    {"КАМЕРА", KEY_V, .88f, .38f, .048f},
    {"КАРТА", KEY_TAB, .34f, .09f, .045f},
    {"МЕНЮ", KEY_ESCAPE, .27f, .09f, .045f},
    {"КНОПКИ", kEdit, .41f, .09f, .045f},
};

std::vector<Button> g_btn = kDefaults;
Vector2 g_joy{.14f, .72f}, g_knob{0, 0}, g_look{0, 0};
float g_scale = 1.0f;
bool g_needHeal = false;
bool g_loaded = false, g_edit = false, g_playing = false;
std::map<int, int> g_owner;       // id пальця -> індекс кнопки / kJoy / kLook
std::map<int, Vector2> g_last;    // попередня позиція пальця
bool g_w, g_a, g_s, g_d, g_run;
bool g_pw, g_pa, g_ps, g_pd, g_prun;

std::string Path() {
#if defined(__ANDROID__)
    return std::string(GetAndroidApp()->activity->internalDataPath) + "/touch_layout.txt";
#else
    return "touch_layout.txt";
#endif
}

void Save() {
    std::ofstream f(Path());
    f << g_scale << ' ' << g_joy.x << ' ' << g_joy.y << '\n';
    for (const auto& b : g_btn) f << b.x << ' ' << b.y << '\n';
}

void Load() {
    g_loaded = true;
    std::ifstream f(Path());
    float s, x, y;
    if (!(f >> s >> x >> y)) return;
    g_scale = std::clamp(s, 0.6f, 1.6f);
    g_joy = {x, y};
    for (auto& b : g_btn) {
        if (!(f >> x >> y)) break;
        b.x = std::clamp(x, 0.02f, 0.98f);
        b.y = std::clamp(y, 0.04f, 0.96f);
    }
}

Vector2 Px(float x, float y) { return {x * GetScreenWidth(), y * GetScreenHeight()}; }
float Radius(float r) { return r * g_scale * GetScreenHeight(); }
float JoyRadius() { return Radius(0.15f); }

Rectangle Tool(int i) {   // панель редактора: менше, більше, скинути, готово
    float w = GetScreenWidth() * 0.14f, h = GetScreenHeight() * 0.11f;
    return {GetScreenWidth() * 0.2f + i * (w + 10), GetScreenHeight() * 0.2f, w, h};
}

} // namespace

bool Enabled() {
#if defined(__ANDROID__)
    return true;
#else
    return false;
#endif
}

void Update(bool playing) {
    if (!Enabled()) return;
    if (!g_loaded) Load();
    g_playing = playing;
    g_look = {0, 0};
    g_knob = {0, 0};
    for (auto& b : g_btn) { b.prev = b.down; b.down = false; }
    g_pw = g_w; g_pa = g_a; g_ps = g_s; g_pd = g_d; g_prun = g_run;
    g_w = g_a = g_s = g_d = g_run = false;

    std::map<int, Vector2> now;
    const int n = GetTouchPointCount();
    for (int i = 0; i < n; ++i) now[GetTouchPointId(i)] = GetTouchPosition(i);

    for (auto& [id, p] : now) {
        const bool fresh = !g_last.count(id);
        if (!playing) { g_owner[id] = kNone; continue; }   // палець із меню не стріляє
        if (fresh) {
            int owner = kNone;
            for (int i = 0; i < (int)g_btn.size(); ++i)
                if (CheckCollisionPointCircle(p, Px(g_btn[i].x, g_btn[i].y), Radius(g_btn[i].r))) owner = i;
            if (owner == kNone && CheckCollisionPointCircle(p, Px(g_joy.x, g_joy.y), JoyRadius() * 1.3f)) owner = kJoy;
            if (g_edit) {
                if (CheckCollisionPointRec(p, Tool(0))) { g_scale = std::max(0.6f, g_scale - 0.1f); owner = kNone; }
                if (CheckCollisionPointRec(p, Tool(1))) { g_scale = std::min(1.6f, g_scale + 0.1f); owner = kNone; }
                if (CheckCollisionPointRec(p, Tool(2))) { g_btn = kDefaults; g_joy = {.14f, .72f}; g_scale = 1; owner = kNone; }
                if (CheckCollisionPointRec(p, Tool(3))) { g_edit = false; Save(); owner = kNone; }
            } else if (owner == kNone) {
                owner = kLook;
            } else if (owner < kJoy && g_btn[owner].key == kEdit) {
                g_edit = true;
                owner = kNone;
            }
            g_owner[id] = owner;
        }
        const int o = g_owner[id];
        if (g_edit) {
            Vector2 pos{std::clamp(p.x / GetScreenWidth(), 0.02f, 0.98f),
                        std::clamp(p.y / GetScreenHeight(), 0.04f, 0.96f)};
            if (o == kJoy) g_joy = pos;
            else if (o >= 0 && o < kJoy) { g_btn[o].x = pos.x; g_btn[o].y = pos.y; }
        } else if (o == kJoy) {
            Vector2 c = Px(g_joy.x, g_joy.y);
            float x = (p.x - c.x) / JoyRadius(), y = (p.y - c.y) / JoyRadius();
            const float len = std::sqrt(x * x + y * y);
            g_run = len > 1.25f && y < -0.8f;   // потягнути далеко вгору = біг
            if (len > 1) { x /= len; y /= len; }
            g_knob = {x, y};
            g_w = y < -0.35f; g_s = y > 0.35f; g_a = x < -0.35f; g_d = x > 0.35f;
        } else if (o == kLook && !fresh) {
            g_look.x += (p.x - g_last[id].x) / GetScreenHeight();
            g_look.y += (p.y - g_last[id].y) / GetScreenHeight();
        } else if (o >= 0 && o < kJoy) {
            g_btn[o].down = true;
        }
    }
    g_last = now;
}

void Draw() {
    if (!Enabled()) return;
    if (g_edit) DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.5f));
    auto text = [](const char* s, Vector2 c, int size) {
        lf::ui::DrawTextU(s, (int)c.x - lf::ui::MeasureTextU(s, size) / 2, (int)c.y - size / 2, size, RAYWHITE);
    };
    const Vector2 c = Px(g_joy.x, g_joy.y);
    const float jr = JoyRadius();
    DrawCircleV(c, jr, Fade(BLACK, 0.3f));
    DrawCircleLines((int)c.x, (int)c.y, jr, Fade(RAYWHITE, 0.6f));
    DrawCircleV({c.x + g_knob.x * jr, c.y + g_knob.y * jr}, jr * 0.4f, Fade(RAYWHITE, 0.45f));
    for (const auto& b : g_btn) {
        const Vector2 p = Px(b.x, b.y);
        const float r = Radius(b.r);
        DrawCircleV(p, r, Fade(b.down ? ORANGE : BLACK, b.down ? 0.7f : 0.35f));
        DrawCircleLines((int)p.x, (int)p.y, r, Fade(RAYWHITE, 0.6f));
        if (g_needHeal && b.key == KEY_H) {
            const float glow = 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * 6.0f);
            DrawCircleV(p, r * (1.25f + 0.2f * glow), Fade(GREEN, 0.25f + 0.25f * glow));
            DrawCircleV(p, r, Fade(LIME, 0.6f));
        }
        text(b.label, p, std::max(10, (int)(r * 0.38f)));
    }
    if (!g_edit) return;
    const char* names[] = {"МЕНШЕ", "БІЛЬШЕ", "СКИНУТИ", "ГОТОВО"};
    for (int i = 0; i < 4; ++i) {
        const Rectangle t = Tool(i);
        DrawRectangleRec(t, i == 3 ? DARKGREEN : DARKGRAY);
        text(names[i], {t.x + t.width / 2, t.y + t.height / 2}, (int)(t.height * 0.35f));
    }
}

void SetNeedHeal(bool need) { g_needHeal = need; }

Vector2 Look() { return g_edit ? Vector2{0, 0} : g_look; }

bool KeyDown(int key) {
    if (!Enabled()) return IsKeyDown(key);
    if (!g_playing) return IsKeyDown(key);
    if ((key == KEY_W && g_w) || (key == KEY_A && g_a) || (key == KEY_S && g_s) ||
        (key == KEY_D && g_d) || (key == KEY_LEFT_SHIFT && g_run)) return true;
    for (const auto& b : g_btn) if (b.key == key && b.down) return true;
    return IsKeyDown(key);
}

bool KeyPressed(int key) {
    if (!Enabled() || !g_playing) return IsKeyPressed(key);
    if ((key == KEY_W && g_w && !g_pw) || (key == KEY_A && g_a && !g_pa) || (key == KEY_S && g_s && !g_ps) ||
        (key == KEY_D && g_d && !g_pd) || (key == KEY_LEFT_SHIFT && g_run && !g_prun)) return true;
    for (const auto& b : g_btn) if (b.key == key && b.down && !b.prev) return true;
    return IsKeyPressed(key);
}

// На телефоні raylib вважає будь-який дотик кліком, тому стріляє лише кнопка
bool MouseDown(int button) {
    if (!Enabled()) return IsMouseButtonDown(button);
    return button == MOUSE_BUTTON_LEFT && KeyDown(kFire);
}

bool MousePressed(int button) {
    if (!Enabled()) return IsMouseButtonPressed(button);
    return button == MOUSE_BUTTON_LEFT && KeyPressed(kFire);
}

} // namespace lf::touch
