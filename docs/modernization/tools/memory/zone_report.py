"""Reads the zone's blocks a session printed (plan step 38, part 0) and sums them up.

The log holds blocks of "ZONETAG <tag> bytes=<n> blocks=<n> calls=<n>" lines, then (since plan step 38's part 2, the
game's own zone_details) "ZONEARENA <arena> reserved=<n>" lines, ended by "ZONESTATS bytes=<n> blocks=<n>
peak=<n> calls=<n> msec=<n>", each after a marker line ("ZONE client", "ZONE server", "ZONE client after vid_restart")
or, without markers, in the order printed (the single player's sessions). The blocks come in pairs, the first at the
half of a map's play (or before the single player's moves) and the second at its end: the allocations between the two
of a pair, divided by the milliseconds between them, give each tag's rate in play.

usage: python -I zone_report.py <qconsole.log> [label...]   (one label per pair, the maps' names; else numbers)
"""
import re
import sys
from collections import defaultdict

TAG = re.compile(r"ZONETAG (\S+) bytes=(-?\d+) blocks=(-?\d+) calls=(\d+)")
ARENA = re.compile(r"ZONEARENA (\S+) reserved=(\d+)")
STATS = re.compile(r"ZONESTATS bytes=(-?\d+) blocks=(-?\d+) peak=(-?\d+) calls=(\d+) msec=(-?\d+)")
MARK = re.compile(r"ZONE (client after vid_restart|client|server)\s*$")


def read_blocks(path):
    """Returns the blocks per source: {source: [ {tags: {tag: (bytes, blocks, calls)}, arenas: {arena: reserved},
    stats: (...)} ]}."""
    blocks = defaultdict(list)
    source = "client"
    tags = {}
    arenas = {}
    with open(path, encoding="latin-1") as log:
        for line in log:
            line = line.rstrip("\r\n")
            mark = MARK.search(line)
            if mark:
                source = mark.group(1)
                continue
            tag = TAG.search(line)
            if tag:
                tags[tag.group(1)] = tuple(int(v) for v in tag.groups()[1:])
                continue
            arena = ARENA.search(line)
            if arena:
                arenas[arena.group(1)] = int(arena.group(2))
                continue
            stats = STATS.search(line)
            if stats:
                blocks[source].append({"tags": tags, "arenas": arenas, "stats": tuple(int(v) for v in stats.groups())})
                tags = {}
                arenas = {}
    return blocks


def mb(n):
    return f"{n / 1048576:.1f}"


def report(source, blocks, labels):
    print(f"\n## {source}\n")
    print("| map | bytes (MB) | blocks | peak (MB) | allocations in play per second |")
    print("|---|---|---|---|---|")
    rates = defaultdict(list)
    for i in range(0, len(blocks) - 1, 2):
        half, end = blocks[i], blocks[i + 1]
        seconds = (end["stats"][4] - half["stats"][4]) / 1000
        label = labels[i // 2] if i // 2 < len(labels) else str(i // 2 + 1)
        total = (end["stats"][3] - half["stats"][3]) / seconds if seconds > 0 else 0
        print(f"| {label} | {mb(end['stats'][0])} | {end['stats'][1]} | {mb(end['stats'][2])} | {total:.0f} |")
        for tag, (_, _, calls) in end["tags"].items():
            before = half["tags"].get(tag, (0, 0, 0))[2]
            if seconds > 0:
                rates[tag].append((calls - before) / seconds)
    if not blocks:
        return
    last = blocks[-1]
    print(f"\nThe tags at the last block (bytes, blocks, allocations since the start, allocations per second in play on average):\n")
    print("| tag | bytes (MB) | blocks | allocations | per second in play |")
    print("|---|---|---|---|---|")
    for tag, (size, count, calls) in sorted(last["tags"].items(), key=lambda kv: -kv[1][0]):
        rate = sum(rates[tag]) / len(rates[tag]) if rates[tag] else 0
        print(f"| {tag} | {mb(size)} | {count} | {calls} | {rate:.1f} |")
    if last["arenas"]:
        print("\nThe arenas' blocks at the last block: " + ", ".join(f"{name} {mb(size)} MB" for name, size in last["arenas"].items()))


def main():
    blocks = read_blocks(sys.argv[1])
    labels = sys.argv[2:]
    for source in ("client", "server"):
        if blocks.get(source):
            report(source, blocks[source], labels)
    restart = blocks.get("client after vid_restart")
    if restart:
        before = blocks["client"][-1]["tags"]
        after = restart[-1]["tags"]
        print("\n## the client after vid_restart (bytes in MB, blocks: before, after)\n")
        print("| tag | before | after |")
        print("|---|---|---|")
        for tag in sorted(set(before) | set(after)):
            b, a = before.get(tag, (0, 0, 0)), after.get(tag, (0, 0, 0))
            if b[:2] != a[:2]:
                print(f"| {tag} | {mb(b[0])}, {b[1]} | {mb(a[0])}, {a[1]} |")


main()
