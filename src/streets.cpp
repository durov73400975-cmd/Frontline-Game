#include "streets.hpp"
#include "rlgl.h"
#include "overlap.hpp"
#include "regions.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace lf::world {
namespace {

struct Strip { float x0, x1, z; bool left, right; };
constexpr float kStep = 2.0f;
std::vector<Strip> g_strips;
int g_built = -1;
std::string g_builtMap;

void Build(const Terrain& t) {     // один раз на карту (центр міста)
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

void DrawHighwaySegmentLocal(const Terrain& t, Vector3 cam, float reach,
                             float x1, float z1, float x2, float z2,
                             float halfWidth, float light) {
    float dx = x2 - x1;
    float dz = z2 - z1;
    float len = std::hypot(dx, dz);
    if (len < 1.0f) return;
    float ux = dx / len;
    float uz = dz / len;
    float px = -uz * halfWidth;
    float pz =  ux * halfWidth;

    // Project camera onto segment and only render local window within reach
    float proj = std::clamp((cam.x - x1) * ux + (cam.z - z1) * uz, 0.0f, len);
    float sStart = std::max(0.0f, proj - reach);
    float sEnd   = std::min(len,  proj + reach);
    constexpr float kSeg = 12.0f;
    sStart = std::floor(sStart / kSeg) * kSeg;

    const Color asphalt = Lit(56, 58, 64, light);
    const Color shoulder = Lit(156, 154, 144, light);
    const Color dash = Lit(222, 220, 206, light);

    for (float s = sStart; s < sEnd; s += kSeg) {
        float t0 = s;
        float t1 = std::min(sEnd, s + kSeg);
        float ax = x1 + ux * t0, az = z1 + uz * t0;
        float bx = x1 + ux * t1, bz = z1 + uz * t1;
        if (t.IsInWater((ax + bx) * 0.5f, (az + bz) * 0.5f)) continue;

        float ya = t.GetHeightAt(ax, az) + 0.15f;
        float yb = t.GetHeightAt(bx, bz) + 0.15f;
        Vector3 v0{ax + px, ya, az + pz};
        Vector3 v1{ax - px, ya, az - pz};
        Vector3 v2{bx - px, yb, bz - pz};
        Vector3 v3{bx + px, yb, bz + pz};
        DrawTriangle3D(v0, v1, v2, asphalt);
        DrawTriangle3D(v0, v2, v3, asphalt);

        // Edge lines / curb shoulders
        float ex = -uz * (halfWidth - 0.35f);
        float ez =  ux * (halfWidth - 0.35f);
        DrawLine3D({ax + ex, ya + 0.03f, az + ez}, {bx + ex, yb + 0.03f, bz + ez}, shoulder);
        DrawLine3D({ax - ex, ya + 0.03f, az - ez}, {bx - ex, yb + 0.03f, bz - ez}, shoulder);

        // Steel highway guardrails / crash barriers on outer shoulders (culled to 120 m)
        if (halfWidth >= 6.8f &&
            (ax - cam.x) * (ax - cam.x) + (az - cam.z) * (az - cam.z) < 120.0f * 120.0f) {
            float gx = -uz * (halfWidth + 0.75f);
            float gz =  ux * (halfWidth + 0.75f);
            Color railCol = Lit(172, 178, 184, light);
            Color postCol = Lit(108, 114, 120, light);
            for (float side : {-1.0f, 1.0f}) {
                DrawLine3D({ax + gx * side, ya + 0.56f, az + gz * side},
                           {bx + gx * side, yb + 0.56f, bz + gz * side}, railCol);
                DrawLine3D({ax + gx * side, ya + 0.38f, az + gz * side},
                           {bx + gx * side, yb + 0.38f, bz + gz * side}, railCol);
                DrawCylinder({ax + gx * side, ya - 0.08f, az + gz * side}, 0.06f, 0.06f, 0.72f, 5, postCol);
            }
        }

        // Dashed center line
        if (static_cast<int>(t0 / kSeg) % 2 == 0) {
            float m0 = t0 + 2.0f, m1 = std::min(t1 - 2.0f, t0 + 10.0f);
            if (m1 > m0) {
                float mx0 = x1 + ux * m0, mz0 = z1 + uz * m0;
                float mx1 = x1 + ux * m1, mz1 = z1 + uz * m1;
                DrawLine3D({mx0, t.GetHeightAt(mx0, mz0) + 0.11f, mz0},
                           {mx1, t.GetHeightAt(mx1, mz1) + 0.11f, mz1}, dash);
            }
        }
    }
}

bool Clear(const Terrain& t, float x, float z) {
    if (t.IsRoadAt(x, z) || t.IsInWater(x, z)) return false;
    for (const auto& s : overlap::g_solid)
        if (x > s.x0 - 0.5f && x < s.x1 + 0.5f && z > s.z0 - 0.5f && z < s.z1 + 0.5f) return false;
    return true;
}

} // namespace

void DrawStreets(const Terrain& t, Vector3 cam, float reach, float light) {
    if (g_built != overlap::g_layout || g_builtMap != t.GetMapId()) {
        Build(t);
        g_built = overlap::g_layout;
        g_builtMap = t.GetMapId();
    }
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    auto far = [&](float x, float z) { return (x - cam.x) * (x - cam.x) + (z - cam.z) * (z - cam.z) > reach * reach; };
    const Color asphalt = Lit(58, 60, 66, light);
    const Color curb = Lit(178, 176, 166, light);
    const Color mark = Lit(226, 224, 212, light);

    for (const auto& s : g_strips) {
        const float midX = (s.x0 + s.x1) * 0.5f;
        if (far(midX, s.z)) continue;
        Flat(t, s.x0, s.z, s.x1, s.z + kStep, 0.14f, asphalt);
        if (s.left) Flat(t, s.x0, s.z, s.x0 + 0.35f, s.z + kStep, 0.17f, curb);    // бордюр
        if (s.right) Flat(t, s.x1 - 0.35f, s.z, s.x1, s.z + kStep, 0.17f, curb);

        // Dashed center marking on north-south & east-west avenues near the player
        if ((midX - cam.x) * (midX - cam.x) + (s.z - cam.z) * (s.z - cam.z) < 90.0f * 90.0f) {
            if (std::fabs(midX) < 4.0f && static_cast<int>(std::floor(s.z * 0.25f)) % 2 == 0) {
                Flat(t, -0.14f, s.z + 0.2f, 0.14f, s.z + 1.8f, 0.18f, mark);
            }
            if (std::fabs(s.z + 1.0f) < 3.0f && static_cast<int>(std::floor(midX * 0.25f)) % 2 == 0) {
                Flat(t, s.x0 + 0.4f, -0.14f, s.x1 - 0.4f, 0.14f, 0.18f, mark);
            }
        }
    }

    // Deterministic asphalt tar-sealed patches & subtle tire wear tracks on central avenues
    for (int p = -6; p <= 6; ++p) {
        float px = static_cast<float>(p) * 18.0f + 4.0f;
        if (!far(px, 2.2f) && ((p * 7) & 1) == 0 && !t.IsInWater(px, 2.2f)) {
            Flat(t, px - 1.4f, 1.4f, px + 1.4f, 3.0f, 0.082f, Lit(42, 44, 48, light));
        }
        float pz = static_cast<float>(p) * 18.0f - 5.0f;
        if (!far(-2.0f, pz) && ((p * 5) & 1) == 0 && !t.IsInWater(-2.0f, pz)) {
            Flat(t, -2.9f, pz - 1.5f, -1.1f, pz + 1.5f, 0.082f, Lit(44, 46, 50, light));
        }
    }

    // Pedestrian crosswalk stripes at central intersection + live 3D traffic light gantries
    if (!far(0.0f, 0.0f)) {
        for (int k = -3; k <= 3; ++k) {
            float off = static_cast<float>(k) * 1.4f;
            Flat(t, off - 0.32f, 8.2f, off + 0.32f, 11.4f, 0.10f, mark);
            Flat(t, off - 0.32f, -11.4f, off + 0.32f, -8.2f, 0.10f, mark);
            Flat(t, 8.2f, off - 0.32f, 11.4f, off + 0.32f, 0.10f, mark);
            Flat(t, -11.4f, off - 0.32f, -8.2f, off + 0.32f, 0.10f, mark);
        }
        // Secondary crosswalks at nearby avenue crossings
        for (float ax : {-120.0f, 120.0f}) {
            if (!far(ax, 0.0f)) {
                for (int k = -2; k <= 2; ++k) {
                    float off = static_cast<float>(k) * 1.5f;
                    Flat(t, ax + off - 0.30f, -9.2f, ax + off + 0.30f, -6.4f, 0.10f, mark);
                    Flat(t, ax + off - 0.30f, 6.4f, ax + off + 0.30f, 9.2f, 0.10f, mark);
                }
            }
        }
        // Live cycling 3D traffic light gantries at the 4 corners of the central intersection
        const float cycle = static_cast<float>(std::fmod(GetTime(), 14.0));
        const bool nsGreen  = (cycle < 5.5f);
        const bool nsYellow = (cycle >= 5.5f && cycle < 7.0f);
        const bool ewGreen  = (cycle >= 7.0f && cycle < 12.5f);
        const bool ewYellow = (cycle >= 12.5f);
        const Color poleC = Lit(56, 62, 68, light);
        const Color headC = Lit(32, 34, 38, light);
        const Color dimR{75, 22, 22, 255}, dimY{78, 66, 20, 255}, dimG{20, 74, 32, 255};
        const Color onR{255, 58, 48, 255}, onY{255, 212, 46, 255}, onG{54, 240, 108, 255};
        struct Corner { float x, z, armDx, armDz; bool ns; };
        const Corner corners[4] = {
            { 10.6f,  10.6f, -3.2f,  0.0f, true},
            {-10.6f, -10.6f,  3.2f,  0.0f, true},
            {-10.6f,  10.6f,  0.0f, -3.2f, false},
            { 10.6f, -10.6f,  0.0f,  3.2f, false},
        };
        for (const auto& c : corners) {
            float cy = t.GetHeightAt(c.x, c.z);
            DrawCylinder({c.x, cy, c.z}, 0.11f, 0.14f, 5.4f, 6, poleC);
            Vector3 armEnd{c.x + c.armDx, cy + 5.15f, c.z + c.armDz};
            DrawLine3D({c.x, cy + 5.15f, c.z}, armEnd, poleC);
            DrawCube({armEnd.x, armEnd.y - 0.15f, armEnd.z}, 0.36f, 0.96f, 0.36f, headC);
            bool isG = c.ns ? nsGreen : ewGreen;
            bool isY = c.ns ? nsYellow : ewYellow;
            bool isR = !isG && !isY;
            DrawSphereEx({armEnd.x, armEnd.y + 0.16f, armEnd.z + 0.19f}, 0.10f, 4, 5, isR ? onR : dimR);
            DrawSphereEx({armEnd.x, armEnd.y - 0.14f, armEnd.z + 0.19f}, 0.10f, 4, 5, isY ? onY : dimY);
            DrawSphereEx({armEnd.x, armEnd.y - 0.44f, armEnd.z + 0.19f}, 0.10f, 4, 5, isG ? onG : dimG);
        }
    }

    // Dynamic camera-local radial highways + railway level crossings across all 3 regions
    const std::string& mapId = t.GetMapId();
    if (regions::IsRegionalMap(mapId)) {
        const float railZ = (mapId == "berdyansk") ? 86.0f : (mapId == "kharkiv" ? 36.0f : 96.0f);
        if (!far(0.0f, railZ)) {
            const float blink = (std::fmod(GetTime(), 1.1) < 0.55);
            const Color railSteel = Lit(124, 128, 134, light);
            const Color tieWood = Lit(82, 62, 46, light);
            const Color barRed = Lit(214, 48, 42, light);
            const Color barWht = Lit(236, 234, 228, light);
            for (float rx = -96.0f; rx <= 96.0f; rx += 12.0f) {
                float y0 = t.GetHeightAt(rx, railZ) + 0.11f;
                float y1 = t.GetHeightAt(rx + 12.0f, railZ) + 0.11f;
                DrawLine3D({rx, y0, railZ - 0.78f}, {rx + 12.0f, y1, railZ - 0.78f}, railSteel);
                DrawLine3D({rx, y0, railZ + 0.78f}, {rx + 12.0f, y1, railZ + 0.78f}, railSteel);
                for (float tx = rx; tx < rx + 12.0f; tx += 2.0f) {
                    Flat(t, tx - 0.14f, railZ - 1.15f, tx + 0.14f, railZ + 1.15f, 0.06f, tieWood);
                }
            }
            // Twin crossing gates & alternating flashing beacons straddling the main avenue
            for (float side : {-1.0f, 1.0f}) {
                float gx = 8.4f * side;
                float gz = railZ + 3.2f * side;
                float gy = t.GetHeightAt(gx, gz);
                DrawCylinder({gx, gy, gz}, 0.12f, 0.14f, 2.8f, 6, Lit(198, 198, 196, light));
                DrawCube({gx - 3.0f * side, gy + 1.05f, gz}, 5.8f, 0.16f, 0.12f, barRed);
                DrawCube({gx - 3.0f * side, gy + 1.05f, gz + 0.02f}, 2.4f, 0.17f, 0.13f, barWht);
                Color bA = blink ? Color{255, 48, 36, 255} : Color{80, 22, 22, 255};
                Color bB = blink ? Color{80, 22, 22, 255} : Color{255, 48, 36, 255};
                DrawSphereEx({gx - 0.30f, gy + 2.65f, gz}, 0.14f, 4, 5, bA);
                DrawSphereEx({gx + 0.30f, gy + 2.65f, gz}, 0.14f, 4, 5, bB);
            }
        }
    }
    if (regions::IsRegionalMap(mapId)) {
        const auto& settlements = regions::GetSettlements(mapId);
        for (const auto& s : settlements) {
            DrawHighwaySegmentLocal(t, cam, reach, 0.0f, 0.0f, s.x, s.z,
                                    s.isCity ? 7.5f : 6.0f, light);
        }
        if (mapId == "kharkiv") {
            DrawHighwaySegmentLocal(t, cam, reach, 8175.0f, 4400.0f, 12725.0f, 3325.0f, 6.5f, light);
            DrawHighwaySegmentLocal(t, cam, reach, 9650.0f, -2150.0f, 12725.0f, 3325.0f, 5.5f, light);
        } else if (mapId == "donetsk") {
            DrawHighwaySegmentLocal(t, cam, reach, 2300.0f, -700.0f, 6350.0f, -550.0f, 7.0f, light);
            DrawHighwaySegmentLocal(t, cam, reach, 2300.0f, -700.0f, 4000.0f, -7700.0f, 6.5f, light);
            DrawHighwaySegmentLocal(t, cam, reach, 4000.0f, -7700.0f, 7475.0f, -5800.0f, 6.0f, light);
        }
    }

    for (const auto& r : overlap::g_paths) {
        if (far((r.x0 + r.x1) * 0.5f, (r.z0 + r.z1) * 0.5f)) continue;
        const bool alongX = r.x1 - r.x0 > r.z1 - r.z0;
        const float len = alongX ? r.x1 - r.x0 : r.z1 - r.z0;
        for (float a = 0.0f; a < len; a += 2.0f) {
            const float b = std::min(len, a + 2.0f);
            if (alongX) Flat(t, r.x0 + a, r.z0, r.x0 + b, r.z1, 0.12f, Lit(122, 118, 110, light));
            else Flat(t, r.x0, r.z0 + a, r.x1, r.z0 + b, 0.12f, Lit(122, 118, 110, light));

            // паркан, лавка, смітник, дорожній знак і ліхтар обабіч вулички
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
            } else if (i == 0) {     // дорожній знак на початку вулички
                DrawCylinder({ox, y, oz}, 0.045f, 0.045f, 2.3f, 6, Lit(162, 166, 170, light));
                DrawCube({ox, y + 2.25f, oz}, alongX ? 0.06f : 0.65f, 0.65f, alongX ? 0.65f : 0.06f, Lit(44, 108, 186, light));
            } else if (i % 8 == 4) { // ліхтар
                DrawCylinder({ox, y, oz}, 0.07f, 0.1f, 4.2f, 6, Lit(60, 64, 70, light));
                DrawSphereEx({ox, y + 4.3f, oz}, 0.22f, 6, 6, Color{255, 226, 150, 255});
            }
        }
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

} // namespace lf::world
