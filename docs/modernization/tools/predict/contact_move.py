"""How far each body met by a blade had moved between the contact and the instant it is tested at (plan step 24's
decision 115: a body is tested where it is at the 20 Hz instant, the blade along its path over the 50 ms before).

It reads the lines of a temporary print, added where CheckSaberDamage (src/codemp/game/w_saber.cpp) adds a new victim
of the instant (after `dmgWhen[curVictim] = when;`), and removed once measured:
    Q_Println("TMP33 contact {} {:.2f} {}", level.tickTime, when, trVictimEntityNum);
and the server's poses of the same session (posetruth): the victim's origin at the contact's time (between its two
ticks) against its origin at the instant's tick.

Usage: contact_move.py <qconsole.log> <posetruth.txt>
"""
import math
import re
import sys

import pose_cmp as pc


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    poses, _ = pc.read(sys.argv[2])
    rx = re.compile(r"TMP33 contact (\d+) ([\d.]+) (\d+)")
    moved, ages = [], []
    with open(sys.argv[1], encoding='ascii', errors='replace') as f:
        for line in f:
            m = rx.search(line)
            if not m:
                continue
            tick, when, victim = int(m.group(1)), float(m.group(2)), int(m.group(3))
            s = poses.get(victim)
            a = int(when) // pc.TICK * pc.TICK
            if not s or tick not in s or a not in s or a + pc.TICK not in s:
                continue
            frac = (when - a) / pc.TICK
            at_contact = tuple(x + frac * (y - x) for x, y in zip(s[a][4], s[a + pc.TICK][4]))
            moved.append(math.dist(at_contact, s[tick][4]))
            ages.append(tick - when)
    if not moved:
        sys.exit('no contact found')
    moved.sort()
    ages.sort()
    n = len(moved)
    print(f'{n} contacts: the victim moved since the contact mean {sum(moved) / n:.2f}, median {moved[n // 2]:.2f}, '
          f'p90 {moved[int(n * 0.9)]:.2f}, max {moved[-1]:.2f} units; more than 2 units: {sum(1 for x in moved if x > 2)}, '
          f'more than 6: {sum(1 for x in moved if x > 6)}')
    print(f'  the contact\'s age at the instant: mean {sum(ages) / n:.1f} ms, median {ages[n // 2]:.1f}, max {ages[-1]:.1f}')


if __name__ == '__main__':
    main()
