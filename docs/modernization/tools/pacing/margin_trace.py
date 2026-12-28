"""Adds the temporary trace margin_read.py reads to a copy of the sources, never to the repository's own: margin_trace.py <copy>

The client writes to the file TMPTRACE names, one line an event, its times in ns:
  F,start,end                              a frame, from the end of its wait to the end of its work
  C,made,how far the command clock was into the command's tick in ms (negative: made ahead of it)
  S,seen,input margin (-999: none),ping    a snapshot
  B,sent,1 with a base or 0,bytes          a client packet
cgame writes to the file TMPDRAW names:
  the command clock, the newest predicted tick, the drawn origin
TMPWORK makes each frame work that many microseconds more, as on a slower machine."""
import sys


def edit(path, pairs):
    path = f"{sys.argv[1]}/src/codemp/{path}"
    with open(path, encoding="utf-8", newline="") as file:
        text = file.read()
    for old, new in pairs:
        assert text.count(old) == 1, (path, old, text.count(old))
        text = text.replace(old, new)
    with open(path, "w", encoding="utf-8", newline="") as file:
        file.write(text)


with open(sys.argv[1] + "/src/codemp/qcommon/tmp_trace.h", "w", newline="\n") as header:
    header.write("""#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
int64_t Sys_Nanoseconds(void);
inline FILE* TmpFile() { static FILE* f = getenv("TMPTRACE") ? fopen(getenv("TMPTRACE"), "wb") : nullptr; return f; }
#define TMPLINE(...) do { if (TmpFile()) { std::fprintf(TmpFile(), __VA_ARGS__); } } while (0)
""")
INCLUDE = '#include "../qcommon/tmp_trace.h"\n'
edit("qcommon/common.cpp", [
    ("/*\n=================\nCom_Frame\n=================\n*/\n", INCLUDE + "/*\n=================\nCom_Frame\n=================\n*/\n"),
    ("            CL_Frame(msec);\n",
     "            CL_Frame(msec);\n"
     "            static const int64_t tmpWork = getenv(\"TMPWORK\") ? atoll(getenv(\"TMPWORK\")) * 1000 : 0;\n"
     "            for (const int64_t end = Sys_Nanoseconds() + tmpWork; tmpWork && Sys_Nanoseconds() < end;) {}\n"
     "            TMPLINE(\"F,%lld,%lld\\n\", (long long)started, (long long)Sys_Nanoseconds());\n")])
edit("client/cl_input.cpp", [
    ("/*\n=================\nCL_CreateNewCommands\n", INCLUDE + "/*\n=================\nCL_CreateNewCommands\n"),
    ("        cl.cmdDeltaAt[cl.cmdNumber & CMD_MASK] = cl.cmdTimeDelta;\n",
     "        cl.cmdDeltaAt[cl.cmdNumber & CMD_MASK] = cl.cmdTimeDelta;\n"
     "        TMPLINE(\"C,%lld,%d\\n\", (long long)Sys_Nanoseconds(), Q_max(cls.realtime + cl.cmdTimeDelta, cl.oldCmdTime) - (t - TICK_MSEC));\n")])
edit("client/cl_cgame.cpp", [
    ("static void CL_AdjustCmdDelta(int msec)\n", INCLUDE + "static void CL_AdjustCmdDelta(int msec)\n"),
    ("        cl.cmdMarginMessage = cl.snap.messageNum;\n",
     "        cl.cmdMarginMessage = cl.snap.messageNum;\n"
     "        TMPLINE(\"S,%lld,%d,%d\\n\", (long long)Sys_Nanoseconds(), cl.snap.inputMarginValid ? cl.snap.inputMargin : -999, cl.snap.ping);\n")])
edit("client/cl_netcodec.cpp", [
    ("// Client packets. A packet's user commands are coded", INCLUDE + "// Client packets. A packet's user commands are coded"),
    ("    s_stats.packetsNoBase += frame ? 0 : 1;\n",
     "    s_stats.packetsNoBase += frame ? 0 : 1;\n    TMPLINE(\"B,%lld,%d,%d\\n\", (long long)Sys_Nanoseconds(), frame ? 1 : 0, (int)size);\n")])
edit("cgame/cg_predict.cpp", [
    ("    if (haveNow) {\n        // the view angles of the frame,",
     "    static FILE* tmpDraw = getenv(\"TMPDRAW\") ? fopen(getenv(\"TMPDRAW\"), \"wb\") : nullptr;\n"
     "    if (tmpDraw) { std::fprintf(tmpDraw, \"%d,%d,%.3f,%.3f,%.3f\\n\", cg.cmdTime, out->commandTime, out->origin[0], out->origin[1], out->origin[2]); }\n"
     "    if (haveNow) {\n        // the view angles of the frame,"),
    ("static void CG_InterpolateTicks(playerState_t* out, int current)\n", "#include <cstdio>\n#include <cstdlib>\nstatic void CG_InterpolateTicks(playerState_t* out, int current)\n")])
