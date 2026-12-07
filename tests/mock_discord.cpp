// A stand-in for the Discord client: one pipe, the framing, and a READY.
//   mock_discord.exe <out file> [expected SET_ACTIVITY frames]
// Prints every frame it receives to stdout and to the file.
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static bool read_exact(HANDLE h, void* out, size_t n) {
    char* p = (char*)out;
    size_t got = 0;
    while (got < n) {
        DWORD chunk = 0;
        if (!ReadFile(h, p + got, (DWORD)(n - got), &chunk, nullptr) || chunk == 0) return false;
        got += chunk;
    }
    return true;
}

static bool read_frame(HANDLE h, int& op, std::string& payload) {
    uint8_t head[8];
    if (!read_exact(h, head, 8)) return false;
    uint32_t o = 0, len = 0;
    std::memcpy(&o, head, 4);
    std::memcpy(&len, head + 4, 4);
    if (len > (1 << 20)) return false;
    payload.resize(len);
    if (len && !read_exact(h, payload.data(), len)) return false;
    op = (int)o;
    return true;
}

static bool write_frame(HANDLE h, int op, const std::string& payload) {
    uint8_t head[8];
    uint32_t o = (uint32_t)op, len = (uint32_t)payload.size();
    std::memcpy(head, &o, 4);
    std::memcpy(head + 4, &len, 4);
    DWORD wrote = 0;
    return WriteFile(h, head, 8, &wrote, nullptr) && wrote == 8 &&
           (len == 0 || (WriteFile(h, payload.data(), len, &wrote, nullptr) && wrote == len));
}

int main(int argc, char** argv) {
    const char* out_path = argc > 1 ? argv[1] : "mock_discord.txt";
    const int want = argc > 2 ? atoi(argv[2]) : 4;
    FILE* log = fopen(out_path, "wb");
    if (!log) return 2;

    wchar_t pipe_path[256];
    const char* pipe_name = argc > 3 ? argv[3] : "discord-ipc-0";
    MultiByteToWideChar(CP_UTF8, 0, pipe_name, -1, pipe_path, 250);
    wchar_t full_path[300];
    swprintf(full_path, 300, L"\\\\.\\pipe\\%ls", pipe_path);
    HANDLE pipe = CreateNamedPipeW(full_path, PIPE_ACCESS_DUPLEX,
                                   PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 1 << 16, 1 << 16, 0,
                                   nullptr);
    if (pipe == INVALID_HANDLE_VALUE) {
        fprintf(log, "CreateNamedPipe failed %lu\n", GetLastError());
        fclose(log);
        return 1;
    }
    fprintf(log, "listening on %ls (handle %p)\n", full_path, (void*)pipe);
    fflush(log);
    if (!ConnectNamedPipe(pipe, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
        fprintf(log, "ConnectNamedPipe failed %lu\n", GetLastError());
        fclose(log);
        return 1;
    }
    fprintf(log, "connected\n");

    int op = 0;
    std::string payload;
    if (!read_frame(pipe, op, payload)) {
        fprintf(log, "no handshake\n");
        fclose(log);
        return 1;
    }
    fprintf(log, "op=%d handshake=%s\n", op, payload.c_str());
    fflush(log);
    const std::string ready =
        "{\"cmd\":\"DISPATCH\",\"evt\":\"READY\",\"data\":{\"v\":1,\"config\":{},\"user\":{\"id\":\"1\","
        "\"username\":\"mock\",\"discriminator\":\"0\",\"avatar\":null}}}";
    write_frame(pipe, 1, ready);

    int seen = 0;
    while (seen < want && read_frame(pipe, op, payload)) {
        fprintf(log, "op=%d payload=%s\n", op, payload.c_str());
        fflush(log);
        if (payload.find("SET_ACTIVITY") != std::string::npos) seen++;
    }
    fprintf(log, "frames=%d\n", seen);
    fclose(log);
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
    printf("mock: %d frames\n", seen);
    return seen == want ? 0 : 1;
}
