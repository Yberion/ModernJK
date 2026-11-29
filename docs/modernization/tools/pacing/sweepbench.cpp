// How late Windows' waitable timer of high resolution wakes, by the sleep's length and the system's timer period.
// 1. one sleep of each length, 200 times: the lateness (median, 99th percentile, latest), under each period:
//    whatever the system has, timeBeginPeriod(1), NtSetTimerResolution(0.5 ms).
// 2. a wait of 9 ms cut in sleeps of at most a share of the period (95 %), the last one short of the target by a
//    margin: how late the last sleep wakes, how many sleeps it took.
// build: clang++ -O2 -std=c++23 sweepbench.cpp -lwinmm -lntdll -static -o sweepbench.exe
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

#include <immintrin.h>

extern "C" long __stdcall NtQueryTimerResolution(unsigned long* coarsest, unsigned long* finest, unsigned long* current);
extern "C" long __stdcall NtSetTimerResolution(unsigned long desired, unsigned char set, unsigned long* current);

namespace {

std::int64_t frequency = 0;

std::int64_t Now()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart / frequency * 1'000'000'000 + now.QuadPart % frequency * 1'000'000'000 / frequency;
}

void SleepNs(std::int64_t duration)
{
    static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002, TIMER_ALL_ACCESS);
    LARGE_INTEGER due;
    due.QuadPart = -(duration / 100);
    SetWaitableTimerEx(timer, &due, 0, nullptr, nullptr, nullptr, 0);
    WaitForSingleObject(timer, INFINITE);
}

void SpinFor(std::int64_t duration)
{
    const std::int64_t until = Now() + duration;
    while (Now() < until) {
        _mm_pause();
    }
}

std::int64_t Period()
{
    unsigned long coarsest = 0, finest = 0, current = 0;
    NtQueryTimerResolution(&coarsest, &finest, &current);
    return static_cast<std::int64_t>(current) * 100;
}

void Stats(std::vector<std::int64_t>& late, const char* label)
{
    std::ranges::sort(late);
    std::printf("%s median %4lld us, 99th %4lld, latest %5lld\n", label, static_cast<long long>(late[late.size() / 2] / 1000),
        static_cast<long long>(late[late.size() * 99 / 100] / 1000), static_cast<long long>(late.back() / 1000));
}

void Sweep(const char* name)
{
    std::printf("== %s; the system's period reads %.3f ms\n", name, static_cast<double>(Period()) / 1e6);
    for (const std::int64_t length : {200'000, 450'000, 700'000, 950'000, 1'200'000, 1'700'000, 2'500'000, 4'500'000, 9'000'000}) {
        std::vector<std::int64_t> late;
        for (int repeat = 0; repeat < 200; ++repeat) {
            SpinFor(137'000 + repeat * 3'100); // off any grid of the sleeps themselves
            const std::int64_t start = Now();
            SleepNs(length);
            late.push_back(Now() - start - length);
        }
        char label[64];
        std::snprintf(label, sizeof label, "  one sleep of %4lld us:", static_cast<long long>(length / 1000));
        Stats(late, label);
    }
    // a wait of 9 ms in sleeps of at most 95 % of the period, the last one ending margin before the target
    for (const std::int64_t margin : {100'000, 50'000}) {
        std::vector<std::int64_t> late;
        std::int64_t sleeps = 0, spin = 0;
        for (int repeat = 0; repeat < 200; ++repeat) {
            SpinFor(137'000 + repeat * 3'100);
            const std::int64_t target = Now() + 9'000'000;
            const std::int64_t most = Period() * 95 / 100;
            std::int64_t woke = Now();
            for (;;) {
                const std::int64_t left = target - margin - woke;
                if (left <= 0) {
                    break;
                }
                SleepNs(std::min(left, most));
                woke = Now();
                ++sleeps;
            }
            late.push_back(woke - (target - margin));
            spin += std::max<std::int64_t>(target - woke, 0);
            SpinFor(std::max<std::int64_t>(target - Now(), 0));
        }
        char label[96];
        std::snprintf(label, sizeof label, "  9 ms cut, %3lld us of margin, %4.1f sleeps, spin %3lld us; the last sleep:", static_cast<long long>(margin / 1000),
            static_cast<double>(sleeps) / 200, static_cast<long long>(spin / 200 / 1000));
        Stats(late, label);
    }
}

} // namespace

int main()
{
    LARGE_INTEGER value;
    QueryPerformanceFrequency(&value);
    frequency = value.QuadPart;

    Sweep("nothing asked by this process");
    timeBeginPeriod(1);
    SpinFor(50'000'000);
    Sweep("timeBeginPeriod(1)");
    timeEndPeriod(1);
    unsigned long current = 0;
    NtSetTimerResolution(5000, 1, &current);
    SpinFor(50'000'000);
    Sweep("NtSetTimerResolution(0.5 ms)");
    NtSetTimerResolution(5000, 0, &current);
    return 0;
}
