"""The brush-model entities of each map whose box (as SV_LinkEntity links it) touches two areas, with whether any of
their brushes is opaque (CONTENTS_OPAQUE): the doors that close an area portal in the multiplayer and Jedi Outcast,
and not in Jedi Academy's single player when none is opaque.
usage: python -I portal_doors.py <map list>..."""
import re
import struct
import sys

CONTENTS_OPAQUE = 0x8000
LUMP_ENTITIES, LUMP_SHADERS, LUMP_PLANES, LUMP_NODES, LUMP_LEAFS, LUMP_MODELS, LUMP_BRUSHES = 0, 1, 2, 3, 4, 7, 8


def lumps(data):
    ident, version = struct.unpack_from("<4si", data, 0)
    assert ident == b"RBSP", ident
    return [struct.unpack_from("<ii", data, 8 + 8 * i) for i in range(18)]


def records(data, lump, fmt):
    ofs, length = lump
    size = struct.calcsize(fmt)
    return [struct.unpack_from(fmt, data, ofs + i * size) for i in range(length // size)]


def entities(text):
    for block in re.findall(r"\{([^{}]*)\}", text):
        yield dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', block))


def box_leaves(nodes, planes, mins, maxs, num, out):
    while num >= 0:
        plane_num, front, back = nodes[num][0], nodes[num][1], nodes[num][2]
        nx, ny, nz, dist = planes[plane_num]
        n = (nx, ny, nz)
        near = sum(n[i] * (mins[i] if n[i] > 0 else maxs[i]) for i in range(3))
        far = sum(n[i] * (maxs[i] if n[i] > 0 else mins[i]) for i in range(3))
        if near >= dist:
            num = front
        elif far < dist:
            num = back
        else:
            box_leaves(nodes, planes, mins, maxs, front, out)
            num = back
    out.append(-1 - num)


def main():
    total = 0
    for listing in sys.argv[1:]:
        for path in open(listing).read().split():
            data = open(path, "rb").read()
            lp = lumps(data)
            shaders = records(data, lp[LUMP_SHADERS], "<64sii")
            planes = records(data, lp[LUMP_PLANES], "<4f")
            nodes = records(data, lp[LUMP_NODES], "<3i6i")
            leafs = records(data, lp[LUMP_LEAFS], "<2i6i4i")
            models = records(data, lp[LUMP_MODELS], "<6f4i")
            brushes = records(data, lp[LUMP_BRUSHES], "<3i")
            ofs, length = lp[LUMP_ENTITIES]
            text = data[ofs:ofs + length].decode("latin-1")
            for e in entities(text):
                model = e.get("model", "")
                if not model.startswith("*"):
                    continue
                m = models[int(model[1:])]
                origin = [float(x) for x in e.get("origin", "0 0 0").split()]
                # the model's bounds spread by a pixel at load, then the linked box by another
                mins = [origin[i] + m[i] - 2 for i in range(3)]
                maxs = [origin[i] + m[3 + i] + 2 for i in range(3)]
                out = []
                box_leaves(nodes, planes, mins, maxs, 0, out)
                areas = sorted({leafs[l][1] for l in out if leafs[l][1] != -1})
                if len(areas) < 2:
                    continue
                contents = 0
                for b in range(m[8], m[8] + m[9]):
                    contents |= shaders[brushes[b][2]][2]
                if contents & CONTENTS_OPAQUE:
                    continue
                total += 1
                names = sorted({shaders[brushes[b][2]][0].split(b"\0")[0].decode() for b in range(m[8], m[8] + m[9])})
                print(f"{path}: {e.get('classname')} {model} targetname={e.get('targetname', '')} areas {areas[:3]} "
                      f"contents {contents:#x} shaders {names[:3]}")
    print(f"total: {total}")


main()
