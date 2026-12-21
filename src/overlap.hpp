#pragma once
// Прибирає накладання об'єктів карти одне на одного, на дороги та воду.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace lf::world::overlap {

enum Kind { Building, Fixed, Prop, RoadProp };
struct Range { std::size_t begin, end; Kind kind; };

inline std::vector<Range> g_ranges;
inline int g_depth = 0;

// Запам'ятовує, які коробки створив один виклик Add...() (рахується лише зовнішній)
template <class V> struct Scope {
    const V& v; std::size_t begin; Kind kind;
    Scope(const V& boxes, Kind k) : v(boxes), begin(boxes.size()), kind(k) { ++g_depth; }
    ~Scope() { if (--g_depth == 0 && v.size() > begin) g_ranges.push_back({begin, v.size(), kind}); }
};

struct Rect { float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f; };
inline bool Hit(const Rect& a, const Rect& b, float gap) {
    return a.x0 < b.x1 + gap && b.x0 < a.x1 + gap && a.z0 < b.z1 + gap && b.z0 < a.z1 + gap;
}

inline std::vector<Rect> g_solid, g_paths;   // перешкоди та вулички до будинків
inline int g_layout = 0;

// Пряма вуличка від стіни будинку до найближчої дороги, не крізь стіни й воду
template <class Road, class Water>
void AddPath(const Rect& h, Road road, Water water) {
    const float mx = (h.x0 + h.x1) * 0.5f, mz = (h.z0 + h.z1) * 0.5f;
    Rect best; float bestLen = 81.0f;
    for (int side = 0; side < 4; ++side) {
        const float dx = side == 0 ? 1.0f : side == 1 ? -1.0f : 0.0f;
        const float dz = side == 2 ? 1.0f : side == 3 ? -1.0f : 0.0f;
        const float sx = dx > 0 ? h.x1 : dx < 0 ? h.x0 : mx, sz = dz > 0 ? h.z1 : dz < 0 ? h.z0 : mz;
        for (float d = 0.5f; d < bestLen; d += 0.5f) {
            const float x = sx + dx * d, z = sz + dz * d;
            const Rect tip{x - 1.5f, z - 1.5f, x + 1.5f, z + 1.5f};
            bool blocked = water(x, z) || water(tip.x0, tip.z0) || water(tip.x1, tip.z1);
            for (const auto& s : g_solid) blocked = blocked || (Hit(tip, s, 0.0f) && !Hit(s, h, 0.0f));
            if (blocked) break;
            if (road(x, z)) {
                bestLen = d;
                best = {std::min(sx, x) - (dz != 0 ? 1.5f : 0.0f), std::min(sz, z) - (dx != 0 ? 1.5f : 0.0f),
                        std::max(sx, x) + (dz != 0 ? 1.5f : 0.0f), std::max(sz, z) + (dx != 0 ? 1.5f : 0.0f)};
                break;
            }
        }
    }
    if (bestLen <= 80.0f) g_paths.push_back(best);
}

// road/water: bool(x, z); move: void(range, dx, dz)
template <class V, class Road, class Water, class Move>
void Resolve(V& boxes, Road road, Water water, Move move) {
    auto footprint = [&](const Range& r) {
        Rect f;
        for (std::size_t i = r.begin; i < r.end; ++i) {
            const auto& b = boxes[i];
            if (b.size.y < 0.35f) continue;   // плитка й розмітка не заважають
            const float hx = b.size.x * 0.5f, hz = (b.shape == 1 ? b.size.x : b.size.z) * 0.5f;
            f.x0 = std::min(f.x0, b.center.x - hx); f.x1 = std::max(f.x1, b.center.x + hx);
            f.z0 = std::min(f.z0, b.center.z - hz); f.z1 = std::max(f.z1, b.center.z + hz);
        }
        return f;
    };
    auto onGround = [&](const Rect& f, bool checkRoad) {   // true = на дорозі або у воді
        const int nx = std::max(1, static_cast<int>((f.x1 - f.x0) / 2.0f) + 1);
        const int nz = std::max(1, static_cast<int>((f.z1 - f.z0) / 2.0f) + 1);
        for (int i = 0; i <= nx; ++i)
            for (int j = 0; j <= nz; ++j) {
                const float x = f.x0 + (f.x1 - f.x0) * i / nx, z = f.z0 + (f.z1 - f.z0) * j / nz;
                if (water(x, z) || (checkRoad && road(x, z))) return true;
            }
        return false;
    };

    std::vector<Rect> solid;
    std::vector<char> dead(boxes.size(), 0);
    for (const auto& r : g_ranges)
        if (r.kind == Fixed) { Rect f = footprint(r); if (f.x0 <= f.x1) solid.push_back(f); }

    // Спочатку великі будівлі: їх переставляємо на найближче вільне місце
    std::vector<Range> big;
    for (const auto& r : g_ranges) if (r.kind == Building) big.push_back(r);
    auto area = [&](const Range& r) { Rect f = footprint(r); return (f.x1 - f.x0) * (f.z1 - f.z0); };
    std::stable_sort(big.begin(), big.end(), [&](const Range& a, const Range& b) { return area(a) > area(b); });

    auto free = [&](const Rect& f) {
        for (const auto& s : solid) if (Hit(f, s, 1.0f)) return false;
        return !onGround(f, true);
    };
    for (const auto& r : big) {
        const Rect f = footprint(r);
        if (f.x0 > f.x1) continue;
        bool placed = free(f);
        for (float d = 3.0f; !placed && d <= 90.0f; d += 3.0f)
            for (int a = 0; a < 16 && !placed; ++a) {
                const float dx = std::cos(a * 0.3926991f) * d, dz = std::sin(a * 0.3926991f) * d;
                const Rect m{f.x0 + dx, f.z0 + dz, f.x1 + dx, f.z1 + dz};
                if (free(m)) { move(r, dx, dz); placed = true; }
            }
        if (placed) solid.push_back(footprint(r));
        else for (std::size_t i = r.begin; i < r.end; ++i) dead[i] = 1;
    }

    // Дрібні предмети, що залазять у щось, прибираємо
    for (const auto& r : g_ranges) {
        if (r.kind != Prop && r.kind != RoadProp) continue;
        const Rect f = footprint(r);
        if (f.x0 > f.x1) continue;
        bool bad = onGround(f, r.kind == Prop);
        for (const auto& s : solid) bad = bad || Hit(f, s, 0.0f);
        if (bad) for (std::size_t i = r.begin; i < r.end; ++i) dead[i] = 1;
        else solid.push_back(f);
    }

    g_solid = solid;
    g_paths.clear();
    ++g_layout;
    for (const auto& r : big)
        if (!dead[r.begin]) AddPath(footprint(r), road, water);

    std::size_t n = 0;
    for (std::size_t i = 0; i < boxes.size(); ++i) if (!dead[i]) boxes[n++] = boxes[i];
    boxes.resize(n);
    g_ranges.clear();
}

} // namespace lf::world::overlap
