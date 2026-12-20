#include "raylib.h"

#include "core/config.hpp"
#include "gameplay/bots.hpp"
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
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 4)");
#endif

    SetTargetFPS(cfg.targetFps);

    lf::world::Terrain terrain(cfg.defaultMap);
    terrain.BuildGraphics();

    lf::gameplay::Player player;
    player.Respawn(terrain);

    lf::gameplay::BotSystem bots;
    bots.SetMode(lf::gameplay::GameMode::Skirmish8, terrain);

    lf::gameplay::WeaponSystem weapons;
    weapons.ResetTargetsAndAmmo(terrain);

    lf::render::Renderer renderer;

    float elapsed = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        elapsed += dt;

        // Перемикання режимів гри: F1..F4
        if (IsKeyPressed(KEY_F1)) {
            bots.SetMode(lf::gameplay::GameMode::Train, terrain);
            weapons.ResetTargetsAndAmmo(terrain);
            player.Respawn(terrain);
        } else if (IsKeyPressed(KEY_F2)) {
            bots.SetMode(lf::gameplay::GameMode::Skirmish8, terrain);
            weapons.RefillAmmo();
            player.Respawn(terrain);
        } else if (IsKeyPressed(KEY_F3)) {
            bots.SetMode(lf::gameplay::GameMode::Capture12, terrain);
            weapons.RefillAmmo();
            player.Respawn(terrain);
        } else if (IsKeyPressed(KEY_F4)) {
            bots.SetMode(lf::gameplay::GameMode::Survival, terrain);
            weapons.RefillAmmo();
            player.Respawn(terrain);
        }

        if (!player.IsDead()) {
            for (int i = 0; i < weapons.GetWeaponCount(); ++i) {
                if (IsKeyPressed(KEY_ONE + i)) {
                    weapons.SwitchTo(i);
                }
            }
            float wheel = GetMouseWheelMove();
            if (wheel > 0.1f) weapons.CycleWeapon(-1);
            else if (wheel < -0.1f) weapons.CycleWeapon(1);

            // Поповнити боєкомплект за $100
            if (IsKeyPressed(KEY_B) && player.SpendCredits(100)) {
                weapons.RefillAmmo();
            }

            if (IsKeyPressed(KEY_T) && bots.GetMode() == lf::gameplay::GameMode::Train) {
                weapons.ResetTargetsAndAmmo(terrain);
            }
        }

        // Перемикання між 9 картами: клавіша M
        if (IsKeyPressed(KEY_M)) {
            terrain.NextMap();
            bots.SetMode(bots.GetMode(), terrain);
            if (bots.GetMode() == lf::gameplay::GameMode::Train) {
                weapons.ResetTargetsAndAmmo(terrain);
            }
            player.Respawn(terrain);
        }

        terrain.Update(dt);
        player.Update(dt, terrain, cfg.mouseSensitivity);
        bots.Update(dt, terrain, player);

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
            bots,
            player,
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

        bool showScoreboard = IsKeyDown(KEY_P);

        BeginDrawing();
        ClearBackground(terrain.GetSkyColor());

        renderer.DrawWorld(terrain, player, weapons, bots, elapsed);
        lf::ui::DrawHud(terrain, player, weapons, bots, showScoreboard);

        EndDrawing();
    }

    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
