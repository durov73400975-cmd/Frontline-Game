#pragma once

#include "raylib.h"

namespace lf::ui {

void InitUiFont();
void UnloadUiFont();
bool HasUnicodeFont();
Font GetUiFont();

// Drop-in replacements for DrawText / MeasureText with FULL Cyrillic (UK/RU) support
void DrawTextU(const char* text, int posX, int posY, int fontSize, Color color);
int MeasureTextU(const char* text, int fontSize);

} // namespace lf::ui
