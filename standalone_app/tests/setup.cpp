// Tries PebbleShellAppSetup.exe in trial mode (--test-root) on a desktop of its own that is never shown: installing,
// updating while a file is in use, choices, removing, and pictures of the window in both languages.
//   setup.exe <PebbleShellAppSetup.exe> <empty folder>
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <gdiplus.h>
#include <cstdio>
#include <functional>
#include <string>
using std::wstring;
static wstring exe, dir, root;
static int failed = 0;
static HANDLE job;
static void Say(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; fflush(stdout); }
static bool Until(std::function<bool()> f, int ms = 15000) { for (ULONGLONG t = GetTickCount64(); GetTickCount64() - t < (ULONGLONG)ms; Sleep(50)) if (f()) return true; return f(); }
static bool Exists(const wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static wstring Reg(const wchar_t* key, const wchar_t* name) {
    wchar_t b[1024]{};
    DWORD n = sizeof(b);
    return RegGetValueW(HKEY_CURRENT_USER, (wstring(L"Software\\PebbleShellAppSetupTest\\") + key).c_str(), name, RRF_RT_REG_SZ, nullptr, b, &n) ? L"" : b;
}
static DWORD Run(const wstring& args, DWORD wait = 60000, HANDLE* keep = nullptr) {
    STARTUPINFOW si{sizeof(si)};
    wstring desk = L"PebbleSetupTest", line = L"\"" + exe + L"\" --test-root=\"" + root + L"\" " + args;
    si.lpDesktop = desk.data();
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) return 999;
    AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    if (keep) { *keep = pi.hProcess; return 0; }
    DWORD code = 998;
    if (WaitForSingleObject(pi.hProcess, wait) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
    else TerminateProcess(pi.hProcess, 997);
    CloseHandle(pi.hProcess);
    return code;
}
static bool PackagesMayRead(const wstring& path) {
    PACL acl = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &acl, nullptr, &sd)) return false;
    PSID all = nullptr;
    ConvertStringSidToSidW(L"S-1-15-2-1", &all);
    bool found = false;
    for (DWORD i = 0; acl && i < acl->AceCount; i++) {
        ACCESS_ALLOWED_ACE* a = nullptr;
        if (GetAce(acl, i, (void**)&a) && a->Header.AceType == ACCESS_ALLOWED_ACE_TYPE && EqualSid((PSID)&a->SidStart, all) && (a->Mask & FILE_GENERIC_READ) == FILE_GENERIC_READ) found = true;
    }
    LocalFree(all);
    LocalFree(sd);
    return found;
}
static HWND Find(DWORD pid) {
    struct S { DWORD pid; HWND h; } s{pid, nullptr};
    HDESK d = OpenDesktopW(L"PebbleSetupTest", 0, FALSE, DESKTOP_READOBJECTS | DESKTOP_ENUMERATE);
    EnumDesktopWindows(d, [](HWND h, LPARAM p) -> BOOL {
        auto& s = *(S*)p;
        DWORD q = 0;
        wchar_t c[64];
        GetWindowThreadProcessId(h, &q);
        GetClassNameW(h, c, 64);
        if (q == s.pid && !wcscmp(c, L"PebbleShellAppSetup")) s.h = h;
        return TRUE;
    }, (LPARAM)&s);
    CloseDesktop(d);
    return s.h;
}
static wstring Text(HWND h) { wchar_t b[300]{}; GetWindowTextW(h, b, 300); return b; }
static bool Shot(HWND h, const wstring& file) {
    RECT r;
    GetWindowRect(h, &r);
    int w = r.right - r.left, ht = r.bottom - r.top;
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, ht);
    HGDIOBJ was = SelectObject(dc, bmp);
    bool ok = PrintWindow(h, dc, 2);
    SelectObject(dc, was);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    Gdiplus::Bitmap b(bmp, nullptr);
    CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    ok = ok && b.Save(file.c_str(), &png, nullptr) == Gdiplus::Ok;
    DeleteObject(bmp);
    return ok;
}
// The exact version ("v1.0r57") as a file's properties show it.
static wstring FileVersion(const wstring& path) {
    DWORD none, n = GetFileVersionInfoSizeW(path.c_str(), &none);
    std::string b(n, 0);
    wchar_t* s = nullptr;
    UINT len = 0;
    return n && GetFileVersionInfoW(path.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\StringFileInfo\\040904B0\\ProductVersion", (void**)&s, &len) ? s : L"";
}
static bool Shows(HWND h, const wstring& what) {
    std::pair<const wstring*, bool> p{&what, false};
    EnumChildWindows(h, [](HWND c, LPARAM l) -> BOOL { auto& p = *(std::pair<const wstring*, bool>*)l; if (Text(c).find(*p.first) != wstring::npos) p.second = true; return TRUE; }, (LPARAM)&p);
    return p.second;
}
static void Press(HWND h, int id);
// The first page over an installed copy that says it is `version`.
static void Over(const wchar_t* version, const wchar_t* title, const wchar_t* now, const char* what) {
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest\\Uninstall", L"DisplayVersion", REG_SZ, version, DWORD(wcslen(version) + 1) * 2);
    HANDLE p;
    Run(L"--window --lang=en", 0, &p);
    HWND h = nullptr;
    Until([&] { return (h = Find(GetProcessId(p))) != nullptr; }, 8000);
    Sleep(400);
    Say(h && Shows(h, title + FileVersion(exe)) && Shows(h, now), what);
    if (h) Shot(h, dir + L"\\over-" + version + L".png");
    Press(h, 103);
    WaitForSingleObject(p, 5000);
    CloseHandle(p);
}
static void Press(HWND h, int id) { PostMessageW(h, WM_COMMAND, MAKEWPARAM(id, 0), (LPARAM)GetDlgItem(h, id)); }
static bool Ended(HWND h) { auto t = Text(GetDlgItem(h, 103)); return (t == L"Close" || t == L"Kapat") && IsWindowEnabled(GetDlgItem(h, 103)) && !IsWindowVisible(GetDlgItem(h, 101)); }
static void Window(const wchar_t* lang) {
    wstring l = lang, a = L"--window --lang=" + l;
    HANDLE p;
    Run(a, 0, &p);
    HWND h = nullptr;
    Until([&] { return (h = Find(GetProcessId(p))) != nullptr; }, 8000);
    Sleep(500);
    bool installed = !Reg(L"Uninstall", L"InstallLocation").empty();
    Say(h && Shot(h, dir + L"\\" + (installed ? L"update-" : L"ready-") + l + L".png"), "a picture of the first page");
    if (!installed) {
        Press(h, 106);  // start with Windows
        Sleep(200);
        Shot(h, dir + L"\\ready-on-" + l + L".png");
        Press(h, 101);
        Say(Until([&] { return Ended(h); }, 30000), "installs from the window");
        Sleep(600);
        Shot(h, dir + L"\\done-" + l + L".png");
        Say(!Reg(L"Run", L"PebbleShell").empty(), "the switch turned start with Windows on");
    } else {
        Press(h, 102);
        Sleep(300);
        Shot(h, dir + L"\\remove-" + l + L".png");
        Press(h, 101);
        Say(Until([&] { return Ended(h); }, 30000), "removes from the window");
        Sleep(400);
        Shot(h, dir + L"\\removed-" + l + L".png");
    }
    Press(h, 103);
    Say(WaitForSingleObject(p, 5000) == WAIT_OBJECT_0, "the window closes");
    CloseHandle(p);
}
int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    exe = argv[1];
    dir = argv[2];
    root = dir + L"\\root";
    const bool pictures = argc > 3 && !wcscmp(argv[3], L"pictures");  // only the README pictures, with a path that names nobody
    CreateDirectoryW(dir.c_str(), nullptr);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt;
    Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
    lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_JOB_MEMORY;
    lim.JobMemoryLimit = 1536ull << 20;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &lim, sizeof(lim));
    HDESK d = CreateDesktopW(L"PebbleSetupTest", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!d || !SetThreadDesktop(d)) { printf("no desktop\n"); return 3; }
    if (pictures) {
        for (auto l : {L"en", L"tr"}) {
            HANDLE p;
            Run(L"--window --lang=" + wstring(l) + L" --dir=\"C:\\Users\\User\\AppData\\Local\\Programs\\PebbleShell\"", 0, &p);
            HWND h = nullptr;
            Until([&] { return (h = Find(GetProcessId(p))) != nullptr; }, 8000);
            Sleep(600);
            Say(h && Shot(h, dir + L"\\ready-" + l + L".png"), "README picture");
            Press(h, 103);
            WaitForSingleObject(p, 5000);
            CloseHandle(p);
        }
        return failed;
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest");
    wstring folder = root + L"\\programs\\PebbleShell";
    const wchar_t* files[] = {L"PebbleShell.exe", L"PebbleShellHelper64.exe", L"PebbleShellHelper32.exe", L"PebbleShellHost64.dll", L"PebbleShellHost32.dll"};

    // without a window
    Say(Run(L"--install") == 0, "installs without a window");
    bool all = true;
    for (auto f : files) all &= Exists(folder + L"\\" + f);
    Say(all, "all five files are there (the shell, both helpers, both libraries)");
    Say(Exists(root + L"\\Pebble Shell.lnk"), "a Start menu shortcut");
    Say(_wcsicmp(Reg(L"Uninstall", L"InstallLocation").c_str(), folder.c_str()) == 0, "it is listed in Settings > Apps with its folder");
    const wstring version = FileVersion(exe);
    printf("      version %ls\n", version.c_str());
    all = version.size() > 5 && version[0] == L'v';
    for (auto f : files) all &= FileVersion(folder + L"\\" + f) == version;
    Say(all, "the setup and the five files carry the same exact version");
    Say(Reg(L"Uninstall", L"DisplayVersion") == version, "Settings > Apps shows it");
    Over(L"1.0", L"Update to Pebble Shell ", L"a version before v1.0r57", "over r49 or r56: says what it brings and that an older one is there");
    Over(version.c_str(), L"Reinstall Pebble Shell ", version.c_str(), "over the same version: reinstall");
    Over(L"v1.0r58", L"Update to Pebble Shell ", L"v1.0r58", "over v1.0r58: an update");
    Over(L"v1.0r9999", L"Update to Pebble Shell ", L"v1.0r9999", "over any v1.0rNN, whatever its number: an update");
    Over(L"v1.0.99", L"Go back to Pebble Shell ", L"v1.0.99", "over a newer one: says so");
    Over(L"v1.1.0", L"Go back to Pebble Shell ", L"v1.1.0", "over a newer second number: says so");
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest\\Uninstall", L"DisplayVersion", REG_SZ, L"1.0", 8);
    Say(Reg(L"Uninstall", L"UninstallString").find(L"--uninstall") != wstring::npos, "Settings > Apps can remove it");
    Say(Reg(L"Run", L"PebbleShell").empty(), "start with Windows stays off unless chosen");
    Say(PackagesMayRead(folder), "programs in app containers may read the folder (Windows' notification pop-ups)");
    Say(Exists(root + L"\\data") && PackagesMayRead(root + L"\\data"), "the settings folder too");

    // an update while a dressed program still holds a library
    HMODULE held = LoadLibraryExW((folder + L"\\PebbleShellHost64.dll").c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    Say(held != nullptr, "(a library is held open, as a dressed program would)");
    Say(Run(L"--install --autostart") == 0, "updates while a library is in use");
    WIN32_FIND_DATAW fd;
    HANDLE fh = FindFirstFileW((folder + L"\\*.old").c_str(), &fd);
    Say(Reg(L"Uninstall", L"DisplayVersion") == version, "an update from 1.0 notes the new version");
    Say(fh != INVALID_HANDLE_VALUE, "the library in use was moved aside instead");
    if (fh != INVALID_HANDLE_VALUE) FindClose(fh);
    Say(Exists(folder + L"\\PebbleShellHost64.dll"), "and the new one is in place");
    Say(Reg(L"Run", L"PebbleShell").find(L"--startup") != wstring::npos, "start with Windows on when chosen");
    FreeLibrary(held);

    // another folder
    // as left by a copy that was killed with its guard while touchpad gestures were on
    const wchar_t* pad = L"Software\\PebbleShellAppSetupTest\\PrecisionTouchPad";
    DWORD zero = 0, three = 9, n = sizeof(DWORD);
    RegSetKeyValueW(HKEY_CURRENT_USER, pad, L"ThreeFingerSlideEnabled", REG_DWORD, &zero, 4);
    RegSetKeyValueW(HKEY_CURRENT_USER, pad, L"FourFingerSlideEnabled", REG_DWORD, &zero, 4);
    if (FILE* f = _wfopen((root + L"\\data\\state.dat").c_str(), L"wb")) { fputs("PebbleShell 1\ns\twindowsSwipes\t1,-1\nend\t0\n", f); fclose(f); }
    Say(Run(L"--remove") == 0, "removes without a window");
    Say(!RegGetValueW(HKEY_CURRENT_USER, pad, L"ThreeFingerSlideEnabled", RRF_RT_REG_DWORD, nullptr, &three, &n) && three == 1 &&
            RegGetValueW(HKEY_CURRENT_USER, pad, L"FourFingerSlideEnabled", RRF_RT_REG_DWORD, nullptr, &three, &n) == ERROR_FILE_NOT_FOUND, "Windows' own touchpad swipes are as they were");
    Say(Until([&] { return !Exists(folder); }, 20000), "its folder is gone, the moved-aside copy too");
    Say(Reg(L"Uninstall", L"InstallLocation").empty() && Reg(L"Run", L"PebbleShell").empty() && !Exists(root + L"\\Pebble Shell.lnk"), "no entry, start-up line or shortcut left");
    Say(!Exists(root + L"\\data"), "no settings left");
    wstring other = root + L"\\Other Place\\PebbleShell";
    Say(Run(L"--install --dir=\"" + other + L"\"") == 0 && Exists(other + L"\\PebbleShell.exe"), "installs into a folder of one's choice");
    Run(L"--remove");
    Say(Until([&] { return !Exists(other); }, 20000), "and removes it from there");

    // the window, in both languages
    for (auto l : {L"tr", L"en"}) {
        Window(l);  // install
        Window(l);  // remove
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest");
    printf("%s: %d failed\n", failed ? "FAILED" : "PASSED", failed);
    return failed;
}
