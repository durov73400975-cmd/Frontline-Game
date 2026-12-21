#pragma once

#include <string>
#include <vector>

#include "regions.hpp"
#include "terrain.hpp"
#include "world_assets.hpp"

namespace lf::world::regions {

// Adds enterable civilian buildings with real doorway openings, interior floors,
// partition walls, furniture (desks/beds/shelves/crates) to boxes_.
void BuildRegionInteriors(const std::string& mapId,
                          std::vector<WorldBox>& boxes,
                          std::vector<LandmarkMarker>& landmarks,
                          const RegionCallbacks& cb);

// Populates real .glb 3D world model instances (vehicles, train cars, streetlamps,
// bus stops, trees, benches, port cranes, schools, hospitals, shops, houses)
// for the currently selected region ONLY.
void PopulateRegionWorldModels(const std::string& mapId,
                               const std::vector<LandmarkMarker>& landmarks,
                               std::vector<WorldModelInstance>& outModels,
                               const std::function<float(float, float)>& getHeight);

} // namespace lf::world::regions
