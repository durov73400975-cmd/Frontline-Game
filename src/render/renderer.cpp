#include "render/renderer.hpp"

#include <cmath>

namespace lf::render {

void Renderer::DrawWorld(const lf::world::Terrain& /*terrain*/, const Camera3D& camera, float elapsed) {
    BeginMode3D(camera);

    // Земля (заглушка до перенесення villageHT на Етапі 1)
    DrawPlane({0.0f, 0.0f, 0.0f}, {120.0f, 120.0f}, Color{78, 92, 62, 255});
    DrawGrid(60, 2.0f);

    // Тестовий об'єкт (майбутній блокпост / будинок)
    float bob = 1.5f + std::sin(elapsed * 2.0f) * 0.25f;
    DrawCube({0.0f, bob, 0.0f}, 2.0f, 2.0f, 2.0f, Color{165, 130, 82, 255});
    DrawCubeWires({0.0f, bob, 0.0f}, 2.02f, 2.02f, 2.02f, DARKGRAY);

    // Орієнтири по сторонах світу
    DrawCube({12.0f, 1.0f, 0.0f}, 1.0f, 2.0f, 1.0f, RED);
    DrawCube({-12.0f, 1.0f, 0.0f}, 1.0f, 2.0f, 1.0f, BLUE);
    DrawCube({0.0f, 1.0f, -12.0f}, 1.0f, 2.0f, 1.0f, GREEN);

    EndMode3D();
}

} // namespace lf::render
