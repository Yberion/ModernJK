"""Counts on the maps: leaves whose cluster and area disagree on being -1, brush-model entities whose linked box touches
more than 16 clusters or 128 leaves, brush-model entities that turn (func_rotating, func_pendulum, func_static and
misc_bsp with angles).
usage: python -I bmodel_facts.py <map list>..."""
import math
import re
import struct
import sys

LUMP_ENTITIES, LUMP_SHADERS, LUMP_PLANES, LUMP_NODES, LUMP_LEAFS, LUMP_MODELS, LUMP_BRUSHES = 0, 1, 2, 3, 4, 7, 8
ROTATING = {"func_rotating", "func_pendulum"}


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
    # CM_BoxLeafnums_r's order: front first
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


def nonzero_angles(e):
    if "angles" in e:
        return any(float(x) != 0 for x in e["angles"].split())
    return float(e.get("angle", "0") or 0) != 0


def main():
    for listing in sys.argv[1:]:
        for path in open(listing).read().split():
            data = open(path, "rb").read()
            lp = lumps(data)
            planes = records(data, lp[LUMP_PLANES], "<4f")
            nodes = records(data, lp[LUMP_NODES], "<3i6i")
            leafs = records(data, lp[LUMP_LEAFS], "<2i6i4i")
            models = records(data, lp[LUMP_MODELS], "<6f4i")
            ofs, length = lp[LUMP_ENTITIES]
            text = data[ofs:ofs + length].decode("latin-1")
            name = path.replace("\\", "/").split("maps/")[-1]

            mismatch = [(i, l[0], l[1]) for i, l in enumerate(leafs) if (l[0] == -1) != (l[1] == -1)]
            if mismatch:
                print(f"{name}: {len(mismatch)} leaves with cluster/area -1 apart, e.g. {mismatch[:3]}")

            for e in entities(text):
                model = e.get("model", "")
                if not model.startswith("*"):
                    continue
                cls = e.get("classname", "")
                m = models[int(model[1:])]
                origin = [float(x) for x in e.get("origin", "0 0 0").split()]
                turns = cls in ROTATING or (cls in ("func_static", "misc_bsp") and nonzero_angles(e))
                if turns:
                    print(f"{name}: turns: {cls} {model} angles={e.get('angles', e.get('angle', ''))} "
                          f"brushes {m[9]} patches {m[7]}")
                # the model's bounds spread by a pixel at load, the linked box by another; a turned one by its radius
                mins = [origin[i] + m[i] - 1 for i in range(3)]
                maxs = [origin[i] + m[3 + i] + 1 for i in range(3)]
                if turns:
                    r = math.sqrt(sum(max(abs(m[i] - 1), abs(m[3 + i] + 1)) ** 2 for i in range(3)))
                    mins = [origin[i] - r for i in range(3)]
                    maxs = [origin[i] + r for i in range(3)]
                mins = [x - 1 for x in mins]
                maxs = [x + 1 for x in maxs]
                out = []
                box_leaves(nodes, planes, mins, maxs, 0, out)
                clusters = [leafs[l][0] for l in out if leafs[l][0] != -1]
                distinct = len(set(clusters))
                stored = [leafs[l][0] for l in out[:128] if leafs[l][0] != -1][:16]
                if len(clusters) > 16 or len(out) > 128:
                    print(f"{name}: wide: {cls} {model} targetname={e.get('targetname', '')} leaves {len(out)} "
                          f"cluster entries {len(clusters)} distinct {distinct} distinct in the 16 stored {len(set(stored))}")


main()
