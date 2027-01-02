// Task Manager runs with administrator rights, so an ordinary program cannot reach it. Only for it, and only when the
// user turns its theming on, a scheduled task runs a small elevated helper. Creating or removing that task asks for
// administrator rights once (Windows' own prompt); after that the task starts without a prompt. Part of app.cpp.
//
// The elevated helper finds this shell and dresses only Task Manager; when the shell ends, it undresses it and stops.

namespace PebbleApp {
namespace {
constexpr wchar_t kAdminTask[] = L"PebbleShell Task Manager theming";
int g_adminState = -1;  // last applied: 1 wanted, 0 not

bool AdminWanted() {
    // Task Manager is one of the computer's own programs and reached by the helper for these, whatever this shell is.
    return !g_ended && BoolSetting(L"taskManager", true) && BoolSetting(L"appThemeTaskmgr", true);
}
std::wstring TaskCommand() {
    return L"\"" + Beside(std::wstring(L"PebbleShellHelper") + Native() + L".exe") + L"\" --admin \"" + Beside(std::wstring(L"PebbleShellHost") + Native() + L".dll") + L"\" \"" + DataFolder() + L"\"";
}
void RunTask();
#ifdef PEBBLE_TEST
// No real task or elevation on the test desktop: the helper is started directly (medium rights) so the mechanism can
// still be exercised against a program named taskmgr.exe.
bool TaskExists() { return Storage().Has(L"adminTaskTest"); }
void RunAdminHelper() {
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    std::wstring line = L"\"" + Beside(std::wstring(L"PebbleShellTestHelper") + Native() + L".exe") + L"\" --admin \"" + Beside(std::wstring(L"PebbleShellTestHost") + Native() + L".dll") + L"\" \"" + DataFolder() + L"\"";
    if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
}
void MakeTask() { Storage().SetText(L"adminTaskTest", L"1"); RunAdminHelper(); }
void DropTask() { Storage().SetText(L"adminTaskTest", L""); }
#else
bool TaskExists() {
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring line = std::wstring(L"\"") + sys + L"\\schtasks.exe\" /Query /TN \"" + kAdminTask + L"\"";
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 8000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0;
}
// Asks for administrator rights once and lets an elevated copy of this program register or remove the task.
bool Elevated(const wchar_t* verb) {
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"runas";
    info.lpFile = OwnPath().c_str();
    std::wstring args = verb;
    info.lpParameters = args.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info) || !info.hProcess) return false;  // declined, or no rights
    WaitForSingleObject(info.hProcess, 30000);
    DWORD code = 1;
    GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    return code == 0;
}
void MakeTask() { if (Elevated(L"--admin-task-install")) RunTask(); }
void DropTask() { Elevated(L"--admin-task-remove"); }
void RunTask() {
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring line = std::wstring(L"\"") + sys + L"\\schtasks.exe\" /Run /TN \"" + kAdminTask + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
}
#endif
}  // namespace

bool AdminTaskExists() { return TaskExists(); }
void RemoveAdminTask() { DropTask(); }
// Called at startup and when the setting changes. Only acts on a real change, so the prompt comes once, when turned on.
void SyncAdminTask() {
    bool want = AdminWanted();
    if (g_adminState == (int)want) return;
    bool have = TaskExists();
    if (want && !have) MakeTask();
    else if (want && have)
#ifdef PEBBLE_TEST
        RunAdminHelper();
#else
        RunTask();
#endif
    else if (!want && have) DropTask();
    g_adminState = want;
}

#ifndef PEBBLE_TEST
// The elevated copy: register or remove the scheduled task, then exit. Runs as administrator (ShellExecute "runas").
int AdminTask(bool install) {
    wchar_t sys[MAX_PATH], user[256];
    DWORD n = 256;
    GetSystemDirectoryW(sys, MAX_PATH);
    GetUserNameW(user, &n);
    std::wstring schtasks = std::wstring(sys) + L"\\schtasks.exe", line;
    if (install)
        line = L"\"" + schtasks + L"\" /Create /F /TN \"" + kAdminTask + L"\" /RL HIGHEST /SC ONLOGON /RU \"" + user + L"\" /TR \"" + TaskCommand() + L"\"";
    else
        line = L"\"" + schtasks + L"\" /Delete /F /TN \"" + kAdminTask + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return 1;
    WaitForSingleObject(pi.hProcess, 20000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (install) RunTask();
    return code == 0 ? 0 : 1;
}
#endif
}  // namespace PebbleApp
