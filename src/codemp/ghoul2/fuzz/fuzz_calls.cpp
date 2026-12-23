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

// fuzz_calls.cpp -- libFuzzer targets on the multiplayer's renderers: the Ghoul2 calls a game module makes through the
// server's game API (server/sv_gameapi.cpp's wrappers, the same arguments: the instance the game holds, the server's
// time), one after the other with any values the input gives: models created on the game's own models, removed, copied
// and duplicated; bones' animations, angles and their removal; bolts and their matrices, with and without the
// skeleton's reconstruction; the surfaces on and off and the root surface; a new origin; a pose copied; the ragdoll
// set, animated, pushed and reset; the inverse kinematics; the traces' test.
// - ghoul2_fuzz_calls (DEDICATED), on the dedicated server's renderer (rd-dedicated): its sources are built as the
//   server builds them, against what this file gives in place of the engine.
// - ghoul2_fuzz_calls_cl, on the client's renderer (rd-vanilla): the same calls, made by the listen server's game, the
//   cgame or the UI, as the input says at each model's creation, so that their models' registrations share the cache as
//   on a listen server (client/cl_cgameapi.cpp's and cl_uiapi.cpp's wrappers); with the calls only the cgame and the UI
//   make: the gore marks, an entity or a model bolted to a model, the skinless models, and the instances drawn. Its
//   Ghoul2 files and its models' cache are built as the renderer builds them, against what this file gives in place of
//   the engine and of the rest of the renderer: the shaders, the skins, the lighting, and the back end, to which an
//   entity's surfaces are handed once it has added them all, each body's before its gore marks.
// What this file gives in place of the engine: its import table (the files read from a folder of the game's extracted
// models, GHOUL2_FUZZ_MODELS or the build's build/ghoul2/models; silent commands; the cvars kept here; a world without
// walls for the ragdoll), the zone's memory from the C library, a silent print; an error that drops the module
// (Q_Error) ends the input, as the map ends. Example:
//   ghoul2_fuzz_calls <work folder>

#include <ghoul2/G2.h>
#include <ghoul2/G2_gore.h>
#include <shared/ghoul2/engine/G2_digest_fuzz.h>
#include <ghoul2/g2_local.h>
#include <qcommon/MiniHeap.h>
#ifdef DEDICATED
#include <rd-dedicated/tr_local.h>
#else
#include <rd-vanilla/tr_local.h>
#endif
#include <shared/ghoul2/fuzz/reader.h>
#ifndef DEDICATED
#include <shared/ghoul2/engine/G2_fuzz_skins.h>
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#ifdef DEDICATED
extern void R_SVModelInit(void);
refexport_t* GetRefAPI(int apiVersion, refimport_t* rimp);
#else
// the drawing's calls (tr_ghoul2.cpp)
void R_AddGhoulSurfaces(trRefEntity_t* ent);
void RB_SurfaceGhoul(CRenderableSurface* surf);

refimport_t ri;
trGlobals_t tr;
shaderCommands_t tess;
backEndData_t* backEndData;
glconfig_t glConfig;
#endif

// the engine's memory: the C library's
void* Mem_Allocate(std::size_t size, memory::Tag /*tag*/, memory::Fill fill)
{
    void* p = std::malloc(size > 0 ? size : 1);
    if (fill == memory::Fill::ZERO) {
        std::memset(p, 0, size > 0 ? size : 1);
    }
    return p;
}
void* Mem_Allocate(memory::Arena /*arena*/, std::size_t size, memory::Tag tag, memory::Fill fill)
{
    return Mem_Allocate(size, tag, fill);
}
void Mem_Free(void* block)
{
    std::free(block);
}
std::size_t Mem_TagBytes(memory::Tag /*tag*/)
{
    return 0;
}
#ifndef DEDICATED
// the client's renderer, whose start (tr_init.cpp) is not in the fuzzer
bool r_clientStarted = false;
memory::Arena R_RegistrationArena(void)
{
    return r_clientStarted ? memory::Arena::RENDERING : memory::Arena::LEVEL;
}
#endif
void R_IssuePendingRenderCommands() {}

namespace {

// an error that drops the server's game
struct Dropped {};

} // namespace

// the engine's printing: nothing shown; an error ends the input
void Q_VPrint(printLevel_t /*level*/, lineEnd_t /*end*/, fmt::string_view /*format*/, fmt::format_args /*args*/) {}
void Q_VError(errorParm_t /*code*/, fmt::string_view /*format*/, fmt::format_args /*args*/)
{
    throw Dropped{};
}

namespace {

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
        auto* out = static_cast<char*>(Mem_Allocate(data.size() + 1, memory::Tag::FILESYS));
        std::memcpy(out, data.data(), data.size());
        out[data.size()] = 0;
        *buffer = out;
    }
    return static_cast<long>(data.size());
}

long ReadFileWithTag(const char* qpath, void** buffer, memory::Tag /*tag*/)
{
    return ReadFile(qpath, buffer);
}

void FreeFile(void* buffer)
{
    Mem_Free(buffer);
}

// the cvars the renderer asks for, each kept at one address
std::map<std::string, cvar_t>& Cvars()
{
    static std::map<std::string, cvar_t> cvars;
    return cvars;
}

void SetString(cvar_t& cvar, const char* value)
{
    std::free(cvar.string);
    cvar.string = strdup(value != nullptr ? value : "");
    cvar.value = Q_atof(cvar.string);
    cvar.integer = std::atoi(cvar.string);
    cvar.modified = true;
}

cvar_t* CvarGet(const char* name, const char* value, cvarFlags_t flags, const char* /*description*/)
{
    auto [it, inserted] = Cvars().try_emplace(name);
    if (inserted) {
        it->second.name = strdup(name);
        it->second.flags = flags;
        SetString(it->second, value);
    }
    return &it->second;
}

cvar_t* CvarSet(const char* name, const char* value)
{
    cvar_t* cvar = CvarGet(name, value, cvarFlags_t::CVAR_NONE, nullptr);
    SetString(*cvar, value);
    return cvar;
}

int CvarInteger(const char* name)
{
    const auto it = Cvars().find(name);
    return it != Cvars().end() ? it->second.integer : 0;
}

void CvarCheckRange(cvar_t* /*cvar*/, float /*low*/, float /*high*/, bool /*integral*/) {}

int Milliseconds()
{
    return 0;
}

bool LowMemory()
{
    return false;
}

int FileIsInPak(const char* /*name*/, int* checksum)
{
    if (checksum != nullptr) {
        *checksum = 0;
    }
    return 0;
}

void AddCommand(const char* /*name*/, xcommand_t /*function*/, const char* /*description*/) {}
void RemoveCommand(const char* /*name*/) {}

// a world without walls: every trace goes through
void BoxTrace(trace_t* results, const vec3_t /*start*/, const vec3_t end, const vec3_t /*mins*/, const vec3_t /*maxs*/, clipHandle_t /*model*/,
              contentsFlags_t /*mask*/)
{
    *results = trace_t{};
    results->fraction = 1.0f;
    VectorCopy(end, results->endpos);
    results->entityNum = ENTITYNUM_NONE;
}

// the module the calls come from: the server's game, which registers the server's models, or (the client's target) the
// cgame or the UI, whose models the client registers
vm_t& CurrentModule()
{
    static vm_t module{};
    return module;
}

vm_t* CurrentVM()
{
    return &CurrentModule();
}

// the server's space for the models skinned by the traces' test (sv_init.cpp's)
CMiniHeap& VertSpace()
{
    static CMiniHeap heap(256 * 1024);
    return heap;
}

IHeapAllocator* VertSpaceServer()
{
    return &VertSpace();
}

// the engine's import table
refimport_t Imports()
{
    refimport_t imports{};
    imports.Milliseconds = Milliseconds;
    imports.Mem_Allocate = Mem_Allocate;
    imports.Mem_AllocateInArena = Mem_Allocate;
    imports.Mem_Free = Mem_Free;
    imports.Mem_TagBytes = Mem_TagBytes;
    imports.Cmd_AddCommand = AddCommand;
    imports.Cmd_RemoveCommand = RemoveCommand;
    imports.Cvar_Set = CvarSet;
    imports.Cvar_Get = CvarGet;
    imports.Cvar_CheckRange = CvarCheckRange;
    imports.Cvar_VariableIntegerValue = CvarInteger;
    imports.Sys_LowPhysicalMemory = LowMemory;
    imports.FS_FreeFile = FreeFile;
    imports.FS_ReadFile = ReadFile;
    imports.FS_ReadFileWithTag = ReadFileWithTag;
    imports.FS_FileIsInPAK = FileIsInPak;
    imports.CM_BoxTrace = BoxTrace;
    imports.GetCurrentVM = CurrentVM;
    imports.GetG2VertSpaceServer = VertSpaceServer;
    return imports;
}

#ifdef DEDICATED

// the renderer's exports, for the calls the game API makes through them
refexport_t*& Exports()
{
    static refexport_t* re = nullptr;
    return re;
}

void InitRenderer()
{
    if (Exports() != nullptr) {
        return;
    }
    static refimport_t imports = Imports();
    CvarGet("dedicated", "1", cvarFlags_t::CVAR_NONE, nullptr);
    CvarGet("r_ghoul2Digest", G2Digest_FuzzFile() != nullptr ? "1" : "0", cvarFlags_t::CVAR_NONE, nullptr);
    refexport_t* re = GetRefAPI(REF_API_VERSION, &imports);
    Exports() = re;
    re->InitSkins();
    re->InitShaders(true);
    re->SVModelInit();
}

#else

// the cgame is loaded: the ragdoll's traces are its own, in a world without walls
bool CGVMLoaded()
{
    return true;
}

void RagTrace(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int /*passEntityNum*/, contentsFlags_t mask)
{
    BoxTrace(results, start, end, mins, maxs, 0, mask);
}

// the shaders of the models: one default shader
shader_t& DefaultShader()
{
    static shader_t shader{};
    shader.defaultShader = true;
    return shader;
}

// the surfaces an entity's drawing adds, handed to the back end once it has added them all
std::vector<surfaceType_t*>& AddedSurfaces()
{
    static std::vector<surfaceType_t*> surfaces;
    return surfaces;
}

// the back end: the surfaces drawn in the order added, each body's before the gore marks chained to it
void DrawAddedSurfaces()
{
    for (surfaceType_t* surface : AddedSurfaces()) {
        if (*surface == surfaceType_t::SF_MDX) {
            RB_SurfaceGhoul(reinterpret_cast<CRenderableSurface*>(surface));
        }
    }
    AddedSurfaces().clear();
    backEndData->numGhoul2Surfs = 0;
}

void InitRenderer()
{
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    static backEndData_t frame;
    backEndData = &frame;
    ri = Imports();
    ri.CGVMLoaded = CGVMLoaded;
    ri.CGVM_RagTrace = RagTrace;
    g2Digest.on = G2Digest_FuzzFile() != nullptr;
    R_ModelInit();
    // a world without fog, which the drawing of an entity reads unless the scene has none (a menu's, RDF_NOWORLDMODEL)
    static world_t world{};
    tr.world = &world;
    tr.defaultShader = &DefaultShader();
    tr.shadowShader = &DefaultShader();
    tr.projectionShadowShader = &DefaultShader();
    tess.shader = &DefaultShader();
}

#endif

// the game's models the instances are made of: the players' skeleton, a player, a creature and a vehicle with their own
// skeletons, a weapon on the built-in skeleton of one bone; a file missing, a name longer than an instance's record
constexpr std::array<const char*, 7> MODELS{"models/players/kyle/model.glm",
                                            "models/players/jedi_rm/model.glm",
                                            "models/players/rancor/model.glm",
                                            "models/players/swoop/model.glm",
                                            "models/weapons2/saber/saber_w.glm",
                                            "models/players/no_such_model/model.glm",
                                            "models/players/a_name_longer_than_the_sixty_four_bytes_of_its_record/model.glm"};

// bones and surfaces of those models, and names of none
constexpr std::array<const char*, 20> BONES{"model_root", "pelvis",  "Motion",       "lower_lumbar", "upper_lumbar", "thoracic", "cervical", "cranium",
                                            "rhumerus",   "rradius", "rhand",        "lhumerus",     "lhand",        "rfemurYZ", "rtibia",   "ltalus",
                                            "face",       "",        "no_such_bone", "r_hand"};
constexpr std::array<const char*, 12> SURFACES{"head",  "torso",  "hips",       "r_arm",          "l_arm", "r_leg",
                                               "l_leg", "r_hand", "head_torso", "torso_cap_head", "",      "no_such_surface"};

#ifdef DEDICATED
constexpr unsigned CALLS = 26;
#else
// with the cgame's and the UI's own calls and the drawing
constexpr unsigned CALLS = 31;
// the modules a model's creation comes from: the listen server's game before the client loads its media (the server's
// registration), the cgame and the UI (the client's)
constexpr std::array<vmSlots_t, 3> MODULES{vmSlots_t::VM_GAME, vmSlots_t::VM_CGAME, vmSlots_t::VM_UI};
#endif

using ghoul2::fuzz::Reader;

// a model's index in an instance: mostly the few it may hold, any int sometimes
int ModelIndex(Reader& in)
{
    const std::uint8_t b = in.Byte();
    return b < 224 ? b % 4 : in.IntWithin(0, 0, true);
}

// a frame of the players' animations (21,376 frames), one past them, or any int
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

// one input: the calls, then every instance removed as the game's end removes them
struct Session {
    std::array<CGhoul2Info_v*, 3> instances{};
    std::array<int, 3> bolts{};
    int time = 1000;

    CGhoul2Info_v*& Instance(Reader& in) { return instances[in.Byte() % instances.size()]; }

    void Call(Reader& in);
    // an instance's models and gore marks freed, the instance with them (SV_G2API_CleanGhoul2Models)
    static void CleanInstance(CGhoul2Info_v*& g2)
    {
        G2Digest_Call<G2API_CleanGhoul2Models>(*g2);
        delete g2;
        g2 = nullptr;
    }
    // an instance whose last model a removal took, freed (SV_G2API_RemoveGhoul2Model, SV_G2API_RemoveGhoul2Models)
    static void FreeIfEmptied(CGhoul2Info_v*& g2, bool removed)
    {
        if (removed && !g2->IsValid()) {
            delete g2;
            g2 = nullptr;
        }
    }
    void End()
    {
        for (CGhoul2Info_v*& instance : instances) {
            if (instance != nullptr) {
                CleanInstance(instance);
            }
        }
    }
};

void Session::Call(Reader& in)
{
    const std::uint8_t op = in.Byte();
    const char* bone = BONES[in.Byte() % BONES.size()];
    switch (op % CALLS) {
    case 0: { // a model, as SV_G2API_InitGhoul2Model: no instance and no call for a name the renderer refuses
        CGhoul2Info_v*& g2 = Instance(in);
        const char* model = MODELS[in.Byte() % MODELS.size()];
        const int modelIndex = ModelIndex(in);
        const int modelFlags = in.IntWithin(0, 0, true);
        const int lodBias = in.IntWithin(-2, 4, false);
#ifndef DEDICATED
        // the module making this call and those after it (CL_G2API_InitGhoul2Model for the cgame and the UI)
        CurrentModule().slot = MODULES[in.Byte() % MODULES.size()];
#endif
        if (model[0] != '\0' && std::strlen(model) < sizeof(CGhoul2Info::mFileName)) {
            if (g2 == nullptr) {
                g2 = new CGhoul2Info_v;
            }
            G2Digest_Call<G2API_InitGhoul2Model>(*g2, model, modelIndex, 0, modelFlags, lodBias);
        }
        break;
    }
    case 1: { // SV_G2API_CleanGhoul2Models
        CGhoul2Info_v*& g2 = Instance(in);
        if (g2 != nullptr) {
            CleanInstance(g2);
        }
        break;
    }
    case 2: { // SV_G2API_SetBoneAnim
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        const int start = Frame(in);
        const int end = Frame(in);
        const auto flags = static_cast<boneFlags_t>(in.Word());
        const float speed = Value(in, 4.0f);
        const float setFrame = (in.Byte() & 1U) != 0 ? -1.0f : Value(in, 21400.0f);
        const int blend = in.IntWithin(-100, 1000, (in.Byte() & 7U) == 0);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_SetBoneAnim>(*g2, modelIndex, bone, start, end, flags, speed, time, setFrame, blend);
        }
        break;
    }
    case 3: { // SV_G2API_SetBoneAngles
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        vec3_t angles;
        Vector(in, 360.0f, angles);
        const auto flags = static_cast<boneFlags_t>(in.Word());
        const auto up = static_cast<orientations_t>(in.IntWithin(0, 6, (in.Byte() & 15U) == 0));
        const auto right = static_cast<orientations_t>(in.IntWithin(0, 6, (in.Byte() & 15U) == 0));
        const auto forward = static_cast<orientations_t>(in.IntWithin(0, 6, (in.Byte() & 15U) == 0));
        const int blend = in.IntWithin(-100, 1000, (in.Byte() & 7U) == 0);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_SetBoneAngles>(*g2, modelIndex, bone, angles, flags, up, right, forward, nullptr, blend, time);
        }
        break;
    }
    case 4: { // SV_G2API_GetBoneAnim
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        float frame = 0.0f;
        int start = 0;
        int end = 0;
        boneFlags_t flags{};
        float speed = 0.0f;
        if (g2 != nullptr) {
            G2Digest_Call<G2API_GetBoneAnim>(*g2, modelIndex, bone, time, &frame, &start, &end, &flags, &speed, nullptr);
        }
        break;
    }
    case 5: { // SV_G2API_RemoveBone
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_RemoveBone>(*g2, modelIndex, bone);
        }
        break;
    }
    case 6: { // SV_G2API_AddBolt
        const std::size_t slot = in.Byte() % instances.size();
        const int modelIndex = ModelIndex(in);
        if (instances[slot] != nullptr) {
            bolts[slot] = G2Digest_Call<G2API_AddBolt>(*instances[slot], modelIndex, (in.Byte() & 1U) != 0 ? bone : SURFACES[in.Byte() % SURFACES.size()]);
        }
        break;
    }
    case 7: { // SV_G2API_GetBoltMatrix
        const std::size_t slot = in.Byte() % instances.size();
        const int modelIndex = ModelIndex(in);
        const int bolt = (in.Byte() & 3U) != 0 ? bolts[slot] : in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        vec3_t angles;
        vec3_t position;
        vec3_t scale;
        Vector(in, 360.0f, angles);
        Vector(in, 8192.0f, position);
        Vector(in, 2.0f, scale);
        mdxaBone_t matrix{};
        const std::uint8_t method = in.Byte();
        if (instances[slot] != nullptr) {
            // SV_G2API_GetBoltMatrix's turned axes (twice: the inputs read as before the call no game made was
            // removed), SV_G2API_GetBoltMatrix_NoRecNoRot's the model's
            const g2BoltAxes_t axes = method % 3 == 2 ? g2BoltAxes_t::MODEL : g2BoltAxes_t::TURNED_90_Z;
            G2Digest_Call<G2API_GetBoltMatrix>(*instances[slot], modelIndex, bolt, &matrix, angles, position, time, nullptr, scale, axes);
        }
        break;
    }
    case 8: { // SV_G2API_SetSurfaceOnOff
        CGhoul2Info_v* g2 = Instance(in);
        const auto flags = static_cast<g2SurfaceFlags_t>(in.Word());
        if (g2 != nullptr) {
            G2Digest_Call<G2API_SetSurfaceOnOff>(*g2, 0, SURFACES[in.Byte() % SURFACES.size()], flags);
        }
        break;
    }
    case 9: { // SV_G2API_SetRootSurface
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_SetRootSurface>(*g2, modelIndex, SURFACES[in.Byte() % SURFACES.size()]);
        }
        break;
    }
    case 10: { // SV_G2API_SetNewOrigin
        const std::size_t slot = in.Byte() % instances.size();
        const int bolt = (in.Byte() & 3U) != 0 ? bolts[slot] : in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        if (instances[slot] != nullptr) {
            G2Digest_Call<G2API_SetNewOrigin>(*instances[slot], 0, bolt);
        }
        break;
    }
    case 11: { // SV_G2API_SetRagDoll: a phase, or a reset
        CGhoul2Info_v* g2 = Instance(in);
        CRagDollParams params{};
        Vector(in, 360.0f, params.angles);
        Vector(in, 8192.0f, params.position);
        Vector(in, 2.0f, params.scale);
        Vector(in, 90.0f, params.pelvisAnglesOffset);
        Vector(in, 64.0f, params.pelvisPositionOffset);
        params.fImpactStrength = Value(in, 100.0f);
        params.fShotStrength = Value(in, 100.0f);
        params.me = in.IntWithin(0, 1023, false);
        params.startFrame = Frame(in);
        params.endFrame = Frame(in);
        params.fromFall = in.IntWithin(0, 1, false) != 0;
        params.RagPhase = static_cast<CRagDollParams::ERagPhase>(in.IntWithin(0, 6, false));
        params.effectorsToTurnOff = static_cast<ragEffectorFlags_t>(in.Word());
        if (g2 != nullptr) {
            if ((in.Byte() & 7U) == 0) {
                G2Digest_Call<G2API_ResetRagDoll>(*g2);
            }
            else {
                G2Digest_Call<G2API_SetRagDoll>(*g2, &params, time);
            }
        }
        break;
    }
    case 12: { // SV_G2API_AnimateG2Models
        CGhoul2Info_v* g2 = Instance(in);
        CRagDollUpdateParams params{};
        Vector(in, 360.0f, params.angles);
        Vector(in, 8192.0f, params.position);
        Vector(in, 2.0f, params.scale);
        Vector(in, 1000.0f, params.velocity);
        params.me = in.IntWithin(0, 1023, false);
        params.settleFrame = Frame(in);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_AnimateG2Models>(*g2, time, &params);
        }
        break;
    }
    case 13: { // the ragdoll's effectors and constraints
        CGhoul2Info_v* g2 = Instance(in);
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
        if (g2 != nullptr) {
            switch (which % 6) {
            case 0:
                G2Digest_Call<G2API_RagPCJConstraint>(*g2, bone, a, b);
                break;
            case 1:
                G2Digest_Call<G2API_RagPCJGradientSpeed>(*g2, bone, speed);
                break;
            case 2:
                G2Digest_Call<G2API_RagEffectorGoal>(*g2, bone, (which & 8U) != 0 ? nullptr : a);
                break;
            case 3: { // SV_G2API_CopyGhoul2Pose, where a call no game made was: the input read as before
                CGhoul2Info_v* to = instances[(which / 6) % instances.size()];
                if (to != nullptr) {
                    G2Digest_Call<G2API_CopyGhoul2Pose>(*g2, *to);
                }
                break;
            }
            case 4:
                G2Digest_Call<G2API_RagEffectorKick>(*g2, bone, a);
                break;
            default:
                G2Digest_Call<G2API_RagForceSolve>(*g2, (which & 8U) != 0);
                break;
            }
        }
        break;
    }
    case 14: { // SV_G2API_CollisionDetect
        CGhoul2Info_v* g2 = Instance(in);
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
        const int flags = in.IntWithin(0, 0, true);
        const float radius = Value(in, 16.0f);
        std::array<CollisionRecord_t, MAX_G2_COLLISIONS> records{};
        if (g2 != nullptr) {
            G2Digest_Call<G2API_CollisionDetect>(records.data(), *g2, angles, position, time, ENTITYNUM_NONE, start, end, scale,
                                                 static_cast<EG2_Collision>(flags), radius);
        }
        break;
    }
    case 15: { // SV_G2API_DuplicateGhoul2Instance
        CGhoul2Info_v* from = Instance(in);
        CGhoul2Info_v*& to = Instance(in);
        if (from != nullptr && from != to) {
            if (to != nullptr) {
                CleanInstance(to);
            }
            // an instance allocated for the copy (SV_G2API_DuplicateGhoul2Instance)
            to = new CGhoul2Info_v;
            G2Digest_Call<G2API_CopyGhoul2Instance>(*from, *to, -1);
        }
        break;
    }
    case 16: { // SV_G2API_CopyGhoul2Instance
        CGhoul2Info_v* from = Instance(in);
        CGhoul2Info_v* to = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (from != nullptr && to != nullptr) {
            G2Digest_Call<G2API_CopyGhoul2Instance>(*from, *to, modelIndex);
        }
        break;
    }
    case 17: { // SV_G2API_CopySpecificGhoul2Model
        CGhoul2Info_v* from = Instance(in);
        const int modelFrom = ModelIndex(in);
        CGhoul2Info_v* to = Instance(in);
        const int modelTo = ModelIndex(in);
        if (from != nullptr && to != nullptr) {
            G2Digest_Call<G2API_CopySpecificG2Model>(*from, modelFrom, *to, modelTo);
        }
        break;
    }
    case 18: { // SV_G2API_RemoveGhoul2Model
        CGhoul2Info_v*& g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (g2 != nullptr) {
            FreeIfEmptied(g2, G2Digest_Call<G2API_RemoveGhoul2Model>(*g2, modelIndex));
        }
        break;
    }
    case 19: { // SV_G2API_SetBoltInfo, SV_G2API_GetGLAName, SV_G2API_GetSurfaceRenderStatus
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        const int info = in.IntWithin(0, 0, true);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_SetBoltInfo>(*g2, modelIndex, info);
            static_cast<void>(G2Digest_Call<G2API_GetGLAName>(*g2, modelIndex));
            static_cast<void>(G2Digest_Call<G2API_GetSurfaceRenderStatus>(*g2, modelIndex, SURFACES[in.Byte() % SURFACES.size()]));
        }
        break;
    }
    case 20: { // SV_G2API_SetSkin, SV_G2API_AbsurdSmoothing, SV_G2API_HaveWeGhoul2Models, SV_G2API_Ghoul2Size
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (g2 != nullptr) {
            // the smoothing's byte, its other bits the client's skin (the dedicated server registers none)
            const std::uint8_t bits = in.Byte();
#ifdef DEDICATED
            const qhandle_t skin = 0;
#else
            const qhandle_t skin = (bits >> 1U) % (FUZZ_SKINS + 1);
#endif
            G2Digest_Call<G2API_SetSkin>(*g2, modelIndex, skin, skin);
            G2Digest_Call<G2API_AbsurdSmoothing>(*g2, (bits & 1U) != 0);
            static_cast<void>(G2Digest_Call<G2API_HaveWeGhoul2Models>(*g2));
            static_cast<void>(G2Digest_Call<G2API_Ghoul2Size>(*g2));
        }
        break;
    }
    case 21: { // SV_G2API_GetSurfaceName
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        const int surface = in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        if (g2 != nullptr) {
            static_cast<void>(G2Digest_Call<G2API_GetSurfaceName>(*g2, modelIndex, surface));
        }
        break;
    }
    case 22: // the server's next frames, or a jump of up to a few hours; the server's time within an int
        time += (in.Byte() & 31U) != 0 ? in.IntWithin(0, 200, false) : in.IntWithin(0, 1 << 24, false);
        if (time > (1 << 30)) {
            time = 1000;
        }
        break;
    case 24: { // SV_G2API_SetBoneIKState
        CGhoul2Info_v* g2 = Instance(in);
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
        params.forceAnimOnBone = (in.Byte() & 1U) != 0;
        const auto state = static_cast<sharedEIKMoveState>(in.IntWithin(0, 1, false));
        if (g2 != nullptr) {
            // a null bone's name starts the inverse kinematics on the instance (G2_InitIK), as the game's first call does
            const char* name = (in.Byte() & 3U) == 0 ? nullptr : bone;
            G2Digest_Call<G2API_SetBoneIKState>(*g2, time, name, state, (in.Byte() & 7U) == 0 && state == sharedEIKMoveState::IKS_NONE ? nullptr : &params);
        }
        break;
    }
    case 25: { // SV_G2API_IKMove
        CGhoul2Info_v* g2 = Instance(in);
        sharedIKMoveParams_t params{};
        std::strncpy(params.boneName, bone, sizeof(params.boneName) - 1);
        Vector(in, 8192.0f, params.desiredOrigin);
        Vector(in, 8192.0f, params.origin);
        params.movementSpeed = Value(in, 10.0f);
        if (g2 != nullptr) {
            G2Digest_Call<G2API_IKMove>(*g2, time, &params);
        }
        break;
    }
#ifndef DEDICATED
    case 26: { // CL_G2API_AddSkinGore (the cgame's CG_AddGhoul2Mark), CL_G2API_ClearSkinGore
        CGhoul2Info_v* g2 = Instance(in);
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
        gore.depthStart = Value(in, 1000.0f);
        gore.depthEnd = Value(in, 1000.0f);
        gore.useTheta = (in.Byte() & 1U) != 0;
        gore.frontFaces = (in.Byte() & 1U) != 0;
        gore.backFaces = (in.Byte() & 1U) != 0;
        gore.growDuration = in.IntWithin(-1, 1000, false);
        gore.goreScaleStartFraction = Value(in, 1.0f);
        gore.lifeTime = in.IntWithin(0, 10000, false);
        gore.firstModel = in.IntWithin(0, 4, (in.Byte() & 7U) == 0);
        gore.fadeOutTime = in.IntWithin(0, 10000, false);
        const bool clear = (in.Byte() & 7U) == 0;
        if (g2 != nullptr) {
            if (clear) {
                G2Digest_Call<G2API_ClearSkinGore>(*g2);
            }
            else {
                G2Digest_Call<G2API_AddSkinGore>(*g2, gore);
            }
        }
        break;
    }
    case 27: { // CL_G2API_GetNumGoreMarks, CL_G2API_SkinlessModel
        CGhoul2Info_v* g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (g2 != nullptr) {
            static_cast<void>(G2Digest_Call<G2API_GetNumGoreMarks>(*g2, modelIndex));
            static_cast<void>(G2Digest_Call<G2API_SkinlessModel>(*g2, modelIndex));
        }
        break;
    }
    case 28: { // CGFX_PlayBoltedEffectID, CL_G2API_AttachEnt: an entity (an effect) bolted to a model's bolt
        const std::size_t slot = in.Byte() % instances.size();
        const int modelIndex = ModelIndex(in);
        const int bolt = (in.Byte() & 3U) != 0 ? bolts[slot] : in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        const int entNum = in.IntWithin(0, 1023, (in.Byte() & 7U) == 0);
        const int toModel = ModelIndex(in);
        if (instances[slot] != nullptr) {
            int boltInfo = 0;
            G2Digest_Call<G2API_AttachEnt>(&boltInfo, *instances[slot], modelIndex, bolt, entNum, toModel);
        }
        break;
    }
    case 29: { // CL_G2API_AttachG2Model (the UI's): a model bolted to another instance's bolt
        CGhoul2Info_v* from = Instance(in);
        const int modelFrom = ModelIndex(in);
        const std::size_t slot = in.Byte() % instances.size();
        const int bolt = (in.Byte() & 3U) != 0 ? bolts[slot] : in.IntWithin(-2, 64, (in.Byte() & 1U) != 0);
        const int toModel = ModelIndex(in);
        if (from != nullptr && instances[slot] != nullptr) {
            G2Digest_Call<G2API_AttachG2Model>(*from, modelFrom, *instances[slot], bolt, toModel);
        }
        break;
    }
    case 30: { // the instance drawn (the cgame's entity, RE_AddRefEntityToScene, its Ghoul2 surfaces), the back end
        CGhoul2Info_v* g2 = Instance(in);
        trRefEntity_t ent{};
        Vector(in, 360.0f, ent.e.angles);
        Vector(in, 256.0f, ent.e.origin);
        AnglesToAxis(ent.e.angles, ent.e.axis);
        Vector(in, 2.0f, ent.e.modelScale);
        ent.e.renderfx = static_cast<renderFxFlags_t>(in.Word());
        tr.refdef.time = time;
        tr.refdef.rdflags = (in.Byte() & 3U) == 0 ? refdefFlags_t::RDF_NOWORLDMODEL : refdefFlags_t::RDF_NONE;
        if (g2 != nullptr) {
            ent.e.ghoul2 = g2;
            R_AddGhoulSurfaces(&ent);
            DrawAddedSurfaces();
        }
        break;
    }
#endif
    default: // a model removed by its index, as the game's SV_G2API_HasGhoul2ModelOnIndex then SV_G2API_RemoveGhoul2Models
    {
        CGhoul2Info_v*& g2 = Instance(in);
        const int modelIndex = ModelIndex(in);
        if (g2 != nullptr && G2Digest_Call<G2API_HasGhoul2ModelOnIndex>(*g2, modelIndex)) {
            FreeIfEmptied(g2, G2Digest_Call<G2API_RemoveGhoul2Models>(*g2));
        }
        break;
    }
    }
}

} // namespace

#ifndef DEDICATED
// the rest of the renderer the models' cache and the drawing call: no culling, no light, one default shader, no skin;
// the surfaces kept for the back end, whose batch is emptied when it is full; no images, no lightmaps
cullResult_t R_CullLocalPointAndRadius(const vec3_t /*origin*/, float /*radius*/)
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
qhandle_t RE_RegisterShader(const char* /*name*/)
{
    return 0;
}
void KillTheShaderHashTable() {}
skin_t* R_GetSkinByHandle(qhandle_t hSkin)
{
    return G2Fuzz_Skin(hSkin, SURFACES, DefaultShader());
}
float ProjectRadius(float /*r*/, vec3_t /*location*/)
{
    return 1.0f;
}
void R_AddDrawSurf(surfaceType_t* surface, shader_t* /*shader*/, int /*fogIndex*/, int /*dlightMap*/)
{
    AddedSurfaces().push_back(surface);
}
void RB_CheckOverflow(int /*verts*/, int /*indexes*/)
{
    if (tess.numVertexes + 1000 >= SHADER_MAX_VERTEXES || tess.numIndexes + 6000 >= SHADER_MAX_INDEXES) {
        tess.numVertexes = 0;
        tess.numIndexes = 0;
    }
}
void R_Images_DeleteLightMaps() {}
bool RE_RegisterImages_LevelLoadEnd()
{
    return false;
}
const int lightmapsNone[MAXLIGHTMAPS] = {LIGHTMAP_NONE, LIGHTMAP_NONE, LIGHTMAP_NONE, LIGHTMAP_NONE};
const byte stylesDefault[MAXLIGHTMAPS] = {LS_NORMAL, LS_LSNONE, LS_LSNONE, LS_LSNONE};
// the renderer's start, its scene and the maps' models (a name starting with '#'), which the Ghoul2 calls never reach
void R_Init() {}
void RE_ClearScene() {}
void RE_LoadWorldMap_Actual(const char* /*name*/, world_t& /*worldData*/, int /*index*/) {}
// no glow pass: a surface's drawing frees it
bool g_bRenderGlowingObjects = false;
bool g_bDynamicGlowSupported = false;

// the cvars the renderer's files read, at the renderer's defaults; the ragdoll's on (broadsword 1), as a player sets it
cvar_t* r_lodbias = CvarGet("r_lodbias", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_lodscale = CvarGet("r_lodscale", "5", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_autolodscalevalue = CvarGet("r_autolodscalevalue", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_shadows = CvarGet("cg_shadows", "1", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_shadowRange = CvarGet("r_shadowRange", "1000", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_noServerGhoul2 = CvarGet("r_noserverghoul2", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_DynamicGlow = CvarGet("r_DynamicGlow", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_Ghoul2AnimSmooth = CvarGet("r_ghoul2animsmooth", "0.3", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_modelpoolmegs = CvarGet("r_modelpoolmegs", "20", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* r_verbose = CvarGet("r_verbose", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* broadsword = CvarGet("broadsword", "1", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* broadsword_kickorigin = CvarGet("broadsword_kickorigin", "1", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* broadsword_dontstopanim = CvarGet("broadsword_dontstopanim", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* broadsword_waitforshot = CvarGet("broadsword_waitforshot", "0", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* broadsword_ragtobase = CvarGet("broadsword_ragtobase", "2", cvarFlags_t::CVAR_NONE, nullptr);
cvar_t* broadsword_dircap = CvarGet("broadsword_dircap", "64", cvarFlags_t::CVAR_NONE, nullptr);
#endif

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    InitRenderer();
    G2Digest_FuzzStart();
    CurrentModule().slot = vmSlots_t::VM_GAME;
#ifndef DEDICATED
    // the surfaces of a drawing an error left in the middle, not drawn
    AddedSurfaces().clear();
#endif
    Reader in({data, size});
    Session session;
    try {
        for (int step = 0; step < 256 && !in.Done(); step++) {
            session.Call(in);
        }
    }
    catch (const Dropped&) {
        // the server's game ends: its instances go with it
    }
    session.End();
    G2Digest_FuzzEnd(data, size);
    return 0;
}
