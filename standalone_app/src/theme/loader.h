// Puts the library into the programs the mod's header names, of this program's own bitness: once for those that run, then
// whenever a new program makes its first window. Used by the 64-bit helper and, for 32-bit programs, by the guard.
//
// Nothing is hidden and nothing is forced: a program that cannot be opened (another user's, protected, administrator) is
// left alone, and so are the game folders the mod excludes and the games Windows knows.
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <shlwapi.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "shared.h"

namespace Theme {
#ifdef LOADER_LOG
inline void LLog(const char* f, ...) { char b[512]; va_list a; va_start(a, f); wvsprintfA(b, f, a); va_end(a); HANDLE h = CreateFileW((std::wstring(_wgetenv(L"LOADER_LOG") ? _wgetenv(L"LOADER_LOG") : L"loader.log")).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { DWORD n; char line[600]; int k = wsprintfA(line, "%lu: %s\r\n", GetCurrentProcessId(), b); WriteFile(h, line, k, &n, nullptr); CloseHandle(h); } }
#define LL(...) LLog(__VA_ARGS__)
#else
#define LL(...) ((void)0)
#endif
inline const wchar_t* kExclude[] = {
#include "exclude.inc"
};
struct Program {
    HANDLE process = nullptr, step = nullptr;
    void* memory = nullptr;
    int stage = 0;  // 0 nothing to do any more, 1 loading, 2 starting, 3 dressed
    std::wstring exe;
    ULONGLONG since = 0;
};
inline std::map<DWORD, Program> programs;
inline std::map<std::wstring, int> crashes;  // by program, in this run
inline std::wstring library, data;
inline DWORD last = 0;
inline bool adminOnly = false;  // the elevated helper: only Task Manager, which runs too high for the ordinary one

inline std::wstring Lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
inline bool Game(const std::wstring& path) {
    static std::set<std::wstring> games;
    static ULONGLONG read = 0;
    if (!read || GetTickCount64() - read > 30000) {
        read = GetTickCount64();
        games.clear();
        HKEY root;
        if (!RegOpenKeyExW(HKEY_CURRENT_USER, L"System\\GameConfigStore\\Children", 0, KEY_READ, &root)) {
            wchar_t name[256], file[1024];
            for (DWORD i = 0, n = 256; !RegEnumKeyExW(root, i, name, &n, nullptr, nullptr, nullptr, nullptr); i++, n = 256) {
                DWORD size = sizeof(file);
                if (!RegGetValueW(root, name, L"MatchedExeFullPath", RRF_RT_REG_SZ, nullptr, file, &size)) games.insert(Lower(file));
            }
            RegCloseKey(root);
        }
    }
    return games.contains(path);
}
inline bool Wanted(const std::wstring& path) {  // lower case
    std::wstring leaf = path.substr(path.find_last_of(L'\\') + 1);
    if (leaf == L"taskmgr.exe") return adminOnly;  // only the elevated helper reaches it; the ordinary one leaves it
    if (adminOnly) return false;
    if (leaf.starts_with(L"pebbleshell") || leaf == L"windhawk.exe") return false;
    for (auto p : kExclude) if (PathMatchSpecW(wcschr(p, L'\\') ? path.c_str() : leaf.c_str(), p)) return false;
    return !Game(path);
}
inline HMODULE Loaded(DWORD pid) {
    HMODULE found = nullptr;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (s == INVALID_HANDLE_VALUE) return nullptr;
    MODULEENTRY32W m{sizeof(m)};
    for (BOOL ok = Module32FirstW(s, &m); ok && !found; ok = Module32NextW(s, &m)) if (!_wcsicmp(m.szExePath, library.c_str())) found = m.hModule;
    CloseHandle(s);
    return found;
}
inline ULONG_PTR EntryOffset() {  // PebbleStart inside the library, read from a mapping that runs none of it
    static ULONG_PTR offset = [] {
        HMODULE m = LoadLibraryExW(library.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        auto f = m ? (ULONG_PTR)GetProcAddress(m, "PebbleStart") : 0;
        if (!f && m) f = (ULONG_PTR)GetProcAddress(m, "PebbleStart@4");
        ULONG_PTR o = f ? f - (ULONG_PTR)m : 0;
        if (m) FreeLibrary(m);
        return o;
    }();
    return offset;
}
inline void* Write(HANDLE p, const void* what, size_t size) {
    void* m = VirtualAllocEx(p, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (m && !WriteProcessMemory(p, m, what, size, nullptr)) { VirtualFreeEx(p, m, 0, MEM_RELEASE); m = nullptr; }
    return m;
}
inline void Meet(DWORD pid) {
    if (!pid || pid == last || programs.contains(pid)) return;
    last = pid;
    Program& t = programs[pid];
    t.since = GetTickCount64();
    DWORD mine = 0, theirs = 1;
    ProcessIdToSessionId(GetCurrentProcessId(), &mine);
    if (pid == GetCurrentProcessId() || !ProcessIdToSessionId(pid, &theirs) || mine != theirs) return;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return;
    wchar_t path[1024];
    DWORD n = 1024;
    USHORT machine = 0, native = 0;
    bool ok = QueryFullProcessImageNameW(p, 0, path, &n) && IsWow64Process2(p, &machine, &native);
    CloseHandle(p);
    const bool wow = machine != IMAGE_FILE_MACHINE_UNKNOWN;
    if (!ok) { LL("query failed pid %lu", pid); return; }
    if (wow != (sizeof(void*) == 4) || (!wow && native != IMAGE_FILE_MACHINE_AMD64)) { LL("bitness skip pid %lu wow=%d", pid, (int)wow); return; }
    auto lower = Lower(path);
    if (!Wanted(lower)) { LL("skip not-wanted %ls", lower.c_str()); return; }
    LL("wanted %ls wow=%d native=%x", lower.c_str(), (int)wow, native);
    t.exe = lower.substr(lower.find_last_of(L'\\') + 1);
    if (crashes[t.exe] >= 2) return;
    p = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ | PROCESS_QUERY_INFORMATION | PROCESS_DUP_HANDLE | SYNCHRONIZE, FALSE, pid);
    if (!p) return;
    t.process = p;
    t.memory = Write(p, library.c_str(), (library.size() + 1) * 2);
    LL("inject %ls into pid %lu mem=%p", t.exe.c_str(), pid, t.memory);
    auto load = (LPTHREAD_START_ROUTINE)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    if (t.memory) t.step = CreateRemoteThread(p, nullptr, 0, load, t.memory, 0, nullptr);
    if (t.step) t.stage = 1;
}
// Moves every program that is being loaded one step on. False when none waits.
inline bool Tend() {
    bool waits = false;
    for (auto it = programs.begin(); it != programs.end();) {
        Program& t = it->second;
        if (!t.process) {  // not ours: forget the number after a while, it can be given to another program
            if (GetTickCount64() - t.since > 60000) { if (last == it->first) last = 0; it = programs.erase(it); } else ++it;
            continue;
        }
        if (WaitForSingleObject(t.process, 0) == WAIT_OBJECT_0) {
            DWORD code = 0;
            GetExitCodeProcess(t.process, &code);
            // Ended by an error soon after: twice, and this program is left alone until the shell starts again.
            if (t.stage && code >= 0xC0000000 && GetTickCount64() - t.since < 60000) crashes[t.exe]++;
            if (t.step) CloseHandle(t.step);
            CloseHandle(t.process);
            if (last == it->first) last = 0;
            it = programs.erase(it);
            continue;
        }
        if ((t.stage == 1 || t.stage == 2) && WaitForSingleObject(t.step, 0) == WAIT_OBJECT_0) {
            CloseHandle(t.step);
            t.step = nullptr;
            VirtualFreeEx(t.process, t.memory, 0, MEM_RELEASE);
            t.memory = nullptr;
            HMODULE m = t.stage == 1 ? Loaded(it->first) : nullptr;
            LL("step pid %lu stage %d loaded=%p entry=%p", it->first, t.stage, (void*)m, (void*)EntryOffset());
            if (t.stage == 2) t.stage = 3;
            else if (m && EntryOffset()) {
                HostStart start{};
                HANDLE there = nullptr;
                DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), t.process, &there, SYNCHRONIZE, FALSE, 0);
                start.loader = (ULONG_PTR)there;
                wcsncpy_s(start.data, data.c_str(), _TRUNCATE);
                t.memory = there ? Write(t.process, &start, sizeof(start)) : nullptr;
                if (t.memory) t.step = CreateRemoteThread(t.process, nullptr, 0, (LPTHREAD_START_ROUTINE)((BYTE*)m + EntryOffset()), t.memory, 0, nullptr);
                t.stage = t.step ? 2 : 0;
            } else t.stage = 0;  // refused by the program's own rules
        }
        waits |= t.stage == 1 || t.stage == 2;
        ++it;
    }
    return waits;
}
inline void CALLBACK OnWindow(HWINEVENTHOOK, DWORD, HWND h, LONG object, LONG, DWORD, DWORD) {
    DWORD pid = 0;
    if (h && object == OBJID_WINDOW && GetWindowThreadProcessId(h, &pid)) Meet(pid);
}
// Runs until the shell's process ends, or until it asks for the end (stop, may be missing). idle: called about once a second.
inline void Run(HANDLE shell, HANDLE stop = nullptr, void (*idle)() = nullptr) {
    const HANDLE ends[2] = {shell, stop};
    const DWORD count = stop ? 2 : 1;
    HWINEVENTHOOK hooks[] = {
        SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_CREATE, nullptr, OnWindow, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS),
        SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnWindow, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS)};
    EnumWindows([](HWND h, LPARAM) CALLBACK -> BOOL { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); last = 0; Meet(pid); return TRUE; }, 0);
    for (;;) {
        bool waits = Tend();
        if (MsgWaitForMultipleObjectsEx(count, ends, waits ? 15 : 2000, QS_ALLINPUT, MWMO_INPUTAVAILABLE) < WAIT_OBJECT_0 + count) break;
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (idle) idle();
    }
    for (auto h : hooks) if (h) UnhookWinEvent(h);
}
}  // namespace Theme
