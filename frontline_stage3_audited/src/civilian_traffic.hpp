#pragma once

#include <functional>
#include <string>
#include <vector>

#include "raylib.h"
#include "world_assets.hpp"

namespace lf::world {

struct TrafficAgent {
    WorldModelType modelType = WorldModelType::Sedan;
    std::vector<Vector2> waypoints; // (x, z) road or rail loop
    size_t targetIdx = 1;
    Vector3 pos{};
    float yawDeg = 0.0f;
    float speed = 9.0f;
    float scale = 1.0f;
    Color tint = WHITE;
    bool isTrain = false;
    bool loop = true;
    int carCount = 1;      // >1 for multi-car trains
    float carSpacing = 17.5f;
};

class CivilianTrafficSystem {
public:
    void BuildForRegion(const std::string& mapId,
                        const std::function<float(float, float)>& getHeight);

    void Update(float dt, const std::function<float(float, float)>& getHeight);

    void Render(const WorldAssetManager& assets, float lightMul, bool isNight,
                Vector3 camPos, float maxDist) const;

    const std::vector<TrafficAgent>& GetAgents() const { return agents_; }
    size_t GetAgentCount() const { return agents_.size(); }

private:
    std::vector<TrafficAgent> agents_;
    std::string mapId_;
};

} // namespace lf::world
