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

#include <server/exe_headers.h>

#include <client/client.h> //FIXME!! EVIL - just include the definitions needed
#include <client/vmachine.h>

#if !defined(TR_LOCAL_H)
#include "tr_local.h"
#include <shared/ghoul2/engine/G2_digest.h>
#endif

#include <rd-common/tr_common.h>

#if !defined(_QCOMMON_H_)
#include <qcommon/qcommon.h>
#endif
#if !defined(G2_H_INC)
#include <ghoul2/G2.h>
#endif
#include <ghoul2/G2_skeleton.h>

#include <ghoul2/ghoul2_gore.h>

// rww - RAGDOLL_BEGIN
#include <float.h>
// rww - RAGDOLL_END

qhandle_t goreShader = -1;

static inline float G2_GetVertBoneWeightNotSlow(const mdxmVertex_t* pVert, const int iWeightNum)
{
    float fBoneWeight;

    int iTemp = pVert->BoneWeightings[iWeightNum];

    iTemp |= (pVert->uiNmWeightsAndBoneIndexes >> (iG2_BONEWEIGHT_TOPBITS_SHIFT + (iWeightNum * 2))) & iG2_BONEWEIGHT_TOPBITS_AND;

    fBoneWeight = fG2_BONEWEIGHT_RECIPROCAL_MULT * iTemp;

    return fBoneWeight;
}

class CRenderSurface {
public:
    int surfaceNum;
    surfaceInfo_v& rootSList;
    const shader_t* cust_shader;
    int fogNum;
    bool personalModel;
    CBoneCache* boneCache;
    renderFxFlags_t renderfx;
    const skin_t* skin;
    const model_t* currentModel;
    int lod;
    boltInfo_v& boltList;
    shader_t* gore_shader;
    CGoreSet* gore_set;

    CRenderSurface(int initsurfaceNum, surfaceInfo_v& initrootSList, const shader_t* initcust_shader, int initfogNum, bool initpersonalModel,
                   CBoneCache* initboneCache, renderFxFlags_t initrenderfx, const skin_t* initskin, const model_t* initcurrentModel, int initlod,
                   boltInfo_v& initboltList, shader_t* initgore_shader, CGoreSet* initgore_set)
        : surfaceNum(initsurfaceNum), rootSList(initrootSList), cust_shader(initcust_shader), fogNum(initfogNum), personalModel(initpersonalModel),
          boneCache(initboneCache), renderfx(initrenderfx), skin(initskin), currentModel(initcurrentModel), lod(initlod), boltList(initboltList),
          gore_shader(initgore_shader), gore_set(initgore_set)
    {
    }
};

constexpr int MAX_RENDER_SURFACES = 2048;
static CRenderableSurface RSStorage[MAX_RENDER_SURFACES];
static unsigned int NextRS = 0;

CRenderableSurface* AllocRS()
{
    CRenderableSurface* ret = &RSStorage[NextRS];
    ret->Init();
    NextRS++;
    NextRS %= MAX_RENDER_SURFACES;
    return ret;
}

/*

All bones should be an identity orientation to display the mesh exactly
as it is specified.

For all other frames, the bones represent the transformation from the
orientation of the bone in the base frame to the orientation in this
frame.

*/

/*
=============
R_ACullModel
=============
*/
static cullResult_t R_GCullModel(trRefEntity_t* ent)
{

    // scale the radius if need be
    float largestScale = ent->e.modelScale[0];

    if (ent->e.modelScale[1] > largestScale) {
        largestScale = ent->e.modelScale[1];
    }
    if (ent->e.modelScale[2] > largestScale) {
        largestScale = ent->e.modelScale[2];
    }
    if (!largestScale) {
        largestScale = 1;
    }

    // cull bounding sphere
    switch (R_CullLocalPointAndRadius(vec3_origin, ent->e.radius * largestScale)) {
    case cullResult_t::CULL_OUT:
        tr.pc.c_sphere_cull_md3_out++;
        return cullResult_t::CULL_OUT;

    case cullResult_t::CULL_IN:
        tr.pc.c_sphere_cull_md3_in++;
        return cullResult_t::CULL_IN;

    case cullResult_t::CULL_CLIP:
        tr.pc.c_sphere_cull_md3_clip++;
        return cullResult_t::CULL_IN;
    }
    return cullResult_t::CULL_IN;
}

/*
=================
R_AComputeFogNum

=================
*/
static int R_GComputeFogNum(trRefEntity_t* ent)
{

    int i;
    fog_t* fog;

    if (Any(tr.refdef.rdflags & refdefFlags_t::RDF_NOWORLDMODEL)) {
        return 0;
    }

    if (tr.refdef.doLAGoggles) {
        return tr.world->numfogs;
    }

    int partialFog = 0;
    for (i = 1; i < tr.world->numfogs; i++) {
        fog = &tr.world->fogs[i];
        if (ent->e.origin[0] - ent->e.radius >= fog->bounds[0][0] && ent->e.origin[0] + ent->e.radius <= fog->bounds[1][0] &&
            ent->e.origin[1] - ent->e.radius >= fog->bounds[0][1] && ent->e.origin[1] + ent->e.radius <= fog->bounds[1][1] &&
            ent->e.origin[2] - ent->e.radius >= fog->bounds[0][2] && ent->e.origin[2] + ent->e.radius <= fog->bounds[1][2]) { // totally inside it
            return i;
            break;
        }
        if ((ent->e.origin[0] - ent->e.radius >= fog->bounds[0][0] && ent->e.origin[1] - ent->e.radius >= fog->bounds[0][1] &&
             ent->e.origin[2] - ent->e.radius >= fog->bounds[0][2] && ent->e.origin[0] - ent->e.radius <= fog->bounds[1][0] &&
             ent->e.origin[1] - ent->e.radius <= fog->bounds[1][1] && ent->e.origin[2] - ent->e.radius <= fog->bounds[1][2]) ||
            (ent->e.origin[0] + ent->e.radius >= fog->bounds[0][0] && ent->e.origin[1] + ent->e.radius >= fog->bounds[0][1] &&
             ent->e.origin[2] + ent->e.radius >= fog->bounds[0][2] && ent->e.origin[0] + ent->e.radius <= fog->bounds[1][0] &&
             ent->e.origin[1] + ent->e.radius <= fog->bounds[1][1] && ent->e.origin[2] + ent->e.radius <= fog->bounds[1][2])) { // partially inside it
            if (tr.refdef.fogIndex == i || R_FogParmsMatch(tr.refdef.fogIndex, i)) { // take new one only if it's the same one that the viewpoint is in
                return i;
                break;
            }
            else if (!partialFog) { // first partialFog
                partialFog = i;
            }
        }
    }
    // if nothing else, use the first partial fog you found
    return partialFog;
}

// work out lod for this entity.
static int G2_ComputeLOD(trRefEntity_t* ent, const model_t* currentModel, int lodBias)
{
    float flod, lodscale;
    float projectedRadius;
    int lod;

    if (currentModel->numLods < 2) { // model has only 1 LOD level, skip computations and bias
        return (0);
    }

    if (r_lodbias->integer > lodBias) {
        lodBias = r_lodbias->integer;
    }

    //**early out, it's going to be max lod
    if (lodBias >= currentModel->numLods) {
        return currentModel->numLods - 1;
    }

    // scale the radius if need be
    float largestScale = ent->e.modelScale[0];

    if (ent->e.modelScale[1] > largestScale) {
        largestScale = ent->e.modelScale[1];
    }
    if (ent->e.modelScale[2] > largestScale) {
        largestScale = ent->e.modelScale[2];
    }
    if (!largestScale) {
        largestScale = 1;
    }

    if ((projectedRadius = ProjectRadius(0.75 * largestScale * ent->e.radius, ent->e.origin)) !=
        0) // we reduce the radius to make the LOD match other model types which use the actual bound box size
    {
        lodscale = r_lodscale->value;
        if (lodscale > 20)
            lodscale = 20;
        flod = 1.0f - projectedRadius * lodscale;
    }
    else {
        // object intersects near view plane, e.g. view weapon
        flod = 0;
    }

    flod *= currentModel->numLods;
    lod = Q_ftol(flod);

    if (lod < 0) {
        lod = 0;
    }
    else if (lod >= currentModel->numLods) {
        lod = currentModel->numLods - 1;
    }

    lod += lodBias;

    if (lod >= currentModel->numLods)
        lod = currentModel->numLods - 1;
    if (lod < 0)
        lod = 0;

    return lod;
}

//======================================================================
//
// Surface Manipulation code

// set up each surface ready for rendering in the back end
void RenderSurfaces(CRenderSurface& RS)
{
    int i;
    const shader_t* shader = nullptr;
    g2SurfaceFlags_t offFlags = g2SurfaceFlags_t::G2SURFACEFLAG_NONE;
    bool drawGore = true;

    assert(RS.currentModel);
    assert(RS.currentModel->mdxm);
    // back track and get the surfinfo struct for this surface
    mdxmSurface_t* surface = (mdxmSurface_t*)G2_FindSurface(RS.currentModel, RS.surfaceNum, RS.lod);
    mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)RS.currentModel->mdxm + sizeof(mdxmHeader_t));
    mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surface->thisSurfaceIndex]);

    // see if we have an override surface in the surface list
    const surfaceInfo_t* surfOverride = G2_FindOverrideSurface(RS.surfaceNum, RS.rootSList);

    // really, we should use the default flags for this surface unless it's been overriden
    offFlags = G2_SurfaceFlags(surfInfo);

    // set the off flags if we have some
    if (surfOverride) {
        offFlags = surfOverride->offFlags;
    }

    // if this surface is not off, add it to the shader render list
    if (!Any(offFlags)) {
        if (RS.cust_shader) {
            shader = RS.cust_shader;
        }
        else if (RS.skin) {
            int j;

            // match the surface name to something in the skin file
            shader = R_GetShaderByHandle(surfInfo->shaderIndex); // tr.defaultShader;
            for (j = 0; j < RS.skin->numSurfaces; j++) {
                // the names have both been lowercased
                if (!strcmp(RS.skin->surfaces[j]->name, surfInfo->name)) {
                    shader = RS.skin->surfaces[j]->shader;
                    break;
                }
            }
        }
        else {
            shader = R_GetShaderByHandle(surfInfo->shaderIndex);
        }

        // we will add shadows even if the main object isn't visible in the view
        // stencil shadows can't do personal models unless I polyhedron clip
        // using z-fail now so can do personal models -rww
        if (/*!RS.personalModel
           && */ r_shadows->integer == 2
            //			&& RS.fogNum == 0
            && Any(RS.renderfx & renderFxFlags_t::RF_SHADOW_PLANE) && !Any(RS.renderfx & (renderFxFlags_t::RF_NOSHADOW | renderFxFlags_t::RF_DEPTHHACK)) &&
            shader->sort == (float)shaderSort_t::SS_OPAQUE) { // set the surface info to point at the where the transformed bone list is going to be for when
                                                              // the surface gets rendered out
            CRenderableSurface* newSurf = AllocRS();
            if (surface->numVerts >=
                SHADER_MAX_VERTEXES /
                    2) { // we need numVerts*2 xyz slots free in tess to do shadow, if this surf is going to exceed that then let's try the lowest lod -rww
                mdxmSurface_t* lowsurface = (mdxmSurface_t*)G2_FindSurface(RS.currentModel, RS.surfaceNum, RS.currentModel->numLods - 1);
                newSurf->surfaceData = lowsurface;
            }
            else {
                newSurf->surfaceData = surface;
            }
            newSurf->boneCache = RS.boneCache;
            R_AddDrawSurf((surfaceType_t*)newSurf, tr.shadowShader, 0, false);
        }

        // projection shadows work fine with personal models
        if (r_shadows->integer == 3
            //			&& RS.fogNum == 0
            && Any(RS.renderfx & renderFxFlags_t::RF_SHADOW_PLANE) && !Any(RS.renderfx & (renderFxFlags_t::RF_NOSHADOW)) &&
            shader->sort == (float)shaderSort_t::SS_OPAQUE) { // set the surface info to point at the where the transformed bone list is going to be for when
                                                              // the surface gets rendered out
            CRenderableSurface* newSurf = AllocRS();
            newSurf->surfaceData = surface;
            newSurf->boneCache = RS.boneCache;
            R_AddDrawSurf((surfaceType_t*)newSurf, tr.projectionShadowShader, 0, false);
        }

        // don't add third_person objects if not viewing through a portal
        if (!RS.personalModel) { // set the surface info to point at the where the transformed bone list is going to be for when the surface gets rendered out
            CRenderableSurface* newSurf = AllocRS();
            newSurf->surfaceData = surface;
            newSurf->boneCache = RS.boneCache;
            R_AddDrawSurf((surfaceType_t*)newSurf, shader, RS.fogNum, false);

            if (RS.gore_set && drawGore) {
                int curTime = tr.refdef.time;
                std::pair<std::multimap<int, SGoreSurface>::iterator, std::multimap<int, SGoreSurface>::iterator> range =
                    RS.gore_set->mGoreRecords.equal_range(RS.surfaceNum);
                std::multimap<int, SGoreSurface>::iterator k, kcur;
                CRenderableSurface* last = newSurf;
                for (k = range.first; k != range.second;) {
                    kcur = k;
                    ++k;
                    GoreTextureCoordinates* tex = FindGoreRecord((*kcur).second.mGoreTag);
                    if (!tex ||                                                            // it is gone, lets get rid of it
                        (kcur->second.mDeleteTime && curTime >= kcur->second.mDeleteTime)) // out of time
                    {
                        if (tex) {
                            (*tex).~GoreTextureCoordinates();
                            // I don't know what's going on here, it should call the destructor for
                            // this when it erases the record but sometimes it doesn't. -rww
                        }

                        RS.gore_set->mGoreRecords.erase(kcur);
                    }
                    else if (tex->tex[RS.lod]) {
                        CRenderableSurface* newSurf2 = AllocRS();
                        *newSurf2 = *newSurf;
                        newSurf2->goreChain = nullptr;
                        newSurf2->alternateTex = tex->tex[RS.lod];
                        newSurf2->scale = 1.0f;
                        newSurf2->fade = 1.0f;
                        newSurf2->impactTime = 1.0f; // done with
                        int magicFactor42 = 500;     // ms, impact time
                        if (curTime > (*kcur).second.mGoreGrowStartTime && curTime < (*kcur).second.mGoreGrowStartTime + magicFactor42) {
                            newSurf2->impactTime = float(curTime - (*kcur).second.mGoreGrowStartTime) / float(magicFactor42); // linear
                        }
                        if (curTime < (*kcur).second.mGoreGrowEndTime) {
                            newSurf2->scale =
                                1.0f / ((curTime - (*kcur).second.mGoreGrowStartTime) * (*kcur).second.mGoreGrowFactor + (*kcur).second.mGoreGrowOffset);
                            if (newSurf2->scale < 1.0f) {
                                newSurf2->scale = 1.0f;
                            }
                        }
                        shader_t* gshader;
                        if ((*kcur).second.shader) {
                            gshader = R_GetShaderByHandle((*kcur).second.shader);
                        }
                        else {
                            gshader = R_GetShaderByHandle(goreShader);
                        }

                        // Set fade on surf.
                        // Only if we have a fade time set, and let us fade on rgb if we want -rww
                        if ((*kcur).second.mDeleteTime && (*kcur).second.mFadeTime) {
                            if ((*kcur).second.mDeleteTime - curTime < (*kcur).second.mFadeTime) {
                                newSurf2->fade = (float)((*kcur).second.mDeleteTime - curTime) / (*kcur).second.mFadeTime;
                                if ((*kcur).second.mFadeRGB) { // RGB fades are scaled from 2.0f to 3.0f (simply to differentiate)
                                    newSurf2->fade += 2.0f;

                                    if (newSurf2->fade < 2.01f) {
                                        newSurf2->fade = 2.01f;
                                    }
                                }
                            }
                        }

                        last->goreChain = newSurf2;
                        last = newSurf2;
                        R_AddDrawSurf((surfaceType_t*)newSurf2, gshader, RS.fogNum, false);
                    }
                }
            }
        }
    }

    // if we are turning off all descendants, then stop this recursion now
    if (Any(offFlags & g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS)) {
        return;
    }

    // now recursively call for the children
    for (i = 0; i < surfInfo->numChildren; i++) {
        RS.surfaceNum = surfInfo->childIndexes[i];
        RenderSurfaces(RS);
    }
}

extern cvar_t* r_shadowRange;
static inline bool bInShadowRange(vec3_t location)
{
    const float c = DotProduct(tr.viewParms.ori.axis[0], tr.viewParms.ori.origin);
    const float dist = DotProduct(tr.viewParms.ori.axis[0], location) - c;

    //	return (dist < tr.distanceCull/1.5f);
    return (dist < r_shadowRange->value);
}

/*
==============
R_AddGHOULSurfaces
==============
*/
void R_AddGhoulSurfaces(trRefEntity_t* ent)
{
    shader_t* cust_shader = nullptr;
    shader_t* gore_shader = nullptr;
    int fogNum = 0;
    bool personalModel;
    cullResult_t cull;
    int i, whichLod, j;
    skin_t* skin;
    int modelCount;
    mdxaBone_t rootMatrix;

    // if we don't want ghoul2 models, then return
    if (r_noGhoul2->integer) {
        return;
    }

    assert(ent->e.ghoul2); // entity is foo if it has a glm model handle but no ghoul2 pointer!
    CGhoul2Info_v& ghoul2 = *ent->e.ghoul2;

    if (!G2_SetupModelPointers(ghoul2)) {
        return;
    }

    int currentTime = tr.refdef.time;

    // cull the entire model if merged bounding box of both frames
    // is outside the view frustum.
    cull = R_GCullModel(ent);
    if (cull == cullResult_t::CULL_OUT) {
        return;
    }
    HackadelicOnClient = true;
    // are any of these models setting a new origin?
    RootMatrix(ghoul2, currentTime, ent->e.modelScale, rootMatrix);

    // don't add third_person objects if not in a portal
    personalModel = (Any(ent->e.renderfx & renderFxFlags_t::RF_THIRD_PERSON) && !tr.viewParms.isPortal);

    int modelList[G2_MAX_INSTANCE_MODELS];
    assert(ghoul2.size() <= G2_MAX_INSTANCE_MODELS);

    // set up lighting now that we know we aren't culled
    if (!personalModel || r_shadows->integer > 1) {
        R_SetupEntityLighting(&tr.refdef, ent);
    }

    // see if we are in a fog volume
    fogNum = R_GComputeFogNum(ent);

    // sort the ghoul 2 models so bolt ons get bolted to the right model
    const int models = G2_Sort_Models(ghoul2, modelList, &modelCount);

    if (goreShader == -1) {
        goreShader = RE_RegisterShader("gfx/damage/burnmark1");
    }

    // construct a world matrix for this entity
    G2_GenerateWorldMatrix(ent->e.angles, ent->e.origin);

    // walk each possible model for this entity and try rendering it out
    for (j = 0; j < modelCount; j++) {
        i = modelList[j];
        if (ghoul2[i].mValid && !Any(ghoul2[i].mFlags & ghoul2Flags_t::GHOUL2_NOMODEL) && !Any(ghoul2[i].mFlags & ghoul2Flags_t::GHOUL2_NORENDER)) {
            //
            // figure out whether we should be using a custom shader for this model
            //
            skin = nullptr;
            if (ent->e.customShader) {
                cust_shader = R_GetShaderByHandle(ent->e.customShader);
            }
            else {
                cust_shader = nullptr;
                // figure out the custom skin thing
                if (ent->e.customSkin) {
                    skin = R_GetSkinByHandle(ent->e.customSkin);
                }
                else if (ghoul2[i].mSkin > 0 && ghoul2[i].mSkin < tr.numSkins) {
                    skin = R_GetSkinByHandle(ghoul2[i].mSkin);
                }
            }

            const std::optional<G2BoltLink> link = j ? G2_BoltLinkOf(ghoul2[i].mModelBoltLink, i, models) : std::nullopt;
            if (link) {
                mdxaBone_t bolt;
                G2_GetBoltMatrixLow(ghoul2[link->model], link->bolt, ent->e.modelScale, bolt);
                G2_TransformGhoulBones(ghoul2[i].mBlist, bolt, ghoul2[i], currentTime);
            }
            else {
                G2_TransformGhoulBones(ghoul2[i].mBlist, rootMatrix, ghoul2[i], currentTime);
            }
            if (Any(ent->e.renderfx & renderFxFlags_t::RF_G2MINLOD)) {
                whichLod = G2_ComputeLOD(ent, ghoul2[i].currentModel, 10);
            }
            else {
                whichLod = G2_ComputeLOD(ent, ghoul2[i].currentModel, ghoul2[i].mLodBias);
            }
            CGoreSet* gore = nullptr;
            if (ghoul2[i].mGoreSetTag) {
                gore = FindGoreSet(ghoul2[i].mGoreSetTag);
                if (!gore) // my gore is gone, so remove it
                {
                    ghoul2[i].mGoreSetTag = 0;
                }
            }

            CRenderSurface RS(ghoul2[i].mSurfaceRoot, ghoul2[i].mSlist, cust_shader, fogNum, personalModel, ghoul2[i].mBoneCache, ent->e.renderfx, skin,
                              ghoul2[i].currentModel, whichLod, ghoul2[i].mBltlist, gore_shader, gore);
            if (!personalModel && Any(RS.renderfx & renderFxFlags_t::RF_SHADOW_PLANE) && !bInShadowRange(ent->e.origin)) {
                RS.renderfx |= renderFxFlags_t::RF_NOSHADOW;
            }
            RenderSurfaces(RS);
        }
    }
    HackadelicOnClient = false;
}

/*
==============
RB_SurfaceGhoul
==============
*/
void RB_SurfaceGhoul(CRenderableSurface* surf)
{

    int j, k;
    int baseIndex, baseVertex;
    int numVerts;
    mdxmVertex_t* v;
    int* triangles;
    int indexes;
    glIndex_t* tessIndexes;
    mdxmVertexTexCoord_t* pTexCoords;
    int* piBoneReferences;

    if (surf->alternateTex) {

        // a gore surface ready to go.

        /*
            sizeof(int)+ // num verts
            sizeof(int)+ // num tris
            sizeof(int)*newNumVerts+ // which verts to copy from original surface
            sizeof(float)*4*newNumVerts+ // storgage for deformed verts
            sizeof(float)*4*newNumVerts+ // storgage for deformed normal
            sizeof(float)*2*newNumVerts+ // texture coordinates
            sizeof(int)*newNumTris*3;  // new indecies
        */

        int* data = (int*)surf->alternateTex;
        numVerts = *data++;
        indexes = (*data++);
        // first up, sanity check our numbers
        RB_CheckOverflow(numVerts, indexes);
        indexes *= 3;

        data += numVerts;

        baseIndex = tess.numIndexes;
        baseVertex = tess.numVertexes;

        memcpy(&tess.xyz[baseVertex][0], data, sizeof(float) * 4 * numVerts);
        data += 4 * numVerts;
        memcpy(&tess.normal[baseVertex][0], data, sizeof(float) * 4 * numVerts);
        data += 4 * numVerts;
        assert(numVerts > 0);

        // float *texCoords = tess.texCoords[0][baseVertex];
        float* texCoords = tess.texCoords[baseVertex][0];
        int hack = baseVertex;
        // rww - since the array is arranged as such we cannot increment
        // the relative memory position to get where we want. Maybe this
        // is why sof2 has the texCoords array reversed. In any case, I
        // am currently too lazy to get around it.
        // Or can you += array[.][x]+2?
        if (surf->scale > 1.0f) {
            for (j = 0; j < numVerts; j++) {
                texCoords[0] = ((*(float*)data) - 0.5f) * surf->scale + 0.5f;
                data++;
                texCoords[1] = ((*(float*)data) - 0.5f) * surf->scale + 0.5f;
                data++;
                // texCoords+=2;// Size of gore (s,t).
                hack++;
                texCoords = tess.texCoords[hack][0];
            }
        }
        else {
            for (j = 0; j < numVerts; j++) {
                texCoords[0] = *(float*)(data++);
                texCoords[1] = *(float*)(data++);
                //				texCoords+=2;// Size of gore (s,t).
                hack++;
                texCoords = tess.texCoords[hack][0];
            }
        }

        // now check for fade overrides -rww
        if (surf->fade) {
            static int lFade;
            static int j;

            if (surf->fade < 1.0) {
                tess.fading = true;
                lFade = Q_ftol(254.4f * surf->fade);

                for (j = 0; j < numVerts; j++) {
                    tess.svars.colors[j + baseVertex][3] = lFade;
                }
            }
            else if (surf->fade > 2.0f && surf->fade < 3.0f) { // hack to fade out on RGB if desired (don't want to add more to CRenderableSurface) -rww
                tess.fading = true;
                lFade = Q_ftol(254.4f * (surf->fade - 2.0f));

                for (j = 0; j < numVerts; j++) {
                    if (lFade < tess.svars.colors[j + baseVertex][0]) { // don't set it unless the fade is less than the current r value (to avoid brightening
                                                                        // suddenly before we start fading)
                        tess.svars.colors[j + baseVertex][0] = tess.svars.colors[j + baseVertex][1] = tess.svars.colors[j + baseVertex][2] = lFade;
                    }

                    // Set the alpha as well I suppose, no matter what
                    tess.svars.colors[j + baseVertex][3] = lFade;
                }
            }
        }

        glIndex_t* indexPtr = &tess.indexes[baseIndex];
        triangles = data;
        for (j = indexes; j; j--) {
            *indexPtr++ = baseVertex + (*triangles++);
        }
        tess.numIndexes += indexes;
        G2Digest_Vertices(&tess.xyz[tess.numVertexes], numVerts);
        tess.numVertexes += numVerts;
        return;
    }

    // grab the pointer to the surface info within the loaded mesh file
    mdxmSurface_t* surface = surf->surfaceData;

    CBoneCache* bones = surf->boneCache;

    // first up, sanity check our numbers
    RB_CheckOverflow(surface->numVerts, surface->numTriangles);

    //
    // deform the vertexes by the lerped bones
    //

    // first up, sanity check our numbers
    baseVertex = tess.numVertexes;
    triangles = (int*)((byte*)surface + surface->ofsTriangles);
    baseIndex = tess.numIndexes;
    indexes = surface->numTriangles; //*3;	//unrolled 3 times, don't multiply
    tessIndexes = &tess.indexes[baseIndex];
    for (j = 0; j < indexes; j++) {
        *tessIndexes++ = baseVertex + *triangles++;
        *tessIndexes++ = baseVertex + *triangles++;
        *tessIndexes++ = baseVertex + *triangles++;
    }
    tess.numIndexes += indexes * 3;

    numVerts = surface->numVerts;

    piBoneReferences = (int*)((byte*)surface + surface->ofsBoneReferences);
    baseVertex = tess.numVertexes;
    v = (mdxmVertex_t*)((byte*)surface + surface->ofsVerts);
    pTexCoords = (mdxmVertexTexCoord_t*)&v[numVerts];

    //	if (r_ghoul2fastnormals&&r_ghoul2fastnormals->integer==0)
    float fTotalWeight;
    float fBoneWeight;
    float t1;
    float t2;
    const mdxaBone_t* bone;
    const mdxaBone_t* bone2;
    for (j = 0; j < numVerts; j++, baseVertex++, v++) {
#ifdef JK2_MODE
        bone = &bones->Eval(piBoneReferences[G2_GetVertBoneIndex(v, 0)]);
#else
        bone = &bones->EvalRender(piBoneReferences[G2_GetVertBoneIndex(v, 0)]);
#endif // JK2_MODE
        int iNumWeights = G2_GetVertWeights(v);
        tess.normal[baseVertex][0] = DotProduct(bone->matrix[0], v->normal);
        tess.normal[baseVertex][1] = DotProduct(bone->matrix[1], v->normal);
        tess.normal[baseVertex][2] = DotProduct(bone->matrix[2], v->normal);

        if (iNumWeights == 1) {
            tess.xyz[baseVertex][0] = (DotProduct(bone->matrix[0], v->vertCoords) + bone->matrix[0][3]);
            tess.xyz[baseVertex][1] = (DotProduct(bone->matrix[1], v->vertCoords) + bone->matrix[1][3]);
            tess.xyz[baseVertex][2] = (DotProduct(bone->matrix[2], v->vertCoords) + bone->matrix[2][3]);
        }
        else {
            fBoneWeight = G2_GetVertBoneWeightNotSlow(v, 0);
            if (iNumWeights == 2) {
#ifdef JK2_MODE
                bone2 = &bones->Eval(piBoneReferences[G2_GetVertBoneIndex(v, 1)]);
#else
                bone2 = &bones->EvalRender(piBoneReferences[G2_GetVertBoneIndex(v, 1)]);
#endif // JK2_MODE
                /*
                useless transposition
                tess.xyz[baseVertex][0] =
                v[0]*(w*(bone->matrix[0][0]-bone2->matrix[0][0])+bone2->matrix[0][0])+
                v[1]*(w*(bone->matrix[0][1]-bone2->matrix[0][1])+bone2->matrix[0][1])+
                v[2]*(w*(bone->matrix[0][2]-bone2->matrix[0][2])+bone2->matrix[0][2])+
                w*(bone->matrix[0][3]-bone2->matrix[0][3]) + bone2->matrix[0][3];
                */
                t1 = (DotProduct(bone->matrix[0], v->vertCoords) + bone->matrix[0][3]);
                t2 = (DotProduct(bone2->matrix[0], v->vertCoords) + bone2->matrix[0][3]);
                tess.xyz[baseVertex][0] = fBoneWeight * (t1 - t2) + t2;
                t1 = (DotProduct(bone->matrix[1], v->vertCoords) + bone->matrix[1][3]);
                t2 = (DotProduct(bone2->matrix[1], v->vertCoords) + bone2->matrix[1][3]);
                tess.xyz[baseVertex][1] = fBoneWeight * (t1 - t2) + t2;
                t1 = (DotProduct(bone->matrix[2], v->vertCoords) + bone->matrix[2][3]);
                t2 = (DotProduct(bone2->matrix[2], v->vertCoords) + bone2->matrix[2][3]);
                tess.xyz[baseVertex][2] = fBoneWeight * (t1 - t2) + t2;
            }
            else {

                tess.xyz[baseVertex][0] = fBoneWeight * (DotProduct(bone->matrix[0], v->vertCoords) + bone->matrix[0][3]);
                tess.xyz[baseVertex][1] = fBoneWeight * (DotProduct(bone->matrix[1], v->vertCoords) + bone->matrix[1][3]);
                tess.xyz[baseVertex][2] = fBoneWeight * (DotProduct(bone->matrix[2], v->vertCoords) + bone->matrix[2][3]);

                fTotalWeight = fBoneWeight;
                for (k = 1; k < iNumWeights - 1; k++) {
#ifdef JK2_MODE
                    bone = &bones->Eval(piBoneReferences[G2_GetVertBoneIndex(v, k)]);
#else
                    bone = &bones->EvalRender(piBoneReferences[G2_GetVertBoneIndex(v, k)]);
#endif // JK2_MODE

                    fBoneWeight = G2_GetVertBoneWeightNotSlow(v, k);
                    fTotalWeight += fBoneWeight;

                    tess.xyz[baseVertex][0] += fBoneWeight * (DotProduct(bone->matrix[0], v->vertCoords) + bone->matrix[0][3]);
                    tess.xyz[baseVertex][1] += fBoneWeight * (DotProduct(bone->matrix[1], v->vertCoords) + bone->matrix[1][3]);
                    tess.xyz[baseVertex][2] += fBoneWeight * (DotProduct(bone->matrix[2], v->vertCoords) + bone->matrix[2][3]);
                }

#ifdef JK2_MODE
                bone = &bones->Eval(piBoneReferences[G2_GetVertBoneIndex(v, k)]);
#else
                bone = &bones->EvalRender(piBoneReferences[G2_GetVertBoneIndex(v, k)]);
#endif // JK2_MODE
                fBoneWeight = 1.0f - fTotalWeight;

                tess.xyz[baseVertex][0] += fBoneWeight * (DotProduct(bone->matrix[0], v->vertCoords) + bone->matrix[0][3]);
                tess.xyz[baseVertex][1] += fBoneWeight * (DotProduct(bone->matrix[1], v->vertCoords) + bone->matrix[1][3]);
                tess.xyz[baseVertex][2] += fBoneWeight * (DotProduct(bone->matrix[2], v->vertCoords) + bone->matrix[2][3]);
            }
        }

        tess.texCoords[baseVertex][0][0] = pTexCoords[j].texCoords[0];
        tess.texCoords[baseVertex][0][1] = pTexCoords[j].texCoords[1];
    }

    while (surf->goreChain) {
        surf = (CRenderableSurface*)surf->goreChain;
        if (surf->alternateTex) {
            // get a gore surface ready to go.

            /*
                sizeof(int)+ // num verts
                sizeof(int)+ // num tris
                sizeof(int)*newNumVerts+ // which verts to copy from original surface
                sizeof(float)*4*newNumVerts+ // storgage for deformed verts
                sizeof(float)*4*newNumVerts+ // storgage for deformed normal
                sizeof(float)*2*newNumVerts+ // texture coordinates
                sizeof(int)*newNumTris*3;  // new indecies
            */

            int* data = (int*)surf->alternateTex;
            int gnumVerts = *data++;
            data++;

            float* fdata = (float*)data;
            fdata += gnumVerts;
            for (j = 0; j < gnumVerts; j++) {
                assert(data[j] >= 0 && data[j] < numVerts);
                memcpy(fdata, &tess.xyz[tess.numVertexes + data[j]][0], sizeof(float) * 3);
                fdata += 4;
            }
            for (j = 0; j < gnumVerts; j++) {
                assert(data[j] >= 0 && data[j] < numVerts);
                memcpy(fdata, &tess.normal[tess.numVertexes + data[j]][0], sizeof(float) * 3);
                fdata += 4;
            }
        }
        else {
            assert(0);
        }
    }

    // NOTE: This is required because a ghoul model might need to be rendered twice a frame (don't cringe,
    // it's not THAT bad), so we only delete it when doing the glow pass. Warning though, this assumes that
    // the glow is rendered _second_!!! If that changes, change this!
    G2Digest_Vertices(&tess.xyz[tess.numVertexes], surface->numVerts);
    tess.numVertexes += surface->numVerts;
}

//=====================================================================================================================
// the single player's part of the Ghoul2 calls (G2_API.h)

qhandle_t G2_RegisterModel(const char* fileName)
{
    return RE_RegisterModel(fileName);
}

// the level's own copy of a mesh's animation, registered with each mesh while a map runs
// (models/players/<name>_<map>/<name>_<map>.gla), which Jedi Academy's instances reach by their animModelIndexOffset
void G2_RegisterLevelAnimations(const char* animName)
{
    char animGLAName[MAX_QPATH];
    char* strippedName;
    char* slash = nullptr;
    const char* mapname = sv_mapname->string;

    if (strcmp(mapname, "nomap")) {
        if (strrchr(mapname, '/')) // maps in subfolders use the root name, ( presuming only one level deep!)
        {
            mapname = strrchr(mapname, '/') + 1;
        }
        // stripped name of GLA for this model
        Q_strncpyz(animGLAName, animName, sizeof(animGLAName));
        slash = strrchr(animGLAName, '/');
        if (slash) {
            *slash = 0;
        }
        strippedName = COM_SkipPath(animGLAName);
        if (VALIDSTRING(strippedName)) {
            RE_RegisterModel(Q_Format("models/players/{}_{}/{}_{}.gla", strippedName, mapname, strippedName, mapname).c_str());
        }
    }
}

void* G2_PersistentMalloc(size_t size)
{
    return R_Malloc(size, memtag::TAG_GHOUL2, false);
}

void G2_PersistentFree(const void* data)
{
    R_Free(const_cast<void*>(data));
}

// the ragdoll's traces: the server's, where the game's ragdoll runs
void Rag_Trace(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, const int passEntityNum,
               const contentsFlags_t contentmask, const EG2_Collision eG2TraceType)
{
    ri.SV_Trace(results, start, mins, maxs, end, passEntityNum, contentmask, eG2TraceType);
}

// whether a gore mark is made on every model of an instance
bool G2_GoreMarksAllModels()
{
    static cvar_t* cg_g2MarksAllModels = nullptr;
    if (cg_g2MarksAllModels == nullptr) {
        cg_g2MarksAllModels = ri.Cvar_Get("cg_g2MarksAllModels", "0", cvarFlags_t::CVAR_NONE);
    }
    return cg_g2MarksAllModels != nullptr && cg_g2MarksAllModels->integer;
}
