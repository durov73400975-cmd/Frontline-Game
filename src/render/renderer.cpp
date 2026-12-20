#include "render/renderer.hpp"

#include <cmath>

namespace lf::render {

void Renderer::DrawWorld(const lf::world::Terrain& terrain, const lf::gameplay::Player& player, float /*elapsed*/) {
    BeginMode3D(player.GetCamera());

    // Рельєф карти 'village'
    if (terrain.HasGraphics()) {
        DrawModel(terrain.GetModel(), {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
    }

    // Вода в озерах
    float waterY = terrain.GetWaterLevel();
    for (const auto& lake : terrain.GetLakes()) {
        float lr = (lake.radiusX + lake.radiusZ) * 0.54f;
        DrawCylinder({lake.x, waterY - 0.1f, lake.z}, lr, lr, 0.2f, 28, Color{48, 108, 142, 195});
    }

    // Статичні об'єкти: будинки, укриття, ящики, дерева
    for (const auto& box : terrain.GetBoxes()) {
        DrawCube(box.center, box.size.x, box.size.y, box.size.z, box.color);
        if (!box.isRoof) {
            DrawCubeWires(box.center, box.size.x + 0.02f, box.size.y + 0.02f, box.size.z + 0.02f, Color{40, 40, 38, 120});
        }
    }

    // Модель гравця у режимі 3-ї особи (клавіша V)
    if (player.IsThirdPerson()) {
        Vector3 p = player.GetPosition();
        float bodyH = 1.68f;
        if (player.GetStance() == lf::gameplay::Stance::Crouching) bodyH = 1.08f;
        else if (player.GetStance() == lf::gameplay::Stance::Prone) bodyH = 0.42f;

        DrawCube({p.x, p.y + bodyH * 0.5f, p.z}, 0.65f, bodyH, 0.45f, Color{72, 92, 62, 255});
        DrawCube({p.x, p.y + bodyH + 0.18f, p.z}, 0.36f, 0.36f, 0.36f, Color{198, 162, 130, 255});
    }

    EndMode3D();
}

} // namespace lf::render
