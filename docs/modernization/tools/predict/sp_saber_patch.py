"""For a measure, never committed: decision 93 (fixedtime scaled by timescale, withdrawn by decision 96, with which
the arenas of section 17.9 were measured) and, for decision 94, the saber's hits with the attacker's animation
and saber move, and each saber lock's start, on top of sp_tick_patch.py, applied the same to a tree given as the
argument. MODERNJK_DMGLOG: dmg <level.time> <attacker> <target> <damage> <hit location> <attacker's torso animation>
<attacker's saber move> <attacker's legs animation>; lock <level.time> <attacker> <defender> <lock mode>."""
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
decision_93_only = len(sys.argv) > 2 and sys.argv[2] == "93"


def edit(rel, pairs):
    p = root / rel
    t = p.read_bytes().decode()
    for old, new in pairs:
        assert t.count(old) == 1, (rel, old[:70])
        t = t.replace(old, new)
    p.write_bytes(t.encode())
    print("ok", rel)


edit("src/code/qcommon/common.cpp", [(
    "    //\n    // modify time for debugging values\n    //\n"
    "    if (com_fixedtime->integer) {\n        msec = com_fixedtime->integer;\n    }\n"
    "    else if (com_timescale->value) {\n        fraction = (float)msec;\n",
    "    //\n    // modify time for debugging values: a fixed frame (fixedtime) scaled as a real one, so that what changes the\n"
    "    // timescale (a cinematic's skip, the force speed) runs the same with it\n    //\n"
    "    if (com_fixedtime->integer) {\n        msec = com_fixedtime->integer;\n    }\n"
    "    if (com_timescale->value) {\n        fraction = (float)msec;\n")])
if decision_93_only:
    sys.exit(0)

old_dmg = ("    if (mod == meansOfDeath_t::MOD_SABER) { // TMP73 a saber's hit (MODERNJK_DMGLOG)\n"
           "        static std::FILE* tmpDmg = [] {\n"
           "            const char* p = std::getenv(\"MODERNJK_DMGLOG\");\n"
           "            return p ? std::fopen(p, \"w\") : nullptr;\n"
           "        }();\n"
           "        if (tmpDmg) {\n"
           "            std::fprintf(tmpDmg, \"dmg %d %d %d %d %d\\n\", level.time, attacker ? attacker->s.number : -1, targ ? targ->s.number : -1, damage,\n"
           "                         static_cast<int>(hitLoc));\n"
           "            std::fflush(tmpDmg);\n"
           "        }\n"
           "    }\n")
new_dmg = ("    if (mod == meansOfDeath_t::MOD_SABER) { // TMP73 a saber's hit (MODERNJK_DMGLOG)\n"
           "        if (std::FILE* tmpDmg = TMP_DmgLog()) {\n"
           "            const bool c = attacker && attacker->client;\n"
           "            std::fprintf(tmpDmg, \"dmg %d %d %d %d %d %d %d %d\\n\", level.time, attacker ? attacker->s.number : -1, targ ? targ->s.number : -1, damage,\n"
           "                         static_cast<int>(hitLoc), c ? static_cast<int>(attacker->client->ps.torsoAnim) : -1,\n"
           "                         c ? static_cast<int>(attacker->client->ps.saberMove) : -1, c ? static_cast<int>(attacker->client->ps.legsAnim) : -1);\n"
           "            std::fflush(tmpDmg);\n"
           "        }\n"
           "    }\n")
opener = ("std::FILE* TMP_DmgLog() // TMP73\n"
          "{\n"
          "    static std::FILE* f = [] {\n"
          "        const char* p = std::getenv(\"MODERNJK_DMGLOG\");\n"
          "        return p ? std::fopen(p, \"w\") : nullptr;\n"
          "    }();\n"
          "    return f;\n"
          "}\n")
lock = ("    if (std::FILE* tmpLock = TMP_DmgLog()) { // TMP73 a saber lock's start\n"
        "        std::fprintf(tmpLock, \"lock %d %d %d %d\\n\", level.time, attacker->s.number, defender->s.number, static_cast<int>(lockMode));\n"
        "        std::fflush(tmpLock);\n"
        "    }\n"
        "    // MATCH ANGLES\n")
for tree, sig in (("src/code", "void G_Damage(gentity_t* targ, gentity_t* inflictor, gentity_t* attacker, const vec3_t dir, const vec3_t point, int damage, damageFlags_t dflags,\n"),
                  ("src/codeJK2", "void G_Damage(gentity_t* targ, gentity_t* inflictor, gentity_t* attacker, vec3_t dir, vec3_t point, int damage, damageFlags_t dflags, meansOfDeath_t mod,\n")):
    edit(f"{tree}/game/g_combat.cpp", [(old_dmg, new_dmg), (sig, opener + sig)])
    p = root / f"{tree}/game/wp_saber.cpp"
    t = p.read_bytes().decode()
    first = t.index("#include")
    t = t[:first] + "#include <cstdio> // TMP73\nstd::FILE* TMP_DmgLog(); // TMP73\n" + t[first:]
    assert t.count("    // MATCH ANGLES\n") == 1, tree
    t = t.replace("    // MATCH ANGLES\n", lock)
    p.write_bytes(t.encode())
    print("ok", tree, "wp_saber.cpp")
