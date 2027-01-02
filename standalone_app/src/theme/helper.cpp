// The helper that loads the library into other programs. The shell is one bitness and cannot reach the other, and Task
// Manager runs too high for it to reach at all, so small helpers do the loading. Each ends when the shell ends.
//   ordinary:  PebbleShellHelperNN.exe <shell-process-handle>,<stop-event-handle> <library> <data folder>
//   elevated:  PebbleShellHelperNN.exe --admin <library> <data folder>   (started by a scheduled task, for Task Manager)
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include "loader.h"
#include "symbols.h"

namespace {
// The elevated helper is not handed a handle; it finds the shell by its message window. If the shell is not there, it
// waits a short while (the scheduled task may run at logon, a moment before the shell), then gives up.
HANDLE FindShell() {
    for (int i = 0; i < 120; i++) {
        for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"PebbleShellMsg", nullptr));) {
            DWORD pid = 0, n = 1024;
            wchar_t path[1024];
            GetWindowThreadProcessId(w, &pid);
            HANDLE p = pid ? OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
            if (!p) continue;
            // The mod's shell has such a window too. It colors Task Manager itself.
            if (QueryFullProcessImageNameW(p, 0, path, &n) && !_wcsnicmp(PathFindFileNameW(path), L"PebbleShell", 11)) return p;
            CloseHandle(p);
        }
        Sleep(500);
    }
    return nullptr;
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc != 4) return 2;
    const bool admin = !wcscmp(argv[1], L"--admin");
    Theme::library = argv[2];
    Theme::data = argv[3];
    HANDLE shell, stop = nullptr;
    if (admin) {
        Theme::adminOnly = true;
        shell = FindShell();
        if (!shell) return 1;  // the shell is not running: nothing to do
    } else {
        wchar_t* rest = nullptr;
        shell = (HANDLE)(ULONG_PTR)_wcstoui64(argv[1], &rest, 10);
        if (*rest == L',') stop = (HANDLE)(ULONG_PTR)_wcstoui64(rest + 1, nullptr, 10);
        if (WaitForSingleObject(shell, 0) != WAIT_TIMEOUT) return 1;
    }
    // The symbols are only for Explorer's two XAML functions, which are 64-bit; fetching them must not hold up the dressing,
    // so it runs on its own. The classic windows, menus and Task Manager need no symbols.
    HANDLE prep = nullptr;
    if (sizeof(void*) == 8 && !admin) prep = CreateThread(nullptr, 0, [](LPVOID) WINAPI -> DWORD { Symbols::Prepare(Theme::data); return 0; }, nullptr, 0, nullptr);
    Theme::Run(shell, stop);
    // The shell waits for this program when it closes: then the symbols are left for the next start.
    if (prep && !(stop && WaitForSingleObject(stop, 0) == WAIT_OBJECT_0)) WaitForSingleObject(prep, 20000);
    if (prep) CloseHandle(prep);
    return 0;
}
