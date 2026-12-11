"""The single player's tick, commands and frames, and the saber's hits, two builds against each other (step 33 part 6,
decision 75's fifth step), from the measuring patches' files: tick_<build>_<game>_<kind>_<round>.txt (tick|cmd|draw <time> <us>), builds base, head or new, kinds fight, saber or arena,
and dmg_<...>.txt (dmg <level.time> <attacker> <target> <damage> <hit location>).

Usage: sp_tick.py <folder>  Keeps each run's play (its last <seconds> - 0.5 s by the server's time: 60 for a fight, 30
for a saber session), prints per game, kind and build: the tick's, the player's command's and the cgame's frame's
microseconds (mean, p50, p95, the runs' means' spread), and the saber's hits a minute (the player's on others, the
others' on the player, the others' on each other) with their damage, summed over the runs.

Its files are written by the temporary code sp_tick_patch.py and sp_saber_patch.py (beside it) put into a tree, the
sessions run by sp_session.sh with FAST=1 (progress/step-33-prediction.md, section 17.9).
"""
import pathlib
import re
import statistics
import sys

folder = pathlib.Path(sys.argv[1])


def pct(values, p):
    s = sorted(values)
    return s[min(len(s) - 1, int(p / 100 * len(s)))] if s else float("nan")


runs = {}
for path in sorted(folder.glob("tick_*.txt")):
    m = re.match(r"tick_(base|head|new)_(ja|jo)_(fight|saber|arena)_(\d+)\.txt", path.name)
    if not m:
        continue
    build, game, kind, _ = m.groups()
    secs = 30 if kind == "saber" else 60
    rows = [line.split() for line in path.read_text().splitlines() if line.strip()]
    ticks = [(int(t), float(us)) for w, t, us in rows if w == "tick"]
    if not ticks:
        continue
    end = ticks[-1][0] - 500
    start = end - secs * 1000
    keep = {w: [float(us) for x, t, us in rows if x == w and start <= int(t) <= end] for w in ("tick", "cmd", "draw")}
    hits = {"player on others": [0, 0], "others on player": [0, 0], "others on others": [0, 0]}
    dmg = folder / path.name.replace("tick_", "dmg_")
    if dmg.exists():
        for line in dmg.read_text().splitlines():
            w = line.split()
            if len(w) < 6 or not start <= int(w[1]) <= end:
                continue
            attacker, target, damage = int(w[2]), int(w[3]), int(w[4])
            key = "player on others" if attacker == 0 else "others on player" if target == 0 else "others on others"
            hits[key][0] += 1
            hits[key][1] += damage
    runs.setdefault((game, kind, build), []).append((keep, hits, secs))

for (game, kind, build), items in sorted(runs.items()):
    print(f"== {game} {kind} {build}: {len(items)} runs")
    for w in ("tick", "cmd", "draw"):
        values = [v for keep, _, _ in items for v in keep[w]]
        means = [statistics.mean(keep[w]) for keep, _, _ in items if keep[w]]
        if values:
            print(f"  {w}: {len(values)} samples, mean {statistics.mean(values):.1f} us, p50 {pct(values, 50):.1f}, p95 {pct(values, 95):.1f},"
                  f" runs' means {min(means):.1f} to {max(means):.1f}")
    minutes = sum(secs for _, _, secs in items) / 60
    for key in ("player on others", "others on player", "others on others"):
        n = sum(h[key][0] for _, h, _ in items)
        d = sum(h[key][1] for _, h, _ in items)
        per_run = [h[key][0] for _, h, _ in items]
        print(f"  saber hits {key}: {n / minutes:.1f} a minute (runs {per_run}), damage {d / minutes:.1f} a minute")
