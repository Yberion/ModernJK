#!/usr/bin/env python3
"""The movers of maps (func_plat, func_door, func_train, func_bobbing, func_pendulum with a brush model) at least 160 units
wide in x and y, wide enough to carry a vehicle: the map, the class, the size, the centre, the target name, the lip and
the height.

Usage: python -I big_movers.py <pk3> <bsp path in the pk3>...
"""
import re
import struct
import sys
import zipfile

z = zipfile.ZipFile(sys.argv[1])
for bsp in sys.argv[2:]:
    data = z.read(bsp)

    def lump(i):
        ofs, length = struct.unpack_from('<ii', data, 8 + 8 * i)
        return data[ofs:ofs + length]

    text = lump(0).decode('latin-1')
    models = [struct.unpack_from('<6f4i', lump(7), k * 40) for k in range(len(lump(7)) // 40)]
    for block in re.findall(r'\{([^{}]*)\}', text):
        e = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', block))
        c = e.get('classname', '')
        m = e.get('model', '')
        if not c.startswith(('func_plat', 'func_door', 'func_train', 'func_bobbing', 'func_pendulum')) or not m.startswith('*'):
            continue
        mn = models[int(m[1:])]
        sx, sy, sz = mn[3] - mn[0], mn[4] - mn[1], mn[5] - mn[2]
        if sx >= 160 and sy >= 160:
            print(bsp, c, f'{sx:.0f}x{sy:.0f}x{sz:.0f}', f'centre {(mn[0] + mn[3]) / 2:.0f} {(mn[1] + mn[4]) / 2:.0f} {(mn[2] + mn[5]) / 2:.0f}',
                  e.get('targetname', ''), e.get('lip', ''), e.get('height', ''))
