// The newest release on GitHub: is there one newer than this file, and fetching its installer.
// Only https to github.com (in trial mode also http to 127.0.0.1). Sends no data about the user
// or the computer: plain GET requests with a generic user agent, no cookies.
// The SHA-256 comes from the same release as the file, so it finds broken downloads, not a
// changed release on GitHub itself.
// Included by setup.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#include <winhttp.h>

namespace latest {

inline wstring g_base = L"https://github.com/anlyetim/pebble-shell";
inline bool g_trial = false;  // trial mode: g_base is a stand-in on 127.0.0.1 over http
constexpr DWORD kWaitMs = 6000;  // how long the window waits for the answer about the newest release
const wchar_t* const kFile = L"PebbleShellWindhawkInstaller.exe";

struct Net {
    HINTERNET h = nullptr;
    Net(HINTERNET v) : h(v) {}
    Net(const Net&) = delete;
    ~Net() { if (h) WinHttpCloseHandle(h); }
};

struct Got {
    DWORD error = 0;  // nonzero: no answer
    DWORD status = 0;
    wstring location, url;  // Location header; the address the answer finally came from
    string body;
    bool cut = false;  // fewer bytes than the server announced
};

// One GET. follow: follow redirects (never from https to http). more(sofar, total) == false stops.
inline Got Get(const wstring& url, bool follow, size_t limit, int timeoutMs, const std::function<bool(size_t, size_t)>& more = {}) {
    Got g;
    URL_COMPONENTS u{sizeof u};
    wchar_t host[256], path[2048];
    u.lpszHostName = host; u.dwHostNameLength = ARRAYSIZE(host);
    u.lpszUrlPath = path; u.dwUrlPathLength = ARRAYSIZE(path);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) { g.error = GetLastError(); return g; }
    bool https = u.nScheme == INTERNET_SCHEME_HTTPS;
    if (!https && !(g_trial && wstring(host) == L"127.0.0.1")) { g.error = ERROR_ACCESS_DENIED; return g; }
    Net s(WinHttpOpen(L"PebbleShellInstaller", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!s.h) { g.error = GetLastError(); return g; }
    WinHttpSetTimeouts(s.h, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
    Net c(WinHttpConnect(s.h, host, u.nPort, 0));
    Net r(c.h ? WinHttpOpenRequest(c.h, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, https ? WINHTTP_FLAG_SECURE : 0) : nullptr);
    if (!r.h) { g.error = GetLastError(); return g; }
    DWORD policy = follow ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD noCookies = WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(r.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy);
    WinHttpSetOption(r.h, WINHTTP_OPTION_DISABLE_FEATURE, &noCookies, sizeof noCookies);
    if (!WinHttpSendRequest(r.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(r.h, nullptr)) {
        g.error = GetLastError();
        return g;
    }
    DWORD n = sizeof g.status;
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &g.status, &n, WINHTTP_NO_HEADER_INDEX);
    wchar_t b[4096];
    n = sizeof b;
    if (WinHttpQueryHeaders(r.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, b, &n, WINHTTP_NO_HEADER_INDEX)) g.location.assign(b, n / sizeof(wchar_t));
    n = sizeof b;
    if (WinHttpQueryOption(r.h, WINHTTP_OPTION_URL, b, &n)) g.url.assign(b, n / sizeof(wchar_t));
    DWORD64 total = 0;
    n = sizeof b;
    if (WinHttpQueryHeaders(r.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, b, &n, WINHTTP_NO_HEADER_INDEX)) total = _wcstoui64(b, nullptr, 10);
    if (total > limit) { g.error = ERROR_FILE_TOO_LARGE; return g; }
    if (g.status != 200) return g;
    char chunk[65536];
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(r.h, chunk, sizeof chunk, &got)) { g.error = GetLastError(); return g; }
        if (!got) break;
        g.body.append(chunk, got);
        if (g.body.size() > limit) { g.error = ERROR_FILE_TOO_LARGE; return g; }
        if (more && !more(g.body.size(), (size_t)total)) { g.error = ERROR_CANCELLED; return g; }
    }
    g.cut = total && g.body.size() != total;
    return g;
}

// Where an answer may come from: the address asked for, or GitHub's file storage.
inline bool Trusted(const wstring& url) {
    if (g_trial) return url.rfind(L"http://127.0.0.1:", 0) == 0;
    URL_COMPONENTS u{sizeof u};
    wchar_t host[256];
    u.lpszHostName = host; u.dwHostNameLength = ARRAYSIZE(host);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) return false;
    wstring h = host;
    for (auto& ch : h) ch = towlower(ch);
    auto ends = [&](const wstring& e) { return h.size() > e.size() && h.compare(h.size() - e.size(), e.size(), e) == 0; };
    return h == L"github.com" || ends(L".githubusercontent.com");
}

struct Check {
    wstring tag;      // the newest release, like v1.0.1r1
    int order = -2;   // the newest against this file: 1 newer, 0 the same, -1 older, -2 not known
    wstring problem;  // why it is not known
};

// GitHub answers /releases/latest with a redirect to /releases/tag/<tag>: no API, no limit per hour.
inline Check FindLatest() {
    Check c;
    Got g = Get(g_base + L"/releases/latest", false, 65536, 5000);
    if (g.error) { c.problem = T(L"No answer from GitHub.", L"GitHub'dan yanıt gelmedi."); return c; }
    wstring want = g_base + L"/releases/tag/";
    if (g.status < 300 || g.status > 399 || g.location.rfind(want, 0) != 0) {
        c.problem = T(L"GitHub's answer could not be understood.", L"GitHub'ın yanıtı anlaşılamadı.");
        return c;
    }
    c.tag = g.location.substr(want.size());
    if (Installer::ReleaseOrder(c.tag).empty()) {
        c.problem = T(L"GitHub names a version this setup does not know: ", L"GitHub'ın bildirdiği sürüm tanınmıyor: ") + c.tag.substr(0, 40);
        c.tag.clear();
        return c;
    }
    c.order = Installer::CompareReleases(c.tag, PEBBLE_RELEASE);
    return c;
}

inline wstring ProductVersion(const wstring& file) {
    DWORD zero = 0, n = GetFileVersionInfoSizeW(file.c_str(), &zero);
    if (!n) return {};
    string data(n, '\0');
    wchar_t* v = nullptr;
    UINT len = 0;
    if (!GetFileVersionInfoW(file.c_str(), 0, n, data.data()) ||
        !VerQueryValueW(data.data(), L"\\StringFileInfo\\040904B0\\ProductVersion", (void**)&v, &len) || !len) return {};
    return wstring(v, wcsnlen(v, len));
}

// A new folder of its own: one that did not exist before. When this runs as administrator, under
// ProgramData and writable only by administrators, so nobody can swap the file before it starts.
inline wstring FreshFolder(bool admin) {
    wstring base;
    if (admin) {
        wchar_t* pd = nullptr;
        if (SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &pd) != S_OK) throw Failure{L"ProgramData", GetLastError()};
        base = Join(Join(pd, L"PebbleShellSetup"), L"updates");
        CoTaskMemFree(pd);
        CreateDirectoryW(Parent(base).c_str(), nullptr);
    } else {
        wchar_t t[MAX_PATH + 1];
        DWORD n = GetTempPathW(ARRAYSIZE(t), t);
        if (!n || n > MAX_PATH) throw Failure{L"TEMP", GetLastError()};
        base = wstring(t, n);
        if (base.back() == L'\\') base.pop_back();
    }
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (admin && !ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)", SDDL_REVISION_1, &sd, nullptr))
        throw Failure{T(L"The download folder could not be made.", L"İndirme klasörü oluşturulamadı."), GetLastError()};
    SECURITY_ATTRIBUTES sa{sizeof sa, sd, FALSE};
    if (admin) CreateDirectoryW(base.c_str(), &sa);
    // What earlier downloads left behind, if nothing uses it any more.
    WIN32_FIND_DATAW f;
    HANDLE e = FindFirstFileW(Join(base, L"PebbleShellUpdate-*").c_str(), &f);
    if (e != INVALID_HANDLE_VALUE) {
        do {
            if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            wstring d = Join(base, f.cFileName);
            DeleteFileW(Join(d, kFile).c_str());
            RemoveDirectoryW(d.c_str());
        } while (FindNextFileW(e, &f));
        FindClose(e);
    }
    for (int i = 0; i < 8; i++) {
        unsigned char r[8];
        BCryptGenRandom(nullptr, r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        wstring d = Join(base, L"PebbleShellUpdate-");
        for (unsigned char x : r) { d += L"0123456789abcdef"[x >> 4]; d += L"0123456789abcdef"[x & 15]; }
        if (CreateDirectoryW(d.c_str(), admin ? &sa : nullptr)) { if (sd) LocalFree(sd); return d; }
    }
    if (sd) LocalFree(sd);
    throw Failure{T(L"The download folder could not be made.", L"İndirme klasörü oluşturulamadı."), GetLastError()};
}

struct Fetched {
    wstring file;
    HANDLE lock = nullptr;  // open, others may only read: the file cannot change until it runs
};

// Downloads the installer of release `tag` and its SHA256SUMS.txt, and checks both. Throws Failure.
inline Fetched Fetch(const wstring& tag, bool admin, const std::function<bool(size_t, size_t)>& more) {
    wstring at = g_base + L"/releases/download/" + tag + L"/";
    auto broken = [](const wchar_t* what) { return Failure{wstring(T(L"The download was not completed: ", L"İndirme tamamlanmadı: ")) + what}; };
    Got sums = Get(at + L"SHA256SUMS.txt", true, 65536, 15000);
    if (sums.error == ERROR_CANCELLED) throw Failure{T(L"Download cancelled.", L"İndirme iptal edildi."), 0, true};
    if (sums.error || sums.status != 200 || sums.cut || !Trusted(sums.url)) throw broken(L"SHA256SUMS.txt");
    // "<64 hex>  PebbleShellWindhawkInstaller.exe" (sha256sum writes a * before the name for binary files)
    string want;
    size_t a = 0;
    while (a < sums.body.size() && want.empty()) {
        size_t e = sums.body.find('\n', a);
        string line = sums.body.substr(a, e == string::npos ? string::npos : e - a);
        a = e == string::npos ? sums.body.size() : e + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        string name = line.size() > 66 ? line.substr(66) : "";
        if (!name.empty() && name[0] == '*') name.erase(0, 1);
        if (name == "PebbleShellWindhawkInstaller.exe" && line[64] == ' ' && line.find_first_not_of("0123456789abcdef") >= 64) want = line.substr(0, 64);
    }
    if (want.empty()) throw broken(T(L"SHA256SUMS.txt does not name the installer", L"SHA256SUMS.txt kurulum dosyasını içermiyor"));
    Got exe = Get(at + kFile, true, 64 * 1024 * 1024, 15000, more);
    if (exe.error == ERROR_CANCELLED) throw Failure{T(L"Download cancelled.", L"İndirme iptal edildi."), 0, true};
    if (exe.error || exe.status != 200 || exe.cut || !Trusted(exe.url)) throw broken(kFile);
    if (Installer::Sha256(exe.body) != want)
        throw Failure{T(L"The downloaded file has the wrong SHA-256. It was not started.", L"İndirilen dosyanın SHA-256'sı yanlış. Başlatılmadı.")};

    wstring dir = FreshFolder(admin), file = Join(dir, kFile);
    {
        Handle w(CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr));
        DWORD n = 0;
        if (!w || !WriteFile(w.h, exe.body.data(), (DWORD)exe.body.size(), &n, nullptr) || n != exe.body.size())
            throw Failure{T(L"The download could not be saved.", L"İndirilen dosya kaydedilemedi."), GetLastError()};
    }
    // From now on others may only read it, until it has started. Checked again as it is on disk.
    Fetched f{file, CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr)};
    if (f.lock == INVALID_HANDLE_VALUE) throw Failure{T(L"The download could not be opened.", L"İndirilen dosya açılamadı."), GetLastError()};
    string disk(exe.body.size() + 1, '\0');
    DWORD n = 0;
    ReadFile(f.lock, disk.data(), (DWORD)disk.size(), &n, nullptr);
    disk.resize(n);
    wstring pv = ProductVersion(file);
    if (Installer::Sha256(disk) != want || pv != tag) {
        CloseHandle(f.lock);
        DeleteFileW(file.c_str());
        RemoveDirectoryW(dir.c_str());
        throw Failure{pv != tag ? T(L"The downloaded file is not the installer of ", L"İndirilen dosya şu sürümün kurulumu değil: ") + tag
                                : wstring(T(L"The downloaded file has the wrong SHA-256. It was not started.", L"İndirilen dosyanın SHA-256'sı yanlış. Başlatılmadı."))};
    }
    return f;
}

// Starts the downloaded installer. It never looks for a newer one itself (--no-update).
inline HANDLE Launch(Fetched& f, const wstring& args, bool console) {
    wstring cmd = L"\"" + f.file + L"\" --no-update " + args;
    STARTUPINFOW si{sizeof si};
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    bool pass = console && out && out != INVALID_HANDLE_VALUE;
    if (pass) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = out;
        si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        for (HANDLE h : {si.hStdInput, si.hStdOutput, si.hStdError}) if (h && h != INVALID_HANDLE_VALUE) SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, ARRAYSIZE(sys));
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(f.file.c_str(), cmd.data(), nullptr, nullptr, pass, 0, nullptr, sys, &si, &pi);
    DWORD err = GetLastError();
    CloseHandle(f.lock);  // it runs now: Windows keeps a running program's file from being changed
    f.lock = nullptr;
    if (!ok) throw Failure{T(L"The downloaded installer could not be started.", L"İndirilen kurulum başlatılamadı."), err};
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

}  // namespace latest
