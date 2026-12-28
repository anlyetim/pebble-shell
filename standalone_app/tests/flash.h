// Scenario "flash": how much of the dock is seen over the whole of a change. Part of desk.cpp.
struct Seen_ { int least = 100, most = 0, looks = 0; };
static Seen_ Over(std::function<void()> act, int ms) {
    std::atomic<bool> go{false}, end{false}; Seen_ s;
    std::thread look([&] { SetThreadDesktop(OpenDesktopW(Desk().c_str(), 0, FALSE, GENERIC_ALL)); while (!end) { const LRESULT v = Cmd(100, 191); if (v >= 0) { const int r = int(v & 127); s.least = std::min(s.least, r); s.most = std::max(s.most, r); s.looks++; } go = true; Sleep(1); } });
    while (!go) Sleep(1); act(); Sleep(ms); end = true; look.join(); return s;
}
static void Flash(const std::wstring& what, HWND t) {
    if (what != L"flash") return;
    auto stays = [](bool hidden, const std::string& name, std::function<void()> act, int ms = 1100) { const auto s = Over(act, ms); const bool ok = hidden ? !s.most : s.least == 100; if (!ok) printf("      seen between %d and %d %%, %d looks\n", s.least, s.most, s.looks); Say(ok, name.c_str()); };
    Cmd(100, 18); auto w = Samples();
    // Empty workspaces come and go in the list: by a window of theirs, and an empty one as it is just then.
    auto home = [&] { Ask(t, WM_APP + 176, (WPARAM)w[0], 0); }; auto other = [&] { Ask(t, WM_APP + 176, (WPARAM)w[2], 0); };
    auto empty = [&] { const LRESULT n = Ask(t, WM_APP + 170, 0, 0); int last = -1; for (int i = 0; i < n; i++) if (Cmd(106, i) == 0 && Cmd(103, i) == 0 && Cmd(104, i) != 1) last = i; return last; };
    auto room = [&](HWND h) { const LRESULT n = Ask(t, WM_APP + 170, 0, 0); (void)h; int now = -1; for (int i = 0; i < n; i++) if (Cmd(106, i) == 0 && Cmd(103, i) > 0 && Cmd(104, i) != 1) now = i; return now; };
    auto tell = [&](const char* at) { const LRESULT n = Ask(t, WM_APP + 170, 0, 0); printf("      %s:", at); for (int i = 0; i < n; i++) printf(" %lld:%lld%s", (long long)Cmd(106, i), (long long)Cmd(103, i), Cmd(104, i) == 1 ? "*" : ""); printf(" | windows"); for (HWND h : w) printf(" %d", IsWindowVisible(h)); printf(" | dock %llx\n", (long long)Cmd(100, 191)); };
    for (HWND h : w) SetPropW(h, L"Slow", (HANDLE)240);
    for (const char* edge : {"bottom", "left"}) {
        Set(std::string("dock = 1\ndockHide = windows\nwindowMode = tiling\ndockEdge = ") + edge + "\nbarEdge = top\nhideTaskbar = 1\n"); Sleep(1500);
        const LRESULT n = Ask(t, WM_APP + 170, 0, 0); std::vector<int> away; int from = 0; for (int i = 0; i < n; i++) if (Cmd(106, i) == 0 && Cmd(104, i) == 1) from = i; for (int i = 0; i < n; i++) if (i != from && Cmd(106, i) == 0) away.push_back(i);
        for (int i = 0; i < 4; i++) Drop(t, w[i], i < 2 ? from : away[0]); SwitchTo(t, from); Sleep(1500);
        printf("      %s, %lld workspaces, dock %llx\n", edge, (long long)n, (long long)Cmd(100, 191));
        for (const char* mode : {"with slides", "without slides", "without any motion"}) {
            Set(std::string("disableWorkspaceSlides = ") + (mode[4] == ' ' ? "0" : "1") + "\ndisableWindowAnimations = " + (mode[8] == 'a' ? "1" : "0") + "\n"); Sleep(900); const std::string m = std::string(edge) + ", " + mode + ": ";
            home(); Sleep(1200); if (Cmd(100, 191) & 127) { Say(false, (m + "windows hide the dock").c_str()); continue; }
            stays(true, m + "to another workspace with windows and back: it stays hidden", [&] { other(); Sleep(1000); home(); });
            stays(true, m + "  eight changes in a hurry", [&] { for (int i = 0; i < 8; i++) { if (i & 1) home(); else other(); Sleep(40 + i * 35); } home(); });
            SwitchTo(t, empty()); Sleep(1500); Say((Cmd(100, 191) & 127) == 100, (m + "an empty one: it comes").c_str());
            stays(false, m + "  to the next empty one: it stays shown", [&] { SwitchTo(t, empty()); });
            { const auto s = Over([&] { home(); }, 1500); Say(!(Cmd(100, 191) & 127), (m + "  back to the windows: it goes").c_str()); }
            stays(true, m + "one of two is minimized and comes back", [&] { ShowWindow(w[1], SW_SHOWMINNOACTIVE); Sleep(700); ShowWindow(w[1], SW_SHOWNOACTIVATE); });
            stays(true, m + "one goes to another workspace, the other takes its place", [&] { Drop(t, w[1], room(w[2])); Sleep(900); Ask(t, WM_APP + 170, 0, 0); for (int i = 0; i < 12; i++) if (Cmd(106, i) == 0 && Cmd(104, i) == 1) { Drop(t, w[1], i); break; } });
            stays(true, m + "maximized and back", [&] { ShowWindow(w[0], SW_MAXIMIZE); Sleep(900); ShowWindow(w[0], SW_SHOWNOACTIVATE); });
        }
        Set("disableWorkspaceSlides = 0\ndisableWindowAnimations = 0\n"); home(); Sleep(900);
        { const HWND s1 = FindWindowW(L"SampleApp", L"Sample 1"), s2 = FindWindowW(L"SampleApp", L"Sample 2"); Ask(t, WM_APP + 176, (WPARAM)s1, 0); Sleep(1200); Cmd(100, 317); Sleep(1600); HWND a = IsWindowVisible(s1) ? s1 : s2, b = a == s1 ? s2 : s1; if (IsWindowVisible(a) && !IsWindowVisible(b)) { stays(true, std::string(edge) + ": pages of a group", [&] { for (int i = 0; i < 6; i++) { Ask(t, WM_APP + 176, (WPARAM)(i & 1 ? a : b), 0); Sleep(500); } }); Ask(t, WM_APP + 179, (WPARAM)(IsWindowVisible(a) ? a : b), 1); Sleep(1200); } else { printf("      no group\n"); tell("then"); } }
    }
    // one that takes the whole lower edge is closed, the other grows into its place
    Set("dockEdge = bottom\n"); const LRESULT n = Ask(t, WM_APP + 170, 0, 0); int from = 0; for (int i = 0; i < n; i++) if (Cmd(106, i) == 0 && Cmd(104, i) == 1) from = i;
    stays(true, "a window is closed, the other takes its place", [&] { PostMessageW(w[1], WM_CLOSE, 0, 0); });
    { home(); Sleep(900); PostMessageW(w[0], WM_CLOSE, 0, 0); Sleep(2500); tell("closed"); Say((Cmd(100, 191) & 127) == 100, "the last one is closed: the dock comes"); }
}
// Scenario "dockapps": whose windows the dock shows, and what a click does. And the room windows leave at each edge.
static void DockApps(const std::wstring& what, HWND t) {
    if (what != L"dockapps") return;
    Cmd(100, 18); std::vector<HWND> w; for (int i = 1; i <= 4; i++) w.push_back(FindWindowW(L"SampleApp", (L"Sample " + std::to_wstring(i)).c_str()));
    auto shown = [] { Sleep(900); Cmd(100, 320); auto s = File(L"dock.txt"); std::string one; for (char c : s) one += c == '\n' ? '|' : c; return one; };
    auto is = [&](const std::string& want, const char* name) { const auto got = shown(); if (got != want) printf("      %s instead of %s\n", got.c_str(), want.c_str()); Say(got == want, name); };
    auto has = [&](int dock, const std::string& titles) { auto s = shown(); std::string got; for (size_t a = 0, b; a < s.size(); a = b + 1) { b = s.find('|', a); auto l = s.substr(a, b - a); if (l.rfind(std::to_string(dock) + " app", 0) == 0) got += l.substr(5); } std::vector<char> x, y; for (char c : got) if (isdigit(c)) x.push_back(c); for (char c : titles) if (isdigit(c)) y.push_back(c); std::sort(x.begin(), x.end()); std::sort(y.begin(), y.end()); if (x != y) printf("      dock %d: %s\n", dock, s.c_str()); return x == y; };
    Set("dock = 1\ndockHide = windows\nwindowMode = tiling\ndockEdge = bottom\nbarEdge = top\nhideTaskbar = 1\ndockApps = all\n"); Sleep(1500);
    // 1 and 2 on the first workspace, 3 on the next of this display, 4 on the other display if there is one
    const LRESULT n = Ask(t, WM_APP + 170, 0, 0); int shownWs = -1, hiddenWs = -1, far_ = -1; for (int i = 0; i < n; i++) { const bool on = Cmd(104, i) == 1; const int m = (int)Cmd(106, i); if (m == 0 && on) shownWs = i; else if (m == 0 && hiddenWs < 0) hiddenWs = i; else if (m == 1 && on) far_ = i; }
    Drop(t, w[2], hiddenWs); Drop(t, w[3], far_ >= 0 ? far_ : hiddenWs); Drop(t, w[0], shownWs); Drop(t, w[1], shownWs); Sleep(1200); const bool two = far_ >= 0; printf("      %d displays\n", two ? 2 : 1);
    Say(has(0, "1 2 3 4") && (!two || has(1, "1 2 3 4")), "all: every window in every dock");
    Set("dockApps = display\n"); Say(two ? has(0, "1 2 3") && has(1, "4") : has(0, "1 2 3 4"), "of the display: its windows on all its workspaces");
    Set("dockApps = room\n"); Say(two ? has(0, "1 2") && has(1, "4") : has(0, "1 2"), "of the workspace: only what is seen there");
    ShowWindow(w[1], SW_SHOWMINNOACTIVE); Say(has(0, "1 2"), "  a minimized window of it stays"); ShowWindow(w[1], SW_SHOWNOACTIVATE); Sleep(500);
    Ask(t, WM_APP + 176, (WPARAM)w[2], 0); Say(two ? has(0, "3") && has(1, "4") : has(0, "3 4"), "  another workspace: its windows"); Ask(t, WM_APP + 176, (WPARAM)w[0], 0); Say(has(0, "1 2"), "  and back");
    // the icon is the same app on both: it neither goes nor flashes
    { int least = 99, most = 0; std::atomic<bool> end{false}; std::thread look([&] { SetThreadDesktop(OpenDesktopW(Desk().c_str(), 0, FALSE, GENERIC_ALL)); while (!end) { Cmd(100, 320); auto s = File(L"dock.txt"); int k = 0; for (size_t a = 0; (a = s.find("0 app", a)) != s.npos; a++) k++; least = std::min(least, k); most = std::max(most, k); Sleep(5); } }); for (int i = 0; i < 6; i++) { Ask(t, WM_APP + 176, (WPARAM)(i & 1 ? w[0] : w[2]), 0); Sleep(500); } end = true; look.join(); Say(least == 1 && most == 1, "  an app that is on both keeps its icon all the time"); if (least != 1 || most != 1) printf("      %d to %d\n", least, most); }
    // a group
    Ask(t, WM_APP + 176, (WPARAM)w[0], 0); Sleep(900); Cmd(100, 317); Sleep(1500); auto s = shown(); Say(s.find("0 folder") != s.npos, "a group is a folder"); Ask(t, WM_APP + 176, (WPARAM)w[2], 0); s = shown(); Say(s.find("folder") == s.npos && has(0, two ? "3" : "3 4"), "  gone on another workspace, and its windows do not come instead"); Set("dockApps = display\n"); s = shown(); Say(s.find("0 folder") != s.npos, "  there with \"of the display\""); Set("dockApps = room\n"); Ask(t, WM_APP + 176, (WPARAM)w[0], 0); Sleep(900); Ask(t, WM_APP + 179, (WPARAM)(IsWindowVisible(w[0]) ? w[0] : w[1]), 1); Sleep(900);
    // pinned: the mark, and the click that goes there
    wchar_t me[MAX_PATH]; GetModuleFileNameW(nullptr, me, MAX_PATH); char u[MAX_PATH * 3]; WideCharToMultiByte(CP_UTF8, 0, me, -1, u, sizeof(u), nullptr, nullptr); Put(L"pin.txt", u); Say(Cmd(100, 190) == 1, "(pinned to the dock)"); s = shown(); printf("      %s\n", s.c_str());
    Say(s.find("0 pin desk 2|") != s.npos && (!two || s.find("1 pin desk 1|") != s.npos), "a pinned app counts the windows of this place"); Say(s.find(" app") == s.npos, "  and stands for them");
    for (HWND h : {w[0], w[1]}) Drop(t, h, hiddenWs); Sleep(900); SwitchTo(t, shownWs); s = shown(); Say(s.find("0 pin desk 0|") != s.npos, "  none here: it stays, without its mark"); printf("      %s\n", s.c_str());
    // the room beside it
    Set("dockHide = never\ndockApps = all\n"); for (const char* e : {"bottom", "left", "right", "top"}) { Set(std::string("barEdge = ") + (e[0] == 't' ? "bottom" : "top") + "\ndockEdge = " + e + "\n"); Ask(t, WM_APP + 176, (WPARAM)w[2], 0); Sleep(2200); RECT d{}, r, both; GetWindowRect((HWND)Cmd(100, 180), &d); const int thick = e[0] == 'l' || e[0] == 'r' ? (d.right - d.left) * 78 / 112 : (d.bottom - d.top) * 78 / 112; RECT strip = d; if (e[0] == 'b') strip.top = d.bottom - thick; if (e[0] == 't') strip.bottom = d.top + thick; if (e[0] == 'l') strip.right = d.left + thick; if (e[0] == 'r') strip.left = d.right - thick; InflateRect(&strip, -2, -2); bool ok = true; int k = 0; for (HWND h : w) if (IsWindowVisible(h)) { DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r)); k++; if (IntersectRect(&both, &r, &strip)) { ok = false; printf("      window %ld %ld %ld %ld, dock %ld %ld %ld %ld\n", r.left, r.top, r.right, r.bottom, strip.left, strip.top, strip.right, strip.bottom); } } Say(ok && k, (std::string("windows leave the dock room: ") + e).c_str()); }
}
