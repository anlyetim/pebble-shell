// Scenario "panels": Wi-Fi and batteries, which came with v1.0.5. The list of networks is read, but not shown or written down.
static void Panels(const std::wstring& what, HANDLE p) {
    if (what != L"panels") return;
    auto keep = [](const wchar_t* as) { for (auto old : {0, 1}) { (void)old; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-2-*.png").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { FindClose(h); DeleteFileW((dir + L"\\" + f.cFileName).c_str()); } } Cmd(101); WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-2-*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return Say(false, "a picture of the panel"); FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as).c_str(), MOVEFILE_REPLACE_EXISTING); Say(true, "a picture of the panel"); };
    Cmd(100, 18); Cmd(100, 4); Sleep(500); Cmd(100, 198); Until([] { return Cmd(100, 199) < 1000; }, 8000); Sleep(3000); printf("      networks: %lld (1000: no list, 2000: refused)\n", (long long)Cmd(100, 199)); Say((Cmd(100, 168) & 255) != 0, "the panel for Wi-Fi opens");
    Say(Cmd(100, 178) == 3, "(pretended networks)"); keep(L"wifi.png"); Cmd(100, 198); Sleep(900); Cmd(100, 179); Sleep(900); keep(L"batteries.png"); Cmd(100, 179); Sleep(500);
    Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "the shell goes on"); printf("%s", File(L"crash.txt").c_str());
}
// Scenario "fresher": what came with v1.0.4. New apps in the search, Refresh for Claude's usage, Steam's notifications. Part of desk.cpp.
static int ToastWindow(const wchar_t* title) {  // as Steam's: no frame, above all others, at a place of its own
    WNDCLASSW c{}; c.lpfnWndProc = Proc; c.lpszClassName = L"SampleToast"; c.hInstance = GetModuleHandleW(nullptr); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassW(&c);
    CreateWindowExW(WS_EX_TOPMOST, L"SampleToast", title, WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 900, 500, 300, 120, nullptr, nullptr, c.hInstance, nullptr);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
static void Fresher(const std::wstring& what, HANDLE p, DWORD pid) {
    if (what != L"fresher") return;
    const auto as = [](const wchar_t* name) { auto to = dir + L"\\" + name; CopyFileW(self.c_str(), to.c_str(), FALSE); return to; };
    // the search
    Cmd(100, 18); Say(Cmd(100, 192) > 0, "the search is open, one app is taken out of its list"); Say(Cmd(100, 193) == 0, "  it is missing"); Cmd(100, 194); Sleep(3500); Cmd(100, 194);
    Say(Until([] { Sleep(200); return Cmd(100, 193) == 1; }, 20000), "opened again: the app is there, without a restart"); Cmd(100, 194); Sleep(500);
    // Claude's usage
    Say(Cmd(100, 195) == 168, "a new value: no Refresh"); Say(Cmd(100, 196) == 184, "an old one, Claude's app has no tray icon: only the line");
    Start(as(L"claude.exe"), L"--icon"); HWND a = nullptr; Until([&] { return (a = FindWindowW(L"IconApp", nullptr)) != nullptr; }); SetPropW(a, L"Told", (HANDLE)1); Say(Until([] { return Cmd(100, 23) == 1; }, 6000), "a program claude.exe has a tray icon");
    Say(Cmd(100, 196) == 222, "with it there is a button"); Sleep(700); Cmd(101); Say(!GetPropW(a, L"clicked") && !GetPropW(a, L"menu"), "nothing is clicked by itself"); Cmd(100, 197); Say(Until([&] { return GetPropW(a, L"menu") != nullptr; }, 3000) && !GetPropW(a, L"clicked"), "Refresh opens the menu of the icon, with a right click only");
    // Steam
    auto look = [&](const std::wstring& file, const wchar_t* title) {
        const LRESULT was = Cmd(103, 0); HANDLE q = Start(file, std::wstring(L"--toast ") + title); HWND h = nullptr; Until([&] { return (h = FindWindowW(L"SampleToast", nullptr)) != nullptr; }); Sleep(2000);
        RECT r{}; GetWindowRect(h, &r); const LRESULT now = Cmd(103, 0); printf("      %ls: %lld windows, then %lld; at %ld %ld, %ld x %ld\n", title, (long long)was, (long long)now, r.left, r.top, r.right - r.left, r.bottom - r.top);
        TerminateProcess(q, 0); Sleep(1200); return now == was && r.left == 900 && r.top == 500 && r.right - r.left == 300 && r.bottom - r.top == 120; };
    Say(!look(as(L"other.exe"), L"notificationtoasts_1"), "the same window of another program is taken in"); Say(look(as(L"steamwebhelper.exe"), L"notificationtoasts_1"), "Steam's stays where it is");
    Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "the shell goes on"); printf("%s", File(L"crash.txt").c_str());
}
