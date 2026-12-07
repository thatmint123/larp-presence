// Measures what the mod's own data structures cost and how long the place
// lookup takes, so the numbers in the docs are real ones.
#include "../src/area.h"
#include "../src/game.h"
#include "../src/log.h"

#include <windows.h>
#include <psapi.h>

#include <chrono>
#include <cstdio>

static size_t private_bytes() {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&counters, sizeof(counters))) return 0;
    return (size_t)counters.PrivateUsage;
}

static size_t image_size(const char* exe) {
    wchar_t wide[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, exe, -1, wide, MAX_PATH);
    HANDLE h = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return 0;
    uint8_t head[0x400];
    DWORD got = 0;
    ReadFile(h, head, sizeof(head), &got, nullptr);
    CloseHandle(h);
    if (got < 0x200) return 0;
    const uint32_t pe = *(uint32_t*)(head + 0x3c);
    return *(uint32_t*)(head + pe + 24 + 56);  // SizeOfImage
}

int main(int argc, char** argv) {
    lp::log_open(false);
    const size_t base = private_bytes();

    // The command table the mod builds in the process (the game image itself is
    // larp's, so it is not counted here).
    if (argc > 1) {
        wchar_t exe[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, argv[1], -1, exe, MAX_PATH);
        HMODULE image = LoadLibraryExW(exe, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        if (image) {
            lp::GameImage g;
            std::string why;
            if (lp::game_locate(g, why)) {
                const size_t before_scan = private_bytes();
                size_t count = 0;
                lp::natives_scan(g, count);
                const size_t after_scan = private_bytes();
                printf("command table: %zu entries, %zu KB of heap\n", count, (after_scan - before_scan) / 1024);
            }
            FreeLibrary(image);
        }
    }

    // The place lookup: one call per sample, ten samples a second.
    const int n = 200000;
    volatile float sink = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < n; i++) {
        const float x = -5000.0f + (float)(i % 10000) * 0.9f;
        const float y = -6000.0f + (float)((i * 7) % 15000) * 0.9f;
        const area::Place p = area::locate(x, y);
        if (p.name) sink += (float)p.name[0];
    }
    const auto stop = std::chrono::steady_clock::now();
    const double us = std::chrono::duration<double, std::micro>(stop - start).count() / n;
    printf("place lookup: %.2f us per call (%.0f calls/s on one core)\n", us, 1e6 / us);

    const size_t after = private_bytes();
    printf("mod heap in this test process: %zu KB\n", (after - base) / 1024);
    printf("dll image size: %zu KB\n", image_size(argc > 2 ? argv[2] : "dist/larp-presence.dll") / 1024);
    return 0;
}
