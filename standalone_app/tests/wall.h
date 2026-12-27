// Scenario "wallpaper": the shell's own wallpaper stays when the app closes, and the user's comes back after a crash and when the
// app is removed. Part of desk.cpp. The two displays and what they show are pretended (src/app/test_wall.h).
static bool Shown(const char* a, const char* b) { return Has(L"wall-1.txt", a) && Has(L"wall-2.txt", b); }
static bool OursShown() { return Shown("\\Wallpapers\\pebble-", "\\Wallpapers\\pebble-"); }
static int WallFiles() { int n = 0; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\Wallpapers\\*.jpg").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileW(h, &f)); FindClose(h); } return n; }
static std::string WallPath(const wchar_t* leaf) { std::string s; for (wchar_t c : dir + L"\\" + leaf) s += (char)c; return s; }
static void WallBefore() {  // the first display shows a picture that is still there, the second one only Windows' own copy of it
    Put(L"mine.jpg", "mine"); Put(L"transcoded.jpg", "windows' copy"); Put(L"wall-1.txt", WallPath(L"mine.jpg")); Put(L"wall-2.txt", "C:\\gone\\picture.jpg"); Put(L"wall-position.txt", "3");
}
static bool WallBack() { return Shown("\\mine.jpg", "\\Wallpapers\\before-") && File(L"wall-position.txt") == "3"; }
static void Wallpaper(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t, HANDLE& g) {
    if (what != L"wallpaper") return;
    auto close = [&] { Start(exe, L"--exit"); bool ok = WaitForSingleObject(p, 20000) == WAIT_OBJECT_0; Sleep(700); return ok; };
    const auto ini = File(L"advanced.ini");
    auto changes = [] { return atoi(File(L"wall-count.txt").c_str()); };
    Say(!changes() && !WallFiles(), "off at first: nothing is set and no picture is made");
    Set("wallpaper = dunes\nwallpaperAll = 1\n"); Say(Until(OursShown, 30000), "a design is chosen: both displays get a picture"); Sleep(2500); Say(WallFiles() >= 3 && Has(L"wall-position.txt", "4"), "two pictures of the size of each display, and a copy of the old one that is only in Windows");
    auto first = File(L"wall-1.txt"); Set("palette = forest\n"); Say(Until([&] { return OursShown() && File(L"wall-1.txt") != first; }, 30000), "another theme: another picture"); Sleep(2500); Say(WallFiles() >= 5, "the ones before it stay for the next time");
    first = File(L"wall-1.txt"); int n = changes(); Say(close() && OursShown() && File(L"wall-1.txt") == first, "the app closes: the wallpaper stays");
    p = Shell(&pid, &t); Sleep(5000); Say(File(L"wall-1.txt") == first && changes() == n, "it starts again: nothing is made or set anew");
    PostMessageW(Msg(), WM_APP + 390, 100, 17); WaitForSingleObject(p, 20000); Say(Until(WallBack, 15000), "a crash: the guard puts the old ones back"); Sleep(1500);
    p = Shell(&pid, &t); Say(Until(OursShown, 30000), "the next start shows the chosen design again"); Sleep(3000); g = GuardOf(pid);
    TerminateProcess(g, 1); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(500); Say(OursShown(), "app and guard both killed: nobody is there to change it"); first = File(L"wall-1.txt");
    p = Shell(&pid, &t); Sleep(5000); Say(File(L"wall-1.txt") == first, "the next start goes on with it"); Set("palette = ocean\n"); Say(Until([&] { return OursShown() && File(L"wall-1.txt") != first; }, 30000), "and still follows the theme"); Sleep(2500);
    // removed by the setup: it asks the app with --put-back
    close(); HANDLE b = Start(exe, L"--put-back"); Say(WaitForSingleObject(b, 30000) == WAIT_OBJECT_0 && WallBack(), "--put-back, as the setup calls it: the old ones are back"); Say(WallFiles() == 1, "only the picture that is shown stays");
    p = Shell(&pid, &t); Until(OursShown, 30000); Sleep(2500);
    // another one is chosen in Windows while the app is closed
    close(); Put(L"other.jpg", "other"); Put(L"wall-1.txt", WallPath(L"other.jpg")); b = Start(exe, L"--put-back"); WaitForSingleObject(b, 30000); Say(Has(L"wall-1.txt", "other.jpg"), "one chosen in Windows since then is left alone"); Say(Has(L"wall-2.txt", "\\Wallpapers\\before-"), "the other display gets its own back");
    // removed under Windows' Settings
    WallBefore(); p = Shell(&pid, &t); Say(Until(OursShown, 30000), "(on once more)"); Sleep(3000); b = Start(exe, L"--uninstall --quiet"); DWORD code = 9; WaitForSingleObject(b, 60000); GetExitCodeProcess(b, &code); WaitForSingleObject(p, 5000);
    Say(!code && WallBack(), "removing the app puts the old ones back"); Say(WallFiles() == 1 && File(L"state.dat").empty(), "its pictures and settings are gone, the one on display is not"); Say(!Has(L"world.log", "wallpaper refused"), "nobody asked Windows itself");
    // the same with the setup
    const std::wstring key = L"Software\\PebbleShellAppSetupTest", setup = self.substr(0, self.rfind(L'\\') + 1) + L"PebbleShellTestAppSetup.exe"; RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str()); WallBefore(); Put(L"advanced.ini", ini);
    HANDLE i = Start(setup, L"--install --no-launch"); WaitForSingleObject(i, 30000); exe = dir + L"\\setup\\programs\\PebbleShell\\PebbleShellTest.exe"; p = Shell(&pid, &t); Set("wallpaper = sea\n"); Say(Until(OursShown, 30000), "(installed by the setup, with another design)"); Sleep(3000);
    i = Start(setup, L"--remove"); code = 9; WaitForSingleObject(i, 90000); GetExitCodeProcess(i, &code); WaitForSingleObject(p, 5000); Say(!code && WallBack() && WallFiles() == 1, "removing it with the setup puts the old ones back as well"); Say(GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES && File(L"state.dat").empty(), "the app and its settings are gone");
    p = nullptr; RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str()); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest");
}
