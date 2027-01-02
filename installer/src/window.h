// The window, drawn like Pebble Shell's own settings window. The controls are still real
// Windows buttons and labels, so the keyboard and screen readers keep working.
// Included by setup.cpp.
// SPDX-License-Identifier: GPL-3.0-only

HWND g_cap, g_x;
HFONT g_semi;
HBRUSH g_windowBrush, g_panelBrush;
look::Canvas g_canvas;
look::Scheme g_look;
wstring g_face = L"Segoe UI";
bool g_confirm = false, g_shield = false;
int g_progress = 0;       // -1: moving
float g_shown = 0;        // what the bar shows now
std::map<HWND, float> g_hover;  // 0 to 1

// The newest release on GitHub.
enum class Up { Off, Looking, Newer, Newest, Failed, Fetching };
Up g_up = Up::Off;
wstring g_upTag, g_upNote;  // the newer release; why there is no answer or the download failed
bool g_offer = false;       // the window offers the newer release now
volatile LONG g_stopFetch = 0;

bool NeedsShield(HWND b) { return g_shield && (b == g_remove || b == g_alt || (b == g_main && !g_offer)); }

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
    for (HFONT f : {g_font, g_semi, g_big}) if (f) DeleteObject(f);
    auto make = [](int px, int weight) { return CreateFontW(-Px(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_face.c_str()); };
    g_font = make(14, FW_NORMAL);
    g_semi = make(14, FW_SEMIBOLD);
    g_big = make(21, FW_SEMIBOLD);
    for (HWND w : {g_body, g_status}) SendMessageW(w, WM_SETFONT, (WPARAM)g_font, TRUE);
    for (HWND w : {g_main, g_remove, g_close, g_cap, g_alt}) SendMessageW(w, WM_SETFONT, (WPARAM)g_semi, TRUE);
    SendMessageW(g_title, WM_SETFONT, (WPARAM)g_big, TRUE);
}

void LoadLook() {
    g_look = look::Orchid();
    g_face = HasFont(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    g_windowBrush = CreateSolidBrush(g_look.window.rgb());
    g_panelBrush = CreateSolidBrush(g_look.panel.rgb());
    COLORREF border = g_look.border.rgb();
    DWORD round = 2;
    DwmSetWindowAttribute(g_wnd, 33 /* corners */, &round, sizeof round);
    DwmSetWindowAttribute(g_wnd, 34 /* border color */, &border, sizeof border);
    Fonts();
}

wstring TextOf(HWND w) {
    wchar_t b[200];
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
    return std::max(Px(104), (int)z.cx + Px(44) + (NeedsShield(b) ? Px(22) : 0));
}

RECT Panel() {
    RECT c;
    GetClientRect(g_wnd, &c);
    return {Px(14), Px(56), c.right - Px(14), c.bottom - Px(72)};
}

void Layout() {
    RECT c, p = Panel();
    GetClientRect(g_wnd, &c);
    int l = p.left + Px(22), r = p.right - Px(22), h = Px(40), y = c.bottom - Px(56);
    MoveWindow(g_cap, Px(60), Px(18), c.right - Px(120), Px(22), TRUE);
    MoveWindow(g_x, c.right - Px(48), Px(10), Px(36), Px(36), TRUE);
    MoveWindow(g_title, l + Px(62), p.top + Px(30), r - l - Px(62), Px(32), TRUE);
    MoveWindow(g_body, l, p.top + Px(86), r - l, p.bottom - p.top - Px(86) - Px(54), TRUE);
    MoveWindow(g_status, l, p.bottom - Px(50), r - l, Px(20), TRUE);
    MoveWindow(g_bar, l, p.bottom - Px(24), r - l, Px(6), TRUE);
    int x = c.right - Px(14), b = ButtonWidth(g_close);
    MoveWindow(g_close, x -= b, y, b, h, TRUE);
    b = ButtonWidth(g_main);
    MoveWindow(g_main, x -= b + Px(8), y, b, h, TRUE);
    b = ButtonWidth(g_alt);
    MoveWindow(g_alt, x -= b + Px(8), y, b, h, TRUE);
    MoveWindow(g_remove, Px(14), y, ButtonWidth(g_remove), h, TRUE);
    InvalidateRect(g_wnd, nullptr, TRUE);
}

void DrawButton(const DRAWITEMSTRUCT& d) {
    float w = (float)d.rcItem.right, h = (float)d.rcItem.bottom;
    bool off = d.itemState & ODS_DISABLED, down = d.itemState & ODS_SELECTED;
    auto& k = g_look;
    g_canvas.Paint(d.hDC, d.rcItem.right, d.rcItem.bottom, [&] {
        g_canvas.Clear(k.window);
        D2D1_RECT_F r{0, 0, w, h};
        float tint = down ? 0.15f : 0.08f * g_hover[d.hwndItem];
        if (d.hwndItem == g_x) {
            if (!off) g_canvas.Fill(r, h / 2, k.text.alpha(tint));
            g_canvas.Cross(w / 2, h / 2, (float)Px(5), k.text.alpha(off ? 0.3f : 1), Px(16) / 10.f);
        } else {
            bool main = d.hwndItem == g_main;
            look::Col base = !main ? k.chip : g_confirm ? k.error : k.primary, ink = !main ? k.onChip : g_confirm ? k.onError : k.onPrimary;
            if (off) { base = k.text.alpha(0.1f); ink = k.text.alpha(0.38f); }
            g_canvas.Fill(r, h / 2, off ? base : look::Mix(ink, base, tint));
            if (NeedsShield(d.hwndItem)) {  // Windows will ask for permission
                g_canvas.Text(L"\xEA18", L"Segoe Fluent Icons", (float)Px(15), 400, {(float)Px(18), 0, (float)Px(34), h}, ink);
                r.left += Px(22);
            }
            g_canvas.Text(TextOf(d.hwndItem), g_face.c_str(), (float)Px(14), 600, r, ink);
        }
        if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT))
            g_canvas.Stroke({0, 0, w, h}, h / 2, k.text, (float)Px(2));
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
                float a = 0, b = cw * g_shown / 100;
                if (g_progress < 0) {
                    float t = (GetTickCount() % 1600) / 1600.f, s = t * t * (3 - 2 * t);
                    a = std::max(0.f, (s * 1.35f - 0.35f) * cw);
                    b = std::min(cw, s * 1.35f * cw);
                }
                if (b - a > 1) g_canvas.Fill({a, 0, std::max(b, a + ch), ch}, ch / 2, g_look.primary);
            });
            EndPaint(h, &ps);
            return 0;
        }
    }
    return DefWindowProcW(h, m, w, l);
}

void ShowState() {
    if (g_task != Task::None || g_finished || g_up == Up::Fetching) return;
    g_confirm = false;
    g_found = g_setup->Detect();
    wstring version = PEBBLE_RELEASE, text, title;
    bool ready = g_found.state == State::Ready, installed = ready && !g_found.installedDll.empty(), site = g_found.state == State::NoWindhawk, tools = g_found.state == State::NoTools;
    // A newer release, unless that one (or a newer one) is installed already.
    g_offer = ready && g_up == Up::Newer && !(installed && Installer::CompareReleases(g_found.installedRelease, g_upTag) >= 0);
    if (g_offer) {
        title = L"Pebble Shell " + g_upTag + T(L" is out", L" çıktı");
        text = T(L"•  This file has ", L"•  Bu dosyada ") + version + T(L". The setup of ", L" var. ") + g_upTag +
               T(L" is downloaded from GitHub, its SHA-256 and version are checked, and then it installs.\n",
                 L" kurulumu GitHub'dan indirilir, SHA-256'sı ve sürümü denetlenir, sonra o kurar.\n");
        if (installed) text += T(L"•  Installed now: ", L"•  Şu an kurulu: ") + g_found.installedRelease + L"\n";
        text += T(L"•  Your settings stay. Only new settings are added.\n", L"•  Ayarlarınız kalır. Yalnızca yeni ayarlar eklenir.\n");
        text += T(L"•  Or install ", L"•  Ya da bu dosyadaki ") + version + T(L" from this file, without going online.", L" sürümünü internete çıkmadan kurun.");
    } else if (!ready) {
        title = site ? T(L"Windhawk comes first", L"Önce Windhawk gerekli") : tools ? T(L"Windhawk needs its development tools", L"Windhawk'ın geliştirme araçları gerekli") : T(L"This computer is not supported", L"Bu bilgisayar desteklenmiyor");
        text = g_found.message;
    } else {
        int order = installed ? g_found.installedOrder : -1;
        title = order == 0 ? L"Pebble Shell " + version + T(L" is installed already", L" zaten kurulu")
              : order > 0  ? wstring(T(L"A newer Pebble Shell is installed", L"Daha yeni bir Pebble Shell kurulu"))
              : wstring(installed ? T(L"Update to Pebble Shell ", L"Güncelle: Pebble Shell ") : T(L"Install Pebble Shell ", L"Kur: Pebble Shell ")) + version;
        text = g_up == Up::Failed ? L"•  " + g_upNote + L"\n" : wstring();
        if (installed) text += T(L"•  Installed now: ", L"•  Şu an kurulu: ") + g_found.installedRelease + L"\n";
        if (g_found.stale) text += T(L"•  It was compiled for the Windhawk you had before. Windhawk 2 needs it compiled again.\n", L"•  Önceki Windhawk için derlenmişti. Windhawk 2 için yeniden derlenmesi gerekiyor.\n");
        if (order == 0) text +=T(L"•  You can install it again, for example to repair it.\n", L"•  Örneğin onarmak için yeniden kurabilirsiniz.\n");
        if (order > 0) text += T(L"•  This setup has the older ", L"•  Bu kurulumdaki sürüm daha eski: ") + version + L"\n";
        text += T(L"•  The code is compiled on this computer, in a few minutes.\n", L"•  Kod bu bilgisayarda derlenir, birkaç dakika sürer.\n");
        text += installed ? T(L"•  Your settings stay. Only new settings are added.\n", L"•  Ayarlarınız kalır. Yalnızca yeni ayarlar eklenir.\n") : L"";
        text += T(L"•  If something goes wrong, everything is put back as it was.\n", L"•  Bir sorun çıkarsa her şey eski haline döner.\n");
        text += T(L"•  Windhawk restarts at the end.", L"•  Sonunda Windhawk yeniden başlar.");
        if (g_found.localCopyOn) text += T(L"\n•  The copy you pasted into Windhawk is turned off, and its settings are taken over.", L"\n•  Windhawk'a elle yapıştırdığınız kopya kapatılır, ayarları alınır.");
        if (g_found.interrupted) text += T(L"\n•  The last setup was interrupted. It is undone first.", L"\n•  Önceki kurulum yarıda kalmış. Önce o geri alınır.");
        wstring other = g_setup->Conflicts(g_found);
        if (!other.empty()) text += T(L"\n\nTurn these off in Windhawk, they do the same job: ", L"\n\nŞunları Windhawk'ta kapatın, aynı işi yapıyorlar: ") + other;
    }
    SetWindowTextW(g_title, title.c_str());
    SetWindowTextW(g_body, text.c_str());
    wstring status = ready ? L"Windhawk " + g_found.version : L"";
    if (ready && g_up == Up::Looking) status += T(L"  ·  Looking for a newer version on GitHub…", L"  ·  GitHub'da daha yeni sürüm aranıyor…");
    if (ready && (g_up == Up::Newest || (g_up == Up::Newer && !g_offer))) status += T(L"  ·  No newer version on GitHub", L"  ·  GitHub'da daha yeni sürüm yok");
    SetWindowTextW(g_status, status.c_str());
    SetText(g_alt, T(L"Install ", L"Kur: ") + version);
    ShowWindow(g_alt, g_offer ? SW_SHOW : SW_HIDE);
    SetText(g_main, g_offer ? T(L"Get ", L"İndir: ") + g_upTag : site ? T(L"Open windhawk.net", L"windhawk.net'i aç") : tools ? T(L"Open Windhawk", L"Windhawk'ı aç") : !installed ? T(L"Install", L"Kur") : g_found.installedOrder == 0 ? T(L"Install again", L"Yeniden kur") : g_found.installedOrder > 0 ? T(L"Install anyway", L"Yine de kur") : T(L"Update", L"Güncelle"));
    SetText(g_close, T(L"Close", L"Kapat"));
    EnableWindow(g_main, ready || site || tools);
    // Waiting for the development tools: look again every 3 seconds, and go on as soon as they are there.
    if (g_wnd) tools ? (void)SetTimer(g_wnd, 10, 3000, nullptr) : (void)KillTimer(g_wnd, 10);
    g_shield = ready && !g_opt.test && !Elevated();
    ShowWindow(g_remove, installed || (tools && !g_found.installedDll.empty()) ? SW_SHOW : SW_HIDE);
    ShowWindow(g_main, SW_SHOW);  // hidden while downloading
    ShowWindow(g_bar, SW_HIDE);
    Layout();
}

struct Result { bool ok; wstring text; };

DWORD WINAPI Worker(void*) {
    auto r = new Result{true, {}};
    try { g_task == Task::Install ? g_setup->Install() : g_setup->Remove(); }
    catch (const Failure& f) { *r = {false, Explain(f)}; }
    catch (const std::exception& e) { *r = {false, wstring(T(L"Unexpected error: ", L"Beklenmeyen hata: ")) + wstring(e.what(), e.what() + strlen(e.what()))}; }
    PostMessageW(g_wnd, WM_FINISHED, 0, (LPARAM)r);
    return 0;
}

void AskRemove() {
    g_confirm = true;
    g_offer = false;
    SetWindowTextW(g_title, T(L"Remove Pebble Shell?", L"Pebble Shell kaldırılsın mı?"));
    SetWindowTextW(g_body, T(L"Pebble Shell and its settings are deleted.\n\nWindhawk and your other mods stay.",
                             L"Pebble Shell ve ayarları silinir.\n\nWindhawk ve diğer modlarınız kalır."));
    SetWindowTextW(g_status, L"");
    SetText(g_main, T(L"Remove", L"Kaldır"));
    SetText(g_close, T(L"Go back", L"Vazgeç"));
    ShowWindow(g_remove, SW_HIDE);
    ShowWindow(g_alt, SW_HIDE);
    Layout();
    SetFocus(g_close);
}

void Start(Task t) {
    if (!g_opt.test && !Elevated()) {
        wchar_t self[32768];
        GetModuleFileNameW(nullptr, self, ARRAYSIZE(self));
        wstring args = wstring(t == Task::Install ? L"--start=install" : L"--start=remove") + (g_turkish ? L" --lang=tr" : L" --lang=en");
        SHELLEXECUTEINFOW e{sizeof e};
        e.hwnd = g_wnd;
        e.lpVerb = L"runas";
        e.lpFile = self;
        e.lpParameters = args.c_str();
        e.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&e)) DestroyWindow(g_wnd);
        else SetWindowTextW(g_status, T(L"Windows did not give permission. Nothing was changed.", L"Windows izin vermedi. Hiçbir şey değiştirilmedi."));
        return;
    }
    g_confirm = g_shield = false;
    g_task = t;
    g_progress = -1;
    SetWindowTextW(g_title, t == Task::Install ? T(L"Installing Pebble Shell", L"Pebble Shell kuruluyor") : T(L"Removing Pebble Shell", L"Pebble Shell kaldırılıyor"));
    ShowWindow(g_main, SW_HIDE);
    ShowWindow(g_remove, SW_HIDE);
    ShowWindow(g_alt, SW_HIDE);
    ShowWindow(g_bar, SW_SHOWNA);
    SetText(g_close, T(L"Cancel", L"İptal"));
    Layout();
    CloseHandle(CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr));
}

void Finished(Result* r) {
    bool removed = g_task == Task::Remove;
    g_task = Task::None;
    g_finished = true;
    g_progress = 100;
    if (!r->ok) ShowWindow(g_bar, SW_HIDE);
    wstring text = !r->ok ? r->text + L"\n\n" + T(L"Log: ", L"Günlük: ") + g_setup->LogPath()
        : removed ? T(L"Windhawk and your other mods are still there. Files that are still in use go when Windows restarts.",
                      L"Windhawk ve diğer modlarınız duruyor. Hâlâ kullanılan dosyalar Windows yeniden başlayınca silinir.")
                  : T(L"Programs that are open now change when you open them again. You can find its settings in Windhawk.",
                      L"Şu an açık olan programlar yeniden açılınca değişir. Ayarlarını Windhawk'ta bulabilirsiniz.");
    SetWindowTextW(g_title, !r->ok ? T(L"Not completed", L"Tamamlanmadı") : removed ? T(L"Pebble Shell was removed", L"Pebble Shell kaldırıldı") : (wstring(L"Pebble Shell ") + PEBBLE_RELEASE + T(L" is on", L" açıldı")).c_str());
    SetWindowTextW(g_body, text.c_str());
    SetWindowTextW(g_status, r->ok ? T(L"Done.", L"Bitti.") : L"");
    SetText(g_close, T(L"Close", L"Kapat"));
    EnableWindow(g_close, TRUE);
    EnableWindow(g_x, TRUE);
    Layout();
    if (GetForegroundWindow() == g_wnd) SetFocus(g_close);
    delete r;
}

// ---------------------------------------------------------------- the newest release

DWORD WINAPI Looker(void*) {
    auto c = new latest::Check(latest::FindLatest());
    if (!PostMessageW(g_wnd, WM_LATEST, 0, (LPARAM)c)) delete c;
    return 0;
}

void Looked(latest::Check* c) {
    if (g_up == Up::Looking) {
        KillTimer(g_wnd, 9);
        if (c->order == -2) {
            g_up = Up::Failed;
            g_upNote = c->problem + T(L" Could not look for a newer version.", L" Daha yeni sürüm aranamadı.");
        } else {
            g_up = c->order > 0 ? Up::Newer : Up::Newest;
            g_upTag = c->tag;
        }
        if (!g_confirm) ShowState();  // the removal question stays; the news shows on going back
    }
    delete c;
}

struct Got { bool ok = false, cancelled = false; latest::Fetched f; wstring problem; };

DWORD WINAPI Fetcher(void*) {
    auto r = new Got;
    try {
        r->f = latest::Fetch(g_upTag, Elevated(), [](size_t sofar, size_t total) {
            PostMessageW(g_wnd, WM_FETCHSTEP, (WPARAM)sofar, (LPARAM)total);
            return !g_stopFetch;
        });
        r->ok = true;
    } catch (const Failure& f) { r->problem = Explain(f); r->cancelled = f.cancelled; }
    catch (const std::exception&) { r->problem = T(L"The download was not completed.", L"İndirme tamamlanmadı."); }
    PostMessageW(g_wnd, WM_FETCHED, 0, (LPARAM)r);
    return 0;
}

void StartFetch() {
    g_up = Up::Fetching;
    g_stopFetch = 0;
    g_progress = -1;
    g_shown = 0;
    SetWindowTextW(g_title, (wstring(T(L"Downloading Pebble Shell ", L"İndiriliyor: Pebble Shell ")) + g_upTag).c_str());
    SetWindowTextW(g_body, (T(L"From github.com/anlyetim/pebble-shell, release ", L"Kaynak: github.com/anlyetim/pebble-shell, sürüm ") + g_upTag +
                            T(L".\n\nIts SHA-256 and version are checked before it starts. Nothing is installed until then.",
                              L".\n\nBaşlamadan önce SHA-256'sı ve sürümü denetlenir. O zamana kadar hiçbir şey kurulmaz.")).c_str());
    SetWindowTextW(g_status, T(L"Connecting…", L"Bağlanıyor…"));
    for (HWND b : {g_main, g_alt, g_remove}) ShowWindow(b, SW_HIDE);
    ShowWindow(g_bar, SW_SHOWNA);
    SetText(g_close, T(L"Cancel", L"İptal"));
    Layout();
    SetFocus(g_close);
    CloseHandle(CreateThread(nullptr, 0, Fetcher, nullptr, 0, nullptr));
}

void FetchStep(size_t sofar, size_t total) {
    if (g_up != Up::Fetching) return;
    g_progress = total ? (int)(sofar * 100 / total) : -1;
    wchar_t b[120];
    swprintf(b, ARRAYSIZE(b), total ? T(L"Downloading…  %.1f of %.1f MB", L"İndiriliyor…  %.1f / %.1f MB") : T(L"Downloading…  %.1f MB", L"İndiriliyor…  %.1f MB"),
             sofar / 1048576.0, total / 1048576.0);
    SetWindowTextW(g_status, b);
}

void Fetched(Got* r) {
    g_up = Up::Failed;
    wstring rest = T(L" You can install ", L" Bu dosyadaki ") + wstring(PEBBLE_RELEASE) + T(L" from this file instead.", L" sürümünü kurabilirsiniz.");
    if (r->ok) {
        try {
            CloseHandle(latest::Launch(r->f, g_forward, false));
            delete r;
            DestroyWindow(g_wnd);  // the newer installer goes on
            return;
        } catch (const Failure& f) { r->problem = Explain(f); }
    }
    g_upNote = (r->cancelled ? wstring(T(L"Download cancelled.", L"İndirme iptal edildi.")) : r->problem) + rest;
    delete r;
    ShowState();
    SetFocus(g_main);
}

void MainButton() {
    if (!IsWindowEnabled(g_main) || g_task != Task::None || g_finished || g_up == Up::Fetching) return;
    if (g_offer && !g_confirm) StartFetch();
    else if (g_found.state == State::NoWindhawk) ShellExecuteW(g_wnd, L"open", L"https://windhawk.net/", nullptr, nullptr, SW_SHOWNORMAL);
    else if (g_found.state == State::NoTools) {
        // Windhawk's own window, started like from the Start menu. In trial mode only what is named.
        if (g_opt.test) SetWindowTextW(g_status, (L"trial mode: would open " + g_found.exe).c_str());
        else ShellExecuteW(g_wnd, L"open", g_found.exe.c_str(), nullptr, g_found.dir.c_str(), SW_SHOWNORMAL);
    }
    else if (g_found.state == State::Ready) Start(g_confirm ? Task::Remove : Task::Install);
}

LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_COMMAND: {
            int id = LOWORD(w);
            if (id == IDOK) {  // Enter: the button with the focus, otherwise the main one
                HWND f = GetFocus();
                id = f == g_remove || f == g_close || f == g_x || f == g_alt ? GetDlgCtrlID(f) : IDC_MAIN;
            }
            if (id == IDC_MAIN) MainButton();
            else if (id == IDC_ALT && g_offer && g_task == Task::None && !g_finished && g_up != Up::Fetching) Start(Task::Install);
            else if (id == IDC_REMOVE && g_task == Task::None && !g_finished && !g_found.installedDll.empty()) AskRemove();
            else if (id == IDC_X || id == IDC_CLOSE || id == IDCANCEL) {
                if (g_confirm && id != IDC_X) ShowState();
                else SendMessageW(h, WM_CLOSE, 0, 0);
            }
            return 0;
        }
        case WM_ACTIVATE:
            // Back from the browser: Windhawk may be there now.
            if (LOWORD(w) != WA_INACTIVE && g_close && (g_found.state == State::NoWindhawk || g_found.state == State::NoTools)) ShowState();
            break;
        case WM_STEP: {
            auto s = (wstring*)l;
            if (g_task != Task::None) {
                g_progress = (int)w;
                SetWindowTextW(g_status, s->c_str());
                EnableWindow(g_close, g_setup->CanCancel());
                EnableWindow(g_x, g_setup->CanCancel());
            }
            delete s;
            return 0;
        }
        case WM_FINISHED: Finished((Result*)l); return 0;
        case WM_LATEST: Looked((latest::Check*)l); return 0;
        case WM_FETCHSTEP: FetchStep((size_t)w, (size_t)l); return 0;
        case WM_FETCHED: Fetched((Got*)l); return 0;
        case WM_TIMER:
            if (w == 10) {
                if (g_found.state == State::NoTools && g_task == Task::None && !g_finished) ShowState();
                else KillTimer(h, 10);
                return 0;
            }
            if (w == 9 && g_up == Up::Looking) {  // no answer in time: go on without it
                KillTimer(h, 9);
                g_up = Up::Failed;
                g_upNote = T(L"No answer from GitHub in 6 seconds. Could not look for a newer version.", L"GitHub 6 saniyede yanıt vermedi. Daha yeni sürüm aranamadı.");
                if (!g_confirm) ShowState();  // the removal question stays; the news shows on going back
            }
            return 0;
        case WM_CLOSE:
            if (g_up == Up::Fetching) {
                InterlockedExchange(&g_stopFetch, 1);
                SetWindowTextW(g_status, T(L"Cancelling…", L"İptal ediliyor…"));
                return 0;
            }
            if (g_task != Task::None) {
                if (g_setup->CanCancel()) { g_setup->Cancel(); EnableWindow(g_close, FALSE); EnableWindow(g_x, FALSE); }
                return 0;
            }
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
            SetBkMode((HDC)w, OPAQUE);
            SetBkColor((HDC)w, (c == g_cap ? g_look.window : g_look.panel).rgb());
            SetTextColor((HDC)w, (c == g_status ? g_look.faint : c == g_body ? g_look.soft : g_look.text).rgb());
            return (LRESULT)(c == g_cap ? g_windowBrush : g_panelBrush);
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT c, p = Panel();
            GetClientRect(h, &c);
            g_canvas.Paint(dc, c.right, c.bottom, [&] {
                g_canvas.Clear(g_look.window);
                g_canvas.Fill({(float)p.left, (float)p.top, (float)p.right, (float)p.bottom}, (float)Px(17), g_look.panel);
                g_canvas.Logo((float)p.left + Px(45), (float)p.top + Px(45), (float)Px(46), g_look.primary);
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

int Window(Task start, bool background) {
    if (!g_canvas.Init()) throw Failure{T(L"The window could not be drawn (Direct2D).", L"Pencere çizilemedi (Direct2D).")};
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc = Proc;
    c.hInstance = g_app;
    c.hIcon = LoadIconW(g_app, MAKEINTRESOURCEW(1));
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpszClassName = L"PebbleShellSetup";
    RegisterClassExW(&c);
    WNDCLASSEXW b{sizeof b};
    b.lpfnWndProc = BarProc;
    b.hInstance = g_app;
    b.lpszClassName = L"PebbleShellSetupBar";
    RegisterClassExW(&b);
    g_dpi = g_opt.testDpi ? g_opt.testDpi : GetDpiForSystem();
    int cx = Px(560), cy = Px(440);
    const wchar_t* name = T(L"Pebble Shell Windhawk Installer", L"Pebble Shell Windhawk Installer");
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
    g_status = child(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, 0);
    g_bar = child(b.lpszClassName, L"", 0, 0);
    g_remove = child(L"BUTTON", T(L"Remove", L"Kaldır"), WS_TABSTOP | BS_OWNERDRAW, IDC_REMOVE);
    g_main = child(L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, IDC_MAIN);
    g_close = child(L"BUTTON", L"", WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, IDC_CLOSE);
    g_x = child(L"BUTTON", T(L"Close window", L"Pencereyi kapat"), WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, IDC_X);
    g_alt = child(L"BUTTON", L"", WS_TABSTOP | BS_OWNERDRAW, IDC_ALT);
    LoadLook();
    // The window comes at once; the answer about the newest release follows.
    if (g_checkLatest && start == Task::None) {
        g_up = Up::Looking;
        SetTimer(g_wnd, 9, latest::kWaitMs, nullptr);
        CloseHandle(CreateThread(nullptr, 0, Looker, nullptr, 0, nullptr));
    }
    ShowState();
    SetWindowPos(g_wnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    Layout();
    ShowWindow(g_wnd, background ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
    if (!background) SetFocus(g_main);
    // The question about removing was already answered before Windows asked for permission.
    if (start != Task::None && g_found.state == State::Ready) Start(start);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(g_wnd, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
