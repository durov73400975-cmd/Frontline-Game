#pragma once

#include "bots.hpp"
#include "player.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"
#include "terrain.hpp"

namespace lf::ui {

void DrawHud(const lf::world::Terrain& terrain,
             const lf::gameplay::Player& player,
             const lf::gameplay::WeaponSystem& weapons,
             const lf::gameplay::BotSystem& bots,
             const lf::gameplay::VehicleSystem& vehicles,
             bool showScoreboard);

} // namespace lf::ui
