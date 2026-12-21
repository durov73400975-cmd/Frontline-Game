#pragma once

#include <string>
#include <vector>

#include "raylib.h"

namespace lf::world {

enum class WeatherType : int {
    Clear = 0,
    Overcast = 1,
    Fog = 2,
    Rain = 3,
    Snow = 4,
    Thunderstorm = 5
};

enum class TimeOfDay : int {
    Dawn = 0,
    Day = 1,
    Dusk = 2,
    Night = 3
};

struct WeatherParticle {
    Vector3 pos{};
    Vector3 vel{};
    float len = 0.6f;
};

struct CloudPuff {
    Vector3 pos{};
    Vector3 scale{};
    float speed = 4.0f;
};

class EnvironmentSystem {
public:
    EnvironmentSystem();

    void Update(float dt, Vector3 cameraPos);

    void SetRegionMood(const std::string& mapId);
    void SetWeather(WeatherType w);
    void CycleWeather();
    WeatherType GetWeather() const { return weather_; }
    const char* GetWeatherName() const;

    void SetTimeOfDay(TimeOfDay t);
    void CycleTimeOfDay();
    TimeOfDay GetTimeOfDay() const { return timeOfDay_; }
    const char* GetTimeName() const;

    void SetAutoCycle(bool enabled) { autoCycle_ = enabled; }
    bool IsAutoCycle() const { return autoCycle_; }

    Color GetSkyColor(Color baseMapSky) const;
    Color GetFogColor(Color baseMapFog) const;
    Color GetSunColor() const;
    float GetLightMultiplier() const;
    float GetFogDensityMultiplier() const;
    Vector3 GetSunDirection() const;
    Vector3 GetWindVector() const { return windVec_; }
    float GetWindStrength() const { return windStrength_; }
    float GetWetness() const { return wetness_; } // 0..1 puddles & damp asphalt
    float GetLightningFlash() const { return lightningFlash_; }
    bool HasActiveLightningBolt() const { return lightningFlash_ > 0.35f; }
    float GetLightningAzimuth() const { return lightningAzimuth_; }

    const std::vector<WeatherParticle>& GetParticles() const { return particles_; }
    const std::vector<CloudPuff>& GetClouds() const { return clouds_; }

private:
    void InitClouds();
    void RespawnParticle(WeatherParticle& p, Vector3 center);
    float TargetLightMultiplier() const;
    float TargetFogDensityMultiplier() const;
    Vector3 TargetSunDirection() const;

    WeatherType weather_ = WeatherType::Overcast;
    TimeOfDay timeOfDay_ = TimeOfDay::Day;
    bool autoCycle_ = true;
    float cycleTimer_ = 0.0f;
    float timePhase_ = 0.0f;

    Vector3 windVec_{3.2f, 0.0f, 1.4f};
    float windStrength_ = 0.45f;
    float wetness_ = 0.15f;

    // Smoothly interpolated atmospheric state (prevents jarring switches)
    float curLightMul_ = 0.90f;
    float curFogDensMul_ = 1.0f;
    Vector3 curSunDir_{420.0f, 290.0f, -520.0f};
    float regionFogBias_ = 1.0f;
    float regionWindBias_ = 1.0f;

    // Thunderstorm lightning flash state
    float lightningTimer_ = 8.0f;
    float lightningFlash_ = 0.0f;
    float lightningAzimuth_ = 0.7f;

    std::vector<WeatherParticle> particles_;
    std::vector<CloudPuff> clouds_;
};

} // namespace lf::world
