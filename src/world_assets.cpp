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
        case WorldModelType::Hospital:     return "assets/models/world/buildings/hospital.glb";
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
        case WorldModelType::Hospital:     return "Hospital";
        default:                           return "Unknown";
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
            for (size_t i = 0; i < static_cast<size_t>(WorldModelType::Count); ++i) {
                if (modelLoaded_[i] && models_[i].materials && models_[i].materialCount > 0) {
                    models_[i].materials[0].shader = pbrShader_;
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
            pbrSets_[i].albedo = LoadTexture(albPath.c_str());
            if (FileExists(nrmPath.c_str())) pbrSets_[i].normal = LoadTexture(nrmPath.c_str());
            if (FileExists(rghPath.c_str())) pbrSets_[i].roughness = LoadTexture(rghPath.c_str());
            pbrSets_[i].loaded = (pbrSets_[i].albedo.id != 0);
            if (pbrSets_[i].loaded) loadedTexSetCount_++;
        }
    }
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
    float rough = 0.78f;
    if (locSunDir_ >= 0) SetShaderValue(pbrShader_, locSunDir_, &sunDir, SHADER_UNIFORM_VEC3);
    if (locSunColor_ >= 0) SetShaderValue(pbrShader_, locSunColor_, sc, SHADER_UNIFORM_VEC3);
    if (locAmbient_ >= 0) SetShaderValue(pbrShader_, locAmbient_, ac, SHADER_UNIFORM_VEC3);
    if (locViewPos_ >= 0) SetShaderValue(pbrShader_, locViewPos_, &viewPos, SHADER_UNIFORM_VEC3);
    if (locFogColor_ >= 0) SetShaderValue(pbrShader_, locFogColor_, fc, SHADER_UNIFORM_VEC3);
    if (locFogDensity_ >= 0) SetShaderValue(pbrShader_, locFogDensity_, &fogDensity, SHADER_UNIFORM_FLOAT);
    if (locWetness_ >= 0) SetShaderValue(pbrShader_, locWetness_, &wetness, SHADER_UNIFORM_FLOAT);
    if (locRoughness_ >= 0) SetShaderValue(pbrShader_, locRoughness_, &rough, SHADER_UNIFORM_FLOAT);
}

void WorldAssetManager::DrawInstance(const WorldModelInstance& inst, float lightMul, bool isNight) const {
    const Model* m = GetModel(inst.type);
    if (!m) return;

    Color tint = ScaleColor(inst.tint, lightMul);
    if (isNight && inst.nightGlow) {
        // Warm glow tint on night-lit structures (streetlamps / shops / buses)
        tint = Color{
            static_cast<unsigned char>(std::min(255, static_cast<int>(tint.r) + 60)),
            static_cast<unsigned char>(std::min(255, static_cast<int>(tint.g) + 48)),
            static_cast<unsigned char>(std::min(255, static_cast<int>(tint.b) + 22)),
            tint.a
        };
    }
    DrawModelEx(*m, inst.pos, {0.0f, 1.0f, 0.0f}, inst.yawDeg,
                {inst.scale, inst.scale, inst.scale}, tint);

    // Night illumination cone / light pool under street lamps
    if (isNight && inst.type == WorldModelType::StreetLamp) {
        Vector3 bulbPos = {inst.pos.x, inst.pos.y + 6.55f * inst.scale, inst.pos.z};
        DrawSphere(bulbPos, 0.42f * inst.scale, Color{255, 224, 148, 220});
        DrawCylinder({inst.pos.x, inst.pos.y + 0.08f, inst.pos.z},
                     5.8f * inst.scale, 0.35f * inst.scale, 0.06f, 10,
                     Color{255, 214, 128, 34});
    }
}

} // namespace lf::world
