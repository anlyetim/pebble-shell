// Scenarios "clear" (the Clear button under a long list of notifications), "indicators" (volume, brightness, messages and lock
// keys in every look of the panels) and "language" (the input language button). Part of desk.cpp.
// The notifications are the tests' own (src/app/test_notes.h): the real ones are neither read nor removed.
static int noteId = 1000;
static void Notes(int n, int skip = 0) {  // n of them, each from a program of its own; without every skip-th one
    std::string s; for (int i = 0; i < n; i++) if (!skip || i % skip) s += std::to_string(noteId + i) + "|" + std::to_string(60 * (i + 1)) + "|Program " + std::to_string(i + 1) + "|Title " + std::to_string(i + 1) + "|A line of text\n";
    Put(L"notes.txt", s);
}
static int Noted() { return (int)Cmd(100, 45) & 0xffff; }
static void ClickAt(HWND h, LRESULT at) { Mouse(h, LOWORD(at), LOWORD(at), HIWORD(at)); }
static void Wheel(HWND h, int by) { RECT r; GetWindowRect(h, &r); LRESULT at = Cmd(100, 46); PostMessageW(h, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(short)by), MAKELPARAM((short)(r.left + LOWORD(at) - 60), (short)(r.top + HIWORD(at) - 150))); Sleep(450); }
static void Clear(const std::wstring& what, HANDLE p) {
    if (what != L"clear") return;
    Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Notes(30); Cmd(100, 2); HWND h = nullptr;
    Say(Until([&] { return (h = (HWND)Cmd(100, 44)) != nullptr && Noted() == 30; }, 12000), "the side panel shows 30 notifications, more than fit"); if (!h) return; Sleep(900); Cmd(101); KeepShots(L"long");
    int missed = 0, silent = 0; std::string where;
    for (int k = 0; k < 9; k++) {  // a card may end anywhere below the list: every 12 units of its height
        for (int i = 0; i < k; i++) Wheel(h, -22);
        const bool quiet = Cmd(100, 45) >> 16 & 1; ClickAt(h, Cmd(100, 47)); if (Until([&] { return (Cmd(100, 45) >> 16 & 1) != quiet; }, 1500)) { ClickAt(h, Cmd(100, 47)); Sleep(300); } else silent++;
        ClickAt(h, Cmd(100, 46)); if (!Until([] { return !Noted(); }, 5000) || !File(L"notes.txt").empty()) { missed++; where += " " + std::to_string(k * 12); if (k == 0 || missed == 1) { Cmd(101); KeepShots(L"missed"); } }
        Cmd(100, 48); Until([] { return !Noted(); }, 5000); Cmd(100, 2); Sleep(500); noteId += 100; Notes(30); Cmd(100, 2); Until([] { return Noted() == 30; }, 8000); Sleep(900);
    }
    if (missed) printf("      without effect when scrolled by%s\n", where.c_str());
    Say(!missed, "Clear empties the list, wherever a card ends below it"); Say(!silent, "do not disturb beside it takes its clicks too");
    // programs that replaced their notifications: the panel still shows those, Windows has them no longer
    Notes(30, 3); Sleep(5000); Say(Noted() == 30, "10 of them are gone in Windows, the panel keeps them"); for (int i = 0; i < 30; i++) PostMessageW(h, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)-120), MAKELPARAM(0, 0));
    for (int i = 0; i < 12; i++) Wheel(h, -480); ClickAt(h, Cmd(100, 46)); Until([] { return !Noted(); }, 5000); Sleep(1500); auto left = File(L"notes.txt"); int rest = (int)std::count(left.begin(), left.end(), '\n'); if (rest) printf("      %d stay\n", rest);
    Say(!rest && !Noted(), "Clear removes all others although Windows refuses those"); Sleep(5000); Say(!Noted(), "and none of them comes back"); Cmd(101); KeepShots(L"cleared");
    Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "the shell goes on");
}
static void Indicators(const std::wstring& what, HANDLE p) {
    if (what != L"indicators") return;
    Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Start(self, L"--desk"); Say(Until([] { return FindWindowW(L"PebbleTestDesk", nullptr) != nullptr; }), "(a stand-in for the desktop, red)");
    struct Look { unsigned fill, corner; }; std::vector<std::pair<std::string, Look>> seen;
    for (std::string s : {"float", "transparent", "rect", "simplePills", "pills", "floatGlass", "rectGlass", "pillsGlass"}) {
        Set("panelLink = 0\npanelStyle = " + s + "\n"); Sleep(500); Look l{};
        for (int k = 50; k <= 55; k++) { Cmd(100, k); Sleep(600); Cmd(101); KeepShots(std::wstring(s.begin(), s.end()) + L"-" + std::to_wstring(k)); if (k == 50) l = {(unsigned)Cmd(100, 56), (unsigned)Cmd(100, 57)}; Sleep(k == 52 || k == 53 ? 1700 : 1000); }
        printf("      %-12s background %08x, corner %08x\n", s.c_str(), l.fill, l.corner); seen.push_back({s, l});
        if (WaitForSingleObject(p, 0) == WAIT_OBJECT_0) break;
    }
    auto at = [&](const char* s) { for (auto& [n, l] : seen) if (n == s) return l; return Look{}; };
    Say(at("float").fill >> 24 == 255 && at("float").corner >> 24 < 60, "float: solid, with round ends"); Say(at("transparent").fill >> 24 > 100 && at("transparent").fill >> 24 < 250, "transparent: what is behind shows through");
    Say(at("rect").corner >> 24 > 200, "rect: hardly rounded"); Say(at("rectGlass").corner >> 24 > 200, "glass with corners as well");
    for (auto s : {"floatGlass", "rectGlass", "pillsGlass"}) Say(at(s).fill && at(s).fill != at("float").fill, (std::string(s) + ": not the solid background").c_str());
    Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "alive after every indicator in every look"); printf("%s", File(L"crash.txt").c_str());
}
static LRESULT CALLBACK TypedProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_APP + 1) Sleep(INFINITE); return DefWindowProcW(h, m, w, l); }  // then it answers nobody any more
static int Typed() { WNDCLASSW c{}; c.lpfnWndProc = TypedProc; c.lpszClassName = L"PebbleTestTyped"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c); CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP | WS_VISIBLE, 0, 0, 10, 10, nullptr, nullptr, c.hInstance, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0; }
static int Threads(DWORD pid) { int n = 0; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 e{sizeof(e)}; for (BOOL ok = Thread32First(s, &e); ok; ok = Thread32Next(s, &e)) n += e.th32OwnerProcessID == pid; CloseHandle(s); return n; }
static void Language(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t) {
    if (what != L"language") return;
    Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Say(HasModule(pid, L"imm32"), "Windows' input method library is loaded in the app"); printf("      %d threads\n", Threads(pid));
    // This desktop has no window that is typed in, so the answer of the thread is sent in its place (WM_INPUT_LANGUAGE).
    struct { int lang, state; PCWSTR as; } say[] = {{0x409, 1, L"english"}, {0x41f, 1, L"turkish"}, {0x411, 3, L"japanese-kana"}, {0x411, 1, L"japanese-latin"}, {0x409, 0, L"only-one"}};
    for (auto& s : say) { PostMessageW(Msg(), WM_APP + 348, s.lang, s.state); Sleep(700); Cmd(101); KeepShots(s.as); }
    auto cpu = [&] { return Cpu(p); }; double a = cpu(); Sleep(10000); printf("      %.0f ms of processor time in 10 idle seconds\n", cpu() - a);
    for (int i = 0; i < 10; i++) { Set(std::string("showLanguage = ") + (i % 2 ? "1" : "0") + "\n"); Sleep(150); } Say(WaitForSingleObject(p, 0) == WAIT_TIMEOUT, "switched off and on ten times");
    ULONGLONG at = GetTickCount64(); Start(exe, L"--exit"); bool ended = WaitForSingleObject(p, 20000) == WAIT_OBJECT_0; DWORD code = 99; GetExitCodeProcess(p, &code); printf("      ended after %llu ms, code %lu\n", GetTickCount64() - at, code); Say(ended && !code && GetTickCount64() - at < 3000, "closing the app ends everything, without a wait");
    for (int i = 0; i < 3; i++) { p = Shell(&pid, &t); at = GetTickCount64(); Start(exe, L"--exit"); WaitForSingleObject(p, 20000); code = 99; GetExitCodeProcess(p, &code); Say(!code, "closed right after the start: a clean end"); }
    // the real thread, with a window that is typed in; then closed while that window hangs and the thread waits for its answer
    for (int i = 0; i < 5; i++) {
        p = Shell(&pid, &t); HANDLE q = Start(self, L"--typed"); bool found = Until([] { return Cmd(100, 58) == MAKELONG(MAKEWORD(0x4a, 0x41), 1); }, 8000); if (!i || !found) Say(found, "the thread finds the language by itself: JA");
        HWND h = FindWindowW(L"PebbleTestTyped", nullptr); PostMessageW(h, WM_APP + 1, 0, 0); Sleep(300 + 70 * i); at = GetTickCount64(); Say(Cmd(102) > 0 && GetTickCount64() - at < 500, "a window that hangs does not hold up the bar");
        at = GetTickCount64(); Start(exe, L"--exit"); WaitForSingleObject(p, 20000); code = 99; GetExitCodeProcess(p, &code); at = GetTickCount64() - at; printf("      ended after %llu ms\n", at); Say(!code && at < 3000, "closed while the thread asks: a clean end"); TerminateProcess(q, 0); Sleep(300);
    }
    printf("%s", File(L"crash.txt").c_str()); Say(File(L"crash.txt").empty(), "no crash");
}
