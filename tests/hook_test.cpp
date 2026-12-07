// Runs the mod's real hook trampoline against a function the test owns: the
// prologue the game's command handlers use, a counter in the body, and the
// epilogue.  Calls it from another thread and checks the counter and that the
// game-thread tick ran, which is exactly what the trampoline must get right.
#include "../src/game.h"
#include "../src/log.h"
#include "../src/state.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <thread>

static LONG WINAPI on_crash(EXCEPTION_POINTERS* info) {
    const auto* rec = info->ExceptionRecord;
    printf("CRASH code=%#lx at %p (site %p)\n", (unsigned long)rec->ExceptionCode, rec->ExceptionAddress,
           (void*)rec->ExceptionInformation[1]);
    fflush(stdout);
    ExitProcess(3);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main() {
    SetUnhandledExceptionFilter(on_crash);
    vp::log_open(false);
    vp::Config cfg;
    cfg.app_id = "";
    vp::state_init(&cfg);

    // An executable page for the fake handler and its counter.
    uint8_t* page = (uint8_t*)VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!page) {
        printf("hook_test: no page\n");
        return 2;
    }
    uint8_t* site = page + 0x40;
    uint32_t* counter = (uint32_t*)(page + 0x200);

    // 56 57 53 48 83 ec 30  (the prologue the hook replaces)
    // 83 05 <disp32> 01     add dword [rip+disp], 1
    // 48 83 c4 30           add rsp, 0x30
    // 5b 5f 5e c3           pop rbx, pop rdi, pop rsi, ret
    const uint8_t code[] = {
        0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83, 0x05, 0, 0, 0, 0, 0x01,
        0x48, 0x83, 0xc4, 0x30, 0x5b, 0x5f, 0x5e, 0xc3,
    };
    std::memcpy(site, code, sizeof(code));
    const int32_t disp = (int32_t)((uint8_t*)counter - (site + 7 + 7));  // add [rip+d],1 is 7 bytes
    std::memcpy(site + 9, &disp, 4);

    uint8_t prologue[8] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83};
    if (!vp::hook_install_at((uintptr_t)site, prologue)) {
        printf("hook_test: hook_install_at refused\n");
        return 1;
    }

    void (*fn)() = (void (*)())(void*)site;
    std::thread t([&] {
        for (int i = 0; i < 1000; i++) fn();
    });
    t.join();

    printf("calls survived: counter=%u (expected 1000)\n", *counter);

    vp::Snapshot snap;
    const bool valid = vp::state_snapshot(snap);
    printf("tick ran on the game thread: seq=%llu valid=%d\n", (unsigned long long)snap.seq, (int)valid);

    vp::hook_remove();
    fn();
    printf("after the hook is removed: counter=%u (expected 1001)\n", *counter);

    const uint32_t after_remove = *counter;
    const bool ok = after_remove == 1001 && snap.seq > 0;
    VirtualFree(page, 0, MEM_RELEASE);
    printf("%s\n", ok ? "hook test ok" : "HOOK TEST FAILED");
    return ok ? 0 : 1;
}
