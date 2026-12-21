#pragma once

#include <string>
#include <vector>

#include "raylib.h"

namespace lf::world {

struct WorldBox {
    Vector3 center{};
    Vector3 size{};
    Color color{};
    bool isRoof = false;
    bool destructible = false;
    bool destroyed = false;
    float hp = 120.0f;
    float maxHp = 120.0f;
    int groupId = -1;
    bool structural = true;
    bool decor = false;
    unsigned char shape = 0;    // 0 = box, 1 = cylinder (size.x = diameter, size.y = height)
    unsigned char lodTier = 0;  // 0 = landmark/far, 1 = medium, 2 = close detail/interior/foliage
    bool isFoliage = false;     // scaled by foliageDensity setting
    bool isReconstruction = true;
    bool scorched = false; // true = procedural reconstruction, false = photo-referenced landmark
    bool explosive = false; // true = fuel pumps / gas tanks trigger chain-reaction blast!
};

struct LandmarkMarker {
    std::string name;
    Vector3 pos{};
    bool photoReferenced = false; // false => labeled [RECONSTRUCTION]
};

struct Debris {
    Vector3 pos{};
    Vector3 vel{};
    Vector3 size{};
    Color color{};
    float life = 0.0f;
    float maxLife = 4.5f;
};

struct Crater {
    Vector3 pos{};
    float radius = 3.5f;
    float depth = 0.85f;
    bool isRoad = false;
    float smokeTimer = 18.0f; // persistent smoke after fresh blast
    float age = 0.0f;
};

struct FireZone {
    Vector3 pos{};
    float radius = 2.2f;
    float life = 18.0f;
    float maxLife = 18.0f;
};

struct DustCloud {
    Vector3 pos{};
    float radius = 3.5f;
    float life = 8.0f;
    float maxLife = 8.0f;
};

struct BattlefieldStats {
    int totalBlasts = 0;
    int destroyedWalls = 0;
    int destroyedWindows = 0;
    int scorchedObjects = 0;
    float dustHaze = 0.0f; // 0..1 accumulated airborne battlefield dust
};

struct TireTrack {
    Vector3 pos{};
    float yaw = 0.0f;
    float alpha = 0.65f;
};

struct Lake {
    float x = 0.0f;
    float z = 0.0f;
    float radiusX = 90.0f;
    float radiusZ = 90.0f;
    float depth = 3.8f;
};

struct RiverSegment {
    float x1 = 0.0f, z1 = 0.0f;
    float x2 = 0.0f, z2 = 0.0f;
    float width = 28.0f;
};

struct MapInfo {
    const char* id;
    const char* displayName;
    const char* region;
    const char* sizeLabel;
    const char* landmarks;
    int buildingDetailBudget;
    int vehicleDetailBudget;
    int worldDetailBudget;
};

class Terrain {
public:
    explicit Terrain(std::string mapId = "berdyansk");
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    // 3 flagship 1:1-inspired city maps: bakhmut, mariupol, avdiivka
    static const std::vector<MapInfo>& GetAvailableMaps();
    static const MapInfo& GetMapInfo(const std::string& mapId);
    const MapInfo& GetCurrentMapInfo() const;

    void SetMap(const std::string& mapId);
    void NextMap();
    const std::string& GetMapId() const { return mapId_; }
    Color GetSkyColor() const;
    Color GetFogColor() const;
    Color GetSunColor() const;

    void BuildGraphics();
    void UnloadGraphics();

    void Update(float dt);

    void DamageBox(size_t index, float amount, Vector3 hitPos);
    void ApplyBlastDamage(Vector3 center, float radius, float baseDamage);
    void SpawnDebrisBurst(Vector3 pos, Color color, int count, float speed);
    void AddCrater(Vector3 pos, float radius, bool freshBlast = true);
    void AddTireTrack(Vector3 pos, float yaw);
    void AddFireZone(Vector3 pos, float radius, float duration = 20.0f);
    void AddDustCloud(Vector3 pos, float radius, float duration = 8.0f);
    void ResetBattlefield();
    bool SaveBattlefieldState(const std::string& path) const;
    bool LoadBattlefieldState(const std::string& path);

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
    const std::vector<Crater>& GetCraters() const { return craters_; }
    const std::vector<TireTrack>& GetTireTracks() const { return tireTracks_; }
    const std::vector<FireZone>& GetFires() const { return fires_; }
    const std::vector<DustCloud>& GetDustClouds() const { return dustClouds_; }
    const BattlefieldStats& GetBattlefieldStats() const { return bfStats_; }
    float GetBattlefieldDamageRatio() const;
    const std::vector<Lake>& GetLakes() const { return lakes_; }
    const std::vector<RiverSegment>& GetRivers() const { return rivers_; }
    const std::vector<LandmarkMarker>& GetLandmarks() const { return landmarks_; }
    const Model& GetModel() const { return terrainModel_; }
    Vector3 GetMeshOrigin() const { return meshOrigin_; }
    Color GetOuterGroundColor() const;
    bool HasGraphics() const { return hasGraphics_; }
    void AddRubblePile(float x, float z, float radius, int count, int seed);
    void AddWreckedCar(float x, float z, bool alongX);

private:
    void GenerateLayout();
    void BuildBakhmut();
    void BuildMariupol();
    void BuildAvdiivka();

    // Procedural architectural builders (intact & war-damaged)
    void AddBuilding(float cx, float cz, float w, float d, int floors, bool damaged,
                     Color wallCol, Color trimCol, Color roofCol, int& groupCounter, int seed, bool photoRef = false);
    void AddKhrushchyovka(float cx, float cz, float w, float d, int floors, bool damaged,
                          Color wallCol, int& groupCounter, int seed);
    void AddMariupolDramaTheater(float cx, float cz, int& groupCounter);
    void AddAzovstalBlastFurnace(float cx, float cz);
    void AddAvdiivkaCokeBattery(float cx, float cz, float length, int& groupCounter);
    void AddIndustrialHall(float cx, float cz, float w, float d, float h, bool damaged, Color col, int& groupCounter, bool photoRef = false);
    void AddSmokestack(float x, float z, float radius, float height, Color col);
    void AddCoolingTower(float x, float z, float radius, float height);
    void AddBridge(float cx, float cz, float w, float d, bool alongX);
    void AddTree(float x, float z, float scale, bool autumnal, bool burnt);
    void AddRoadNetTunnel(float x, float z, float length, float width, bool alongX);
    void AddVillage(const char* name, float cx, float cz, int houses, int& gid);
    void AddRoadsideForest(float x0, float z0, float x1, float z1, float offset, int count, int seed);
    void AddGrassCluster(float x, float z, float scale);
    void AddBarricade(float x, float z, float yaw, bool concrete);
    void AddTrenchLine(float x1, float z1, float x2, float z2);
    void AddStreetLamp(float x, float z);
    void AddContainer(float x, float z, float w, float h, float d, Color col);
    void AddBusStop(float x, float z, bool alongX);
    void AddDumpster(float x, float z, Color col);
    void AddUtilityPole(float x, float z);
    void AddBrokenFence(float x, float z, float len, bool alongX);
    void AddFallenTree(float x, float z, float yaw);
    void AddGasStation(float cx, float cz, int& groupCounter);
    void AddRoadSign(float x, float z, Color col);

    void CheckRoofCollapse(int groupId);
    Color SampleTerrainColor(float x, float z, float h) const;

    std::string mapId_;
    float halfSize_ = 18000.0f; // 4x larger map area (2x width x 2x depth)
    Vector3 meshOrigin_{};
    float waterLevel_ = -1.6f;

    std::vector<Lake> lakes_;
    std::vector<RiverSegment> rivers_;
    std::vector<LandmarkMarker> landmarks_;
    std::vector<WorldBox> boxes_;
    std::vector<Debris> debris_;
    std::vector<Crater> craters_;
    std::vector<TireTrack> tireTracks_;
    std::vector<FireZone> fires_;
    std::vector<DustCloud> dustClouds_;
    BattlefieldStats bfStats_{};

    Model terrainModel_{};
    bool hasGraphics_ = false;
};

} // namespace lf::world
