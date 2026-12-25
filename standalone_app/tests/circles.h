// Scenario "circle": the wallpaper opens as circles, here on a window of the test's own, and whatever ends the app meanwhile, the
// user's comes back. Scenario "buttons": the bar shows the buttons of a window it covers, all open windows, and a hidden bar waits.
// Parts of desk.cpp.
static int Kept(const wchar_t* which) { int n = 0; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\Wallpapers\\" + which).c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileW(h, &f)); FindClose(h); } return n; }
static HWND Curtain() { HWND d = FindWindowW(L"PebbleTestDesk", nullptr); return d ? FindWindowExW(d, nullptr, L"PebbleCurtain", nullptr) : nullptr; }
static void Circle(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t, HANDLE& g) {
    if (what != L"circle") return;
    Start(self, L"--desk"); Say(Until([] { return FindWindowW(L"PebbleTestDesk", nullptr) != nullptr; }), "(a stand-in for the desktop)"); Cmd(100, 18); Say(Cmd(100, 71) == 1, "(the circles use it)");
    auto changes = [] { return atoi(File(L"wall-count.txt").c_str()); };
    auto close = [&](const char* say) { ULONGLONG at = GetTickCount64(); Start(exe, L"--exit"); bool ok = WaitForSingleObject(p, 20000) == WAIT_OBJECT_0; at = GetTickCount64() - at; DWORD code = 9; GetExitCodeProcess(p, &code); printf("      ended after %llu ms\n", at); Say(ok && !code && at < 5000, say); Sleep(500); };
    auto again = [&] { p = Shell(&pid, &t); Sleep(1500); g = GuardOf(pid); Cmd(100, 71); };
    const auto old = File(L"wall-1.txt");
    Page("Wallpaper 0"); Sleep(2500); Say(!Kept(L"*"), "the page alone writes nothing");
    Set("wallpaper = dunes\nwallpaperAll = 1\n"); Say(Until([] { return Curtain() != nullptr; }, 8000), "a circle opens at once"); Say(File(L"wall-1.txt") == old, "Windows is not told yet"); Say(Until(OursShown, 30000), "then it gets the picture"); Say(Until([] { return !Curtain(); }, 20000), "and the circle goes"); Sleep(1500);
    int n = changes(); for (auto c : {"forest", "ocean", "rose", "teal", "sunset"}) { Set(std::string("palette = ") + c + "\n"); Sleep(250); } Say(Curtain() != nullptr, "five colors, one after the other"); Until([] { return !Curtain(); }, 30000); Sleep(1500); printf("      Windows was told %d times for two displays\n", changes() - n); Say(changes() - n >= 2 && changes() - n <= 6, "Windows gets few of them"); Say(OursShown() && Kept(L"pebble-*.jpg") == 2, "the last one stays, the files between are gone");
    Set("wallpaper = word\n"); Say(Until([] { return Kept(L"relief-*.bin") > 0; }, 60000), "Paint keeps its shape in a file"); Until([] { return !Curtain(); }, 60000); Sleep(2000); printf("      %d shapes kept\n", Kept(L"relief-*")); Say(!Kept(L"*.part"), "no half file");
    // a crash in the middle of a circle, at different moments
    int turn = 0; for (int ms : {150, 600, 1200, 2500}) {
        Set(++turn % 2 ? "wallpaper = sea\n" : "wallpaper = word\n"); Until([] { return Curtain() != nullptr; }, 8000); Sleep(ms); bool open = Curtain() != nullptr; PostMessageW(Msg(), WM_APP + 390, 100, 17); WaitForSingleObject(p, 20000);
        bool back = Until(WallBack, 20000); Sleep(2000); Say(back, ("a crash " + std::to_string(ms) + " ms into " + (open ? "a circle" : "it (the circle had ended)") + ": the old ones are back").c_str()); Say(!Kept(L"relief-*") && !Kept(L"pebble-*") && Kept(L"*.*") - 2 <= 1, "and all files of the shell are gone"); if (Kept(L"relief-*") || Kept(L"pebble-*")) printf("      %d shapes, %d pictures left\n", Kept(L"relief-*"), Kept(L"pebble-*")); Say(!Curtain(), "no circle is left on the desktop");
        again(); Say(Until(OursShown, 60000), "(on again)"); Until([] { return !Curtain(); }, 20000); Sleep(1500);
    }
    // app and guard killed in the middle: the next start goes on
    Set("wallpaper = waves\n"); Until([] { return Curtain() != nullptr; }, 8000); Sleep(400); TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(500); again(); Say(Until(OursShown, 30000), "app and guard killed in a circle: the next start goes on"); Sleep(3000);
    // closed in the middle of a circle, and with the page open
    Set("wallpaper = peaks\n"); Until([] { return Curtain() != nullptr; }, 8000); Sleep(300); close("closed in the middle of a circle: a clean end"); Say(!Curtain(), "the circle is gone with it"); HANDLE b = Start(exe, L"--put-back"); Say(WaitForSingleObject(b, 30000) == WAIT_OBJECT_0 && WallBack(), "--put-back after that: the old ones are back"); Say(!Kept(L"relief-*") && !Kept(L"pebble-*"), "nothing of the shell's is left");
    again(); Until(OursShown, 60000); Sleep(3000); Page("Wallpaper 0"); Sleep(1500); close("closed with the wallpaper page open: a clean end"); again();
    Set("wallpaper = word\n"); Until([] { return Kept(L"relief-*.bin") > 0; }, 60000); Set("wallpaper = off\n"); Say(Until(WallBack, 30000), "turned off while it is being made: the old ones are back"); Sleep(4000); Say(!Kept(L"relief-*") && !Kept(L"pebble-*"), "the shape goes as well");
    Set("wallpaper = word\n"); Until([] { return Kept(L"relief-*.bin") > 0; }, 60000); Say(Until(OursShown, 60000), "(on once more)"); Sleep(3000); b = Start(exe, L"--uninstall --quiet"); DWORD code = 9; WaitForSingleObject(b, 60000); GetExitCodeProcess(b, &code); WaitForSingleObject(p, 5000); Say(!code && WallBack() && !Kept(L"relief-*") && !Kept(L"pebble-*"), "removing the app puts them back and leaves no files of its own"); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest"); p = nullptr;
    Say(!Has(L"world.log", "wallpaper refused"), "nobody asked Windows itself");
}
static void Buttons(const std::wstring& what, HANDLE p) {
    if (what != L"buttons") return;
    Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); auto s = Samples(); LRESULT rooms = Cmd(100, 75); HWND t = FindWindowW(L"PebbleShellTiling", nullptr); int in = 0; LRESULT n = Ask(t, WM_APP + 170, 0, 0); for (int i = 0; i < n; i++) in += (int)Cmd(103, i);
    printf("      %d workspaces, %d windows; the window manager says %lld, together %d\n", LOWORD(rooms), HIWORD(rooms), (long long)n, in); Say(LOWORD(rooms) == n && HIWORD(rooms) == in && in == 4, "one question about all workspaces: every window is in the answer");
    ShowWindow(s[3], SW_SHOWMINNOACTIVE); Sleep(600); Say(Cmd(100, 73) == 1, "the open apps: only the minimized one at first"); Cmd(101); KeepShots(L"minimized"); Set("openApps = all\n"); Sleep(600); printf("      %lld shown\n", (long long)Cmd(100, 73)); Say(Cmd(100, 73) == 4, "all windows when chosen"); Sleep(600); Cmd(101); KeepShots(L"all"); Set("openApps = minimized\n"); Sleep(600); Say(Cmd(100, 73) == 1, "and back");
    Set("windowMode = floating\n"); Sleep(1500); HWND bar = (HWND)Cmd(100, 72), a = s[0]; RECT b{}; GetWindowRect(bar, &b); double k = Cmd(100, 77) / 1000.; for (HWND h : s) if (h != a) ShowWindow(h, SW_SHOWMINNOACTIVE);
    // How far a maximized window reaches depends on the taskbar of this PC, so a plain one is put under the bar.
    auto big = [&] { ShowWindow(a, SW_SHOWNOACTIVATE); Sleep(700); SetWindowPos(a, HWND_TOP, b.left, b.top, b.right - b.left, 800, SWP_NOACTIVATE); return Until([&] { return (HWND)Cmd(100, 76) == a; }, 5000); };
    auto click = [&](double fromRight) { int x = int(b.right - b.left - fromRight * k), y = (b.bottom - b.top) / 2; Mouse(bar, x, x, y); };
    { bool ok = big(); RECT r{}; GetWindowRect(a, &r); if (!ok) printf("      window %ld,%ld to %ld,%ld, bar %ld,%ld to %ld,%ld\n", r.left, r.top, r.right, r.bottom, b.left, b.top, b.right, b.bottom); Say(ok, "the buttons of a window lie under the bar"); } Sleep(700); Cmd(101); KeepShots(L"buttons"); click(62); Say(Until([&] { return IsZoomed(a) != 0; }, 3000), "maximize, on the bar"); Sleep(800); if (Cmd(100, 76)) { click(62); Say(Until([&] { return !IsZoomed(a); }, 3000), "restore, on the bar"); } ShowWindow(a, SW_SHOWMINNOACTIVE); Say(Until([] { return !Cmd(100, 76); }, 3000), "without a window the buttons go"); Sleep(500); Cmd(101); KeepShots(L"without");
    Say(big(), "(there again)"); Sleep(700); click(98); Say(Until([&] { return IsIconic(a) != 0; }, 3000), "minimize, on the bar"); Say(big(), "(there again)"); Sleep(700); click(24); Say(Until([&] { return !IsWindow(a); }, 3000), "close, on the bar");
    a = s[1]; Say(big(), "(another window)"); Set("windowButtons = 0\n"); Sleep(700); Say(!Cmd(100, 76), "turned off: no buttons"); click(24); Sleep(500); Say(IsWindow(a), "and the corner closes nothing"); Set("windowButtons = 1\n");
    ShowWindow(a, SW_SHOWMINNOACTIVE); Set("autoHideBar = 1\n"); Sleep(1500); LRESULT free = Cmd(100, 74); big(); LRESULT over = Cmd(100, 74); printf("      a hidden bar comes after %lld ms, over a title bar after %lld ms\n", (long long)free, (long long)over); Say(free >= 0 && free < 60, "a hidden bar comes at once"); Say(over >= 140 && over < 240, "over a title bar the pointer has to stay");
    Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "the shell goes on"); printf("%s", File(L"crash.txt").c_str());
}
