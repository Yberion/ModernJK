# Step 27: the logs

Plan step 27 ([../PLAN.md](../PLAN.md)), started on 27 December 2026: the engines', the games' and the bot library's logs on one system. State: the inventory done, the base decided, the other decisions open (section 5).

## 1. The inventory (27 December 2026)

| log | who writes it | written by default | what it holds |
|---|---|---|---|
| `qconsole.log` | both engines, `Q_VPrint` (`src/codemp/qcommon/common.cpp`, `src/code/qcommon/common.cpp`) | no (`logfile` 0) | what the console shows, with the date; emptied at each start; the colour codes (`^3`) kept |
| `games.log` | the multiplayer's game, `G_LogPrintln` (49 calls) | yes (`g_log`) | the games' events, with the time since the map's start; never emptied |
| `security.log` | the multiplayer's game, `G_SecurityLogPrintln` (8 calls) | yes (`g_securityLog` 1) | the refused commands and connections, with the date; never emptied |
| `botlib.log` | the bot library, `Log_Write` (67 calls outside comments) | never | nothing: it opens only when the library's own variable `log` is set, which nothing sets |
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

Open:

- what `qconsole.log` holds without a setting;
- its colour codes;
- the dedicated server's file, when a client plays from the same folder;
- a fatal error's message (section 2);
- `games.log` and `security.log` by the same thread;
- `botlib.log`;
- the messages that carry only a colour (section 3).
