#!/usr/bin/env python3
"""The movers of single player maps that move by themselves or under a player (func_plat, func_bobbing, func_train,
func_rotating, func_pendulum with a brush model) and the player's start: map, class, size, centre, target name.

Usage: python -I sp_movers.py <pk3> [map name filter]
"""
import re
import struct
import sys
import zipfile

z = zipfile.ZipFile(sys.argv[1])
flt = sys.argv[2] if len(sys.argv) > 2 else ''
for bsp in sorted(n for n in z.namelist() if n.startswith('maps/') and n.endswith('.bsp') and flt in n):
    data = z.read(bsp)

    def lump(i):
        ofs, length = struct.unpack_from('<ii', data, 8 + 8 * i)
        return data[ofs:ofs + length]

    text = lump(0).decode('latin-1')
    models = [struct.unpack_from('<6f4i', lump(7), k * 40) for k in range(len(lump(7)) // 40)]
    start = None
    rows = []
    for block in re.findall(r'\{([^{}]*)\}', text):
        e = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', block))
        c = e.get('classname', '')
        if c == 'info_player_start' and start is None:
            start = e.get('origin', '')
        m = e.get('model', '')
        if not c.startswith(('func_plat', 'func_bobbing', 'func_train', 'func_rotating', 'func_pendulum')) or not m.startswith('*'):
            continue
        mn = models[int(m[1:])]
        size = (mn[3] - mn[0], mn[4] - mn[1], mn[5] - mn[2])
        centre = ((mn[3] + mn[0]) / 2, (mn[4] + mn[1]) / 2, (mn[5] + mn[2]) / 2)
        rows.append(f'  {c:14} size {size[0]:5.0f} {size[1]:5.0f} {size[2]:5.0f}  centre {centre[0]:7.0f} {centre[1]:7.0f} {centre[2]:7.0f}  '
                    f'targetname {e.get("targetname", "-")}  origin {e.get("origin", "-")}')
    if rows:
        print(f'{bsp}  start {start}')
        print('\n'.join(rows))
