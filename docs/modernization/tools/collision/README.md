# The collision prototype (plan step 24)

The tools that produced the numbers of [../../surveys/collision-traces.md](../../surveys/collision-traces.md) section 5, kept as they were run on 29 and 30 November 2026. Measurement only: nothing here is part of the engine.

## How they were run

A scratch worktree of the commit of the day (`git worktree add --detach ../ModernJK_bsp HEAD`), configured and built with the preset `windows-clang-release` (only `modernjkded` and `jampgame`), with `prototype.patch` applied and `tmptrace.h` and `tmptrace.inc` copied into `src/codemp/qcommon`. The patch hooks the recorder into `cm_trace.cpp`, `cm_test.cpp` and `cm_load.cpp` (`tmptrace.inc` is included at the end of `cm_trace.cpp`, so that it reaches the collision's internal functions), switches the world's traces to another walk, times the dedicated server's Ghoul2 collision (`rd-dedicated/G2_API.cpp`) and runs the saber's Ghoul2 test a second time with the target turned to its legs (`game/w_saber.cpp`). The scripts expect `SCR` to name a work folder; they write their runs there.

1. **Record.** `PREMAP="tmp_tracerec <file>"` with `gamestats_windows.sh` (the worktree's build through `BUILD=`): every call of `CM_BoxTrace`, `CM_TransformedBoxTrace`, `CM_PointContents`, `CM_TransformedPointContents` and `CM_TempBoxModel` from the map's load to the server's exit, with its arguments and its whole result, 132 bytes each (about 1.6 to 2.2 million calls for 90 s of game with 16 bots).
2. **Replay.** `replay.sh <map> "<commands>"` loads the map and runs the commands:
   - `tmptrace_replay <file> [passes] [third]`: every record checked against the engine byte for byte, the world's traces against the hierarchy, then timed (the processor's counter per call, the variants alternated pass after pass); the third variant is the walk with leaf boxes (1, the default), the walk with subtree bounds (2) or the 4-wide hierarchy (4); the hierarchy's differences written to `<file>.bvhdiff.txt`; the world's point contents through the hierarchy checked and timed.
   - `tmptrace_stats <file>`: the engine's walk with counters (nodes, leaves, brushes, patches per trace), and every world trace's candidates tested one by one: ties at the nearest fraction (`<file>.ties.txt`), nearer hits the walk misses (`<file>.missed.txt`), "start in solid" differences, zero-length box tests overlapping a patch (`<file>.inpatch.txt`).
   - `tmptrace_leaf <leaf size> <margin>`: the hierarchy built again.
   - `tmpg2`: the Ghoul2 collisions' count and cost per phase (also printed when the map is cleared).
3. **In game.** `TMP_WALK=<n>` in the environment of the worktree's server sends the world's traces through the walk with leaf boxes (1), the binary hierarchy (2), the walk with subtree bounds (3) or the 4-wide hierarchy (4): `TMP_WALK=1 BUILD=<worktree>/build/windows-clang-release/bin scenarios.sh <prefix> <module>` for the scenarios, `tickbench.sh <map> <minutes> 0 1 4` for the tick's time (three servers per walk in one batch, seed 5). `TMP_G2CHECK=1` runs the saber's second Ghoul2 test (its counts printed every 500 tests as `TMPG2`).
4. **The map's file.** `python -I bspinfo.py mp/ffa3 4543` prints a brush's sides, shaders and contents, the model that owns it and the leaves that list it, read from the game's pk3 files.

## The files

| file | what it does |
|---|---|
| `prototype.patch` | the hooks in the worktree's tracked files (recorder, walk switch, Ghoul2 timing and check) |
| `tmptrace.h`, `tmptrace.inc` | the recorder, the replay and statistics commands, the walk with leaf boxes, the binary and 4-wide hierarchies, the point contents through the hierarchy |
| `replay.sh` | a dedicated server loading a map and running replay commands |
| `tickbench.sh` | the server's tick per walk, three servers each, one batch |
| `bspinfo.py` | a brush of a map's file, its sides and leaves |
