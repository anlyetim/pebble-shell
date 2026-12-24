// Finding, downloading and checking the newest release. Shared by the setup and by the app, after package.h.
//
// What is asked, and of whom: https://github.com/anlyetim/pebble-shell/releases/latest answers with the address of the
// newest release, whose last part is its version. SHA256SUMS.txt and PebbleShellAppSetup.exe come from that release.
// Nothing about the user or the computer is sent, and nothing but these two addresses is followed.
//
// What the check is worth: the list with the hash comes from the same place as the file. It finds a broken or mixed-up
// download, not a release put there by somebody who took over the GitHub account.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "package.h"

namespace Update {
using std::wstring;

enum class Answer {
    Newer,      // there is a newer release with a setup for the app
    Current,    // nothing newer, or the newer release does not have the app (yet)
    Offline,    // no usable answer
};
struct Release {
    Answer answer = Answer::Offline;
    wstring version;   // "v1.0.1r1"
    std::string hash;  // SHA-256 of its setup, 64 small letters and digits
};

inline const wchar_t kSetup[] = L"PebbleShellAppSetup.exe";
constexpr DWORD kMostList = 64 << 10, kMostSetup = 64 << 20;

// The server. The test builds only ever speak to a stand-in on this computer, and to nobody when there is none.
inline const wstring& Base() {
    static const wstring base = [] {
#ifdef PEBBLE_TEST
        wchar_t b[200]{};
        GetEnvironmentVariableW(L"PEBBLE_TEST_GITHUB", b, 200);
        return wstring(!wcsncmp(b, L"http://127.0.0.1:", 17) ? b : L"http://127.0.0.1:9");
#else
        return wstring(L"https://github.com");
#endif
    }();
    return base;
}
inline wstring Releases() { return Base() + L"/anlyetim/pebble-shell/releases/"; }

// Encrypted, and GitHub: itself, or the hosts it keeps the files of releases on.
inline bool Allowed(const URL_COMPONENTS& u) {
    const wstring host(u.lpszHostName, u.dwHostNameLength);
#ifdef PEBBLE_TEST
    return host == L"127.0.0.1";
#else
    const wstring files = L".githubusercontent.com";
    return u.nScheme == INTERNET_SCHEME_HTTPS && u.nPort == INTERNET_DEFAULT_HTTPS_PORT && !u.dwUserNameLength &&
           (!_wcsicmp(host.c_str(), L"github.com") || (host.size() > files.size() && !_wcsicmp(host.c_str() + host.size() - files.size(), files.c_str())));
#endif
}

struct Handle {
    HINTERNET h = nullptr;
    Handle(HINTERNET v) : h(v) {}
    ~Handle() { if (h) WinHttpCloseHandle(h); }
    Handle(const Handle&) = delete;
    operator HINTERNET() const { return h; }
};

// One GET. Every redirect is looked at here before it is followed; with `moved` the first one is only told, not followed.
// Returns the status, 0 without a full answer. take: gets the parts, false stops.
using Take = std::function<bool(const BYTE* part, DWORD size, DWORD got, DWORD all)>;
inline DWORD Get(wstring url, wstring* moved, const Take& take, DWORD most) {
    Handle session = WinHttpOpen(L"PebbleShell", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!session) return 0;
    WinHttpSetTimeouts(session, 8000, 8000, 8000, 20000);
    for (int hop = 0; hop < 5; hop++) {
        URL_COMPONENTS u{sizeof(u)};
        u.dwHostNameLength = u.dwUrlPathLength = u.dwExtraInfoLength = u.dwUserNameLength = DWORD(-1);
        if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || !Allowed(u)) return 0;
        Handle server = WinHttpConnect(session, wstring(u.lpszHostName, u.dwHostNameLength).c_str(), u.nPort, 0);
        if (!server) return 0;
        const wstring path = wstring(u.lpszUrlPath, u.dwUrlPathLength) + wstring(u.lpszExtraInfo, u.dwExtraInfoLength);
        Handle r = WinHttpOpenRequest(server, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                      WINHTTP_FLAG_REFRESH | (u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0));
        if (!r) return 0;
        DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
        if (!WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off)) || !WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) ||
            !WinHttpReceiveResponse(r, nullptr)) return 0;
        DWORD status = 0, size = sizeof(status);
        if (!WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr)) return 0;
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            wchar_t to[4096]{};
            size = sizeof(to) - 2;
            if (!WinHttpQueryHeaders(r, WINHTTP_QUERY_LOCATION, nullptr, to, &size, nullptr)) return 0;
            url = to[0] == L'/' && to[1] != L'/' ? Base() + to : wstring(to);
            if (moved) { *moved = url; return status; }
            continue;
        }
        if (status != 200 || !take) return status;
        DWORD all = 0, got = 0, n = 0;
        size = sizeof(all);
        if (!WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &all, &size, nullptr)) all = 0;
        if (all > most) return 0;
        std::vector<BYTE> part(65536);
        for (;;) {
            if (!WinHttpReadData(r, part.data(), DWORD(part.size()), &n)) return 0;
            if (!n) break;
            got += n;
            if (got > most || !take(part.data(), n, got, all)) return 0;
        }
        return all && got != all ? 0 : 200;  // cut off
    }
    return 0;
}

// The hash of our setup in a SHA256SUMS.txt ("<hash>  <file>" lines), or empty.
inline std::string HashIn(const std::string& list) {
    for (size_t a = 0, b; a < list.size(); a = b + 1) {
        b = std::min(list.find('\n', a), list.size());
        std::string line = list.substr(a, b - a);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.size() < 66 || (line[64] != ' ' && line[64] != '\t')) continue;
        size_t at = line.find_first_not_of(" \t*", 64);
        if (at == line.npos || line.compare(at, line.npos, "PebbleShellAppSetup.exe")) continue;
        std::string hash = line.substr(0, 64);
        for (auto& c : hash) {
            if (c >= 'A' && c <= 'F') c += 32;
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return "";
        }
        return hash;
    }
    return "";
}

// Asks for the newest release and says whether it is newer than `mine`.
inline Release Look(const wstring& mine) {
    Release r;
    wstring to;
    const DWORD status = Get(Releases() + L"latest", &to, nullptr, 0);
    if (status < 300 || status > 399) return r;
    const wstring front = Releases() + L"tag/";
    if (to.size() <= front.size() || _wcsnicmp(to.c_str(), front.c_str(), front.size())) return r;
    const wstring tag = to.substr(front.size());
    const ULONGLONG there = Package::ReleaseNumber(tag), have = Package::ReleaseNumber(mine);
    if (!there || !have) return r;  // a name that is no version: better nothing than a wrong guess
    r.version = tag;
    r.answer = Answer::Current;
    if (there <= have) return r;
    std::string list;
    const DWORD got = Get(Releases() + L"download/" + tag + L"/SHA256SUMS.txt", nullptr, [&](const BYTE* p, DWORD n, DWORD, DWORD) { list.append((const char*)p, n); return true; }, kMostList);
    if (got == 404) return r;  // published without the app so far
    if (got != 200) { r.answer = Answer::Offline; return r; }
    r.hash = HashIn(list);
    if (!r.hash.empty()) r.answer = Answer::Newer;
    return r;
}

// ---- the file

inline std::string HashOf(HANDLE file) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    BYTE sum[32]{};
    std::string text;
    LARGE_INTEGER start{};
    bool ok = SetFilePointerEx(file, start, nullptr, FILE_BEGIN) && !BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) &&
              !BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0);
    std::vector<BYTE> part(65536);
    for (DWORD n = 0; ok; ) {
        ok = ReadFile(file, part.data(), DWORD(part.size()), &n, nullptr);
        if (!ok || !n) break;
        ok = !BCryptHashData(h, part.data(), n, 0);
    }
    if (ok && !BCryptFinishHash(h, sum, sizeof(sum), 0))
        for (BYTE b : sum) { text += "0123456789abcdef"[b >> 4]; text += "0123456789abcdef"[b & 15]; }
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return text;
}
// "v1.0.1r1", as the file's properties show it.
inline wstring VersionOf(const wstring& path) {
    DWORD none, n = GetFileVersionInfoSizeW(path.c_str(), &none);
    std::vector<BYTE> b(n);
    wchar_t* s = nullptr;
    UINT len = 0;
    return n && GetFileVersionInfoW(path.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\StringFileInfo\\040904B0\\ProductVersion", (void**)&s, &len) && len ? s : L"";
}

inline wstring DownloadRoot() {
#ifdef PEBBLE_TEST
    wchar_t own[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"PEBBLE_TEST_DIR", own, MAX_PATH)) return wstring(own) + L"\\";
#endif
    wchar_t t[MAX_PATH + 1]{};
    return GetTempPathW(MAX_PATH + 1, t) ? t : L"";
}
constexpr wchar_t kFolder[] = L"PebbleShellUpdate-";

enum class Fault { None, Download, Damaged, Disk };

// A downloaded and checked setup in a folder of its own. From before the check until this object goes, a handle that lets
// nobody write to, rename or delete the file (or its folder) stays open: what is started is what was checked.
class Setup {
    HANDLE hold_ = INVALID_HANDLE_VALUE;
    wstring folder_, file_;

public:
    Setup() = default;
    Setup(const Setup&) = delete;
    ~Setup() { Drop(); }
    const wstring& File() const { return file_; }
    // Lets go. A setup that still runs keeps its file; Sweep takes it another time.
    void Drop() {
        if (hold_ != INVALID_HANDLE_VALUE) CloseHandle(hold_);
        hold_ = INVALID_HANDLE_VALUE;
        if (!file_.empty()) DeleteFileW(file_.c_str());
        if (!folder_.empty()) RemoveDirectoryW(folder_.c_str());
        file_ = folder_ = L"";
    }
    Fault Fetch(const Release& r, const std::function<void(int percent)>& progress) {
        Drop();
        GUID g{};
        wchar_t id[40]{};
        if (r.answer != Answer::Newer || r.hash.size() != 64) return Fault::Damaged;
        if (FAILED(CoCreateGuid(&g)) || !StringFromGUID2(g, id, 40)) return Fault::Disk;
        const wstring folder = DownloadRoot() + kFolder + wstring(id + 1, 36);
        if (!CreateDirectoryW(folder.c_str(), nullptr)) return Fault::Disk;  // also when there already is one
        folder_ = folder;
        file_ = folder + L"\\" + kSetup;
        HANDLE f = CreateFileW(file_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) { Drop(); return Fault::Disk; }
        bool disk = true;
        const DWORD status = Get(Releases() + L"download/" + r.version + L"/" + kSetup, nullptr, [&](const BYTE* p, DWORD n, DWORD got, DWORD all) {
            DWORD put = 0;
            disk = WriteFile(f, p, n, &put, nullptr) && put == n;
            if (disk && all && progress) progress(int(got * 100ull / all));
            return disk;
        }, kMostSetup);
        CloseHandle(f);
        if (status != 200) { Drop(); return disk ? Fault::Download : Fault::Disk; }
        hold_ = CreateFileW(file_.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hold_ == INVALID_HANDLE_VALUE) { Drop(); return Fault::Disk; }
        if (HashOf(hold_) != r.hash || VersionOf(file_) != r.version) { Drop(); return Fault::Damaged; }
        return Fault::None;
    }
    // Starts it. The caller closes the handle.
    HANDLE Start(const wstring& args, HANDLE out = nullptr) const {
        if (hold_ == INVALID_HANDLE_VALUE) return nullptr;
        wchar_t sys[MAX_PATH]{};
        GetSystemDirectoryW(sys, MAX_PATH);  // not the download folder: it could not be deleted
        wstring line = L"\"" + file_ + L"\" " + args;
        STARTUPINFOW si{sizeof(si)};
        if (out) { si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = out; }
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(file_.c_str(), line.data(), nullptr, nullptr, out != nullptr, CREATE_NO_WINDOW, nullptr, sys, &si, &pi)) return nullptr;
        CloseHandle(pi.hThread);
        return pi.hProcess;
    }
};

// Download folders that could not go at the time, because the setup in them was still running. An hour old at least, so
// that nobody's download under way is touched; only our own file in them, and the folder only if it is then empty.
inline void Sweep() {
    const wstring root = DownloadRoot();
    WIN32_FIND_DATAW d;
    HANDLE h = root.empty() ? INVALID_HANDLE_VALUE : FindFirstFileW((root + kFolder + L"*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    auto ticks = [](FILETIME t) { return ULONGLONG(t.dwHighDateTime) << 32 | t.dwLowDateTime; };
    do {
        const DWORD kind = d.dwFileAttributes;
        if (!(kind & FILE_ATTRIBUTE_DIRECTORY) || (kind & FILE_ATTRIBUTE_REPARSE_POINT) || ticks(now) < ticks(d.ftCreationTime) + 36000000000ull) continue;
        const wstring folder = root + d.cFileName;
        DeleteFileW((folder + L"\\" + kSetup).c_str());
        RemoveDirectoryW(folder.c_str());
    } while (FindNextFileW(h, &d));
    FindClose(h);
}
}  // namespace Update
