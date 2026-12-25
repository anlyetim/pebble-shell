// Test build only: pictures of the panels and commands for tests/desk.cpp. Part of app.cpp.

namespace PebbleApp {
bool g_dump = false;
int g_dumped = 0;
uint32_t g_osdPixel[2];  // of the indicator as drawn (alpha, red, green, blue): on its background, and just inside its corner
int g_barFrames = 0;     // how often a bar was drawn
void Presenting(void* chain, int kind, HWND window) {
    g_barFrames += kind == (int)Kind::Bar;
    if (!g_dump) return;
    ComPtr<ID3D11Texture2D> back, copy;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(((IDXGISwapChain1*)chain)->GetBuffer(0, IID_PPV_ARGS(&back)))) return;
    D3D11_TEXTURE2D_DESC d;
    back->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = d.MiscFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(G.d3d->CreateTexture2D(&d, nullptr, &copy))) return;
    G.d3d->GetImmediateContext(&context);
    context->CopyResource(copy.Get(), back.Get());
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &m))) return;
    if (kind == (int)Kind::Osd) {
        const float u = g_osd ? g_osd->S() : 1;
        auto at = [&](float x, float y) { return *(uint32_t*)((BYTE*)m.pData + std::clamp<int>(int(y), 0, d.Height - 1) * m.RowPitch + 4 * std::clamp<int>(int(x), 0, d.Width - 1)); };
        g_osdPixel[0] = at(17 * u, d.Height / 2.f);
        g_osdPixel[1] = at(15 * u, 15 * u);
    }
    Gdiplus::Bitmap picture(d.Width, d.Height, m.RowPitch, PixelFormat32bppPARGB, (BYTE*)m.pData), flat(d.Width, d.Height, PixelFormat24bppRGB);
    Gdiplus::Graphics g(&flat);
    g.Clear(Gdiplus::Color(70, 90, 110));
    g.DrawImage(&picture, 0, 0, d.Width, d.Height);
    CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    flat.Save(Fmt(L"%ls\\shot-%d-%llx.png", DataFolder().c_str(), kind, (unsigned long long)(ULONG_PTR)window).c_str(), &png, nullptr);
    context->Unmap(copy.Get(), 0);
    g_dumped++;
}
LRESULT TestCommand(WPARAM what, LPARAM v) {
    if (what == CmdCount) {
        int n = 0;
        for (auto& s : g_surfaces) n += s->shown;
        return MAKELONG(n, g_surfaces.size());
    }
    if (what == CmdDump) {
        g_dump = true;
        g_dumped = 0;
        for (auto& s : g_surfaces) if (s->shown) RenderSurface(*s);
        g_dump = false;
        return g_dumped;
    }
    if (what == 103 || what == 104) {  // of one workspace: how many windows, whether it is shown
        PollTiling();
        if (v < 0 || v >= (LPARAM)g_tiling.ws.size()) return -1;
        return what == 103 ? LRESULT(g_tiling.ws[v].wins.size()) : g_tiling.ws[v].shown;
    }
    if (what == CmdPanel) switch (v) {
        case 1: ToggleOverview(0); return 1;
        case 2: ToggleSidebar(0); return 1;
        case 3: S.sessionOpen ? CloseSession() : OpenSession(); return 1;
        case 4: SS.open ? CloseSettings() : OpenSettings(); return 1;
        case 5: ToggleRun(0); return 1;
        case 6: ToggleEmoji(0); return 1;
        case 7: TogglePopup(PopKind::Media, 0, R(400, 0, 200, 40)); return 1;
        case 8: ShowOsd(0); return 1;
        case 9: AltTabMessage(AltStep, 1); return 1;
        case 10: AltHide(); return 1;
        case 11: TogglePopup(PopKind::Clock, 0, R(900, 0, 120, 40)); return 1;
        case 12: ApplyNightLight(true); SaveStates(); return S.nightLight;
        case 13: SS.page = int(SettingsPages(SS.advanced).size()) - 1; if (g_settings) g_settings->dirty = true; return 1;
        case 14: SetOverride(L"innerGap", L"24", true); return 1;
        case 15: { auto s = ExportProfile(); TestWorld::Put(TestWorld::File(L"profile.json"), s.data(), s.size()); return LRESULT(s.size()); }
        case 16: { std::string s; return ReadAll(TestWorld::File(L"import.json"), s) && ImportProfile(s, true); }
        case 17: { volatile int* p = nullptr; *p = 1; return 0; }
        case 18: SS.welcome = false; return 1;
        case 19: return SettingsPages(true).size();
        case 20: SetOverride(L"hideTaskbar", L"1", true); ApplyConfigChange(); return 1;
        case 21: return g_shared.access;
        case 22: SetDnd(!g_dnd); return 1;
        case 23: PollTray(); return LRESULT(g_tray.size());
        case 24: if (g_tray.empty()) return 0; TrayClick(g_tray[0], false, {1, 1}); return 1;
        case 25: return BoolSetting(L"windowsDnd", true);
        case 32: SetOverride(L"appThemeTaskmgr", L"1", true); ApplyConfigChange(); return 1;
        case 27: return OwnsQuiet();
        case 29: { ICONINFO i{}; bool ok = !g_tray.empty() && GetIconInfo(g_tray[0].icon, &i); if (ok) { DeleteObject(i.hbmColor); DeleteObject(i.hbmMask); } return ok; }
        case 30: SS.page = 1; if (g_settings) g_settings->dirty = true; return 1;
        case 31: SS.page = 5; if (g_settings) g_settings->dirty = true; return 1;
        case 33: SetOverride(L"gestures", L"1", true); ApplyConfigChange(); return C.gestures;
        case 34: SetOverride(L"gestures", L"0", true); ApplyConfigChange(); return !C.gestures;
        case 35: SetOverride(L"transparentMode", L"1", true); ApplyConfigChange(); return C.transparentMode;
        case 36: { auto s = Utf8(ProblemReport()); TestWorld::Put(TestWorld::File(L"report.txt"), s.data(), s.size()); return LRESULT(s.size()); }
        case 37: {  // "name = value" lines of set.txt, as if chosen in the settings
            std::string s;
            if (!ReadAll(TestWorld::File(L"set.txt"), s)) return 0;
            int n = 0;
            for (size_t a = 0, b; a < s.size(); a = b + 1) {
                b = std::min(s.find('\n', a), s.size());
                auto line = Trim(Wide(std::string_view(s).substr(a, b - a)));
                size_t eq = line.find(L" = ");
                if (eq == line.npos) continue;
                auto value = line.substr(eq + 3);
                SetOverride(line.substr(0, eq).c_str(), value, value.find_first_not_of(L"0123456789") == value.npos);
                n++;
            }
            ApplyConfigChange();
            return n;
        }
        case 38: {  // the middle of the desktop's picture as glass got it: 1 and its color, 0 without one
            std::lock_guard g(PebbleBehind::lock);
            auto& d = PebbleBehind::desk;
            return d.soft.empty() || d.clear.empty() ? 0 : LRESULT(0x1000000 | (d.soft[size_t(d.h / 2) * d.w + d.w / 2] & 0xffffff));
        }
        case 39: {  // as left behind when the process ends in just the wrong moment
            Wh_SetStringValue(kQuiet, Fmt(L"%ld 1 250", BootMinute()).c_str());
            SystemParametersInfoW(SPI_SETACTIVEWNDTRKZORDER, 0, nullptr, 0);
            SystemParametersInfoW(SPI_SETACTIVEWNDTRKTIMEOUT, 0, nullptr, 0);
            SystemParametersInfoW(SPI_SETACTIVEWINDOWTRACKING, 0, (void*)TRUE, 0);
            return 1;
        }
        case 40: U.next = GetTickCount64(); Storage().SetText(kLooked, L""); Tick(); return U.looking;   // as if a day had passed
        case 41: return LRESULT(U.stage) | (U.open ? 16 : 0) | (U.looking ? 32 : 0) | (U.wanted ? 64 : 0);
        case 42: return U.card && U.card->shown ? (LRESULT)U.card->hwnd : 0;
        case 43: return U.next > GetTickCount64() ? LRESULT((U.next - GetTickCount64()) / 1000) : 0;
        case 44: return g_sidebar && g_sidebar->shown ? (LRESULT)g_sidebar->hwnd : 0;
        case 45: return LRESULT(S.notes.size()) | (g_dnd ? 0x10000 : 0);
        case 46: return MAKELONG(int(g_listRight - 28 * g_listUnit), int(g_listBottom - 18 * g_listUnit));  // the middle of the Clear button
        case 47: return MAKELONG(int(g_listLeft + 28 * g_listUnit), int(g_listBottom - 18 * g_listUnit));   // of the do not disturb button
        case 48: DismissNotes({}, true); return 1;
        case 50: ShowOsd(0); return 1;
        case 51: ShowOsd(1); return 1;
        case 52: ShowMessage(L"A message", {1, .4f, .2f, 1}); return 1;
        case 53: ShowMessageIcon(L"Speakers", ic::volume_up); return 1;  // as when the output changes
        case 54: ShowLockKey(0, true); return 1;
        case 55: ShowLockKey(1, false); return 1;
        case 56: return (LRESULT)g_osdPixel[0];
        case 57: return (LRESULT)g_osdPixel[1];
        case 58: return g_input.label.size() < 2 ? 0 : MAKELONG(MAKEWORD(g_input.label[0], g_input.label[1]), (g_input.several ? 1 : 0) | (g_input.kana ? 2 : 0));
        case 60: {  // apps.txt ("name|where it leads") instead of the installed ones, asked.txt: what is typed; answers.txt: what is found, the best first
            std::string text, out;
            std::vector<AppEntry> apps;
            auto lines = [](const std::string& t, auto each) { for (size_t a = 0, b; a < t.size(); a = b + 1) { b = std::min(t.find('\n', a), t.size()); if (b > a) each(Wide(std::string_view(t).substr(a, b - a))); } };
            if (!ReadAll(TestWorld::File(L"apps.txt"), text)) return 0;
            lines(text, [&](std::wstring l) { size_t p = std::min(l.find(L'|'), l.size()); auto n = l.substr(0, p); apps.push_back({.name = n, .parsing = l.substr(std::min(p + 1, l.size())), .lower = Lower(n)}); });
            LARGE_INTEGER f, a, b;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&a);
            ReadyApps(apps);
            QueryPerformanceCounter(&b);
            out = Utf8(Fmt(L"ready %.2f ms\n", (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart));
            double most = 0;
            text.clear();
            ReadAll(TestWorld::File(L"asked.txt"), text);
            lines(text, [&](std::wstring l) {
                QueryPerformanceCounter(&a);
                auto found = FindApps(apps, l);
                QueryPerformanceCounter(&b);
                most = std::max(most, (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart);
                out += Utf8(l) + ":";
                for (auto x : found) out += " " + Utf8(x->name) + ";";
                out += "\n";
            });
            out += Utf8(Fmt(L"slowest %.3f ms\n", most));
            TestWorld::Put(TestWorld::File(L"answers.txt"), out.data(), out.size());
            return LRESULT(apps.size());
        }
        case 61: {  // the search with the words of asked.txt in it
            std::string s;
            ReadAll(TestWorld::File(L"asked.txt"), s);
            if (!S.overviewOpen) ToggleOverview(0);
            OV.query = Trim(Wide(s));
            if (g_overview) g_overview->dirty = true;
            return S.overviewOpen;
        }
        case 62: {  // the settings, open on the page and tab of asked.txt ("Bar 1"), scrolled by its third word
            std::string text;
            ReadAll(TestWorld::File(L"asked.txt"), text);
            char page[40]{};
            int tab = 0, down = 0;
            sscanf(text.c_str(), "%39s %d %d", page, &tab, &down);
            SS.welcome = false;
            if (!SS.open) OpenSettings();
            auto& pages = SettingsPages(SS.advanced);
            for (size_t i = 0; i < pages.size(); i++) if (pages[i].name == Wide(page)) SS.page = int(i);
            SS.tab = tab;
            SS.scroll = float(down);
            SS.search.clear();
            SS.tiles.clear();
            if (g_settings) g_settings->dirty = true;
            return g_settings ? (LRESULT)g_settings->hwnd : 0;
        }
        case 63: SS.advanced = !SS.advanced; if (g_settings) g_settings->dirty = true; return SS.advanced;
        case 64: {  // the groups of tiles on the page and the one with the keyboard
            std::string s;
            for (auto& g : SS.groups) s += Utf8(g) + (g == SS.tiles ? "*" + std::to_string(SS.tile) : "") + "\n";
            TestWorld::Put(TestWorld::File(L"groups.txt"), s.data(), s.size());
            return LRESULT(SS.groups.size());
        }
        case 65: { auto s = Utf8(C.timeFormat + L"\n" + C.dateFormat + L"\n"); TestWorld::Put(TestWorld::File(L"formats.txt"), s.data(), s.size()); return SecondsShown(); }
        case 66: return g_barFrames;
        case 67: {  // the settings as wide as on a small display
            if (!g_settings) return 0;
            auto& m = g_mons[g_settings->mon];
            RECT r{m.rc.left + 40, m.rc.top + 60, m.rc.left + 40 + LONG(620 * m.dpi / 96), m.rc.top + 60 + LONG(640 * m.dpi / 96)};
            Place(*g_settings, r, m.dpi, true);
            g_settings->dirty = true;
            return 1;
        }
        case 69: {  // settings only the search shows and no part or button of the bar's layout switches; how often "Minimized apps on" stands on a page (Simple and Advanced)
            std::string s;
            for (auto& page : Pages()) for (auto& sec : page.sections) if (sec.tab == kBySearch) for (auto& it : sec.items) {
                bool there = false;
                for (auto& q : kQuick) there |= !wcscmp(q.key, it.key);
                for (int i = 0; i < BCount; i++) for (auto k : {PartOf(i).key, PartOf(i).hover}) there |= k && !wcscmp(k, it.key);
                if (!there) s += Utf8(it.key) + " ";
            }
            int shown = 0, open = 0;
            for (bool advanced : {false, true}) for (auto& page : SettingsPages(advanced)) for (auto& sec : page.sections) if (sec.tab != kBySearch) for (auto& it : sec.items) { shown += !wcscmp(it.key, L"minimizedOn"); open += !wcscmp(it.key, L"openApps"); }
            TestWorld::Put(TestWorld::File(L"unreached.txt"), s.data(), s.size());
            return MAKELONG(shown, open);
        }
        case 70: { auto s = Utf8(C.wallpaper + L"|" + C.wallpaperPicture); TestWorld::Put(TestWorld::File(L"wallpaper.txt"), s.data(), s.size()); return 1; }
        case 71:  // the test's stand-in for the desktop, for the circles
            PebbleWall::g_stage = [] { return FindWindowW(L"PebbleTestDesk", nullptr); };
            return FindWindowW(L"PebbleTestDesk", nullptr) != nullptr;
        case 72: return !g_ms.empty() && g_ms[0].bar ? (LRESULT)g_ms[0].bar->hwnd : 0;
        case 73: { PollMiniTasks(); int n = 0; for (auto& t : miniTasks) n += !t.leaving; return n; }
        case 74: {  // the pointer stays at the upper edge of the first display: after how many ms a hidden bar comes
            if (g_ms.empty() || !g_ms[0].bar) return -1;
            const RECT& m = g_mons[0].rc;
            double at = NowMs() + 5000;
            for (int i = 0; i < 80; i++) PlaceAt({(m.left + m.right) / 2, m.top + 300}, at += 16);
            if (g_ms[0].bar->reveal > 0) return -2;
            for (int i = 0; i < 80; i++) { PlaceAt({(m.left + m.right) / 2, m.top}, at += 16); if (g_ms[0].bar->reveal > 0) return i * 16; }
            return -3;
        }
        case 75: { PollTiling(); size_t n = 0; for (auto& w : g_tiling.ws) n += w.wins.size(); return MAKELONG(g_tiling.ws.size(), n); }
        case 76: return CoveredOn(0) ? (LRESULT)CoveredOn(0)->h : 0;
        case 77: return g_ms.empty() || !g_ms[0].bar ? 0 : LRESULT(g_ms[0].bar->S() * 1000);
        case 68: {  // how much the width of a clock with seconds changes, in each font of the shell
            std::string s;
            const auto was = G.family;
            for (auto n : {L"Segoe UI Variable Text", L"Google Sans", L"Inter", L"Nunito", L"JetBrains Mono"}) {
                G.family = n;
                s += Utf8(Fmt(L"%ls: %.2f to %.2f\n", n, TextW(std::wstring(L"11:11:11"), 17), TextW(std::wstring(L"00:00:00"), 17)));
            }
            G.family = was;
            TestWorld::Put(TestWorld::File(L"widths.txt"), s.data(), s.size());
            return 1;
        }
        default: if (v >= 200) { SS.page = int(v - 200); if (g_settings) g_settings->dirty = true; return 1; }
    }
    return 0;
}
}  // namespace PebbleApp
