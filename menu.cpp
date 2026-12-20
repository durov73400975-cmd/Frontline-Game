#include "menu.hpp"

#include <algorithm>

#include "raylib.h"

namespace lf::ui {

namespace {
bool DrawButton(Rectangle rect, const char* text, Color baseCol, Color hoverCol, int fontSize = 19) {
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
                            const lf::core::PlayerProfile& profile,
                            const lf::world::Terrain& terrain,
                            const lf::gameplay::BotSystem& bots,
                            const lf::net::NetworkClient& net) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    DrawRectangle(0, 0, w, h, Color{8, 12, 10, static_cast<unsigned char>(isPause ? 160 : 120)});

    int panelW = std::min(380, w - 36);
    int panelH = 492;
    int px = 36;
    int py = std::max(24, h / 2 - panelH / 2);
    DrawRectangle(px, py, panelW, panelH, Color{14, 20, 16, 220});
    DrawRectangleLines(px, py, panelW, panelH, Color{225, 190, 95, 220});

    DrawText("LINIA FRONTA", px + 24, py + 20, 30, Color{255, 212, 96, 255});
    DrawText(isPause ? "PAUSED  |  C++ STAGE 7" : "NATIVE C++  |  STAGE 7",
             px + 24, py + 56, 15, Color{185, 210, 185, 255});

    float bx = static_cast<float>(px + 24);
    float bw = static_cast<float>(panelW - 48);
    float bh = 42.0f;
    Color colNormal = Color{38, 52, 42, 240};
    Color colHover = Color{58, 82, 62, 255};
    Color colAccent = Color{118, 84, 30, 245};
    Color colAccentHover = Color{158, 114, 42, 255};

    if (page_ == SubPage::Main) {
        if (DrawButton({bx, static_cast<float>(py + 92), bw, bh},
                       isPause ? "RESUME" : "PLAY", colAccent, colAccentHover, 21)) {
            return MenuAction::StartOrResume;
        }
        if (DrawButton({bx, static_cast<float>(py + 144), bw, bh},
                       TextFormat("MODE: %s", bots.GetModeName()), colNormal, colHover, 18)) {
            return MenuAction::CycleMode;
        }
        if (DrawButton({bx, static_cast<float>(py + 196), bw, bh},
                       TextFormat("MAP: %s", terrain.GetMapId().c_str()), colNormal, colHover, 18)) {
            return MenuAction::CycleMap;
        }
        if (DrawButton({bx, static_cast<float>(py + 248), bw, bh},
                       TextFormat("NET: %s", net.GetModeLabel()), colNormal, colHover, 17)) {
            return MenuAction::ToggleOnline;
        }
        if (DrawButton({bx, static_cast<float>(py + 300), bw, bh},
                       "STATS & ACHIEVEMENTS", colNormal, colHover, 17)) {
            page_ = SubPage::Stats;
        }
        if (DrawButton({bx, static_cast<float>(py + 352), bw, bh},
                       "SETTINGS", colNormal, colHover, 18)) {
            page_ = SubPage::Settings;
        }
        if (DrawButton({bx, static_cast<float>(py + 404), bw, bh},
                       "EXIT", Color{84, 32, 30, 240}, Color{130, 46, 42, 255}, 18)) {
            return MenuAction::ExitGame;
        }
        DrawText("ESC: Pause/Menu | TAB: Mouse lock", px + 24, py + 458, 13, LIGHTGRAY);
    } else if (page_ == SubPage::Settings) {
        DrawText("SETTINGS", px + 24, py + 94, 22, Color{255, 212, 96, 255});

        DrawText(TextFormat("Volume: %.0f%%", cfg.masterVolume * 100.0f), px + 24, py + 138, 17, RAYWHITE);
        if (DrawButton({bx, static_cast<float>(py + 164), 64.0f, 36.0f}, "-", colNormal, colHover, 22)) {
            cfg.masterVolume = std::max(0.0f, cfg.masterVolume - 0.1f);
        }
        if (DrawButton({bx + bw - 64.0f, static_cast<float>(py + 164), 64.0f, 36.0f}, "+", colNormal, colHover, 22)) {
            cfg.masterVolume = std::min(1.0f, cfg.masterVolume + 0.1f);
        }
        DrawRectangle(static_cast<int>(bx + 76), py + 176, static_cast<int>(bw - 152), 12, Color{40, 44, 40, 240});
        DrawRectangle(static_cast<int>(bx + 76), py + 176, static_cast<int>((bw - 152) * cfg.masterVolume), 12, Color{95, 200, 110, 255});

        DrawText(TextFormat("Sensitivity: %.4f", cfg.mouseSensitivity), px + 24, py + 220, 17, RAYWHITE);
        if (DrawButton({bx, static_cast<float>(py + 246), 64.0f, 36.0f}, "-", colNormal, colHover, 22)) {
            cfg.mouseSensitivity = std::max(0.0008f, cfg.mouseSensitivity - 0.0005f);
        }
        if (DrawButton({bx + bw - 64.0f, static_cast<float>(py + 246), 64.0f, 36.0f}, "+", colNormal, colHover, 22)) {
            cfg.mouseSensitivity = std::min(0.010f, cfg.mouseSensitivity + 0.0005f);
        }

        if (DrawButton({bx, static_cast<float>(py + 300), bw, 38.0f},
                       cfg.lowGraphics ? "Graphics: LOW" : "Graphics: HIGH", colNormal, colHover, 17)) {
            cfg.lowGraphics = !cfg.lowGraphics;
        }

        DrawText(TextFormat("Broker: %s", net.GetStatus().brokerUrl.c_str()), px + 24, py + 356, 12, LIGHTGRAY);
        DrawText(TextFormat("Topic: %s  Room: %s", net.GetStatus().topicPrefix.c_str(), net.GetStatus().roomCode.c_str()),
                 px + 24, py + 374, 12, LIGHTGRAY);

        if (DrawButton({bx, static_cast<float>(py + 412), bw, 42.0f},
                       "BACK", colAccent, colAccentHover, 19)) {
            page_ = SubPage::Main;
        }
    } else {
        DrawText("STATS & ACHIEVEMENTS", px + 24, py + 94, 20, Color{255, 212, 96, 255});
        DrawText(TextFormat("Kills: %d   Deaths: %d", profile.totalKills, profile.totalDeaths), px + 24, py + 132, 16, RAYWHITE);
        DrawText(TextFormat("Headshots: %d   Hits: %d", profile.totalHeadshots, profile.totalHits), px + 24, py + 158, 16, RAYWHITE);
        DrawText(TextFormat("Best Wave: %d   Credits: $%d", profile.bestWave, profile.savedCredits), px + 24, py + 184, 16, RAYWHITE);
        DrawText(TextFormat("Explosive/FPV Kills: %d", profile.totalExplosiveKills), px + 24, py + 210, 16, RAYWHITE);

        auto drawAch = [&](int y, const char* label, bool unlocked) {
            Color c = unlocked ? Color{110, 235, 125, 255} : Color{130, 130, 130, 200};
            DrawText(unlocked ? "[OK]" : "[  ]", px + 24, y, 15, c);
            DrawText(label, px + 72, y, 15, unlocked ? RAYWHITE : Color{150, 150, 150, 210});
        };

        drawAch(py + 250, "First Blood (1 kill)", profile.achFirstBlood);
        drawAch(py + 276, "Sharpshooter (5 headshots)", profile.achSharpshooter);
        drawAch(py + 302, "Veteran (25 kills)", profile.achVeteran);
        drawAch(py + 328, "Wave Survivor (Wave 3+)", profile.achSurvivor);
        drawAch(py + 354, "Drone Pilot (1 blast kill)", profile.achDronePilot);
        drawAch(py + 380, "Quartermaster ($500+)", profile.achQuartermaster);

        if (DrawButton({bx, static_cast<float>(py + 418), bw, 42.0f},
                       "BACK", colAccent, colAccentHover, 19)) {
            page_ = SubPage::Main;
        }
    }

    return MenuAction::None;
}

} // namespace lf::ui
