// The two versions of an update test, whatever they are called by now. In the tests' texts "v1.0.1" stands for the one that is
// installed and "v1.0.1r1" for the newer one; V() puts the real names in, which come from the files.
#pragma once
#include <set>
#include <string>
inline std::wstring oldName = L"v1.0.1", newName = L"v1.0.1r1";
inline const wchar_t* V(std::wstring s) {
    static std::set<std::wstring> kept;
    auto put = [&](const std::wstring& a, const std::wstring& b) { for (size_t i = 0; (i = s.find(a, i)) != s.npos; i += b.size()) s.replace(i, a.size(), b); };
    put(L"v1.0.1r1", L"\1"); put(L"v1.0.1", oldName); put(L"\1", newName);
    return kept.insert(s).first->c_str();
}
inline const char* V(const std::string& s) {
    static std::set<std::string> kept;
    std::string t; for (const wchar_t* w = V(std::wstring(s.begin(), s.end())); *w; w++) t += (char)*w;
    return kept.insert(t).first->c_str();
}
