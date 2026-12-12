/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// fuzz_calls_sp.cpp -- libFuzzer target on the single player's renderer (rd-vanilla, Jedi Academy's or, built with
// JK2_MODE, Jedi Outcast's): the Ghoul2 calls its game module makes through the engine's imports (server/sv_game.cpp's
// wrappers pass them to the renderer as they are: the instance the game holds, or one of its models by its address, the
// game indexing the instance itself), one after the other with any values the input gives: models created on the game's
// own models, removed, copied; bones' animations, angles and matrices, read, paused, stopped and removed; bolts added and
// removed, their matrices, the attachments of a model or an entity to a bolt; the surfaces on and off, added, removed,
// the root surface; a new origin; the ragdoll set, animated, pushed; the inverse kinematics; the gore; the engine's test
// of the traces; the instances drawn. The renderer's Ghoul2 files and its models' cache are built here as the renderer
// builds them, against what this file gives in place of the engine and of the drawing: the import table (the files read
// from a folder of the game's extracted models, GHOUL2_FUZZ_MODELS or the build's; the cvars kept here; a world without
// walls for the ragdoll), the shaders, the skins, the lighting and the drawn surfaces handed to the back end at once, a
// silent print; an error that drops the game (Q_Error) ends the input, as the level ends. Example:
//   ghoul2_fuzz_calls_sp <work folder>

#include <server/exe_headers.h>

#include <rd-vanilla/tr_local.h>

#include <ghoul2/G2.h>
#include <ghoul2/ghoul2_gore.h>
#include <shared/ghoul2/engine/G2_digest_fuzz.h>
#include <qcommon/MiniHeap.h>
#include <shared/ghoul2/fuzz/reader.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

// the renderer's calls its headers leave to the engine's import table (G2_API.cpp)
void G2API_AnimateG2Models(CGhoul2Info_v& ghoul2, int currentTime, CRagDollUpdateParams* params);
void G2API_SetRagDoll(CGhoul2Info_v& ghoul2, CRagDollParams* parms, int currentTime);
bool G2API_RagPCJConstraint(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t min, vec3_t max);
bool G2API_RagPCJGradientSpeed(CGhoul2Info_v& ghoul2, const char* boneName, const float speed);
bool G2API_RagEffectorGoal(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t pos);
bool G2API_GetRagBonePos(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t pos, vec3_t entAngles, vec3_t entPos, vec3_t entScale);
bool G2API_RagEffectorKick(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t velocity);
bool G2API_RagForceSolve(CGhoul2Info_v& ghoul2, bool force);
bool G2API_SetBoneIKState(CGhoul2Info_v& ghoul2, int time, const char* boneName, sharedEIKMoveState ikState, sharedSetBoneIKStateParams_t* params);
bool G2API_IKMove(CGhoul2Info_v& ghoul2, int time, sharedIKMoveParams_t* params);
void R_AddGhoulSurfaces(trRefEntity_t* ent);
void RB_SurfaceGhoul(CRenderableSurface* surf);

refimport_t ri;
trGlobals_t tr;
backEndState_t backEnd;
shaderCommands_t tess;

namespace {

// an error that drops the game
struct Dropped {};

} // namespace

// the engine's printing: nothing shown; an error ends the input
void Q_VPrint(printLevel_t /*level*/, lineEnd_t /*end*/, fmt::string_view /*format*/, fmt::format_args /*args*/) {}
void Q_VError(errorParm_t /*code*/, fmt::string_view /*format*/, fmt::format_args /*args*/)
{
    throw Dropped{};
}

// the renderer's memory: the C library's
void* R_Malloc(int iSize, memtag_t /*eTag*/, bool bZeroit)
{
    const std::size_t size = static_cast<std::size_t>(iSize > 0 ? iSize : 1);
    void* p = std::malloc(size);
    if (bZeroit) {
        std::memset(p, 0, size);
    }
    return p;
}
void R_Free(void* ptr)
{
    std::free(ptr);
}

namespace {

// the shaders and skins of the models: one default shader, no skin
shader_t& DefaultShader()
{
    static shader_t shader{};
    shader.defaultShader = true;
    return shader;
}

std::string ModelsFolder()
{
    const char* folder = std::getenv("GHOUL2_FUZZ_MODELS");
    return folder != nullptr ? folder : GHOUL2_FUZZ_MODELS_DEFAULT;
}

long ReadFile(const char* qpath, void** buffer)
{
    std::ifstream in(ModelsFolder() + "/" + qpath, std::ios::binary);
    if (!in) {
        if (buffer != nullptr) {
            *buffer = nullptr;
        }
        return -1;
    }
    const std::vector<char> data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (buffer != nullptr) {
        auto* out = static_cast<char*>(R_Malloc(static_cast<int>(data.size()) + 1, memtag::TAG_FILESYS, false));
        std::memcpy(out, data.data(), data.size());
        out[data.size()] = 0;
        *buffer = out;
    }
    return static_cast<long>(data.size());
}

void FreeFile(void* buffer)
{
    R_Free(buffer);
}

// the cvars the renderer asks for, each kept at one address
std::map<std::string, cvar_t>& Cvars()
{
    static std::map<std::string, cvar_t> cvars;
    return cvars;
}

cvar_t* CvarGet(const char* name, const char* value, cvarFlags_t flags)
{
    auto [it, inserted] = Cvars().try_emplace(name);
    if (inserted) {
        it->second.name = strdup(name);
        it->second.flags = flags;
        it->second.string = strdup(value != nullptr ? value : "");
        it->second.value = Q_atof(it->second.string);
        it->second.integer = std::atoi(it->second.string);
    }
    return &it->second;
}

int Milliseconds()
{
    return 0;
}

void HunkClearToMark() {}

bool PdStore(const char* /*name*/, const void* /*data*/, size_t /*size*/)
{
    return true;
}

const void* PdLoad(const char* /*name*/, size_t* /*size*/)
{
    return nullptr;
}

bool DeleteCachedMap(bool /*bGuaranteedOkToDelete*/)
{
    return false;
}

bool* AlreadyDoingLoad()
{
    static bool doing = false;
    return &doing;
}

// a world without walls: every trace goes through
void Trace(trace_t* results, const vec3_t /*start*/, const vec3_t /*mins*/, const vec3_t /*maxs*/, const vec3_t end, const int /*passEntityNum*/,
           const contentsFlags_t /*contentmask*/, const EG2_Collision /*eG2TraceType*/)
{
    *results = trace_t{};
    results->fraction = 1.0f;
    VectorCopy(end, results->endpos);
    results->entityNum = ENTITYNUM_NONE;
}

contentsFlags_t PointContents(const vec3_t /*p*/, clipHandle_t /*model*/)
{
    return contentsFlags_t::CONTENTS_NONE;
}

// the engine's space for the models skinned by the traces' test and the gore (sv_init.cpp's)
CMiniHeap& VertSpace()
{
    static CMiniHeap heap(1024 * 1024);
    return heap;
}

CMiniHeap* VertSpaceServer()
{
    return &VertSpace();
}

} // namespace

// the drawing, given by this file: no culling, no light, each surface handed to the back end at once, the back end's
// batch emptied when it is full
cullResult_t R_CullLocalPointAndRadius(const vec3_t /*pt*/, float /*radius*/)
{
    return cullResult_t::CULL_IN;
}
void R_SetupEntityLighting(const trRefdef_t* /*refdef*/, trRefEntity_t* /*ent*/) {}
shader_t* R_GetShaderByHandle(qhandle_t /*hShader*/)
{
    return &DefaultShader();
}
shader_t* R_FindShader(const char* /*name*/, const int* /*lightmapIndex*/, const byte* /*styles*/, bool /*mipRawImage*/)
{
    return &DefaultShader();
}
skin_t* R_GetSkinByHandle(qhandle_t /*hSkin*/)
{
    return nullptr;
}
void R_AddDrawSurf(const surfaceType_t* surface, const shader_t* /*shader*/, int /*fogIndex*/, int /*dlightMap*/)
{
    if (*surface == surfaceType_t::SF_MDX) {
        RB_SurfaceGhoul((CRenderableSurface*)surface);
    }
}
void RB_CheckOverflow(int /*verts*/, int /*indexes*/)
{
    if (tess.numVertexes + 1000 >= SHADER_MAX_VERTEXES || tess.numIndexes + 6000 >= SHADER_MAX_INDEXES) {
        tess.numVertexes = 0;
        tess.numIndexes = 0;
    }
}

// the rest of the renderer the models' cache and the drawing call: images, shaders, fog, the hunk and the zone (the C
// library's memory), no lightmaps
const int lightmapsNone[MAXLIGHTMAPS] = {LIGHTMAP_NONE, LIGHTMAP_NONE, LIGHTMAP_NONE, LIGHTMAP_NONE};
const byte stylesDefault[MAXLIGHTMAPS] = {LS_NORMAL, LS_NONE, LS_NONE, LS_NONE};
float ProjectRadius(float /*r*/, vec3_t /*location*/)
{
    return 1.0f;
}
void RE_AnimationCFGs_DeleteAll() {}
bool RE_InitDissolve(bool /*bForceCircularExtroWipe*/)
{
    return false;
}
bool RE_RegisterImages_LevelLoadEnd()
{
    return false;
}
void R_Images_DeleteLightMaps() {}
qhandle_t RE_RegisterShader(const char* /*name*/)
{
    return 0;
}
bool R_FogParmsMatch(int /*fog1*/, int /*fog2*/)
{
    return true;
}
void* R_Hunk_Alloc(int iSize, bool bZeroit)
{
    return R_Malloc(iSize, memtag::TAG_HUNKALLOC, bZeroit);
}
int R_MemSize(memtag_t /*eTag*/)
{
    return 0;
}
void R_MorphMallocTag(void* /*pvBuffer*/, memtag_t /*eDesiredTag*/) {}
void* Z_Malloc(int iSize, memtag_t eTag, bool bZeroit, int /*iAlign*/)
{
    return R_Malloc(iSize, eTag, bZeroit);
}
// the renderer's start, its scene, its commands and the maps' models (a name starting with '#'), which the game's
// Ghoul2 calls never reach
glconfig_t glConfig;
void R_Init() {}
void RE_ClearScene() {}
void R_IssuePendingRenderCommands() {}
void RE_LoadWorldMap_Actual(const char* /*name*/, world_t& /*worldData*/, int /*index*/) {}

// the cvars the renderer's files read, at their defaults; the ragdoll's on (broadsword 1)
cvar_t* r_lodscale = CvarGet("r_lodscale", "10", cvarFlags_t::CVAR_NONE);
cvar_t* r_noGhoul2 = CvarGet("r_noghoul2", "0", cvarFlags_t::CVAR_NONE);
cvar_t* r_shadows = CvarGet("cg_shadows", "1", cvarFlags_t::CVAR_NONE);
cvar_t* r_shadowRange = CvarGet("r_shadowRange", "1000", cvarFlags_t::CVAR_NONE);
cvar_t* r_Ghoul2AnimSmooth = CvarGet("r_ghoul2animsmooth", "0.25", cvarFlags_t::CVAR_NONE);
cvar_t* sv_mapname = CvarGet("mapname", "nomap", cvarFlags_t::CVAR_NONE);
cvar_t* r_modelpoolmegs = CvarGet("r_modelpoolmegs", "20", cvarFlags_t::CVAR_NONE);
cvar_t* r_verbose = CvarGet("r_verbose", "0", cvarFlags_t::CVAR_NONE);
cvar_t* r_lodbias = CvarGet("r_lodbias", "0", cvarFlags_t::CVAR_NONE);
cvar_t* r_Ghoul2BlendMultiplier = CvarGet("r_Ghoul2BlendMultiplier", "1", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword = CvarGet("broadsword", "1", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword_kickbones = CvarGet("broadsword_kickbones", "1", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword_kickorigin = CvarGet("broadsword_kickorigin", "1", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword_dontstopanim = CvarGet("broadsword_dontstopanim", "0", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword_waitforshot = CvarGet("broadsword_waitforshot", "0", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword_dircap = CvarGet("broadsword_dircap", "64", cvarFlags_t::CVAR_NONE);
cvar_t* broadsword_ragtobase = CvarGet("broadsword_ragtobase", "2", cvarFlags_t::CVAR_NONE);

namespace {

void InitRenderer()
{
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    g2Digest.on = G2Digest_FuzzFile() != nullptr;
    ri.Milliseconds = Milliseconds;
    ri.Cvar_Get = CvarGet;
    ri.FS_FreeFile = FreeFile;
    ri.FS_ReadFile = ReadFile;
    ri.Hunk_ClearToMark = HunkClearToMark;
    ri.GetG2VertSpaceServer = VertSpaceServer;
    ri.PD_Store = PdStore;
    ri.PD_Load = PdLoad;
    ri.SV_Trace = Trace;
    ri.SV_PointContents = PointContents;
    ri.CM_DeleteCachedMap = DeleteCachedMap;
    ri.gbAlreadyDoingLoad = AlreadyDoingLoad;
    R_ModelInit();
    // a world without fog, which the drawing of an entity reads unless the scene has none (a menu's, RDF_NOWORLDMODEL)
    static world_t world{};
    tr.world = &world;
}

// the ragdoll's calls back into the game, none here
class RagDollUpdate : public CRagDollUpdateParams {
public:
    void EffectorCollision(const SRagDollEffectorCollision& /*data*/) override {}
    void RagDollBegin() override {}
    void RagDollSettled() override {}
    void Collision() override {}
#ifdef _DEBUG
    void DebugLine(vec3_t /*p1*/, vec3_t /*p2*/, int /*color*/, bool /*bbox*/) override {}
#endif
};

// the game's models the instances are made of: a humanoid twice, a vehicle and a droid with their own skeletons, a
// weapon on the built-in skeleton of one bone, a customizable player (Jedi Academy's: a file missing in Jedi Outcast);
// a file missing, a name longer than an instance's record
constexpr std::array<const char*, 8> MODELS{
    "models/players/kyle/model.glm",          "models/players/stormtrooper/model.glm",
    "models/players/atst/model.glm",          "models/players/r2d2/model.glm",
    "models/weapons2/saber/saber_w.glm",      "models/players/jedi_hf/model.glm",
    "models/players/no_such_model/model.glm", "models/players/a_name_longer_than_the_sixty_four_bytes_of_its_record/model.glm"};

// bones and surfaces of those models, and names of none
constexpr std::array<const char*, 20> BONES{"model_root", "pelvis",  "Motion",       "lower_lumbar", "upper_lumbar", "thoracic", "cervical", "cranium",
                                            "rhumerus",   "rradius", "rhand",        "lhumerus",     "lhand",        "rfemurYZ", "rtibia",   "ltalus",
                                            "face",       "",        "no_such_bone", "r_hand"};
constexpr std::array<const char*, 12> SURFACES{"head",  "torso",  "hips",       "r_arm",          "l_arm", "r_leg",
                                               "l_leg", "r_hand", "head_torso", "torso_cap_head", "",      "no_such_surface"};

using ghoul2::fuzz::Reader;

// a model's index in an instance: mostly the few it may hold, any int sometimes
int ModelIndex(Reader& in)
{
    const std::uint8_t b = in.Byte();
    return b < 224 ? b % 4 : in.IntWithin(0, 0, true);
}

// an index into a model's lists (its bones, bolts, surfaces): mostly a small one, any int sometimes
int ListIndex(Reader& in)
{
    const std::uint8_t b = in.Byte();
    return b < 224 ? b % 64 : in.IntWithin(0, 0, true);
}

// a frame of the players' animations (21,376 frames in Jedi Academy's), one past them, or any int
int Frame(Reader& in)
{
    return in.IntWithin(0, 21400, (in.Byte() & 7U) == 0);
}

float Value(Reader& in, float range)
{
    return in.Within(-range, range, (in.Byte() & 7U) == 0);
}

void Vector(Reader& in, float range, vec3_t out)
{
    for (int i = 0; i < 3; i++) {
        out[i] = Value(in, range);
    }
}

orientations_t Orientation(Reader& in)
{
    return static_cast<orientations_t>(in.IntWithin(0, 6, (in.Byte() & 15U) == 0));
}

// one input: the calls, then every instance freed as the game's entities free theirs
struct Session {
    std::array<CGhoul2Info_v, 3> instances{};
    std::array<int, 3> bolts{};
    int boltInfo = 0;
    int time = 1000;

    CGhoul2Info_v& Instance(Reader& in) { return instances[in.Byte() % instances.size()]; }
    // one of the instance's models by its address, as the game gives it (&ent->ghoul2[ent->playerModel]): any of the
    // places the instance holds, a free one included; none for an empty instance
    static CGhoul2Info* Model(Reader& in, CGhoul2Info_v& g2)
    {
        const std::uint8_t b = in.Byte();
        return g2.size() != 0 ? &g2[b % g2.size()] : nullptr;
    }
    // the instance freed (G2API_CleanGhoul2Models ends its life), then made again empty, as a game entity is cleared
    static void Clean(CGhoul2Info_v& g2)
    {
        G2Digest_Call<G2API_CleanGhoul2Models>(g2);
        std::construct_at(&g2);
    }

    void Call(Reader& in);
    void End()
    {
        for (CGhoul2Info_v& instance : instances) {
            Clean(instance);
        }
    }
};

void Session::Call(Reader& in)
{
    const std::uint8_t op = in.Byte();
    const char* bone = BONES[in.Byte() % BONES.size()];
    const char* surface = SURFACES[in.Byte() % SURFACES.size()];
    switch (op % 28) {
    case 0: { // SV_G2API_InitGhoul2Model
        CGhoul2Info_v& g2 = Instance(in);
        G2Digest_Call<G2API_InitGhoul2Model>(g2, MODELS[in.Byte() % MODELS.size()], ModelIndex(in), 0, 0, in.IntWithin(0, 0, true), in.IntWithin(-2, 4, false));
        break;
    }
    case 1: // SV_G2API_CleanGhoul2Models
        Clean(Instance(in));
        break;
    case 2: { // SV_G2API_SetBoneAnim, SV_G2API_SetBoneAnimIndex
        CGhoul2Info* model = Model(in, Instance(in));
        const int index = ListIndex(in);
        const int start = Frame(in);
        const int end = Frame(in);
        const auto flags = static_cast<boneFlags_t>(in.Word());
        const float speed = Value(in, 4.0f);
        const float setFrame = (in.Byte() & 1U) != 0 ? -1.0f : Value(in, 21400.0f);
        const int blend = in.IntWithin(-100, 1000, (in.Byte() & 7U) == 0);
        const bool byIndex = (in.Byte() & 1U) != 0;
        if (model != nullptr) {
            if (byIndex) {
                G2Digest_Call<G2API_SetBoneAnimIndex>(model, index, start, end, flags, speed, time, setFrame, blend);
            }
            else {
                G2Digest_Call<G2API_SetBoneAnim>(model, bone, start, end, flags, speed, time, setFrame, blend);
            }
        }
        break;
    }
    case 3: { // SV_G2API_SetBoneAngles, SV_G2API_SetBoneAnglesIndex
        CGhoul2Info* model = Model(in, Instance(in));
        const int index = ListIndex(in);
        vec3_t angles;
        Vector(in, 360.0f, angles);
        const auto flags = static_cast<boneFlags_t>(in.Word());
        const orientations_t up = Orientation(in);
        const orientations_t left = Orientation(in);
        const orientations_t forward = Orientation(in);
        const int blend = in.IntWithin(-100, 1000, (in.Byte() & 7U) == 0);
        const bool byIndex = (in.Byte() & 1U) != 0;
        if (model != nullptr) {
            if (byIndex) {
                G2Digest_Call<G2API_SetBoneAnglesIndex>(model, index, angles, flags, up, left, forward, nullptr, blend, time);
            }
            else {
                G2Digest_Call<G2API_SetBoneAngles>(model, bone, angles, flags, up, left, forward, nullptr, blend, time);
            }
        }
        break;
    }
    case 4: { // SV_G2API_SetBoneAnglesMatrix, SV_G2API_SetBoneAnglesMatrixIndex
        CGhoul2Info* model = Model(in, Instance(in));
        const int index = ListIndex(in);
        mdxaBone_t matrix;
        for (auto& row : matrix.matrix) {
            for (float& v : row) {
                v = Value(in, 2.0f);
            }
        }
        const auto flags = static_cast<boneFlags_t>(in.Word());
        const int blend = in.IntWithin(-100, 1000, (in.Byte() & 7U) == 0);
        const bool byIndex = (in.Byte() & 1U) != 0;
        if (model != nullptr) {
            if (byIndex) {
                G2Digest_Call<G2API_SetBoneAnglesMatrixIndex>(model, index, matrix, flags, nullptr, blend, time);
            }
            else {
                G2Digest_Call<G2API_SetBoneAnglesMatrix>(model, bone, matrix, flags, nullptr, blend, time);
            }
        }
        break;
    }
    case 5: { // SV_G2API_GetBoneAnim, SV_G2API_GetBoneAnimIndex, SV_G2API_GetAnimRange, SV_G2API_GetAnimRangeIndex, SV_G2API_IsPaused
        CGhoul2Info* model = Model(in, Instance(in));
        const int index = ListIndex(in);
        float frame = 0.0f;
        int start = 0;
        int end = 0;
        boneFlags_t flags{};
        float speed = 0.0f;
        if (model != nullptr) {
            G2Digest_Call<G2API_GetBoneAnim>(model, bone, time, &frame, &start, &end, &flags, &speed, nullptr);
            G2Digest_Call<G2API_GetBoneAnimIndex>(model, index, time, &frame, &start, &end, &flags, &speed, nullptr);
            G2Digest_Call<G2API_GetAnimRange>(model, bone, &start, &end);
            G2Digest_Call<G2API_GetAnimRangeIndex>(model, index, &start, &end);
            static_cast<void>(G2Digest_Call<G2API_IsPaused>(model, bone));
        }
        break;
    }
    case 6: { // SV_G2API_PauseBoneAnim(Index), SV_G2API_StopBoneAnim(Index), SV_G2API_StopBoneAngles(Index), SV_G2API_RemoveBone
        CGhoul2Info* model = Model(in, Instance(in));
        const int index = ListIndex(in);
        const std::uint8_t which = in.Byte();
        if (model != nullptr) {
            switch (which % 7) {
            case 0:
                G2Digest_Call<G2API_PauseBoneAnim>(model, bone, time);
                break;
            case 1:
                G2Digest_Call<G2API_PauseBoneAnimIndex>(model, index, time);
                break;
            case 2:
                G2Digest_Call<G2API_StopBoneAnim>(model, bone);
                break;
            case 3:
                G2Digest_Call<G2API_StopBoneAnimIndex>(model, index);
                break;
            case 4:
                G2Digest_Call<G2API_StopBoneAngles>(model, bone);
                break;
            case 5:
                G2Digest_Call<G2API_StopBoneAnglesIndex>(model, index);
                break;
            default:
                G2Digest_Call<G2API_RemoveBone>(model, bone);
                break;
            }
        }
        break;
    }
    case 7: { // SV_G2API_AddBolt, SV_G2API_AddBoltSurfNum, SV_G2API_RemoveBolt
        const std::size_t slot = in.Byte() % instances.size();
        CGhoul2Info* model = Model(in, instances[slot]);
        const std::uint8_t which = in.Byte();
        const int index = ListIndex(in);
        if (model != nullptr) {
            switch (which % 3) {
            case 0:
                bolts[slot] = G2Digest_Call<G2API_AddBolt>(model, (which & 8U) != 0 ? bone : surface);
                break;
            case 1:
                bolts[slot] = G2Digest_Call<G2API_AddBoltSurfNum>(model, index);
                break;
            default:
                G2Digest_Call<G2API_RemoveBolt>(model, (which & 8U) != 0 ? bolts[slot] : index);
                break;
            }
        }
        break;
    }
    case 8: { // SV_G2API_GetBoltMatrix, SV_G2API_GiveMeVectorFromMatrix
        const std::size_t slot = in.Byte() % instances.size();
        const int modelIndex = ModelIndex(in);
        const int bolt = (in.Byte() & 3U) != 0 ? bolts[slot] : in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        vec3_t angles;
        vec3_t position;
        vec3_t scale;
        Vector(in, 360.0f, angles);
        Vector(in, 8192.0f, position);
        Vector(in, 2.0f, scale);
        const orientations_t orientation = Orientation(in);
        mdxaBone_t matrix{};
        if (G2Digest_Call<G2API_GetBoltMatrix>(instances[slot], modelIndex, bolt, &matrix, angles, position, time, nullptr, scale)) {
            vec3_t v{}; // an orientation out of the set leaves it as it is
            G2Digest_Call<G2API_GiveMeVectorFromMatrix>(matrix, orientation, v);
        }
        break;
    }
    case 9: { // SV_G2API_AttachG2Model, SV_G2API_DetachG2Model
        CGhoul2Info* model = Model(in, Instance(in));
        CGhoul2Info* to = Model(in, Instance(in));
        const int toBolt = (in.Byte() & 3U) != 0 ? bolts[in.Byte() % bolts.size()] : ListIndex(in);
        const int toModel = ModelIndex(in);
        const bool detach = (in.Byte() & 7U) == 0;
        if (model != nullptr) {
            if (detach) {
                G2Digest_Call<G2API_DetachG2Model>(model);
            }
            else if (to != nullptr) {
                G2Digest_Call<G2API_AttachG2Model>(model, to, toBolt, toModel);
            }
        }
        break;
    }
    case 10: { // SV_G2API_AttachEnt, SV_G2API_DetachEnt
        CGhoul2Info* to = Model(in, Instance(in));
        const int toBolt = (in.Byte() & 3U) != 0 ? bolts[in.Byte() % bolts.size()] : ListIndex(in);
        const int entNum = in.IntWithin(0, 1023, (in.Byte() & 7U) == 0);
        const int toModel = ModelIndex(in);
        if (to != nullptr) {
            G2Digest_Call<G2API_AttachEnt>(&boltInfo, to, toBolt, entNum, toModel);
        }
        if ((in.Byte() & 7U) == 0) {
            G2Digest_Call<G2API_DetachEnt>(&boltInfo);
        }
        break;
    }
    case 11: { // SV_G2API_SetSurfaceOnOff, SV_G2API_GetSurfaceRenderStatus, SV_G2API_GetSurfaceIndex
        CGhoul2Info* model = Model(in, Instance(in));
        const auto flags = static_cast<g2SurfaceFlags_t>(in.Word());
        if (model != nullptr) {
            G2Digest_Call<G2API_SetSurfaceOnOff>(model, surface, flags);
            static_cast<void>(G2Digest_Call<G2API_GetSurfaceRenderStatus>(model, surface));
            static_cast<void>(G2Digest_Call<G2API_GetSurfaceIndex>(model, surface));
        }
        break;
    }
    case 12: { // SV_G2API_AddSurface, SV_G2API_RemoveSurface, SV_G2API_GetParentSurface, SV_G2API_GetSurfaceName
        CGhoul2Info* model = Model(in, Instance(in));
        const int index = ListIndex(in);
        const int poly = in.IntWithin(0, 1000, (in.Byte() & 7U) == 0);
        const float bi = Value(in, 1.0f);
        const float bj = Value(in, 1.0f);
        const int lod = in.IntWithin(-1, 4, (in.Byte() & 7U) == 0);
        const std::uint8_t which = in.Byte();
        if (model != nullptr) {
            switch (which % 4) {
            case 0:
                G2Digest_Call<G2API_AddSurface>(model, index, poly, bi, bj, lod);
                break;
            case 1:
                G2Digest_Call<G2API_RemoveSurface>(model, index);
                break;
            case 2:
                static_cast<void>(G2Digest_Call<G2API_GetParentSurface>(model, index));
                break;
            default:
                static_cast<void>(G2Digest_Call<G2API_GetSurfaceName>(model, index));
                break;
            }
        }
        break;
    }
    case 13: { // SV_G2API_SetRootSurface
        CGhoul2Info_v& g2 = Instance(in);
        G2Digest_Call<G2API_SetRootSurface>(g2, ModelIndex(in), surface);
        break;
    }
    case 14: { // SV_G2API_SetNewOrigin
        const std::size_t slot = in.Byte() % instances.size();
        CGhoul2Info* model = Model(in, instances[slot]);
        const int bolt = (in.Byte() & 3U) != 0 ? bolts[slot] : in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        if (model != nullptr) {
            G2Digest_Call<G2API_SetNewOrigin>(model, bolt);
        }
        break;
    }
    case 15: { // SV_G2API_SetRagDoll
        CGhoul2Info_v& g2 = Instance(in);
        CRagDollParams params{};
        Vector(in, 360.0f, params.angles);
        Vector(in, 8192.0f, params.position);
        Vector(in, 2.0f, params.scale);
        Vector(in, 90.0f, params.pelvisAnglesOffset);
        Vector(in, 64.0f, params.pelvisPositionOffset);
        params.fImpactStrength = Value(in, 100.0f);
        params.fShotStrength = Value(in, 100.0f);
        params.me = in.IntWithin(0, 1023, false);
        params.groundEnt = in.IntWithin(-1, 1023, false);
        params.startFrame = Frame(in);
        params.endFrame = Frame(in);
        params.collisionType = in.IntWithin(0, 1, false);
        params.RagPhase = static_cast<CRagDollParams::ERagPhase>(in.IntWithin(0, 6, false));
        params.effectorsToTurnOff = static_cast<ragEffectorFlags_t>(in.Word());
        G2Digest_Call<G2API_SetRagDoll>(g2, &params, time);
        break;
    }
    case 16: { // SV_G2API_AnimateG2Models
        CGhoul2Info_v& g2 = Instance(in);
        RagDollUpdate params;
        Vector(in, 360.0f, params.angles);
        Vector(in, 8192.0f, params.position);
        Vector(in, 2.0f, params.scale);
        Vector(in, 1000.0f, params.velocity);
        params.me = in.IntWithin(0, 1023, false);
        params.settleFrame = Frame(in);
        params.groundEnt = in.IntWithin(-1, 1023, false);
        G2Digest_Call<G2API_AnimateG2Models>(g2, time, &params);
        break;
    }
    case 17: { // the ragdoll's effectors and constraints
        CGhoul2Info_v& g2 = Instance(in);
        vec3_t a;
        vec3_t b;
        vec3_t c;
        vec3_t d;
        Vector(in, 8192.0f, a);
        Vector(in, 8192.0f, b);
        Vector(in, 360.0f, c);
        Vector(in, 2.0f, d);
        const std::uint8_t which = in.Byte();
        const float speed = Value(in, 10.0f);
        switch (which % 6) {
        case 0:
            G2Digest_Call<G2API_RagPCJConstraint>(g2, bone, a, b);
            break;
        case 1:
            G2Digest_Call<G2API_RagPCJGradientSpeed>(g2, bone, speed);
            break;
        case 2:
            G2Digest_Call<G2API_RagEffectorGoal>(g2, bone, (which & 8U) != 0 ? nullptr : a);
            break;
        case 3:
            G2Digest_Call<G2API_GetRagBonePos>(g2, bone, a, c, b, d);
            break;
        case 4:
            G2Digest_Call<G2API_RagEffectorKick>(g2, bone, a);
            break;
        default:
            G2Digest_Call<G2API_RagForceSolve>(g2, (which & 8U) != 0);
            break;
        }
        break;
    }
    case 18: { // the engine's test of the traces (SV_ClipMoveToEntities)
        CGhoul2Info_v& g2 = Instance(in);
        vec3_t angles;
        vec3_t position;
        vec3_t start;
        vec3_t end;
        vec3_t scale;
        Vector(in, 360.0f, angles);
        Vector(in, 256.0f, position);
        Vector(in, 512.0f, start);
        Vector(in, 512.0f, end);
        Vector(in, 2.0f, scale);
        const auto flags = static_cast<EG2_Collision>(in.IntWithin(0, 3, (in.Byte() & 7U) == 0));
        const float radius = Value(in, 16.0f);
        std::array<CollisionRecord_t, MAX_G2_COLLISIONS> records{};
        for (CollisionRecord_t& record : records) {
            record = G2_EMPTY_RECORD;
        }
        G2Digest_Call<G2API_CollisionDetect>(records.data(), g2, angles, position, time, ENTITYNUM_NONE, start, end, scale, &VertSpace(), flags, radius);
        break;
    }
    case 19: { // SV_G2API_CopyGhoul2Instance
        CGhoul2Info_v& from = Instance(in);
        CGhoul2Info_v& to = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (&from != &to) {
            G2Digest_Call<G2API_CopyGhoul2Instance>(from, to, modelIndex);
        }
        break;
    }
    case 20: { // SV_G2API_RemoveGhoul2Model
        CGhoul2Info_v& g2 = Instance(in);
        G2Digest_Call<G2API_RemoveGhoul2Model>(g2, ModelIndex(in));
        break;
    }
    case 21: { // a model's settings and names: SV_G2API_SetSkin, SetShader, SetLodBias, SetGhoul2ModelFlags, GetGhoul2ModelFlags,
               // GetGLAName, GetAnimFileName, GetBoneIndex, SetAnimIndex, GetAnimIndex, HaveWeGhoul2Models
        CGhoul2Info_v& g2 = Instance(in);
        CGhoul2Info* model = Model(in, g2);
        const auto flags = static_cast<ghoul2Flags_t>(in.Word());
        const int value = in.IntWithin(-2, 4, (in.Byte() & 7U) == 0);
        const std::uint8_t which = in.Byte();
        static_cast<void>(G2Digest_Call<G2API_HaveWeGhoul2Models>(g2));
        if (model != nullptr) {
            switch (which % 8) {
            case 0:
                G2Digest_Call<G2API_SetSkin>(model, 0, 0);
                break;
            case 1:
                G2Digest_Call<G2API_SetShader>(model, 0);
                break;
            case 2:
                G2Digest_Call<G2API_SetLodBias>(model, value);
                break;
            case 3:
                G2Digest_Call<G2API_SetGhoul2ModelFlags>(model, flags);
                static_cast<void>(G2Digest_Call<G2API_GetGhoul2ModelFlags>(model));
                break;
            case 4: {
                static_cast<void>(G2Digest_Call<G2API_GetGLAName>(model));
                char* name = nullptr;
                G2Digest_Call<G2API_GetAnimFileName>(model, &name);
                break;
            }
            case 5:
                static_cast<void>(G2Digest_Call<G2API_GetBoneIndex>(model, bone, (which & 8U) != 0));
                break;
            case 6:
                G2Digest_Call<G2API_SetAnimIndex>(model, value);
                static_cast<void>(G2Digest_Call<G2API_GetAnimIndex>(model));
                break;
            default:
                break;
            }
        }
        break;
    }
    case 22: // the game's next frames, or a jump of up to a few hours; the time within an int
        time += (in.Byte() & 31U) != 0 ? in.IntWithin(0, 200, false) : in.IntWithin(0, 1 << 24, false);
        if (time > (1 << 30)) {
            time = 1000;
        }
        break;
    case 23: { // SV_G2API_SetBoneIKState
        CGhoul2Info_v& g2 = Instance(in);
        sharedSetBoneIKStateParams_t params{};
        Vector(in, 90.0f, params.pcjMins);
        Vector(in, 90.0f, params.pcjMaxs);
        Vector(in, 8192.0f, params.origin);
        Vector(in, 360.0f, params.angles);
        Vector(in, 2.0f, params.scale);
        params.radius = Value(in, 16.0f);
        params.blendTime = in.IntWithin(-100, 1000, (in.Byte() & 7U) == 0);
        params.pcjOverrides = static_cast<ragBoneFlags_t>(in.Word());
        params.startFrame = Frame(in);
        params.endFrame = Frame(in);
        const auto state = static_cast<sharedEIKMoveState>(in.IntWithin(0, 1, false));
        G2Digest_Call<G2API_SetBoneIKState>(g2, time, (in.Byte() & 7U) == 0 ? nullptr : bone, state, &params);
        break;
    }
    case 24: { // SV_G2API_IKMove
        CGhoul2Info_v& g2 = Instance(in);
        sharedIKMoveParams_t params{};
        std::strncpy(params.boneName, bone, sizeof(params.boneName) - 1);
        Vector(in, 8192.0f, params.desiredOrigin);
        Vector(in, 8192.0f, params.origin);
        params.movementSpeed = Value(in, 10.0f);
        G2Digest_Call<G2API_IKMove>(g2, time, &params);
        break;
    }
    case 25: { // SV_G2API_AddSkinGore, SV_G2API_ClearSkinGore
        CGhoul2Info_v& g2 = Instance(in);
        SSkinGoreData gore{};
        Vector(in, 360.0f, gore.angles);
        Vector(in, 256.0f, gore.position);
        gore.currentTime = time;
        gore.entNum = in.IntWithin(0, 1023, false);
        Vector(in, 1.0f, gore.rayDirection);
        Vector(in, 256.0f, gore.hitLocation);
        Vector(in, 2.0f, gore.scale);
        gore.SSize = Value(in, 16.0f);
        gore.TSize = Value(in, 16.0f);
        gore.theta = Value(in, 360.0f);
        Vector(in, 1.0f, gore.uaxis);
        gore.depthStart = Value(in, 16.0f);
        gore.depthEnd = Value(in, 16.0f);
        gore.useTheta = (in.Byte() & 1U) != 0;
        gore.frontFaces = (in.Byte() & 1U) != 0;
        gore.backFaces = (in.Byte() & 1U) != 0;
        gore.growDuration = in.IntWithin(-1, 1000, false);
        gore.goreScaleStartFraction = Value(in, 1.0f);
        gore.lifeTime = in.IntWithin(0, 10000, false);
        gore.firstModel = in.IntWithin(0, 4, (in.Byte() & 7U) == 0);
        gore.fadeOutTime = in.IntWithin(0, 10000, false);
        if ((in.Byte() & 7U) == 0) {
            G2Digest_Call<G2API_ClearSkinGore>(g2);
        }
        else {
            G2Digest_Call<G2API_AddSkinGore>(g2, gore);
        }
        break;
    }
    case 26: { // the instance drawn (the cgame's entity, RE_AddRefEntityToScene then the scene's Ghoul2 surfaces)
        CGhoul2Info_v& g2 = Instance(in);
        trRefEntity_t ent{};
        Vector(in, 360.0f, ent.e.angles);
        Vector(in, 256.0f, ent.e.origin);
        AnglesToAxis(ent.e.angles, ent.e.axis);
        Vector(in, 2.0f, ent.e.modelScale);
        ent.e.renderfx = static_cast<renderFxFlags_t>(in.Word());
        tr.refdef.time = time;
        tr.refdef.rdflags = (in.Byte() & 3U) == 0 ? refdefFlags_t::RDF_NOWORLDMODEL : refdefFlags_t::RDF_NONE;
        if (g2.size() != 0) {
            ent.e.ghoul2 = &g2;
            R_AddGhoulSurfaces(&ent);
        }
        break;
    }
    default: // SV_G2API_PrecacheGhoul2Model
        G2Digest_Call<G2API_PrecacheGhoul2Model>(MODELS[in.Byte() % MODELS.size()]);
        break;
    }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    InitRenderer();
    G2Digest_FuzzStart();
    Reader in({data, size});
    Session session;
    try {
        for (int step = 0; step < 256 && !in.Done(); step++) {
            session.Call(in);
        }
    }
    catch (const Dropped&) {
        // the level ends: its instances go with it
    }
    session.End();
    G2Digest_FuzzEnd(data, size);
    return 0;
}
