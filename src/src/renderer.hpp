#pragma once

#include "bots.hpp"
#include "player.hpp"
#include "vehicles.hpp"
#include "weapons.hpp"
#include "raylib.h"
#include "terrain.hpp"

namespace lf::render {

class Renderer {
public:
    void DrawWorld(const lf::world::Terrain& terrain,
                   const lf::gameplay::Player& player,
                   const lf::gameplay::WeaponSystem& weapons,
                   const lf::gameplay::BotSystem& bots,
                   const lf::gameplay::VehicleSystem& vehicles,
                   float elapsed);
};

} // namespace lf::render
