// Names, folders and messages shared by the other parts. Part of app.cpp.

namespace PebbleApp {
const Default kDefaults[] = {
#include "defaults.inc"
};
const size_t kDefaultCount = std::size(kDefaults);

namespace {
constexpr wchar_t kOwner[] = L"Local\\PebbleShellApp" APP_SUFFIX;       // owned by the running copy
constexpr wchar_t kExit[] = L"Local\\PebbleShellApp.Exit" APP_SUFFIX;   // asks it to end
constexpr wchar_t kModMutex[] = L"windhawk-tool-mod_pebble-shell";      // the mod's shell holds it while it runs
constexpr wchar_t kRunning[] = L"appRunning";                           // still set at a start: the last run did not end well
#ifdef PEBBLE_TEST
constexpr wchar_t kRunKey[] = L"Software\\PebbleShellTest\\Run";
constexpr wchar_t kUninstallKey[] = L"Software\\PebbleShellTest\\Uninstall";
#else
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kUninstallKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PebbleShell";
#endif
HANDLE g_owner = nullptr, g_exitEvent = nullptr, g_modHold = nullptr;
HWND g_appWindow = nullptr;
bool g_ended = false, g_modTold = false;
std::atomic<int> g_autostart{-1};

std::wstring OwnPath() {
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
    return std::wstring(buf.data(), n);
}
std::wstring KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &p))) s = p;
    CoTaskMemFree(p);
    return s;
}
std::wstring InstallFolder() {
#ifdef PEBBLE_TEST
    return DataFolder() + L"\\programs\\PebbleShell";
#else
    return KnownFolder(FOLDERID_LocalAppData) + L"\\Programs\\PebbleShell";
#endif
}
std::wstring InstalledExe() { return InstallFolder() + L"\\PebbleShell.exe"; }
std::wstring Shortcut() {
#ifdef PEBBLE_TEST
    return DataFolder() + L"\\Pebble Shell.lnk";
#else
    return KnownFolder(FOLDERID_Programs) + L"\\Pebble Shell.lnk";
#endif
}
int Ask(const wchar_t* text, UINT kind) {
#ifdef PEBBLE_TEST
    TestWorld::Log(("asked: " + Utf8(text)).c_str());
    return (kind & MB_TYPEMASK) == MB_YESNOCANCEL ? IDNO : IDOK;
#else
    return MessageBoxW(nullptr, Tr(text), L"Pebble Shell", kind | MB_SETFOREGROUND);
#endif
}
}  // namespace
}  // namespace PebbleApp
