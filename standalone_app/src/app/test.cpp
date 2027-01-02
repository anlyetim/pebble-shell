// Test build only: pictures of the panels and commands for tests/desk.cpp. Part of app.cpp.

namespace PebbleApp {
bool g_dump = false;
double g_probe = -1;  // how much of the bare desktop is seen through the drop, percent
int g_dumped = 0;
uint32_t g_osdPixel[2];  // of the indicator as drawn (alpha, red, green, blue): on its background, and just inside its corner
[[clang::no_destroy]] std::wstring g_goneApp;  // see 192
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
    if (g_probe >= 0) {  // only the middle of the drop is looked at
        int bare = 0, count = 0;  // the desktop is of one strong color, which glass and writing never have
        for (int x = std::max(0, int(g_dropArea.left + kDropReach + 14) + 8); x < std::min<int>(d.Width, int(g_dropArea.right - kDropReach - 14) - 8); x++, count++) {
            const BYTE* p = (BYTE*)m.pData + int(d.Height / 2) * m.RowPitch + 4 * x;
            bare += p[0] > 235 && p[1] < 25 && p[2] > 235;
        }
        g_probe = count ? 100. * bare / count : 0;
        context->Unmap(copy.Get(), 0);
        return;
    }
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
    if (what == 103 || what == 104 || what == 106) {  // of one workspace: how many windows, whether it is shown
        PollTiling();
        if (v < 0 || v >= (LPARAM)g_tiling.ws.size()) return -1;
        if (what == 106) return g_tiling.ws[v].mon;  // its display
        return what == 103 ? LRESULT(g_tiling.ws[v].wins.size()) : g_tiling.ws[v].shown;
    }
    if (what == 203) {  // a window as if it was in front: a hidden desktop has none there
        S.activeWnd = (HWND)v;
        NoteRecentWindow(S.activeWnd);
        PollPins();
        PollMiniTasks();
        DirtyBars();
        return 1;
    }
    if (what == 204) return miniTasks.empty() ? 0 : (LRESULT)miniTasks[0].hwnd;
    if (what == 205) return LRESULT(g_ms[0].bar->S() * 100);
    if (what == 206) return g_popup ? MAKELONG(popSlide.at[0] - g_popup->rc.left, popSlide.at[1] - g_popup->rc.top) : 0;  // the panel in its window
    if (what == 207) return MAKELONG(std::lround(popSlide.at[2] - popSlide.at[0]), popSlide.on);
    if (what == 208) {  // a picture of the way, so many percent of it and of its time
        for (int i = 0; i < 4; i++) { popSlide.at[i] = popSlide.to[i] + (popSlide.test[i] - popSlide.to[i]) * (1 - v / 100.f); popSlide.speed[i] = 0; }
        popSlide.on = v < 100;
        popSlide.stepped = NowMs();
        popSlide.since = NowMs() - v * 2.6;
        g_dump = true;
        RenderSurface(*g_popup);
        g_dump = false;
        return 1;
    }
    if (what == 209) {  // how long a frame takes on the way, in microseconds: mean, longest
        double all = 0, most = 0;
        for (int n = 0; n < 40; n++) {
            for (int i = 0; i < 4; i++) popSlide.at[i] = popSlide.to[i] + (popSlide.test[i] - popSlide.to[i]) * (1 - n / 40.f);
            popSlide.on = true;
            popSlide.stepped = NowMs();
            popSlide.since = NowMs() - n * 7;
            const double at = NowMs();
            RenderSurface(*g_popup);
            const double took = NowMs() - at;
            all += took;
            most = std::max(most, took);
        }
        return MAKELONG(all / 40 * 1000, std::min(most * 1000, 65000.));
    }
    if (what == 210) {  // how long a frame of the bar takes, in microseconds
        auto& bar = *g_ms[0].bar;
        double all = 0;
        for (int n = 0; n < 60; n++) { bar.in.x = 600 + n * 8.f; bar.in.y = 20; bar.in.inside = v != 0; const double at = NowMs(); RenderSurface(bar); all += NowMs() - at; }
        return LRESULT(all / 60 * 1000);
    }
    if (what == 212) {  // a desktop with colors and edges, for what glass does with it
        std::lock_guard g(PebbleBehind::lock);
        auto& d = PebbleBehind::desk;
        d.at = g_mons[0].rc;
        const int w = d.at.right - d.at.left, h = d.at.bottom - d.at.top;
        d.w = w / 8; d.h = h / 8; d.cw = w / 4; d.ch = h / 4;
        d.soft.assign(size_t(d.w) * d.h, 0);
        d.clear.assign(size_t(d.cw) * d.ch, 0);
        auto color = [v](int x) { if (v == 1) return 0xffff00ffu; const int p = x / 60 % 4; return p == 0 ? 0xffd86a8cu : p == 1 ? 0xff2b1620u : p == 2 ? 0xffe8a24au : 0xff2e5f8au; };
        for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) d.soft[size_t(y) * d.w + x] = color(x * 8);
        for (int y = 0; y < d.ch; y++) for (int x = 0; x < d.cw; x++) d.clear[size_t(y) * d.cw + x] = color(x * 4 + y * 2);
        PebbleBehind::version++;
        return 1;
    }
    if (what == 214) { auto& bar = *g_ms[0].bar; bar.in.x = 20; bar.in.y = float(v); bar.in.inside = true; RenderSurface(bar); bar.dirty = true; return 1; }  // on a bar at the side
    if (what == 215) {  // the bar with the drop many times over: how often what is seen through it is not the whole bar. v: the desktop is new each time
        auto& bar = *g_ms[0].bar;
        int thin = 0, bad = 0;
        for (int n = 0; n < (v & 2 ? 80 : 200); n++) {  // with pauses fewer: a longer one is taken for a hang
            bar.in.x = 640 + float(n * 7 % 560); bar.in.y = 20; bar.in.inside = true;
            if ((v & 1) || !n) TestCommand(212, 1);
            if (v & 2) Sleep(5);
            g_probe = 0;
            g_dump = true;
            if (!RenderSurface(bar)) bad++;
            g_dump = false;
            thin += g_probe > 20;
        }
        g_probe = -1;
        return MAKELONG(thin, bad);
    }
    if (what == 216) {  // the pointer over the whole bar: how often a drop is not wholly inside its piece of glass, and the widest one
        auto& bar = *g_ms[0].bar;
        int out = 0;
        float most = 0;
        for (float x = 4; x < bar.W() - 4; x += 5) {
            bar.in.x = x; bar.in.y = 20; bar.in.inside = true;
            RenderSurface(bar);
            Sleep(2);
            for (auto& [i, d] : g_drops[bar.mon]) if (d.on > .02f && d.box.right > 0) {
                out += d.box.left < d.home.left || d.box.right > d.home.right || d.box.top < d.home.top || d.box.bottom > d.home.bottom;
                most = std::max(most, d.box.right - d.box.left);
            }
        }
        return MAKELONG(out, int(most));
    }
    if (what == 213) { SS.page = int(v / 100000); SS.more = false; SS.part = -1; SS.scroll = float(v % 100000); if (!SS.open) OpenSettings(); SS.welcome = false; g_settings->dirty = true; return 1; }
    if (what == 217) {  // something dragged over the bar, as OLE tells it. v / 100000: 1 a file comes (its path in pin.txt), 2 something else comes, 3 moves, 4 leaves, 5 is dropped; the rest: where along the bar
        const HWND bar = g_ms[0].bar->hwnd;
        auto* target = (IDropTarget*)GetPropW(bar, L"OleDropTargetInterface");
        static ComPtr<IDataObject> data;
        if (!target) return -1;
        const float unit = g_ms[0].bar->S();
        POINT at{Vertical() ? 20 : v % 100000, Vertical() ? v % 100000 : 20};
        at = {LONG(at.x * unit), LONG(at.y * unit)};
        ClientToScreen(bar, &at);
        DWORD effect = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
        const int step = int(v / 100000);
        if (step == 1) {
            std::string f;
            ComPtr<IShellItem> item;
            data.Reset();
            if (!ReadAll(TestWorld::File(L"pin.txt"), f) || FAILED(SHCreateItemFromParsingName(Wide(f).c_str(), nullptr, IID_PPV_ARGS(&item))) || FAILED(item->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data)))) return -2;
        }
        if (step == 2 && FAILED(SHCreateDataObject(nullptr, 0, nullptr, nullptr, IID_PPV_ARGS(data.ReleaseAndGetAddressOf())))) return -2;
        if (step <= 2) target->DragEnter(data.Get(), MK_LBUTTON, {at.x, at.y}, &effect);
        if (step == 3) target->DragOver(MK_LBUTTON, {at.x, at.y}, &effect);
        if (step == 4) { target->DragLeave(); effect = 0; }
        if (step == 5) target->Drop(data.Get(), 0, {at.x, at.y}, &effect);
        return effect;
    }
    if (what == 218) return barDrag.bar ? 1 + barDrag.what : 0;
    if (what == 219) return LRESULT(Vertical() ? g_ms[0].bar->H() : g_ms[0].bar->W());
    if (what == 220) {  // the icons of the installed apps: how many there are, and how many add light where they are clear (listed in icons.txt)
        if (!g_appsLoaded) LoadApps();
        int all = 0, bad = 0, small = 0;
        std::wstring list;
        for (auto& a : g_apps) {
            auto icon = ShellItemIcon(L"shell:AppsFolder\\" + a.parsing);
            if (!icon) continue;
            const auto size = icon->GetPixelSize();
            ComPtr<ID2D1Bitmap1> copy;
            D2D1_MAPPED_RECT m{};
            if (FAILED(G.dc->CreateBitmap(size, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, icon->GetPixelFormat()), &copy)) ||
                FAILED(copy->CopyFromBitmap(nullptr, icon.Get(), nullptr)) || FAILED(copy->Map(D2D1_MAP_OPTIONS_READ, &m))) continue;
            all++;
            int wrong = 0, l = 9999, r = -1, t = 9999, b = -1;
            for (UINT y = 0; y < size.height; y++) for (UINT x = 0; x < size.width; x++) { const BYTE* p = m.bits + y * m.pitch + x * 4; wrong += std::max({p[0], p[1], p[2]}) > p[3]; if (p[3] > 16) { l = std::min(l, int(x)); r = std::max(r, int(x)); t = std::min(t, int(y)); b = std::max(b, int(y)); } }
            copy->Unmap();
            if (a.parsing.find(L'!') != std::wstring::npos) {  // packaged: it fills its place
                const int full = std::max(r - l + 1, b - t + 1) * 100 / int(size.width);
                if (full < 85) list += a.name + Fmt(L" fills only %d%%\n", full);
                small += full < 85;
            }
            if (wrong) { bad++; list += a.name + Fmt(L" %d\n", wrong); }
        }
        auto s = Utf8(list);
        TestWorld::Put(TestWorld::File(L"icons.txt"), s.data(), s.size());
        return MAKELONG(MAKEWORD(std::min(bad, 255), std::min(small, 255)), all);
    }
    if (what == 211) return g_frameWanted || AnyDirty();
    if (what == CmdPanel) switch (v) {
        case 1: ToggleOverview(0); return 1;
        case 320: {  // what each dock shows, a line each: "0 pin <id> 2*" or "1 app <titles>"
            std::string all;
            for (int m = 0; m < (int)g_mons.size(); m++) {
                for (int i : PinView(true)) all += std::to_string(m) + " pin " + winrt::to_string(pins[i].name) + " " + std::to_string(PinWindowsAt(pins[i], m).size()) + "\n";
                for (auto& t : miniTasks) if (!t.leaving && MiniOn(t, m, true)) { all += std::to_string(m) + (t.folder ? " folder" : " app"); for (HWND h : t.windows) { wchar_t b[64]{}; InternalGetWindowText(h, b, 64); all += " " + winrt::to_string(std::wstring(b).substr(std::wstring(b).rfind(L' ') + 1)); } all += "\n"; }
            }
            TestWorld::Put(TestWorld::File(L"dock.txt"), all.data(), all.size());
            return 1;
        }
        case 310: {  // as Win+G does it
            for (size_t i = 0; i < WPTiling::S.bindings.size(); i++) if (WPTiling::S.bindings[i].action == L"group") { PostMessageW(WPTiling::g_hwnd, WPTiling::WM_APP_BINDING, i, 0); return 1; }
            return 0;
        }
        case 311: {  // the groups, what is seen of their notches: number, pages, front, notch window, its place, open, the order
            std::string s;
            for (auto& n : g_notches) {
                HWND above = GetWindow(n.group.front, GW_HWNDPREV); int steps = 0;
                for (; above && above != n.s->hwnd && steps < 8; above = GetWindow(above, GW_HWNDPREV)) steps++;
                s += Utf8(Fmt(L"%d pages %d front %lld notch %lld shown %d open %d at %d %d %d %d window %d %d over %d top %d\n", n.number, int(n.group.all.size()), (long long)(INT_PTR)n.group.front, (long long)(INT_PTR)n.s->hwnd, int(n.s->shown), int(n.open), int(n.s->rc.left), int(n.s->rc.top), n.s->pw, n.s->ph, int(n.group.at.left), int(n.group.at.top), above == n.s->hwnd, int((GetWindowLongW(n.s->hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0)));
            }
            TestWorld::Put(TestWorld::File(L"groups2.txt"), s.data(), s.size());
            return LRESULT(g_notches.size());
        }
        case 312: { if (g_notches.empty()) return 0; g_notches[0].until = NowMs() + 1500; return 1; }  // open for a moment
        case 313: { SyncClipKeys(); ToggleClipboard(0); return 1; }
        case 314: { SyncClipKeys(); return g_clipKeys ? 1 + ClipSelected() : -5; }
        case 315: { C.showClipboard = true; for (int i = 0; i < 9; i++) { ClipItem c; c.id = ++g_clipSeq; c.text = Fmt(L"Entry %d", i); g_clips.push_back(c); } return LRESULT(g_clips.size()); }
        case 317: {  // the first two samples, as after the choice: on a desktop nobody sees no window has the focus
            HWND a = FindWindowW(L"SampleApp", L"Sample 1"), b = FindWindowW(L"SampleApp", L"Sample 2");
            WPTiling::choosing = {a, nullptr, 0}; PostMessageW(WPTiling::g_hwnd, PebbleGroups::kChosen, (WPARAM)b, 0); return 1;
        }
        case 316: return PebbleDark::thread != 0;
        case 300: case 301: {  // Settings goes to a display with 125 or 100 %, as Windows says it; nothing else runs meanwhile
            if (!g_settings || !g_settings->shown) return 0;
            HWND h = g_settings->hwnd; const int dpi = v == 300 ? 120 : 96; RECT w; GetWindowRect(h, &w);
            SIZE z{MulDiv(w.right - w.left, dpi, (int)g_settings->dpi), MulDiv(w.bottom - w.top, dpi, (int)g_settings->dpi)};
            SendMessageW(h, WM_GETDPISCALEDSIZE, dpi, (LPARAM)&z);
            RECT r{w.left, w.top, w.left + z.cx, w.top + z.cy};
            g_dump = true;
            SendMessageW(h, WM_DPICHANGED, MAKEWPARAM(dpi, dpi), (LPARAM)&r);
            SetWindowPos(h, nullptr, r.left, r.top, z.cx, z.cy, SWP_NOZORDER | SWP_NOACTIVATE);
            g_dump = false;
            GetWindowRect(h, &w);
            DXGI_SWAP_CHAIN_DESC1 d{}; g_settings->chain->GetDesc1(&d);
            auto t = Utf8(Fmt(L"window %d %d chain %u %u dpi %d", int(w.right - w.left), int(w.bottom - w.top), d.Width, d.Height, int(g_settings->dpi)));
            TestWorld::Put(TestWorld::File(L"scale.txt"), t.data(), t.size());
            return 1;
        }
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
        case 13: SS.page = int(Pages().size()) - 1; if (g_settings) g_settings->dirty = true; return 1;
        case 14: SetOverride(L"innerGap", L"24", true); return 1;
        case 15: { auto s = ExportProfile(); TestWorld::Put(TestWorld::File(L"profile.json"), s.data(), s.size()); return LRESULT(s.size()); }
        case 16: { std::string s; return ReadAll(TestWorld::File(L"import.json"), s) && ImportProfile(s, true); }
        case 17: { volatile int* p = nullptr; *p = 1; return 0; }
        case 18: SS.welcome = false; return 1;
        case 19: return Pages().size();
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
        case 31: for (size_t i = 0; i < Pages().size(); i++) if (!wcscmp(Pages()[i].name, L"Alerts and tools")) SS.page = int(i); if (g_settings) g_settings->dirty = true; return 1;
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
            if (page[0] == '+') {  // further down from where it is
                SS.scroll += float(atoi(page + 1));
                if (g_settings) g_settings->dirty = true;
                return g_settings ? (LRESULT)g_settings->hwnd : 0;
            }
            SS.welcome = false;
            if (!SS.open) OpenSettings();
            // "@key": to that setting, as from the search. Otherwise the name of a page, 1 with More open, how far down.
            SS.more = tab == 1;
            SS.part = -1;
            SS.scroll = float(down);
            SS.search.clear();
            if (page[0] == '@') {
                for (auto& p : Pages()) for (auto& sec : p.sections) for (auto& it : sec.items) if (it.key == Wide(page + 1)) GoToSection(p, sec);
            } else for (size_t i = 0; i < Pages().size(); i++) if (Pages()[i].name == Wide(page)) SS.page = int(i);
            SS.tiles.clear();
            if (g_settings) g_settings->dirty = true;
            return g_settings ? (LRESULT)g_settings->hwnd : 0;
        }
        case 63: SS.more = !SS.more; if (g_settings) g_settings->dirty = true; return SS.more;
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
        case 69: {  // settings only the search shows and no part or button of the bar's layout switches; how often "Minimized apps on" stands on a page
            std::string s;
            for (auto& page : Pages()) for (auto& sec : page.sections) if (sec.tab == kBySearch) for (auto& it : sec.items) {
                bool there = false;
                for (auto& q : kQuick) there |= !wcscmp(q.key, it.key);
                for (int i = 0; i < BCount; i++) for (auto k : {PartOf(i).key, PartOf(i).hover}) there |= k && !wcscmp(k, it.key);
                if (!there) s += Utf8(it.key) + " ";
            }
            int shown = 0, open = 0;
            for (auto& page : Pages()) for (auto& sec : page.sections) if (sec.tab != kBySearch) for (auto& it : sec.items) { shown += !wcscmp(it.key, L"minimizedOn"); open += !wcscmp(it.key, L"openApps"); }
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
        case 76: { auto it = g_covered.find(0); return it == g_covered.end() ? 0 : (LRESULT)it->second.h; }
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
        case 160: { std::string f; return ReadAll(TestWorld::File(L"pin.txt"), f) && PinFile(Wide(f)); }
        case 161: {  // pinned, of them open, in front; the other open apps, their windows
            int open = 0, front = 0, others = 0, windows = 0;
            for (auto& p : pins) { open += !p.windows.empty(); front += p.front; }
            for (auto& t : miniTasks) if (!t.leaving && MiniOn(t, 0)) { others++; windows += (int)t.windows.size(); }
            return pins.size() | open << 4 | front << 8 | others << 12 | windows << 16;
        }
        case 162: {  // what the pointer is on: 1 + the place of a pinned app, 100 + that of another open one
            if (S.hoverKind == PopKind::PinName) for (size_t i = 0; i < pins.size(); i++) if (pins[i].key == pinHover) return 1 + i;
            int n = 0;
            if (S.hoverKind == PopKind::TaskPreview) for (auto& t : miniTasks) { if (t.id == miniHover) return 100 + n; n += !t.leaving && MiniOn(t, 0); }
            if (S.hoverKind != PopKind::None) return 200 + LRESULT(S.hoverKind);
            return 0;
        }
        case 163: { std::wstring all; for (auto& p : pins) all += p.id + L"|" + p.name + L"|" + p.app + L"|" + p.exe + L"\n"; std::wstring open; for (auto& t : miniTasks) open += t.group + L" | " + t.app + L" | " + t.title + L" | " + std::to_wstring(t.windows.size()) + L"\n"; auto o = Utf8(open); TestWorld::Put(TestWorld::File(L"open.txt"), o.data(), o.size()); auto s = Utf8(all); TestWorld::Put(TestWorld::File(L"pins.txt"), s.data(), s.size()); return LRESULT(pins.size()); }
        case 164: return (LRESULT)g_ms[0].bar->hwnd;
        case 180: return !g_ms.empty() && g_ms[0].dock && g_ms[0].dock->shown ? (LRESULT)g_ms[0].dock->hwnd : 0;
        case 181: case 182: case 183: UseLook(StartLooks()[v - 181]); return LookIsOn(StartLooks()[v - 181]);  // like a Mac, like Windows, like Hyprland
        case 184: UndoLook(); return LookUndo().empty();
        case 185: return CardAllowed();
        case 187: return MAKELONG(PinView(false).size(), PinView(true).size());  // how many pins the bar shows, and the dock
        case 188: {  // where the window in front of the list goes when it is minimized, as Windows asks for it: the middle of that place
            if (!shrinkHook || miniTasks.empty()) return 0;
            Shrink ask{miniTasks[0].hwnd, {}};
            if (!SendMessageW(shrinkHook, RegisterWindowMessageW(L"SHELLHOOK"), HSHELL_GETMINRECT, (LPARAM)&ask)) return 0;
            return MAKELONG((ask.rc.Left + ask.rc.Right) / 2, (ask.rc.Top + ask.rc.Bottom) / 2);
        }
        case 189: {  // the pointer on the first open app of the dock; true when its previews are asked for
            if (g_ms.empty() || !g_ms[0].dock) return 0;
            auto& d = *g_ms[0].dock;
            RenderSurface(d);
            for (auto& hit : d.dragHits) if (hit.what == DragTask) {
                d.in.inside = true;
                d.in.x = (hit.box.left + hit.box.right) / 2;
                d.in.y = (hit.box.top + hit.box.bottom) / 2;
                RenderSurface(d);
                d.dirty = true;
                return S.hoverKind == PopKind::Peek;
            }
            return 0;
        }
        case 191: { if (g_ms.empty() || !g_ms[0].dock) return -1; auto& d = *g_ms[0].dock; return LRESULT(d.reveal * 100) | (g_docks[0].covered ? 256 : 0) | (C.dockDodge ? 512 : 0) | LRESULT(d.dragHits.size()) << 12; }  // how much of the dock is there, whether a window lies on it, whether it hides then, its icons
        case 190: { std::string f; return ReadAll(TestWorld::File(L"pin.txt"), f) && PinFile(Wide(f), true); }  // pinned to the dock
        // The search and an app that is new to it: 192 opens it and takes one out of the list, 193 whether that one is there, 194 opens or closes the search.
        case 192: { ToggleOverview(0, OvSearch); if (g_apps.empty()) return 0; g_goneApp = g_apps.back().parsing; g_apps.pop_back(); g_appsRead++; return LRESULT(g_apps.size()); }
        case 193: return std::any_of(g_apps.begin(), g_apps.end(), [](auto& a) { return a.parsing == g_goneApp; });
        case 194: ToggleOverview(0, OvSearch); return 1;
        // Claude's usage: 195 just measured, 196 an hour old and its panel is open, both answer how high the panel is; 197 as its button does it.
        case 195: case 196: {
            auto& u = S.usage[AiClaude];
            u.left[0] = 60; u.left[1] = 30;
            u.sampled = time(nullptr) - (v == 196 ? 3600 : 0);
            aiPopup = AiClaude;
            PollTray();
            const LRESULT high = LRESULT(AiPanelHigh());
            if (v == 196 && high > 200) TogglePopup(PopKind::AiUsagePanel, 0, R(600, 0, 40, 40));
            return high;
        }
        // The panels of v1.0.5: 198 opens the one for Wi-Fi, 199 what it has read (networks, 1000: no list yet, 2000: Windows refuses it),
        // 178 puts pretended networks there, 179 opens the one for batteries with pretended devices.
        case 198: OpenOptionPopup(OptWifi, 0, R(700, 0, 40, 40)); return 1;
        case 199: return LRESULT(OP.wifi.size()) + (OP.wifiRead ? 0 : 1000) + (OP.wifiDenied ? 2000 : 0);
        case 178: {
            OP.wifi.clear();
            for (auto [name, quality] : {std::pair{L"Sample home", 92}, {L"Sample guest", 61}, {L"Sample office with a long name", 24}}) { WifiNet n{}; n.id = n.name = name; n.quality = quality; n.connected = OP.wifi.empty(); OP.wifi.push_back(n); }
            OP.wifiRead = true; OP.wifiDenied = false;
            PlacePopup();
            if (g_popup) { g_popup->dirty = true; RenderSurface(*g_popup); g_popup->dirty = true; }
            return LRESULT(OP.wifi.size());
        }
        case 179:
            g_stats.battery = 64;
            g_devices = {{L"Sample mouse", L"70%", PebbleBatteries::Mouse, 70}, {L"Sample keyboard", L"12%", PebbleBatteries::Keyboard, 12}, {L"Sample headphones", L"45%", PebbleBatteries::Headset, 45, true}};
            TogglePopup(PopKind::Battery, 0, R(900, 0, 40, 40));
            return 1;
        case 197: PostMessageW(g_msgWnd, WM_OPEN_AI, AiClaude, 1); return 1;
        case 186: PebbleWall::g_idle = [](bool) { return true; }; PebbleWall::Warm(WallpaperOrder()); return 1;  // the page with the wallpapers is open
        case 165: return (LRESULT)(g_popup && g_popup->shown ? g_popup->hwnd : nullptr);
        case 166: if (!SS.open) OpenSettings(); SS.welcome = false; for (auto& p : Pages()) for (auto& sec : p.sections) for (auto& it : sec.items) if (it.key == std::wstring_view(L"bar:pins")) GoToSection(p, sec); if (g_settings) g_settings->dirty = true; return (LRESULT)(g_settings ? g_settings->hwnd : nullptr);
        case 167: if (!g_appsLoaded) LoadApps(); PK.picking = !PK.picking; if (g_settings) g_settings->dirty = true; return LRESULT(g_apps.size());
        case 168: return LRESULT(S.popKind) | (S.popPinned ? 256 : 0);
        case 170: { const int n = (int)pins.size(); Unpin(n - 1); return n - (int)pins.size(); }
        case 169: { int n = 0; if (!g_appsLoaded) LoadApps(); for (auto& a : g_apps) if (a.parsing == L"Chrome" || a.parsing == L"Microsoft.Windows.Explorer" || a.parsing == L"com.squirrel.Discord.Discord" || a.parsing.starts_with(L"windows.immersivecontrolpanel_") || a.parsing.starts_with(L"Microsoft.WindowsTerminal_")) n += PinApp(a.parsing, a.name); return n; }
        default: if (v >= 1000) {  // the pointer on the bar, or (from 100000) y * 1000 + x on the panel under it; there is none on a hidden desktop
            Surface* s = v >= 100000 ? g_popup : g_ms[0].bar;
            const LRESULT to = v >= 100000 ? v - 100000 : v - 1000;
            s->in.inside = true;
            s->in.x = float(to % 1000 + (v >= 100000 ? 0 : to / 1000 * 1000));
            s->in.y = v >= 100000 ? float(to / 1000) : 20;
            RenderSurface(*s);
            s->dirty = true;
            return TestCommand(CmdPanel, 162);
        }
        if (v >= 200) { SS.page = int(v - 200); if (g_settings) g_settings->dirty = true; return 1; }
    }
    return 0;
}
}  // namespace PebbleApp
