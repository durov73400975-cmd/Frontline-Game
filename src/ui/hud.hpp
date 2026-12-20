#pragma once

#include "gameplay/player.hpp"
#include "world/terrain.hpp"

namespace lf::ui {

void DrawHud(const lf::world::Terrain& terrain, const lf::gameplay::Player& player);

} // namespace lf::ui
