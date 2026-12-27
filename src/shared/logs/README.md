# The programs' logs

The text files the programs write for whoever looks for a problem: the console's (`qconsole.log`, the dedicated server's
`qconsole_server.log`), the multiplayer's games (`games.log`) and its refused commands and connections (`security.log`).
Written after the C++ Core Guidelines (clang-tidy at zero, `.clang-tidy`); plan step 27,
[docs/modernization/progress/step-27-logs.md](../../../docs/modernization/progress/step-27-logs.md).

- **A line waits in memory, a thread writes it** (`Write`): the game copies its text into a buffer of 64 KB and goes on; the
  thread writes what waits every 20 ms. Example: the kills of a full server, printed in the middle of a tick, never make
  that tick wait for the disk.
- **A line that matters is in the file at once** (`Flush`): the engines call it after a
  warning or an error, and after every line with `logfile` 2.
- **A crash writes what waits** (`RescueOnCrash`, `crash.cpp`), then lets the program end as it would have (the debugger,
  Windows' report or Linux's core file come after it). What a program killed from outside, or ended by Windows at once (a
  damaged heap), had printed in its last 20 ms is lost.
- **The run before is kept** (`Start::NEW_FILE`): `qconsole.log` becomes `qconsole.previous.log`. `games.log` and
  `security.log` go on after what they hold (`Start::APPEND`).
- The console's colour codes (`^1`) are taken out by the thread; the other logs keep theirs.

The engines open a log with `FS_OpenLog` (`src/shared/qcommon/files.cpp`), in the game's folder of the home path; the game's
module writes its two through its imports (`Log_Open`, `Log_Write`, `Log_Close`).

The tests: `test/logs`, crashes included, each in a program of its own.
