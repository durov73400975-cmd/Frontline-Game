#pragma once
#include "raylib.h"

namespace lf::touch {

bool Enabled();                 // true на Android
void Update(bool playing);      // раз за кадр, до читання вводу
void Draw();                    // після HUD
Vector2 Look();                 // рух пальця по вільній зоні (частка висоти екрана)

bool KeyDown(int key);
bool KeyPressed(int key);
bool MouseDown(int button);
bool MousePressed(int button);

} // namespace lf::touch
