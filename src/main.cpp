#include "raylib.h"

#include "core/config.hpp"
#include "gameplay/player.hpp"
#include "render/renderer.hpp"
#include "ui/hud.hpp"
#include "world/terrain.hpp"

int main() {
    auto cfg = lf::core::LoadConfig("config.json");

#if defined(PLATFORM_ANDROID)
    InitWindow(0, 0, "Linia Fronta");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 0)");
#endif

    SetTargetFPS(cfg.targetFps);

    lf::world::Terrain terrain(cfg.defaultMap);
    lf::gameplay::Player player;
    lf::render::Renderer renderer;

    float elapsed = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        elapsed += dt;

        player.Update(dt, terrain, cfg.mouseSensitivity);

        BeginDrawing();
        ClearBackground(Color{135, 175, 215, 255}); // Небо

        renderer.DrawWorld(terrain, player.GetCamera(), elapsed);
        lf::ui::DrawHud(terrain, player);

        EndDrawing();
    }

    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
