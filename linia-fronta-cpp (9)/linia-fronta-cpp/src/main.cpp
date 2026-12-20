#include "raylib.h"

#include "core/config.hpp"
#include "gameplay/bots.hpp"
#include "gameplay/player.hpp"
#include "gameplay/vehicles.hpp"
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
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 5)");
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

    lf::gameplay::VehicleSystem vehicles;
    vehicles.SpawnDefaults(terrain);

    lf::render::Renderer renderer;

    float elapsed = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        elapsed += dt;

        // Режими: F1..F4
        if (IsKeyPressed(KEY_F1)) {
            bots.SetMode(lf::gameplay::GameMode::Train, terrain);
            weapons.ResetTargetsAndAmmo(terrain);
            vehicles.SpawnDefaults(terrain);
            player.Respawn(terrain);
        } else if (IsKeyPressed(KEY_F2)) {
            bots.SetMode(lf::gameplay::GameMode::Skirmish8, terrain);
            weapons.RefillAmmo();
            vehicles.SpawnDefaults(terrain);
            player.Respawn(terrain);
        } else if (IsKeyPressed(KEY_F3)) {
            bots.SetMode(lf::gameplay::GameMode::Capture12, terrain);
            weapons.RefillAmmo();
            vehicles.SpawnDefaults(terrain);
            player.Respawn(terrain);
        } else if (IsKeyPressed(KEY_F4)) {
            bots.SetMode(lf::gameplay::GameMode::Survival, terrain);
            weapons.RefillAmmo();
            vehicles.SpawnDefaults(terrain);
            player.Respawn(terrain);
        }

        // Карти: M (9 карт)
        if (IsKeyPressed(KEY_M)) {
            terrain.NextMap();
            bots.SetMode(bots.GetMode(), terrain);
            vehicles.SpawnDefaults(terrain);
            if (bots.GetMode() == lf::gameplay::GameMode::Train) {
                weapons.ResetTargetsAndAmmo(terrain);
            }
            player.Respawn(terrain);
        }

        // Посадка в техніку (E) і запуск FPV-дрона (G)
        if (IsKeyPressed(KEY_E)) {
            vehicles.ToggleVehicle(player);
        }
        if (IsKeyPressed(KEY_G)) {
            vehicles.ToggleDrone(player);
        }

        if (!player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
            for (int i = 0; i < weapons.GetWeaponCount(); ++i) {
                if (IsKeyPressed(KEY_ONE + i)) weapons.SwitchTo(i);
            }
            float wheel = GetMouseWheelMove();
            if (wheel > 0.1f) weapons.CycleWeapon(-1);
            else if (wheel < -0.1f) weapons.CycleWeapon(1);

            if (IsKeyPressed(KEY_B) && player.SpendCredits(100)) {
                weapons.RefillAmmo();
            }
            if (IsKeyPressed(KEY_T) && bots.GetMode() == lf::gameplay::GameMode::Train) {
                weapons.ResetTargetsAndAmmo(terrain);
            }
        }

        terrain.Update(dt);

        if (!vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
            player.Update(dt, terrain, cfg.mouseSensitivity);
        } else if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_L)) {
            // Дозволяємо перемикати курсор навіть у дроні/техніці
            player.Update(0.0f, terrain, cfg.mouseSensitivity);
        }

        vehicles.Update(dt, terrain, player, bots, cfg.mouseSensitivity);
        bots.Update(dt, terrain, player);

        bool allowGun = !player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone() &&
                        (player.IsCursorLocked() || IsKeyDown(KEY_F));
#if defined(PLATFORM_ANDROID)
        allowGun = !player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone();
#endif
        float recoilPitch = 0.0f;
        float recoilYaw = 0.0f;
        weapons.Update(
            dt,
            terrain,
            bots,
            player,
            player.GetEyePosition(),
            player.GetAimDirection(),
            IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_F),
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_F),
            player.IsAiming(),
            player.GetStance() == lf::gameplay::Stance::Crouching,
            player.GetStance() == lf::gameplay::Stance::Prone,
            IsKeyPressed(KEY_R) && !player.IsDead(),
            allowGun,
            recoilPitch,
            recoilYaw);

        if (recoilPitch != 0.0f || recoilYaw != 0.0f) {
            player.ApplyRecoil(recoilPitch, recoilYaw);
        }

        BeginDrawing();
        ClearBackground(terrain.GetSkyColor());

        renderer.DrawWorld(terrain, player, weapons, bots, vehicles, elapsed);
        lf::ui::DrawHud(terrain, player, weapons, bots, vehicles, IsKeyDown(KEY_P));

        EndDrawing();
    }

    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
