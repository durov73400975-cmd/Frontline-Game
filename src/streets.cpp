#include "streets.hpp"
#include "overlap.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace lf::world {
namespace {

struct Strip { float x0, x1, z; bool left, right; };
constexpr float kStep = 2.0f;
std::vector<Strip> g_strips;
int g_built = -1;

void Build(const Terrain& t) {     // один раз на карту
    g_strips.clear();
    for (float z = -1200.0f; z < 1200.0f; z += kStep) {
        float start = 0.0f; bool in = false;
        for (float x = -1200.0f; x <= 1200.0f; x += 1.0f) {
            const bool road = x < 1200.0f && t.IsRoadAt(x, z + 1.0f) && !t.IsInWater(x, z + 1.0f);
            if (road && !in) { start = x; in = true; }
            const bool cut = in && road && x - start >= 6.0f;   // короткі шматки повторюють рельєф
            if (in && (!road || cut)) {
                g_strips.push_back({start, x, z, !t.IsRoadAt(start - 1.0f, z + 1.0f), !t.IsRoadAt(x + 1.0f, z + 1.0f)});
                start = x;
                in = road;
            }
        }
    }
}

Color Lit(int r, int g, int b, float l) {
    auto c = [l](int v) { return static_cast<unsigned char>(std::min(255.0f, v * l)); };
    return {c(r), c(g), c(b), 255};
}

void Flat(const Terrain& t, float x0, float z0, float x1, float z1, float lift, Color c) {
    auto p = [&](float x, float z) { return Vector3{x, t.GetHeightAt(x, z) + lift, z}; };
    const Vector3 a = p(x0, z0), b = p(x0, z1), d = p(x1, z1), e = p(x1, z0);
    DrawTriangle3D(a, b, d, c);
    DrawTriangle3D(a, d, e, c);
}

bool Clear(const Terrain& t, float x, float z) {
    if (t.IsRoadAt(x, z) || t.IsInWater(x, z)) return false;
    for (const auto& s : overlap::g_solid)
        if (x > s.x0 - 0.5f && x < s.x1 + 0.5f && z > s.z0 - 0.5f && z < s.z1 + 0.5f) return false;
    return true;
}

} // namespace

void DrawStreets(const Terrain& t, Vector3 cam, float reach, float light) {
    if (g_built != overlap::g_layout) { Build(t); g_built = overlap::g_layout; }
    auto far = [&](float x, float z) { return (x - cam.x) * (x - cam.x) + (z - cam.z) * (z - cam.z) > reach * reach; };

    for (const auto& s : g_strips) {
        if (far((s.x0 + s.x1) * 0.5f, s.z)) continue;
        Flat(t, s.x0, s.z, s.x1, s.z + kStep, 0.07f, Lit(58, 60, 66, light));
        if (s.left) Flat(t, s.x0, s.z, s.x0 + 0.35f, s.z + kStep, 0.09f, Lit(176, 174, 164, light));    // бордюр
        if (s.right) Flat(t, s.x1 - 0.35f, s.z, s.x1, s.z + kStep, 0.09f, Lit(176, 174, 164, light));
    }

    for (const auto& r : overlap::g_paths) {
        if (far((r.x0 + r.x1) * 0.5f, (r.z0 + r.z1) * 0.5f)) continue;
        const bool alongX = r.x1 - r.x0 > r.z1 - r.z0;
        const float len = alongX ? r.x1 - r.x0 : r.z1 - r.z0;
        for (float a = 0.0f; a < len; a += 2.0f) {
            const float b = std::min(len, a + 2.0f);
            if (alongX) Flat(t, r.x0 + a, r.z0, r.x0 + b, r.z1, 0.06f, Lit(112, 106, 98, light));
            else Flat(t, r.x0, r.z0 + a, r.x1, r.z0 + b, 0.06f, Lit(112, 106, 98, light));

            // паркан, лавка, смітник і ліхтар обабіч вулички
            const float x = alongX ? r.x0 + a : r.x0 - 0.5f, z = alongX ? r.z0 - 0.5f : r.z0 + a;
            const int i = static_cast<int>(a / 2.0f);
            if (Clear(t, x, z)) {
                const float y = t.GetHeightAt(x, z);
                DrawCube({x, y + 0.45f, z}, 0.12f, 0.9f, 0.12f, Lit(104, 76, 50, light));
                DrawCube({x + (alongX ? 1.0f : 0.0f), y + 0.65f, z + (alongX ? 0.0f : 1.0f)},
                         alongX ? 2.0f : 0.06f, 0.12f, alongX ? 0.06f : 2.0f, Lit(128, 96, 64, light));
            }
            const float ox = alongX ? r.x0 + a : r.x1 + 0.8f, oz = alongX ? r.z1 + 0.8f : r.z0 + a;
            if (!Clear(t, ox, oz)) continue;
            const float y = t.GetHeightAt(ox, oz);
            if (i == 1) {            // лавка
                DrawCube({ox, y + 0.45f, oz}, alongX ? 1.6f : 0.5f, 0.1f, alongX ? 0.5f : 1.6f, Lit(140, 98, 58, light));
                DrawCube({ox, y + 0.22f, oz}, alongX ? 1.4f : 0.3f, 0.44f, alongX ? 0.3f : 1.4f, Lit(50, 52, 56, light));
            } else if (i == 2) {     // смітник
                DrawCylinder({ox, y, oz}, 0.3f, 0.25f, 0.8f, 8, Lit(54, 92, 68, light));
            } else if (i % 8 == 4) { // ліхтар
                DrawCylinder({ox, y, oz}, 0.07f, 0.1f, 4.2f, 6, Lit(60, 64, 70, light));
                DrawSphereEx({ox, y + 4.3f, oz}, 0.22f, 6, 6, Color{255, 226, 150, 255});
            }
        }
    }
}

} // namespace lf::world
