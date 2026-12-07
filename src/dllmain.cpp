// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
//
// larp loads every DLL in its mods folder; the title runs in the same process,
// so this module reads the game's own state and talks to the local Discord
// client over its pipe.  Nothing here writes to the game.
#include "config.h"
#include "discord.h"
#include "game.h"
#include "log.h"
#include "presence.h"
#include "state.h"

#include <windows.h>

#include <ctime>
#include <string>

#define LP_VERSION "0.2.0"

namespace lp {
namespace {

Config g_cfg;
Discord g_discord;
HANDLE g_thread = nullptr;
volatile LONG g_stop = 0;
GameImage g_game;
Presence g_last;
bool g_have_last = false;
FILETIME g_ini_stamp{};
uint64_t g_last_config_check = 0;
int64_t g_session_start = 0;  // first moment in the world: the "played" clock

bool ini_stamp(FILETIME& out) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(join_path(home(), L"larp-presence.ini").c_str(), GetFileExInfoStandard, &data)) return false;
    out = data.ftLastWriteTime;
    return true;
}
uint64_t g_last_sent = 0;
uint64_t g_last_connect = 0;
uint64_t g_last_wait_log = 0;
uint64_t g_last_hook_try = 0;
uint64_t g_last_debug = 0;

int g_connect_failures = 0;

DWORD WINAPI worker(void*);

void startup() {
    log_open(true);
    logf("larp-presence %s", LP_VERSION);
    config_load(g_cfg);
    state_init(&g_cfg);
    logf("config: app_id=%s, update %d ms, show character=%d chapter=%d activity=%d location=%d",
         g_cfg.app_id.empty() ? "(unset)" : g_cfg.app_id.c_str(), g_cfg.update_ms, (int)g_cfg.show_character,
         (int)g_cfg.show_chapter, (int)g_cfg.show_activity, (int)g_cfg.show_location);
    if (!g_cfg.enabled) logf("config: presence is off (enabled = 0)");
    if (g_cfg.app_id.empty()) {
        logf("config: no app_id yet.  Make a Discord application (Developer Portal), put its Application ID "
             "in larp-presence.ini and restart the game.  See README.md.");
    }
    g_thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
}

void ensure_connected() {
    if (g_discord.connected() || g_cfg.app_id.empty()) return;
    const uint64_t now = now_ms();
    if (g_last_connect && now - g_last_connect < 10000) return;
    g_last_connect = now;
    if (g_discord.connect(g_cfg.app_id)) {
        g_connect_failures = 0;
    } else if (++g_connect_failures == 1 || g_connect_failures % 12 == 0) {
        logf("discord: not reachable (is the Discord desktop app running?); attempt %d", g_connect_failures);
    }
}

void publish(const Snapshot& s) {
    const int64_t now_unix = (int64_t)time(nullptr);
    Presence p;
    if (!presence_build(g_cfg, s, now_unix, p)) return;

    const bool changed = !g_have_last || p.key != g_last.key;
    if (g_cfg.timer != "activity" && g_session_start > 0) {
        // One clock for the session: moving between places or changing what you
        // are doing no longer restarts it.
        p.start_unix = g_session_start;
    } else if (!changed) {
        p.start_unix = g_last.start_unix;
    }
    const uint64_t now = now_ms();
    const bool due = changed || (now - g_last_sent) >= 120000;
    if (!due) return;
    if (g_last_sent && now - g_last_sent < (uint64_t)g_cfg.min_update_ms) return;

    ensure_connected();
    if (!g_discord.connected()) return;
    const std::string json = presence_json(p);
    if (g_cfg.debug) logf("presence json: %s", json.c_str());
    if (g_discord.set_activity(json)) {
        if (changed || g_cfg.debug) {
            logf("presence: %s | %s", p.details.c_str(), p.state.c_str());
        }
        g_last = p;
        g_have_last = true;
        g_last_sent = now;
    }
}

DWORD WINAPI worker(void*) {
    logf("worker: waiting for the title");
    
    while (InterlockedCompareExchange(&g_stop, 0, 0) == 0) {
        const uint64_t now = now_ms();
        if (!g_cfg.enabled) {
            Sleep(1000);
            continue;
        }

        if (!g_game.ok) {
            std::string why;
            if (game_locate(g_game, why)) {
                logf("game: found at %#llx (image %#x)", (unsigned long long)g_game.base, g_game.size_of_image);
                size_t count = 0;
                if (natives_scan(g_game, count)) {
                    hook_install(g_game);
                } else {
                    logf("game: no native hashes found; the title build may have changed");
                }
            } else {
                if (!g_last_wait_log || now - g_last_wait_log > 30000) {
                    g_last_wait_log = now;
                    logf("game: %s; still waiting", why.c_str());
                }
                Sleep(1000);
                continue;
            }
        }

        // larp-presence.ini can be edited while the game runs: pick it up within a
        // couple of seconds instead of asking for a restart.
        if (!g_last_config_check || now - g_last_config_check >= 2000) {
            g_last_config_check = now;
            FILETIME stamp{};
            if (ini_stamp(stamp) && CompareFileTime(&stamp, &g_ini_stamp) != 0) {
                const bool first = g_ini_stamp.dwLowDateTime == 0 && g_ini_stamp.dwHighDateTime == 0;
                g_ini_stamp = stamp;
                if (!first) {
                    Config next;
                    config_load(next);
                    const bool app_changed = next.app_id != g_cfg.app_id;
                    g_cfg = next;
                    state_init(&g_cfg);
                    if (app_changed) {
                        g_discord.close();
                        g_last_connect = 0;
                        g_connect_failures = 0;
                    }
                    g_have_last = false;  // send it again with the new settings
                    logf("config: reloaded");
                }
            }
        }

        if (!hook_alive()) {
            // The scan is done; the hook may have missed because the image was
            // still starting.  Try again now and then.
            if (!g_last_hook_try || now - g_last_hook_try > 10000) {
                g_last_hook_try = now;
                hook_install(g_game);
            }
            if (!hook_alive() && g_cfg.allow_direct_calls) {
                state_sample_direct();
            }
        }

        Snapshot s;
        state_snapshot(s);
        if (s.valid && g_session_start == 0) {
            g_session_start = (int64_t)time(nullptr);
            logf("presence: session clock started");
        }
        publish(s);

        if (g_cfg.debug && now - g_last_debug >= 15000) {
            g_last_debug = now;
            logf("state: valid=%d char=%08x chapter=%d pos=(%.0f, %.0f) vehicle=%d class=%d speed=%.0f "
                 "mission=%d dist=%.0f hud=%d cut=%d switch=%d swim=%d combat=%d phone=%d fish=%d wanted=%d place=%s/%s",
                 (int)s.valid, s.character_hash, s.chapter, s.x, s.y, (int)s.in_vehicle, s.vehicle_class, s.speed,
                 (int)s.in_mission, s.mission_dist, (int)s.mission_hud, (int)s.cutscene, (int)s.switching,
                 (int)s.swimming, (int)s.combat, (int)s.phone, (int)s.fishing, s.wanted, s.place, s.parent);
        }

        g_discord.pump();
        const int wait = g_cfg.update_ms < 250 ? 250 : g_cfg.update_ms;
        for (int slept = 0; slept < wait; slept += 100) {
            if (InterlockedCompareExchange(&g_stop, 0, 0) != 0) break;
            Sleep(100);
        }

    }
    logf("worker: stopping");
    return 0;
}

}  // namespace

void shutdown() {
    if (InterlockedExchange(&g_stop, 1) == 0) {
        if (g_thread) {
            WaitForSingleObject(g_thread, 2000);
            CloseHandle(g_thread);
            g_thread = nullptr;
        }
    }
    g_discord.close();
}

}  // namespace lp

namespace {

std::wstring dll_folder(HINSTANCE inst) {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(inst, path, MAX_PATH);
    std::wstring dir(path, n);
    const size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir.resize(slash);
    return dir;
}

}  // namespace

static const char kNotice[] =
    "larp-presence, GPL-3.0-or-later. Methods, command names and calling shapes from worldsmith "
    "by worldsmithh and the worldsmith contributors (GPL-3.0-or-later): "
    "https://github.com/worldsmithh/WorldSmithTrainerVI - credited in NOTICE.md. "
    "Command and area data from the community hash database by NotHGM (MIT); its notice is in "
    "NOTICE.md";

extern "C" __declspec(dllexport) const char* larp_presence_notice() { return kNotice; }

extern "C" __declspec(dllexport) void larp_presence_stop() { lp::shutdown(); }

extern "C" __declspec(dllexport) int larp_presence_version() { return 1; }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        // PRESENCE_HOME lets a test (or a unusual layout) keep the config and log elsewhere.
        wchar_t alt[MAX_PATH];
        DWORD alt_len = GetEnvironmentVariableW(L"PRESENCE_HOME", alt, MAX_PATH);
        if (alt_len == 0) alt_len = GetEnvironmentVariableW(L"VI_PRESENCE_HOME", alt, MAX_PATH);
        lp::set_home(alt_len > 0 && alt_len < MAX_PATH ? std::wstring(alt, alt_len) : dll_folder(inst));
        lp::startup();
    } else if (reason == DLL_PROCESS_DETACH) {
        if (reserved == nullptr) {
            // FreeLibrary: put the game's bytes back, then stop the worker.
            lp::hook_remove();
            lp::shutdown();
        } else {
            // Process exit: the image may already be gone; leave it be.
            lp::logf("larp-presence: process exit");
        }
    }
    return TRUE;
}
