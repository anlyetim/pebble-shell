// Tries PebbleShellAppSetup.exe in trial mode (--test-root) on a desktop of its own that is never shown: installing,
// updating while a file is in use, choices, removing, and pictures of the window in both languages.
//   setup.exe <PebbleShellAppSetup.exe> <empty folder>
//   setup.exe <the published PebbleShellAppSetup.exe> <empty folder> after <a newer PebbleShellAppSetup.exe>    updating the published one
//   setup.exe <PebbleShellTestAppSetup.exe> <empty folder> newest <a newer PebbleShellTestAppSetup.exe>    looking for a newer release
#include "github.h"
#include "names.h"
#include "../src/setup/package.h"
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
    Run(L"--window --no-look --lang=en", 0, &p);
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
// While it downloads, Close can be used as well: it calls that off.
static bool Ended(HWND h) { auto t = Text(GetDlgItem(h, 103)); return !Shows(h, L"Downloading") && !Shows(h, L"indiriliyor") && !Shows(h, L"Looking") && !Shows(h, L"bak\u0131l\u0131yor") && (t == L"Close" || t == L"Kapat") && IsWindowEnabled(GetDlgItem(h, 103)) && !IsWindowVisible(GetDlgItem(h, 101)); }
static void Window(const wchar_t* lang) {
    wstring l = lang, a = L"--window --no-look --lang=" + l;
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
// The window with a stand-in for GitHub.
static HWND Open(const wchar_t* lang, HANDLE& p, const wchar_t* more = L"") { Run(L"--window --lang=" + wstring(lang) + more, 0, &p); HWND h = nullptr; Until([&] { return (h = Find(GetProcessId(p))) != nullptr; }, 8000); Sleep(300); return h; }
static void Shut(HWND h, HANDLE p) { Press(h, 103); Say(WaitForSingleObject(p, 5000) == WAIT_OBJECT_0, "the window closes"); CloseHandle(p); }
// Older from newer, in the order the releases come.
static void Order() {
    const wchar_t* all[] = {L"v1.0r57", L"v1.0r58", L"v1.0r9999", L"v1.0.1", L"v1.0.1r1", L"v1.0.1r2", L"v1.0.1r10", L"v1.0.2", L"v1.0.2r1", L"v1.0.3", L"v1.0.4", L"v1.0.5", L"v1.1.0", L"v2.0.0"};
    bool up = Package::ReleaseNumber(all[0]) > 0, none = true;
    for (size_t i = 1; i < std::size(all); i++) up &= Package::ReleaseNumber(all[i - 1]) < Package::ReleaseNumber(all[i]);
    Say(up, "v1.0r58 < v1.0.1 < v1.0.1r1 < v1.0.1r2 < v1.0.1r10 < v1.0.2 < v1.0.2r1 < v1.0.3 < v1.0.4 < v1.0.5");
    for (auto n : {L"", L"1.0", L"v1", L"v1.0", L"v1.0.", L"v1.0.1r", L"v1.0.1r1x", L"v1.0r1.1", L"v1.0.1.1", L"v1.0.1r1r2", L"v1.0.99999", L"nightly"}) none &= !Package::ReleaseNumber(n);
    Say(none, "other names are no versions");
}
// The published v1.0.1 updated by the new setup; both are release builds, in trial mode.
static int After(const wstring& newer) {
    wstring folder = root + L"\\programs\\PebbleShell";
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest");
    const wstring version = FileVersion(newer); printf("      %ls, then %ls\n", FileVersion(exe).c_str(), version.c_str());
    Say(Run(L"--install --autostart") == 0 && Reg(L"Uninstall", L"DisplayVersion") == V(L"v1.0.1"), V("the published v1.0.1 is installed, starting with Windows"));
    if (FILE* f = _wfopen((root + L"\\data\\state.dat").c_str(), L"wb")) { fputs("mine", f); fclose(f); }
    const wstring old = exe; exe = newer;
    auto check = [&] { bool all = true; Package::Places here; for (int i = 0; i < Package::kFileCount; i++) all &= Package::Needed(here, i) ? FileVersion(folder + L"\\" + Package::kFiles[i]) == version : !Exists(folder + L"\\" + Package::kFiles[i]); char b[9]{}; if (FILE* f = _wfopen((root + L"\\data\\state.dat").c_str(), L"rb")) { fread(b, 1, 8, f); fclose(f); } bool good = all && Reg(L"Uninstall", L"DisplayVersion") == version && !Reg(L"Run", L"PebbleShell").empty() && !strcmp(b, "mine"); if (!good) printf("      files %d, noted %ls, start %ls, settings %.8s\n", all, Reg(L"Uninstall", L"DisplayVersion").c_str(), Reg(L"Run", L"PebbleShell").c_str(), b); return good; };
    HANDLE p; Run(L"--window --no-look --lang=en", 0, &p); HWND h = nullptr; Until([&] { return (h = Find(GetProcessId(p))) != nullptr; }, 8000); Sleep(400);
    Say(Shows(h, L"Update to Pebble Shell " + version) && Shows(h, V(L"Installed now: v1.0.1.")) && Text(GetDlgItem(h, 101)) == L"Update", V("the new setup offers the update from v1.0.1")); Shot(h, dir + V(L"\\update-from-v1.0.1.png"));
    const ULONGLONG began = GetTickCount64(); Press(h, 101); { const bool over = Until([&] { return Ended(h) && Shows(h, L"Done."); }, 30000); printf("      %s after %llu ms\n", over ? "done" : "not done", GetTickCount64() - began); Shot(h, dir + L"\\update-done.png"); Say(over && check(), "all five files are new; settings and start with Windows stayed"); } Press(h, 103); WaitForSingleObject(p, 5000); CloseHandle(p);
    exe = old; Run(L"--install --autostart"); exe = newer; Say(Run(L"--update") == 0 && check(), "the same without a window, as the app does it"); 
    Over(L"v1.0.5r9", L"Go back to Pebble Shell ", L"v1.0.5r9", "over v1.0.5r9: says that it is newer"); Over(L"v1.0.5r10", L"Go back to Pebble Shell ", L"v1.0.5r10", "over v1.0.5r10 as well");
    Run(L"--remove"); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest"); printf("%s: %d failed\n", failed ? "FAILED" : "PASSED", failed); return failed;
}
static int Newest(const wstring& newer) {
    const wstring app = root + L"\\programs\\PebbleShell\\PebbleShellTest.exe";
    const auto good = GitHub::Load(newer), sums = GitHub::Sums(GitHub::Sha(good));
    SetEnvironmentVariableW(L"PEBBLE_TEST_DIR", dir.c_str());
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest");
    Say(GitHub::Open() && FileVersion(exe) == V(L"v1.0.1") && FileVersion(newer) == V(L"v1.0.1r1"), V("(a setup of v1.0.1, and GitHub with v1.0.1r1)"));
    auto left = [] { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\PebbleShellUpdate-*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) FindClose(h); return h != INVALID_HANDLE_VALUE; };
    Order();
    HANDLE p; HWND h;
    for (auto l : {L"en", L"tr"}) {
        const wstring n = wstring(L"-") + l + L".png";
        const bool en = !wcscmp(l, L"en");
        GitHub::Offer(V("v1.0.1"), "", ""); { std::lock_guard g(GitHub::lock); GitHub::asked.clear(); } GitHub::wait = 1500;
        h = Open(l, p); Shot(h, dir + L"\\looking" + n); Say(IsWindowEnabled(GetDlgItem(h, 101)) && Shows(h, V(L"v1.0.1")), "the window is there at once, while it still looks");
        GitHub::wait = 0; Say(Until([&] { return Shows(h, en ? L"This is the newest version" : L"En yeni s\u00fcr\u00fcm bu"); }), "the same version: says that it is the newest"); Sleep(300); Shot(h, dir + L"\\same" + n); Shut(h, p);
        GitHub::Offer(V("v1.0.1r1"), good, sums);
        h = Open(l, p); Say(Until([&] { return Shows(h, V(L"Pebble Shell v1.0.1r1")); }), "a newer one: shows it"); Sleep(300); Shot(h, dir + L"\\newer" + n);
        Say(!GitHub::Asked().empty() && GitHub::Asked().find("/PebbleShellAppSetup.exe") == std::string::npos, "nothing is downloaded before the click");
        if (en) Press(h, 106);  // start with Windows
        const int before = GitHub::count; GitHub::slow = 25; Press(h, 101); Sleep(1300); Shot(h, dir + L"\\getting" + n); Say(Until([&] { return Ended(h); }, 60000), "a click downloads and installs it"); GitHub::slow = 0; Sleep(500); Shot(h, dir + L"\\done" + n);
        Say(Shows(h, V(L"Pebble Shell v1.0.1r1")) && FileVersion(app) == V(L"v1.0.1r1") && Reg(L"Uninstall", L"DisplayVersion") == V(L"v1.0.1r1"), V("v1.0.1r1 is installed"));
        Say(GitHub::count == before + 2, "the downloaded setup did not look again (no loop)"); Say(!left(), "the download is deleted"); Say(Reg(L"Run", L"PebbleShell").empty() != en, "start with Windows only where it was chosen"); Shut(h, p);
        // on top of the newer one
        h = Open(l, p); Say(Until([&] { return Shows(h, en ? V(L"Reinstall Pebble Shell v1.0.1r1") : V(L"Yeniden kur: Pebble Shell v1.0.1r1")); }), V("opened again: v1.0.1r1 is there and is the newest")); Shot(h, dir + L"\\again" + n); Shut(h, p);
        if (en) { Say(Run(L"--remove") == 0 && Until([&] { return !Exists(app); }, 20000), "removed"); }
    }
    Run(L"--remove"); Until([&] { return !Exists(app); }, 20000);
    // a click before the answer is there still gets the newest
    GitHub::wait = 1500; h = Open(L"en", p); Press(h, 101); Sleep(200); GitHub::wait = 0; Say(Until([&] { return Ended(h); }, 60000) && FileVersion(app) == V(L"v1.0.1r1"), V("a click before the answer waits for it and installs v1.0.1r1")); Shut(h, p); Run(L"--remove"); Until([&] { return !Exists(app); }, 20000);
    GitHub::slow = 60; h = Open(L"en", p); Until([&] { return Shows(h, V(L"Pebble Shell v1.0.1r1")); }); Press(h, 101); Sleep(1000); Press(h, 103); Say(WaitForSingleObject(p, 3000) == WAIT_OBJECT_0 && !Exists(app), "a download can be called off with Close; nothing is installed"); CloseHandle(p); GitHub::slow = 0;
    { WIN32_FIND_DATAW f; HANDLE x = FindFirstFileW((dir + L"\\PebbleShellUpdate-*").c_str(), &f); if (x != INVALID_HANDLE_VALUE) { FindClose(x); DeleteFileW((dir + L"\\" + f.cFileName + L"\\PebbleShellAppSetup.exe").c_str()); RemoveDirectoryW((dir + L"\\" + f.cFileName).c_str()); } }
    // no usable download: says so, and offers the version inside
    struct { const char* what; const wchar_t* pic; std::string file, list; bool cut; const wchar_t* says; } bad[] = {
        {"wrong hash", L"damaged", good, GitHub::Sums(std::string(64, 'a')), false, L"The download was damaged"},
        {"a file that is too short", L"short", good.substr(0, good.size() / 2), sums, false, L"The download was damaged"},
        {"the connection breaks", L"cut", good, sums, true, L"GitHub could not be reached"}};
    for (auto& b : bad) {
        GitHub::Offer(V("v1.0.1r1"), b.file, b.list); GitHub::cut = b.cut; h = Open(L"en", p); Until([&] { return Shows(h, V(L"Pebble Shell v1.0.1r1")); }); Press(h, 101);
        printf("      %s:\n", b.what); Say(Until([&] { return Shows(h, b.says) && IsWindowVisible(GetDlgItem(h, 101)); }, 40000) && Shows(h, V(L"Install Pebble Shell v1.0.1")) && !Shows(h, V(L"v1.0.1r1")), V("says so and offers v1.0.1")); Sleep(300); Shot(h, dir + L"\\" + b.pic + L"-en.png"); Say(!Exists(app) && !left(), "nothing was installed or kept");
        Press(h, 101); Say(Until([&] { return Ended(h); }, 30000) && FileVersion(app) == V(L"v1.0.1"), V("a second click installs v1.0.1")); Shut(h, p); Run(L"--remove"); Until([&] { return !Exists(app); }, 20000); GitHub::cut = false;
    }
    GitHub::Offer(V("v1.0.1r1"), "", ""); h = Open(L"en", p); Say(Until([&] { return Shows(h, L"This is the newest version"); }) && !Shows(h, V(L"v1.0.1r1")), "a newer release without the app is not offered"); Shut(h, p);
    GitHub::Offer("v1.0r58", good, sums); h = Open(L"en", p); Say(Until([&] { return Shows(h, L"This is the newest version"); }), "an older release is not offered"); Shut(h, p);
    GitHub::Offer(V("v1.0.1r1"), good, sums); int before = GitHub::count; h = Open(L"en", p, L" --no-look"); Sleep(1500); Say(GitHub::count == before && Shows(h, V(L"v1.0.1")) && !Shows(h, V(L"v1.0.1r1")), "--no-look: asks nobody"); Shut(h, p); Say(Run(L"--install") == 0 && GitHub::count == before && FileVersion(app) == V(L"v1.0.1"), "nor does --install without a window");
    Say(Run(L"--update") == 0 && FileVersion(app) == V(L"v1.0.1"), "--update over the same version works"); RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest\\Uninstall", L"DisplayVersion", REG_SZ, L"v1.0.9", 14); Say(Run(L"--update") == 1, "--update never goes back to an older one"); Run(L"--remove"); Until([&] { return !Exists(app); }, 20000);
    closesocket(GitHub::door); Sleep(200);
    for (auto l : {L"en", L"tr"}) { h = Open(l, p); Say(Until([&] { return Shows(h, !wcscmp(l, L"en") ? L"GitHub could not be reached" : L"ula\u015f\u0131lamad\u0131"); }, 40000) && Shows(h, V(L"v1.0.1")), V("offline: says so and offers v1.0.1")); Sleep(300); Shot(h, dir + L"\\offline-" + l + L".png"); if (*l == L't') { Press(h, 101); Say(Until([&] { return Ended(h); }, 30000) && FileVersion(app) == V(L"v1.0.1"), "which installs"); } Shut(h, p); }
    Run(L"--remove");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest");
    printf("%s: %d failed\n", failed ? "FAILED" : "PASSED", failed);
    return failed;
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
    if (argc > 4) { oldName = FileVersion(exe); newName = FileVersion(argv[4]); }
    if (argc > 4 && !wcscmp(argv[3], L"after")) return After(argv[4]);
    if (argc > 4 && !wcscmp(argv[3], L"newest")) return Newest(argv[4]);
    if (pictures) {
        for (auto l : {L"en", L"tr"}) {
            HANDLE p;
            Run(L"--window --no-look --lang=" + wstring(l) + L" --dir=\"C:\\Users\\User\\AppData\\Local\\Programs\\PebbleShell\"", 0, &p);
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
    Over(L"v1.0.1r7", L"Update to Pebble Shell ", L"v1.0.1r7", "over v1.0.1r7: an update");
    Over(L"v1.0.5r9", L"Go back to Pebble Shell ", L"v1.0.5r9", "over v1.0.5r9, a later small update: says that it is newer");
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

    // an ARM computer, pretended: other files, and the ones an earlier version put there go
    if (!Package::Places().arm) {
        const auto has = [&](const wchar_t* f) { return Exists(folder + L"\\" + f) && FileVersion(folder + L"\\" + f) == version; };
        const wchar_t* both[] = {L"PebbleShell.exe", L"PebbleShellHelper32.exe", L"PebbleShellHost32.dll"};
        bool good = true;
        for (auto f : both) good &= has(f);
        Say(good && !Exists(folder + L"\\PebbleShellHelperArm64.exe") && !Exists(folder + L"\\PebbleShellHostArm64.dll"), "an x64 computer has no files for ARM");
        Say(Run(L"--install --autostart --test-computer=arm64") == 0, "over them: installed as on an ARM computer");
        good = has(L"PebbleShellHelperArm64.exe") && has(L"PebbleShellHostArm64.dll");
        for (auto f : both) good &= has(f);
        Say(good && !Exists(folder + L"\\PebbleShellHelper64.exe") && !Exists(folder + L"\\PebbleShellHost64.dll"), "with the ARM64 helper and library, without the x64 ones");
        Say(Run(L"--update --test-computer=arm64") == 0 && has(L"PebbleShellHostArm64.dll") && !Exists(folder + L"\\PebbleShellHost64.dll"), "an update there as the app does it");
        Say(Run(L"--install --autostart") == 0 && has(L"PebbleShellHost64.dll") && !Exists(folder + L"\\PebbleShellHostArm64.dll"), "and back to those for x64");
    }

    // another folder
    // as left by a copy that was killed with its guard while touchpad gestures were on
    const wchar_t* pad = L"Software\\PebbleShellAppSetupTest\\PrecisionTouchPad";
    DWORD zero = 0, three = 9, n = sizeof(DWORD);
    RegSetKeyValueW(HKEY_CURRENT_USER, pad, L"ThreeFingerSlideEnabled", REG_DWORD, &zero, 4);
    RegSetKeyValueW(HKEY_CURRENT_USER, pad, L"FourFingerSlideEnabled", REG_DWORD, &zero, 4);
    if (FILE* f = _wfopen((root + L"\\data\\state.dat").c_str(), L"wb")) { fputs("PebbleShell 1\ns\twindowsSwipes\t1,-1\nend\t0\n", f); fclose(f); }
    const wstring pins = root + L"\\data\\Pins"; CreateDirectoryW(pins.c_str(), nullptr);
    for (auto n : {L"\\one.lnk", L"\\two (2).URL", L"\\three.appref-ms"}) if (FILE* f = _wfopen((pins + n).c_str(), L"wb")) { fputs("copy", f); fclose(f); }
    SetFileAttributesW((pins + L"\\one.lnk").c_str(), FILE_ATTRIBUTE_READONLY);
    Say(Run(L"--remove") == 0, "removes without a window");
    Say(!Exists(pins), "the copies of pinned shortcuts are gone, a read-only one too");
    Say(!RegGetValueW(HKEY_CURRENT_USER, pad, L"ThreeFingerSlideEnabled", RRF_RT_REG_DWORD, nullptr, &three, &n) && three == 1 &&
            RegGetValueW(HKEY_CURRENT_USER, pad, L"FourFingerSlideEnabled", RRF_RT_REG_DWORD, nullptr, &three, &n) == ERROR_FILE_NOT_FOUND, "Windows' own touchpad swipes are as they were");
    Say(Until([&] { return !Exists(folder); }, 20000), "its folder is gone, the moved-aside copy too");
    Say(Reg(L"Uninstall", L"InstallLocation").empty() && Reg(L"Run", L"PebbleShell").empty() && !Exists(root + L"\\Pebble Shell.lnk"), "no entry, start-up line or shortcut left");
    Say(!Exists(root + L"\\data"), "no settings left");
    wstring other = root + L"\\Other Place\\PebbleShell";
    Say(Run(L"--install --dir=\"" + other + L"\"") == 0 && Exists(other + L"\\PebbleShell.exe"), "installs into a folder of one's choice");
    CreateDirectoryW((root + L"\\data").c_str(), nullptr); CreateDirectoryW(pins.c_str(), nullptr);
    for (auto n : {L"\\copy.lnk", L"\\letter.txt"}) if (FILE* f = _wfopen((pins + n).c_str(), L"wb")) { fputs("copy", f); fclose(f); }
    Run(L"--remove");
    Say(Until([&] { return !Exists(other); }, 20000), "and removes it from there");
    Say(!Exists(pins + L"\\copy.lnk") && Exists(pins + L"\\letter.txt"), "a file of someone else in the folder of pinned shortcuts stays");
    DeleteFileW((pins + L"\\letter.txt").c_str()); RemoveDirectoryW(pins.c_str()); RemoveDirectoryW((root + L"\\data").c_str());

    // the window, in both languages
    for (auto l : {L"tr", L"en"}) {
        Window(l);  // install
        Window(l);  // remove
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest");
    printf("%s: %d failed\n", failed ? "FAILED" : "PASSED", failed);
    return failed;
}
