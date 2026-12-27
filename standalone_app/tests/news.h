// Scenario "news": what came with v1.0.2 and the app has a part of its own in. Part of desk.cpp.
static void News(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t) {
    if (what != L"news") return;
    auto value = [](const char* name) { for (auto& [n, v] : Settings()) if (n == name) return v; return std::string(); };
    const std::string calm = "PriorityOnly", open = "Unrestricted";
    auto quiet = [](const std::string& s) { return Until([&] { return Has(L"quiet.txt", s.c_str()); }, 5000); };
    Cmd(100, 18); Sleep(300); if (Cmd(100, 180)) Say(false, "no dock at first"); else Say(true, "no dock at first");
    // the notifications given back to Windows
    const std::string list = "1|60|Mail|One|First\n2|30|Chat|Two|Second\n"; Put(L"notes.txt", list); Say(Until([] { return (Cmd(100, 45) & 0xffff) == 2; }, 15000), "two notifications are read");
    Cmd(100, 22); Say(quiet(calm) && !Cmd(100, 185), "do not disturb: on in Windows as well, the update's card waits");
    Set("notifications = windows\n"); Say(Until([] { return !(Cmd(100, 45) & 0xffff); }, 15000), "left to Windows: none is read any more"); Say(quiet(open), "Windows' own do not disturb is given back"); Say(Cmd(100, 185) == 1, "the update's card need not wait for a switch that counts no more");
    Cmd(100, 2); Sleep(1500); Picture(3, L"panel-windows.png"); Cmd(100, 2); Sleep(2500); Say(File(L"notes.txt") == list, "Windows' notifications are all still there"); Say(!Has(L"world.log", calm.c_str()) || quiet(open), "and its switch stays alone");
    Set("notifications = pebble\n"); Say(Until([] { return (Cmd(100, 45) & 0xffff) == 2; }, 15000), "back to Pebble: they are read again"); Say(quiet(calm), "and do not disturb is on again in Windows"); Cmd(100, 22); Say(quiet(open), "off in both");
    // the dock, the looks, and Windows' taskbar
    HWND bar = OthersTray(pid); const auto before = Settings(); Say(Cmd(100, 181) == 1 && Until([] { return Cmd(100, 180) != 0; }, 5000), "like a Mac: with a dock"); Say(!IsWindowVisible(bar), "Windows' taskbar is hidden with it"); Picture(0, L"bar-mac.png");
    Set("dockHide = never\n"); for (int i = 0; i < 3; i++) { printf("      dock %llx\n", Cmd(100, 191)); Sleep(500); Cmd(101); } Picture(12, L"dock.png"); printf("      dock %llx\n", Cmd(100, 191)); printf("      work area with a dock that stays: %s\n", File(area1.c_str()).c_str());
    Set("hideTaskbar = 0\n"); Say(Until([] { return !Cmd(100, 180); }, 5000) && Until([&] { return IsWindowVisible(bar) != 0; }, 5000), "Windows' taskbar is shown: no dock over it"); Set("hideTaskbar = 1\n"); Say(Until([] { return Cmd(100, 180) != 0; }, 5000), "hidden again: the dock is back"); Set("dockHide = windows\n");
    Say(Cmd(100, 182) == 1 && Until([] { return !Cmd(100, 180); }, 5000), "like Windows: without one"); Picture(0, L"bar-windows.png"); Say(Cmd(100, 183) == 1, "like Hyprland"); Picture(0, L"bar-hyprland.png");
    Start(exe, L"--exit"); Say(WaitForSingleObject(p, 20000) == WAIT_OBJECT_0 && Until([&] { return IsWindowVisible(bar) != 0; }, 3000), "ends, the taskbar is back"); p = Shell(&pid, &t); Sleep(2500); Say(Cmd(100, 184) == 1, "one click back, after a restart");
    { const auto now = Settings(); int other = 0; for (auto& [n, v] : before) { auto it = std::find_if(now.begin(), now.end(), [&](auto& o) { return o.first == n; }); if ((it == now.end() || it->second != v) && n != "dockHide" && n != "hideTaskbar") { other++; printf("      %s was %s, is %s\n", n.c_str(), v.c_str(), it == now.end() ? "gone" : it->second.c_str()); } } Say(before.size() > 5 && !other, "everything is as it was before the looks"); }
    // colors from the wallpaper and the font and icons that came with it
    Set("palette = wallpaper\n"); Sleep(2500); Say(value("palette") == "wallpaper", "colors from the wallpaper"); Set("palette = katana\nfontFamily = Kaushan Script\niconStyle = sharp\n"); Picture(0, L"bar-katana.png"); for (auto s : {"tabler", "tablerFilled", "sharpFilled", "pixel"}) { Set(std::string("iconStyle = ") + s + "\n"); Sleep(300); } Picture(0, L"bar-pixel.png"); Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "KATANA, the brush font and the new icons are drawn");
    // pictures made ahead, with no wallpaper ever chosen, go with the app: removed under Windows' Settings and by the setup
    const std::wstring made = dir + L"\\Wallpapers"; const auto ini = File(L"advanced.ini"); auto files = [&] { int n = 0; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((made + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do n += !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY); while (FindNextFileW(h, &f)); FindClose(h); } return n; }; auto gone = [&] { return GetFileAttributesW(made.c_str()) == INVALID_FILE_ATTRIBUTES; };
    auto ahead = [&] { return Until([&] { Cmd(100, 186); Sleep(500); return files() >= 3; }, 90000); }; DWORD code = 9;
    Say(ahead(), "wallpapers are made ahead"); printf("      %d files\n", files()); Say(File(L"wall-count.txt").empty(), "and nothing is set on the desktop");
    HANDLE u = Start(exe, L"--uninstall --quiet"); WaitForSingleObject(u, 60000); GetExitCodeProcess(u, &code); WaitForSingleObject(p, 5000); Say(!code && gone() && File(L"state.dat").empty(), "removed under Windows' Settings: they are gone with their folder");
    const std::wstring key = L"Software\\PebbleShellAppSetupTest", setup = self.substr(0, self.rfind(L'\\') + 1) + L"PebbleShellTestAppSetup.exe"; RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str()); Put(L"advanced.ini", ini);
    HANDLE i = Start(setup, L"--install --no-launch"); WaitForSingleObject(i, 30000); exe = dir + L"\\setup\\programs\\PebbleShell\\PebbleShellTest.exe"; p = Shell(&pid, &t); Say(ahead(), "(the same, installed by the setup)");
    i = Start(setup, L"--remove"); code = 9; WaitForSingleObject(i, 90000); GetExitCodeProcess(i, &code); WaitForSingleObject(p, 5000); Say(!code && gone(), "removed by the setup: gone as well"); if (!gone()) printf("      %d files left\n", files());
    p = nullptr; RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str()); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellTest");
}

// Scenario "dockpins": pins of an earlier version, the dock's own, and the place windows shrink to.
static HWND ShrinkWindow() { return FindWindowExW(HWND_MESSAGE, nullptr, L"PebbleShrink", nullptr); }
static std::atomic<int> g_asked{0};
static LRESULT CALLBACK Rival(HWND h, UINT m, WPARAM w, LPARAM l) { static const UINT s = RegisterWindowMessageW(L"SHELLHOOK"); if (m == s && w == 5) { g_asked++; return 1; } return DefWindowProcW(h, m, w, l); }
static DWORD WINAPI RivalThread(LPVOID) {  // stands in for the mod's dock, which asks Windows for the same
    SetThreadDesktop(OpenDesktopW(Desk().c_str(), 0, FALSE, GENERIC_ALL)); WNDCLASSW c{}; c.lpfnWndProc = Rival; c.lpszClassName = L"PebbleTestShrink"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    HWND h = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr); RegisterShellHookWindow(h); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0;
}
static void DockPins(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t) {
    if (what != L"dockpins") return;
    auto close = [&] { Start(exe, L"--exit"); bool ok = WaitForSingleObject(p, 20000) == WAIT_OBJECT_0; Sleep(1200); return ok; };
    auto pins = [](int bar, int dock) { LRESULT v = 0; bool ok = Until([&] { v = Cmd(100, 187); return LOWORD(v) == bar && HIWORD(v) == dock; }, 4000); if (!ok) printf("      bar %d, dock %d\n", LOWORD(v), HIWORD(v)); return ok; };
    auto state = [] { auto s = File(L"state.dat"); std::string out; for (auto k : {"barPinsV2", "dockPinsV2", "pinnedAppsV1", "pinnedAppsSum"}) { size_t a = s.find("\ns\t" + std::string(k) + "\t"); out += a == s.npos ? std::string(k) + " none\n" : s.substr(a + 3, s.find('\n', a + 1) - a - 2); } return out; };
    auto pin = [&](const wchar_t* name, int command) { const std::wstring f = dir + L"\\" + name; CopyFileW((self.substr(0, self.find_last_of(L'\\') + 1) + L"sample32.exe").c_str(), f.c_str(), FALSE); std::string s; for (wchar_t c : f) s += (char)c; Put(L"pin.txt", s); return Cmd(100, command) == 1; };
    // chosen in v1.0.1r7
    const std::wstring now = exe; close(); DeleteFileW((dir + L"\\state.dat").c_str()); DeleteFileW((dir + L"\\state.bak").c_str()); exe = now.substr(0, now.rfind(L'\\') + 1) + L"r7" + now.substr(now.rfind(L'\\'));
    p = Shell(&pid, &t); Cmd(100, 18); Say(pin(L"pinone.exe", 160) && pin(L"pintwo.exe", 160), "two programs are pinned in v1.0.1r7"); Cmd(100, 163); const auto before = File(L"pins.txt"); close(); const auto old = state();
    exe = now; p = Shell(&pid, &t); Cmd(100, 18); Say(pins(2, 0), "v1.0.2 with the dock off: both on the bar"); Cmd(100, 163); Say(File(L"pins.txt") == before, "the same ones in the same order"); Say(!ShrinkWindow(), "no hook for shrinking windows without a dock");
    Set("dock = 1\ndockHide = never\n"); Say(pins(0, 2), "with a dock they are in it"); Say(ShrinkWindow() != nullptr, "and it answers where windows shrink to"); Say(pin(L"pinthree.exe", 160) && pins(1, 2), "one more, only on the bar"); Say(pin(L"pinfour.exe", 190) && pins(1, 3), "and one only in the dock");
    const auto kept = state(); printf("%s", kept.c_str()); Say(kept.find(" none") == kept.npos, "all four values are saved"); Say(close() && !ShrinkWindow(), "the app ends: its hook is gone"); Say(state() == kept, "nothing changed at the end");
    p = Shell(&pid, &t); Cmd(100, 18); Say(pins(1, 3) && state() == kept, "after a restart the same, saved the same way"); TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(1500); Say(!ShrinkWindow(), "nothing of it is left after a kill either"); p = Shell(&pid, &t); Cmd(100, 18); Say(pins(1, 3), "after a kill as well");
    // previews, and the place in the dock
    Sleep(1500); LRESULT to = 0; Until([&] { return (to = Cmd(100, 188)) != 0; }, 5000); printf("      windows shrink to %d,%d\n", LOWORD(to), HIWORD(to)); Say(HIWORD(to) > GetSystemMetrics(SM_CYSCREEN) - 90 && std::abs(LOWORD(to) - GetSystemMetrics(SM_CXSCREEN) / 2) < 300, "that is at the dock");
    Say(Cmd(100, 189) == 1, "the pointer on an open app asks for its windows"); bool open = Until([] { Cmd(100, 189); return (Cmd(100, 168) & 255) == 15; }, 4000); Say(open, "their previews open"); for (int i = 0; i < 8; i++) { Cmd(100, 189); Sleep(100); } Picture(2, L"previews.png"); Set("dockPreview = 0\n"); Set("dockPreview = 1\ndockPreviewClose = 0\n"); Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "with and without them");
    // another dock asks Windows for the same, as the mod's would
    CloseHandle(CreateThread(nullptr, 0, RivalThread, nullptr, 0, nullptr)); Sleep(500); const ULONGLONG at = GetTickCount64(); HWND w = Samples()[0]; for (int i = 0; i < 6; i++) { ShowWindow(w, SW_SHOWMINNOACTIVE); Sleep(250); ShowWindow(w, SW_SHOWNOACTIVATE); Sleep(250); } const auto took = GetTickCount64() - at; printf("      6 times down and up in %llu ms, the other one was asked %d times\n", took, g_asked.load());
    DWORD_PTR r = 0; Say(took < 6000 && !IsIconic(w) && SendMessageTimeoutW(Msg(), WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 1000, &r) && Cmd(100, 188) == to, "two docks at once: nothing hangs, the answer of this one is the same");
    const auto area = File(area1.c_str()); Sleep(4000); Say(File(area1.c_str()) == area, "the work area is at rest");
    Set("dock = 0\n"); Say(Until([] { return !ShrinkWindow(); }, 5000) && pins(4, 0), "the dock is off: no hook, and the bar has all four"); Set("dock = 1\n"); Say(Until([] { return ShrinkWindow() != nullptr; }, 5000) && pins(1, 3), "on again: as before");
    // back to v1.0.1r7 and forth
    close(); exe = now.substr(0, now.rfind(L'\\') + 1) + L"r7" + now.substr(now.rfind(L'\\')); p = Shell(&pid, &t); Cmd(100, 18); Say((Cmd(100, 161) & 15) == 4, "v1.0.1r7 finds all four"); close(); exe = now; p = Shell(&pid, &t); Cmd(100, 18); Say(pins(1, 3), "and v1.0.2 its own two lists after it");
    (void)old;
}
