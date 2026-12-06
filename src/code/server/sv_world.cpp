/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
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

// world.c -- world query functions

#include "exe_headers.h"

/*
Ghoul2 Insert Start
*/

#if !defined(GHOUL2_SHARED_H_INC)
#include <game/ghoul2_shared.h> //for CGhoul2Info_v
#endif
#if !defined(G2_H_INC)
#include <ghoul2/G2.h>
#endif
#if !defined(MINIHEAP_H_INC)
#include <qcommon/MiniHeap.h>
#endif

#ifdef _DEBUG
#include <float.h>
#endif //_DEBUG
/*
Ghoul2 Insert End
*/

#include <shared/collision/collision.h>
#include <shared/collision/sectors.h>
#include <shared/qcommon/q_trace_merge.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <vector>

#if 0 // G2_SUPERSIZEDBBOX is not being used
static const float superSizedAdd=64.0f;
#endif

/*
================
SV_ClipHandleForEntity

Returns a headnode that can be used for testing or clipping to a
given entity.  If the entity is a bsp model, the headnode will
be returned, otherwise a custom box tree will be constructed.
================
*/
clipHandle_t SV_ClipHandleForEntity(const gentity_t* ent)
{
    if (ent->bmodel) {
        // explicit hulls in the BSP model
        return CM_InlineModel(ent->s.modelindex);
    }

    // create a temp tree from bounding box sizes, with the entity's contents: what a point in it holds, what a trace
    // hitting it reports, and which masks see it
    return CM_TempBoxModel(ent->mins, ent->maxs, ent->contents);
}

/*
===============================================================================

ENTITY CHECKING

To avoid linearly searching through lists of entities during environment testing,
the world is carved up with an evenly spaced, axially aligned bsp tree.  Entities
are kept either at the final leafs, or at the first node that splits them, which
prevents having to deal with multiple fragments of a single entity. Each node keeps
a copy of its entities' boxes, tested four at once (collision::EntitySectors).

===============================================================================
*/

constexpr int AREA_DEPTH = 8;

static collision::EntitySectors s_sectors;

/*
===============
SV_ClearWorld

===============
*/
void SV_ClearWorld(void)
{
    clipHandle_t h;
    collision::Bounds bounds;

    // get world map bounds
    h = CM_InlineModel(0);
    CM_ModelBounds(h, bounds.mins.data(), bounds.maxs.data());
    s_sectors.Clear(bounds, AREA_DEPTH, MAX_GENTITIES);
}

/*
===============
SV_UnlinkEntity

===============
*/
void SV_UnlinkEntity(gentity_t* gEnt)
{
    // this should never be called with a freed entity
    if (!gEnt->inuse) {
        return;
    }

    gEnt->linked = false;
    s_sectors.Unlink(SV_SvEntityForGentity(gEnt) - sv.svEntities);
}

/*
===============
SV_LinkEntity

===============
*/
constexpr int MAX_TOTAL_ENT_LEAFS = 128;

// the clusters of each entity linked in more than MAX_ENT_CLUSTERS (svEntity_t::manyClusters), by entity number
static std::array<collision::ClusterSet, MAX_GENTITIES> s_entityClusters;

bool SV_EntityClustersVisible(const svEntity_t* ent, std::span<const std::uint8_t> row)
{
    return s_entityClusters[static_cast<std::size_t>(ent - sv.svEntities)].Meets(row);
}

void SV_LinkEntity(gentity_t* gEnt)
{
    static std::vector<int> leafs(MAX_TOTAL_ENT_LEAFS); // grown to the most leaves an entity touched
    static std::vector<int> clusters;
    int cluster;
    int num_leafs;
    int i, j, k;
    int area;
    int lastLeaf;
    float *origin, *angles;
    svEntity_t* ent;

    // this should never be called with a freed entity
    if (!gEnt->inuse) {
        return;
    }

    ent = SV_SvEntityForGentity(gEnt);

    if (s_sectors.IsLinked(ent - sv.svEntities)) {
        SV_UnlinkEntity(gEnt); // unlink from old position
    }

    // encode the size into the entityState_t for client prediction
    if (gEnt->bmodel) {
        gEnt->s.solid = SOLID_BMODEL; // a solid_box will never create this value
    }
    else if (Any(gEnt->contents & (contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_BODY))) {
        // assume that x/y are equal and symetric
        i = gEnt->maxs[0];
        if (i < 1)
            i = 1;
        if (i > 255)
            i = 255;

        // z is not symetric
        j = (-gEnt->mins[2]);
        if (j < 1)
            j = 1;
        if (j > 255)
            j = 255;

        // and z maxs can be negative...
        k = (gEnt->maxs[2] + 32);
        if (k < 1)
            k = 1;
        if (k > 255)
            k = 255;

        gEnt->s.solid = (k << 16) | (j << 8) | i;
    }
    else {
        gEnt->s.solid = 0;
    }

    // get the position
    origin = gEnt->currentOrigin;
    angles = gEnt->currentAngles;

    // set the abs box
    if (gEnt->bmodel && (angles[0] || angles[1] || angles[2])) { // expand for rotation
        float max;
        int i;

        max = RadiusFromBounds(gEnt->mins, gEnt->maxs);
        for (i = 0; i < 3; i++) {
            gEnt->absmin[i] = origin[i] - max;
            gEnt->absmax[i] = origin[i] + max;
        }
    }
    else {
        // normal
        VectorAdd(origin, gEnt->mins, gEnt->absmin);
        VectorAdd(origin, gEnt->maxs, gEnt->absmax);
    }

    // because movement is clipped an epsilon away from an actual edge,
    // we must fully check even when bounding boxes don't quite touch
    gEnt->absmin[0] -= 1;
    gEnt->absmin[1] -= 1;
    gEnt->absmin[2] -= 1;
    gEnt->absmax[0] += 1;
    gEnt->absmax[1] += 1;
    gEnt->absmax[2] += 1;

    // link to PVS leafs
    ent->numClusters = 0;
    ent->manyClusters = false;
    ent->areanum = -1;
    ent->areanum2 = -1;

    // get all leafs, including solids: the list grown until it holds them all
    while ((num_leafs = CM_BoxLeafnums(gEnt->absmin, gEnt->absmax, leafs.data(), static_cast<int>(leafs.size()), &lastLeaf)) ==
           static_cast<int>(leafs.size())) {
        leafs.resize(leafs.size() * 2);
    }

    // if none of the leafs were inside the map, the
    // entity is outside the world and can be considered unlinked
    if (!num_leafs) {
        return;
    }

    // set areas, even from clusters that don't fit in the entity array
    for (i = 0; i < num_leafs; i++) {
        area = CM_LeafArea(leafs[i]);
        if (area != -1) { // doors may legally straggle two areas,
            // but nothing should evern need more than that
            if (ent->areanum != -1 && ent->areanum != area) {
                if (ent->areanum2 != -1 && ent->areanum2 != area && sv.state == serverState_t::SS_LOADING) {
                    Q_DPrintln("Object {} touching 3 areas at {:f} {:f} {:f}", gEnt->s.number, gEnt->absmin[0], gEnt->absmin[1], gEnt->absmin[2]);
                }
                ent->areanum2 = area;
            }
            else {
                ent->areanum = area;
            }
        }
    }

    // store as many explicit clusters as we can; an entity in more keeps a set of all of them
    for (i = 0; i < num_leafs; i++) {
        cluster = CM_LeafCluster(leafs[i]);
        if (cluster != -1) {
            if (ent->numClusters == MAX_ENT_CLUSTERS) {
                ent->manyClusters = true;
                break;
            }
            ent->clusternums[ent->numClusters++] = cluster;
        }
    }
    if (ent->manyClusters) {
        clusters.clear();
        for (i = 0; i < num_leafs; i++) {
            cluster = CM_LeafCluster(leafs[i]);
            if (cluster != -1) {
                clusters.push_back(cluster);
            }
        }
        s_entityClusters[static_cast<std::size_t>(ent - sv.svEntities)].Assign(clusters);
    }

    // link it in at the first world sector node that the ent's box crosses
    s_sectors.Link(ent - sv.svEntities,
                   {.mins = {gEnt->absmin[0], gEnt->absmin[1], gEnt->absmin[2]}, .maxs = {gEnt->absmax[0], gEnt->absmax[1], gEnt->absmax[2]}});

    gEnt->linked = true;
}

/*
============================================================================

AREA QUERY

Fills in a list of all entities who's absmin / absmax intersects the given
bounds.  This does NOT mean that they actually touch in the case of bmodels.
============================================================================
*/

// the numbers of the linked entities whose box meets this one, in the sectors' order, as many as list holds
static int SV_AreaEntityNumbers(const vec3_t mins, const vec3_t maxs, std::span<int> list)
{
    const collision::SectorQuery found = s_sectors.Query({.mins = {mins[0], mins[1], mins[2]}, .maxs = {maxs[0], maxs[1], maxs[2]}}, list);
    if (found.full) {
        Q_DPrintln("SV_AreaEntities: reached maxcount ({})", list.size());
    }
    return found.count;
}

/*
================
SV_AreaEntities
================
*/
int SV_AreaEntities(const vec3_t mins, const vec3_t maxs, gentity_t** elist, int maxcount)
{
    int numbers[MAX_GENTITIES];
    const int count = SV_AreaEntityNumbers(mins, maxs, std::span(numbers, static_cast<std::size_t>(std::clamp(maxcount, 0, MAX_GENTITIES))));
    for (int i = 0; i < count; i++) {
        elist[i] = SV_GentityNum(numbers[i]);
    }
    return count;
}

/*
===============
SV_SectorList_f
===============
*/
void SV_SectorList_f(void)
{
    for (int i = 0; i < s_sectors.NumNodes(); i++) {
        Q_Println("sector {}: {} entities", i, s_sectors.CountAt(i));
    }
}

//===========================================================================

typedef struct {
    vec3_t boxmins, boxmaxs; // enclose the test object along entire move
    const float* mins;
    const float* maxs; // size of the moving object
                       /*
                       Ghoul2 Insert Start
                       */
    vec3_t start;
    /*
    Ghoul2 Insert End
    */
    vec3_t end;
    vec3_t g2End; // where the world stops the move: a Ghoul2 model is tested up to there
    int passEntityNum;
    contentsFlags_t contentmask;
    contentsFlags_t startContents; // of everything the box starts in, the world and the entities tested
    /*
    Ghoul2 Insert Start
    */
    EG2_Collision eG2TraceType;
    int useLod;
    trace_t trace; // make sure nothing goes under here for Ghoul2 collision purposes
    /*
    Ghoul2 Insert End
    */
} moveclip_t;

/*
====================
SV_ClipMoveToEntities

====================
*/
static void SV_ClipMoveToEntities(moveclip_t* clip)
{
    int touchlist[MAX_GENTITIES];
    int i, num;
    gentity_t *touch, *owner;
    trace_t trace;
    clipHandle_t clipHandle;
    const float *origin, *angles;

    num = SV_AreaEntityNumbers(clip->boxmins, clip->boxmaxs, touchlist);
    // in the order of their numbers, as the client tests them, merged by the rules of q_trace_merge.h
    SortEntityNumbers(std::span(touchlist, static_cast<std::size_t>(num)));
    TraceMerge<trace_t> merge(clip->trace, clip->startContents, clip->eG2TraceType != EG2_Collision::G2_NOCOLLIDE);

    if (clip->passEntityNum != ENTITYNUM_NONE) {
        owner = (SV_GentityNum(clip->passEntityNum))->owner;
    }
    else {
        owner = nullptr;
    }

    for (i = 0; i < num; i++) {
        touch = SV_GentityNum(touchlist[i]);

        // see if we should ignore this entity
        if (clip->passEntityNum != ENTITYNUM_NONE) {
            if (touch->s.number == clip->passEntityNum) {
                continue; // don't clip against the pass entity
            }
            if (touch->owner && touch->owner->s.number == clip->passEntityNum) {
                continue; // don't clip against own missiles
            }
            if (owner == touch) {
                continue; // don't clip against owner
            }
            if (owner && touch->owner == owner) {
                continue; // don't clip against other missiles from our owner
            }
        }

        // if it doesn't have any brushes of a type we
        // are looking for, ignore it
        if (!Any(clip->contentmask & touch->contents)) {
            continue;
        }

        // might intersect, so do an exact clip
        clipHandle = SV_ClipHandleForEntity(touch);

        origin = touch->currentOrigin;
        angles = touch->currentAngles;

        if (!touch->bmodel) {
            angles = vec3_origin; // boxes don't rotate
        }

        traceDetails_t details;
#if 0 // G2_SUPERSIZEDBBOX is not being used
		bool shrinkBox=true;

		if (clip->eG2TraceType != G2_SUPERSIZEDBBOX)
		{
			shrinkBox=false;
		}
		else if (trace.entityNum == touch->s.number&&touch->ghoul2.size()&&!Any( touch->contents & contentsFlags_t::CONTENTS_LIGHTSABER ))
		{
			shrinkBox=false;
		}
		if (shrinkBox)
		{
			vec3_t sh_mins;
			vec3_t sh_maxs;
			int j;
			for ( j=0 ; j<3 ; j++ )
			{
					sh_mins[j]=clip->mins[j]+superSizedAdd;
					sh_maxs[j]=clip->maxs[j]-superSizedAdd;
			}
			CM_TransformedBoxTrace ( &trace, clip->start, clip->end,
				sh_mins, sh_maxs, clipHandle,  clip->contentmask,
				origin, angles, &details);
		}
		else
#endif
        {
            CM_TransformedBoxTrace(&trace, clip->start, clip->end, clip->mins, clip->maxs, clipHandle, clip->contentmask, origin, angles, &details);
            // FIXME: 2 players can be standing next to each other and this function will
            // think they're in each other!!!
        }

        // the trace names the entity only when its box is hit nearest or holds the start: the Ghoul2 test is only for
        // an entity whose box was hit; the trace before the entity kept for that test
        if (!merge.Add(trace, details, touch->s.number)) {
            continue;
        }
        /*
        Ghoul2 Insert Start
        */

        // decide if we should do the ghoul2 collision detection right here
        if ((trace.entityNum == touch->s.number) && (clip->eG2TraceType != EG2_Collision::G2_NOCOLLIDE)) {
            // do we actually have a ghoul2 model here?
            if (touch->ghoul2.size() && !Any(touch->contents & contentsFlags_t::CONTENTS_LIGHTSABER)) {
                int oldTraceRecSize = 0;
                int newTraceRecSize = 0;
                int z;

                // we have to do this because sometimes you may hit a model's bounding box, but not actually penetrate the Ghoul2 Models polygons
                // this is, needless to say, not good. So we must check to see if we did actually hit the model, and if not, reset the trace stuff
                // to what it was to begin with

                // set our trace record size
                for (z = 0; z < MAX_G2_COLLISIONS; z++) {
                    if (clip->trace.G2CollisionMap[z].mEntityNum != -1) {
                        oldTraceRecSize++;
                    }
                }

                // if we are looking at an entity then use the player state to get it's angles and origin from
                float radius;
#if 0 // G2_SUPERSIZEDBBOX is not being used
				if (clip->eG2TraceType == G2_SUPERSIZEDBBOX)
				{
					radius=(clip->maxs[0]-clip->mins[0]-2.0f*superSizedAdd)/2.0f;
				}
				else
#endif
                {
                    radius = (clip->maxs[0] - clip->mins[0]) / 2.0f;
                }
                if (touch->client) {
                    vec3_t world_angles;

                    world_angles[PITCH] = 0;
                    // legs do not *always* point toward the viewangles!
                    // world_angles[YAW] =  touch->client->viewangles[YAW];
                    world_angles[YAW] = touch->client->legsYaw;
                    world_angles[ROLL] = 0;

                    re.G2API_CollisionDetect(clip->trace.G2CollisionMap, touch->ghoul2, world_angles, touch->client->origin, sv.time, touch->s.number,
                                             clip->start, clip->g2End, touch->s.modelScale, G2VertSpaceServer, clip->eG2TraceType, clip->useLod, radius);
                }
                // no, so use the normal entity state
                else {
                    // use the correct origin and angles!  is this right now?
                    re.G2API_CollisionDetect(clip->trace.G2CollisionMap, touch->ghoul2, touch->currentAngles, touch->currentOrigin, sv.time, touch->s.number,
                                             clip->start, clip->g2End, touch->s.modelScale, G2VertSpaceServer, clip->eG2TraceType, clip->useLod, radius);
                }

                // set our new trace record size

                for (z = 0; z < MAX_G2_COLLISIONS; z++) {
                    if (clip->trace.G2CollisionMap[z].mEntityNum != -1) {
                        newTraceRecSize++;
                    }
                }

                // did we actually touch this model? If not, lets reset this ent as being hit..
                if (newTraceRecSize == oldTraceRecSize) {
                    merge.Restore();
                }
                else // this trace was valid, so copy the best collision into quake trace place info
                {
                    for (z = 0; z < MAX_G2_COLLISIONS; z++) {
                        if (clip->trace.G2CollisionMap[z].mEntityNum == touch->s.number) {
                            clip->trace.plane.normal[0] = clip->trace.G2CollisionMap[z].mCollisionNormal[0];
                            clip->trace.plane.normal[1] = clip->trace.G2CollisionMap[z].mCollisionNormal[1];
                            clip->trace.plane.normal[2] = clip->trace.G2CollisionMap[z].mCollisionNormal[2];
                            break;
                        }
                    }
                    assert(z < MAX_G2_COLLISIONS); // hmm well ah, weird
                    assert(VectorLength(clip->trace.plane.normal) > 0.1f);
                }
            }
        }
        /*
        Ghoul2 Insert End
        */
    }

    // we want to get the number of an ent even if our trace starts inside it: the one it starts deepest in
    merge.NameStartEntity();
}

/*
==================
SV_Trace

Moves the given mins/maxs volume through the world from start to end.
passEntityNum and entities owned by passEntityNum are explicitly not checked.
==================
*/
/*
Ghoul2 Insert Start
*/
void SV_Trace(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, const int passEntityNum,
              const contentsFlags_t contentmask, const EG2_Collision eG2TraceType, const int useLod)
{
/*
Ghoul2 Insert End
*/
#ifdef _DEBUG
    assert(!Q_isnan(start[0]) && !Q_isnan(start[1]) && !Q_isnan(start[2]) && !Q_isnan(end[0]) && !Q_isnan(end[1]) && !Q_isnan(end[2]));
#endif // _DEBUG

    moveclip_t clip;
    int i;
    //	int			startMS, endMS;

    /*
    startMS = Sys_Milliseconds ();
    numTraces++;
    */
    if (!mins) {
        mins = vec3_origin;
    }
    if (!maxs) {
        maxs = vec3_origin;
    }

    // every member but the collision records, the last, which keep their constructor's values
    memset((void*)&clip, 0, sizeof(moveclip_t) - sizeof(clip.trace.G2CollisionMap));

    // clip to world
    CM_BoxTrace(&clip.trace, start, end, mins, maxs, 0, contentmask, &clip.startContents);
    clip.trace.entityNum = clip.trace.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    if (clip.trace.fraction == 0) { // blocked immediately by the world
        *results = clip.trace;
        //		goto addtime;
        return;
    }

    clip.contentmask = contentmask;
    /*
    Ghoul2 Insert Start
    */
    VectorCopy(start, clip.start);
    clip.eG2TraceType = eG2TraceType;
    clip.useLod = useLod;
    /*
    Ghoul2 Insert End
    */
    // the entities traced over the whole move, the nearest kept by its fraction against the world's
    VectorCopy(end, clip.end);
    VectorCopy(clip.trace.endpos, clip.g2End);
    clip.passEntityNum = passEntityNum;

#if 0 // G2_SUPERSIZEDBBOX is not being used
	vec3_t superMin;
	vec3_t superMax;  // prison, in boscobel

	if (eG2TraceType==G2_SUPERSIZEDBBOX)
	{
		for ( i=0 ; i<3 ; i++ )
		{
				superMin[i]=mins[i]-superSizedAdd;
				superMax[i]=maxs[i]+superSizedAdd;
		}
		clip.mins = superMin;
		clip.maxs = superMax;
	}
	else
#endif
    {
        clip.mins = mins;
        clip.maxs = maxs;
    }

    // create the bounding box of the entire move
    for (i = 0; i < 3; i++) {
        if (end[i] > start[i]) {
            clip.boxmins[i] = clip.start[i] + clip.mins[i] - 1;
            clip.boxmaxs[i] = clip.end[i] + clip.maxs[i] + 1;
        }
        else {
            clip.boxmins[i] = clip.end[i] + clip.mins[i] - 1;
            clip.boxmaxs[i] = clip.start[i] + clip.maxs[i] + 1;
        }
    }

    // clip to other solid entities
    SV_ClipMoveToEntities(&clip);

    // the contents of what is hit nearest, and of everything the box starts in
    clip.trace.contents |= clip.startContents;
    *results = clip.trace;

    /*
    addtime:
        endMS = Sys_Milliseconds ();

        timeInTrace += endMS - startMS;
    */
}

/*
=============
SV_PointContents
=============
*/
contentsFlags_t SV_PointContents(const vec3_t p, int passEntityNum)
{
    int touch[MAX_GENTITIES];
    gentity_t* hit;
    int i, num;
    contentsFlags_t contents, c2;
    clipHandle_t clipHandle;

    // get base contents from world
    contents = CM_PointContents(p, 0);

    // or in contents from all the other entities
    num = SV_AreaEntityNumbers(p, p, touch);

    for (i = 0; i < num; i++) {
        hit = SV_GentityNum(touch[i]);
        if (hit->s.number == passEntityNum) {
            continue;
        }
        // might intersect, so do an exact clip
        clipHandle = SV_ClipHandleForEntity(hit);

        // where the entity is now, as the traces test it
        c2 = CM_TransformedPointContents(p, clipHandle, hit->currentOrigin, hit->currentAngles);

        contents |= c2;
    }

    return contents;
}
