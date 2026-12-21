#include "world_assets.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace lf::world {

namespace {
constexpr std::array<const char*, 8> kPbrSetNames = {
    "concrete_panel",
    "brick_wall",
    "asphalt_road",
    "sidewalk_tile",
    "roof_slate",
    "grass_field",
    "plaster_wall",
    "metal_industrial"
};

Color ScaleColor(Color c, float mul) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * mul, 10.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * mul, 10.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * mul, 12.0f, 255.0f)),
        c.a
    };
}

// Map each world GLB type to its PBR texture set index in kPbrSetNames (-1 = procedural only)
int GetModelPbrSetIndex(WorldModelType type, float& outUvScale, float& outBlend) {
    switch (type) {
        case WorldModelType::PanelHouse:   outUvScale = 0.20f; outBlend = 0.40f; return 0; // concrete_panel
        case WorldModelType::Hospital:     outUvScale = 0.22f; outBlend = 0.36f; return 0; // concrete_panel
        case WorldModelType::School:       outUvScale = 0.26f; outBlend = 0.38f; return 1; // brick_wall
        case WorldModelType::Shop:         outUvScale = 0.28f; outBlend = 0.36f; return 1; // brick_wall
        case WorldModelType::PrivateHouse: outUvScale = 0.30f; outBlend = 0.38f; return 6; // plaster_wall
        case WorldModelType::Bench:        outUvScale = 0.55f; outBlend = 0.28f; return 6; // plaster_wall
        case WorldModelType::PortCrane:    outUvScale = 0.22f; outBlend = 0.42f; return 7; // metal_industrial
        case WorldModelType::CargoTruck:   outUvScale = 0.45f; outBlend = 0.26f; return 7; // metal_industrial
        case WorldModelType::TrainCar:     outUvScale = 0.35f; outBlend = 0.28f; return 7; // metal_industrial
        case WorldModelType::CityBus:      outUvScale = 0.42f; outBlend = 0.22f; return 7; // metal_industrial
        case WorldModelType::Sedan:        outUvScale = 0.55f; outBlend = 0.16f; return 7; // metal_industrial
        case WorldModelType::StreetLamp:   outUvScale = 0.60f; outBlend = 0.25f; return 7; // metal_industrial
        case WorldModelType::BusStop:        outUvScale = 0.38f; outBlend = 0.30f; return 7; // metal_industrial
        case WorldModelType::Khrushchevka5F: outUvScale = 0.24f; outBlend = 0.38f; return 1; // brick_wall
        case WorldModelType::ModernTower12F: outUvScale = 0.18f; outBlend = 0.26f; return 0; // concrete_panel
        case WorldModelType::Supermarket:    outUvScale = 0.22f; outBlend = 0.32f; return 0; // concrete_panel
        case WorldModelType::GasStation:     outUvScale = 0.32f; outBlend = 0.24f; return 7; // metal_industrial
        case WorldModelType::GarageRow:      outUvScale = 0.28f; outBlend = 0.42f; return 0; // concrete_panel
        case WorldModelType::FireStation:    outUvScale = 0.24f; outBlend = 0.36f; return 1; // brick_wall
        case WorldModelType::RockBoulder:    outUvScale = 0.48f; outBlend = 0.44f; return 0; // stone relief
        case WorldModelType::FactoryHall:    outUvScale = 0.18f; outBlend = 0.42f; return 7; // metal_industrial
        case WorldModelType::WarehouseDepot: outUvScale = 0.20f; outBlend = 0.40f; return 0; // concrete_panel
        case WorldModelType::GrainElevator:  outUvScale = 0.16f; outBlend = 0.38f; return 0; // concrete_panel
        case WorldModelType::CoolingTower:   outUvScale = 0.15f; outBlend = 0.40f; return 0; // concrete_panel
        case WorldModelType::Suv4x4:         outUvScale = 0.50f; outBlend = 0.18f; return 7; // metal_industrial
        case WorldModelType::PickupTruck:    outUvScale = 0.48f; outBlend = 0.20f; return 7; // metal_industrial
        case WorldModelType::MinibusVan:     outUvScale = 0.44f; outBlend = 0.20f; return 7; // metal_industrial
        case WorldModelType::FireTruck:      outUvScale = 0.40f; outBlend = 0.24f; return 7; // metal_industrial
        case WorldModelType::AmbulanceVan:   outUvScale = 0.44f; outBlend = 0.18f; return 7; // metal_industrial
        case WorldModelType::ExcavatorTracked: outUvScale = 0.36f; outBlend = 0.32f; return 7; // metal_industrial
        case WorldModelType::TractorAgri:    outUvScale = 0.40f; outBlend = 0.28f; return 7; // metal_industrial
        case WorldModelType::DumpTruck:      outUvScale = 0.38f; outBlend = 0.30f; return 7; // metal_industrial
        default:                           outUvScale = 0.25f; outBlend = 0.00f; return -1;
    }
}

// Per-model PBR roughness calibration (vehicles glossy, metals medium, concrete/foliage matte)
float GetModelRoughness(WorldModelType type) {
    switch (type) {
        case WorldModelType::Sedan:        return 0.30f;
        case WorldModelType::CityBus:      return 0.36f;
        case WorldModelType::CargoTruck:   return 0.48f;
        case WorldModelType::TrainCar:     return 0.38f;
        case WorldModelType::StreetLamp:   return 0.42f;
        case WorldModelType::BusStop:      return 0.46f;
        case WorldModelType::PortCrane:    return 0.44f;
        case WorldModelType::Bench:        return 0.72f;
        case WorldModelType::TreePine:     return 0.90f;
        case WorldModelType::TreeOak:      return 0.88f;
        case WorldModelType::Shop:         return 0.72f;
        case WorldModelType::PrivateHouse: return 0.80f;
        case WorldModelType::PanelHouse:   return 0.84f;
        case WorldModelType::School:       return 0.80f;
        case WorldModelType::Hospital:       return 0.76f;
        case WorldModelType::Khrushchevka5F: return 0.84f;
        case WorldModelType::ModernTower12F: return 0.62f;
        case WorldModelType::Supermarket:    return 0.70f;
        case WorldModelType::GasStation:     return 0.46f;
        case WorldModelType::GarageRow:      return 0.82f;
        case WorldModelType::FireStation:    return 0.74f;
        case WorldModelType::TreeBirch:      return 0.88f;
        case WorldModelType::TreePoplar:     return 0.88f;
        case WorldModelType::BushCluster:    return 0.92f;
        case WorldModelType::RockBoulder:    return 0.94f;
        case WorldModelType::FactoryHall:    return 0.56f;
        case WorldModelType::WarehouseDepot: return 0.72f;
        case WorldModelType::GrainElevator:  return 0.84f;
        case WorldModelType::CoolingTower:   return 0.86f;
        case WorldModelType::Suv4x4:         return 0.34f;
        case WorldModelType::PickupTruck:    return 0.36f;
        case WorldModelType::MinibusVan:     return 0.38f;
        case WorldModelType::FireTruck:      return 0.35f;
        case WorldModelType::AmbulanceVan:   return 0.36f;
        case WorldModelType::ExcavatorTracked: return 0.48f;
        case WorldModelType::TractorAgri:    return 0.46f;
        case WorldModelType::DumpTruck:      return 0.48f;
        default:                           return 0.74f;
    }
}

// Subtle deterministic architectural / foliage tint variation to prevent repetitive stamping
Color ApplyWorldVariation(Color base, WorldModelType type, Vector3 pos, uint8_t regionIdx) {
    if (!(base.r == 255 && base.g == 255 && base.b == 255)) return base;
    int ix = static_cast<int>(std::floor(pos.x * 0.5f));
    int iz = static_cast<int>(std::floor(pos.z * 0.5f));
    uint32_t h = static_cast<uint32_t>(ix * 374761393 + iz * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    float u = static_cast<float>((h >> 16) & 0xFF) / 255.0f; // 0..1

    switch (type) {
        case WorldModelType::PanelHouse: {
            static constexpr Color kPal[3][5] = {
                // Berdyansk: warm coastal cream, sandstone, pastel peach
                {{252,246,232,255},{244,234,214,255},{248,232,218,255},{236,242,238,255},{242,238,226,255}},
                // Kharkiv: historic warm ochre, terracotta-tinted cream, cool modernist
                {{246,236,216,255},{236,218,202,255},{228,232,238,255},{242,238,228,255},{230,224,218,255}},
                // Donetsk: monumental limestone, cool concrete, graphite-slate
                {{232,232,228,255},{218,222,226,255},{226,220,214,255},{208,214,218,255},{222,222,220,255}}
            };
            return kPal[regionIdx % 3][(h >> 8) % 5];
        }
        case WorldModelType::PrivateHouse: {
            static constexpr Color kPal[5] = {
                {252, 246, 236, 255},
                {242, 234, 220, 255},
                {236, 240, 232, 255},
                {248, 232, 222, 255},
                {238, 236, 242, 255}
            };
            return kPal[(h >> 8) % 5];
        }
        case WorldModelType::TreeOak:
        case WorldModelType::TreePine:
        case WorldModelType::TreeBirch:
        case WorldModelType::TreePoplar:
        case WorldModelType::BushCluster: {
            int g = static_cast<int>(232 + u * 23.0f);
            int r = static_cast<int>(222 + (1.0f - u) * 26.0f);
            int b = static_cast<int>(216 + u * 20.0f);
            return Color{
                static_cast<unsigned char>(std::clamp(r, 180, 255)),
                static_cast<unsigned char>(std::clamp(g, 190, 255)),
                static_cast<unsigned char>(std::clamp(b, 180, 255)),
                255
            };
        }
        case WorldModelType::Sedan: {
            static constexpr Color kPal[6] = {
                {238, 240, 244, 255},
                {206, 214, 224, 255},
                {214, 182, 178, 255},
                {186, 206, 224, 255},
                {194, 202, 188, 255},
                {226, 214, 184, 255}
            };
            return kPal[(h >> 8) % 6];
        }
        default:
            return base;
    }
}
} // namespace

WorldAssetManager::~WorldAssetManager() {
    UnloadAll();
}

const char* WorldAssetManager::GetModelPath(WorldModelType type) {
    switch (type) {
        case WorldModelType::Sedan:        return "assets/models/world/vehicles/sedan.glb";
        case WorldModelType::CityBus:      return "assets/models/world/vehicles/city_bus.glb";
        case WorldModelType::CargoTruck:   return "assets/models/world/vehicles/cargo_truck.glb";
        case WorldModelType::TrainCar:     return "assets/models/world/vehicles/train_car.glb";
        case WorldModelType::StreetLamp:   return "assets/models/world/props/street_lamp.glb";
        case WorldModelType::BusStop:      return "assets/models/world/props/bus_stop.glb";
        case WorldModelType::TreePine:     return "assets/models/world/props/tree_pine.glb";
        case WorldModelType::TreeOak:      return "assets/models/world/props/tree_oak.glb";
        case WorldModelType::Bench:        return "assets/models/world/props/bench.glb";
        case WorldModelType::PortCrane:    return "assets/models/world/props/port_crane.glb";
        case WorldModelType::PanelHouse:   return "assets/models/world/buildings/panel_house.glb";
        case WorldModelType::PrivateHouse: return "assets/models/world/buildings/private_house.glb";
        case WorldModelType::Shop:         return "assets/models/world/buildings/shop.glb";
        case WorldModelType::School:       return "assets/models/world/buildings/school.glb";
        case WorldModelType::Hospital:       return "assets/models/world/buildings/hospital.glb";
        case WorldModelType::Khrushchevka5F: return "assets/models/world/buildings/khrushchevka_5f.glb";
        case WorldModelType::ModernTower12F: return "assets/models/world/buildings/modern_tower_12f.glb";
        case WorldModelType::Supermarket:    return "assets/models/world/buildings/supermarket.glb";
        case WorldModelType::GasStation:     return "assets/models/world/buildings/gas_station.glb";
        case WorldModelType::GarageRow:      return "assets/models/world/buildings/garage_row.glb";
        case WorldModelType::FireStation:    return "assets/models/world/buildings/fire_station.glb";
        case WorldModelType::TreeBirch:      return "assets/models/world/props/tree_birch.glb";
        case WorldModelType::TreePoplar:     return "assets/models/world/props/tree_poplar.glb";
        case WorldModelType::BushCluster:    return "assets/models/world/props/bush_cluster.glb";
        case WorldModelType::RockBoulder:    return "assets/models/world/props/rock_boulder.glb";
        case WorldModelType::FactoryHall:    return "assets/models/world/buildings/factory_hall.glb";
        case WorldModelType::WarehouseDepot: return "assets/models/world/buildings/warehouse_depot.glb";
        case WorldModelType::GrainElevator:  return "assets/models/world/buildings/grain_elevator.glb";
        case WorldModelType::CoolingTower:   return "assets/models/world/buildings/cooling_tower.glb";
        case WorldModelType::Suv4x4:         return "assets/models/world/vehicles/suv_4x4.glb";
        case WorldModelType::PickupTruck:    return "assets/models/world/vehicles/pickup_truck.glb";
        case WorldModelType::MinibusVan:     return "assets/models/world/vehicles/minibus_van.glb";
        case WorldModelType::FireTruck:      return "assets/models/world/vehicles/fire_truck.glb";
        case WorldModelType::AmbulanceVan:   return "assets/models/world/vehicles/ambulance_van.glb";
        case WorldModelType::ExcavatorTracked: return "assets/models/world/vehicles/excavator_tracked.glb";
        case WorldModelType::TractorAgri:    return "assets/models/world/vehicles/tractor_agri.glb";
        case WorldModelType::DumpTruck:      return "assets/models/world/vehicles/dump_truck.glb";
        default:                           return "";
    }
}

const char* WorldAssetManager::GetModelDisplayName(WorldModelType type) {
    switch (type) {
        case WorldModelType::Sedan:        return "Sedan";
        case WorldModelType::CityBus:      return "City Bus";
        case WorldModelType::CargoTruck:   return "Cargo Truck";
        case WorldModelType::TrainCar:     return "Train Car";
        case WorldModelType::StreetLamp:   return "Street Lamp";
        case WorldModelType::BusStop:      return "Bus Stop";
        case WorldModelType::TreePine:     return "Pine Tree";
        case WorldModelType::TreeOak:      return "Oak Tree";
        case WorldModelType::Bench:        return "Bench";
        case WorldModelType::PortCrane:    return "Port Crane";
        case WorldModelType::PanelHouse:   return "Panel House";
        case WorldModelType::PrivateHouse: return "Private House";
        case WorldModelType::Shop:         return "Shop";
        case WorldModelType::School:       return "School";
        case WorldModelType::Hospital:       return "Hospital";
        case WorldModelType::Khrushchevka5F: return "5F Brick Apartment";
        case WorldModelType::ModernTower12F: return "12F Modern Tower";
        case WorldModelType::Supermarket:    return "Supermarket";
        case WorldModelType::GasStation:     return "Gas Station";
        case WorldModelType::GarageRow:      return "Garage Row";
        case WorldModelType::FireStation:    return "Fire Station";
        case WorldModelType::TreeBirch:      return "Birch Tree";
        case WorldModelType::TreePoplar:     return "Poplar Tree";
        case WorldModelType::BushCluster:    return "Bush Cluster";
        case WorldModelType::RockBoulder:    return "Rock Boulder";
        case WorldModelType::FactoryHall:    return "Factory Hall";
        case WorldModelType::WarehouseDepot: return "Warehouse Depot";
        case WorldModelType::GrainElevator:  return "Grain Elevator";
        case WorldModelType::CoolingTower:   return "Cooling Tower";
        case WorldModelType::Suv4x4:         return "SUV 4x4";
        case WorldModelType::PickupTruck:    return "Pickup Truck";
        case WorldModelType::MinibusVan:     return "Minibus Van";
        case WorldModelType::FireTruck:      return "Fire Truck";
        case WorldModelType::AmbulanceVan:   return "Ambulance";
        case WorldModelType::ExcavatorTracked: return "Excavator";
        case WorldModelType::TractorAgri:    return "Tractor";
        case WorldModelType::DumpTruck:      return "Dump Truck";
        default:                           return "Unknown";
    }
}

float WorldAssetManager::GetModelRadius(WorldModelType type) {
    switch (type) {
        case WorldModelType::Sedan:          return 2.8f;
        case WorldModelType::CityBus:        return 6.2f;
        case WorldModelType::CargoTruck:     return 5.4f;
        case WorldModelType::TrainCar:       return 8.5f;
        case WorldModelType::StreetLamp:     return 3.8f;
        case WorldModelType::BusStop:        return 3.2f;
        case WorldModelType::TreePine:
        case WorldModelType::TreeOak:
        case WorldModelType::TreeBirch:
        case WorldModelType::TreePoplar:     return 6.5f;
        case WorldModelType::Bench:          return 1.8f;
        case WorldModelType::PortCrane:      return 18.0f;
        case WorldModelType::PanelHouse:     return 18.0f;
        case WorldModelType::PrivateHouse:   return 8.5f;
        case WorldModelType::Shop:           return 9.5f;
        case WorldModelType::School:         return 16.0f;
        case WorldModelType::Hospital:       return 17.5f;
        case WorldModelType::Khrushchevka5F: return 17.0f;
        case WorldModelType::ModernTower12F: return 20.0f;
        case WorldModelType::Supermarket:    return 14.5f;
        case WorldModelType::GasStation:     return 11.0f;
        case WorldModelType::GarageRow:      return 10.0f;
        case WorldModelType::FireStation:    return 12.5f;
        case WorldModelType::BushCluster:    return 2.8f;
        case WorldModelType::RockBoulder:    return 2.6f;
        case WorldModelType::FactoryHall:    return 22.0f;
        case WorldModelType::WarehouseDepot: return 18.0f;
        case WorldModelType::GrainElevator:  return 18.5f;
        case WorldModelType::CoolingTower:   return 21.0f;
        case WorldModelType::Suv4x4:         return 3.2f;
        case WorldModelType::PickupTruck:    return 3.4f;
        case WorldModelType::MinibusVan:     return 3.8f;
        case WorldModelType::FireTruck:      return 5.4f;
        case WorldModelType::AmbulanceVan:   return 3.9f;
        case WorldModelType::ExcavatorTracked: return 5.2f;
        case WorldModelType::TractorAgri:    return 3.4f;
        case WorldModelType::DumpTruck:      return 5.2f;
        default:                             return 6.0f;
    }
}

bool WorldAssetManager::IsOccluderType(WorldModelType type) {
    switch (type) {
        case WorldModelType::PanelHouse:
        case WorldModelType::Khrushchevka5F:
        case WorldModelType::ModernTower12F:
        case WorldModelType::School:
        case WorldModelType::Hospital:
        case WorldModelType::Supermarket:
        case WorldModelType::FactoryHall:
        case WorldModelType::WarehouseDepot:
        case WorldModelType::GrainElevator:
        case WorldModelType::CoolingTower:
            return true;
        default:
            return false;
    }
}

void WorldAssetManager::LoadAll() {
    if (initialized_) return;
    initialized_ = true;
    loadedModelCount_ = 0;
    loadedTexSetCount_ = 0;

    for (size_t i = 0; i < static_cast<size_t>(WorldModelType::Count); ++i) {
        const char* path = GetModelPath(static_cast<WorldModelType>(i));
        if (path && FileExists(path)) {
            Model m = LoadModel(path);
            if (m.meshCount > 0) {
                models_[i] = m;
                modelLoaded_[i] = true;
                loadedModelCount_++;
            }
        }
    }

#ifdef PLATFORM_ANDROID
    const char* vsPath = "assets/shaders/world_pbr_es2.vs";
    const char* fsPath = "assets/shaders/world_pbr_es2.fs";
#else
    const char* vsPath = "assets/shaders/world_pbr.vs";
    const char* fsPath = "assets/shaders/world_pbr.fs";
#endif
    if (FileExists(vsPath) && FileExists(fsPath)) {
        pbrShader_ = LoadShader(vsPath, fsPath);
        if (pbrShader_.id != 0) {
            pbrLoaded_ = true;
            locSunDir_ = GetShaderLocation(pbrShader_, "sunDir");
            locSunColor_ = GetShaderLocation(pbrShader_, "sunColor");
            locAmbient_ = GetShaderLocation(pbrShader_, "ambientColor");
            locViewPos_ = GetShaderLocation(pbrShader_, "viewPos");
            locFogColor_ = GetShaderLocation(pbrShader_, "fogColor");
            locFogDensity_ = GetShaderLocation(pbrShader_, "fogDensity");
            locWetness_ = GetShaderLocation(pbrShader_, "wetness");
            locRoughness_ = GetShaderLocation(pbrShader_, "roughnessBase");
            locAlbedoMap_ = GetShaderLocation(pbrShader_, "uAlbedoMap");
            locNormalMap_ = GetShaderLocation(pbrShader_, "uNormalMap");
            locRoughnessMap_ = GetShaderLocation(pbrShader_, "uRoughnessMap");
            locUsePbrMaps_ = GetShaderLocation(pbrShader_, "uUsePbrMaps");
            locPbrUvScale_ = GetShaderLocation(pbrShader_, "uPbrUvScale");
            locPbrBlend_ = GetShaderLocation(pbrShader_, "uPbrBlend");
            for (size_t i = 0; i < static_cast<size_t>(WorldModelType::Count); ++i) {
                if (modelLoaded_[i] && models_[i].materials && models_[i].materialCount > 0) {
                    for (int m = 0; m < models_[i].materialCount; ++m) {
                        models_[i].materials[m].shader = pbrShader_;
                    }
                }
            }
        }
    }

    for (size_t i = 0; i < kPbrSetNames.size(); ++i) {
        std::string base = std::string("assets/textures/world/") + kPbrSetNames[i];
        std::string albPath = base + "_albedo.png";
        std::string nrmPath = base + "_normal.png";
        std::string rghPath = base + "_roughness.png";
        if (FileExists(albPath.c_str())) {
            auto setupTex = [](Texture2D& tex) {
                if (tex.id == 0) return;
                SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
#if defined(PLATFORM_ANDROID)
                SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
#else
                GenTextureMipmaps(&tex);
                SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
#endif
            };
            pbrSets_[i].albedo = LoadTexture(albPath.c_str());
            setupTex(pbrSets_[i].albedo);
            if (FileExists(nrmPath.c_str())) {
                pbrSets_[i].normal = LoadTexture(nrmPath.c_str());
                setupTex(pbrSets_[i].normal);
            }
            if (FileExists(rghPath.c_str())) {
                pbrSets_[i].roughness = LoadTexture(rghPath.c_str());
                setupTex(pbrSets_[i].roughness);
            }
            pbrSets_[i].loaded = (pbrSets_[i].albedo.id != 0);
            if (pbrSets_[i].loaded) loadedTexSetCount_++;
        }
    }

    // Estimate resident VRAM (meshes + mipmapped RGBA PBR textures)
    uint64_t bytes = 0;
    for (size_t i = 0; i < static_cast<size_t>(WorldModelType::Count); ++i) {
        if (!modelLoaded_[i] || !models_[i].meshes) continue;
        for (int mi = 0; mi < models_[i].meshCount; ++mi) {
            const Mesh& mesh = models_[i].meshes[mi];
            bytes += static_cast<uint64_t>(mesh.vertexCount) * 32ull;
            bytes += static_cast<uint64_t>(mesh.triangleCount) * 6ull;
        }
    }
    for (const auto& set : pbrSets_) {
        if (!set.loaded) continue;
        auto texBytes = [](const Texture2D& t) -> uint64_t {
            if (t.id == 0) return 0;
            return static_cast<uint64_t>(t.width) * static_cast<uint64_t>(t.height) * 4ull * 4ull / 3ull;
        };
        bytes += texBytes(set.albedo) + texBytes(set.normal) + texBytes(set.roughness);
    }
    estimatedVramMB_ = static_cast<float>(bytes) / (1024.0f * 1024.0f);
}

void WorldAssetManager::UnloadAll() {
    if (!initialized_) return;
    for (size_t i = 0; i < static_cast<size_t>(WorldModelType::Count); ++i) {
        if (modelLoaded_[i]) {
            UnloadModel(models_[i]);
            modelLoaded_[i] = false;
            models_[i] = Model{};
        }
    }
    for (auto& set : pbrSets_) {
        if (set.loaded) {
            if (set.albedo.id != 0) UnloadTexture(set.albedo);
            if (set.normal.id != 0) UnloadTexture(set.normal);
            if (set.roughness.id != 0) UnloadTexture(set.roughness);
            set = WorldPbrTextureSet{};
        }
    }
    if (pbrLoaded_) {
        UnloadShader(pbrShader_);
        pbrShader_ = Shader{};
        pbrLoaded_ = false;
    }
    loadedModelCount_ = 0;
    loadedTexSetCount_ = 0;
    estimatedVramMB_ = 0.0f;
    lastStateSwitches_ = 0;
    initialized_ = false;
}

const Model* WorldAssetManager::GetModel(WorldModelType type) const {
    const size_t idx = static_cast<size_t>(type);
    if (idx >= modelLoaded_.size() || !modelLoaded_[idx]) return nullptr;
    return &models_[idx];
}

const WorldPbrTextureSet* WorldAssetManager::GetTextureSet(const std::string& name) const {
    for (size_t i = 0; i < kPbrSetNames.size(); ++i) {
        if (name == kPbrSetNames[i] && pbrSets_[i].loaded) {
            return &pbrSets_[i];
        }
    }
    return nullptr;
}

void WorldAssetManager::UpdatePbrUniforms(Vector3 sunDir, Color sunColor, Color ambientColor,
                                          Vector3 viewPos, Color fogColor, float fogDensity, float wetness) {
    if (!pbrLoaded_) return;
    float sc[3] = {sunColor.r / 255.0f, sunColor.g / 255.0f, sunColor.b / 255.0f};
    float ac[3] = {ambientColor.r / 255.0f, ambientColor.g / 255.0f, ambientColor.b / 255.0f};
    float fc[3] = {fogColor.r / 255.0f, fogColor.g / 255.0f, fogColor.b / 255.0f};
    float sunLen = std::sqrt(sunDir.x * sunDir.x + sunDir.y * sunDir.y + sunDir.z * sunDir.z);
    Vector3 sunNorm = (sunLen > 1e-4f)
        ? Vector3{sunDir.x / sunLen, sunDir.y / sunLen, sunDir.z / sunLen}
        : Vector3{0.4f, 0.8f, -0.4f};
    float rough = 0.74f;
    if (locSunDir_ >= 0) SetShaderValue(pbrShader_, locSunDir_, &sunNorm, SHADER_UNIFORM_VEC3);
    if (locSunColor_ >= 0) SetShaderValue(pbrShader_, locSunColor_, sc, SHADER_UNIFORM_VEC3);
    if (locAmbient_ >= 0) SetShaderValue(pbrShader_, locAmbient_, ac, SHADER_UNIFORM_VEC3);
    if (locViewPos_ >= 0) SetShaderValue(pbrShader_, locViewPos_, &viewPos, SHADER_UNIFORM_VEC3);
    if (locFogColor_ >= 0) SetShaderValue(pbrShader_, locFogColor_, fc, SHADER_UNIFORM_VEC3);
    if (locFogDensity_ >= 0) SetShaderValue(pbrShader_, locFogDensity_, &fogDensity, SHADER_UNIFORM_FLOAT);
    if (locWetness_ >= 0) SetShaderValue(pbrShader_, locWetness_, &wetness, SHADER_UNIFORM_FLOAT);
    if (locRoughness_ >= 0) {
        SetShaderValue(pbrShader_, locRoughness_, &rough, SHADER_UNIFORM_FLOAT);
        lastRoughness_ = rough;
    }
    lastPbrSetIdx_ = -2;
}

void WorldAssetManager::SetActiveRegion(const std::string& mapId) {
    if (mapId == "kharkiv") regionIdx_ = 1;
    else if (mapId == "donetsk") regionIdx_ = 2;
    else regionIdx_ = 0;
}

void WorldAssetManager::SetQuality(int pbrQuality, int shadowQuality) {
    pbrQuality_ = std::clamp(pbrQuality, 0, 2);
    shadowQuality_ = std::clamp(shadowQuality, 0, 3);
}

void WorldAssetManager::DisablePbrMaps() const {
    if (!pbrLoaded_ || locUsePbrMaps_ < 0) return;
    if (lastPbrSetIdx_ != -1) {
        float zero = 0.0f;
        SetShaderValue(pbrShader_, locUsePbrMaps_, &zero, SHADER_UNIFORM_FLOAT);
        lastPbrSetIdx_ = -1;
    }
}

void WorldAssetManager::SetDefaultRoughness(float rough) const {
    if (!pbrLoaded_ || locRoughness_ < 0) return;
    if (std::fabs(rough - lastRoughness_) > 1e-3f) {
        SetShaderValue(pbrShader_, locRoughness_, &rough, SHADER_UNIFORM_FLOAT);
        lastRoughness_ = rough;
    }
}

void WorldAssetManager::DrawInstance(const WorldModelInstance& inst, float lightMul, bool isNight) const {
    const Model* m = GetModel(inst.type);
    if (!m) return;

    if (pbrLoaded_) {
        if (locRoughness_ >= 0) {
            float rough = GetModelRoughness(inst.type);
            if (std::fabs(rough - lastRoughness_) > 1e-3f) {
                SetShaderValue(pbrShader_, locRoughness_, &rough, SHADER_UNIFORM_FLOAT);
                lastRoughness_ = rough;
            }
        }
        if (locUsePbrMaps_ >= 0) {
            float uvScale = 0.25f, blendW = 0.0f;
            int setIdx = GetModelPbrSetIndex(inst.type, uvScale, blendW);
            if (pbrQuality_ == 0) {
                setIdx = -1;
            } else if (pbrQuality_ == 1) {
                blendW *= 0.65f;
            }
            bool canBind = (setIdx >= 0 && setIdx < static_cast<int>(pbrSets_.size()) &&
                            pbrSets_[setIdx].loaded &&
                            pbrSets_[setIdx].albedo.id != 0 &&
                            pbrSets_[setIdx].normal.id != 0 &&
                            pbrSets_[setIdx].roughness.id != 0);
            int targetKey = canBind ? setIdx : -1;
            if (targetKey != lastPbrSetIdx_) {
                if (canBind) {
                    if (locAlbedoMap_ >= 0) SetShaderValueTexture(pbrShader_, locAlbedoMap_, pbrSets_[setIdx].albedo);
                    if (locNormalMap_ >= 0) SetShaderValueTexture(pbrShader_, locNormalMap_, pbrSets_[setIdx].normal);
                    if (locRoughnessMap_ >= 0) SetShaderValueTexture(pbrShader_, locRoughnessMap_, pbrSets_[setIdx].roughness);
                    float one = 1.0f;
                    SetShaderValue(pbrShader_, locUsePbrMaps_, &one, SHADER_UNIFORM_FLOAT);
                } else {
                    float zero = 0.0f;
                    SetShaderValue(pbrShader_, locUsePbrMaps_, &zero, SHADER_UNIFORM_FLOAT);
                }
                lastPbrSetIdx_ = targetKey;
                lastStateSwitches_++;
            }
            if (canBind) {
                if (locPbrUvScale_ >= 0) SetShaderValue(pbrShader_, locPbrUvScale_, &uvScale, SHADER_UNIFORM_FLOAT);
                if (locPbrBlend_ >= 0) SetShaderValue(pbrShader_, locPbrBlend_, &blendW, SHADER_UNIFORM_FLOAT);
            }
        }
    }

    Color variedTint = ApplyWorldVariation(inst.tint, inst.type, inst.pos, regionIdx_);
    Color tint = ScaleColor(variedTint, lightMul);
    if (isNight && inst.nightGlow) {
        // Subtle warm bounce on night-lit props/windows without blowing out facades
        const int boost = (inst.type == WorldModelType::StreetLamp) ? 48 : 22;
        tint = Color{
            static_cast<unsigned char>(std::min(255, static_cast<int>(tint.r) + boost)),
            static_cast<unsigned char>(std::min(255, static_cast<int>(tint.g) + (boost * 4) / 5)),
            static_cast<unsigned char>(std::min(255, static_cast<int>(tint.b) + (boost * 2) / 5)),
            tint.a
        };
    }
    float yVar = 1.0f;
    if (inst.type == WorldModelType::PanelHouse || inst.type == WorldModelType::PrivateHouse ||
        inst.type == WorldModelType::TreeOak || inst.type == WorldModelType::TreePine ||
        inst.type == WorldModelType::TreeBirch || inst.type == WorldModelType::TreePoplar) {
        int ix = static_cast<int>(std::floor(inst.pos.x * 0.25f));
        int iz = static_cast<int>(std::floor(inst.pos.z * 0.25f));
        uint32_t h = static_cast<uint32_t>(ix * 73856093 ^ iz * 19349663);
        float u = (static_cast<float>(h & 0xFF) / 255.0f) * 2.0f - 1.0f; // -1..+1
        float amp = (inst.type == WorldModelType::PanelHouse) ? 0.045f :
                    (inst.type == WorldModelType::PrivateHouse ? 0.06f : 0.075f);
        yVar = 1.0f + u * amp;
    }
    DrawModelEx(*m, inst.pos, {0.0f, 1.0f, 0.0f}, inst.yawDeg,
                {inst.scale, inst.scale * yVar, inst.scale}, tint);

    // Night illumination cone / light pool aligned with the rotated luminaire arm
    if (isNight && inst.type == WorldModelType::StreetLamp) {
        const float yawRad = inst.yawDeg * 0.0174532925f;
        const float armLen = 1.12f * inst.scale;
        const float lx = inst.pos.x + std::sin(yawRad) * armLen;
        const float lz = inst.pos.z + std::cos(yawRad) * armLen;
        Vector3 bulbPos = {lx, inst.pos.y + 6.50f * inst.scale, lz};
        DrawSphere(bulbPos, 0.36f * inst.scale, Color{255, 228, 156, 230});
        DrawCylinder({lx, inst.pos.y + 0.08f, lz},
                     6.0f * inst.scale, 0.35f * inst.scale, 0.06f, 12,
                     Color{255, 216, 132, 38});
    }
}

void WorldAssetManager::DrawBatch(std::vector<WorldModelInstance>& batch, float lightMul, bool isNight, bool sortByType) const {
    lastStateSwitches_ = 0;
    if (batch.empty()) return;
    if (sortByType && batch.size() > 1) {
        std::sort(batch.begin(), batch.end(), [](const WorldModelInstance& a, const WorldModelInstance& b) {
            return static_cast<uint8_t>(a.type) < static_cast<uint8_t>(b.type);
        });
    }
    for (const auto& inst : batch) {
        DrawInstance(inst, lightMul, isNight);
    }
}

} // namespace lf::world
