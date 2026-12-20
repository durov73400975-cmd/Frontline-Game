#pragma once

#include "bots.hpp"
#include "config.hpp"
#include "player.hpp"
#include "terrain.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"

namespace lf::ui {

void DrawHud(const lf::world::Terrain& terrain,
             const lf::gameplay::Player& player,
             const lf::gameplay::WeaponSystem& weapons,
             const lf::gameplay::BotSystem& bots,
             const lf::gameplay::VehicleSystem& vehicles,
             const lf::core::GameConfig& cfg,
             int renderedBoxes,
             int culledBoxes,
             bool showScoreboard);

} // namespace lf::ui
