// Reads the header and the settings block of a Windhawk mod (.wh.cpp).
// Follows Windhawk 1.7.3 (modSourceUtils.ts, modConfigUtils.ts).
// The YAML reader covers what mod settings use. Anything else is an error, never a guess.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <windows.h>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace modsource {

using std::string;
using std::vector;
using std::wstring;

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline wstring Widen(const string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) throw Error("the source is not valid UTF-8");
    wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

inline string TrimEnd(string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
    return s;
}
inline string Trim(string s) {
    s = TrimEnd(std::move(s));
    size_t i = s.find_first_not_of(" \t");
    return i == string::npos ? string() : s.substr(i);
}

inline vector<string> SplitLines(const string& s) {
    vector<string> out;
    size_t p = 0;
    while (p <= s.size()) {
        size_t e = s.find('\n', p);
        if (e == string::npos) e = s.size();
        out.push_back(TrimEnd(s.substr(p, e - p)));
        p = e + 1;
    }
    return out;
}

// Lines between "// ==Name==" and "// ==/Name==".
inline bool Block(const vector<string>& lines, const string& name, vector<string>& out) {
    auto marker = [](const string& l, const string& m) {
        return l.size() > 2 && l.compare(0, 2, "//") == 0 && (l[2] == ' ' || l[2] == '\t') &&
               Trim(l.substr(2)) == m;
    };
    size_t i = 0;
    while (i < lines.size() && !marker(lines[i], "==" + name + "==")) i++;
    if (i == lines.size()) return false;
    for (i++; i < lines.size(); i++) {
        if (marker(lines[i], "==/" + name + "==")) return true;
        out.push_back(lines[i]);
    }
    throw Error("block " + name + " is not closed");
}

struct Metadata {
    string id, version, compilerOptions;
    vector<string> include, exclude, architecture;
};

inline Metadata ReadMetadata(const vector<string>& lines) {
    vector<string> block;
    if (!Block(lines, "WindhawkMod", block)) throw Error("no metadata block");
    Metadata m;
    for (auto& l : block) {
        if (l.empty()) continue;
        size_t at = l.find_first_not_of(" \t", 2);
        if (l.compare(0, 2, "//") != 0 || at == string::npos || at == 2 || l[at] != '@')
            throw Error("bad metadata line: " + l.substr(0, 40));
        size_t e = l.find_first_of(" \t", at);
        string key = l.substr(at + 1, e == string::npos ? string::npos : e - at - 1);
        string value = e == string::npos ? string() : Trim(l.substr(e));
        if (value.empty()) throw Error("empty metadata line: " + key);
        auto one = [&](string& to) {
            if (!to.empty()) throw Error("duplicate metadata: " + key);
            to = value;
        };
        if (key == "id") one(m.id);
        else if (key == "version") one(m.version);
        else if (key == "compilerOptions") one(m.compilerOptions);
        else if (key == "include" || key == "exclude") {
            if (value.find_first_of("/\"<>|") != string::npos) throw Error("bad path in " + key);
            (key == "include" ? m.include : m.exclude).push_back(value);
        } else if (key == "architecture") m.architecture.push_back(value);
    }
    if (m.id.empty() || m.id.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyz-") != string::npos)
        throw Error("bad mod id");
    // The version becomes part of a file name.
    if (m.version.empty() ||
        m.version.find_first_not_of("0123456789.abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-") != string::npos)
        throw Error("bad mod version");
    return m;
}

inline vector<string> SplitArgs(const string& s) {
    vector<string> out;
    string t;
    bool sq = false, dq = false;
    for (char c : s) {
        if (c == '\'' && !dq) sq = !sq;
        else if (c == '"' && !sq) dq = !dq;
        else if (!sq && !dq && (c == ' ' || c == '\t')) {
            if (!t.empty()) out.push_back(std::move(t));
            t.clear();
        } else t += c;
    }
    if (!t.empty()) out.push_back(t);
    return out;
}

// ---------------------------------------------------------------- YAML subset

struct Node {
    enum Type { Null, Bool, Number, String, Map, Seq } type = Null;
    bool b = false;
    double n = 0;
    string s;
    vector<std::pair<string, Node>> map;
    vector<Node> seq;
};

class Yaml {
    struct Line { int indent; string text; int no; };
    vector<Line> lines_;
    size_t p_ = 0;

    [[noreturn]] void Fail(const string& why) const {
        int no = p_ < lines_.size() ? lines_[p_].no : -1;
        throw Error("settings line " + std::to_string(no) + ": " + why);
    }
    void SkipBlank() {
        while (p_ < lines_.size() && (lines_[p_].text.empty() || lines_[p_].text[0] == '#')) p_++;
    }
    static bool IsDash(const string& t) { return t == "-" || t.compare(0, 2, "- ") == 0; }

    static void Utf8(string& o, unsigned c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    }

    // Quoted text that ends on the same line. `i` stands on the quote and ends after it.
    string Quoted(const string& t, size_t& i) const {
        char q = t[i++];
        string o;
        for (; i < t.size(); i++) {
            char c = t[i];
            if (c == q) {
                if (q == '\'' && i + 1 < t.size() && t[i + 1] == '\'') { o += '\''; i++; continue; }
                i++;
                return o;
            }
            if (q == '"' && c == '\\') {
                if (++i >= t.size()) break;
                switch (t[i]) {
                    case 'n': o += '\n'; break;
                    case 't': o += '\t'; break;
                    case 'r': o += '\r'; break;
                    case '0': o += '\0'; break;
                    case 'e': o += '\x1b'; break;
                    case '"': case '\\': case '/': case ' ': o += t[i]; break;
                    case 'x': case 'u': case 'U': {
                        size_t len = t[i] == 'x' ? 2 : t[i] == 'u' ? 4 : 8;
                        string h = t.substr(i + 1, len);
                        if (h.size() != len || h.find_first_not_of("0123456789abcdefABCDEF") != string::npos)
                            Fail("bad escape");
                        Utf8(o, (unsigned)strtoul(h.c_str(), nullptr, 16));
                        i += len;
                        break;
                    }
                    default: Fail("unsupported escape");
                }
                continue;
            }
            o += c;
        }
        Fail("quoted text over several lines is not supported");
    }

    static string StripComment(const string& t) {
        for (size_t i = 1; i < t.size(); i++)
            if (t[i] == '#' && (t[i - 1] == ' ' || t[i - 1] == '\t')) return TrimEnd(t.substr(0, i));
        return t;
    }

    // Splits "key: value". Returns false when the text is not a mapping entry.
    bool KeyValue(const string& t, string& key, string& rest) const {
        size_t i = 0;
        if (t[0] == '"' || t[0] == '\'') {
            key = Quoted(t, i);
            while (i < t.size() && t[i] == ' ') i++;
            if (i >= t.size() || t[i] != ':' || (i + 1 < t.size() && t[i + 1] != ' ')) return false;
        } else {
            for (;; i++) {
                if (i >= t.size()) return false;
                if (t[i] == '#' && i && t[i - 1] == ' ') return false;
                if (t[i] == ':' && (i + 1 == t.size() || t[i + 1] == ' ')) break;
            }
            key = TrimEnd(t.substr(0, i));
        }
        rest = Trim(t.substr(i + 1));
        if (!rest.empty() && rest[0] == '#') rest.clear();
        return true;
    }

    Node Plain(const string& t) const {
        Node r;
        if (t == "null" || t == "Null" || t == "NULL" || t == "~") return r;
        if (t == "true" || t == "True" || t == "TRUE" || t == "false" || t == "False" || t == "FALSE") {
            r.type = Node::Bool;
            r.b = t[0] == 't' || t[0] == 'T';
            return r;
        }
        size_t i = t[0] == '-' || t[0] == '+' ? 1 : 0;
        if (i < t.size() && t.find_first_not_of("0123456789", i) == string::npos) {
            r.type = Node::Number;
            r.n = strtod(t.c_str(), nullptr);
            return r;
        }
        // Hexadecimal, octal, decimal fractions and the like are not used by this mod's defaults.
        if (i < t.size() && (isdigit((unsigned char)t[i]) || t[i] == '.')) {
            char* end;
            strtod(t.c_str(), &end);
            if (!*end || t.compare(i, 2, "0x") == 0 || t.compare(i, 2, "0o") == 0 || t.compare(i, 2, "0b") == 0)
                Fail("number format is not supported: " + t);
        }
        r.type = Node::String;
        r.s = t;
        return r;
    }

    // A value that starts on the current line. Leaves p_ after it. `parent` is the owner's indent.
    Node Scalar(const string& t, int parent) {
        if (strchr("[]{}&*!%@`,", t[0]) || ((t[0] == '?' || t[0] == ':') && (t.size() == 1 || t[1] == ' ')))
            Fail("unsupported YAML: " + t.substr(0, 20));
        if (t[0] == '|' || t[0] == '>') return BlockText(t, parent);
        if (t[0] == '"' || t[0] == '\'') {
            size_t i = 0;
            Node r;
            r.type = Node::String;
            r.s = Quoted(t, i);
            string after = Trim(t.substr(i));
            if (!after.empty() && after[0] != '#') Fail("text after a quoted value");
            p_++;
            return r;
        }
        string v = StripComment(t);
        bool comment = v.size() != t.size();
        string k, rest;
        if (KeyValue(v, k, rest)) Fail("unexpected \": \" in a value");
        p_++;
        bool more = false;
        while (!comment) {  // folded continuation lines
            size_t q = p_, blanks = 0;
            while (q < lines_.size() && lines_[q].text.empty()) { q++; blanks++; }
            if (q >= lines_.size() || lines_[q].indent <= parent || lines_[q].text[0] == '#') break;
            p_ = q;
            string next = StripComment(lines_[q].text);
            comment = next.size() != lines_[q].text.size();
            if (KeyValue(next, k, rest)) Fail("unexpected \": \" in a value");
            if (blanks) v.append(blanks, '\n'); else v += ' ';
            v += next;
            p_++;
            more = true;
        }
        if (more) { Node r; r.type = Node::String; r.s = v; return r; }
        return Plain(v);
    }

    Node BlockText(const string& head, int parent) {
        bool fold = head[0] == '>';
        char chomp = 0;
        string h = StripComment(head);
        if (h.size() == 2 && (h[1] == '-' || h[1] == '+')) chomp = h[1];
        else if (h.size() != 1) Fail("unsupported block text header");
        p_++;
        int indent = -1;
        vector<string> v;
        for (; p_ < lines_.size(); p_++) {
            auto& l = lines_[p_];
            if (l.text.empty()) { v.push_back(""); continue; }
            if (l.indent <= parent) break;
            if (indent < 0) indent = l.indent;
            if (l.indent < indent) Fail("bad indent in block text");
            v.push_back(string(l.indent - indent, ' ') + l.text);
        }
        size_t trailing = 0;
        while (!v.empty() && v.back().empty()) { v.pop_back(); trailing++; }
        Node r;
        r.type = Node::String;
        for (size_t i = 0; i < v.size(); i++) {
            r.s += v[i];
            if (i + 1 == v.size()) break;
            if (!fold) { r.s += '\n'; continue; }
            if ((!v[i].empty() && v[i][0] == ' ') || (!v[i + 1].empty() && v[i + 1][0] == ' '))
                Fail("indented folded text is not supported");
            if (v[i].empty()) r.s += '\n';
            else if (!v[i + 1].empty()) r.s += ' ';
        }
        if (!v.empty() && chomp != '-') r.s += '\n';
        if (chomp == '+') r.s.append(trailing, '\n');
        return r;
    }

    Node Parse(int parent) {
        SkipBlank();
        if (p_ >= lines_.size() || lines_[p_].indent <= parent) return {};
        int indent = lines_[p_].indent;
        string k, rest;
        if (IsDash(lines_[p_].text)) return Sequence(indent);
        if (KeyValue(lines_[p_].text, k, rest)) return Mapping(indent);
        return Scalar(string(lines_[p_].text), parent);
    }

    Node Sequence(int indent) {
        Node r;
        r.type = Node::Seq;
        for (;;) {
            SkipBlank();
            if (p_ >= lines_.size() || lines_[p_].indent < indent) return r;
            if (lines_[p_].indent > indent) Fail("bad indent");
            if (!IsDash(lines_[p_].text)) return r;
            // The rest of the line becomes a line of its own, further in.
            auto& l = lines_[p_];
            size_t i = l.text.find_first_not_of(' ', 1);
            if (i == string::npos || l.text[i] == '#') p_++;
            else { l.indent += (int)i; l.text = l.text.substr(i); }
            r.seq.push_back(Parse(indent));
        }
    }

    Node Mapping(int indent) {
        Node r;
        r.type = Node::Map;
        for (;;) {
            SkipBlank();
            if (p_ >= lines_.size() || lines_[p_].indent < indent) return r;
            if (lines_[p_].indent > indent) Fail("bad indent");
            string k, rest;
            if (IsDash(lines_[p_].text)) return r;
            if (!KeyValue(lines_[p_].text, k, rest)) Fail("expected \"key: value\"");
            for (auto& e : r.map) if (e.first == k) Fail("duplicate key " + k);
            Node v;
            if (rest.empty()) {
                p_++;
                SkipBlank();
                // A list may stand at the same indent as its key.
                bool same = p_ < lines_.size() && lines_[p_].indent == indent && IsDash(lines_[p_].text);
                v = same ? Sequence(indent) : Parse(indent);
            } else v = Scalar(rest, indent);
            r.map.emplace_back(k, std::move(v));
        }
    }

public:
    explicit Yaml(const vector<string>& src) {
        int no = 0;
        for (auto& l : src) {
            no++;
            size_t i = l.find_first_not_of(' ');
            if (i != string::npos && l[i] == '\t') throw Error("settings line " + std::to_string(no) + ": tab indent");
            lines_.push_back({i == string::npos ? 0 : (int)i, i == string::npos ? string() : l.substr(i), no});
        }
    }
    Node Read() {
        Node n = Parse(-1);
        SkipBlank();
        if (p_ < lines_.size()) Fail("text after the end of the settings");
        return n;
    }
};

// ---------------------------------------------------------------- settings as the engine stores them

struct Value {
    bool isNumber = false;
    DWORD number = 0;
    wstring text;
};
using Settings = vector<std::pair<wstring, Value>>;

inline void FlattenList(const Node& list, const string& prefix, Settings& out);

inline void FlattenValue(const Node& v, const string& key, Settings& out) {
    switch (v.type) {
        case Node::Bool: out.push_back({Widen(key), {true, v.b ? 1u : 0u, {}}}); return;
        case Node::Number: out.push_back({Widen(key), {true, (DWORD)(long long)v.n, {}}}); return;
        case Node::String: out.push_back({Widen(key), {false, 0, Widen(v.s)}}); return;
        case Node::Seq: break;
        default: throw Error("setting " + key + " has no usable default");
    }
    if (v.seq.empty()) throw Error("setting " + key + " is an empty list");
    auto first = v.seq[0].type;
    if (first == Node::Map) return FlattenList(v, key, out);
    for (size_t i = 0; i < v.seq.size(); i++) {
        if (v.seq[i].type != first) throw Error("setting " + key + " mixes types");
        string k = key + "[" + std::to_string(i) + "]";
        if (first == Node::Seq) FlattenList(v.seq[i], k, out);
        else FlattenValue(v.seq[i], k, out);
    }
}

inline void FlattenList(const Node& list, const string& prefix, Settings& out) {
    if (list.type != Node::Seq || list.seq.empty()) throw Error("settings are not a list");
    for (auto& item : list.seq) {
        const std::pair<string, Node>* only = nullptr;
        if (item.type != Node::Map) throw Error("setting is not \"key: value\"");
        for (auto& e : item.map) {
            if (!e.first.empty() && e.first[0] == '$') continue;
            if (only) throw Error("more than one key in a setting: " + e.first);
            only = &e;
        }
        if (!only) throw Error("setting without a key");
        FlattenValue(only->second, prefix.empty() ? only->first : prefix + "." + only->first, out);
    }
}

inline Settings ReadSettings(const vector<string>& lines) {
    vector<string> block;
    if (!Block(lines, "WindhawkModSettings", block)) return {};
    while (!block.empty() && block.front().empty()) block.erase(block.begin());
    while (!block.empty() && block.back().empty()) block.pop_back();
    if (block.size() < 3 || block.front() != "/*" || block.back() != "*/") throw Error("settings are not in a comment");
    Settings out;
    FlattenList(Yaml({block.begin() + 1, block.end() - 1}).Read(), "", out);
    return out;
}

// Windhawk treats a list as one setting: if any "name[..." exists, nothing is added to that list.
inline wstring MergeKey(const wstring& name) {
    for (size_t i = name.find(L'['); i != wstring::npos; i = name.find(L'[', i + 1)) {
        size_t e = i + 1;
        while (e < name.size() && iswdigit(name[e])) e++;
        if (e > i + 1 && e < name.size() && name[e] == L']') return name.substr(0, i) + L"[0]";
    }
    return name;
}

}  // namespace modsource
