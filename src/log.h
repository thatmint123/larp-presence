// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

namespace lp {

// Where the mod keeps its log, config and state: the folder the DLL sits in.
void set_home(const std::wstring& dir);
const std::wstring& home();

void log_open(bool enabled);
void log_close();
void logf(const char* fmt, ...);
void logw(const wchar_t* fmt, ...);

// Trims, lowercases ASCII.
std::string lower(std::string s);
std::string trim(const std::string& s);
bool iequals(const std::string& a, const char* b);
std::string utf8(const std::wstring& wide);

uint64_t now_ms();
std::string read_text_file(const std::wstring& path);
bool write_text_file(const std::wstring& path, const std::string& text);
bool file_exists(const std::wstring& path);
std::wstring join_path(const std::wstring& dir, const wchar_t* name);

}  // namespace vp
