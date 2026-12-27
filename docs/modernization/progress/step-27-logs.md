# Step 27: the logs

Plan step 27 ([../PLAN.md](../PLAN.md)), started on 27 December 2026: the engines', the games' and the bot library's logs on one system. State: ✅ done the same day: the code written (section 6) and audited (section 7), the VM validations ALL OK.

## 1. The inventory (27 December 2026)

| log | who writes it | written by default | what it holds |
|---|---|---|---|
| `qconsole.log` | both engines, `Q_VPrint` (`src/codemp/qcommon/common.cpp`, `src/code/qcommon/common.cpp`) | no (`logfile` 0) | what the console shows, with the date; emptied at each start; the colour codes (`^3`) kept |
| `games.log` | the multiplayer's game, `G_LogPrintln` (49 calls) | yes (`g_log`) | the games' events, with the time since the map's start; never emptied |
| `security.log` | the multiplayer's game, `G_SecurityLogPrintln` (8 calls) | yes (`g_securityLog` 1) | the refused commands and connections, with the date; never emptied |
| `botlib.log` | the bot library, `Log_Write` (67 calls outside comments) | never | nothing: it opens only when the library's own variable `log` is set, which nothing sets |
| `crashlog-<date>.txt` | the engines that open a window, `Sys_ErrorDialog` (`src/shared/sys/sys_main.cpp`) | at a fatal error, not at a crash | the console's last 64 KB, a file for each error, in the home folder |
| `statlog.log` | the multiplayer's game, `g_log.cpp` | no (`g_statLog` 0) | the weapons' statistics |

- Every message of the engines and the modules goes through `Q_VPrint`, as a format and its arguments (step 22): about 4,100 calls, 328 of which write a part of a line.
- The files of the measuring commands (`predictmiss.txt`, `posetruth.txt` and the like) and `speeds.log` are not logs: out of the step.
- The scripts' messages (ICARUS) have levels of their own: hidden without `developer` in the multiplayer, without `g_ICARUSDebug` in the single players. The NPCs' `Debug_Println` (59 calls) follows a setting for each subject.
- `Com_BeginRedirect` and `Com_EndRedirect` are called by nothing in the single player: to remove when its `Q_VPrint` changes.

## 2. What the console log holds, and what an end leaves in it

`tools/logs/session_lines.py`, clang's Release build, Windows, games of 10 to 20 s:

| game | `developer` 0 | `developer` 1 |
|---|---|---|
| the dedicated server, seven bots | 73 lines, 5 KB | 186 lines, 11 KB |
| the multiplayer's client, seven bots | 116 lines, 27 KB | 5,182 lines, 350 KB |
| Jedi Academy, two maps | 128 lines, 38 KB | 17,625 lines, 1,108 KB |
| Jedi Outcast, two maps | 176 lines, 41 KB | 10,607 lines, 633 KB |

| end of the program, 20 lines written just before | `logfile` 1 | `logfile` 2 |
|---|---|---|
| a crash | 0 of the 20 | 20 |
| a fatal error | 20, without the error's message | 20, without the error's message |

- `logfile` 1 keeps the last 4 KB in memory: a crash loses them. `logfile` 2 writes each part of a line at once, in the thread of the game.
- **A fatal error's message is in no log**: `Q_VError` closes the file (`Com_Shutdown`) before it shows the message (`Sys_Error`).
- The first line after the file's opening has its date twice: the opening writes a line in the middle of another.
- With `developer` 1, Jedi Outcast's `artus_detention` writes the same script error 134 times (`GET_PARM: noclass (null) did not have any parms set!`).

## 3. The messages that carry only a colour

The 419 messages of [step-22-fmt.md](step-22-fmt.md) section 7.5, none of which is written in the games of section 2: about 215 tell of something that failed (`Failed to load model file`), about 200 do not or not by their words (the help of the cheat commands, the sabers' and the damage's details, the lists of what a map's end frees). The first count comes from the words of the messages; each is read before it is changed.

## 4. The base: the log of the Skies of Arcadia port

No library survey: that project's log (`src/core/src/log.cpp`, MIT licence, the same author) comes from one, spdlog 1.17.0 and quill 14.1.0 measured against four forms of its own (its `docs/research/port/logging.md`).

| its part | here |
|---|---|
| the lines wait in memory, a thread writes them within 5 ms | taken |
| a warning or an error is written before the call returns, after the lines that wait | taken |
| a crash handler writes the lines that wait | taken; no crash handler exists on Windows, and Linux's (`Sys_SigHandler`) does not cover a forbidden access (`SIGSEGV`) |
| the log of the game before is kept beside the new one | taken |
| the text is made by the thread, from a copy of the arguments | not taken: the console needs the text at once, and the format is in a module's memory, unloaded at the end of a map |
| one log, one file | a file for each log |
| a call is a line | the lines' parts assembled before |
| each system names itself in its lines | not taken: about 4,100 calls to sort, and the tools of `docs/modernization/tools` read the lines as they are |
| the lines on the error stream too | not taken: the consoles write them already |

One log written once in `src/shared`, called by the two `Q_VPrint`.

## 5. The decisions

1. **The base** (27 December 2026): the part of section 4's log that is marked taken, in `Q_VPrint`; no library.

2. **The colour codes of `qconsole.log`** (27 December 2026): taken out, by the writing thread.
3. **The dedicated server's console log** (27 December 2026): `qconsole_server.log`, as its settings are in `modernjk_server.cfg`; the scripts of `tools` that read it follow.
4. **A fatal error's message** (27 December 2026): the log's last line.
5. **`games.log` and `security.log`** (27 December 2026): written by the same thread, their lines unchanged; `g_logSync` removed, `g_securityLog` 2 the same as 1.
6. **`botlib.log`** (27 December 2026): removed with its calls and what only wrote into it.
7. **The messages that carry only a colour** (27 December 2026): those that tell of a problem made warnings or errors by their colour, each read; the others left.
8. **`qconsole.log` when nothing is set** (27 December 2026): not written, as before; `logfile` stays, 0 by default, read at each line, so that it can be set in the console. 1 leaves the lines to the thread, 2 writes each at once, as before.
9. **The signals that ask the dedicated server to stop, on Linux** (27 December 2026): it quits in order, as with `quit` (section 7).
10. **The messages of a failure without a colour nor a level** (27 December 2026): made warnings or errors, each read.

## 6. What was done

- **The library** `src/shared/logs` ([README](../../../src/shared/logs/README.md)): two buffers of 64 KB, a thread that writes every 20 ms, the crash handler. Without the C library's buffer, so that a write allocates nothing in a crash.
- **One way to the terminal and the log**, `Sys_PrintDated` (`src/shared/sys/sys_main.cpp`), in place of the same loop in each engine's `Q_VPrint`; the lines printed before the file is opened wait for it, so the program's start is in the log when `logfile` is set at the launch.
- **The single player's** `Com_BeginRedirect` and `Com_EndRedirect` removed, which nothing called, and `speedslog 2`, which acted on the console's log, acts on its own file.
- **The game's module**: three imports for its logs, `BotDumpAvoidGoals` and `BotDumpGoalStack` removed, `GAME_API_VERSION` 15; `FS_APPEND_SYNC` removed with its last user.
- **The bot library**: `l_log.cpp` removed with what only wrote into it. Its check of the chats' random strings (`bot_developer`) told what is missing to the log alone: a warning now.
- **The messages**: of the 319 left that start with a red or yellow colour (the sound's went with step 21, the developer's apart), 161 made warnings or errors, and 18 with a level word and no colour (`error reading file`, now with the file's name). Left: the help and the answers of the cheat commands, what a player is told of a save, the values of a fight, the waypoint editor's.

### 6.1 The measures

| a line, for the thread of the game (`tools/logs/line_cost.cpp`, Windows, clang Release) | median | 99.9 % | worst |
|---|---|---|---|
| before, `logfile` 1 (lost in a crash) | 0.1 us | 56 to 78 us | 343 us |
| before, `logfile` 2 | 2.6 us | 65 to 67 us | 8.9 ms |
| now, `logfile` 1 | under 0.1 us | 0.5 us | 89 us |
| now, a warning, an error, or any line with `logfile` 2 | 4.2 us | 63 to 66 us | 7.9 ms |

The server's tick (`tools/gamestats/tick_windows.sh`, `logfile` 2, the lowest of two runs, microseconds): `mp/ffa3` 125.8 before and now, `mp/ctf5` 130.1 and 128.5, `mp/ffa2` 113.4 and 114.4, the same games played. The machine did other work during both measures: no difference is seen, and one of 1 or 2 % would not have been.

### 6.2 The checks

- `test/logs` with clang's and MSVC's Release, Debug and AddressSanitizer builds (MSVC's before the audit): the texts, the files, four threads, and the 20 lines before a crash (a null pointer, in another thread, a stack overflow, in the copy of a text, `abort()`).
- `tools/logs/session_lines.py`: the 20 lines before a crash and the message of a fatal error in the log with both values of `logfile`; no colour code left.
- `tools/sanitizers/games.py`, every session under clang's AddressSanitizer: no report.
- The VM validations, ALL OK: GCC 15 and Clang 23 on Linux, MSVC on Windows; `tools/logs/stop_signals.sh` on Linux: the five servers ok (section 7).

## 7. The audit (27 December 2026)

The whole change read again, by the one who wrote it and by a reader who had not seen it written; each point checked in the code. Fixed:

| what | where |
|---|---|
| `logfile` 2 left its lines to the thread: a program killed from outside lost the last 20 ms | `Sys_PrintDated` |
| a warning before the log's opening (a port already taken) dropped the start's lines | `logs::Flush`, tested |
| on Windows, a second program on the same folder deleted `qconsole.previous.log`, then could not rename the open file | `logs::Open`, tested |
| a crash in the copy of a text while the thread wakes: nothing written (7 of 600 crashes, 64 at once, under AddressSanitizer; none of 660 now) | `logs::Rescue`; out of the engines' reach, which copy their own arrays |
| 18 messages of section 3's list forgotten, those without a colour | section 6 |
| `pacing/lateness.py`, `pacing/worst.py` and the readers of `gamestats` skipped a server's log, or one of a build of before | `tools` |
| empty blocks left in the bot library, a wrong comment, two lists of `GUIDELINES.md`, the summary of `CHANGES.md` | |

What no log can keep: the lines of the last 20 ms with `logfile` 1 when the program is killed from outside, or ended by Windows at once (a damaged heap or stack).

Seen by the audit, older than this step, and changed with it (decisions 9 and 10):

- **The dedicated server's stop on Linux.** `kill` and Ctrl+C ended it at once: the players waited for their timeout, `games.log` had no end. SIGHUP and SIGQUIT ran the whole shutdown inside the signal's handler, where it could wait for ever for a lock of the code it interrupted. The handler only leaves the order now (`CON_SigStop`, `src/shared/sys/con_tty.cpp`), and the main loop quits before its next frame (`CON_StopAsked`), on Windows too. A second signal ends the program at once. A signal ignored before the program started stays ignored, so that a server started with `nohup` goes on when its terminal closes. On both systems the players now read "Server quit" in place of "Received signal 0", and the program ends with status 0.
- **The messages**: of 359 whose words may tell of a failure, 245 made warnings (149) or errors (96). Left: the answers to a command typed wrong, what the player is told, the measuring commands', and what only a debugging setting shows. In the whole battery of `games.py`, the new ones are a handful, each a defect of a map or a missing file.

The VM validations: ALL OK on Linux and Windows. `tools/logs/stop_signals.sh` (five Linux servers, each stopped by one signal), run after them, found a defect of the stop's first version, never committed: the order was taken at a read of the console, and a public server's shutdown reads it again (`SV_MasterHeartbeat`, `Com_Milliseconds`), so that it shut down again inside its own shutdown until the stack overflowed, on both systems. `tools/memory/console_signal.py` could not see it: its server was a LAN one (`dedicated` 1); it is a public one now. With the order taken by the main loop, on Windows with clang's Release, Debug and AddressSanitizer builds, in play and while the map loads, and on Linux with GCC 15's Release build: status 0, `games.log` ended; the server started with `nohup` goes on. After this last correction, four files of `src/shared/sys`, only the two Release builds were made again, not the whole validations.
