#pragma once

#include <functional>
#include <string>
#include <vector>

#include "terrain.hpp"

namespace lf::world::regions {

struct RegionCallbacks {
    std::function<float(float, float)> getHeight;
    std::function<void(float, float, float, float, int, bool, Color, Color, Color, int&, int, bool)> addBuilding;
    std::function<void(float, float, bool)> addWreckedCar;
};

struct SettlementInfo {
    const char* name = "";
    float x = 0.0f;
    float z = 0.0f;
    int radius = 38;
    int density = 6;
    bool isCity = false;
};

// Returns true if mapId is one of the 3 large regional theaters (berdyansk, kharkiv, donetsk)
bool IsRegionalMap(const std::string& mapId);

// Region metadata (sky, fog, sun, outer ground color, settlement list)
Color GetRegionSkyColor(const std::string& mapId);
Color GetRegionFogColor(const std::string& mapId);
Color GetRegionSunColor(const std::string& mapId);
Color GetRegionGroundColor(const std::string& mapId);

const std::vector<SettlementInfo>& GetSettlements(const std::string& mapId);

// Geography queries for terrain height, roads, and water
float GetRegionHeightOffset(const std::string& mapId, float x, float z);
bool IsRoadOnRegion(const std::string& mapId, float x, float z);
bool IsWaterOnRegion(const std::string& mapId, float x, float z);

// Build ONLY the selected region (never loads all 3 regions simultaneously)
void BuildRegion(const std::string& mapId,
                 std::vector<WorldBox>& boxes,
                 std::vector<Lake>& lakes,
                 std::vector<RiverSegment>& rivers,
                 std::vector<LandmarkMarker>& landmarks,
                 const RegionCallbacks& cb);

} // namespace lf::world::regions
