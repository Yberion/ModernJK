"""The saber's hits and locks of two builds in the arenas (step 33 part 6, decision 94), from the measuring patches' files
dmg_<build>_<game>_arena_<seed>.txt: dmg <level.time> <attacker> <target> <damage> <hit location> <attacker's torso
animation> <saber move> <legs animation>; lock <level.time> <attacker> <defender> <lock mode>.

Usage: sp_saber94.py <folder> <Jedi Academy anims.h> <Jedi Outcast anims.h>  Prints per game and build: the locks a
minute and per game, the hits between NPCs a minute, their damage, the super break wins (BOTH_LK_*_SB_1_W) and stab
downs (BOTH_STABDOWN*, BOTH_JUMPFLIPSLASHDOWN1) with their damage, and the attackers' torso animations by count.

Its files are written by the temporary code sp_tick_patch.py and sp_saber_patch.py (beside it) put into a tree, the
sessions run by sp_session.sh with FAST=1 (progress/step-33-prediction.md, section 17.9).
"""
import collections
import pathlib
import re
import sys

folder = pathlib.Path(sys.argv[1])


def anim_names(path):
    text = pathlib.Path(path).read_text(errors="replace")
    body = text[text.index("enum class animNumber_t"):]
    body = body[body.index("{") + 1:body.index("};")]
    names, value = [], 0
    for line in body.splitlines():
        line = line.split("//")[0].strip()
        m = re.match(r"([A-Z][A-Z0-9_]*)\s*(=\s*([^,]+))?,?", line)
        if not m:
            continue
        if m.group(3):
            try:
                value = int(m.group(3), 0)
            except ValueError:
                pass
        names.append((value, m.group(1)))
        value += 1
    return dict(names)


names = {"ja": anim_names(sys.argv[2]), "jo": anim_names(sys.argv[3])}


def kind(name):
    if re.match(r"BOTH_LK_.*_SB_1_W$", name):
        return "super break win"
    if name.startswith("BOTH_STABDOWN") or name == "BOTH_JUMPFLIPSLASHDOWN1":
        return "stab down"
    return "other"


stats = {}
for path in sorted(folder.glob("dmg_*_arena_*.txt")):
    m = re.match(r"dmg_(\w+?)_(ja|jo)_arena_(\d+)\.txt", path.name)
    build, game, _ = m.groups()
    s = stats.setdefault((game, build), {"runs": 0, "locks": [], "hits": 0, "damage": 0, "kinds": collections.Counter(),
                                         "kind_damage": collections.Counter(), "anims": collections.Counter()})
    s["runs"] += 1
    locks = 0
    for line in path.read_text().splitlines():
        w = line.split()
        if w[0] == "lock":
            locks += 1
        elif w[0] == "dmg" and len(w) >= 9 and int(w[2]) != 0 and int(w[3]) != 0:
            name = names[game].get(int(w[6]), w[6])
            s["hits"] += 1
            s["damage"] += int(w[4])
            s["kinds"][kind(name)] += 1
            s["kind_damage"][kind(name)] += int(w[4])
            s["anims"][name] += 1
    s["locks"].append(locks)

for (game, build), s in sorted(stats.items()):
    minutes = s["runs"]
    print(f"== {game} {build}: {s['runs']} games of a minute")
    print(f"  locks: {sum(s['locks']) / minutes:.1f} a minute (games {s['locks']})")
    print(f"  hits between NPCs: {s['hits'] / minutes:.1f} a minute, {s['damage'] / max(1, s['hits']):.1f} damage a hit")
    for k in ("super break win", "stab down", "other"):
        n = s["kinds"][k]
        print(f"  {k}: {n} hits, {s['kind_damage'][k] / max(1, n):.1f} damage a hit")
    print("  attackers' torso animations: " + ", ".join(f"{a} {n}" for a, n in s["anims"].most_common(8)))
