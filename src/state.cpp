// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
//
// The commands and their hashes are the ones this build exposes in its own
// natives table; the calling shapes follow worldsmith's use of the same table
// (credit: "worldsmith by worldsmithh").
#include "state.h"

#include "area.h"
#include "game.h"
#include "log.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace lp {
namespace {

const uint64_t kN_PlayerPedId = 0x6471F11FF69D8A77ull;
const uint64_t kN_PlayerIndex = 0x26A8372BB81C7A4Full;
const uint64_t kN_PlayerCharacterHash = 0x6BB683FC651CCE47ull;
const uint64_t kN_EntityCoords = 0x6C660BB25792A0F9ull;
const uint64_t kN_VehiclePedIsUsing = 0xE5D157829F6B52FEull;
const uint64_t kN_VehicleClass = 0xB9A1D69F41F0839Eull;
const uint64_t kN_EntitySpeed = 0x5ACC207E04945AEFull;
const uint64_t kN_PlayerWantedLevel = 0xF6740262543ACD06ull;
const uint64_t kN_IsPedInCombat = 0x9959D871B7A60E03ull;
const uint64_t kN_IsPedSwimming = 0xED6A4B3D621CD89Cull;
const uint64_t kN_IsPedMobilePhoneActive = 0x7030AF245D52AA90ull;
const uint64_t kN_IsCutscenePlaying = 0x5729033625EDA6F2ull;
const uint64_t kN_IsPlayerSwitchInProgress = 0xAD6886E212DF34E0ull;
const uint64_t kN_HasRouteInGpsSlot = 0xA62271C0366ECBA9ull;
const uint64_t kN_LastEndPointOfRoute = 0x249A764B1F4692DBull;
const uint64_t kN_IsMissionHudSectionVisible = 0x606094A750936A9Aull;
const uint64_t kN_CurrentPedWeapon = 0x465FE2ABC5781BB4ull;
const uint64_t kN_IsWeaponAFishingRod = 0x1BBEF7CF5A536B85ull;
const uint64_t kN_IsPedArmed = 0xF5C1568E3496F097ull;
const uint64_t kN_FlowFlag = 0xD0D3FDB70A5FEE95ull;

const uint32_t kJason = 0x072b3ff4u;
const uint32_t kLucia = 0xd058819fu;

constexpr uint64_t kSampleMs = 100;
constexpr uint64_t kChapterMs = 5000;

const Config* g_cfg = nullptr;
Snapshot g_snap;
SRWLOCK g_snap_lock = SRWLOCK_INIT;
SRWLOCK g_sample_lock = SRWLOCK_INIT;
uint64_t g_last_sample = 0;
uint64_t g_last_chapter = 0;
int g_chapter_cache = 0;
bool g_chapter_cache_known = false;
bool g_fishing_broken = false;
bool g_hud_logged = false;
bool g_chapter_logged = false;

uint32_t joaat(const char* text) {
    uint32_t h = 0;
    for (const char* p = text; *p; p++) {
        char c = *p;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        h += (uint8_t)c;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

bool call1(uint64_t hash, uint64_t a, uint64_t* r) { return native_call(hash, &a, 1, r, 4); }
bool call_entity(uint64_t hash, const uint64_t ent[2], const uint64_t* extra, int nextra, uint64_t* r) {
    uint64_t args[8] = {ent[0], ent[1], 0, 0, 0, 0, 0, 0};
    if (nextra > 6) nextra = 6;
    for (int i = 0; i < nextra; i++) args[2 + i] = extra[i];
    return native_call(hash, args, 2 + nextra, r, 4);
}

float bits_to_f32(uint64_t v) {
    const uint32_t b = (uint32_t)(v & 0xffffffffu);
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

uint64_t f32_bits(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

int probe_chapter() {
    if (!native_known(kN_FlowFlag)) return 0;
    bool any = false;
    int chapter = 1;
    const int max = g_cfg && g_cfg->chapter_max > 0 ? g_cfg->chapter_max : 8;
    for (int n = 1; n <= max; n++) {
        char name[64];
        snprintf(name, sizeof(name), "flowchapter%dcomplete", n);
        const uint64_t arg = joaat(name);
        uint64_t r[4] = {0};
        if (!call1(kN_FlowFlag, arg, r)) return 0;
        if ((r[0] & 0xff) != 0) {
            any = true;
            chapter = n + 1;
        } else {
            break;
        }
    }
    if (!any && !(g_cfg && g_cfg->chapter_always)) return 0;
    return chapter > max ? 99 : chapter;
}

void sample(Snapshot& s) {
    const uint64_t t = now_ms();
    s = Snapshot{};
    s.sampled_ms = t;

    uint64_t ped[4] = {0};
    if (!native_call(kN_PlayerPedId, nullptr, 0, ped, 4) || ped[0] == 0) return;
    s.valid = true;

    uint64_t r[4] = {0};

    // who: the player's character hash (Jason or Lucia)
    if (native_call(kN_PlayerIndex, nullptr, 0, r, 4)) {
        const uint64_t idx = r[0] & 0xffffffffu;
        if (native_call(kN_PlayerCharacterHash, &idx, 1, r, 4)) s.character_hash = (uint32_t)r[0];
    }

    // where
    {
        const uint64_t args[4] = {ped[0], ped[1], 0, 0};  // entity, alive, real coords
        if (native_call(kN_EntityCoords, args, 4, r, 4)) {
            const float x = bits_to_f32(r[0]);
            const float y = bits_to_f32(r[0] >> 32);
            const float z = bits_to_f32(r[1]);
            if (std::isfinite(x) && std::isfinite(y) && std::fabs(x) < 100000.0f && std::fabs(y) < 100000.0f) {
                s.has_pos = true;
                s.x = x;
                s.y = y;
                s.z = z;
            }
        }
    }

    // in a car, boat, bike or aircraft
    {
        const uint64_t args[3] = {ped[0], ped[1], 0};
        uint64_t veh[4] = {0};
        if (native_call(kN_VehiclePedIsUsing, args, 3, veh, 4) && veh[0] != 0) {
            s.in_vehicle = true;
            uint64_t vr[4] = {0};
            if (call_entity(kN_VehicleClass, veh, nullptr, 0, vr)) s.vehicle_class = (int)(uint32_t)vr[0];
            if (call_entity(kN_EntitySpeed, veh, nullptr, 0, vr)) {
                const float sp = bits_to_f32(vr[0]);
                if (std::isfinite(sp) && sp >= 0 && sp < 500) s.speed = sp;
            }
        }
    }

    {
        uint64_t rr[4] = {0};
        if (call_entity(kN_PlayerWantedLevel, ped, nullptr, 0, rr)) s.wanted = (int)(uint32_t)rr[0];
    }
    {
        uint64_t rr[4] = {0};
        const uint64_t extra[2] = {0, 0};
        if (call_entity(kN_IsPedInCombat, ped, extra, 2, rr)) s.combat = (rr[0] & 0xff) != 0;
    }
    {
        uint64_t rr[4] = {0};
        if (call_entity(kN_IsPedSwimming, ped, nullptr, 0, rr)) s.swimming = (rr[0] & 0xff) != 0;
    }
    {
        uint64_t rr[4] = {0};
        if (call_entity(kN_IsPedMobilePhoneActive, ped, nullptr, 0, rr)) s.phone = (rr[0] & 0xff) != 0;
    }
    {
        uint64_t rr[4] = {0};
        if (native_call(kN_IsCutscenePlaying, nullptr, 0, rr, 4)) s.cutscene = (rr[0] & 0xff) != 0;
        rr[0] = 0;
        if (native_call(kN_IsPlayerSwitchInProgress, nullptr, 0, rr, 4)) s.switching = (rr[0] & 0xff) != 0;
    }

    // in a mission: a route in one of the mission GPS slots
    for (uint64_t slot = 1; slot <= 3 && !s.in_mission; slot++) {
        uint64_t rr[4] = {0};
        if (!call1(kN_HasRouteInGpsSlot, slot, rr)) continue;
        if ((rr[0] & 0xff) == 0) continue;
        s.in_mission = true;
        uint64_t dist_bits = f32_bits(-1.0f);
        alignas(16) uint64_t at[8] = {0};   // Vector3 out: the store is 16-byte aligned
        alignas(16) uint64_t dir[8] = {0};
        const uint64_t args[5] = {slot, (uint64_t)(uintptr_t)&dist_bits, (uint64_t)(uintptr_t)at,
                                  (uint64_t)(uintptr_t)dir, 1};
        uint64_t out[4] = {0};
        if (native_call(kN_LastEndPointOfRoute, args, 5, out, 4)) {
            const float d = bits_to_f32(dist_bits);
            if (std::isfinite(d) && d >= 0.0f && d < 20000.0f) {
                s.mission_dist = d;
            } else if (s.has_pos) {
                const float ax = bits_to_f32(at[0]);
                const float ay = bits_to_f32(at[0] >> 32);
                if (std::isfinite(ax) && std::isfinite(ay) && (ax != 0.0f || ay != 0.0f)) {
                    s.mission_dist = std::sqrt((ax - s.x) * (ax - s.x) + (ay - s.y) * (ay - s.y));
                }
            }
        }
        break;
    }

    // the mission HUD is the game's own "you are in a mission" tell
    if (g_cfg && g_cfg->detect_mission_hud && native_known(kN_IsMissionHudSectionVisible)) {
        uint64_t rr[4] = {0};
        if (native_call(kN_IsMissionHudSectionVisible, nullptr, 0, rr, 4)) {
            s.mission_hud = (rr[0] & 0xff) != 0;
            if (!g_hud_logged) {
                g_hud_logged = true;
                logf("state: mission HUD command answers %llu", (unsigned long long)rr[0]);
            }
        }
    }

    // fishing: the rod is a weapon, so ask what is in hand
    if (g_cfg && g_cfg->detect_fishing && !s.in_vehicle && !s.fishing && !g_fishing_broken &&
        native_known(kN_CurrentPedWeapon)) {
        uint64_t weapon = 0;
        // ped, Hash* out, p2, attachPoint, p4 (six slots)
        const uint64_t args[6] = {ped[0], ped[1], (uint64_t)(uintptr_t)&weapon, 1, 0, 0};
        uint64_t rr[4] = {0};
        if (native_call(kN_CurrentPedWeapon, args, 6, rr, 4)) {
            if (weapon != 0 && native_known(kN_IsWeaponAFishingRod)) {
                uint64_t rod[4] = {0};
                if (call1(kN_IsWeaponAFishingRod, weapon, rod)) s.fishing = (rod[0] & 0xff) != 0;
            } else if (weapon == 0) {
                const uint64_t flags = 0;
                uint64_t armed[4] = {0};
                if (call_entity(kN_IsPedArmed, ped, &flags, 1, armed) && (armed[0] & 0xff) != 0) {
                    g_fishing_broken = true;
                    logf("state: the current-weapon command does not answer as expected; fishing detection off");
                }
            }
        }
    }

    // chapter: the game's story flow flags
    if (t - g_last_chapter >= kChapterMs) {
        g_last_chapter = t;
        const int ch = probe_chapter();
        g_chapter_cache = ch;
        g_chapter_cache_known = ch != 0;
        if (!g_chapter_logged) {
            g_chapter_logged = true;
            logf("state: chapter probes answer %d", ch);
        }
    }
    s.chapter = g_chapter_cache;
    s.chapter_known = g_chapter_cache_known;

    if (s.has_pos) {
        const area::Place p = area::locate(s.x, s.y);
        if (p.name) {
            snprintf(s.place, sizeof(s.place), "%s", p.name);
        }
        if (p.parent) {
            snprintf(s.parent, sizeof(s.parent), "%s", p.parent);
        }
    }
}

}  // namespace

void state_init(const Config* cfg) { g_cfg = cfg; }

void state_on_game_thread() {
    if (g_last_sample && now_ms() - g_last_sample < kSampleMs) return;
    AcquireSRWLockExclusive(&g_sample_lock);
    g_last_sample = now_ms();
    Snapshot s;
    sample(s);
    s.seq = g_snap.seq + 1;
    AcquireSRWLockExclusive(&g_snap_lock);
    g_snap = s;
    ReleaseSRWLockExclusive(&g_snap_lock);
    ReleaseSRWLockExclusive(&g_sample_lock);
}

void state_sample_direct() {
    AcquireSRWLockExclusive(&g_sample_lock);
    g_last_sample = now_ms();
    Snapshot s;
    sample(s);
    s.seq = g_snap.seq + 1;
    AcquireSRWLockExclusive(&g_snap_lock);
    g_snap = s;
    ReleaseSRWLockExclusive(&g_snap_lock);
    ReleaseSRWLockExclusive(&g_sample_lock);
}

bool state_snapshot(Snapshot& out) {
    AcquireSRWLockShared(&g_snap_lock);
    out = g_snap;
    ReleaseSRWLockShared(&g_snap_lock);
    return out.valid;
}

void state_shutdown() {}

}  // namespace lp
