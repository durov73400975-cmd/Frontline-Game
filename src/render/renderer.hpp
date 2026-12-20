#pragma once

#include "raylib.h"
#include "world/terrain.hpp"

namespace lf::render {

class Renderer {
public:
    void DrawWorld(const lf::world::Terrain& terrain, const Camera3D& camera, float elapsed);
};

} // namespace lf::render
