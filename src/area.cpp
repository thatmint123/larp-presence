// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#include "area.h"

#include <cmath>
#include <cstring>

namespace {

using areadata::Area;
using areadata::Zone;

bool inside(float px, float py, const float* poly, int count) {
    bool in = false;
    for (int i = 0, j = count - 1; i < count; j = i++) {
        const float xi = poly[i * 2], yi = poly[i * 2 + 1];
        const float xj = poly[j * 2], yj = poly[j * 2 + 1];
        if ((yi > py) != (yj > py)) {
            const float dy = yj - yi;
            if (std::fabs(dy) < 1e-6f) continue;
            const float cut = (xj - xi) * (py - yi) / dy + xi;
            if (px < cut) in = !in;
        }
    }
    return in;
}

float dist2(const Area& a, float x, float y) {
    const float dx = a.x - x, dy = a.y - y;
    return dx * dx + dy * dy;
}

const Area* nearest(const Zone& z, float x, float y) {
    const Area* best = nullptr;
    float best_d = 0.0f;
    for (int i = 0; i < z.area_count; i++) {
        const Area* a = z.areas[i];
        if (!a || !a->name || !a->name[0]) continue;
        const float d = dist2(*a, x, y);
        if (!best || d < best_d) {
            best = a;
            best_d = d;
        }
    }
    return best;
}

const Area* nearest_other(const Zone& z, float x, float y, const char* skip) {
    const Area* best = nullptr;
    float best_d = 0.0f;
    for (int i = 0; i < z.area_count; i++) {
        const Area* a = z.areas[i];
        if (!a || !a->name || !a->name[0]) continue;
        if (skip && std::strcmp(a->name, skip) == 0) continue;
        const float d = dist2(*a, x, y);
        if (!best || d < best_d) {
            best = a;
            best_d = d;
        }
    }
    return best;
}

}  // namespace

namespace area {

Place locate(float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y)) return {nullptr, nullptr};

    const Zone* tight = nullptr;   // smallest bearing polygon: the place itself
    const Zone* wide = nullptr;    // largest bearing polygon: the region around it
    for (int i = 0; i < areadata::kZoneCount; i++) {
        const Zone& z = areadata::kZones[i];
        if (!inside(x, y, z.poly, z.count)) continue;
        if (!tight || z.km2 < tight->km2) tight = &z;
        if (!wide || z.km2 > wide->km2) wide = &z;
    }

    Place out{nullptr, nullptr};
    if (tight) {
        const Area* a = nearest(*tight, x, y);
        if (a) out.name = a->name;
        if (wide && wide != tight) {
            const Area* p = nearest_other(*wide, x, y, out.name);
            if (p && p->name[0]) out.parent = p->name;
        }
        return out;
    }

    // Open water or wilderness: the closest named place that is close enough.
    const Area* best = nullptr;
    float best_score = 0.0f;
    for (int i = 0; i < areadata::kAllCount; i++) {
        const Area& a = areadata::kAll[i];
        const float d = std::sqrt(dist2(a, x, y));
        const float r = a.radius_m > 1.0f ? a.radius_m : 1.0f;
        const float score = d > r ? d - r : 0.0f;
        if (!best || score < best_score) {
            best = &a;
            best_score = score;
        }
    }
    if (best && best_score < 4000.0f) out.name = best->name;
    return out;
}

}  // namespace area
