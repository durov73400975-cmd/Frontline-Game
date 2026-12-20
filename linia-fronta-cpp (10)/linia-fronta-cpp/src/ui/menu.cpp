#include "ui/menu.hpp"

#include <algorithm>

#include "raylib.h"

namespace lf::ui {

namespace {
bool DrawButton(Rectangle rect, const char* text, Color baseCol, Color hoverCol, int fontSize = 20) {
    Vector2 m = GetMousePosition();
    bool hover = CheckCollisionPointRec(m, rect);
    DrawRectangleRec(rect, hover ? hoverCol : baseCol);
    DrawRectangleLinesEx(rect, 2.0f, hover ? Color{255, 220, 110, 255} : Color{160, 175, 160, 180});
    int tw = MeasureText(text, fontSize);
    DrawText(text,
             static_cast<int>(rect.x + (rect.width - tw) * 0.5f),
             static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f),
             fontSize, RAYWHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
} // namespace

MenuAction MenuScreen::Draw(bool isPause,
                            lf::core::GameConfig& cfg,
                            const lf::world::Terrain& terrain,
                            const lf::gameplay::BotSystem& bots) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    // Затемнення фону над живою 3D-сценою
    DrawRectangle(0, 0, w, h, Color{8, 12, 10, isPause ? 155 : 120});

    // Бокова панель меню (як у класичній «Линии фронта»)
    int panelW = std::min(360, w - 40);
    int px = 36;
    int py = std::max(36, h / 2 - 220);
    DrawRectangle(px, py, panelW, 440, Color{14, 20, 16, 215});
    DrawRectangleLines(px, py, panelW, 440, Color{225, 190, 95, 220});

    DrawText("LINIA FRONTA", px + 24, py + 24, 30, Color{255, 212, 96, 255});
    DrawText(isPause ? "PAUSED  |  C++ STAGE 6" : "NATIVE C++  |  STAGE 6",
             px + 24, py + 60, 15, Color{185, 210, 185, 255});

    float bx = static_cast<float>(px + 24);
    float bw = static_cast<float>(panelW - 48);
    float bh = 44.0f;
    Color colNormal = Color{38, 52, 42, 240};
    Color colHover = Color{58, 82, 62, 255};
    Color colAccent = Color{118, 84, 30, 245};
    Color colAccentHover = Color{158, 114, 42, 255};

    if (!showSettings_) {
        if (DrawButton({bx, static_cast<float>(py + 102), bw, bh},
                       isPause ? "RESUME" : "PLAY", colAccent, colAccentHover, 22)) {
            return MenuAction::StartOrResume;
        }
        if (DrawButton({bx, static_cast<float>(py + 158), bw, bh},
                       TextFormat("MODE: %s", bots.GetModeName()), colNormal, colHover, 19)) {
            return MenuAction::CycleMode;
        }
        if (DrawButton({bx, static_cast<float>(py + 214), bw, bh},
                       TextFormat("MAP: %s", terrain.GetMapId().c_str()), colNormal, colHover, 19)) {
            return MenuAction::CycleMap;
        }
        if (DrawButton({bx, static_cast<float>(py + 270), bw, bh},
                       "SETTINGS", colNormal, colHover, 19)) {
            showSettings_ = true;
        }
        if (DrawButton({bx, static_cast<float>(py + 326), bw, bh},
                       "EXIT", Color{84, 32, 30, 240}, Color{130, 46, 42, 255}, 19)) {
            return MenuAction::ExitGame;
        }
        DrawText("ESC: Pause/Menu | TAB: Mouse lock", px + 24, py + 394, 13, LIGHTGRAY);
    } else {
        DrawText("SETTINGS", px + 24, py + 98, 22, Color{255, 212, 96, 255});

        // Гучність
        DrawText(TextFormat("Volume: %.0f%%", cfg.masterVolume * 100.0f), px + 24, py + 142, 17, RAYWHITE);
        if (DrawButton({bx, static_cast<float>(py + 168), 64.0f, 36.0f}, "-", colNormal, colHover, 22)) {
            cfg.masterVolume = std::max(0.0f, cfg.masterVolume - 0.1f);
        }
        if (DrawButton({bx + bw - 64.0f, static_cast<float>(py + 168), 64.0f, 36.0f}, "+", colNormal, colHover, 22)) {
            cfg.masterVolume = std::min(1.0f, cfg.masterVolume + 0.1f);
        }
        DrawRectangle(static_cast<int>(bx + 76), py + 180, static_cast<int>(bw - 152), 12, Color{40, 44, 40, 240});
        DrawRectangle(static_cast<int>(bx + 76), py + 180, static_cast<int>((bw - 152) * cfg.masterVolume), 12, Color{95, 200, 110, 255});

        // Чутливість миші
        DrawText(TextFormat("Sensitivity: %.4f", cfg.mouseSensitivity), px + 24, py + 224, 17, RAYWHITE);
        if (DrawButton({bx, static_cast<float>(py + 250), 64.0f, 36.0f}, "-", colNormal, colHover, 22)) {
            cfg.mouseSensitivity = std::max(0.0008f, cfg.mouseSensitivity - 0.0005f);
        }
        if (DrawButton({bx + bw - 64.0f, static_cast<float>(py + 250), 64.0f, 36.0f}, "+", colNormal, colHover, 22)) {
            cfg.mouseSensitivity = std::min(0.010f, cfg.mouseSensitivity + 0.0005f);
        }

        // Режим графіки
        if (DrawButton({bx, static_cast<float>(py + 302), bw, 38.0f},
                       cfg.lowGraphics ? "Graphics: LOW" : "Graphics: HIGH", colNormal, colHover, 17)) {
            cfg.lowGraphics = !cfg.lowGraphics;
        }

        if (DrawButton({bx, static_cast<float>(py + 356), bw, 42.0f},
                       "BACK", colAccent, colAccentHover, 19)) {
            showSettings_ = false;
        }
    }

    return MenuAction::None;
}

} // namespace lf::ui
