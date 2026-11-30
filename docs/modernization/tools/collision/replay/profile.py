"""profile.py <samples.txt> <collision_replay.exe> [rows]: the samples of collision_replay --profile counted by function
(the innermost, inlined ones included) and by source line, with llvm-symbolizer on a build with line tables
(-gline-tables-only). Prints the shares, largest first."""
import collections
import subprocess
import sys

samples_path, exe = sys.argv[1], sys.argv[2]
rows = int(sys.argv[3]) if len(sys.argv) > 3 else 30

addresses = [int(line, 16) for line in open(samples_path) if line.strip()]
unique = sorted(set(addresses))
out = subprocess.run(["llvm-symbolizer", "--obj=" + exe, "--functions=short", "--demangle", "--inlining"],
                     input="\n".join(hex(a) for a in unique) + "\n", capture_output=True, text=True).stdout
blocks = out.strip("\n").split("\n\n")
frames = {}
for address, block in zip(unique, blocks):
    lines = block.split("\n")
    frames[address] = [(lines[i], lines[i + 1]) for i in range(0, len(lines) - 1, 2)]  # innermost first

count = collections.Counter(addresses)
total = len(addresses)
by_function = collections.Counter()
by_caller = collections.Counter()
by_line = collections.Counter()
for address, n in count.items():
    chain = frames.get(address) or [("??", "??:0")]
    function, place = chain[0]
    by_function[function] += n
    caller = chain[1][0] if len(chain) > 1 else "-"
    by_caller[f"{function}  <  {caller}"] += n
    file_line = place.rsplit(":", 1)[0] if place.count(":") > 1 else place
    by_line[f"{file_line.replace(chr(92), '/').split('/src/')[-1]}  {function}"] += n

print(f"{total} samples")
for title, counter in (("innermost function", by_function), ("function < caller", by_caller), ("line", by_line)):
    print(f"\nby {title}:")
    for key, n in counter.most_common(rows):
        print(f"  {100.0 * n / total:5.1f} %  {key}")
