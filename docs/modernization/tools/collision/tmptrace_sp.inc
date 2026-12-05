// Temporary, measurement only (plan step 24, part 4): every collision call of the single player's engine (its server,
// its cgame, its renderer) recorded with its result, in the multiplayer recorder's format (TRC1, 132 bytes a call), so
// that the replay tool makes each call again against the single player's collision before the library and against the
// library. Included at the end of cm_trace.cpp in a scratch worktree; never part of the engine.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

bool tmp_recording = false;

namespace tmp {

// the multiplayer's trace_t, 48 bytes: the record's result, whatever the single player's own layout
struct TraceRec {
    uint8_t allsolid;
    uint8_t startsolid;
    int16_t entityNum;
    float fraction;
    float endpos[3];
    cplane_t plane;
    uint32_t surfaceFlags;
    uint32_t contents;
};
static_assert(sizeof(TraceRec) == 48);

struct Rec {
    uint8_t kind; // 0 box trace, 1 transformed box trace, 2 point contents, 3 transformed point contents, 4 temp box model
    uint8_t capsule;
    uint8_t flags; // 1: mins given, 2: maxs given, 4: origin given, 8: angles given
    uint8_t pad;
    int32_t model;
    uint32_t mask;
    float start[3], end[3], mins[3], maxs[3], origin[3], angles[3];
    TraceRec result; // kinds 2 and 3: result.contents
};
static_assert(sizeof(Rec) == 132);

struct Header {
    char magic[4];
    int32_t version; // 1 the multiplayer's, 2 Jedi Academy's single player, 3 Jedi Outcast's
    char map[64];
    int32_t numBrushes, numPlanes, numLeafs, numNodes;
};

static std::FILE* recFile = nullptr;
static std::vector<Rec> buffer;
static int recIndex = 0;

static void Flush()
{
    if (recFile && !buffer.empty()) {
        std::fwrite(buffer.data(), sizeof(Rec), buffer.size(), recFile);
        std::fflush(recFile);
        buffer.clear();
    }
}

static void Push(const Rec& r)
{
    buffer.push_back(r);
    if (buffer.size() >= 65536) {
        Flush();
    }
}

static void Copy3(float* d, const float* s, uint8_t& flags, uint8_t bit)
{
    if (s) {
        d[0] = s[0];
        d[1] = s[1];
        d[2] = s[2];
        flags |= bit;
    }
}

} // namespace tmp

void TMP_RecBox(int kind, const trace_t* tr, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                contentsFlags_t mask, const vec3_t origin, const vec3_t angles)
{
    tmp::Rec r;
    std::memset(&r, 0, sizeof(r));
    r.kind = static_cast<uint8_t>(kind);
    r.model = model;
    r.mask = std::to_underlying(mask);
    uint8_t dummy = 0;
    tmp::Copy3(r.start, start, dummy, 0);
    tmp::Copy3(r.end, end, dummy, 0);
    tmp::Copy3(r.mins, mins, r.flags, 1);
    tmp::Copy3(r.maxs, maxs, r.flags, 2);
    tmp::Copy3(r.origin, origin, r.flags, 4);
    tmp::Copy3(r.angles, angles, r.flags, 8);
    r.result.allsolid = tr->allsolid ? 1 : 0;
    r.result.startsolid = tr->startsolid ? 1 : 0;
    r.result.entityNum = static_cast<int16_t>(tr->entityNum);
    r.result.fraction = tr->fraction;
    std::memcpy(r.result.endpos, tr->endpos, sizeof(r.result.endpos));
    r.result.plane = tr->plane;
    r.result.surfaceFlags = std::to_underlying(tr->surfaceFlags);
    r.result.contents = std::to_underlying(tr->contents);
    tmp::Push(r);
}

void TMP_RecPC(int kind, contentsFlags_t result, const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles)
{
    tmp::Rec r;
    std::memset(&r, 0, sizeof(r));
    r.kind = static_cast<uint8_t>(kind);
    r.model = model;
    uint8_t dummy = 0;
    tmp::Copy3(r.start, p, dummy, 0);
    tmp::Copy3(r.origin, origin, r.flags, 4);
    tmp::Copy3(r.angles, angles, r.flags, 8);
    r.result.contents = std::to_underlying(result);
    tmp::Push(r);
}

void TMP_RecTempBox(const vec3_t mins, const vec3_t maxs)
{
    tmp::Rec r;
    std::memset(&r, 0, sizeof(r));
    r.kind = 4;
    tmp::Copy3(r.mins, mins, r.flags, 1);
    tmp::Copy3(r.maxs, maxs, r.flags, 2);
    tmp::Push(r);
}

void TMP_MapLoaded()
{
    TMP_MapCleared();
    const cvar_t* cv = Cvar_Get("tmp_tracerec", "", cvarFlags_t::CVAR_NONE);
    if (!cv->string[0]) {
        return;
    }
    std::string path = cv->string;
    if (tmp::recIndex++) {
        path += "." + std::to_string(tmp::recIndex);
    }
    tmp::recFile = std::fopen(path.c_str(), "wb");
    if (!tmp::recFile) {
        Q_Println("tmp_tracerec: cannot open {}", path);
        return;
    }
    tmp::Header h;
    std::memset(&h, 0, sizeof(h));
    std::memcpy(h.magic, "TRC1", 4);
#ifdef JK2_MODE
    h.version = 3;
#else
    h.version = 2;
#endif
    Q_strncpyz(h.map, cmg.name, sizeof(h.map));
    h.numBrushes = cmg.numBrushes;
    h.numPlanes = cmg.numPlanes;
    h.numLeafs = cmg.numLeafs;
    h.numNodes = cmg.numNodes;
    std::fwrite(&h, sizeof(h), 1, tmp::recFile);
    tmp_recording = true;
    Q_Println("tmp_tracerec: recording {} into {}", cmg.name, path);
}

void TMP_MapCleared()
{
    if (tmp::recFile) {
        tmp::Flush();
        std::fclose(tmp::recFile);
        tmp::recFile = nullptr;
    }
    tmp_recording = false;
}
