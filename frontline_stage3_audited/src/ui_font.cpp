#include "ui_font.hpp"

#include <vector>

namespace lf::ui {

namespace {
Font g_uiFont{};
bool g_hasUiFont = false;
} // namespace

void InitUiFont() {
    if (g_hasUiFont) return;

    // Build explicit Unicode codepoint table:
    // - ASCII (0x0020..0x007E)
    // - Latin-1 Supplement + Latin Extended-A (0x00A0..0x017F) -> PL/DE/FR/ES
    // - Full Cyrillic (0x0400..0x04FF) -> UK (ІіЇїЄєҐґ) & RU (А-Яа-яЁё)
    // - Common UI punctuation (—, –, •, °, №, «, »)
    std::vector<int> cps;
    cps.reserve(600);
    for (int cp = 0x0020; cp <= 0x007E; ++cp) cps.push_back(cp);
    for (int cp = 0x00A0; cp <= 0x017F; ++cp) cps.push_back(cp);
    for (int cp = 0x0400; cp <= 0x04FF; ++cp) cps.push_back(cp);
    const int extra[] = {0x2013, 0x2014, 0x2022, 0x2026, 0x2116, 0x00B0, 0x00AB, 0x00BB};
    for (int cp : extra) cps.push_back(cp);

    const char* candidates[] = {
        "fonts/ui_font.ttf",
        "assets/fonts/ui_font.ttf",
        "../assets/fonts/ui_font.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };

    for (const char* path : candidates) {
#if !defined(__ANDROID__)
        // On Android FileExists() cannot see files packed inside the APK,
        // so there we try to load directly (LoadFontEx reads APK assets).
        if (!FileExists(path)) continue;
#endif
        Font f = LoadFontEx(path, 96, cps.data(), static_cast<int>(cps.size()));
        if (f.texture.id != 0 && f.glyphCount > 120) {
            GenTextureMipmaps(&f.texture);
            SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
            g_uiFont = f;
            g_hasUiFont = true;
            break;
        }
    }
}

void UnloadUiFont() {
    if (g_hasUiFont) {
        UnloadFont(g_uiFont);
        g_uiFont = {};
        g_hasUiFont = false;
    }
}

bool HasUnicodeFont() {
    return g_hasUiFont;
}

Font GetUiFont() {
    return g_hasUiFont ? g_uiFont : GetFontDefault();
}

void DrawTextU(const char* text, int posX, int posY, int fontSize, Color color) {
    if (!text) return;
    if (g_hasUiFont) {
        float spacing = (fontSize >= 22) ? 1.0f : 0.6f;
        DrawTextEx(g_uiFont, text, Vector2{static_cast<float>(posX), static_cast<float>(posY)},
                   static_cast<float>(fontSize), spacing, color);
    } else {
        DrawText(text, posX, posY, fontSize, color);
    }
}

int MeasureTextU(const char* text, int fontSize) {
    if (!text) return 0;
    if (g_hasUiFont) {
        float spacing = (fontSize >= 22) ? 1.0f : 0.6f;
        return static_cast<int>(MeasureTextEx(g_uiFont, text, static_cast<float>(fontSize), spacing).x);
    }
    return MeasureText(text, fontSize);
}

} // namespace lf::ui
