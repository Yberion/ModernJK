// How SDL 3's sleeps behave on this machine: SDL_DelayNS (the high-resolution waitable timer) for short durations, and
// SDL_DelayPrecise for the waits of the main loop: the time each took against the asked one, and the thread's CPU time
// during it (GetThreadTimes, user and kernel).
#include <SDL3/SDL.h>
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <vector>

// the thread's CPU in ms: its cycles (QueryThreadCycleTime, exact where GetThreadTimes counts whole clock ticks of
// 15.6 ms) over the cycles of a millisecond spun
static double cyclesPerMs = 0;
static double ThreadCycles()
{
    ULONG64 cycles = 0;
    QueryThreadCycleTime(GetCurrentThread(), &cycles);
    return static_cast<double>(cycles);
}
static double ThreadCpuMs()
{
    if (cyclesPerMs == 0) {
        const double c0 = ThreadCycles();
        const Uint64 t0 = SDL_GetTicksNS();
        while (SDL_GetTicksNS() - t0 < 200'000'000) {
        }
        cyclesPerMs = (ThreadCycles() - c0) / 200.0;
    }
    return ThreadCycles() / cyclesPerMs;
}

static void Report(const char* what, double askedMs, std::vector<double>& took, double cpuMs)
{
    std::sort(took.begin(), took.end());
    double sum = 0;
    for (double t : took)
        sum += t;
    std::printf("%-22s asked %6.3f ms: took mean %6.3f p50 %6.3f p99 %6.3f max %6.3f ms; CPU %5.1f %% of the time\n", what, askedMs, sum / took.size(),
                took[took.size() / 2], took[took.size() * 99 / 100], took.back(), 100.0 * cpuMs / sum);
}

// a wait that keeps the system sleep's lateness from one wait to the next: it sleeps until the deadline less that
// lateness, then spins; the lateness is the largest of the last 64 sleeps
static Uint64 lateness = 1'000'000;
static Uint64 lates[64];
static int lateNext = 0;
static void KeptWait(Uint64 deadline)
{
    for (;;) {
        const Uint64 now = SDL_GetTicksNS();
        if (now >= deadline) {
            return;
        }
        const Uint64 left = deadline - now;
        if (left <= lateness) {
            while (SDL_GetTicksNS() < deadline) {
                SDL_CPUPauseInstruction();
            }
            return;
        }
        const Uint64 asked = left - lateness;
        SDL_DelayNS(asked);
        lates[lateNext++ % 64] = SDL_GetTicksNS() - now - asked;
        lateness = *std::max_element(lates, lates + std::min(lateNext, 64));
    }
}

int main()
{
    SDL_Init(0);
    for (double ms : {0.05, 0.1, 0.25, 0.5, 1.0}) {
        std::vector<double> took;
        const double c0 = ThreadCpuMs();
        for (int i = 0; i < 300; i++) {
            const Uint64 t0 = SDL_GetTicksNS();
            SDL_DelayNS(static_cast<Uint64>(ms * 1e6));
            took.push_back((SDL_GetTicksNS() - t0) / 1e6);
        }
        Report("SDL_DelayNS", ms, took, ThreadCpuMs() - c0);
    }
    for (double ms : {1.5, 2.0, 3.0, 5.0, 7.0}) {
        std::vector<double> took;
        const double c0 = ThreadCpuMs();
        for (int i = 0; i < 300; i++) {
            const Uint64 t0 = SDL_GetTicksNS();
            SDL_DelayPrecise(static_cast<Uint64>(ms * 1e6));
            took.push_back((SDL_GetTicksNS() - t0) / 1e6);
        }
        Report("SDL_DelayPrecise", ms, took, ThreadCpuMs() - c0);
    }
    for (double ms : {1.5, 2.0, 3.0, 5.0, 7.0}) {
        std::vector<double> took;
        const double c0 = ThreadCpuMs();
        for (int i = 0; i < 300; i++) {
            const Uint64 t0 = SDL_GetTicksNS();
            KeptWait(t0 + static_cast<Uint64>(ms * 1e6));
            took.push_back((SDL_GetTicksNS() - t0) / 1e6);
        }
        Report("lateness kept", ms, took, ThreadCpuMs() - c0);
    }
    std::printf("lateness kept at the end: %.3f ms\n", lateness / 1e6);
    SDL_Quit();
    return 0;
}
