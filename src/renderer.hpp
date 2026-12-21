#pragma once

#include "bots.hpp"
#include "character.hpp"
#include "config.hpp"
#include "environment.hpp"
#include "network.hpp"
#include "player.hpp"
#include "terrain.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"

namespace lf::render {

class Renderer {
public:
    void Init() { characters_.Init(); }
    void Shutdown();
    void OnPause();
    void OnResume();

    void DrawWorld(const lf::world::Terrain& terrain,
                   const lf::world::EnvironmentSystem& env,
                   const lf::gameplay::Player& player,
                   const lf::gameplay::WeaponSystem& weapons,
                   const lf::gameplay::BotSystem& bots,
                   const lf::gameplay::VehicleSystem& vehicles,
                   const lf::core::GameConfig& cfg,
                   float elapsed,
                   int playerGearPreset = 0,
                   const lf::net::NetworkClient* net = nullptr);

    int GetLastRenderedBoxes() const { return lastRenderedBoxes_; }
    int GetLastCulledBoxes() const { return lastCulledBoxes_; }
    int GetLastRenderedModels() const { return lastRenderedModels_; }
    int GetLastCulledModels() const { return lastCulledModels_; }
    int GetLastOccludedModels() const { return lastOccludedModels_; }
    int GetResidentSectorCount() const;
    float GetEstimatedVramMB() const;
    float GetAutoQualityScale() const { return autoQualityScale_; }
    void TriggerShake(float amount) { shakeAmt_ = amount > shakeAmt_ ? amount : shakeAmt_; }
    const lf::character::CharacterSystem& GetCharacterSystem() const { return characters_; }

    // v26: Civilian vehicle driving HUD & procedural audio bridge
    void DrawVehicleHud(int screenW, int screenH) const;
    bool ConsumeCivilianAudioEvents(float& outRpm, int& outEngCls,
                                    bool& outGearShift, bool& outDoorOpen,
                                    bool& outDoorClose, bool& outHorn,
                                    float& outScreech, float& outThud,
                                    bool& outWet);

private:
    int lastRenderedBoxes_ = 0;
    int lastCulledBoxes_ = 0;
    int lastRenderedModels_ = 0;
    int lastCulledModels_ = 0;
    int lastOccludedModels_ = 0;
    float autoQualityScale_ = 1.0f;
    float fpsAccumTime_ = 0.0f;
    int fpsAccumFrames_ = 0;
    float shakeAmt_ = 0.0f;
    lf::character::CharacterSystem characters_{};
};

} // namespace lf::render
