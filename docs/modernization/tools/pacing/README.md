# The main loop's wait, measured

The benches of plan step 15 part 6 ([../../progress/step-15-platform.md](../../progress/step-15-platform.md) section 18.5), after section 14.17's harnesses. Windows, PowerShell; the builds are the llvm-mingw Release presets of this tree and of a worktree of the commit compared with (`E:\Git\jka\ModernJK_p6ref` in the scripts).

| file | what it does |
|---|---|
| `p6_a.ps1` | A: a demo played in real time by both builds, borderless fullscreen at 100, 125, 144 and 333 frames a second and without a limit (`com_maxfps 0`), then with the vertical sync in exclusive fullscreen at 144.23 Hz on the second screen; the process's CPU (`run.ps1`) and every present (PresentMon, one UAC prompt) |
| `p6_b.ps1` | B: each build's dedicated server with two bots, alone 30 s (its CPU), then a client of the same build at 100, 125, 144 and 333: `netstats`' input margin, both CPUs |
| `p6_c.ps1` | A and B for one build only (the final wait of decision 8) |
| `run.ps1` | one measured session: started, settled, its CPU and memory over a span, a CSV line |
| `pmstats.py` | per session of a CSV, PresentMon's frame rate and times between presents |
| `lateness.py` | per session, the frame rate and the wake's lateness from the trace below |
| `delaybench.cpp` | apart from the game: `SDL_DelayNS` and `SDL_DelayPrecise` timed against what was asked, with the thread's CPU, and the wait that keeps the system's lateness |
| `vps_bots.cfg`, `vps_bots16.cfg` | on the VPS, in the server's `base/`: a level with two bots, with sixteen, for the dedicated server's CPU over 120 s (`time timeout 120 ... +exec vps_bots.cfg`) |
| `p6_s.ps1` | the dedicated server alone started several times, its CPU each time: it moves from one start to the next on Windows, one start says nothing |
| `worst.py` | per session, from the same trace: the latest wake, and in how many of the spans of 2 s a wake came over 0.1 ms late (the percentiles hide a wake late once in some seconds) |
| `sweepbench.cpp` | apart from the game: how late Windows' waitable timer of high resolution wakes, by the sleep's length and the system's timer period, and a wait cut in sleeps shorter than that period |
| `whatif.h` | a temporary measure in the wait itself: every real sleep fed to several rules for the margin (the last 64 sleeps, the last seconds, less a span's latest ones), the spin each would have cost and the wakes it would have left late; how a system's rule is chosen (`kLateSleepsIgnored`, `src/shared/sys/sys_main.cpp`) |
| `p6_w.ps1`, `p6_x.ps1` | `whatif.h`'s measure with the dedicated server alone, started several times; with a server and a client at each frame rate |
| `margin_trace.py`, `margin_sessions.py`, `margin_read.py` | the input margin, the ping, the packets without a base and the player's drawing at a frame rate, before and after a change ([../../CHANGES.md](../../CHANGES.md) section 89): the trace added to a copy of the sources, the sessions of a minute, all at once, and their reading; the usage at the head of each. A session disturbed by another program is measured again, its quiet seconds alone are read |
| `margin_link.py` | a link of a given round trip between a client and a server of this machine: the client of `margin_sessions.py` connects to its port instead of the server's, and `status` on the server prints the ping |

To run: copy this folder to a scratch folder (the scripts write their sessions' homes beside them) with the demo `check.dm_26` (section 14.17's, not in the repository) and PresentMon 2.6.0 (its path in `p6_a.ps1`); the virtual machines off and nothing else running. `python -I pmstats.py p6a.csv p6a-presentmon.csv`, `python -I lateness.py . p6a`. `delaybench.cpp`: `clang++ -O2 -std=c++23 -I<repo>/libs/SDL3/include delaybench.cpp <build>/libs/SDL3/libSDL3.a -lsetupapi -lole32 -loleaut32 -limm32 -lversion -lwinmm -lgdi32 -luser32 -lshell32 -luuid -ladvapi32 -lcfgmgr32 -static`.

`whatif.h` is copied beside `sys_main.cpp` as `tmp_whatif.h`, included there (`#include "tmp_whatif.h" // TMPDBG`) and called in `Sys_WaitUntil` after the sleep's `Record` (`tmpwhatif::Sleep(sleep, woke - now, woke); // TMPDBG`); it writes every 10 s to the file the environment's `TMPWHATIF` names. On the VPS: `TMPWHATIF=/home/debian/whatif.txt timeout 120 <server> +set fs_basepath <base> +exec vps_bots.cfg < /dev/null > /dev/null 2>&1`, then the file's last lines. Removed with the copy and its two lines.

The trace `lateness.py` reads is temporary, added to `Com_Frame` of both builds (each line marked `TMPDBG`, removed with `sed -i '/\/\/ TMPDBG$/d'`): before the wait `const int64_t tmpBefore = Sys_Nanoseconds();`, after it `TmpPacing(deadline, tmpBefore, started);`, and above `Com_Frame` (the commit before step 15 part 6 computes its deadline as `(com_frameTime + minMsec) * 1'000'000` on `Platform_Nanoseconds`):

```cpp
#include <algorithm> // TMPDBG
#include <vector> // TMPDBG
static void TmpPacing(int64_t deadline, int64_t before, int64_t started) { static std::vector<int64_t> late; static int64_t windowStart = 0; static int frames = 0; if (windowStart == 0) windowStart = started; ++frames; if (deadline > before) late.push_back(started - deadline); if (started - windowStart >= 2'000'000'000) { std::sort(late.begin(), late.end()); double sum = 0; for (const int64_t l : late) sum += static_cast<double>(l); const size_t n = late.size(); Q_Println("TMPDBG pacing {:.2f} fps, {} waits, late mean {:.1f} us p99 {:.1f} us max {:.1f} us", frames * 1e9 / static_cast<double>(started - windowStart), n, n ? sum / static_cast<double>(n) / 1e3 : 0.0, n ? static_cast<double>(late[n * 99 / 100]) / 1e3 : 0.0, n ? static_cast<double>(late.back()) / 1e3 : 0.0); late.clear(); frames = 0; windowStart = started; } } // TMPDBG
```
