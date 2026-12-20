#include "core/audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace lf::core {

namespace {
constexpr int kSampleRate = 22050;
constexpr float kPi = 3.14159265f;

float RandNoise() {
    return (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
}
} // namespace

Sound AudioSystem::MakeNoiseBurst(float durationSec, float decayRate, float lowpass, float volume) {
    unsigned int frames = static_cast<unsigned int>(durationSec * kSampleRate);
    Wave w{};
    w.frameCount = frames;
    w.sampleRate = kSampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    auto* data = static_cast<int16_t*>(MemAlloc(frames * sizeof(int16_t)));

    float filt = 0.0f;
    for (unsigned int i = 0; i < frames; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        float env = std::exp(-t * decayRate);
        float n = RandNoise();
        filt = filt + (n - filt) * lowpass;
        float sample = std::clamp(filt * env * volume, -1.0f, 1.0f);
        data[i] = static_cast<int16_t>(sample * 32000.0f);
    }

    w.data = data;
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

Sound AudioSystem::MakeTone(float freqStart, float freqEnd, float durationSec, float volume) {
    unsigned int frames = static_cast<unsigned int>(durationSec * kSampleRate);
    Wave w{};
    w.frameCount = frames;
    w.sampleRate = kSampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    auto* data = static_cast<int16_t*>(MemAlloc(frames * sizeof(int16_t)));

    float phase = 0.0f;
    for (unsigned int i = 0; i < frames; ++i) {
        float u = static_cast<float>(i) / static_cast<float>(frames);
        float freq = freqStart + (freqEnd - freqStart) * u;
        phase += 2.0f * kPi * freq / static_cast<float>(kSampleRate);
        float env = 1.0f - u;
        float sample = std::clamp(std::sin(phase) * env * volume, -1.0f, 1.0f);
        data[i] = static_cast<int16_t>(sample * 32000.0f);
    }

    w.data = data;
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

void AudioSystem::Init(float masterVolume) {
    if (initialized_) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;

    sfxGun_ = MakeNoiseBurst(0.18f, 22.0f, 0.55f, 0.65f);
    sfxExplosion_ = MakeNoiseBurst(0.75f, 4.5f, 0.16f, 0.92f);
    sfxHit_ = MakeTone(920.0f, 640.0f, 0.055f, 0.35f);
    sfxHeadshot_ = MakeTone(1480.0f, 1980.0f, 0.095f, 0.45f);
    sfxReload_ = MakeTone(420.0f, 280.0f, 0.075f, 0.30f);

    SetVolume(masterVolume);
    initialized_ = true;
}

void AudioSystem::Shutdown() {
    if (!initialized_) return;
    UnloadSound(sfxGun_);
    UnloadSound(sfxExplosion_);
    UnloadSound(sfxHit_);
    UnloadSound(sfxHeadshot_);
    UnloadSound(sfxReload_);
    CloseAudioDevice();
    initialized_ = false;
}

void AudioSystem::SetVolume(float volume) {
    SetMasterVolume(std::clamp(volume, 0.0f, 1.0f));
}

void AudioSystem::PlayGunshot(float pitch) {
    if (!initialized_) return;
    SetSoundPitch(sfxGun_, pitch);
    PlaySound(sfxGun_);
}

void AudioSystem::PlayExplosion() {
    if (!initialized_) return;
    PlaySound(sfxExplosion_);
}

void AudioSystem::PlayHit(bool headshot) {
    if (!initialized_) return;
    PlaySound(headshot ? sfxHeadshot_ : sfxHit_);
}

void AudioSystem::PlayReload() {
    if (!initialized_) return;
    PlaySound(sfxReload_);
}

} // namespace lf::core
