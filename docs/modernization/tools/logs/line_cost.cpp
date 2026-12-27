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

// The cost of a log's line for the thread that writes it, before (the C library's file, buffered or not) and now (src/shared/logs):
// 20 lines every 2 ms, 20,000 lines a form, two rounds; the machine quiet for the last two columns. From the root:
//   clang++ -std=c++23 -O2 -static -Isrc docs/modernization/tools/logs/line_cost.cpp src/shared/logs/logs.cpp -o line_cost
//   ./line_cost <an empty folder>
#include <shared/logs/logs.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
using Clock = std::chrono::steady_clock;
template <class F> void Measure(const char* name, F&& line)
{
    std::vector<double> ns;
    for (int batch = 0; batch < 1000; ++batch) {
        for (int i = 0; i < 20; ++i) {
            const std::string text = "2026-12-27 18:15:41 Kyle^7 was cut down by Tavion's saber, line " + std::to_string(batch * 20 + i) + "\n";
            const auto start = Clock::now();
            line(text);
            ns.push_back(std::chrono::duration<double, std::nano>(Clock::now() - start).count());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    std::ranges::sort(ns);
    std::printf("%-34s median %6.0f ns, 99.9 %% %7.0f ns, worst %8.0f ns\n", name, ns[ns.size() / 2], ns[ns.size() * 999 / 1000], ns.back());
}
int main(int, char** argv)
{
    const std::string folder = argv[1];
    std::FILE* buffered = std::fopen((folder + "/b1.log").c_str(), "wb");
    std::FILE* direct = std::fopen((folder + "/b2.log").c_str(), "wb");
    std::setvbuf(direct, nullptr, _IONBF, 0);
    if (!logs::Open(logs::Log::CONSOLE, (folder + "/b3.log").c_str(), logs::Start::NEW_FILE))
        return 1;
    for (int round = 0; round < 2; ++round) {
        Measure("before, logfile 1 (lost in a crash)", [&](const std::string& t) { std::fwrite(t.data(), 1, t.size(), buffered); });
        Measure("before, logfile 2", [&](const std::string& t) { std::fwrite(t.data(), 1, t.size(), direct); });
        Measure("now, a line", [&](const std::string& t) { logs::Write(logs::Log::CONSOLE, t); });
        Measure("now, a warning or an error", [&](const std::string& t) {
            logs::Write(logs::Log::CONSOLE, t);
            logs::Flush();
        });
    }
}
