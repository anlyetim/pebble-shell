// Test build: work area, gamma, hooks, typed keys, pointer and power are pretended. Work area and gamma are kept in files
// of the test folder, so that the recovery after a crash can be checked from another process.
#pragma once
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
namespace TestWorld {
inline std::wstring File(PCWSTR name) { return PebbleApp::DataFolder() + L"\\" + name; }
inline void Log(const char* what) {
    HANDLE f = CreateFileW(File(L"world.log").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    char line[300];
    DWORD n = snprintf(line, sizeof(line), "%lu %s\r\n", GetCurrentProcessId(), what), put;
    WriteFile(f, line, n, &put, nullptr);
    CloseHandle(f);
}
inline std::wstring AreaFile(HMONITOR m) {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    ::GetMonitorInfoW(m, &mi);
    PCWSTR leaf = wcsrchr(mi.szDevice, L'\\');
    return File((std::wstring(L"area-") + (leaf ? leaf + 1 : L"x")).c_str());
}
inline BOOL MonitorInfo(HMONITOR m, LPMONITORINFO mi) {
    if (!::GetMonitorInfoW(m, mi)) return FALSE;
    std::string s;
    RECT r;
    if (PebbleApp::ReadAll(AreaFile(m), s) && sscanf(s.c_str(), "%ld %ld %ld %ld", &r.left, &r.top, &r.right, &r.bottom) == 4) mi->rcWork = r;
    return TRUE;
}
inline void Put(const std::wstring& path, const void* p, size_t n) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD put;
    if (f != INVALID_HANDLE_VALUE) { WriteFile(f, p, DWORD(n), &put, nullptr); CloseHandle(f); }
}
inline BOOL Parameters(UINT action, UINT a, void* p, UINT flags) {
    // Windows' focus under the pointer counts for the whole session: kept in files, never changed.
    static const struct { UINT get, set; PCWSTR file; const char* name; DWORD def; } own[] = {{SPI_GETACTIVEWINDOWTRACKING, SPI_SETACTIVEWINDOWTRACKING, L"tracking.txt", "tracking", 0},
        {SPI_GETACTIVEWNDTRKZORDER, SPI_SETACTIVEWNDTRKZORDER, L"trackorder.txt", "trackorder", 0}, {SPI_GETACTIVEWNDTRKTIMEOUT, SPI_SETACTIVEWNDTRKTIMEOUT, L"trackdelay.txt", "trackdelay", 0}};
    for (auto& o : own) {
        std::string s;
        if (action == o.get) { *(DWORD*)p = PebbleApp::ReadAll(File(o.file), s) ? strtoul(s.c_str(), nullptr, 10) : o.def; return TRUE; }
        if (action != o.set) continue;
        s = std::to_string((unsigned long)(ULONG_PTR)p);
        Put(File(o.file), s.data(), s.size());
        Log((std::string(o.name) + " " + s).c_str());
        return TRUE;
    }
    if (action == SPI_SETDESKWALLPAPER) { Log("wallpaper refused"); return FALSE; }
    if (action != SPI_SETWORKAREA) return ::SystemParametersInfoW(action, a, p, flags & ~(SPIF_UPDATEINIFILE | SPIF_SENDCHANGE));
    RECT r = *(RECT*)p;
    char s[100];
    int n = snprintf(s, sizeof(s), "%ld %ld %ld %ld", r.left, r.top, r.right, r.bottom);
    Put(AreaFile(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST)), s, n);
    Log((std::string("workarea ") + s).c_str());
    return TRUE;
}
inline std::wstring GammaFile(HDC dc) { return File((L"gamma-" + std::to_wstring(GetDeviceCaps(dc, HORZRES)) + L".bin").c_str()); }
inline BOOL GetGamma(HDC dc, void* p) {
    std::string s;
    if (PebbleApp::ReadAll(GammaFile(dc), s) && s.size() == 1536) { memcpy(p, s.data(), 1536); return TRUE; }
    WORD* w = (WORD*)p;
    for (int i = 0; i < 768; i++) w[i] = WORD((i % 256) * 257);
    return TRUE;
}
inline BOOL SetGamma(HDC dc, void* p) { Put(GammaFile(dc), p, 1536); Log("gamma"); return TRUE; }
inline HHOOK Hook(int id, HOOKPROC proc, HINSTANCE inst, DWORD thread) {
    if (thread) return ::SetWindowsHookExW(id, proc, inst, thread);
    Log("hook skipped");
    return nullptr;
}
}
inline BOOL WINAPI Test_SystemParametersInfoW(UINT a, UINT b, PVOID c, UINT d) { return TestWorld::Parameters(a, b, c, d); }
inline BOOL WINAPI Test_GetMonitorInfoW(HMONITOR m, LPMONITORINFO i) { return TestWorld::MonitorInfo(m, i); }
inline BOOL WINAPI Test_GetDeviceGammaRamp(HDC d, LPVOID p) { return TestWorld::GetGamma(d, p); }
inline BOOL WINAPI Test_SetDeviceGammaRamp(HDC d, LPVOID p) { return TestWorld::SetGamma(d, p); }
inline HHOOK WINAPI Test_SetWindowsHookExW(int a, HOOKPROC b, HINSTANCE c, DWORD d) { return TestWorld::Hook(a, b, c, d); }
inline UINT WINAPI Test_SendInput(UINT n, LPINPUT, int) { TestWorld::Log("input"); return n; }
inline void WINAPI Test_keybd_event(BYTE, BYTE, DWORD, ULONG_PTR) { TestWorld::Log("key"); }
inline BOOL WINAPI Test_SetCursorPos(int, int) { TestWorld::Log("cursor"); return TRUE; }
inline BOOL WINAPI Test_LockWorkStation() { TestWorld::Log("lock"); return TRUE; }
inline BOOL WINAPI Test_ExitWindowsEx(UINT, DWORD) { TestWorld::Log("exit windows"); return TRUE; }
inline BOOLEAN WINAPI Test_SetSuspendState(BOOLEAN, BOOLEAN, BOOLEAN) { TestWorld::Log("sleep"); return TRUE; }
inline EXECUTION_STATE WINAPI Test_SetThreadExecutionState(EXECUTION_STATE) { TestWorld::Log("awake"); return ES_CONTINUOUS; }
inline WINBOOL WINAPI Test_SetMonitorBrightness(HANDLE, DWORD) { TestWorld::Log("brightness"); return FALSE; }
// Showing the desktop would move the user's own windows.
inline HRESULT WINAPI Test_CoCreateInstance(REFCLSID what, LPUNKNOWN outer, DWORD where, REFIID as, LPVOID* out) {
    constexpr GUID shellApp{0x13709620, 0xc279, 0x11ce, {0xa4, 0x9e, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
    if (!IsEqualGUID(what, shellApp)) return ::CoCreateInstance(what, outer, where, as, out);
    TestWorld::Log("show desktop");
    *out = nullptr;
    return E_NOTIMPL;
}
// A window of the tests stands in for the desktop, which a hidden desktop does not have.
// A window of the tests that is typed in, in Japanese: a hidden desktop has no window in front.
inline HWND TestTyped() { return FindWindowW(L"PebbleTestTyped", nullptr); }
inline HWND WINAPI Test_GetForegroundWindow() { HWND h = TestTyped(); return h ? h : ::GetForegroundWindow(); }
inline HKL WINAPI Test_GetKeyboardLayout(DWORD thread) { HWND h = TestTyped(); return h && thread && thread == GetWindowThreadProcessId(h, nullptr) ? (HKL)(ULONG_PTR)0x04110411 : ::GetKeyboardLayout(thread); }
inline HWND WINAPI Test_GetShellWindow() { return FindWindowW(L"PebbleTestDesk", nullptr); }
#define CoCreateInstance Test_CoCreateInstance
#define GetForegroundWindow Test_GetForegroundWindow
#define GetKeyboardLayout Test_GetKeyboardLayout
#define GetShellWindow Test_GetShellWindow
#define SystemParametersInfoW Test_SystemParametersInfoW
#define GetMonitorInfoW Test_GetMonitorInfoW
#define GetDeviceGammaRamp Test_GetDeviceGammaRamp
#define SetDeviceGammaRamp Test_SetDeviceGammaRamp
#define SetWindowsHookExW Test_SetWindowsHookExW
#define SendInput Test_SendInput
#define keybd_event Test_keybd_event
#define SetCursorPos Test_SetCursorPos
#define LockWorkStation Test_LockWorkStation
#define ExitWindowsEx Test_ExitWindowsEx
#define SetSuspendState Test_SetSuspendState
#define SetThreadExecutionState Test_SetThreadExecutionState
#define SetMonitorBrightness Test_SetMonitorBrightness
