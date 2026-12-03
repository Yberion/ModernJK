"""For each brush-model entity sent to clients whose linked box touches more than 16 clusters, the viewer clusters where
the snapshot's cluster test of the engine before plan step 24 part 6 (the 16 stored, then its range of cluster numbers
up to lastCluster) differs from the exact test (one of the entity's clusters visible). Areas left out (every portal
open).
usage: python -I cluster_test.py <map list>..."""
import math
import re
import struct
import sys

LUMP_ENTITIES, LUMP_PLANES, LUMP_NODES, LUMP_LEAFS, LUMP_MODELS, LUMP_VISIBILITY = 0, 2, 3, 4, 7, 16
ROTATING = {"func_rotating", "func_pendulum"}
NOT_SENT = ("trigger_", "misc_weather_zone")


def lumps(data):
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


def nonzero_angles(e):
    if "angles" in e:
        return any(float(x) != 0 for x in e["angles"].split())
    return float(e.get("angle", "0") or 0) != 0


def main():
    grand = {"entities": 0, "culled_visible": 0, "sent_invisible": 0, "pairs": 0, "max_distinct": 0, "max_leaves": 0}
    for listing in sys.argv[1:]:
        for path in open(listing).read().split():
            data = open(path, "rb").read()
            lp = lumps(data)
            planes = records(data, lp[LUMP_PLANES], "<4f")
            nodes = records(data, lp[LUMP_NODES], "<3i6i")
            leafs = records(data, lp[LUMP_LEAFS], "<2i6i4i")
            models = records(data, lp[LUMP_MODELS], "<6f4i")
            vofs, vlen = lp[LUMP_VISIBILITY]
            if vlen == 0:
                continue
            num_clusters, cluster_bytes = struct.unpack_from("<ii", data, vofs)
            vis = data[vofs + 8:vofs + 8 + num_clusters * cluster_bytes]

            def visible(viewer, c):
                return vis[viewer * cluster_bytes + (c >> 3)] & (1 << (c & 7)) != 0

            ofs, length = lp[LUMP_ENTITIES]
            text = data[ofs:ofs + length].decode("latin-1")
            name = path.replace("\\", "/").split("maps/")[-1]
            for e in entities(text):
                model = e.get("model", "")
                cls = e.get("classname", "")
                if not model.startswith("*") or cls.startswith(NOT_SENT):
                    continue
                m = models[int(model[1:])]
                origin = [float(x) for x in e.get("origin", "0 0 0").split()]
                turns = cls in ROTATING or (cls in ("func_static", "misc_bsp") and nonzero_angles(e))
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
                # SV_LinkEntity: 128 leaves at most; lastLeaf the last one with a cluster, even past them
                listed = out[:128]
                last_leaf = next((l for l in reversed(out) if leafs[l][0] != -1), 0)
                clusters = []
                i = 0
                for i, l in enumerate(listed):
                    c = leafs[l][0]
                    if c != -1:
                        clusters.append(c)
                        if len(clusters) == 16:
                            break
                else:
                    i = len(listed)
                last_cluster = leafs[last_leaf][0] if i != len(listed) else 0
                every = {leafs[l][0] for l in out if leafs[l][0] != -1}
                if len(every) <= 16 and len(out) <= 128:
                    continue
                grand["entities"] += 1
                grand["max_distinct"] = max(grand["max_distinct"], len(every))
                grand["max_leaves"] = max(grand["max_leaves"], len(out))
                culled_visible = sent_invisible = 0
                for viewer in range(num_clusters):
                    exact = any(visible(viewer, c) for c in every)
                    # the engine's test
                    sent = False
                    l = 0
                    found = False
                    for c in clusters:
                        l = c
                        if visible(viewer, c):
                            found = True
                            break
                    if found:
                        sent = True
                    elif last_cluster:
                        while l <= last_cluster:
                            if visible(viewer, l):
                                break
                            l += 1
                        sent = l != last_cluster
                    if exact and not sent:
                        culled_visible += 1
                    elif sent and not exact:
                        sent_invisible += 1
                grand["culled_visible"] += culled_visible
                grand["sent_invisible"] += sent_invisible
                grand["pairs"] += num_clusters
                if culled_visible or name.startswith("mp/"):
                    print(f"{name}: {cls} {model} {e.get('targetname', '')}: clusters {len(every)}, leaves {len(out)}, "
                          f"of {num_clusters} viewer clusters: culled though visible {culled_visible}, "
                          f"sent though hidden {sent_invisible}")
    print(grand)


main()
