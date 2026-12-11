#!/usr/bin/env python3
"""Reads the single player's posedrawn.txt (the cgame's command posedrawn) and prints what each frame draws against the
server's state: its f and e lines. The b lines with the server's origin are the temporary spdrawn.txt's of step 33's
part 6 (before decision 75's third step: the blades the cgame wrote into the server's state); posedrawn.txt's b lines
are compared by pose_cmp.py.

Lines:
  f <real ms> <cg.time> <level.time> <snap time> <next snap time> <interp> <drawn x y z> <server x y z> <server commandTime>
    <snap ps commandTime> <next snap ps commandTime> <newest command's serverTime> <server vx vy> <in_camera> <locked> <pm_type> <forward>
  e <cg.time> <entity> <client> <drawn x y z> <server x y z>
  b <cg.time> <entity> <saber> <blade> <base x y z> <dir x y z> <server origin x y z>

Usage: sp_cmp.py <posedrawn.txt> [tip length, 40]
"""
import math
import sys
from collections import defaultdict

TIP = float(sys.argv[2]) if len(sys.argv) > 2 else 40.0


def pct(v, p):
    if not v:
        return float('nan')
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100.0 * len(v)))]


def row(name, v):
    if not v:
        print(f'{name:44} none')
        return
    print(f'{name:44} n {len(v):6}  mean {sum(v) / len(v):7.2f}  p50 {pct(v, 50):7.2f}  p95 {pct(v, 95):7.2f}  p99 {pct(v, 99):7.2f}  max {max(v):7.2f}')


def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


frames = []
ents = defaultdict(list)    # entity -> [(cg.time, client, drawn, server)]
blades = defaultdict(list)  # (entity, saber, blade) -> [(cg.time, base, dir, server origin)]
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if not w:
            continue
        if w[0] == 'f' and len(w) >= 19:
            frames.append(dict(real=int(w[1]), t=int(w[2]), lt=int(w[3]), snap=int(w[4]), nsnap=int(w[5]), drawn=tuple(map(float, w[7:10])),
                               srv=tuple(map(float, w[10:13])), ct=int(w[13]), cmdt=int(w[16]), v=(float(w[17]), float(w[18])),
                               cam=int(w[19]) if len(w) > 19 else 0))
        elif w[0] == 'e' and len(w) == 10:
            ents[int(w[2])].append((int(w[1]), int(w[3]), tuple(map(float, w[4:7])), tuple(map(float, w[7:10]))))
        elif w[0] == 'b' and len(w) == 14:
            blades[(int(w[2]), int(w[3]), int(w[4]))].append((int(w[1]), tuple(map(float, w[5:8])), tuple(map(float, w[8:11])), tuple(map(float, w[11:14]))))

frames = [fr for fr in frames if not fr['cam']]
print(f'frames {len(frames)}, real time {frames[-1]["real"] - frames[0]["real"]} ms, mean frame {(frames[-1]["real"] - frames[0]["real"]) / max(1, len(frames) - 1):.2f} ms')
row('server ahead of cg.time (level.time - cg.time)', [fr['lt'] - fr['t'] for fr in frames])
row('server player cmdTime behind cg.time', [fr['t'] - fr['ct'] for fr in frames])

# the server's path of the player: commandTime -> origin, and the real time each command was made
path = {}
made = {}  # a command's serverTime -> the real time of the frame that made it
for fr in frames:
    path[fr['ct']] = fr['srv']
    made.setdefault(fr['cmdt'], fr['real'])
times = sorted(path)


def made_at(t):
    """the real time a command of serverTime t was made, interpolated between the made commands"""
    ks = sorted(made)
    lo = max((k for k in ks if k <= t), default=None)
    hi = min((k for k in ks if k >= t), default=None)
    if lo is None or hi is None:
        return None
    if hi == lo:
        return made[lo]
    return made[lo] + (t - lo) / (hi - lo) * (made[hi] - made[lo])


moving = []
gap = []
delay = []
import bisect
for fr in frames:
    speed = math.hypot(*fr['v'])
    if speed < 150:
        continue
    gap.append(dist(fr['drawn'], fr['srv']))
    # where on the server's path the drawn origin lies, over the last 400 ms of commands: the nearest point of a segment
    i1 = bisect.bisect_right(times, fr['ct'])
    i0 = bisect.bisect_left(times, fr['ct'] - 400)
    best = None
    for i in range(i1 - 1, max(i0, 1) - 1, -1):  # the newest first: a tie goes to the newest point
        a, b = path[times[i - 1]], path[times[i]]
        ab = [y - x for x, y in zip(a, b)]
        l2 = sum(x * x for x in ab)
        u = 0.0 if l2 == 0 else max(0.0, min(1.0, sum((p - x) * d for p, x, d in zip(fr['drawn'], a, ab)) / l2))
        q = [x + u * d for x, d in zip(a, ab)]
        dd = dist(q, fr['drawn'])
        if best is None or dd < best[0] - 0.01:
            best = (dd, times[i - 1] + u * (times[i] - times[i - 1]))
    if best is None or best[0] > 4.0:
        continue
    m = made_at(best[1])
    if m is not None:
        delay.append(fr['real'] - m)
row('player drawn - server (units, moving > 150)', gap)
row('player drawn - server (units, every frame)', [dist(fr['drawn'], fr['srv']) for fr in frames])
row('player drawn: real ms since its command made', delay)

# the NPCs and movers: drawn against the server's current place
for client, name in ((1, 'NPC'), (0, 'mover')):
    v = []
    for e, rows in ents.items():
        prev = None
        for t, c, d, s in rows:
            if c != client:
                continue
            if prev is not None and prev[0] < t and dist(prev[1], s) > 0.0:
                v.append(dist(d, s))
            prev = (t, s)
    row(f'{name} drawn - server current (units, moving)', v)

# the temporary spdrawn.txt's b lines (before decision 75's third step): the blades the cgame wrote into the server's state
if blades:
    # each tick traces the blades the frame before it drew (the cgame writes them into the server's state): their age at the
    # tick, the bodies being where the tick has them
    ages = []
    for a, b in zip(frames, frames[1:]):
        if b['lt'] != a['lt']:
            ages.append(b['lt'] - a['t'])
    row('tick time - cg.time of the blades it traces (ms)', ages)

    # the blades the server traces: at each tick, the segment from the last frame drawn before the previous tick to the last
    # frame drawn before this one, the frames between against the chord at the same fraction (the tip at TIP units)
    lt_of = {fr['t']: fr['lt'] for fr in frames}
    for who, name in ((lambda e: e == 0, 'player'), (lambda e: e != 0, 'NPC')):
        devs, chord = [], []
        for (e, s, b), rows in blades.items():
            if not who(e):
                continue
            # the last frame drawn before each tick: the frame before the one whose level.time is new
            last = {}
            for t, base, d, so in rows:
                lt = lt_of.get(t)
                if lt is None:
                    continue
                last[lt] = (t, base, d)  # the server traces this blade at the next tick, lt + 50
            ticks = sorted(last)
            for k in range(1, len(ticks)):
                if ticks[k] - ticks[k - 1] != 50:
                    continue
                t0, b0, d0 = last[ticks[k - 1]]
                t1, b1, d1 = last[ticks[k]]
                tip0 = [x + TIP * y for x, y in zip(b0, d0)]
                tip1 = [x + TIP * y for x, y in zip(b1, d1)]
                chord.append(dist(tip0, tip1))
                for t, base, d, so in rows:
                    if t0 < t < t1:
                        u = (t - t0) / (t1 - t0)
                        tip = [x + TIP * y for x, y in zip(base, d)]
                        lin = [x + u * (y - x) for x, y in zip(tip0, tip1)]
                        devs.append(dist(tip, lin))
        row(f'{name} blade tip: drawn - traced chord', devs)
        row(f'{name} blade tip: chord length per tick', chord)
