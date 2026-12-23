/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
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

// G2_API.cpp -- the Ghoul2 calls the engines make for their games and the instances' array: the same in the three
// games' renderers, each compiling it against its own headers (ghoul2/G2_skeleton.h, its renderer's tr_local.h), each
// tree's model registration and memory from its tr_ghoul2.cpp (G2_API.h)
#include <ghoul2/G2_skeleton.h>

#include <tr_local.h>

#include <qcommon/MiniHeap.h>
#include "G2_ragdoll.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <list>
#include <vector>

bool G2_NeedsRecalc(CGhoul2Info* ghlInfo, int frameNum);
static bool G2_TestModelPointers(CGhoul2Info* ghlInfo);

// the model an index names in an instance, nullptr for none: a game's call may give any int
static CGhoul2Info* G2_ModelOf(CGhoul2Info_v& ghoul2, int modelIndex)
{
    return ghoul2.InRange(modelIndex) ? &ghoul2[modelIndex] : nullptr;
}

//=====================================================================================================================
// the instances' array: the models' lists of every instance, known by their handles

static size_t GetSizeOfGhoul2Info(const CGhoul2Info& g2Info)
{
    size_t size = 0;

    // This is pretty ugly, but we don't want to save everything in the CGhoul2Info object.
    size += offsetof(CGhoul2Info, mTransformedVertsArray) - offsetof(CGhoul2Info, mModelindex);

    // Surface vector + size
    size += sizeof(int);
    size += g2Info.mSlist.size() * sizeof(surfaceInfo_t);

    // Bone vector + size
    size += sizeof(int);
    size += g2Info.mBlist.size() * sizeof(boneInfo_t);

    // Bolt vector + size
    size += sizeof(int);
    size += g2Info.mBltlist.size() * sizeof(boltInfo_t);

    return size;
}

static size_t SerializeGhoul2Info(char* buffer, const CGhoul2Info& g2Info)
{
    char* base = buffer;
    size_t blockSize;

    // Oh the ugliness...
    blockSize = offsetof(CGhoul2Info, mTransformedVertsArray) - offsetof(CGhoul2Info, mModelindex);
    memcpy(buffer, &g2Info.mModelindex, blockSize);
    buffer += blockSize;

    // Surfaces vector + size
    *(int*)buffer = g2Info.mSlist.size();
    buffer += sizeof(int);

    blockSize = g2Info.mSlist.size() * sizeof(surfaceInfo_t);
    memcpy(buffer, g2Info.mSlist.data(), g2Info.mSlist.size() * sizeof(surfaceInfo_t));
    buffer += blockSize;

    // Bones vector + size
    *(int*)buffer = g2Info.mBlist.size();
    buffer += sizeof(int);

    blockSize = g2Info.mBlist.size() * sizeof(boneInfo_t);
    memcpy(buffer, g2Info.mBlist.data(), g2Info.mBlist.size() * sizeof(boneInfo_t));
    buffer += blockSize;

    // Bolts vector + size
    *(int*)buffer = g2Info.mBltlist.size();
    buffer += sizeof(int);

    blockSize = g2Info.mBltlist.size() * sizeof(boltInfo_t);
    memcpy(buffer, g2Info.mBltlist.data(), g2Info.mBltlist.size() * sizeof(boltInfo_t));
    buffer += blockSize;

    return static_cast<size_t>(buffer - base);
}

static size_t DeserializeGhoul2Info(const char* buffer, CGhoul2Info& g2Info)
{
    const char* base = buffer;
    size_t size;

    size = offsetof(CGhoul2Info, mTransformedVertsArray) - offsetof(CGhoul2Info, mModelindex);
    memcpy(&g2Info.mModelindex, buffer, size);
    buffer += size;
    // the gore sets lived in the renderer restarted, which numbers its new sets from 1 again: a tag kept would name
    // another model's marks
    g2Info.mGoreSetTag = 0;

    // Surfaces vector
    size = *(int*)buffer;
    buffer += sizeof(int);

    g2Info.mSlist.assign((surfaceInfo_t*)buffer, (surfaceInfo_t*)buffer + size);
    buffer += sizeof(surfaceInfo_t) * size;

    // Bones vector
    size = *(int*)buffer;
    buffer += sizeof(int);

    g2Info.mBlist.assign((boneInfo_t*)buffer, (boneInfo_t*)buffer + size);
    buffer += sizeof(boneInfo_t) * size;
    // the angles' matrices computed again: the models' cache they were kept for may have been made again
    for (boneInfo_t& bone : g2Info.mBlist) {
        bone.anglesInputs.valid = false;
    }
    g2Info.mBlist.Changed();

    // Bolt vector
    size = *(int*)buffer;
    buffer += sizeof(int);

    g2Info.mBltlist.assign((boltInfo_t*)buffer, (boltInfo_t*)buffer + size);
    buffer += sizeof(boltInfo_t) * size;

    return static_cast<size_t>(buffer - base);
}

class Ghoul2InfoArray : public IGhoul2InfoArray {
    std::vector<CGhoul2Info> mInfos[MAX_G2_MODELS];
    int mIds[MAX_G2_MODELS];
    std::list<int> mFreeIndecies;
    void DeleteLow(int idx)
    {
        for (size_t model = 0; model < mInfos[idx].size(); model++) {
            if (mInfos[idx][model].mBoneCache) {
                RemoveBoneCache(mInfos[idx][model].mBoneCache);
                mInfos[idx][model].mBoneCache = nullptr;
            }
        }

        mInfos[idx].clear();

        // the next id past an int's range (about 2,100,000 frees of the slot): the slot's first id again
        if (mIds[idx] > INT_MAX - MAX_G2_MODELS) {
            mIds[idx] = MAX_G2_MODELS + idx; // rollover reset id to minimum value
            mFreeIndecies.push_back(idx);
        }
        else {
            mIds[idx] += MAX_G2_MODELS;
            mFreeIndecies.push_front(idx);
        }
    }

public:
    Ghoul2InfoArray()
    {
        for (int i = 0; i < MAX_G2_MODELS; i++) {
            mIds[i] = MAX_G2_MODELS + i;
            mFreeIndecies.push_back(i);
        }
    }

    ~Ghoul2InfoArray()
    {
        for (int i = 0; i < MAX_G2_MODELS; i++) {
            for (const CGhoul2Info& model : mInfos[i]) {
                DeleteGoreSet(model.mGoreSetTag);
                RemoveBoneCache(model.mBoneCache);
            }
            G2_ForgetSkinnedModels(mIds[i]);
        }
    }

    size_t GetSerializedSize() const
    {
        size_t size = 0;

        size += sizeof(int); // size of mFreeIndecies linked list
        size += mFreeIndecies.size() * sizeof(int);

        size += sizeof(mIds);

        for (size_t i = 0; i < MAX_G2_MODELS; i++) {
            size += sizeof(int); // size of the mInfos[i] vector

            for (size_t j = 0; j < mInfos[i].size(); j++) {
                size += GetSizeOfGhoul2Info(mInfos[i][j]);
            }
        }

        return size;
    }

    size_t Serialize(char* buffer) const
    {
        char* base = buffer;

        // Free indices
        *(int*)buffer = mFreeIndecies.size();
        buffer += sizeof(int);

        std::copy(mFreeIndecies.begin(), mFreeIndecies.end(), (int*)buffer);
        buffer += sizeof(int) * mFreeIndecies.size();

        // IDs
        memcpy(buffer, mIds, sizeof(mIds));
        buffer += sizeof(mIds);

        // Ghoul2 infos
        for (size_t i = 0; i < MAX_G2_MODELS; i++) {
            *(int*)buffer = mInfos[i].size();
            buffer += sizeof(int);

            for (size_t j = 0; j < mInfos[i].size(); j++) {
                buffer += SerializeGhoul2Info(buffer, mInfos[i][j]);
            }
        }

        return static_cast<size_t>(buffer - base);
    }

    size_t Deserialize(const char* buffer, size_t size)
    {
        const char* base = buffer;
        size_t count;

        // Free indices
        count = *(int*)buffer;
        buffer += sizeof(int);

        mFreeIndecies.assign((int*)buffer, (int*)buffer + count);
        buffer += sizeof(int) * count;

        // IDs
        memcpy(mIds, buffer, sizeof(mIds));
        buffer += sizeof(mIds);

        // Ghoul2 infos
        for (size_t i = 0; i < MAX_G2_MODELS; i++) {
            mInfos[i].clear();

            count = *(int*)buffer;
            buffer += sizeof(int);

            mInfos[i].resize(count);

            for (size_t j = 0; j < count; j++) {
                buffer += DeserializeGhoul2Info(buffer, mInfos[i][j]);
            }
        }

        return static_cast<size_t>(buffer - base);
    }

    int New()
    {
        if (mFreeIndecies.empty()) {
            assert(0);
            Q_Error(errorParm_t::ERR_FATAL, "Out of ghoul2 info slots");
        }
        // gonna pull from the front, doing a
        int idx = *mFreeIndecies.begin();
        mFreeIndecies.erase(mFreeIndecies.begin());
        return mIds[idx];
    }
    bool IsValid(int handle) const
    {
        if (handle <= 0) {
            return false;
        }
        assert((handle & G2_INDEX_MASK) >= 0 && (handle & G2_INDEX_MASK) < MAX_G2_MODELS); // junk handle
        if (mIds[handle & G2_INDEX_MASK] != handle)                                        // not a valid handle, could be old
        {
            return false;
        }
        return true;
    }
    void Delete(int handle)
    {
        if (handle <= 0) {
            return;
        }
        assert((handle & G2_INDEX_MASK) >= 0 && (handle & G2_INDEX_MASK) < MAX_G2_MODELS); // junk handle
        assert(mIds[handle & G2_INDEX_MASK] == handle);                                    // not a valid handle, could be old or garbage
        if (mIds[handle & G2_INDEX_MASK] == handle) {
            DeleteLow(handle & G2_INDEX_MASK);
            G2_ForgetSkinnedModels(handle);
        }
    }
    std::vector<CGhoul2Info>& Get(int handle)
    {
        assert(handle > 0);                                                                // null handle
        assert((handle & G2_INDEX_MASK) >= 0 && (handle & G2_INDEX_MASK) < MAX_G2_MODELS); // junk handle
        assert(mIds[handle & G2_INDEX_MASK] == handle);                                    // not a valid handle, could be old or garbage
        assert(!(handle <= 0 || (handle & G2_INDEX_MASK) < 0 || (handle & G2_INDEX_MASK) >= MAX_G2_MODELS || mIds[handle & G2_INDEX_MASK] != handle));

        return mInfos[handle & G2_INDEX_MASK];
    }
    const std::vector<CGhoul2Info>& Get(int handle) const
    {
        assert(handle > 0);
        assert(mIds[handle & G2_INDEX_MASK] == handle); // not a valid handle, could be old or garbage
        return mInfos[handle & G2_INDEX_MASK];
    }
};

static Ghoul2InfoArray* singleton = nullptr;
IGhoul2InfoArray& TheGhoul2InfoArray()
{
    if (!singleton) {
        singleton = new Ghoul2InfoArray;
    }
    return *singleton;
}

#define PERSISTENT_G2DATA "g2infoarray"

void RestoreGhoul2InfoArray()
{
    if (singleton == nullptr) {
        // Create the ghoul2 info array
        TheGhoul2InfoArray();

        size_t size;
        const void* data = ri.PD_Load(PERSISTENT_G2DATA, &size);
        if (data == nullptr) {
            return;
        }

#ifdef _DEBUG
        size_t read =
#endif
            singleton->Deserialize((const char*)data, size);
        G2_PersistentFree(data);
#ifdef _DEBUG
        assert(read == size);
#endif
    }
}

void SaveGhoul2InfoArray()
{
    size_t size = singleton->GetSerializedSize();
    void* data = G2_PersistentMalloc(size);
#ifdef _DEBUG
    size_t written =
#endif
        singleton->Serialize((char*)data);
#ifdef _DEBUG
    assert(written == size);
#endif
    if (!ri.PD_Store(PERSISTENT_G2DATA, data, size)) {
        Q_PrintlnError("Failed to store persistent renderer data.");
        return;
    }

    // the renderer started next makes its own array from what is stored: this library goes with its memory, which nothing
    // else would free
    delete singleton;
    singleton = nullptr;
}

//=====================================================================================================================
// a model's pointers into the models' cache

// a model's mesh and animation looked up by its name: false for a free index, a mesh that does not load or whose
// animation is not one (the model invalid, the game going on)
static bool G2_LookUpModel(CGhoul2Info* ghlInfo)
{
    ghlInfo->mValid = false;
    if (ghlInfo->mModelindex != -1) {
        ghlInfo->mModel = G2_RegisterModel(ghlInfo->mFileName);
        ghlInfo->currentModel = R_GetModelByHandle(ghlInfo->mModel);
        if (ghlInfo->currentModel) {
            if (ghlInfo->currentModel->mdxm) {
                if (ghlInfo->currentModelSize) {
                    if (ghlInfo->currentModelSize != ghlInfo->currentModel->mdxm->ofsEnd) {
                        Q_Error(errorParm_t::ERR_DROP, "Ghoul2 model was reloaded and has changed, map must be restarted.");
                    }
                }
                ghlInfo->currentModelSize = ghlInfo->currentModel->mdxm->ofsEnd;
                // the animation at the instance's offset from the mesh's (a level's copy of the humanoid's, 0 for its own)
                ghlInfo->animModel = R_GetModelByHandle(ghlInfo->currentModel->mdxm->animIndex + ghlInfo->animModelIndexOffset);
                if (ghlInfo->animModel) {
                    ghlInfo->aHeader = ghlInfo->animModel->mdxa;
                    if (ghlInfo->aHeader) {
                        if (ghlInfo->currentAnimModelSize) {
                            if (ghlInfo->currentAnimModelSize != ghlInfo->aHeader->ofsEnd) {
                                Q_Error(errorParm_t::ERR_DROP, "Ghoul2 model was reloaded and has changed, map must be restarted.");
                            }
                        }
                        ghlInfo->currentAnimModelSize = ghlInfo->aHeader->ofsEnd;
                        ghlInfo->mValid = true;
                    }
                }
            }
        }
    }
    if (!ghlInfo->mValid) {
        ghlInfo->currentModel = nullptr;
        ghlInfo->currentModelSize = 0;
        ghlInfo->animModel = nullptr;
        ghlInfo->currentAnimModelSize = 0;
        ghlInfo->aHeader = nullptr;
    }
    return ghlInfo->mValid;
}

// returns true if the model is properly set up, looked up again whatever it was
static bool G2_TestModelPointers(CGhoul2Info* ghlInfo)
{
    if (!ghlInfo) {
        return false;
    }
    return G2_LookUpModel(ghlInfo);
}

bool G2_SetupModelPointers(CGhoul2Info* ghlInfo) // returns true if the model is properly set up
{
    if (!ghlInfo) {
        return false;
    }
    // set up since the models' cache last changed: the same pointers (each set up looks the model up by its name)
    if (ghlInfo->mValid && ghlInfo->mSetupGeneration == R_ModelGeneration() && ghlInfo->mModelindex != -1) {
        return true;
    }
    G2_LookUpModel(ghlInfo);
    ghlInfo->mSetupGeneration = ghlInfo->mValid ? R_ModelGeneration() : 0;
    return ghlInfo->mValid;
}

bool G2_SetupModelPointers(CGhoul2Info_v& ghoul2) // returns true if any model is properly set up
{
    bool ret = false;
    for (int i = 0; i < ghoul2.size(); i++) {
        bool r = G2_SetupModelPointers(&ghoul2[i]);
        ret = ret || r;
    }
    return ret;
}

//=====================================================================================================================
// the instances and their models

// an instance's gore marks and models freed
void G2API_CleanGhoul2Models(CGhoul2Info_v& ghoul2)
{
    G2API_ClearSkinGore(ghoul2);
    ghoul2.clear();
}

qhandle_t G2API_PrecacheGhoul2Model(const char* fileName)
{
    return G2_RegisterModel(fileName);
}

// initialise all that needs to be on a new Ghoul II model
int G2API_InitGhoul2Model(CGhoul2Info_v& ghoul2, const char* fileName, int, qhandle_t customSkin, int modelFlags, int lodBias)
{
    // are we actually asking for a model to be loaded.
    if (!fileName || !fileName[0]) {
        return -1;
    }
    // a name its record holds
    if (strlen(fileName) >= sizeof(CGhoul2Info::mFileName)) {
        return -1;
    }

    // find a free spot in the list
    int model;
    for (model = 0; model < ghoul2.size(); model++) {
        if (ghoul2[model].mModelindex == -1) {
            ghoul2[model] = CGhoul2Info();
            break;
        }
    }
    if (model == ghoul2.size()) {
        // no more than an instance holds
        if (model >= G2_MAX_INSTANCE_MODELS) {
            return -1;
        }
        // the model tested before an entry is added: one that does not load leaves the list as it was
        CGhoul2Info info;
        Q_strncpyz(info.mFileName, fileName, sizeof(info.mFileName));
        info.mModelindex = 0;
        if (!G2_TestModelPointers(&info)) {
            return -1;
        }
        ghoul2.push_back(CGhoul2Info());
    }

    Q_strncpyz(ghoul2[model].mFileName, fileName, sizeof(ghoul2[model].mFileName));
    ghoul2[model].mModelindex = model;
    if (!G2_TestModelPointers(&ghoul2[model])) {
        ghoul2[model].mFileName[0] = 0;
        ghoul2[model].mModelindex = -1;
    }
    else {
        G2_Init_Bone_List(ghoul2[model].mBlist, ghoul2[model].aHeader->numBones);
        G2_Init_Bolt_List(ghoul2[model].mBltlist);
        ghoul2[model].mCustomSkin = customSkin;
        ghoul2[model].mLodBias = lodBias;
        ghoul2[model].mAnimFrameDefault = 0;
        ghoul2[model].mFlags = ghoul2Flags_t::GHOUL2_NONE;

        ghoul2[model].mModelBoltLink = -1;
    }
    return ghoul2[model].mModelindex;
}

bool G2API_HasGhoul2ModelOnIndex(CGhoul2Info_v& ghoul2, const int modelIndex)
{
    return ghoul2.InRange(modelIndex) && ghoul2[modelIndex].mModelindex != -1;
}

// a model's entry freed: its gore set, its skeleton and its lists
static void G2_FreeModel(CGhoul2Info& model)
{
    if (model.mGoreSetTag) {
        DeleteGoreSet(model.mGoreSetTag);
        model.mGoreSetTag = 0;
    }
    if (model.mBoneCache) {
        RemoveBoneCache(model.mBoneCache);
        model.mBoneCache = nullptr;
    }
    // set us to be the 'not active' state
    model = CGhoul2Info();
}

// the free entries at the list's end removed, the list freed once it holds no model (the instance's handle 0)
static void G2_TrimInstance(CGhoul2Info_v& ghoul2)
{
    int newSize = ghoul2.size();
    while (newSize > 0 && ghoul2[newSize - 1].mModelindex == -1) {
        newSize--;
    }
    if (newSize == 0) {
        ghoul2.clear();
    }
    else if (newSize != ghoul2.size()) {
        ghoul2.resize(newSize);
    }
}

bool G2API_RemoveGhoul2Model(CGhoul2Info_v& ghoul2, const int modelIndex)
{
    // sanity check
    if (!G2API_HasGhoul2ModelOnIndex(ghoul2, modelIndex)) {
        return false;
    }
    G2_FreeModel(ghoul2[modelIndex]);
    G2_TrimInstance(ghoul2);
    return true;
}

bool G2API_RemoveGhoul2Models(CGhoul2Info_v& ghoul2)
{ // remove 'em ALL!
    // sanity check
    if (!ghoul2.size()) {
        return false;
    }
    for (int modelIndex = 0; modelIndex < ghoul2.size(); modelIndex++) {
        if (ghoul2[modelIndex].mModelindex != -1) {
            G2_FreeModel(ghoul2[modelIndex]);
        }
    }
    G2_TrimInstance(ghoul2);
    return true;
}

// decide if we have Ghoul2 models associated with this ghoul list or not
bool G2API_HaveWeGhoul2Models(CGhoul2Info_v& ghoul2)
{
    for (int i = 0; i < ghoul2.size(); i++) {
        if (ghoul2[i].mModelindex != -1) {
            return true;
        }
    }
    return false;
}

bool G2API_IsGhoul2InfovValid(CGhoul2Info_v& ghoul2)
{
    return ghoul2.IsValid();
}

// the instance's handle, given to each list of models allocated and not again before its slot's ids wrap (about
// 2,100,000 frees of one slot), 0 for none: what a game keeps to know an instance again, which the list's address,
// given again by the heap once the list is freed, does not tell
int G2API_InstanceHandle(CGhoul2Info_v& ghoul2)
{
    return ghoul2.Handle();
}

int G2API_Ghoul2Size(CGhoul2Info_v& ghoul2)
{
    return ghoul2.size();
}

const char* G2API_GetModelName(CGhoul2Info_v& ghoul2, int modelIndex)
{
    if (!ghoul2.InRange(modelIndex)) {
        return "";
    }
    return ghoul2[modelIndex].mFileName;
}

// copy a model from one ghoul2 instance to another, and reset the root surface on the new model if need be
// NOTE if modelIndex = -1 then copy all the models
void G2API_CopyGhoul2Instance(CGhoul2Info_v& ghoul2From, CGhoul2Info_v& ghoul2To, int modelIndex)
{
    // an instance onto itself (one list, two handles to it) left as it is
    if (ghoul2From.IsValid() && ghoul2From.Handle() != ghoul2To.Handle()) {
        G2API_ClearSkinGore(ghoul2To); // the gore sets of the models replaced
        ghoul2To.DeepCopy(ghoul2From);

        //(since we are sharing this gore set with the copied instance we will have to increment
        // the reference count - if the goreset is "removed" while the refcount is > 0, the refcount
        // is decremented to avoid giving other instances an invalid pointer -rww)
        for (int model = 0; model < ghoul2To.size(); model++) {
            if (ghoul2To[model].mGoreSetTag) {
                CGoreSet* gore = FindGoreSet(ghoul2To[model].mGoreSetTag);
                assert(gore);
                if (gore) {
                    gore->mRefCount++;
                }
            }
        }
    }
}

void G2API_CopySpecificG2Model(CGhoul2Info_v& ghoul2From, int modelFrom, CGhoul2Info_v& ghoul2To, int modelTo)
{
    // assume we actually have a model to copy from, onto one of the models an instance may hold
    if (ghoul2From.InRange(modelFrom) && modelTo >= 0 && modelTo < G2_MAX_INSTANCE_MODELS) {
        // if we don't have enough models on the to side, resize us so we do
        if (ghoul2To.size() <= modelTo) {
            ghoul2To.resize(modelTo + 1);
        }
        // remove the bonecache before we stomp over this instance, and give back its gore set
        if (ghoul2To[modelTo].mBoneCache) {
            RemoveBoneCache(ghoul2To[modelTo].mBoneCache);
            ghoul2To[modelTo].mBoneCache = nullptr;
        }
        if (ghoul2To[modelTo].mGoreSetTag && &ghoul2To[modelTo] != &ghoul2From[modelFrom]) {
            DeleteGoreSet(ghoul2To[modelTo].mGoreSetTag);
            ghoul2To[modelTo].mGoreSetTag = 0;
        }
        ghoul2To[modelTo] = ghoul2From[modelFrom];
        // the copy's own skeleton and skinned vertices, made when it is first evaluated, as an instance's copy makes them
        // (DeepCopy): the source's freed with the source, not twice; one more owner of the gore set both name
        ghoul2To[modelTo].mBoneCache = nullptr;
        ghoul2To[modelTo].mTransformedVertsArray = nullptr;
        ghoul2To[modelTo].mSkelFrameNum = 0;
        ghoul2To[modelTo].mMeshFrameNum = 0;
        if (CGoreSet* gore = ghoul2To[modelTo].mGoreSetTag ? FindGoreSet(ghoul2To[modelTo].mGoreSetTag) : nullptr) {
            gore->mRefCount++;
        }
    }
}

// an instance's models copied with their skeletons into another of the same models (G2_CopyPose); false when the
// two do not hold the same number of models
bool G2API_CopyGhoul2Pose(CGhoul2Info_v& g2From, CGhoul2Info_v& g2To)
{
    if (!g2From.IsValid() || !g2To.IsValid() || g2From.size() != g2To.size()) {
        return false;
    }
    for (int i = 0; i < g2From.size(); i++) {
        G2_CopyPose(g2To[i], g2From[i]);
    }
    return true;
}

// each model's drawn skin from the game's list of G2_GAME_SKINS, by its custom skin's index in it: none for an index
// out of the list (the single player's sabers set -1)
void G2API_SetGhoul2ModelIndexes(CGhoul2Info_v& ghoul2, qhandle_t* modelList, qhandle_t* skinList)
{
    for (int i = 0; i < ghoul2.size(); i++) {
        if (ghoul2[i].mModelindex != -1) {
            const int skin = ghoul2[i].mCustomSkin;
            ghoul2[i].mSkin = skin >= 0 && skin < G2_GAME_SKINS ? skinList[skin] : 0;
        }
    }
}

void G2API_AbsurdSmoothing(CGhoul2Info_v& ghoul2, bool status)
{
    if (!ghoul2.InRange(0)) { // no model
        return;
    }
    CGhoul2Info* ghlInfo = &ghoul2[0];

    if (status) { // turn it on
        ghlInfo->mFlags |= ghoul2Flags_t::GHOUL2_CRAZY_SMOOTH;
    }
    else { // off
        ghlInfo->mFlags &= ~ghoul2Flags_t::GHOUL2_CRAZY_SMOOTH;
    }
}

// see if surfs have any shader info...
bool G2API_SkinlessModel(CGhoul2Info_v& ghoul2, int modelIndex)
{
    // no model: no surface with a shader, as for a model not set up
    CGhoul2Info* g2 = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(g2)) {
        const model_t* mod = g2->currentModel;

        if (mod && mod->mdxm) {
            mdxmSurfHierarchy_t* surf = (mdxmSurfHierarchy_t*)((byte*)mod->mdxm + mod->mdxm->ofsSurfHierarchy);

            for (int i = 0; i < mod->mdxm->numSurfaces; i++) {
                if (surf->shader[0]) { // found a surface with a shader name, ok.
                    return false;
                }

                surf = (mdxmSurfHierarchy_t*)((byte*)surf + G2_SurfaceInfoBytes(surf));
            }
        }
    }

    // found nothing.
    return true;
}

//=====================================================================================================================
// a model's skin and surfaces

bool G2API_SetSkin(CGhoul2Info_v& ghoul2, int modelIndex, qhandle_t customSkin, qhandle_t renderSkin)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        ghlInfo->mCustomSkin = customSkin;
        if (renderSkin) { // this is going to set the surfs on/off matching the skin file
            G2_SetSurfaceOnOffFromSkin(ghlInfo, renderSkin);
        }
        return true;
    }
    return false;
}

bool G2API_SetSurfaceOnOff(CGhoul2Info_v& ghoul2, int modelIndex, const char* surfaceName, const g2SurfaceFlags_t flags)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        // ensure we flush the cache
        ghlInfo->mMeshFrameNum = 0;
        return G2_SetSurfaceOnOff(ghlInfo, surfaceName, flags);
    }
    return false;
}

bool G2API_SetRootSurface(CGhoul2Info_v& ghoul2, const int modelIndex, const char* surfaceName)
{
    if (ghoul2.InRange(modelIndex) && G2_SetupModelPointers(ghoul2)) {
        return G2_SetRootSurface(ghoul2, modelIndex, surfaceName);
    }
    return false;
}

std::optional<g2SurfaceFlags_t> G2API_GetSurfaceRenderStatus(CGhoul2Info_v& ghoul2, int modelIndex, const char* surfaceName)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        return G2_IsSurfaceRendered(ghlInfo, surfaceName, ghlInfo->mSlist);
    }
    return std::nullopt;
}

char* G2API_GetSurfaceName(CGhoul2Info_v& ghoul2, int modelIndex, int surfNumber)
{
    static char noSurface[1] = "";
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    // one of the model's surfaces: a game's call may give any int
    if (G2_SetupModelPointers(ghlInfo) && surfNumber >= 0 && surfNumber < ghlInfo->currentModel->mdxm->numSurfaces) {
        const mdxmSurface_t* surf = (mdxmSurface_t*)G2_FindSurface(ghlInfo->currentModel, surfNumber, 0);
        if (surf) {
            mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)ghlInfo->currentModel->mdxm + sizeof(mdxmHeader_t));
            mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surf->thisSurfaceIndex]);
            return surfInfo->name;
        }
    }
    return noSurface;
}

void G2API_ListSurfaces(CGhoul2Info_v& ghoul2, int modelIndex)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        G2_List_Model_Surfaces(ghlInfo->mFileName);
    }
}

//=====================================================================================================================
// a model's bones and animations

// a model whose bones a call may set: set up, not in the ragdoll
static CGhoul2Info* G2_PosedModelOf(CGhoul2Info_v& ghoul2, int modelIndex)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (!G2_SetupModelPointers(ghlInfo) || Any(ghlInfo->mFlags & ghoul2Flags_t::GHOUL2_RAG_STARTED)) {
        return nullptr;
    }
    return ghlInfo;
}

bool G2API_SetBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int startFrame, const int endFrame, const boneFlags_t flags,
                       const float animSpeed, const int currentTime, const float setFrame, const int blendTime)
{
    CGhoul2Info* ghlInfo = G2_PosedModelOf(ghoul2, modelIndex);

    if (boneName && ghlInfo) {
        // ensure we flush the cache
        ghlInfo->mSkelFrameNum = 0;
        // the frames bounded by the animation's file there
        return G2_Set_Bone_Anim(ghlInfo, ghlInfo->mBlist, boneName, startFrame, endFrame, flags, animSpeed, currentTime, setFrame, blendTime);
    }
    return false;
}

bool G2API_SetBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index, const int startFrame, const int endFrame, const boneFlags_t flags,
                            const float animSpeed, const int currentTime, const float setFrame, const int blendTime)
{
    CGhoul2Info* ghlInfo = G2_PosedModelOf(ghoul2, modelIndex);

    if (ghlInfo) {
        // ensure we flush the cache
        ghlInfo->mSkelFrameNum = 0;
        if (index >= 0 && index < (int)ghlInfo->mBlist.size()) {
            // the frames bounded by the animation's file there
            return G2_Set_Bone_Anim_Index(ghlInfo->mBlist, index, startFrame, endFrame, flags, animSpeed, currentTime, setFrame, blendTime,
                                          ghlInfo->aHeader->numFrames);
        }
    }
    return false;
}

bool G2API_GetBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int currentTime, float* currentFrame, int* startFrame,
                       int* endFrame, boneFlags_t* flags, float* animSpeed, qhandle_t*)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        return G2_Get_Bone_Anim(ghlInfo, ghlInfo->mBlist, boneName, currentTime, currentFrame, startFrame, endFrame, flags, animSpeed);
    }
    return false;
}

// a bone's animation by its index; on failure the outputs given the frames 0 to 1 at speed 1, no flags
bool G2API_GetBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int iBoneIndex, const int currentTime, float* currentFrame, int* startFrame,
                            int* endFrame, boneFlags_t* flags, float* animSpeed, qhandle_t*)
{
    bool ret = false;
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo) && iBoneIndex >= 0 && iBoneIndex < (int)ghlInfo->mBlist.size() &&
        Any(ghlInfo->mBlist[iBoneIndex].flags & (boneFlags_t::BONE_ANIM_OVERRIDE_LOOP | boneFlags_t::BONE_ANIM_OVERRIDE))) {
        int sf, ef;
        ret = G2_Get_Bone_Anim_Index(ghlInfo->mBlist, iBoneIndex, currentTime, currentFrame, &sf, &ef, flags, animSpeed, ghlInfo->aHeader->numFrames);
        if (endFrame) {
            *endFrame = ef;
        }
        if (startFrame) {
            *startFrame = sf;
        }
    }
    if (!ret) {
        if (endFrame) {
            *endFrame = 1;
        }
        if (startFrame) {
            *startFrame = 0;
        }
        if (flags) {
            *flags = boneFlags_t::BONE_NONE;
        }
        if (currentFrame) {
            *currentFrame = 0.0f;
        }
        if (animSpeed) {
            *animSpeed = 1.0f;
        }
    }
    return ret;
}

bool G2API_GetAnimRange(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, int* startFrame, int* endFrame)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (boneName && G2_SetupModelPointers(ghlInfo)) {
        return G2_Get_Bone_Anim_Range(ghlInfo, ghlInfo->mBlist, boneName, startFrame, endFrame);
    }
    return false;
}

bool G2API_GetAnimRangeIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int boneIndex, int* startFrame, int* endFrame)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo) && boneIndex >= 0 && boneIndex < (int)ghlInfo->mBlist.size()) {
        return G2_Get_Bone_Anim_Range_Index(ghlInfo->mBlist, boneIndex, startFrame, endFrame);
    }
    return false;
}

bool G2API_PauseBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int currentTime)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (boneName && G2_SetupModelPointers(ghlInfo)) {
        return G2_Pause_Bone_Anim(ghlInfo, ghlInfo->mBlist, boneName, currentTime);
    }
    return false;
}

bool G2API_PauseBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int boneIndex, const int currentTime)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo) && boneIndex >= 0 && boneIndex < (int)ghlInfo->mBlist.size()) {
        return G2_Pause_Bone_Anim_Index(ghlInfo->mBlist, boneIndex, currentTime, ghlInfo->aHeader->numFrames);
    }
    return false;
}

bool G2API_StopBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (boneName && G2_SetupModelPointers(ghlInfo)) {
        return G2_Stop_Bone_Anim(ghlInfo, ghlInfo->mBlist, boneName);
    }
    return false;
}

bool G2API_StopBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo) && index >= 0 && index < (int)ghlInfo->mBlist.size()) {
        return G2_Stop_Bone_Anim_Index(ghlInfo->mBlist, index);
    }
    return false;
}

bool G2API_SetBoneAngles(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const vec3_t angles, const boneFlags_t flags,
                         const orientations_t up, const orientations_t left, const orientations_t forward, qhandle_t*, int blendTime, int currentTime)
{
    CGhoul2Info* ghlInfo = G2_PosedModelOf(ghoul2, modelIndex);

    if (boneName && ghlInfo) {
        // ensure we flush the cache
        ghlInfo->mSkelFrameNum = 0;
        return G2_Set_Bone_Angles(ghlInfo, ghlInfo->mBlist, boneName, angles, flags, up, left, forward, blendTime, currentTime);
    }
    return false;
}

bool G2API_SetBoneAnglesIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index, const vec3_t angles, const boneFlags_t flags,
                              const orientations_t yaw, const orientations_t pitch, const orientations_t roll, qhandle_t*, int blendTime, int currentTime)
{
    CGhoul2Info* ghlInfo = G2_PosedModelOf(ghoul2, modelIndex);

    if (ghlInfo) {
        // ensure we flush the cache
        ghlInfo->mSkelFrameNum = 0;
        if (index >= 0 && index < (int)ghlInfo->mBlist.size()) {
            return G2_Set_Bone_Angles_Index(ghlInfo, ghlInfo->mBlist, index, angles, flags, yaw, pitch, roll, blendTime, currentTime);
        }
    }
    return false;
}

bool G2API_RemoveBone(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (boneName && G2_SetupModelPointers(ghlInfo)) {
        // ensure we flush the cache
        ghlInfo->mSkelFrameNum = 0;
        return G2_Remove_Bone(ghlInfo, ghlInfo->mBlist, boneName);
    }
    return false;
}

int G2API_GetBoneIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, bool bAddIfNotFound)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (boneName && G2_SetupModelPointers(ghlInfo)) {
        return G2_Get_Bone_Index(ghlInfo, boneName, bAddIfNotFound);
    }
    return -1;
}

bool G2API_SetAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    // Is This A Valid G2 Model?
    //---------------------------
    if (ghlInfo) {
        // Is This A New Anim Index?
        //---------------------------
        if (ghlInfo->animModelIndexOffset != index) {
            // an animation with the bones of the mesh's own at that offset from it (the level's copy of the humanoid's,
            // registered after it): a game's call may give any int, any model of the cache
            if (index != 0) {
                if (!G2_SetupModelPointers(ghlInfo)) {
                    return false;
                }
                const qhandle_t own = ghlInfo->currentModel->mdxm->animIndex;
                const std::int64_t handle = std::int64_t{own} + index;
                const model_t* animation = handle >= 1 && handle < tr.numModels ? R_GetModelByHandle(static_cast<qhandle_t>(handle)) : nullptr;
                if (!animation || !animation->mdxa || animation->mdxa->numBones != R_GetModelByHandle(own)->mdxa->numBones) {
                    return false;
                }
            }
            ghlInfo->animModelIndexOffset = index;
            ghlInfo->currentAnimModelSize = 0; // Clear anim size so SetupModelPointers recalcs
            ghlInfo->mSetupGeneration = 0;     // the animation file's pointers set up again at the next call, at the new offset

            // Kill All Existing Animation, Blending, Etc.
            //---------------------------------------------
            for (size_t bone = 0; bone < ghlInfo->mBlist.size(); bone++) {
                ghlInfo->mBlist[bone].flags &= ~(boneFlags_t::BONE_ANIM_TOTAL);
                ghlInfo->mBlist[bone].flags &= ~(boneFlags_t::BONE_ANGLES_TOTAL);
            }
        }
        return true;
    }
    return false;
}

int G2API_GetAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (ghlInfo) {
        return ghlInfo->animModelIndexOffset;
    }
    return 0;
}

// the name of the model's animation, as its mesh gives it: the humanoid's while the single player plays a level's copy
char* G2API_GetGLAName(CGhoul2Info_v& ghoul2, const int modelIndex)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        return ghlInfo->currentModel->mdxm->animName;
    }
    return nullptr;
}

const char* G2API_GetAnimFileNameIndex(qhandle_t modelIndex)
{
    const model_t* mod_m = R_GetModelByHandle(modelIndex);
    if (mod_m && mod_m->mdxm) {
        return mod_m->mdxm->animName;
    }
    return "";
}

// as above, but gets the internal embedded name, not the name of the disk file.
// This is needed for some unfortunate jiggery-hackery to do with frameskipping & the animevents.cfg file
//
const char* G2API_GetAnimFileInternalNameIndex(qhandle_t modelIndex)
{
    const model_t* mod_a = R_GetModelByHandle(modelIndex);
    if (mod_a && mod_a->mdxa) {
        return mod_a->mdxa->name;
    }
    return "";
}

void G2API_ListBones(CGhoul2Info_v& ghoul2, int modelIndex, int frame)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo)) {
        G2_List_Model_Bones(ghlInfo->mFileName, frame);
    }
}

//=====================================================================================================================
// the ragdoll and the inverse kinematics

// rww - RAGDOLL_BEGIN
void G2API_SetRagDoll(CGhoul2Info_v& ghoul2, CRagDollParams* parms, int currentTime)
{
    G2_SetRagDoll(ghoul2, parms, currentTime);
}

void G2API_ResetRagDoll(CGhoul2Info_v& ghoul2)
{
    G2_ResetRagDoll(ghoul2);
}

void G2API_AnimateG2Models(CGhoul2Info_v& ghoul2, int currentTime, CRagDollUpdateParams* params)
{
    // Walk the list and find all models that are active
    for (int model = 0; model < ghoul2.size(); model++) {
        if (ghoul2[model].mModel) {
            G2_Animate_Bone_List(ghoul2, currentTime, model, params);
        }
    }
}
// rww - RAGDOLL_END

static inline boneInfo_t* G2_GetRagBoneConveniently(CGhoul2Info_v& ghoul2, const char* boneName)
{
    if (!ghoul2.InRange(0)) { // no model
        return nullptr;
    }
    CGhoul2Info* ghlInfo = &ghoul2[0];

    if (!Any(ghlInfo->mFlags & ghoul2Flags_t::GHOUL2_RAG_STARTED)) { // can't do this if not in ragdoll
        return nullptr;
    }

    int boneIndex = G2_Find_Bone_Rag(ghlInfo, ghlInfo->mBlist, boneName);

    if (boneIndex < 0) { // bad bone specification
        return nullptr;
    }

    boneInfo_t* bone = &ghlInfo->mBlist[boneIndex];

    if (!Any(bone->flags & boneFlags_t::BONE_ANGLES_RAGDOLL)) { // only want to return rag bones
        return nullptr;
    }

    return bone;
}

bool G2API_RagPCJConstraint(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t min, vec3_t max)
{
    boneInfo_t* bone = G2_GetRagBoneConveniently(ghoul2, boneName);

    if (!bone) {
        return false;
    }

    if (!Any(bone->RagFlags & ragBoneFlags_t::RAG_PCJ)) { // this function is only for PCJ bones
        return false;
    }

    VectorCopy(min, bone->minAngles);
    VectorCopy(max, bone->maxAngles);

    return true;
}

bool G2API_RagPCJGradientSpeed(CGhoul2Info_v& ghoul2, const char* boneName, const float speed)
{
    boneInfo_t* bone = G2_GetRagBoneConveniently(ghoul2, boneName);

    if (!bone) {
        return false;
    }

    if (!Any(bone->RagFlags & ragBoneFlags_t::RAG_PCJ)) { // this function is only for PCJ bones
        return false;
    }

    bone->overGradSpeed = speed;

    return true;
}

bool G2API_RagEffectorGoal(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t pos)
{
    boneInfo_t* bone = G2_GetRagBoneConveniently(ghoul2, boneName);

    if (!bone) {
        return false;
    }

    if (!Any(bone->RagFlags & ragBoneFlags_t::RAG_EFFECTOR)) { // this function is only for effectors
        return false;
    }

    if (!pos) { // go back to none in case we have one then
        bone->hasOverGoal = false;
    }
    else {
        VectorCopy(pos, bone->overGoalSpot);
        bone->hasOverGoal = true;
    }
    return true;
}

bool G2API_RagEffectorKick(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t velocity)
{
    boneInfo_t* bone = G2_GetRagBoneConveniently(ghoul2, boneName);

    if (!bone) {
        return false;
    }

    if (!Any(bone->RagFlags & ragBoneFlags_t::RAG_EFFECTOR)) { // this function is only for effectors
        return false;
    }

    bone->epVelocity[2] = 0;
    VectorAdd(bone->epVelocity, velocity, bone->epVelocity);
    bone->physicsSettled = false;

    return true;
}

bool G2API_RagForceSolve(CGhoul2Info_v& ghoul2, bool force)
{
    if (!ghoul2.InRange(0)) { // no model
        return false;
    }
    CGhoul2Info* ghlInfo = &ghoul2[0];

    if (!Any(ghlInfo->mFlags & ghoul2Flags_t::GHOUL2_RAG_STARTED)) { // can't do this if not in ragdoll
        return false;
    }

    if (force) {
        ghlInfo->mFlags |= ghoul2Flags_t::GHOUL2_RAG_FORCESOLVE;
    }
    else {
        ghlInfo->mFlags &= ~ghoul2Flags_t::GHOUL2_RAG_FORCESOLVE;
    }

    return true;
}

bool G2API_SetBoneIKState(CGhoul2Info_v& ghoul2, int time, const char* boneName, sharedEIKMoveState ikState, sharedSetBoneIKStateParams_t* params)
{
    if (!ghoul2.InRange(0)) { // the inverse kinematics of the instance's first model: none
        return false;
    }
    return G2_SetBoneIKState(ghoul2, time, boneName, ikState, params);
}

bool G2API_IKMove(CGhoul2Info_v& ghoul2, int time, sharedIKMoveParams_t* params)
{
    if (!ghoul2.InRange(0)) { // the inverse kinematics of the instance's first model: none
        return false;
    }
    return G2_IKMove(ghoul2, time, params);
}

//=====================================================================================================================
// the bolts

int G2API_AddBolt(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (boneName && G2_SetupModelPointers(ghlInfo)) {
        return G2_Add_Bolt(ghlInfo, ghlInfo->mBltlist, ghlInfo->mSlist, boneName);
    }
    return -1;
}

// whether a bolt of a model's list is in use (on a bone or a surface)
static bool G2_BoltInUse(const CGhoul2Info& ghlInfo, int boltIndex)
{
    return boltIndex >= 0 && boltIndex < (int)ghlInfo.mBltlist.size() &&
           (ghlInfo.mBltlist[boltIndex].boneNumber != -1 || ghlInfo.mBltlist[boltIndex].surfaceNumber != -1);
}

bool G2API_AttachG2Model(CGhoul2Info_v& ghoul2From, int modelFrom, CGhoul2Info_v& ghoul2To, int toBoltIndex, int toModel)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2From, modelFrom);
    CGhoul2Info* ghlInfoTo = G2_ModelOf(ghoul2To, toModel);

    // make sure we have a model to attach, a model to attach to, and a bolt on that model (one of its bolts)
    if (G2_SetupModelPointers(ghlInfo) && G2_SetupModelPointers(ghlInfoTo) && G2_BoltInUse(*ghlInfoTo, toBoltIndex)) {
        // encode the bolt address into the model bolt link
        toModel &= MODEL_AND;
        toBoltIndex &= BOLT_AND;
        ghlInfo->mModelBoltLink = (toModel << MODEL_SHIFT) | (toBoltIndex << BOLT_SHIFT);
        return true;
    }
    return false;
}

void G2API_SetBoltInfo(CGhoul2Info_v& ghoul2, int modelIndex, int boltInfo)
{
    if (ghoul2.InRange(modelIndex)) {
        ghoul2[modelIndex].mModelBoltLink = boltInfo;
    }
}

bool G2API_AttachEnt(int* boltInfo, CGhoul2Info_v& ghoul2, int modelIndex, int toBoltIndex, int entNum, int toModelNum)
{
    CGhoul2Info* ghlInfoTo = G2_ModelOf(ghoul2, modelIndex);

    if (boltInfo && G2_SetupModelPointers(ghlInfoTo)) {
        // make sure we have a model to attach, a model to attach to, and a bolt on that model (one of its bolts)
        if (G2_BoltInUse(*ghlInfoTo, toBoltIndex)) {
            // encode the bolt address into the model bolt link
            toModelNum &= MODEL_AND;
            toBoltIndex &= BOLT_AND;
            entNum &= ENTITY_AND;
            *boltInfo = (toBoltIndex << BOLT_SHIFT) | (toModelNum << MODEL_SHIFT) | (entNum << ENTITY_SHIFT);
            return true;
        }
    }
    return false;
}

// the model's skeleton evaluated from one of its bolts (a vehicle's, a limb's), not its root: false for a bolt not of its
// list
bool G2API_SetNewOrigin(CGhoul2Info_v& ghoul2, const int modelIndex, const int boltIndex)
{
    CGhoul2Info* ghlInfo = G2_ModelOf(ghoul2, modelIndex);

    if (G2_SetupModelPointers(ghlInfo) && boltIndex >= 0 && boltIndex < (int)ghlInfo->mBltlist.size()) {
        ghlInfo->mNewOrigin = boltIndex;
        ghlInfo->mFlags |= ghoul2Flags_t::GHOUL2_NEWORIGIN;
        return true;
    }
    return false;
}

bool G2API_GetBoltMatrix(CGhoul2Info_v& ghoul2, const int modelIndex, const int boltIndex, mdxaBone_t* matrix, const vec3_t angles, const vec3_t position,
                         const int frameNum, qhandle_t*, const vec3_t scale, g2BoltAxes_t axes)
{
    const static mdxaBone_t identityMatrix = {{{0.0f, -1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    G2_GenerateWorldMatrix(angles, position);
    if (G2_SetupModelPointers(ghoul2)) {
        if (matrix && modelIndex >= 0 && modelIndex < ghoul2.size()) {
            CGhoul2Info* ghlInfo = &ghoul2[modelIndex];

            if (boltIndex >= 0 && boltIndex < (int)ghlInfo->mBltlist.size()) {
                mdxaBone_t bolt;

                if (G2_NeedsRecalcBolted(ghoul2, modelIndex, frameNum, G2_NeedsRecalc)) {
                    G2_ConstructGhoulSkeleton(ghoul2, frameNum, true, scale);
                }

                G2_GetBoltMatrixLow(*ghlInfo, boltIndex, scale, bolt);
                // scale the bolt position by the scale factor for this model since at this point its still in model space
                if (scale[0]) {
                    bolt.matrix[0][3] *= scale[0];
                }
                if (scale[1]) {
                    bolt.matrix[1][3] *= scale[1];
                }
                if (scale[2]) {
                    bolt.matrix[2][3] *= scale[2];
                }
                VectorNormalize((float*)&bolt.matrix[0]);
                VectorNormalize((float*)&bolt.matrix[1]);
                VectorNormalize((float*)&bolt.matrix[2]);

                Multiply_3x4Matrix(matrix, &worldMatrix, &bolt);

                if (axes == g2BoltAxes_t::TURNED_90_Z) {
                    for (int row = 0; row < 3; row++) {
                        const float x = matrix->matrix[row][0];
                        matrix->matrix[row][0] = -matrix->matrix[row][1];
                        matrix->matrix[row][1] = x;
                    }
                }
                return true;
            }
        }
    }
    Multiply_3x4Matrix(matrix, &worldMatrix, &identityMatrix);
    return false;
}

// given a boltmatrix, return in vec a normalised vector for the axis requested in flags
void G2API_GiveMeVectorFromMatrix(mdxaBone_t& boltMatrix, orientations_t flags, vec3_t& vec)
{
    switch (flags) {
    case orientations_t::ORIGIN:
        vec[0] = boltMatrix.matrix[0][3];
        vec[1] = boltMatrix.matrix[1][3];
        vec[2] = boltMatrix.matrix[2][3];
        break;
    case orientations_t::POSITIVE_Y:
        vec[0] = boltMatrix.matrix[0][1];
        vec[1] = boltMatrix.matrix[1][1];
        vec[2] = boltMatrix.matrix[2][1];
        break;
    case orientations_t::POSITIVE_X:
        vec[0] = boltMatrix.matrix[0][0];
        vec[1] = boltMatrix.matrix[1][0];
        vec[2] = boltMatrix.matrix[2][0];
        break;
    case orientations_t::POSITIVE_Z:
        vec[0] = boltMatrix.matrix[0][2];
        vec[1] = boltMatrix.matrix[1][2];
        vec[2] = boltMatrix.matrix[2][2];
        break;
    case orientations_t::NEGATIVE_Y:
        vec[0] = -boltMatrix.matrix[0][1];
        vec[1] = -boltMatrix.matrix[1][1];
        vec[2] = -boltMatrix.matrix[2][1];
        break;
    case orientations_t::NEGATIVE_X:
        vec[0] = -boltMatrix.matrix[0][0];
        vec[1] = -boltMatrix.matrix[1][0];
        vec[2] = -boltMatrix.matrix[2][0];
        break;
    case orientations_t::NEGATIVE_Z:
        vec[0] = -boltMatrix.matrix[0][2];
        vec[1] = -boltMatrix.matrix[1][2];
        vec[2] = -boltMatrix.matrix[2][2];
        break;
    }
}

//=====================================================================================================================
// the traces and the gore marks

// the records written after those the trace holds, ordered by their distances (the trace's stable order)
void G2API_CollisionDetect(CollisionRecord_t* collRecMap, CGhoul2Info_v& ghoul2, const vec3_t angles, const vec3_t position, int frameNumber, int entNum,
                           vec3_t rayStart, vec3_t rayEnd, vec3_t scale, EG2_Collision eG2TraceType, float fRadius)
{
    if (G2_SetupModelPointers(ghoul2) && collRecMap) {
        vec3_t transRayStart, transRayEnd;

        // make sure we have transformed the whole skeletons for each model
        G2_ConstructGhoulSkeleton(ghoul2, frameNumber, true, scale);

        // pre generate the world matrix - used to transform the incoming ray
        G2_GenerateWorldMatrix(angles, position);

        // now having done that, time to build the model at the traces' level of detail: kept for its pose, which the next
        // test of this entity may share
        G2_TransformModelForTrace(ghoul2, frameNumber, scale);

        // model is built. Lets check to see if any triangles are actually hit.
        // first up, translate the ray to model space
        TransformAndTranslatePoint(rayStart, transRayStart, &worldMatrixInv);
        TransformAndTranslatePoint(rayEnd, transRayEnd, &worldMatrixInv);

        // now walk each model and check the ray against each poly - sigh, this is SO expensive. I wish there was a better way to do this.
        G2_TraceModels(ghoul2, transRayStart, transRayEnd, collRecMap, entNum, eG2TraceType, G2_TRACE_LOD, fRadius, 0, 0, 0, 0, nullptr, false);
    }
}

// way of seeing how many marks are on a model currently -rww
int G2API_GetNumGoreMarks(CGhoul2Info_v& ghoul2, int modelIndex)
{
    if (!ghoul2.InRange(modelIndex)) {
        return 0;
    }
    CGhoul2Info* g2 = &ghoul2[modelIndex];

    if (g2->mGoreSetTag) {
        CGoreSet* goreSet = FindGoreSet(g2->mGoreSetTag);

        if (goreSet) {
            return goreSet->mGoreRecords.size();
        }
    }

    return 0;
}

void G2API_ClearSkinGore(CGhoul2Info_v& ghoul2)
{
    for (int i = 0; i < ghoul2.size(); i++) {
        if (ghoul2[i].mGoreSetTag) {
            DeleteGoreSet(ghoul2[i].mGoreSetTag);
            ghoul2[i].mGoreSetTag = 0;
        }
    }
}

void G2API_AddSkinGore(CGhoul2Info_v& ghoul2, SSkinGoreData& gore)
{
    if (VectorLength(gore.rayDirection) < .1f) {
        assert(0); // can't add gore without a shot direction
        return;
    }
    // the levels of detail of the instance's first model: none for an empty instance or a free first index
    if (!ghoul2.InRange(0) || !ghoul2[0].currentModel) {
        return;
    }

    // make sure we have transformed the whole skeletons for each model
    G2_ConstructGhoulSkeleton(ghoul2, gore.currentTime, true, gore.scale);

    // pre generate the world matrix - used to transform the incoming ray
    G2_GenerateWorldMatrix(gore.angles, gore.position);

    // first up, translate the ray to model space
    vec3_t transRayDirection, transHitLocation;
    TransformAndTranslatePoint(gore.hitLocation, transHitLocation, &worldMatrixInv);
    TransformPoint(gore.rayDirection, transRayDirection, &worldMatrixInv);
    if (!gore.useTheta) {
        vec3_t t;
        VectorCopy(gore.uaxis, t);
        TransformPoint(t, gore.uaxis, &worldMatrixInv);
    }

    ResetGoreTag();
    const int lodbias = Com_Clamp(0, 2, G2_DecideTraceLod(ghoul2[0], r_lodbias->integer));
    const int maxLod = Com_Clamp(0, ghoul2[0].currentModel->numLods, 3); // limit to the number of lods the main model has
    for (int lod = lodbias; lod < maxLod; lod++) {
        // now having done that, time to build the model
        ri.GetG2VertSpaceServer()->ResetHeap();

        G2_TransformModel(ghoul2, gore.currentTime, gore.scale, ri.GetG2VertSpaceServer(), lod, true, &gore);

        // now walk each model and compute new texture coordinates (the trace's radius not read for a mark)
        G2_TraceModels(ghoul2, transHitLocation, transRayDirection, nullptr, gore.entNum, EG2_Collision::G2_NOCOLLIDE, lod, 0.0f, gore.SSize, gore.TSize,
                       gore.theta, gore.shader, &gore, true);
    }
}
