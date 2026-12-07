// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#include "log.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace lp {
namespace {

std::wstring g_home;
HANDLE g_log = INVALID_HANDLE_VALUE;
SRWLOCK g_log_lock = SRWLOCK_INIT;
bool g_log_on = true;

void write_line(const char* text, int len) {
    if (g_log == INVALID_HANDLE_VALUE || len <= 0) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    char stamp[64];
    const int n = wsprintfA(stamp, "%04u-%02u-%02u %02u:%02u:%02u ", st.wYear, st.wMonth, st.wDay,
                            st.wHour, st.wMinute, st.wSecond);
    DWORD wrote = 0;
    AcquireSRWLockExclusive(&g_log_lock);
    WriteFile(g_log, stamp, (DWORD)n, &wrote, nullptr);
    WriteFile(g_log, text, (DWORD)len, &wrote, nullptr);
    WriteFile(g_log, "\r\n", 2, &wrote, nullptr);
    ReleaseSRWLockExclusive(&g_log_lock);
}

}  // namespace

void set_home(const std::wstring& dir) { g_home = dir; }
const std::wstring& home() { return g_home; }

void log_open(bool enabled) {
    g_log_on = enabled;
    if (!enabled) return;
    std::wstring path = join_path(g_home, L"larp-presence.log");
    g_log = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(g_log, &size) && size.QuadPart > (2 << 20)) {
        SetFilePointer(g_log, 0, nullptr, FILE_BEGIN);
        SetEndOfFile(g_log);
    }
    const char* banner = "---- larp-presence ----";
    DWORD wrote = 0;
    WriteFile(g_log, banner, (DWORD)strlen(banner), &wrote, nullptr);
    WriteFile(g_log, "\r\n", 2, &wrote, nullptr);
}

void log_close() {
    AcquireSRWLockExclusive(&g_log_lock);
    if (g_log != INVALID_HANDLE_VALUE) CloseHandle(g_log);
    g_log = INVALID_HANDLE_VALUE;
    ReleaseSRWLockExclusive(&g_log_lock);
}

void logf(const char* fmt, ...) {
    if (!g_log_on) return;
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof(buf) - 1) n = (int)sizeof(buf) - 1;
    write_line(buf, n);
}

void logw(const wchar_t* fmt, ...) {
    if (!g_log_on) return;
    wchar_t wbuf[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = vswprintf(wbuf, 2048, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > 2047) n = 2047;
    char buf[4096];
    int m = WideCharToMultiByte(CP_UTF8, 0, wbuf, n, buf, (int)sizeof(buf) - 1, nullptr, nullptr);
    if (m <= 0) return;
    write_line(buf, m);
}

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}

bool iequals(const std::string& a, const char* b) {
    size_t n = strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return false;
    }
    return true;
}

std::string utf8(const std::wstring& wide) {
    if (wide.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), out.data(), n, nullptr, nullptr);
    return out;
}

uint64_t now_ms() { return GetTickCount64(); }

std::string read_text_file(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size) || size.QuadPart <= 0 || size.QuadPart > (4 << 20)) {
        CloseHandle(h);
        return {};
    }
    std::string out((size_t)size.QuadPart, '\0');
    DWORD got = 0;
    ReadFile(h, out.data(), (DWORD)out.size(), &got, nullptr);
    CloseHandle(h);
    out.resize(got);
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB &&
        (unsigned char)out[2] == 0xBF) {
        out.erase(0, 3);  // files Windows tools save with a byte order mark
    }
    return out;
}

bool write_text_file(const std::wstring& path, const std::string& text) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    bool ok = WriteFile(h, text.data(), (DWORD)text.size(), &wrote, nullptr) != 0;
    CloseHandle(h);
    return ok && wrote == text.size();
}

bool file_exists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring join_path(const std::wstring& dir, const wchar_t* name) {
    std::wstring out = dir;
    if (!out.empty() && out.back() != L'\\' && out.back() != L'/') out.push_back(L'\\');
    out += name;
    return out;
}

}  // namespace lp
