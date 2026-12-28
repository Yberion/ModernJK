"""Splits a client's processor time, from a samply profile (client_profile.py), into the game, the renderer, the graphics
driver and the waits for the graphics card. Each sample of the main thread under Com_Frame goes to the first that fits:
  swap      the image given to the window (Platform_Present), and the wait between two frames
  loading   a map or a demo loading, the weather's table made at a map's first image
  wait      the driver called to wait for the card: glFinish (the dynamic glow, the swap after a flare), glReadPixels (the
            flares); the only one whose samples asleep count too
  driver    the graphics driver or the OpenGL library in the stack, whatever they call
  ghoul2    the renderer's module entered by a Ghoul2 call of the game, not by the drawing
  renderer  the renderer's module
  game      the rest: the engine, the modules, the sound, the collision, the server
Only the shares are to be read: the profiler slows the game.
usage: python -I client_split.py <profile.json.gz> <profile.json.syms.json> <start of the process's name> [functions shown]"""
import bisect
import collections
import gzip
import json
import sys

with gzip.open(sys.argv[1]) as file:
    PROFILE = json.load(file)
with open(sys.argv[2], encoding="utf-8") as file:
    SYMBOLS = json.load(file)
SHOWN = int(sys.argv[4]) if len(sys.argv) > 4 else 5
LIBS = PROFILE["libs"]
NAMES = {lib["debug_name"]: sorted((entry["rva"], entry["size"], SYMBOLS["string_table"][entry["symbol"]]) for entry in lib["symbol_table"])
         for lib in SYMBOLS["data"]}
DRIVERS = ("nvoglv", "opengl32", "nvgpucomp", "atio", "ig9", "ig1")
LOADING = ("CL_PlayDemo_f", "CL_InitCGame", "CL_StartHunkUsers", "CL_FlushMemory", "SV_SpawnServer", "CL_Shutdown", "Com_Shutdown", "COutside::Cache")
WAITS = ("RB_SurfaceFlare", "RB_DrawSurfs", "RB_SwapBuffers", "RB_TestFlare", "CardWait")
KINDS = ("game", "ghoul2", "renderer", "driver", "wait")


def frames_of(thread):
    """Per frame of the thread: the library, in lower case, and the function."""
    frames, functions = thread["frameTable"], thread["funcTable"]
    named = []
    for index in range(frames["length"]):
        resource = functions["resource"][frames["func"][index]]
        lib = thread["resourceTable"]["lib"][resource] if resource is not None and resource >= 0 else None
        if lib is None:
            named.append(("?", "?"))
            continue
        rows, address, name = NAMES.get(LIBS[lib].get("debugName")), frames["address"][index], ""
        at = bisect.bisect_right(rows, (address, 1 << 62, "")) - 1 if rows and address >= 0 else -1
        if at >= 0 and rows[at][0] <= address < rows[at][0] + max(rows[at][1], 1):
            name = rows[at][2].split("(")[0]
        named.append((LIBS[lib].get("name", "?").lower(), name))
    return named


def samples_of(thread):
    """The thread's samples: the stack from the root to the leaf, the weight, whether the processor was at work."""
    named, table, samples, known = frames_of(thread), thread["stackTable"], thread["samples"], {None: ()}
    weights = samples.get("weight") or [1] * samples["length"]
    work = samples.get("threadCPUDelta") or [1] * samples["length"]
    for stack, weight, busy in zip(samples["stack"], weights, work):
        chain, at = [], stack
        while at not in known:
            chain.append((at, named[table["frame"][at]]))
            at = table["prefix"][at]
        for index, frame in reversed(chain):
            known[index] = known[table["prefix"][index]] + (frame,)
        yield known[stack], weight or 1, bool(busy)


def kind_of(stack):
    """What a stack is at, and the function it is told by."""
    names = [name for _, name in stack]
    if any(name.startswith(("Platform_Present", "Sys_WaitUntil", "Sys_SleepUntil")) for name in names):
        return "swap", ""
    if any(name.startswith(LOADING) for name in names):
        return "loading", ""
    driver = next((index for index, (lib, _) in enumerate(stack) if lib.startswith(DRIVERS)), None)
    if driver is not None:
        caller = names[driver - 1] or stack[driver - 1][0]
        return "wait" if caller.startswith(WAITS) or names[driver].startswith(("glFinish", "glReadPixels")) else "driver", "called by " + caller
    inside = next((index for index, (lib, _) in enumerate(stack) if "vanilla" in lib), None)
    if inside is None:
        return "game", names[-1] or stack[-1][0]
    drawing = any(name.startswith(("RE_RenderScene", "RE_EndFrame", "RE_BeginFrame")) for name in names)
    return "ghoul2" if not drawing and any("G2" in name for name in names[inside:]) else "renderer", names[-1] or stack[-1][0]


def main():
    threads = [thread for thread in PROFILE["threads"] if thread.get("processName", "").lower().startswith(sys.argv[3].lower())]
    count, functions = collections.Counter(), collections.defaultdict(collections.Counter)
    longest = max(threads, key=lambda thread: sum(any(name.startswith("Com_Frame") for _, name in stack) for stack, _, _ in samples_of(thread)))
    for stack, weight, busy in samples_of(longest):
        if any(name.startswith("Com_Frame") for _, name in stack):
            kind, name = kind_of(stack)
            if busy or kind == "wait":
                count[kind] += weight
                functions[kind][name] += weight
    total = sum(count[kind] for kind in KINDS)
    print(f"{total} samples; {count['swap']} in the swap, {count['loading']} loading left out")
    for kind in KINDS:
        print(f"{kind:9}{100 * count[kind] / total:5.1f} %   " + ", ".join(f"{name} {100 * n / total:.1f}" for name, n in functions[kind].most_common(SHOWN)))
    for thread in threads:
        if thread is not longest:
            busy = sum(weight for stack, weight, busy in samples_of(thread) if busy and any(lib.startswith(DRIVERS) for lib, _ in stack))
            if busy > total / 100:
                print(f"a thread of the driver's: {100 * busy / total:.1f} % beside the main thread")


main()
