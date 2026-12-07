// vi-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include "config.h"
#include "state.h"

#include <cstdint>
#include <string>

namespace vp {

struct Presence {
    std::string details;      // first line
    std::string state;        // second line
    std::string large_image;
    std::string large_text;
    std::string small_image;
    std::string small_text;
    int64_t start_unix = 0;   // when this activity started
    std::string key;          // everything that shows, for change detection
};

// Builds the presence for one sampled state.  Returns false when there is
// nothing to show.
bool presence_build(const Config& cfg, const Snapshot& s, int64_t now_unix, Presence& out);

// The activity object of the Discord IPC call, as JSON.
std::string presence_json(const Presence& p);

}  // namespace vp
