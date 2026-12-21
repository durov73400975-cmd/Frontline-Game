#include "environment.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace lf::world {

namespace {
float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
}

EnvironmentSystem::EnvironmentSystem() {
    InitClouds();
    particles_.resize(280);
    for (auto& p : particles_) RespawnParticle(p, {0, 0, 0});
}

void EnvironmentSystem::InitClouds() {
    clouds_.clear();
    // Layer 1: lower cumulus puffs (26 clouds)
    for (int i = 0; i < 26; ++i) {
        float x = (Rand01() - 0.5f) * 960.0f;
        float z = (Rand01() - 0.5f) * 960.0f;
        float y = 112.0f + Rand01() * 34.0f;
        float w = 52.0f + Rand01() * 78.0f;
        float d = 36.0f + Rand01() * 58.0f;
        clouds_.push_back({{x, y, z}, {w, 10.0f + Rand01() * 8.0f, d}, 2.8f + Rand01() * 3.8f});
    }
    // Layer 2: high drifting cirrus streaks (14 clouds)
    for (int i = 0; i < 14; ++i) {
        float x = (Rand01() - 0.5f) * 1100.0f;
        float z = (Rand01() - 0.5f) * 1100.0f;
        float y = 175.0f + Rand01() * 36.0f;
        float w = 85.0f + Rand01() * 95.0f;
        float d = 24.0f + Rand01() * 34.0f;
        clouds_.push_back({{x, y, z}, {w, 5.0f + Rand01() * 4.0f, d}, 4.5f + Rand01() * 4.2f});
    }
}

void EnvironmentSystem::RespawnParticle(WeatherParticle& p, Vector3 center) {
    float spread = 56.0f;
    p.pos = {
        center.x + (Rand01() - 0.5f) * spread * 2.0f,
        center.y + 12.0f + Rand01() * 24.0f,
        center.z + (Rand01() - 0.5f) * spread * 2.0f
    };
    if (weather_ == WeatherType::Rain) {
        p.vel = {windVec_.x * 1.6f, -29.0f - Rand01() * 7.0f, windVec_.z * 1.6f};
        p.len = 0.85f + Rand01() * 0.45f;
    } else {
        p.vel = {windVec_.x * 0.65f, -3.2f - Rand01() * 1.6f, windVec_.z * 0.65f};
        p.len = 0.14f + Rand01() * 0.08f;
    }
}

void EnvironmentSystem::SetWeather(WeatherType w) {
    weather_ = w;
}

void EnvironmentSystem::CycleWeather() {
    weather_ = static_cast<WeatherType>((static_cast<int>(weather_) + 1) % 5);
}

const char* EnvironmentSystem::GetWeatherName() const {
    switch (weather_) {
        case WeatherType::Clear:    return "CLEAR";
        case WeatherType::Overcast: return "OVERCAST";
        case WeatherType::Fog:      return "HEAVY FOG";
        case WeatherType::Rain:     return "RAIN";
        case WeatherType::Snow:     return "SNOW";
        default:                    return "OVERCAST";
    }
}

void EnvironmentSystem::SetTimeOfDay(TimeOfDay t) {
    timeOfDay_ = t;
}

void EnvironmentSystem::CycleTimeOfDay() {
    timeOfDay_ = static_cast<TimeOfDay>((static_cast<int>(timeOfDay_) + 1) % 4);
}

const char* EnvironmentSystem::GetTimeName() const {
    switch (timeOfDay_) {
        case TimeOfDay::Dawn:  return "DAWN";
        case TimeOfDay::Day:   return "DAY";
        case TimeOfDay::Dusk:  return "DUSK";
        case TimeOfDay::Night: return "NIGHT";
        default:               return "DAY";
    }
}

void EnvironmentSystem::Update(float dt, Vector3 cameraPos) {
    timePhase_ += dt;
    // Gently undulating wind gusts
    float gust = 0.5f + 0.5f * std::sin(timePhase_ * 0.22f);
    float baseWind = (weather_ == WeatherType::Rain || weather_ == WeatherType::Snow) ? 1.15f : 0.45f;
    windStrength_ = baseWind + gust * 0.55f;
    windVec_ = {
        std::cos(timePhase_ * 0.05f) * 3.8f * windStrength_,
        0.0f,
        std::sin(timePhase_ * 0.05f) * 2.2f * windStrength_
    };

    // Wetness smoothly rises during rain and dries slowly otherwise
    float targetWet = (weather_ == WeatherType::Rain) ? 1.0f : (weather_ == WeatherType::Fog ? 0.35f : 0.05f);
    wetness_ += (targetWet - wetness_) * std::min(1.0f, dt * 0.12f);

    // Subtle automatic weather/time progression during long matches
    if (autoCycle_) {
        cycleTimer_ += dt;
        if (cycleTimer_ > 150.0f) {
            cycleTimer_ = 0.0f;
            CycleWeather();
        }
    }

    // Move dynamic cloud layer with wind
    for (auto& c : clouds_) {
        c.pos.x += (windVec_.x + c.speed) * dt * 0.65f;
        c.pos.z += windVec_.z * dt * 0.65f;
        if (c.pos.x > 480.0f) c.pos.x = -480.0f;
        if (c.pos.z > 480.0f) c.pos.z = -480.0f;
    }

    // Update precipitation particles centered around camera
    if (weather_ == WeatherType::Rain || weather_ == WeatherType::Snow) {
        for (auto& p : particles_) {
            p.pos.x += p.vel.x * dt;
            p.pos.y += p.vel.y * dt;
            p.pos.z += p.vel.z * dt;
            if (p.pos.y < cameraPos.y - 6.0f ||
                std::fabs(p.pos.x - cameraPos.x) > 65.0f ||
                std::fabs(p.pos.z - cameraPos.z) > 65.0f) {
                RespawnParticle(p, cameraPos);
            }
        }
    }
}

Color EnvironmentSystem::GetSkyColor(Color baseMapSky) const {
    float k = GetLightMultiplier();
    Color tint = baseMapSky;
    if (timeOfDay_ == TimeOfDay::Dawn) {
        tint = Color{186, 146, 128, 255};
    } else if (timeOfDay_ == TimeOfDay::Dusk) {
        tint = Color{168, 112, 92, 255};
    } else if (timeOfDay_ == TimeOfDay::Night) {
        tint = Color{18, 24, 34, 255};
    } else if (weather_ == WeatherType::Rain) {
        tint = Color{84, 92, 102, 255};
    } else if (weather_ == WeatherType::Fog) {
        tint = Color{148, 154, 156, 255};
    } else if (weather_ == WeatherType::Snow) {
        tint = Color{166, 174, 182, 255};
    }
    return Color{
        static_cast<unsigned char>(std::clamp(tint.r * k, 12.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(tint.g * k, 16.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(tint.b * k, 22.0f, 255.0f)),
        255
    };
}

Color EnvironmentSystem::GetFogColor(Color baseMapFog) const {
    return GetSkyColor(baseMapFog);
}

Color EnvironmentSystem::GetSunColor() const {
    if (timeOfDay_ == TimeOfDay::Night) return Color{190, 206, 232, 255}; // moon
    if (timeOfDay_ == TimeOfDay::Dawn)  return Color{255, 198, 138, 255};
    if (timeOfDay_ == TimeOfDay::Dusk)  return Color{255, 152, 94, 255};
    return Color{250, 238, 206, 255};
}

float EnvironmentSystem::GetLightMultiplier() const {
    float tMul = 1.0f;
    if (timeOfDay_ == TimeOfDay::Dawn)  tMul = 0.78f;
    else if (timeOfDay_ == TimeOfDay::Dusk)  tMul = 0.66f;
    else if (timeOfDay_ == TimeOfDay::Night) tMul = 0.34f;

    float wMul = 1.0f;
    if (weather_ == WeatherType::Rain) wMul = 0.74f;
    else if (weather_ == WeatherType::Overcast) wMul = 0.90f;
    else if (weather_ == WeatherType::Fog) wMul = 0.85f;
    return tMul * wMul;
}

float EnvironmentSystem::GetFogDensityMultiplier() const {
    if (weather_ == WeatherType::Fog)  return 2.35f;
    if (weather_ == WeatherType::Rain) return 1.55f;
    if (weather_ == WeatherType::Snow) return 1.75f;
    if (timeOfDay_ == TimeOfDay::Night) return 1.45f;
    return 1.0f;
}

Vector3 EnvironmentSystem::GetSunDirection() const {
    if (timeOfDay_ == TimeOfDay::Dawn)  return {520.0f, 95.0f, -420.0f};
    if (timeOfDay_ == TimeOfDay::Dusk)  return {-520.0f, 88.0f, -420.0f};
    if (timeOfDay_ == TimeOfDay::Night) return {-280.0f, 340.0f, -380.0f};
    return {420.0f, 290.0f, -520.0f};
}

} // namespace lf::world
