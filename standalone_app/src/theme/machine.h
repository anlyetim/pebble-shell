// What kind of code this computer and a program run. On an ARM computer there are ARM64 programs and, emulated, x86 and x64
// ones; a library only ever goes into a program of its own kind.
#pragma once
#include <windows.h>

namespace Machine {
constexpr USHORT kArm64 = 0xAA64, kX64 = 0x8664, kX86 = 0x014C;
#if defined(__aarch64__)
constexpr USHORT kOwn = kArm64;
#elif defined(_WIN64)
constexpr USHORT kOwn = kX64;
#else
constexpr USHORT kOwn = kX86;
#endif
inline USHORT OfComputer() {
    static const USHORT native = [] {
        USHORT process = 0, n = 0;
        return IsWow64Process2(GetCurrentProcess(), &process, &n) ? n : USHORT(0);
    }();
    return native;
}
inline bool Arm() { return OfComputer() == kArm64; }
// Of a program, 0 if Windows does not say. The handle needs PROCESS_QUERY_LIMITED_INFORMATION.
inline USHORT OfProgram(HANDLE process) {
    USHORT wow = 0, native = 0;
    if (!IsWow64Process2(process, &wow, &native)) return 0;
    if (wow) return wow;  // a 32-bit one on a 64-bit Windows
    if (native != kArm64) return native;
    // Emulated x64 programs do not count as WOW64: Windows 11 has a question of its own for them. Older ones have none of these programs.
    struct { USHORT process, reserved; DWORD attributes; } info{};
    using Ask = BOOL(WINAPI*)(HANDLE, int, void*, DWORD);
    static const auto ask = (Ask)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetProcessInformation");
    return ask && ask(process, 9 /* ProcessMachineTypeInfo */, &info, sizeof(info)) ? info.process : USHORT(0);
}
}  // namespace Machine
