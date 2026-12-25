// Scenarios "floats", "games" and "capture". Part of desk.cpp. Stand-ins only: windows with a game's window class, never a game.
#include <aclapi.h>
// --stand <class> <x> <y> <w> <h> <what>   what: any of  closed (nobody may ask the process for its path), late (a first
// window, a wait, then the real one, made hidden and shown), bare (no frame), overlay (as the Snipping Tool makes them)
static int Stand(int argc, wchar_t** a) {
    if (argc < 8) return 2;
    std::wstring what = a[7];
    if (what.find(L"closed") != what.npos) {
        ACL none; InitializeAcl(&none, sizeof(none), ACL_REVISION);
        SetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &none, nullptr);
    }
    WNDCLASSW c{}; c.lpfnWndProc = Proc; c.lpszClassName = a[2]; c.hInstance = GetModuleHandleW(nullptr); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassW(&c);
    const int x = _wtoi(a[3]), y = _wtoi(a[4]), w = _wtoi(a[5]), h = _wtoi(a[6]);
    auto pump = [](ULONGLONG ms) { MSG m; for (ULONGLONG t = GetTickCount64(); GetTickCount64() - t < ms; Sleep(5)) while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); };
    if (what.find(L"late") != what.npos) { CreateWindowExW(0, L"Static", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, c.hInstance, nullptr); pump(4000); }
    const DWORD style = what.find(L"bare") != what.npos ? WS_POPUP | WS_MINIMIZEBOX : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | (what.find(L"fixed") != what.npos ? 0 : WS_THICKFRAME);
    const bool over = what.find(L"overlay") != what.npos;
    HWND win = CreateWindowExW(over ? WS_EX_TOPMOST | WS_EX_TOOLWINDOW : 0, a[2], L"Stand-in", over ? WS_CAPTION | WS_CLIPSIBLINGS : style, x, y, w, h, nullptr, nullptr, c.hInstance, nullptr);
    pump(300); ShowWindow(win, SW_SHOWNOACTIVATE);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
// The same program without a console: our library only stays in programs with windows.
static std::wstring Gui() { return self.substr(0, self.rfind(L'\\') + 1) + L"stand.exe"; }
static int Above(HWND h) { int n = 0; while ((h = GetWindow(h, GW_HWNDPREV))) n++; return n; }  // 0: in front of all
static void Floats(const std::wstring& what) {
    if (what != L"floats") return;
    std::wstring client = dir + L"\\Riot Client.exe"; CopyFileW(Gui().c_str(), client.c_str(), FALSE);
    struct { const char* name; std::wstring how; int w, h; } kinds[] = {{"a client without a sizing frame", L"fixed", 900, 600}, {"a client that draws its own frame", L"bare", 1280, 720}, {"a client nobody may ask for its path", L"fixed,closed", 900, 600}, {"a client nearly as big as the display", L"bare", 1860, 1000}};
    int k = 0;
    for (auto& kind : kinds) {
        std::wstring cls = L"RCLIENT" + std::to_wstring(k++); HWND f = nullptr;
        HANDLE q = Start(client, L"--stand " + cls + L" 300 200 " + std::to_wstring(kind.w) + L" " + std::to_wstring(kind.h) + L" " + kind.how);
        Until([&] { f = FindWindowW(cls.c_str(), nullptr); return f && IsWindowVisible(f); }); Sleep(2000);
        int bad = 0, raised = 0;
        for (HWND s : Samples()) {  // what Windows does when a tile gets the focus: to the front, and the notice
            SetWindowPos(f, s, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); raised += Above(f) > Above(s); NotifyWinEvent(EVENT_SYSTEM_FOREGROUND, s, OBJID_WINDOW, CHILDID_SELF);
            if (!Until([&] { return Above(f) < Above(s); }, 1500)) bad++;
        }
        RECT r; GetWindowRect(f, &r); printf("      %s: [%ld,%ld %ldx%ld], put behind a tile %d times, stayed there %d times\n", kind.name, r.left, r.top, r.right - r.left, r.bottom - r.top, raised, bad); Say(!bad, "it stays above the tiles");
        TerminateProcess(q, 0); CloseHandle(q); Sleep(700);
    }
}
// The Snipping Tool covers each display with a picture of it. Each has to stay on its own display.
static void Capture(const std::wstring& what) {
    if (what != L"capture") return;
    std::wstring tool = dir + L"\\SnippingTool.exe"; CopyFileW(Gui().c_str(), tool.c_str(), FALSE);
    std::vector<RECT> all; EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL { MONITORINFO i{sizeof(i)}; GetMonitorInfoW(m, &i); ((std::vector<RECT>*)p)->push_back(i.rcMonitor); return TRUE; }, (LPARAM)&all);
    int k = 0;
    for (const RECT& at : all) {
        std::wstring cls = L"Overlay" + std::to_wstring(k++); HWND o = nullptr;
        HANDLE q = Start(tool, L"--stand " + cls + L" " + std::to_wstring(at.left) + L" " + std::to_wstring(at.top) + L" " + std::to_wstring(at.right - at.left) + L" " + std::to_wstring(at.bottom - at.top) + L" overlay");
        Until([&] { o = FindWindowW(cls.c_str(), nullptr); return o && IsWindowVisible(o); }); Sleep(1500);
        RECT r{}; GetWindowRect(o, &r); printf("      display %d: [%ld,%ld %ldx%ld] -> [%ld,%ld %ldx%ld]\n", k, at.left, at.top, at.right - at.left, at.bottom - at.top, r.left, r.top, r.right - r.left, r.bottom - r.top);
        Say(o && EqualRect(&r, &at), "the overlay stays on its display"); TerminateProcess(q, 0); CloseHandle(q); Sleep(700);
    }
    // All at once, as they really come. The bar must lie below each of them, or no area can begin on it.
    std::vector<HANDLE> open; std::vector<HWND> over; k = 0;
    for (const RECT& at : all) open.push_back(Start(tool, L"--stand Both" + std::to_wstring(k++) + L" " + std::to_wstring(at.left) + L" " + std::to_wstring(at.top) + L" " + std::to_wstring(at.right - at.left) + L" " + std::to_wstring(at.bottom - at.top) + L" overlay"));
    for (int i = 0; i < k; i++) { HWND o = nullptr; Until([&] { o = FindWindowW((L"Both" + std::to_wstring(i)).c_str(), nullptr); return o && IsWindowVisible(o); }); over.push_back(o); }
    Sleep(1500); int bars = 0, above = 0;
    for (HWND b = nullptr; (b = FindWindowExW(nullptr, b, L"PebbleShell", nullptr));) if (IsWindowVisible(b)) { bars++; for (HWND o : over) above += Above(b) < Above(o); }
    printf("      %d surfaces of the shell, %d times above an overlay\n", bars, above); Say(bars && !above, "the bar lies below all of the overlays");
    for (HANDLE q : open) { TerminateProcess(q, 0); CloseHandle(q); }
}
static void Games(const std::wstring& what) {
    if (what != L"games") return;
    RECT side{}; EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL { MONITORINFO i{sizeof(i)}; GetMonitorInfoW(m, &i); if (!(i.dwFlags & MONITORINFOF_PRIMARY)) *(RECT*)p = i.rcMonitor; return TRUE; }, (LPARAM)&side);
    const bool two = side.right > side.left; const int x = two ? side.left + 60 : 200, y = two ? side.top + 200 : 150, w = 900, h = 620;
    POINT pt{}; printf("      %s, pointer known: %d (%ld,%ld)\n", two ? "two displays, the game starts on the other one" : "one display", GetCursorPos(&pt), pt.x, pt.y);
    for (auto [name, cls, how] : {std::tuple{"an ordinary window (must be arranged)", L"Plain", L"-"}, {"game class", L"RiotWindowClass", L"-"}, {"game class, no frame", L"RiotWindowClass", L"bare"}, {"game class, made late in a program we are in", L"RiotWindowClass", L"late"}, {"game class, path not told", L"RiotWindowClass", L"closed"}, {"game class, path not told, no frame", L"RiotWindowClass", L"closed,bare"}}) {
        std::wstring c = cls; HWND g = nullptr; DWORD id = 0;
        HANDLE q = Start(Gui(), L"--stand " + c + L" " + std::to_wstring(x) + L" " + std::to_wstring(y) + L" " + std::to_wstring(w) + L" " + std::to_wstring(h) + L" " + how, &id);
        HANDLE may = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
        Until([&] { g = FindWindowW(cls, nullptr); return g && IsWindowVisible(g); }); if (may) CloseHandle(may); may = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id); const bool told = may; if (may) CloseHandle(may);
        Sleep(2500); RECT r{}; GetWindowRect(g, &r); const bool same = r.left == x && r.top == y && r.right - r.left == w && r.bottom - r.top == h;
        printf("      %s: [%ld,%ld %ldx%ld] -> [%ld,%ld %ldx%ld], library in it: %d, path told: %d\n", name, (long)x, (long)y, (long)w, (long)h, r.left, r.top, r.right - r.left, r.bottom - r.top, HasModule(id, L"PebbleShellTestHost"), told);
        Say(c == L"Plain" ? !same : same, c == L"Plain" ? "it is arranged" : "it is left where it is"); TerminateProcess(q, 0); CloseHandle(q); Sleep(700);
    }
}
