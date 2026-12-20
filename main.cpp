#include <cmath>

#include "raylib.h"

#include "audio.hpp"
#include "config.hpp"
#include "profile.hpp"
#include "bots.hpp"
#include "player.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"
#include "network.hpp"
#include "renderer.hpp"
#include "hud.hpp"
#include "menu.hpp"
#include "terrain.hpp"

int main() {
    auto cfg = lf::core::LoadConfig("config.json");
    auto profile = lf::core::LoadProfile("profile.json");

#if defined(PLATFORM_ANDROID)
    InitWindow(0, 0, "Linia Fronta");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(cfg.width, cfg.height, "Linia Fronta (C++ Stage 11)");
#endif

    SetExitKey(KEY_NULL);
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

    lf::net::NetworkClient net;
    lf::render::Renderer renderer;
    lf::ui::MenuScreen menu;

    enum class AppState { MainMenu, Playing, Paused };
    AppState state = AppState::MainMenu;

    int prevKills = 0;
    int prevDeaths = 0;
    int prevHits = 0;

    float elapsed = 0.0f;
    bool quitRequested = false;

    auto syncProfile = [&]() {
        int dk = weapons.GetKills() - prevKills;
        int dd = player.GetDeaths() - prevDeaths;
        int dh = weapons.GetHits() - prevHits;
        if (dk > 0) profile.totalKills += dk;
        if (dd > 0) profile.totalDeaths += dd;
        if (dh > 0) profile.totalHits += dh;
        prevKills = weapons.GetKills();
        prevDeaths = player.GetDeaths();
        prevHits = weapons.GetHits();
        if (bots.GetWave() > profile.bestWave) profile.bestWave = bots.GetWave();
        profile.savedCredits = player.GetCredits();
        profile.RefreshAchievements();
        lf::core::SaveProfile("profile.json", profile);
    };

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

    auto toggleNet = [&]() {
        if (net.GetStatus().mode == lf::net::NetMode::Offline) net.StartHost("LF-01");
        else if (net.GetStatus().mode == lf::net::NetMode::Host) net.ConnectToRoom("LF-01");
        else net.SetOffline();
    };

    while (!WindowShouldClose() && !quitRequested) {
        float dt = GetFrameTime();
        elapsed += dt;

        audio.SetVolume(cfg.masterVolume);

        if (state == AppState::Playing && IsKeyPressed(KEY_ESCAPE)) {
            state = AppState::Paused;
            player.SetCursorLocked(false);
            syncProfile();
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
                if (IsKeyPressed(KEY_X)) weapons.CycleFireMode();
                if (IsKeyPressed(KEY_LEFT_BRACKET)) weapons.AdjustZero(-1);
                if (IsKeyPressed(KEY_RIGHT_BRACKET)) weapons.AdjustZero(1);
                if (IsKeyPressed(KEY_N) && player.BuyMedicalSupplies()) {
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
                profile.totalExplosiveKills++;
            }

            bots.Update(dt, terrain, player);

            bool allowGun = !player.IsDead() && !player.IsTreating() && !vehicles.IsInVehicle() && !vehicles.IsInDrone() &&
                            (player.IsCursorLocked() || IsKeyDown(KEY_F));
#if defined(PLATFORM_ANDROID)
            allowGun = !player.IsDead() && !player.IsTreating() && !vehicles.IsInVehicle() && !vehicles.IsInDrone();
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
            if (weapons.ConsumeJamEvent()) audio.PlayHit(false);
            bool head = false;
            if (weapons.ConsumeHitEvent(head)) {
                audio.PlayHit(head);
                if (head) profile.totalHeadshots++;
            }
            if (weapons.GetExplosions().size() > prevExp) {
                audio.PlayExplosion();
            }

            if (recoilPitch != 0.0f || recoilYaw != 0.0f) {
                player.ApplyRecoil(recoilPitch, recoilYaw);
            }

            // Оновлення мережевого тіка (20 Hz інтерфейс)
            lf::net::PlayerStatePacket pkt;
            pkt.x = player.GetPosition().x;
            pkt.y = player.GetPosition().y;
            pkt.z = player.GetPosition().z;
            pkt.yaw = player.GetYaw();
            pkt.pitch = player.GetPitch();
            pkt.hp = static_cast<uint8_t>(player.GetHealth());
            net.Update(dt, pkt);
        }

        BeginDrawing();
        ClearBackground(terrain.GetSkyColor());

        if (state == AppState::MainMenu) {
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

            auto act = menu.Draw(false, cfg, profile, terrain, bots, net);
            if (act == lf::ui::MenuAction::StartOrResume) {
                state = AppState::Playing;
                profile.matchesPlayed++;
                player.SetCursorLocked(true);
            } else if (act == lf::ui::MenuAction::CycleMode) {
                cycleMode();
            } else if (act == lf::ui::MenuAction::CycleMap) {
                cycleMap();
            } else if (act == lf::ui::MenuAction::ToggleOnline) {
                toggleNet();
            } else if (act == lf::ui::MenuAction::ExitGame) {
                quitRequested = true;
            }
        } else {
            renderer.DrawWorld(terrain, player, weapons, bots, vehicles, elapsed);
            lf::ui::DrawHud(terrain, player, weapons, bots, vehicles, IsKeyDown(KEY_P));

            if (state == AppState::Paused) {
                auto act = menu.Draw(true, cfg, profile, terrain, bots, net);
                if (act == lf::ui::MenuAction::StartOrResume) {
                    state = AppState::Playing;
                    player.SetCursorLocked(true);
                } else if (act == lf::ui::MenuAction::CycleMode) {
                    cycleMode();
                } else if (act == lf::ui::MenuAction::CycleMap) {
                    cycleMap();
                } else if (act == lf::ui::MenuAction::ToggleOnline) {
                    toggleNet();
                } else if (act == lf::ui::MenuAction::ExitGame) {
                    quitRequested = true;
                }
            }
        }

        EndDrawing();
    }

    syncProfile();
    audio.Shutdown();
    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    CloseWindow();
    return 0;
}
