#pragma once

#include "raylib.h"

namespace lf::core {

class AudioSystem {
public:
    void Init(float masterVolume);
    void Shutdown();
    void SetVolume(float masterVolume);

    void PlayGunshot(float pitchScale = 1.0f);
    void PlayWeaponShot(int categoryIdx); // 0=AR, 1=SMG, 2=SG, 3=Sniper, 4=LMG, 5=Pistol, 6=Heavy
    void PlayGunshotAt(Vector3 source, Vector3 listener, float pitchScale = 1.0f, bool echo = false);
    void PlayHit(bool headshot);
    void PlayReload();
    void PlayExplosion();
    void PlayExplosionAt(Vector3 source, Vector3 listener);
    void PlayEngineLoop(float rpmNorm, int engineClass, float volumeScale = 1.0f); // 0=light, 1=mid, 2=heavy
    void PlayHorn();
    void PlayDroneHum(float throttle);
    void PlayBeaconPing();
    void PlayAmbient(float intensity);
    // Surface-specific footsteps: 0=Asphalt, 1=Dirt, 2=Grass, 3=Mud, 4=Water, 5=Rubble
    void PlayFootstep(int surfaceType, float intensity = 1.0f, float pitchScale = 1.0f);
    // v26 civilian vehicle audio cues
    void PlayTireScreech(float intensity, bool isWet);
    void PlaySuspensionThud(float intensity);
    void PlayDoorToggle(bool open);
    void PlayGearShift();
    // v27 menu ambient music & UI feedback sounds
    void PlayMenuAmbient(float volumeScale = 1.0f);
    void PlayUiHover();
    void PlayUiClick();
    void PlayUiBack();

private:
    Sound MakeNoiseBurst(float durationSec, float cutoffAlpha, float gain, float decayPow);
    Sound MakeTone(float durationSec, float freqHz, float gain, float decayPow);
    float Attenuate(Vector3 source, Vector3 listener, float maxDist) const;

    bool ready_ = false;
    float masterVolume_ = 0.8f;
    Sound shotSound_{};
    Sound shotSounds_[7]{};
    Sound hitSound_{};
    Sound headshotSound_{};
    Sound reloadSound_{};
    Sound explosionSound_{};
    Sound engineSounds_[3]{};
    Sound hornSound_{};
    Sound droneHumSound_{};
    Sound beaconSound_{};
    Sound ambientSound_{};
    Sound footstepSounds_[6]{};
    Sound tireScreechSound_{};
    Sound suspensionThudSound_{};
    Sound doorToggleSound_{};
    Sound gearShiftSound_{};
    Sound menuAmbientSound_{};
    Sound uiHoverSound_{};
    Sound uiClickSound_{};
    Sound uiBackSound_{};
    float menuAmbientTimer_ = 0.0f;
    float uiHoverTimer_ = 0.0f;
    float tireTimer_ = 0.0f;
    float suspTimer_ = 0.0f;
    float ambientTimer_ = 0.0f;
    float engineTimer_ = 0.0f;
    float droneHumTimer_ = 0.0f;
};

} // namespace lf::core
