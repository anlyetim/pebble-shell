// A tiny GUI-subsystem program with one classic dialog-class window, for the injection tests. On the desktop it is told.
#include <windows.h>
#include <initializer_list>
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR cmd, int) {
    wchar_t own[64]{};
    const wchar_t* desk = GetEnvironmentVariableW(L"PEBBLE_DESK", own, 64) ? own : L"PebbleTest";
    if (wcsstr(cmd, L"probe")) desk = L"PebbleProbe";
    if (HDESK d = OpenDesktopW(desk, 0, FALSE, GENERIC_ALL)) SetThreadDesktop(d);
    HWND w = CreateWindowExW(0, (LPCWSTR)(ULONG_PTR)32770, L"Sample dialog", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120, 440, 320, nullptr, nullptr, h, nullptr);
    if (wcsstr(cmd, L"slow")) Sleep(1500);  // still being built when the library comes
    // Standard controls, so the theming recognizes it as a real dialog and themes it.
    CreateWindowExW(0, L"Static", L"A sample message, with some text in it.", WS_CHILD | WS_VISIBLE, 16, 16, 380, 40, w, nullptr, h, nullptr);
    CreateWindowExW(0, L"Edit", L"editable", WS_CHILD | WS_VISIBLE | WS_BORDER, 16, 64, 380, 24, w, nullptr, h, nullptr);
    CreateWindowExW(0, L"Button", L"OK", WS_CHILD | WS_VISIBLE, 220, 240, 80, 28, w, (HMENU)(ULONG_PTR)IDOK, h, nullptr);
    CreateWindowExW(0, L"Button", L"Cancel", WS_CHILD | WS_VISIBLE, 310, 240, 80, 28, w, (HMENU)(ULONG_PTR)IDCANCEL, h, nullptr);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_APP + 20) {  // the tests ask for its menu
            HMENU menu = CreatePopupMenu();
            for (auto t : {L"View", L"Refresh", L"Properties"}) AppendMenuW(menu, MF_STRING, 1, t);
            TrackPopupMenuEx(menu, TPM_RETURNCMD, 200, 200, w, nullptr);
            DestroyMenu(menu);
            continue;
        }
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    return 0;
}
