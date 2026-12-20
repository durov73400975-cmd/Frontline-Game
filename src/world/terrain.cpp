#include "world/terrain.hpp"

#include <utility>

namespace lf::world {

Terrain::Terrain(std::string mapId) : mapId_(std::move(mapId)) {}

float Terrain::GetHeightAt(float /*x*/, float /*z*/) const {
    return 0.0f;
}

} // namespace lf::world
