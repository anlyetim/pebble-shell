// Newer versions: looked for in the background, told once with a card, installed with a click. Part of app.cpp.
//
// Everything here but the two worker functions runs on the shell's own thread. The looking and downloading is in
// src/setup/update.h, which the setup uses too. The installing itself is the new setup's job ("--update"): it closes this
// copy, swaps the files and starts the app again; if it cannot, it puts the old files back and starts the old one.

#include "../setup/update.h"

namespace PebbleApp {
namespace {
constexpr wchar_t kLooked[] = L"update.looked";  // when GitHub last answered, in minutes since 1601
constexpr wchar_t kFound[] = L"update.found";    // the newer version it named
constexpr wchar_t kTold[] = L"update.told";      // the version the card was shown for
constexpr ULONGLONG kMinute = 60000, kFirstLook = 5 * kMinute, kAgain = 60 * kMinute;
constexpr ULONGLONG kDay = 24 * 60;              // minutes
constexpr double kCardTime = 20000;              // on screen, counted only while somebody is at the computer

enum class Stage { None, Ready, Getting, Failed };
struct {
    Stage stage = Stage::None;
    std::wstring version;      // the newer one
    bool looking = false;
    bool damaged = false;      // the download was not what the release says
    ULONGLONG next = 0;        // tick count of the next look
    std::atomic<int> percent{0};
    // the card
    Surface* card = nullptr;
    bool wanted = false, open = false, thrown = false;
    double left = 0, seen = 0;  // time left, last frame
    float drag = 0;
} U;

ULONGLONG MinutesNow() {
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    return (ULONGLONG(f.dwHighDateTime) << 32 | f.dwLowDateTime) / 600000000ull;
}
bool WantsUpdates() { return BoolSetting(L"updateCheck", true); }
void Later(Command what, LPARAM value = 0) { if (g_msgWnd) PostMessageW(g_msgWnd, kCommand, what, value); }

// A game, a video or a presentation: neither a look nor a card then.
bool Busy() {
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
#ifdef PEBBLE_TEST
    std::string s;
    if (ReadAll(TestWorld::File(L"busy.txt"), s)) state = QUNS_RUNNING_D3D_FULL_SCREEN;
#else
    SHQueryUserNotificationState(&state);
#endif
    if (state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE) return true;
    for (int i = 0; i < (int)g_mons.size(); i++) if (MonitorFullscreen(i)) return true;
    HWND front = GetForegroundWindow();
    return front && IsGameWindow(front);
}
// Whether a card may come up, by the rules the other cards follow.
bool CardAllowed() {
    if (::Quiet() || Busy()) return false;  // not g_dnd: left over from before, it would hold the card back for ever
#ifdef PEBBLE_TEST
    return WindowsQuiet() == kQuietOff;
#else
    return WPCards::BannerAllowed(L"PebbleShell");
#endif
}

DWORD WINAPI Looker(LPVOID) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Update::Sweep();
    auto r = new Update::Release(Update::Look(APP_VERSION));
    if (!g_msgWnd || !PostMessageW(g_msgWnd, kCommand, CmdLooked, (LPARAM)r)) delete r;
    CoUninitialize();
    return 0;
}

// The card's second line. It may take two.
std::wstring CardText() {
    if (U.stage == Stage::Getting) return L"";
    if (U.stage != Stage::Failed) return Tr(L"Click to install it. Your settings stay.");
    return U.damaged ? std::wstring(Tr(L"The download was damaged and was not opened. Click to try again.")) : Fmt(Tr(L"Pebble Shell %ls goes on. Click to try again."), APP_VERSION);
}
constexpr float kCardWide = 380, kCardText = kCardWide - 20 - 90;

void ShowCard() {
    U.wanted = false;
    U.open = true;
    U.thrown = false;
    U.drag = 0;
    U.left = kCardTime;
    U.seen = NowMs();
    if (!U.card) U.card = CreateSurface(Kind::Notice, 0, false, false);
    if (!U.card) return;
    const int mon = MonUnderCursor();
    if (mon >= (int)g_mons.size()) return;
    auto& m = g_mons[mon];
    const float dpi = m.dpi * C.notificationSize / 100.f, sc = dpi / 96.f;
    const LONG w = std::lround(kCardWide * sc), h = std::lround((72 + std::max(22.f, TextH(CardText(), 13, 450, kCardText))) * sc);
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(m.hm, &mi);
    RECT area = Interior(m.rc, Dock(), BarPixels(m.dpi));
    IntersectRect(&area, &area, &mi.rcWork);
    const bool bottom = C.notificationCorner.starts_with(L"bottom"), left = C.notificationCorner.ends_with(L"Left");
    LONG x = left ? area.left : area.right - w, y = bottom ? area.bottom - h : area.top;
    // Next to the cards of other programs, not over them.
    RECT others{};
    HWND cards = FindWindowW(L"PebbleCards", nullptr);
    if (cards && IsWindowVisible(cards) && GetWindowRect(cards, &others) && others.left < x + w && others.right > x && others.top < y + h && others.bottom > y)
        y = bottom ? others.top - h : others.bottom;
    U.card->mon = mon;
    if (!U.card->shown) SnapAnim(Key("notice"), 0);
    Place(*U.card, {x, y, x + w, y + h}, dpi);
}
void Redraw() {
    if (U.card && U.card->shown) U.card->dirty = true;
    if (g_settings) g_settings->dirty = true;
}
void CloseCard() { U.open = U.wanted = false; Redraw(); }

void Fail(bool damaged) {
    U.stage = Stage::Failed;
    U.damaged = damaged;
    U.wanted = true;
    if (!Busy()) ShowCard();
    Redraw();
}

// Looks once more (there may be a newer one still, or it was taken back), downloads, checks, and hands over to the new setup.
DWORD WINAPI Getter(LPVOID) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    auto setup = new Update::Setup;  // stays until this process ends: its handle guards the file
    auto fault = Update::Fault::Download;
    auto r = Update::Look(APP_VERSION);
    if (r.answer == Update::Answer::Newer) {
        int told = -1;
        fault = setup->Fetch(r, [&](int percent) {
            if (percent == told) return;
            U.percent = told = percent;
            Later(CmdUpdateStep);
        });
    }
    if (fault == Update::Fault::None) {
        const auto places = Places();
        const bool installed = !_wcsicmp(Package::Installed(places).c_str(), OwnFolder().c_str());
        // A copy that nobody installed, run from a folder of its own: the setup's window asks where it should go.
        HANDLE p = setup->Start(installed ? L"--update" : L"--no-look");
        if (p) {
            // The setup asks this copy to end. If it ends first, nothing was installed.
            WaitForSingleObject(p, INFINITE);
            DWORD code = 1;
            GetExitCodeProcess(p, &code);
            CloseHandle(p);
            delete setup;
            if (!installed) Later(CmdUpdateStep, 1);
            else if (code) Later(CmdUpdateFailed);
            CoUninitialize();
            return 0;
        }
        fault = Update::Fault::Disk;
    }
    delete setup;
    Later(CmdUpdateFailed, fault == Update::Fault::Damaged);
    CoUninitialize();
    return 0;
}

void InstallUpdate() {
    if (U.stage != Stage::Ready && U.stage != Stage::Failed) return;
    U.stage = Stage::Getting;
    U.percent = 0;
    if (HANDLE t = CreateThread(nullptr, 0, Getter, nullptr, 0, nullptr)) CloseHandle(t);
    else Fail(false);
    Redraw();
}

void Looked(Update::Release* r) {
    U.looking = false;
    if (r->answer == Update::Answer::Offline) {
        U.next = GetTickCount64() + kAgain;  // quietly, another time
    } else {
        Storage().SetText(kLooked, std::to_wstring(MinutesNow()).c_str());
        U.next = GetTickCount64() + kDay * kMinute;
        const bool newer = r->answer == Update::Answer::Newer;
        if (U.stage != Stage::Getting) {
            if (newer && (U.stage == Stage::None || U.version != r->version)) U.stage = Stage::Ready;
            if (!newer) { U.stage = Stage::None; CloseCard(); }
            U.version = newer ? r->version : L"";
            Storage().SetText(kFound, U.version.c_str());
            if (newer && Storage().Text(kTold) != U.version) U.wanted = true;
        }
    }
    delete r;
    Redraw();
}

void Tick() {
    if (!U.next) {  // the first one after the start
        U.next = GetTickCount64() + kFirstLook;
        U.version = Storage().Text(kFound);
        if (Package::ReleaseNumber(U.version) <= Package::ReleaseNumber(APP_VERSION)) {
            if (!U.version.empty()) Storage().SetText(kFound, L"");
            U.version.clear();
        } else if (U.stage == Stage::None) {
            U.stage = Stage::Ready;
            U.wanted = Storage().Text(kTold) != U.version;
        }
    }
    if (U.open || !WantsUpdates()) { if (!U.open && U.stage == Stage::Ready) U.wanted = false; }
    else if (!U.looking && GetTickCount64() >= U.next && !Busy()) {
        const ULONGLONG last = _wcstoui64(Storage().Text(kLooked).c_str(), nullptr, 10), now = MinutesNow();
        if (last && last <= now && now - last < kDay - 10) U.next = GetTickCount64() + (kDay - (now - last)) * kMinute;
        else {
            U.looking = true;
            if (HANDLE t = CreateThread(nullptr, 0, Looker, nullptr, 0, nullptr)) CloseHandle(t);
            else { U.looking = false; U.next = GetTickCount64() + kAgain; }
        }
    }
    if (U.wanted && !U.open && (U.stage == Stage::Failed ? !Busy() : CardAllowed())) {
        ShowCard();
        if (U.stage == Stage::Ready) Storage().SetText(kTold, U.version.c_str());  // once for each version
    }
}

LRESULT UpdateCommand(WPARAM what, LPARAM value) {
    switch (what) {
        case CmdTick: Tick(); return 1;
        case CmdLooked: Looked((Update::Release*)value); return 1;
        case CmdUpdate: InstallUpdate(); return 1;
        case CmdUpdateStep:
            if (value && U.stage == Stage::Getting) { U.stage = Stage::Ready; CloseCard(); }  // the setup's window was closed again
            Redraw();
            return 1;
        case CmdUpdateFailed:
            if (U.version.empty()) U.version = Storage().Text(kFound);
            Fail(value != 0);
            return 1;
        case CmdUpdateCheck:
            SetOverride(L"updateCheck", WantsUpdates() ? L"0" : L"1", true);
            if (WantsUpdates()) U.next = GetTickCount64() + 5000;  // just turned on: soon, if the last look is a day old
            Redraw();
            return 1;
    }
    return 0;
}
}  // namespace

bool LooksForUpdates() { return WantsUpdates(); }

// The Update button in Settings > About. Returns its height, 0 when there is nothing newer.
float UpdateRow(float x, float y, float w) {
    if (U.stage == Stage::None || U.version.empty()) return 0;
    const auto box = R(x, y, w, 64);
    const bool getting = U.stage == Stage::Getting;
    if (getting) Fill(box, 18, T.primaryContainer);
    else if (Button(box, 18, T.primaryContainer, T.onPrimaryContainer)) Later(CmdUpdate);
    Icon(ic::upgrade, x + 30, y + 32, 24, T.onPrimaryContainer);
    const std::wstring title = getting ? Fmt(Tr(L"Downloading Pebble Shell %ls"), U.version.c_str()) + Fmt(L"  ·  %d %%", U.percent.load()) : Fmt(Tr(L"Update to %ls"), U.version.c_str());
    const wchar_t* below = U.stage != Stage::Failed ? L"Comes from GitHub. Pebble Shell closes and opens again; your settings stay."
                           : U.damaged ? L"The download was damaged and was not opened. Click to try again." : L"The update did not work. Click to try again.";
    Text(title, R(x + 58, y + 9, w - 70, 24), 16, T.onPrimaryContainer, 600);
    Text(below, R(x + 58, y + 33, w - 70, 22), 13, T.onPrimaryContainer.alpha(.8f));
    return 74;
}

void DrawNotice(void* surface) {
    auto& s = *(Surface*)surface;
    const float t = Animate(Key("notice"), U.open ? 1.f : 0.f, U.open ? 250.f : 180.f, U.open ? kEmphDecel : kEmphAccel);
    if (!U.open && t <= .01f) { Hide(&s); return; }
    const float m = 10, w = s.W() - 2 * m, h = s.H() - 2 * m;
    const bool right = !C.notificationCorner.ends_with(L"Left"), getting = U.stage == Stage::Getting;

    // Time runs only while it can be read: not under the pointer, not while downloading, not with nobody there.
    const double now = NowMs(), passed = now - U.seen;
    U.seen = now;
    LASTINPUTINFO input{sizeof(input)};
    const bool there = GetLastInputInfo(&input) && GetTickCount() - input.dwTime < 60000;
    if (U.open && !getting && !s.in.inside && there && (U.left -= passed) <= 0) U.open = false;
    if (U.open) WakeIn(500);

    // Swiped away sideways, as the other cards.
    if (s.in.down) U.drag = s.in.x - s.in.px;
    else if (U.drag) {
        if (std::abs(U.drag) > w / 3) { U.open = false; U.thrown = true; }
        else if (std::abs(U.drag) > 6) s.in.click = false;
        if (!U.thrown) U.drag = 0;
    }
    if (t < .99f || !U.open) g_frameWanted = true;
    if (s.in.down) s.dirty = true;

    ComPtr<ID2D1Layer> layer;
    G.dc->CreateLayer(&layer);
    const float faded = t * (1 - std::min(1.f, std::abs(U.drag) / w));
    G.dc->SetTransform(D2D1::Matrix3x2F::Translation(U.drag + (right ? 1 : -1) * (1 - t) * 24, 0));
    G.dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), faded), layer.Get());
    const auto box = R(m, m, w, h);
    for (int i = 4; i >= 1; i--) Fill(R(m - i * 2, m - i * 2 + 2, w + i * 4, h + i * 4), 18 + i * 2.f, Col{0, 0, 0, .05f});
    const auto cross = R(m + w - 38, m + 8, 28, 28);
    const bool closes = !getting && U.open && Clicked(cross);
    Fill(box, 18, !getting && Hover(box) && !Hover(cross) ? Mix(T.onSurface, T.surfaceContainer, .08f) : T.surfaceContainer);
    Stroke(box, 18, T.outlineVariant.alpha(.6f));
    Logo(m + 39, m + h / 2, 40, T.primary);
    std::wstring title;
    if (getting) title = Fmt(Tr(L"Downloading Pebble Shell %ls"), U.version.c_str());
    else title = U.stage == Stage::Failed ? std::wstring(Tr(L"The update did not work")) : Fmt(Tr(L"Pebble Shell %ls is ready"), U.version.c_str());
    const float tx = m + 74, tw = kCardText;
    Text(title, R(tx, m + 14, tw - 24, 24), 15, T.onSurface, 650);
    if (getting) {
        Fill(R(tx, m + 50, tw, 5), 2.5f, T.secondaryContainer);
        Fill(R(tx, m + 50, std::max(5.f, tw * U.percent / 100.f), 5), 2.5f, T.primary);
    } else {
        Text(CardText(), R(tx, m + 39, tw, h - 48), 13, T.subtext, 450, 0, true);
        if (Button(cross, 14, T.surfaceContainer.alpha(0), T.onSurface) || closes) { U.open = false; }
        Icon(ic::close, m + w - 24, m + 22, 16, T.subtext);
        if (U.open && Hover(box)) s.hand = true;
        if (U.open && Clicked(box)) InstallUpdate();
    }
    G.dc->PopLayer();
    G.dc->SetTransform(D2D1::Matrix3x2F::Identity());
    if (!U.open) g_frameWanted = true;
}
}  // namespace PebbleApp
