"""compose_misc_bsp.py <map.bsp> <out.bsp> [<bspmodel> <x> <y> <z> <angle>]...: a copy of a map's file with misc_bsp
entities added to its entities, each placing a map (its "bspmodel", as "mp/duel3", read from maps/<bspmodel>.bsp) at an
origin, turned by an angle about the vertical, the only turn misc_bsp gives. The entities' lump is written again at the
end of the file, the other lumps left where they are. Without placements, prints the world's bounds (model 0's) of the
map. Example: python -I compose_misc_bsp.py ffa3.bsp ffa3_bsp.bsp mp/duel3 6400 4400 0 90"""
import struct
import sys

LUMP_ENTITIES = 0
LUMP_MODELS = 7


def lump(data, i):
    return struct.unpack_from("<ii", data, 8 + 8 * i)


def world_bounds(data):
    ofs, _ = lump(data, LUMP_MODELS)
    values = struct.unpack_from("<6f", data, ofs)
    return values[:3], values[3:]


def main():
    data = open(sys.argv[1], "rb").read()
    if len(sys.argv) < 4:
        mins, maxs = world_bounds(data)
        print(f"{sys.argv[1]}: model 0 from {mins} to {maxs}")
        return
    ofs, length = lump(data, LUMP_ENTITIES)
    text = data[ofs:ofs + length].rstrip(b"\0")
    args = sys.argv[3:]
    if len(args) % 5 != 0:
        raise SystemExit("each placement: <bspmodel> <x> <y> <z> <angle>")
    for k in range(0, len(args), 5):
        model, x, y, z, angle = args[k:k + 5]
        text += (f'{{\n"classname" "misc_bsp"\n"bspmodel" "{model}"\n"origin" "{x} {y} {z}"\n"angle" "{angle}"\n}}\n').encode()
    text += b"\0"
    out = bytearray(data)
    out += b"\0" * (-len(out) % 4)
    struct.pack_into("<ii", out, 8 + 8 * LUMP_ENTITIES, len(out), len(text))
    out += text
    open(sys.argv[2], "wb").write(out)
    print(f"{sys.argv[2]}: {len(args) // 5} misc_bsp added, {len(out)} bytes")


main()
