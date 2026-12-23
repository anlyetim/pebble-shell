// What the loader and the loaded library agree on.
#pragma once
#include <windows.h>
#include <string>
struct HostStart {                // written into the program that is dressed
    ULONGLONG loader;             // handle, valid there: the loader's process. When it ends, the library leaves
    wchar_t data[300];            // folder with state.dat and symbols.txt
};
// Result of the library's PebbleStart
enum : DWORD { HostStarted = 1, HostBusy = 2 };

// A module as Microsoft's symbol server names it: "explorerframe.pdb/<GUID><age>".
inline std::string SymbolId(const BYTE* base, bool mapped) {
    auto nt = (const IMAGE_NT_HEADERS*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (!mapped || !dir.VirtualAddress) return {};
    auto d = (const IMAGE_DEBUG_DIRECTORY*)(base + dir.VirtualAddress);
    for (DWORD i = 0; i < dir.Size / sizeof(*d); i++) {
        if (d[i].Type != IMAGE_DEBUG_TYPE_CODEVIEW || !d[i].AddressOfRawData) continue;
        auto cv = base + d[i].AddressOfRawData;
        if (memcmp(cv, "RSDS", 4)) continue;
        GUID g;
        DWORD age;
        memcpy(&g, cv + 4, 16);
        memcpy(&age, cv + 20, 4);
        char id[64];
        wsprintfA(id, "%08lX%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X%lX", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
                  g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7], age);
        const char* name = (const char*)cv + 24;
        const char* leaf = strrchr(name, '\\');
        return std::string(leaf ? leaf + 1 : name) + "/" + id;
    }
    return {};
}
