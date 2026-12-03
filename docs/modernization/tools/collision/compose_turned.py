"""compose_turned.py <map.bsp> <out.bsp> (<model> static|rotating <pitch> <yaw> <roll>)...: a copy of a map's file whose
brush models are turned: each one centred on its box's centre (rounded to whole units), as the map compiler centres a
model on its origin brush (q3map's AdjustBrushesForOrigin): its brushes' planes moved (new planes appended to the
planes' lump), its surfaces' vertices and its box moved; its entity made a func_static turned by the angles, in
degrees, or a func_rotating turning by them each second, at that centre, its keys of a door or a lift dropped. The
planes' and the entities' lumps are written again at the end of the file, the other lumps changed in place. Without
models, lists the map's brush models and their entities. Example:
    python -I compose_turned.py ffa3.bsp ffa3_turned.bsp 4 static 0 45 0 1 rotating 0 30 0"""
import re
import struct
import sys

LUMP_ENTITIES, LUMP_PLANES, LUMP_MODELS, LUMP_BRUSHES, LUMP_BRUSHSIDES, LUMP_DRAWVERTS, LUMP_SURFACES = 0, 2, 7, 8, 9, 10, 13
SURFACE_SIZE, DRAWVERT_SIZE, MODEL_SIZE = 148, 80, 40
DROPPED = {"targetname", "target", "speed", "lip", "wait", "height", "dmg", "team", "spawnflags", "angle", "angles", "spinangles", "origin"}


def lump(data, i):
    return struct.unpack_from("<ii", data, 8 + 8 * i)


def entities_of(data):
    ofs, length = lump(data, LUMP_ENTITIES)
    text = data[ofs:ofs + length].rstrip(b"\0").decode(errors="replace")
    return [re.findall(r'"([^"]*)"\s+"([^"]*)"', block) for block in re.findall(r"\{([^{}]*)\}", text)]


def main():
    data = bytearray(open(sys.argv[1], "rb").read())
    entities = entities_of(data)
    models_ofs, models_len = lump(data, LUMP_MODELS)
    if len(sys.argv) < 4:
        for keys in entities:
            d = dict(keys)
            if d.get("model", "").startswith("*"):
                k = int(d["model"][1:])
                v = struct.unpack_from("<6f4i", data, models_ofs + k * MODEL_SIZE)
                print(f"*{k}: {d.get('classname')}, box {v[0:3]} to {v[3:6]}, {v[9]} brushes, {v[7]} surfaces")
        return
    args = sys.argv[3:]
    if len(args) % 5 != 0:
        raise SystemExit("each model: <model> static|rotating <pitch> <yaw> <roll>")

    planes_ofs, planes_len = lump(data, LUMP_PLANES)
    planes = data[planes_ofs:planes_ofs + planes_len]
    count = planes_len // 16
    brushes_ofs, _ = lump(data, LUMP_BRUSHES)
    sides_ofs, _ = lump(data, LUMP_BRUSHSIDES)
    verts_ofs, _ = lump(data, LUMP_DRAWVERTS)
    surfaces_ofs, _ = lump(data, LUMP_SURFACES)
    for k in range(0, len(args), 5):
        model, kind, angles = int(args[k]), args[k + 1], args[k + 2:k + 5]
        mins = list(struct.unpack_from("<3f", data, models_ofs + model * MODEL_SIZE))
        maxs = list(struct.unpack_from("<3f", data, models_ofs + model * MODEL_SIZE + 12))
        first_surface, num_surfaces, first_brush, num_brushes = struct.unpack_from("<4i", data, models_ofs + model * MODEL_SIZE + 24)
        centre = [round((mins[i] + maxs[i]) / 2) for i in range(3)]
        struct.pack_into("<6f", data, models_ofs + model * MODEL_SIZE, *[mins[i] - centre[i] for i in range(3)], *[maxs[i] - centre[i] for i in range(3)])
        # each side's plane moved: a new plane, n . x = dist - n . centre
        for b in range(first_brush, first_brush + num_brushes):
            first_side, num_sides, _ = struct.unpack_from("<3i", data, brushes_ofs + b * 12)
            for s in range(first_side, first_side + num_sides):
                plane_num = struct.unpack_from("<i", data, sides_ofs + s * 12)[0]
                nx, ny, nz, dist = struct.unpack_from("<4f", planes, plane_num * 16)
                planes += struct.pack("<4f", nx, ny, nz, dist - (nx * centre[0] + ny * centre[1] + nz * centre[2]))
                struct.pack_into("<i", data, sides_ofs + s * 12, count)
                count += 1
        # its surfaces' vertices moved
        for f in range(first_surface, first_surface + num_surfaces):
            first_vert, num_verts = struct.unpack_from("<2i", data, surfaces_ofs + f * SURFACE_SIZE + 12)
            for v in range(first_vert, first_vert + num_verts):
                x, y, z = struct.unpack_from("<3f", data, verts_ofs + v * DRAWVERT_SIZE)
                struct.pack_into("<3f", data, verts_ofs + v * DRAWVERT_SIZE, x - centre[0], y - centre[1], z - centre[2])
        # its entity
        for keys in entities:
            if dict(keys).get("model") == f"*{model}":
                keys[:] = [(key, value) for key, value in keys if key not in DROPPED and key != "classname"]
                keys.insert(0, ("classname", "func_static" if kind == "static" else "func_rotating"))
                keys.append(("origin", f"{centre[0]} {centre[1]} {centre[2]}"))
                keys.append(("angles" if kind == "static" else "spinangles", " ".join(angles)))
        print(f"*{model}: centred on {centre}, {kind} {' '.join(angles)}")

    text = "".join("{\n" + "".join(f'"{key}" "{value}"\n' for key, value in keys) + "}\n" for keys in entities).encode() + b"\0"
    data += b"\0" * (-len(data) % 4)
    struct.pack_into("<ii", data, 8 + 8 * LUMP_PLANES, len(data), len(planes))
    data += planes
    data += b"\0" * (-len(data) % 4)
    struct.pack_into("<ii", data, 8 + 8 * LUMP_ENTITIES, len(data), len(text))
    data += text
    open(sys.argv[2], "wb").write(data)


main()
