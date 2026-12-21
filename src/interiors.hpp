#pragma once

#include <string>
#include <vector>

#include "prop_library.hpp"
#include "raylib.h"

namespace lf::world {

enum class InteriorKind : uint8_t {
    Apartment = 0,
    Shop,
    Hospital,
    School,
    Office
};

struct InteractiveDoor {
    Vector3 hingePos{};
    float width = 1.05f;
    float height = 2.15f;
    float baseYawDeg = 0.0f;
    float openAmt = 0.0f;   // 0 = closed, 1 = open (90 deg swing)
    bool targetOpen = false;
    Color color{126, 86, 54, 255};
};

struct InteriorProp {
    Vector3 localPos{};
    Vector3 size{};
    Color color{180, 175, 165, 255};
};

struct BuildingInterior {
    int id = 0;
    InteriorKind kind = InteriorKind::Apartment;
    Vector3 origin{};
    Vector3 size{10.0f, 3.4f, 8.0f};
    bool lightsOn = true;
    std::vector<InteractiveDoor> doors;
    std::vector<InteriorProp> props;        // Structural slabs (floor, stair landing)
    std::vector<PropInstance> v25Props;     // Grounded 3D GLB props from PropLibraryManager
};

// Proximity-loaded interactive building interiors with smooth hinged doors,
// grounded 3D GLB furniture/electronics/medical/public props, and persistent states.
class InteriorSystem {
public:
    void BuildForRegion(const std::string& mapId, float baseY = 0.0f);
    void Clear();

    void Update(float dt, Vector3 playerPos, Vector3 camForward = {0, 0, -1},
                PropLibraryManager* propLib = nullptr);
    void Render(Vector3 camPos, float maxDist, float worldLightMul,
                const PropLibraryManager* propLib = nullptr, bool isNight = false) const;

    // Player interaction [E] near a door, openable prop, or room light switch
    bool InteractNearest(Vector3 playerPos, float maxDist = 3.2f,
                         PropLibraryManager* propLib = nullptr);
    // Dedicated v25 prop interactions: [F] Inspect, [R] Use, [G] Carry/Move
    bool InteractInspectNearest(Vector3 playerPos, float maxDist = 3.2f,
                                PropLibraryManager* propLib = nullptr);
    bool InteractUseNearest(Vector3 playerPos, float maxDist = 3.2f,
                            PropLibraryManager* propLib = nullptr);
    bool InteractCarryNearest(Vector3 playerPos, float maxDist = 3.2f,
                              PropLibraryManager* propLib = nullptr);
    std::string GetNearestPropPrompt(Vector3 playerPos, float maxDist = 3.2f,
                                     const PropLibraryManager* propLib = nullptr) const;

    int GetInteriorCount() const { return static_cast<int>(interiors_.size()); }
    int GetOpenDoorCount() const;
    int GetTotalV25PropCount() const;

private:
    std::string regionId_;
    std::vector<BuildingInterior> interiors_;
};

} // namespace lf::world
