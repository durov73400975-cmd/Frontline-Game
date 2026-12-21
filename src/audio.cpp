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
    // Distinct procedural gunshot profiles per weapon category
    shotSounds_[0] = MakeNoiseBurst(0.14f, 0.54f, 0.92f, 2.2f); // AR: crisp crack
    shotSounds_[1] = MakeNoiseBurst(0.08f, 0.72f, 0.72f, 2.6f); // SMG: snappy high
    shotSounds_[2] = MakeNoiseBurst(0.28f, 0.24f, 1.00f, 1.5f); // SG: heavy boom
    shotSounds_[3] = MakeNoiseBurst(0.32f, 0.36f, 1.00f, 1.8f); // Sniper: deep thunder crack
    shotSounds_[4] = MakeNoiseBurst(0.18f, 0.42f, 0.95f, 1.9f); // LMG: punchy sustained
    shotSounds_[5] = MakeNoiseBurst(0.09f, 0.66f, 0.74f, 2.5f); // Pistol: sharp pop
    shotSounds_[6] = MakeNoiseBurst(0.45f, 0.16f, 1.00f, 1.4f); // Heavy/AT: low cannon roar

    hitSound_ = MakeTone(0.06f, 880.0f, 0.45f, 1.8f);
    headshotSound_ = MakeTone(0.10f, 1420.0f, 0.65f, 1.6f);
    reloadSound_ = MakeNoiseBurst(0.18f, 0.25f, 0.38f, 1.5f);
    explosionSound_ = MakeNoiseBurst(0.68f, 0.14f, 1.0f, 1.6f);

    // 3 distinct engine tones: light petrol, mid diesel (BTR/Truck), heavy tank diesel (T-72/BMP)
    engineSounds_[0] = MakeTone(0.20f, 92.0f, 0.24f, 0.25f);
    engineSounds_[1] = MakeTone(0.23f, 62.0f, 0.28f, 0.22f);
    engineSounds_[2] = MakeTone(0.28f, 40.0f, 0.34f, 0.18f);

    hornSound_ = MakeTone(0.32f, 410.0f, 0.38f, 0.35f);
    droneHumSound_ = MakeTone(0.16f, 215.0f, 0.16f, 0.5f);
    beaconSound_ = MakeTone(0.12f, 1180.0f, 0.35f, 1.4f);
    ambientSound_ = MakeNoiseBurst(1.10f, 0.05f, 0.14f, 0.2f);

    // Surface-specific procedural footsteps (0=Asphalt, 1=Dirt, 2=Grass, 3=Mud, 4=Water, 5=Rubble)
    footstepSounds_[0] = MakeNoiseBurst(0.065f, 0.62f, 0.42f, 3.2f); // Asphalt: crisp hard tap
    footstepSounds_[1] = MakeNoiseBurst(0.090f, 0.34f, 0.38f, 2.4f); // Dirt: earthy thud
    footstepSounds_[2] = MakeNoiseBurst(0.105f, 0.44f, 0.28f, 2.1f); // Grass: soft brush
    footstepSounds_[3] = MakeNoiseBurst(0.130f, 0.20f, 0.44f, 1.8f); // Mud: heavy squelch
    footstepSounds_[4] = MakeNoiseBurst(0.145f, 0.56f, 0.40f, 1.6f); // Water: splash
    footstepSounds_[5] = MakeNoiseBurst(0.095f, 0.52f, 0.46f, 2.6f); // Rubble: gravel crunch

    // v26 civilian vehicle cues
    tireScreechSound_    = MakeNoiseBurst(0.24f, 0.88f, 0.26f, 0.6f);
    suspensionThudSound_ = MakeNoiseBurst(0.14f, 0.14f, 0.44f, 2.6f);
    doorToggleSound_     = MakeNoiseBurst(0.11f, 0.28f, 0.36f, 2.8f);
    gearShiftSound_      = MakeTone(0.08f, 185.0f, 0.22f, 2.2f);

    // v27 menu ambient & UI cues
    menuAmbientSound_    = MakeTone(2.40f, 72.0f, 0.14f, 0.15f);
    uiHoverSound_        = MakeTone(0.032f, 680.0f, 0.09f, 3.0f);
    uiClickSound_        = MakeTone(0.055f, 520.0f, 0.18f, 2.5f);
    uiBackSound_         = MakeTone(0.065f, 340.0f, 0.16f, 2.4f);
}

void AudioSystem::Shutdown() {
    if (!ready_) return;
    UnloadSound(shotSound_);
    for (int i = 0; i < 7; ++i) UnloadSound(shotSounds_[i]);
    UnloadSound(hitSound_);
    UnloadSound(headshotSound_);
    UnloadSound(reloadSound_);
    UnloadSound(explosionSound_);
    for (int i = 0; i < 3; ++i) UnloadSound(engineSounds_[i]);
    UnloadSound(hornSound_);
    UnloadSound(droneHumSound_);
    UnloadSound(beaconSound_);
    UnloadSound(ambientSound_);
    for (int i = 0; i < 6; ++i) UnloadSound(footstepSounds_[i]);
    UnloadSound(tireScreechSound_);
    UnloadSound(suspensionThudSound_);
    UnloadSound(doorToggleSound_);
    UnloadSound(gearShiftSound_);
    UnloadSound(menuAmbientSound_);
    UnloadSound(uiHoverSound_);
    UnloadSound(uiClickSound_);
    UnloadSound(uiBackSound_);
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

void AudioSystem::PlayWeaponShot(int categoryIdx) {
    if (!ready_) return;
    int idx = std::clamp(categoryIdx, 0, 6);
    float jitter = 0.96f + (static_cast<float>(GetRandomValue(0, 8)) * 0.01f);
    SetSoundPitch(shotSounds_[idx], jitter);
    SetSoundVolume(shotSounds_[idx], 0.90f);
    PlaySound(shotSounds_[idx]);
}

void AudioSystem::PlayGunshotAt(Vector3 source, Vector3 listener, float pitchScale, bool echo) {
    if (!ready_) return;
    float vol = Attenuate(source, listener, 320.0f);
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

void AudioSystem::PlayEngineLoop(float rpmNorm, int engineClass, float volumeScale) {
    if (!ready_) return;
    engineTimer_ -= GetFrameTime();
    if (engineTimer_ <= 0.0f) {
        int cls = std::clamp(engineClass, 0, 2);
        float clampedRpm = std::clamp(rpmNorm, 0.0f, 1.0f);
        engineTimer_ = (cls == 2) ? 0.20f : (cls == 1 ? 0.17f : 0.14f);
        Sound& snd = engineSounds_[cls];
        SetSoundPitch(snd, 0.68f + clampedRpm * (cls == 2 ? 0.78f : (cls == 1 ? 0.96f : 1.24f)));
        SetSoundVolume(snd, std::clamp((0.20f + clampedRpm * 0.28f) * volumeScale, 0.0f, 0.62f));
        PlaySound(snd);
    }
}

void AudioSystem::PlayHorn() {
    if (!ready_) return;
    SetSoundPitch(hornSound_, 1.0f);
    SetSoundVolume(hornSound_, 0.55f);
    PlaySound(hornSound_);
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

void AudioSystem::PlayAmbient(float intensity) {
    if (!ready_) return;
    ambientTimer_ -= GetFrameTime();
    if (ambientTimer_ <= 0.0f) {
        ambientTimer_ = 0.95f;
        SetSoundPitch(ambientSound_, 0.65f + std::clamp(intensity, 0.0f, 1.0f) * 0.25f);
        SetSoundVolume(ambientSound_, std::clamp(0.10f + intensity * 0.14f, 0.0f, 0.28f));
        PlaySound(ambientSound_);
    }
}


void AudioSystem::PlayFootstep(int surfaceType, float intensity, float pitchScale) {
    if (!ready_) return;
    int idx = std::clamp(surfaceType, 0, 5);
    float jitter = 0.90f + (static_cast<float>(GetRandomValue(0, 20)) * 0.01f);
    SetSoundPitch(footstepSounds_[idx], std::clamp(pitchScale * jitter, 0.55f, 1.65f));
    SetSoundVolume(footstepSounds_[idx], std::clamp(0.45f * intensity, 0.05f, 0.90f));
    PlaySound(footstepSounds_[idx]);
}

void AudioSystem::PlayTireScreech(float intensity, bool isWet) {
    if (!ready_) return;
    tireTimer_ -= GetFrameTime();
    if (tireTimer_ <= 0.0f) {
        tireTimer_ = 0.20f;
        float k = std::clamp(intensity, 0.05f, 1.0f);
        SetSoundPitch(tireScreechSound_, isWet ? (0.76f + 0.18f * k) : (1.12f + 0.28f * k));
        SetSoundVolume(tireScreechSound_, k * (isWet ? 0.34f : 0.42f));
        PlaySound(tireScreechSound_);
    }
}

void AudioSystem::PlaySuspensionThud(float intensity) {
    if (!ready_) return;
    suspTimer_ -= GetFrameTime();
    if (suspTimer_ <= 0.0f) {
        suspTimer_ = 0.18f;
        float k = std::clamp(intensity, 0.05f, 1.0f);
        SetSoundPitch(suspensionThudSound_, 0.78f + 0.30f * k);
        SetSoundVolume(suspensionThudSound_, k * 0.52f);
        PlaySound(suspensionThudSound_);
    }
}

void AudioSystem::PlayDoorToggle(bool open) {
    if (!ready_) return;
    SetSoundPitch(doorToggleSound_, open ? 1.08f : 0.84f);
    SetSoundVolume(doorToggleSound_, 0.52f);
    PlaySound(doorToggleSound_);
}

void AudioSystem::PlayGearShift() {
    if (!ready_) return;
    SetSoundPitch(gearShiftSound_, 0.96f);
    SetSoundVolume(gearShiftSound_, 0.38f);
    PlaySound(gearShiftSound_);
}

void AudioSystem::PlayMenuAmbient(float volumeScale) {
    if (!ready_) return;
    float vol = std::clamp(volumeScale, 0.0f, 1.0f);
    if (vol < 0.01f) return;
    menuAmbientTimer_ -= GetFrameTime();
    if (menuAmbientTimer_ <= 0.0f) {
        menuAmbientTimer_ = 2.15f;
        // Subtle evolving chord pitch between A/G/F tactical pad tones
        static int step = 0;
        static constexpr float kPitches[] = {1.00f, 0.89f, 0.80f, 0.94f};
        SetSoundPitch(menuAmbientSound_, kPitches[step % 4]);
        SetSoundVolume(menuAmbientSound_, vol * 0.32f);
        PlaySound(menuAmbientSound_);
        step = (step + 1) % 4;
    }
}

void AudioSystem::PlayUiHover() {
    if (!ready_) return;
    uiHoverTimer_ -= GetFrameTime();
    if (uiHoverTimer_ <= 0.0f) {
        uiHoverTimer_ = 0.055f;
        SetSoundPitch(uiHoverSound_, 1.02f);
        SetSoundVolume(uiHoverSound_, 0.22f);
        PlaySound(uiHoverSound_);
    }
}

void AudioSystem::PlayUiClick() {
    if (!ready_) return;
    SetSoundPitch(uiClickSound_, 1.0f);
    SetSoundVolume(uiClickSound_, 0.36f);
    PlaySound(uiClickSound_);
}

void AudioSystem::PlayUiBack() {
    if (!ready_) return;
    SetSoundPitch(uiBackSound_, 0.95f);
    SetSoundVolume(uiBackSound_, 0.32f);
    PlaySound(uiBackSound_);
}

} // namespace lf::core
