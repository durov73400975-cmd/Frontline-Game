#include "ui_system_v32.hpp"
#include "ui_font.hpp"
#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <unordered_map>

namespace lf::ui {

namespace {

Color ToastAccent(ToastKind k) {
    switch (k) {
        case ToastKind::ItemReceived: return UiPalette::Cyan;
        case ToastKind::Purchase:     return UiPalette::Gold;
        case ToastKind::Achievement:  return UiPalette::Green;
        case ToastKind::Success:      return UiPalette::Green;
        case ToastKind::Error:        return UiPalette::Red;
        case ToastKind::Info:
        default:                      return UiPalette::Amber;
    }
}

const char* ToastBadge(ToastKind k) {
    switch (k) {
        case ToastKind::ItemReceived: return "ПРЕДМЕТ";
        case ToastKind::Purchase:     return "ПОКУПКА";
        case ToastKind::Achievement:  return "ДОСЯГНЕННЯ";
        case ToastKind::Success:      return "ГОТОВО";
        case ToastKind::Error:        return "ПОМИЛКА";
        case ToastKind::Info:
        default:                      return "ІНФО";
    }
}

} // namespace

UiSystemV32& UiSystemV32::Instance() {
    static UiSystemV32 s;
    return s;
}

float UiSystemV32::EaseOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}

float UiSystemV32::EaseOutQuad(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t);
}

namespace { float g_activeMouseScale = 1.0f; }

void UiSystemV32::SetActiveMouseScale(float scale) {
    g_activeMouseScale = (scale > 0.05f) ? scale : 1.0f;
}

float UiSystemV32::GetActiveMouseScale() {
    return g_activeMouseScale;
}

Vector2 UiSystemV32::GetMousePos() {
    Vector2 raw = GetMousePosition();
    return { raw.x / g_activeMouseScale, raw.y / g_activeMouseScale };
}

float UiSystemV32::ComputeResponsiveScale(int screenW, int screenH, float userScale) {
    float base = std::min(static_cast<float>(screenH) / 720.0f,
                          static_cast<float>(screenW) / 1100.0f);
#if defined(PLATFORM_ANDROID)
    base *= 1.06f; // Slightly larger tap targets on mobile screens
#endif
    return std::clamp(base * userScale, 0.55f, 1.55f);
}

void UiSystemV32::Update(float dt) {
    dt = std::min(0.05f, std::max(0.0f, dt));
    for (auto it = toasts_.begin(); it != toasts_.end();) {
        it->elapsed += dt;
        if (it->elapsed >= it->duration) {
            it = toasts_.erase(it);
        } else {
            ++it;
        }
    }
    if (loadingActive_) {
        loadingTimer_ += dt;
        if (loadingTimer_ >= loadingDuration_) {
            loadingActive_ = false;
            loadingTimer_ = 0.0f;
        }
    }
}

void UiSystemV32::PushToast(const std::string& title, const std::string& message,
                            ToastKind kind, float durationSec) {
    UiToast t;
    t.title = title;
    t.message = message;
    t.kind = kind;
    t.elapsed = 0.0f;
    t.duration = std::max(1.4f, durationSec);
    toasts_.insert(toasts_.begin(), std::move(t));
    if (toasts_.size() > 4) toasts_.resize(4);

    if (kind == ToastKind::Error) pendingSoundCue_ = 3;
    else if (kind == ToastKind::Achievement || kind == ToastKind::Purchase) pendingSoundCue_ = 2;
    else pendingSoundCue_ = 0;
}

bool UiSystemV32::ConsumeSoundCue(int& outKind) {
    if (pendingSoundCue_ < 0) return false;
    outKind = pendingSoundCue_;
    pendingSoundCue_ = -1;
    return true;
}

void UiSystemV32::TriggerLoading(const std::string& title, const std::string& subtitle, float durationSec) {
    loadingActive_ = true;
    loadingTimer_ = 0.0f;
    loadingDuration_ = std::max(0.35f, durationSec);
    loadingTitle_ = title;
    loadingSubtitle_ = subtitle;
}

void UiSystemV32::DrawToasts(int screenW, int screenH, float uiScale) const {
    if (toasts_.empty()) return;
    (void)screenH;
    const float sc = std::clamp(uiScale, 0.7f, 1.4f);
    const float toastW = std::min(static_cast<float>(screenW) - 24.0f, 340.0f * sc);
    const float toastH = 62.0f * sc;
    float y = 20.0f * sc;

    for (size_t i = 0; i < toasts_.size(); ++i) {
        const auto& t = toasts_[i];
        float inNorm = std::min(1.0f, t.elapsed / 0.24f);
        float outNorm = (t.duration - t.elapsed < 0.35f) ? std::max(0.0f, (t.duration - t.elapsed) / 0.35f) : 1.0f;
        float alpha = EaseOutCubic(inNorm) * outNorm;
        float slideX = (1.0f - EaseOutCubic(inNorm)) * (toastW + 24.0f);
        float x = static_cast<float>(screenW) - toastW - 18.0f * sc + slideX;

        Color acc = ToastAccent(t.kind);
        Rectangle r{x, y, toastW, toastH};
        DrawRectangleRounded(r, 0.14f, 8, Fade(UiPalette::BgPanel, 0.94f * alpha));
        DrawRectangleRoundedLinesEx(r, 0.14f, 8, 1.5f, Fade(acc, 0.85f * alpha));
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + 8), static_cast<int>(4 * sc),
                      static_cast<int>(toastH - 16), Fade(acc, alpha));

        int fBadge = static_cast<int>(10 * sc);
        int fTitle = static_cast<int>(14 * sc);
        int fMsg = static_cast<int>(12 * sc);
        lf::ui::DrawTextU(ToastBadge(t.kind), static_cast<int>(x + 14 * sc), static_cast<int>(y + 6 * sc),
                          std::max(9, fBadge), Fade(acc, alpha));
        lf::ui::DrawTextU(t.title.c_str(), static_cast<int>(x + 14 * sc), static_cast<int>(y + 21 * sc),
                          std::max(11, fTitle), Fade(UiPalette::TextPrimary, alpha));
        lf::ui::DrawTextU(t.message.c_str(), static_cast<int>(x + 14 * sc), static_cast<int>(y + 40 * sc),
                          std::max(10, fMsg), Fade(UiPalette::TextMuted, alpha));

        // Lifetime progress bar
        float rem = std::clamp(1.0f - t.elapsed / t.duration, 0.0f, 1.0f);
        DrawRectangle(static_cast<int>(x + 6 * sc), static_cast<int>(y + toastH - 3),
                      static_cast<int>((toastW - 12 * sc) * rem), 2, Fade(acc, 0.8f * alpha));

        y += toastH + 10.0f * sc;
    }
}

void UiSystemV32::DrawLoadingOverlay(int screenW, int screenH, float elapsedSec) const {
    if (!loadingActive_) return;
    float p = std::clamp(loadingTimer_ / loadingDuration_, 0.0f, 1.0f);
    float fade = (p < 0.18f) ? (p / 0.18f) : ((p > 0.82f) ? ((1.0f - p) / 0.18f) : 1.0f);

    DrawRectangle(0, 0, screenW, screenH, Fade(Color{6, 10, 16, 255}, 0.94f * fade));

    // Lightweight 3D tactical grid & rotating beacon ring background
    Camera3D cam{};
    float ang = elapsedSec * 0.65f;
    cam.position = {std::cos(ang) * 9.5f, 4.6f, std::sin(ang) * 9.5f};
    cam.target = {0.0f, 0.0f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 48.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    BeginMode3D(cam);
    DrawGrid(16, 1.2f);
    DrawCylinderWires({0, 0.0f, 0}, 2.4f, 2.4f, 0.15f, 24, Fade(UiPalette::Cyan, 0.45f * fade));
    DrawCylinderWires({0, 0.0f, 0}, 4.2f, 4.2f, 0.08f, 32, Fade(UiPalette::Gold, 0.35f * fade));
    DrawSphere({std::cos(ang * 2.0f) * 2.4f, 0.25f, std::sin(ang * 2.0f) * 2.4f}, 0.16f, Fade(UiPalette::Gold, fade));
    EndMode3D();
    rlEnableDepthTest();

    // Center title & animated loading bar
    const int tw = lf::ui::MeasureTextU(loadingTitle_.c_str(), 44);
    lf::ui::DrawTextU(loadingTitle_.c_str(), (screenW - tw) / 2, screenH / 2 - 66, 44, Fade(UiPalette::Gold, fade));
    const int sw = lf::ui::MeasureTextU(loadingSubtitle_.c_str(), 18);
    lf::ui::DrawTextU(loadingSubtitle_.c_str(), (screenW - sw) / 2, screenH / 2 - 12, 18, Fade(UiPalette::TextPrimary, fade));

    const float barW = std::min(460.0f, screenW * 0.62f);
    const float barX = (screenW - barW) * 0.5f;
    const float barY = screenH * 0.5f + 34.0f;
    DrawRectangleRounded({barX, barY, barW, 10.0f}, 0.5f, 6, Fade(UiPalette::BgCard, fade));
    DrawRectangleRounded({barX, barY, std::max(8.0f, barW * EaseOutCubic(p)), 10.0f}, 0.5f, 6, Fade(UiPalette::Cyan, fade));
    const char* pct = TextFormat("%.0f%%", p * 100.0f);
    lf::ui::DrawTextU(pct, (screenW - lf::ui::MeasureTextU(pct, 14)) / 2, static_cast<int>(barY + 18), 14, Fade(UiPalette::Gold, fade));
}

bool UiSystemV32::DrawAdaptiveButton(Rectangle rect, const char* text, Color baseCol,
                                     Color hoverCol, Color accentCol, int fontSize, bool active) {
    static std::unordered_map<uint64_t, float> sHover;
    if (sHover.size() > 256) sHover.clear();
    uint64_t key = (static_cast<uint64_t>(static_cast<int>(rect.x)) << 32) ^
                   (static_cast<uint64_t>(static_cast<int>(rect.y)) << 16) ^
                   static_cast<uint64_t>(std::hash<std::string_view>{}(text ? text : ""));
    bool hover = CheckCollisionPointRec(UiSystemV32::GetMousePos(), rect);
    bool pressed = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    float& t = sHover[key];
    float target = (hover || active) ? 1.0f : 0.0f;
    t += (target - t) * std::min(1.0f, GetFrameTime() * 14.0f);

    float pressScale = pressed ? 0.97f : 1.0f;
    float rw = rect.width * pressScale;
    float rh = rect.height * pressScale;
    Rectangle r{
        rect.x + (rect.width - rw) * 0.5f + t * 4.0f,
        rect.y + (rect.height - rh) * 0.5f,
        rw, rh
    };

    if (t > 0.02f) {
        DrawRectangleRounded({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 0.18f, 8, Fade(accentCol, 0.22f * t));
    }
    DrawRectangleRounded(r, 0.15f, 8, ColorLerp(baseCol, hoverCol, t));
    DrawRectangleRoundedLinesEx(r, 0.15f, 8, active ? 2.0f : 1.4f, ColorLerp(Fade(accentCol, 0.45f), accentCol, t));
    DrawRectangle(static_cast<int>(r.x + 5), static_cast<int>(r.y + r.height * 0.22f),
                  static_cast<int>(3 + 2 * t), static_cast<int>(r.height * 0.56f), accentCol);

    int size = fontSize;
    while (size > 10 && lf::ui::MeasureTextU(text, size) > r.width - 24) --size;
    int tx = static_cast<int>(r.x + (r.width - lf::ui::MeasureTextU(text, size)) * 0.5f);
    int ty = static_cast<int>(r.y + (r.height - size) * 0.5f);
    lf::ui::DrawTextU(text, tx, ty, size, UiPalette::TextPrimary);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

} // namespace lf::ui
