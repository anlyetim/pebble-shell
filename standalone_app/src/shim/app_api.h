// Stand-ins for the parts of Windhawk's API that the mod uses. Force-included before the mod's source, both for the shell and
// for the library that dresses other programs (PEBBLE_HOST_DLL). Only the latter can hook functions.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <powrprof.h>
#include <tlhelp32.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "theme/machine.h"

#define Wh_Log(...) ((void)0)

#ifdef PEBBLE_TEST
#define APP_SUFFIX L"Test"
#else
#define APP_SUFFIX L""
#endif

namespace PebbleApp {
constexpr UINT kCommand = WM_APP + 390;  // to the shell's message window; wp: one of these
enum Command { CmdSettings = 1, CmdQuit, CmdAutostart, CmdFolder, CmdTick, CmdLooked, CmdUpdate, CmdUpdateStep, CmdUpdateFailed, CmdUpdateCheck, CmdPanel = 100, CmdDump, CmdCount };
LRESULT OnCommand(WPARAM what, LPARAM value);
void Presenting(void* chain, int kind, HWND window);  // test build only
#ifdef PEBBLE_TEST
inline float g_listLeft = 0, g_listRight = 0, g_listBottom = 0, g_listUnit = 1;  // the notification list in its window, in pixels
#endif

struct Default { const wchar_t* name; const wchar_t* value; };
extern const Default kDefaults[];
extern const size_t kDefaultCount;

#ifdef PEBBLE_HOST_DLL
inline std::wstring g_hostData;  // told by the program that loaded this one
#endif
inline std::wstring DataFolder() {
#ifdef PEBBLE_HOST_DLL
    return g_hostData;
#elif defined(PEBBLE_TEST)
    wchar_t own[MAX_PATH]{};
    GetEnvironmentVariableW(L"PEBBLE_TEST_DIR", own, MAX_PATH);
    return own;
#else
    static const std::wstring folder = [] {
        PWSTR local = nullptr;
        std::wstring s;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) s = std::wstring(local) + L"\\PebbleShell";
        CoTaskMemFree(local);
        return s;
    }();
    return folder;
#endif
}

inline std::string Utf8(std::wstring_view s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string o(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), o.data(), n, nullptr, nullptr);
    return o;
}
inline std::wstring Wide(std::string_view s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring o(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), o.data(), n);
    return o;
}
inline bool ReadAll(const std::wstring& path, std::string& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart < (16 << 20);
    if (ok) {
        out.resize(size_t(size.QuadPart));
        ok = ReadFile(f, out.data(), DWORD(out.size()), &got, nullptr) && got == out.size();
    }
    CloseHandle(f);
    return ok;
}

// What the mod keeps in Windhawk's storage. One UTF-8 file, a line for each value:
//   s<TAB>name<TAB>text     b<TAB>name<TAB>hex
// The last line holds a checksum. A write goes to a temporary file first, which then takes the place of the old one;
// the old one stays as state.bak and is read when the newer one is damaged.
class Store {
    struct Value { bool binary = false; std::wstring text; std::string bytes; };
    std::recursive_mutex lock;
    std::map<std::wstring, Value, std::less<>> values;
    bool loaded = false;
    WIN32_FILE_ATTRIBUTE_DATA seen{};

    // The themed programs use the same file (muted apps, a width in the Registry Editor), so a write reads it again first,
    // with only one process at a time, and a reading looks whether it is newer.
    struct Turn {
        HANDLE m = CreateMutexExW(nullptr, L"Local\\PebbleShellState" APP_SUFFIX, 0, SYNCHRONIZE | MUTEX_MODIFY_STATE);
        bool mine = false;
        Turn() { DWORD r = m ? WaitForSingleObject(m, 2000) : WAIT_FAILED; mine = r == WAIT_OBJECT_0 || r == WAIT_ABANDONED; }
        ~Turn() { if (mine) ReleaseMutex(m); if (m) CloseHandle(m); }
    };
    static WIN32_FILE_ATTRIBUTE_DATA Stamp() {
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (!GetFileAttributesExW((DataFolder() + L"\\state.dat").c_str(), GetFileExInfoStandard, &a)) a = {};
        a.ftLastAccessTime = {};
        return a;
    }

    static uint32_t Sum(std::string_view s) {
        uint32_t h = 2166136261u;
        for (unsigned char c : s) h = (h ^ c) * 16777619u;
        return h;
    }
    static std::string Escape(const std::string& s) {
        std::string o;
        for (char c : s) {
            if (c == '\\') o += "\\\\";
            else if (c == '\n') o += "\\n";
            else if (c == '\r') o += "\\r";
            else if (c == '\t') o += "\\t";
            else o += c;
        }
        return o;
    }
    static std::string Plain(std::string_view s) {
        std::string o;
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i] != '\\' || i + 1 == s.size()) { o += s[i]; continue; }
            char c = s[++i];
            o += c == 'n' ? '\n' : c == 'r' ? '\r' : c == 't' ? '\t' : c;
        }
        return o;
    }
    bool Read(const std::wstring& path) {
        std::string all;
        if (!ReadAll(path, all)) return false;
        size_t end = all.rfind("end\t");
        if (!all.starts_with("PebbleShell 1\n") || end == std::string::npos || strtoul(all.c_str() + end + 4, nullptr, 16) != Sum({all.data(), end}))
            return false;
        values.clear();
        for (size_t a = all.find('\n') + 1, b; a < end; a = b + 1) {
            b = all.find('\n', a);
            std::string_view line(all.data() + a, b - a);
            size_t t = line.find('\t', 2);
            if (line.size() < 3 || t == line.npos) continue;
            Value v;
            auto body = line.substr(t + 1);
            if (line[0] == 'b') {
                v.binary = true;
                for (size_t i = 0; i + 1 < body.size(); i += 2) {
                    auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
                    v.bytes += char(digit(body[i]) << 4 | digit(body[i + 1]));
                }
            } else v.text = Wide(Plain(body));
            values[Wide(Plain(line.substr(2, t - 2)))] = std::move(v);
        }
        return true;
    }
    bool Write() {
        auto folder = DataFolder();
        if (folder.empty()) return false;
        CreateDirectoryW(folder.c_str(), nullptr);
        std::string all = "PebbleShell 1\n";
        for (auto& [name, v] : values) {
            all += v.binary ? "b\t" : "s\t";
            all += Escape(Utf8(name)) + "\t";
            if (v.binary) for (unsigned char c : v.bytes) { all += "0123456789abcdef"[c >> 4]; all += "0123456789abcdef"[c & 15]; }
            else all += Escape(Utf8(v.text));
            all += '\n';
        }
        char tail[32];
        snprintf(tail, sizeof(tail), "end\t%08x\n", Sum(all));
        all += tail;
        auto file = folder + L"\\state.dat", temp = folder + L"\\state.tmp", old = folder + L"\\state.bak";
        HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD put = 0;
        bool ok = WriteFile(f, all.data(), DWORD(all.size()), &put, nullptr) && put == all.size() && FlushFileBuffers(f);
        CloseHandle(f);
        if (!ok) { DeleteFileW(temp.c_str()); return false; }
        if (damaged) DeleteFileW(file.c_str());  // never let a broken file replace the good copy
        damaged = false;
        if (ReplaceFileW(file.c_str(), temp.c_str(), old.c_str(), REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr) ||
            MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { seen = Stamp(); return true; }
        return false;
    }
    bool damaged = false, first = true, before = false;
    void Ready() {
        auto now = Stamp();
        if (loaded && !memcmp(&now, &seen, sizeof(now))) return;
        if (loaded && !now.nFileSizeLow) return;  // being replaced, or never written
        loaded = true;
        if (first) { first = false; before = now.nFileSizeLow != 0; }
        seen = now;
        auto folder = DataFolder();
        if (Read(folder + L"\\state.dat")) return;
        damaged = GetFileAttributesW((folder + L"\\state.dat").c_str()) != INVALID_FILE_ATTRIBUTES;
        if (!Read(folder + L"\\state.bak")) values.clear();
    }
    bool Put(PCWSTR name, Value v) {
        std::lock_guard g(lock);
        Turn turn;
        Ready();
        auto it = values.find(name);
        if (it != values.end() && it->second.binary == v.binary && it->second.text == v.text && it->second.bytes == v.bytes) return true;
        auto before = it == values.end() ? Value{} : it->second;
        bool existed = it != values.end();
        values[name] = std::move(v);
        if (Write()) return true;
        if (existed) values[name] = before; else values.erase(name);
        return false;
    }
public:
    bool SetText(PCWSTR name, PCWSTR text) { return Put(name, {false, text ? text : L"", {}}); }
    bool SetBytes(PCWSTR name, const void* p, size_t n) { return Put(name, {true, {}, std::string((const char*)p, n)}); }
    bool Before() { std::lock_guard g(lock); Ready(); return before; }  // there were settings already when this program started
    bool Has(PCWSTR name) { std::lock_guard g(lock); Ready(); return values.contains(name); }
    std::wstring Text(PCWSTR name) {
        std::lock_guard g(lock);
        Ready();
        auto it = values.find(name);
        return it == values.end() || it->second.binary ? L"" : it->second.text;
    }
    size_t Bytes(PCWSTR name, void* p, size_t n) {
        std::lock_guard g(lock);
        Ready();
        auto it = values.find(name);
        if (it == values.end() || !it->second.binary || it->second.bytes.size() > n) return 0;
        memcpy(p, it->second.bytes.data(), it->second.bytes.size());
        return it->second.bytes.size();
    }
    bool Remove(PCWSTR name) {
        std::lock_guard g(lock);
        Turn turn;
        Ready();
        return !values.erase(name) || Write();
    }
    void Forget() { std::lock_guard g(lock); loaded = false; values.clear(); }
};
inline Store& Storage() { static Store& s = *new Store; return s; }

// The mod's own defaults, then advanced.ini: "name = value" lines for what has no place in the settings window
// (window rules, animation curves). Read once at the start.
class Settings {
    std::map<std::wstring, std::wstring, std::less<>> values;
    std::set<std::wstring> given;  // those that stand in advanced.ini
public:
    bool Given(const wchar_t* name) const { return given.contains(name); }
    Settings() {
        for (size_t i = 0; i < kDefaultCount; i++) values[kDefaults[i].name] = kDefaults[i].value;
        std::string file;
        if (!ReadAll(DataFolder() + L"\\advanced.ini", file)) return;
        std::wstring all = Wide(file);
        auto trim = [](std::wstring s) {
            size_t a = s.find_first_not_of(L" \t\r\xFEFF"), b = s.find_last_not_of(L" \t\r");
            return a == s.npos ? std::wstring() : s.substr(a, b - a + 1);
        };
        for (size_t a = 0, b; a < all.size(); a = b + 1) {
            b = std::min(all.find(L'\n', a), all.size());
            auto line = trim(all.substr(a, b - a));
            size_t eq = line.find(L'=');
            if (line.empty() || line[0] == L'#' || line[0] == L';' || eq == line.npos) continue;
            values[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
            given.insert(trim(line.substr(0, eq)));
        }
    }
    const wchar_t* Find(const wchar_t* name) const {
        auto it = values.find(name);
        return it == values.end() ? L"" : it->second.c_str();
    }
};
inline const Settings& Values() { static const Settings& s = *new Settings; return s; }

inline const wchar_t* Lookup(PCWSTR name, va_list args) {
    wchar_t full[256];
    if (wcschr(name, L'%')) {
        _vsnwprintf_s(full, 256, _TRUNCATE, name, args);
        name = full;
    }
    return Values().Find(name);
}
}  // namespace PebbleApp

inline PCWSTR Wh_GetStringSetting(PCWSTR name, ...) {
    va_list a;
    va_start(a, name);
    auto v = PebbleApp::Lookup(name, a);
    va_end(a);
    return v;  // lives as long as the process
}
inline void Wh_FreeStringSetting(PCWSTR) {}
inline int Wh_GetIntSetting(PCWSTR name, ...) {
    va_list a;
    va_start(a, name);
    auto v = PebbleApp::Lookup(name, a);
    va_end(a);
    return !wcscmp(v, L"true") ? 1 : _wtoi(v);
}
inline size_t Wh_GetStringValue(PCWSTR name, PWSTR buffer, size_t chars) {
    if (!chars) return 0;
    auto s = PebbleApp::Storage().Text(name);
    buffer[0] = 0;
    if (s.size() >= chars) return 0;
    wmemcpy(buffer, s.c_str(), s.size() + 1);
    return s.size();
}
inline BOOL Wh_SetStringValue(PCWSTR name, PCWSTR value) { return PebbleApp::Storage().SetText(name, value); }
inline int Wh_GetIntValue(PCWSTR name, int def) {
    auto s = PebbleApp::Storage().Text(name);
    return s.empty() ? def : _wtoi(s.c_str());
}
inline BOOL Wh_SetIntValue(PCWSTR name, int value) { return PebbleApp::Storage().SetText(name, std::to_wstring(value).c_str()); }
inline size_t Wh_GetBinaryValue(PCWSTR name, void* p, size_t n) { return PebbleApp::Storage().Bytes(name, p, n); }
inline BOOL Wh_SetBinaryValue(PCWSTR name, const void* p, size_t n) { return PebbleApp::Storage().SetBytes(name, p, n); }
inline BOOL Wh_DeleteValue(PCWSTR name) { return PebbleApp::Storage().Remove(name); }
#ifdef PEBBLE_HOST_DLL
BOOL Wh_SetFunctionHook(void* target, void* detour, void** original);  // src/host/host.cpp
BOOL Wh_ApplyHookOperations();
#else
inline BOOL Wh_SetFunctionHook(void*, void*, void**) { return FALSE; }
inline BOOL Wh_ApplyHookOperations() { return FALSE; }
#endif

#if defined(PEBBLE_TEST) && !defined(PEBBLE_HOST_DLL)
// The test build must not touch what the user's real desktop shares with it: these are written to files instead.
#include "test_world.h"
#endif

namespace PebbleApp {
bool StartsWithWindows();
std::wstring CrashNotes();
void StartTheming();                                        // src/app/theme_host.cpp: dress other programs
void StopTheming();
void SyncAdminTask();
bool AdminTaskExists();
void RemoveAdminTask();                                       // src/app/theme_admin.cpp: Task Manager through a scheduled elevated helper
#ifndef PEBBLE_TEST
int AdminTask(bool install);
#endif
bool OwnsQuiet();                                           // Windows' do not disturb was turned on by this app
void MirrorDnd(bool on);                                    // the shell's do not disturb changed
bool LooksForUpdates();                                     // src/app/update.cpp
float UpdateRow(float x, float y, float w);
void DrawNotice(void* surface);
}
