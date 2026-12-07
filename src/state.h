// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include "config.h"

#include <cstdint>

namespace lp {

struct Snapshot {
    uint64_t seq = 0;
    bool valid = false;          // a player character exists
    uint32_t character_hash = 0;  // 0x072b3ff4 Jason, 0xd058819f Lucia

    bool chapter_known = false;
    int chapter = 0;              // 1..n, 99 = every chapter done

    bool has_pos = false;
    float x = 0, y = 0, z = 0;

    bool in_vehicle = false;
    int vehicle_class = -1;
    float speed = 0;

    bool in_mission = false;
    float mission_dist = -1;      // metres to the objective, -1 unknown
    bool mission_hud = false;

    bool cutscene = false;
    bool switching = false;
    bool swimming = false;
    bool combat = false;
    bool phone = false;
    bool fishing = false;
    int wanted = 0;

    char place[72] = {0};
    char parent[72] = {0};

    uint64_t sampled_ms = 0;
};

void state_init(const Config* cfg);
void state_on_game_thread();      // runs from the hooked command on the game thread
void state_sample_direct();       // same work, when the hook could not be installed
bool state_snapshot(Snapshot& out);
void state_shutdown();

}  // namespace vp
