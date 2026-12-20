#pragma once

#include "gameplay/player.hpp"
#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::render {

class Renderer {
public:
    void DrawWorld(const lf::world::Terrain& terrain, const lf::gameplay::Player& player, float elapsed);
};

} // namespace lf::render
