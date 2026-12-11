#!/usr/bin/env python3
"""Lists the entities of every map in the given pk3 files whose text contains a word (the BSP's entity lump).

Usage: find_ents.py <word> <pk3>...
"""
import re
import struct
import sys
import zipfile

word = sys.argv[1].lower()
for pk3 in sys.argv[2:]:
    with zipfile.ZipFile(pk3) as z:
        for name in z.namelist():
            if not name.lower().endswith('.bsp'):
                continue
            with z.open(name) as f:
                head = f.read(8 + 8)
                ofs, length = struct.unpack('<ii', head[8:16])
                f.read(ofs - 16)
                text = f.read(length).decode('latin1')
            for ent in re.findall(r'\{[^{}]*\}', text):
                if word in ent.lower():
                    fields = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', ent))
                    print(name, {k: fields[k] for k in ('classname', 'NPC_type', 'origin', 'angle', 'targetname', 'spawnflags') if k in fields})
