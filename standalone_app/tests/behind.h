// Scenarios "bar" (glass and the shapes of the panels), "terminal" and "focus". Part of desk.cpp. Nothing of the real desktop,
// Terminal, console colors, PowerShell start files or focus setting is touched: see src/shim/test_world.h.
static COLORREF deskColor;
static LRESULT CALLBACK Painted(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); RECT r; GetClientRect(h, &r); HBRUSH b = CreateSolidBrush(deskColor); FillRect(dc, &r, b); DeleteObject(b); EndPaint(h, &p); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_APP + 1) { deskColor = (COLORREF)w; RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); return 0; }
    return DefWindowProcW(h, m, w, l);
}
// --desk: stands in for Windows' desktop. --painter: puts a window of its own into it, as programs with moving wallpapers do.
static int Painter(bool guest) {
    PCWSTR cls = guest ? L"PebbleTestPainter" : L"PebbleTestDesk"; deskColor = guest ? RGB(20, 200, 40) : RGB(210, 30, 40);
    WNDCLASSW c{}; c.lpfnWndProc = Painted; c.lpszClassName = cls; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    HWND desk = guest ? FindWindowW(L"PebbleTestDesk", nullptr) : nullptr; if (guest && !desk) return 3;
    int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN), w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HWND win = CreateWindowExW(guest ? 0 : WS_EX_TOOLWINDOW, cls, L"", (guest ? WS_CHILD : WS_POPUP) | WS_VISIBLE | WS_CLIPCHILDREN, guest ? 0 : x, guest ? 0 : y, w, h, desk, nullptr, c.hInstance, nullptr);
    if (!win) return 4;
    if (!guest) SetWindowPos(win, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0;
}
static bool Set(const std::string& lines) { Put(L"set.txt", lines); return Cmd(100, 37) > 0; }
static bool Near(LRESULT c, int r, int g, int b) { return c > 0 && abs(int(c >> 16 & 255) - r) < 12 && abs(int(c >> 8 & 255) - g) < 12 && abs(int(c & 255) - b) < 12; }
static void KeepShots(const std::wstring& as) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as + L"-" + f.cFileName).c_str(), MOVEFILE_REPLACE_EXISTING); while (FindNextFileW(h, &f)); FindClose(h);
}
static void Bar(const std::wstring& what, HANDLE p) {
    if (what != L"bar") return;
    Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Start(self, L"--desk"); Say(Until([] { return FindWindowW(L"PebbleTestDesk", nullptr) != nullptr; }), "(a stand-in for the desktop, red)");
    Say(Cmd(100, 38) == 0, "without glass nobody takes the desktop's picture");
    Set("barStyle = floatGlass\n"); LRESULT c = 0; ULONGLONG at = GetTickCount64();
    Say(Until([&] { return (c = Cmd(100, 38)) > 0; }, 20000), "the glass bar gets the desktop's picture from the window manager"); printf("      after %llu ms, middle #%06llx\n", GetTickCount64() - at, (unsigned long long)(c & 0xffffff)); Say(Near(c, 210, 30, 40), "and it shows the desktop");
    HANDLE q = Start(self, L"--painter"); HWND w = nullptr; Until([&] { w = FindWindowExW(FindWindowW(L"PebbleTestDesk", nullptr), nullptr, L"PebbleTestPainter", nullptr); return w != nullptr; });
    Say(w && Until([&] { return Near(c = Cmd(100, 38), 20, 200, 40); }, 30000), "a wallpaper program's window inside the desktop is found and shown (green)");
    SendMessageW(w, WM_APP + 1, RGB(30, 60, 220), 0); at = GetTickCount64(); Say(Until([&] { return Near(c = Cmd(100, 38), 30, 60, 220); }, 60000), "a wallpaper that moves is taken again (blue)"); printf("      after %llu ms\n", GetTickCount64() - at);
    for (auto s : {"floatGlass", "rectGlass", "pillsGlass", "float", "rect", "simplePills", "pills", "transparent", "hug"}) {
        Set("barStyle = " + std::string(s) + "\npanelLink = 1\n"); Sleep(700); Cmd(101); KeepShots(L"bar-" + std::wstring(s, s + strlen(s)));
        for (int k : {2, 7, 11}) { Cmd(100, k); Sleep(700); Cmd(101); KeepShots(std::wstring(s, s + strlen(s)) + L"-panel" + std::to_wstring(k)); Cmd(100, k); Sleep(400); }
        if (WaitForSingleObject(p, 0) == WAIT_OBJECT_0) break;
    }
    Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "alive after every shape of the bar with three panels each"); printf("%s", File(L"crash.txt").c_str());
    Set("transparentMode = 1\ntransparentBlur = 1\n"); Sleep(4000); int through = 0; for (HWND h : Samples()) through += Alpha(h) < 255; Say(through == 4, "transparent mode with its blur: all four let the desktop through"); Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "and the shell goes on");
    TerminateProcess(q, 0); CloseHandle(q);
    Start(exe, L"--exit"); WaitForSingleObject(p, 20000); int plain = 0; for (HWND h : Samples()) plain += Alpha(h) == 255 && !GetPropW(h, L"Pebble.Glass"); Say(plain == 4, "all four are solid again when the app closes");
}
static DWORD ConsoleColor() { DWORD v = 0xffffffff, n = sizeof(v); RegGetValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest\\User\\Console", L"ColorTable00", RRF_RT_REG_DWORD, nullptr, &v, &n); return v; }
static void Terminal(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t, HANDLE& g) {
    if (what != L"terminal") return;
    std::wstring at = dir; for (auto part : {L"\\local", L"\\Packages", L"\\Microsoft.WindowsTerminal_8wekyb3d8bbwe", L"\\LocalState"}) { at += part; CreateDirectoryW(at.c_str(), nullptr); }
    CreateDirectoryW((dir + L"\\docs").c_str(), nullptr); CreateDirectoryW((dir + L"\\docs\\PowerShell").c_str(), nullptr); CreateDirectoryW((dir + L"\\docs\\WindowsPowerShell").c_str(), nullptr);
    const std::wstring file = at.substr(dir.size() + 1) + L"\\settings.json", start = L"docs\\WindowsPowerShell\\Microsoft.PowerShell_profile.ps1", seven = L"docs\\PowerShell\\Microsoft.PowerShell_profile.ps1";
    const std::string mine = "{\r\n    // mine\r\n    \"copyOnSelect\": true,\r\n    \"profiles\": { \"defaults\": { \"opacity\": 90 }, \"list\": [ { \"guid\": \"{0caa0dad-35be-5f56-a8ff-afceeeaa6101}\", \"name\": \"cmd\", \"commandline\": \"%SystemRoot%\\\\System32\\\\cmd.exe\" } ] },\r\n    \"schemes\": []\r\n}\r\n", alias = "Set-Alias ll Get-ChildItem\r\n";
    DWORD blue = 0x123456; RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest\\User\\Console", L"ColorTable00", REG_DWORD, &blue, 4);
    Put(file.c_str(), mine); Put(start.c_str(), alias); Put(seven.c_str(), alias);
    auto dressed = [&] { return File(file.c_str()).find("Pebble Shell") != std::string::npos && ConsoleColor() != blue; };
    auto plain = [&] { return File(file.c_str()) == mine && File(start.c_str()) == alias && File(seven.c_str()) == alias && ConsoleColor() == blue; };
    Say(plain(), "nothing is changed while the theme is off");
    Set("terminalTheme = 1\n"); Say(Until(dressed, 10000), "turned on: Terminal's settings and the console colors follow the theme"); Say(File(file.c_str()).find("copyOnSelect") != std::string::npos && File(file.c_str()).find("// mine") != std::string::npos, "what the user wrote there stays");
    printf("      a prompt was added: Windows PowerShell %d, PowerShell 7 %d\n", File(start.c_str()) != alias, File(seven.c_str()) != alias);
    Set("terminalTheme = 0\n"); Say(Until(plain, 10000), "turned off: everything is as it was, byte by byte");
    Set("terminalTheme = 1\n"); Until(dressed, 10000); Sleep(800); Start(exe, L"--exit"); WaitForSingleObject(p, 20000); Say(plain(), "closing the app gives it back");
    p = Shell(&pid, &t); Say(Until(dressed, 10000), "the next start dresses it again"); Sleep(1500); TerminateProcess(p, 1); Say(Until(plain, 10000), "after a kill the guard gives it back"); Sleep(1500);
    p = Shell(&pid, &t); Until(dressed, 10000); Sleep(1500); g = GuardOf(pid); TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(700); Say(dressed(), "(shell and guard both killed: still dressed)");
    HANDLE u = Start(exe, L"--put-back"); DWORD code = 9; WaitForSingleObject(u, 20000); GetExitCodeProcess(u, &code); Say(code == 0 && plain(), "--put-back, which the setup calls before it deletes the app, gives it back");
    p = Shell(&pid, &t); Until(dressed, 10000); Sleep(1500); g = GuardOf(pid); TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(700);
    u = Start(exe, L"--uninstall --quiet"); WaitForSingleObject(u, 20000); Say(plain(), "removing the app from Settings > Apps after that gives it back too");
    p = nullptr; RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest");
}
static void Focus(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t, HANDLE& g) {
    if (what != L"focus") return;
    auto on = [] { return File(L"tracking.txt") == "1"; }; auto off = [] { return File(L"tracking.txt") == "0" && File(L"trackorder.txt") == "1" && File(L"trackdelay.txt") == "250"; };
    Say(Cmd(100, 39) == 1 && on(), "(Windows' own focus under the pointer is on, as in the middle of a move; pretended)"); TerminateProcess(p, 1); WaitForSingleObject(p, 5000);
    Say(Until(off, 8000), "after a kill the guard turns it off and puts its two companions back"); Say(!Has(L"state.dat", "quietFocus"), "and drops the note"); Sleep(1500);
    p = Shell(&pid, &t); Cmd(100, 39); g = GuardOf(pid); TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(500); Say(on(), "(shell and guard both killed: still on)");
    p = Shell(&pid, &t); Say(Until(off, 5000), "the next start puts it back");
}
