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

#include "server.h"
#include <ghoul2/ghoul2_shared.h>
#include <qcommon/cm_public.h>
#include <shared/collision/collision.h>
#include <shared/collision/sectors.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <vector>

/*
================
SV_ClipHandleForEntity

Returns a headnode that can be used for testing or clipping to a
given entity.  If the entity is a bsp model, the headnode will
be returned, otherwise a custom box tree will be constructed.
================
*/
clipHandle_t SV_ClipHandleForEntity(const sharedEntity_t* ent)
{
    if (ent->r.bmodel) {
        // explicit hulls in the BSP model
        return CM_InlineModel(ent->s.modelindex);
    }
    // create a temp tree from bounding box sizes, with the entity's contents: what a point in it holds, what a trace
    // hitting it reports, and which masks see it
    return CM_TempBoxModel(ent->r.mins, ent->r.maxs, ent->r.contents);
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

constexpr int AREA_DEPTH = 4;

static collision::EntitySectors s_sectors;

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
void SV_UnlinkEntity(sharedEntity_t* gEnt)
{
    gEnt->r.linked = false;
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

void SV_LinkEntity(sharedEntity_t* gEnt)
{
    static std::vector<int> leafs(MAX_TOTAL_ENT_LEAFS); // grown to the most leaves an entity touched
    static std::vector<int> clusters;
    int cluster;
    int num_leafs;
    int i;
    int area;
    int lastLeaf;
    float *origin, *angles;
    svEntity_t* ent;

    ent = SV_SvEntityForGentity(gEnt);

    if (s_sectors.IsLinked(ent - sv.svEntities)) {
        SV_UnlinkEntity(gEnt); // unlink from old position
    }

    // encode the size into the entityState_t for client prediction
    if (gEnt->r.bmodel) {
        gEnt->s.solid = SOLID_BMODEL; // a solid_box will never create this value
    }
    else if (Any(gEnt->r.contents & (contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_BODY))) {
        gEnt->s.solid = EncodeSolidBox(gEnt->r.mins, gEnt->r.maxs);
    }
    else {
        gEnt->s.solid = 0;
    }

    // get the position
    origin = gEnt->r.currentOrigin;
    angles = gEnt->r.currentAngles;

    // set the abs box
    if (gEnt->r.bmodel && (angles[0] || angles[1] || angles[2])) {
        // expand for rotation
        float max;

        max = RadiusFromBounds(gEnt->r.mins, gEnt->r.maxs);
        for (i = 0; i < 3; i++) {
            gEnt->r.absmin[i] = origin[i] - max;
            gEnt->r.absmax[i] = origin[i] + max;
        }
    }
    else {
        // normal
        VectorAdd(origin, gEnt->r.mins, gEnt->r.absmin);
        VectorAdd(origin, gEnt->r.maxs, gEnt->r.absmax);
    }

    // because movement is clipped an epsilon away from an actual edge,
    // we must fully check even when bounding boxes don't quite touch
    gEnt->r.absmin[0] -= 1;
    gEnt->r.absmin[1] -= 1;
    gEnt->r.absmin[2] -= 1;
    gEnt->r.absmax[0] += 1;
    gEnt->r.absmax[1] += 1;
    gEnt->r.absmax[2] += 1;

    // link to PVS leafs
    ent->numClusters = 0;
    ent->manyClusters = false;
    ent->areanum = -1;
    ent->areanum2 = -1;

    // get all leafs, including solids: the list grown until it holds them all
    while ((num_leafs = CM_BoxLeafnums(gEnt->r.absmin, gEnt->r.absmax, leafs.data(), static_cast<int>(leafs.size()), &lastLeaf)) ==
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
        if (area != -1) {
            // doors may legally straggle two areas,
            // but nothing should evern need more than that
            if (ent->areanum != -1 && ent->areanum != area) {
                if (ent->areanum2 != -1 && ent->areanum2 != area && sv.state == serverState_t::SS_LOADING) {
                    Q_DPrintln("Object {} touching 3 areas at {:f} {:f} {:f}", gEnt->s.number, gEnt->r.absmin[0], gEnt->r.absmin[1], gEnt->r.absmin[2]);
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

    gEnt->r.linkcount++;

    // link it in at the first world sector node that the ent's box crosses
    s_sectors.Link(ent - sv.svEntities,
                   {.mins = {gEnt->r.absmin[0], gEnt->r.absmin[1], gEnt->r.absmin[2]}, .maxs = {gEnt->r.absmax[0], gEnt->r.absmax[1], gEnt->r.absmax[2]}});

    gEnt->r.linked = true;
}

/*
============================================================================

AREA QUERY

Fills in a list of all entities who's absmin / absmax intersects the given
bounds.  This does NOT mean that they actually touch in the case of bmodels.
============================================================================
*/

/*
================
SV_AreaEntities
================
*/
int SV_AreaEntities(const vec3_t mins, const vec3_t maxs, int* entityList, int maxcount)
{
    const collision::SectorQuery found =
        s_sectors.Query({.mins = {mins[0], mins[1], mins[2]}, .maxs = {maxs[0], maxs[1], maxs[2]}}, std::span(entityList, static_cast<std::size_t>(maxcount)));
    if (found.full) {
        Q_DPrintln("SV_AreaEntities: MAXCOUNT");
    }
    return found.count;
}

//===========================================================================

typedef struct moveclip_s {
    vec3_t boxmins, boxmaxs; // enclose the test object along entire move
    const float* mins;
    const float* maxs; // size of the moving object
                       /*
                       Ghoul2 Insert Start
                       */
    vec3_t start;

    vec3_t end;

    int passEntityNum;
    contentsFlags_t contentmask;
    contentsFlags_t startContents; // of everything the box starts in, the world and the entities tested

    g2TraceFlags_t traceFlags;
    int useLod;
    trace_t trace; // make sure nothing goes under here for Ghoul2 collision purposes
    /*
    Ghoul2 Insert End
    */
} moveclip_t;

/*
====================
SV_ClipToEntity

====================
*/
void SV_ClipToEntity(trace_t* trace, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int entityNum, contentsFlags_t contentmask)
{
    sharedEntity_t* touch;
    clipHandle_t clipHandle;
    float *origin, *angles;

    touch = SV_GentityNum(entityNum);

    Com_Memset(trace, 0, sizeof(trace_t));

    // if it doesn't have any brushes of a type we
    // are looking for, ignore it
    if (!Any(contentmask & touch->r.contents)) {
        trace->fraction = 1.0;
        return;
    }

    // might intersect, so do an exact clip
    clipHandle = SV_ClipHandleForEntity(touch);

    origin = touch->r.currentOrigin;
    angles = touch->r.currentAngles;

    if (!touch->r.bmodel) {
        angles = vec3_origin; // boxes don't rotate
    }

    CM_TransformedBoxTrace(trace, (float*)start, (float*)end, (float*)mins, (float*)maxs, clipHandle, contentmask, origin, angles);

    if (trace->fraction < 1) {
        trace->entityNum = touch->s.number;
    }
}

/*
====================
SV_ClipMoveToEntities

====================
*/
#ifndef FINAL_BUILD
static float VectorDistance(vec3_t p1, vec3_t p2)
{
    vec3_t dir;

    VectorSubtract(p2, p1, dir);
    return VectorLength(dir);
}
#endif

static void SV_ClipMoveToEntities(moveclip_t* clip)
{
    static int touchlist[MAX_GENTITIES];
    int i, num;
    sharedEntity_t* touch;
    int passOwnerNum;
    trace_t trace, oldTrace = {0};
    clipHandle_t clipHandle;
    float *origin, *angles;
    int thisOwnerShared = 1;

    num = SV_AreaEntities(clip->boxmins, clip->boxmaxs, touchlist, MAX_GENTITIES);
    // in the order of their numbers, as the client tests them. The entity named: the one the box starts deepest in (a
    // contact at the start is the nearest), else the nearest hit; of the entities hit at the same fraction, the one
    // whose face holds the box's centre there; the lowest number only when the geometry does not part them
    // (an insertion sort for the short lists, about two entities on average, cheaper than std::sort's dispatch)
    constexpr int SHORT_LIST = 16;
    if (num > SHORT_LIST) {
        std::sort(touchlist, touchlist + num);
    }
    else {
        for (int k = 1; k < num; k++) {
            const int entity = touchlist[k];
            int j = k;
            for (; j > 0 && touchlist[j - 1] > entity; j--) {
                touchlist[j] = touchlist[j - 1];
            }
            touchlist[j] = entity;
        }
    }
    int startEntity = ENTITYNUM_NONE; // the entity the box starts deepest in
    double startDepth = 0;
    bool entityHit = false; // the trace's fraction and plane are an entity's
    bool bestHolds = false; // that entity's face holds the box's centre
    int oldStartEntity = ENTITYNUM_NONE;
    double oldStartDepth = 0;
    bool oldEntityHit = false;
    bool oldBestHolds = false;

    if (clip->passEntityNum != ENTITYNUM_NONE) {
        passOwnerNum = (SV_GentityNum(clip->passEntityNum))->r.ownerNum;
        if (passOwnerNum == ENTITYNUM_NONE) {
            passOwnerNum = -1;
        }
    }
    else {
        passOwnerNum = -1;
    }

    if (Any(SV_GentityNum(clip->passEntityNum)->r.svFlags & svFlags_t::SVF_OWNERNOTSHARED)) {
        thisOwnerShared = 0;
    }

    for (i = 0; i < num; i++) {
        touch = SV_GentityNum(touchlist[i]);

        // see if we should ignore this entity
        if (clip->passEntityNum != ENTITYNUM_NONE) {
            if (touchlist[i] == clip->passEntityNum) {
                continue; // don't clip against the pass entity
            }
            if (touch->r.ownerNum == clip->passEntityNum) {
                if (Any(touch->r.svFlags & svFlags_t::SVF_OWNERNOTSHARED)) {
                    if (clip->contentmask != (MASK_SHOT | contentsFlags_t::CONTENTS_LIGHTSABER) &&
                        clip->contentmask != (MASK_SHOT)) { // it's not a laser hitting the other "missile", don't care then
                        continue;
                    }
                }
                else {
                    continue; // don't clip against own missiles
                }
            }
            if (touch->r.ownerNum == passOwnerNum && !Any(touch->r.svFlags & svFlags_t::SVF_OWNERNOTSHARED) && thisOwnerShared) {
                continue; // don't clip against other missiles from our owner
            }

            if (touch->s.eType == entityType_t::ET_MISSILE && !Any(touch->r.svFlags & svFlags_t::SVF_OWNERNOTSHARED) &&
                touch->r.ownerNum == passOwnerNum) { // blah, hack
                continue;
            }
        }

        // if it doesn't have any brushes of a type we
        // are looking for, ignore it
        if (!Any(clip->contentmask & touch->r.contents)) {
            continue;
        }

        if ((clip->contentmask == (MASK_SHOT | contentsFlags_t::CONTENTS_LIGHTSABER) || clip->contentmask == MASK_SHOT) &&
            (!Any(touch->r.contents & contentsFlags_t::CONTENTS_TRANSLUCENT) && Any(touch->r.contents & contentsFlags_t::CONTENTS_NOSHOT))) {
            continue;
        }

        // might intersect, so do an exact clip
        clipHandle = SV_ClipHandleForEntity(touch);

        origin = touch->r.currentOrigin;
        angles = touch->r.currentAngles;

        if (!touch->r.bmodel) {
            angles = vec3_origin; // boxes don't rotate
        }

        traceDetails_t details;
        CM_TransformedBoxTrace(&trace, (float*)clip->start, (float*)clip->end, (float*)clip->mins, (float*)clip->maxs, clipHandle, clip->contentmask, origin,
                               angles, &details);
        // no entity unless its box is hit or holds the start, below: the Ghoul2 test is only for an entity whose box was hit
        trace.entityNum = ENTITYNUM_NONE;

        // the contents of every entity the box starts in, and the one it starts deepest in, whatever the order they are
        // tested in; once the box is all in solid, nothing else of the trace can change
        clip->startContents |= details.startContents;
        const int startEntityBefore = startEntity;
        const double startDepthBefore = startDepth;
        if (trace.startsolid && (startEntity == ENTITYNUM_NONE || details.startDepth > startDepth)) {
            startEntity = touch->s.number;
            startDepth = details.startDepth;
        }
        if (clip->trace.allsolid) {
            continue;
        }

        if (Any(clip->traceFlags & g2TraceFlags_t::G2TRFLAG_DOGHOULTRACE)) { // keep these older variables around for a bit, incase we need to replace them in
                                                                             // the Ghoul2 Collision check
            oldTrace = clip->trace;
            oldStartEntity = startEntityBefore;
            oldStartDepth = startDepthBefore;
            oldEntityHit = entityHit;
            oldBestHolds = bestHolds;
        }

        if (trace.allsolid) {
            clip->trace.allsolid = true;
            trace.entityNum = touch->s.number;
        }
        else if (trace.startsolid) {
            clip->trace.startsolid = true;
            trace.entityNum = touch->s.number;

            // rww - added this because we want to get the number of an ent even if our trace starts inside it.
            clip->trace.entityNum = touch->s.number;
        }

        // nearer, or at the same place with its face holding the box's centre where the nearest entity's does not
        const bool nearer = trace.fraction < clip->trace.fraction;
        const bool heldTie = !nearer && entityHit && trace.fraction < 1 && trace.fraction == clip->trace.fraction && details.faceHolds && !bestHolds;
        if (nearer || heldTie) {
            byte oldStart;

            // make sure we keep a startsolid from a previous trace
            oldStart = clip->trace.startsolid;

            trace.entityNum = touch->s.number;
            clip->trace = trace;
            clip->trace.startsolid = (bool)((unsigned)clip->trace.startsolid | (unsigned)oldStart);
            entityHit = true;
            bestHolds = details.faceHolds;
        }
/*
Ghoul2 Insert Start
*/
#if 0
		// decide if we should do the ghoul2 collision detection right here
		if ((trace.entityNum == touch->s.number) && Any(clip->traceFlags))
		{
			// do we actually have a ghoul2 model here?
			if (touch->s.ghoul2)
			{
				int			oldTraceRecSize = 0;
				int			newTraceRecSize = 0;
				int			z;

				// we have to do this because sometimes you may hit a model's bounding box, but not actually penetrate the Ghoul2 Models polygons
				// this is, needless to say, not good. So we must check to see if we did actually hit the model, and if not, reset the trace stuff
				// to what it was to begin with

				// set our trace record size
				for (z=0;z<MAX_G2_COLLISIONS;z++)
				{
					if (clip->trace.G2CollisionMap[z].mEntityNum != -1)
					{
						oldTraceRecSize++;
					}
				}

				G2API_CollisionDetect(&clip->trace.G2CollisionMap[0], *((CGhoul2Info_v *)touch->s.ghoul2),
					touch->s.angles, touch->s.origin, sv.time, touch->s.number, clip->start, clip->end, touch->s.modelScale, G2VertSpaceServer, clip->traceFlags, clip->useLod);

				// set our new trace record size

				for (z=0;z<MAX_G2_COLLISIONS;z++)
				{
					if (clip->trace.G2CollisionMap[z].mEntityNum != -1)
					{
						newTraceRecSize++;
					}
				}

				// did we actually touch this model? If not, lets reset this ent as being hit..
				if (newTraceRecSize == oldTraceRecSize)
				{
					clip->trace = oldTrace;
				}
			}
		}
#else
        // rww - since this is multiplayer and we don't have the luxury of violating networking rules in horrible ways,
        // this must be done somewhat differently.
        if (Any(clip->traceFlags & g2TraceFlags_t::G2TRFLAG_DOGHOULTRACE) && trace.entityNum == touch->s.number && touch->ghoul2 &&
            (Any(clip->traceFlags & g2TraceFlags_t::G2TRFLAG_HITCORPSES) ||
             !Any(touch->s.eFlags & entityFlags_t::EF_DEAD))) { // standard behavior will be to ignore g2 col on dead ents, but if traceFlags is set to allow,
                                                                // then we'll try g2 col on EF_DEAD people too.
            static G2Trace_t G2Trace;
            vec3_t angles;
            float fRadius = 0.0f;
            int tN = 0;
            int bestTr = -1;

            if (clip->mins[0] || clip->maxs[0]) {
                fRadius = (clip->maxs[0] - clip->mins[0]) / 2.0f;
            }

            if (Any(clip->traceFlags & g2TraceFlags_t::G2TRFLAG_THICK)) { // if using this flag, make sure it's at least 1.0f
                if (fRadius < 1.0f) {
                    fRadius = 1.0f;
                }
            }

            memset(&G2Trace, 0, sizeof(G2Trace));
            while (tN < MAX_G2_COLLISIONS) {
                G2Trace[tN].mEntityNum = -1;
                tN++;
            }

            if (touch->s.number < MAX_CLIENTS) {
                VectorCopy(touch->s.apos.trBase, angles);
            }
            else {
                VectorCopy(touch->r.currentAngles, angles);
            }
            angles[ROLL] = angles[PITCH] = 0;

            // I would think that you could trace from trace.endpos instead of clip->start, but that causes it to miss sometimes.. Not sure what it's off, but
            // if it could be done like that, it would probably be faster.
#ifndef FINAL_BUILD
            if (sv_showghoultraces->integer) {
                Q_Println("Ghoul2 trace   lod={:1}   length={:6.0f}   to {}", clip->useLod, VectorDistance(clip->start, clip->end),
                          re->G2API_GetModelName(*(CGhoul2Info_v*)touch->ghoul2, 0));
            }
#endif

            if (com_optvehtrace && com_optvehtrace->integer && touch->s.eType == entityType_t::ET_NPC && touch->s.NPC_class == class_t::CLASS_VEHICLE &&
                touch->m_pVehicle) { // for vehicles cache the transform data.
                re->G2API_CollisionDetectCache(G2Trace, *((CGhoul2Info_v*)touch->ghoul2), angles, touch->r.currentOrigin, sv.time, touch->s.number, clip->start,
                                               clip->end, touch->modelScale, G2VertSpaceServer, 0, clip->useLod, fRadius);
            }
            else {
                re->G2API_CollisionDetect(G2Trace, *((CGhoul2Info_v*)touch->ghoul2), angles, touch->r.currentOrigin, sv.time, touch->s.number, clip->start,
                                          clip->end, touch->modelScale, G2VertSpaceServer, 0, clip->useLod, fRadius);
            }

            tN = 0;
            while (tN < MAX_G2_COLLISIONS) {
                if (G2Trace[tN].mEntityNum == touch->s.number) { // ok, valid
                    bestTr = tN;
                    break;
                }
                else if (G2Trace[tN].mEntityNum == -1) { // there should not be any after the first -1
                    break;
                }
                tN++;
            }

            if (bestTr == -1) { // Well then, put the trace back to the old one.
                clip->trace = oldTrace;
                startEntity = oldStartEntity;
                startDepth = oldStartDepth;
                entityHit = oldEntityHit;
                bestHolds = oldBestHolds;
            }
            else if (G2Trace[bestTr].mFraction >= oldTrace.fraction) {
                // the model's contact no nearer than what the trace had before this entity: that stays
                clip->trace = oldTrace;
                startEntity = oldStartEntity;
                startDepth = oldStartDepth;
                entityHit = oldEntityHit;
                bestHolds = oldBestHolds;
            }
            else { // Otherwise, set the endpos/normal/etc. to the model location hit instead of leaving it out in space.
                VectorCopy(G2Trace[bestTr].mCollisionPosition, clip->trace.endpos);
                VectorCopy(G2Trace[bestTr].mCollisionNormal, clip->trace.plane.normal);
                // the whole result the model's contact: its fraction and its plane, through the point hit
                clip->trace.fraction = G2Trace[bestTr].mFraction;
                clip->trace.plane.dist = DotProduct(clip->trace.plane.normal, clip->trace.endpos);
                clip->trace.plane.type = PlaneTypeForNormal(clip->trace.plane.normal);
                SetPlaneSignbits(&clip->trace.plane);

                if (Any(clip->traceFlags &
                        g2TraceFlags_t::G2TRFLAG_GETSURFINDEX)) { // we have requested that surfaceFlags be stomped over with the g2 hit surface index.
                    if (clip->trace.entityNum == G2Trace[bestTr].mEntityNum) {
                        Trace_SetG2SurfaceIndex(clip->trace, G2Trace[bestTr].mSurfaceIndex);
                    }
                }
            }
        }
#endif
        /*
        Ghoul2 Insert End
        */
    }

    // rww - we want to get the number of an ent even if our trace starts inside it: the one it starts deepest in
    if (startEntity != ENTITYNUM_NONE) {
        clip->trace.entityNum = startEntity;
    }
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
void SV_Trace(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, contentsFlags_t contentmask,
              g2TraceFlags_t traceFlags, int useLod)
{
    /*
    Ghoul2 Insert End
    */
    moveclip_t clip;
    int i;

    if (!mins) {
        mins = vec3_origin;
    }
    if (!maxs) {
        maxs = vec3_origin;
    }

    Com_Memset(&clip, 0, sizeof(moveclip_t));

    // clip to world
    CM_BoxTrace(&clip.trace, start, end, mins, maxs, 0, contentmask, &clip.startContents);
    clip.trace.entityNum = clip.trace.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    if (clip.trace.fraction == 0) {
        *results = clip.trace;
        return; // blocked immediately by the world
    }

    clip.contentmask = contentmask;
    /*
    Ghoul2 Insert Start
    */
    VectorCopy(start, clip.start);
    clip.traceFlags = traceFlags;
    clip.useLod = useLod;
    /*
    Ghoul2 Insert End
    */
    //	VectorCopy( clip.trace.endpos, clip.end );
    VectorCopy(end, clip.end);
    clip.mins = mins;
    clip.maxs = maxs;
    clip.passEntityNum = passEntityNum;

    // create the bounding box of the entire move
    // we can limit it to the part of the move not
    // already clipped off by the world, which can be
    // a significant savings for line of sight and shot traces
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
}

/*
=============
SV_PointContents
=============
*/
contentsFlags_t SV_PointContents(const vec3_t p, int passEntityNum)
{
    int touch[MAX_GENTITIES];
    sharedEntity_t* hit;
    int i, num;
    contentsFlags_t contents, c2;
    clipHandle_t clipHandle;

    // get base contents from world
    contents = CM_PointContents(p, 0);

    // or in contents from all the other entities
    num = SV_AreaEntities(p, p, touch, MAX_GENTITIES);

    for (i = 0; i < num; i++) {
        if (touch[i] == passEntityNum) {
            continue;
        }
        hit = SV_GentityNum(touch[i]);
        // might intersect, so do an exact clip
        clipHandle = SV_ClipHandleForEntity(hit);

        c2 = CM_TransformedPointContents(p, clipHandle, hit->r.currentOrigin, hit->r.currentAngles);

        contents |= c2;
    }

    return contents;
}
