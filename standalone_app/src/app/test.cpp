// Test build only: pictures of the panels and commands for tests/desk.cpp. Part of app.cpp.

namespace PebbleApp {
bool g_dump = false;
double g_probe = -1;  // how much of the bare desktop is seen through the drop, percent
int g_dumped = 0;
uint32_t g_osdPixel[2];  // of the indicator as drawn (alpha, red, green, blue): on its background, and just inside its corner
void Presenting(void* chain, int kind, HWND window) {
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
    if (what == 103) {  // a window as if it was in front: a hidden desktop has none there
        S.activeWnd = (HWND)v;
        NoteRecentWindow(S.activeWnd);
        PollPins();
        PollMiniTasks();
        DirtyBars();
        return 1;
    }
    if (what == 104) return miniTasks.empty() ? 0 : (LRESULT)miniTasks[0].hwnd;
    if (what == 105) return LRESULT(g_ms[0].bar->S() * 100);
    if (what == 106) return g_popup ? MAKELONG(popSlide.at[0] - g_popup->rc.left, popSlide.at[1] - g_popup->rc.top) : 0;  // the panel in its window
    if (what == 107) return MAKELONG(std::lround(popSlide.at[2] - popSlide.at[0]), popSlide.on);
    if (what == 108) {  // a picture of the way, so many percent of it and of its time
        for (int i = 0; i < 4; i++) { popSlide.at[i] = popSlide.to[i] + (popSlide.test[i] - popSlide.to[i]) * (1 - v / 100.f); popSlide.speed[i] = 0; }
        popSlide.on = v < 100;
        popSlide.stepped = NowMs();
        popSlide.since = NowMs() - v * 2.6;
        g_dump = true;
        RenderSurface(*g_popup);
        g_dump = false;
        return 1;
    }
    if (what == 109) {  // how long a frame takes on the way, in microseconds: mean, longest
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
    if (what == 110) {  // how long a frame of the bar takes, in microseconds
        auto& bar = *g_ms[0].bar;
        double all = 0;
        for (int n = 0; n < 60; n++) { bar.in.x = 600 + n * 8.f; bar.in.y = 20; bar.in.inside = v != 0; const double at = NowMs(); RenderSurface(bar); all += NowMs() - at; }
        return LRESULT(all / 60 * 1000);
    }
    if (what == 112) {  // a desktop with colors and edges, for what glass does with it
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
    if (what == 114) { auto& bar = *g_ms[0].bar; bar.in.x = 20; bar.in.y = float(v); bar.in.inside = true; RenderSurface(bar); bar.dirty = true; return 1; }  // on a bar at the side
    if (what == 115) {  // the bar with the drop many times over: how often what is seen through it is not the whole bar. v: the desktop is new each time
        auto& bar = *g_ms[0].bar;
        int thin = 0, bad = 0;
        for (int n = 0; n < 200; n++) {
            bar.in.x = 640 + float(n * 7 % 560); bar.in.y = 20; bar.in.inside = true;
            if ((v & 1) || !n) TestCommand(112, 1);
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
    if (what == 116) {  // the pointer over the whole bar: how often a drop is not wholly inside its piece of glass, and the widest one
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
    if (what == 113) { SS.page = int(v / 100000); SS.tab = 0; SS.scroll = float(v % 100000); if (!SS.open) OpenSettings(); SS.welcome = false; g_settings->dirty = true; return 1; }
    if (what == 117) {  // something dragged over the bar, as OLE tells it. v / 100000: 1 a file comes (its path in pin.txt), 2 something else comes, 3 moves, 4 leaves, 5 is dropped; the rest: where along the bar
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
    if (what == 118) return barDrag.bar ? 1 + barDrag.what : 0;
    if (what == 119) return LRESULT(Vertical() ? g_ms[0].bar->H() : g_ms[0].bar->W());
    if (what == 120) {  // the icons of the installed apps: how many there are, and how many add light where they are clear (listed in icons.txt)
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
    if (what == 111) return g_frameWanted || AnyDirty();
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
        case 60: { std::string f; return ReadAll(TestWorld::File(L"pin.txt"), f) && PinFile(Wide(f)); }
        case 61: {  // pinned, of them open, in front; the other open apps, their windows
            int open = 0, front = 0, others = 0, windows = 0;
            for (auto& p : pins) { open += !p.windows.empty(); front += p.front; }
            for (auto& t : miniTasks) if (!t.leaving && MiniOn(t, 0)) { others++; windows += (int)t.windows.size(); }
            return pins.size() | open << 4 | front << 8 | others << 12 | windows << 16;
        }
        case 62: {  // what the pointer is on: 1 + the place of a pinned app, 100 + that of another open one
            if (S.hoverKind == PopKind::PinName) for (size_t i = 0; i < pins.size(); i++) if (pins[i].key == pinHover) return 1 + i;
            int n = 0;
            if (S.hoverKind == PopKind::TaskPreview) for (auto& t : miniTasks) { if (t.id == miniHover) return 100 + n; n += !t.leaving && MiniOn(t, 0); }
            if (S.hoverKind != PopKind::None) return 200 + LRESULT(S.hoverKind);
            return 0;
        }
        case 63: { std::wstring all; for (auto& p : pins) all += p.id + L"|" + p.name + L"|" + p.app + L"|" + p.exe + L"\n"; std::wstring open; for (auto& t : miniTasks) open += t.group + L" | " + t.app + L" | " + t.title + L" | " + std::to_wstring(t.windows.size()) + L"\n"; auto o = Utf8(open); TestWorld::Put(TestWorld::File(L"open.txt"), o.data(), o.size()); auto s = Utf8(all); TestWorld::Put(TestWorld::File(L"pins.txt"), s.data(), s.size()); return LRESULT(pins.size()); }
        case 64: return (LRESULT)g_ms[0].bar->hwnd;
        case 65: return (LRESULT)(g_popup && g_popup->shown ? g_popup->hwnd : nullptr);
        case 66: if (!SS.open) OpenSettings(); SS.welcome = false; SS.page = 2; SS.tab = 1; SS.scroll = 1000; if (g_settings) g_settings->dirty = true; return (LRESULT)(g_settings ? g_settings->hwnd : nullptr);
        case 67: if (!g_appsLoaded) LoadApps(); PK.picking = !PK.picking; if (g_settings) g_settings->dirty = true; return LRESULT(g_apps.size());
        case 68: return LRESULT(S.popKind) | (S.popPinned ? 256 : 0);
        case 70: { const int n = (int)pins.size(); Unpin(n - 1); return n - (int)pins.size(); }
        case 69: { int n = 0; if (!g_appsLoaded) LoadApps(); for (auto& a : g_apps) if (a.parsing == L"Chrome" || a.parsing == L"Microsoft.Windows.Explorer" || a.parsing == L"com.squirrel.Discord.Discord" || a.parsing.starts_with(L"windows.immersivecontrolpanel_") || a.parsing.starts_with(L"Microsoft.WindowsTerminal_")) n += PinApp(a.parsing, a.name); return n; }
        default: if (v >= 1000) {  // the pointer on the bar, or (from 100000) y * 1000 + x on the panel under it; there is none on a hidden desktop
            Surface* s = v >= 100000 ? g_popup : g_ms[0].bar;
            const LRESULT to = v >= 100000 ? v - 100000 : v - 1000;
            s->in.inside = true;
            s->in.x = float(to % 1000 + (v >= 100000 ? 0 : to / 1000 * 1000));
            s->in.y = v >= 100000 ? float(to / 1000) : 20;
            RenderSurface(*s);
            s->dirty = true;
            return TestCommand(CmdPanel, 62);
        }
        if (v >= 200) { SS.page = int(v - 200); if (g_settings) g_settings->dirty = true; return 1; }
    }
    return 0;
}
}  // namespace PebbleApp
