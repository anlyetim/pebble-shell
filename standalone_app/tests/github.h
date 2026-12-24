// Stands in for GitHub on 127.0.0.1, for the tests of looking for updates. It answers like the real one: the newest release
// as a redirect to its page, files by way of another address. The test builds never speak to anybody else.
#pragma once
#include <winsock2.h>
#include <bcrypt.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
namespace GitHub {
inline std::mutex lock;
inline std::string tag = "v1.0.1", file, sums, asked, base;   // sums: the text of SHA256SUMS.txt, empty: there is none
inline std::atomic<bool> cut{false}; inline std::atomic<int> slow{0}, count{0}, wait{0};  // cut: the connection ends half-way; slow: ms per 64 KB
inline SOCKET door = INVALID_SOCKET;
inline std::string Load(const std::wstring& path) { std::string s; if (FILE* f = _wfopen(path.c_str(), L"rb")) { char b[65536]; size_t n; while ((n = fread(b, 1, sizeof(b), f))) s.append(b, n); fclose(f); } return s; }
inline std::string Sha(const std::string& s) { BYTE h[32]; char t[65]{}; BCRYPT_ALG_HANDLE a; BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0); BCryptHash(a, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), h, 32); BCryptCloseAlgorithmProvider(a, 0); for (int i = 0; i < 32; i++) sprintf(t + 2 * i, "%02x", h[i]); return t; }
inline std::string Sums(const std::string& hash) { return "0000000000000000000000000000000000000000000000000000000000000000  other.txt\n" + hash + "  PebbleShellAppSetup.exe\n"; }
inline void Serve(SOCKET c) {
    std::string in; char b[4096]; int n; while (in.find("\r\n\r\n") == in.npos && (n = recv(c, b, sizeof(b), 0)) > 0) in.append(b, n);
    std::string t, f, s; { std::lock_guard g(lock); asked += in; t = tag; f = file; s = sums; } count++; if (wait) Sleep(wait);
    std::string path = in.substr(4, in.find(' ', 4) - 4); const std::string r = "/anlyetim/pebble-shell/releases/";
    auto reply = [&](const std::string& head, const std::string& body) { std::string h = "HTTP/1.1 " + head + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n"; send(c, h.data(), (int)h.size(), 0);
        size_t all = cut && body.size() > 100000 ? body.size() / 2 : body.size(); for (size_t a = 0; a < all; a += 65536) { if (send(c, body.data() + a, (int)std::min<size_t>(65536, all - a), 0) <= 0) break; if (slow) Sleep(slow); } };
    if (path == r + "latest") reply("302 Found\r\nLocation: " + base + r + "tag/" + t, "");
    else if (path == r + "download/" + t + "/SHA256SUMS.txt" && !s.empty()) reply("302 Found\r\nLocation: " + base + "/kept/sums?x=1", "");
    else if (path == r + "download/" + t + "/PebbleShellAppSetup.exe") reply("302 Found\r\nLocation: " + base + "/kept/setup", "");
    else if (path == "/kept/sums?x=1") reply("200 OK", s);
    else if (path == "/kept/setup") reply("200 OK", f);
    else reply("404 Not Found", "Not Found");
    shutdown(c, SD_SEND); while (recv(c, b, sizeof(b), 0) > 0) {} closesocket(c);
}
inline bool Open() {
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); door = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); int n = sizeof(a);
    if (bind(door, (sockaddr*)&a, sizeof(a)) || listen(door, 16) || getsockname(door, (sockaddr*)&a, &n)) return false;
    base = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port)); SetEnvironmentVariableA("PEBBLE_TEST_GITHUB", base.c_str());
    std::thread([] { for (;;) { SOCKET c = accept(door, nullptr, nullptr); if (c == INVALID_SOCKET) return; std::thread(Serve, c).detach(); } }).detach(); return true;
}
inline void Offer(const char* version, const std::string& setup, const std::string& list) { std::lock_guard g(lock); tag = version; file = setup; sums = list; }
inline std::string Asked() { std::lock_guard g(lock); return asked; }
}
