// Times the engines' memory library (src/shared/memory) on the engines' own requests, beside the C library's functions
// and, when it is given, the arena and the pool of soal_core (a port of Skies of Arcadia Legends): the least of many
// rounds, in microseconds (docs/modernization/progress/step-38-memory.md, section 7.3).
//
// From the repository's root, with clang (llvm-mingw's or Linux's); a few seconds:
//     clang++ -std=c++23 -O2 -DNDEBUG -static -Isrc docs/modernization/tools/memory/library_bench.cpp
//         src/shared/memory/memory.cpp -o build/library_bench
// and with soal_core: -DSOAL_CORE -I<port>/src/core/include <port>/src/core/src/arena.cpp

#include <shared/memory/memory.h>

#ifdef SOAL_CORE
#include <soal/core/arena.hpp>
#endif

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {

using memory::Arena;
using memory::Fill;
using memory::Tag;

template <typename Round> double Least(int rounds, Round&& round)
{
    double least = 1e30;
    for (int i = 0; i < rounds; ++i) {
        const auto start = std::chrono::steady_clock::now();
        round();
        least = std::min(least, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
    }
    return least;
}

// a level's requests: as many and as many bytes as a multiplayer client's (section 4.2), four of them large
std::vector<std::size_t> LevelSizes(std::mt19937& random)
{
    std::vector<std::size_t> sizes(7642);
    for (std::size_t& size : sizes) {
        size = 40 + random() % 1200;
    }
    sizes[10] = 2'300'000;
    sizes[500] = 1'500'000;
    sizes[900] = 1'200'000;
    sizes[3000] = 700'000;
    return sizes;
}

} // namespace

int main()
{
    std::mt19937 random(7);
    memory::System system;

    const std::vector<std::size_t> level = LevelSizes(random);
    std::vector<void*> blocks(level.size());
    std::printf("a level's %zu requests, zeroed then written, and their end:\n", level.size());
    std::printf("  a block each of the C library, 36 bytes around it: %.0f us\n", Least(150, [&] {
                    for (std::size_t i = 0; i < level.size(); ++i) {
                        blocks[i] = std::calloc(level[i] + 36, 1);
                        std::memset(blocks[i], 1, level[i]);
                    }
                    for (void* block : blocks) {
                        std::free(block);
                    }
                }));
    std::printf("  an arena: %.0f us\n", Least(150, [&] {
                    for (const std::size_t size : level) {
                        std::memset(system.Allocate(Arena::LEVEL, size, Tag::WORLD, Fill::ZERO), 1, size);
                    }
                    system.Reset(Arena::LEVEL);
                }));

    // the single player game's blocks: strings, a few records
    std::vector<std::size_t> game(5400);
    for (std::size_t& size : game) {
        size = 8 + random() % 80;
    }
    std::printf("the game's %zu blocks, half of them freed alone, then all:\n", game.size());
    std::printf("  a tag freed together: %.0f us\n", Least(300, [&] {
                    for (std::size_t i = 0; i < game.size(); ++i) {
                        blocks[i] = system.Allocate(game[i], Tag::G_ALLOC);
                    }
                    for (std::size_t i = 0; i < game.size(); i += 2) {
                        static_cast<void>(system.Free(blocks[i]));
                    }
                    system.FreeTag(Tag::G_ALLOC);
                }));

    constexpr std::size_t RECORDS = 300;
    constexpr std::size_t RECORD = 136;
    std::printf("a frame's %zu records of %zu bytes:\n", RECORDS, RECORD);
    std::printf("  new and delete: %.2f us\n", Least(3000, [&] {
                    for (std::size_t i = 0; i < RECORDS; ++i) {
                        blocks[i] = ::operator new(RECORD);
                        std::memset(blocks[i], 1, 16);
                    }
                    for (std::size_t i = 0; i < RECORDS; ++i) {
                        ::operator delete(blocks[i]);
                    }
                }));
    std::printf("  an arena, then emptied: %.2f us\n", Least(3000, [&] {
                    for (std::size_t i = 0; i < RECORDS; ++i) {
                        std::memset(system.Allocate(Arena::RENDERING, RECORD, Tag::RENDER_BUFFERS), 1, 16);
                    }
                    system.Reset(Arena::RENDERING);
                }));

#ifdef SOAL_CORE
    soal::core::Arena whole{memory::ARENA_BLOCK};
    std::printf("soal_core: the level %.0f us", Least(150, [&] {
                    for (const std::size_t size : level) {
                        void* const bytes = whole.take(size, 16);
                        std::memset(bytes, 0, size);
                        std::memset(bytes, 1, size);
                    }
                    whole.reset();
                }));
    soal::core::Arena behind{std::size_t{256} * 1024};
    soal::core::Pool pool{behind};
    std::printf(", the game's blocks %.0f us", Least(300, [&] {
                    for (std::size_t i = 0; i < game.size(); ++i) {
                        blocks[i] = pool.allocate(game[i], 16);
                    }
                    for (std::size_t i = 0; i < game.size(); i += 2) {
                        pool.deallocate(blocks[i], game[i], 16);
                    }
                    pool.reset();
                    behind.reset();
                }));
    soal::core::Arena each{std::size_t{64} * 1024};
    std::printf(", the frame %.2f us\n", Least(3000, [&] {
                    for (std::size_t i = 0; i < RECORDS; ++i) {
                        std::memset(each.take(RECORD, 16), 1, 16);
                    }
                    each.reset();
                }));
#endif
    return 0;
}
