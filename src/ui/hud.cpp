#include "ui/hud.hpp"

#include "raylib.h"

namespace lf::ui {

void DrawHud(const lf::world::Terrain& terrain, const lf::gameplay::Player& player) {
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    // Простий приціл
    DrawLine(w / 2 - 8, h / 2, w / 2 + 8, h / 2, RAYWHITE);
    DrawLine(w / 2, h / 2 - 8, w / 2, h / 2 + 8, RAYWHITE);

    // Інфо-панель Етапу 0
    DrawRectangle(12, 12, 340, 86, Color{0, 0, 0, 140});
    DrawText("LINIA FRONTA C++ | STAGE 0", 22, 22, 18, Color{255, 210, 90, 255});
    DrawText(TextFormat("Map: %s | FPS: %d", terrain.GetMapId().c_str(), GetFPS()), 22, 46, 16, RAYWHITE);
#if !defined(PLATFORM_ANDROID)
    DrawText(player.IsCursorLocked() ? "WASD move | Shift sprint | TAB unlock cursor" : "Press TAB to lock mouse", 22, 68, 14, LIGHTGRAY);
#else
    DrawText("Android build active (drag to look)", 22, 68, 14, LIGHTGRAY);
#endif
}

} // namespace lf::ui
