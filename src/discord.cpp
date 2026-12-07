// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#include "discord.h"

#include "log.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace lp {
namespace {

constexpr int kOpHandshake = 0;
constexpr int kOpFrame = 1;
constexpr int kOpClose = 2;
constexpr int kOpPing = 3;
constexpr int kOpPong = 4;

bool read_exact(void* pipe, void* out, size_t n, int wait_ms) {
    HANDLE h = (HANDLE)pipe;
    char* p = (char*)out;
    size_t got = 0;
    const DWORD deadline = GetTickCount() + (DWORD)wait_ms;
    while (got < n) {
        DWORD avail = 0;
        if (!PeekNamedPipe(h, nullptr, 0, nullptr, &avail, nullptr)) return false;
        if (avail == 0) {
            if ((int)(deadline - GetTickCount()) <= 0) return false;
            Sleep(5);
            continue;
        }
        DWORD chunk = 0;
        const DWORD want = (DWORD)((n - got) < (size_t)avail ? (n - got) : (size_t)avail);
        if (!ReadFile(h, p + got, want, &chunk, nullptr) || chunk == 0) return false;
        got += chunk;
    }
    return true;
}

}  // namespace

Discord::~Discord() { close(); }

bool Discord::open_pipe() {
    // A test or an unusual setup can name the pipe; otherwise ask pipes 0..9.
    const char* forced = getenv("PRESENCE_PIPE");
    if (!forced || !*forced) forced = getenv("VI_PRESENCE_PIPE");
    if (forced) {
        if (*forced) {
            wchar_t path[256];
            swprintf(path, 256, L"\\\\.\\pipe\\%hs", forced);
            HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) return false;
            pipe_ = h;
            return true;
        }
    }
    for (int i = 0; i < 10; i++) {
        wchar_t path[64];
        swprintf(path, 64, L"\\\\.\\pipe\\discord-ipc-%d", i);
        HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            pipe_ = h;
            return true;
        }
    }
    return false;
}

bool Discord::write_frame(int op, const std::string& payload) {
    if (!pipe_) return false;
    uint8_t head[8];
    const uint32_t o = (uint32_t)op;
    const uint32_t len = (uint32_t)payload.size();
    std::memcpy(head, &o, 4);
    std::memcpy(head + 4, &len, 4);
    DWORD wrote = 0;
    if (!WriteFile((HANDLE)pipe_, head, 8, &wrote, nullptr) || wrote != 8) return false;
    if (len) {
        if (!WriteFile((HANDLE)pipe_, payload.data(), len, &wrote, nullptr) || wrote != len) return false;
    }
    return true;
}

bool Discord::read_frame(int& op, std::string& payload, int wait_ms) {
    uint8_t head[8];
    if (!read_exact(pipe_, head, 8, wait_ms)) return false;
    uint32_t o = 0, len = 0;
    std::memcpy(&o, head, 4);
    std::memcpy(&len, head + 4, 4);
    if (len > (1 << 20)) return false;
    payload.resize(len);
    if (len && !read_exact(pipe_, payload.data(), len, wait_ms)) return false;
    op = (int)o;
    return true;
}

bool Discord::await_ready(int wait_ms) {
    const DWORD deadline = GetTickCount() + (DWORD)wait_ms;
    while (GetTickCount() < deadline) {
        int op = 0;
        std::string payload;
        if (!read_frame(op, payload, 200)) continue;
        if (op == kOpPing) {
            write_frame(kOpPong, payload);
            continue;
        }
        if (op == kOpClose) {
            logf("discord: the client closed the connection: %s", payload.c_str());
            return false;
        }
        if (op == kOpFrame) {
            if (payload.find("\"READY\"") != std::string::npos) return true;
            if (payload.find("\"ERROR\"") != std::string::npos) {
                logf("discord: handshake error: %s", payload.c_str());
                return false;
            }
        }
    }
    logf("discord: no READY from the client");
    return false;
}

bool Discord::connect(const std::string& app_id) {
    close();
    if (app_id.empty()) return false;
    if (!open_pipe()) return false;
    app_id_ = app_id;
    const std::string handshake = "{\"v\":1,\"client_id\":\"" + app_id + "\"}";
    if (!write_frame(kOpHandshake, handshake)) {
        close();
        return false;
    }
    if (!await_ready(4000)) {
        close();
        return false;
    }
    logf("discord: connected (application %s)", app_id.c_str());
    return true;
}

void Discord::close() {
    if (pipe_) {
        CloseHandle((HANDLE)pipe_);
        pipe_ = nullptr;
    }
}

bool Discord::set_activity(const std::string& activity_json) {
    if (!pipe_) return false;
    char nonce[48];
    snprintf(nonce, sizeof(nonce), "vp-%llu-%llu", (unsigned long long)GetTickCount64(),
             (unsigned long long)++seq_);
    const std::string body = std::string("{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":") +
                             std::to_string((unsigned long)GetCurrentProcessId()) +
                             ",\"activity\":" + activity_json + "},\"nonce\":\"" + nonce + "\"}";
    if (!write_frame(kOpFrame, body)) {
        logf("discord: writing the activity failed; reconnecting next time");
        close();
        return false;
    }
    return true;
}

bool Discord::clear_activity() { return set_activity("null"); }

void Discord::pump() {
    if (!pipe_) return;
    for (int i = 0; i < 4; i++) {
        DWORD avail = 0;
        if (!PeekNamedPipe((HANDLE)pipe_, nullptr, 0, nullptr, &avail, nullptr)) {
            close();
            return;
        }
        if (avail < 8) return;
        int op = 0;
        std::string payload;
        if (!read_frame(op, payload, 50)) {
            close();
            return;
        }
        if (op == kOpPing) write_frame(kOpPong, payload);
        else if (op == kOpClose) close();
    }
}

}  // namespace lp
