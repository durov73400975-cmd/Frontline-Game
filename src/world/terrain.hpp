#pragma once

#include <string>
#include <vector>

#include "raylib.h"

namespace lf::world {

// Простий обмежувальний блок для колізій (будинки, паркани, ящики, дерева)
struct WorldBox {
    Vector3 center{};
    Vector3 size{};
    Color color{};
    bool isRoof = false;
};

struct Lake {
    float x = 0.0f;
    float z = 0.0f;
    float radiusX = 90.0f;
    float radiusZ = 70.0f;
    float depth = 3.8f;
};

class Terrain {
public:
    explicit Terrain(std::string mapId = "village");
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    // Виклик після InitWindow() для генерації 3D-меша карти
    void BuildGraphics();
    void UnloadGraphics();

    // Висота землі в точці (x, z). Базова процедурна модель 'village' (VHALF = 1560).
    float GetHeightAt(float x, float z) const;
    bool IsRoadAt(float x, float z) const;
    bool IsInWater(float x, float z) const;
    float GetWaterLevel() const { return waterLevel_; }
    float GetHalfSize() const { return halfSize_; }

    // Колізії гравця зі статичними об'єктами (AABB + вихід по горизонталі та вертикалі)
    void ResolveHorizontalCollision(Vector3& pos, float radius, float playerHeight) const;
    float GetSupportHeight(float x, float z, float radius, float currentFootY) const;

    const std::vector<WorldBox>& GetBoxes() const { return boxes_; }
    const std::vector<Lake>& GetLakes() const { return lakes_; }
    const Model& GetModel() const { return terrainModel_; }
    bool HasGraphics() const { return hasGraphics_; }
    const std::string& GetMapId() const { return mapId_; }

private:
    void GenerateLayout();
    Color SampleTerrainColor(float x, float z, float h) const;

    std::string mapId_;
    float halfSize_ = 1560.0f;
    float waterLevel_ = -1.2f;

    std::vector<Lake> lakes_;
    std::vector<WorldBox> boxes_;

    Model terrainModel_{};
    bool hasGraphics_ = false;
};

} // namespace lf::world
