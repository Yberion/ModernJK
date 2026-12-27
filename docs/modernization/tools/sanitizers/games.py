"""The four programs played under the sanitizers of their build, on Windows and Linux (plan steps 28 and 31).

Each session is scripted, silent, its window small and shown without taking the focus:
  ded  the dedicated server: two maps, seven bots
  mp   the multiplayer's client hosting the same, then a vid_restart
  ja   Jedi Academy, jo  Jedi Outcast: three maps, NPCs, weapons fired, a saved game loaded, a vid_restart
  net  a dedicated server with bots and a client that joins it over the network (the receiving thread at work)
  modes  a dedicated server for each game type and siege map, eight bots, three minutes of game as fast as it goes, the
       match's end and a new one with them
  maps  every map of the three games, a few seconds each, eight maps a client
  mpmodes  the same game types hosted by the client, three clients: it joins, shoots, rides and dies

usage: python3 games.py <bin folder> <work folder> <Jedi Academy's game folder> <Jedi Outcast's>
           [ded|mp|ja|jo|net|modes|mpmodes|maps ...]
All at the same time, or GAMES_JOBS of them (the environment's): a client takes one to two gigabytes. Prints for each program how it ended and its distinct reports, whose full text is in the work
folder; the exit status is the number of programs with a report or a bad end. A build that goes on after a report gives
them all: -fsanitize-recover=all, and the options below. On Windows, clang's AddressSanitizer needs the engine's
"-maxfds 512": the C library's table of open files, made before the sanitizer, is then left as it is; MSVC's needs the
folder of its clang_rt.asan_dynamic-x86_64.dll in the PATH (that of cl.exe).
"""
import glob
import os
import re
import shutil
import signal
import subprocess
import sys
import threading
import zipfile

WINDOWS = os.name == "nt"
EXE, LIB = (".x86_64.exe", "x86_64.dll") if WINDOWS else (".x86_64", "x86_64.so")
TIMEOUT = 900  # seconds: a sanitizer on a virtual machine's software renderer is slow
SIZE = ("640", "480") if WINDOWS else ("320", "240")  # fewer pixels for a virtual machine's software renderer
PORT = "29099"
ROOM = threading.Semaphore(int(os.environ.get("GAMES_JOBS", "100")))

BOTS = "".join(f"addbot {name} 4\n" for name in ("tavion", "desann", "rodian", "gran", "noghri", "alora", "cultist"))
NPCS = {"ja": ("reborn", "stormtrooper", "rockettrooper", "rancor", "saboteur"),
        "jo": ("reborn", "stormtrooper", "shadowtrooper", "atst", "gran")}
MAPS = {"ja": ("yavin1", "t2_rancor", "hoth2"), "jo": ("kejim_post", "artus_detention", "yavin_swamp")}
# the game types by their numbers (gametype_t), the single player's (5) aside, and their maps
MODES = (("ffa", 0, "mp/ffa3"), ("holocron", 1, "mp/ffa1"), ("jedimaster", 2, "mp/ffa2"), ("duel", 3, "mp/duel1"), ("powerduel", 4, "mp/duel6"),
         ("tffa", 6, "mp/ffa5"), ("siege_hoth", 7, "mp/siege_hoth"), ("siege_desert", 7, "mp/siege_desert"),
         ("siege_korriban", 7, "mp/siege_korriban"), ("ctf", 8, "mp/ctf1"), ("cty", 9, "mp/ctf4"))
PROGRAMS = {"ded": ("modernjkded", ["jampgame"]), "mp": ("modernjk", ["cgame", "jampgame", "ui"]),
            "ja": ("modernjk_sp", ["jagame"]), "jo": ("openjo_sp", ["jospgame"])}
SETTINGS = (f"logfile 2 r_displayState 0 r_windowWidth {SIZE[0]} r_windowHeight {SIZE[1]} sensitivity 0 com_maxfps 125 com_maxfpsUnfocused 0 "
            "com_debugSeed 7 in_gamepadRumble 0 s_volume 0 s_musicvolume 0 s_volumeVoice 0 r_picmip 2").split()

# not the project's: the graphics driver and the desktop's libraries keep memory and have threads of their own
LIBRARIES = ("swrast_dri", "vmwgfx_dri", "libgallium", "libLLVM", "libGL", "libEGL", "libdbus", "libfontconfig", "libpulse",
             "libpipewire", "libspa", "libasound", "libwayland", "libdecor", "libgtk", "libglib", "libX11", "libxcb")


def script(program):
    if program.startswith("mpmodes"):
        text = ""
        for _, number, level in MODES[int(program[-1])::3]:
            text += f"g_gametype {number}\nwait 20\ndevmap {level}\nwait 60\n{BOTS}wait 60\nteam {'red' if number > 5 else 'free'}\nwait 200\n"
            text += "wait 1500\n" if number == 7 else ""  # a siege's player enters when the round begins
            text += "togglemenu\nwait 20\n" if number not in (1, 2) else ""  # the menu to join, which these two do not open
            text += "god\ngive all\n" + "".join(f"echo WEAPON {n}\nweapon {n}\nwait 60\n+attack\nwait 100\n-attack\n" for n in (1, 3, 5, 9))
            text += "weapon 1\nwait 60\nsv_saberswitch\nwait 100\ncl_pitchspeed 200\n"
            for vehicle, step in (("swoop_mp", 15), ("tauntaun", 0)):  # boarded by a use from near, looking down at it
                text += f"npc spawn vehicle {vehicle}\nwait 100\n+lookdown\nwait 28\n-lookdown\n+forward\nwait {step}\n-forward\nwait 30\n"
                text += f"+use\nwait 63\n-use\nwait 60\nscreenshot_png {level[3:]}_{vehicle}\n+forward\nwait 100\n+altattack\nwait 60\n-altattack\n"
                text += "+attack\nwait 60\n-attack\n-forward\n+use\nwait 63\n-use\n+lookup\nwait 28\n-lookup\nwait 60\n"
            text += "god\nkill\nwait 300\n"
    elif program in MAPS:
        text = ""
        for level in MAPS[program]:
            text += f"wait 20\ndevmap {level}\nwait 60\ngive all\ngod\nwait 60\n"
            text += "".join(f"npc spawn {name}\nwait 30\n" for name in NPCS[program])
            text += "weapon 1\nwait 30\n+attack\nwait 200\n-attack\nweapon 5\nwait 60\n+attack\nwait 200\n-attack\n"
        text += "load auto\nwait 200\n"
    else:
        command = "map" if program == "ded" else "devmap"
        text = "".join(f"wait 20\n{command} {level}\nwait 60\n{BOTS}wait 900\n" for level in ("mp/ffa3", "mp/ctf5"))
    if program != "ded" and not program.startswith("mpmodes"):
        text += "vid_restart\nwait 100\n"
    return text + "echo PLAYED\nquit\n"


def all_maps(games):
    """Every map of the games' archives, by sessions of eight: {session: maps}."""
    levels = {"mpmaps": set(), "jamaps": set(), "jomaps": set()}
    for game, single in zip(games, ("jamaps", "jomaps")):
        for archive in glob.glob(glob.escape(game) + "/base/assets*.pk3"):
            for name in zipfile.ZipFile(archive).namelist():
                if re.fullmatch(r"maps/.*\.bsp", name, re.IGNORECASE):
                    level = name[5:-4].lower()
                    if not level.startswith("mp/"):
                        levels[single].add(level)
                    elif single == "jamaps":  # Jedi Outcast's multiplayer is not built
                        levels["mpmaps"].add(level)
    return {f"{kind}{i // 8}": sorted(found)[i:i + 8] for kind, found in levels.items() for i in range(0, len(found), 8)}


def environment(home, msvc):
    env = dict(os.environ, SDL_WINDOW_ACTIVATE_WHEN_SHOWN="0", SDL_WINDOW_ACTIVATE_WHEN_RAISED="0")
    with open(home + "/leaks.txt", "w") as file:
        file.write("".join(f"leak:{name}\n" for name in LIBRARIES))
    with open(home + "/threads.txt", "w") as file:
        file.write("".join(f"race:{name}\n" for name in LIBRARIES))
    # on Windows each report would open the symbolizer's console on the screen
    common = f"log_path='{home}/report':symbolize={0 if WINDOWS else 1}"
    env["ASAN_OPTIONS"] = "continue_on_error=2" if msvc else f"{common}:halt_on_error=0"
    env["UBSAN_OPTIONS"] = f"{common}:print_stacktrace=1"
    env["LSAN_OPTIONS"] = f"suppressions='{home}/leaks.txt':print_suppressions=0"
    env["TSAN_OPTIONS"] = f"{common}:suppressions='{home}/threads.txt':ignore_noninstrumented_modules=1:second_deadlock_stack=1"
    return env


def start(bin_dir, home, game, program, text, extra=()):
    """Starts a program in a new home folder of its own, its output in files."""
    exe, modules = PROGRAMS[program]
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(home + "/base")
    for module in modules:
        shutil.copy(f"{bin_dir}/{module}{LIB}", home + "/base")
    for name in (exe, "modernjk_server"):  # the game's defaults, not the settings of the installed game
        open(f"{home}/base/{name}.cfg", "w").close()
    with open(home + "/base/session.cfg", "w", newline="\n") as cfg:
        cfg.write(text)
    command = [os.path.normpath(f"{bin_dir}/{exe}{EXE}")] + (["-maxfds", "512"] if WINDOWS else [])
    command += ["+set", "fs_basepath", game, "+set", "fs_homepath", home]
    for name, value in list(zip(SETTINGS[::2], SETTINGS[1::2])) + list(extra):
        command += ["+set", name, value]
    return subprocess.Popen(command + ["+exec", "session.cfg"], cwd=bin_dir, env=environment(home, "msvc" in bin_dir), stdin=subprocess.DEVNULL,
                            stdout=open(home + "/out.txt", "wb"), stderr=open(home + "/err.txt", "wb"))


def reports(home):
    """The distinct reports of a home folder: what, and the first place of the project's sources it names."""
    found = {}
    for path in glob.glob(home + "/report*") + [home + "/err.txt"]:
        with open(path, encoding="latin-1") as file:
            text = file.read()
        for part in re.split(r"(?m)^(?==+\d+==|WARNING: ThreadSanitizer|\S.*: runtime error: |(?:Direct|Indirect) leak of )", text):
            what = re.match(r"=+\d+==\s?ERROR: (AddressSanitizer: \S+)|WARNING: (ThreadSanitizer: [\w -]+)|"
                            r"(\S+?): (runtime error: .*)|(Direct leak) of \d+ byte", part)
            if what:
                place = next((found for found in re.finditer(r"[\w./\\-]*(?:src|libs)[/\\][\w./\\-]+:\d+", part)
                              if "libsanitizer" not in found[0]), None)
                if what[2]:  # a race is between two places: the project's, when it is one of them
                    place = re.search(r"[\w./\\-]*src[/\\](?:code|codeJK2|codemp|shared)[/\\][\w./\\-]+:\d+", part) or place
                key = next(group for group in (what[1], what[2], what[4], what[5]) if group)
                key = re.sub(r"0x[0-9a-f]+", "X", key)[:120] + " | " + (place[0][-90:] if place else "no place in the project")
                if what[5] and not place:  # the project's own calls end in the engine, which is always named
                    key = "Direct leak | libs/ (a library of the system: no place in the project)"
                found[key] = found.get(key, 0) + 1
    return found


def play(*arguments):
    with ROOM:
        session(*arguments)


def session(program, bin_dir, out, games, results, levels):
    game = games[1] if program.startswith("jo") else games[0]
    if program == "net":
        server_text = f"map mp/ffa3\nwait 60\n{BOTS}wait 6000\necho PLAYED\nquit\n"
        client_text = f"wait 300\nconnect 127.0.0.1:{PORT}\nwait 2500\ndisconnect\nwait 60\necho PLAYED\nquit\n"
        network = [("net_port", PORT), ("dedicated", "1")]
        runs = {"net server": (f"{out}/net_server", start(bin_dir, f"{out}/net_server", game, "ded", server_text, network)),
                "net client": (f"{out}/net_client", start(bin_dir, f"{out}/net_client", game, "mp", client_text))}
    elif program in (mode[0] for mode in MODES):
        _, number, level = next(mode for mode in MODES if mode[0] == program)
        # each tick 10 ms of game, as fast as it is computed (gamestats_cfg.sh's fast mode); a match of a minute
        text = f"map {level}\nwait 60\n{BOTS}addbot reborn 4\nwait 18000\necho PLAYED\nquit\n"
        rules = [("g_gametype", str(number)), ("timelimit", "1"), ("fraglimit", "0"), ("fixedtime", "10"), ("timedemo", "1"), ("sv_cheats", "1")]
        runs = {program: (f"{out}/{program}", start(bin_dir, f"{out}/{program}", game, "ded", text, rules + [("net_enabled", "0")]))}
    elif program in levels:
        text = "".join(f"wait 20\ndevmap {level}\nwait 60\ngod\n" + (BOTS if program.startswith("mp") else "give all\n") + "wait 250\n"
                       for level in levels[program]) + "echo PLAYED\nquit\n"
        runs = {program: (f"{out}/{program}", start(bin_dir, f"{out}/{program}", game, program[:2], text, [("net_enabled", "0")]))}
    else:
        text, exe = script(program), "mp" if program.startswith("mpmodes") else program
        # the rides: 8 ms of game a frame, so that a view turned for a number of frames turns the same on a slow machine
        extra = [("net_enabled", "0")] + ([("fixedtime", "8")] if program.startswith("mpmodes") else [])
        runs = {program: (f"{out}/{program}", start(bin_dir, f"{out}/{program}", game, exe, text, extra))}
    for name, (home, process) in runs.items():
        try:
            end = f"exit {process.wait(TIMEOUT)}"
        except subprocess.TimeoutExpired:
            if not WINDOWS:  # the sanitizer's report then says where the program was
                process.send_signal(signal.SIGSEGV)
                try:
                    process.wait(60)
                except subprocess.TimeoutExpired:
                    pass
            process.kill()
            process.wait()
            end = f"stopped after {TIMEOUT} s"
        try:
            server = os.path.exists(home + "/base/qconsole_server.log")
            with open(home + ("/base/qconsole_server.log" if server else "/base/qconsole.log"), encoding="latin-1") as file:
                log = file.read()
        except OSError:
            log = ""
        played = re.search(r"PLAYED\s*$", log, re.MULTILINE) is not None
        results[name] = (end, played, reports(home), home)
        print(f"{len(results)} ended: {name}, {end}", file=sys.stderr, flush=True)


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    bin_dir, out, *games = (os.path.abspath(path).replace("\\", "/") for path in sys.argv[1:5])
    for game in games:
        if not os.path.isfile(game + "/base/assets0.pk3"):  # the game would stop on an error's box
            sys.exit(f"no base/assets0.pk3 in {game}")
    results = {}
    levels = all_maps(games) if "maps" in sys.argv[5:] else {}
    programs = [name for program in sys.argv[5:] or ("ded", "mp", "ja", "jo")
                for name in {"modes": [mode[0] for mode in MODES], "mpmodes": ["mpmodes0", "mpmodes1", "mpmodes2"],
                             "maps": list(levels)}.get(program, [program])]
    threads = [threading.Thread(target=play, args=(program, bin_dir, out, games, results, levels)) for program in programs]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    bad = 0
    for name, (end, played, found, home) in sorted(results.items()):
        ours = [what for what in found if not re.search(r"(^|[/\\])libs[/\\]", what.split(" | ")[1])]  # not a library's
        good = played and not ours and (end == "exit 0" or bool(found))
        bad += not good
        print(f"{'ok  ' if good else 'FAIL'} {name}: {end}, {'played to the end' if played else 'NOT played to the end'}, "
              f"{len(ours)} distinct reports, {len(found) - len(ours)} of the libraries" + ("" if good else f" ({home})"))
        for what, count in sorted(found.items(), key=lambda item: -item[1])[:40]:
            print(f"       {count} x {what}")
    sys.exit(bad)


if __name__ == "__main__":
    main()
