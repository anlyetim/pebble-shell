// Files, registry, snapshot and rollback.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

using std::string;
using std::vector;
using std::wstring;

inline bool g_turkish = false;
inline const wchar_t* T(const wchar_t* en, const wchar_t* tr) { return g_turkish ? tr : en; }

struct Failure {
    wstring text;      // shown to the user
    DWORD code = 0;    // Windows error, if any
    bool cancelled = false;
};

struct Handle {
    HANDLE h = nullptr;
    Handle(HANDLE v = nullptr) : h(v == INVALID_HANDLE_VALUE ? nullptr : v) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { if (h) CloseHandle(h); }
    explicit operator bool() const { return h != nullptr; }
};

inline bool Exists(const wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
inline wstring Join(const wstring& a, const wstring& b) { return a.empty() || a.back() == L'\\' ? a + b : a + L"\\" + b; }
inline wstring Parent(const wstring& p) { size_t i = p.find_last_of(L'\\'); return i == wstring::npos ? L"" : p.substr(0, i); }
inline wstring Name(const wstring& p) { size_t i = p.find_last_of(L'\\'); return i == wstring::npos ? p : p.substr(i + 1); }

inline wstring FullPath(const wstring& p) {
    wchar_t b[32768];
    DWORD n = GetFullPathNameW(p.c_str(), ARRAYSIZE(b), b, nullptr);
    return n && n < ARRAYSIZE(b) ? wstring(b, n) : p;
}
inline wstring Expand(const wstring& p) {
    wchar_t b[32768];
    DWORD n = ExpandEnvironmentStringsW(p.c_str(), b, ARRAYSIZE(b));
    return n && n <= ARRAYSIZE(b) ? wstring(b) : p;
}

inline bool ReadAll(const wstring& p, string& out) {
    Handle f(CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr));
    LARGE_INTEGER s;
    if (!f || !GetFileSizeEx(f.h, &s) || s.QuadPart > 256 * 1024 * 1024) return false;
    out.resize((size_t)s.QuadPart);
    DWORD n = 0;
    return out.empty() || (ReadFile(f.h, out.data(), (DWORD)out.size(), &n, nullptr) && n == out.size());
}

inline void WriteAll(const wstring& p, const void* data, size_t size) {
    Handle f(CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr));
    DWORD n = 0;
    if (!f || !WriteFile(f.h, data, (DWORD)size, &n, nullptr) || n != size || !FlushFileBuffers(f.h))
        throw Failure{T(L"could not write ", L"yazılamadı: ") + Name(p), GetLastError()};
}

inline void MakeDirs(const wstring& p) {
    if (p.size() <= 3 || Exists(p)) return;
    MakeDirs(Parent(p));
    if (!CreateDirectoryW(p.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw Failure{T(L"could not create the folder ", L"klasör oluşturulamadı: ") + Name(p), GetLastError()};
}

inline vector<WIN32_FIND_DATAW> List(const wstring& pattern) {
    vector<WIN32_FIND_DATAW> out;
    WIN32_FIND_DATAW d;
    HANDLE f = FindFirstFileW(pattern.c_str(), &d);
    if (f == INVALID_HANDLE_VALUE) return out;
    do if (wcscmp(d.cFileName, L".") && wcscmp(d.cFileName, L"..")) out.push_back(d); while (FindNextFileW(f, &d));
    FindClose(f);
    return out;
}

// Removes a folder. A link inside it is removed, never followed.
inline bool RemoveTree(const wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return true;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return DeleteFileW(p.c_str());
    if (!(a & FILE_ATTRIBUTE_REPARSE_POINT))
        for (auto& e : List(Join(p, L"*"))) RemoveTree(Join(p, e.cFileName));
    return RemoveDirectoryW(p.c_str());
}

// ---------------------------------------------------------------- registry

struct RegPath {
    HKEY root = nullptr;
    wstring sub;
    RegPath operator/(const wstring& s) const { return {root, sub + L"\\" + s}; }
    bool operator<(const RegPath& o) const { return sub < o.sub; }
};

struct Key {
    HKEY h = nullptr;
    Key() = default;
    Key(const Key&) = delete;
    ~Key() { if (h) RegCloseKey(h); }
    bool Open(const RegPath& p, REGSAM access) {
        return RegOpenKeyExW(p.root, p.sub.c_str(), 0, access | KEY_WOW64_64KEY, &h) == ERROR_SUCCESS;
    }
    void Create(const RegPath& p) {
        LSTATUS e = RegCreateKeyExW(p.root, p.sub.c_str(), 0, nullptr, 0,
                                    KEY_READ | KEY_WRITE | WRITE_DAC | DELETE | KEY_WOW64_64KEY, nullptr, &h, nullptr);
        if (e) throw Failure{T(L"could not open the registry key ", L"kayıt anahtarı açılamadı: ") + Name(p.sub), (DWORD)e};
    }
};

struct RegValue {
    wstring name;
    DWORD type = 0;
    string data;
    bool operator==(const RegValue& o) const { return name == o.name && type == o.type && data == o.data; }
};

struct KeySnap {
    wstring name, sddl;
    bool exists = false;
    vector<RegValue> values;
    vector<KeySnap> subs;
};

inline vector<RegValue> Values(HKEY h) {
    vector<RegValue> out;
    vector<wchar_t> name(16384);
    string data;
    for (DWORD i = 0;; i++) {
        DWORD n = (DWORD)name.size(), type = 0, size = 0;
        LSTATUS e = RegEnumValueW(h, i, name.data(), &n, nullptr, &type, nullptr, &size);
        if (e == ERROR_NO_MORE_ITEMS) return out;
        if (e) throw Failure{T(L"could not read the registry", L"kayıt defteri okunamadı"), (DWORD)e};
        wstring nm(name.data(), n);
        for (;;) {
            data.resize(size + 2);
            DWORD got = (DWORD)data.size();
            e = RegQueryValueExW(h, nm.c_str(), nullptr, &type, (BYTE*)data.data(), &got);
            if (e == ERROR_MORE_DATA) { size = got; continue; }
            if (e) throw Failure{T(L"could not read the registry", L"kayıt defteri okunamadı"), (DWORD)e};
            data.resize(got);
            break;
        }
        out.push_back({nm, type, data});
    }
}

inline vector<wstring> SubKeys(HKEY h) {
    vector<wstring> out;
    wchar_t name[256];
    for (DWORD i = 0;; i++) {
        DWORD n = ARRAYSIZE(name);
        LSTATUS e = RegEnumKeyExW(h, i, name, &n, nullptr, nullptr, nullptr, nullptr);
        if (e == ERROR_NO_MORE_ITEMS) return out;
        if (e) throw Failure{T(L"could not read the registry", L"kayıt defteri okunamadı"), (DWORD)e};
        out.push_back(name);
    }
}

inline wstring KeySddl(HKEY h) {
    PSECURITY_DESCRIPTOR sd = nullptr;
    wstring out;
    if (GetSecurityInfo(h, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION, nullptr, nullptr, nullptr, nullptr, &sd)) return out;
    LPWSTR s = nullptr;
    if (ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &s, nullptr)) {
        out = s;
        LocalFree(s);
    }
    LocalFree(sd);
    return out;
}

inline KeySnap Capture(const RegPath& p) {
    KeySnap s;
    s.name = Name(p.sub);
    Key k;
    LSTATUS e = RegOpenKeyExW(p.root, p.sub.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k.h);
    if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return s;
    if (e) throw Failure{T(L"could not read the registry key ", L"kayıt anahtarı okunamadı: ") + s.name, (DWORD)e};
    s.exists = true;
    s.sddl = KeySddl(k.h);
    s.values = Values(k.h);
    for (auto& n : SubKeys(k.h)) s.subs.push_back(Capture(p / n));
    auto byName = [](auto& a, auto& b) { return a.name < b.name; };
    std::sort(s.values.begin(), s.values.end(), byName);
    std::sort(s.subs.begin(), s.subs.end(), byName);
    return s;
}

inline bool Same(const KeySnap& a, const KeySnap& b) {
    if (a.exists != b.exists || a.sddl != b.sddl || a.values != b.values || a.subs.size() != b.subs.size()) return false;
    for (size_t i = 0; i < a.subs.size(); i++)
        if (a.subs[i].name != b.subs[i].name || !Same(a.subs[i], b.subs[i])) return false;
    return true;
}

inline void DeleteKeyTree(const RegPath& p) {
    LSTATUS e;
    {
        Key k;
        e = RegOpenKeyExW(p.root, p.sub.c_str(), 0,
                          DELETE | KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_WOW64_64KEY, &k.h);
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return;
        if (!e) e = RegDeleteTreeW(k.h, nullptr);
    }
    if (!e) e = RegDeleteKeyExW(p.root, p.sub.c_str(), KEY_WOW64_64KEY, 0);
    if (e && e != ERROR_FILE_NOT_FOUND) throw Failure{T(L"could not delete the registry key ", L"kayıt anahtarı silinemedi: ") + Name(p.sub), (DWORD)e};
}

// Makes the key equal to the snapshot, changing only what differs.
inline void Restore(const RegPath& p, const KeySnap& s) {
    if (!s.exists) return DeleteKeyTree(p);
    Key k;
    k.Create(p);
    if (!s.sddl.empty() && KeySddl(k.h) != s.sddl) {
        PSECURITY_DESCRIPTOR sd = nullptr;
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(s.sddl.c_str(), SDDL_REVISION_1, &sd, nullptr)) {
            RegSetKeySecurity(k.h, DACL_SECURITY_INFORMATION, sd);
            LocalFree(sd);
        }
    }
    auto now = Values(k.h);
    for (auto& v : now)
        if (std::none_of(s.values.begin(), s.values.end(), [&](auto& o) { return o.name == v.name; }))
            RegDeleteValueW(k.h, v.name.c_str());
    for (auto& v : s.values)
        if (std::find(now.begin(), now.end(), v) == now.end())
            if (LSTATUS e = RegSetValueExW(k.h, v.name.c_str(), 0, v.type, (const BYTE*)v.data.data(), (DWORD)v.data.size()))
                throw Failure{T(L"could not restore the registry value ", L"kayıt değeri geri yüklenemedi: ") + v.name, (DWORD)e};
    for (auto& n : SubKeys(k.h))
        if (std::none_of(s.subs.begin(), s.subs.end(), [&](auto& o) { return o.name == n; })) DeleteKeyTree(p / n);
    for (auto& c : s.subs) Restore(p / c.name, c);
}

inline void SetText(HKEY k, const wstring& name, const wstring& v) {
    if (LSTATUS e = RegSetValueExW(k, name.c_str(), 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * 2)))
        throw Failure{T(L"could not write the registry value ", L"kayıt değeri yazılamadı: ") + name, (DWORD)e};
}
inline void SetNumber(HKEY k, const wstring& name, DWORD v) {
    if (LSTATUS e = RegSetValueExW(k, name.c_str(), 0, REG_DWORD, (const BYTE*)&v, sizeof v))
        throw Failure{T(L"could not write the registry value ", L"kayıt değeri yazılamadı: ") + name, (DWORD)e};
}
inline wstring GetText(const RegPath& p, const wstring& name) {
    wchar_t b[32768];
    DWORD n = sizeof b;
    Key k;
    if (!k.Open(p, KEY_QUERY_VALUE) || RegGetValueW(k.h, nullptr, name.c_str(), RRF_RT_REG_SZ, nullptr, b, &n)) return {};
    return b;
}
inline DWORD GetNumber(const RegPath& p, const wstring& name, DWORD fallback) {
    DWORD v = 0, n = sizeof v;
    Key k;
    if (!k.Open(p, KEY_QUERY_VALUE) || RegGetValueW(k.h, nullptr, name.c_str(), RRF_RT_REG_DWORD, nullptr, &v, &n)) return fallback;
    return v;
}

// ---------------------------------------------------------------- snapshot on disk

// Everything needed to go back, written before the first change. If the computer
// loses power half way, the next start finds "pending" and goes back first.
struct Snapshot {
    struct File { wstring path; bool existed = false; };
    struct Rename { wstring from, to; };
    vector<std::pair<RegPath, KeySnap>> keys;
    vector<File> files;           // copies are 0.bak, 1.bak ...
    vector<wstring> created;      // new files, deleted when going back
    vector<Rename> renames;       // from was moved to "to"

    static void Num(string& o, DWORD v) { o.append((char*)&v, 4); }
    static void Str(string& o, const wstring& s) { Num(o, (DWORD)s.size()); o.append((char*)s.data(), s.size() * 2); }
    static void Put(string& o, const KeySnap& k) {
        Str(o, k.name); Str(o, k.sddl); Num(o, k.exists);
        Num(o, (DWORD)k.values.size());
        for (auto& v : k.values) { Str(o, v.name); Num(o, v.type); Num(o, (DWORD)v.data.size()); o += v.data; }
        Num(o, (DWORD)k.subs.size());
        for (auto& c : k.subs) Put(o, c);
    }
    struct Reader {
        const string& d;
        size_t p = 0;
        void Need(size_t n) const { if (n > d.size() - p) throw Failure{T(L"the backup is damaged", L"yedek bozuk")}; }
        DWORD Num() { Need(4); DWORD v; memcpy(&v, &d[p], 4); p += 4; return v; }
        string Raw() { DWORD n = Num(); Need(n); string s = d.substr(p, n); p += n; return s; }
        wstring Str() { DWORD n = Num(); Need((size_t)n * 2); wstring s(n, 0); memcpy(s.data(), d.data() + p, (size_t)n * 2); p += (size_t)n * 2; return s; }
        KeySnap Snap() {
            KeySnap k;
            k.name = Str(); k.sddl = Str(); k.exists = Num();
            for (DWORD n = Num(); n--;) { RegValue v; v.name = Str(); v.type = Num(); v.data = Raw(); k.values.push_back(v); }
            for (DWORD n = Num(); n--;) k.subs.push_back(Snap());
            return k;
        }
    };

    // Copies the files, writes the state, and only then the "pending" marker.
    void Save(const wstring& dir) {
        RemoveTree(dir);
        MakeDirs(dir);
        for (size_t i = 0; i < files.size(); i++) {
            files[i].existed = Exists(files[i].path);
            if (files[i].existed && !CopyFileW(files[i].path.c_str(), Join(dir, std::to_wstring(i) + L".bak").c_str(), TRUE))
                throw Failure{T(L"could not back up ", L"yedeklenemedi: ") + Name(files[i].path), GetLastError()};
        }
        string o;
        Num(o, 1);
        Num(o, (DWORD)keys.size());
        for (auto& k : keys) { Num(o, k.first.root == HKEY_CURRENT_USER); Str(o, k.first.sub); Put(o, k.second); }
        Num(o, (DWORD)files.size());
        for (auto& f : files) { Str(o, f.path); Num(o, f.existed); }
        Num(o, (DWORD)created.size());
        for (auto& c : created) Str(o, c);
        Num(o, (DWORD)renames.size());
        for (auto& r : renames) { Str(o, r.from); Str(o, r.to); }
        WriteAll(Join(dir, L"state.bin"), o.data(), o.size());
        WriteAll(Join(dir, L"pending"), "1", 1);
    }

    static Snapshot Load(const wstring& dir) {
        string d;
        if (!ReadAll(Join(dir, L"state.bin"), d)) throw Failure{T(L"the backup cannot be read", L"yedek okunamadı"), GetLastError()};
        Reader r{d};
        if (r.Num() != 1) throw Failure{T(L"the backup is from another version", L"yedek başka bir sürümden")};
        Snapshot s;
        for (DWORD n = r.Num(); n--;) {
            HKEY root = r.Num() ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
            RegPath p{root, r.Str()};
            s.keys.push_back({p, r.Snap()});
        }
        for (DWORD n = r.Num(); n--;) { File f; f.path = r.Str(); f.existed = r.Num(); s.files.push_back(f); }
        for (DWORD n = r.Num(); n--;) s.created.push_back(r.Str());
        for (DWORD n = r.Num(); n--;) { Rename x; x.from = r.Str(); x.to = r.Str(); s.renames.push_back(x); }
        return s;
    }

    // Goes back. Tries every part even if one fails, and returns what failed.
    vector<wstring> Undo(const wstring& dir) const {
        vector<wstring> bad;
        for (size_t i = 0; i < files.size(); i++) {
            auto& f = files[i];
            if (!f.existed) {
                if (!DeleteFileW(f.path.c_str()) && Exists(f.path)) bad.push_back(Name(f.path));
                continue;
            }
            string was, now;
            wstring bak = Join(dir, std::to_wstring(i) + L".bak");
            if (!ReadAll(bak, was)) { bad.push_back(Name(f.path)); continue; }
            if (ReadAll(f.path, now) && now == was) continue;
            if (!CopyFileW(bak.c_str(), f.path.c_str(), FALSE)) bad.push_back(Name(f.path));
        }
        for (auto& k : keys) {
            try {
                Restore(k.first, k.second);
                if (!Same(Capture(k.first), k.second)) bad.push_back(L"registry: " + k.second.name);
            } catch (const Failure& e) { bad.push_back(e.text); }
        }
        // The old DLL name is active again, so the new files can go.
        for (auto& r : renames)
            if (Exists(r.to)) {
                if (!DeleteFileW(r.from.c_str()) && Exists(r.from)) { bad.push_back(Name(r.from)); continue; }
                if (!MoveFileExW(r.to.c_str(), r.from.c_str(), 0)) bad.push_back(Name(r.from));
            }
        return bad;
    }

    // New DLLs may stay loaded for a moment. What is left goes at the next restart of Windows.
    int DeleteCreated(int tries) const {
        int left = 0;
        for (auto& c : created) {
            bool ok = false;
            for (int i = 0; i < tries && !(ok = DeleteFileW(c.c_str()) || !Exists(c)); i++) Sleep(500);
            if (!ok) { left++; MoveFileExW(c.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT); }
        }
        return left;
    }
};
