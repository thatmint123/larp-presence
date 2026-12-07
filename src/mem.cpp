// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#include "mem.h"

#include <windows.h>

namespace lp {
namespace {

constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                            PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

struct Region {
    uintptr_t base;
    uintptr_t end;
    DWORD protect;
};

// The scans walk .text and the natives table; a tiny cache keeps the
// VirtualQuery traffic down while they do.
Region g_cache[4];
SRWLOCK g_cache_lock = SRWLOCK_INIT;
int g_cache_next = 0;

bool cached_region(uintptr_t addr, Region& out) {
    AcquireSRWLockShared(&g_cache_lock);
    bool found = false;
    for (const Region& r : g_cache) {
        if (r.base && addr >= r.base && addr < r.end) {
            out = r;
            found = true;
            break;
        }
    }
    ReleaseSRWLockShared(&g_cache_lock);
    if (found) return true;

    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    Region r{(uintptr_t)mbi.BaseAddress, (uintptr_t)mbi.BaseAddress + mbi.RegionSize, mbi.Protect};
    if (r.end <= addr) return false;
    AcquireSRWLockExclusive(&g_cache_lock);
    g_cache[g_cache_next] = r;
    g_cache_next = (g_cache_next + 1) % 4;
    ReleaseSRWLockExclusive(&g_cache_lock);
    out = r;
    return true;
}

}  // namespace

bool readable(uintptr_t addr, size_t n) {
    if (addr == 0 || n == 0) return false;
    uintptr_t at = addr;
    const uintptr_t last = addr + n;
    while (at < last) {
        Region r{};
        if (!cached_region(at, r)) return false;
        if ((r.protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) return false;
        if ((r.protect & kReadable) == 0) return false;
        if (r.end <= at) return false;
        at = r.end;
    }
    return true;
}

bool executable(uintptr_t addr, size_t n) {
    Region r{};
    if (!cached_region(addr, r)) return false;
    if ((r.protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) return false;
    return (r.protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

bool read_mem(uintptr_t addr, void* out, size_t n) {
    if (!out || n == 0) return false;
    if (!readable(addr, n)) return false;
    std::memcpy(out, (const void*)addr, n);
    return true;
}

}  // namespace lp
