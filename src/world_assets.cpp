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
        case WorldModelType::Hospital:     return 0.76f;
        default:                           return 0.74f;
    }
}

// Subtle deterministic architectural / foliage tint variation to prevent repetitive stamping
Color ApplyWorldVariation(Color base, WorldModelType type, Vector3 pos) {
    if (!(base.r == 255 && base.g == 255 && base.b == 255)) return base;
    int ix = static_cast<int>(std::floor(pos.x * 0.5f));
    int iz = static_cast<int>(std::floor(pos.z * 0.5f));
    uint32_t h = static_cast<uint32_t>(ix * 374761393 + iz * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    float u = static_cast<float>((h >> 16) & 0xFF) / 255.0f; // 0..1

    switch (type) {
        case WorldModelType::PanelHouse: {
            static constexpr Color kPal[5] = {
                {248, 244, 236, 255},
                {234, 238, 242, 255},
                {246, 236, 224, 255},
                {232, 234, 226, 255},
                {240, 232, 228, 255}
            };
            return kPal[(h >> 8) % 5];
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
        case WorldModelType::TreePine: {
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
    if (locRoughness_ >= 0) SetShaderValue(pbrShader_, locRoughness_, &rough, SHADER_UNIFORM_FLOAT);
}

void WorldAssetManager::DrawInstance(const WorldModelInstance& inst, float lightMul, bool isNight) const {
    const Model* m = GetModel(inst.type);
    if (!m) return;

    if (pbrLoaded_ && locRoughness_ >= 0) {
        float rough = GetModelRoughness(inst.type);
        SetShaderValue(pbrShader_, locRoughness_, &rough, SHADER_UNIFORM_FLOAT);
    }

    Color variedTint = ApplyWorldVariation(inst.tint, inst.type, inst.pos);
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
        inst.type == WorldModelType::TreeOak || inst.type == WorldModelType::TreePine) {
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

} // namespace lf::world
