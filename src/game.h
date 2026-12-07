// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include <cstdint>
#include <unordered_map>
#include <string>

namespace lp {

struct GameImage {
    uintptr_t base = 0;
    uint32_t size_of_image = 0;
    uint32_t text_rva = 0;
    uint32_t text_size = 0;
    bool ok = false;
};

struct BuildId {
    uint8_t guid[16];
    uint32_t age;
    uint32_t size_of_image;
};

// Finds the title's image mapped into this process (larp maps it, so it is not
// an ordinary module).  Accepts the builds listed in game.cpp and, when larp's
// game-dir.txt is next to the mod, whatever build that exe on disk is.
bool game_locate(GameImage& out, std::string& why);

// Reads the natives table out of the title (hash -> handler), the way the
// game's own dispatch table is laid out in .pdata.
bool natives_scan(const GameImage& g, size_t& count);
bool native_known(uint64_t hash);
bool native_address(uint64_t hash, uintptr_t& at);
const std::unordered_map<uint64_t, uintptr_t>& natives_all();
bool native_call(uint64_t hash, const uint64_t* args, int argc, uint64_t* ret, int retc = 4);

// Installs the hook at a given handler (the test uses this to run the exact
// trampoline against a function it owns).
bool hook_install_at(uintptr_t site, const uint8_t prologue[8]);

// Runs a callback on the game's script thread by hooking one native handler.
bool hook_install(const GameImage& g);
void hook_remove();
bool hook_alive();

}  // namespace vp
