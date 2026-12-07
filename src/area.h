// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

namespace areadata {

struct Area {
    const char* name;
    float x;
    float y;
    float radius_m;
};

struct Zone {
    const float* poly;      // x, y pairs
    int count;              // number of points
    const Area* const* areas;
    int area_count;
    float km2;
};

extern const Zone kZones[];
extern const int kZoneCount;
extern const Area kAll[];
extern const int kAllCount;

}  // namespace areadata

namespace area {

struct Place {
    const char* name;    // most specific named place, or nullptr
    const char* parent;  // the region around it, or nullptr
};

// Named place at a world position, from the zone polygons and their areas.
Place locate(float x, float y);

}  // namespace area
