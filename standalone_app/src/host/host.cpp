// The library that dresses other programs: the half of the mod that runs in them, with an engine of its own in place of
// Windhawk's. Compiled in one piece with the mod's source, after it. Function hooks are made by MinHook (BSD license),
// in ARM64 programs by hook_arm64.h.
//
// A loader (src/theme/loader.h) puts it into a program and calls PebbleStart. It leaves when the loader's process ends,
// however that happens: the hooks and window procedures are taken back and the module is unloaded.

#ifdef __aarch64__
#include "hook_arm64.h"
#else
#include "MinHook.h"
#endif
#include "../theme/shared.h"

namespace PebbleApp {
const Default kDefaults[] = {
#include "defaults.inc"
};
const size_t kDefaultCount = std::size(kDefaults);
}

BOOL Wh_SetFunctionHook(void* target, void* detour, void** original) {
    void* unused;
    return target && MH_CreateHook(target, detour, original ? original : &unused) == MH_OK && MH_QueueEnableHook(target) == MH_OK;
}
BOOL Wh_ApplyHookOperations() { return MH_ApplyQueued() == MH_OK; }

bool WindhawkUtils::HookSymbols(HMODULE module, const SYMBOL_HOOK* hooks, size_t count) {
    std::string file;
    auto id = SymbolId((const BYTE*)module, true);
    if (id.empty() || !PebbleApp::ReadAll(PebbleApp::DataFolder() + L"\\symbols.txt", file)) return false;
    auto size = ((IMAGE_NT_HEADERS*)((BYTE*)module + ((IMAGE_DOS_HEADER*)module)->e_lfanew))->OptionalHeader.SizeOfImage;
    bool all = true;
    for (size_t i = 0; i < count; i++) {
        unsigned long rva = 0;
        for (auto& name : hooks[i].names) {  // line: id <TAB> offset <TAB> name
            for (size_t a = 0, b; a < file.size() && !rva; a = b + 1) {
                b = std::min(file.find('\n', a), file.size());
                std::string_view line(file.data() + a, b - a);
                size_t t = line.find('\t'), u = t == line.npos ? t : line.find('\t', t + 1);
                if (u != line.npos && line.substr(0, t) == id && line.substr(u + 1) == PebbleApp::Utf8(name)) rva = strtoul(line.data() + t + 1, nullptr, 16);
            }
            if (rva) break;
        }
        if (!rva || rva >= size || !Wh_SetFunctionHook((BYTE*)module + rva, hooks[i].detour, hooks[i].original)) all = false;
    }
    return all;
}

namespace {
HANDLE g_loader = nullptr;
std::atomic<bool> g_hostRuns{false};

// The mod looks at the windows that are open once, when it begins here. That misses a dialog if the shell has no colors yet (it
// starts at the same time), or if the program was still putting the dialog together. Dialogs do not hear the shell's message
// about new colors either. So the library looks again: when the colors come, and a few times soon after the beginning.
bool HasColors() {
    HWND shell = FindWindowW(L"PebbleShellMsg", nullptr);
    return shell && GetPropW(shell, L"WP.View");
}
bool PlainDialog() {  // one of this program is open and has no colors. It may be meant to stay so
    bool found = false;
    EnumWindows([](HWND h, LPARAM p) CALLBACK -> BOOL {
        DWORD pid = 0;
        wchar_t name[16]{};
        if (GetWindowThreadProcessId(h, &pid) && pid == GetCurrentProcessId() && IsWindowVisible(h) && GetClassNameW(h, name, 16) &&
            !wcscmp(name, L"#32770") && !GetPropW(h, L"PebbleClassic")) *(bool*)p = true;
        return !*(bool*)p;
    }, (LPARAM)&found);
    return found;
}
void WaitForEnd(bool colors) {  // colors: they were there at the beginning
    const ULONGLONG start = GetTickCount64();
    ULONGLONG from = start;
    constexpr ULONGLONG looks[] = {200, 600, 1500, 3000, 6000};
    for (size_t i = 0; PebbleClassic::on && i < std::size(looks);) {
        if (WaitForSingleObject(g_loader, !colors && GetTickCount64() - start > 60000 ? 2000 : 100) != WAIT_TIMEOUT) return;
        if (!colors) {
            if (!HasColors()) continue;
            colors = true;
            from = GetTickCount64();
            PebbleClassic::SettingsChanged();
        } else if (GetTickCount64() - from >= looks[i]) {
            i++;
            if (PlainDialog()) PebbleClassic::SettingsChanged();
        }
    }
    WaitForSingleObject(g_loader, INFINITE);
}

DWORD WINAPI HostThread(LPVOID) {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (PCWSTR)&g_loader, &self);
    // An earlier copy may still be leaving. Two sets of hooks on the same functions must not overlap.
    wchar_t name[64];
    swprintf_s(name, L"Local\\PebbleShellHost.%lu", GetCurrentProcessId());
    HANDLE turn = CreateMutexW(nullptr, FALSE, name);
    DWORD got = turn ? WaitForSingleObject(turn, 20000) : WAIT_OBJECT_0;
    if ((got == WAIT_OBJECT_0 || got == WAIT_ABANDONED) && WaitForSingleObject(g_loader, 0) == WAIT_TIMEOUT && MH_Initialize() == MH_OK) {
        if (Wh_ModInit()) {
            Wh_ApplyHookOperations();
            const bool colors = HasColors();
            Wh_ModAfterInit();
            WaitForEnd(colors);
            Wh_ModBeforeUninit();
            MH_DisableHook(MH_ALL_HOOKS);
            Sleep(100);  // calls that were just entering one of them
            Wh_ModUninit();
        }
        MH_Uninitialize();
    }
    CloseHandle(g_loader);
    if (turn) { ReleaseMutex(turn); CloseHandle(turn); }
    FreeLibraryAndExitThread(self, 0);
}
}  // namespace

extern "C" __declspec(dllexport) DWORD WINAPI PebbleStart(HostStart* start) {
    if (g_hostRuns.exchange(true)) return HostBusy;
    g_loader = (HANDLE)(ULONG_PTR)start->loader;
    PebbleApp::g_hostData = start->data;
    HANDLE t = CreateThread(nullptr, 0, HostThread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    return HostStarted;
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(self);
    return TRUE;
}
