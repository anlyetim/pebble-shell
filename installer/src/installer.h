// Finds Windhawk, compiles the mod, installs, updates, removes and goes back.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "modsource.h"
#include "system.h"
#include <bcrypt.h>
#include <cwchar>
#include <shlobj.h>
#include <tlhelp32.h>
#include <map>
#include <set>

struct Options {
    bool dryRun = false;
    // Trial mode only: another data folder and a key under HKCU\Software\PebbleShellSetupTest.
    bool test = false;
    wstring testRoot, testReg, testIni, testSource, testDlls, failAt, killAt, testArch;
    wstring testWindhawk;      // folder with a stand-in windhawk.exe and service.txt
    wstring testWhVersion;     // Windhawk's version as if read from windhawk.exe, like 2.0.0
    DWORD testRestartWait = 0; // ms to wait for -restart (default 60 s)
    int testDpi = 0;
};

enum class State { Ready, NoWindhawk, NoTools, Stopped };

// What Windhawk compiles a mod for (Windhawk 2.0 compile_targets.rs; 1.7.3 does the same):
// 32 and 64 bit always, on ARM computers also arm64. Each has a folder under Engine\Mods.
struct Target { const wchar_t *triple, *sub; WORD machine; };
inline constexpr Target kTargets[] = {{L"i686-w64-mingw32", L"32", IMAGE_FILE_MACHINE_I386},
                                      {L"x86_64-w64-mingw32", L"64", IMAGE_FILE_MACHINE_AMD64},
                                      {L"aarch64-w64-mingw32", L"arm64", IMAGE_FILE_MACHINE_ARM64}};

struct Windhawk {
    State state = State::NoWindhawk;
    wstring message;  // why it stopped
    wstring version, dir, exe, data, engine, compiler;
    int major = 0;     // 1 or 2
    bool arm = false;  // an ARM computer: also arm64
    vector<Target> targets() const { return {kTargets, kTargets + (arm ? 3 : 2)}; }
    RegPath reg;
    wstring installedDll, installedRelease;  // installedRelease: v1.0r56, or words for an unknown one
    int installedOrder = -1;  // installed release against this one: -1 older or unknown, 0 the same, 1 newer
    bool localCopyOn = false, interrupted = false;
    bool stale = false;  // the installed files are older than Windhawk 2's windhawk.exe: compiled for the Windhawk before
};

class Installer {
public:
    using Progress = std::function<void(int percent, const wstring& text)>;  // -1: no known end

    Installer(Options o, string source, Progress p, std::function<void(const wstring&)> echo)
        : opt_(std::move(o)), source_(std::move(source)), progress_(std::move(p)), echo_(std::move(echo)) {
        cancel_.h = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        lines_ = modsource::SplitLines(source_);
        meta_ = modsource::ReadMetadata(lines_);
        id_ = modsource::Widen(meta_.id);
        if (id_ != L"pebble-shell") throw modsource::Error("this program only installs pebble-shell");
        FixEnvironment();
        home_ = opt_.test ? Join(opt_.testRoot, L"Setup") : Join(Expand(L"%ProgramData%"), L"PebbleShellSetup");
    }

    const modsource::Metadata& Meta() const { return meta_; }
    wstring LogPath() const { return Join(home_, L"setup.log"); }
    void Cancel() { SetEvent(cancel_.h); }
    bool CanCancel() const { return !committing_; }

    // ------------------------------------------------------------ look, change nothing

    Windhawk Detect() const {
        Windhawk w;
        auto stop = [&](const wchar_t* en, const wchar_t* tr) { w.state = State::Stopped; w.message = T(en, tr); return w; };

        OSVERSIONINFOW v{sizeof v};
        auto rtl = (LONG(WINAPI*)(OSVERSIONINFOW*))(void*)GetProcAddress(GetModuleHandleW(L"ntdll"), "RtlGetVersion");
        if (rtl) rtl(&v);
        if (v.dwBuildNumber < 22000)
            return stop(L"Pebble Shell needs Windows 11.", L"Pebble Shell için Windows 11 gerekir.");
        USHORT process = 0, machine = 0;
        IsWow64Process2(GetCurrentProcess(), &process, &machine);
        if (opt_.testArch == L"arm64") machine = IMAGE_FILE_MACHINE_ARM64;
        else if (opt_.testArch == L"x86") machine = IMAGE_FILE_MACHINE_I386;
        if (machine != IMAGE_FILE_MACHINE_AMD64 && machine != IMAGE_FILE_MACHINE_ARM64)
            return stop(L"This setup supports 64-bit Windows on Intel, AMD and ARM processors.",
                        L"Bu kurulum Intel, AMD ve ARM işlemcilerde 64 bit Windows'u destekliyor.");
        w.arm = machine == IMAGE_FILE_MACHINE_ARM64;

        wstring ini = FindIni();
        if (ini.empty()) {
            if (PortableIsRunning()) return Portable(w);
            w.message = T(L"Windhawk is not installed. Pebble Shell runs inside Windhawk, so install it first.\n\n"
                          L"1.  Click \"Open windhawk.net\" and install Windhawk from there.\n"
                          L"2.  Come back to this window. The Install button will be ready.",
                          L"Windhawk kurulu değil. Pebble Shell, Windhawk'ın içinde çalışır. Önce onu kurun.\n\n"
                          L"1.  \"windhawk.net'i aç\" düğmesine basın ve Windhawk'ı oradan kurun.\n"
                          L"2.  Bu pencereye dönün. Kur düğmesi hazır olacak.");
            return w;
        }
        auto read = [&](const wchar_t* k) {
            wchar_t b[4096];
            GetPrivateProfileStringW(L"Storage", k, L"", b, ARRAYSIZE(b), ini.c_str());
            return wstring(b);
        };
        w.dir = Parent(ini);
        w.exe = Join(w.dir, L"windhawk.exe");
        if (_wtoi(read(L"Portable").c_str())) return Portable(w);
        auto path = [&](const wchar_t* k) {
            wstring p = Expand(read(k));
            if (p.empty()) return p;
            bool absolute = p.size() > 2 && (p[1] == L':' || p.compare(0, 2, L"\\\\") == 0);
            return FullPath(absolute ? p : Join(w.dir, p));
        };
        w.engine = path(L"EnginePath");
        w.compiler = path(L"CompilerPath");
        w.data = path(L"AppDataPath");
        wstring reg = read(L"RegistryKey");
        size_t cut = reg.find(L'\\');
        wstring hive = reg.substr(0, cut);
        if (cut != wstring::npos) w.reg.sub = reg.substr(cut + 1);
        if (hive == L"HKLM" || hive == L"HKEY_LOCAL_MACHINE") w.reg.root = HKEY_LOCAL_MACHINE;
        w.version = opt_.test && !opt_.testWhVersion.empty() ? opt_.testWhVersion : FileVersion(w.exe);
        if (opt_.test) {
            w.data = Join(opt_.testRoot, L"Windhawk");
            w.reg = {HKEY_CURRENT_USER, opt_.testReg};
        }
        w.major = _wtoi(w.version.c_str());
        if ((w.major != 1 && w.major != 2) || w.version.find(L'.') == wstring::npos) {
            w.state = State::Stopped;
            w.message = wstring(T(L"This setup was made for Windhawk 1.x and 2.x. The installed version is ",
                                  L"Bu kurulum Windhawk 1.x ve 2.x için yapıldı. Kurulu sürüm: ")) + w.version +
                        T(L". Nothing was changed. Look for a newer Pebble Shell setup.",
                          L". Hiçbir şey değiştirilmedi. Daha yeni bir Pebble Shell kurulumu arayın.");
            return w;
        }
        bool libs = true;
        for (auto& t : w.targets()) libs = libs && Exists(Join(w.engine, wstring(t.sub) + L"\\windhawk.lib"));
        if (w.engine.empty() || w.data.empty() || !w.reg.root || w.reg.sub.empty() || !Exists(w.exe) || !libs)
            return stop(L"Windhawk was found, but some of its files are missing. Install Windhawk again from windhawk.net, then try again.",
                        L"Windhawk bulundu ama bazı dosyaları eksik. Windhawk'ı windhawk.net'ten yeniden kurup tekrar deneyin.");
        // Windhawk 2 comes without its development tools (compiler and editor): CompilerPath is then missing.
        // Removing needs no compiler, so the rest is still looked at.
        bool noTools = false;
        if (w.compiler.empty() || !Exists(Join(w.compiler, L"bin\\clang++.exe"))) {
            if (w.major < 2)
                return stop(L"Windhawk was found, but its compiler is missing. Install Windhawk again from windhawk.net, then try again.",
                            L"Windhawk bulundu ama derleyicisi eksik. Windhawk'ı windhawk.net'ten yeniden kurup tekrar deneyin.");
            noTools = true;
            w.message = T(L"Windhawk is installed without its development tools. Pebble Shell is compiled on this computer, so it needs them. Nothing was changed.\n\n"
                          L"1.  Click \"Open Windhawk\".\n"
                          L"2.  In Windhawk, click \"Create a new mod\", then \"Install development tools\". Windhawk restarts when they are in.\n"
                          L"3.  Come back to this window. It sees the tools by itself, and the Install button will be ready.",
                          L"Windhawk, geliştirme araçları olmadan kurulmuş. Pebble Shell bu bilgisayarda derlendiği için bunlar gerekli. Hiçbir şey değiştirilmedi.\n\n"
                          L"1.  \"Windhawk'ı aç\" düğmesine basın.\n"
                          L"2.  Windhawk'ta \"Yeni Mod Oluştur\"a, ardından \"Install development tools\" düğmesine basın. Araçlar kurulunca Windhawk yeniden başlar.\n"
                          L"3.  Bu pencereye dönün. Araçları kendisi görür ve Kur düğmesi hazır olur.");
        }
        w.installedDll = GetText(Mod(w), L"LibraryFileName");
        if (!w.installedDll.empty()) {
            w.installedRelease = InstalledRelease(w);
            w.installedOrder = CompareReleases(w.installedRelease, PEBBLE_RELEASE);
            // Windhawk 1.x updated to 2: the same release must be compiled again (WH_WINDHAWK_VERSION changes what is built).
            WIN32_FILE_ATTRIBUTE_DATA d{}, e{};
            if (w.major >= 2 && GetFileAttributesExW(DllPath(w, L"64", w.installedDll).c_str(), GetFileExInfoStandard, &d) &&
                GetFileAttributesExW(w.exe.c_str(), GetFileExInfoStandard, &e) && CompareFileTime(&d.ftLastWriteTime, &e.ftLastWriteTime) < 0) {
                w.stale = true;
                if (w.installedOrder == 0) w.installedOrder = -1;
            }
        }
        w.localCopyOn = !GetText(Local(w), L"LibraryFileName").empty() && !GetNumber(Local(w), L"Disabled", 0);
        w.interrupted = Exists(Join(BackupDir(), L"pending"));
        w.state = noTools ? State::NoTools : State::Ready;
        return w;
    }

    // Other mods that do the same job. They are only mentioned, never changed.
    wstring Conflicts(const Windhawk& w) const {
        wstring out;
        for (auto n : {L"compact-notifications", L"pebble-classic", L"pebble-shell-test"}) {
            RegPath p = w.reg / L"Engine" / L"Mods" / n;
            if (!GetText(p, L"LibraryFileName").empty() && !GetNumber(p, L"Disabled", 0)) out += (out.empty() ? L"" : L", ") + wstring(n);
        }
        return out;
    }

    void DryRun(bool remove) {
        Windhawk w = Detect();
        if (w.state != State::Ready && !(remove && w.state == State::NoTools)) throw Failure{w.message};
        auto say = [&](const wstring& s) { echo_(s); };
        say(L"DRY RUN: nothing is changed.");
        say(L"Windhawk " + w.version + L": " + w.dir);
        say(L"Data: " + w.data);
        say(L"Registry: " + wstring(w.reg.root == HKEY_LOCAL_MACHINE ? L"HKLM\\" : L"HKCU\\") + w.reg.sub);
        if (w.interrupted) say(L"0. Undo the setup that was interrupted before");
        if (remove) {
            if (w.installedDll.empty()) { say(L"Pebble Shell is not installed. There is nothing to remove."); return; }
            say(L"1. Back up the registry keys and " + SourcePath(w));
            say(L"2. Delete Engine\\Mods\\" + id_ + L" and the source file");
            say(L"3. Restart Windhawk (windhawk.exe " + RestartArgs(w) + L")");
            say(L"4. Delete Engine\\ModsWritable\\" + id_);
            say(L"5. Delete " + std::to_wstring(OurDlls(w, {}).size()) + L" DLL files named " + id_ + L"_<version>_<number>.dll");
            say(L"Windhawk and every other mod stay as they are.");
            return;
        }
        auto plan = PlanSettings(w);
        say(wstring(L"Pebble Shell ") + PEBBLE_RELEASE +
            (w.installedDll.empty() ? L": new install"
             : (w.installedOrder == 0 ? L": installed already, install again over " : w.installedOrder > 0 ? L": older than the installed " : L": update from ") +
                   w.installedRelease + L", active file is " + w.installedDll + (w.stale ? L", compiled before this Windhawk: compile again" : L"")));
        say(L"1. Compile for " + Subs(w) + L" in " + WorkDir() + L", Windhawk " + w.version + L" (WH_WINDHAWK_VERSION=" + VersionHex(w) + L")");
        say(L"2. Back up the registry keys and the source to " + BackupDir());
        for (auto& l : PlanLibs(w)) say(L"   Compiler library to copy: " + l.second);
        say(L"3. Copy " + id_ + L"_" + modsource::Widen(meta_.version) + L"_<number>.dll to Engine\\Mods\\ " + Subs(w));
        say(L"4. Write " + SourcePath(w));
        say(L"5. Settings: " + std::to_wstring(plan.kept) + L" kept, " + std::to_wstring(plan.add.size()) + L" added");
        for (auto& s : plan.add) say(L"   + " + s.first + L" = " + (s.second.isNumber ? std::to_wstring(s.second.number) : L"\"" + s.second.text + L"\""));
        if (w.localCopyOn) say(L"6. Turn off the copy pasted by hand (local@" + id_ + L")");
        say(L"7. Include = " + Pipe(meta_.include));
        say(L"   Exclude = " + Pipe(meta_.exclude));
        say(L"8. Turn on the new file and restart Windhawk (windhawk.exe " + RestartArgs(w) + L")");
        say(L"9. Delete older DLL files of Pebble Shell, except the one in use before");
        if (auto c = Conflicts(w); !c.empty()) say(L"Note: these mods do the same job and are on: " + c);
    }

    // ------------------------------------------------------------ install and update

    void Install() {
        Windhawk w = Begin(L"install");
        Clean clean{WorkDir()};
        step(-1, T(L"Preparing…", L"Hazırlanıyor…"));
        auto plan = PlanSettings(w);
        Compile(w);
        CheckCancel();

        step(70, T(L"Backing up…", L"Yedek alınıyor…"));
        wstring dll = NewDllName(w);
        Snapshot snap;
        snap.keys.push_back({Mod(w), Capture(Mod(w))});
        snap.keys.push_back({Local(w), Capture(Local(w))});
        snap.files.push_back({SourcePath(w)});
        snap.created = {SourcePath(w) + L".new"};
        for (auto& t : w.targets()) snap.created.push_back(DllPath(w, t.sub, dll));
        auto libs = PlanLibs(w);
        for (auto& l : libs) {
            if (Exists(l.second)) snap.renames.push_back({l.second, FreeTempName(l.second)});
            else snap.created.push_back(l.second);
        }
        snap.Save(BackupDir());
        Log(L"backup written");
        committing_ = true;
        Transaction(w, snap, [&] {
            step(76, T(L"Installing…", L"Kuruluyor…"));
            MakeDirs(Join(w.data, L"ModsSource"));
            for (auto& t : w.targets()) MakeDirs(Parent(DllPath(w, t.sub, dll)));
            for (auto& r : snap.renames)
                if (!MoveFileExW(r.from.c_str(), r.to.c_str(), 0)) throw Failure{T(L"could not move ", L"taşınamadı: ") + Name(r.from), GetLastError()};
            for (auto& l : libs) Copy(l.first, l.second);
            Point(L"libs");
            for (auto& t : w.targets()) {
                Copy(Join(WorkDir(), wstring(t.sub) + L".dll"), DllPath(w, t.sub, dll));
                Point((L"dll" + wstring(t.sub)).c_str());
            }
            WriteAll(SourcePath(w) + L".new", source_.data(), source_.size());
            if (!MoveFileExW((SourcePath(w) + L".new").c_str(), SourcePath(w).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw Failure{T(L"could not write the source file", L"kaynak dosyası yazılamadı"), GetLastError()};
            Point(L"source");
            step(84, T(L"Writing settings…", L"Ayarlar yazılıyor…"));
            {
                Key s;
                s.Create(Mod(w) / L"Settings");
                for (auto& a : plan.add) a.second.isNumber ? SetNumber(s.h, a.first, a.second.number) : SetText(s.h, a.first, a.second.text);
            }
            Log(L"settings: " + std::to_wstring(plan.kept) + L" kept, " + std::to_wstring(plan.add.size()) + L" added");
            Point(L"settings");
            if (w.localCopyOn) {
                Key l;
                l.Create(Local(w));
                SetNumber(l.h, L"Disabled", 1);
                Log(L"the copy pasted by hand was turned off");
            }
            Point(L"local");
            Key k;
            k.Create(Mod(w));
            SetText(k.h, L"Include", Pipe(meta_.include));
            SetText(k.h, L"Exclude", Pipe(meta_.exclude));
            SetText(k.h, L"Architecture", Pipe(meta_.architecture));
            SetText(k.h, L"Version", modsource::Widen(meta_.version));
            SetNumber(k.h, L"Disabled", 0);
            Point(L"config");
            SetNumber(k.h, L"SettingsChangeTime", Now());
            SetText(k.h, L"LibraryFileName", dll);  // last: this makes the new file active
            Point(L"activate");
            Restart(w);
        });
        for (auto& p : OurDlls(w, {dll, w.installedDll})) DeleteFileW(p.c_str());  // in use: left for next time
        for (auto& r : snap.renames) DeleteFileW(r.to.c_str());
        Log(L"done: " + dll);
        step(100, T(L"Done.", L"Bitti."));
    }

    // ------------------------------------------------------------ remove

    void Remove() {
        Windhawk w = Begin(L"remove");
        if (w.installedDll.empty() && !Capture(Mod(w)).exists)
            throw Failure{T(L"Pebble Shell is not installed.", L"Pebble Shell kurulu değil.")};
        step(10, T(L"Backing up…", L"Yedek alınıyor…"));
        Snapshot snap;
        snap.keys.push_back({Mod(w), Capture(Mod(w))});
        snap.keys.push_back({Writable(w), Capture(Writable(w))});
        snap.files.push_back({SourcePath(w)});
        snap.Save(BackupDir());
        committing_ = true;
        Transaction(w, snap, [&] {
            step(30, T(L"Removing Pebble Shell…", L"Pebble Shell kaldırılıyor…"));
            DeleteKeyTree(Mod(w));
            Point(L"unkey");
            if (!DeleteFileW(SourcePath(w).c_str()) && Exists(SourcePath(w))) throw Failure{T(L"could not delete the source file", L"kaynak dosyası silinemedi"), GetLastError()};
            Point(L"unsource");
            Restart(w);
            DeleteKeyTree(Writable(w));  // after the restart: the running mod would write it again
            Point(L"unstate");
        });
        step(85, T(L"Deleting files…", L"Dosyalar siliniyor…"));
        RemoveTree(Join(w.data, L"Engine\\ModsWritable\\mod-storage\\" + id_));
        int left = 0;
        for (int i = 0; i < 20; i++) {
            left = 0;
            for (auto& p : OurDlls(w, {})) if (!DeleteFileW(p.c_str())) left++;
            if (!left || opt_.test) break;
            Sleep(500);
        }
        if (left) {
            for (auto& p : OurDlls(w, {})) MoveFileExW(p.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
            Log(std::to_wstring(left) + L" files are in use and go at the next restart of Windows");
        }
        Log(L"done: removed");
        step(100, T(L"Done.", L"Bitti."));
    }

    void Log(const wstring& s) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t head[32];
        swprintf(head, ARRAYSIZE(head), L"%02d:%02d:%02d  ", t.wHour, t.wMinute, t.wSecond);
        wstring line = head + Private(s);
        echo_(line);
        if (!logging_) return;
        Handle f(CreateFileW(LogPath().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr));
        string u = Utf8(line) + "\r\n";
        DWORD n;
        if (f) WriteFile(f.h, u.data(), (DWORD)u.size(), &n, nullptr);
    }

    static string Utf8(const wstring& w) {
        int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
        string s(n, 0);
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
        return s;
    }

private:
    Options opt_;
    string source_;
    Progress progress_;
    std::function<void(const wstring&)> echo_;
    vector<string> lines_;
    modsource::Metadata meta_;
    wstring id_, home_;
    Handle cancel_;
    volatile bool committing_ = false;
    bool logging_ = false;
    bool restarted_ = false;

    struct Clean { wstring dir; ~Clean() { RemoveTree(dir); } };

    void step(int p, const wstring& s) { Log(s); progress_(p, s); }

    wstring WorkDir() const { return Join(home_, L"work"); }
    wstring BackupDir() const { return Join(home_, L"backup"); }
    RegPath Mod(const Windhawk& w) const { return w.reg / L"Engine" / L"Mods" / id_; }
    RegPath Local(const Windhawk& w) const { return w.reg / L"Engine" / L"Mods" / (L"local@" + id_); }
    RegPath Writable(const Windhawk& w) const { return w.reg / L"Engine" / L"ModsWritable" / id_; }
public:  // also used for the newest release on GitHub (latest.h)
    // v1.0r58 -> 1,0,0,58, v1.0.1 -> 1,0,1,0, v1.0.1r1 -> 1,0,1,1: v1.0rNN < v1.0.1 < v1.0.1rNN < v1.0.2. Empty if it is neither.
    static vector<int> ReleaseOrder(const wstring& r) {
        int a = 0, b = 0, c = 0, d = 0, n = 0;
        if (swscanf(r.c_str(), L"v%d.%d.%dr%d%n", &a, &b, &c, &d, &n) == 4 && n == (int)r.size()) return {a, b, c, d};
        if (swscanf(r.c_str(), L"v%d.%dr%d%n", &a, &b, &c, &n) == 3 && n == (int)r.size()) return {a, b, 0, c};
        if (swscanf(r.c_str(), L"v%d.%d.%d%n", &a, &b, &c, &n) == 3 && n == (int)r.size()) return {a, b, c, 0};
        return {};
    }
    // -1: installed is older or unknown, 0: the same, 1: installed is newer.
    static int CompareReleases(const wstring& installed, const wstring& ours) {
        auto i = ReleaseOrder(installed), o = ReleaseOrder(ours);
        if (i.empty() || o.empty()) return -1;
        return i < o ? -1 : i == o ? 0 : 1;
    }
    // The release written in a source: constexpr wchar_t kRelease[] = L"v1.0r57";
    static string ReleaseIn(const string& src) {
        static const string key = "kRelease[] = L\"";
        size_t a = src.find(key);
        if (a == string::npos) return {};
        a += key.size();
        size_t b = src.find('"', a);
        return b == string::npos || b - a > 32 ? string() : src.substr(a, b - a);
    }
    static string Sha256(const string& d) {
        BCRYPT_ALG_HANDLE alg = nullptr;
        BCRYPT_HASH_HANDLE h = nullptr;
        unsigned char out[32] = {};
        string hex;
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
            if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
                if (BCryptHashData(h, (PUCHAR)d.data(), (ULONG)d.size(), 0) == 0 && BCryptFinishHash(h, out, 32, 0) == 0)
                    for (unsigned char c : out) { hex += "0123456789abcdef"[c >> 4]; hex += "0123456789abcdef"[c & 15]; }
                BCryptDestroyHash(h);
            }
            BCryptCloseAlgorithmProvider(alg, 0);
        }
        return hex;
    }
private:
    // Which release is installed: its kRelease line, else a published source with the same SHA-256.
    wstring InstalledRelease(const Windhawk& w) const {
        const wchar_t* older = T(L"an older version", L"eski bir sürüm");
        string s;
        if (!ReadAll(SourcePath(w), s)) return older;
        string r = ReleaseIn(s);
        if (!r.empty()) return modsource::Widen(r);
        s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
        string hash = Sha256(s), known = kKnownReleases;
        size_t at = hash.empty() ? string::npos : known.find(hash + " ");
        if (at == string::npos) return older;
        at += hash.size() + 1;
        return modsource::Widen(known.substr(at, known.find('\n', at) - at));
    }
    wstring SourcePath(const Windhawk& w) const { return Join(w.data, L"ModsSource\\" + id_ + L".wh.cpp"); }
    wstring DllPath(const Windhawk& w, const wstring& bits, const wstring& n) const { return Join(w.data, L"Engine\\Mods\\" + bits + L"\\" + n); }
    static wstring Subs(const Windhawk& w) {
        wstring s;
        for (auto& t : w.targets()) s += (s.empty() ? L"" : L", ") + wstring(t.sub);
        return s;
    }
    // As Windhawk passes it to the compiler (flags.rs windhawk_version_hex): 1.7.3 is 0x01070300.
    static wstring VersionHex(const Windhawk& w) {
        int a = 0, b = 0, c = 0;
        swscanf(w.version.c_str(), L"%d.%d.%d", &a, &b, &c);
        wchar_t s[16];
        swprintf(s, ARRAYSIZE(s), L"0x%02x%02x%02x00", a & 255, b & 255, c & 255);
        return s;
    }
    // Windhawk 2 has "-restart-bg": it waits only for its background processes, so an open Windhawk window does not hold it.
    static wstring RestartArgs(const Windhawk& w) { return w.major >= 2 ? L"-restart-bg" : L"-restart -tray-only"; }
    static wstring Pipe(const vector<string>& v) {
        string s;
        for (auto& x : v) s += (s.empty() ? "" : "|") + x;
        return modsource::Widen(s);
    }
    static DWORD Now() {
        FILETIME f;
        GetSystemTimeAsFileTime(&f);
        ULONGLONG t = ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000000 - 11644473600ull;
        return (DWORD)(t & 0x7fffffff);
    }

    // A user's own variables must not redirect an elevated setup.
    static void FixEnvironment() {
        struct { const KNOWNFOLDERID& id; const wchar_t* name; } v[] = {{FOLDERID_ProgramData, L"ProgramData"}, {FOLDERID_ProgramFiles, L"ProgramFiles"}, {FOLDERID_Windows, L"SystemRoot"}};
        for (auto& x : v) {
            PWSTR p = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(x.id, 0, nullptr, &p))) SetEnvironmentVariableW(x.name, p);
            CoTaskMemFree(p);
        }
    }

    // The log names no person: user folders become \Users\<user>.
    static wstring Private(wstring s) {
        wstring low = s;
        CharLowerBuffW(low.data(), (DWORD)low.size());
        for (size_t i = 0; i + 7 < s.size(); i++) {
            wchar_t a = low[i], b = low[i + 6];
            if ((a != L'\\' && a != L'/') || (b != L'\\' && b != L'/') || low.compare(i + 1, 5, L"users") != 0) continue;
            size_t e = s.find_first_of(L"\\/\"'\r\n", i + 7);
            if (e == wstring::npos) e = s.size();
            s.replace(i + 7, e - i - 7, L"<user>");
            low.replace(i + 7, e - i - 7, L"<user>");
        }
        return s;
    }

    Windhawk Portable(Windhawk w) const {
        w.state = State::Stopped;
        w.message = T(L"This is a portable Windhawk. This setup only supports the normal version. Nothing was changed.\n\n"
                      L"Install the normal version from windhawk.net, or paste the mod's code into the portable one yourself.",
                      L"Bu Windhawk taşınabilir sürüm. Bu kurulum yalnızca normal sürümü destekliyor. Hiçbir şey değiştirilmedi.\n\n"
                      L"windhawk.net'ten normal sürümü kurun ya da modun kodunu taşınabilir sürüme kendiniz yapıştırın.");
        return w;
    }

    wstring FindIni() const {
        if (!opt_.testIni.empty()) return Exists(opt_.testIni) ? FullPath(opt_.testIni) : L"";
        vector<wstring> dirs;
        for (REGSAM view : {KEY_WOW64_32KEY, KEY_WOW64_64KEY}) {
            wchar_t b[MAX_PATH * 4];
            DWORD n = sizeof b;
            HKEY k;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Windhawk", 0, KEY_QUERY_VALUE | view, &k)) continue;
            if (!RegGetValueW(k, nullptr, L"install_dir", RRF_RT_REG_SZ, nullptr, b, &n) && *b) dirs.push_back(b);
            RegCloseKey(k);
        }
        dirs.push_back(Expand(L"%ProgramFiles%\\Windhawk"));
        for (auto& d : dirs)
            if (Exists(Join(d, L"windhawk.ini")) && Exists(Join(d, L"windhawk.exe"))) return Join(d, L"windhawk.ini");
        return L"";
    }

    bool PortableIsRunning() const {
        if (!opt_.testIni.empty()) return false;
        Handle s(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        PROCESSENTRY32W e{};
        e.dwSize = sizeof e;
        if (s && Process32FirstW(s.h, &e)) do {
            if (_wcsicmp(e.szExeFile, L"windhawk.exe")) continue;
            Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID));
            wchar_t b[32768];
            DWORD n = ARRAYSIZE(b);
            if (p && QueryFullProcessImageNameW(p.h, 0, b, &n) &&
                GetPrivateProfileIntW(L"Storage", L"Portable", 0, Join(Parent(b), L"windhawk.ini").c_str())) return true;
        } while (Process32NextW(s.h, &e));
        return false;
    }

    static wstring FileVersion(const wstring& p) {
        DWORD x, n = GetFileVersionInfoSizeW(p.c_str(), &x);
        string b(n, 0);
        VS_FIXEDFILEINFO* f = nullptr;
        UINT l = 0;
        if (!n || !GetFileVersionInfoW(p.c_str(), 0, n, b.data()) || !VerQueryValueW(b.data(), L"\\", (void**)&f, &l) || !f) return L"?";
        return std::to_wstring(HIWORD(f->dwFileVersionMS)) + L"." + std::to_wstring(LOWORD(f->dwFileVersionMS)) + L"." + std::to_wstring(HIWORD(f->dwFileVersionLS));
    }

    struct SettingsPlan { modsource::Settings add; size_t kept = 0; };

    // Same rule as Windhawk: what exists stays, only what is missing is added.
    SettingsPlan PlanSettings(const Windhawk& w) const {
        SettingsPlan plan;
        std::set<wstring> have;
        Key k;
        if (k.Open(Mod(w) / L"Settings", KEY_READ)) for (auto& v : Values(k.h)) have.insert(modsource::MergeKey(v.name)), plan.kept++;
        auto merge = [&](const modsource::Settings& from) {
            std::set<wstring> added;
            for (auto& s : from) {
                auto m = modsource::MergeKey(s.first);
                if (have.count(m)) continue;
                plan.add.push_back(s);
                added.insert(m);
            }
            have.insert(added.begin(), added.end());
        };
        // First install next to a copy pasted by hand: take over its settings.
        Key l;
        if (!plan.kept && w.installedDll.empty() && l.Open(Local(w) / L"Settings", KEY_READ)) {
            modsource::Settings s;
            for (auto& v : Values(l.h)) {
                if (v.type == REG_DWORD && v.data.size() == 4) { DWORD n; memcpy(&n, v.data.data(), 4); s.push_back({v.name, {true, n, {}}}); }
                else if (v.type == REG_SZ) s.push_back({v.name, {false, 0, wstring((const wchar_t*)v.data.c_str())}});
            }
            merge(s);
        }
        // A setting missing from the registry had the old source's default until now.
        string old;
        if (ReadAll(SourcePath(w), old)) try { merge(modsource::ReadSettings(modsource::SplitLines(old))); } catch (const modsource::Error&) {}
        merge(modsource::ReadSettings(lines_));
        return plan;
    }

    // Windhawk's own window copies these too. A fresh Windhawk may not have them yet.
    // Windhawk 2 ships them in ModsRuntime\<32|64|arm64> beside windhawk.exe, under their final names (mods_runtime.rs).
    vector<std::pair<wstring, wstring>> PlanLibs(const Windhawk& w) const {
        vector<std::pair<wstring, wstring>> out;
        for (auto& t : w.targets())
            for (auto& f : {std::pair{L"libc++.dll", L"libc++.whl"}, std::pair{L"libunwind.dll", L"libunwind.whl"}, std::pair{L"windhawk-mod-shim.dll", L"windhawk-mod-shim.dll"}}) {
                wstring from = Join(w.dir, L"ModsRuntime\\" + wstring(t.sub) + L"\\" + f.second), to = DllPath(w, t.sub, f.second);
                if (w.major < 2 || !Exists(from)) from = Join(w.compiler, wstring(t.triple) + L"\\bin\\" + f.first);
                string a, b;
                if (!ReadAll(from, a)) throw Failure{T(L"could not read ", L"okunamadı: ") + Name(from), GetLastError()};
                if (!ReadAll(to, b) || a != b) out.push_back({from, to});
            }
        return out;
    }
    static wstring FreeTempName(const wstring& p) {
        size_t dot = p.find_last_of(L'.');
        for (int i = 1;; i++) {
            wstring t = p.substr(0, dot) + L"_temp" + std::to_wstring(i) + p.substr(dot);
            if (!Exists(t)) return t;
        }
    }

    vector<wstring> OurDlls(const Windhawk& w, const vector<wstring>& keep) const {
        vector<wstring> out;
        for (auto& t : kTargets)  // arm64 too, on any computer: what an ARM computer may have left
            for (auto b = t.sub; auto& e : List(DllPath(w, b, id_ + L"_*.dll"))) {
                wstring n = e.cFileName;
                if ((e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || std::find(keep.begin(), keep.end(), n) != keep.end()) continue;
                if (n.size() < id_.size() + 6 || n.compare(0, id_.size() + 1, id_ + L"_") != 0) continue;
                wstring mid = n.substr(id_.size() + 1, n.size() - id_.size() - 5);
                wstring last = mid.substr(mid.find_last_of(L'_') + 1);
                if (!last.empty() && last.find_first_not_of(L"0123456789") == wstring::npos) out.push_back(DllPath(w, b, n));
            }
        return out;
    }
    wstring NewDllName(const Windhawk& w) const {
        for (;;) {
            unsigned r = 0;
            BCryptGenRandom(nullptr, (PUCHAR)&r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
            wstring n = id_ + L"_" + modsource::Widen(meta_.version) + L"_" + std::to_wstring(100000 + r % 900000) + L".dll";
            if (std::none_of(std::begin(kTargets), std::end(kTargets), [&](const Target& t) { return Exists(DllPath(w, t.sub, n)); })) return n;
        }
    }

    static void Copy(const wstring& from, const wstring& to) {
        if (!CopyFileW(from.c_str(), to.c_str(), TRUE)) throw Failure{T(L"could not copy ", L"kopyalanamadı: ") + Name(to), GetLastError()};
    }
    void CheckCancel() const {
        if (WaitForSingleObject(cancel_.h, 0) == WAIT_OBJECT_0) {
            Failure f{T(L"Cancelled. Nothing was changed.", L"İptal edildi. Hiçbir şey değiştirilmedi.")};
            f.cancelled = true;
            throw f;
        }
    }

    // Trial mode: break here, or die here like in a power cut.
    void Point(const wchar_t* name) const {
        if (opt_.failAt == name) throw Failure{wstring(L"trial failure at ") + name};
        if (opt_.killAt == name) TerminateProcess(GetCurrentProcess(), 99);
    }

    // The folder in ProgramData is ours alone: others may read it, only administrators may write.
    void PrepareHome() const {
        if (opt_.test) return MakeDirs(home_);
        PSECURITY_DESCRIPTOR sd = nullptr;
        ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;0x1200a9;;;BU)", SDDL_REVISION_1, &sd, nullptr);
        SECURITY_ATTRIBUTES sa{sizeof sa, sd, FALSE};
        BOOL made = sd && CreateDirectoryW(home_.c_str(), &sa);
        DWORD e = GetLastError();
        LocalFree(sd);
        if (made) return;
        bool ours = false;
        DWORD a = GetFileAttributesW(home_.c_str());
        if (e == ERROR_ALREADY_EXISTS && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT)) {
            PSID owner = nullptr;
            PSECURITY_DESCRIPTOR have = nullptr;
            if (!GetNamedSecurityInfoW(home_.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr, nullptr, &have)) {
                ours = IsWellKnownSid(owner, WinBuiltinAdministratorsSid) || IsWellKnownSid(owner, WinLocalSystemSid);
                LocalFree(have);
            }
        }
        if (!ours) throw Failure{T(L"The folder ProgramData\\PebbleShellSetup was made by another program. Delete it and try again.",
                                   L"ProgramData\\PebbleShellSetup klasörünü başka bir program oluşturmuş. Klasörü silip tekrar deneyin."), e};
    }

    Windhawk Begin(const wchar_t* what) {
        Windhawk w = Detect();
        bool removing = wcscmp(what, L"remove") == 0;
        if (w.state != State::Ready && !(removing && w.state == State::NoTools)) throw Failure{w.message};
        PrepareHome();
        DeleteFileW(LogPath().c_str());
        logging_ = true;
        Log(wstring(L"Pebble Shell Windhawk Installer, ") + what + (opt_.test ? L" (trial mode)" : L""));
        Log(wstring(L"Pebble Shell ") + PEBBLE_RELEASE + L", installed: " + (w.installedDll.empty() ? L"none" : w.installedRelease));
        Log(L"Windhawk " + w.version + L", active file: " + (w.installedDll.empty() ? L"none" : w.installedDll));
        if (w.interrupted) {
            step(-1, T(L"Undoing the setup that was interrupted…", L"Yarıda kalan kurulum geri alınıyor…"));
            Snapshot s = Snapshot::Load(BackupDir());
            GoBack(w, s, true);
            w = Detect();
        }
        return w;
    }

    // Undo. Throws only when something could not be put back.
    void GoBack(const Windhawk& w, const Snapshot& s, bool restart) {
        auto bad = s.Undo(BackupDir());
        if (restart) {
            try { restarted_ = false; RunRestart(w); }
            catch (const Failure& f) { Log(L"Windhawk restart after going back failed: " + f.text); }
        }
        s.DeleteCreated(opt_.test ? 1 : 10);
        if (!bad.empty()) {
            wstring list;
            for (auto& b : bad) list += (list.empty() ? L"" : L", ") + b;
            Log(L"NOT restored: " + list);
            // "pending" stays, so the next start tries again.
            throw Failure{wstring(T(L"Some parts could not be put back: ", L"Bazı parçalar eski haline getirilemedi: ")) + list +
                          T(L". The backup was kept. Open this program again to retry.", L". Yedek duruyor. Yeniden denemek için bu programı tekrar açın.")};
        }
        DeleteFileW(Join(BackupDir(), L"pending").c_str());
        RemoveTree(BackupDir());
        Log(L"everything is back as it was");
    }

    template <class F> void Transaction(const Windhawk& w, const Snapshot& s, F body) {
        try { body(); }
        catch (Failure f) {
            Log(L"FAILED: " + f.text + (f.code ? L" (Windows error " + std::to_wstring(f.code) + L")" : L""));
            progress_(-1, T(L"Going back…", L"Geri alınıyor…"));
            GoBack(w, s, restarted_);
            throw Failure{wstring(T(L"The setup stopped, and everything was put back as it was.\n\nReason: ",
                                    L"İşlem durdu ve her şey eski haline getirildi.\n\nNeden: ")) + f.text, f.code};
        }
        DeleteFileW(Join(BackupDir(), L"pending").c_str());  // from here on the change stays
        RemoveTree(BackupDir());
    }

    void Restart(const Windhawk& w) {
        step(92, T(L"Restarting Windhawk…", L"Windhawk yenileniyor…"));
        restarted_ = true;
        RunRestart(w);
        Point(L"restart");
    }
    // ------------------------------------------------------------ Windhawk's service
    // Windhawk 1.7.3 "-restart" (app.cpp RestartApp): stops the service, then waits with no time limit
    // until every process whose file is in Windhawk's folder has ended (its own window, other
    // windhawk.exe, the compiler), and only then starts the service. So an open Windhawk window holds it.
    // In trial mode with --test-windhawk the "service" is a line in service.txt: "running <pid> [ready-at tick]".
    struct Svc { bool known = false; DWORD state = 0, pid = 0; };
    static const wchar_t* SvcName(DWORD s) {
        switch (s) {
            case SERVICE_RUNNING: return L"running";
            case SERVICE_STOPPED: return L"stopped";
            case SERVICE_START_PENDING: return L"starting";
            case SERVICE_STOP_PENDING: return L"stopping";
            default: return L"unknown";
        }
    }
    wstring SvcFile() const { return Join(opt_.testWindhawk, L"service.txt"); }
    Svc QuerySvc() const {
        Svc r;
        if (opt_.test) {
            string t;
            if (!ReadAll(SvcFile(), t)) return r;
            char word[16] = "";
            unsigned long pid = 0;
            unsigned long long ready = 0;
            if (sscanf_s(t.c_str(), "%15s %lu %llu", word, (unsigned)sizeof word, &pid, &ready) < 1) return r;
            r.known = true;
            r.pid = pid;
            r.state = string(word) != "running" ? SERVICE_STOPPED : GetTickCount64() < ready ? SERVICE_START_PENDING : SERVICE_RUNNING;
            return r;
        }
        SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
        SC_HANDLE s = m ? OpenServiceW(m, L"Windhawk", SERVICE_QUERY_STATUS) : nullptr;
        SERVICE_STATUS_PROCESS sp;
        DWORD n;
        if (s && QueryServiceStatusEx(s, SC_STATUS_PROCESS_INFO, (BYTE*)&sp, sizeof sp, &n)) {
            r = {true, sp.dwCurrentState, sp.dwProcessId};
        }
        if (s) CloseServiceHandle(s);
        if (m) CloseServiceHandle(m);
        return r;
    }
    // Asks the service manager to start or stop Windhawk's own service. Never ends a process.
    bool ControlSvc(bool start) {
        if (opt_.test) {
            Svc v = QuerySvc();
            string line = start ? "running " + std::to_string(v.pid + 1000) : "stopped 0";
            HANDLE f = CreateFileW(SvcFile().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE) return false;
            DWORD n;
            WriteFile(f, line.data(), (DWORD)line.size(), &n, nullptr);
            CloseHandle(f);
            return true;
        }
        SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
        SC_HANDLE s = m ? OpenServiceW(m, L"Windhawk", start ? SERVICE_START : SERVICE_STOP) : nullptr;
        SERVICE_STATUS st;
        bool ok = s && (start ? StartServiceW(s, 0, nullptr) || GetLastError() == ERROR_SERVICE_ALREADY_RUNNING
                              : ControlService(s, SERVICE_CONTROL_STOP, &st) || GetLastError() == ERROR_SERVICE_NOT_ACTIVE);
        DWORD e = GetLastError();
        if (s) CloseServiceHandle(s);
        if (m) CloseServiceHandle(m);
        if (!ok) Log(wstring(L"service manager could not ") + (start ? L"start" : L"stop") + L" Windhawk, Windows error " + std::to_wstring(e));
        return ok;
    }
    template <class F> Svc WaitSvc(F done, DWORD ms) const {
        ULONGLONG end = GetTickCount64() + ms;
        Svc v = QuerySvc();
        while (v.known && !done(v) && GetTickCount64() < end) { Sleep(250); v = QuerySvc(); }
        return v;
    }
    wstring Describe(const Svc& v) const {
        return v.known ? wstring(SvcName(v.state)) + (v.pid ? L", process " + std::to_wstring(v.pid) : L"") : L"not found";
    }
    // What still runs from Windhawk's folder: what "-restart" waits for. File names only.
    wstring HeldBy(const wstring& dir, DWORD skip) const {
        wstring list, prefix = dir;
        if (!prefix.empty() && prefix.back() != L'\\') prefix += L'\\';
        Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        PROCESSENTRY32W pe{sizeof pe};
        for (BOOL more = snap.h && Process32FirstW(snap.h, &pe); more; more = Process32NextW(snap.h, &pe)) {
            if (pe.th32ProcessID == skip || pe.th32ProcessID == GetCurrentProcessId()) continue;
            Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID));
            wchar_t b[MAX_PATH * 2];
            DWORD n = ARRAYSIZE(b);
            if (!p.h || !QueryFullProcessImageNameW(p.h, 0, b, &n)) continue;
            if (_wcsnicmp(b, prefix.c_str(), prefix.size()) != 0) continue;
            list += (list.empty() ? L"" : L", ") + wstring(pe.szExeFile) + L" " + std::to_wstring(pe.th32ProcessID);
        }
        return list.empty() ? L"none" : list;
    }

    // One "windhawk.exe -restart -tray-only" (Windhawk 2: "-restart-bg"). Exit code and timeout are logged apart.
    enum class Ran { Ok, Error, Hung };
    Ran RunRestartOnce(const wstring& exe, const wstring& dir, const wstring& args, int attempt) {
        wstring cmd = L"\"" + exe + L"\" " + args;
        STARTUPINFOW si{sizeof si};
        PROCESS_INFORMATION pi;
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi))
            throw Failure{T(L"Windhawk could not be started.", L"Windhawk başlatılamadı."), GetLastError()};
        Handle p(pi.hProcess), t(pi.hThread);
        ULONGLONG t0 = GetTickCount64();
        DWORD wait = opt_.testRestartWait ? opt_.testRestartWait : 60000;
        wstring head = L"restart " + std::to_wstring(attempt) + L": ";
        if (WaitForSingleObject(p.h, wait) != WAIT_OBJECT_0) {
            Log(head + L"windhawk.exe " + args + L" did not end within " + std::to_wstring(wait / 1000) + L" s");
            Log(head + L"still running from Windhawk's folder: " + HeldBy(dir, pi.dwProcessId));
            // Only the helper this program started. It only waits; the service is not touched by this.
            TerminateProcess(p.h, 1);
            WaitForSingleObject(p.h, 5000);
            return Ran::Hung;
        }
        DWORD code = 0;
        GetExitCodeProcess(p.h, &code);
        Log(head + L"windhawk.exe " + args + L" ended with exit code " + std::to_wstring(code) + L" after " +
            std::to_wstring((GetTickCount64() - t0) / 1000) + L" s");
        return code ? Ran::Error : Ran::Ok;
    }

    void RunRestart(const Windhawk& w) {
        if (opt_.test && opt_.testWindhawk.empty()) { Log(L"trial mode: Windhawk was not restarted"); return; }
        wstring exe = opt_.test ? Join(opt_.testWindhawk, L"windhawk.exe") : w.exe;
        wstring dir = opt_.test ? opt_.testWindhawk : w.dir;
        Svc before = QuerySvc();
        Log(L"service before: " + Describe(before));
        auto fresh = [&](const Svc& v) { return v.known && v.state == SERVICE_RUNNING && v.pid != before.pid; };
        auto fail = [&](const Svc& v) {
            Log(L"service now: " + Describe(v));
            throw Failure{T(L"Windhawk did not start again after the update. If Windhawk's window is open, close it, then try again.",
                            L"Windhawk güncellemeden sonra yeniden açılmadı. Windhawk penceresi açıksa kapatıp tekrar deneyin.")};
        };
        for (int attempt = 1; attempt <= 2; attempt++) {
            Ran r = RunRestartOnce(exe, dir, RestartArgs(w), attempt);
            if (!before.known) {  // portable Windhawk: no service to look at
                if (r == Ran::Ok) { Log(L"Windhawk is running"); return; }
                continue;
            }
            Svc v = WaitSvc(fresh, r == Ran::Ok ? 30000 : 3000);
            Log(L"restart " + std::to_wstring(attempt) + L": service " + Describe(v));
            if (fresh(v)) { Log(L"Windhawk is running"); return; }
            if (v.known && (v.state == SERVICE_STOPPED || v.state == SERVICE_STOP_PENDING)) {
                // The service stopped, but nobody started it: start it the way "-restart" would have.
                v = WaitSvc([](const Svc& x) { return x.state == SERVICE_STOPPED; }, 30000);
                if (v.state == SERVICE_STOPPED && ControlSvc(true)) {
                    v = WaitSvc(fresh, 30000);
                    Log(L"service started by this setup: " + Describe(v));
                    if (fresh(v)) { Log(L"Windhawk is running"); return; }
                }
                fail(v);
            }
            // Still the old service process: the new file is not loaded yet. Try the same command once more.
        }
        fail(QuerySvc());
    }

    // ------------------------------------------------------------ compiler

    static wstring Quote(const wstring& a) {
        if (!a.empty() && a.find_first_of(L" \t\"") == wstring::npos) return a;
        wstring o = L"\"";
        size_t slashes = 0;
        for (wchar_t c : a) {
            if (c == L'\\') { slashes++; continue; }
            o.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
            slashes = 0;
            o += c;
        }
        return o.append(slashes * 2, L'\\') + L"\"";
    }

    // Same arguments as Windhawk (1.7.3 compilerUtils.ts, 2.0 flags.rs build_compile_args), plus -s for smaller files.
    // One compiler at a time: since v1.0.5 the real code takes about 1.3 GB in each (2.6 GB for two side by side,
    // measured with Windhawk 1.7.3's compiler). One after another takes longer but fits a computer with little memory.
    static constexpr size_t kAtOnce = 1;
    void Compile(const Windhawk& w) {
        auto targets = w.targets();
        wstring minutes = T(L" This takes a few minutes…", L" Birkaç dakika sürer…");
        step(-1, T(L"Compiling on this computer.", L"Bu bilgisayarda derleniyor.") + minutes);
        wstring work = WorkDir();
        if (!RemoveTree(work)) throw Failure{T(L"could not empty the work folder", L"çalışma klasörü boşaltılamadı"), GetLastError()};
        MakeDirs(work);
        WriteAll(Join(work, L"mod.cpp"), source_.data(), source_.size());
        if (!opt_.testDlls.empty()) {  // trial mode: compiled before
            for (auto& t : targets) Copy(Join(opt_.testDlls, wstring(t.sub) + L".dll"), Join(work, wstring(t.sub) + L".dll"));
            return;
        }

        // Only what the compiler needs. The user's own variables could change how it works.
        wstring env, root = Expand(L"%SystemRoot%");
        for (auto& v : {L"PATH=" + root + L"\\System32", L"SystemDrive=" + root.substr(0, 2), L"SystemRoot=" + root, L"TEMP=" + work, L"TMP=" + work}) env += v + L'\0';
        env += L'\0';

        Handle job(CreateJobObjectW(nullptr, nullptr));
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
        lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &lim, sizeof lim);

        wstring clang = Join(w.compiler, L"bin\\clang++.exe"), version = modsource::Widen(meta_.version);
        bool oomShown = false;  // trial mode: --fail-at=oom-once or oom, a compiler that ran out of memory
        auto launch = [&](const Target& t) {
            wstring sub = t.sub;
            vector<wstring> a = {clang, L"-std=c++23", L"-O2"};
            if (w.major >= 2) a.insert(a.end(), {L"-ffp-exception-behavior=maytrap", L"-mguard=cf-nochecks"});
            a.insert(a.end(), {L"-shared", L"-DUNICODE", L"-D_UNICODE"});
            if (w.major >= 2) a.insert(a.end(), {L"-Wno-unneeded-internal-declaration", L"-Wno-deprecated-declarations"});
            a.insert(a.end(), {L"-DWINVER=0x0A00", L"-D_WIN32_WINNT=0x0A00", L"-D_WIN32_IE=0x0A00", L"-DNTDDI_VERSION=0x0A000008", L"-D__USE_MINGW_ANSI_STDIO=0",
                L"-DWH_MOD", L"-DWH_MOD_ID=L\"" + id_ + L"\"", L"-DWH_MOD_VERSION=L\"" + version + L"\"", L"-DWH_WINDHAWK_VERSION=" + VersionHex(w),
                Join(w.engine, sub + L"\\windhawk.lib"), L"-x", L"c++", L"-", L"-include", L"windhawk_api.h",
                L"-target", t.triple, L"-Wl,--export-all-symbols", L"-s", L"-o", Join(work, sub + L".dll")});
            for (auto& x : modsource::SplitArgs(meta_.compilerOptions)) a.push_back(modsource::Widen(x));
            wstring cmd, program = clang;
            for (auto& x : a) cmd += (cmd.empty() ? L"" : L" ") + Quote(x);
            if (opt_.test && (opt_.failAt == L"oom" || (opt_.failAt == L"oom-once" && !oomShown))) {
                oomShown = true;
                program = Join(Expand(L"%SystemRoot%"), L"System32\\cmd.exe");
                cmd = L"cmd.exe /c echo LLVM ERROR: out of memory& exit /b 1";
            }

            SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
            Handle in(CreateFileW(Join(work, L"mod.cpp").c_str(), GENERIC_READ, FILE_SHARE_READ, &sa, OPEN_EXISTING, 0, nullptr));
            Handle out(CreateFileW(Join(work, sub + L".txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr));
            STARTUPINFOW si{sizeof si};
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = in.h;
            si.hStdOutput = si.hStdError = out.h;
            PROCESS_INFORMATION pi;
            if (!in || !out || !CreateProcessW(program.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT | BELOW_NORMAL_PRIORITY_CLASS,
                                               env.data(), w.compiler.c_str(), &si, &pi)) {
                DWORD e = GetLastError();
                TerminateJobObject(job.h, 1);
                throw Failure{T(L"Windhawk's compiler could not be started.", L"Windhawk'ın derleyicisi başlatılamadı."), e};
            }
            AssignProcessToJobObject(job.h, pi.hProcess);
            ResumeThread(pi.hThread);
            CloseHandle(pi.hThread);
            return pi.hProcess;
        };

        // Each compiler gets 15 minutes from its own start.
        const DWORD limit = 15 * 60 * 1000;
        struct Run { Target t{}; Handle process; ULONGLONG started = 0; bool done = false, again = false; };
        Run runs[std::size(kTargets)];  // a Handle cannot be moved, so no vector
        size_t count = 0;
        for (auto& t : targets) runs[count++].t = t;
        DWORD start = GetTickCount();
        size_t next = 0, finished = 0;
        auto stopAll = [&] {
            TerminateJobObject(job.h, 1);
            for (auto& x : runs) if (x.process) WaitForSingleObject(x.process.h, 5000);
        };
        while (finished < count) {
            while (next < count && next - finished < kAtOnce) {
                runs[next].process.h = launch(runs[next].t);
                runs[next].started = GetTickCount64();
                next++;
            }
            vector<HANDLE> wait = {cancel_.h};
            vector<Run*> who;
            ULONGLONG firstEnd = ~0ull;
            for (auto& r : runs)
                if (r.process && !r.done) { wait.push_back(r.process.h); who.push_back(&r); firstEnd = std::min(firstEnd, r.started + limit); }
            ULONGLONG now = GetTickCount64();
            DWORD got = WaitForMultipleObjects((DWORD)wait.size(), wait.data(), FALSE, firstEnd > now ? (DWORD)(firstEnd - now) : 0);
            if (got == WAIT_OBJECT_0 || got == WAIT_TIMEOUT || got == WAIT_FAILED || got >= WAIT_OBJECT_0 + wait.size()) {
                stopAll();
                CheckCancel();
                Log(L"compiler stopped after " + std::to_wstring((GetTickCount() - start) / 1000) + L" s");
                throw Failure{T(L"The compiler took too long. Nothing was changed.", L"Derleme çok uzun sürdü. Hiçbir şey değiştirilmedi.")};
            }
            Run& r = *who[got - WAIT_OBJECT_0 - 1];
            r.done = true;
            finished++;
            wstring sub = r.t.sub;
            DWORD code = 1;
            GetExitCodeProcess(r.process.h, &code);
            string text, dll;
            ReadAll(Join(work, sub + L".txt"), text);
            ReadAll(Join(work, sub + L".dll"), dll);
            Log(sub + (sub == L"arm64" ? L"" : L" bit") + L": compiler returned " + std::to_wstring(code) + L", " + std::to_wstring(dll.size()) + L" bytes, " +
                std::to_wstring((GetTickCount64() - r.started) / 1000) + L" s");
            // Windhawk 1.7.3's compiler is a 32-bit program (2 GB at most): it can run out of memory. Once more, alone.
            string low = text;
            for (auto& c : low) c = (char)tolower((unsigned char)c);
            bool memory = low.find("out of memory") != string::npos || low.find("not enough memory") != string::npos || low.find("bad_alloc") != string::npos || low.find("allocation failed") != string::npos;
            if ((code || !IsDll(dll, r.t.machine)) && memory && !r.again) {
                Log(sub + L": out of memory, compiling it once more, alone");
                for (auto& x : runs) if (x.process && !x.done && &x != &r) WaitForSingleObject(x.process.h, limit);  // none with one at a time
                r.again = true;
                r.done = false;
                finished--;
                CloseHandle(r.process.h);
                r.process.h = launch(r.t);
                r.started = GetTickCount64();
                continue;
            }
            if ((code || !IsDll(dll, r.t.machine)) && memory) {
                stopAll();
                throw Failure{T(L"There was not enough free memory to compile, so nothing was changed. Close other programs and try again.",
                                L"Derlemek için yeterli boş bellek yoktu, bu yüzden hiçbir şey değiştirilmedi. Diğer programları kapatıp tekrar deneyin.")};
            }
            if (code || !IsDll(dll, r.t.machine)) {
                stopAll();
                size_t shown = 0;
                for (auto& l : modsource::SplitLines(text)) {
                    if (l.find("error") == string::npos || shown++ >= 20) continue;
                    try { Log(L"  " + modsource::Widen(l.substr(0, 400))); } catch (const modsource::Error&) {}
                }
                throw Failure{T(L"The code could not be compiled, so nothing was changed. If this happens again, install Windhawk again and check that your antivirus did not remove its files.",
                                L"Kod derlenemedi, bu yüzden hiçbir şey değiştirilmedi. Tekrar olursa Windhawk'ı yeniden kurun ve antivirüsün dosyalarını silmediğini kontrol edin."), code};
            }
            if (finished < count)
                step(-1, T(L"Compiling on this computer: ", L"Bu bilgisayarda derleniyor: ") + std::to_wstring(finished) + T(L" of ", L"/") + std::to_wstring(count) + T(L" done.", L" bitti.") + minutes);
        }
        QueryInformationJobObject(job.h, JobObjectExtendedLimitInformation, &lim, sizeof lim, nullptr);
        Log(L"compiled in " + std::to_wstring((GetTickCount() - start) / 1000) + L" s, peak memory " + std::to_wstring(lim.PeakJobMemoryUsed >> 20) + L" MB");
    }

    static bool IsDll(const string& d, WORD machine) {
        if (d.size() < 0x400 || d[0] != 'M' || d[1] != 'Z') return false;
        DWORD pe;
        memcpy(&pe, &d[0x3c], 4);
        if (pe > d.size() - 0x100 || memcmp(&d[pe], "PE\0", 4)) return false;
        IMAGE_FILE_HEADER h;
        memcpy(&h, &d[pe + 4], sizeof h);
        return h.Machine == machine && (h.Characteristics & IMAGE_FILE_DLL);
    }
};
