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

// G2_surfaces.cpp -- a model's surfaces and their overrides, so that entities can determine what surfaces of a model are
// drawn: the same in the three games' renderers, each compiling it against its own headers (ghoul2/G2_skeleton.h, its
// renderer's tr_local.h)
#include <ghoul2/G2_skeleton.h>

#include "tr_local.h"

#include <cstring>
#include <vector>

// find a particular surface in the surface override list
const surfaceInfo_t* G2_FindOverrideSurface(int surfaceNum, const surfaceInfo_v& surfaceList)
{
    // look through entire list
    for (size_t i = 0; i < surfaceList.size(); i++) {
        if (surfaceList[i].surface == surfaceNum) {
            return &surfaceList[i];
        }
    }
    // didn't find it.
    return nullptr;
}

// given a surface name, lets see if it's legal in the model
int G2_IsSurfaceLegal(const model_s* mod_m, const char* surfaceName, g2SurfaceFlags_t* flags)
{
    assert(mod_m);
    assert(mod_m->mdxm);
    const mdxmSurfHierarchy_t* surf = (mdxmSurfHierarchy_t*)((byte*)mod_m->mdxm + mod_m->mdxm->ofsSurfHierarchy);

    for (int i = 0; i < mod_m->mdxm->numSurfaces; i++) {
        if (!Q_stricmp(surfaceName, surf->name)) {
            *flags = G2_SurfaceFlags(surf);
            return i;
        }
        // find the next surface
        surf = (mdxmSurfHierarchy_t*)((byte*)surf + G2_SurfaceInfoBytes(surf));
    }
    return -1;
}

/************************************************************************************************
 * G2_FindSurface
 *    find a surface in a ghoul2 surface override list based on it's name
 *
 * Input
 *    filename of model, surface list of model instance, name of surface, int to be filled in
 * with the index of this surface (defaults to nullptr)
 *
 * Output
 *    pointer to surface if successful, false otherwise
 *
 ************************************************************************************************/
const mdxmSurface_t* G2_FindSurface(CGhoul2Info* ghlInfo, surfaceInfo_v& slist, const char* surfaceName, int* surfIndex /*nullptr*/)
{
    // find the model we want
    assert(ghlInfo->currentModel && ghlInfo->currentModel->mdxm);

    const mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)ghlInfo->currentModel->mdxm + sizeof(mdxmHeader_t));

    // first find if we already have this surface in the list
    for (int i = slist.size() - 1; i >= 0; i--) {
        if (slist[i].surface != -1) {
            const mdxmSurface_t* surf = (mdxmSurface_t*)G2_FindSurface(ghlInfo->currentModel, slist[i].surface, 0);
            // back track and get the surfinfo struct for this surface
            const mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surf->thisSurfaceIndex]);

            // are these the droids we're looking for?
            if (!Q_stricmp(surfInfo->name, surfaceName)) {
                // yup
                if (surfIndex) {
                    *surfIndex = i;
                }
                return surf;
            }
        }
    }
    // didn't find it
    if (surfIndex) {
        *surfIndex = -1;
    }
    return nullptr;
}

// set a named surface offFlags - if it doesn't find a surface with this name in the list then it will add one.
bool G2_SetSurfaceOnOff(CGhoul2Info* ghlInfo, const char* surfaceName, const g2SurfaceFlags_t offFlags)
{
    int surfIndex = -1;
    surfaceInfo_t temp_slist_entry;

    // first find if we already have this surface in the list
    const mdxmSurface_t* surf = G2_FindSurface(ghlInfo, ghlInfo->mSlist, surfaceName, &surfIndex);
    if (surf) {
        // set descendants value

        // slist[surfIndex].offFlags = offFlags;
        // seems to me that we shouldn't overwrite the other flags.
        // the only bit we really care about in the incoming flags is the off bit
        ghlInfo->mSlist[surfIndex].offFlags &= ~(g2SurfaceFlags_t::G2SURFACEFLAG_OFF | g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS);
        ghlInfo->mSlist[surfIndex].offFlags |= offFlags & (g2SurfaceFlags_t::G2SURFACEFLAG_OFF | g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS);
        return true;
    }
    else {
        // ok, not in the list already - in that case, lets verify this surface exists in the model mesh
        g2SurfaceFlags_t flags;
        int surfaceNum = G2_IsSurfaceLegal(ghlInfo->currentModel, surfaceName, &flags);
        if (surfaceNum != -1) {
            g2SurfaceFlags_t newflags = flags;
            // the only bit we really care about in the incoming flags is the off bit
            newflags &= ~(g2SurfaceFlags_t::G2SURFACEFLAG_OFF | g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS);
            newflags |= offFlags & (g2SurfaceFlags_t::G2SURFACEFLAG_OFF | g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS);

            if (newflags != flags) { // insert here then because it changed, no need to add an override otherwise
                temp_slist_entry.offFlags = newflags;
                temp_slist_entry.surface = surfaceNum;

                ghlInfo->mSlist.push_back(temp_slist_entry);
            }
            return true;
        }
    }
    return false;
}

// the surfaces a skin turns off (its "*off" shader) turned off by an override, the others as the model's file has them
void G2_SetSurfaceOnOffFromSkin(CGhoul2Info* ghlInfo, qhandle_t renderSkin)
{
    const skin_t* skin = R_GetSkinByHandle(renderSkin);
    if (!skin) {
        return;
    }
    ghlInfo->mSlist.clear(); // remove any overrides we had before.
    ghlInfo->mMeshFrameNum = 0;
    for (int j = 0; j < skin->numSurfaces; j++) {
        g2SurfaceFlags_t flags;
        // a surface the model has, on in its file: the names have both been lowercased
        const int surfaceNum = G2_IsSurfaceLegal(ghlInfo->currentModel, skin->surfaces[j]->name, &flags);
        if (surfaceNum != -1 && !Any(flags & g2SurfaceFlags_t::G2SURFACEFLAG_OFF) &&
            !strcmp(static_cast<const shader_t*>(skin->surfaces[j]->shader)->name, "*off")) {
            G2_SetSurfaceOnOff(ghlInfo, skin->surfaces[j]->name, g2SurfaceFlags_t::G2SURFACEFLAG_OFF);
        }
    }
}

// every surface of the subtree of surfaceNum marked in activeSurfaces, whether it is drawn or not: an override that turns
// one off, or one of its bolts, still belongs to the model once the root is set there
static void G2_FindRecursiveSurface(const model_t* currentModel, int surfaceNum, int* activeSurfaces)
{
    const mdxmSurface_t* surface = (mdxmSurface_t*)G2_FindSurface(currentModel, surfaceNum, 0);
    const mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)currentModel->mdxm + sizeof(mdxmHeader_t));
    const mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surface->thisSurfaceIndex]);

    activeSurfaces[surfaceNum] = 1;

    // now recursively call for the children
    for (int i = 0; i < surfInfo->numChildren; i++) {
        G2_FindRecursiveSurface(currentModel, surfInfo->childIndexes[i], activeSurfaces);
    }
}

// every bone a surface of the subtree of surfaceNum refers to marked in boneUsedList, with the bones always transformed
// under it and its parents, whether the surface is drawn or not
static void G2_ConstructUsedBoneList(const model_t* currentModel, const mdxaHeader_t* aHeader, int surfaceNum, int* boneUsedList)
{
    // back track and get the surfinfo struct for this surface
    const mdxmSurface_t* surface = (mdxmSurface_t*)G2_FindSurface(currentModel, surfaceNum, 0);
    const mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)currentModel->mdxm + sizeof(mdxmHeader_t));
    const mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surface->thisSurfaceIndex]);
    const mdxaSkelOffsets_t* offsets = (mdxaSkelOffsets_t*)((byte*)aHeader + sizeof(mdxaHeader_t));
    const mdxaSkel_t *skel, *childSkel;

    const int* bonesReferenced = (int*)((byte*)surface + surface->ofsBoneReferences);
    // now whip through the bones this surface uses
    for (int i = 0; i < surface->numBoneReferences; i++) {
        int iBoneIndex = bonesReferenced[i];
        boneUsedList[iBoneIndex] = 1;

        // now go and check all the descendant bones attached to this bone and see if any have the always flag on them. If so, activate them
        skel = (mdxaSkel_t*)((byte*)aHeader + sizeof(mdxaHeader_t) + offsets->offsets[iBoneIndex]);

        // for every child bone...
        for (int j = 0; j < skel->numChildren; j++) {
            // get the skel data struct for each child bone of the referenced bone
            childSkel = (mdxaSkel_t*)((byte*)aHeader + sizeof(mdxaHeader_t) + offsets->offsets[skel->children[j]]);

            // does it have the always on flag on?
            if (childSkel->flags & G2BONEFLAG_ALWAYSXFORM) {
                // yes, make sure it's in the list of bones to be transformed.
                boneUsedList[skel->children[j]] = 1;
            }
        }

        // now we need to ensure that the parents of this bone are actually active...
        //
        int iParentBone = skel->parent;
        while (iParentBone != -1) {
            if (boneUsedList[iParentBone]) { // no need to go higher
                break;
            }
            boneUsedList[iParentBone] = 1;
            skel = (mdxaSkel_t*)((byte*)aHeader + sizeof(mdxaHeader_t) + offsets->offsets[iParentBone]);
            iParentBone = skel->parent;
        }
    }

    // now recursively call for the children
    for (int i = 0; i < surfInfo->numChildren; i++) {
        G2_ConstructUsedBoneList(currentModel, aHeader, surfInfo->childIndexes[i], boneUsedList);
    }
}

// remove a surface override; the free ones at the list's end are removed
static bool G2_RemoveSurface(surfaceInfo_v& slist, const int index)
{
    if (index < 0 || index >= (int)slist.size()) {
        return false;
    }
    // set us to be the 'not active' state
    slist[index].surface = -1;

    unsigned int newSize = slist.size();
    // now look through the list from the back and see if there is a block of -1's we can resize off the end of the list
    for (int i = slist.size() - 1; i > -1; i--) {
        if (slist[i].surface == -1) {
            newSize = i;
        }
        // once we hit one that isn't a -1, we are done.
        else {
            break;
        }
    }
    // do we need to resize?
    if (newSize != slist.size()) {
        // yes, so lets do it
        slist.resize(newSize);
    }

    return true;
}

// walk the surface list, removing the overrides of the surfaces that aren't active anymore
static void G2_RemoveRedundantSurfaces(surfaceInfo_v& slist, int* activeSurfaces)
{
    for (size_t i = 0; i < slist.size(); i++) {
        if (slist[i].surface != -1 && !activeSurfaces[slist[i].surface]) {
            G2_RemoveSurface(slist, i);
        }
    }
}

// walk the bone list, removing the overrides of the bones that aren't active anymore
static void G2_RemoveRedundantBoneOverrides(boneInfo_v& blist, int* activeBones)
{
    for (size_t i = 0; i < blist.size(); i++) {
        if (blist[i].boneNumber != -1) {
            if (!activeBones[blist[i].boneNumber]) {
                blist[i].flags = boneFlags_t::BONE_NONE;
                G2_Remove_Bone_Index(blist, i);
            }
        }
    }
}

// the model's root at a surface (a limb cut off): the overrides of the surfaces and bones no longer under it removed,
// the bolts on them, and the instance's models bolted to those bolts
bool G2_SetRootSurface(CGhoul2Info_v& ghoul2, const int modelIndex, const char* surfaceName)
{
    if (!ghoul2.InRange(modelIndex)) {
        return false;
    }
    CGhoul2Info& ghlInfo = ghoul2[modelIndex];
    const model_t* mod_m = ghlInfo.currentModel;

    // did we find a ghoul 2 model or not? (none at a free index of the instance)
    if (!mod_m || !mod_m->mdxm || !ghlInfo.aHeader) {
        return false;
    }

    g2SurfaceFlags_t flags;
    const int surf = G2_IsSurfaceLegal(mod_m, surfaceName, &flags);
    if (surf == -1) {
        return false;
    }

    // first see if this ghoul2 model already has this as a root surface
    if (ghlInfo.mSurfaceRoot == surf) {
        return true;
    }

    // set the root surface
    ghlInfo.mSurfaceRoot = surf;

    // the surfaces under the root, and the bones they refer to
    std::vector<int> activeSurfaces(static_cast<size_t>(mod_m->mdxm->numSurfaces));
    std::vector<int> activeBones(static_cast<size_t>(ghlInfo.aHeader->numBones));
    G2_FindRecursiveSurface(mod_m, surf, activeSurfaces.data());
    G2_ConstructUsedBoneList(mod_m, ghlInfo.aHeader, surf, activeBones.data());

    // now remove all override surfaces that refer to surfaces that arent on this list
    G2_RemoveRedundantSurfaces(ghlInfo.mSlist, activeSurfaces.data());

    // now remove all bones that are pointing at bones that aren't active
    G2_RemoveRedundantBoneOverrides(ghlInfo.mBlist, activeBones.data());

    // then remove all bolts that point at surfaces or bones that *arent* active.
    G2_RemoveRedundantBolts(ghlInfo.mBltlist, activeSurfaces.data(), activeBones.data());

    // then remove all models on this ghoul2 instance that use those bolts that are being removed.
    for (int i = 0; i < ghoul2.size(); i++) {
        // are we even bolted to anything?
        if (const std::optional<G2BoltLink> link = G2_BoltLinkOf(ghoul2[i].mModelBoltLink, i, ghoul2.size())) {
            const int boltMod = link->model;
            const int boltNum = link->bolt;
            // if either the bolt list is too small, or the bolt we are pointing at references nothing, remove this model
            if (((int)ghoul2[boltMod].mBltlist.size() <= boltNum) ||
                ((ghoul2[boltMod].mBltlist[boltNum].boneNumber == -1) && (ghoul2[boltMod].mBltlist[boltNum].surfaceNumber == -1))) {
                G2_RemoveInstanceModel(ghoul2, i);
            }
        }
    }
    return true;
}

int G2_GetSurfaceIndex(CGhoul2Info* ghlInfo, const char* surfaceName)
{
    g2SurfaceFlags_t flags;
    assert(ghlInfo->currentModel);
    return G2_IsSurfaceLegal(ghlInfo->currentModel, surfaceName, &flags);
}

std::optional<g2SurfaceFlags_t> G2_IsSurfaceRendered(CGhoul2Info* ghlInfo, const char* surfaceName, surfaceInfo_v& slist)
{
    g2SurfaceFlags_t flags = g2SurfaceFlags_t::G2SURFACEFLAG_NONE;
    int surfIndex = 0;
    assert(ghlInfo->currentModel);
    assert(ghlInfo->currentModel->mdxm);
    if (!ghlInfo->currentModel->mdxm) {
        return std::nullopt;
    }

    // now travel up the skeleton to see if any of it's ancestors have a 'no descendants' turned on

    // find the original surface in the surface list
    int surfNum = G2_IsSurfaceLegal(ghlInfo->currentModel, surfaceName, &flags);
    if (surfNum != -1) { // must be legal
        const mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)ghlInfo->currentModel->mdxm + sizeof(mdxmHeader_t));
        const mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surfNum]);
        surfNum = surfInfo->parentIndex;
        // walk the surface hierarchy up until we hit the root
        while (surfNum != -1) {
            const mdxmSurface_t* parentSurf;
            g2SurfaceFlags_t parentFlags = g2SurfaceFlags_t::G2SURFACEFLAG_NONE;
            const mdxmSurfHierarchy_t* parentSurfInfo;

            parentSurfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surfNum]);

            // find the original surface in the surface list
            // G2 was bug, above comment was accurate, but we don't want the original flags, we want the parent flags
            G2_IsSurfaceLegal(ghlInfo->currentModel, parentSurfInfo->name, &parentFlags);

            // now see if we already have overriden this surface in the slist
            parentSurf = G2_FindSurface(ghlInfo, slist, parentSurfInfo->name, &surfIndex);
            if (parentSurf) {
                // set descendants value
                parentFlags = slist[surfIndex].offFlags;
            }
            // now we have the parent flags, lets see if any have the 'no descendants' flag set
            if (Any(parentFlags & g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS)) {
                flags |= g2SurfaceFlags_t::G2SURFACEFLAG_OFF;
                break;
            }
            // set up scan of next parent
            surfNum = parentSurfInfo->parentIndex;
        }
    }
    else {
        return std::nullopt;
    }
    if (!Any(flags)) { // it's not being overridden by a parent
        // now see if we already have overriden this surface in the slist
        const mdxmSurface_t* surf = G2_FindSurface(ghlInfo, slist, surfaceName, &surfIndex);
        if (surf) {
            // set descendants value
            flags = slist[surfIndex].offFlags;
        }
        // ok, at this point in flags we have what this surface is set to, and the index of the surface itself
    }
    return flags;
}
