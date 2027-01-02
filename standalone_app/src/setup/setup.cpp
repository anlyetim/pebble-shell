// PebbleShellAppSetup.exe: installs the Pebble Shell app (no Windhawk needed). Its window is the one of Pebble Shell
// Setup, the mod's installer, with two more rows: where to install, and whether to start with Windows.
// The five files it puts in place are carried inside it (resources 101 to 105, see build.ps1). When its window opens it
// looks for a newer release; if there is one, that release's setup is downloaded, checked and does the installing.
// SPDX-License-Identifier: GPL-3.0-only
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <map>
#include <string>
#include "look.h"
#include "package.h"
#include "update.h"

using std::wstring;

namespace {
enum { IDC_MAIN = 101, IDC_REMOVE, IDC_CLOSE, IDC_X, IDC_FOLDER, IDC_AUTO, WM_STEP = WM_APP + 1, WM_FINISHED, WM_LOOKED };
enum class Task { None, Install, Remove };

HINSTANCE g_app;
HWND g_wnd, g_cap, g_x, g_title, g_body, g_where, g_path, g_folder, g_auto, g_status, g_bar, g_main, g_remove, g_close;
HFONT g_font, g_semi, g_big, g_small;
HBRUSH g_windowBrush, g_panelBrush, g_fieldBrush;
int g_dpi = 96;
bool g_turkish = false;
look::Canvas g_canvas;
look::Scheme g_look;
look::Col g_field;
wstring g_face = L"Segoe UI";
std::map<HWND, float> g_hover;

Package::Places g_places;
wstring g_target, g_installed;     // the folder chosen, the one already installed (or empty)
bool g_autostart = false, g_launch = true, g_modOn = false;
Task g_task = Task::None;
bool g_finished = false, g_confirm = false, g_warn = false;
int g_progress = 0;
bool g_choseAuto = false;          // the switch was used: the installed copy's choice no longer counts

// The newest release. The looking thread writes g_new before it sets g_found; nobody else writes g_new.
enum class Found { Off, Looking, Newest, Newer, Offline, Damaged };
std::atomic<Found> g_found{Found::Off};
Update::Release g_new;
HANDLE g_looker = nullptr;
std::atomic<bool> g_loading{false};  // a download can still be called off: nothing has been changed yet
wstring Bring() { return g_found == Found::Newer ? g_new.version : SETUP_VERSION; }  // the version a click installs
float g_shown = 0;

const wchar_t* T(const wchar_t* en, const wchar_t* tr) { return g_turkish ? tr : en; }
int Px(int v) { return MulDiv(v, g_dpi, 96); }
struct Failure { wstring text; bool again = false; };  // again: back to the first page, with the version inside

// ---------------------------------------------------------------- what is installed

bool Payload(int i, const void*& data, DWORD& size) {
    HRSRC r = FindResourceW(g_app, MAKEINTRESOURCEW(101 + i), (LPCWSTR)RT_RCDATA);
    if (!r) return false;
    data = LockResource(LoadResource(g_app, r));
    size = SizeofResource(g_app, r);
    return data && size;
}
DWORD PayloadBytes() {
    DWORD all = 0;
    for (int i = 0; i < Package::kFileCount; i++) { const void* d; DWORD n = 0; if (Package::Needed(g_places, i) && Payload(i, d, n)) all += n; }
    return all;
}
// The Windhawk mod's own shell (its window manager runs in windhawk.exe, from Windhawk 2.0 on in windhawk-mod.exe or one of its kind). The two cannot run together.
bool ModOn() {
    HWND h = nullptr;
    while ((h = FindWindowExW(nullptr, h, L"PebbleShellTiling", nullptr))) {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
            wchar_t path[MAX_PATH * 2];
            DWORD n = ARRAYSIZE(path);
            bool hawk = false;
            if (QueryFullProcessImageNameW(p, 0, path, &n)) { auto leaf = wcsrchr(path, L'\\') + 1; hawk = !_wcsicmp(leaf, L"windhawk.exe") || !_wcsnicmp(leaf, L"windhawk-mod", 12); }
            CloseHandle(p);
            if (hawk) return true;
        }
    }
    return false;
}
bool AppRuns() {
    HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, g_places.OwnerMutex().c_str());
    if (m) CloseHandle(m);
    return m != nullptr;
}
wstring Megabytes(DWORD bytes) {
    wchar_t b[32];
    swprintf_s(b, L"%.1f MB", bytes / 1048576.0);
    wstring s = b;
    if (g_turkish) for (auto& c : s) if (c == L'.') c = L',';
    return s;
}

// ---------------------------------------------------------------- the work

void Step(int percent, const wchar_t* en, const wchar_t* tr) {
    if (g_wnd) PostMessageW(g_wnd, WM_STEP, percent, (LPARAM) new wstring(T(en, tr)));
}

bool StartApp(const wstring& folder, const wchar_t* args) {
    wstring exe = folder + L"\\" PEBBLE_EXE, line = L"\"" + exe + L"\" " + args;
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &si, &pi)) return false;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
}

void Install() {
    wstring folder = g_target;
    Step(5, L"Closing Pebble Shell", L"Pebble Shell kapatılıyor");
    if (!Package::StopApp(g_places, g_installed.empty() ? folder : g_installed))
        throw Failure{T(L"Pebble Shell did not close. Close it from its settings (About > Close Pebble Shell), then try again.",
                        L"Pebble Shell kapanmadı. Ayarlarından kapatın (Hakkında > Pebble Shell'i kapat), sonra yeniden deneyin.")};
    Step(15, L"Preparing the folder", L"Klasör hazırlanıyor");
    if (!Package::Writable(folder))
        throw Failure{T(L"This folder cannot be written to without administrator rights. Choose another one.",
                        L"Bu klasöre yönetici izni olmadan yazılamıyor. Başka bir klasör seçin.")};
    Package::AllowPackages(folder, GENERIC_READ | GENERIC_EXECUTE);
    Package::CleanOld(folder);
    Step(30, L"Copying the files", L"Dosyalar kopyalanıyor");
    const void* data[Package::kFileCount]{};
    DWORD size[Package::kFileCount]{};
    for (int i = 0; i < Package::kFileCount; i++)
        if (!Payload(i, data[i], size[i])) throw Failure{T(L"This setup is damaged: a file is missing from it.", L"Bu kurulum dosyası bozuk: içinden bir dosya eksik.")};
    wstring failed;
    if (!Package::PutFiles(g_places, folder, data, size, failed))
        throw Failure{wstring(T(L"Could not write ", L"Yazılamadı: ")) + failed + T(L". Nothing was changed.", L". Hiçbir şey değiştirilmedi.")};
    Step(80, L"Start menu and Windows settings", L"Başlat menüsü ve Windows ayarları");
    Package::MakeShortcut(g_places, folder);
    Package::Register(g_places, folder, SETUP_VERSION);
    Package::SetAutostart(g_places, folder + L"\\" PEBBLE_EXE, g_autostart);
    Step(90, L"Settings folder", L"Ayar klasörü");
    wstring data_ = g_places.DataFolder();
    SHCreateDirectoryExW(nullptr, data_.c_str(), nullptr);
    Package::AllowPackages(data_, GENERIC_READ);  // the programs in app containers read the colors' settings too
    if (g_launch) {
        Step(97, L"Starting Pebble Shell", L"Pebble Shell başlatılıyor");
        StartApp(folder, L"");
    }
    Step(100, L"Done.", L"Bitti.");
}

DWORD WINAPI Looker(void*) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Update::Sweep();
    g_new = Update::Look(SETUP_VERSION);
    g_found = g_new.answer == Update::Answer::Newer ? Found::Newer : g_new.answer == Update::Answer::Current ? Found::Newest : Found::Offline;
    PostMessageW(g_wnd, WM_LOOKED, 0, 0);
    CoUninitialize();
    return 0;
}
// The newest version: this file's own, or the setup of a newer release. That one does the whole installing (it brings its
// own files and steps) without a window of its own and without looking again; this window stays and shows how it went.
void InstallNewest() {
    if (g_found == Found::Looking && g_looker) {
        Step(1, L"Looking for the newest version", L"En yeni sürüme bakılıyor");
        WaitForSingleObject(g_looker, 30000);
    }
    if (g_found != Found::Newer) { Install(); return; }
    SetWindowTextW(g_title, (g_turkish ? L"Pebble Shell " + g_new.version + L" kuruluyor" : L"Installing Pebble Shell " + g_new.version).c_str());
    Step(2, L"Downloading from GitHub", L"GitHub'dan indiriliyor");
    Update::Setup next;
    g_loading = true;
    for (HWND w : {g_close, g_x}) EnableWindow(w, TRUE);
    const auto fault = next.Fetch(g_new, [](int percent) { Step(2 + percent * 68 / 100, L"Downloading from GitHub", L"GitHub'dan indiriliyor"); });
    for (HWND w : {g_close, g_x}) EnableWindow(w, FALSE);
    if (!g_loading.exchange(false)) throw Failure{L"", true};  // the window was closed
    if (fault != Update::Fault::None) {
        g_found = fault == Update::Fault::Damaged ? Found::Damaged : Found::Offline;
        throw Failure{L"", true};
    }
    Step(75, L"Installing", L"Kuruluyor");
    wstring args = L"--install --child --dir=\"" + g_target + L"\" --lang=" + (g_turkish ? L"tr" : L"en");
    if (g_autostart) args += L" --autostart";
    if (!g_launch) args += L" --no-launch";
    if (!g_places.testRoot.empty()) args += L" --test-root=\"" + g_places.testRoot + L"\"";
    SECURITY_ATTRIBUTES pass{sizeof(pass), nullptr, TRUE};
    HANDLE in = nullptr, out = nullptr;
    if (CreatePipe(&in, &out, &pass, 0)) SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0);
    HANDLE p = next.Start(args, out);
    if (out) CloseHandle(out);
    std::string said;
    char part[512];
    DWORD n = 0, code = 1;
    while (p && in && ReadFile(in, part, sizeof(part), &n, nullptr) && n) if (said.size() < 4096) said.append(part, n);
    if (in) CloseHandle(in);
    if (p) { WaitForSingleObject(p, INFINITE); GetExitCodeProcess(p, &code); CloseHandle(p); }
    if (code) {  // it says why, in this window's language
        while (!said.empty() && (said.back() == '\r' || said.back() == '\n')) said.pop_back();
        wstring why(MultiByteToWideChar(CP_UTF8, 0, said.data(), int(said.size()), nullptr, 0), 0);
        MultiByteToWideChar(CP_UTF8, 0, said.data(), int(said.size()), why.data(), int(why.size()));
        throw Failure{!why.empty() ? why : T(L"The downloaded setup did not finish.", L"İndirilen kurulum tamamlanmadı.")};
    }
    Step(100, L"Done.", L"Bitti.");
}

// Task Manager's scheduled task was made with administrator rights, so only an elevated copy can remove it.
bool AdminTaskExists() {
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    wstring line = wstring(L"\"") + sys + L"\\schtasks.exe\" /Query /TN \"PebbleShell Task Manager theming\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 8000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0;
}

void Remove() {
    wstring folder = g_installed;
    Step(10, L"Closing Pebble Shell", L"Pebble Shell kapatılıyor");
    if (!Package::StopApp(g_places, folder))
        throw Failure{T(L"Pebble Shell did not close. Close it from its settings, then try again.", L"Pebble Shell kapanmadı. Ayarlarından kapatın, sonra yeniden deneyin.")};
    if (g_places.testRoot.empty() && !folder.empty() && AdminTaskExists()) {
        Step(30, L"Removing Task Manager's task (Windows asks once)", L"Görev Yöneticisi görevi kaldırılıyor (Windows bir kez sorar)");
        wstring exe = folder + L"\\" PEBBLE_EXE;
        SHELLEXECUTEINFOW e{sizeof e};
        e.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
        e.hwnd = g_wnd;
        e.lpVerb = L"runas";
        e.lpFile = exe.c_str();
        e.lpParameters = L"--admin-task-remove";
        e.nShow = SW_HIDE;
        if (ShellExecuteExW(&e) && e.hProcess) { WaitForSingleObject(e.hProcess, 30000); CloseHandle(e.hProcess); }
    }
    Package::ReturnTerminal(g_places, folder);
    Step(60, L"Deleting the files", L"Dosyalar siliniyor");
    Package::Remove(g_places, folder);
    Step(100, L"Done.", L"Bitti.");
}

// ---------------------------------------------------------------- the window (as in Pebble Shell Setup)

bool HasFont(const wstring& name) {
    LOGFONTW f{};
    f.lfCharSet = DEFAULT_CHARSET;
    if (name.empty() || name.size() >= LF_FACESIZE) return false;
    wcscpy_s(f.lfFaceName, name.c_str());
    bool found = false;
    HDC dc = GetDC(nullptr);
    EnumFontFamiliesExW(dc, &f, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) { *(bool*)p = true; return 0; }, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc);
    return found;
}
void Fonts() {
    for (HFONT f : {g_font, g_semi, g_big, g_small}) if (f) DeleteObject(f);
    auto make = [](int px, int weight) { return CreateFontW(-Px(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_face.c_str()); };
    g_font = make(14, FW_NORMAL);
    g_semi = make(14, FW_SEMIBOLD);
    g_big = make(21, FW_SEMIBOLD);
    g_small = make(12, FW_SEMIBOLD);
    for (HWND w : {g_body, g_status, g_path}) SendMessageW(w, WM_SETFONT, (WPARAM)g_font, TRUE);
    for (HWND w : {g_main, g_remove, g_close, g_cap, g_folder, g_auto}) SendMessageW(w, WM_SETFONT, (WPARAM)g_semi, TRUE);
    SendMessageW(g_where, WM_SETFONT, (WPARAM)g_small, TRUE);
    SendMessageW(g_title, WM_SETFONT, (WPARAM)g_big, TRUE);
}
void LoadLook() {
    g_look = look::Orchid();
    g_field = look::Mix(g_look.text, g_look.panel, 0.06f);
    g_face = HasFont(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    g_windowBrush = CreateSolidBrush(g_look.window.rgb());
    g_panelBrush = CreateSolidBrush(g_look.panel.rgb());
    g_fieldBrush = CreateSolidBrush(g_field.rgb());
    COLORREF border = g_look.border.rgb();
    DWORD round = 2;
    DwmSetWindowAttribute(g_wnd, 33 /* corners */, &round, sizeof round);
    DwmSetWindowAttribute(g_wnd, 34 /* border color */, &border, sizeof border);
    Fonts();
}
wstring TextOf(HWND w) {
    wchar_t b[2048];
    GetWindowTextW(w, b, ARRAYSIZE(b));
    return b;
}
void SetText(HWND w, const wstring& s) {
    if (TextOf(w) == s) return;
    SetWindowTextW(w, s.c_str());
    InvalidateRect(w, nullptr, TRUE);
}
int ButtonWidth(HWND b) {
    HDC dc = GetDC(b);
    HGDIOBJ was = SelectObject(dc, g_semi);
    wstring s = TextOf(b);
    SIZE z{};
    GetTextExtentPoint32W(dc, s.data(), (int)s.size(), &z);
    SelectObject(dc, was);
    ReleaseDC(b, dc);
    return std::max(Px(104), (int)z.cx + Px(44));
}
RECT Panel() {
    RECT c;
    GetClientRect(g_wnd, &c);
    return {Px(14), Px(56), c.right - Px(14), c.bottom - Px(72)};
}
// The two rows of choices are there only before the work starts.
bool Choices() { return g_task == Task::None && !g_finished && !g_confirm; }
RECT FieldRect() {
    RECT p = Panel();
    int l = p.left + Px(22), r = p.right - Px(22);
    return {l, p.bottom - Px(134), r - Px(118), p.bottom - Px(96)};
}
void Layout() {
    RECT c, p = Panel();
    GetClientRect(g_wnd, &c);
    int l = p.left + Px(22), r = p.right - Px(22), h = Px(40), y = c.bottom - Px(56);
    bool choices = Choices();
    MoveWindow(g_cap, Px(60), Px(18), c.right - Px(120), Px(22), TRUE);
    MoveWindow(g_x, c.right - Px(48), Px(10), Px(36), Px(36), TRUE);
    MoveWindow(g_title, l + Px(62), p.top + Px(30), r - l - Px(62), Px(32), TRUE);
    MoveWindow(g_body, l, p.top + Px(86), r - l, (choices ? p.bottom - Px(162) : p.bottom - Px(54)) - (p.top + Px(86)), TRUE);
    RECT f = FieldRect();
    MoveWindow(g_where, l, f.top - Px(22), r - l, Px(18), TRUE);
    MoveWindow(g_path, f.left + Px(14), f.top + Px(9), f.right - f.left - Px(28), Px(20), TRUE);
    MoveWindow(g_folder, r - Px(108), f.top, Px(108), f.bottom - f.top, TRUE);
    MoveWindow(g_auto, l - Px(10), p.bottom - Px(88), r - l + Px(20), Px(40), TRUE);
    MoveWindow(g_status, l, p.bottom - Px(42), r - l, Px(20), TRUE);
    MoveWindow(g_bar, l, p.bottom - Px(18), r - l, Px(6), TRUE);
    for (HWND w : {g_where, g_path, g_auto}) ShowWindow(w, choices ? SW_SHOWNA : SW_HIDE);
    ShowWindow(g_folder, choices && g_installed.empty() ? SW_SHOWNA : SW_HIDE);
    int x = c.right - Px(14), b = ButtonWidth(g_close);
    MoveWindow(g_close, x -= b, y, b, h, TRUE);
    b = ButtonWidth(g_main);
    MoveWindow(g_main, x -= b + Px(8), y, b, h, TRUE);
    MoveWindow(g_remove, Px(14), y, ButtonWidth(g_remove), h, TRUE);
    InvalidateRect(g_wnd, nullptr, TRUE);
}

void Dot(float x, float y, float r, look::Col c) { g_canvas.Fill({x - r, y - r, x + r, y + r}, r, c); }
void DrawButton(const DRAWITEMSTRUCT& d) {
    float w = (float)d.rcItem.right, h = (float)d.rcItem.bottom;
    bool off = d.itemState & ODS_DISABLED, down = d.itemState & ODS_SELECTED;
    auto& k = g_look;
    float tint = down ? 0.15f : 0.08f * g_hover[d.hwndItem];
    g_canvas.Paint(d.hDC, d.rcItem.right, d.rcItem.bottom, [&] {
        D2D1_RECT_F r{0, 0, w, h};
        if (d.hwndItem == g_x) {
            g_canvas.Clear(k.window);
            if (!off) g_canvas.Fill(r, h / 2, k.text.alpha(tint));
            g_canvas.Cross(w / 2, h / 2, (float)Px(5), k.text.alpha(off ? 0.3f : 1), Px(16) / 10.f);
        } else if (d.hwndItem == g_auto) {  // a row of the panel with Pebble's switch at its end
            g_canvas.Clear(k.panel);
            g_canvas.Fill(r, (float)Px(12), k.text.alpha(tint * 0.6f));
            // left-aligned: the canvas centers its text, so the box is made as wide as the text
            HDC mdc = GetDC(d.hwndItem);
            HGDIOBJ was = SelectObject(mdc, g_font);
            wstring label = TextOf(d.hwndItem);
            SIZE z{};
            GetTextExtentPoint32W(mdc, label.data(), (int)label.size(), &z);
            SelectObject(mdc, was);
            ReleaseDC(d.hwndItem, mdc);
            g_canvas.Text(label, g_face.c_str(), (float)Px(14), 400, {(float)Px(10), 0, (float)Px(10) + z.cx + Px(4), h}, k.text);
            float tw = (float)Px(46), th = (float)Px(26), tx = w - Px(10) - tw, ty = (h - th) / 2;
            D2D1_RECT_F track{tx, ty, tx + tw, ty + th};
            if (g_autostart) {
                g_canvas.Fill(track, th / 2, k.primary);
                Dot(tx + tw - th / 2, ty + th / 2, (float)Px(9), k.onPrimary);
            } else {
                g_canvas.Fill(track, th / 2, k.chip);
                g_canvas.Stroke(track, th / 2, k.faint, (float)Px(2));
                Dot(tx + th / 2, ty + th / 2, (float)Px(6), k.faint);
            }
        } else {
            bool panel = d.hwndItem == g_folder;
            g_canvas.Clear(panel ? k.panel : k.window);
            bool main = d.hwndItem == g_main;
            look::Col base = !main ? k.chip : g_confirm ? k.error : k.primary, ink = !main ? k.onChip : g_confirm ? k.onError : k.onPrimary;
            if (off) { base = k.text.alpha(0.1f); ink = k.text.alpha(0.38f); }
            g_canvas.Fill(r, h / 2, off ? base : look::Mix(ink, base, tint));
            g_canvas.Text(TextOf(d.hwndItem), g_face.c_str(), (float)Px(14), 600, r, ink);
        }
        if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT))
            g_canvas.Stroke({0, 0, w, h}, d.hwndItem == g_auto ? (float)Px(12) : h / 2, k.text, (float)Px(2));
    });
}

LRESULT CALLBACK ButtonProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, IDC_HAND)); return TRUE;
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
            SetPropW(h, L"over", (HANDLE)1);
            SetTimer(h, 7, 15, nullptr);
            break;
        }
        case WM_MOUSELEAVE: RemovePropW(h, L"over"); SetTimer(h, 7, 15, nullptr); break;
        case WM_TIMER:
            if (w != 7) break;
            {
                float& v = g_hover[h];
                bool over = GetPropW(h, L"over");
                v = std::clamp(v + (over ? 0.15f : -0.15f), 0.f, 1.f);
                if (v == (over ? 1.f : 0.f)) KillTimer(h, 7);
                InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        case WM_NCDESTROY: RemovePropW(h, L"over"); break;
    }
    return DefSubclassProc(h, m, w, l);
}

LRESULT CALLBACK BarProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_SHOWWINDOW: w ? (void)SetTimer(h, 1, 15, nullptr) : (void)KillTimer(h, 1); break;
        case WM_TIMER:
            if (g_progress >= 0) g_shown += (g_progress - g_shown) * 0.18f;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT c;
            GetClientRect(h, &c);
            float cw = (float)c.right, ch = (float)c.bottom;
            g_canvas.Paint(dc, c.right, c.bottom, [&] {
                g_canvas.Clear(g_look.panel);
                g_canvas.Fill({0, 0, cw, ch}, ch / 2, g_look.chip);
                float b = cw * g_shown / 100;
                if (b > 1) g_canvas.Fill({0, 0, std::max(b, ch), ch}, ch / 2, g_look.primary);
            });
            EndPaint(h, &ps);
            return 0;
        }
    }
    return DefWindowProcW(h, m, w, l);
}

void ShowState() {
    if (g_task != Task::None || g_finished) return;
    g_confirm = false;
    g_installed = Package::Installed(g_places);
    if (!g_installed.empty()) { g_target = g_installed; if (!g_choseAuto) g_autostart = Package::StartsWithWindows(g_places); }
    g_modOn = ModOn();
    bool update = !g_installed.empty(), runs = AppRuns();
    wstring there = update ? Package::InstalledVersion(g_places) : L"";
    const wstring version = Bring();
    const Found found = g_found;
    ULONGLONG have = Package::ReleaseNumber(there), bring = Package::ReleaseNumber(version);
    bool again = update && there == version, older = update && have > bring;
    SetWindowTextW(g_title, (wstring(again ? T(L"Reinstall Pebble Shell ", L"Yeniden kur: Pebble Shell ") : older ? T(L"Go back to Pebble Shell ", L"Eskiye dön: Pebble Shell ")
                             : update ? T(L"Update to Pebble Shell ", L"Güncelle: Pebble Shell ") : T(L"Install Pebble Shell ", L"Kur: Pebble Shell ")) + version).c_str());
    wstring text = T(L"•  Runs on its own: Windhawk is not needed, nor administrator rights.\n", L"•  Kendi başına çalışır: Windhawk ve yönetici izni gerekmez.\n");
    if (found == Found::Newer) text += T(L"•  The newest version. It is downloaded from GitHub.\n", L"•  En yeni sürüm. GitHub'dan indirilir.\n");
    if (update) text += T(L"•  Installed now: ", L"•  Şu an kurulu: ") + (have ? there : wstring(T(L"a version before v1.0r57", L"v1.0r57'den eski bir sürüm"))) +
                        (again ? T(L", the same one.\n", L", aynı sürüm.\n") : older ? T(L", which is newer.\n", L", bu daha yeni.\n") : L".\n");
    text += update ? T(L"•  Your settings stay.\n", L"•  Ayarlarınız kalır.\n") : L"";
    text += runs ? T(L"•  Pebble Shell is closed first and opens again at the end.", L"•  Açık olan Pebble Shell önce kapatılır, sonunda yeniden açılır.")
                 : T(L"•  Pebble Shell opens when it is done.", L"•  Kurulum bitince Pebble Shell açılır.");
    if (g_modOn) text += T(L"\n\nThe Pebble Shell mod is on in Windhawk. The two cannot run together: turn the mod off in Windhawk first.",
                           L"\n\nWindhawk'ta Pebble Shell modu açık. İkisi birlikte çalışmaz: önce Windhawk'ta modu kapatın.");
    SetWindowTextW(g_body, text.c_str());
    SetWindowTextW(g_where, T(L"Install to", L"Kurulacağı yer"));
    SetText(g_path, g_target);
    SetText(g_folder, T(L"Change", L"Değiştir"));
    SetText(g_auto, T(L"Start with Windows", L"Windows açılınca başlat"));
    const wstring inside = SETUP_VERSION, size = Megabytes(PayloadBytes());
    wstring status = found == Found::Looking ? wstring(T(L"Looking for the newest version…", L"En yeni sürüme bakılıyor…"))
                     : found == Found::Newest ? T(L"This is the newest version  ·  ", L"En yeni sürüm bu  ·  ") + size
                     : found == Found::Newer ? (g_turkish ? L"Bu dosyadaki sürüm " + inside : L"This file itself holds " + inside)
                     : found == Found::Offline ? (g_turkish ? L"GitHub'a ulaşılamadı. Bu dosyadaki " + inside + L" kurulur." : L"GitHub could not be reached. This file installs " + inside + L".")
                     : found == Found::Damaged ? (g_turkish ? L"İndirilen dosya bozuktu, açılmadı. Bu dosyadaki " + inside + L" kurulur." : L"The download was damaged and not opened. This file installs " + inside + L".")
                     : T(L"Windows app  ·  ", L"Windows uygulaması  ·  ") + size;
    if (!g_warn) SetText(g_status, status);
    SetText(g_main, update && !again && !older ? T(L"Update", L"Güncelle") : T(L"Install", L"Kur"));
    SetText(g_close, T(L"Close", L"Kapat"));
    EnableWindow(g_main, TRUE);
    ShowWindow(g_main, SW_SHOWNA);
    ShowWindow(g_remove, update ? SW_SHOW : SW_HIDE);
    ShowWindow(g_bar, SW_HIDE);
    Layout();
}

struct Result { bool ok; wstring text; bool again = false; };
DWORD WINAPI Worker(void*) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    auto r = new Result{true, {}};
    try { g_task == Task::Install ? InstallNewest() : Remove(); }
    catch (const Failure& f) { *r = {false, f.text, f.again}; }
    PostMessageW(g_wnd, WM_FINISHED, 0, (LPARAM)r);
    CoUninitialize();
    return 0;
}
void AskRemove() {
    g_confirm = true;
    SetWindowTextW(g_title, T(L"Remove Pebble Shell?", L"Pebble Shell kaldırılsın mı?"));
    SetWindowTextW(g_body, T(L"Pebble Shell and its settings are deleted. The taskbar and every window go back to how they were.",
                             L"Pebble Shell ve ayarları silinir. Görev çubuğu ve bütün pencereler eski haline döner."));
    SetWindowTextW(g_status, L"");
    SetText(g_main, T(L"Remove", L"Kaldır"));
    SetText(g_close, T(L"Go back", L"Vazgeç"));
    ShowWindow(g_remove, SW_HIDE);
    Layout();
    SetFocus(g_close);
}
void Start(Task t) {
    g_confirm = false;
    g_task = t;
    g_progress = 0;
    g_shown = 0;
    SetWindowTextW(g_title, t == Task::Install ? (g_turkish ? L"Pebble Shell " + Bring() + L" kuruluyor" : L"Installing Pebble Shell " + Bring()).c_str() : T(L"Removing Pebble Shell", L"Pebble Shell kaldırılıyor"));
    SetWindowTextW(g_body, L"");
    ShowWindow(g_main, SW_HIDE);
    ShowWindow(g_remove, SW_HIDE);
    ShowWindow(g_bar, SW_SHOWNA);
    SetText(g_close, T(L"Close", L"Kapat"));
    EnableWindow(g_close, FALSE);
    EnableWindow(g_x, FALSE);
    Layout();
    CloseHandle(CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr));
}
void Finished(Result* r) {
    bool removed = g_task == Task::Remove;
    g_task = Task::None;
    if (r->again) {  // nothing was changed: the first page again, which says what happened
        EnableWindow(g_close, TRUE);
        EnableWindow(g_x, TRUE);
        ShowState();
        delete r;
        return;
    }
    const wstring version = Bring();
    g_finished = true;
    g_progress = 100;
    if (!r->ok) ShowWindow(g_bar, SW_HIDE);
    wstring text = !r->ok ? r->text
        : removed ? T(L"Its settings were deleted too. Files that a program is still using go when you sign in again.",
                      L"Ayarları da silindi. Bir programın hâlâ kullandığı dosyalar oturumu yeniden açınca silinir.")
                  : wstring(T(L"•  You find it in the Start menu as Pebble Shell.\n•  Its settings: open it again, or the gear in its side panel.\n•  To remove it: Windows Settings > Apps.",
                              L"•  Başlat menüsünde: Pebble Shell.\n•  Ayarları için uygulamayı bir daha açın ya da yan paneldeki dişliye tıklayın.\n•  Kaldırmak için: Windows Ayarları > Uygulamalar."));
    SetWindowTextW(g_title, !r->ok ? T(L"Not completed", L"Tamamlanmadı") : removed ? T(L"Pebble Shell was removed", L"Pebble Shell kaldırıldı")
                            : g_launch ? (L"Pebble Shell " + version + T(L" is on", L" açıldı")).c_str() : (L"Pebble Shell " + version + T(L" is installed", L" kuruldu")).c_str());
    SetWindowTextW(g_body, text.c_str());
    SetWindowTextW(g_status, r->ok ? T(L"Done.", L"Bitti.") : L"");
    SetText(g_close, T(L"Close", L"Kapat"));
    EnableWindow(g_close, TRUE);
    EnableWindow(g_x, TRUE);
    Layout();
    if (GetForegroundWindow() == g_wnd) SetFocus(g_close);
    delete r;
}
// The folder the user picks gets a folder of its own, unless it is already one for Pebble Shell.
void ChooseFolder() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    DWORD o = 0;
    d->GetOptions(&o);
    d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    d->SetTitle(T(L"Where should Pebble Shell be installed?", L"Pebble Shell nereye kurulsun?"));
    wstring start = g_target.substr(0, g_target.rfind(L'\\'));
    IShellItem* at = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&at)))) { d->SetFolder(at); at->Release(); }
    IShellItem* got = nullptr;
    PWSTR path = nullptr;
    if (SUCCEEDED(d->Show(g_wnd)) && SUCCEEDED(d->GetResult(&got)) && SUCCEEDED(got->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        wstring f = path;
        while (f.size() > 3 && f.back() == L'\\') f.pop_back();
        wstring leaf = f.substr(f.rfind(L'\\') + 1);
        if (_wcsicmp(leaf.c_str(), L"PebbleShell") && _wcsicmp(leaf.c_str(), L"Pebble Shell")) f += (f.back() == L'\\' ? L"" : L"\\") + wstring(L"PebbleShell");
        wstring parent = f.substr(0, f.rfind(L'\\'));
        if (Package::Writable(parent)) {
            g_target = f;
            g_warn = false;
        } else {
            g_warn = true;
            SetWindowTextW(g_status, T(L"That folder needs administrator rights. Choose another one.", L"O klasör yönetici izni istiyor. Başka bir klasör seçin."));
        }
        ShowState();
    }
    CoTaskMemFree(path);
    if (got) got->Release();
    d->Release();
}
void MainButton() {
    if (g_task != Task::None || g_finished) return;
    Start(g_confirm ? Task::Remove : Task::Install);
}

LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_COMMAND: {
            int id = LOWORD(w);
            if (id == IDOK) {  // Enter: the button with the focus, otherwise the main one
                HWND f = GetFocus();
                id = f == g_remove || f == g_close || f == g_x || f == g_folder || f == g_auto ? GetDlgCtrlID(f) : IDC_MAIN;
            }
            if (id == IDC_MAIN) MainButton();
            else if (id == IDC_FOLDER && Choices() && g_installed.empty()) ChooseFolder();
            else if (id == IDC_AUTO && Choices()) { g_autostart = !g_autostart; g_choseAuto = true; InvalidateRect(g_auto, nullptr, FALSE); }
            else if (id == IDC_REMOVE && g_task == Task::None && !g_finished && !g_installed.empty()) AskRemove();
            else if (id == IDC_X || id == IDC_CLOSE || id == IDCANCEL) {
                if (g_confirm && id != IDC_X) ShowState();
                else SendMessageW(h, WM_CLOSE, 0, 0);
            }
            return 0;
        }
        case WM_STEP: {
            auto s = (wstring*)l;
            if (g_task != Task::None) {
                g_progress = (int)w;
                SetWindowTextW(g_status, s->c_str());
            }
            delete s;
            return 0;
        }
        case WM_FINISHED: Finished((Result*)l); return 0;
        case WM_LOOKED: if (!g_confirm) ShowState(); return 0;  // does nothing once the work has begun
        case WM_CLOSE:
            if (g_task != Task::None && !g_loading.exchange(false)) return 0;  // the files are being swapped: never half done
            DestroyWindow(h);
            return 0;
        // No Windows title bar: the whole window is ours, and its top moves it.
        case WM_NCCALCSIZE: if (w) return 0; break;
        case WM_NCACTIVATE: return DefWindowProcW(h, m, w, -1);
        case WM_NCHITTEST: {
            POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ScreenToClient(h, &p);
            return p.y < Px(56) ? HTCAPTION : HTCLIENT;
        }
        case WM_DRAWITEM: DrawButton(*(DRAWITEMSTRUCT*)l); return TRUE;
        case WM_CTLCOLORSTATIC: {
            HWND c = (HWND)l;
            look::Col back = c == g_cap ? g_look.window : c == g_path ? g_field : g_look.panel;
            SetBkMode((HDC)w, OPAQUE);
            SetBkColor((HDC)w, back.rgb());
            SetTextColor((HDC)w, (c == g_status ? (g_warn ? g_look.error : g_look.faint) : c == g_body ? g_look.soft : c == g_where ? g_look.faint : g_look.text).rgb());
            return (LRESULT)(c == g_cap ? g_windowBrush : c == g_path ? g_fieldBrush : g_panelBrush);
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT c, p = Panel();
            GetClientRect(h, &c);
            RECT f = FieldRect();
            g_canvas.Paint(dc, c.right, c.bottom, [&] {
                g_canvas.Clear(g_look.window);
                g_canvas.Fill({(float)p.left, (float)p.top, (float)p.right, (float)p.bottom}, (float)Px(17), g_look.panel);
                g_canvas.Logo((float)p.left + Px(45), (float)p.top + Px(45), (float)Px(46), g_look.primary);
                if (Choices()) g_canvas.Fill({(float)f.left, (float)f.top, (float)f.right, (float)f.bottom}, (float)Px(12), g_field);
            });
            EndPaint(h, &ps);
            return 0;
        }
        case WM_DPICHANGED: {
            g_dpi = HIWORD(w);
            auto r = (RECT*)l;
            Fonts();
            SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            Layout();
            return 0;
        }
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int Window(bool background, bool look) {
    if (!g_canvas.Init()) { MessageBoxW(nullptr, T(L"The window could not be drawn (Direct2D).", L"Pencere çizilemedi (Direct2D)."), L"Pebble Shell", MB_ICONERROR); return 1; }
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc = Proc;
    c.hInstance = g_app;
    c.hIcon = LoadIconW(g_app, MAKEINTRESOURCEW(1));
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpszClassName = L"PebbleShellAppSetup";
    RegisterClassExW(&c);
    WNDCLASSEXW b{sizeof b};
    b.lpfnWndProc = BarProc;
    b.hInstance = g_app;
    b.lpszClassName = L"PebbleShellAppSetupBar";
    RegisterClassExW(&b);
    g_dpi = GetDpiForSystem();
    int cx = Px(560), cy = Px(500);
    const wchar_t* name = T(L"Pebble Shell Setup", L"Pebble Shell Kurulumu");
    g_wnd = CreateWindowExW(WS_EX_CONTROLPARENT, c.lpszClassName, name, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                            background ? -4000 : (GetSystemMetrics(SM_CXSCREEN) - cx) / 2, (GetSystemMetrics(SM_CYSCREEN) - cy) / 2, cx, cy, nullptr, nullptr, g_app, nullptr);
    auto child = [&](const wchar_t* cls, const wchar_t* text, DWORD s, int id) {
        HWND w = CreateWindowExW(0, cls, text, WS_CHILD | s, 0, 0, 0, 0, g_wnd, (HMENU)(INT_PTR)id, g_app, nullptr);
        if (id) SetWindowSubclass(w, ButtonProc, 1, 0);
        return w;
    };
    g_cap = child(L"STATIC", name, WS_VISIBLE | SS_NOPREFIX | SS_CENTER, 0);
    g_title = child(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX, 0);
    g_body = child(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX, 0);
    g_where = child(L"STATIC", L"", SS_NOPREFIX, 0);
    g_path = child(L"STATIC", L"", SS_NOPREFIX | SS_PATHELLIPSIS, 0);
    g_folder = child(L"BUTTON", L"", WS_TABSTOP | BS_OWNERDRAW, IDC_FOLDER);
    g_auto = child(L"BUTTON", L"", WS_TABSTOP | BS_OWNERDRAW, IDC_AUTO);
    g_status = child(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, 0);
    g_bar = child(b.lpszClassName, L"", 0, 0);
    g_remove = child(L"BUTTON", T(L"Remove", L"Kaldır"), WS_TABSTOP | BS_OWNERDRAW, IDC_REMOVE);
    g_main = child(L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, IDC_MAIN);
    g_close = child(L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, IDC_CLOSE);
    g_x = child(L"BUTTON", T(L"Close window", L"Pencereyi kapat"), WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, IDC_X);
    LoadLook();
    if (look) {
        g_found = Found::Looking;
        g_looker = CreateThread(nullptr, 0, Looker, nullptr, 0, nullptr);
        if (!g_looker) g_found = Found::Offline;
    }
    ShowState();
    SetWindowPos(g_wnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    Layout();
    ShowWindow(g_wnd, background ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
    if (!background) SetFocus(g_main);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(g_wnd, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}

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
    else {
        int k = WideCharToMultiByte(CP_UTF8, 0, line.data(), (int)line.size(), nullptr, 0, nullptr, nullptr);
        std::string u(k, 0);
        WideCharToMultiByte(CP_UTF8, 0, line.data(), (int)line.size(), u.data(), k, nullptr, nullptr);
        WriteFile(out, u.data(), (DWORD)u.size(), &n, nullptr);
    }
}

const wchar_t* kHelp =
    L"Pebble Shell " SETUP_VERSION L"\r\n"
    L"PebbleShellAppSetup.exe                         open the window\r\n"
    L"  --install [--dir=<folder>] [--autostart] [--no-launch]   install without a window\r\n"
    L"  --remove                                      remove without a window\r\n"
    L"  --update                                      put this version over the installed one, without a window; its choices stay\r\n"
    L"  --no-look                                     the window does not look for a newer version (the others never do)\r\n"
    L"  --lang=en|tr\r\n"
    L"Trial mode, never touches the real places:\r\n"
    L"  --test-root=<folder>                          files, data, shortcut under it; registry under HKCU\\Software\\PebbleShellAppSetupTest\r\n"
    L"  --window, --background                        the window in trial mode\r\n"
    L"  --test-computer=arm64|x64                     install the files for that kind of computer\r\n"
    L"Exit codes: 0 done, 1 failed, 2 wrong use";
}  // namespace

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    g_app = app;
    g_turkish = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_TURKISH;
    bool install = false, remove = false, update = false, window = false, background = false, look = true, child = false;
    wstring dir, computer;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; i++) {
        wstring a = argv[i], v;
        if (size_t e = a.find(L'='); e != wstring::npos) { v = a.substr(e + 1); a.resize(e); }
        if (a == L"--install") install = true;
        else if (a == L"--remove") remove = true;
        else if (a == L"--update") update = true;
        else if (a == L"--no-look") look = false;
        else if (a == L"--child") child = true;  // started by an older setup, whose window is open and waits
        else if (a == L"--window") window = true;
        else if (a == L"--background") window = background = true;
        else if (a == L"--autostart") g_autostart = true;
        else if (a == L"--no-launch") g_launch = false;
        else if (a == L"--dir" && !v.empty()) dir = v;
        else if (a == L"--lang" && (v == L"en" || v == L"tr")) g_turkish = v == L"tr";
        else if (a == L"--test-root" && !v.empty()) { wchar_t full[MAX_PATH]; GetFullPathNameW(v.c_str(), MAX_PATH, full, nullptr); g_places.testRoot = full; g_places.suffix = L"Test"; }
        else if (a == L"--test-computer" && (v == L"arm64" || v == L"x64")) computer = v;
        else { Print(kHelp); return a == L"--help" ? 0 : 2; }
    }
    if (!g_places.testRoot.empty()) { g_launch = false; if (!computer.empty()) g_places.arm = computer == L"arm64"; }  // a trial never starts the app
#ifdef PEBBLE_TEST
    // The test build installs the test build of the app, next to its settings, and only starts it on a hidden desktop.
    if (wchar_t own[MAX_PATH]{}; g_places.testRoot.empty()) {
        wchar_t desk[64]{};
        DWORD n = 0;
        GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desk, sizeof(desk), &n);
        if (!GetEnvironmentVariableW(L"PEBBLE_TEST_DIR", own, MAX_PATH) || !*desk || !_wcsicmp(desk, L"Default")) return 9;
        g_places.data = own;
        g_places.testRoot = g_places.data + L"\\setup";
        g_places.suffix = L"Test";
    }
#endif
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_target = dir.empty() ? g_places.DefaultFolder() : dir;
    g_installed = Package::Installed(g_places);
    if (!g_installed.empty() && dir.empty()) g_target = g_installed;

    HANDLE one = child ? nullptr : CreateMutexW(nullptr, FALSE, g_places.testRoot.empty() ? L"Local\\PebbleShellAppSetup" : L"Local\\PebbleShellAppSetupTest");
    DWORD got = one ? WaitForSingleObject(one, 3000) : WAIT_FAILED;
    if (!child && got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) {
        if (HWND w = FindWindowW(L"PebbleShellAppSetup", nullptr)) SetForegroundWindow(w);
        return 1;
    }
    if (update) {
        // Started by the running app after the click on its card. It never goes back to an older version, and if anything
        // fails the old files are back in place (see PutFiles) and the old app is started again; it then tells the user.
        if (g_installed.empty() || Package::ReleaseNumber(Package::InstalledVersion(g_places)) > Package::ReleaseNumber(SETUP_VERSION)) return 1;
        g_target = g_installed;
        g_autostart = Package::StartsWithWindows(g_places);
        try { Install(); }
        catch (const Failure& f) {
            Print(f.text);
            StartApp(g_installed, L"--update-failed");
            return 1;
        }
        return 0;
    }
    bool console = (install || remove) && !window;
    if (!console) return Window(background, look);
    try {
        if (install) Install();
        else {
            if (g_installed.empty()) { Print(L"Pebble Shell is not installed."); return 1; }
            Remove();
        }
        Print(L"done");
        return 0;
    } catch (const Failure& f) {
        Print(f.text);
        return 1;
    }
}
