"""For a measure (step 33 part 6, decision 75's fifth step), never committed: the single player's tick, commands and frames timed, the saber's hits logged.
Applied the same to a tree given as the argument (the working tree and the part's base worktree).
MODERNJK_TICKLOG: tick <sv.time> <us> (ge->RunFrame), cmd <serverTime> <us> (ge->ClientThink), draw <cl.serverTime> <us>
(the cgame's frame); MODERNJK_DMGLOG: dmg <level.time> <attacker> <target> <damage> <hit location>."""
import pathlib
import sys

root = pathlib.Path(sys.argv[1])


def edit(rel, pairs):
    p = root / rel
    t = p.read_bytes().decode()
    for old, new in pairs:
        assert t.count(old) == 1, (rel, old[:70])
        t = t.replace(old, new)
    p.write_bytes(t.encode())
    print("ok", rel)


helpers = (
    "#include <chrono> // TMP73\n#include <cstdio>\n#include <cstdlib>\n"
    "std::FILE* TMP_TickLog() // TMP73\n"
    "{\n"
    "    static std::FILE* f = [] {\n"
    "        const char* p = std::getenv(\"MODERNJK_TICKLOG\");\n"
    "        return p ? std::fopen(p, \"w\") : nullptr;\n"
    "    }();\n"
    "    return f;\n"
    "}\n"
    "void TMP_TickWrite(const char* what, int time, std::chrono::steady_clock::time_point start) // TMP73\n"
    "{\n"
    "    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();\n"
    "    if (std::FILE* f = TMP_TickLog()) {\n"
    "        std::fprintf(f, \"%s %d %.1f\\n\", what, time, us);\n"
    "        std::fflush(f);\n"
    "    }\n"
    "}\n")
decl = ("#include <chrono> // TMP73\n"
        "void TMP_TickWrite(const char* what, int time, std::chrono::steady_clock::time_point start); // TMP73\n")

edit("src/code/server/sv_main.cpp", [
    ("#include <qcommon/MiniHeap.h>\n", "#include <qcommon/MiniHeap.h>\n" + helpers),
    ("        Com_SetGhoul2ServerTime(sv.time);\n\n        // let everything in the world think and move\n        ge->RunFrame(sv.time);\n",
     "        Com_SetGhoul2ServerTime(sv.time);\n\n        // let everything in the world think and move\n"
     "        const auto tmpStart = std::chrono::steady_clock::now(); // TMP73\n"
     "        ge->RunFrame(sv.time);\n"
     "        TMP_TickWrite(\"tick\", sv.time, tmpStart); // TMP73\n"),
])
edit("src/code/server/sv_client.cpp", [
    ("#include \"server.h\"\n", "#include \"server.h\"\n" + decl),
    ("    ge->ClientThink(cl - svs.clients, cmd);\n}\n",
     "    const auto tmpStart = std::chrono::steady_clock::now(); // TMP73\n"
     "    ge->ClientThink(cl - svs.clients, cmd);\n"
     "    TMP_TickWrite(\"cmd\", cmd->serverTime, tmpStart); // TMP73\n}\n"),
])
edit("src/code/client/cl_cgame.cpp", [
    ("#include \"vmachine.h\"\n", "#include \"vmachine.h\"\n" + decl),
    ("    VM_Call(cgameExport_t::CG_DRAW_ACTIVE_FRAME, timei, stereo, false);\n",
     "    const auto tmpStart = std::chrono::steady_clock::now(); // TMP73\n"
     "    VM_Call(cgameExport_t::CG_DRAW_ACTIVE_FRAME, timei, stereo, false);\n"
     "    TMP_TickWrite(\"draw\", cl.serverTime, tmpStart); // TMP73\n"),
])

dmg = ("{\n"
       "    if (mod == meansOfDeath_t::MOD_SABER) { // TMP73 a saber's hit (MODERNJK_DMGLOG)\n"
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
edit("src/code/game/g_combat.cpp", [
    ("              meansOfDeath_t mod, hitLocation_t hitLoc)\n{\n", "              meansOfDeath_t mod, hitLocation_t hitLoc)\n" + dmg),
    ("#include \"g_local.h\"\n", "#include \"g_local.h\"\n#include <cstdio> // TMP73\n#include <cstdlib>\n"),
])
edit("src/codeJK2/game/g_combat.cpp", [
    ("void G_Damage(gentity_t* targ, gentity_t* inflictor, gentity_t* attacker, vec3_t dir, vec3_t point, int damage, damageFlags_t dflags, meansOfDeath_t mod,\n"
     "              hitLocation_t hitLoc)\n{\n",
     "void G_Damage(gentity_t* targ, gentity_t* inflictor, gentity_t* attacker, vec3_t dir, vec3_t point, int damage, damageFlags_t dflags, meansOfDeath_t mod,\n"
     "              hitLocation_t hitLoc)\n" + dmg),
])
p = root / "src/codeJK2/game/g_combat.cpp"
t = p.read_bytes().decode()
first = t.index("#include")
t = t[:first] + "#include <cstdio> // TMP73\n#include <cstdlib>\n" + t[first:]
p.write_bytes(t.encode())
print("ok includes jo")
