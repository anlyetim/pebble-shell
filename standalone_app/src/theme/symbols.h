// Two functions of Explorer have no export. Their places are read from Microsoft's public symbols, once for each version of
// the two files: the request names the file and its version id and nothing else. The result is kept in symbols.txt.
#pragma once
#include <windows.h>
#include <dbghelp.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include "shared.h"

namespace Symbols {
struct Want { const wchar_t* file; std::vector<std::string> names; };
inline const std::vector<Want>& List() {
    static const std::vector<Want> list = {
#include "symbols.inc"
    };
    return list;
}
inline std::string Read(const std::wstring& path) {
    std::string s;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return s;
    DWORD n = GetFileSize(f, nullptr), got = 0;
    s.resize(n);
    if (!ReadFile(f, s.data(), n, &got, nullptr)) got = 0;
    s.resize(got);
    CloseHandle(f);
    return s;
}
inline bool Save(const std::wstring& path, const std::string& s) {
    auto temp = path + L".new";
    HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    bool ok = WriteFile(f, s.data(), DWORD(s.size()), &put, nullptr) && put == s.size();
    CloseHandle(f);
    return ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}
inline bool Download(const std::string& id, const std::wstring& to) {
    bool ok = false;
    HINTERNET s = WinHttpOpen(L"Microsoft-Symbol-Server/10.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (s) WinHttpSetTimeouts(s, 5000, 5000, 5000, 15000);
    HINTERNET c = s ? WinHttpConnect(s, L"msdl.microsoft.com", INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    std::string path = "/download/symbols/" + id + "/" + id.substr(0, id.find('/'));
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", std::wstring(path.begin(), path.end()).c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;
    DWORD status = 0, size = sizeof(status);
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr) &&
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr) && status == 200) {
        HANDLE f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        std::vector<char> buf(65536);
        DWORD n = 0, put = 0, total = 0;
        ok = f != INVALID_HANDLE_VALUE;
        while (ok && (ok = WinHttpReadData(r, buf.data(), DWORD(buf.size()), &n)) && n) {
            total += n;
            ok = total < (200u << 20) && WriteFile(f, buf.data(), n, &put, nullptr) && put == n;
        }
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!ok) DeleteFileW(to.c_str());
    }
    for (HINTERNET h : {r, c, s}) if (h) WinHttpCloseHandle(h);
    return ok;
}
struct Find { const std::vector<std::string>* names; const std::string* id; std::string* out; ULONG64 base; };
inline BOOL CALLBACK OnSymbol(PSYMBOL_INFO s, ULONG, PVOID p) {
    auto& f = *(Find*)p;
#ifdef __aarch64__
    if (s->Name[0] == '#' || strstr(s->Name, "$$h")) return TRUE;  // the same function once more, for emulated programs
#endif
    char plain[2048];
    if (!UnDecorateSymbolName(s->Name, plain, sizeof(plain), UNDNAME_COMPLETE)) return TRUE;
    std::string name = plain;
    for (size_t at; (at = name.find(" __ptr64")) != name.npos;) name.erase(at, 8);
    for (auto& want : *f.names) if (name == want) {
        char rva[20];
        wsprintfA(rva, "%lX", DWORD(s->Address - f.base));
        *f.out += *f.id + "\t" + rva + "\t" + want + "\n";
    }
    return TRUE;
}
// Returns when every file is known or could not be had.
inline void Prepare(const std::wstring& data) {
    auto file = data + L"\\symbols.txt";
    std::string known = Read(file), next;
    bool changed = false;
    for (auto& w : List()) {
        HMODULE m = LoadLibraryExW(w.file, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!m) continue;
        auto base = (const BYTE*)((ULONG_PTR)m & ~ULONG_PTR(3));
        auto id = SymbolId(base, true);
        DWORD size = ((IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew))->OptionalHeader.SizeOfImage;
        FreeLibrary(m);
        if (id.empty()) continue;
        std::string lines;
        for (size_t a = 0, b; a < known.size(); a = b + 1) {
            b = std::min(known.find('\n', a), known.size());
            if (!known.compare(a, id.size() + 1, id + "\t")) lines += known.substr(a, b - a) + "\n";
        }
        if (lines.empty()) {
            auto pdb = data + L"\\symbols.pdb";
            if (Download(id, pdb)) {
                HANDLE tag = (HANDLE)&known;
                SymSetOptions(SYMOPT_PUBLICS_ONLY | SYMOPT_FAIL_CRITICAL_ERRORS);
                if (SymInitializeW(tag, nullptr, FALSE)) {
                    ULONG64 at = SymLoadModuleExW(tag, nullptr, pdb.c_str(), nullptr, 0x10000000, size, nullptr, 0);
                    Find f{&w.names, &id, &lines, at};
                    if (at) SymEnumSymbols(tag, at, "*", OnSymbol, &f);
                    SymCleanup(tag);
                }
                if (lines.empty()) lines = id + "\t0\t-\n";  // not in there: do not ask again for this version
                changed = true;
            }
            DeleteFileW(pdb.c_str());
        }
        next += lines;
    }
    if (changed) Save(file, next);
}
}  // namespace Symbols
