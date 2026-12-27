"""What the console log (qconsole.log) of a short game holds, and what a crash or a fatal error leaves in it (plan step 27).

Twelve sessions at the same time, scripted and silent as those of ../sanitizers/games.py, about 20 s:
  ded, mp       the dedicated server and the multiplayer's client on mp/ffa3 with seven bots
  ja, jo        Jedi Academy and Jedi Outcast, two maps, an NPC
                each with developer 0 and 1 (the single players' scripts' messages, g_ICARUSDebug 2, with 1)
  crash, fatal  the dedicated server ended by its commands crash and error after 20 lines, with logfile 1 and 2

usage: python3 session_lines.py <bin folder> <work folder> <Jedi Academy's game folder> <Jedi Outcast's>
"""
import os
import sys
import threading

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sanitizers"))
import games  # noqa: E402

LINES = "wait 20\n" + "".join(f"echo LINE {i}\n" for i in range(20))


def script(program, developer):
    if program in ("ded", "mp"):
        return f"wait 20\n{'map' if program == 'ded' else 'devmap'} mp/ffa3\nwait 60\n{games.BOTS}wait 2060\necho PLAYED\nquit\n"
    first, second = ("yavin1", "t2_rancor") if program == "ja" else ("kejim_post", "artus_detention")
    debug = "g_ICARUSDebug 2\n" if developer else ""
    return f"wait 20\ndevmap {first}\nwait 60\n{debug}devmap {second}\nwait 60\ngod\ngive all\nnpc spawn reborn\nwait 1500\necho PLAYED\nquit\n"


def read(path):
    try:
        with open(path, encoding="latin-1") as file:
            return file.read()
    except OSError:
        return ""


def run(name, program, text, settings, bin_dir, out, game, results):
    process = games.start(bin_dir, f"{out}/{name}", game, program, text, settings + [("net_enabled", "0")])
    try:
        end = f"exit {process.wait(90)}"
    except games.subprocess.TimeoutExpired:
        process.kill()
        process.wait()
        end = "stopped after 90 s"
    log = read(f"{out}/{name}/base/qconsole_server.log") or read(f"{out}/{name}/base/qconsole.log")
    lines = log.splitlines()
    if name.startswith(("crash", "fatal")):
        screen = read(f"{out}/{name}/out.txt") + read(f"{out}/{name}/err.txt")
        what = f"{sum('LINE ' in line for line in lines)} of the 20 lines"
        what += f", the error in the log: {'Testing' in log}, on the screen: {'Testing' in screen}" if name.startswith("fatal") else ""
    else:
        what = f"{'played' if 'PLAYED' in log else 'NOT PLAYED'}, {len(lines)} lines, {len(log) / 1024:.0f} KB, "
        what += f"{sum('WARNING: ' in line for line in lines)} warnings, {sum('ERROR: ' in line for line in lines)} errors"
    results[name] = f"{name}: {end}, {what}"


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    bin_dir, out, academy, outcast = (os.path.abspath(path).replace("\\", "/") for path in sys.argv[1:])
    runs = [(f"{program}_developer{level}", program, script(program, level), [("developer", str(level))])
            for program in ("ded", "mp", "ja", "jo") for level in (0, 1)]
    runs += [(f"{command}_logfile{mode}", "ded", LINES + ("crash\n" if command == "crash" else "error\n"), [("logfile", mode), ("developer", "1")])
             for command in ("crash", "fatal") for mode in ("1", "2")]
    results = {}
    threads = [threading.Thread(target=run, args=(*one, bin_dir, out, outcast if one[1] == "jo" else academy, results)) for one in runs]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    for name, *_ in runs:
        print(results[name])


if __name__ == "__main__":
    main()
