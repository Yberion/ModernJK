"""The report of alloc_sites.cpp's counts (plan step 38, part 5): the places that allocate, the most calls first, each with
the project's functions that led to it (the standard containers' own code left out).
usage: python -I alloc_sites.py <counts folder> <bin folder> <seconds counted> [least calls a second, 1]
       python -I alloc_sites.py --live <live.txt> <bin folder>: the blocks in use at the end by the session's step they were
       asked for in, the places that left some in every step but the first and the last first"""

import collections
import pathlib
import subprocess
import sys

IMAGE_BASE = 0x140000000, 0x180000000  # the linker's defaults: an executable's, a DLL's


def named(binary, offsets):
    """offset -> its frames, the inlined ones first: (function, file:line)"""
    base = IMAGE_BASE[binary.name.endswith(".dll")]
    frames = {}
    for offset in offsets:  # an address a line, then its frames, then an empty line
        frames[offset] = []
    asked = "\n".join(hex(base + offset - 1) for offset in offsets)
    text = subprocess.run(["llvm-symbolizer", f"--obj={binary}", "--demangle", "--inlines"], input=asked, capture_output=True, text=True, check=True).stdout
    for offset, block in zip(offsets, text.replace("\\", "/").strip().split("\n\n"), strict=True):
        lines = block.splitlines()
        frames[offset] = list(zip(lines[0::2], lines[1::2]))
    return frames


def place(stack, depth=3):
    """the first functions of the project in a stack, else the first of a library"""
    ours = [(function, line) for function, line in stack if "/src/" in line and "/libs/" not in line and "/llvm-mingw" not in line]
    chosen = ours[:depth] or [frame for frame in stack if "/libs/" in frame[1]][:2] or stack[:1]
    return " < ".join(f"{function.split('(')[0].split('<')[0]} {line.split('/src/')[-1].split('/libs/')[-1].rsplit(':', 1)[0]}" for function, line in chosen)


def live(path, binaries):
    names, blocks = [], []
    for line in path.read_text().splitlines():
        if line.startswith("module "):
            names.append(line[7:])
        else:
            step, size, *stack = line.split()
            blocks.append((int(step), int(size), [(int(m), int(o, 16)) for m, o in (frame.split(":") for frame in stack)]))
    frames = {}
    for m, name in enumerate(names):
        offsets = sorted({o for _, _, stack in blocks for n, o in stack if n == m})
        if offsets:
            frames.update({(m, o): found for o, found in named(binaries / name, offsets).items()})
    steps = max(step for step, _, _ in blocks) + 1
    places = collections.defaultdict(lambda: ([0] * steps, [0] * steps))
    for step, size, stack in blocks:
        name = place([frame for at in stack for frame in frames[at]] or [("?", "?")], 5)
        places[name][0][step] += 1
        places[name][1][step] += size
    print("blocks in use at the end, by step 0 to", steps - 1, "| the bytes of the steps between | the place")
    middle = slice(2, steps - 1)
    for name, (numbers, sizes) in sorted(places.items(), key=lambda item: (-sum(n > 0 for n in item[1][0][middle]), -sum(item[1][1][middle]))):
        if any(numbers[middle]):
            print(f"{' '.join(f'{n:5d}' for n in numbers)} | {sum(sizes[middle]):9d} | {name}")


if sys.argv[1] == "--live":
    live(pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]))
    sys.exit()

counts, binaries, seconds = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), float(sys.argv[3])
least = float(sys.argv[4]) if len(sys.argv) > 4 else 1.0
total = 0
for path in sorted(counts.glob("*.txt")):
    stacks = [(int(calls), int(size), [int(offset, 16) for offset in offsets]) for calls, size, *offsets in map(str.split, path.read_text().splitlines())]
    offsets = sorted({offset for _, _, stack in stacks for offset in stack})
    frames = named(binaries / path.stem, offsets) if offsets else {}
    places = collections.defaultdict(lambda: [0, 0])
    for calls, size, stack in stacks:
        name = place([frame for offset in stack for frame in frames[offset]] or [("?", "?")])
        places[name][0] += calls
        places[name][1] += size
    calls = sum(value[0] for value in places.values())
    total += calls
    print(f"\n{path.stem}: {calls / seconds:.0f} a second, {sum(value[1] for value in places.values()) / seconds / 1024:.0f} KB a second")
    for name, (number, size) in sorted(places.items(), key=lambda item: -item[1][0]):
        if number / seconds >= least:
            print(f"{number / seconds:9.1f} a second {size / number:8.0f} bytes each  {name}")
print(f"\ntotal: {total / seconds:.0f} a second")
