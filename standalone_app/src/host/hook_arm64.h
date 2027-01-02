// Function hooks for ARM64 programs, with the names and answers of MinHook, which only knows x86 and x64. Written for this app.
//
// Every ARM64 instruction has four bytes, so one is enough: the first of the function becomes a jump to a small piece of memory
// within 128 MB of it, and that goes on to the detour. The instruction that stood there moves into the same piece, in a form
// that does the same from its new place, followed by a jump to the second one: that is the way to the original. A single
// aligned write puts the hook in and takes it out, so no thread is ever met between two halves of it.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

namespace Arm64 {
constexpr int kMoved = 6;  // the most words Move writes
constexpr int64_t kReach = 128 << 20;

inline int64_t Signed(uint64_t v, int bits) { return int64_t(v << (64 - bits)) >> (64 - bits); }
inline bool Jump(uint64_t from, uint64_t to, uint32_t& word) {  // b
    const int64_t way = int64_t(to - from);
    if (way & 3 || way < -kReach || way >= kReach) return false;
    word = 0x14000000 | (uint32_t(way >> 2) & 0x3FFFFFF);
    return true;
}
// Writes what does at `to` the same as the instruction does at `from`, and then goes on at from + 4. Returns the number of
// words, 0: not possible. x16 is free at the beginning of a function: Windows' own jumps between modules use it.
inline int Move(uint32_t in, uint64_t from, uint64_t to, uint32_t out[kMoved + 2]) {
    int n = 0;
    auto word = [&](uint32_t w) { out[n++] = w; };
    auto value = [&](uint64_t v) { word(uint32_t(v)); word(uint32_t(v >> 32)); };
    auto on = [&] { uint32_t w; if (!Jump(to + 4 * n, from + 4, w)) return false; word(w); return true; };
    auto leave = [&](uint64_t where) { word(0x58000050); word(0xD61F0200); value(where); };  // ldr x16, +8; br x16
    if ((in & 0x1F000000) == 0x10000000) {  // adr, adrp: the address itself
        const int64_t imm = Signed(uint64_t((in >> 5) & 0x7FFFF) << 2 | ((in >> 29) & 3), 21);
        const uint64_t v = in >> 31 ? (from & ~0xFFFull) + uint64_t(imm) * 4096 : from + uint64_t(imm);
        word(0x58000040 | (in & 31));  // ldr xd, +8
        if (!on()) return 0;
        value(v);
        return n;
    }
    if ((in & 0x3B000000) == 0x18000000) {  // ldr from a place beside the code
        const uint32_t kind = in >> 30, to_ = in & 31;
        const uint64_t place = from + uint64_t(Signed((in >> 5) & 0x7FFFF, 19) * 4);
        if (in & 0x04000000 || to_ == 31) return 0;  // into a vector register
        if (kind != 3) {  // 3: a hint to the cache, left out
            word(0x58000060 | to_);  // ldr xt, +12
            word((kind == 0 ? 0xB9400000 : kind == 1 ? 0xF9400000 : 0xB9800000) | to_ << 5 | to_);  // ldr wt / ldr xt / ldrsw xt, [xt]
        }
        if (!on()) return 0;
        if (kind != 3) value(place);
        return n;
    }
    if ((in & 0xFC000000) == 0x14000000) {  // b
        leave(from + uint64_t(Signed(in & 0x3FFFFFF, 26) * 4));
        return n;
    }
    if ((in & 0xFC000000) == 0x94000000) return 0;  // bl: no function begins by calling another
    uint32_t mask = 0;
    int64_t way = 0;
    if ((in & 0xFF000000) == 0x54000000 || (in & 0x7E000000) == 0x34000000) { mask = 0x7FFFF << 5; way = Signed((in >> 5) & 0x7FFFF, 19) * 4; }  // b.cond, cbz, cbnz
    if ((in & 0x7E000000) == 0x36000000) { mask = 0x3FFF << 5; way = Signed((in >> 5) & 0x3FFF, 14) * 4; }  // tbz, tbnz
    if (mask) {
        word((in & ~mask) | 2 << 5);  // over the next word
        if (!on()) return 0;
        leave(from + uint64_t(way));
        return n;
    }
    word(in);
    return on() ? n : 0;
}
}  // namespace Arm64

#ifdef __aarch64__
enum MH_STATUS { MH_UNKNOWN = -1, MH_OK = 0, MH_ERROR_ALREADY_INITIALIZED, MH_ERROR_NOT_INITIALIZED, MH_ERROR_ALREADY_CREATED, MH_ERROR_NOT_CREATED, MH_ERROR_ENABLED,
                 MH_ERROR_DISABLED, MH_ERROR_NOT_EXECUTABLE, MH_ERROR_UNSUPPORTED_FUNCTION, MH_ERROR_MEMORY_ALLOC, MH_ERROR_MEMORY_PROTECT };
#define MH_ALL_HOOKS nullptr
namespace Arm64 {
struct Piece { uint32_t word[16]; };  // 0 to 3: to the detour; 4 and on: the way to the original
struct Hook { uint32_t* target; uint32_t was, jump; bool on, wanted; };
struct Block { BYTE* at; int used; };
constexpr int kPieces = 4096 / sizeof(Piece);
inline std::mutex lock;
inline std::vector<Hook> hooks;
inline std::vector<Block> blocks;

inline bool Near(const void* a, const void* b) { const int64_t way = (const BYTE*)a - (const BYTE*)b; return way > -(kReach - 65536) && way < kReach - 65536; }
inline Piece* Take(const BYTE* target) {
    for (auto& b : blocks) if (b.used < kPieces && Near(b.at, target)) return (Piece*)b.at + b.used++;
    // Free memory nearest to the target, first above and then below it.
    for (const bool up : {true, false}) {
        auto at = (BYTE*)((ULONG_PTR)target & ~ULONG_PTR(0xFFFF));
        MEMORY_BASIC_INFORMATION m;
        while (Near(at, target) && VirtualQuery(at, &m, sizeof(m))) {
            if (m.State == MEM_FREE)
                if (auto p = (BYTE*)VirtualAlloc(at, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) {
                    blocks.push_back({p, 1});
                    return (Piece*)p;
                }
            if (up) at = (BYTE*)(((ULONG_PTR)m.BaseAddress + m.RegionSize + 0xFFFF) & ~ULONG_PTR(0xFFFF));
            else {
                auto start = (ULONG_PTR)(m.State == MEM_FREE ? at : (BYTE*)m.AllocationBase);
                if (start < 0x20000) break;
                at = (BYTE*)((start - 1) & ~ULONG_PTR(0xFFFF));
            }
        }
    }
    return nullptr;
}
inline bool Set(Hook& h, bool on) {
    if (h.on == on) return true;
    if (*(volatile uint32_t*)h.target != (on ? h.was : h.jump)) return false;  // somebody else has changed it since: not ours to touch
    DWORD old;
    if (!VirtualProtect(h.target, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange((volatile LONG*)h.target, LONG(on ? h.jump : h.was));
    VirtualProtect(h.target, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), h.target, 4);
    h.on = on;
    return true;
}
}  // namespace Arm64

inline MH_STATUS MH_Initialize() { return MH_OK; }
inline MH_STATUS MH_CreateHook(void* target, void* detour, void** original) {
    using namespace Arm64;
    std::lock_guard l(lock);
    MEMORY_BASIC_INFORMATION m;
    if (!target || !detour || (ULONG_PTR)target & 3 || !VirtualQuery(target, &m, sizeof(m)) || m.State != MEM_COMMIT ||
        !(m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return MH_ERROR_NOT_EXECUTABLE;
    for (auto& h : hooks) if (h.target == target) return MH_ERROR_ALREADY_CREATED;
    Piece* p = Take((const BYTE*)target);
    if (!p) return MH_ERROR_MEMORY_ALLOC;
    Hook h{(uint32_t*)target, *(uint32_t*)target};
    uint32_t moved[kMoved + 2];
    const int n = Move(h.was, (uint64_t)target, (uint64_t)&p->word[4], moved);
    if (!n || !Jump((uint64_t)target, (uint64_t)p, h.jump)) return MH_ERROR_UNSUPPORTED_FUNCTION;
    p->word[0] = 0x58000050;  // ldr x16, +8
    p->word[1] = 0xD61F0200;  // br x16
    memcpy(&p->word[2], &detour, 8);
    memcpy(&p->word[4], moved, n * 4);
    FlushInstructionCache(GetCurrentProcess(), p, sizeof(*p));
    hooks.push_back(h);
    if (original) *original = &p->word[4];
    return MH_OK;
}
inline MH_STATUS MH_QueueEnableHook(void* target) {
    std::lock_guard l(Arm64::lock);
    bool any = false;
    for (auto& h : Arm64::hooks) if (!target || h.target == target) any = h.wanted = true;
    return any || !target ? MH_OK : MH_ERROR_NOT_CREATED;
}
inline MH_STATUS MH_ApplyQueued() {
    std::lock_guard l(Arm64::lock);
    bool all = true;
    for (auto& h : Arm64::hooks) all &= Arm64::Set(h, h.wanted);
    return all ? MH_OK : MH_ERROR_MEMORY_PROTECT;
}
inline MH_STATUS MH_DisableHook(void* target) {
    std::lock_guard l(Arm64::lock);
    bool all = true;
    for (auto& h : Arm64::hooks) if (!target || h.target == target) { h.wanted = false; all &= Arm64::Set(h, false); }
    return all ? MH_OK : MH_ERROR_MEMORY_PROTECT;
}
inline MH_STATUS MH_Uninitialize() {
    MH_DisableHook(MH_ALL_HOOKS);
    std::lock_guard l(Arm64::lock);
    bool free = true;
    for (auto& h : Arm64::hooks) free &= !h.on;  // one that somebody else has built on still leads here
    if (free) for (auto& b : Arm64::blocks) VirtualFree(b.at, 0, MEM_RELEASE);
    Arm64::blocks.clear();
    Arm64::hooks.clear();
    return MH_OK;
}
#endif
