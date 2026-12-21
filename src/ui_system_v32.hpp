#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "raylib.h"

namespace lf::ui {

enum class ToastKind : uint8_t {
    Info = 0,
    ItemReceived,
    Purchase,
    Achievement,
    Success,
    Error
};

struct UiToast {
    std::string title;
    std::string message;
    ToastKind kind = ToastKind::Info;
    float elapsed = 0.0f;
    float duration = 3.2f;
};

struct UiPalette {
    static constexpr Color BgPanel     {10, 16, 24, 244};
    static constexpr Color BgCard      {16, 24, 34, 238};
    static constexpr Color BgGlass     {12, 20, 30, 212};
    static constexpr Color BtnBase     {26, 36, 46, 240};
    static constexpr Color BtnHover    {40, 56, 70, 252};
    static constexpr Color Gold        {245, 198, 86, 255};
    static constexpr Color GoldDim     {168, 132, 54, 210};
    static constexpr Color Cyan        {88, 198, 232, 255};
    static constexpr Color Green       {86, 214, 128, 255};
    static constexpr Color Amber       {240, 164, 62, 255};
    static constexpr Color Red         {232, 90, 84, 255};
    static constexpr Color TextPrimary {245, 247, 250, 255};
    static constexpr Color TextMuted   {154, 168, 178, 230};
};

class UiSystemV32 {
public:
    static UiSystemV32& Instance();

    void Update(float dt);

    // Animated toast notifications (max 4 visible, zero overlap)
    void PushToast(const std::string& title, const std::string& message,
                   ToastKind kind = ToastKind::Info, float durationSec = 3.2f);
    void DrawToasts(int screenW, int screenH, float uiScale) const;

    // 3D Loading Screen with animated radar/grid background
    void TriggerLoading(const std::string& title, const std::string& subtitle, float durationSec = 0.85f);
    bool IsLoading() const { return loadingActive_; }
    void DrawLoadingOverlay(int screenW, int screenH, float elapsedSec) const;

    // Audio event bridge for consistent UI/toast sounds
    bool ConsumeSoundCue(int& outKind); // 0=click, 1=back, 2=chime, 3=error

    // Shared easing & responsive layout helpers
    static float EaseOutCubic(float t);
    static float EaseOutQuad(float t);
    static float ComputeResponsiveScale(int screenW, int screenH, float userScale);
    static void SetActiveMouseScale(float scale);
    static float GetActiveMouseScale();
    static Vector2 GetMousePos();
    static bool DrawAdaptiveButton(Rectangle rect, const char* text, Color baseCol,
                                   Color hoverCol, Color accentCol, int fontSize,
                                   bool active = false);

private:
    UiSystemV32() = default;

    std::vector<UiToast> toasts_;
    bool loadingActive_ = false;
    float loadingTimer_ = 0.0f;
    float loadingDuration_ = 0.85f;
    std::string loadingTitle_ = "FRONTLINE";
    std::string loadingSubtitle_ = "Завантаження локації...";
    int pendingSoundCue_ = -1;
};

} // namespace lf::ui
