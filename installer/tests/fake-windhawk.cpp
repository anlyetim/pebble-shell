// Stand-in for "windhawk.exe -restart -tray-only" (Windhawk 2: "-restart-bg") in restart-tests.ps1. Never touches the real Windhawk.
// Its folder holds mode.txt (what to do) and service.txt ("running <pid> [ready-at tick]"), which the
// installer reads in trial mode with --test-windhawk. Every call adds a line to calls.txt.
//   ok            the service gets a new process id, exit 0
//   hang-once     the first call waits forever (service untouched), later calls are ok
//   hang          every call waits forever, service untouched
//   hang-stopped  stops the service, then waits forever (as 1.7.3 does while its window is open)
//   error         exit 5, service untouched
//   late          exit 0 at once, the service runs only 4 s later
#include <windows.h>
#include <string>

static std::wstring Here(const wchar_t* name) {
    wchar_t b[MAX_PATH];
    GetModuleFileNameW(nullptr, b, MAX_PATH);
    std::wstring p = b;
    return p.substr(0, p.rfind(L'\\') + 1) + name;
}
static std::string Read(const wchar_t* name) {
    std::string s;
    HANDLE f = CreateFileW(Here(name).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return s;
    char b[256];
    DWORD n = 0;
    if (ReadFile(f, b, sizeof b, &n, nullptr)) s.assign(b, n);
    CloseHandle(f);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}
static void Write(const wchar_t* name, const std::string& s, bool append = false) {
    HANDLE f = CreateFileW(Here(name).c_str(), append ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           append ? OPEN_ALWAYS : CREATE_ALWAYS, 0, nullptr);
    DWORD n;
    WriteFile(f, s.data(), (DWORD)s.size(), &n, nullptr);
    CloseHandle(f);
}
static void NewService(ULONGLONG readyAt = 0) {
    unsigned long pid = strtoul(Read(L"service.txt").c_str() + 8, nullptr, 10);  // after "running "
    Write(L"service.txt", "running " + std::to_string(pid + 1) + (readyAt ? " " + std::to_string(readyAt) : ""));
}

int wmain(int argc, wchar_t** argv) {
    // Windhawk 1.x: -restart -tray-only. Windhawk 2: -restart-bg.
    bool v1 = argc == 3 && std::wstring(argv[1]) == L"-restart" && std::wstring(argv[2]) == L"-tray-only";
    bool v2 = argc == 2 && std::wstring(argv[1]) == L"-restart-bg";
    if (!v1 && !v2) return 9;
    Write(L"args.txt", v1 ? "-restart -tray-only" : "-restart-bg");
    std::string mode = Read(L"mode.txt");
    Write(L"calls.txt", mode + "\n", true);
    if (mode == "hang-once") {
        if (GetFileAttributesW(Here(L"hung").c_str()) == INVALID_FILE_ATTRIBUTES) {
            Write(L"hung", "1");
            Sleep(INFINITE);
        }
        mode = "ok";
    }
    if (mode == "hang") Sleep(INFINITE);
    if (mode == "hang-stopped") { Write(L"service.txt", "stopped 0"); Sleep(INFINITE); }
    if (mode == "error") return 5;
    if (mode == "late") { NewService(GetTickCount64() + 4000); return 0; }
    NewService();
    return 0;
}
