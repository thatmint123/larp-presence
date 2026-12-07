// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
//
// Finding the title and calling its commands follows the method documented by
// worldsmith (github.com/worldsmithh/WorldSmithTrainerVI), GPL-3.0-or-later:
// scan .pdata for the command handles, spot each handle's native hash, then
// run our own work from one hooked handle so it stays on the game's script
// thread.  Credit: "worldsmith by worldsmithh".
#include "game.h"

#include "log.h"
#include "mem.h"
#include "state.h"

#include <psapi.h>

#include <cstring>
#include <unordered_map>
#include <vector>

namespace lp {
namespace {

const uint64_t kPlayerPedId = 0x6471F11FF69D8A77ull;

// Commands the tick can ride on, in the order they are tried.  A trainer that
// hooks the same command handler would fight over the same bytes, so we prefer
// ones nobody hooks (per-frame timers) and leave PLAYER_PED_ID for the mods
// that need it (worldsmith hooks exactly that one).
const uint64_t kHookCandidates[] = {
    // Only handlers whose first bytes are the standard prologue can take this
    // trampoline (256 of 6,820 on this build).  These are per-frame camera and
    // player queries, so the tick gets called often; trainers hook none of them.
    0xA7D6A859FDAD2D4Aull,  // GET_GAMEPLAY_CAM_ROT        (every frame)
    0xDAB18776640694A8ull,  // GET_CAM_ROT                 (every frame)
    0x13D4BE90ACAD1FDAull,  // GET_FINAL_RENDERED_CAM_COORD
    0x2DFE46C8D8A0DAA1ull,  // PLAYER::GET_PLAYER_PED
    0x650F4A03C4C6F56Cull,  // GET_CURRENT_PED_WEAPON_ENTITY_INDEX
    0x6471F11FF69D8A77ull,  // PLAYER_PED_ID  (last: trainers hook this one)
};

// The prologue every command handler starts with, and the 7 bytes the hook
// replaces with a jump (the 8th byte is left alone).
const uint8_t kPrologue[8] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83};
uint8_t kPatched[8] = {0};      // original bytes at the hook site
uintptr_t g_site = 0;
uintptr_t g_trampoline = 0;
bool g_hook = false;
LONG g_in_tick = 0;

std::unordered_map<uint64_t, uintptr_t> g_natives;

// Known title builds: CodeView GUID, age and SizeOfImage.  The Xbox Series
// build of 1.0.2.1 is the one this mod was written against; the exe named by
// larp's game-dir.txt is accepted too, so a game update keeps working as long
// as the natives table is where it was.
const BuildId kBuilds[] = {
    {{0xba, 0x12, 0x69, 0x2a, 0x4f, 0xeb, 0x7f, 0x42, 0x4c, 0x4c, 0x44, 0x20, 0x50, 0x44, 0x42, 0x2e}, 1,
     0x0b06d000},
};

bool read_exe_build(const std::wstring& path, BuildId& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = false;
    if (GetFileSizeEx(h, &size) && size.QuadPart > 0x1000) {
        std::vector<uint8_t> head((size_t)(size.QuadPart < (4 << 20) ? size.QuadPart : (4 << 20)));
        DWORD got = 0;
        if (ReadFile(h, head.data(), (DWORD)head.size(), &got, nullptr) && got > 0x400) {
            const uint8_t* d = head.data();
            if (d[0] == 'M' && d[1] == 'Z') {
                const uint32_t pe = *(const uint32_t*)(d + 0x3c);
                if (pe + 0x200 < got && *(const uint32_t*)(d + pe) == 0x00004550 &&
                    *(const uint16_t*)(d + pe + 0x18) == 0x20b) {
                    const uint32_t image = *(const uint32_t*)(d + pe + 24 + 56);
                    const uint32_t dbg_rva = *(const uint32_t*)(d + pe + 24 + 112 + 6 * 8);
                    const uint32_t dbg_size = *(const uint32_t*)(d + pe + 24 + 112 + 6 * 8 + 4);
                    // The debug directory is normally in the first headers+one section.
                    if (dbg_rva && dbg_size && dbg_rva + dbg_size < got) {
                        for (uint32_t k = 0; k + 28 <= dbg_size; k += 28) {
                            const uint8_t* e = d + dbg_rva + k;
                            if (*(const uint32_t*)(e + 12) != 2) continue;
                            const uint32_t cv_rva = *(const uint32_t*)(e + 20);
                            if (cv_rva + 24 > got) continue;
                            const uint8_t* cv = d + cv_rva;
                            if (*(const uint32_t*)cv != 0x53445352) continue;
                            std::memcpy(out.guid, cv + 4, 16);
                            out.age = *(const uint32_t*)(cv + 20);
                            out.size_of_image = image;
                            ok = true;
                            break;
                        }
                    }
                }
            }
        }
    }
    CloseHandle(h);
    return ok;
}

std::vector<BuildId> accepted_builds() {
    std::vector<BuildId> out;
    for (const BuildId& b : kBuilds) out.push_back(b);
    // larp writes the game folder to game-dir.txt in its package folder; the
    // mod lives in <package>\mods.
    const std::wstring root = home();
    std::wstring parent = root;
    const size_t slash = parent.find_last_of(L"\\/");
    if (slash != std::wstring::npos) parent.resize(slash);
    for (const std::wstring& dir : {root, parent}) {
        const std::wstring txt = join_path(dir, L"game-dir.txt");
        const std::string game_dir = trim(read_text_file(txt));
        if (game_dir.empty()) continue;
        std::wstring wide(game_dir.begin(), game_dir.end());
        std::wstring exe = join_path(wide, L"game_scarlett_master.exe");
        BuildId b{};
        if (read_exe_build(exe, b)) {
            out.push_back(b);
            logf("game: also accepting the build of %s (image %#x)", utf8(exe).c_str(), b.size_of_image);
        }
    }
    return out;
}

bool identify(uintptr_t base, const std::vector<BuildId>& builds, BuildId* found) {
    uint16_t mz = 0;
    if (!read_t(base, mz) || mz != 0x5a4d) return false;
    uint32_t pe_off = 0;
    if (!read_t(base + 0x3c, pe_off)) return false;
    const uintptr_t pe = base + pe_off;
    uint32_t sig = 0;
    uint16_t magic = 0;
    if (!read_t(pe, sig) || sig != 0x00004550) return false;
    if (!read_t(pe + 0x18, magic) || magic != 0x20b) return false;
    uint32_t image = 0;
    if (!read_t(pe + 24 + 56, image)) return false;
    uint32_t dbg_rva = 0, dbg_size = 0;
    if (!read_t(pe + 24 + 112 + 6 * 8, dbg_rva)) return false;
    if (!read_t(pe + 24 + 112 + 6 * 8 + 4, dbg_size)) return false;
    if (!dbg_rva || !dbg_size) return false;
    for (uint32_t k = 0; k < dbg_size / 28 && k < 16; k++) {
        const uintptr_t e = base + dbg_rva + (uintptr_t)k * 28;
        uint32_t type = 0;
        if (!read_t(e + 12, type) || type != 2) continue;
        uint32_t cv_rva = 0;
        if (!read_t(e + 20, cv_rva)) continue;
        const uintptr_t cv = base + cv_rva;
        uint32_t cv_sig = 0;
        if (!read_t(cv, cv_sig) || cv_sig != 0x53445352) continue;
        uint8_t guid[16];
        uint32_t age = 0;
        if (!read_mem(cv + 4, guid, 16) || !read_t(cv + 20, age)) continue;
        for (const BuildId& b : builds) {
            if (b.age == age && b.size_of_image == image && std::memcmp(b.guid, guid, 16) == 0) {
                if (found) *found = b;
                return true;
            }
        }
        return false;  // a PE with a CodeView entry, but not the build we know
    }
    return false;
}

bool section(const GameImage& g, const char* name, uint32_t& rva, uint32_t& size) {
    uint32_t pe_off = 0;
    if (!read_t(g.base + 0x3c, pe_off)) return false;
    const uintptr_t pe = g.base + pe_off;
    uint16_t nsec = 0, optsz = 0;
    if (!read_t(pe + 6, nsec) || !read_t(pe + 20, optsz)) return false;
    for (uint16_t i = 0; i < nsec; i++) {
        const uintptr_t o = pe + 24 + optsz + (uintptr_t)i * 40;
        uint8_t head[8];
        if (!read_mem(o, head, 8)) return false;
        if (std::memcmp(head, name, std::strlen(name)) != 0) continue;
        if (!read_t(o + 8, size) || !read_t(o + 12, rva)) return false;
        return true;
    }
    return false;
}

size_t scan_natives(const GameImage& g) {
    g_natives.clear();
    if (!g.text_rva) return 0;
    uint32_t pe_off = 0;
    if (!read_t(g.base + 0x3c, pe_off)) return 0;
    const uintptr_t pe = g.base + pe_off;
    uint32_t pdata_rva = 0, pdata_size = 0;
    if (!read_t(pe + 24 + 112 + 3 * 8, pdata_rva) || !read_t(pe + 24 + 112 + 3 * 8 + 4, pdata_size)) return 0;
    if (!pdata_rva || !pdata_size) return 0;

    const uint64_t text_lo = g.base + g.text_rva;
    const uint64_t text_hi = text_lo + g.text_size;

    // Read .pdata in chunks and walk the 12-byte RUNTIME_FUNCTION entries.
    // The chunk is a whole number of entries so no entry is ever split.
    std::vector<uint8_t> chunk;
    chunk.resize(12 * 5460);
    size_t inserted = 0;
    size_t dup = 0;
    std::vector<uint64_t> duplicates;

    const uintptr_t table = g.base + pdata_rva;
    for (uint32_t off = 0; off + 12 <= pdata_size; off += (uint32_t)chunk.size()) {
        const uint32_t want = (pdata_size - off < chunk.size()) ? (pdata_size - off) : (uint32_t)chunk.size();
        if (!read_mem(table + off, chunk.data(), want)) break;
        for (uint32_t k = 0; k + 12 <= want; k += 12) {
            const uint32_t begin_rva = *(const uint32_t*)(chunk.data() + k);
            const uint32_t end_rva = *(const uint32_t*)(chunk.data() + k + 4);
            if (end_rva <= begin_rva || end_rva - begin_rva < 0x10) continue;
            const uint64_t begin = g.base + begin_rva;
            const uint64_t end = g.base + end_rva;
            if (begin < text_lo || end > text_hi) continue;
            uint8_t body[0x50];
            const uint32_t len = (end_rva - begin_rva < sizeof(body)) ? (end_rva - begin_rva) : (uint32_t)sizeof(body);
            if (!read_mem(begin, body, len)) continue;

            int q = -1;
            for (uint32_t i = 0; i + 4 <= len; i++) {
                if (body[i] == 0x83 && body[i + 1] == 0x79 && body[i + 2] == 0x10 && body[i + 3] == 0x00) {
                    q = (int)i;
                    break;
                }
            }
            if (q < 0) continue;

            bool have_target = false;
            uint64_t target = 0;
            for (uint32_t i = (uint32_t)q + 4; i < (uint32_t)q + 16 && i + 6 < len; i++) {
                if (body[i] == 0x78) {
                    target = begin + i + 2 + (uint64_t)(int64_t)(int8_t)body[i + 1];
                    have_target = true;
                    break;
                }
                if (body[i] == 0x0f && body[i + 1] == 0x88) {
                    const int32_t rel = *(const int32_t*)(body + i + 2);
                    target = begin + i + 6 + (uint64_t)(int64_t)rel;
                    have_target = true;
                    break;
                }
            }
            if (!have_target || target < text_lo || target + 24 > text_hi) continue;

            uint8_t code[24];
            if (!read_mem(target, code, sizeof(code))) continue;
            for (uint32_t i = 0; i + 10 <= sizeof(code) && i < 14; i++) {
                if ((code[i] == 0x48 || code[i] == 0x49) && code[i + 1] >= 0xb8 && code[i + 1] <= 0xbf) {
                    const uint64_t hash = *(const uint64_t*)(code + i + 2);
                    if (hash == 0) break;
                    auto it = g_natives.find(hash);
                    if (it != g_natives.end()) {
                        if (it->second != begin) {
                            duplicates.push_back(hash);
                            dup++;
                        }
                    } else {
                        g_natives.emplace(hash, (uintptr_t)begin);
                        inserted++;
                    }
                    break;
                }
            }
        }
    }
    for (uint64_t h : duplicates) {
        // A hash with two handlers is ambiguous; drop it rather than guess.
        auto it = g_natives.find(h);
        if (it != g_natives.end()) {
            g_natives.erase(it);
            inserted = inserted ? inserted - 1 : 0;
        }
    }
    logf("natives: %zu hashes bound (%zu ambiguous dropped) from .pdata %#x (%#x bytes)", inserted, dup,
         pdata_rva, pdata_size);
    return inserted;
}

uintptr_t alloc_near(uintptr_t target) {
    const uintptr_t start = target & ~(uintptr_t)0xffff;
    for (uintptr_t k = 1; k < 16000; k++) {
        if (k * 0x10000 > start) break;
        const uintptr_t at = start - k * 0x10000;
        void* p = VirtualAlloc((void*)at, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (p) return (uintptr_t)p;
    }
    return 0;
}

void put64(std::vector<uint8_t>& c, uint64_t v) {
    for (int i = 0; i < 8; i++) c.push_back((uint8_t)(v >> (8 * i)));
}

bool store_code(uintptr_t at, const uint8_t* bytes, size_t n) {
    DWORD old = 0;
    if (!VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    std::memcpy((void*)at, bytes, n);
    VirtualProtect((void*)at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
    return true;
}

}  // namespace

bool game_locate(GameImage& out, std::string& why) {
    const std::vector<BuildId> builds = accepted_builds();
    why.clear();

    auto try_base = [&](uintptr_t base) -> bool {
        if (!identify(base, builds, nullptr)) return false;
        GameImage g;
        g.base = base;
        uint32_t rva = 0, size = 0;
        if (!section(g, ".text", rva, size)) return false;
        g.text_rva = rva;
        g.text_size = size;
        BuildId found{};
        identify(base, builds, &found);
        g.size_of_image = found.size_of_image;
        g.ok = true;
        out = g;
        return true;
    };

    HMODULE mods[2048];
    DWORD needed = 0;
    if (EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &needed)) {
        const size_t n = needed / sizeof(HMODULE);
        for (size_t i = 0; i < n && i < 2048; i++) {
            if (try_base((uintptr_t)mods[i])) return true;
        }
    }

    // larp maps the title image by hand, so look for it among the committed
    // regions instead of the module list.
    uintptr_t at = 0x10000;
    while (at < (uintptr_t)0x7fff'ffff'0000ull) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery((LPCVOID)at, &mbi, sizeof(mbi)) == 0) break;
        const uintptr_t base = (uintptr_t)mbi.BaseAddress;
        const uintptr_t size = (uintptr_t)mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) == 0 &&
            (base & 0xffff) == 0 && size > 0) {
            if (try_base(base)) return true;
        }
        at = base + (size ? size : 0x1000);
        if (at <= base) break;
    }
    why = "the title's image was not found in this process";
    return false;
}

bool natives_scan(const GameImage& g, size_t& count) {
    count = scan_natives(g);
    return count > 0;
}

bool native_known(uint64_t hash) { return g_natives.find(hash) != g_natives.end(); }

const std::unordered_map<uint64_t, uintptr_t>& natives_all() { return g_natives; }

bool native_address(uint64_t hash, uintptr_t& at) {
    auto it = g_natives.find(hash);
    if (it == g_natives.end()) return false;
    at = it->second;
    return true;
}

bool native_call(uint64_t hash, const uint64_t* args, int argc, uint64_t* ret, int retc) {
    auto it = g_natives.find(hash);
    if (it == g_natives.end()) return false;
    struct Ctx {
        uint64_t* args;
        uint64_t* ret;
        int32_t argc;
        int32_t retc;
    };
    uint64_t a[24] = {0};
    uint64_t r[16] = {0};
    if (argc > 24) argc = 24;
    if (argc > 0 && args) std::memcpy(a, args, sizeof(uint64_t) * (size_t)argc);
    if (retc < 0) retc = 0;
    if (retc > 16) retc = 16;
    Ctx ctx{a, r, argc, retc};
    using Fn = void (*)(Ctx*);
    ((Fn)it->second)(&ctx);
    if (ret) std::memcpy(ret, r, sizeof(uint64_t) * (size_t)retc);
    return true;
}

extern "C" void larp_presence_tick();

bool hook_install(const GameImage& g) {
    if (g_hook) return true;
    for (uint64_t hash : kHookCandidates) {
        auto it = g_natives.find(hash);
        if (it == g_natives.end()) continue;
        uint8_t head[8];
        if (!read_mem(it->second, head, sizeof(head)) || std::memcmp(head, kPrologue, sizeof(kPrologue)) != 0) {
            // another mod got there first (or this build's handler differs)
            logf("hook: command %016llx cannot take the hook (different prologue or another mod); trying the next",
                 (unsigned long long)hash);
            continue;
        }
        if (hook_install_at(it->second, kPrologue)) {
            logf("hook: riding on command %016llx (%s)", (unsigned long long)hash,
                 hash == kPlayerPedId ? "PLAYER_PED_ID" : "timer/state command");
            return true;
        }
    }
    logf("hook: no command handler was free; the mod will not read the game");
    return false;
}

bool hook_install_at(uintptr_t site, const uint8_t prologue[8]) {
    if (g_hook) return true;
    uint8_t head[8];
    if (!read_mem(site, head, sizeof(head)) || std::memcmp(head, prologue, 8) != 0) {
        logf("hook: unexpected bytes at %#llx; not hooking", (unsigned long long)site);
        return false;
    }
    const uintptr_t tramp = alloc_near(site);
    if (!tramp) {
        logf("hook: no executable memory near %#llx", (unsigned long long)site);
        return false;
    }

    // Same shape as worldsmith's trampoline: keep the registers and xmm
    // state, run our tick, replay the 7 bytes the jump replaced, go back.
    std::vector<uint8_t> c;
    const uint8_t pro[] = {0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53};
    c.insert(c.end(), pro, pro + sizeof(pro));
    const uint8_t sub60[] = {0x48, 0x83, 0xec, 0x60};
    c.insert(c.end(), sub60, sub60 + 4);
    for (uint8_t n = 0; n < 6; n++) {
        const uint8_t m[] = {0xf3, 0x0f, 0x7f, (uint8_t)(0x44 | (n << 3)), 0x24, (uint8_t)(n * 0x10)};
        c.insert(c.end(), m, m + 6);
    }
    const uint8_t sub20[] = {0x48, 0x83, 0xec, 0x20};
    c.insert(c.end(), sub20, sub20 + 4);
    c.push_back(0x48);
    c.push_back(0xb8);
    put64(c, (uint64_t)(uintptr_t)&larp_presence_tick);
    const uint8_t call_rax[] = {0xff, 0xd0};
    c.insert(c.end(), call_rax, call_rax + 2);
    const uint8_t add20[] = {0x48, 0x83, 0xc4, 0x20};
    c.insert(c.end(), add20, add20 + 4);
    for (uint8_t n = 0; n < 6; n++) {
        const uint8_t m[] = {0xf3, 0x0f, 0x6f, (uint8_t)(0x44 | (n << 3)), 0x24, (uint8_t)(n * 0x10)};
        c.insert(c.end(), m, m + 6);
    }
    const uint8_t add60[] = {0x48, 0x83, 0xc4, 0x60};
    c.insert(c.end(), add60, add60 + 4);
    const uint8_t pops[] = {0x41, 0x5b, 0x41, 0x5a, 0x41, 0x59, 0x41, 0x58, 0x5a, 0x59, 0x58};
    c.insert(c.end(), pops, pops + sizeof(pops));
    // the prologue the jump overwrote
    c.insert(c.end(), kPrologue, kPrologue + 7);
    const uint8_t jmp[] = {0xff, 0x25, 0, 0, 0, 0};
    c.insert(c.end(), jmp, jmp + sizeof(jmp));
    put64(c, (uint64_t)(site + 7));

    std::memcpy((void*)tramp, c.data(), c.size());
    DWORD old = 0;
    if (!VirtualProtect((void*)tramp, c.size(), PAGE_EXECUTE_READ, &old)) {
        logf("hook: trampoline not executable");
        VirtualFree((void*)tramp, 0, MEM_RELEASE);
        return false;
    }

    std::memcpy(kPatched, head, 8);
    uint8_t patch[8];
    std::memcpy(patch, head, 8);
    const int64_t delta = (int64_t)tramp - (int64_t)(site + 5);
    if (delta < INT32_MIN || delta > INT32_MAX) {
        logf("hook: trampoline out of reach");
        VirtualFree((void*)tramp, 0, MEM_RELEASE);
        return false;
    }
    patch[0] = 0xe9;
    const int32_t rel = (int32_t)delta;
    std::memcpy(patch + 1, &rel, 4);
    patch[5] = 0x90;
    patch[6] = 0x90;

    if (!store_code(site, patch, 7)) {
        logf("hook: could not write the jump at %#llx", (unsigned long long)site);
        VirtualFree((void*)tramp, 0, MEM_RELEASE);
        return false;
    }
    g_site = site;
    g_trampoline = tramp;
    g_hook = true;
    logf("hook: installed at PLAYER_PED_ID handler %#llx, trampoline %#llx", (unsigned long long)site,
         (unsigned long long)tramp);
    return true;
}

void hook_remove() {
    if (!g_hook) return;
    store_code(g_site, kPatched, 7);
    std::memcpy(kPatched, "\0\0\0\0\0\0\0\0", 8);
    Sleep(50);
    while (InterlockedCompareExchange(&g_in_tick, 1, 1) != 0) Sleep(5);
    if (g_trampoline) VirtualFree((void*)g_trampoline, 0, MEM_RELEASE);
    g_trampoline = 0;
    g_site = 0;
    g_hook = false;
    logf("hook: removed");
}

bool hook_alive() { return g_hook; }

}  // namespace lp

// Called from the trampoline on the game's script thread.
extern "C" void __cdecl larp_presence_tick() {
    if (InterlockedCompareExchange(&lp::g_in_tick, 1, 0) != 0) return;
    lp::state_on_game_thread();
    InterlockedExchange(&lp::g_in_tick, 0);
}
