#include "raylib.h"

#include "core/config.hpp"
#include "gameplay/player.hpp"
#include "gameplay/weapons.hpp"
#include "render/renderer.hpp"
#include "ui/hud.hpp"
#include "world/terrain.hpp"

int main() {
    auto cfg = lf::core::LoadConfig("config.json");

#if defined(PLATFORM_ANDROID)
    InitWindow(0, 0, "Linia Fronta");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 2)");
#endif

    SetTargetFPS(cfg.targetFps);

    lf::world::Terrain terrain(cfg.defaultMap);
    terrain.BuildGraphics();

    lf::gameplay::Player player;
    player.Respawn(terrain);

    lf::gameplay::WeaponSystem weapons;
    weapons.ResetTargetsAndAmmo(terrain);

    lf::render::Renderer renderer;

    float elapsed = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        elapsed += dt;

        // Перемикання зброї клавішами 1-7 та колесом миші
        if (!player.IsDead()) {
            for (int i = 0; i < weapons.GetWeaponCount(); ++i) {
                if (IsKeyPressed(KEY_ONE + i)) {
                    weapons.SwitchTo(i);
                }
            }
            float wheel = GetMouseWheelMove();
            if (wheel > 0.1f) weapons.CycleWeapon(-1);
            else if (wheel < -0.1f) weapons.CycleWeapon(1);

            if (IsKeyPressed(KEY_T)) {
                weapons.ResetTargetsAndAmmo(terrain);
            }
        }

        player.Update(dt, terrain, cfg.mouseSensitivity);

        bool canShoot = !player.IsDead() && (player.IsCursorLocked() || IsKeyDown(KEY_F));
#if defined(PLATFORM_ANDROID)
        canShoot = !player.IsDead();
#endif
        bool fireHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_F);
        bool firePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_F);
        bool reloadPressed = IsKeyPressed(KEY_R) && !player.IsDead();

        float recoilPitch = 0.0f;
        float recoilYaw = 0.0f;
        weapons.Update(
            dt,
            terrain,
            player.GetEyePosition(),
            player.GetAimDirection(),
            fireHeld,
            firePressed,
            player.IsAiming(),
            player.GetStance() == lf::gameplay::Stance::Crouching,
            player.GetStance() == lf::gameplay::Stance::Prone,
            reloadPressed,
            canShoot,
            recoilPitch,
            recoilYaw);

        if (recoilPitch != 0.0f || recoilYaw != 0.0f) {
            player.ApplyRecoil(recoilPitch, recoilYaw);
        }

        BeginDrawing();
        ClearBackground(Color{132, 174, 214, 255});

        renderer.DrawWorld(terrain, player, weapons, elapsed);
        lf::ui::DrawHud(terrain, player, weapons);

        EndDrawing();
    }

    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
