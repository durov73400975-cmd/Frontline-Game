#pragma once

#include "gameplay/bots.hpp"
#include "gameplay/player.hpp"
#include "gameplay/weapons.hpp"
#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::render {

class Renderer {
public:
    void DrawWorld(const lf::world::Terrain& terrain,
                   const lf::gameplay::Player& player,
                   const lf::gameplay::WeaponSystem& weapons,
                   const lf::gameplay::BotSystem& bots,
                   float elapsed);
};

} // namespace lf::render
