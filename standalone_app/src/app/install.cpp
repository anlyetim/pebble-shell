// Start with Windows, and removing (Windows' Settings > Apps runs this program with --uninstall). Installing is the
// setup's job (src/setup); both share src/setup/package.h. Part of app.cpp.

#include "../setup/package.h"

namespace PebbleApp {
namespace {
std::wstring RunLine(const std::wstring& exe) { return L"\"" + exe + L"\" --startup"; }
bool SetAutostart(bool on) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr)) return false;
    auto line = RunLine(OwnPath());
    LSTATUS r = on ? RegSetValueExW(key, L"PebbleShell", 0, REG_SZ, (const BYTE*)line.c_str(), DWORD((line.size() + 1) * 2)) : RegDeleteValueW(key, L"PebbleShell");
    RegCloseKey(key);
    g_autostart = -1;
    return !r || (!on && r == ERROR_FILE_NOT_FOUND);
}
bool EndOther() {  // asks the running copy to end; true when none runs any more
    HANDLE owner = OpenMutexW(SYNCHRONIZE, FALSE, kOwner);
    if (!owner) return true;
    if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, kExit)) { SetEvent(e); CloseHandle(e); }
    DWORD r = WaitForSingleObject(owner, 20000);
    if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) ReleaseMutex(owner);
    CloseHandle(owner);
    return r == WAIT_OBJECT_0 || r == WAIT_ABANDONED;
}
std::wstring OwnFolder() { auto p = OwnPath(); return p.substr(0, p.rfind(L'\\')); }
Package::Places Places() {
    Package::Places p;
#ifdef PEBBLE_TEST
    p.testRoot = DataFolder() + L"\\setup";
    p.suffix = L"Test";
    p.data = DataFolder();
#endif
    return p;
}
int Uninstall(bool quiet) {
    if (!quiet && Ask(L"Remove Pebble Shell? Its settings are deleted too.", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 1;
    if (!EndOther()) return 1;
    SetAutostart(false);
    if (Storage().Text(kRunning) == L"1") RecoverAll();  // it was killed together with its guard
    PebbleWall::PutBackNow();  // it stays when the app closes; now it goes, while the settings still know the old one
#ifndef PEBBLE_TEST
    if (AdminTaskExists()) RemoveAdminTask();  // the one elevated piece; asks once
#endif
    auto p = Places();
    // The files go only when this copy is the installed one; a copy run from elsewhere keeps its own folder.
    auto installed = Package::Installed(p);
    Package::StopApp(p, installed, 5000);
    Package::Remove(p, !_wcsicmp(installed.c_str(), OwnFolder().c_str()) ? installed : L"");
    if (!quiet) Ask(L"Pebble Shell was removed.", MB_ICONINFORMATION);
    return 0;
}
void OpenDataFolder() {
    auto folder = DataFolder(), file = folder + L"\\advanced.ini";
    CreateDirectoryW(folder.c_str(), nullptr);
    HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        std::string s =
            "# Pebble Shell: settings without a place in the settings window. Read when the app starts.\r\n"
            "# Lines are \"name = value\"; # starts a comment. Names are those of the Windhawk mod's settings.\r\n"
            "#\r\n"
            "# A window rule (use a free number; 0 to 6 are taken by the built-in ones):\r\n"
            "# windowRules[7].command = ignore\r\n"
            "# windowRules[7].matchProcess = example\r\n"
            "#\r\n"
            "# An animation curve: material, quick, easeIn, easeOut, easeInOut\r\n"
            "# slideCurve = easeOut\r\n";
        DWORD put;
        WriteFile(f, s.data(), DWORD(s.size()), &put, nullptr);
        CloseHandle(f);
    }
    ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
}  // namespace

bool StartsWithWindows() {
    int v = g_autostart;
    if (v < 0) {
        wchar_t line[2048]{};
        DWORD size = sizeof(line);
        v = RegGetValueW(HKEY_CURRENT_USER, kRunKey, L"PebbleShell", RRF_RT_REG_SZ, nullptr, line, &size) == ERROR_SUCCESS;
        g_autostart = v;
    }
    return v != 0;
}
}  // namespace PebbleApp
