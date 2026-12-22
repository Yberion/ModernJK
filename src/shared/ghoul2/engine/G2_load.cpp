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

// G2_load.cpp -- a Ghoul2 mesh or animation loaded into a renderer's model, its file checked already (G2_file.cpp), the
// same in the three games' renderers (tr_model.h): the mesh's animation registered with it, a humanoid of the other
// game's skeleton renamed into this game's (G2_GAME_HUMANOID_BONES, each tree's Ghoul2 header), the shaders of its
// surfaces looked up by the client's registration

#include <ghoul2/G2_skeleton.h>
#include <tr_local.h>

#include "G2_file.h"
#include "G2_trace.h"

#include <cstring>
#include <string_view>
#include <utility>

#define LL(x) x = LittleLong(x)

/*
=================
R_LoadMDXM - load a Ghoul 2 Mesh file
=================
*/
bool R_LoadMDXM(model_t* mod, void* buffer, const char* mod_name, bool& bAlreadyCached, modelRegistration_t registration)
{
    int i, l, j;
    mdxmHeader_t *pinmodel, *mdxm;
    mdxmLOD_t* lod;
    mdxmSurface_t* surf;
    int version;
    int size;
    mdxmSurfHierarchy_t* surfInfo;

    pinmodel = (mdxmHeader_t*)buffer;
    //
    // read some fields from the binary, but only LittleLong() them when we know this wasn't an already-cached model...
    //
    version = (pinmodel->version);
    size = (pinmodel->ofsEnd);

    if (!bAlreadyCached) {
        LL(version);
        LL(size);
    }

    if (version != MDXM_VERSION) {
        Q_PrintlnWarning("R_LoadMDXM: {} has wrong version ({} should be {})", mod_name, version, MDXM_VERSION);
        return false;
    }

    mod->type = modtype_t::MOD_MDXM;
    mod->dataSize += size;

    bool bAlreadyFound = false;
    mdxm = mod->mdxm = (mdxmHeader_t*)RE_RegisterModels_Malloc(size, buffer, mod_name, &bAlreadyFound, memory::Tag::MODEL_GLM, registration);

    assert(bAlreadyCached == bAlreadyFound);

    if (!bAlreadyFound) {
        // horrible new hackery, if !bAlreadyFound then the cache has just taken the file's block, so we need to set the
        //	bool reference passed into this function to true, to tell the caller NOT to do an FS_Freefile since
        //	we've hijacked that memory block...
        //
        // Aaaargh. Kill me now...
        //
        bAlreadyCached = true;
        assert(mdxm == buffer);
        //		memcpy( mdxm, buffer, size );	// and don't do this now, since it's the same thing

        LL(mdxm->ident);
        LL(mdxm->version);
        LL(mdxm->numBones);
        LL(mdxm->numLODs);
        LL(mdxm->ofsLODs);
        LL(mdxm->numSurfaces);
        LL(mdxm->ofsSurfHierarchy);
        LL(mdxm->ofsEnd);
    }

    // first up, go load in the animation file we need that has the skeletal animation info for this model
    mdxm->animIndex = R_RegisterModel(Q_Format("{}.gla", mdxm->animName).c_str(), registration);
    G2_RegisterLevelAnimations(mdxm->animName);

    // a humanoid of the other game's skeleton (Jedi Outcast's 72 bones in Jedi Academy and the multiplayer, Jedi
    // Academy's 53 in Jedi Outcast), its bones renamed into this game's
    constexpr bool jediOutcastSkeleton = G2_GAME_HUMANOID_BONES == 72;
    const bool otherGameHumanoid = mdxm->numBones == (jediOutcastSkeleton ? 53 : 72) && strstr(mdxm->animName, "_humanoid");

    // a mesh refused at its first registration leaves the cache: kept, it would be taken as it is when asked again
    // (once its animation loads), without its processing below (its surfaces' names, shaders and trees)
    const auto refused = [&] {
        if (!bAlreadyFound) {
            mod->mdxm = nullptr;
            RE_RegisterModels_Forget(mod_name);
        }
        return false;
    };
    if (!mdxm->animIndex) {
        Q_PrintlnWarning("R_LoadMDXM: missing animation file {} for mesh {}", mdxm->animName, mdxm->name);
        return refused();
    }

    // the bones its surfaces name, its animation's (a humanoid of the other game's skeleton renamed into this game's),
    // checked at each registration: the animation may come from another pk3 than the mesh the cache keeps
    const int bonesNamed = !otherGameHumanoid ? mdxm->numBones : jediOutcastSkeleton ? G2_NEW_HUMANOID_BONES_NAMED : G2_OLD_HUMANOID_BONES_NAMED;
    if (!G2_CheckMeshBones("R_LoadMDXM", mod_name, bonesNamed, R_GetModelByHandle(mdxm->animIndex)->mdxa->numBones, mdxm->animName)) {
        return refused();
    }
    if (otherGameHumanoid) { // let us mix JK2/JKA models and animations
        Q_PrintlnWarning("R_LoadMDXM: converting {} from the other game's humanoid skeleton", mod_name);
    }

    mod->numLods = mdxm->numLODs - 1; // copy this up to the model for ease of use - it wil get inced after this.

    if (bAlreadyFound) {
        return true; // All done. Stop, go no further, do not LittleLong(), do not pass Go...
    }

    surfInfo = (mdxmSurfHierarchy_t*)((byte*)mdxm + mdxm->ofsSurfHierarchy);
    for (i = 0; i < mdxm->numSurfaces; i++) {
        LL(surfInfo->flags);
        LL(surfInfo->numChildren);
        LL(surfInfo->parentIndex);

        // the names lowercased and their "_off" removed: every mesh in Jedi Academy's skeleton's games, in Jedi Outcast
        // those renamed from Jedi Academy's only
        if (!jediOutcastSkeleton || otherGameHumanoid) {
            Q_strlwr(surfInfo->name); // just in case
            if (std::string_view(surfInfo->name).ends_with("_off")) {
                surfInfo->name[strlen(surfInfo->name) - 4] = 0; // remove "_off" from name
            }
        }

        if (surfInfo->shader[0] == '[') {
            surfInfo->shader[0] = 0; // kill the stupid [nomaterial] since carcass doesn't
        }

        // do all the children indexs
        for (j = 0; j < surfInfo->numChildren; j++) {
            LL(surfInfo->childIndexes[j]);
        }

        // the shader of the surface, the client's (the default one, index 0, for a shader missing); none on the server
        surfInfo->shaderIndex = 0;
        if (registration == modelRegistration_t::CLIENT) {
            const shader_t* sh = R_FindShader(surfInfo->shader, lightmapsNone, stylesDefault, true);
            if (!sh->defaultShader) {
                surfInfo->shaderIndex = sh->index;
            }
        }
        // looked up again when the cache gives the file to the client's registration at a later level (a mesh the
        // listen server's game registered first then gets its shaders)
        RE_RegisterModels_StoreShaderRequest(mod_name, &surfInfo->shader[0], &surfInfo->shaderIndex);

        // find the next surface
        surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfInfo + G2_SurfaceInfoBytes(surfInfo));
    }

    // swap all the LOD's	(we need to do the middle part of this even for intel, because of shader reg and err-check)
    lod = (mdxmLOD_t*)((byte*)mdxm + mdxm->ofsLODs);
    for (l = 0; l < mdxm->numLODs; l++) {
        LL(lod->ofsEnd);
        // swap all the surfaces
        surf = (mdxmSurface_t*)((byte*)lod + sizeof(mdxmLOD_t) + (mdxm->numSurfaces * sizeof(mdxmLODSurfOffset_t)));
        for (i = 0; i < mdxm->numSurfaces; i++) {
            LL(surf->thisSurfaceIndex);
            LL(surf->ofsHeader);
            LL(surf->numVerts);
            LL(surf->ofsVerts);
            LL(surf->numTriangles);
            LL(surf->ofsTriangles);
            LL(surf->numBoneReferences);
            LL(surf->ofsBoneReferences);
            LL(surf->ofsEnd);

            // change to surface identifier
            surf->ident = std::to_underlying(surfaceType_t::SF_MDX);

            // a humanoid of the other game's skeleton: its bones' references renamed into this game's
            if (otherGameHumanoid) {
                const int otherBones = jediOutcastSkeleton ? 53 : 72;
                int* boneRef = (int*)((byte*)surf + surf->ofsBoneReferences);
                for (j = 0; j < surf->numBoneReferences; j++) {
                    assert(boneRef[j] >= 0 && boneRef[j] < otherBones);
                    if (boneRef[j] >= 0 && boneRef[j] < otherBones) {
                        boneRef[j] = jediOutcastSkeleton ? NewToOldRemapTable[boneRef[j]] : OldToNewRemapTable[boneRef[j]];
                    }
                    else {
                        boneRef[j] = 0;
                    }
                }
            }
            // find the next surface
            surf = (mdxmSurface_t*)((byte*)surf + surf->ofsEnd);
        }
        // find the next LOD
        lod = (mdxmLOD_t*)((byte*)lod + lod->ofsEnd);
    }

    // the triangles' trees of the surfaces the traces test, on the rest pose
    G2_BuildTriangleTrees(mdxm);
    return true;
}

/*
=================
R_LoadMDXA - load a Ghoul 2 animation file
=================
*/
bool R_LoadMDXA(model_t* mod, void* buffer, const char* mod_name, bool& bAlreadyCached, modelRegistration_t registration)
{

    mdxaHeader_t *pinmodel, *mdxa;
    int version;
    int size;

    pinmodel = (mdxaHeader_t*)buffer;
    //
    // read some fields from the binary, but only LittleLong() them when we know this wasn't an already-cached model...
    //
    version = (pinmodel->version);
    size = (pinmodel->ofsEnd);

    if (!bAlreadyCached) {
        LL(version);
        LL(size);
    }

    if (version != MDXA_VERSION) {
        Q_PrintlnWarning("R_LoadMDXA: {} has wrong version ({} should be {})", mod_name, version, MDXA_VERSION);
        return false;
    }

    mod->type = modtype_t::MOD_MDXA;
    mod->dataSize += size;

    bool bAlreadyFound = false;
    mdxa = mod->mdxa = (mdxaHeader_t*)RE_RegisterModels_Malloc(size, buffer, mod_name, &bAlreadyFound, memory::Tag::MODEL_GLA, registration);

    assert(bAlreadyCached == bAlreadyFound);

    if (!bAlreadyFound) {
        // horrible new hackery, if !bAlreadyFound then the cache has just taken the file's block, so we need to set the
        //	bool reference passed into this function to true, to tell the caller NOT to do an FS_Freefile since
        //	we've hijacked that memory block...
        //
        // Aaaargh. Kill me now...
        //
        bAlreadyCached = true;
        assert(mdxa == buffer);
        //		memcpy( mdxa, buffer, size );	// and don't do this now, since it's the same thing

        LL(mdxa->ident);
        LL(mdxa->version);
        LL(mdxa->numFrames);
        LL(mdxa->ofsFrames);
        LL(mdxa->numBones);
        LL(mdxa->ofsCompBonePool);
        LL(mdxa->ofsSkel);
        LL(mdxa->ofsEnd);
    }

    if (mdxa->numFrames < 1) {
        Q_PrintlnWarning("R_LoadMDXA: {} has no frames", mod_name);
        return false;
    }

    return true;
}
