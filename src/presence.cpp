// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#include "presence.h"

#include <cstdio>
#include <cstring>

namespace lp {
namespace {

const char* kJason = "Jason";
const char* kLucia = "Lucia";

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8);
    for (unsigned char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back((char)c);
                }
        }
    }
    return out;
}

void append(std::string& to, const char* sep, const std::string& what) {
    if (what.empty()) return;
    if (!to.empty()) to += sep;
    to += what;
}

std::string metres(float d) {
    char buf[32];
    if (d >= 1000.0f) {
        const float km = d / 1000.0f;
        snprintf(buf, sizeof(buf), km < 10.0f ? "%.1f km" : "%.0f km", km);
    } else {
        const int m = (int)((d + 5.0f) / 10.0f) * 10;
        snprintf(buf, sizeof(buf), "%d m", m < 10 ? 10 : m);
    }
    return buf;
}

enum class Act {
    Menus,
    FreeRoam,
    Mission,
    Cutscene,
    Switching,
    Fishing,
    Driving,
    Motorcycle,
    Cycling,
    Flying,
    Boating,
    Swimming,
    Combat,
    Wanted,
    Phone,
};

Act activity_of(const Snapshot& s) {
    if (!s.valid) return Act::Menus;
    if (s.cutscene) return Act::Cutscene;
    if (s.switching) return Act::Switching;
    if (s.in_mission || s.mission_hud) return Act::Mission;
    if (s.fishing) return Act::Fishing;
    if (s.in_vehicle) {
        switch (s.vehicle_class) {
            case 8: return Act::Motorcycle;
            case 13: return Act::Cycling;
            case 14: return Act::Boating;
            case 15:
            case 16: return Act::Flying;
            default: return Act::Driving;
        }
    }
    if (s.swimming) return Act::Swimming;
    if (s.combat) return Act::Combat;
    if (s.wanted > 0) return Act::Wanted;
    if (s.phone) return Act::Phone;
    return Act::FreeRoam;
}

const char* act_text(Act a) {
    switch (a) {
        case Act::Menus: return "In the menus";
        case Act::FreeRoam: return "Free roam";
        case Act::Mission: return "On a mission";
        case Act::Cutscene: return "In a cutscene";
        case Act::Switching: return "Switching characters";
        case Act::Fishing: return "Fishing";
        case Act::Driving: return "Driving";
        case Act::Motorcycle: return "On a motorcycle";
        case Act::Cycling: return "Cycling";
        case Act::Flying: return "Flying";
        case Act::Boating: return "Boating";
        case Act::Swimming: return "Swimming";
        case Act::Combat: return "In a firefight";
        case Act::Wanted: return "Evading the police";
        case Act::Phone: return "On a call";
    }
    return "Free roam";
}

std::string chapter_text(const Config& cfg, const Snapshot& s) {
    if (!cfg.show_chapter || !s.chapter_known) return {};
    char buf[48];
    if (s.chapter >= 99) {
        snprintf(buf, sizeof(buf), "Story complete");
    } else {
        snprintf(buf, sizeof(buf), "Chapter %d", s.chapter);
    }
    return buf;
}

const char* character_text(const Config& cfg, const Snapshot& s, bool& known) {
    if (s.character_hash == 0x072b3ff4u) {
        known = true;
        return kJason;
    }
    if (s.character_hash == 0xd058819fu) {
        known = true;
        return kLucia;
    }
    known = false;
    return cfg.character_unknown.c_str();
}

const std::string& act_asset(const Config& cfg, Act a) {
    switch (a) {
        case Act::Mission: return cfg.asset_mission;
        case Act::Cutscene: return cfg.asset_cutscene;
        case Act::Switching: return cfg.asset_switching;
        case Act::Fishing: return cfg.asset_fishing;
        case Act::Driving:
        case Act::Motorcycle: return cfg.asset_driving;
        case Act::Cycling: return cfg.asset_cycling;
        case Act::Flying: return cfg.asset_flying;
        case Act::Boating: return cfg.asset_boating;
        case Act::Swimming: return cfg.asset_swimming;
        case Act::Combat: return cfg.asset_combat;
        case Act::Wanted: return cfg.asset_wanted;
        case Act::Phone: return cfg.asset_phone;
        default: return cfg.asset_freeroam;
    }
}

}  // namespace

bool presence_build(const Config& cfg, const Snapshot& s, int64_t now_unix, Presence& out) {
    if (!cfg.enabled) return false;
    out = Presence{};

    if (!s.valid) {
        out.details = "In the menus";
        out.state = "Loading Leonida";
        if (cfg.use_assets) {
            out.large_image = cfg.asset_unknown;
            out.large_text = "Leonida";
        }
        out.key = out.details + "|" + out.state;
        out.start_unix = now_unix;
        return true;
    }

    bool known = false;
    const char* who = character_text(cfg, s, known);
    const Act act = activity_of(s);

    // First line: who, and which chapter.
    if (cfg.show_character) append(out.details, " · ", who);
    if (cfg.show_chapter) append(out.details, " · ", chapter_text(cfg, s));
    if (out.details.empty()) out.details = "Playing";

    // Second line: what is going on, and where.
    if (cfg.show_activity) append(out.state, " · ", act_text(act));
    if (cfg.show_mission_distance && (s.in_mission || s.mission_hud) && s.mission_dist >= 0.0f) {
        append(out.state, " · ", metres(s.mission_dist) + " to go");
    }
    if (cfg.show_location && s.place[0]) {
        std::string where = s.place;
        if (s.parent[0] && std::strcmp(s.parent, s.place) != 0) where += ", " + std::string(s.parent);
        append(out.state, " · ", where);
    }
    if (out.state.empty()) out.state = act_text(act);

    if (cfg.use_assets) {
        out.large_image = known ? (s.character_hash == 0x072b3ff4u ? cfg.asset_jason : cfg.asset_lucia)
                                : cfg.asset_unknown;
        out.large_text = who;
        out.small_image = act_asset(cfg, act);
        out.small_text = act_text(act);
    }

    if (cfg.use_assets) {
        // Buttons are what a click can reach; the images themselves are not links.
        out.button_label = cfg.button_label;
        out.button_url = cfg.button_url;
        out.button2_label = cfg.button2_label;
        out.button2_url = cfg.button2_url;
    }

    // The timer restarts whenever what is shown changes, so it reads as
    // "time in this activity".
    out.key = out.details + "|" + out.state + "|" + (cfg.use_assets ? out.large_image : "");
    out.start_unix = now_unix;
    return true;
}

std::string presence_json(const Presence& p) {
    std::string j = "{";
    bool first = true;
    auto field = [&](const char* name, const std::string& value) {
        if (value.empty()) return;
        if (!first) j += ",";
        first = false;
        j += "\"" + std::string(name) + "\":\"" + json_escape(value) + "\"";
    };
    field("details", p.details);
    field("state", p.state);
    if (p.start_unix > 0) {
        if (!first) j += ",";
        first = false;
        j += "\"timestamps\":{\"start\":" + std::to_string((long long)p.start_unix) + "}";
    }
    if (!p.large_image.empty() || !p.small_image.empty()) {
        if (!first) j += ",";
        first = false;
        j += "\"assets\":{";
        bool inner = true;
        auto asset = [&](const char* name, const std::string& value) {
            if (value.empty()) return;
            if (!inner) j += ",";
            inner = false;
            j += "\"" + std::string(name) + "\":\"" + json_escape(value) + "\"";
        };
        asset("large_image", p.large_image);
        asset("large_text", p.large_text);
        asset("small_image", p.small_image);
        asset("small_text", p.small_text);
        j += "}";
    }
    if (!p.button_url.empty()) {
        if (!first) j += ",";
        first = false;
        j += "\"buttons\":[";
        j += "{\"label\":\"" + json_escape(p.button_label.empty() ? "Link" : p.button_label) +
             "\",\"url\":\"" + json_escape(p.button_url) + "\"}";
        if (!p.button2_url.empty()) {
            j += ",{\"label\":\"" + json_escape(p.button2_label.empty() ? "Link" : p.button2_label) +
                 "\",\"url\":\"" + json_escape(p.button2_url) + "\"}";
        }
        j += "]";
    }
    j += "}";
    return j;
}

}  // namespace lp
