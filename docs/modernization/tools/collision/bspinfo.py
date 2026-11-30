"""bspinfo.py <map, e.g. mp/ffa3> <brush numbers...>: a JKA map's brushes (sides, shaders, contents), the leaves that
list them, and the models that own them; read from the game's pk3 files (read only)."""
import glob
import struct
import sys
import zipfile

GAME = r"E:\Jeux\Jedi Academy default - ModernJK\base"


def load(name):
    path = f"maps/{name}.bsp"
    for pk3 in sorted(glob.glob(GAME + r"\*.pk3"), reverse=True):
        with zipfile.ZipFile(pk3) as z:
            for n in z.namelist():
                if n.lower() == path.lower():
                    return z.read(n)
    raise SystemExit(f"{path} not found")


data = load(sys.argv[1])
ident, version = struct.unpack_from("<4si", data, 0)
lumps = [struct.unpack_from("<ii", data, 8 + 8 * i) for i in range(18)]


def lump(i, fmt):
    off, ln = lumps[i]
    size = struct.calcsize(fmt)
    return [struct.unpack_from(fmt, data, off + k * size) for k in range(ln // size)]


shaders = [(s[0].split(b"\0")[0].decode(), s[1], s[2]) for s in lump(1, "<64sii")]
planes = lump(2, "<4f")
leafs = lump(4, "<12i")
leafbrushes = [x[0] for x in lump(6, "<i")]
models = lump(7, "<6f4i")
brushes = lump(8, "<3i")
sides = lump(9, "<3i")
print(f"{ident} v{version}: {len(brushes)} brushes, {len(leafs)} leafs, {len(models)} models; world model brushes {models[0][8]}..{models[0][8] + models[0][9] - 1}")
for arg in sys.argv[2:]:
    b = int(arg)
    first, num, sh = brushes[b]
    owner = [m for m, md in enumerate(models) if md[8] <= b < md[8] + md[9]]
    print(f"brush {b}: shader {shaders[sh]}, {num} sides, model {owner}")
    for k in range(first, first + num):
        pn, ssh, _ = sides[k]
        print(f"   side {k - first}: plane {pn} {tuple(round(x, 4) for x in planes[pn])} shader {shaders[ssh][0]} flags {shaders[ssh][1]:08x}")
    ls = [l for l, lf in enumerate(leafs) if b in leafbrushes[lf[10]:lf[10] + lf[11]]]
    print(f"   listed in {len(ls)} leaves: " + ", ".join(f"{l} (cluster {leafs[l][0]}, area {leafs[l][1]}, mins {leafs[l][2:5]}, maxs {leafs[l][5:8]})" for l in ls[:12]))
