// The program's allocations by the code that asks for them (plan step 38, part 5): operator new, malloc, calloc and
// realloc of each module (the executable, each DLL), by the calls that led to them. Linked into every module of a build
// of its own, without a change of the sources (alloc_sites.sh builds it and plays the games). Two uses:
//
// - ALLOC_SITES=<folder>: how often each place allocates. Each module writes, when it is unloaded, <folder>/<module>.txt:
//   a line per stack, "<calls> <bytes> <offsets in the module>". The allocations are counted from ALLOC_SITES_FROM
//   milliseconds after the program's start, so that a level's load is left out, for ALLOC_SITES_FOR milliseconds.
// - ALLOC_LIVE=<folder>: what is never given back. Every block in use is kept in a table all the modules share, with the
//   step of the session it was asked for in; the game goes to the next step by writing <folder>/step<n>.txt (its command
//   condump). At <folder>/end.txt the blocks still in use are written to <folder>/live.txt: a line per block, "<step>
//   <bytes> <module>:<offset>...", the modules' names first. What each step leaves behind is lost.
//
// alloc_sites.py names the addresses and prints the report. Windows, clang (llvm-mingw): the linker's --wrap gives the
// calls of malloc, calloc, realloc and free.

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

extern "C" {
extern IMAGE_DOS_HEADER __ImageBase; // the module this file is linked into
void* __real_malloc(size_t size);
void* __real_calloc(size_t count, size_t size);
void* __real_realloc(void* block, size_t size);
void __real_free(void* block);
}

namespace {

constexpr USHORT DEPTH = 14; // the calls kept

uintptr_t ModuleBase()
{
    return reinterpret_cast<uintptr_t>(&__ImageBase);
}

uint32_t ModuleSize()
{
    return reinterpret_cast<const IMAGE_NT_HEADERS*>(ModuleBase() + static_cast<uintptr_t>(__ImageBase.e_lfanew))->OptionalHeader.SizeOfImage;
}

void ModuleName(char (&name)[64])
{
    char path[MAX_PATH] = "\\?";
    GetModuleFileNameA(reinterpret_cast<HMODULE>(&__ImageBase), path, sizeof(path));
    snprintf(name, sizeof(name), "%s", strrchr(path, '\\') + 1);
}

// ---- how often each place allocates

struct Site {
    std::atomic<uint64_t> key; // the stack's hash
    void* stack[DEPTH];
    std::atomic<uint64_t> calls;
    std::atomic<uint64_t> bytes;
};

constexpr size_t SITES = 1 << 14;
Site sites[SITES];

uint64_t Milliseconds(const char* name, uint64_t otherwise)
{
    char text[32];
    const DWORD length = GetEnvironmentVariableA(name, text, sizeof(text));
    return length > 0 && length < sizeof(text) ? strtoull(text, nullptr, 10) : otherwise;
}

// the program's start in GetTickCount64's milliseconds, the same for every module
uint64_t ProgramStart()
{
    FILETIME created, other, now;
    GetProcessTimes(GetCurrentProcess(), &created, &other, &other, &other);
    GetSystemTimeAsFileTime(&now);
    const auto ticks = [](const FILETIME& time) { return (uint64_t{time.dwHighDateTime} << 32) | time.dwLowDateTime; };
    return GetTickCount64() - (ticks(now) - ticks(created)) / 10000;
}

void Count(void* const (&stack)[DEPTH], size_t bytes)
{
    static const uint64_t from = ProgramStart() + Milliseconds("ALLOC_SITES_FROM", 0);
    static const uint64_t length = Milliseconds("ALLOC_SITES_FOR", UINT64_MAX);
    const uint64_t now = GetTickCount64();
    if (now < from || now - from >= length) {
        return;
    }
    uint64_t key = 1;
    for (void* const caller : stack) {
        key = (key ^ reinterpret_cast<uintptr_t>(caller)) * 0x9E3779B97F4A7C15u;
        key ^= key >> 32;
    }
    for (size_t i = key % SITES, tries = 0; tries < SITES; i = (i + 1) % SITES, tries++) {
        uint64_t held = sites[i].key.load(std::memory_order_relaxed);
        if (held == 0 && sites[i].key.compare_exchange_strong(held, key)) {
            memcpy(sites[i].stack, stack, sizeof(stack));
            held = key;
        }
        if (held == key) {
            sites[i].calls.fetch_add(1, std::memory_order_relaxed);
            sites[i].bytes.fetch_add(bytes, std::memory_order_relaxed);
            return;
        }
    }
}

// ---- what is never given back

struct Block {
    uintptr_t address; // 0: free; 1: given back, its place passed over
    uint64_t bytes;
    uint32_t step;
    uint32_t stack[DEPTH]; // the module's number and the offset in it: 5 and 27 bits; 0: none
};

struct Module {
    char name[64];
    uintptr_t base; // where it is loaded now
    uint32_t size;
};

constexpr size_t BLOCKS = 1 << 22;
constexpr size_t MODULES = 32;

struct Shared {
    volatile LONG lock;
    volatile uint32_t step;
    uint32_t numModules;
    Module modules[MODULES];
    Block blocks[BLOCKS];
};

Shared* shared; // null unless ALLOC_LIVE is set

class Lock {
public:
    Lock()
    {
        while (InterlockedCompareExchange(&shared->lock, 1, 0) != 0) {
            YieldProcessor();
        }
    }
    ~Lock() { InterlockedExchange(&shared->lock, 0); }
};

size_t PlaceOf(uintptr_t address)
{
    return (address >> 4) * 0x9E3779B97F4A7C15u >> 42;
}

void Forget(void* block)
{
    if (shared == nullptr || block == nullptr) {
        return;
    }
    Lock lock;
    for (size_t i = PlaceOf(reinterpret_cast<uintptr_t>(block)); shared->blocks[i].address != 0; i = (i + 1) % BLOCKS) {
        if (shared->blocks[i].address == reinterpret_cast<uintptr_t>(block)) {
            shared->blocks[i].address = 1;
            return;
        }
    }
}

void Keep(void* block, size_t bytes, void* const (&stack)[DEPTH])
{
    Forget(block); // given back by a library's call this file does not see: its address is given again
    Lock lock;
    size_t i = PlaceOf(reinterpret_cast<uintptr_t>(block));
    while (shared->blocks[i].address > 1) {
        i = (i + 1) % BLOCKS;
    }
    Block& kept = shared->blocks[i];
    kept = {.address = reinterpret_cast<uintptr_t>(block), .bytes = bytes, .step = shared->step, .stack = {}};
    size_t frames = 0;
    for (void* const caller : stack) {
        for (uint32_t m = 0; m < shared->numModules; m++) {
            const uintptr_t offset = reinterpret_cast<uintptr_t>(caller) - shared->modules[m].base;
            if (offset < shared->modules[m].size) {
                kept.stack[frames++] = (m << 27) | static_cast<uint32_t>(offset);
                break;
            }
        }
    }
}

void WriteLive(const char* folder)
{
    char path[2 * MAX_PATH];
    snprintf(path, sizeof(path), "%s/live.txt", folder);
    FILE* const file = fopen(path, "w");
    if (file == nullptr) {
        return;
    }
    Lock lock;
    for (uint32_t m = 0; m < shared->numModules; m++) {
        fprintf(file, "module %s\n", shared->modules[m].name);
    }
    for (const Block& block : shared->blocks) {
        if (block.address > 1) {
            fprintf(file, "%u %llu", block.step, static_cast<unsigned long long>(block.bytes));
            for (const uint32_t frame : block.stack) {
                if (frame != 0) {
                    fprintf(file, " %u:%x", frame >> 27, frame & ((1U << 27) - 1));
                }
            }
            fputc('\n', file);
        }
    }
    fclose(file);
}

// the executable's thread: the session's steps, then the report
DWORD WINAPI WatchSteps(void* /*unused*/)
{
    char folder[MAX_PATH], path[2 * MAX_PATH];
    GetEnvironmentVariableA("ALLOC_LIVE", folder, sizeof(folder));
    for (;;) {
        snprintf(path, sizeof(path), "%s/step%u.txt", folder, shared->step + 1);
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            shared->step = shared->step + 1;
        }
        snprintf(path, sizeof(path), "%s/end.txt", folder);
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            WriteLive(folder);
            return 0;
        }
        Sleep(20);
    }
}

// ---- each module's start and end

struct Start {
    Start()
    {
        if (GetEnvironmentVariableA("ALLOC_LIVE", nullptr, 0) == 0) {
            return;
        }
        char name[64];
        snprintf(name, sizeof(name), "alloc_live_%lu", GetCurrentProcessId());
        const HANDLE mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
        shared = static_cast<Shared*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
        ModuleName(name);
        {
            Lock lock;
            uint32_t m = 0;
            while (m < shared->numModules && strcmp(shared->modules[m].name, name) != 0) {
                m++;
            }
            snprintf(shared->modules[m].name, sizeof(shared->modules[m].name), "%s", name);
            shared->modules[m].base = ModuleBase();
            shared->modules[m].size = ModuleSize();
            if (m == shared->numModules) {
                shared->numModules++;
            }
        }
        if (GetModuleHandleA(nullptr) == reinterpret_cast<HMODULE>(&__ImageBase)) {
            CloseHandle(CreateThread(nullptr, 0, WatchSteps, nullptr, 0, nullptr));
        }
    }

    ~Start()
    {
        char folder[MAX_PATH], module[64], path[2 * MAX_PATH];
        if (GetEnvironmentVariableA("ALLOC_SITES", folder, sizeof(folder)) == 0) {
            return;
        }
        ModuleName(module);
        snprintf(path, sizeof(path), "%s/%s.txt", folder, module);
        if (FILE* const file = fopen(path, "a")) {
            for (const Site& site : sites) {
                if (site.calls != 0) {
                    fprintf(file, "%llu %llu", static_cast<unsigned long long>(site.calls), static_cast<unsigned long long>(site.bytes));
                    for (void* const caller : site.stack) {
                        const uintptr_t offset = reinterpret_cast<uintptr_t>(caller) - ModuleBase();
                        if (offset < ModuleSize()) { // another module's callers are left out
                            fprintf(file, " %llx", static_cast<unsigned long long>(offset));
                        }
                    }
                    fputc('\n', file);
                }
            }
            fclose(file);
        }
    }
} start;

// a block given by the allocation function above this one, which keeps its own frame: the stack starts at its caller
__attribute__((noinline, not_tail_called)) void* Given(void* block, size_t bytes)
{
    static const bool counting = GetEnvironmentVariableA("ALLOC_SITES", nullptr, 0) != 0;
    if (block != nullptr && (counting || shared != nullptr)) {
        void* stack[DEPTH] = {};
        RtlCaptureStackBackTrace(2, DEPTH, stack, nullptr);
        if (counting) {
            Count(stack, bytes);
        }
        if (shared != nullptr) {
            Keep(block, bytes, stack);
        }
    }
    return block;
}

void* OrStop(void* block)
{
    if (block == nullptr) {
        std::abort();
    }
    return block;
}

} // namespace

extern "C" {
__attribute__((noinline)) void* __wrap_malloc(size_t size)
{
    void* const block = Given(__real_malloc(size), size);
    return block;
}
__attribute__((noinline)) void* __wrap_calloc(size_t count, size_t size)
{
    void* const block = Given(__real_calloc(count, size), count * size);
    return block;
}
__attribute__((noinline)) void* __wrap_realloc(void* old, size_t size)
{
    Forget(old);
    void* const block = Given(__real_realloc(old, size), size);
    return block;
}
__attribute__((noinline)) void __wrap_free(void* block)
{
    Forget(block);
    __real_free(block);
}
}

__attribute__((noinline)) void* operator new(size_t size)
{
    void* const block = Given(OrStop(__real_malloc(size > 0 ? size : 1)), size);
    return block;
}
__attribute__((noinline)) void* operator new[](size_t size)
{
    void* const block = Given(OrStop(__real_malloc(size > 0 ? size : 1)), size);
    return block;
}
__attribute__((noinline)) void* operator new(size_t size, const std::nothrow_t&) noexcept
{
    void* const block = Given(__real_malloc(size > 0 ? size : 1), size);
    return block;
}
__attribute__((noinline)) void* operator new[](size_t size, const std::nothrow_t&) noexcept
{
    void* const block = Given(__real_malloc(size > 0 ? size : 1), size);
    return block;
}
void operator delete(void* block) noexcept
{
    __wrap_free(block);
}
void operator delete[](void* block) noexcept
{
    __wrap_free(block);
}
void operator delete(void* block, size_t) noexcept
{
    __wrap_free(block);
}
void operator delete[](void* block, size_t) noexcept
{
    __wrap_free(block);
}
void operator delete(void* block, const std::nothrow_t&) noexcept
{
    __wrap_free(block);
}
void operator delete[](void* block, const std::nothrow_t&) noexcept
{
    __wrap_free(block);
}
