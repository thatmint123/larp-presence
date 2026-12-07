// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include <string>

namespace lp {

struct Config {
    bool enabled = true;
    // The application id the mod ships with, so it works out of the box. It is a
    // public identifier, not a secret: replace it with your own application's id
    // if you want your own name and images (see README).
    std::string app_id = "1579425372615737366";
    int update_ms = 5000;        // how often the presence is considered
    int min_update_ms = 15000;   // fastest the presence is re-sent (Discord rate limit)
    bool debug = false;
    std::string timer = "session";  // session = one clock for the play session, activity = restart per change          // log every presence change and sampled state

    bool show_character = true;
    bool show_chapter = true;
    bool show_activity = true;
    bool show_location = true;
    bool show_mission_distance = true;

    bool allow_direct_calls = false;  // read the game without the script-thread hook (risky)
    bool detect_fishing = true;
    bool detect_mission_hud = true;
    int chapter_max = 8;
    bool chapter_always = false;

    bool use_assets = true;
    std::string asset_jason = "jason";
    std::string asset_lucia = "lucia";
    std::string asset_unknown = "leonida";
    std::string asset_freeroam = "freeroam";
    std::string asset_mission = "mission";
    std::string asset_fishing = "fishing";
    std::string asset_driving = "driving";
    std::string asset_flying = "flying";
    std::string asset_boating = "boating";
    std::string asset_cycling = "cycling";
    std::string asset_swimming = "swimming";
    std::string asset_combat = "combat";
    std::string asset_wanted = "wanted";
    std::string asset_phone = "phone";
    std::string asset_cutscene = "cutscene";
    std::string asset_switching = "switching";

    // Buttons under the presence (Discord allows two, URLs must be http/https).
    std::string button_label = "GitHub";
    std::string button_url = "https://github.com/thatmint123/larp-presence";
    std::string button2_label;
    std::string button2_url;

    std::string character_unknown = "Leonida";
};

// Loads larp-presence.ini from the mod's folder; writes a commented default when it
// is missing.  Unknown keys are logged and ignored.
void config_load(Config& cfg);
bool config_write_default();

}  // namespace vp
