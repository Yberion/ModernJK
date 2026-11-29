// Temporary, never committed in the engine: what each rule for the wait's margin would cost on a machine. Every sleep
// of Sys_WaitUntil gives how late the system woke; each rule, fed the same sleeps, gives the margin it would have
// kept, hence the spin it would have cost (margin less lateness) and how late the wake would have been (lateness less
// margin). Written every 10 s to the file TMPWHATIF names (tmpwhatif.log otherwise), the totals since the 15th second.
// To use (README): copied beside sys_main.cpp as tmp_whatif.h, included there, and called after each sleep's Record:
//     tmpwhatif::Sleep(sleep, woke - now, woke); // TMPDBG
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace tmpwhatif {

constexpr std::int64_t kCap = 1'000'000;

// the largest of the last 64 sleeps
struct Max64 {
    std::array<std::int64_t, 64> recent;
    std::size_t next = 0;
    Max64() { recent.fill(kCap); }
    std::int64_t Margin(std::int64_t /*now*/) const { return *std::ranges::max_element(recent); }
    void Record(std::int64_t sample, std::int64_t /*now*/)
    {
        recent[next] = sample;
        next = (next + 1) % recent.size();
    }
};

// the largest of the current span and of the one before
struct MaxSpan {
    std::int64_t length, previous = kCap, current = kCap, span = 0;
    explicit MaxSpan(std::int64_t l) : length(l) {}
    std::int64_t Margin(std::int64_t /*now*/) const { return std::max(previous, current); }
    void Record(std::int64_t sample, std::int64_t now)
    {
        if (now / length != span) {
            previous = current;
            current = 0;
            span = now / length;
        }
        current = std::max(current, sample);
    }
};

// the margin that covers all the sleeps of the current span and of the one before but the latest perMille of them
struct QuantileSpan {
    static constexpr std::int64_t kBucket = 10'000; // 10 us
    std::int64_t length, perMille, span = 0;
    bool known = false, rotated = false;
    std::array<std::uint32_t, 101> previous{}, current{};
    QuantileSpan(std::int64_t l, std::int64_t p) : length(l), perMille(p) {}
    std::int64_t Margin(std::int64_t /*now*/) const
    {
        if (!known) {
            return kCap;
        }
        std::uint64_t total = 0;
        for (std::size_t b = 0; b < current.size(); ++b) {
            total += previous[b] + current[b];
        }
        std::uint64_t left = total * static_cast<std::uint64_t>(perMille) / 1000; // the sleeps it may leave late
        for (std::size_t b = current.size(); b-- > 0;) {
            const std::uint64_t here = previous[b] + current[b];
            if (here > left) {
                return std::min<std::int64_t>(static_cast<std::int64_t>(b + 1) * kBucket, kCap);
            }
            left -= here;
        }
        return 0;
    }
    void Record(std::int64_t sample, std::int64_t now)
    {
        if (now / length != span) {
            known = rotated; // the span where the sleeps began is not known whole: a millisecond until the next one ends
            rotated = true;
            previous = current;
            current.fill(0);
            span = now / length;
        }
        ++current[static_cast<std::size_t>(std::min<std::int64_t>(sample / kBucket, 100))];
    }
};

// the largest of the current span and of the one before, each less its `drop` latest sleeps: what happened that
// rarely in a span is taken as the scheduler's
struct DropSpan {
    std::int64_t length, span = 0;
    std::size_t drop;
    std::array<std::int64_t, 5> previous, current; // each span's five latest, the latest first
    DropSpan(std::int64_t l, std::size_t d) : length(l), drop(d)
    {
        previous.fill(kCap);
        current.fill(kCap);
    }
    std::int64_t Margin(std::int64_t /*now*/) const { return std::max(previous[drop], current[drop]); }
    void Record(std::int64_t sample, std::int64_t now)
    {
        if (now / length != span) {
            previous = current;
            current.fill(0);
            span = now / length;
        }
        for (std::int64_t& kept : current) {
            if (sample > kept) {
                std::swap(sample, kept);
            }
        }
    }
};

struct None {
    std::int64_t Margin(std::int64_t /*now*/) const { return 0; }
    void Record(std::int64_t /*sample*/, std::int64_t /*now*/) {}
};

struct Tally {
    std::int64_t spin = 0, late = 0, latest = 0, over100 = 0, over300 = 0;
};

template <typename Rule>
void Feed(Rule& rule, Tally& tally, std::int64_t raw, std::int64_t now, bool counted)
{
    const std::int64_t margin = rule.Margin(now);
    if (counted) {
        tally.spin += std::max<std::int64_t>(margin - raw, 0);
        const std::int64_t late = std::max<std::int64_t>(raw - margin, 0);
        tally.late += late;
        tally.latest = std::max(tally.latest, late);
        tally.over100 += late > 100'000 ? 1 : 0;
        tally.over300 += late > 300'000 ? 1 : 0;
    }
    rule.Record(std::clamp<std::int64_t>(raw, 0, kCap), now);
}

// one sleep: asked nanoseconds, lasted lasted, ended at now on the program's clock
inline void Sleep(std::int64_t asked, std::int64_t lasted, std::int64_t now)
{
    static Max64 max64;
    static MaxSpan max5{5'000'000'000}, max1{1'000'000'000};
    static QuantileSpan q99{5'000'000'000, 10};
    static DropSpan drop1{5'000'000'000, 1}, drop2{5'000'000'000, 2}, drop4{5'000'000'000, 4};
    static None none;
    static std::array<Tally, 8> tallies;
    static constexpr std::array<const char*, 8> names = {"max of 64 sleeps", "max of 5-10 s", "max of 1-2 s", "all but 1 % of 5-10 s", "5-10 s less 1 a span", "5-10 s less 2 a span", "5-10 s less 4 a span", "no margin"};
    static constexpr std::array<std::int64_t, 9> bounds = {25'000, 50'000, 100'000, 200'000, 400'000, 600'000, 800'000, 1'000'000, INT64_MAX};
    static std::array<std::int64_t, 9> histogram{};
    static std::int64_t sleeps = 0, first = 0, written = 0;
    constexpr std::int64_t kStart = 15'000'000'000;

    const std::int64_t raw = std::max<std::int64_t>(lasted - asked, 0);
    const bool counted = now >= kStart;
    Feed(max64, tallies[0], raw, now, counted);
    Feed(max5, tallies[1], raw, now, counted);
    Feed(max1, tallies[2], raw, now, counted);
    Feed(q99, tallies[3], raw, now, counted);
    Feed(drop1, tallies[4], raw, now, counted);
    Feed(drop2, tallies[5], raw, now, counted);
    Feed(drop4, tallies[6], raw, now, counted);
    Feed(none, tallies[7], raw, now, counted);
    if (!counted) {
        return;
    }
    if (first == 0) {
        first = written = now;
    }
    ++sleeps;
    ++histogram[static_cast<std::size_t>(std::ranges::find_if(bounds, [raw](std::int64_t bound) { return raw < bound; }) - bounds.begin())];
    if (now - written < 10'000'000'000) {
        return;
    }
    written = now;
    const char* path = std::getenv("TMPWHATIF");
    std::FILE* file = std::fopen(path != nullptr ? path : "tmpwhatif.log", "a");
    if (file == nullptr) {
        return;
    }
    const double seconds = static_cast<double>(now - first) / 1e9;
    std::fprintf(file, "TMPDBG whatif after %.0f s: %lld sleeps (%.1f a second); the system's lateness, sleeps under 25 50 100 200 400 600 800 1000 us and over:", seconds,
        static_cast<long long>(sleeps), static_cast<double>(sleeps) / seconds);
    for (const std::int64_t count : histogram) {
        std::fprintf(file, " %lld", static_cast<long long>(count));
    }
    std::fprintf(file, "\n");
    for (std::size_t rule = 0; rule < tallies.size(); ++rule) {
        const Tally& t = tallies[rule];
        std::fprintf(file, "TMPDBG   %-24s spin %5.2f %% of a core (%4.0f us a sleep); wakes late: mean %6.1f us, over 100 us %5lld, over 300 us %5lld, latest %5lld us\n",
            names[rule], 100.0 * static_cast<double>(t.spin) / static_cast<double>(now - first), static_cast<double>(t.spin) / static_cast<double>(sleeps) / 1e3,
            static_cast<double>(t.late) / static_cast<double>(sleeps) / 1e3, static_cast<long long>(t.over100), static_cast<long long>(t.over300),
            static_cast<long long>(t.latest / 1000));
    }
    std::fclose(file);
}

} // namespace tmpwhatif
