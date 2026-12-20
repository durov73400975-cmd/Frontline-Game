#pragma once

#include <string>
#include <vector>

#include "raylib.h"

namespace lf::world {

// Блок світу: стіна, дах, ящик, бетонне укриття або дерево
struct WorldBox {
    Vector3 center{};
    Vector3 size{};
    Color color{};
    bool isRoof = false;
    bool destructible = false;
    bool destroyed = false;
    float hp = 120.0f;
    float maxHp = 120.0f;
    int groupId = -1; // ID будинку для обвалення даху при руйнуванні стін
    bool structural = true;     // Етап 11: несуча стіна (рахується для обвалення даху)
    bool decor = false;         // Етап 11: декор без колізії та без впливу на кулі (скло, лампи, килим)
    unsigned char shape = 0;    // 0 = паралелепіпед, 1 = циліндр (size.x = діаметр, size.y = висота)
};

struct Debris {
    Vector3 pos{};
    Vector3 vel{};
    Vector3 size{};
    Color color{};
    float life = 0.0f;
    float maxLife = 4.5f;
};

struct Lake {
    float x = 0.0f;
    float z = 0.0f;
    float radiusX = 90.0f;
    float radiusZ = 90.0f;
    float depth = 3.8f;
};

class Terrain {
public:
    explicit Terrain(std::string mapId = "village");
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    // Перемикання між 9 картами (village, desert, mount, isle, snow, forest, city, farm, canyon)
    void SetMap(const std::string& mapId);
    void NextMap();
    const std::string& GetMapId() const { return mapId_; }
    Color GetSkyColor() const;

    void BuildGraphics();
    void UnloadGraphics();

    void Update(float dt);

    // Руйнування
    void DamageBox(size_t index, float amount, Vector3 hitPos);
    void ApplyBlastDamage(Vector3 center, float radius, float baseDamage);
    void SpawnDebrisBurst(Vector3 pos, Color color, int count, float speed);

    float GetHeightAt(float x, float z) const;
    bool IsRoadAt(float x, float z) const;
    bool IsInWater(float x, float z) const;
    float GetWaterLevel() const { return waterLevel_; }
    float GetHalfSize() const { return halfSize_; }

    void ResolveHorizontalCollision(Vector3& pos, float radius, float playerHeight) const;
    float GetSupportHeight(float x, float z, float radius, float currentFootY) const;

    const std::vector<WorldBox>& GetBoxes() const { return boxes_; }
    std::vector<WorldBox>& GetBoxesMutable() { return boxes_; }
    const std::vector<Debris>& GetDebris() const { return debris_; }
    const std::vector<Lake>& GetLakes() const { return lakes_; }
    const Model& GetModel() const { return terrainModel_; }
    bool HasGraphics() const { return hasGraphics_; }

private:
    void GenerateLayout();
    void CheckRoofCollapse(int groupId);
    Color SampleTerrainColor(float x, float z, float h) const;

    std::string mapId_;
    float halfSize_ = 1560.0f;
    float waterLevel_ = -1.2f;

    std::vector<Lake> lakes_;
    std::vector<WorldBox> boxes_;
    std::vector<Debris> debris_;

    Model terrainModel_{};
    bool hasGraphics_ = false;
};

} // namespace lf::world
