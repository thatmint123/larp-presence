// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace lp {

// Reads memory of this process only when every page of the range is committed
// and readable.  Never faults on a bad address.
bool read_mem(uintptr_t addr, void* out, size_t n);

template <typename T>
bool read_t(uintptr_t addr, T& out) {
    return read_mem(addr, &out, sizeof(T));
}

inline bool read_u8(uintptr_t addr, uint8_t& out) { return read_t(addr, out); }
inline bool read_u16(uintptr_t addr, uint16_t& out) { return read_t(addr, out); }
inline bool read_u32(uintptr_t addr, uint32_t& out) { return read_t(addr, out); }
inline bool read_u64(uintptr_t addr, uint64_t& out) { return read_t(addr, out); }
inline bool read_f32(uintptr_t addr, float& out) { return read_t(addr, out); }

bool readable(uintptr_t addr, size_t n);
bool executable(uintptr_t addr, size_t n);

}  // namespace vp
