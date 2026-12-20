#pragma once

#include "raylib.h"

namespace lf::core {

// Процедурний синтез звуків без зовнішніх .wav файлів (PC + Android)
class AudioSystem {
public:
    void Init(float masterVolume);
    void Shutdown();
    void SetVolume(float volume);

    void PlayGunshot(float pitch = 1.0f);
    void PlayExplosion();
    void PlayHit(bool headshot);
    void PlayReload();

private:
    Sound MakeNoiseBurst(float durationSec, float decayRate, float lowpass, float volume);
    Sound MakeTone(float freqStart, float freqEnd, float durationSec, float volume);

    bool initialized_ = false;
    Sound sfxGun_{};
    Sound sfxExplosion_{};
    Sound sfxHit_{};
    Sound sfxHeadshot_{};
    Sound sfxReload_{};
};

} // namespace lf::core
