"""Two player models whose meshes name the same missing animation (a mod's broken models): Jedi Academy's kyle's mesh
copied twice, its animation's name changed. Usage: python -I missing_animation_pk3.py <game base folder> <out pk3>"""
import sys
import zipfile
from pathlib import Path

base, out = Path(sys.argv[1]), Path(sys.argv[2])
mesh = skin = None
for pk3 in sorted(base.glob("assets*.pk3")):
    with zipfile.ZipFile(pk3) as z:
        for n in z.namelist():
            if n.lower() == "models/players/kyle/model.glm":
                mesh = z.read(n)
            if n.lower() == "models/players/kyle/model_default.skin":
                skin = z.read(n)
assert mesh and mesh[:4] == b"2LGM" and skin
anim = b"models/players/_missing/_missing"
patched = mesh[:72] + anim + b"\0" * (64 - len(anim)) + mesh[136:]
with zipfile.ZipFile(out, "w") as z:
    for name in ("missinganim1", "missinganim2"):
        z.writestr(f"models/players/{name}/model.glm", patched)
        z.writestr(f"models/players/{name}/model_default.skin", skin)
print("written", out)
