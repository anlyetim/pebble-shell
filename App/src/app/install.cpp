// Start with Windows, installing and removing. Part of app.cpp.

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
bool MakeShortcut(const std::wstring& exe) {
    ComPtr<IShellLinkW> link;
    ComPtr<IPersistFile> file;
    return SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) && SUCCEEDED(link->SetPath(exe.c_str())) &&
           SUCCEEDED(link->SetWorkingDirectory(InstallFolder().c_str())) && SUCCEEDED(link->SetDescription(L"Pebble Shell")) &&
           SUCCEEDED(link.As(&file)) && SUCCEEDED(file->Save(Shortcut().c_str(), TRUE));
}
bool Install() {
    auto from = OwnPath(), to = InstalledExe();
    if (!_wcsicmp(from.c_str(), to.c_str())) return true;
    if (!EndOther()) return false;
    SHCreateDirectoryExW(nullptr, InstallFolder().c_str(), nullptr);
    auto temp = to + L".new";
    if (!CopyFileW(from.c_str(), temp.c_str(), FALSE)) return false;
    bool moved = false;
    for (int i = 0; i < 30 && !moved; i++) {  // the guard of the copy that just ended may still hold the file
        moved = MoveFileExW(temp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
        if (!moved) Sleep(200);
    }
    if (!moved) { DeleteFileW(temp.c_str()); return false; }
    MakeShortcut(to);
    HKEY key;
    if (!RegCreateKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr)) {
        auto text = [&](PCWSTR name, const std::wstring& v) { RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)v.c_str(), DWORD((v.size() + 1) * 2)); };
        auto number = [&](PCWSTR name, DWORD v) { RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v)); };
        text(L"DisplayName", L"Pebble Shell");
        text(L"DisplayVersion", APP_VERSION);
        text(L"DisplayIcon", to);
        text(L"Publisher", L"moksha");
        text(L"InstallLocation", InstallFolder());
        text(L"URLInfoAbout", L"https://github.com/anlyetim/pebble-shell");
        text(L"UninstallString", L"\"" + to + L"\" --uninstall");
        text(L"QuietUninstallString", L"\"" + to + L"\" --uninstall --quiet");
        number(L"NoModify", 1);
        number(L"NoRepair", 1);
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (GetFileAttributesExW(to.c_str(), GetFileExInfoStandard, &a)) number(L"EstimatedSize", a.nFileSizeLow / 1024);
        RegCloseKey(key);
    }
    return true;
}
int Uninstall(bool quiet) {
    if (!quiet && Ask(L"Remove Pebble Shell? Its settings are deleted too.", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 1;
    if (!EndOther()) return 1;
    SetAutostart(false);
#ifndef PEBBLE_TEST
    if (AdminTaskExists()) RemoveAdminTask();  // the one elevated piece; asks once
#endif
    RegDeleteTreeW(HKEY_CURRENT_USER, kUninstallKey);
    DeleteFileW(Shortcut().c_str());
    // Only files this program makes; anything else in the folder belongs to the user and stays.
    auto data = DataFolder();
    for (auto name : {L"state.dat", L"state.bak", L"state.tmp", L"advanced.ini", L"crash.txt"}) DeleteFileW((data + L"\\" + name).c_str());
    RemoveDirectoryW(data.c_str());
    if (!quiet) Ask(L"Pebble Shell was removed.", MB_ICONINFORMATION);
    // A running program cannot delete its own file, so a hidden command prompt does it a moment later.
    if (!_wcsicmp(OwnPath().c_str(), InstalledExe().c_str())) {
        wchar_t system[MAX_PATH];
        GetSystemDirectoryW(system, MAX_PATH);
        std::wstring cmd = std::wstring(system) + L"\\cmd.exe";
        std::wstring line = L"\"" + cmd + L"\" /d /c \"for /l %i in (1,1,20) do @if exist \"" + InstalledExe() + L"\" (del /q \"" + InstalledExe() +
                            L"\" & ping -n 2 127.0.0.1 >nul) else (rmdir \"" + InstallFolder() + L"\" & exit)\"";
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(cmd.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, system, &si, &pi)) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
    }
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
