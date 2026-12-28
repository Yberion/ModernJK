"""Profiles the clients with samply (Windows, ETW; it asks for the administrator's rights), or only times them.

Each scene plays its images back to back (timedemo), silent, at 1920 by 1080 in a window that does not take the focus:
  ffa3, ctf2  step 25's demos (build/renderbench/demos), the defaults; ffa3_most  multisampling 8, the dynamic glow,
  trilinear filtering; ja, jo  t2_rancor and yavin_swamp with two NPCs
A build with symbols first, in a folder of its own:
  cmake --preset windows-clang-release -B build/prof-client -DCMAKE_CXX_FLAGS="-g -gcodeview" -DCMAKE_C_FLAGS="-g -gcodeview"
        -DCMAKE_EXE_LINKER_FLAGS=-Wl,--pdb= -DCMAKE_SHARED_LINKER_FLAGS=-Wl,--pdb= -DCMAKE_MODULE_LINKER_FLAGS=-Wl,--pdb=
  cmake --build build/prof-client
usage: python client_profile.py <bin folder> <work folder> <samply.exe, or "time"> [scene ...]
Then client_split.py on each scene's profile.json.gz. "time" runs the same scenes without the profiler, which slows the
game by up to two fifths, and prints the demos' images a second. Nothing else must run on the machine."""
import os
import shutil
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "..", "..")).replace("\\", "/")
sys.path.insert(0, ROOT + "/docs/modernization/tools/sanitizers")
import games  # noqa: E402

XPERF = r"C:\Program Files (x86)\Windows Kits\10\Windows Performance Toolkit"
COMMON = [("r_windowWidth", "1920"), ("r_windowHeight", "1080"), ("r_picmip", "0"), ("s_initsound", "0"), ("timedemo", "1"), ("fixedtime", "8"),
          ("sv_master1", ""), ("sv_master2", "")]
MOST = [("r_ext_multisample", "8"), ("r_DynamicGlow", "1"), ("r_textureMode", "GL_LINEAR_MIPMAP_LINEAR")]
DEMO = "set nextdemo quit\ndemo {}\n"
LEVEL = "wait 60\ndevmap {}\nwait 300\nnpc spawn reborn\nnpc spawn stormtrooper\nwait 6000\nquit\n"
SCENES = {"ffa3": ("mp", DEMO.format("bench_ffa3"), []), "ffa3_most": ("mp", DEMO.format("bench_ffa3"), MOST), "ctf2": ("mp", DEMO.format("bench_ctf2"), []),
          "ja": ("ja", LEVEL.format("t2_rancor"), []), "jo": ("jo", LEVEL.format("yavin_swamp"), [])}


def main():
    bin_dir, out, samply = (os.path.abspath(path).replace("\\", "/") if path != "time" else None for path in sys.argv[1:4])
    os.environ["PATH"] = XPERF + os.pathsep + os.environ["PATH"]
    popen = subprocess.Popen
    for name in sys.argv[4:] or SCENES:
        program, script, settings = SCENES[name]
        home = f"{out}/{name}"

        def started(command, home=home, **options):  # the home folder is made: the demos go in it before the program starts
            shutil.copytree(ROOT + "/build/renderbench/demos", home + "/base/demos")
            if samply:
                command = [samply, "record", "--save-only", "--unstable-presymbolicate", "-r", "4000", "-o", home + "/profile.json.gz", "--"] + command
            return popen(command, **options)

        games.subprocess.Popen = started
        process = games.start(bin_dir, home, f"{ROOT}/build/gamedata/{'jo' if program == 'jo' else 'ja'}", program, script, COMMON + settings)
        games.subprocess.Popen = popen
        code = process.wait(timeout=150)
        with open(home + "/base/qconsole.log", encoding="latin-1") as log:
            print(name, "exit", code, *[line.strip()[20:] for line in log if " fps" in line])


main()
