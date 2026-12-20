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
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 1)");
#endif

    SetTargetFPS(cfg.targetFps);

    lf::world::Terrain terrain(cfg.defaultMap);
    terrain.BuildGraphics();

    lf::gameplay::Player player;
    player.Respawn(terrain);

    lf::render::Renderer renderer;

    float elapsed = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        elapsed += dt;

        player.Update(dt, terrain, cfg.mouseSensitivity);

        BeginDrawing();
        ClearBackground(Color{132, 174, 214, 255}); // Небо

        renderer.DrawWorld(terrain, player, elapsed);
        lf::ui::DrawHud(terrain, player);

        EndDrawing();
    }

    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
