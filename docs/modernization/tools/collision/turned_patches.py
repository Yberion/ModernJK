"""The patches (surface type 2) of each turning brush model (func_rotating, func_pendulum), and their shaders' contents.
usage: python -I turned_patches.py <map list>..."""
import re
import struct
import sys

LUMP_ENTITIES, LUMP_SHADERS, LUMP_MODELS, LUMP_SURFACES = 0, 1, 7, 13


def records(data, lump_index, fmt):
    ofs, length = struct.unpack_from("<ii", data, 8 + 8 * lump_index)
    size = struct.calcsize(fmt)
    return [struct.unpack_from(fmt, data, ofs + i * size) for i in range(length // size)]


for listing in sys.argv[1:]:
    for path in open(listing).read().split():
        data = open(path, "rb").read()
        shaders = records(data, LUMP_SHADERS, "<64sii")
        models = records(data, LUMP_MODELS, "<6f4i")
        surfaces = records(data, LUMP_SURFACES, "<7i120x")  # dsurface_t: 148 bytes, the first 7 ints read
        ofs, length = struct.unpack_from("<ii", data, 8 + 8 * LUMP_ENTITIES)
        text = data[ofs:ofs + length].decode("latin-1")
        for block in re.findall(r"\{([^{}]*)\}", text):
            e = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', block))
            if e.get("classname") not in ("func_rotating", "func_pendulum") or not e.get("model", "").startswith("*"):
                continue
            m = models[int(e["model"][1:])]
            patches = [s for s in surfaces[m[6]:m[6] + m[7]] if s[2] == 2]
            solid = [s for s in patches if shaders[s[0]][2] & 1]
            print(f"{path.split('maps/')[-1]} {e['model']}: brushes {m[9]}, surfaces {m[7]}, patches {len(patches)}, solid patches {len(solid)}")
