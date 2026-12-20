#pragma once

#include "raylib.h"

namespace lf::core {

class AudioSystem {
public:
    void Init(float masterVolume);
    void Shutdown();
    void SetVolume(float masterVolume);

    void PlayGunshot(float pitchScale = 1.0f);
    void PlayGunshotAt(Vector3 source, Vector3 listener, float pitchScale = 1.0f, bool echo = false);
    void PlayHit(bool headshot);
    void PlayReload();
    void PlayExplosion();
    void PlayExplosionAt(Vector3 source, Vector3 listener);
    void PlayEngineLoop(float rpmNorm, bool isHeavy, float volumeScale = 1.0f);
    void PlayDroneHum(float throttle);
    void PlayBeaconPing();

private:
    Sound MakeNoiseBurst(float durationSec, float cutoffAlpha, float gain, float decayPow);
    Sound MakeTone(float durationSec, float freqHz, float gain, float decayPow);
    float Attenuate(Vector3 source, Vector3 listener, float maxDist) const;

    bool ready_ = false;
    float masterVolume_ = 0.8f;
    Sound shotSound_{};
    Sound hitSound_{};
    Sound headshotSound_{};
    Sound reloadSound_{};
    Sound explosionSound_{};
    Sound engineLightSound_{};
    Sound engineHeavySound_{};
    Sound droneHumSound_{};
    Sound beaconSound_{};
    float engineTimer_ = 0.0f;
    float droneHumTimer_ = 0.0f;
};

} // namespace lf::core
