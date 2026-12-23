// Windows' own do not disturb follows the shell's. Part of app.cpp.
//
// The object is the one behind the switch in Windows' settings. It has no documentation, so every answer is checked and a
// failure only means that Windows' switch stays where it is. What Windows had before is noted first: it is given back when
// the shell's do not disturb goes off, at the end and after a crash. If the user had it on already, nothing is changed.

namespace PebbleApp {
namespace {
constexpr wchar_t kQuietNote[] = L"windowsDndBefore";
constexpr wchar_t kQuietOff[] = L"Microsoft.QuietHoursProfile.Unrestricted";
constexpr wchar_t kQuietOn[] = L"Microsoft.QuietHoursProfile.PriorityOnly";
std::mutex g_quietSwitch;
std::atomic<bool> g_ownsQuiet{false};

struct __declspec(novtable) IQuietHoursSettings : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetUserSelectedProfile(LPWSTR* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutUserSelectedProfile(LPCWSTR id) = 0;
};
constexpr GUID kQuietClass{0xf53321fa, 0x34f8, 0x4b7f, {0xb9, 0xa3, 0x36, 0x18, 0x77, 0xcb, 0x94, 0xcf}};
constexpr GUID kQuietInterface{0x6bff4732, 0x81ec, 0x4ffb, {0xae, 0x67, 0xb6, 0xc1, 0xbc, 0x29, 0x63, 0x1f}};

#ifdef PEBBLE_TEST
std::wstring WindowsQuiet() {
    std::string s;
    return ReadAll(TestWorld::File(L"quiet.txt"), s) ? Wide(s) : kQuietOff;
}
bool SetWindowsQuiet(const std::wstring& id) {
    auto s = Utf8(id);
    TestWorld::Put(TestWorld::File(L"quiet.txt"), s.data(), s.size());
    TestWorld::Log(("quiet " + s).c_str());
    return true;
}
#else
ComPtr<IQuietHoursSettings> QuietObject() {
    ComPtr<IUnknown> any;
    ComPtr<IQuietHoursSettings> q;
    if (SUCCEEDED(CoCreateInstance(kQuietClass, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&any)))) any->QueryInterface(kQuietInterface, (void**)q.GetAddressOf());
    return q;
}
std::wstring WindowsQuiet() {
    std::wstring s;
    LPWSTR id = nullptr;
    if (auto q = QuietObject(); q && SUCCEEDED(q->GetUserSelectedProfile(&id)) && id) s = id;
    CoTaskMemFree(id);
    return s;
}
bool SetWindowsQuiet(const std::wstring& id) {
    auto q = QuietObject();
    return q && SUCCEEDED(q->PutUserSelectedProfile(id.c_str())) && WindowsQuiet() == id;
}
#endif

// Needs COM on the calling thread; it asks another process, so never while drawing.
void Quiet(bool on) {
    auto before = Storage().Text(kQuietNote);
    if (on && before.empty()) {
        if (WindowsQuiet() != kQuietOff || !Storage().SetText(kQuietNote, kQuietOff)) return;
        if (SetWindowsQuiet(kQuietOn)) g_ownsQuiet = true;
        else Storage().SetText(kQuietNote, L"");
    } else if (on) {
        g_ownsQuiet = true;
    } else if (!before.empty()) {
        auto now = WindowsQuiet();
        if (now.empty()) return;  // no answer: the note stays, the next start tries again
        if (now == kQuietOn && !SetWindowsQuiet(before)) return;
        Storage().SetText(kQuietNote, L"");
        g_ownsQuiet = false;
    }
}
void SwitchQuiet(bool on) { std::lock_guard g(g_quietSwitch); Quiet(on); }
}  // namespace

bool OwnsQuiet() { return g_ownsQuiet; }
// Called whenever the shell's do not disturb changes; does the slow COM call off the drawing threads.
void MirrorDnd(bool on) { Work([on] { SwitchQuiet(on && !g_ended && BoolSetting(L"windowsDnd", true)); }); }
}  // namespace PebbleApp
