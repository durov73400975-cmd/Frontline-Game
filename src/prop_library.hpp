#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "raylib.h"

namespace lf::world {

enum class PropCategory : uint8_t {
    Household = 0,
    Electronics,
    Furniture,
    Street,
    Medical,
    Industrial,
    Public
};

enum class PropMaterialKind : uint8_t {
    Wood = 0,
    Plastic,
    Glass,
    Fabric,
    Concrete,
    Metal,
    Count
};

enum PropInteractFlags : uint8_t {
    PROP_ACT_NONE    = 0,
    PROP_ACT_INSPECT = 1 << 0,
    PROP_ACT_OPEN    = 1 << 1,
    PROP_ACT_MOVE    = 1 << 2,
    PROP_ACT_USE     = 1 << 3,
};

enum class PropId : uint8_t {
    // Household (10)
    Kettle = 0,
    PotPanSet,
    DinnerPlates,
    MugCup,
    Microwave,
    Fridge,
    WashingMachine,
    Toolbox,
    HammerWrench,
    FloorLamp,
    // Electronics (7)
    Smartphone,
    LandlinePhone,
    Laptop,
    DesktopMonitor,
    CrtTv,
    FlatTv,
    RadioReceiver,
    // Furniture (10)
    DiningTable,
    OfficeDesk,
    WoodenChair,
    OfficeChair,
    Wardrobe,
    Sofa3Seat,
    Armchair,
    BedDouble,
    Bookshelf,
    Nightstand,
    // Street & Urban (8)
    TrashBin,
    ParkLampOrnate,
    RoadSignStop,
    RoadSignInfo,
    FenceMetalPanel,
    FenceConcrete,
    BusShelterV25,
    FireHydrant,
    // Medical (5)
    Stretcher,
    MedicineCabinet,
    HospitalBed,
    IvDripStand,
    EcgMonitor,
    // Industrial (6)
    WoodenCrate,
    ShippingContainer,
    WoodenPallet,
    OilBarrel,
    GeneratorUnit,
    ForkliftPalletJack,
    // Public / Shop / School / Office / Decor (6)
    ShopShelf,
    CheckoutCounter,
    SchoolDesk,
    Chalkboard,
    FilingCabinet,
    ParkFountain,
    Count
};

struct PropMeta {
    const char* idName;
    const char* displayName;
    const char* path;
    PropCategory category;
    PropMaterialKind material;
    uint8_t interactFlags;
    Vector3 halfExtents; // local AABB half-size (meters) for optimized collisions
    float height;        // full local height (meters)
    float cullDist;      // max render distance (meters)
    bool isOccluder;
};

struct PropInstance {
    PropId id = PropId::WoodenCrate;
    Vector3 pos{};
    Vector3 restPos{};
    float yawDeg = 0.0f;
    float baseYawDeg = 0.0f;
    float scale = 1.0f;
    Color tint = WHITE;
    bool collidable = true;

    // Live interaction & animation state
    bool isOpen = false;
    float openAmt = 0.0f;      // 0..1 smooth animated open state
    bool isUsed = false;
    float usePhase = 0.0f;     // continuous animation phase when active
    bool isInspecting = false;
    float inspectAmt = 0.0f;   // 0..1 lift & rotate inspection animation
    bool isCarried = false;
    float carryOffsetY = 0.0f;
};

struct PropPbrSet {
    Texture2D albedo{};
    Texture2D normal{};
    Texture2D roughness{};
    bool loaded = false;
};

class PropLibraryManager {
public:
    PropLibraryManager() = default;
    ~PropLibraryManager();

    PropLibraryManager(const PropLibraryManager&) = delete;
    PropLibraryManager& operator=(const PropLibraryManager&) = delete;

    // Loads all 52 GLB prop models & 6 PBR texture sets (Desktop & Android safe).
    void LoadAll(Shader sharedPbrShader = Shader{}, bool hasSharedShader = false);
    void UnloadAll();

    bool IsLoaded() const { return initialized_; }
    int GetLoadedModelCount() const { return loadedModelCount_; }
    int GetLoadedTextureSetCount() const { return loadedTexSetCount_; }
    int GetLastRenderedCount() const { return lastRenderedCount_; }
    int GetActiveInstanceCount() const { return static_cast<int>(worldProps_.size()); }

    static const PropMeta& GetMeta(PropId id);
    const Model* GetModel(PropId id) const;
    const PropPbrSet* GetMaterialTextures(PropMaterialKind mat) const;

    // Populate logical street, yard, park, and industrial props around region center.
    void PopulateWorldProps(const std::string& mapId,
                            const std::function<float(float, float)>& heightFn);
    void ClearWorldProps();
    std::vector<PropInstance>& GetWorldProps() { return worldProps_; }
    const std::vector<PropInstance>& GetWorldProps() const { return worldProps_; }

    // Update animations (open/close, inspect, carry, active glow/fountain/ECG pulse)
    void UpdateProps(std::vector<PropInstance>& props, float dt, Vector3 playerPos, Vector3 camForward,
                     const std::function<float(float, float)>& heightFn);
    void Update(float dt, Vector3 playerPos, Vector3 camForward,
                const std::function<float(float, float)>& heightFn);

    // Distance-culled, type-sorted batch render for minimal draw-state switches
    void RenderProps(const std::vector<PropInstance>& props, Vector3 camPos, float lightMul, bool isNight) const;
    void Render(Vector3 camPos, float lightMul, bool isNight) const;

    // Grounding & optimized circle-vs-AABB collision
    static void SnapToHeight(PropInstance& inst, float groundY);
    bool ResolveCircleCollision(Vector3& pos, float radius) const;

    // Interaction helpers (returns true if an action happened)
    int FindNearestInteractable(const std::vector<PropInstance>& props, Vector3 playerPos, float maxDist = 3.2f) const;
    bool ToggleOpenNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist = 3.2f);
    bool ToggleInspectNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist = 3.2f);
    bool ToggleUseNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist = 3.2f);
    bool ToggleCarryNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist = 3.2f,
                            const std::function<float(float, float)>& heightFn = nullptr);
    std::string GetNearestPrompt(const std::vector<PropInstance>& props, Vector3 playerPos, float maxDist = 3.2f) const;

private:
    std::array<Model, static_cast<size_t>(PropId::Count)> models_{};
    std::array<bool, static_cast<size_t>(PropId::Count)> loaded_{};
    std::array<PropPbrSet, static_cast<size_t>(PropMaterialKind::Count)> matSets_{};
    std::vector<PropInstance> worldProps_;
    std::string activeRegion_;
    int carriedIdx_ = -1;
    int loadedModelCount_ = 0;
    int loadedTexSetCount_ = 0;
    mutable int lastRenderedCount_ = 0;
    bool initialized_ = false;
};

} // namespace lf::world
