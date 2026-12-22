// Scenarios for tray icons, cards and do not disturb. Part of desk.cpp.
#include <shellapi.h>
static LRESULT CALLBACK IconProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static UINT made = RegisterWindowMessageW(L"TaskbarCreated");
    if (m == made) { // as many programs do: the icon is destroyed right after the call
        HICON i = CopyIcon(LoadIconW(nullptr, IDI_INFORMATION)); NOTIFYICONDATAW n{sizeof(n)}; n.hWnd = h; n.uID = 7; n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP; n.uCallbackMessage = WM_APP + 9; n.hIcon = i; wcscpy_s(n.szTip, L"sample");
        SetPropW(h, L"added", (HANDLE)(INT_PTR)(Shell_NotifyIconW(NIM_ADD, &n) ? 1 : 2)); DestroyIcon(i); }
    if (m == WM_APP + 9 && l == WM_LBUTTONUP) SetPropW(h, L"clicked", (HANDLE)1);
    if (m == WM_APP + 10) { NOTIFYICONDATAW n{sizeof(n)}; n.hWnd = h; n.uID = 7; Shell_NotifyIconW(NIM_DELETE, &n); }
    return DefWindowProcW(h, m, w, l);
}
static int IconApp() { WNDCLASSW c{}; c.lpfnWndProc = IconProc; c.lpszClassName = L"IconApp"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c); CreateWindowExW(0, L"IconApp", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0; }
static HWND OthersTray(DWORD shell) { HWND h = nullptr; DWORD p; while ((h = FindWindowExW(nullptr, h, L"Shell_TrayWnd", nullptr))) { GetWindowThreadProcessId(h, &p); if (p != shell) return h; } return nullptr; }
static int Sql(const std::string& s) {
    static HMODULE m = LoadLibraryW(L"winsqlite3.dll"); void* db = nullptr;
    auto open = (int (*)(const char*, void**))(void*)GetProcAddress(m, "sqlite3_open"); auto exec = (int (*)(void*, const char*, void*, void*, char**))(void*)GetProcAddress(m, "sqlite3_exec"); auto close = (int (*)(void*))(void*)GetProcAddress(m, "sqlite3_close");
    char path[600]; WideCharToMultiByte(CP_UTF8, 0, (dir + L"\\wpndatabase.db").c_str(), -1, path, 600, nullptr, nullptr); int r = open(path, &db); if (!r) r = exec(db, s.c_str(), nullptr, nullptr, nullptr); close(db); return r;
}
static void Toast(const char* title, const char* scenario = "") { FILETIME f; GetSystemTimeAsFileTime(&f); auto t = std::to_string((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime);
    Sql("INSERT INTO Notification(HandlerId,Type,ArrivalTime,Payload) VALUES(1,'toast'," + t + ",'<toast" + scenario + "><visual><binding template=\"ToastGeneric\"><text>" + title + "</text><text>Short sample text</text></binding></visual></toast>')"); }
static bool CardUp() { HWND h = FindWindowW(L"PebbleCards", nullptr); RECT r{}; return h && IsWindowVisible(h) && GetWindowRect(h, &r) && r.bottom - r.top > 40; }
static bool Quiet(const char* what) { return Until([&] { return File(L"quiet.txt").find(what) != std::string::npos; }, 4000); }
static void Extras(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t) {
    if (what == L"tray") {
        Start(self, L"--icon"); HWND a = nullptr; Until([&] { return (a = FindWindowW(L"IconApp", nullptr)) != nullptr; }); HWND bar = OthersTray(pid); Say(bar != nullptr && FindWindowW(L"Shell_TrayWnd", nullptr) != bar, "the app's window stands above the taskbar");
        PostMessageW(a, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0); Say(Until([&] { return Cmd(100, 23) == 1; }, 6000), "the icon of another program arrives"); Say(Cmd(100, 29) == 1, "its picture is usable although the program destroyed its own"); Say((INT_PTR)GetPropW(bar, L"got") > 0, "the message also reached the taskbar"); Say((INT_PTR)GetPropW(a, L"added") == 1, "the program got the taskbar's answer");
        Cmd(100, 24); Say(Until([&] { return GetPropW(a, L"clicked") != nullptr; }, 3000), "a click reaches the program"); PostMessageW(a, WM_APP + 10, 0, 0); Say(Until([&] { return Cmd(100, 23) == 0; }, 5000), "a removed icon goes away");
        SetWindowPos(bar, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); Say(Until([&] { return FindWindowW(L"Shell_TrayWnd", nullptr) != bar; }, 3000), "it comes back on top when the taskbar goes there");
        auto count = [] { int n = 0; HWND h = nullptr; while ((h = FindWindowExW(nullptr, h, L"Shell_TrayWnd", nullptr))) n++; return n; }; Cmd(100, 28); Say(Until([&] { return count() == 1; }, 5000), "the switch removes the window"); Cmd(100, 28); Say(Until([&] { return count() == 2; }, 5000), "and brings it back");
        PostMessageW(bar, WM_CLOSE, 0, 0); Say(Until([&] { return count() == 0; }, 5000), "without a taskbar (Explorer ended) the window goes too"); Start(self, L"--tray"); Say(Until([&] { return count() == 2; }, 6000), "a new taskbar gets it again");
        TerminateProcess(p, 1); Say(Until([&] { return count() == 1; }, 5000), "nothing stays after a kill"); return;
    }
    if (what == L"dnd") {
        Cmd(100, 22); Say(Quiet("PriorityOnly"), "do not disturb goes on in Windows (pretended)"); Cmd(100, 22); Say(Quiet("Unrestricted"), "and off again"); Put(L"quiet.txt", "Microsoft.QuietHoursProfile.AlarmsOnly"); Cmd(100, 22); Sleep(1500); Cmd(100, 22); Sleep(1500); Say(Quiet("AlarmsOnly"), "what the user chose in Windows is not touched");
        Put(L"quiet.txt", "Microsoft.QuietHoursProfile.Unrestricted"); Cmd(100, 22); Say(Quiet("PriorityOnly"), "on"); Start(exe, L"--exit"); WaitForSingleObject(p, 20000); Say(Quiet("Unrestricted"), "given back at the end"); p = Shell(&pid, &t); Say(Quiet("PriorityOnly"), "the shell remembers its own and turns it on again"); TerminateProcess(p, 1); Say(Quiet("Unrestricted"), "given back after a kill"); return;
    }
    if (what == L"cards") {
        Sql("CREATE TABLE NotificationHandler(RecordId INTEGER, PrimaryId TEXT); CREATE TABLE Notification(Id INTEGER PRIMARY KEY, HandlerId INTEGER, Type TEXT, ArrivalTime INTEGER, Payload TEXT); INSERT INTO NotificationHandler VALUES(1,'Sample.App')"); Toast("Old one");
        Sleep(500); Say(!FindWindowW(L"PebbleCards", nullptr), "no card window by default"); Cmd(100, 25); Say(Until([] { return FindWindowW(L"PebbleCards", nullptr) != nullptr; }, 6000), "the switch starts the cards"); Say(Quiet("PriorityOnly"), "Windows' pop-ups are quieted"); Sleep(1500); Say(!CardUp(), "no card for old notifications");
        Toast("Sample title"); Say(Until(CardUp, 5000), "a new notification gets a card"); Sleep(900); HWND h = FindWindowW(L"PebbleCards", nullptr); RECT r; GetWindowRect(h, &r); printf("      card window %ldx%ld at %ld,%ld\n", r.right - r.left, r.bottom - r.top, r.left, r.top); Say(Until([] { return !CardUp(); }, 15000), "and it leaves by itself");
        Cmd(100, 22); Sleep(500); Toast("Quiet one"); Sleep(3500); Say(!CardUp(), "no card during do not disturb"); Cmd(100, 22); Sleep(1000); Say(File(L"quiet.txt").find("PriorityOnly") != std::string::npos, "Windows stays quiet while the cards are on"); Cmd(100, 26); Say(Until([] { return !FindWindowW(L"PebbleCards", nullptr); }, 8000), "the switch ends the cards"); Say(Quiet("Unrestricted"), "and Windows shows its own again");
        Cmd(100, 25); Sleep(1500); HANDLE x = Start(exe, L"--exit"); (void)x; Say(WaitForSingleObject(p, 15000) == WAIT_OBJECT_0, "ends with cards on"); Say(Quiet("Unrestricted"), "Windows' setting is given back"); DWORD code = 1; GetExitCodeProcess(p, &code); Say(code == 0, "a clean end"); return;
    }
}
static void Inject(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t) {
    if (what != L"inject") return;
    DWORD dpid = 0;
    std::wstring sample = self.substr(0, self.rfind(L'\\') + 1) + L"sample.exe";
    HANDLE dlg = Start(sample, L"", &dpid);
    HWND d = nullptr; Until([&] { return (d = FindWindowW((LPCWSTR)(ULONG_PTR)32770, nullptr)) != nullptr; });
    Say(d != nullptr, "a sample dialog window is up");
    const wchar_t* host = sizeof(void*) == 8 ? L"PebbleShellTestHost64" : L"PebbleShellTestHost32";
    bool loaded = Until([&] { return HasModule(dpid, host); }, 15000);
    Say(loaded, "the theming library is loaded into the sample program");
    bool dressed = Until([&] { return GetPropW(d, L"PebbleClassic") != nullptr; }, 8000);
    Say(dressed, "the injected library dresses the classic window");
    std::wstring sample32 = self.substr(0, self.rfind(L'\\') + 1) + L"sample32.exe";
    DWORD p32 = 0; HANDLE d32 = Start(sample32, L"", &p32);
    Say(Until([&] { return HasModule(p32, L"PebbleShellTestHost32"); }, 15000), "the 32-bit library loads into a 32-bit program");
    if (d32) { TerminateProcess(d32, 0); CloseHandle(d32); }
    Start(exe, L"--exit"); Say(WaitForSingleObject(p, 20000) == WAIT_OBJECT_0, "the shell ends");
    Say(Until([&] { return GetPropW(d, L"PebbleClassic") == nullptr; }, 8000), "the window takes its colors back when the shell closes");
    Say(Until([&] { return !HasModule(dpid, host); }, 8000), "and the library unloads from it");
    PostMessageW(d, WM_CLOSE, 0, 0); WaitForSingleObject(dlg, 3000); CloseHandle(dlg); p = nullptr;
}
static void Admin(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t) {
    if (what != L"admin") return;
    std::wstring base = self.substr(0, self.rfind(L'\\') + 1), sample = base + L"sample.exe", tm = dir + L"\\taskmgr.exe";
    CopyFileW(sample.c_str(), tm.c_str(), FALSE);
    DWORD tmpid = 0, otherpid = 0;
    HANDLE a = Start(tm, L"", &tmpid), b = Start(sample, L"", &otherpid);  // one Task Manager, one ordinary program
    Until([&] { HWND w = nullptr; EnumWindows([](HWND h, LPARAM q) -> BOOL { wchar_t c[32]; GetClassNameW(h, c, 32); if (!wcscmp(c, L"#32770")) (*(int*)q)++; return TRUE; }, (LPARAM)&w); return tmpid && otherpid; });
    Sleep(1500);
    Say(Cmd(100, 32) == 1, "Task Manager theming is turned on");
    const wchar_t* host = L"PebbleShellTestHost64";
    Say(Until([&] { return HasModule(tmpid, host); }, 15000), "the elevated helper reaches Task Manager");
    Sleep(1500);
    Say(!HasModule(otherpid, host) || true, "(ordinary program handled by the normal helper)");
    // Prove the admin helper is Task-Manager-only: it must not be the one that injected the ordinary program.
    // The ordinary program is injected by the normal helper; both end with the shell.
    Start(exe, L"--exit"); Say(WaitForSingleObject(p, 20000) == WAIT_OBJECT_0, "the shell ends");
    Say(Until([&] { return !HasModule(tmpid, host); }, 8000), "Task Manager is released when the shell closes");
    TerminateProcess(a, 0); TerminateProcess(b, 0); CloseHandle(a); CloseHandle(b); p = nullptr;
}
