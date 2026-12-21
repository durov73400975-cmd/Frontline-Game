#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "profile.hpp"
#include "raylib.h"

namespace lf::appearance {

enum class PreviewAnim : uint8_t {
    Idle = 0,
    LookAround,
    Salute,
    ReadyStance,
    WalkCycle,
    Count
};

struct AppearanceLoadout {
    std::string presetName = "Комплект 1";
    int faceModel = 0;      // 0..4 distinct 3D facial geometry
    int hairStyle = 1;      // 0..5 distinct 3D hairstyle meshes
    int hairColor = 1;      // 0..5 safe natural colors
    int skinTone = 1;       // 0..4 safe skin tone palette
    int eyeColor = 0;       // 0..3
    int facialHair = 0;     // 0=None, 1=Stubble, 2=Short Beard, 3=Mustache
    float heightScale = 1.0f; // 0.94..1.06

    // Mix-and-match clothing & gear indices
    int topClothing = 0;    // 0..7 (Civilian hoodie, denim, leather, parka, flannel, t-shirt, tactical jacket, medic coat)
    int bottomClothing = 0; // 0..4 (Jeans, cargo, chinos, pixel pants, winter pants)
    int headgear = 0;       // 0..5 (None, Cap, Beanie, Boonie, FAST Helmet, MICH-2000)
    int eyewear = 0;        // 0..4 (None, Glasses, Aviators, Tac Goggles, Dual NVG)
    int gloves = 0;         // 0..3 (None, Leather, Tactical, Fingerless)
    int footwear = 0;       // 0..3 (Sneakers, Combat Boots, Desert Tan, Heavy Winter)
    int outfitKit = 0;      // 0..5 (Civilian, Olive Pixel, Urban Slate, Desert Tan, Night Ops, Medic/Rescue)
};

class CharacterEditorV31 {
public:
    static constexpr int kPresetCount = 4;

    CharacterEditorV31();

    void OnOpen();
    void Draw(int viewW, int viewH,
              lf::core::PlayerProfile& profile,
              bool& outRequestBack,
              bool& outProfileChanged);

    // Reusable 3D renderer for editor, profile preview, or lobby
    void RenderCharacter3D(const AppearanceLoadout& l, Vector3 origin, float yawDeg, float timeSec, PreviewAnim anim) const;
    void DrawMiniSummary(int x, int y, int w, int h) const;

    void ApplyPreset(int idx, lf::core::PlayerProfile& profile);
    void SaveCurrentToPreset(int idx, lf::core::PlayerProfile& profile);
    bool SaveToFile(const std::string& path = "frontline_v31_appearance.json") const;
    bool LoadFromFile(const std::string& path = "frontline_v31_appearance.json");

    AppearanceLoadout& Current() { return current_; }
    const AppearanceLoadout& Current() const { return current_; }
    int GetActivePresetIndex() const { return activePresetIdx_; }

    static const char* GetFaceName(int idx);
    static const char* GetHairStyleName(int idx);
    static const char* GetHairColorName(int idx);
    static const char* GetSkinToneName(int idx);
    static const char* GetTopName(int idx);
    static const char* GetBottomName(int idx);
    static const char* GetHeadgearName(int idx);
    static const char* GetEyewearName(int idx);
    static const char* GetGlovesName(int idx);
    static const char* GetFootwearName(int idx);
    static const char* GetOutfitKitName(int idx);
    static const char* GetAnimName(PreviewAnim a);

private:
    void SyncToProfile(lf::core::PlayerProfile& profile) const;
    void ApplyKitPreset(int kitIdx);

    AppearanceLoadout current_{};
    std::array<AppearanceLoadout, kPresetCount> presets_{};
    int activePresetIdx_ = 0;

    int activeTab_ = 0; // 0=Обличчя/Волосся, 1=Цивільний одяг, 2=Форма/Споряд., 3=Аксес./Комплекти
    PreviewAnim anim_ = PreviewAnim::Idle;
    float camYaw_ = 16.0f;
    float camPitch_ = 10.0f;
    float camZoom_ = 3.65f;
    bool dragging_ = false;
    Vector2 lastMouse_{};

    float openAnim_ = 1.0f;
    float tabAnim_ = 1.0f;
    std::string notice_;
};

} // namespace lf::appearance
