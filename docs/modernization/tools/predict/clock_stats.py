#!/usr/bin/env python3
"""The clocks of prediction_session.sh's sessions, one line each: from the scripted part's netstats and svnetstats in
qconsole.log, the drawn delay behind the newest snapshot when it arrives, its jitter and the intervals extrapolated, the
command clock's lead and the input margin on the server, the ticks run without the player's command and the commands
after their tick; from predictmiss.txt, the first prediction's horizon and the position misses of the last and the first
prediction (ticks, largest).

Usage: clock_stats.py <home folder>...
"""
import re
import sys
from pathlib import Path


def last(pattern, text):
    found = re.findall(pattern, text)
    return found[-1] if found else None


def misses(text, first):
    """ticks and largest of the position misses, every cause together"""
    prefix = 'predictmiss: first prediction, position, ' if first else 'predictmiss: position, '
    ticks, largest = 0, 0.0
    for m in re.finditer(re.escape(prefix) + r'[^:]+: (\d+) ticks, mean [\d.]+ units, max ([\d.]+)', text):
        ticks += int(m.group(1))
        largest = max(largest, float(m.group(2)))
    return ticks, largest


print('session | delay ms | jitter ms | extrapolated | cmd lead ms | margin mean / lowest ms | late | ticks without cmd | horizon | misses last | misses first')
for home in sys.argv[1:]:
    log = (Path(home) / 'base' / 'qconsole.log').read_text(encoding='utf-8', errors='replace')
    interp = last(r'interpolation: ([\d.]+) ms behind the newest snapshot when it arrives, jitter (\d+) ms, (\d+) of (\d+) intervals', log)
    cmd = last(r'command clock: (-?\d+) ms ahead of the drawn time', log)
    sv = last(r' 0 [^:]*: .*?ticks run with their command (\d+), without one (\d+), (\d+) commands after their tick; input margin: mean (-?[\d.]+) ms, lowest (-?\d+) ms', log)
    pm_path = Path(home) / 'base' / 'predictmiss.txt'
    pm = pm_path.read_text(encoding='utf-8', errors='replace') if pm_path.exists() else ''
    horizon = last(r'first prediction of each tick: \d+ ticks compared, ([\d.]+) ticks from its snapshot', pm)
    ml, mf = misses(pm, False), misses(pm, True)
    row = [Path(home).name]
    row += [interp[0], interp[1], f'{interp[2]} of {interp[3]}'] if interp else ['-'] * 3
    row += [cmd or '-']
    row += [f'{sv[3]} / {sv[4]}', sv[2], f'{sv[1]} of {int(sv[0]) + int(sv[1])}'] if sv else ['-'] * 3
    row += [horizon or '-', f'{ml[0]}, {ml[1]:.2f}', f'{mf[0]}, {mf[1]:.2f}']
    print(' | '.join(row))
