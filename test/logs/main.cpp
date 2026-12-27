/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// The tests of src/shared/logs: the texts in their order and in their files, the colour codes taken out of the console's
// log alone, the texts given before the opening, the file of the run before kept, the end of a file kept, more than the
// buffer holds, four threads at once, and what a crash leaves: this program run again, which writes 20 lines and crashes
// in the way its argument names.

#include <check.h>

#include <shared/logs/logs.h>

#include <fmt/base.h>
#include <fmt/format.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

using logs::Log;
using logs::Start;

std::string Read(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

void CheckTexts(const std::string& folder)
{
    const std::string console = folder + "/console.log";
    const std::string games = folder + "/games.log";
    logs::Write(Log::CONSOLE, "before the opening\n");
    logs::Flush(); // keeps it
    CHECK(logs::Open(Log::CONSOLE, console.c_str(), Start::NEW_FILE));
    CHECK(logs::Open(Log::GAMES, games.c_str(), Start::APPEND));
    CHECK(!logs::Open(Log::SECURITY, (folder + "/missing/security.log").c_str(), Start::APPEND));

    logs::Write(Log::CONSOLE, "^1ERR");
    logs::Write(Log::GAMES, "0:00 ^1Kyle^7 joined\n");
    logs::Write(Log::SECURITY, "nowhere\n");
    logs::Write(Log::CONSOLE, "OR: ^^2 2^ ^x ^");
    logs::Write(Log::CONSOLE, "7\n");
    logs::Flush();
    CHECK_EQUAL(Read(console), "before the opening\nERROR: ^ 2^ ^x \n");
    CHECK_EQUAL(Read(games), "0:00 ^1Kyle^7 joined\n");

    // without a call: the writing thread
    logs::Write(Log::GAMES, "0:01 Exit\n");
    for (int i = 0; i < 500 && Read(games).size() < 31; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    CHECK_EQUAL(Read(games), "0:00 ^1Kyle^7 joined\n0:01 Exit\n");

    logs::Close(Log::GAMES);
    logs::Close(Log::CONSOLE);
    CHECK(logs::Open(Log::GAMES, games.c_str(), Start::APPEND));
    logs::Write(Log::GAMES, "0:00 the next map\n");
    logs::Close(Log::GAMES);
    CHECK_EQUAL(Read(games), "0:00 ^1Kyle^7 joined\n0:01 Exit\n0:00 the next map\n");

    for (const std::string_view run : {"second", "third"}) {
        CHECK(logs::Open(Log::CONSOLE, console.c_str(), Start::NEW_FILE));
        logs::Write(Log::CONSOLE, run);
        logs::Close(Log::CONSOLE);
    }
    CHECK_EQUAL(Read(console), "third");
    CHECK_EQUAL(Read(folder + "/console.previous.log"), "second");

#ifdef _WIN32
    // open in another program, which Windows does not let rename: the run before is kept, and the file goes on
    std::FILE* const other = std::fopen(console.c_str(), "rb");
    CHECK(other != nullptr && logs::Open(Log::CONSOLE, console.c_str(), Start::NEW_FILE));
    logs::Write(Log::CONSOLE, " and fourth");
    logs::Close(Log::CONSOLE);
    std::fclose(other);
    CHECK_EQUAL(Read(console), "third and fourth");
    CHECK_EQUAL(Read(folder + "/console.previous.log"), "second");
#endif
}

void CheckMuch(const std::string& folder)
{
    const std::string path = folder + "/much.log";
    CHECK(logs::Open(Log::GAMES, path.c_str(), Start::NEW_FILE));
    std::string expected;

    for (int i = 0; i < 20000; ++i) {
        const std::string line = fmt::format("line {} {:>{}}\n", i, "", i % 60);
        logs::Write(Log::GAMES, line);
        expected += line;
    }

    const std::string longer(200000, 'x'); // than the buffer
    logs::Write(Log::GAMES, longer);
    logs::Close(Log::GAMES);
    CHECK(Read(path) == expected + longer);
}

void CheckThreads(const std::string& folder)
{
    constexpr int THREADS = 4;
    constexpr int LINES = 5000;
    const std::string path = folder + "/threads.log";
    CHECK(logs::Open(Log::GAMES, path.c_str(), Start::NEW_FILE));
    {
        std::vector<std::jthread> threads;
        for (int thread = 0; thread < THREADS; ++thread) {
            threads.emplace_back([thread] {
                for (int line = 0; line < LINES; ++line) {
                    logs::Write(Log::GAMES, fmt::format("{} {}\n", thread, line));
                    if (line % 100 == 0)
                        logs::Flush();
                }
            });
        }
    }
    logs::Close(Log::GAMES);

    std::array<int, THREADS> next{};
    std::ifstream file(path);
    int count = 0;
    bool inOrder = true;

    for (int thread = 0, line = 0; file >> thread >> line; ++count)
        inOrder = inOrder && thread >= 0 && thread < THREADS && line == next[static_cast<std::size_t>(thread)]++;
    CHECK(inOrder);
    CHECK_EQUAL(count, THREADS * LINES);
}

void WriteToNowhere()
{
    int* volatile nowhere = reinterpret_cast<int*>(std::uintptr_t{64}); // volatile: the compiler does not see it
    *nowhere = 1;
}

int GoDeeper(const volatile int* depth)
{
    std::array<volatile int, 256> here{};
    here[0] = *depth + 1;
    return *depth < 0 ? 0 : GoDeeper(here.data()) + here[0];
}

int Crash(const char* path, std::string_view how)
{
#ifdef _WIN32
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#ifdef _MSC_VER
    _set_abort_behavior(0, _WRITE_ABORT_MSG);
#endif
#endif
    logs::RescueOnCrash();
    if (!logs::Open(Log::CONSOLE, path, Start::NEW_FILE))
        return EXIT_SUCCESS;
    logs::Flush();

    for (int line = 0; line < 20; ++line)
        logs::Write(Log::CONSOLE, fmt::format("line {}\n", line));

    if (how == "null")
        WriteToNowhere();
    else if (how == "thread")
        std::thread(&WriteToNowhere).join();
    else if (how == "stack") {
        const volatile int first = 0;
        return GoDeeper(&first);
    }
    else if (how == "text") { // while it is copied
        const char* volatile nowhere = reinterpret_cast<const char*>(std::uintptr_t{64});
        logs::Write(Log::CONSOLE, {nowhere, 4});
    }
    else if (how == "exit")
        std::exit(EXIT_FAILURE);
#ifdef _WIN32
    else if (how == "abort")
        std::abort();
#endif

    return EXIT_SUCCESS; // which the test refuses
}

void CheckCrashes(const std::string& program, const std::string& folder)
{
    std::string expected;
    for (int line = 0; line < 20; ++line)
        expected += fmt::format("line {}\n", line);

    std::vector<std::string_view> ways{"null", "thread", "stack", "text", "exit"};
#ifdef _WIN32
    ways.emplace_back("abort"); // the engines' own handler on Linux
#endif
    for (const std::string_view how : ways) {
        const std::string path = fmt::format("{}/{}.log", folder, how);
        const std::string command = fmt::format("\"{}\" {} \"{}\"", program, how, path);
#ifdef _WIN32
        const int status = std::system(fmt::format("\"{}\" 2>nul", command).c_str()); // cmd takes the outer quotes off
#else
        const int status = std::system(fmt::format("{} 2>/dev/null", command).c_str());
#endif
        const bool same = status != 0 && Read(path) == expected;
        if (!same)
            fmt::println("a crash ({}): status {}, {} bytes in the log", how, status, Read(path).size());
        CHECK(same);
    }
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 3)
        return Crash(argv[2], argv[1]);

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / fmt::format("modernjk-logs-{}", std::random_device{}());
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    CheckTexts(folder.string());
    CheckMuch(folder.string());
    CheckThreads(folder.string());
    CheckCrashes(argv[0], folder.string());
    std::filesystem::remove_all(folder);
    return test::failures;
}
