#include "audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace lf::core {

namespace {
constexpr int kSampleRate = 22050;
}

float AudioSystem::Attenuate(Vector3 source, Vector3 listener, float maxDist) const {
    float dx = source.x - listener.x;
    float dy = source.y - listener.y;
    float dz = source.z - listener.z;
    float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float t = std::clamp(1.0f - (dist / std::max(1.0f, maxDist)), 0.0f, 1.0f);
    return t * t;
}

Sound AudioSystem::MakeNoiseBurst(float durationSec, float cutoffAlpha, float gain, float decayPow) {
    unsigned int frames = static_cast<unsigned int>(durationSec * kSampleRate);
    auto* data = static_cast<int16_t*>(MemAlloc(frames * sizeof(int16_t)));
    float prev = 0.0f;
    for (unsigned int i = 0; i < frames; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(frames);
        float white = (static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f;
        prev = prev + cutoffAlpha * (white - prev);
        float env = std::pow(1.0f - t, decayPow);
        float s = std::clamp(prev * env * gain, -1.0f, 1.0f);
        data[i] = static_cast<int16_t>(s * 32767.0f);
    }
    Wave w{frames, kSampleRate, 16, 1, data};
    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

Sound AudioSystem::MakeTone(float durationSec, float freqHz, float gain, float decayPow) {
    unsigned int frames = static_cast<unsigned int>(durationSec * kSampleRate);
    auto* data = static_cast<int16_t*>(MemAlloc(frames * sizeof(int16_t)));
    for (unsigned int i = 0; i < frames; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(frames);
        float wave = std::sin(2.0f * 3.14159265f * freqHz * (static_cast<float>(i) / kSampleRate));
        float env = std::pow(1.0f - t, decayPow);
        float s = std::clamp(wave * env * gain, -1.0f, 1.0f);
        data[i] = static_cast<int16_t>(s * 32767.0f);
    }
    Wave w{frames, kSampleRate, 16, 1, data};
    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

void AudioSystem::Init(float masterVolume) {
    masterVolume_ = std::clamp(masterVolume, 0.0f, 1.0f);
    InitAudioDevice();
    ready_ = IsAudioDeviceReady();
    if (!ready_) return;
    SetMasterVolume(masterVolume_);
    shotSound_ = MakeNoiseBurst(0.14f, 0.52f, 0.90f, 2.2f);
    hitSound_ = MakeTone(0.06f, 880.0f, 0.45f, 1.8f);
    headshotSound_ = MakeTone(0.10f, 1420.0f, 0.65f, 1.6f);
    reloadSound_ = MakeNoiseBurst(0.18f, 0.25f, 0.38f, 1.5f);
    explosionSound_ = MakeNoiseBurst(0.68f, 0.14f, 1.0f, 1.6f);
    engineLightSound_ = MakeTone(0.22f, 76.0f, 0.24f, 0.25f);
    engineHeavySound_ = MakeTone(0.26f, 44.0f, 0.32f, 0.20f);
    droneHumSound_ = MakeTone(0.16f, 215.0f, 0.16f, 0.5f);
    beaconSound_ = MakeTone(0.12f, 1180.0f, 0.35f, 1.4f);
}

void AudioSystem::Shutdown() {
    if (!ready_) return;
    UnloadSound(shotSound_);
    UnloadSound(hitSound_);
    UnloadSound(headshotSound_);
    UnloadSound(reloadSound_);
    UnloadSound(explosionSound_);
    UnloadSound(engineLightSound_);
    UnloadSound(engineHeavySound_);
    UnloadSound(droneHumSound_);
    UnloadSound(beaconSound_);
    CloseAudioDevice();
    ready_ = false;
}

void AudioSystem::SetVolume(float masterVolume) {
    masterVolume_ = std::clamp(masterVolume, 0.0f, 1.0f);
    if (ready_) SetMasterVolume(masterVolume_);
}

void AudioSystem::PlayGunshot(float pitchScale) {
    if (!ready_) return;
    SetSoundPitch(shotSound_, pitchScale);
    SetSoundVolume(shotSound_, 0.85f);
    PlaySound(shotSound_);
}

void AudioSystem::PlayGunshotAt(Vector3 source, Vector3 listener, float pitchScale, bool echo) {
    if (!ready_) return;
    float vol = Attenuate(source, listener, 280.0f);
    if (vol < 0.03f) return;
    SetSoundPitch(shotSound_, pitchScale * (0.86f + 0.14f * vol));
    SetSoundVolume(shotSound_, vol * (echo ? 0.65f : 0.85f));
    PlaySound(shotSound_);
}

void AudioSystem::PlayHit(bool headshot) {
    if (!ready_) return;
    PlaySound(headshot ? headshotSound_ : hitSound_);
}

void AudioSystem::PlayReload() {
    if (!ready_) return;
    PlaySound(reloadSound_);
}

void AudioSystem::PlayExplosion() {
    if (!ready_) return;
    SetSoundPitch(explosionSound_, 0.92f);
    SetSoundVolume(explosionSound_, 0.95f);
    PlaySound(explosionSound_);
}

void AudioSystem::PlayExplosionAt(Vector3 source, Vector3 listener) {
    if (!ready_) return;
    float vol = Attenuate(source, listener, 520.0f);
    if (vol < 0.02f) return;
    SetSoundPitch(explosionSound_, 0.62f + 0.34f * vol);
    SetSoundVolume(explosionSound_, vol * 0.98f);
    PlaySound(explosionSound_);
}

void AudioSystem::PlayEngineLoop(float rpmNorm, bool isHeavy, float volumeScale) {
    if (!ready_) return;
    engineTimer_ -= GetFrameTime();
    if (engineTimer_ <= 0.0f) {
        float clampedRpm = std::clamp(rpmNorm, 0.0f, 1.0f);
        engineTimer_ = isHeavy ? 0.19f : 0.15f;
        Sound& snd = isHeavy ? engineHeavySound_ : engineLightSound_;
        SetSoundPitch(snd, 0.68f + clampedRpm * (isHeavy ? 0.85f : 1.15f));
        SetSoundVolume(snd, std::clamp((0.20f + clampedRpm * 0.28f) * volumeScale, 0.0f, 0.6f));
        PlaySound(snd);
    }
}

void AudioSystem::PlayDroneHum(float throttle) {
    if (!ready_) return;
    droneHumTimer_ -= GetFrameTime();
    if (droneHumTimer_ <= 0.0f) {
        droneHumTimer_ = 0.13f;
        SetSoundPitch(droneHumSound_, 0.82f + std::clamp(throttle, 0.0f, 1.0f) * 0.88f);
        SetSoundVolume(droneHumSound_, 0.22f + std::clamp(throttle, 0.0f, 1.0f) * 0.10f);
        PlaySound(droneHumSound_);
    }
}

void AudioSystem::PlayBeaconPing() {
    if (!ready_) return;
    PlaySound(beaconSound_);
}

} // namespace lf::core
