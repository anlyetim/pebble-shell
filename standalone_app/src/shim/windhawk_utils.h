// Stand-ins for Windhawk's helpers. In the shell they do nothing; in the library for other programs they work.
#pragma once
#include "app_api.h"
#include <commctrl.h>
#include <initializer_list>
#include <type_traits>
namespace WindhawkUtils {
using WH_SUBCLASSPROC = LRESULT(CALLBACK*)(HWND, UINT, WPARAM, LPARAM, DWORD_PTR);
#ifdef PEBBLE_HOST_DLL
// A window can only be subclassed from its own thread. A message hook on that thread runs the call there.
namespace detail {
struct Wish { SUBCLASSPROC wrapper; UINT_PTR id; DWORD_PTR data; bool remove; BOOL done; };
inline UINT Message() {
    static const UINT m = RegisterWindowMessageW(L"PebbleShell.Subclass");
    return m;
}
inline LRESULT CALLBACK Wrapper(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, Wrapper, id);
    return reinterpret_cast<WH_SUBCLASSPROC>(id)(h, msg, wp, lp, data);
}
inline LRESULT CALLBACK OnThread(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        auto c = reinterpret_cast<const CWPSTRUCT*>(lp);
        if (c->message == Message() && c->wParam == 0x50454242) {
            auto w = reinterpret_cast<Wish*>(c->lParam);
            w->done = w->remove ? RemoveWindowSubclass(c->hwnd, w->wrapper, w->id) : SetWindowSubclass(c->hwnd, w->wrapper, w->id, w->data);
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}
inline BOOL Ask(HWND h, Wish w) {
    DWORD pid = 0, thread = GetWindowThreadProcessId(h, &pid);
    if (!thread || pid != GetCurrentProcessId()) return FALSE;
    if (thread == GetCurrentThreadId()) return w.remove ? RemoveWindowSubclass(h, w.wrapper, w.id) : SetWindowSubclass(h, w.wrapper, w.id, w.data);
    HHOOK hook = SetWindowsHookExW(WH_CALLWNDPROC, OnThread, nullptr, thread);
    if (!hook) return FALSE;
    SendMessageW(h, Message(), 0x50454242, (LPARAM)&w);
    UnhookWindowsHookEx(hook);
    return w.done;
}
}
inline BOOL SetWindowSubclassFromAnyThread(HWND h, WH_SUBCLASSPROC p, DWORD_PTR data) { return detail::Ask(h, {detail::Wrapper, (UINT_PTR)p, data, false, FALSE}); }
inline void RemoveWindowSubclassFromAnyThread(HWND h, WH_SUBCLASSPROC p) { detail::Ask(h, {detail::Wrapper, (UINT_PTR)p, 0, true, FALSE}); }
#else
inline BOOL SetWindowSubclassFromAnyThread(HWND, WH_SUBCLASSPROC, DWORD_PTR) { return FALSE; }
inline void RemoveWindowSubclassFromAnyThread(HWND, WH_SUBCLASSPROC) {}
#endif
template <class T> BOOL SetFunctionHook(T* target, std::type_identity_t<T>* detour, T** original) { return Wh_SetFunctionHook((void*)target, (void*)detour, (void**)original); }

// Functions without an export are found by name in symbols.txt, which the 64-bit helper writes (src/theme/symbols.h).
struct SYMBOL_HOOK {
    std::vector<std::wstring> names;
    void** original;
    void* detour;
    bool optional;
    template <class T> SYMBOL_HOOK(std::initializer_list<std::wstring_view> n, T** o, std::type_identity_t<T*> d, bool opt)
        : names(n.begin(), n.end()), original((void**)o), detour((void*)d), optional(opt) {}
};
#ifdef PEBBLE_HOST_DLL
bool HookSymbols(HMODULE module, const SYMBOL_HOOK* hooks, size_t count);  // src/host/host.cpp
#else
inline bool HookSymbols(HMODULE, const SYMBOL_HOOK*, size_t) { return false; }
#endif
class StringSetting {
    PCWSTR text;
public:
    explicit StringSetting(PCWSTR s) : text(s) {}
    PCWSTR get() const { return text; }
    operator PCWSTR() const { return text; }
};
}
