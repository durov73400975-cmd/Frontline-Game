#include <cmath>

#include "raylib.h"

#include "core/audio.hpp"
#include "core/config.hpp"
#include "gameplay/bots.hpp"
#include "gameplay/player.hpp"
#include "gameplay/vehicles.hpp"
#include "gameplay/weapons.hpp"
#include "render/renderer.hpp"
#include "ui/hud.hpp"
#include "ui/menu.hpp"
#include "world/terrain.hpp"

int main() {
    auto cfg = lf::core::LoadConfig("config.json");

#if defined(PLATFORM_ANDROID)
    InitWindow(0, 0, "Linia Fronta");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 6)");
#endif

    SetExitKey(KEY_NULL); // ESC відкриває меню паузи замість закриття гри
    SetTargetFPS(cfg.targetFps);

    lf::core::AudioSystem audio;
    audio.Init(cfg.masterVolume);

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
    lf::ui::MenuScreen menu;

    enum class AppState { MainMenu, Playing, Paused };
    AppState state = AppState::MainMenu;

    float elapsed = 0.0f;
    bool quitRequested = false;

    auto cycleMode = [&]() {
        int next = (static_cast<int>(bots.GetMode()) + 1) % 4;
        auto m = static_cast<lf::gameplay::GameMode>(next);
        bots.SetMode(m, terrain);
        if (m == lf::gameplay::GameMode::Train) weapons.ResetTargetsAndAmmo(terrain);
        else weapons.RefillAmmo();
        vehicles.SpawnDefaults(terrain);
        player.Respawn(terrain);
    };

    auto cycleMap = [&]() {
        terrain.NextMap();
        cfg.defaultMap = terrain.GetMapId();
        bots.SetMode(bots.GetMode(), terrain);
        vehicles.SpawnDefaults(terrain);
        if (bots.GetMode() == lf::gameplay::GameMode::Train) weapons.ResetTargetsAndAmmo(terrain);
        player.Respawn(terrain);
    };

    while (!WindowShouldClose() && !quitRequested) {
        float dt = GetFrameTime();
        elapsed += dt;

        // Синхронізуємо гучність після змін у налаштуваннях
        audio.SetVolume(cfg.masterVolume);

        if (state == AppState::Playing && IsKeyPressed(KEY_ESCAPE)) {
            state = AppState::Paused;
            player.SetCursorLocked(false);
        } else if (state == AppState::Paused && IsKeyPressed(KEY_ESCAPE)) {
            state = AppState::Playing;
            player.SetCursorLocked(true);
        }

        if (state == AppState::Playing) {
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

            if (IsKeyPressed(KEY_M)) cycleMap();
            if (IsKeyPressed(KEY_E)) vehicles.ToggleVehicle(player);
            if (IsKeyPressed(KEY_G)) vehicles.ToggleDrone(player);

            if (!player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
                for (int i = 0; i < weapons.GetWeaponCount(); ++i) {
                    if (IsKeyPressed(KEY_ONE + i)) weapons.SwitchTo(i);
                }
                float wheel = GetMouseWheelMove();
                if (wheel > 0.1f) weapons.CycleWeapon(-1);
                else if (wheel < -0.1f) weapons.CycleWeapon(1);

                if (IsKeyPressed(KEY_B) && player.SpendCredits(100)) {
                    weapons.RefillAmmo();
                    audio.PlayReload();
                }
                if (IsKeyPressed(KEY_T) && bots.GetMode() == lf::gameplay::GameMode::Train) {
                    weapons.ResetTargetsAndAmmo(terrain);
                }
            }

            terrain.Update(dt);

            if (!vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
                player.Update(dt, terrain, cfg.mouseSensitivity);
            } else if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_L)) {
                player.Update(0.0f, terrain, cfg.mouseSensitivity);
            }

            size_t prevBlasts = vehicles.GetBlasts().size();
            vehicles.Update(dt, terrain, player, bots, cfg.mouseSensitivity);
            if (vehicles.GetBlasts().size() > prevBlasts) {
                audio.PlayExplosion();
            }

            bots.Update(dt, terrain, player);

            bool allowGun = !player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone() &&
                            (player.IsCursorLocked() || IsKeyDown(KEY_F));
#if defined(PLATFORM_ANDROID)
            allowGun = !player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone();
#endif
            float recoilPitch = 0.0f;
            float recoilYaw = 0.0f;
            size_t prevExp = weapons.GetExplosions().size();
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

            if (weapons.ConsumeShotEvent()) {
                const auto* id = weapons.GetCurrentSlot().def->id;
                float pitch = 1.0f;
                if (TextIsEqual(id, "snp")) pitch = 0.72f;
                else if (TextIsEqual(id, "pst")) pitch = 1.25f;
                else if (TextIsEqual(id, "smg")) pitch = 1.18f;
                else if (TextIsEqual(id, "sg")) pitch = 0.65f;
                else if (TextIsEqual(id, "rpg")) pitch = 0.55f;
                audio.PlayGunshot(pitch);
            }
            if (weapons.ConsumeReloadEvent()) audio.PlayReload();
            bool head = false;
            if (weapons.ConsumeHitEvent(head)) audio.PlayHit(head);
            if (weapons.GetExplosions().size() > prevExp) audio.PlayExplosion();

            if (recoilPitch != 0.0f || recoilYaw != 0.0f) {
                player.ApplyRecoil(recoilPitch, recoilYaw);
            }
        }

        BeginDrawing();
        ClearBackground(terrain.GetSkyColor());

        if (state == AppState::MainMenu) {
            // Жива 3D-камера, що облітає карту за головним меню
            Camera3D menuCam{};
            menuCam.position = {std::cos(elapsed * 0.14f) * 68.0f, 26.0f, std::sin(elapsed * 0.14f) * 68.0f};
            menuCam.target = {0.0f, 2.0f, 0.0f};
            menuCam.up = {0.0f, 1.0f, 0.0f};
            menuCam.fovy = 60.0f;
            menuCam.projection = CAMERA_PERSPECTIVE;

            BeginMode3D(menuCam);
            if (terrain.HasGraphics()) DrawModel(terrain.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
            for (const auto& box : terrain.GetBoxes()) {
                if (!box.destroyed) DrawCube(box.center, box.size.x, box.size.y, box.size.z, box.color);
            }
            EndMode3D();

            auto act = menu.Draw(false, cfg, terrain, bots);
            if (act == lf::ui::MenuAction::StartOrResume) {
                state = AppState::Playing;
                player.SetCursorLocked(true);
            } else if (act == lf::ui::MenuAction::CycleMode) {
                cycleMode();
            } else if (act == lf::ui::MenuAction::CycleMap) {
                cycleMap();
            } else if (act == lf::ui::MenuAction::ExitGame) {
                quitRequested = true;
            }
        } else {
            renderer.DrawWorld(terrain, player, weapons, bots, vehicles, elapsed);
            lf::ui::DrawHud(terrain, player, weapons, bots, vehicles, IsKeyDown(KEY_P));

            if (state == AppState::Paused) {
                auto act = menu.Draw(true, cfg, terrain, bots);
                if (act == lf::ui::MenuAction::StartOrResume) {
                    state = AppState::Playing;
                    player.SetCursorLocked(true);
                } else if (act == lf::ui::MenuAction::CycleMode) {
                    cycleMode();
                } else if (act == lf::ui::MenuAction::CycleMap) {
                    cycleMap();
                } else if (act == lf::ui::MenuAction::ExitGame) {
                    quitRequested = true;
                }
            }
        }

        EndDrawing();
    }

    audio.Shutdown();
    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
