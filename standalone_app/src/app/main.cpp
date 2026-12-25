// One copy at a time, not next to the Windhawk mod, and a clean end. Part of app.cpp.

namespace PebbleApp {
namespace {
// The app's own cards live in Explorer as well. They carry a mark (see patches.txt).
bool ModWindow(PCWSTR cls) {
    HWND h = nullptr;
    DWORD pid = 0;
    while ((h = FindWindowExW(nullptr, h, cls, nullptr)))
        if (GetWindowThreadProcessId(h, &pid) && pid != GetCurrentProcessId() && !GetPropW(h, L"PebbleShell.App")) return true;
    return false;
}
bool ModRuns() {
#ifdef PEBBLE_TEST
    return GetEnvironmentVariableW(L"PEBBLE_TEST_MOD", nullptr, 0) != 0;
#else
    HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, kModMutex);
    if (m) CloseHandle(m);
    return m || GetLastError() == ERROR_ACCESS_DENIED || ModWindow(L"PebbleShellTiling") || ModWindow(L"PebbleCards");
#endif
}

// ---- ending

void EndShell() {
    if (g_ended) return;
    g_ended = true;
    // If a part hangs, end anyway; the guard then puts everything back.
    CloseHandle(CreateThread(nullptr, 0, [](LPVOID) WINAPI -> DWORD { Sleep(15000); TerminateProcess(GetCurrentProcess(), 2); return 0; }, nullptr, 0, nullptr));
    StopTheming();
    WhTool_ModUninit();
    SwitchQuiet(false);
    MuteSystemSounds(false);
    Storage().SetText(kRunning, L"");
}
std::atomic<bool> g_updateFailed{false};  // started by a setup that could not put the new version in place
LRESULT CALLBACK AppProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_QUERYENDSESSION) return TRUE;
    if (msg == WM_ENDSESSION && wp) {
        EndShell();
        TerminateProcess(GetCurrentProcess(), 0);
    }
    if (msg == WM_TIMER && g_msgWnd) {
        if (g_updateFailed.exchange(false)) PostMessageW(g_msgWnd, kCommand, CmdUpdateFailed, 0);
        PostMessageW(g_msgWnd, kCommand, CmdTick, 0);
    }
    if (msg == WM_TIMER && !g_modTold && ModWindow(L"PebbleCards")) {
        g_modTold = true;
        Ask(L"The Pebble Shell mod was turned on in Windhawk. To use the mod, close this app first, then turn the mod off and on again.", MB_ICONINFORMATION);
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int Run(bool startup) {
    g_owner = CreateMutexW(nullptr, FALSE, kOwner);
    DWORD got = g_owner ? WaitForSingleObject(g_owner, 0) : WAIT_FAILED;
    if (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) {
        HWND other = FindWindowW(L"PebbleShellMsg", nullptr);
        if (other) {  // it runs: show its settings
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);
            if (!startup) PostMessageW(other, kCommand, g_updateFailed ? CmdUpdateFailed : CmdSettings, 0);
            return 0;
        }
        got = g_owner ? WaitForSingleObject(g_owner, 10000) : WAIT_FAILED;  // a guard at work, or a copy that is ending
        if (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) return 1;
    }
    if (ModRuns()) {
        if (!startup) Ask(L"Pebble Shell is also on in Windhawk. The two cannot run together. Turn the mod off in Windhawk first.", MB_ICONWARNING);
        return 3;
    }
#ifndef PEBBLE_TEST
    g_modHold = CreateMutexW(nullptr, TRUE, kModMutex);  // kept until the end: the mod's shell does not start next to this one
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 3;
#endif
    g_exitEvent = CreateEventW(nullptr, TRUE, FALSE, kExit);
    ResetEvent(g_exitEvent);
    SetUnhandledExceptionFilter(Crashed);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (Storage().Text(kRunning) == L"1") RecoverAll();
    Storage().SetText(kRunning, L"1");
    { auto self = OwnPath(); Package::CleanOld(self.substr(0, self.rfind(L'\\'))); }  // copies an update had to move aside
    StartGuard();

    WNDCLASSW wc{};
    wc.lpfnWndProc = AppProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"PebbleShellApp";
    RegisterClassW(&wc);
    g_appWindow = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Pebble Shell", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
    SetTimer(g_appWindow, 1, 10000, nullptr);
    bool ok = WhTool_ModInit();
    if (ok) { StartTheming(); SyncAdminTask(); }  // dress the other programs once the shell itself is up
    HANDLE waits[] = {g_exitEvent, g_uiThread};
    while (ok) {
        DWORD r = MsgWaitForMultipleObjectsEx(2, waits, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (r == WAIT_OBJECT_0) break;
        if (r == WAIT_OBJECT_0 + 1 || r == WAIT_FAILED) { ok = false; break; }  // no graphics
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
    EndShell();
    if (!ok) Ask(L"Pebble Shell could not start its graphics.", MB_ICONERROR);
    ReleaseMutex(g_owner);
    return ok ? 0 : 4;
}
}  // namespace
}  // namespace PebbleApp

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    using namespace PebbleApp;
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    auto has = [&](PCWSTR a) { for (int i = 1; i < argc; i++) if (!wcscmp(argv[i], a)) return true; return false; };
#ifdef PEBBLE_TEST
    {
        wchar_t desk[64]{};
        DWORD n = 0;
        GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desk, sizeof(desk), &n);
        if (!_wcsicmp(desk, L"Default") || !*desk || DataFolder().empty()) ExitProcess(9);  // never on the real desktop
    }
#endif
    if (argc == 3 && has(L"--guard")) ExitProcess(Guard((HANDLE)(ULONG_PTR)_wcstoui64(argv[2], nullptr, 10)));
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session) || !session) ExitProcess(1);
    g_lang = LanguageFor(SettingOrEmpty(L"language"));
    if (has(L"--exit")) ExitProcess(EndOther() ? 0 : 1);
#ifndef PEBBLE_TEST
    if (has(L"--admin-task-install") || has(L"--admin-task-remove")) ExitProcess(AdminTask(has(L"--admin-task-install")));
#endif
    if (has(L"--put-back")) {  // the setup, before it deletes a copy that did not end well
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (!EndOther()) ExitProcess(1);
        RecoverAll();
        PebbleWall::PutBackNow();
        Storage().SetText(kRunning, L"");
        ExitProcess(0);
    }
    if (has(L"--uninstall")) {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ExitProcess(Uninstall(has(L"--quiet")));
    }
    g_updateFailed = has(L"--update-failed");
    ExitProcess(Run(has(L"--startup")));
}
