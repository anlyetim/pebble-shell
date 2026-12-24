// Test build only, inside namespace PebbleWall: stands in for Windows' wallpaper. Two displays, one of them upright. What they
// show is kept in wall-1.txt and wall-2.txt of the test folder, so that the guard and the uninstaller see it as well.
struct TestDesk : Desk {
    static std::wstring Widen(const std::string& s) { std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())); return w; }
    static std::string Narrow(const std::wstring& w) { std::string s(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr); return s; }
    static std::wstring In(const std::wstring& name) { return PebbleApp::DataFolder() + L"\\" + name; }
    static std::wstring Kept(const std::wstring& name) { std::string s; return PebbleApp::ReadAll(In(name), s) ? Widen(s) : L""; }
    static void Keep(const std::wstring& name, const std::wstring& text) {
        const std::string s = Narrow(text);
        HANDLE f = CreateFileW(In(name).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD put;
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, s.data(), DWORD(s.size()), &put, nullptr); CloseHandle(f); }
    }
    std::vector<Display> Displays() override { return {{L"wall-1", {0, 0, 1920, 1080}}, {L"wall-2", {1920, 0, 3000, 1920}}}; }
    std::wstring Get(const std::wstring& id) override { return Kept(id + L".txt"); }
    bool Set(const std::wstring& id, const std::wstring& file) override {
        Keep(id + L".txt", file);
        Keep(L"wall-count.txt", std::to_wstring(_wtoi(Kept(L"wall-count.txt").c_str()) + 1));
        return true;
    }
    int Position() override { const auto s = Kept(L"wall-position.txt"); return s.empty() ? 4 : _wtoi(s.c_str()); }
    void SetPosition(int p) override { Keep(L"wall-position.txt", std::to_wstring(p)); }
    COLORREF Color() override { return 0; }
    void SetColor(COLORREF) override {}
    bool GetSlides(Slides&) override { return false; }
    void SetSlides(const Slides&) override {}
    bool Spotlight() override { return false; }
    std::wstring Folder() override { return In(L"Wallpapers"); }
    std::wstring Copied(int, int) override { return In(L"transcoded.jpg"); }
    bool Busy() override { return false; }
    bool OtherPaints() override { return false; }
    bool Seen(const RECT&) override { return true; }
};
