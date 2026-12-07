// Prints the presence lines for a few states, so the wording can be checked
// without the game.  Exits non-zero if a line is not what it should be.
#include "../src/presence.h"

#include <cstdio>
#include <cstring>
#include <string>

static lp::Snapshot base() {
    lp::Snapshot s;
    s.valid = true;
    s.has_pos = true;
    s.x = -1197.4f;
    s.y = 93.7f;
    s.character_hash = 0x072b3ff4u;  // Jason
    s.chapter_known = true;
    s.chapter = 2;
    std::snprintf(s.place, sizeof(s.place), "Little Cuba");
    std::snprintf(s.parent, sizeof(s.parent), "West Vice Dale County");
    return s;
}

static int failures = 0;

static void expect(const char* what, const std::string& got, const char* want) {
    const bool ok = got.find(want) != std::string::npos;
    printf("  %-28s %-58s %s\n", what, got.c_str(), ok ? "ok" : "WRONG");
    if (!ok) failures++;
}

static void expect_not(const char* what, const std::string& got, const char* unwanted) {
    const bool ok = got.find(unwanted) == std::string::npos;
    printf("  %-28s %-58s %s\n", what, got.c_str(), ok ? "ok" : "WRONG");
    if (!ok) failures++;
}

int main() {
    lp::Config cfg;
    lp::Presence p;

    printf("fishing:\n");
    lp::Snapshot a = base();
    a.fishing = true;
    lp::presence_build(cfg, a, 1700000000, p);
    expect("details", p.details, "Jason");
    expect("details", p.details, "Chapter 2");
    expect("state", p.state, "Fishing");
    expect("state", p.state, "Little Cuba");
    printf("  json: %s\n", lp::presence_json(p).c_str());

    printf("mission:\n");
    lp::Snapshot b = base();
    b.character_hash = 0xd058819fu;  // Lucia
    b.chapter = 3;
    b.in_mission = true;
    b.mission_dist = 420.0f;
    std::snprintf(b.place, sizeof(b.place), "Ocean Beach");
    std::snprintf(b.parent, sizeof(b.parent), "Vice Beach");
    lp::presence_build(cfg, b, 1700000000, p);
    expect("details", p.details, "Lucia");
    expect("state", p.state, "On a mission");
    expect("state", p.state, "420 m to go");
    expect("state", p.state, "Ocean Beach");

    printf("driving:\n");
    lp::Snapshot c = base();
    c.in_vehicle = true;
    c.vehicle_class = 8;
    c.speed = 24.0f;
    lp::presence_build(cfg, c, 1700000000, p);
    expect("state", p.state, "On a motorcycle");

    printf("menus:\n");
    lp::Snapshot d;
    d.valid = false;
    lp::presence_build(cfg, d, 1700000000, p);
    expect("details", p.details, "In the menus");

    printf("chapter hidden:\n");
    lp::Config quiet = cfg;
    quiet.show_chapter = false;
    lp::presence_build(quiet, base(), 1700000000, p);
    expect("details", p.details, "Jason");
    expect_not("details", p.details, "Chapter");

    printf("buttons:\n");
    {
        lp::Config with_buttons = cfg;  // defaults: a GitHub button
        lp::presence_build(with_buttons, base(), 1700000000, p);
        const std::string json = lp::presence_json(p);
        expect("json", json, "\"buttons\"");
        expect("json", json, "github.com/thatmint123/larp-presence");
        expect_not("json", json, "\"buttons\":[]");
    }
    {
        lp::Config no_buttons = cfg;
        no_buttons.button_url.clear();
        lp::presence_build(no_buttons, base(), 1700000000, p);
        expect_not("json", lp::presence_json(p), "\"buttons\"");
    }

    printf("fiction: chapter 99\n");
    lp::Snapshot e = base();
    e.chapter = 99;
    lp::presence_build(cfg, e, 1700000000, p);
    expect("details", p.details, "Story complete");

    printf("%s\n", failures ? "FAILED" : "all presence lines ok");
    return failures ? 1 : 0;
}
