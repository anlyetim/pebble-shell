// Dressing other programs. Part of app.cpp.
//
// The shell is one kind of program; another can only be reached by code of its own. So two small helper programs do the
// loading, one 64-bit (ARM64 on an ARM computer, where Explorer is such a program) and one 32-bit; each puts the matching library (the theming half of this same mod) into the programs the
// mod's header names, and only those. The helpers watch this shell's process: when it ends, however it ends, they end,
// and the libraries in the dressed programs take their colors back and unload. This shell never loads code into another
// program itself, so a fault there cannot reach it.

#include "../theme/machine.h"

namespace PebbleApp {
namespace {
// The ending of the files for this computer's own programs. Emulated x64 programs on ARM are left alone.
const wchar_t* Native() { return Machine::Arm() ? L"Arm64" : L"64"; }
struct Helper { HANDLE process = nullptr; };
Helper g_helpers[2];  // 64-bit, 32-bit
bool g_theming = false;
HANDLE g_helpersEnd = nullptr;  // set when the shell closes: they must not wait for its process, which waits for them

std::wstring Beside(const std::wstring& leaf) { auto p = OwnPath(); return p.substr(0, p.rfind(L'\\') + 1) + leaf; }

void StartTheming() {
    if (g_theming || g_ended) return;
    g_theming = true;
    auto data = DataFolder();
    CreateDirectoryW(data.c_str(), nullptr);
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    if (!g_helpersEnd) g_helpersEnd = CreateEventW(&inherit, TRUE, FALSE, nullptr);
    const std::wstring helpers[2] = {std::wstring(L"PebbleShell" APP_SUFFIX L"Helper") + Native() + L".exe", L"PebbleShell" APP_SUFFIX L"Helper32.exe"};
    const std::wstring libraries[2] = {std::wstring(L"PebbleShell" APP_SUFFIX L"Host") + Native() + L".dll", L"PebbleShell" APP_SUFFIX L"Host32.dll"};
    for (int i = 0; i < 2; i++) {
        auto helper = Beside(helpers[i]), library = Beside(libraries[i]);
        if (helpers[i].empty() || GetFileAttributesW(helper.c_str()) == INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(library.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
        HANDLE self = nullptr;  // the helper inherits this and ends when it is signalled
        if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &self, SYNCHRONIZE, TRUE, 0)) continue;
        std::wstring line = L"\"" + helper + L"\" " + std::to_wstring((unsigned long long)(ULONG_PTR)self) + L"," + std::to_wstring((unsigned long long)(ULONG_PTR)g_helpersEnd) + L" \"" + library + L"\" \"" + data + L"\"";
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_FORCEOFFFEEDBACK;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(helper.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_DEFAULT_ERROR_MODE, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            g_helpers[i].process = pi.hProcess;
        }
        CloseHandle(self);
    }
}
void StopTheming() {
    // The helpers end, which undresses the programs. Give them a moment, then make sure they are gone.
    if (g_helpersEnd) SetEvent(g_helpersEnd);
    for (auto& h : g_helpers)
        if (h.process) {
            if (WaitForSingleObject(h.process, 4000) == WAIT_TIMEOUT) TerminateProcess(h.process, 1);
            CloseHandle(h.process);
            h.process = nullptr;
        }
    g_theming = false;
}
}  // namespace
}  // namespace PebbleApp
