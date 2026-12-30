// Looking at other processes from outside: address space, threads, handles.
#pragma once
#include "util.h"
namespace anarchy {
struct ProcInfo { u32 pid = 0, parent = 0; std::wstring name, path; };
std::vector<ProcInfo> processes(bool withPaths = true);
std::wstring processPath(u32 pid);
i64 processStart(HANDLE h);
struct Region { u64 base = 0, alloc = 0, size = 0; u32 protect = 0, type = 0; bool exec() const { return protect & 0xF0; } bool writable() const { return protect & 0xCC; } bool readable() const { return !(protect & (PAGE_GUARD | PAGE_NOACCESS)) && protect; } u64 end() const { return base + size; } };
struct Image { u64 base = 0, size = 0; std::wstring path; };
struct MemoryMap {
    std::vector<Region> regions; std::vector<Image> images;
    static MemoryMap capture(HANDLE h, std::map<u64, std::wstring>& pathCache);
    const Image* image(u64 a) const; const Region* region(u64 a) const;
};
std::wstring mappedPath(HANDLE h, u64 address);
size_t readMem(HANDLE h, u64 at, void* out, size_t n);              // bytes read; unreadable pages stop the read
struct ThreadInfo { u32 tid = 0; u64 start = 0; };
std::vector<ThreadInfo> threads(u32 pid);
struct ForeignHandle { u32 pid = 0; u64 value = 0; u32 access = 0; std::wstring path; };
/// Every handle to the process held by another process. `complete` is false when some holders could not be inspected.
std::vector<ForeignHandle> foreignHandles(HANDLE game, u32 mask, bool& complete);
bool closeForeign(const ForeignHandle& h);
bool lockProcess(HANDLE h, u32 deny);
constexpr u32 kInjectRights = PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_CREATE_PROCESS | PROCESS_SET_QUOTA | PROCESS_SET_INFORMATION | PROCESS_SUSPEND_RESUME | WRITE_DAC | WRITE_OWNER;
bool processRunning(const wchar_t* name); bool hardenSelf();                              // hardenSelf: keeps other programs from putting code into this one
}
