// A test without anybody at the screen: does this computer's kind of program get the coloring library, do its function hooks
// work, and is everything gone afterwards? Made for ARM computers, of which the project has none; runs on x64 as well.
//
//   selftest.exe [engine] [programs] [shell] [explorer]     no word: the first three
//
//   engine    the hooks for ARM64: every form of a moved instruction is followed step by step (also on x64), and on an ARM
//             computer functions of Windows are hooked in this very program
//   programs  the helper puts the library into a small program of the computer's own kind and into a 32-bit one, hooks are
//             found there and are gone after the end; on ARM an emulated x64 program is left alone
//   shell     the test build of the app starts, colors that program, closes, and the colors are gone
//   explorer  the same as "programs" with the real Explorer. Only on a throwaway machine: GITHUB_ACTIONS must be "true"
//
// Everything but "explorer" happens on a desktop that is never shown. Files are expected beside this program.
// Ends with 0: all well, 1: something failed, 2: called wrongly or a file is missing. "SKIP" lines do not count as failures.
#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "../src/host/hook_arm64.h"
#include "../src/theme/machine.h"
using std::wstring;

static int failed = 0, skipped = 0;
static wstring here, data;
static HANDLE job;
static constexpr wchar_t kDesk[] = L"PebbleSelfTest";
static void Say(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; fflush(stdout); }
static void Skip(const char* what) { printf("SKIP  %s\n", what); skipped++; fflush(stdout); }
static bool Until(std::function<bool()> f, int ms = 20000) { for (ULONGLONG t = GetTickCount64(); GetTickCount64() - t < (ULONGLONG)ms; Sleep(50)) if (f()) return true; return f(); }
static const char* Name(USHORT m) { return m == Machine::kArm64 ? "ARM64" : m == Machine::kX64 ? "x64" : m == Machine::kX86 ? "x86" : "unknown"; }

// ---------------------------------------------------------------- engine

// A processor for the few instructions Move writes, and for the ones it moves. Registers begin with known values.
struct Cpu {
    uint64_t x[32], pc;
    bool zero;
    uint64_t Load(uint64_t at, const uint32_t* code, uint64_t base, int words) const {  // the piece itself, or a made-up memory
        if (at >= base && at + 8 <= base + 4 * words) { uint64_t v; memcpy(&v, (const BYTE*)code + (at - base), 8); return v; }
        return at * 0x9E3779B97F4A7C15ull ^ 0x5bd1e995deadbeefull;
    }
    bool Step(const uint32_t* code, uint64_t base, int words, uint32_t in) {  // false: unknown
        using Arm64::Signed;
        const int d = in & 31;
        uint64_t next = pc + 4;
        if ((in & 0x1F000000) == 0x10000000) { const int64_t i = Signed(uint64_t((in >> 5) & 0x7FFFF) << 2 | ((in >> 29) & 3), 21); x[d] = in >> 31 ? (pc & ~0xFFFull) + i * 4096 : pc + i; }
        else if ((in & 0x3F000000) == 0x18000000) { const uint64_t v = Load(pc + Signed((in >> 5) & 0x7FFFF, 19) * 4, code, base, words); const int k = in >> 30; if (k != 3) x[d] = k == 1 ? v : k == 0 ? uint32_t(v) : uint64_t(int64_t(int32_t(v))); }
        else if ((in & 0xFFC00000) == 0xB9400000 || (in & 0xFFC00000) == 0xF9400000 || (in & 0xFFC00000) == 0xB9800000) {
            if ((in >> 10) & 0xFFF) return false;
            const uint64_t v = Load(x[(in >> 5) & 31], code, base, words); x[d] = in >> 30 == 3 ? v : (in >> 22 & 3) == 2 ? uint64_t(int64_t(int32_t(v))) : uint32_t(v); }
        else if ((in & 0xFC000000) == 0x14000000) next = pc + Signed(in & 0x3FFFFFF, 26) * 4;
        else if ((in & 0xFFFFFC1F) == 0xD61F0000) next = x[(in >> 5) & 31];
        else if ((in & 0xFF000010) == 0x54000000) { if ((in & 15) > 1) return false; if (zero == !(in & 1)) next = pc + Signed((in >> 5) & 0x7FFFF, 19) * 4; }
        else if ((in & 0x7E000000) == 0x34000000) { const uint64_t v = in >> 31 ? x[d] : uint32_t(x[d]); if ((v == 0) == !(in >> 24 & 1)) next = pc + Signed((in >> 5) & 0x7FFFF, 19) * 4; }
        else if ((in & 0x7E000000) == 0x36000000) { const int bit = (in >> 31) << 5 | ((in >> 19) & 31); if ((x[d] >> bit & 1) == (in >> 24 & 1)) next = pc + Signed((in >> 5) & 0x3FFF, 14) * 4; }
        else if (in == 0xD503237F) x[30] ^= 0x7F00000000000000ull;  // pacibsp: some change of x30
        else if ((in & 0xFFC00000) == 0x91000000) x[d] = x[(in >> 5) & 31] + ((in >> 10) & 0xFFF);  // add
        else return false;
        pc = next;
        return true;
    }
};
static void Moves() {
    struct { const char* what; uint32_t in; bool can; } all[] = {
        {"pacibsp", 0xD503237F, true}, {"add", 0x91004020, true}, {"adrp forward", 0x90000011, true}, {"adrp far back", 0xF0FFFFE8, true}, {"adr", 0x10000109, true}, {"adr back", 0x70FFFFE3, true},
        {"ldr x", 0x58000051, true}, {"ldr x back", 0x58FFFF91, true}, {"ldr w", 0x18000105, true}, {"ldrsw", 0x98000105, true}, {"prfm", 0xD8000105, true}, {"ldr q", 0x9C000100, false},
        {"b", 0x14000100, true}, {"b back", 0x17FFFF00, true}, {"bl", 0x94000100, false}, {"b.eq", 0x54000200, true}, {"b.ne back", 0x54FFFE01, true}, {"cbz x", 0xB4000100, true}, {"cbnz w", 0x35000100, true},
        {"cbz w back", 0x34FFFF02, true}, {"tbz", 0x36180102, true}, {"tbnz 40", 0xB7400102, true}, {"tbnz back", 0x371FFF02, true}};
    int good = 0, runs = 0;
    for (auto& a : all) for (uint64_t from : {0x7FFA12345678ull, 0x7FFA12340FFCull}) for (int64_t away : {0x7000000ll, -0x7000000ll}) for (int kind = 0; kind < 4; kind++) {
        uint32_t out[Arm64::kMoved + 2]{};
        const uint64_t to = (from & ~0xFFFull) + away + 0x50;
        const int n = Arm64::Move(a.in, from, to, out);
        runs++;
        if (!a.can) { if (n) printf("      %s: should be refused\n", a.what); else good++; continue; }
        if (!n || n > Arm64::kMoved) { printf("      %s: %d words\n", a.what, n); continue; }
        Cpu want{}, got{};
        for (int i = 0; i < 32; i++) want.x[i] = kind & 1 ? 0 : 0xFFFF0000FFFFFFFFull - i * 8;
        want.zero = kind & 2;
        got = want;
        want.pc = from; got.pc = to;
        if (!want.Step(out, to, n, a.in)) { printf("      %s: not known to the test\n", a.what); continue; }
        bool known = true;
        for (int steps = 0; known && steps < 8 && got.pc >= to && got.pc < to + 4 * n; steps++) known = got.Step(out, to, n, out[(got.pc - to) / 4]);
        got.x[16] = want.x[16];  // free
        if (known && got.pc == want.pc && !memcmp(got.x, want.x, sizeof(got.x))) good++;
        else printf("      %s: known %d, goes to %llx instead of %llx\n", a.what, known, (unsigned long long)got.pc, (unsigned long long)want.pc);
    }
    printf("      %d of %d\n", good, runs);
    Say(good == runs, "moved instructions do the same from their new place");
    uint32_t w = 0;
    Say(Arm64::Jump(0x10000000, 0x10000000 + Arm64::kReach - 4, w) && w == 0x15FFFFFF && Arm64::Jump(0x10000000, 0x10000000 - Arm64::kReach, w) && w == 0x16000000 && !Arm64::Jump(0x10000000, 0x10000000 + Arm64::kReach, w), "a jump knows how far it reaches");
}
#ifdef __aarch64__
static int g_calls = 0;
static decltype(&GetSysColor) GetSysColor_Original;
static decltype(&GetSystemMetrics) GetSystemMetrics_Original;
static decltype(&CreateFileW) CreateFileW_Original;
static decltype(&SetWindowPos) SetWindowPos_Original;
static DWORD WINAPI GetSysColor_Hook(int i) { g_calls++; return GetSysColor_Original(i) ^ 0x10101; }
static int WINAPI GetSystemMetrics_Hook(int i) { g_calls++; return GetSystemMetrics_Original(i) + 1000; }
static HANDLE WINAPI CreateFileW_Hook(LPCWSTR a, DWORD b, DWORD c, LPSECURITY_ATTRIBUTES d, DWORD e, DWORD f, HANDLE g) { g_calls++; return CreateFileW_Original(a, b, c, d, e, f, g); }
static BOOL WINAPI SetWindowPos_Hook(HWND a, HWND b, int c, int d, int e, int f, UINT g) { g_calls++; return SetWindowPos_Original(a, b, c, d, e, f, g); }
#endif
static void Exports(HMODULE m, std::function<void(const char*, BYTE*)> each) {
    auto base = (BYTE*)m;
    auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!dir.VirtualAddress) return;
    auto e = (IMAGE_EXPORT_DIRECTORY*)(base + dir.VirtualAddress);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (DWORD i = 0; i < e->NumberOfNames; i++) {
        const DWORD rva = ((DWORD*)(base + e->AddressOfFunctions))[((WORD*)(base + e->AddressOfNameOrdinals))[i]];
        if (rva >= dir.VirtualAddress && rva < dir.VirtualAddress + dir.Size) continue;  // passed on to another module
        bool code = false;
        for (int s = 0; s < nt->FileHeader.NumberOfSections; s++) if (rva >= section[s].VirtualAddress && rva < section[s].VirtualAddress + section[s].Misc.VirtualSize) code = section[s].Characteristics & IMAGE_SCN_MEM_EXECUTE;
        if (code) each((const char*)base + ((DWORD*)(base + e->AddressOfNames))[i], base + rva);
    }
}
static const wchar_t* const kModules[] = {L"user32.dll", L"gdi32.dll", L"gdi32full.dll", L"kernelbase.dll", L"uxtheme.dll", L"dwmapi.dll", L"comctl32.dll", L"win32u.dll", L"ntdll.dll", L"combase.dll"};
static void Engine() {
    puts("-- engine");
    Moves();
#ifdef __aarch64__
    int count = 0, can = 0;
    for (auto name : kModules) if (HMODULE m = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
        Exports(m, [&](const char* what, BYTE* at) { uint32_t out[Arm64::kMoved + 2]; const bool ok = !((ULONG_PTR)at & 3) && Arm64::Move(*(uint32_t*)at, (uint64_t)at, (uint64_t)at + 0x100000, out); count++; can += ok; if (!ok && count - can < 12) printf("      cannot hook %ls %s: %08x\n", name, what, *(uint32_t*)at); });
    printf("      %d of %d functions of Windows could be hooked\n", can, count);
    Say(count > 1000 && can > count * 95 / 100, "nearly all of them");
    struct { const wchar_t* module; const char* name; void* hook; void** original; } list[] = {
        {L"user32.dll", "GetSysColor", (void*)GetSysColor_Hook, (void**)&GetSysColor_Original}, {L"user32.dll", "GetSystemMetrics", (void*)GetSystemMetrics_Hook, (void**)&GetSystemMetrics_Original},
        {L"kernelbase.dll", "CreateFileW", (void*)CreateFileW_Hook, (void**)&CreateFileW_Original}, {L"user32.dll", "SetWindowPos", (void*)SetWindowPos_Hook, (void**)&SetWindowPos_Original}};
    uint32_t was[4][4], now[4];
    void* at[4];
    const DWORD color = GetSysColor(COLOR_WINDOW);
    const int wide = GetSystemMetrics(SM_CXICON);
    bool made = MH_Initialize() == MH_OK;
    for (int i = 0; i < 4; i++) { at[i] = (void*)GetProcAddress(GetModuleHandleW(list[i].module), list[i].name); memcpy(was[i], at[i], 16); const int r = MH_CreateHook(at[i], list[i].hook, list[i].original); if (r) printf("      %s: %d, begins with %08x\n", list[i].name, r, was[i][0]); made &= !r && MH_QueueEnableHook(at[i]) == MH_OK; }
    Say(made, "hooks on four functions of Windows are made");
    if (made) {
        Say(GetSysColor(COLOR_WINDOW) == color, "nothing changes before they are turned on");
        Say(MH_ApplyQueued() == MH_OK && GetSysColor(COLOR_WINDOW) == (color ^ 0x10101) && GetSystemMetrics(SM_CXICON) == wide + 1000, "they run, and the originals answer behind them");
        wchar_t me[MAX_PATH]; GetModuleFileNameW(nullptr, me, MAX_PATH);
        HANDLE f = CreateFileW(me, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); HWND w = CreateWindowExW(0, L"Static", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr); RECT r{};
        SetWindowPos(w, nullptr, 5, 6, 70, 80, SWP_NOACTIVATE | SWP_NOZORDER); GetWindowRect(w, &r);
        Say(f != INVALID_HANDLE_VALUE && r.right - r.left == 70 && g_calls >= 4, "also with many arguments"); CloseHandle(f); DestroyWindow(w);
        std::vector<HANDLE> busy; static std::atomic<bool> stop{false}; static std::atomic<int> wrong{0};
        for (int i = 0; i < 4; i++) busy.push_back(CreateThread(nullptr, 0, [](LPVOID c) WINAPI -> DWORD { const DWORD a = DWORD((ULONG_PTR)c); while (!stop) { const DWORD v = GetSysColor(COLOR_WINDOW); if (v != a && v != (a ^ 0x10101)) wrong++; } return 0; }, (LPVOID)(ULONG_PTR)color, 0, nullptr));
        for (int i = 0; i < 2000; i++) { MH_DisableHook(MH_ALL_HOOKS); MH_QueueEnableHook(MH_ALL_HOOKS); MH_ApplyQueued(); }
        stop = true; WaitForMultipleObjects(DWORD(busy.size()), busy.data(), TRUE, 5000);
        Say(!wrong, "on and off 2000 times while four threads call");
    }
    MH_Uninitialize();
    bool same = true;
    for (int i = 0; i < 4; i++) { memcpy(now, at[i], 16); same &= !memcmp(now, was[i], 16); }
    Say(same && GetSysColor(COLOR_WINDOW) == color, "taken out again: the functions are as they were");
#else
    Skip("hooking in this program: only in the ARM64 build of this test");
#endif
}

// ---------------------------------------------------------------- programs

static HANDLE Start(const wstring& file, const wstring& args, DWORD* pid = nullptr, bool hidden = true, bool inherit = false) {
    wstring line = L"\"" + file + L"\" " + args, desk = kDesk;
    STARTUPINFOW si{sizeof(si)};
    if (hidden) si.lpDesktop = desk.data();
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, inherit, CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { printf("      %ls does not start: %lu\n", file.c_str(), GetLastError()); return nullptr; }
    AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    if (pid) *pid = pi.dwProcessId;
    return pi.hProcess;
}
static bool Alive(HANDLE p) { return p && WaitForSingleObject(p, 0) == WAIT_TIMEOUT; }
static wstring Library(DWORD pid) {  // the name of a library of ours in that program
    wstring found;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (s == INVALID_HANDLE_VALUE) return found;
    MODULEENTRY32W m{sizeof(m)};
    for (BOOL ok = Module32FirstW(s, &m); ok; ok = Module32NextW(s, &m)) if (!_wcsnicmp(m.szModule, L"PebbleShell", 11) && wcsstr(m.szModule, L"Host")) found = m.szModule;
    CloseHandle(s);
    return found;
}
// System libraries stand at the same place in every program of a kind until Windows starts again. So functions whose beginning
// differs from the one in this program have a hook there. Other programs (Windhawk) may have hooks as well: only what came since
// `before` counts.
using Hooks = std::map<std::string, uint32_t>;
static Hooks Hooked(HANDLE p) {
    Hooks all;
    for (auto name : kModules) if (HMODULE m = GetModuleHandleW(name)) Exports(m, [&](const char* what, BYTE* at) { BYTE b[4]; SIZE_T got; if (ReadProcessMemory(p, at, b, 4, &got) && got == 4 && memcmp(b, at, 4)) memcpy(&all[what], b, 4); });
    return all;
}
static int New(const Hooks& now, const Hooks& before, std::string* first = nullptr) { int n = 0; for (auto& [name, code] : now) if (auto i = before.find(name); i == before.end() || i->second != code) if (!n++ && first) *first = name; return n; }
static HWND DialogOf(DWORD pid) { HWND h = nullptr; DWORD q; while ((h = FindWindowExW(nullptr, h, (LPCWSTR)(ULONG_PTR)32770, nullptr))) if (GetWindowThreadProcessId(h, &q) && q == pid) return h; return nullptr; }
static wstring OwnHost() { return Machine::kOwn == Machine::kArm64 ? L"PebbleShellTestHostArm64.dll" : L"PebbleShellTestHost64.dll"; }
static wstring OwnHelper() { return Machine::kOwn == Machine::kArm64 ? L"PebbleShellTestHelperArm64.exe" : L"PebbleShellTestHelper64.exe"; }
struct Helper {
    HANDLE process, stop, shell;
    Helper(const wstring& exe, const wstring& library, bool hidden) {  // as src/app/theme_host.cpp starts it; this program stands in for the shell
        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        stop = CreateEventW(&inherit, TRUE, FALSE, nullptr);
        DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &shell, SYNCHRONIZE, TRUE, 0);
        process = Start(here + exe, std::to_wstring((ULONG_PTR)shell) + L"," + std::to_wstring((ULONG_PTR)stop) + L" \"" + here + library + L"\" \"" + data + L"\"", nullptr, hidden, true);
    }
    bool End() { SetEvent(stop); const bool ok = process && WaitForSingleObject(process, 25000) == WAIT_OBJECT_0; for (HANDLE h : {process, stop, shell}) if (h) CloseHandle(h); return ok; }
};
// What a program needs to color itself: the shell's message window with its colors, see PublishCardStyle in the mod.
struct Colors {
    HWND h;
    Colors() { WNDCLASSW c{}; c.lpfnWndProc = DefWindowProcW; c.lpszClassName = L"PebbleShellMsg"; RegisterClassW(&c); h = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr); }
    void Publish() {
        const struct { const wchar_t* name; unsigned value; } all[] = {{L"WP.Card", 0x211e28}, {L"WP.Hover", 0x2c2833}, {L"WP.Text", 0xe7e0ec}, {L"WP.Body", 0xcac4cf}, {L"WP.Accent", 0xd3bbff}, {L"WP.Classic", 15}, {L"WP.MenuMotion", 1}, {L"WP.View", 0x17131c}};
        for (auto& a : all) SetPropW(h, a.name, (HANDLE)(UINT_PTR)(a.value + 1));
        PostMessageW(HWND_BROADCAST, RegisterWindowMessageW(L"PebbleShell.Classic.Refresh"), 0, 0);
    }
    ~Colors() { for (auto n : {L"WP.Card", L"WP.Hover", L"WP.Text", L"WP.Body", L"WP.Accent", L"WP.Classic", L"WP.MenuMotion", L"WP.View"}) RemovePropW(h, n); DestroyWindow(h); }
};
static void Tell(DWORD pid) {  // why it may have no colors
    const HWND h = DialogOf(pid); int n = 0; for (HWND c = nullptr; (c = FindWindowExW(h, c, nullptr, nullptr));) n++; RECT r{}; GetWindowRect(h, &r);
    printf("      its window: visible %d, %d controls, %ld x %ld, library %ls\n", IsWindowVisible(h), n, r.right - r.left, r.bottom - r.top, Library(pid).c_str());
}
static bool Colored(DWORD pid) { const HWND h = DialogOf(pid); return h && GetPropW(h, L"PebbleClassic"); }
// Dialogs that are open when the library comes. late: the colors come after it. slow: the dialog has no controls yet.
static void Coloring(bool late, bool slow = false) {
    DWORD pid = 0;
    Colors colors;
    if (!late) colors.Publish();
    HANDLE a = Start(here + L"sample.exe", slow ? L"slow" : L"", &pid);
    Until([&] { return DialogOf(pid) != nullptr; });
    Helper h(OwnHelper(), OwnHost(), true);
    Until([&] { return !Library(pid).empty(); });
    if (slow) printf("      the library came while the dialog had %s controls\n", GetWindow(DialogOf(pid), GW_CHILD) ? "its" : "no");
    if (late) { Sleep(1500); if (Colored(pid)) puts("      colored before there were colors"); colors.Publish(); }
    const ULONGLONG at = GetTickCount64(); const bool ok = Until([&] { return Colored(pid); }, 10000); printf("      after %llu ms\n", GetTickCount64() - at);
    if (!ok) Tell(pid);
    Say(ok, slow ? "a dialog that was still being built when the library came is colored" : late ? "an open dialog is colored when the shell's colors come after the library" : "an open dialog is colored when the library comes");
    h.End(); Say(Until([&] { return !Colored(pid) && Library(pid).empty(); }) && Alive(a), "  and has its own colors afterwards"); TerminateProcess(a, 0); CloseHandle(a);
}
static void Programs() {
    puts("-- programs");
    const bool arm = Machine::Arm();
    DWORD own = 0, x86 = 0, x64 = 0;
    HANDLE a = Start(here + L"sample.exe", L"", &own), b = Start(here + L"sample32.exe", L"", &x86), c = arm ? Start(here + L"samplex64.exe", L"", &x64) : nullptr;
    Say(Until([&] { return DialogOf(own) && DialogOf(x86) && (!arm || DialogOf(x64)); }), "the sample programs run");
    printf("      Windows says: own %s, 32-bit %s", Name(Machine::OfProgram(a)), Name(Machine::OfProgram(b))); if (arm) printf(", emulated %s", Name(Machine::OfProgram(c))); puts("");
    Say(Machine::OfProgram(a) == Machine::kOwn && Machine::OfProgram(b) == Machine::kX86 && (!arm || Machine::OfProgram(c) == Machine::kX64), "every program is taken for what it is");
    Sleep(1500); const Hooks before = Hooked(a); Say(Library(own).empty(), "nothing of ours is in them yet"); if (!before.empty()) printf("      hooks of somebody else: %d\n", (int)before.size());
    Helper h(OwnHelper(), OwnHost(), true), h32(L"PebbleShellTestHelper32.exe", L"PebbleShellTestHost32.dll", true);
    Say(Until([&] { return !_wcsicmp(Library(own).c_str(), OwnHost().c_str()); }), "the library of the computer's own kind is loaded");
    std::string first; int n = 0; Until([&] { return (n = New(Hooked(a), before, &first)) > 0; }); printf("      %d functions hooked, the first: %s\n", n, first.c_str()); Say(n > 0, "its hooks are in place");
    Say(Until([&] { return !_wcsicmp(Library(x86).c_str(), L"PebbleShellTestHost32.dll"); }), "the 32-bit program has the 32-bit one");
    Sleep(3000);
    if (arm) Say(Alive(c) && Library(x64).empty(), "the emulated x64 program is left alone");
    RedrawWindow(DialogOf(own), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN); Sleep(500);
    DWORD_PTR r; Say(Alive(a) && Alive(b) && SendMessageTimeoutW(DialogOf(own), WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 5000, &r), "all of them go on and answer");
    Say(h.End() & h32.End(), "the helpers end when asked");
    Say(Until([&] { return Library(own).empty() && Library(x86).empty(); }), "the libraries leave the programs"); Say(Hooked(a) == before, "and every function is as it was"); Sleep(1500);
    Say(Alive(a) && Alive(b) && SendMessageTimeoutW(DialogOf(own), WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 5000, &r), "the programs go on");
    for (HANDLE p : {a, b, c}) if (p) { TerminateProcess(p, 0); CloseHandle(p); }
    Coloring(false); Coloring(true); Coloring(false, true);
}
static void Explorer() {
    puts("-- explorer");
    wchar_t ci[16]{};
    if (!GetEnvironmentVariableW(L"GITHUB_ACTIONS", ci, 16) || wcscmp(ci, L"true")) { Skip("only on a throwaway machine"); return; }
    HWND bar = FindWindowW(L"Shell_TrayWnd", nullptr);
    DWORD pid = 0;
    if (bar) GetWindowThreadProcessId(bar, &pid);
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ | SYNCHRONIZE, FALSE, pid) : nullptr;
    if (!p) { Skip("no Explorer with a taskbar runs in this session"); return; }
    printf("      Explorer is %s\n", Name(Machine::OfProgram(p)));
    Say(Machine::OfProgram(p) == Machine::kOwn, "Explorer is of the computer's own kind");
    const Hooks before = Hooked(p);
    Helper h(OwnHelper(), OwnHost(), false);
    Say(Until([&] { return !_wcsicmp(Library(pid).c_str(), OwnHost().c_str()); }), "the library is loaded into Explorer"); std::string first; int n = 0; Until([&] { return (n = New(Hooked(p), before, &first)) > 0; }); printf("      %d functions hooked, the first: %s\n", n, first.c_str()); Say(n > 0, "its hooks are in place");
    Sleep(10000); DWORD_PTR r; Say(Alive(p) && SendMessageTimeoutW(bar, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 5000, &r), "Explorer goes on and answers");
    Say(h.End(), "the helper ends"); Say(Until([&] { return Library(pid).empty(); }), "the library leaves Explorer"); Say(Hooked(p) == before, "every function is as it was"); Sleep(3000);
    Say(Alive(p) && SendMessageTimeoutW(bar, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 5000, &r), "Explorer goes on"); CloseHandle(p);
}

// ---------------------------------------------------------------- shell

static void Shell() {
    puts("-- shell");
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    if (!session) { Skip("this is a service session without a desktop; the app does not run there"); return; }
    const wstring exe = here + L"PebbleShellTest.exe";
    DWORD first = 0; HANDLE e = Start(here + L"sample.exe", L"", &first); Until([&] { return DialogOf(first) != nullptr; });  // open before the app
    if (FILE* f = _wfopen((data + L"\\advanced.ini").c_str(), L"wb")) { fputs("sound.mode = off\r\nshowAiUsage = false\r\nskipAgy = true\r\nshowClipboard = false\r\ndeviceBatteries = false\r\n", f); fclose(f); }
    Start(here + L"selftest.exe", L"--tray");
    DWORD own = 0;
    HANDLE a = nullptr, p = Start(exe, L"");
    HWND msg = nullptr;
    const bool up = Until([&] { return (msg = FindWindowW(L"PebbleShellMsg", nullptr)) != nullptr || !Alive(p); }, 40000) && msg;
    DWORD code = 0; if (p) GetExitCodeProcess(p, &code);
    if (p) printf("      the app is %s, exit code %ld\n", Name(Machine::OfProgram(p)), (long)code);
    Say(up, "the app starts");
    if (up) {
        Until([&] { DWORD_PTR n = 0; SendMessageTimeoutW(msg, WM_APP + 390, 102, 0, SMTO_ABORTIFHUNG, 5000, &n); return LOWORD(n) > 0; }); DWORD_PTR n = 0; SendMessageTimeoutW(msg, WM_APP + 390, 102, 0, SMTO_ABORTIFHUNG, 5000, &n); printf("      %d surfaces shown\n", LOWORD(n)); Say(LOWORD(n) > 0, "its bar is there"); printf("      its colors are %s\n", GetPropW(msg, L"WP.View") ? "published" : "not there yet"); Say(Until([&] { return Colored(first); }, 30000), "a window that was open before the app is colored"); Sleep(2500); a = Start(here + L"sample.exe", L"", &own);
        Say(Until([&] { return !_wcsicmp(Library(own).c_str(), OwnHost().c_str()); }, 30000), "it reaches a program of the computer's own kind"); const bool painted = Until([&] { return Colored(own); }, 15000); if (!painted) Tell(own); Say(painted, "and colors its window"); printf("      switches for older windows: %d\n", int((INT_PTR)GetPropW(msg, L"WP.Classic")) - 1);
        Start(exe, L"--exit"); Say(WaitForSingleObject(p, 30000) == WAIT_OBJECT_0, "it closes when asked"); GetExitCodeProcess(p, &code); Say(code == 0, "a clean end");
        Say(Until([&] { return !GetPropW(DialogOf(own), L"PebbleClassic") && Library(own).empty(); }), "the program has its own colors again"); Say(Alive(a), "and goes on");
    }
    if (FILE* f = _wfopen((data + L"\\crash.txt").c_str(), L"rb")) { char b[2000]; size_t n = fread(b, 1, sizeof(b), f); fclose(f); printf("      crash.txt:\n%.*s\n", (int)n, b); Say(false, "no crash was written down"); }
    for (HANDLE q : {a, p, e}) if (q) { TerminateProcess(q, 0); CloseHandle(q); }
}
static LRESULT CALLBACK TrayProc(HWND h, UINT m, WPARAM w, LPARAM l) { return m == WM_COPYDATA ? TRUE : DefWindowProcW(h, m, w, l); }
int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc == 2 && !wcscmp(argv[1], L"--tray")) {  // stands in for the taskbar, which the hidden desktop does not have
        WNDCLASSW c{}; c.lpfnWndProc = TrayProc; c.lpszClassName = L"Shell_TrayWnd"; RegisterClassW(&c); const int h = GetSystemMetrics(SM_CYSCREEN);
        CreateWindowExW(WS_EX_TOOLWINDOW, L"Shell_TrayWnd", L"", WS_POPUP | WS_VISIBLE, 0, h - 48, GetSystemMetrics(SM_CXSCREEN), 48, nullptr, nullptr, nullptr, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0;
    }
    bool want[4]{}; const wchar_t* const names[4] = {L"engine", L"programs", L"shell", L"explorer"};
    for (int i = 1; i < argc; i++) { bool known = false; for (int k = 0; k < 4; k++) if (!wcscmp(argv[i], names[k])) known = want[k] = true; if (!known) { printf("unknown: %ls\n", argv[i]); return 2; } }
    if (argc == 1) want[0] = want[1] = want[2] = true;
    wchar_t me[MAX_PATH * 2]; GetModuleFileNameW(nullptr, me, MAX_PATH * 2); here = me; here.resize(here.rfind(L'\\') + 1);
    USHORT native = Machine::OfComputer(); printf("computer %s, this test %s\n", Name(native), Name(Machine::kOwn));
    if (native != Machine::kOwn) { puts("this test must be of the computer's own kind"); return 2; }
    std::vector<wstring> files = {L"sample.exe", L"sample32.exe", OwnHost(), OwnHelper(), L"PebbleShellTestHost32.dll", L"PebbleShellTestHelper32.exe", L"PebbleShellTest.exe"}; if (Machine::Arm()) files.push_back(L"samplex64.exe");
    if (want[1] || want[2] || want[3]) for (auto& f : files) if (GetFileAttributesW((here + f).c_str()) == INVALID_FILE_ATTRIBUTES) { printf("missing: %ls\n", f.c_str()); return 2; }
    data = here + L"selftest-data"; CreateDirectoryW(data.c_str(), nullptr); for (auto f : {L"\\state.dat", L"\\state.bak", L"\\crash.txt"}) DeleteFileW((data + f).c_str());
    SetEnvironmentVariableW(L"PEBBLE_TEST_DIR", data.c_str()); SetEnvironmentVariableW(L"PEBBLE_DESK", kDesk);
    job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{}; lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_JOB_MEMORY; lim.JobMemoryLimit = SIZE_T(1400) << 20; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &lim, sizeof(lim));
    if (want[3]) Explorer();  // on the desktop this was started on
    HDESK d = CreateDesktopW(kDesk, nullptr, nullptr, 0, GENERIC_ALL, nullptr); if (!d || !SetThreadDesktop(d)) { puts("no desktop can be made here"); return 1; }
    for (auto name : kModules) LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (want[0]) Engine();
    if (want[1]) Programs();
    if (want[2]) Shell();
    printf("%s: %d failed, %d skipped\n", failed ? "FAILED" : "PASSED", failed, skipped);
    return failed ? 1 : 0;
}
