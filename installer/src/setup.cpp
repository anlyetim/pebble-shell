// Pebble Shell Windhawk Installer: window and command line.
// SPDX-License-Identifier: GPL-3.0-only
#include "installer.h"
#include "look.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <memory>

namespace {

enum { IDC_MAIN = 101, IDC_REMOVE, IDC_CLOSE, IDC_X, IDC_ALT, WM_STEP = WM_APP + 1, WM_FINISHED, WM_LATEST, WM_FETCHSTEP, WM_FETCHED };
enum class Task { None, Install, Remove };

HINSTANCE g_app;
HWND g_wnd, g_title, g_body, g_status, g_bar, g_main, g_remove, g_close, g_alt;
HFONT g_font, g_big;
int g_dpi = 96;
Options g_opt;
std::unique_ptr<Installer> g_setup;
Windhawk g_found;
Task g_task = Task::None;
bool g_finished = false;
bool g_checkLatest = true;  // look on GitHub for a newer release
wstring g_forward;          // options handed on to a downloaded installer

int Px(int v) { return MulDiv(v, g_dpi, 96); }

// ---------------------------------------------------------------- command line output

void Print(const wstring& s) {
    static HANDLE out = [] {
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        if (h && h != INVALID_HANDLE_VALUE) return h;
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) return (HANDLE) nullptr;
        return CreateFileW(L"CONOUT$", GENERIC_WRITE | GENERIC_READ, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    }();
    if (!out || out == INVALID_HANDLE_VALUE) return;
    DWORD mode, n;
    wstring line = s + L"\r\n";
    if (GetConsoleMode(out, &mode)) WriteConsoleW(out, line.data(), (DWORD)line.size(), &n, nullptr);
    else { string u = Installer::Utf8(line); WriteFile(out, u.data(), (DWORD)u.size(), &n, nullptr); }
}

string EmbeddedSource() {
    HRSRC r = FindResourceW(g_app, L"MODSOURCE", (LPCWSTR)RT_RCDATA);
    if (!r) return {};
    return string((const char*)LockResource(LoadResource(g_app, r)), SizeofResource(g_app, r));
}

bool Elevated() {
    HANDLE t;
    TOKEN_ELEVATION e{};
    DWORD n;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false;
    GetTokenInformation(t, TokenElevation, &e, sizeof e, &n);
    CloseHandle(t);
    return e.TokenIsElevated;
}

wstring Explain(const Failure& f) {
    wstring s = f.text;
    if (f.code > 1) {  // 1 is no Windows answer worth showing
        wchar_t b[512] = L"";
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, f.code, 0, b, ARRAYSIZE(b), nullptr);
        wstring m = b;
        while (!m.empty() && iswspace(m.back())) m.pop_back();
        s += L" (" + (m.empty() ? L"" : m + L" ") + L"[" + std::to_wstring(f.code) + L"])";
    }
    return s;
}

#include "latest.h"
#include "window.h"

const wchar_t* kHelp =
    L"PebbleShellWindhawkInstaller.exe                       open the window\r\n"
    L"  --dry-run [--remove]                     list what would happen, change nothing\r\n"
    L"  --install | --remove                     run without a window (needs administrator)\r\n"
    L"  --no-update                              do not look on GitHub for a newer release\r\n"
    L"  --check-update | --get-update            only look; or download, check and start the newer installer\r\n"
    L"  --lang=en|tr\r\n"
    L"Trial mode, never touches the real Windhawk data:\r\n"
    L"  --test-root=<folder> --test-reg=<name>   data folder, and a key under HKCU\\Software\\PebbleShellSetupTest\r\n"
    L"  --test-ini=<file> --test-source=<file> --test-dlls=<folder> --test-arch=arm64 --test-dpi=<n> --fail-at=<step> --kill-at=<step>\r\n"
    L"  --test-windhawk=<folder> --test-restart-wait=<ms>   stand-in windhawk.exe and service.txt for the restart step\r\n"
    L"  --test-windhawk-version=<x.y.z>          Windhawk's version, as if read from windhawk.exe\r\n"
    L"  --window, --background                   show the window in trial mode\r\n"
    L"  --test-update=http://127.0.0.1:<port>/<path>   a stand-in for GitHub; without it trials never go online\r\n"
    L"Exit codes: 0 done, 1 failed, 2 wrong use, 3 cancelled, 4 Windhawk has no development tools (nothing changed)";

}  // namespace

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    g_app = app;
    g_turkish = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_TURKISH;
    bool install = false, remove = false, window = false, background = false, check = false, get = false;
    wstring testUpdate;
    Task start = Task::None;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; i++) {
        wstring a = argv[i], v;
        if (size_t e = a.find(L'='); e != wstring::npos) { v = a.substr(e + 1); a.resize(e); }
        if (a == L"--dry-run") g_opt.dryRun = true;
        else if (a == L"--install") install = true;
        else if (a == L"--remove") remove = true;
        else if (a == L"--window") window = true;
        else if (a == L"--background") window = background = true;
        else if (a == L"--lang" && (v == L"en" || v == L"tr")) g_turkish = v == L"tr";
        else if (a == L"--start" && (v == L"install" || v == L"remove")) start = v == L"install" ? Task::Install : Task::Remove;
        else if (a == L"--test-root" && !v.empty()) g_opt.testRoot = FullPath(v);
        else if (a == L"--test-reg" && !v.empty() && v.find(L'\\') == wstring::npos) g_opt.testReg = L"Software\\PebbleShellSetupTest\\" + v;
        else if (a == L"--test-ini") g_opt.testIni = v;
        else if (a == L"--test-source") g_opt.testSource = v;
        else if (a == L"--test-dlls") g_opt.testDlls = v;
        else if (a == L"--test-dpi") g_opt.testDpi = _wtoi(v.c_str());
        else if (a == L"--test-arch") g_opt.testArch = v;
        else if (a == L"--test-windhawk" && !v.empty()) g_opt.testWindhawk = FullPath(v);
        else if (a == L"--test-restart-wait") g_opt.testRestartWait = (DWORD)_wtoi(v.c_str());
        else if (a == L"--test-windhawk-version" && !v.empty()) g_opt.testWhVersion = v;
        else if (a == L"--fail-at") g_opt.failAt = v;
        else if (a == L"--kill-at") g_opt.killAt = v;
        else if (a == L"--no-update") g_checkLatest = false;
        else if (a == L"--check-update") check = true;
        else if (a == L"--get-update") get = true;
        else if (a == L"--test-update" && v.rfind(L"http://127.0.0.1:", 0) == 0) testUpdate = v;
        else { Print(kHelp); return a == L"--help" ? 0 : 2; }
        // A downloaded installer gets the same options, but brings its own source and never looks again.
        if (a != L"--lang" && a != L"--test-source" && a != L"--test-dlls" && a != L"--test-update" && a != L"--no-update" && a != L"--check-update" && a != L"--get-update")
            g_forward += L" \"" + wstring(argv[i]) + L"\"";
    }
    g_forward = (g_turkish ? L"--lang=tr" : L"--lang=en") + g_forward;
    g_opt.test = !g_opt.testRoot.empty() && !g_opt.testReg.empty();
    bool anyTest = !(g_opt.testRoot + g_opt.testReg + g_opt.testIni + g_opt.testSource + g_opt.testDlls + g_opt.testArch + g_opt.testWindhawk + g_opt.testWhVersion + g_opt.failAt + g_opt.killAt + testUpdate).empty();
    if (anyTest && (!g_opt.test || Elevated())) {
        Print(L"Trial mode needs --test-root and --test-reg, and must not run as administrator.");
        return 2;
    }
    // Trials never go online: only to a stand-in on this computer.
    if (g_opt.test) { latest::g_trial = true; latest::g_base = testUpdate; g_checkLatest = g_checkLatest && !testUpdate.empty(); }
    // Asked for permission by an earlier window, or run without one: that one already looked.
    // (--get-update with --dry-run, --install or --remove hands them on to the newer installer.)
    if (start != Task::None || (!get && (g_opt.dryRun || install || remove))) g_checkLatest = false;
    if (check || get) {
        if (!g_checkLatest) { Print(L"Nothing to look at: --no-update, or a trial without --test-update."); return 2; }
        latest::Check c = latest::FindLatest();
        wstring rel = PEBBLE_RELEASE;
        if (c.order == -2) { Print(L"This file has " + rel + L". " + c.problem); return 1; }
        Print(L"This file has " + rel + L", the newest on GitHub is " + c.tag + (c.order > 0 ? L": newer." : c.order == 0 ? L": the same." : L": older, not used."));
        if (!get || c.order <= 0) return 0;
        try {
            latest::Fetched f = latest::Fetch(c.tag, Elevated(), {});
            Print(L"Downloaded and checked " + c.tag + L" (SHA-256 and version). Starting it.");
            HANDLE p = latest::Launch(f, g_forward, true);
            WaitForSingleObject(p, INFINITE);
            DWORD code = 1;
            GetExitCodeProcess(p, &code);
            CloseHandle(p);
            return (int)code;
        } catch (const Failure& f) { Print(Explain(f)); return f.cancelled ? 3 : 1; }
    }
    bool console = g_opt.dryRun || ((install || remove) && !window);

    try {
        string source;
        if (g_opt.testSource.empty()) source = EmbeddedSource();
        else if (!ReadAll(g_opt.testSource, source)) throw Failure{L"cannot read the trial source"};
        g_setup = std::make_unique<Installer>(g_opt, source,
            [](int p, const wstring& s) { if (g_wnd) PostMessageW(g_wnd, WM_STEP, p, (LPARAM) new wstring(s)); },
            [console](const wstring& s) { if (console) Print(s); });
        // Without a window nobody can add Windhawk's development tools: say so with an exit code of its own.
        if ((g_opt.dryRun || console) && !remove && g_setup->Detect().state == State::NoTools) { Print(g_setup->Detect().message); return 4; }
        if (g_opt.dryRun) { g_setup->DryRun(remove); return 0; }

        // One setup at a time. The window that asked for permission may still be closing.
        Handle one(CreateMutexW(nullptr, FALSE, g_opt.test ? L"PebbleShellSetupTest" : L"Global\\PebbleShellSetup"));
        if (console || start != Task::None || Elevated() || g_opt.test) {
            DWORD got = one ? WaitForSingleObject(one.h, 5000) : WAIT_FAILED;
            if (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) throw Failure{T(L"Another Pebble Shell setup is running.", L"Başka bir Pebble Shell kurulumu çalışıyor.")};
        }
        if (console) {
            if (!g_opt.test && !Elevated()) throw Failure{T(L"Run this as administrator.", L"Bunu yönetici olarak çalıştırın.")};
            install ? g_setup->Install() : g_setup->Remove();
            return 0;
        }
        return Window(start, background);
    } catch (const Failure& f) {
        wstring s = Explain(f);
        if (console) Print(s); else MessageBoxW(nullptr, s.c_str(), L"Pebble Shell", MB_ICONERROR);
        return f.cancelled ? 3 : 1;
    } catch (const std::exception& e) {
        wstring s(e.what(), e.what() + strlen(e.what()));
        if (console) Print(s); else MessageBoxW(nullptr, s.c_str(), L"Pebble Shell", MB_ICONERROR);
        return 1;
    }
}
