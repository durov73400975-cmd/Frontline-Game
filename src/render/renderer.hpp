#pragma once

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
                   float elapsed);
};

} // namespace lf::render
