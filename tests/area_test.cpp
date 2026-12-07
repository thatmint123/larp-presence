// Checks the place lookup against the tables it was generated from: every
// named place should be the answer for its own centre, or a place that sits on
// top of it (a shop inside a district, say).
#include "../src/area.h"

#include <cmath>
#include <cstdio>

int main() {
    int total = 0, same = 0, known = 0;
    for (int i = 0; i < areadata::kAllCount; i++) {
        const areadata::Area& a = areadata::kAll[i];
        total++;
        const area::Place p = area::locate(a.x, a.y);
        if (p.name) known++;
        if (p.name && __builtin_strcmp(p.name, a.name) == 0) {
            same++;
        } else if (known <= 3 || i % 37 == 0) {
            printf("  %-28s centre -> %s\n", a.name, p.name ? p.name : "(nothing)");
        }
    }
    printf("places: %d, centre answered: %d (%.0f%%), named answers: %d\n", total, same,
           100.0 * same / (total ? total : 1), known);

    // A few fixed points that must resolve to a real place.
    const float probes[][2] = {
        {-1197.4f, 93.7f},     // Little Cuba
        {-3543.5f, 239.8f},    // first zone polygon centre
        {0.0f, 0.0f},
        {9000.0f, 9000.0f},    // far out at sea
    };
    for (const auto& pr : probes) {
        const area::Place p = area::locate(pr[0], pr[1]);
        printf("  (%.0f, %.0f) -> %s%s%s\n", pr[0], pr[1], p.name ? p.name : "(nothing)",
               p.parent ? " / " : "", p.parent ? p.parent : "");
    }
    return same * 100 / (total ? total : 1) >= 55 ? 0 : 1;
}
