#include <tuple>
// Apps pinned to the bar, and the open ones beside them. Part of desk.cpp.
struct DropFiles { DWORD pFiles; POINT pt; BOOL fNC, fWide; };  // DROPFILES; its header has a Shell of its own
static void Pins(HANDLE& p, DWORD& pid, HWND& t) {
    auto state = [] { LRESULT v = Cmd(100, 61); struct { int pins, open, front, others, windows; } s{int(v & 15), int(v >> 4 & 15), int(v >> 8 & 15), int(v >> 12 & 15), int(v >> 16 & 255)}; return s; };
    auto told = [&](const char* when) { auto s = state(); printf("      %-30s pinned %d, open %d, front %d; others %d with %d windows\n", when, s.pins, s.open, s.front, s.others, s.windows); };
    auto bar = [] { return (HWND)Cmd(100, 64); };
    const int sc = (int)Cmd(105); printf("      scale %d %%\n", sc); auto at = [&](int x) { return MAKELPARAM(x * sc / 100, 20 * sc / 100); }; auto front = [&](HWND h) { Cmd(103, (int)(LONG_PTR)h); Sleep(100); };
    auto move = [&](int x) { return Cmd(100, 1000 + x); };
    auto find = [&](int what) { for (int x = 6; x < 900; x += 9) if (move(x) == what) return x + 9; return -1; };
    auto click = [&](int x, bool right = false) { move(x); Sleep(40); if (!right) PostMessageW(bar(), WM_LBUTTONDOWN, MK_LBUTTON, at(x)); Sleep(40); PostMessageW(bar(), right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, at(x)); };
    auto keep = [](const wchar_t* kind, const wchar_t* as) { WIN32_FIND_DATAW f; HANDLE h; while ((h = FindFirstFileW((dir + L"\\shot-*.png").c_str(), &f)) != INVALID_HANDLE_VALUE) { FindClose(h); DeleteFileW((dir + L"\\" + f.cFileName).c_str()); }
        Cmd(101); h = FindFirstFileW((dir + L"\\shot-" + kind + L"-*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) { printf("      no picture %ls\n", as); return; } FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as).c_str(), MOVEFILE_REPLACE_EXISTING); };
    auto window = [](const wchar_t* exe) { struct Q { const wchar_t* exe; HWND h; } q{exe, nullptr}; EnumDesktopWindows(GetThreadDesktop(GetCurrentThreadId()), [](HWND h, LPARAM l) -> BOOL { auto& q = *(Q*)l; DWORD id; GetWindowThreadProcessId(h, &id); HANDLE o = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id); wchar_t n[600]{}; DWORD c = 600; if (o) { QueryFullProcessImageNameW(o, 0, n, &c); CloseHandle(o); } if (IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && wcsstr(n, q.exe)) { q.h = h; return FALSE; } return TRUE; }, (LPARAM)&q); return q.h; };
    auto drop = [&](const std::wstring& file) { size_t n = sizeof(DropFiles) + (file.size() + 2) * 2; HGLOBAL g = GlobalAlloc(GHND, n); auto* d = (DropFiles*)GlobalLock(g); d->pFiles = sizeof(DropFiles); d->fWide = TRUE; memcpy(d + 1, file.data(), file.size() * 2); GlobalUnlock(g); return PostMessageW(bar(), WM_DROPFILES, (WPARAM)g, 0); };
    auto narrow = [](const std::wstring& w) { char b[1200]{}; WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, b, 1200, nullptr, nullptr); return std::string(b); };
    std::wstring samples = self.substr(0, self.find_last_of(L'\\') + 1), one = dir + L"\\pinone.exe", two = dir + L"\\pintwo.exe";
    CopyFileW((samples + L"stand.exe").c_str(), one.c_str(), FALSE); CopyFileW((samples + L"sample32.exe").c_str(), two.c_str(), FALSE);

    Say(Until([&] { auto s = state(); return s.others == 1 && s.windows == 4; }, 5000), "four open windows of one app are one icon, none of them minimized"); told("at the start");
    ShowWindow(Samples()[0], SW_SHOWMINNOACTIVE); Sleep(700); { auto s = state(); Say(s.others == 1 && s.windows == 4, "a minimized one stays with them"); }
    Put(L"pin.txt", narrow(one)); Say(Cmd(100, 60) == 1, "a program is pinned"); Say(Cmd(100, 60) == 0, "but not twice");
    Say(drop(two) && Until([&] { return state().pins == 2; }, 3000), "a program dropped on the bar is pinned"); Cmd(100, 63); printf("%s", File(L"pins.txt").c_str());
    Say(Has(L"state.dat", "pinnedAppsV1"), "the list is saved"); Sleep(500);
    int x1 = find(1), x2 = find(2), o1 = find(100); printf("      icons at %d and %d, the open app at %d\n", x1, x2, o1); Say(x1 > 0 && x2 > x1 && o1 > x2, "pinned icons come first, then the open apps");
    Sleep(400); move(x1); Sleep(600); Say((Cmd(100, 68) & 255) == 12, "its name shows under the pointer"); keep(L"0", L"bar-two.png"); keep(L"2", L"name.png");
    click(x1); Say(Until([&] { return window(L"pinone.exe") != nullptr; }, 8000), "a click starts the program"); HWND w = window(L"pinone.exe");
    Say(Until([&] { auto s = state(); return s.open == 1 && s.others == 1; }, 5000), "it is marked as open and not shown a second time"); told("after the start");
    front(w); Say(state().front == 1, "in front it is marked as that"); keep(L"0", L"bar-open.png");
    move(700); Sleep(300); click(x1); Say(Until([&] { return IsIconic(w) != 0; }, 4000), "another click minimizes it"); Sleep(500); Say(state().others == 1, "minimized it is still only at its pinned icon");
    click(x1); Say(Until([&] { return !IsIconic(w); }, 4000), "and the next brings it back");
    o1 = find(100); Say(o1 > 0, "the open app is still there"); HWND f1 = (HWND)Cmd(104); front(f1); told("the samples in front");
    printf("      window %p, minimized %d\n", (void*)f1, IsIconic(f1)); Sleep(500); click(o1); Sleep(300); printf("      then %p\n", (void*)Cmd(104)); Say(Until([&] { return (HWND)Cmd(104) != f1; }, 4000), "the next click goes to its next window");
    move(o1); Sleep(1200); keep(L"2", L"preview.png");
    click(o1, true); Sleep(600); Say((Cmd(100, 68) & 255) == 8, "a right click opens its menu"); keep(L"2", L"menu-open.png"); click(o1, true); Sleep(400);
    click(x1, true); Sleep(600); Say((Cmd(100, 68) & 255) == 13, "and that of a pinned one"); keep(L"2", L"menu-pin.png");
    // in the menu: name 58, then rows of 37; the third closes
    HWND pop = (HWND)Cmd(100, 65); auto press = [&](int y) { const DWORD o = (DWORD)Cmd(106); LPARAM l = MAKELPARAM(LOWORD(o) + 80 * sc / 100, HIWORD(o) + y * sc / 100); PostMessageW(pop, WM_LBUTTONDOWN, 0, l); Sleep(40); PostMessageW(pop, WM_LBUTTONUP, 0, l); };
    press(10 + 58 + 37 * 2 + 18); Say(Until([&] { return !IsWindow(w); }, 4000), "Close in it closes the window"); Say(Until([&] { return state().open == 0; }, 3000), "the mark goes away");
    // dragging the first one behind the second
    Cmd(100, 63); auto before = File(L"pins.txt"); move(x1); PostMessageW(bar(), WM_LBUTTONDOWN, 0, at(x1)); for (int x = x1; x <= x2 + 4; x += 4) { move(x); Sleep(20); } keep(L"0", L"bar-drag.png"); PostMessageW(bar(), WM_LBUTTONUP, 0, at(x2 + 4)); Sleep(500);
    Cmd(100, 63); auto after = File(L"pins.txt"); Say(before.find("pinone") < before.find("pintwo") && after.find("pinone") > after.find("pintwo") && state().open == 0, "dragging changes the order and starts nothing");
    std::wstring link = samples + L"pinlink.lnk"; if (GetFileAttributesW(link.c_str()) != INVALID_FILE_ATTRIBUTES) {  // made by run.sh
        Put(L"pin.txt", narrow(link)); Say(Cmd(100, 60) == 1 && GetFileAttributesW((dir + L"\\Pins\\pinlink.lnk").c_str()) != INVALID_FILE_ATTRIBUTES, "of a shortcut a copy is kept"); Cmd(100, 63); Say(Has(L"pins.txt", "|pinlink|") && Has(L"pins.txt", "sample32.exe"), "its name and its program are known");
        Say(Cmd(100, 70) == 1 && GetFileAttributesW((dir + L"\\Pins\\pinlink.lnk").c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(link.c_str()) != INVALID_FILE_ATTRIBUTES, "taken off the bar, the copy goes and the shortcut stays"); }
    printf("      real apps found: %lld\n", (long long)Cmd(100, 69)); Cmd(100, 63); printf("%s", File(L"pins.txt").c_str()); Sleep(900); move(900); Sleep(300); keep(L"0", L"bar-real.png");
    Cmd(100, 18); Cmd(100, 66); Sleep(900); keep(L"8", L"settings-pins.png"); Cmd(100, 67); Sleep(900); keep(L"8", L"settings-pick.png"); Cmd(100, 67); Cmd(100, 4); Sleep(400);
    int all = state().pins; TerminateProcess(p, 1); WaitForSingleObject(p, 5000); Sleep(1500); p = Shell(&pid, &t); Sleep(1000); Say(state().pins == all, "all of them are there after a restart"); Cmd(100, 63); Say(File(L"pins.txt").find("pintwo") < File(L"pins.txt").find("pinone"), "in the same order"); told("after a restart");
}

// The panel under the bar slides from one part to the next.
static void Slide() {
    auto move = [&](int x) { return Cmd(100, 1000 + x); };
    auto find = [&](int kind) { for (int x = 400; x < 1500; x += 12) if (move(x) == 200 + kind) return x; return -1; };
    auto shot = [](const std::wstring& as) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-2-*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as + L".png").c_str(), MOVEFILE_REPLACE_EXISTING); };
    int res = find(1), media = find(2), clock = find(3); printf("      resources at %d, music at %d, clock at %d\n", res, media, clock); Say(res > 0 && media > 0 && clock > 0, "the parts are found");
    move(10); Sleep(700); Say(!Cmd(100, 65), "no panel is open"); move(res); Sleep(900); HWND w = (HWND)Cmd(100, 65); Say(w != nullptr, "pointing at a part opens its panel"); RECT was{}, now{}; GetWindowRect(w, &was);
    HRGN rgn = CreateRectRgn(0, 0, 0, 0); RECT open{}; GetWindowRgn(w, rgn); GetRgnBox(rgn, &open); printf("      window %ld wide, open for clicks %ld x %ld\n", was.right - was.left, open.right - open.left, open.bottom - open.top); Say(open.right - open.left < was.right - was.left && open.right > open.left, "only the panel itself takes clicks");
    for (auto [from, to, name] : {std::tuple{res, clock, L"clock"}, std::tuple{clock, media, L"music"}, std::tuple{media, res, L"resources"}}) {
        move(to); int last = LOWORD((DWORD)Cmd(106)), first = last, steps = 0, jump = 0; bool back = false; double way = 0; ULONGLONG t0 = GetTickCount64(), done = 0; bool began = false;
        while (GetTickCount64() - t0 < 1200) { DWORD s = (DWORD)Cmd(107); int x = LOWORD((DWORD)Cmd(106)); if (HIWORD(s)) began = true; else if (began) { done = GetTickCount64() - t0; break; } if (x != last) { steps++; jump = std::max(jump, std::abs(x - last)); way += x - last; last = x; } Sleep(4); }
        int end = LOWORD((DWORD)Cmd(106)); printf("      to %-9ls %4d -> %4d, %d steps, longest %d px, %llu ms\n", name, first, end, steps, jump, done); Say(began && done && steps >= 8, "it slides there"); (void)from; (void)back; (void)way;
        GetWindowRect(w, &now); Say(EqualRect(&was, &now), "its window does not move");
        for (int k : {10, 35, 60, 100}) { Cmd(108, k); shot(std::wstring(L"slide-") + name + L"-" + std::to_wstring(k)); }
        DWORD us = (DWORD)Cmd(109); printf("      a frame takes %.2f ms, at most %.2f ms\n", LOWORD(us) / 1000., HIWORD(us) / 1000.); Sleep(500);
    }
    GetWindowRgn(w, rgn); RECT end{}; GetRgnBox(rgn, &end); Say(std::abs(end.left - open.left) < 5 && std::abs(end.right - open.right) < 5 && end.bottom == open.bottom, "at the end the same place is open again"); DeleteObject(rgn);
    auto kept = [](const wchar_t* kind, const wchar_t* as) { Cmd(101); WIN32_FIND_DATAW f; HANDLE h; int n = 0; while ((h = FindFirstFileW((dir + L"\\shot-" + kind + L"-*.png").c_str(), &f)) != INVALID_HANDLE_VALUE) { FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as + std::to_wstring(n++) + L".png").c_str(), MOVEFILE_REPLACE_EXISTING); } };
    move(media); Sleep(700); for (int i = 0; i < 12; i++) { move(media); Sleep(30); } DWORD o = (DWORD)Cmd(106); for (int i = 0; i < 25; i++) { Cmd(100, 100000 + 90 * 1000 + LOWORD(o) % 1000 + 230); Sleep(30); } kept(L"0", L"light-bar"); kept(L"2", L"light-panel");
    printf("      a frame of the bar: %.2f ms without the pointer, %.2f ms with it\n", (int)Cmd(110, 0) / 1000., (int)Cmd(110, 1) / 1000.);
    PostMessageW(w, WM_MOUSELEAVE, 0, 0); move(clock); Sleep(1200); int busy = 0; for (int i = 0; i < 40; i++) { busy += Cmd(111) != 0; Sleep(20); } printf("      drawing in %d of 40 looks while the pointer rests\n", busy); Say(busy < 12, "at rest the light costs nothing");
    move(10); Sleep(900); Say(!Cmd(100, 65), "it closes when the pointer leaves");
}

// The drop of glass over the bar.
static void GlassDrop() {
    auto shot = [](const wchar_t* kind, const std::wstring& as) { wchar_t own[30]{}; swprintf(own, 30, L"%llx", (unsigned long long)Cmd(100, 64)); WIN32_FIND_DATAW f; HANDLE h; while ((h = FindFirstFileW((dir + L"\\shot-*.png").c_str(), &f)) != INVALID_HANDLE_VALUE) { FindClose(h); DeleteFileW((dir + L"\\" + f.cFileName).c_str()); }
        Cmd(101); h = FindFirstFileW((dir + L"\\shot-" + kind + L"-" + (*kind == L'0' ? own : L"*") + L".png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as + L".png").c_str(), MOVEFILE_REPLACE_EXISTING); };
    auto rest = [&](int x, int n = 40) { for (int i = 0; i < n; i++) { Cmd(100, 1000 + x); Sleep(16); } };
    Say(Set("barStyle = pillsGlass\nglassPointer = light\n"), "the bar is made of glass"); Sleep(1200);
    Cmd(112); int plain = (int)Cmd(110, 1); Say(Set("glassPointer = lens\n"), "the drop is chosen"); Sleep(700); Cmd(112);
    for (int x : {640, 700, 860, 1000, 1040, 1120, 1240}) { rest(x); Cmd(112); shot(L"0", L"drop-" + std::to_wstring(x)); }
    for (int i = 0; i < 4; i++) { DWORD r = (DWORD)Cmd(115, i); printf("      of 200 frames %d without the bar in the drop, %d failed%s%s\n", LOWORD(r), HIWORD(r), i & 1 ? ", new desktop" : "", i & 2 ? ", with pauses" : ""); Say(!r, "the drop shows the bar"); }
    DWORD in = (DWORD)Cmd(116); printf("      widest drop %d\n", HIWORD(in)); Say(!LOWORD(in) && HIWORD(in) > 20 && HIWORD(in) < 62, "it never leaves its own piece of glass");
    rest(700, 20); for (int x = 700; x <= 1000; x += 30) { Cmd(100, 1000 + x); Sleep(12); } shot(L"0", L"drop-moving");
    int with = (int)Cmd(110, 1), away = (int)Cmd(110, 0); printf("      a frame of the bar: light %.2f ms, drop %.2f ms, no pointer %.2f ms\n", plain / 1000., with / 1000., away / 1000.);
    rest(1120); Sleep(600); int busy = 0; for (int i = 0; i < 40; i++) { busy += Cmd(111) != 0; Sleep(20); } printf("      drawing in %d of 40 looks while the pointer rests\n", busy); Say(busy < 12, "at rest it costs nothing");
    Cmd(113, 700); Sleep(800); shot(L"8", L"drop-settings");
    Say(Set("barEdge = left\n"), "the bar goes to the side"); Sleep(1200); Cmd(112); for (int y : {440, 560}) { for (int i = 0; i < 40; i++) { Cmd(114, y); Sleep(16); } shot(L"0", L"drop-side-" + std::to_wstring(y)); }
}
