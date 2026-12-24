// Crashes: the note about them, the guard process, and putting everything back. Part of app.cpp.

namespace PebbleApp {
namespace {
LONG WINAPI Crashed(EXCEPTION_POINTERS* e) {
    // Only what is needed to find the fault: when, the exception, and the place in a module. No paths, no memory.
    static std::atomic<bool> once{};
    if (once.exchange(true)) Sleep(INFINITE);
    HMODULE module = nullptr;
    wchar_t path[MAX_PATH] = L"?", file[MAX_PATH + 40];
    void* at = e->ExceptionRecord->ExceptionAddress;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (PCWSTR)at, &module))
        GetModuleFileNameW(module, path, MAX_PATH);
    PCWSTR leaf = wcsrchr(path, L'\\');
    leaf = leaf ? leaf + 1 : path;
    static wchar_t folder[MAX_PATH];
    wcsncpy_s(folder, DataFolder().c_str(), _TRUNCATE);
    swprintf_s(file, L"%ls\\crash.txt", folder);
    HANDLE f = CreateFileW(file, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char line[300];
        DWORD put;
        int n = snprintf(line, sizeof(line), "%04d-%02d-%02d %02d:%02d  %08lx  %ls +%llx\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                         e->ExceptionRecord->ExceptionCode, leaf, (unsigned long long)((BYTE*)at - (BYTE*)module));
        LARGE_INTEGER size{};
        if (GetFileSizeEx(f, &size) && size.QuadPart < 65536) {
            WriteFile(f, line, n, &put, nullptr);
#ifdef _WIN64
            // The calls that led there, as places in modules.
            CONTEXT c = *e->ContextRecord;
            for (int i = 0; i < 16 && c.Rip; i++) {
                DWORD64 base = 0;
                HMODULE m = nullptr;
                GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (PCWSTR)c.Rip, &m);
                if (!m || !GetModuleFileNameW(m, path, MAX_PATH)) break;
                leaf = wcsrchr(path, L'\\');
                n = snprintf(line, sizeof(line), "    %ls +%llx\r\n", leaf ? leaf + 1 : path, (unsigned long long)(c.Rip - (DWORD64)m));
                WriteFile(f, line, n, &put, nullptr);
                auto fn = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
                if (!fn) { c.Rip = *(DWORD64*)c.Rsp; c.Rsp += 8; continue; }
                void* data;
                DWORD64 frame;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, fn, &c, &data, &frame, nullptr);
            }
#endif
        }
        CloseHandle(f);
    }
    // End at once: the guard waits for that to bring the windows back.
    TerminateProcess(GetCurrentProcess(), e->ExceptionRecord->ExceptionCode);
    return EXCEPTION_EXECUTE_HANDLER;
}

// Everything a run that did not end by itself can have left behind.
BOOL CALLBACK PlainFrame(HWND h, LPARAM) {
    if (!IsWindowVisible(h) || !WPTiling::OpensAsWindow(h)) return TRUE;
    WPTiling::SetTransitions(h, true);
    COLORREF normal = WPTiling::kColorDefault;
    DwmSetWindowAttribute(h, WPTiling::kBorderAttr, &normal, sizeof(normal));
    return TRUE;
}
void RecoverAll() {
    EnumWindows(WPTiling::RecoverWindow, 0);  // hidden workspaces, the taskbar
    PebbleGlass::Recover();
    RestoreInterruptedGamma();
    RecoverWorkAreas();
    RecoverQuietFocus();  // Windows' own focus under the pointer, on for a moment while the shell's is used
    // The colors of Terminal, PowerShell and cmd, if they were on. The next start puts them on again.
    if (!Storage().Text(L"terminal.console").empty()) PebbleTerminal::Restore(false);
    // Windows' own three- and four-finger swipes. A thread of its own does it and also tells Explorer, which keeps them in
    // memory; the end waits for it and calls that off if Explorer does not answer.
    windowsSwipes.Sync(false, false);
    windowsSwipes.End();
    MuteSystemSounds(false);
    SwitchQuiet(false);
    {
        QuietApps quiet;
        quiet.Load();
        if (quiet.Owes()) quiet.Pass(false, {});
        quiet.Close();
    }
    EnumWindows(PlainFrame, 0);
}

// A second, small copy of this program. It sleeps until the shell's process ends; if that was not a normal end it puts
// everything back, as the mod's part in Explorer does it for the mod.
int Guard(HANDLE shell) {
    SetProcessWorkingSetSize(GetCurrentProcess(), SIZE_T(-1), SIZE_T(-1));
    WaitForSingleObject(shell, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(shell, &code);
    if (code == 0) return 0;
    HANDLE owner = CreateMutexW(nullptr, FALSE, kOwner);
    DWORD got = owner ? WaitForSingleObject(owner, 0) : WAIT_FAILED;
    if (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) return 0;  // already started again: that copy recovers by itself
    if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        RecoverAll();
        PebbleWall::PutBackNow();  // not in RecoverAll: a shell that starts again goes on with its wallpaper
        Storage().SetText(kRunning, L"");
        CoUninitialize();
    }
    ReleaseMutex(owner);
    return 0;
}
void StartGuard() {
    HANDLE self = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &self, SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, TRUE, 0)) return;
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<BYTE> room(size);
    auto list = (LPPROC_THREAD_ATTRIBUTE_LIST)room.data();
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_FORCEOFFFEEDBACK;
    PROCESS_INFORMATION pi{};
    std::wstring line = L"\"" + OwnPath() + L"\" --guard " + std::to_wstring((unsigned long long)(ULONG_PTR)self);
    if (InitializeProcThreadAttributeList(list, 1, 0, &size)) {
        // Only this one handle is inherited.
        if (UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &self, sizeof(self), nullptr, nullptr)) {
            si.lpAttributeList = list;
            if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr, &si.StartupInfo, &pi)) {
                CloseHandle(pi.hProcess);
                CloseHandle(pi.hThread);
            }
        }
        DeleteProcThreadAttributeList(list);
    }
    CloseHandle(self);
}
}  // namespace

std::wstring CrashNotes() {
    std::string s;
    if (!ReadAll(DataFolder() + L"\\crash.txt", s)) return L"";
    if (s.size() > 1500) s = s.substr(s.find('\n', s.size() - 1500) + 1);
    std::wstring out;
    for (size_t a = 0, b; a < s.size(); a = b + 1) {
        b = std::min(s.find('\n', a), s.size());
        auto line = Trim(Wide(std::string_view(s).substr(a, b - a)));
        if (!line.empty()) out += L"  " + line + L"\n";
    }
    return out;
}
}  // namespace PebbleApp
