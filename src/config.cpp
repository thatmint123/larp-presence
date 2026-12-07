// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#include "config.h"

#include "log.h"

#include <cstdlib>
#include <cstring>
#include <vector>

namespace lp {
namespace {

bool yes(const std::string& v, bool fallback) {
    const std::string s = lower(trim(v));
    if (s.empty()) return fallback;
    if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
    if (s == "0" || s == "false" || s == "no" || s == "off") return false;
    return fallback;
}

int number(const std::string& v, int fallback) {
    const std::string s = trim(v);
    if (s.empty()) return fallback;
    char* end = nullptr;
    const long n = strtol(s.c_str(), &end, 10);
    if (!end || *end != '\0' || n < 0 || n > 86400000) return fallback;
    return (int)n;
}

const char* kDefault =
    "; larp-presence settings.  The file is read when the game starts; keep the DLL beside it.\r\n"
    ";\r\n"
    "; app_id is a Discord Application ID.  One is filled in below so the presence works\r\n"
    "; out of the box; it is a public identifier, not a secret.  Replace it with your own\r\n"
    "; application id if you want your own name and images (README: \"Set up the Discord\r\n"
    "; application\").\r\n"
    "app_id = 1579425372615737366\r\n"
    "\r\n"
    "enabled      = 1             ; 0 turns the presence off completely\r\n"
    "update_ms    = 5000          ; how often the game state is checked\r\n"
    "min_update_ms= 15000         ; Discord stops listening if updates come faster than this\r\n"
    "debug        = 0             ; 1 writes the sampled state and every presence change to the log\r\n"
    "timer        = session       ; session: one clock for the whole play session; activity: restart it on every change\r\n"
    "\r\n"
    "show_character        = 1    ; Jason / Lucia in the first line\r\n"
    "show_chapter          = 1    ; Chapter N in the first line, when the game tells us\r\n"
    "show_activity         = 1    ; fishing, driving, flying, ... in the second line\r\n"
    "show_location         = 1    ; the named place the player is in\r\n"
    "show_mission_distance = 1    ; metres to the mission objective\r\n"
    "\r\n"
    "detect_fishing    = 1        ; fishing rod in hand counts as fishing\r\n"
    "detect_mission_hud= 1        ; the mission HUD counts as being in a mission\r\n"
    "allow_direct_calls= 0        ; 1 reads the game without hooking it (only if the hook cannot work)\r\n"
    "chapter_max       = 8        ; how many chapters the game has, for the probe above\r\n"
    "chapter_always    = 0        ; 1 shows Chapter 1 even before the game sets a chapter flag\r\n"
    "\r\n"
    "; Buttons under the presence.  Two at most; the URL must start with http:// or https://.\r\n"
    "; Leave button_url empty for no button.\r\n"
    "button_label  = GitHub\r\n"
    "button_url    = https://github.com/thatmint123/larp-presence\r\n"
    "button2_label =\r\n"
    "button2_url   =\r\n"
    "\r\n"
    "character_unknown = Leonida   ; shown when the player is not Jason or Lucia\r\n"
    "\r\n"
    "; Images are optional.  Every name below is an asset key of your Discord\r\n"
    "; application (Rich Presence -> Art Assets).  Set use_assets = 0 to send text only.\r\n"
    "use_assets    = 1\r\n"
    "asset_jason   = jason\r\n"
    "asset_lucia   = lucia\r\n"
    "asset_unknown = leonida\r\n"
    "asset_freeroam  = freeroam\r\n"
    "asset_mission   = mission\r\n"
    "asset_fishing   = fishing\r\n"
    "asset_driving   = driving\r\n"
    "asset_flying    = flying\r\n"
    "asset_boating   = boating\r\n"
    "asset_cycling   = cycling\r\n"
    "asset_swimming  = swimming\r\n"
    "asset_combat    = combat\r\n"
    "asset_wanted    = wanted\r\n"
    "asset_phone     = phone\r\n"
    "asset_cutscene  = cutscene\r\n"
    "asset_switching = switching\r\n";

}  // namespace

bool config_write_default() {
    return write_text_file(join_path(home(), L"larp-presence.ini"), kDefault);
}

void config_load(Config& cfg) {
    std::wstring path = join_path(home(), L"larp-presence.ini");
    if (!file_exists(path)) {
        const std::wstring older = join_path(home(), L"presence.ini");
        if (file_exists(older)) {
            logf("config: using the old presence.ini; rename it to larp-presence.ini when convenient");
            path = older;
        }
    }
    std::string text = read_text_file(path);
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF) {
        text.erase(0, 3);  // a Windows editor saved it with a byte order mark
    }
    if (text.empty()) {
        if (config_write_default()) logf("config: wrote a default larp-presence.ini");
        else logf("config: could not write larp-presence.ini");
        return;
    }
    size_t at = 0;
    int line_no = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        line_no++;
        // strip comments and whitespace
        const size_t semi = line.find_first_of(";#");
        if (semi != std::string::npos) line.resize(semi);
        line = trim(line);
        if (line.empty()) continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            logf("config: line %d is not key = value: %s", line_no, line.c_str());
            continue;
        }
        const std::string key = lower(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));

        if (key == "app_id") {
            // A blank line keeps the built-in application id.
            if (!val.empty()) cfg.app_id = val;
        }
        else if (key == "enabled") cfg.enabled = yes(val, cfg.enabled);
        else if (key == "update_ms") cfg.update_ms = number(val, cfg.update_ms);
        else if (key == "min_update_ms") cfg.min_update_ms = number(val, cfg.min_update_ms);
        else if (key == "debug") cfg.debug = yes(val, cfg.debug);
        else if (key == "timer") cfg.timer = lower(val);
        else if (key == "show_character") cfg.show_character = yes(val, cfg.show_character);
        else if (key == "show_chapter") cfg.show_chapter = yes(val, cfg.show_chapter);
        else if (key == "show_activity") cfg.show_activity = yes(val, cfg.show_activity);
        else if (key == "show_location") cfg.show_location = yes(val, cfg.show_location);
        else if (key == "show_mission_distance") cfg.show_mission_distance = yes(val, cfg.show_mission_distance);
        else if (key == "detect_fishing") cfg.detect_fishing = yes(val, cfg.detect_fishing);
        else if (key == "allow_direct_calls") cfg.allow_direct_calls = yes(val, cfg.allow_direct_calls);
        else if (key == "detect_mission_hud") cfg.detect_mission_hud = yes(val, cfg.detect_mission_hud);
        else if (key == "chapter_max") cfg.chapter_max = number(val, cfg.chapter_max);
        else if (key == "chapter_always") cfg.chapter_always = yes(val, cfg.chapter_always);
        else if (key == "button_label") cfg.button_label = val;
        else if (key == "button_url") cfg.button_url = val;
        else if (key == "button2_label") cfg.button2_label = val;
        else if (key == "button2_url") cfg.button2_url = val;
        else if (key == "character_unknown") cfg.character_unknown = val;
        else if (key == "use_assets") cfg.use_assets = yes(val, cfg.use_assets);
        else if (key == "asset_jason") cfg.asset_jason = val;
        else if (key == "asset_lucia") cfg.asset_lucia = val;
        else if (key == "asset_unknown") cfg.asset_unknown = val;
        else if (key == "asset_freeroam") cfg.asset_freeroam = val;
        else if (key == "asset_mission") cfg.asset_mission = val;
        else if (key == "asset_fishing") cfg.asset_fishing = val;
        else if (key == "asset_driving") cfg.asset_driving = val;
        else if (key == "asset_flying") cfg.asset_flying = val;
        else if (key == "asset_boating") cfg.asset_boating = val;
        else if (key == "asset_cycling") cfg.asset_cycling = val;
        else if (key == "asset_swimming") cfg.asset_swimming = val;
        else if (key == "asset_combat") cfg.asset_combat = val;
        else if (key == "asset_wanted") cfg.asset_wanted = val;
        else if (key == "asset_phone") cfg.asset_phone = val;
        else if (key == "asset_cutscene") cfg.asset_cutscene = val;
        else if (key == "asset_switching") cfg.asset_switching = val;
        else logf("config: unknown key %s (line %d)", key.c_str(), line_no);
    }
    if (cfg.update_ms < 1000) cfg.update_ms = 1000;
    if (cfg.min_update_ms < 15000) cfg.min_update_ms = 15000;
    if (cfg.chapter_max < 1 || cfg.chapter_max > 32) cfg.chapter_max = 8;
}

}  // namespace lp
