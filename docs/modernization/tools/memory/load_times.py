"""The time a player waits for a map, and each program's memory peaks, of two Windows builds (plan step 38, part 7).

Four programs: the multiplayer's client hosting its game (mp), the dedicated server (ded), Jedi Academy (ja) and Jedi
Outcast (jo). In each session one of them loads three maps, then the three again; the sessions go reference, new, new,
reference, so that a machine that slows down or warms up weighs on both builds: 16 sessions, 12 of them with a window.
The machine quiet, the virtual machines off.

The game's log, flushed at each line (logfile 2), is read while it is written: any build is timed without a change of
its sources. A load goes from the server's first line ("------ Server Initialization ------") to the end of the last
frame it holds up: the session writes an "echo F" at each frame, and one of the first LOAD_FRAMES frames longer than
GAP is held up. The programs run on the second CCD (logical cores 16 to 31), silent, their windows small and shown
without taking the focus. The peaks are those Windows keeps for each process (GetProcessMemoryInfo), read once it has
ended.

usage: python -I load_times.py <reference's bin folder> <new bin folder> <work folder> [mp|ded|ja|jo ...]
prints each session's loads, then two tables: for each map the lower time of the two sessions of a build, the first
load of the session apart from the second; for each program the higher peak of the two sessions of a build
"""
import ctypes
import os
import re
import shutil
import subprocess
import sys
import time
from ctypes import wintypes

JA = "E:/Jeux/Jedi Academy default - ModernJK"
JO = "E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"
GAMES = {
    "mp": (JA, "modernjk.x86_64.exe", ["cgamex86_64.dll", "jampgamex86_64.dll", "uix86_64.dll"], ["mp/ffa3", "mp/ctf5", "mp/ffa1"]),
    "ded": (JA, "modernjkded.x86_64.exe", ["jampgamex86_64.dll"], ["mp/ffa3", "mp/ctf5", "mp/ffa1"]),
    "ja": (JA, "modernjk_sp.x86_64.exe", ["jagamex86_64.dll"], ["t2_rancor", "kor1", "yavin1"]),
    "jo": (JO, "openjo_sp.x86_64.exe", ["jospgamex86_64.dll"], ["artus_detention", "yavin_swamp", "kejim_post"]),
}
OPTIONS = ("s_initsound 0 logfile 2 r_displayState 0 r_windowWidth 640 r_windowHeight 480 sensitivity 0 com_maxfps 125 "
           "com_maxfpsUnfocused 0 com_debugSeed 7 in_gamepadRumble 0 net_enabled 0").split()
FRAMES = 60  # the frames played after each devmap
LOAD_FRAMES = 20  # those a load is looked for in: it ends within the first ten, a hitch after it is not its own
GAP = 0.025  # seconds: a frame lasts 8 ms at 125 frames a second
TIMEOUT = 15  # seconds without a line in the log: an error's box waits for a click


class MemoryCounters(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD)] + [
        (name, ctypes.c_size_t)
        for name in ("PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage",
                     "QuotaPeakNonPagedPoolUsage", "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage")]


def session(bin_dir, home, game):
    """Plays one session; returns its loads [(map, milliseconds)] and its peaks (private, working set), in bytes."""
    base_path, exe, modules, maps = GAMES[game]
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(home + "/base")
    for module in modules:
        shutil.copy(f"{bin_dir}/{module}", home + "/base")
    open(f"{home}/base/{exe.split('.')[0]}.cfg", "w").close()  # the game's defaults, not the machine's settings
    names = maps * 2
    with open(home + "/base/session.cfg", "w", newline="\n") as cfg:
        cfg.write("wait 50\n")
        for name in names:
            cfg.write(f"devmap {name}\n" + "wait 1\necho F\n" * FRAMES)
        cfg.write("quit\n")
    # os.path.join: a build before this part looks for its renderer in the folder its path gives up to the last backslash
    command = [os.path.join(bin_dir, exe), "+set", "fs_basepath", base_path, "+set", "fs_homepath", home.replace("\\", "/")]
    for name, value in zip(OPTIONS[::2], OPTIONS[1::2]):
        command += ["+set", name, value]
    # a hidden console of its own for the dedicated server: a build of before 24 December 2026 crashes without one
    console = {}
    if game == "ded":
        console = {"creationflags": subprocess.CREATE_NEW_CONSOLE,
                   "startupinfo": subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=subprocess.SW_HIDE)}
    env = dict(os.environ, SDL_WINDOW_ACTIVATE_WHEN_SHOWN="0", SDL_WINDOW_ACTIVATE_WHEN_RAISED="0")
    process = subprocess.Popen(command + ["+exec", "session.cfg"], cwd=bin_dir, env=env, **console)
    handle = wintypes.HANDLE(int(process._handle))
    if not ctypes.WinDLL("kernel32").SetProcessAffinityMask(handle, ctypes.c_size_t(0xFFFF0000)):
        process.kill()
        sys.exit(f"{game}: its cores could not be set")

    lines = []  # (when it was read, text)
    log, pending, last_read = None, b"", time.perf_counter()
    while True:
        ended = process.poll() is not None
        if log is None:  # qconsole_server.log: the dedicated server's, since 27 December 2026
            path = next((home + name for name in ("/base/qconsole_server.log", "/base/qconsole.log") if os.path.exists(home + name)), None)
            log = open(path, "rb", buffering=0) if path else None
        data = log.read() if log else b""
        if data:
            last_read = time.perf_counter()
            *whole, pending = (pending + data).split(b"\n")
            lines += [(last_read, line.decode("latin-1").strip()) for line in whole]
        elif ended:
            break
        else:
            time.sleep(0.0005)
        if time.perf_counter() - last_read > TIMEOUT:
            process.kill()
            sys.exit(f"{game}: stopped, nothing in its log for {TIMEOUT} s ({home})")
    log.close()

    # an error, or the renderer of another build, taken from the installed game
    wrong = [text for _, text in lines if "DROPPED" in text or re.search(r"Sys_LoadDll.* failed", text)]
    starts = [i for i, (_, text) in enumerate(lines) if text.endswith("------ Server Initialization ------")]
    if wrong or process.returncode or len(starts) != len(names):
        sys.exit(f"{game}: not a valid session: exit {process.returncode}, {len(starts)} loads of {len(names)}, {wrong[:1]} ({home})")
    loads = []
    for name, first, last in zip(names, starts, starts[1:] + [len(lines)]):
        frames = [lines[first][0]] + [when for when, text in lines[first:last] if re.search(r"(^|\s)F$", text)]
        held = [end for begin, end in zip(frames, frames[1 : LOAD_FRAMES + 1]) if end - begin > GAP]
        if len(frames) != FRAMES + 1 or not held or held[-1] == frames[LOAD_FRAMES]:
            sys.exit(f"{game}: the load of {name} not measured ({home})")
        loads.append((name, (held[-1] - frames[0]) * 1000))
    counters = MemoryCounters(cb=ctypes.sizeof(MemoryCounters))
    if not ctypes.WinDLL("psapi").GetProcessMemoryInfo(handle, ctypes.byref(counters), counters.cb):
        sys.exit(f"{game}: its memory could not be read")
    return loads, (counters.PeakPagefileUsage, counters.PeakWorkingSetSize)


def main():
    bins = {"ref": os.path.abspath(sys.argv[1]), "new": os.path.abspath(sys.argv[2])}
    out = os.path.abspath(sys.argv[3])
    games = sys.argv[4:] or list(GAMES)
    begin = time.perf_counter()
    times = {}  # (game, map, 1 or 2 for the session's first or second load of it, build): the sessions' milliseconds
    peaks = {}  # (game, build): the sessions' (private, working set)
    for number, build in enumerate(("ref", "new", "new", "ref"), 1):
        for game in games:
            loads, peak = session(bins[build], f"{out}/{number}_{build}_{game}", game)
            print(f"{number} {build} {game}: " + ", ".join(f"{name} {ms:.0f}" for name, ms in loads) +
                  f"; peaks {peak[0] / 1048576:.1f} and {peak[1] / 1048576:.1f} MB", flush=True)
            for i, (name, ms) in enumerate(loads):
                times.setdefault((game, name, 1 + i // len(GAMES[game][3]), build), []).append(ms)
            peaks.setdefault((game, build), []).append(peak)
    print(f"{time.perf_counter() - begin:.0f} s\n")

    print("| program | map | load | reference (ms) | new (ms) | change | the two sessions apart (reference, new) |")
    print("|---|---|---|---|---|---|---|")
    for game, name, load, build in times:
        if build == "ref":
            ref, new = times[game, name, load, "ref"], times[game, name, load, "new"]
            print(f"| {game} | `{name}` | {load} | {min(ref):.0f} | {min(new):.0f} | {(min(new) / min(ref) - 1) * 100:+.1f} % | "
                  f"{max(ref) - min(ref):.0f}, {max(new) - min(new):.0f} |")
    print("\n| program | peak private memory, reference (MB) | new | peak working set, reference (MB) | new |")
    print("|---|---|---|---|---|")
    for game in games:
        ref, new = ([max(kind) / 1048576 for kind in zip(*peaks[game, build])] for build in ("ref", "new"))
        print(f"| {game} | {ref[0]:.1f} | {new[0]:.1f} | {ref[1]:.1f} | {new[1]:.1f} |")


if __name__ == "__main__":
    main()
