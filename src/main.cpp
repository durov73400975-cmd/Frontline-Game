#include "touch.hpp"
#include <algorithm>
#include <cmath>

#include "raylib.h"

#include "audio.hpp"
#include "bots.hpp"
#include "config.hpp"
#include "environment.hpp"
#include "hud.hpp"
#include "menu.hpp"
#include "ui_system_v32.hpp"
#include "ui_font.hpp"
#include "network.hpp"
#include "player.hpp"
#include "profile.hpp"
#include "renderer.hpp"
#include "terrain.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"

int main() {
    auto cfg = lf::core::LoadConfig("config.json");
    auto profile = lf::core::LoadProfile("profile.json");

#if defined(PLATFORM_ANDROID)
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(0, 0, "Linia Fronta");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(cfg.width, cfg.height, "Linia Fronta — AAA Tactical Edition (C++20)");
#endif

    SetExitKey(KEY_NULL);
    lf::ui::InitUiFont();
    SetTargetFPS(cfg.targetFps);

    lf::core::AudioSystem audio;
    audio.Init(cfg.masterVolume);

    lf::world::Terrain terrain(cfg.defaultMap);
    terrain.BuildGraphics();

    lf::gameplay::Player player;
    if (profile.savedCredits > player.GetCredits()) {
        player.AddCredits(profile.savedCredits - player.GetCredits());
    }
    player.Respawn(terrain);

    lf::gameplay::BotSystem bots;
    bots.SetMode(lf::gameplay::GameMode::Skirmish8, terrain);

    lf::gameplay::WeaponSystem weapons;
    weapons.ApplyLoadout(profile);
    weapons.ResetTargetsAndAmmo(terrain);

    lf::gameplay::VehicleSystem vehicles;
    vehicles.SpawnDefaults(terrain, cfg.faction);

    lf::net::NetworkClient net;
    lf::world::EnvironmentSystem env;
    lf::render::Renderer renderer;
    renderer.Init();
    lf::ui::MenuScreen menu;

    enum class AppState { MainMenu, Playing, Paused };
    AppState state = AppState::MainMenu;

    int prevKills = 0;
    int prevDeaths = 0;
    int prevHits = 0;
    int prevScore = 0;

    float elapsed = 0.0f;
    bool quitRequested = false;
    bool wasBackgrounded = false;

    auto syncProfile = [&]() {
        int dk = weapons.GetKills() - prevKills;
        int dd = player.GetDeaths() - prevDeaths;
        int dh = weapons.GetHits() - prevHits;
        int ds = weapons.GetScore() - prevScore;
        if (dk > 0) profile.totalKills += dk;
        if (dd > 0) profile.totalDeaths += dd;
        if (dh > 0) profile.totalHits += dh;
        if (ds > 0) profile.totalScore += ds;
        prevKills = weapons.GetKills();
        prevDeaths = player.GetDeaths();
        prevHits = weapons.GetHits();
        prevScore = weapons.GetScore();
        if (weapons.GetBestStreak() > profile.bestStreak) profile.bestStreak = weapons.GetBestStreak();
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
        vehicles.SpawnDefaults(terrain, cfg.faction);
        player.Respawn(terrain);
    };

    auto selectMap = [&](const std::string& mapId) {
        terrain.SetMap(mapId);
        cfg.defaultMap = terrain.GetMapId();
        bots.SetMode(bots.GetMode(), terrain);
        vehicles.SpawnDefaults(terrain, cfg.faction);
        if (bots.GetMode() == lf::gameplay::GameMode::Train) weapons.ResetTargetsAndAmmo(terrain);
        player.Respawn(terrain);
        lf::core::SaveConfig("config.json", cfg);
    };

    auto cycleMap = [&]() {
        terrain.NextMap();
        selectMap(terrain.GetMapId());
    };

    auto toggleNet = [&]() {
        if (net.GetStatus().mode == lf::net::NetMode::Offline) net.StartHost("LF-01");
        else if (net.GetStatus().mode == lf::net::NetMode::Host) net.ConnectToRoom("LF-01");
        else net.SetOffline();
    };

    float sceneFadeAlpha = 1.0f;
    auto handleMenuAction = [&](lf::ui::MenuAction act) {
        if (act == lf::ui::MenuAction::StartOrResume) {
            if (state == AppState::MainMenu) {
                profile.matchesPlayed++;
                lf::ui::UiSystemV32::Instance().TriggerLoading(
                    terrain.GetCurrentMapInfo().displayName,
                    std::string("Режим: ") + bots.GetModeName(), 0.78f);
            }
            state = AppState::Playing;
            sceneFadeAlpha = 1.0f;
            menu.SetPage(lf::ui::MenuPage::Main);
            player.SetCursorLocked(true);
        } else if (act == lf::ui::MenuAction::StartTraining) {
            bots.SetMode(lf::gameplay::GameMode::Train, terrain);
            weapons.ResetTargetsAndAmmo(terrain);
            vehicles.SpawnDefaults(terrain, cfg.faction);
            player.Respawn(terrain);
            lf::ui::UiSystemV32::Instance().TriggerLoading(
                "ПОЛІГОН", "Режим навчання та тестування зброї", 0.72f);
            state = AppState::Playing;
            sceneFadeAlpha = 1.0f;
            menu.SetPage(lf::ui::MenuPage::Main);
            player.SetCursorLocked(true);
        } else if (act == lf::ui::MenuAction::LaunchLobbyMatch) {
            const auto& ms = menu.GetLobby().Settings();
            if (terrain.GetMapId() != ms.regionId) selectMap(ms.regionId);
            bots.SetMode(ms.mode, terrain);
            if (ms.mode == lf::gameplay::GameMode::Train) weapons.ResetTargetsAndAmmo(terrain);
            else weapons.RefillAmmo();
            vehicles.SpawnDefaults(terrain, cfg.faction);
            player.Respawn(terrain);
            lf::ui::UiSystemV32::Instance().TriggerLoading(
                terrain.GetCurrentMapInfo().displayName,
                std::string("Лобі • ") + bots.GetModeName(), 0.85f);
            state = AppState::Playing;
            sceneFadeAlpha = 1.0f;
            menu.SetPage(lf::ui::MenuPage::Main);
            player.SetCursorLocked(true);
        } else if (act == lf::ui::MenuAction::CycleMode) {
            cycleMode();
        } else if (act == lf::ui::MenuAction::CycleFaction) {
            cfg.faction = (cfg.faction + 1) % 3;
            lf::core::SaveConfig("config.json", cfg);
            vehicles.SpawnDefaults(terrain, cfg.faction);
            bots.SetMode(bots.GetMode(), terrain);
            player.Respawn(terrain);
        } else if (act == lf::ui::MenuAction::SelectMap) {
            selectMap(menu.GetPendingMapId());
        } else if (act == lf::ui::MenuAction::ToggleOnline) {
            toggleNet();
        } else if (act == lf::ui::MenuAction::ReturnToLobby) {
            const int reward = weapons.GetKills() * 25 + bots.GetWave() * 40 + (weapons.GetScore() > 0 ? 50 : 0);
            if (reward > 0) {
                int cred = player.GetCredits();
                menu.GetShopV30().GrantActivityReward(std::string("Бій: ") + terrain.GetCurrentMapInfo().displayName, reward, profile, cred);
                lf::ui::UiSystemV32::Instance().PushToast("Винагорода за бій", TextFormat("+$%d зараховано на баланс", reward), lf::ui::ToastKind::Purchase, 3.6f);
                player.SetCredits(cred);
            }
            profile.RecordSession(terrain.GetCurrentMapInfo().displayName,
                                  bots.GetModeName(),
                                  weapons.GetKills(), player.GetDeaths(),
                                  weapons.GetScore(), bots.GetWave());
            syncProfile();
            state = AppState::MainMenu;
            sceneFadeAlpha = 1.0f;
            menu.SetPage(lf::ui::MenuPage::Main);
            player.SetCursorLocked(false);
        } else if (act == lf::ui::MenuAction::SaveProfile) {
            syncProfile();
        } else if (act == lf::ui::MenuAction::ApplyGraphics) {
            SetTargetFPS(cfg.targetFps);
#if !defined(PLATFORM_ANDROID)
            if (GetScreenWidth() != cfg.width || GetScreenHeight() != cfg.height) {
                SetWindowSize(cfg.width, cfg.height);
            }
#endif
            lf::core::SaveConfig("config.json", cfg);
            lf::ui::UiSystemV32::Instance().PushToast("Налаштування", "Зміни застосовано та збережено.", lf::ui::ToastKind::Success, 2.6f);
        } else if (act == lf::ui::MenuAction::ExitGame) {
            if (state == AppState::Playing || state == AppState::Paused) {
                profile.RecordSession(terrain.GetCurrentMapInfo().displayName,
                                      bots.GetModeName(),
                                      weapons.GetKills(), player.GetDeaths(),
                                      weapons.GetScore(), bots.GetWave());
            }
            syncProfile();
            quitRequested = true;
        }
    };

    while (!WindowShouldClose() && !quitRequested) {
        const bool isBackgrounded = IsWindowMinimized();
        if (isBackgrounded && !wasBackgrounded) {
            wasBackgrounded = true;
            renderer.OnPause();
        } else if (!isBackgrounded && wasBackgrounded) {
            wasBackgrounded = false;
            renderer.OnResume();
            SetTargetFPS(cfg.targetFps);
        }
        if (isBackgrounded) {
            BeginDrawing();
            EndDrawing();
            continue;
        }
        float dt = std::min(GetFrameTime(), 0.05f);
        elapsed += dt;

        audio.SetVolume(cfg.masterVolume);
        lf::touch::Update(state == AppState::Playing);
        if (state == AppState::Playing) audio.PlayAmbient(env.GetWindStrength() * 0.45f * cfg.ambientVolume);
        else audio.PlayMenuAmbient(cfg.musicVolume);
        if (sceneFadeAlpha > 0.0f) sceneFadeAlpha = std::max(0.0f, sceneFadeAlpha - dt * 2.4f);
        lf::ui::UiSystemV32::Instance().Update(dt);
        {
            int cue = -1;
            if (lf::ui::UiSystemV32::Instance().ConsumeSoundCue(cue) && cfg.uiVolume > 0.01f) {
                if (cue == 3) audio.PlayUiBack();
                else if (cue == 2) audio.PlayHit(true);
                else audio.PlayUiClick();
            }
        }

        if (state == AppState::Playing && lf::touch::KeyPressed(KEY_I)) {
            state = AppState::Paused;
            menu.SetPage(lf::ui::MenuPage::Inventory);
            player.SetCursorLocked(false);
            syncProfile();
        } else if (state == AppState::Paused && menu.GetPage() == lf::ui::MenuPage::Inventory && lf::touch::KeyPressed(KEY_I)) {
            state = AppState::Playing;
            menu.SetPage(lf::ui::MenuPage::Main);
            player.SetCursorLocked(true);
            syncProfile();
        }
        if (state == AppState::Playing && lf::touch::KeyPressed(KEY_ESCAPE)) {
            state = AppState::Paused;
            menu.SetPage(lf::ui::MenuPage::Main);
            player.SetCursorLocked(false);
            syncProfile();
        } else if (state == AppState::Paused && lf::touch::KeyPressed(KEY_ESCAPE)) {
            if (menu.GetPage() != lf::ui::MenuPage::Main) {
                menu.SetPage(lf::ui::MenuPage::Main);
            } else {
                state = AppState::Playing;
                player.SetCursorLocked(true);
            }
        }

        if (state == AppState::Playing) {
            if (lf::touch::KeyPressed(KEY_B)) {
                state = AppState::Paused;
                menu.SetPage(lf::ui::MenuPage::Shop);
                player.SetCursorLocked(false);
            } else if (lf::touch::KeyPressed(KEY_I)) {
                state = AppState::Paused;
                menu.SetPage(lf::ui::MenuPage::Inventory);
                player.SetCursorLocked(false);
            } else if (lf::touch::KeyPressed(KEY_F1)) {
                bots.SetMode(lf::gameplay::GameMode::Train, terrain);
                weapons.ResetTargetsAndAmmo(terrain);
                vehicles.SpawnDefaults(terrain, cfg.faction);
                player.Respawn(terrain);
            } else if (lf::touch::KeyPressed(KEY_F2)) {
                bots.SetMode(lf::gameplay::GameMode::Skirmish8, terrain);
                weapons.RefillAmmo();
                vehicles.SpawnDefaults(terrain, cfg.faction);
                player.Respawn(terrain);
            } else if (lf::touch::KeyPressed(KEY_F3)) {
                bots.SetMode(lf::gameplay::GameMode::Capture12, terrain);
                weapons.RefillAmmo();
                vehicles.SpawnDefaults(terrain, cfg.faction);
                player.Respawn(terrain);
            } else if (lf::touch::KeyPressed(KEY_F4)) {
                bots.SetMode(lf::gameplay::GameMode::Survival, terrain);
                weapons.RefillAmmo();
                vehicles.SpawnDefaults(terrain, cfg.faction);
                player.Respawn(terrain);
            }

            if (lf::touch::KeyPressed(KEY_M)) cycleMap();
            if (lf::touch::KeyPressed(KEY_F5) || lf::touch::KeyPressed(KEY_Y)) env.CycleWeather();
            if (lf::touch::KeyPressed(KEY_F6) || lf::touch::KeyPressed(KEY_T)) env.CycleTimeOfDay();
            if (vehicles.IsInDrone()) {
                audio.PlayDroneHum(vehicles.GetDrone().throttle);
                if (lf::touch::KeyPressed(cfg.keys.droneCamera)) vehicles.CycleDroneCamera();
            } else if (const auto* av = vehicles.GetActiveVehicle()) {
                int engCls = av->isTracked ? 2 : ((av->isArmored || av->type == lf::gameplay::VehicleType::ShahedTruck) ? 1 : 0);
                audio.PlayEngineLoop(av->rpm, engCls, 0.85f);
                if (lf::touch::KeyPressed(KEY_H)) audio.PlayHorn();
                if (lf::touch::KeyPressed(cfg.keys.vehCamera)) vehicles.CycleVehicleCamera();
                if (lf::touch::KeyPressed(cfg.keys.vehLights)) vehicles.ToggleLights();
                if (lf::touch::KeyPressed(cfg.keys.vehSignalLeft)) vehicles.ToggleTurnSignal(-1);
                if (lf::touch::KeyPressed(cfg.keys.vehSignalRight)) vehicles.ToggleTurnSignal(1);
                if (lf::touch::KeyPressed(cfg.keys.vehSeatNext)) vehicles.CycleSeat();
            }
            if (lf::touch::KeyPressed(cfg.keys.vehEnterExit)) {
                bool wasInVeh = vehicles.IsInVehicle();
                vehicles.ToggleVehicle(player, terrain);
                if (vehicles.IsInVehicle() != wasInVeh) {
                    player.TriggerVehicleTransition(vehicles.IsInVehicle(), 0.65f);
                } else {
                    player.TriggerInteract(0.85f);
                }
            }
            // Quick tactical gear preset switch [K]: Rifleman -> Recon/NVG -> Medic -> Heavy -> Urban -> Desert
            if (lf::touch::KeyPressed(KEY_K)) {
                profile.gearPreset = (profile.gearPreset + 1) % lf::character::CharacterSystem::GetGearPresetCount();
                lf::core::SaveProfile("profile.json", profile);
                audio.PlayReload();
            }
            if (lf::touch::KeyPressed(cfg.keys.droneToggle)) { vehicles.ApplyDroneModel(profile.selectedDrone); vehicles.ToggleDrone(player); }

            if (!player.IsDead() && !vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
                for (int i = 0; i < weapons.GetWeaponCount(); ++i) {
                    if (lf::touch::KeyPressed(KEY_ONE + i)) weapons.SwitchTo(i);
                }
                float wheel = GetMouseWheelMove();
                if (wheel > 0.1f) weapons.CycleWeapon(-1);
                else if (wheel < -0.1f) weapons.CycleWeapon(1);

                if (lf::touch::KeyPressed(KEY_X)) weapons.CycleFireMode();
                if (lf::touch::KeyPressed(KEY_LEFT_BRACKET)) weapons.AdjustZero(-1);
                if (lf::touch::KeyPressed(KEY_RIGHT_BRACKET)) weapons.AdjustZero(1);
                if (lf::touch::KeyPressed(KEY_N) && player.BuyMedicalSupplies()) {
                    audio.PlayReload();
                }
                if (lf::touch::KeyPressed(KEY_T) && bots.GetMode() == lf::gameplay::GameMode::Train) {
                    weapons.ResetTargetsAndAmmo(terrain);
                }
            }

            terrain.Update(dt);
            env.Update(dt, vehicles.GetActiveCamera(player).position);

            float effSens = player.IsAiming() ? cfg.mouseSensitivity * cfg.adsSensitivity : cfg.mouseSensitivity;
            if (!vehicles.IsInVehicle() && !vehicles.IsInDrone()) {
                player.Update(dt, terrain, effSens);
                int stepSurf = 0;
                float stepInt = 0.0f;
                if (player.ConsumeFootstepEvent(stepSurf, stepInt)) {
                    float pitch = player.IsSprinting() ? 1.12f : (player.GetStance() == lf::gameplay::Stance::Crouching ? 0.88f : 1.0f);
                    audio.PlayFootstep(stepSurf, stepInt, pitch);
                }
            } else if (lf::touch::KeyPressed(KEY_TAB) || lf::touch::KeyPressed(KEY_L)) {
                player.Update(0.0f, terrain, effSens);
            }

            size_t prevBlasts = vehicles.GetBlasts().size();
            bool prevMarker = vehicles.GetDrone().lastMarker.active;
            vehicles.Update(dt, terrain, env, player, bots, cfg, effSens);
            if (vehicles.IsInDrone() && vehicles.GetDrone().lastMarker.active && !prevMarker) {
                audio.PlayBeaconPing();
            }
            if (vehicles.GetBlasts().size() > prevBlasts) {
                audio.PlayExplosionAt(vehicles.GetBlasts().back().pos, player.GetEyePosition());
                renderer.TriggerShake(0.42f);
                profile.totalExplosiveKills++;
                weapons.AddScore(200);
            }

            size_t prevBotBullets = bots.GetBullets().size();
            bots.Update(dt, terrain, player);
            if (bots.GetBullets().size() > prevBotBullets) {
                for (size_t bi = prevBotBullets; bi < bots.GetBullets().size() && bi < prevBotBullets + 3; ++bi) {
                    const auto& bb = bots.GetBullets()[bi];
                    float bPitch = (bb.team == lf::gameplay::Team::Ally) ? 1.06f : 0.88f;
                    audio.PlayGunshotAt(bb.pos, player.GetEyePosition(), bPitch, true);
                }
            }

            bool allowGun = !player.IsDead() && !player.IsTreating() && !vehicles.IsInVehicle() && !vehicles.IsInDrone() &&
                            (player.IsCursorLocked() || lf::touch::KeyDown(KEY_F));
#if defined(PLATFORM_ANDROID)
            allowGun = !player.IsDead() && !player.IsTreating() && !vehicles.IsInVehicle() && !vehicles.IsInDrone();
#endif
            float recoilPitch = 0.0f;
            float recoilYaw = 0.0f;
            size_t prevExp = weapons.GetExplosions().size();
            weapons.Update(
                dt, terrain, bots, player,
                player.GetEyePosition(),
                player.GetAimDirection(),
                lf::touch::MouseDown(MOUSE_BUTTON_LEFT) || lf::touch::KeyDown(KEY_F),
                lf::touch::MousePressed(MOUSE_BUTTON_LEFT) || lf::touch::KeyPressed(KEY_F),
                player.IsAiming(),
                player.GetStance() == lf::gameplay::Stance::Crouching,
                player.GetStance() == lf::gameplay::Stance::Prone,
                lf::touch::KeyPressed(KEY_R) && !player.IsDead(),
                allowGun, recoilPitch, recoilYaw);

            if (weapons.ConsumeShotEvent()) {
                const auto cat = weapons.GetCurrentSlot().def->category;
                audio.PlayWeaponShot(static_cast<int>(cat));
            }
            if (weapons.ConsumeReloadEvent()) audio.PlayReload();
            if (weapons.ConsumeJamEvent()) audio.PlayHit(false);
            bool head = false;
            if (weapons.ConsumeHitEvent(head)) {
                audio.PlayHit(head);
                if (head) profile.totalHeadshots++;
            }
            if (weapons.GetExplosions().size() > prevExp) { audio.PlayExplosionAt(weapons.GetExplosions().back().pos, player.GetEyePosition()); renderer.TriggerShake(0.36f); }

            if (recoilPitch != 0.0f || recoilYaw != 0.0f) {
                player.ApplyRecoil(recoilPitch, recoilYaw);
            }

            lf::net::PlayerStatePacket pkt;
            pkt.x = player.GetPosition().x;
            pkt.y = player.GetPosition().y;
            pkt.z = player.GetPosition().z;
            pkt.vx = player.GetVelocity().x;
            pkt.vz = player.GetVelocity().z;
            pkt.yaw = player.GetYaw();
            pkt.pitch = player.GetPitch();
            pkt.stance = static_cast<uint8_t>(player.GetStance());
            pkt.hp = static_cast<uint8_t>(player.GetHealth());
            pkt.gearPreset = static_cast<uint8_t>(profile.gearPreset);
            pkt.animState = static_cast<uint8_t>(player.GetAnimState());
            pkt.animPhase = lf::character::CharacterSystem::PackAnimPhase(player.GetWalkPhase());
            pkt.weaponCat = static_cast<uint8_t>(weapons.GetCurrentSlot().def->category);
            pkt.flags = 0;
            if (player.IsAiming()) pkt.flags |= 0x01;
            if (player.IsSprinting()) pkt.flags |= 0x02;
            if (weapons.IsReloading()) pkt.flags |= 0x04;
            if (player.IsInteracting()) pkt.flags |= 0x08;
            if (vehicles.IsInVehicle()) pkt.flags |= 0x10;
            if (player.IsDead()) pkt.flags |= 0x20;
            net.Update(dt, pkt);
        }

        BeginDrawing();
        ClearBackground(env.GetSkyColor(terrain.GetSkyColor()));

        if (state == AppState::MainMenu) {
            // v27: Lightweight animated 3D background diorama with smooth orbiting camera & drifting embers
            const float orbitAng = elapsed * 0.065f;
            const float orbitRad = 158.0f + std::sin(elapsed * 0.17f) * 14.0f;
            const float camY = 42.0f + std::sin(elapsed * 0.23f) * 7.5f;
            Camera3D menuCam{};
            menuCam.position = {std::cos(orbitAng) * orbitRad, camY, std::sin(orbitAng) * orbitRad};
            menuCam.target = {std::cos(orbitAng + 1.2f) * 14.0f, 8.0f, std::sin(orbitAng + 1.2f) * 14.0f};
            menuCam.up = {0.0f, 1.0f, 0.0f};
            menuCam.fovy = 54.0f;
            menuCam.projection = CAMERA_PERSPECTIVE;

            // Atmospheric military dawn/dusk gradient sky
            DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                                   Color{28, 44, 62, 255}, Color{168, 92, 48, 255});
            const Color warm{238, 194, 152, 255};
            BeginMode3D(menuCam);
            DrawPlane({0.0f, -0.45f, 0.0f}, {6400.0f, 6400.0f}, terrain.GetOuterGroundColor());
            if (terrain.HasGraphics()) DrawModel(terrain.GetModel(), terrain.GetMeshOrigin(), 1.0f, warm);
            if (terrain.GetMapId() == "mariupol" || terrain.GetMapId() == "berdyansk") {
                DrawPlane({0.0f, terrain.GetWaterLevel(), 520.0f}, {2200.0f, 840.0f}, Color{30, 82, 118, 210});
            }
            const int maxMenuBoxes = (cfg.graphicsPreset <= 1) ? 90 : 220;
            int drawnBoxes = 0;
            for (const auto& box : terrain.GetBoxes()) {
                if (box.destroyed || box.lodTier == 2) continue;
                if (++drawnBoxes > maxMenuBoxes) break;
                if (box.shape == 1) {
                    DrawCylinder({box.center.x, box.center.y - box.size.y * 0.5f, box.center.z},
                                 box.size.x * 0.5f, box.size.x * 0.5f, box.size.y, 8, ColorTint(box.color, warm));
                } else {
                    DrawCube(box.center, box.size.x, box.size.y, box.size.z, ColorTint(box.color, warm));
                }
            }
            // Lightweight drifting airborne embers / dust motes
            const int moteCount = (cfg.graphicsPreset <= 1) ? 14 : 28;
            for (int mi = 0; mi < moteCount; ++mi) {
                float ph = static_cast<float>(mi) * 1.71f;
                float mx = std::cos(ph + elapsed * 0.14f) * (35.0f + (mi % 7) * 16.0f);
                float mz = std::sin(ph * 1.3f + elapsed * 0.11f) * (35.0f + (mi % 5) * 20.0f);
                float my = 6.0f + std::fmod(elapsed * (1.8f + (mi % 3) * 0.7f) + mi * 4.3f, 44.0f);
                DrawSphere({mx, my, mz}, 0.24f, Color{255, 204, 128, 175});
            }
            EndMode3D();

            auto act = menu.Draw(false, cfg, profile, player, weapons, terrain, bots, net);
            {
                bool uh = false, uc = false, ub = false;
                if (menu.ConsumeUiAudio(uh, uc, ub) && cfg.uiVolume > 0.01f) {
                    if (uh) audio.PlayUiHover();
                    if (uc) audio.PlayUiClick();
                    if (ub) audio.PlayUiBack();
                }
            }
            handleMenuAction(act);
        } else {
            renderer.DrawWorld(terrain, env, player, weapons, bots, vehicles, cfg, elapsed, profile.gearPreset, &net);
            lf::ui::DrawHud(terrain, player, weapons, bots, vehicles, cfg,
                            renderer.GetLastRenderedBoxes(), renderer.GetLastCulledBoxes(),
                            lf::touch::KeyDown(KEY_P));
            renderer.DrawVehicleHud(GetScreenWidth(), GetScreenHeight());
            {
                float cRpm = 0.0f, cScreech = 0.0f, cThud = 0.0f;
                int cCls = 0;
                bool cGear = false, cDoorOpen = false, cDoorClose = false, cHorn = false, cWet = false;
                if (renderer.ConsumeCivilianAudioEvents(cRpm, cCls, cGear, cDoorOpen, cDoorClose, cHorn, cScreech, cThud, cWet)) {
                    if (cRpm > 0.01f) audio.PlayEngineLoop(cRpm, cCls, 0.80f * cfg.vehicleVolume);
                    if (cHorn) audio.PlayHorn();
                    if (cGear) audio.PlayGearShift();
                    if (cDoorOpen) audio.PlayDoorToggle(true);
                    if (cDoorClose) audio.PlayDoorToggle(false);
                    if (cScreech > 0.08f) audio.PlayTireScreech(cScreech, cWet);
                    if (cThud > 0.08f) audio.PlaySuspensionThud(cThud);
                }
            }

            if (state == AppState::Paused) {
                auto act = menu.Draw(true, cfg, profile, player, weapons, terrain, bots, net);
                handleMenuAction(act);
            }
        }

        if (state == AppState::Playing) {
            // Червоне світіння, коли поранений і треба лікуватися
            const bool hurt = !player.IsDead() && player.GetHealth() < 70.0f;
            lf::touch::SetNeedHeal(hurt);
            if (hurt) {
                const int w = GetScreenWidth(), h = GetScreenHeight(), e = h / 5;
                const float pulse = 0.55f + 0.45f * std::sin(static_cast<float>(GetTime()) * 5.0f);
                const Color red = Fade(RED, (0.25f + 0.5f * (1.0f - player.GetHealth() / 70.0f)) * pulse), none = Fade(RED, 0.0f);
                DrawRectangleGradientV(0, 0, w, e, red, none);
                DrawRectangleGradientV(0, h - e, w, e, none, red);
                DrawRectangleGradientH(0, 0, e, h, red, none);
                DrawRectangleGradientH(w - e, 0, e, h, none, red);
                const char* msg = player.GetBandages() > 0 ? "ЛІКУЙСЯ: БИНТ" : "ПОРАНЕНИЙ: НЕМАЄ БИНТІВ";
                const int size = h / 24;
                lf::ui::DrawTextU(msg, (w - lf::ui::MeasureTextU(msg, size)) / 2, h * 2 / 3, size, Fade(RAYWHITE, 0.6f + 0.4f * pulse));
            }
            lf::touch::Draw();
        }
        if (cfg.autosaveEnabled && state == AppState::Playing) {
            static float autosaveTimer = 0.0f;
            autosaveTimer += dt;
            if (autosaveTimer >= static_cast<float>(cfg.autosaveIntervalSec)) {
                autosaveTimer = 0.0f;
                syncProfile();
                lf::core::SaveConfig("config.json", cfg);
            }
        }
        if (cfg.brightness < 0.99f) {
            unsigned char darkA = static_cast<unsigned char>(std::clamp((1.0f - cfg.brightness) * 200.0f, 0.0f, 140.0f));
            DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{0, 0, 0, darkA});
        } else if (cfg.brightness > 1.01f) {
            unsigned char litA = static_cast<unsigned char>(std::clamp((cfg.brightness - 1.0f) * 90.0f, 0.0f, 80.0f));
            DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{255, 250, 240, litA});
        }
        if (sceneFadeAlpha > 0.01f) {
            DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(Color{6, 10, 14, 255}, sceneFadeAlpha));
        }
        lf::ui::UiSystemV32::Instance().DrawToasts(GetScreenWidth(), GetScreenHeight(), cfg.uiScale);
        lf::ui::UiSystemV32::Instance().DrawLoadingOverlay(GetScreenWidth(), GetScreenHeight(), elapsed);
        EndDrawing();
    }

    syncProfile();
    audio.Shutdown();
    renderer.Shutdown();
    terrain.UnloadGraphics();
    lf::core::SaveConfig("config.json", cfg);
    lf::ui::UnloadUiFont();
    CloseWindow();
    return 0;
}
