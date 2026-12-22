/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// tr_model.cpp -- the renderers' models, the same in the three games' renderers (tr_model.h): a model registered by its
// name, its files kept in a cache across the levels, the MD3 meshes and their tags. Each renderer compiles it with its
// own tr_local.h (the arena of its registrations, R_RegistrationArena; the memory's functions, Mem_*, its engine's)

#include <tr_local.h>
#include <qcommon/sstring.h>

#include <shared/ghoul2/engine/G2_file.h>
#include <shared/ghoul2/engine/G2_trace.h>

#include <cstring>
#include <map>
#include <span>
#include <utility>
#include <vector>

#define LL(x) x = LittleLong(x)

static bool R_LoadMD3(model_t* mod, int lod, void* buffer, const char* name, bool& bAlreadyCached);

/*
Ghoul2 Insert Start
*/

typedef struct modelHash_s {
    char name[MAX_QPATH];
    qhandle_t handle;
    struct modelHash_s* next;

} modelHash_t;

constexpr int FILE_HASH_SIZE = 1024;
static modelHash_t* mhHashTable[FILE_HASH_SIZE];

/*
Ghoul2 Insert End
*/

// This stuff looks a bit messy, but it's kept here as black box, and nothing appears in any .H files for other
//	modules to worry about. I may make another module for this sometime.
//
typedef std::pair<int, int> StringOffsetAndShaderIndexDest_t;
typedef std::vector<StringOffsetAndShaderIndexDest_t> ShaderRegisterData_t;
struct CachedEndianedModelBinary_s {
    void* pModelDiskImage;
    int iAllocSize; // may be useful for mem-query, but I don't actually need it
    ShaderRegisterData_t ShaderRegisterData;
    int iLastLevelUsedOn;
    int iPAKFileCheckSum; // else -1 if not from PAK

    CachedEndianedModelBinary_s()
    {
        pModelDiskImage = nullptr;
        iAllocSize = 0;
        ShaderRegisterData.clear();
        iLastLevelUsedOn = -1;
        iPAKFileCheckSum = -1;
    }
};
typedef struct CachedEndianedModelBinary_s CachedEndianedModelBinary_t;
typedef std::map<sstring_t, CachedEndianedModelBinary_t> CachedModels_t;
static CachedModels_t* CachedModels = nullptr; // the important cache item.

// changed whenever a model may be freed, loaded again or its handle change (the Ghoul2 instances' model pointers and
// the skeletons' caches set up again)
static int modelGeneration = 1;
int R_ModelGeneration(void)
{
    return modelGeneration;
}

void RE_RegisterModels_StoreShaderRequest(const char* psModelFileName, const char* psShaderName, const int* piShaderIndexPoke)
{
    char sModelName[MAX_QPATH];

    Q_strncpyz(sModelName, psModelFileName, sizeof(sModelName));
    Q_strlwr(sModelName);

    CachedEndianedModelBinary_t& ModelBin = (*CachedModels)[sModelName];

    if (ModelBin.pModelDiskImage == nullptr) {
        assert(0); // should never happen, means that we're being called on a model that wasn't loaded
    }
    else {
        const int iNameOffset = psShaderName - (char*)ModelBin.pModelDiskImage;
        const int iPokeOffset = (char*)piShaderIndexPoke - (char*)ModelBin.pModelDiskImage;

        ModelBin.ShaderRegisterData.push_back(StringOffsetAndShaderIndexDest_t(iNameOffset, iPokeOffset));
    }
}

static const byte FakeGLAFile[] = {
    0x32, 0x4C, 0x47, 0x41, 0x06, 0x00, 0x00, 0x00, 0x2A, 0x64, 0x65, 0x66, 0x61, 0x75, 0x6C, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80,
    0x3F, 0x01, 0x00, 0x00, 0x00, 0x14, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x18, 0x01, 0x00, 0x00, 0x68, 0x00, 0x00, 0x00, 0x26, 0x01, 0x00, 0x00,
    0x04, 0x00, 0x00, 0x00, 0x4D, 0x6F, 0x64, 0x56, 0x69, 0x65, 0x77, 0x20, 0x69, 0x6E, 0x74, 0x65, 0x72, 0x6E, 0x61, 0x6C, 0x20, 0x64, 0x65, 0x66, 0x61,
    0x75, 0x6C, 0x74, 0x00, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD,
    0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0xCD, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF,
    0xFF, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xFD, 0xBF, 0xFE, 0x7F, 0xFE, 0x7F, 0xFE, 0x7F, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80};

// The tag of a model's file, by its extension: the file is read into the block the cache keeps
static memory::Tag ModelFileTag(const char* name)
{
    const char* const extension = COM_GetExtension(name);
    if (!Q_stricmp(extension, "glm")) {
        return memory::Tag::MODEL_GLM;
    }
    if (!Q_stricmp(extension, "gla")) {
        return memory::Tag::MODEL_GLA;
    }
    return memory::Tag::MODEL_MD3;
}

// returns true if loaded, and sets the supplied qbool to true if it was from cache (instead of disk)
//   (which we need to know to avoid LittleLong()ing everything again (well, the Mac needs to know anyway)...
//
static bool RE_RegisterModels_GetDiskFile(const char* psModelFileName, void** ppvBuffer, bool* pqbAlreadyCached)
{
    char sModelName[MAX_QPATH];

    Q_strncpyz(sModelName, psModelFileName, sizeof(sModelName));
    Q_strlwr(sModelName);

    CachedEndianedModelBinary_t& ModelBin = (*CachedModels)[sModelName];

    if (ModelBin.pModelDiskImage == nullptr) {
        // didn't have it cached, so try the disk...
        //

        // special case intercept first...
        //
        if (!strcmp(sDEFAULT_GLA_NAME ".gla", psModelFileName)) {
            // return fake params as though it was found on disk...
            //
            void* pvFakeGLAFile = Mem_Allocate(sizeof(FakeGLAFile), memory::Tag::MODEL_GLA);
            memcpy(pvFakeGLAFile, &FakeGLAFile[0], sizeof(FakeGLAFile));
            *ppvBuffer = pvFakeGLAFile;
            *pqbAlreadyCached = false; // faking it like this should mean that it works fine on the Mac as well
            return true;
        }

        const long length = ri.FS_ReadFileWithTag(sModelName, ppvBuffer, ModelFileTag(sModelName));
        *pqbAlreadyCached = false;

        // a model's file checked whole before its numbers are followed: a refused one never reaches the cache
        if (*ppvBuffer != nullptr && !G2_CheckFile(sModelName, *ppvBuffer, length)) {
            ri.FS_FreeFile(*ppvBuffer);
            *ppvBuffer = nullptr;
        }

        return (*ppvBuffer != nullptr);
    }
    else {
        *ppvBuffer = ModelBin.pModelDiskImage;
        *pqbAlreadyCached = true;
        return true;
    }
}

// if return == true, no further action needed by the caller...
//
// a file already cached gives its shaders again to the client's registration (the shaders are registered anew at each
// level); the server's looks none up
//
void* RE_RegisterModels_Malloc(int iSize, void* pvDiskBufferIfJustLoaded, const char* psModelFileName, bool* pqbAlreadyFound, memory::Tag eTag,
                               modelRegistration_t registration)
{
    char sModelName[MAX_QPATH];

    Q_strncpyz(sModelName, psModelFileName, sizeof(sModelName));
    Q_strlwr(sModelName);

    CachedEndianedModelBinary_t& ModelBin = (*CachedModels)[sModelName];

    if (ModelBin.pModelDiskImage == nullptr) {
        // ... then this entry has only just been created, ie we need to load it fully...
        //
        // the disk's buffer kept, read with its model's tag (ModelFileTag), rather than copied
        //
        // ... groan, but not if doing a limb hierarchy creation (some VV stuff?), in which case it's nullptr
        //
        if (!pvDiskBufferIfJustLoaded) {
            pvDiskBufferIfJustLoaded = Mem_Allocate(iSize, eTag);
        }

        ModelBin.pModelDiskImage = pvDiskBufferIfJustLoaded;
        ModelBin.iAllocSize = iSize;
        ModelBin.iPAKFileCheckSum = R_ModelPakChecksum(sModelName);

        *pqbAlreadyFound = false;
    }
    else {
        // if we already had this model entry, then re-register all the shaders it wanted...
        //
        if (registration == modelRegistration_t::CLIENT) {
            const int iEntries = ModelBin.ShaderRegisterData.size();
            for (int i = 0; i < iEntries; i++) {
                int iShaderNameOffset = ModelBin.ShaderRegisterData[i].first;
                int iShaderPokeOffset = ModelBin.ShaderRegisterData[i].second;

                const char* const psShaderName = &((char*)ModelBin.pModelDiskImage)[iShaderNameOffset];
                int* const piShaderPokePtr = (int*)&((char*)ModelBin.pModelDiskImage)[iShaderPokeOffset];

                shader_t* sh = R_FindShader(psShaderName, lightmapsNone, stylesDefault, true);

                if (sh->defaultShader) {
                    *piShaderPokePtr = 0;
                }
                else {
                    *piShaderPokePtr = sh->index;
                }
            }
        }
        *pqbAlreadyFound = true; // tell caller not to re-Endian or re-Shader this binary
    }

    ModelBin.iLastLevelUsedOn = RE_RegisterMedia_GetLevel();

    return ModelBin.pModelDiskImage;
}

// dump any models not being used by this level if we're running low on memory...
//
static int GetModelDataAllocSize(void)
{
    return static_cast<int>(Mem_TagBytes(memory::Tag::MODEL_MD3) + Mem_TagBytes(memory::Tag::MODEL_GLM) + Mem_TagBytes(memory::Tag::MODEL_GLA));
}
extern cvar_t* r_modelpoolmegs;
//
// return true if at least one cached model was freed (which tells the purge after a failed allocation to try again)
//
bool RE_RegisterModels_LevelLoadEnd(bool bDeleteEverythingNotUsedThisLevel /* = false */)
{
    // no cache before the models are set up (the dedicated server's, at its first map's start)
    if (!CachedModels) {
        return false;
    }
    modelGeneration++; // the models a Ghoul2 skeleton kept may be freed (R_ModelGeneration)
    bool bAtLeastoneModelFreed = false;

    if (gbInsideRegisterModel) {
        Q_DPrintln("(Inside RE_RegisterModel (a purge after a failed allocation?), exiting...");
    }
    else {
        int iLoadedModelBytes = GetModelDataAllocSize();
        // the dedicated server registers no r_modelpoolmegs (its renderer's settings are never registered): only an
        // allocation's failure frees its models, every one not of this level
        const int iMaxModelBytes = r_modelpoolmegs ? r_modelpoolmegs->integer * 1024 * 1024 : 0;

        for (CachedModels_t::iterator itModel = CachedModels->begin();
             itModel != CachedModels->end() && (bDeleteEverythingNotUsedThisLevel || iLoadedModelBytes > iMaxModelBytes);) {
            CachedEndianedModelBinary_t& CachedModel = (*itModel).second;

            bool bDeleteThis = false;

            if (bDeleteEverythingNotUsedThisLevel) {
                bDeleteThis = (CachedModel.iLastLevelUsedOn != RE_RegisterMedia_GetLevel());
            }
            else {
                bDeleteThis = (CachedModel.iLastLevelUsedOn < RE_RegisterMedia_GetLevel());
            }

            // if it wasn't used on this level, dump it...
            //
            if (bDeleteThis) {
                if (CachedModel.pModelDiskImage) {
                    G2_ForgetTriangleTrees(CachedModel.pModelDiskImage);
                    Mem_Free(CachedModel.pModelDiskImage);
                    // CachedModel.pModelDiskImage = nullptr;	// REM for reference, erase() call below negates the need for it.
                    bAtLeastoneModelFreed = true;
                }
                CachedModels->erase(itModel++);

                iLoadedModelBytes = GetModelDataAllocSize();
            }
            else {
                ++itModel;
            }
        }
    }

    return bAtLeastoneModelFreed;
}

// scan through all loaded models and see if their PAK checksums are still valid with the current pure PAK lists,
//	dump any that aren't (so people can't cheat by using models with huge spikes that show through walls etc)
//
void RE_RegisterModels_DumpNonPure(void)
{
    if (!CachedModels) { // the dedicated server's first map: no model yet
        return;
    }
    modelGeneration++; // the models a Ghoul2 skeleton kept may be freed (R_ModelGeneration)
    Q_DPrintln("RE_RegisterModels_DumpNonPure():");

    for (CachedModels_t::iterator itModel = CachedModels->begin(); itModel != CachedModels->end(); /* empty */) {
        bool bEraseOccured = false;

        const char* psModelName = (*itModel).first.c_str();
        CachedEndianedModelBinary_t& CachedModel = (*itModel).second;

        if (!R_ModelFileStillPure(psModelName, CachedModel.iPAKFileCheckSum)) {
            if (Q_stricmp(sDEFAULT_GLA_NAME ".gla", psModelName)) // don't dump "*default.gla", that's program internal anyway
            {
                // either this is not from a PAK, or it's from a non-pure one, so ditch it...
                //
                Q_DPrintln("Dumping none pure model \"{}\"", psModelName);

                if (CachedModel.pModelDiskImage) {
                    G2_ForgetTriangleTrees(CachedModel.pModelDiskImage);
                    Mem_Free(CachedModel.pModelDiskImage);
                    // CachedModel.pModelDiskImage = nullptr;	// REM for reference, erase() call below negates the need for it.
                }
                CachedModels->erase(itModel++);
                bEraseOccured = true;
            }
        }

        if (!bEraseOccured) {
            ++itModel;
        }
    }

    Q_DPrintln("RE_RegisterModels_DumpNonPure(): Ok");
}

void RE_RegisterModels_Info_f(void)
{
    int iTotalBytes = 0;
    if (!CachedModels) {
        Q_Println("{} bytes total ({:.2f}MB)", iTotalBytes, (float)iTotalBytes / 1024.0f / 1024.0f);
        return;
    }

    int iModels = CachedModels->size();
    int iModel = 0;

    for (CachedModels_t::iterator itModel = CachedModels->begin(); itModel != CachedModels->end(); ++itModel, iModel++) {
        CachedEndianedModelBinary_t& CachedModel = (*itModel).second;

        Q_Println("{}/{}: \"{}\" ({} bytes), lvl {}", iModel, iModels, (*itModel).first.c_str(), CachedModel.iAllocSize, CachedModel.iLastLevelUsedOn);

        iTotalBytes += CachedModel.iAllocSize;
    }
    Q_Println("{} bytes total ({:.2f}MB)", iTotalBytes, (float)iTotalBytes / 1024.0f / 1024.0f);
}

void RE_RegisterModels_DeleteAll(void)
{
    if (!CachedModels) { // the dedicated server's first map: no model yet
        return;
    }
    modelGeneration++; // the models a Ghoul2 skeleton kept are freed (R_ModelGeneration)

    for (CachedModels_t::iterator itModel = CachedModels->begin(); itModel != CachedModels->end();) {
        CachedEndianedModelBinary_t& CachedModel = (*itModel).second;

        if (CachedModel.pModelDiskImage) {
            G2_ForgetTriangleTrees(CachedModel.pModelDiskImage);
            Mem_Free(CachedModel.pModelDiskImage);
        }

        CachedModels->erase(itModel++);
    }
}

void RE_RegisterModels_Forget(const char* psModelFileName)
{
    char sModelName[MAX_QPATH];

    Q_strncpyz(sModelName, psModelFileName, sizeof(sModelName));
    Q_strlwr(sModelName);

    const CachedModels_t::iterator itModel = CachedModels->find(sModelName);
    if (itModel == CachedModels->end()) {
        return;
    }
    modelGeneration++; // a model's file freed (R_ModelGeneration)
    if (itModel->second.pModelDiskImage) {
        G2_ForgetTriangleTrees(itModel->second.pModelDiskImage);
        Mem_Free(itModel->second.pModelDiskImage);
    }
    CachedModels->erase(itModel);
}

static int giRegisterMedia_CurrentLevel = 0;
void RE_RegisterModels_LevelLoadBegin(const char* psMapName)
{
    modelGeneration++; // the models in use are registered again (R_ModelGeneration)

    tr.numBSPModels = 0;

    // at some stage I'll probably want to put some special logic here, like not incrementing the level number
    //	when going into a map like "brig" or something, so returning to the previous level doesn't require an
    //	asset reload etc, but for now...
    //
    // only bump level number if we're not on the same level.
    //	Note that this will hide uncached models, which is perhaps a bad thing?...
    //
    static char sPrevMapName[MAX_QPATH] = {0};
    if (Q_stricmp(psMapName, sPrevMapName)) {
        Q_strncpyz(sPrevMapName, psMapName, sizeof(sPrevMapName));
        giRegisterMedia_CurrentLevel++;
    }
}

int RE_RegisterMedia_GetLevel(void)
{
    return giRegisterMedia_CurrentLevel;
}

/*
** R_GetModelByHandle
*/
model_t* R_GetModelByHandle(qhandle_t index)
{
    model_t* mod;

    // out of range gets the defualt model
    if (index < 1 || index >= tr.numModels) {
        return tr.models[0];
    }

    mod = tr.models[index];

    return mod;
}

//===============================================================================

/*
** R_AllocModel
*/
model_t* R_AllocModel(void)
{
    model_t* mod;

    if (tr.numModels == MAX_MOD_KNOWN) {
        return nullptr;
    }

    mod = (model_t*)Mem_Allocate(R_RegistrationArena(), sizeof(*tr.models[tr.numModels]), memory::Tag::MODELS, memory::Fill::ZERO);
    mod->index = tr.numModels;
    tr.models[tr.numModels] = mod;
    tr.numModels++;

    return mod;
}

/*
Ghoul2 Insert Start
*/

/*
================
return a hash value for the filename
================
*/
static long generateHashValue(const char* fname, const int size)
{
    int i;
    long hash;
    char letter;

    hash = 0;
    i = 0;
    while (fname[i] != '\0') {
        letter = fname[i];
        if (letter >= 'A' && letter <= 'Z') { // tolower's result in the C locale, without a call per character:
            letter += 'a' - 'A';              // this hash runs at every ghoul2 call
        }
        if (letter == '.')
            break; // don't include extension
        if (letter == '\\')
            letter = '/'; // damn path names
        hash += (long)(letter) * (i + 119);
        i++;
    }
    hash &= (size - 1);
    return hash;
}

void RE_InsertModelIntoHash(const char* name, model_t* mod)
{
    int hash;
    modelHash_t* mh;

    hash = generateHashValue(name, FILE_HASH_SIZE);

    // insert this file into the hash table so we can look it up faster later
    mh = (modelHash_t*)Mem_Allocate(R_RegistrationArena(), sizeof(modelHash_t), memory::Tag::MODELS, memory::Fill::ZERO);

    mh->next = mhHashTable[hash];
    mh->handle = mod->index;
    strcpy(mh->name, name);
    mhHashTable[hash] = mh;
}
/*
Ghoul2 Insert End
*/

/*
====================
R_RegisterModel_Actual

Loads in a model for the given name

Zero will be returned if the model fails to load.
An entry will be retained for failed models as an
optimization to prevent disk rescanning if they are
asked for again.
====================
*/
static qhandle_t R_RegisterModel_Actual(const char* name, const modelRegistration_t registration)
{
    model_t* mod;
    unsigned* buf;
    int lod;
    int ident;
    bool loaded;
    int numLoaded;
    int md3Frames = 0; // the frames of the MD3's levels of detail loaded
    /*
    Ghoul2 Insert Start
    */
    int hash;
    modelHash_t* mh;
    /*
    Ghoul2 Insert End
    */

    if (!name || !name[0]) {
        Q_PrintlnWarning("RE_RegisterModel: NULL name");
        return 0;
    }

    if (strlen(name) >= MAX_QPATH) {
        Q_DPrintln("Model name exceeds MAX_QPATH");
        return 0;
    }

    /*
    Ghoul2 Insert Start
    */
    //
    // search the currently loaded models
    //
    hash = generateHashValue(name, FILE_HASH_SIZE);

    //
    // see if the model is already loaded
    //
    for (mh = mhHashTable[hash]; mh; mh = mh->next) {
        if (Q_stricmp(mh->name, name) == 0) {
            // a model that did not load gives 0 again: its record holds no file
            if (tr.models[mh->handle]->type == modtype_t::MOD_BAD) {
                return 0;
            }
            return mh->handle;
        }
    }

    if (name[0] == '#' && registration == modelRegistration_t::CLIENT) {
        char temp[MAX_QPATH];

        tr.numBSPModels++;
        RE_LoadWorldMap_Actual(Q_Format("maps/{}.bsp", name + 1).c_str(), tr.bspModels[tr.numBSPModels - 1],
                               tr.numBSPModels); // this calls R_LoadSubmodels which will put them into the Hash
        Q_FormatTo(std::span(temp, MAX_QPATH), "*{}-0", tr.numBSPModels);
        hash = generateHashValue(temp, FILE_HASH_SIZE);
        for (mh = mhHashTable[hash]; mh; mh = mh->next) {
            if (Q_stricmp(mh->name, temp) == 0) {
                return mh->handle;
            }
        }

        return 0;
    }

    if (name[0] == '*') { // don't create a bad model for a bsp model
        if (Q_stricmp(name, sDEFAULT_GLA_NAME ".gla")) {
            return 0;
        }
    }

    /*
    Ghoul2 Insert End
    */

    // allocate a new model_t

    if ((mod = R_AllocModel()) == nullptr) {
        Q_PrintlnWarning("RE_RegisterModel: R_AllocModel() failed for '{}'", name);
        return 0;
    }

    // only set the name after the model has been successfully loaded
    Q_strncpyz(mod->name, name, sizeof(mod->name));

    // make sure the render thread is stopped
    R_IssuePendingRenderCommands();

    int iLODStart = 0;
    if (registration == modelRegistration_t::CLIENT && strstr(name, ".md3")) {
        iLODStart = MD3_MAX_LODS - 1; // this loads the md3s in reverse so they can be biased
    }
    mod->numLods = 0;

    //
    // load the files
    //
    numLoaded = 0;

    for (lod = iLODStart; lod >= 0; lod--) {
        char filename[1024];

        strcpy(filename, name);

        if (lod != 0) {
            char namebuf[80];

            if (strrchr(filename, '.')) {
                *strrchr(filename, '.') = 0;
            }
            Q_FormatTo(namebuf, "_{}.md3", lod);
            strcat(filename, namebuf);
        }

        bool bAlreadyCached = false;
        if (!RE_RegisterModels_GetDiskFile(filename, (void**)&buf, &bAlreadyCached)) {
            // a level of detail missing under one loaded: the model refused (the drawing would read the missing one)
            if (numLoaded) {
                Q_PrintlnWarning("RE_RegisterModel: {} has its level of detail {} but not {} ({}): refused", name, lod + 1, lod, filename);
                goto fail;
            }
            continue;
        }

        // important that from now on we pass 'filename' instead of 'name' to all model load functions,
        //	because 'filename' accounts for any LOD mangling etc so guarantees unique lookups for yet more
        //	internal caching...
        //
        ident = *(unsigned*)buf;
        if (!bAlreadyCached) {
            LL(ident);
        }

        switch (ident) {
        // if you add any new types of model load in this switch-case, tell me,
        //	or copy what I've done with the cache scheme (-ste).
        //
        case MDXA_IDENT:
            loaded = R_LoadMDXA(mod, buf, filename, bAlreadyCached, registration);
            break;

        case MDXM_IDENT:
            loaded = R_LoadMDXM(mod, buf, filename, bAlreadyCached, registration);
            break;

        case MD3_IDENT:
            // the server's game registers Ghoul2's models only
            if (registration == modelRegistration_t::CLIENT) {
                loaded = R_LoadMD3(mod, lod, buf, filename, bAlreadyCached);
                break;
            }
            [[fallthrough]];

        default:
            Q_PrintlnWarning("RE_RegisterModel: unknown fileid for {}", filename);
            if (!bAlreadyCached) {
                ri.FS_FreeFile(buf);
            }
            goto fail;
        }

        if (!bAlreadyCached) { // important to check!!
            ri.FS_FreeFile(buf);
        }

        if (!loaded) {
            if (lod == 0) {
                goto fail;
            }
            else {
                break;
            }
        }
        else {
            // an MD3's levels of detail of one frame count: the drawing bounds an entity's frame by the first's, then
            // reads the frames of the level it draws
            if (mod->type == modtype_t::MOD_MESH) {
                if (numLoaded && mod->md3[lod]->numFrames != md3Frames) {
                    Q_PrintlnWarning("RE_RegisterModel: {} has {} frames, its next level of detail {}: refused", filename, mod->md3[lod]->numFrames, md3Frames);
                    goto fail;
                }
                md3Frames = mod->md3[lod]->numFrames;
            }
            mod->numLods++;
            numLoaded++;
            // if we have a valid model and are biased
            // so that we won't see any higher detail ones,
            // stop loading them (the client's bias: the server's game loads one level, without its renderer's settings)
            if (registration == modelRegistration_t::CLIENT && lod <= r_lodbias->integer) {
                break;
            }
        }
    }

    if (numLoaded) {
        // duplicate into higher lod spots that weren't
        // loaded, in case the user changes r_lodbias on the fly
        for (lod--; lod >= 0; lod--) {
            mod->numLods++;
            mod->md3[lod] = mod->md3[lod + 1];
        }

        /*
        Ghoul2 Insert Start
        */

        RE_InsertModelIntoHash(name, mod);
        return mod->index;
        /*
        Ghoul2 Insert End
        */
    }

fail:
    // we still keep the model_t around, so if the model name is asked for
    // again, we won't bother scanning the filesystem
    mod->type = modtype_t::MOD_BAD;
    RE_InsertModelIntoHash(name, mod);
    return 0;
}

// wrapper function needed to avoid problems with mid-function returns so I can safely use this bool to tell the
//	purge after a failed allocation whether it's safe to ditch any model caches...
//
// set during a registration and those it makes (a mesh registers its animation), put back after as it was before, an
// error that ends the registration (an exception) included
bool gbInsideRegisterModel = false;
qhandle_t R_RegisterModel(const char* name, modelRegistration_t registration)
{
    struct Inside {
        const bool before = gbInsideRegisterModel;
        Inside() { gbInsideRegisterModel = true; }
        ~Inside() { gbInsideRegisterModel = before; }
        Inside(const Inside&) = delete;
        Inside& operator=(const Inside&) = delete;
    } inside;

    return R_RegisterModel_Actual(name, registration);
}

qhandle_t RE_RegisterModel(const char* name)
{
    return R_RegisterModel(name, modelRegistration_t::CLIENT);
}

/*
=================
R_LoadMD3
=================
*/
static bool R_LoadMD3(model_t* mod, int lod, void* buffer, const char* mod_name, bool& bAlreadyCached)
{
    int i, j;
    md3Header_t* pinmodel;
    md3Surface_t* surf;
    md3Shader_t* shader;
    int version;
    int size;

    pinmodel = (md3Header_t*)buffer;
    //
    // read some fields from the binary, but only LittleLong() them when we know this wasn't an already-cached model...
    //
    version = pinmodel->version;
    size = pinmodel->ofsEnd;

    if (!bAlreadyCached) {
        LL(version);
        LL(size);
    }

    if (version != MD3_VERSION) {
        Q_PrintlnWarning("R_LoadMD3: {} has wrong version ({} should be {})", mod_name, version, MD3_VERSION);
        return false;
    }

    mod->type = modtype_t::MOD_MESH;
    mod->dataSize += size;

    bool bAlreadyFound = false;
    mod->md3[lod] = (md3Header_t*)RE_RegisterModels_Malloc(size, buffer, mod_name, &bAlreadyFound, memory::Tag::MODEL_MD3, modelRegistration_t::CLIENT);

    assert(bAlreadyCached == bAlreadyFound);

    if (!bAlreadyFound) {
        // horrible new hackery, if !bAlreadyFound then the cache has just taken the file's block, so we need to set the
        //	bool reference passed into this function to true, to tell the caller NOT to do an FS_Freefile since
        //	we've hijacked that memory block...
        //
        // Aaaargh. Kill me now...
        //
        bAlreadyCached = true;
        assert(mod->md3[lod] == buffer);
        //		memcpy( mod->md3[lod], buffer, size );	// and don't do this now, since it's the same thing

        LL(mod->md3[lod]->ident);
        LL(mod->md3[lod]->version);
        LL(mod->md3[lod]->numFrames);
        LL(mod->md3[lod]->numTags);
        LL(mod->md3[lod]->numSurfaces);
        LL(mod->md3[lod]->ofsFrames);
        LL(mod->md3[lod]->ofsTags);
        LL(mod->md3[lod]->ofsSurfaces);
        LL(mod->md3[lod]->ofsEnd);
    }

    if (mod->md3[lod]->numFrames < 1) {
        Q_PrintlnWarning("R_LoadMD3: {} has no frames", mod_name);
        return false;
    }

    if (bAlreadyFound) {
        return true; // All done. Stop, go no further, do not pass Go...
    }

    // swap all the surfaces (their limits checked with the file, ghoul2::CheckMd3File)
    surf = (md3Surface_t*)((byte*)mod->md3[lod] + mod->md3[lod]->ofsSurfaces);
    for (i = 0; i < mod->md3[lod]->numSurfaces; i++) {
        LL(surf->flags);
        LL(surf->numFrames);
        LL(surf->numShaders);
        LL(surf->numTriangles);
        LL(surf->ofsTriangles);
        LL(surf->numVerts);
        LL(surf->ofsShaders);
        LL(surf->ofsSt);
        LL(surf->ofsXyzNormals);
        LL(surf->ofsEnd);

        // change to surface identifier
        surf->ident = std::to_underlying(surfaceType_t::SF_MD3);

        // lowercase the surface name so skin compares are faster
        Q_strlwr(surf->name);

        // strip off a trailing _1 or _2
        // this is a crutch for q3data being a mess
        j = strlen(surf->name);
        if (j > 2 && surf->name[j - 2] == '_') {
            surf->name[j - 2] = 0;
        }

        // register the shaders
        shader = (md3Shader_t*)((byte*)surf + surf->ofsShaders);
        for (j = 0; j < surf->numShaders; j++, shader++) {
            shader_t* sh;

            sh = R_FindShader(shader->name, lightmapsNone, stylesDefault, true);
            if (sh->defaultShader) {
                shader->shaderIndex = 0;
            }
            else {
                shader->shaderIndex = sh->index;
            }
            RE_RegisterModels_StoreShaderRequest(mod_name, &shader->name[0], &shader->shaderIndex);
        }

        // find the next surface
        surf = (md3Surface_t*)((byte*)surf + surf->ofsEnd);
    }

    return true;
}

//=============================================================================

void R_ClearModels(void)
{
    modelGeneration++; // the models a Ghoul2 skeleton kept are made again (R_ModelGeneration)
    tr.numModels = 0;
    memset(mhHashTable, 0, sizeof(mhHashTable));
}

/*
===============
R_ModelInit
===============
*/
void R_ModelInit(void)
{
    static CachedModels_t singleton; // sorry vv, your dynamic allocation was a (false) memory leak
    CachedModels = &singleton;

    model_t* mod;

    // leave a space for nullptr model
    R_ClearModels();

    mod = R_AllocModel();
    mod->type = modtype_t::MOD_BAD;
}

/*
================
R_Modellist_f
================
*/
void R_Modellist_f(void)
{
    int i, j;
    model_t* mod;
    int total;
    int lods;

    total = 0;
    for (i = 1; i < tr.numModels; i++) {
        mod = tr.models[i];
        switch (mod->type) {
        default:
            assert(0);
            Q_Println("UNKNOWN  :      {}", mod->name);
            break;

        case modtype_t::MOD_BAD:
            Q_Println("MOD_BAD  :      {}", mod->name);
            break;

        case modtype_t::MOD_BRUSH:
            Q_Println("{:8} : ({}) {}", mod->dataSize, mod->numLods, mod->name);
            break;

        case modtype_t::MOD_MDXA:

            Q_Println("{:8} : ({}) {}", mod->dataSize, mod->numLods, mod->name);
            break;

        case modtype_t::MOD_MDXM:

            Q_Println("{:8} : ({}) {}", mod->dataSize, mod->numLods, mod->name);
            break;

        case modtype_t::MOD_MESH:

            lods = 1;
            for (j = 1; j < MD3_MAX_LODS; j++) {
                if (mod->md3[j] && mod->md3[j] != mod->md3[j - 1]) {
                    lods++;
                }
            }
            Q_Println("{:8} : ({}) {}", mod->dataSize, lods, mod->name);
            break;
        }
        total += mod->dataSize;
    }
    Q_Println("{:8} : Total models", total);
}

//=============================================================================

/*
================
R_GetTag for MD3s
================
*/
static md3Tag_t* R_GetTag(md3Header_t* mod, int frame, const char* tagName)
{
    md3Tag_t* tag;
    int i;

    // it is possible to have a bad frame while changing models, so don't error: the nearest of the file's
    if (frame >= mod->numFrames) {
        frame = mod->numFrames - 1;
    }
    else if (frame < 0) {
        frame = 0;
    }

    tag = (md3Tag_t*)((byte*)mod + mod->ofsTags) + frame * mod->numTags;
    for (i = 0; i < mod->numTags; i++, tag++) {
        if (!strcmp(tag->name, tagName)) {
            return tag; // found it
        }
    }

    return nullptr;
}

/*
================
R_LerpTag
================
*/
int R_LerpTag(orientation_t* tag, qhandle_t handle, int startFrame, int endFrame, float frac, const char* tagName)
{
    md3Tag_t *start, *end;
    int i;
    float frontLerp, backLerp;
    model_t* model;

    model = R_GetModelByHandle(handle);
    if (!model->md3[0]) {
        AxisClear(tag->axis);
        VectorClear(tag->origin);
        return false;
    }

    start = R_GetTag(model->md3[0], startFrame, tagName);
    end = R_GetTag(model->md3[0], endFrame, tagName);
    if (!start || !end) {
        AxisClear(tag->axis);
        VectorClear(tag->origin);
        return false;
    }

    frontLerp = frac;
    backLerp = 1.0f - frac;

    for (i = 0; i < 3; i++) {
        tag->origin[i] = start->origin[i] * backLerp + end->origin[i] * frontLerp;
        tag->axis[0][i] = start->axis[0][i] * backLerp + end->axis[0][i] * frontLerp;
        tag->axis[1][i] = start->axis[1][i] * backLerp + end->axis[1][i] * frontLerp;
        tag->axis[2][i] = start->axis[2][i] * backLerp + end->axis[2][i] * frontLerp;
    }
    VectorNormalize(tag->axis[0]);
    VectorNormalize(tag->axis[1]);
    VectorNormalize(tag->axis[2]);
    return true;
}

/*
====================
R_ModelBounds
====================
*/
void R_ModelBounds(qhandle_t handle, vec3_t mins, vec3_t maxs)
{
    model_t* model;
    md3Header_t* header;
    md3Frame_t* frame;

    model = R_GetModelByHandle(handle);

    if (model->bmodel) {
        VectorCopy(model->bmodel->bounds[0], mins);
        VectorCopy(model->bmodel->bounds[1], maxs);
        return;
    }

    if (!model->md3[0]) {
        VectorClear(mins);
        VectorClear(maxs);
        return;
    }

    header = model->md3[0];

    frame = (md3Frame_t*)((byte*)header + header->ofsFrames);

    VectorCopy(frame->bounds[0], mins);
    VectorCopy(frame->bounds[1], maxs);
}
