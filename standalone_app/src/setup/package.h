// What makes up an installed Pebble Shell, and how it is put in place and taken away. Shared by the setup program and
// by the app itself (Windows' Settings > Apps > Uninstall runs the app with --uninstall). Needs no administrator rights:
// everything is in the user's own folders and the HKEY_CURRENT_USER part of the registry.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <cstdio>
#include <string>
#include <vector>
#include "../theme/machine.h"

// The test builds carry the test build of the app, whose files have names of their own.
#ifdef PEBBLE_TEST
#define PEBBLE_NAME L"PebbleShellTest"
#else
#define PEBBLE_NAME L"PebbleShell"
#endif
#define PEBBLE_EXE PEBBLE_NAME L".exe"

namespace Package {
using std::wstring;

// The files, in the order the setup carries them (its resources 101 to 107).
inline const wchar_t* const kFiles[] = {PEBBLE_EXE, PEBBLE_NAME L"Helper64.exe", PEBBLE_NAME L"Helper32.exe", PEBBLE_NAME L"Host64.dll", PEBBLE_NAME L"Host32.dll",
                                       PEBBLE_NAME L"HelperArm64.exe", PEBBLE_NAME L"HostArm64.dll"};
constexpr int kFileCount = 7;

// Where things go. A trial run puts all of it under one folder and one registry key of its own.
struct Places {
    wstring testRoot;   // empty: the real places
    bool arm = Machine::Arm();  // an ARM computer; a trial can pretend either
    wstring suffix;     // "Test" in a trial: the names the trial build of the app uses
    wstring data;       // the trial build of the app keeps its settings elsewhere
    wstring Reg(const wchar_t* real) const { return testRoot.empty() ? wstring(real) : L"Software\\PebbleShellAppSetupTest\\" + wstring(wcsrchr(real, L'\\') + 1); }
    wstring RunKey() const { return Reg(L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"); }
    wstring UninstallKey() const { return testRoot.empty() ? L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PebbleShell" : Reg(L"x\\Uninstall"); }
    wstring RunOnceKey() const { return Reg(L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce"); }
    wstring TouchpadKey() const { return Reg(L"Software\\Microsoft\\Windows\\CurrentVersion\\PrecisionTouchPad"); }
    static wstring Known(REFKNOWNFOLDERID id) {
        PWSTR p = nullptr;
        wstring s;
        if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &p))) s = p;
        CoTaskMemFree(p);
        return s;
    }
    wstring DefaultFolder() const { return testRoot.empty() ? Known(FOLDERID_LocalAppData) + L"\\Programs\\PebbleShell" : testRoot + L"\\programs\\PebbleShell"; }
    wstring DataFolder() const { if (!data.empty()) return data; return testRoot.empty() ? Known(FOLDERID_LocalAppData) + L"\\PebbleShell" : testRoot + L"\\data"; }
    wstring Shortcut() const { return testRoot.empty() ? Known(FOLDERID_Programs) + L"\\Pebble Shell.lnk" : testRoot + L"\\Pebble Shell.lnk"; }
    wstring OwnerMutex() const { return L"Local\\PebbleShellApp" + suffix; }
    wstring ExitEvent() const { return L"Local\\PebbleShellApp.Exit" + suffix; }
};

// Five of the files belong on a computer: on ARM the helper and the library for ARM64 programs, elsewhere those for x64.
inline bool Needed(const Places& p, int i) { return p.arm ? i != 1 && i != 3 : i < 5; }
inline wstring ReadText(HKEY root, const wstring& key, const wchar_t* name) {
    wchar_t b[2048]{};
    DWORD size = sizeof(b);
    return RegGetValueW(root, key.c_str(), name, RRF_RT_REG_SZ, nullptr, b, &size) == ERROR_SUCCESS ? b : L"";
}
// The folder of the installed copy, or empty.
inline wstring Installed(const Places& p) {
    wstring f = ReadText(HKEY_CURRENT_USER, p.UninstallKey(), L"InstallLocation");
    return !f.empty() && GetFileAttributesW((f + L"\\" PEBBLE_EXE).c_str()) != INVALID_FILE_ATTRIBUTES ? f : L"";
}
// The version of the installed copy: "v1.0.1", or "v1.0r58" before that. Copies before r57 noted only "1.0", whatever they were.
inline wstring InstalledVersion(const Places& p) { return ReadText(HKEY_CURRENT_USER, p.UninstallKey(), L"DisplayVersion"); }
// One number to tell older from newer, in Windows' own four parts: v1.0r58 is 1.0.0.58, v1.0.1 is 1.0.1.0 and its small
// updates v1.0.1r1, v1.0.1r2 ... are 1.0.1.1, 1.0.1.2 ... So v1.0r58 < v1.0.1 < v1.0.1r1 < v1.0.1r10 < v1.0.2 < v1.0.2r1.
// 0 for a copy from before r57, or a name that is none of these.
inline ULONGLONG ReleaseNumber(const wstring& version) {
    unsigned part[4]{};  // main, second, third, r
    size_t at = 1;
    auto number = [&](unsigned& n) {
        const size_t from = at;
        for (; at < version.size() && version[at] >= L'0' && version[at] <= L'9' && at - from < 5; at++) n = n * 10 + (version[at] - L'0');
        return at > from && n < 65536;
    };
    auto mark = [&](wchar_t c) { return at < version.size() && version[at] == c && ++at; };
    if (version.empty() || version[0] != L'v' || !number(part[0]) || !mark(L'.') || !number(part[1])) return 0;
    const bool third = mark(L'.');
    if (third && !number(part[2])) return 0;
    const bool small = mark(L'r');
    if ((small && !number(part[3])) || !(third || small) || at != version.size()) return 0;
    return ULONGLONG(part[0]) << 48 | ULONGLONG(part[1]) << 32 | ULONGLONG(part[2]) << 16 | part[3];
}
inline bool StartsWithWindows(const Places& p) { return !ReadText(HKEY_CURRENT_USER, p.RunKey(), L"PebbleShell").empty(); }

// ---- the running app

// Asks the running copy to end, as its own Close button does, and waits until it and its helpers are gone. False: it did not.
inline bool StopApp(const Places& p, const wstring& folder, DWORD wait = 20000) {
    if (HANDLE owner = OpenMutexW(SYNCHRONIZE, FALSE, p.OwnerMutex().c_str())) {
        if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, p.ExitEvent().c_str())) { SetEvent(e); CloseHandle(e); }
        DWORD r = WaitForSingleObject(owner, wait);
        if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) ReleaseMutex(owner);
        CloseHandle(owner);
        if (r != WAIT_OBJECT_0 && r != WAIT_ABANDONED) return false;
    }
    // Its helpers and guard leave a moment after it: wait for every process that runs from the folder.
    if (folder.empty()) return true;
    for (ULONGLONG until = GetTickCount64() + 10000;;) {
        bool any = false;
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32W e{sizeof(e)};
        for (BOOL ok = s != INVALID_HANDLE_VALUE && Process32FirstW(s, &e); ok && !any; ok = Process32NextW(s, &e)) {
            if (e.th32ProcessID == GetCurrentProcessId() || _wcsnicmp(e.szExeFile, L"PebbleShell", 11)) continue;
            if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID)) {
                wchar_t path[MAX_PATH * 2];
                DWORD n = ARRAYSIZE(path);
                if (QueryFullProcessImageNameW(h, 0, path, &n) && !_wcsnicmp(path, (folder + L"\\").c_str(), folder.size() + 1)) any = true;
                CloseHandle(h);
            }
        }
        if (s != INVALID_HANDLE_VALUE) CloseHandle(s);
        if (!any) return true;
        if (GetTickCount64() > until) return true;  // e.g. an elevated helper: its files are moved aside below
        Sleep(200);
    }
}

// ---- files

// Programs that run in an app container (Windows' notification pop-ups) may load the library only if they may read it.
// Windhawk does the same for its mods. The two groups are "all application packages" and the restricted ones.
inline bool AllowPackages(const wstring& folder, DWORD rights) {
    PSID sids[2]{};
    if (!ConvertStringSidToSidW(L"S-1-15-2-1", &sids[0]) || !ConvertStringSidToSidW(L"S-1-15-2-2", &sids[1])) return false;
    EXPLICIT_ACCESSW ea[2]{};
    for (int i = 0; i < 2; i++) {
        ea[i].grfAccessPermissions = rights;
        ea[i].grfAccessMode = GRANT_ACCESS;
        ea[i].grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
        ea[i].Trustee.TrusteeForm = TRUSTEE_IS_SID;
        ea[i].Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
        ea[i].Trustee.ptstrName = (LPWSTR)sids[i];
    }
    PACL old = nullptr, next = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    bool ok = GetNamedSecurityInfoW(folder.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &old, nullptr, &sd) == ERROR_SUCCESS &&
              SetEntriesInAclW(2, ea, old, &next) == ERROR_SUCCESS &&
              SetNamedSecurityInfoW((LPWSTR)folder.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, next, nullptr) == ERROR_SUCCESS;
    if (next) LocalFree(next);
    if (sd) LocalFree(sd);
    for (PSID s : sids) if (s) LocalFree(s);
    return ok;
}
// Whether this user may write there (Program Files, for example, needs administrator rights).
inline bool Writable(const wstring& folder) {
    if (SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr) != ERROR_SUCCESS && GetFileAttributesW(folder.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    wstring probe = folder + L"\\pebble-write-check.tmp";
    HANDLE f = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    CloseHandle(f);
    return true;
}
inline bool WriteAll(const wstring& path, const void* data, DWORD size) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    bool ok = WriteFile(f, data, size, &put, nullptr) && put == size && FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}
// A file still loaded somewhere (a dressed program that is slow to let go) cannot be replaced or deleted, but it can be
// renamed. The old copy gets a name of its own and goes at the next setup or start.
inline bool MoveAside(const wstring& path) {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return true;
    if (DeleteFileW(path.c_str())) return true;
    wchar_t aside[64];
    swprintf_s(aside, L".%08llx.old", (unsigned long long)GetTickCount64());
    return MoveFileExW(path.c_str(), (path + aside).c_str(), 0) != FALSE;
}
inline void CleanOld(const wstring& folder) {
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW((folder + L"\\*.old").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do DeleteFileW((folder + L"\\" + d.cFileName).c_str());
    while (FindNextFileW(h, &d));
    FindClose(h);
}
// Puts the new files in place together: all of them are written beside the old ones first, then swapped. If a swap
// fails, the ones already swapped are put back. data[i] and size[i] belong to kFiles[i]. Those for another kind of computer go:
// versions before v1.0.5 put the x64 ones on ARM computers too.
inline bool PutFiles(const Places& p, const wstring& folder, const void* const* data, const DWORD* size, wstring& failed) {
    for (int i = 0; i < kFileCount; i++)
        if (Needed(p, i) && !WriteAll(folder + L"\\" + kFiles[i] + L".new", data[i], size[i])) {
            failed = kFiles[i];
            for (int k = 0; k <= i; k++) DeleteFileW((folder + L"\\" + kFiles[k] + L".new").c_str());
            return false;
        }
    std::vector<wstring> kept(kFileCount);
    for (int i = 0; i < kFileCount; i++) {
        if (!Needed(p, i)) continue;
        wstring to = folder + L"\\" + kFiles[i], from = to + L".new";
        bool had = GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES;
        if (had) {
            kept[i] = to + L".previous";
            DeleteFileW(kept[i].c_str());
            if (!MoveFileExW(to.c_str(), kept[i].c_str(), 0)) kept[i].clear();
        }
        if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            failed = kFiles[i];
            for (int k = i; k >= 0; k--) {  // back as it was
                if (!Needed(p, k)) continue;
                wstring t = folder + L"\\" + kFiles[k];
                if (k < i) MoveAside(t);
                if (!kept[k].empty()) MoveFileExW(kept[k].c_str(), t.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
            for (int k = 0; k < kFileCount; k++) DeleteFileW((folder + L"\\" + kFiles[k] + L".new").c_str());
            return false;
        }
    }
    for (int i = 0; i < kFileCount; i++) if (!Needed(p, i)) MoveAside(folder + L"\\" + kFiles[i]);
    for (auto& k : kept) if (!k.empty()) MoveAside(k);  // the old copies; loaded ones are renamed and go later
    return true;
}

// ---- Start menu, Settings > Apps, start with Windows

inline bool MakeShortcut(const Places& p, const wstring& folder) {
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) &&
              SUCCEEDED(link->SetPath((folder + L"\\" PEBBLE_EXE).c_str())) && SUCCEEDED(link->SetWorkingDirectory(folder.c_str())) &&
              SUCCEEDED(link->SetDescription(L"Pebble Shell")) && SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file))) &&
              SUCCEEDED(file->Save(p.Shortcut().c_str(), TRUE));
    if (file) file->Release();
    if (link) link->Release();
    return ok;
}
inline void SetText(HKEY k, const wchar_t* name, const wstring& v) { RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)v.c_str(), DWORD((v.size() + 1) * 2)); }
inline bool Register(const Places& p, const wstring& folder, const wstring& version) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, p.UninstallKey().c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr)) return false;
    wstring exe = folder + L"\\" PEBBLE_EXE;
    SetText(k, L"DisplayName", L"Pebble Shell");
    SetText(k, L"DisplayVersion", version);
    SetText(k, L"DisplayIcon", exe);
    SetText(k, L"Publisher", L"moksha");
    SetText(k, L"InstallLocation", folder);
    SetText(k, L"URLInfoAbout", L"https://github.com/anlyetim/pebble-shell");
    SetText(k, L"UninstallString", L"\"" + exe + L"\" --uninstall");
    SetText(k, L"QuietUninstallString", L"\"" + exe + L"\" --uninstall --quiet");
    DWORD one = 1, kb = 0;
    for (auto f : kFiles) {
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (GetFileAttributesExW((folder + L"\\" + f).c_str(), GetFileExInfoStandard, &a)) kb += a.nFileSizeLow / 1024;
    }
    RegSetValueExW(k, L"NoModify", 0, REG_DWORD, (const BYTE*)&one, 4);
    RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, (const BYTE*)&one, 4);
    RegSetValueExW(k, L"EstimatedSize", 0, REG_DWORD, (const BYTE*)&kb, 4);
    RegCloseKey(k);
    return true;
}
inline bool SetAutostart(const Places& p, const wstring& exe, bool on) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, p.RunKey().c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr)) return false;
    wstring line = L"\"" + exe + L"\" --startup";
    LSTATUS r = on ? RegSetValueExW(k, L"PebbleShell", 0, REG_SZ, (const BYTE*)line.c_str(), DWORD((line.size() + 1) * 2)) : RegDeleteValueW(k, L"PebbleShell");
    RegCloseKey(k);
    return !r || (!on && r == ERROR_FILE_NOT_FOUND);
}

// ---- removing

// While the shell's touchpad gestures are on, Windows' own swipes are off and the settings file notes what they were
// ("windowsSwipes", -1: there was no value, -2: not changed). A normal end and the guard give them back; this is for a
// copy that was killed together with its guard and is then removed, because the note goes with the settings.
// Explorer keeps the two values in memory and reads them again only when told, with the call Windows' Settings app makes
// (undocumented; if it fails, they count from Explorer's next start). On a thread of its own: Explorer may not answer.
struct ExplorerChoices : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE ReadAgain(int id) = 0;
};
inline void TellExplorer() {
    HANDLE t = CreateThread(nullptr, 0, [](LPVOID) WINAPI -> DWORD {
        constexpr GUID shellClass{0xc2f03a33, 0x21f5, 0x47fa, {0xb4, 0xbb, 0x15, 0x63, 0x62, 0xa2, 0xf2, 0x39}};
        constexpr GUID service{0x53660488, 0x8855, 0x460b, {0xa9, 0xab, 0x5c, 0xfc, 0x6b, 0x50, 0x12, 0xca}};
        constexpr GUID id{0x4214f6fa, 0xeb36, 0x4e2f, {0x9c, 0xa2, 0x23, 0xfd, 0xc1, 0x83, 0x2d, 0xf7}};
        constexpr GUID provider{0x6d5140c1, 0x7436, 0x11ce, {0x80, 0x34, 0x00, 0xaa, 0x00, 0x60, 0x09, 0xfa}};
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IServiceProvider* shell = nullptr;
        ExplorerChoices* choices = nullptr;
        if (SUCCEEDED(CoCreateInstance(shellClass, nullptr, CLSCTX_LOCAL_SERVER | CLSCTX_NO_CODE_DOWNLOAD, provider, (void**)&shell)) && shell &&
            SUCCEEDED(shell->QueryService(service, id, (void**)&choices)) && choices)
            for (int which : {0x11, 0x12}) choices->ReadAgain(which);  // three fingers, four fingers
        if (choices) choices->Release();
        if (shell) shell->Release();
        CoUninitialize();
        return 0;
    }, nullptr, 0, nullptr);
    if (!t) return;
    WaitForSingleObject(t, 5000);
    CloseHandle(t);
}
inline void ReturnSwipes(const Places& p) {
    for (auto name : {L"state.dat", L"state.bak"}) {
        HANDLE f = CreateFileW((p.DataFolder() + L"\\" + name).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        LARGE_INTEGER size{};
        std::string all;
        DWORD got = 0;
        if (GetFileSizeEx(f, &size) && size.QuadPart < (16 << 20)) all.resize(size_t(size.QuadPart));
        if (!all.empty() && !ReadFile(f, all.data(), DWORD(all.size()), &got, nullptr)) got = 0;
        CloseHandle(f);
        all.resize(got);
        size_t at = all.find("\ns\twindowsSwipes\t");
        int kept[2] = {-2, -2};
        if (at == all.npos || sscanf(all.c_str() + at + 17, "%d,%d", &kept[0], &kept[1]) != 2) continue;
        bool put = false;
        for (int i = 0; i < 2; i++) {
            auto value = i ? L"FourFingerSlideEnabled" : L"ThreeFingerSlideEnabled";
            DWORD now = 1, n = sizeof(now), was = DWORD(kept[i]);
            if (kept[i] == -2 || RegGetValueW(HKEY_CURRENT_USER, p.TouchpadKey().c_str(), value, RRF_RT_REG_DWORD, nullptr, &now, &n) || now) continue;
            if (kept[i] < 0) RegDeleteKeyValueW(HKEY_CURRENT_USER, p.TouchpadKey().c_str(), value);
            else RegSetKeyValueW(HKEY_CURRENT_USER, p.TouchpadKey().c_str(), value, REG_DWORD, &was, sizeof(was));
            put = true;
        }
        if (put && p.testRoot.empty()) TellExplorer();
        return;
    }
}

// The same for the colors of Terminal, PowerShell and cmd: only the app knows how to take them back, so it is asked to, if
// its note about them is still there. Copies that do not know the call have no such note.
inline void ReturnTerminal(const Places& p, const wstring& folder) {
    HANDLE f = CreateFileW((p.DataFolder() + L"\\state.dat").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size{};
    std::string all;
    DWORD got = 0;
    if (GetFileSizeEx(f, &size) && size.QuadPart < (16 << 20)) all.resize(size_t(size.QuadPart));
    if (!all.empty() && !ReadFile(f, all.data(), DWORD(all.size()), &got, nullptr)) got = 0;
    CloseHandle(f);
    all.resize(got);
#ifndef PEBBLE_TEST
    if (!p.testRoot.empty()) return;
#endif
    // Wallpapers are made ahead, also before one was ever chosen: then only their folder tells.
    const bool pictures = GetFileAttributesW((p.DataFolder() + L"\\Wallpapers").c_str()) != INVALID_FILE_ATTRIBUTES;
    if (folder.empty() || (!pictures && all.find("\ns\tterminal.") == all.npos && all.find("\ns\twallpaperMemory\t") == all.npos)) return;
    wstring exe = folder + L"\\" PEBBLE_EXE, line = L"\"" + exe + L"\" --put-back";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return;
    WaitForSingleObject(pi.hProcess, 20000);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

// The copies of pinned shortcuts: only files of the kinds the app copies, and never through a link to another folder.
inline void ForgetPins(const wstring& pins) {
    const DWORD a = GetFileAttributesW(pins.c_str());
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY) || a & FILE_ATTRIBUTE_REPARSE_POINT) return;
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((pins + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const wstring name = f.cFileName;
        const size_t dot = name.find_last_of(L'.');
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || dot == name.npos) continue;
        const wstring path = pins + L"\\" + name;
        for (auto ext : {L".lnk", L".url", L".appref-ms"}) if (!_wcsicmp(name.c_str() + dot, ext)) {
            if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);  // copied with the original's mark
            DeleteFileW(path.c_str());
        }
    } while (FindNextFileW(h, &f));
    FindClose(h);
    RemoveDirectoryW(pins.c_str());  // only if empty
}

// Deletes what the setup put there. Files still in use (this very program when it is the app, a library a program is
// slow to let go of) are renamed and deleted by Windows' "run once" list at the next sign-in, with the folder.
inline void Remove(const Places& p, const wstring& folder) {
    SetAutostart(p, folder + L"\\" PEBBLE_EXE, false);
    RegDeleteTreeW(HKEY_CURRENT_USER, p.UninstallKey().c_str());
    DeleteFileW(p.Shortcut().c_str());
    ReturnSwipes(p);
    wstring data = p.DataFolder();
    for (auto name : {L"state.dat", L"state.bak", L"state.tmp", L"advanced.ini", L"crash.txt", L"symbols.txt", L"symbols.pdb", L"symbols.txt.new"})
        DeleteFileW((data + L"\\" + name).c_str());
    RemoveDirectoryW((data + L"\\Wallpapers").c_str());  // only if empty: a picture the desktop shows stays
    ForgetPins(data + L"\\Pins");
    RemoveDirectoryW(data.c_str());
    if (folder.empty()) return;
    bool left = false;
    for (auto f : kFiles) {
        wstring path = folder + L"\\" + f;
        if (!DeleteFileW(path.c_str()) && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) left = true;
        DeleteFileW((path + L".new").c_str());
        DeleteFileW((path + L".previous").c_str());
    }
    CleanOld(folder);
    if (!RemoveDirectoryW(folder.c_str()) && GetFileAttributesW(folder.c_str()) != INVALID_FILE_ATTRIBUTES) left = true;
    if (!left) return;
    // A hidden command prompt keeps trying for a little while (the app ends a moment after it asked for this), and the
    // run-once list tries again at the next sign-in.
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    wstring dels;
    for (auto f : kFiles) dels += L"del /f /q \"" + folder + L"\\" + f + L"\" 2>nul & ";
    dels += L"del /f /q \"" + folder + L"\\*.old\" 2>nul & rmdir \"" + folder + L"\" 2>nul";
    wstring cmd = wstring(sys) + L"\\cmd.exe";
    wstring loop = L"\"" + cmd + L"\" /d /c \"for /l %i in (1,1,15) do @(" + dels + L" & if not exist \"" + folder + L"\" (exit) else (ping -n 2 127.0.0.1 >nul))\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(cmd.c_str(), loop.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, sys, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    HKEY k;
    if (!RegCreateKeyExW(HKEY_CURRENT_USER, p.RunOnceKey().c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr)) {
        SetText(k, L"PebbleShellCleanup", L"\"" + cmd + L"\" /d /c \"" + dels + L"\"");
        RegCloseKey(k);
    }
}
}  // namespace Package
