// Runs the test build on a desktop of its own that is never shown. Everything it starts sits in one job: at most 1.5 GB,
// and all of it ends with this program.   desk.exe <PebbleShellTest.exe> <empty folder> <scenario>
#include "github.h"
#include "names.h"
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <cstdio>
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <algorithm>
static HANDLE job; static std::wstring exe, dir, self; static int failed = 0;
static void Say(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; fflush(stdout); }
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_COPYDATA) { SetPropW(h, L"got", (HANDLE)((INT_PTR)GetPropW(h, L"got") + 1)); return TRUE; } if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProcW(h, m, w, l); }
static int Dialog() {
    HWND h = CreateWindowExW(0, (LPCWSTR)(ULONG_PTR)32770, L"Sample dialog", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120, 420, 300, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    (void)h; MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
static bool HasModule(DWORD pid, const wchar_t* part) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (s == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W e{sizeof(e)}; bool found = false;
    for (BOOL k = Module32FirstW(s, &e); k && !found; k = Module32NextW(s, &e)) { std::wstring n = e.szModule, w = part; for (auto* s : {&n, &w}) CharLowerW(s->data()); if (n.find(w) != n.npos) found = true; }
    CloseHandle(s); return found;
}
// With the property "Slow" it takes its time to show itself and to take a size, as real programs do.
static LRESULT CALLBACK SampleProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_WINDOWPOSCHANGING) if (const DWORD ms = DWORD((UINT_PTR)GetPropW(h, L"Slow"))) { auto* p = (WINDOWPOS*)l; if (p->flags & SWP_SHOWWINDOW) Sleep(ms); else if (!(p->flags & SWP_NOSIZE)) Sleep(ms / 2); }
    return Proc(h, m, w, l);
}
static int Window(int n) {
    WNDCLASSW c{}; c.lpfnWndProc = SampleProc; c.lpszClassName = L"SampleApp"; c.hInstance = GetModuleHandleW(nullptr); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&c);
    HWND h = CreateWindowExW(0, L"SampleApp", (L"Sample " + std::to_wstring(n)).c_str(), WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60 * n, 60 * n, 640, 420, nullptr, nullptr, c.hInstance, nullptr);
    CreateWindowExW(0, L"EDIT", (L"unsaved " + std::to_wstring(n)).c_str(), WS_CHILD | WS_VISIBLE, 10, 10, 300, 30, h, nullptr, c.hInstance, nullptr);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
// Answers for the icon of a window IconApp with the property "Told", as the library in Explorer does (see PollTray).
static LRESULT CALLBACK TrayProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static const UINT ask = RegisterWindowMessageW(L"PebbleShell.TraySnapshot.v1");
    if (m == ask) { const HWND a = FindWindowW(L"IconApp", nullptr); if (!a || !GetPropW(a, L"Told")) return 0; switch (w) { case 20: return 1; case 21: return (LRESULT)a; case 22: return 7; case 23: return WM_APP + 9; case 24: return (LRESULT)LoadIconW(nullptr, IDI_INFORMATION); } return 0; }
    return Proc(h, m, w, l);
}
static int Tray() {  // stands in for the taskbar, which this desktop does not have
    WNDCLASSW c{}; c.lpfnWndProc = TrayProc; c.lpszClassName = L"Shell_TrayWnd"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    CreateWindowExW(WS_EX_TOOLWINDOW, L"Shell_TrayWnd", L"", WS_POPUP | WS_VISIBLE, 0, GetEnvironmentVariableW(L"PEBBLE_TEST_TOP", nullptr, 0) ? 0 : h - 48, w, 48, nullptr, nullptr, c.hInstance, nullptr);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
static std::wstring Desk() { const wchar_t* own = _wgetenv(L"PEBBLE_DESK"); return own ? own : L"PebbleTest"; }  // another name keeps two runs apart
static HANDLE Start(const std::wstring& file, const std::wstring& args, DWORD* pid = nullptr) {
    STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{}; std::wstring d = Desk(), line = L"\"" + file + L"\" " + args; si.lpDesktop = d.data();
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { printf("start failed %lu\n", GetLastError()); return nullptr; }
    AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); if (pid) *pid = pi.dwProcessId; return pi.hProcess;
}
static bool Until(std::function<bool()> f, int ms = 15000) { for (ULONGLONG t = GetTickCount64(); GetTickCount64() - t < (ULONGLONG)ms; Sleep(50)) if (f()) return true; return f(); }
static HWND Msg() { return FindWindowW(L"PebbleShellMsg", nullptr); }
static LRESULT Ask(HWND h, UINT m, WPARAM w, LPARAM l) { DWORD_PTR r = 0; if (!SendMessageTimeoutW(h, m, w, l, SMTO_ABORTIFHUNG, 8000, &r)) return -999; return (LRESULT)r; }
static LRESULT Cmd(int w, int l = 0) { return Ask(Msg(), WM_APP + 390, w, l); }
static std::vector<HWND> Samples() { std::vector<HWND> v; HWND h = nullptr; while ((h = FindWindowExW(nullptr, h, L"SampleApp", nullptr))) v.push_back(h); return v; }
static int Seen() { int n = 0; for (HWND h : Samples()) n += IsWindowVisible(h) != 0; return n; }
static double Cpu(HANDLE p) { FILETIME a, b, k, u; GetProcessTimes(p, &a, &b, &k, &u); auto v = [](FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 1e4; }; return v(k) + v(u); }
static double Private(HANDLE p) { PROCESS_MEMORY_COUNTERS_EX c{}; c.cb = sizeof(c); GetProcessMemoryInfo(p, (PROCESS_MEMORY_COUNTERS*)&c, sizeof(c)); return c.PrivateUsage / 1048576.; }
static std::string File(const wchar_t*);
static void Measure(HANDLE p, HANDLE g, const char* when, int seconds) {
    if (WaitForSingleObject(p, 0) == WAIT_OBJECT_0) { Say(false, "the shell is still running"); printf("%s", File(L"crash.txt").c_str()); return; }
    SYSTEM_INFO si; GetSystemInfo(&si); double a = Cpu(p), b = g ? Cpu(g) : 0; ULONGLONG t = GetTickCount64(); Sleep(seconds * 1000); double ms = double(GetTickCount64() - t);
    printf("      %-26s shell %.1f MB, cpu %.3f %% of the PC (%.2f %% of a core); guard %.1f MB, cpu %.3f %%\n", when, Private(p), (Cpu(p) - a) / ms * 100 / si.dwNumberOfProcessors, (Cpu(p) - a) / ms * 100, g ? Private(g) : 0, g ? (Cpu(g) - b) / ms * 100 / si.dwNumberOfProcessors : 0); fflush(stdout);
}
static HANDLE GuardOf(DWORD shell) {
    DWORD ids[64 + 2]{}; auto list = (JOBOBJECT_BASIC_PROCESS_ID_LIST*)ids; BYTE room[4096]; list = (JOBOBJECT_BASIC_PROCESS_ID_LIST*)room;
    if (!QueryInformationJobObject(job, JobObjectBasicProcessIdList, list, sizeof(room), nullptr)) return nullptr;
    for (DWORD i = 0; i < list->NumberOfProcessIdsInList; i++) { DWORD id = (DWORD)list->ProcessIdList[i]; if (id == shell) continue; HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | SYNCHRONIZE | PROCESS_TERMINATE, FALSE, id); wchar_t n[1024]; DWORD c = 1024; if (h && QueryFullProcessImageNameW(h, 0, n, &c) && !_wcsicmp(n, exe.c_str())) return h; if (h) CloseHandle(h); }
    return nullptr;
}
static std::string File(const wchar_t* name) { std::string s; if (FILE* f = _wfopen((dir + L"\\" + name).c_str(), L"rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof(b), f))) s.append(b, n); fclose(f); } return s; }
static void Put(const wchar_t* name, const std::string& s) { if (FILE* f = _wfopen((dir + L"\\" + name).c_str(), L"wb")) { fwrite(s.data(), 1, s.size(), f); fclose(f); } }
static std::wstring area1;
static bool Has(const wchar_t* file, const char* what) { return File(file).find(what) != std::string::npos; }
static HANDLE Shell(DWORD* pid, HWND* tiling) {
    HANDLE p = Start(exe, L"", pid);
    bool up = Until([&] { *tiling = FindWindowW(L"PebbleShellTiling", nullptr); return Msg() && *tiling && LOWORD(Cmd(103 - 1)) > 0; }, 20000);
    Say(up, "the shell starts and shows its surfaces"); return p;
}
static void SwitchTo(HWND t, int i) { Ask(t, WM_APP + 170, 5, i); }
static void Drop(HWND t, HWND w, int ws) { Ask(t, WM_APP + 175, (WPARAM)w, ws); }
#include "extras.h"
#include "games.h"
#include "behind.h"
#include "fresh.h"
#include "panel.h"
#include "wall.h"
#include "choices.h"
#include "circles.h"
#include "pins.h"
#include "news.h"
#include "flash.h"
#include "fresher.h"
int wmain(int argc, wchar_t** argv) {
    if (argc == 3 && !wcscmp(argv[1], L"--window")) return Window(_wtoi(argv[2]));
    if (argc > 2 && !wcscmp(argv[1], L"--stand")) { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); return Stand(argc, argv); }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc == 2 && !wcscmp(argv[1], L"--tray")) return Tray();
    if (argc == 2 && !wcscmp(argv[1], L"--desk")) return Painter(false);
    if (argc == 2 && !wcscmp(argv[1], L"--painter")) return Painter(true);
    if (argc == 3 && !wcscmp(argv[1], L"--toast")) return ToastWindow(argv[2]);
    if (argc == 2 && !wcscmp(argv[1], L"--icon")) return IconApp();
    if (argc == 2 && !wcscmp(argv[1], L"--typed")) return Typed();
    if (argc == 2 && !wcscmp(argv[1], L"--dialog")) return Dialog();
    if (argc == 1 && wcsstr(argv[0], L"pinone")) return Window(7);  // started from the bar
    if (argc < 4) return 2;
    wchar_t me[1024]; GetModuleFileNameW(nullptr, me, 1024); self = me; exe = argv[1]; dir = argv[2]; std::wstring what = argv[3];
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetEnvironmentVariableW(L"PEBBLE_TEST_DIR", dir.c_str()); CreateDirectoryW(dir.c_str(), nullptr);
    job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{}; lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_JOB_MEMORY; lim.JobMemoryLimit = 1536ull << 20;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &lim, sizeof(lim))) return 3;
    HDESK d = CreateDesktopW(Desk().c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr); if (!d || !SetThreadDesktop(d)) { printf("no desktop\n"); return 3; }
    // No AI quota requests, no clipboard history and no questions to the wireless devices during tests.
    if (File(L"advanced.ini").empty()) Put(L"advanced.ini", std::string("sound.mode = off\r\n") + (what == L"look" || what == L"pins" || what == L"slide" || what == L"drop" || what == L"drag" ? "language = tr\r\n" : "") + (what == L"pins" || what == L"slide" || what == L"drop" || what == L"drag" ? "openApps = all\r\ndesktopStrip = right\r\nglassPointer = light\r\n" : "") + "showAiUsage = false\r\nskipAgy = true\r\nshowClipboard = false\r\ndeviceBatteries = false\r\nmonitors[0] = 1, 2, 3\r\nmonitors[1] = 4, 5\r\n");
    MONITORINFOEXW mi{}; mi.cbSize = sizeof(mi); GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi); area1 = std::wstring(L"area-") + (wcsrchr(mi.szDevice, 92) + 1);
    RECT m = mi.rcMonitor; const std::string native = "0 0 " + std::to_string(m.right) + " " + std::to_string(m.bottom - 48); Put(area1.c_str(), native);
    if (what == L"toptray") SetEnvironmentVariableW(L"PEBBLE_TEST_TOP", L"1");
    Start(self, L"--tray"); Until([] { return FindWindowW(L"Shell_TrayWnd", nullptr) != nullptr; });
    for (int i = 1; i <= 4; i++) Start(self, L"--window " + std::to_wstring(i));
    Say(Until([] { return Seen() == 4; }), "four sample windows");
    if (what == L"wallpaper" || what == L"picture" || what == L"circle") WallBefore();
    if ((what == L"pins" || what == L"slide" || what == L"drop" || what == L"drag") && _wgetenv(L"PEBBLE_STATE")) CopyFileW(_wgetenv(L"PEBBLE_STATE"), (dir + L"\\state.dat").c_str(), FALSE);  // with someone's own settings
    if (what == L"fresh") InstallFirst();
    DWORD pid = 0; HWND t = nullptr; HANDLE p = Shell(&pid, &t);
    if (failed && WaitForSingleObject(p, 0) == WAIT_OBJECT_0) { DWORD code = 0; GetExitCodeProcess(p, &code); if (code <= 1) { puts("BUSY: another copy of the test app is running"); return 99; } }
    Sleep(2500); HANDLE g = GuardOf(pid); Say(g != nullptr, "the guard runs");
    if (what == L"look") {
        auto keep = [](const wchar_t* as) { Cmd(101); WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-8-*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) { Say(false, "the settings window is drawn"); return; } FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as).c_str(), MOVEFILE_REPLACE_EXISTING); };
        Sleep(600); keep(L"welcome.png"); Cmd(100, 18); Sleep(500); keep(L"settings.png"); Cmd(100, 13); Sleep(700); keep(L"about.png"); Cmd(100, 30); Sleep(700); keep(L"bar.png"); Cmd(100, 31); Sleep(700); keep(L"notify.png"); for (int k = 0; k < 12; k++) { Cmd(100, 200 + k); Sleep(700); keep((L"page-" + std::to_wstring(k) + L".png").c_str()); } Cmd(100, 4); Sleep(400);
        for (int k : {1, 2, 5, 6, 7, 11, 3}) { Cmd(100, k); Sleep(900); LRESULT n = Cmd(101); printf("      panel %d: %lld surfaces drawn\n", k, (long long)n); Cmd(100, k); Sleep(500); }
        Cmd(100, 36); auto rep = File(L"report.txt"); size_t at = rep.find("\nVersion: v"); Say(at != rep.npos, "the problem report names the exact version"); if (at != rep.npos) printf("      %s\n", rep.substr(at + 1, rep.find('\n', at + 1) - at - 1).c_str());
        printf("      notification access %lld (1 allowed, 2 not)\n", (long long)Cmd(100, 21));
    }
    if (what == L"scale") {
        Cmd(100, 18); Sleep(900);
        auto look = [&](int c, const char* want, const wchar_t* as) { DeleteFileW((dir + L"\\scale.txt").c_str()); if (!Cmd(100, c)) { Cmd(100, 4); Sleep(900); Cmd(100, c); } auto got = File(L"scale.txt"); if (got != want) printf("      %s\n", got.c_str()); Say(got == want, want); WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-8-*.png").c_str(), &f); Say(h != INVALID_HANDLE_VALUE, "it was shown at once"); if (h == INVALID_HANDLE_VALUE) return; FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as).c_str(), MOVEFILE_REPLACE_EXISTING); };
        look(300, "window 1225 875 chain 1225 875 dpi 120", L"to125.png"); look(301, "window 980 700 chain 980 700 dpi 96", L"to100.png"); look(300, "window 1225 875 chain 1225 875 dpi 120", L"to125b.png"); look(301, "window 980 700 chain 980 700 dpi 96", L"to100b.png");
        for (int i = 0; i < 100; i++) Cmd(100, 300 + i % 2);
        const double before = Private(p); for (int i = 0; i < 300; i++) Cmd(100, 300 + i % 2);
        printf("      %.1f MB, 300 crossings later %.1f MB\n", before, Private(p)); Say(Private(p) - before < 30, "crossings keep no memory");
        Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "the shell goes on");
    }
    Panels(what, p); Fresher(what, p, pid); Flash(what, t); DockApps(what, t);
    if (what == L"groups") {
        Cmd(100, 18); Sleep(300); auto w = Samples(); auto lines = [&] { Cmd(100, 311); return File(L"groups2.txt"); }; auto dark = [] { int n = 0; for (HWND h = nullptr; (h = FindWindowExW(nullptr, h, L"PebbleDark", nullptr));) n += IsWindowVisible(h); return n; };
        auto num = [&](const char* k) { auto s = lines(); auto a = s.find(k); return a == s.npos ? -1ll : atoll(s.c_str() + a + strlen(k)); };
        Ask(t, WM_APP + 176, (WPARAM)w[0], 0); Sleep(900); printf("      in front: %d\n", GetForegroundWindow() == w[0]);
        Measure(p, g, "before", 5); Say(Cmd(100, 310) == 1, "Win+G has its action"); Sleep(300); Cmd(100, 317); Sleep(1300);
        printf("      %s", lines().c_str()); Say(!dark() && num("pages ") == 2, "a group of two"); Say(Seen() == 3, "  three of the four windows are seen"); Say(num("shown ") == 1 && num("over ") == 1 && num("top ") == 0, "  its notch lies over its window and is no topmost window");
        Cmd(100, 312); Sleep(900); Cmd(101); Say(num("open ") == 1, "the strip opens"); printf("      %s", lines().c_str()); Sleep(1600); Say(num("open ") == 0, "  and closes");
        HWND front = (HWND)num("front "); if (failed) return 1; std::vector<HWND> rest; for (HWND h : Samples()) if (!IsWindowVisible(h)) rest.push_back(h); Ask(t, WM_APP + 176, (WPARAM)rest[0], 0); Sleep(1300); Say(IsWindowVisible(rest[0]) && !IsWindowVisible(front) && (HWND)num("front ") == rest[0] && num("over ") == 1, "the other page: the notch is over that one"); SetWindowPos(rest[0], HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); SetWindowPos(rest[0], HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); { const int at = (int)num("over "); Sleep(500); printf("      right after %d\n", at); Say(num("over ") == 1 && num("top ") == 0, "the window comes to the front: its notch follows"); } Cmd(100, 1); Sleep(1500); Cmd(101); Cmd(100, 1); Sleep(600);
        double before = Private(p); for (int i = 0; i < 60; i++) { Ask(t, WM_APP + 176, (WPARAM)(i % 2 ? rest[0] : front), 0); Sleep(60); } Sleep(1500); printf("      %.1f MB, sixty pages later %.1f MB\n", before, Private(p)); Say(Seen() == 3 && Private(p) - before < 25, "sixty pages: one is seen, no memory is kept");
        Measure(p, g, "a group at rest", 5); Sleep(12000); Measure(p, g, "  after some seconds", 8);
        Ask(t, WM_APP + 179, (WPARAM)rest[0], 1); Sleep(1000); Say(Seen() == 4 && !lines().size(), "the cross: four windows, no notch"); Sleep(12000); Measure(p, g, "without a group", 8);
        Cmd(100, 315); Cmd(100, 313); Sleep(700); Say(Cmd(100, 314) == 1, "the clipboard history opens on its first entry"); Cmd(101); Cmd(100, 313); Sleep(700); printf("      %lld\n", (long long)Cmd(100, 314)); Say((int)Cmd(100, 314) == -5, "  closed, the keys are free");
        Cmd(100, 317); Sleep(1300); Say(Seen() == 3, "(a group again)");
        if (_wgetenv(L"PEBBLE_KILL")) { TerminateProcess(p, 1); Say(Until([] { return Seen() == 4; }, 25000), "the shell is killed: every window is back"); return failed ? 1 : 0; }
    }
    if (what == L"windows" || what == L"crash" || what == L"nextstart") {
        auto s = Samples(); LRESULT n = Ask(t, WM_APP + 170, 0, 0); int managed = 0; for (int i = 0; i < n; i++) managed += (int)Cmd(103, i);
        printf("      %lld workspaces, %d windows managed\n", (long long)n, managed); Say(managed == 4, "the window manager manages all four");
        std::vector<RECT> r(4); for (int i = 0; i < 4; i++) GetWindowRect(s[i], &r[i]); printf("      places:"); for (auto& x : r) printf(" [%ld,%ld %ldx%ld]", x.left, x.top, x.right - x.left, x.bottom - x.top); puts("");
        int from = 0; for (int i = 0; i < n; i++) if (Cmd(103, i) > 0) { from = i; break; }
        int to = -1; for (int i = 0; i < n; i++) if (Cmd(104, i) != 1) { to = i; break; }
        Drop(t, s[0], to); Drop(t, s[1], to); Say(Until([] { return Seen() == 2; }, 5000), "two windows moved to a hidden workspace are hidden");
        SwitchTo(t, to); Sleep(800); Say(IsWindowVisible(s[0]) && IsWindowVisible(s[1]), "they show up when that workspace opens"); SwitchTo(t, from); Sleep(800); printf("      visible after going back: %d\n", Seen());
        ShowWindow(s[3], SW_SHOWMINNOACTIVE);
        Cmd(100, 12); Say(Has(L"world.log", "gamma"), "night light on (pretended gamma)"); Cmd(100, 20); Sleep(2500); Say(Has(L"world.log", "workarea"), "work area changed with the taskbar option (pretended)"); Say(OthersTray(pid) && !IsWindowVisible(OthersTray(pid)), "the taskbar is hidden");
        auto area = File(area1.c_str()); printf("      work area while running: %s\n", area.c_str()); int hidden = 4 - Seen();
        if (what == L"windows") { Start(exe, L"--exit"); Say(WaitForSingleObject(p, 20000) == WAIT_OBJECT_0, "--exit ends the shell"); }
        else if (what == L"crash") { ULONGLONG at = GetTickCount64(); PostMessageW(Msg(), WM_APP + 390, 100, 17); WaitForSingleObject(p, 20000); Until([] { return Seen() == 4; }, 10000); printf("      windows back %llu ms after the crash\n", GetTickCount64() - at); Say(!File(L"crash.txt").empty(), "the crash is noted"); printf("      %s", File(L"crash.txt").c_str()); }
        else { TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(500); Say(Seen() < 4, "shell and guard both killed: windows stay hidden for now"); p = Shell(&pid, &t); }
        DWORD code = 0; GetExitCodeProcess(p, &code); printf("      exit code %lx, %d were hidden\n", code, hidden);
        if (what == L"nextstart") { int m2 = 0; Sleep(2000); LRESULT n2 = Ask(t, WM_APP + 170, 0, 0); for (int i = 0; i < n2; i++) m2 += (int)Cmd(103, i); Say(m2 == 4, "the next start finds all four windows again"); Start(exe, L"--exit"); WaitForSingleObject(p, 20000); }
        Say(Until([] { return Seen() == 4; }, 5000), "all four windows are visible at the end"); bool text = true; for (HWND h : Samples()) { wchar_t b[50]{}; HWND e = GetWindow(h, GW_CHILD); SendMessageTimeoutW(e, WM_GETTEXT, 50, (LPARAM)b, 0, 1000, nullptr); text &= !wcsncmp(b, L"unsaved", 7); } Say(text, "their typed text is still there"); Say(IsWindowVisible(OthersTray(pid)), "the taskbar is back");
        Sleep(700); auto gm = File((L"gamma-" + std::to_wstring(m.right) + L".bin").c_str()); bool plain = gm.size() == 1536; for (int i = 0; plain && i < 768; i++) plain = ((WORD*)gm.data())[i] == WORD((i % 256) * 257); Say(plain, "gamma is the original again"); printf("      work area at the end: %s\n", File(area1.c_str()).c_str()); Say(File(area1.c_str()) == native && area != native, "work area given back"); Say(File(L"state.dat").find("appRunning\t1") == std::string::npos, "marked as ended well"); if (g) Say(WaitForSingleObject(g, 3000) == WAIT_OBJECT_0, "the guard is gone too");
    }
    if (what == L"pins") Pins(p, pid, t);
    if (what == L"slide") Slide();
    if (what == L"drop") GlassDrop();
    if (what == L"drag") Drag();
    if (what == L"toptray") { HWND b = OthersTray(pid); Say(Until([&] { return !IsWindowVisible(b); }, 5000), "a taskbar at the top is hidden from the start"); Start(exe, L"--exit"); WaitForSingleObject(p, 20000); Say(Until([&] { return IsWindowVisible(b) != 0; }, 3000), "and comes back at the end"); }
    if (what == L"tray" || what == L"dnd" || what == L"cards") Extras(what, p, pid, t);
    Inject(what, p, pid, t);
    Admin(what, p, pid, t);
    Touchpad(what, p, pid, t, g);
    Glass(what, pid);
    Update(what, p, pid, t);
    Floats(what);
    Games(what);
    Capture(what);
    Bar(what, p);
    Terminal(what, p, pid, t, g);
    Focus(what, p, pid, t, g);
    Fresh(what, p, pid, t, g);
    Clear(what, p);
    Indicators(what, p);
    Language(what, p, pid, t);
    Wallpaper(what, p, pid, t, g);
    Short(what, p);
    Clock(what, p);
    Reach(what, p);
    Defaults(what, p);
    Picture(what, p);
    Circle(what, p, pid, t, g);
    Buttons(what, p);
    News(what, p, pid, t);
    DockPins(what, p, pid, t);
    if (what == L"stress") {
        auto s = Samples(); LRESULT n = Ask(t, WM_APP + 170, 0, 0); Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Drop(t, s[0], 1); Drop(t, s[1], 2); srand(argc > 4 ? _wtoi(argv[4]) : 1); ULONGLONG end = GetTickCount64() + 45000; int steps = 0; std::string last;
        while (GetTickCount64() < end && WaitForSingleObject(p, 0) == WAIT_TIMEOUT) { int k = rand() % 14; last += " " + std::to_string(k); steps++; if (k < 9) { static const int panels[] = {1, 2, 3, 4, 5, 6, 7, 11, 9}; Cmd(100, panels[k]); if (k == 8) { Sleep(150); Cmd(100, 10); } } else SwitchTo(t, rand() % (int)n); Sleep(rand() % 5 * 40); }
        printf("      %d steps\n", steps); Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "alive after the stress"); if (WaitForSingleObject(p, 0) == WAIT_OBJECT_0) printf("      last steps:%s\n%s", last.substr(last.size() > 60 ? last.size() - 60 : 0).c_str(), File(L"crash.txt").c_str());
    }
    if (what == L"switch") {
        auto s = Samples(); LRESULT n = Ask(t, WM_APP + 170, 0, 0); Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Drop(t, s[0], 1); Drop(t, s[1], 2);
        for (int i = 0; i < 60 && WaitForSingleObject(p, 0) == WAIT_TIMEOUT; i++) { SwitchTo(t, i % (int)n); Sleep(250); if (i % 10 == 0) printf("      switch %d\n", i); }
        Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "alive after 60 switches"); printf("%s", File(L"crash.txt").c_str());
    }
    if (what == L"measure") {
        Cmd(100, 4); Cmd(100, 18); Sleep(8000); Measure(p, g, "after the start", 12); auto s = Samples(); LRESULT n = Ask(t, WM_APP + 170, 0, 0); Drop(t, s[0], 1); Drop(t, s[1], 2);
        for (int k : {1, 2, 3, 4, 5, 6, 7, 11}) { Cmd(100, k); Sleep(700); Cmd(100, k); Sleep(400); } Cmd(100, 9); Sleep(500); Cmd(100, 10); Sleep(5000); Measure(p, g, "after every panel", 8);
        for (int i = 0; i < 20; i++) { SwitchTo(t, i % (int)std::min<LRESULT>(n, 3)); Sleep(400); } Sleep(5000); Measure(p, g, "after 20 switches", 8);
        int idle = argc > 4 ? _wtoi(argv[4]) : 0; for (int k = 0; k < idle; k += 10) { char b[40]; snprintf(b, 40, "idle, minute %d to %d", k, k + 10); Measure(p, g, b, 600); }
    }
    if (what == L"settings") {
        printf("      %lld settings pages\n", (long long)Cmd(100, 19)); Cmd(100, 14); Cmd(100, 15); auto prof = File(L"profile.json"); Say(prof.find("\"innerGap\":\"24\"") != std::string::npos, "a changed setting is exported");
        Say(prof.find("explorerEnabled") != std::string::npos, "the export also holds the mod's own settings"); auto in = prof; size_t a = in.find("\"innerGap\":\"24\""); if (a != in.npos) in.replace(a, 15, "\"innerGap\":\"30\""); a = in.find("\"explorerEnabled\":\"1\""); if (a != in.npos) in.replace(a, 21, "\"explorerEnabled\":\"0\""); Put(L"import.json", in);
        Say(Cmd(100, 16) == 1, "a mod profile imports"); HANDLE second = Start(exe, L""); Say(WaitForSingleObject(second, 8000) == WAIT_OBJECT_0 && WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "a second start ends itself, the first goes on");
        Cmd(3); HKEY k; wchar_t v[600]{}; DWORD c = sizeof(v); auto run = [&] { c = sizeof(v); return RegGetValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest\\Run", L"PebbleShell", RRF_RT_REG_SZ, nullptr, v, &c) == 0; }; Say(run(), "start with Windows: on"); Cmd(3); Say(!run(), "start with Windows: off"); (void)k;
        TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); auto good = File(L"state.dat"); Put(L"state.dat", good.substr(0, good.size() / 2)); p = Shell(&pid, &t); Sleep(1000); Cmd(100, 15); prof = File(L"profile.json"); size_t at = prof.find("\"innerGap\""); printf("      after a half-written state file: %s\n", prof.substr(at, 16).c_str()); Say(prof.find("\"innerGap\":\"30\"") != std::string::npos || prof.find("\"innerGap\":\"24\"") != std::string::npos, "the copy from one write earlier is used, not the defaults");
        Start(exe, L"--exit"); Say(WaitForSingleObject(p, 20000) == WAIT_OBJECT_0, "ends"); Sleep(500);
        SetEnvironmentVariableW(L"PEBBLE_TEST_MOD", L"1"); HANDLE m = Start(exe, L""); DWORD code = 0; WaitForSingleObject(m, 8000); GetExitCodeProcess(m, &code); Say(code == 3 && Has(L"world.log", "also on in Windhawk"), "does not start next to the mod and says why"); SetEnvironmentVariableW(L"PEBBLE_TEST_MOD", nullptr);
        // Installing is the setup's job (tests/setup.cpp). Removing from Settings > Apps runs the app with --uninstall:
        HANDLE u = Start(exe, L"--uninstall --quiet"); WaitForSingleObject(u, 15000); GetExitCodeProcess(u, &code); Say(code == 0 && File(L"state.dat").empty() && File(L"state.bak").empty() && File(L"advanced.ini").empty(), "--uninstall deletes the settings"); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest"); p = nullptr;
    }
    if (p && (what == L"look" || what == L"measure")) Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "the shell lived to the end");
    if (p && WaitForSingleObject(p, 0) == WAIT_TIMEOUT) { Start(exe, L"--exit"); Say(WaitForSingleObject(p, 20000) == WAIT_OBJECT_0, "ends when asked"); }
    printf("%s: %d failed\n", failed ? "FAILED" : "PASSED", failed); return failed;
}
