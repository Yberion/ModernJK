# The renderer measured

Plan step 25's harness ([../../progress/step-25-renderer.md](../../progress/step-25-renderer.md) section 3): today's OpenGL renderers and ArcadiaRenderer measured in the three games, the same day, with the same scenes and settings. Windows, PowerShell for the series, Python for the reports.

| file | what it does |
|---|---|
| `renderbench.ps1` | a series, elevated once (one UAC prompt): every scene, feature set and mode in rounds, PresentMon 2.6.1 recording every present (its 2.x metrics), `nvidia-smi` locking the graphics clock and logging it, every run's window put in front and checked each second (Windows presents a window directly to the screen only while it is in front) |
| `report.py` | per run and per scene, feature set, mode and clock state: the frame rate, the frame time (median, 99th percentile), the graphics card's busy time, the delay to the screen, the share of frames presented directly, the processor's time, the memory |
| `maps_weather.py` | the multiplayer maps' weather entities and surface sprites, counted in the game's archives (the choice of `mp/ctf2`) |

Needs: PresentMon 2.6.1 in `C:\Logiciels\PresentMon` (Intel, MIT licence, its SHA-256 `809c339627136cb618b1c702a330045614d90bed42a9a4c74f0d817d8142845a`); the demos in `build/renderbench/demos`; the build measured, MSVC's Release by default (`build/windows-msvc-release/bin`, the Windows virtual machine's); the virtual machines off, nothing else running, nobody using the machine (the windows take the front).

The scenes: the multiplayer's demos `bench_ffa3`, `bench_ctf2` and `mp` played with a fixed frame time of 8 ms, the single player's five sessions of [../collision/sp_sessions.sh](../collision/sp_sessions.sh) with 10 ms, the main menu. Without a cap (`max`), `timedemo 1` runs the frames back to back; capped, 100, 125 and 333 frames a second borderless on the main screen, 144 with the vertical sync in exclusive fullscreen on the second screen.

A series of about 1 h 45 (9 rounds without a cap, 3 capped with 2,000 frames a demo at most, one round with the clock not locked and the graphics card's memory read), from any PowerShell:

```
Start-Process powershell -Verb RunAs -WindowStyle Minimized -ArgumentList '-NoProfile -ExecutionPolicy Bypass -File E:\Git\jka\ModernJK\docs\modernization\tools\renderbench\renderbench.ps1 -Out E:\Git\jka\ModernJK\build\renderbench\<name> -Unlocked -Vram'
```

`done.txt` appears in the folder at the end; then `python -I report.py <folder> [--runs]`. A short trial: `-Runs 1 -CappedRuns 1`, `-Scenes`, `-Sets`, `-Modes` (comma-separated), `-Scale 0.3`. The script measures one build: the comparison's alternation of the two renderers (A, B, A, B) is to add with the new renderer.

The two demos recorded on 14 December 2026, to record again the same way if the network's format changes before the comparison (Git Bash; a 640 × 480 window for about 75 s each), then copied from `<home>/base/demos` into `build/renderbench/demos`; `mp.dm_26` is step 34's (`build/ghoul2/digest`):

```
WEAPONS=1 MOVES=watch EXTRA="com_demoAllSnapshots 1" SETUP="team spectator;follow 1;record bench_ffa3" bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 0 0 125 60 mp/ffa3 16
GAMETYPE=8 WEAPONS=1 MOVES=watch EXTRA="com_demoAllSnapshots 1" SETUP="team spectator;follow 1;record bench_ctf2" bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 0 0 125 60 mp/ctf2 16
```
