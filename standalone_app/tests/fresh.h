// Scenario "fresh": the app looks for a newer version, says so once and installs it. Part of desk.cpp.
// Needs out/PebbleShellTestAppSetup.exe and, made with  build.ps1 -Test -As <a newer version> , out/as-<that version>.
static std::wstring FileVersion(const std::wstring& path) {
    DWORD none, n = GetFileVersionInfoSizeW(path.c_str(), &none); std::string b(n, 0); wchar_t* s = nullptr; UINT len = 0;
    return n && GetFileVersionInfoW(path.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\StringFileInfo\\040904B0\\ProductVersion", (void**)&s, &len) ? s : L"";
}
static std::wstring Out() { return self.substr(0, self.rfind(L'\\') + 1); }
static std::wstring NextSetup() { const wchar_t* n = _wgetenv(L"PEBBLE_NEXT"); return Out() + (n ? n : L"") + L"\\PebbleShellTestAppSetup.exe"; }  // see run.sh
static void InstallFirst() {  // the shell of this scenario is an installed one
    oldName = FileVersion(Out() + L"PebbleShellTestAppSetup.exe"); newName = FileVersion(NextSetup());
    const std::wstring key = L"Software\\PebbleShellAppSetupTest"; RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
    HANDLE i = Start(Out() + L"PebbleShellTestAppSetup.exe", L"--install --no-launch"); DWORD code = 99; WaitForSingleObject(i, 30000); GetExitCodeProcess(i, &code);
    exe = dir + L"\\setup\\programs\\PebbleShell\\PebbleShellTest.exe"; Say(!code && FileVersion(exe) == V(L"v1.0.1"), V("v1.0.1 is installed by its setup")); GitHub::Open(); GitHub::Offer(V("v1.0.1"), "", "");
}
static int Stage() { return (int)Cmd(100, 41); }  // 0 nothing, 1 ready, 2 downloading, 3 failed; 16 card open, 32 looking, 64 card waits
static int LookNow() { Cmd(100, 40); Until([] { return !(Stage() & 32); }, 20000); Sleep(300); return Stage(); }
static HWND CardWindow() { return (HWND)Cmd(100, 42); }
static void Picture(int kind, const wchar_t* as) { Sleep(700); Cmd(101); WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\shot-" + std::to_wstring(kind) + L"-*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) { Say(false, "a picture"); return; } FindClose(h); MoveFileExW((dir + L"\\" + f.cFileName).c_str(), (dir + L"\\" + as).c_str(), MOVEFILE_REPLACE_EXISTING); }
static void Mouse(HWND h, int x0, int x1, int y) { PostMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x0, y)); Sleep(120); if (x1 != x0) { PostMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM((x0 + x1) / 2, y)); Sleep(80); PostMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x1, y)); Sleep(120); } PostMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(x1, y)); Sleep(80); PostMessageW(h, WM_MOUSELEAVE, 0, 0); }
static DWORD ShellPid() { DWORD id = 0; GetWindowThreadProcessId(Msg(), &id); return id; }
static int Downloads() { int n = 0; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\PebbleShellUpdate-*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileW(h, &f)); FindClose(h); } return n; }
static std::vector<std::pair<std::string, std::string>> Settings() {  // "name":"value" of an export
    Cmd(100, 15); auto s = File(L"profile.json"); std::vector<std::pair<std::string, std::string>> all;
    for (size_t a = 0; (a = s.find("\":\"", a)) != s.npos; a += 3) { size_t n = s.rfind('"', a - 1), e = s.find('"', a + 3); if (n != s.npos && e != s.npos) all.push_back({s.substr(n + 1, a - n - 1), s.substr(a + 3, e - a - 3)}); } return all;
}
static void Fresh(const std::wstring& what, HANDLE& p, DWORD& pid, HWND& t, HANDLE& g) {
    if (what != L"fresh") return;
    const auto good = GitHub::Load(NextSetup()), hash = GitHub::Sha(good), sums = GitHub::Sums(hash); const std::string bad(64, 'a'); Say(good.size() > 1000000, V("(there is a v1.0.1r1 to update to)"));
    Say(GitHub::count == 0 && Cmd(100, 40) >= 0, "nothing is asked in the first moments"); Until([] { return !(Stage() & 32); });
    Say(Stage() == 0 && GitHub::count == 1 && Cmd(100, 43) > 80000, "the same version: one question, nothing to do, again in a day");
    GitHub::Offer("v1.0.0", good, sums); Say(LookNow() == 0, "an older one is not offered"); GitHub::Offer("v1.0r99", good, sums); Say(LookNow() == 0, "v1.0r99 is older too");
    GitHub::Offer("nightly", good, sums); Say(LookNow() == 0, "a name that is no version is not offered");
    GitHub::Offer(V("v1.0.1r1"), "", ""); Say(LookNow() == 0 && Cmd(100, 43) > 80000, "a newer release without the app: nothing, no error"); GitHub::Offer(V("v1.0.1r1"), "", bad + "  pebble-shell.wh.cpp\n"); Say(LookNow() == 0, "one whose list does not name the app's setup: the same");
    SetEnvironmentVariableA("PEBBLE_TEST_GITHUB", GitHub::base.c_str());
    // a program in front
    GitHub::Offer(V("v1.0.1r1"), good, sums); int before = GitHub::count; Put(L"busy.txt", "1"); Say(Cmd(100, 40) == 0 && GitHub::count == before, "not while a game owns the display"); DeleteFileW((dir + L"\\busy.txt").c_str());
    { HANDLE q = Start(Gui(), L"--stand Movie 0 0 " + std::to_wstring(GetSystemMetrics(SM_CXSCREEN)) + L" " + std::to_wstring(GetSystemMetrics(SM_CYSCREEN)) + L" bare"); HWND m = nullptr; Until([&] { return (m = FindWindowW(L"Movie", nullptr)) && IsWindowVisible(m); }); Sleep(1500); Say(Cmd(100, 40) == 0 && GitHub::count == before, "nor while a window fills the display"); TerminateProcess(q, 0); Sleep(1500); }
    // do not disturb
    Cmd(100, 22); Sleep(800); int s = LookNow(); Sleep(11000); Say((s & 7) == 1 && (Stage() & 64) && !(Stage() & 16), "found during do not disturb: the card waits"); Cmd(100, 22); Say(Until([] { return (Stage() & 16) != 0; }, 14000) && CardWindow(), "and comes when that is over");
    Picture(12, L"card-ready.png"); RECT r{}; GetWindowRect(CardWindow(), &r); int w = r.right - r.left, h = r.bottom - r.top; printf("      card [%ld,%ld %dx%d]\n", r.left, r.top, w, h);
    Mouse(CardWindow(), w / 2, w / 2 + w / 5, h / 2); Sleep(500); Say((Stage() & 23) == 17, "a short swipe does nothing"); Mouse(CardWindow(), w / 4, w - 20, h / 2); Say(Until([] { return !CardWindow(); }, 3000) && (Stage() & 7) == 1, "a long one puts it away, nothing is downloaded");
    LookNow(); Sleep(11000); Say((Stage() & 87) == 1, "the same version does not come up again");
    Cmd(100, 18); Sleep(500); Cmd(100, 13); Picture(8, L"about-ready.png"); Put(L"set.txt", "language = tr\n"); Cmd(100, 37); Picture(8, L"about-ready-tr.png"); Put(L"set.txt", "language = en\n"); Cmd(100, 37); Cmd(100, 4);
    Cmd(100, 14);  // a changed setting, to see that it stays
    Set("barStyle = floatGlass\npanelLink = 0\npanelStyle = transparent\nshowKeys = 0\ntimeFormat = H:mm:ss\nnightLightKelvin = 3300\n"); const auto mine = Settings();
    before = GitHub::count; Start(exe, L"--exit"); WaitForSingleObject(p, 20000); p = Shell(&pid, &t); Sleep(11000); Say((Stage() & 87) == 1 && GitHub::count == before, "after a restart the button is there, without a card or a question");
    // downloads that must not be used
    GitHub::Offer(V("v1.0.1r1"), good, GitHub::Sums(bad)); Cmd(7); Say(Until([] { return (Stage() & 7) == 3; }, 20000), "wrong hash: the update fails"); Say(ShellPid() == pid && !Downloads() && FileVersion(exe) == V(L"v1.0.1"), "the file is deleted, the old version runs on"); Until([] { return CardWindow() != nullptr; }, 3000); Picture(12, L"card-damaged.png"); Put(L"set.txt", "language = tr\n"); Cmd(100, 37); Picture(12, L"card-damaged-tr.png"); Put(L"set.txt", "language = en\n"); Cmd(100, 37);
    GitHub::Offer(V("v1.0.1r1"), good.substr(0, good.size() - 5000), sums); Cmd(7); Until([] { return (Stage() & 7) == 2; }, 3000); Say(Until([] { return (Stage() & 7) == 3; }, 20000) && ShellPid() == pid && !Downloads(), "a file that is too short: the same");
    auto old = GitHub::Load(Out() + L"PebbleShellTestAppSetup.exe"); GitHub::Offer(V("v1.0.1r1"), old, GitHub::Sums(GitHub::Sha(old))); Cmd(7); Until([] { return (Stage() & 7) == 2; }, 3000); Say(Until([] { return (Stage() & 7) == 3; }, 20000) && ShellPid() == pid && !Downloads(), "a right hash but another version inside: the same");
    GitHub::Offer(V("v1.0.1r1"), good, sums); GitHub::cut = true; Cmd(7); Until([] { return (Stage() & 7) == 2; }, 3000); Say(Until([] { return (Stage() & 7) == 3; }, 30000) && ShellPid() == pid && !Downloads(), "the connection breaks: the same"); GitHub::cut = false;
    Cmd(100, 4); Cmd(100, 18); Cmd(100, 4); Sleep(500); Cmd(100, 13); Picture(8, L"about-failed.png"); Cmd(100, 4);
    // a setup that cannot write: it puts everything back and starts the old one
    HANDLE hold = CreateFileW((exe.substr(0, exe.rfind(L'\\')) + L"\\PebbleShellTestHost32.dll.new").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD first = pid; Cmd(7); Say(Until([&] { DWORD id = ShellPid(); return id && id != first; }, 60000), "the new setup cannot write its files: the old version is started again"); CloseHandle(hold);
    pid = ShellPid(); p = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_TERMINATE, FALSE, pid); Say(Until([] { return (Stage() & 23) == 19; }, 20000), "and tells that it did not work"); Picture(12, L"card-failed.png"); Say(FileVersion(exe) == V(L"v1.0.1"), "its files are the old ones");
    // the real thing, by a click on that card
    GitHub::slow = 40; HWND c = CardWindow(); GetWindowRect(c, &r); first = pid; Mouse(c, (r.right - r.left) / 2, (r.right - r.left) / 2, (r.bottom - r.top) / 2); Say(Until([] { return (Stage() & 7) == 2; }, 5000), "a click on the card starts the download"); Sleep(1500); Picture(12, L"card-getting.png");
    HWND front = GetForegroundWindow(); (void)front; Say(Until([&] { DWORD id = ShellPid(); return id && id != first; }, 90000), "the app closes and opens again by itself"); pid = ShellPid(); p = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_TERMINATE, FALSE, pid); t = FindWindowW(L"PebbleShellTiling", nullptr); Sleep(4000);
    wchar_t v[100]{}; DWORD n = sizeof(v); RegGetValueW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest\\Uninstall", L"DisplayVersion", RRF_RT_REG_SZ, nullptr, v, &n); Say(FileVersion(exe) == V(L"v1.0.1r1") && !wcscmp(v, V(L"v1.0.1r1")), V("it is v1.0.1r1 now, in Settings > Apps too"));
    Cmd(100, 36); Say(File(L"report.txt").find(V("Version: v1.0.1r1")) != std::string::npos, "the running shell says so as well"); Cmd(100, 15); Say(File(L"profile.json").find("\"innerGap\":\"24\"") != std::string::npos, "the settings stayed"); Sleep(8000); Say(Stage() == 0 && LookNow() == 0, "nothing more to update to");
    { const auto now = Settings(); int lost = 0; for (auto& [n, v] : mine) if (n != "version" && std::find(now.begin(), now.end(), std::pair{n, v}) == now.end()) { lost++; printf("      changed: %s = %s\n", n.c_str(), v.c_str()); } printf("      %d settings before, %d now\n", (int)mine.size(), (int)now.size()); for (auto& x : now) if (std::none_of(mine.begin(), mine.end(), [&](auto& o) { return o.first == x.first; })) printf("      new: %s = %s\n", x.first.c_str(), x.second.c_str()); Say(mine.size() > 5 && !lost, "every setting is as it was"); }
    // the switch
    GitHub::Offer("v1.0.1r99", good, sums); Cmd(10); before = GitHub::count; Cmd(100, 40); Sleep(1500); Say(Stage() == 0 && GitHub::count == before, "switched off: nothing is asked"); Cmd(10); Cmd(100, 40); Say(Until([&] { return GitHub::count > before; }, 5000), "switched on again: it is"); Until([] { return !(Stage() & 32); });
    auto all = GitHub::Asked(); std::string heads = all.substr(0, all.find("\r\n\r\n")); for (size_t a = 0; (a = heads.find("\r\n", a)) != heads.npos; a += 9) heads.replace(a, 2, "\n      "); printf("      a whole question:\n      %s\n", heads.c_str());
    char me[256]{}, pc[256]{}; GetEnvironmentVariableA("USERNAME", me, 256); GetEnvironmentVariableA("COMPUTERNAME", pc, 256); Say(all.find(me) == all.npos && all.find(pc) == all.npos && all.find("Cookie") == all.npos && all.find("Referer") == all.npos && all.find(V("v1.0.1 ")) == all.npos && all.find(V("v1.0.1/")) == all.npos, "no user, computer, cookie or own version in any of them");
    // nobody there
    closesocket(GitHub::door); GitHub::door = INVALID_SOCKET; Sleep(200); Cmd(100, 40); Until([] { return !(Stage() & 32); }, 60000); LRESULT again = Cmd(100, 43); Say(!(Stage() & 7 & ~1) && again > 3000 && again <= 3600, "offline: quiet, again in an hour");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\PebbleShellAppSetupTest"); g = nullptr;
}
