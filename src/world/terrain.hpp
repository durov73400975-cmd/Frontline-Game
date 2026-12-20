#pragma once

#include <string>

namespace lf::world {

class Terrain {
public:
    explicit Terrain(std::string mapId = "village");

    // Висота землі в точці (x, z). На Етапі 1 сюди перенесемо villageHT та інші карти.
    float GetHeightAt(float x, float z) const;
    const std::string& GetMapId() const { return mapId_; }

private:
    std::string mapId_;
};

} // namespace lf::world
