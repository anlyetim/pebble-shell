// The helper that loads the library into other programs. The shell is one bitness and cannot reach the other, and Task
// Manager runs too high for it to reach at all, so small helpers do the loading. Each ends when the shell ends.
//   ordinary:  PebbleShellHelperNN.exe <shell-process-handle> <library> <data folder>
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
        if (HWND w = FindWindowW(L"PebbleShellMsg", nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(w, &pid);
            if (HANDLE p = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr) return p;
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
    HANDLE shell;
    if (admin) {
        Theme::adminOnly = true;
        shell = FindShell();
        if (!shell) return 1;  // the shell is not running: nothing to do
    } else {
        shell = (HANDLE)(ULONG_PTR)_wcstoui64(argv[1], nullptr, 10);
        if (WaitForSingleObject(shell, 0) != WAIT_TIMEOUT) return 1;
    }
    // The symbols are only for Explorer's two XAML functions, which are 64-bit; fetching them must not hold up the dressing,
    // so it runs on its own. The classic windows, menus and Task Manager need no symbols.
    HANDLE prep = nullptr;
    if (sizeof(void*) == 8 && !admin) prep = CreateThread(nullptr, 0, [](LPVOID) WINAPI -> DWORD { Symbols::Prepare(Theme::data); return 0; }, nullptr, 0, nullptr);
    Theme::Run(shell);
    if (prep) { WaitForSingleObject(prep, 20000); CloseHandle(prep); }
    return 0;
}
