#pragma once

#include "bots.hpp"
#include "config.hpp"
#include "environment.hpp"
#include "player.hpp"
#include "terrain.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"

namespace lf::render {

class Renderer {
public:
    void DrawWorld(const lf::world::Terrain& terrain,
                   const lf::world::EnvironmentSystem& env,
                   const lf::gameplay::Player& player,
                   const lf::gameplay::WeaponSystem& weapons,
                   const lf::gameplay::BotSystem& bots,
                   const lf::gameplay::VehicleSystem& vehicles,
                   const lf::core::GameConfig& cfg,
                   float elapsed);

    int GetLastRenderedBoxes() const { return lastRenderedBoxes_; }
    int GetLastCulledBoxes() const { return lastCulledBoxes_; }
    void TriggerShake(float amount) { shakeAmt_ = amount > shakeAmt_ ? amount : shakeAmt_; }

private:
    int lastRenderedBoxes_ = 0;
    int lastCulledBoxes_ = 0;
    float shakeAmt_ = 0.0f;
};

} // namespace lf::render
