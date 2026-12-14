# The multiplayer maps that draw weather and surface sprites, to choose plan step 25's heavy scene: per map of the
# game's archives, its weather entities (fx_rain, fx_snow, fx_spacedust, misc_weather_zone) and its surfaces whose
# shader has surface sprites (a stage's surfaceSprites in the shader scripts), with the count of such surfaces.
# usage: python -I maps_weather.py "<game folder>/base"
import re
import struct
import sys
import zipfile
from pathlib import Path

WEATHER = ("fx_rain", "fx_snow", "fx_spacedust", "misc_weather_zone")


def archives(base):
    # the later archive wins for a file present twice, as the game's search path
    files = {}
    for pk3 in sorted(Path(base).glob("*.pk3")):
        with zipfile.ZipFile(pk3) as z:
            for name in z.namelist():
                files[name.lower()] = (pk3, name)
    return files


def read(files, key):
    pk3, name = files[key]
    with zipfile.ZipFile(pk3) as z:
        return z.read(name)


def sprite_shaders(files):
    found = set()
    for key in files:
        if not (key.startswith("shaders/") and key.endswith(".shader")):
            continue
        text = re.sub(r"//[^\n]*", "", read(files, key).decode("latin-1"))
        depth, name, body = 0, None, []
        for token in re.findall(r"\{|\}|[^\s{}]+", text):
            if token == "{":
                depth += 1
            elif token == "}":
                depth -= 1
                if depth == 0 and name:
                    if any(t.lower() == "surfacesprites" for t in body):
                        found.add(name.lower())
                    name, body = None, []
            elif depth == 0:
                name = token
            else:
                body.append(token)
    return found


def bsp_counts(data, sprites):
    ident, version = data[:4], struct.unpack_from("<i", data, 4)[0]
    assert ident == b"RBSP" and version == 1, (ident, version)
    def lump(i):
        offset, length = struct.unpack_from("<ii", data, 8 + 8 * i)
        return data[offset:offset + length]
    entities = lump(0).decode("latin-1")
    classes = re.findall(r'"classname"\s+"([^"]+)"', entities)
    weather = {w: classes.count(w) for w in WEATHER if classes.count(w)}
    shaders = lump(1)
    names = [shaders[i:i + 64].split(b"\0")[0].decode("latin-1").lower() for i in range(0, len(shaders), 72)]
    # the surfaces lump (13): each surface's first int is its shader's index; 148 bytes a surface in RBSP version 1
    surfaces = lump(13)
    sprite_surfaces = sum(1 for i in range(0, len(surfaces), 148)
                          if names[struct.unpack_from("<i", surfaces, i)[0]] in sprites)
    return weather, sorted({n for n in names if n in sprites}), sprite_surfaces


def main():
    files = archives(sys.argv[1])
    sprites = sprite_shaders(files)
    print(f"shaders with surface sprites: {len(sprites)}")
    for key in sorted(k for k in files if k.startswith("maps/mp/") and k.endswith(".bsp")):
        weather, used, count = bsp_counts(read(files, key), sprites)
        if weather or used:
            print(f"{key[5:-4]:24} weather {weather or '-'}; sprite shaders {len(used)}, surfaces {count}")


main()
