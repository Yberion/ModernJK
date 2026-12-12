#!/usr/bin/env python3
"""Compares the entities a client drew with the server's: the movers, the missiles, the items, the bodies and the others
that move, neither players nor NPCs (pose_cmp.py compares those).

The server's command enttruth writes enttruth.txt: at the end of each tick, every entity sent to the clients that moves or
carries an event, as the server has it for its hits; the cgame's command entdrawn writes entdrawn.txt: every such entity
at each drawn frame, at the frame's time (cg.time), and every event the cgame plays. Both are written in the game folder
of the home path. Lines:

  t <tick> <entity> <type> <owner> <weapon> <origin x y z> <angles x y z> <trajectory type> <event> <trajectory time>
  d <time> <entity> <type> <origin x y z> <angles x y z>
  e <time> <snapshot time> <entity> <event> <origin x y z>

A drawn frame at a time between two ticks is compared with the server's state at the last tick before it, which the
server keeps until its next tick (the movers, the missiles and the items move at each tick, so their place steps every
10 ms); a drawn entity added twice in a frame (a portal's view) counts once. Printed, for each type: the frames compared and
the distribution of the distance (mean, median, 95th and 99th percentiles, largest), the largest speed seen, and for the
movers the angles' difference (the only angles the server's hits use: a body and a missile are boxes there). A saber in
flight (a general entity or a missile with the saber's weapon) is left out: its hits are its blades', which pose_cmp.py
compares. For the missiles that hit something
(EV_MISSILE_HIT on a body, EV_MISSILE_MISS and EV_MISSILE_MISS_METAL elsewhere, at the server's impact point, counted
apart) and for each change of a missile's
trajectory (a bounce, a deflection by a saber: its trajectory's time changes, from the place the server has it there):
how far and how long the client drew it past that place on the path before it, and the explosion's place and time. For the new missiles: the time from
the server's tick that launched each to the first frame that draws it, its distance from the launch point then, and for
the local player's own the time from its predicted shot (EV_FIRE_WEAPON, EV_ALT_FIRE).

Usage: ent_cmp.py <enttruth.txt> <entdrawn.txt> [bg_public.h, for the names] [the local player's number, 0]
"""
import math
import re
import sys
from collections import defaultdict

TICK = 10
TYPES = ['general', 'player', 'item', 'missile', 'special', 'holocron', 'mover', 'beam', 'portal', 'speaker', 'push trigger',
         'teleport trigger', 'invisible', 'npc', 'team', 'body', 'terrain', 'fx', 'event']
GENERAL, MISSILE, MOVER = 0, 3, 6
WP_SABER = 3


def event_names(path):
    """the entity_event_t enumeration's names, in order"""
    names = []
    try:
        text = open(path, encoding='ascii', errors='replace').read()
    except OSError:
        return names
    body = re.search(r'enum class entity_event_t \{(.*?)\n\};', text, re.S)
    for line in body.group(1).splitlines() if body else []:
        m = re.match(r'\s*(EV_\w+)', re.sub(r'//.*', '', line))
        if m:
            names.append(m.group(1))
    return names


def angle_diff(a, b):
    return (a - b + 180.0) % 360.0 - 180.0


def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


def stats(values, unit='frames'):
    if not values:
        return 'none'
    v = sorted(values)
    n = len(v)
    return '{} {}: mean {:.3f}, median {:.3f}, p95 {:.3f}, p99 {:.3f}, max {:.3f}'.format(n, unit, sum(v) / n, v[n // 2], v[min(n - 1, int(n * 0.95))],
                                                                                      v[min(n - 1, int(n * 0.99))], v[-1])


def read(truth_path, drawn_path):
    truth = defaultdict(dict)  # entity -> tick -> (type, owner, weapon, origin, angles, trajectory type, event, trajectory time)
    with open(truth_path, encoding='ascii', errors='replace') as f:
        for line in f:
            w = line.split()
            if len(w) == 15 and w[0] == 't':
                truth[int(w[2])][int(w[1])] = (int(w[3]), int(w[4]), int(w[5]), tuple(map(float, w[6:9])), tuple(map(float, w[9:12])), int(w[12]),
                                               int(w[13]), int(w[14]))
    drawn = defaultdict(list)  # entity -> [(time, type, origin, angles)]
    events = defaultdict(list)  # entity -> [(time, snapshot time, event, origin)]
    with open(drawn_path, encoding='ascii', errors='replace') as f:
        for line in f:
            w = line.split()
            if len(w) == 10 and w[0] == 'd':
                frames = drawn[int(w[2])]
                if frames and frames[-1][0] == int(w[1]):  # added twice in a frame (a portal's view): once
                    continue
                frames.append((int(w[1]), int(w[3]), tuple(map(float, w[4:7])), tuple(map(float, w[7:10]))))
            elif len(w) == 8 and w[0] == 'e':
                events[int(w[3])].append((int(w[1]), int(w[2]), int(w[4]), tuple(map(float, w[5:8]))))
    return truth, drawn, events


def lives(ticks):
    """an entity's missile lives: runs of consecutive ticks as a missile, each with the tick after it (its impact or
    its end)"""
    out, run = [], []
    for t in sorted(ticks):
        if ticks[t][0] == MISSILE and run and t == run[-1] + TICK:
            run.append(t)
        elif ticks[t][0] == MISSILE:
            if run:
                out.append(run)
            run = [t]
        elif run:
            out.append(run)
            run = []
    if run:
        out.append(run)
    return out


def places(truth, drawn):
    """the drawn places against the server's at the last tick before each frame"""
    pos, ang, speed, unmatched = defaultdict(list), defaultdict(list), defaultdict(float), defaultdict(int)
    for ent, frames in drawn.items():
        ticks = truth.get(ent, {})
        for t, typ, origin, angles in frames:
            tick = t // TICK * TICK
            s = ticks.get(tick)
            if not s or s[0] != typ:
                unmatched[typ] += 1
                continue
            if typ in (GENERAL, MISSILE) and s[2] == WP_SABER:  # a saber in flight: its hits are its blades' (pose_cmp.py), not its place
                continue
            pos[typ].append(dist(origin, s[3]))
            if typ == MOVER:  # the only angles the server's hits use (a brush model turned); a body is a box, a missile a box
                ang[typ].append(max(abs(angle_diff(a, b)) for a, b in zip(angles, s[4])))
            before = ticks.get(tick - 50)
            if before and before[0] == typ:
                speed[typ] = max(speed[typ], dist(s[3], before[3]) / 0.05)
    print('the drawn places against the server\'s at the last tick (units, degrees):')
    for typ in sorted(set(pos) | set(unmatched)):
        print('  {} ({} frames without the server\'s state of the same type at that tick)'.format(TYPES[typ] if typ < len(TYPES) else typ, unmatched[typ]))
        print('    place: ' + stats(pos[typ]))
        if typ == MOVER:
            print('    angles: ' + stats(ang[typ]))
        print('    the largest speed: {:.0f} units a second'.format(speed[typ]))


def flight_direction(p, last, frames):
    """the unit direction a missile flew in to its impact p: from the server's last place, else its drawn frames'"""
    d = [pi - li for pi, li in zip(p, last)]
    n = math.sqrt(sum(x * x for x in d))
    if n < 1.0:  # no move before the impact (launched into a wall)
        if len(frames) < 2:
            return None
        d = [b - a for a, b in zip(frames[0][2], frames[-1][2])]
        n = math.sqrt(sum(x * x for x in d)) or 1.0
    return [x / n for x in d]


def past_impact(frames, p, d):
    """how far past the impact p along d the frames drew the missile, and for how long (ms); None if never past"""
    beyond = [(f[0], sum((o - pi) * di for o, pi, di in zip(f[2], p, d))) for f in frames]
    over = [(t, b) for t, b in beyond if b > 0.5]
    if not over:
        return None
    # the time it crossed the impact: between the last frame before and the first past, or from the speed
    before = [(t, b) for t, b in beyond if b <= 0.5 and t < over[0][0]]
    if before:
        (t0, b0), (t1, b1) = before[-1], over[0]
        cross = t0 + (t1 - t0) * (0.5 - b0) / (b1 - b0)
    elif len(over) > 1 and over[-1][0] > over[0][0]:
        v = (over[-1][1] - over[0][1]) / (over[-1][0] - over[0][0])
        cross = over[0][0] - (over[0][1] - 0.5) / v if v > 0 else over[0][0]
    else:
        cross = over[0][0]
    return max(b for _, b in over), over[-1][0] - cross


def turns(run, ticks):
    """the ticks of a missile's life where its trajectory started again (a bounce, a deflection by a saber, a homing
    rocket's turn)"""
    return [t for p, t in zip(run, run[1:]) if ticks[t][7] != ticks[p][7]]


def missiles(truth, drawn, events, hits, body, fires, local):
    """the missiles: drawn past their impact and past each change of their trajectory, the explosion; the new ones"""
    kinds = ('impact on a body', 'impact elsewhere', 'trajectory change')  # EV_MISSILE_HIT, EV_MISSILE_MISS and _METAL, a new trajectory
    past = {k: ([], []) for k in kinds}  # kind -> (the largest distances past, the times past)
    counts = {k: [0, 0] for k in kinds}  # kind -> [drawn, all]
    by_weapon = defaultdict(lambda: [0, 0, 0.0])  # (kind, weapon) -> [drawn, drawn past, the largest distance]
    exp_off, exp_late, first_ms, first_off, own_ms = [], [], [], [], []
    for ent, ticks in truth.items():
        frames = [f for f in drawn.get(ent, []) if f[1] == MISSILE]
        for run in lives(ticks):
            start, end = run[0], run[-1]
            if ticks[start][2] == WP_SABER:  # a saber thrown: its blades (pose_cmp.py)
                continue
            mine = [f for f in frames if start <= f[0] < end + 2 * TICK]
            if mine:  # the first frame that draws it
                first_ms.append(mine[0][0] - start)
                first_off.append(dist(mine[0][2], ticks[start][3]))
                shots = [e for e in events.get(local, []) if e[2] in fires and mine[0][0] - 300 <= e[0] <= mine[0][0]]
                if ticks[start][1] == local and shots:
                    own_ms.append(mine[0][0] - shots[-1][0])
            # each place where the server's path ends or starts again, with the frames drawn on the path before it
            cuts = [(t, ticks[t][3], kinds[2]) for t in turns(run, ticks)]
            impact = ticks.get(end + TICK)
            if impact and impact[6] in hits:
                cuts.append((end + TICK, impact[3], kinds[0] if impact[6] == body else kinds[1]))
                booms = [e for e in events.get(ent, []) if e[2] in hits and e[1] >= end]
                if booms:
                    exp_off.append(dist(booms[0][3], impact[3]))
                    exp_late.append(booms[0][0] - (end + TICK))
            begin = start
            for cut, p, kind in cuts:
                old = [f for f in mine if begin <= f[0] < cut]
                begin = cut
                counts[kind][1] += 1
                d = flight_direction(p, ticks[cut - TICK][3], old) if old else None
                if d is None:
                    continue
                counts[kind][0] += 1
                weapon = by_weapon[(kind, ticks[start][2])]
                weapon[0] += 1
                drawn_past = past_impact(old, p, d)
                if drawn_past:
                    weapon[1] += 1
                    weapon[2] = max(weapon[2], drawn_past[0])
                    past[kind][0].append(drawn_past[0])
                    past[kind][1].append(drawn_past[1])
    for kind in kinds:
        print('the missiles, {}: {}, {} of them drawn'.format(kind, counts[kind][1], counts[kind][0]))
        print('  drawn past it: {}'.format(len(past[kind][0])))
        print('    the largest distance past it: ' + stats(past[kind][0], 'cases'))
        print('    the time from crossing it to the last frame past it (ms): ' + stats(past[kind][1], 'cases'))
        print('    by weapon (drawn, drawn past, the largest distance): ' +
              ', '.join('{} {} {} {:.1f}'.format(w, a, b, c) for (k, w), (a, b, c) in sorted(by_weapon.items()) if k == kind))
    print('the explosions drawn, their place against the impact: ' + stats(exp_off, 'explosions'))
    print('the explosions drawn, their time after the impact\'s tick (ms): ' + stats(exp_late, 'explosions'))
    print('the new missiles drawn:')
    print('  the first frame after the launch\'s tick (ms): ' + stats(first_ms, 'missiles'))
    print('  the first frame\'s distance from the launch point: ' + stats(first_off, 'missiles'))
    print('  the local player\'s, the first frame after its predicted shot (ms): ' + stats(own_ms, 'missiles'))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    names = event_names(sys.argv[3] if len(sys.argv) > 3 else 'src/codemp/game/bg_public.h')
    local = int(sys.argv[4]) if len(sys.argv) > 4 else 0

    def ev(name):
        return names.index(name) if name in names else -1

    truth, drawn, events = read(sys.argv[1], sys.argv[2])
    places(truth, drawn)
    missiles(truth, drawn, events, {ev('EV_MISSILE_HIT'), ev('EV_MISSILE_MISS'), ev('EV_MISSILE_MISS_METAL')}, ev('EV_MISSILE_HIT'), {ev('EV_FIRE_WEAPON'), ev('EV_ALT_FIRE')},
             local)


main()
