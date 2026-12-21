#pragma once
#include "raylib.h"
#include "terrain.hpp"

namespace lf::world {
void DrawStreets(const Terrain& terrain, Vector3 cam, float reach, float light);
}
