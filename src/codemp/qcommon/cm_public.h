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

#pragma once

#include "q_shared.h"
#include "qfiles.h"

#include <cstdint>
#include <span>

// the engine's collision: src/shared/collision/engine/cm_engine.cpp, over the collision library

void CM_LoadMap(const char* name, bool clientload, int* checksum);

void CM_ClearMap(void);
clipHandle_t CM_InlineModel(int index); // 0 = world, 1 + are bmodels
clipHandle_t CM_TempBoxModel(const vec3_t mins, const vec3_t maxs);
// the same with the contents of the entity it stands for (the box above: CONTENTS_BODY, as Quake 3 gave every box)
clipHandle_t CM_TempBoxModel(const vec3_t mins, const vec3_t maxs, contentsFlags_t contents);

void CM_ModelBounds(clipHandle_t model, vec3_t mins, vec3_t maxs);

int CM_NumInlineModels(void);
char* CM_EntityString(void);

// returns an ORed contents mask
contentsFlags_t CM_PointContents(const vec3_t p, clipHandle_t model);
contentsFlags_t CM_TransformedPointContents(const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles);

void CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, contentsFlags_t brushmask);
void CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                            contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles);
// the same, for a caller that merges several traces: the world's trace with the contents of everything the box starts
// in, which the trace's contents hold with those of what it hits; an entity's with what the trace tells besides
// trace_t (traceDetails_t: those contents, the hit's face test, how deep the box starts)
void CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, contentsFlags_t brushmask,
                 contentsFlags_t* startContents);
void CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                            contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles, traceDetails_t* details);

const byte* CM_ClusterPVS(int cluster);
// the same row of the visible set, with the bytes that follow it to the end of the map's visibility
std::span<const std::uint8_t> CM_ClusterVisibility(int cluster);

int CM_PointLeafnum(const vec3_t p);

// only returns non-solid leafs
// overflow if return listsize and if *lastLeaf != list[listsize-1]
int CM_BoxLeafnums(const vec3_t mins, const vec3_t maxs, int* boxList, int listsize, int* lastLeaf);
// rwwRMG - changed to boxList to not conflict with list type

int CM_LeafCluster(int leafnum);
int CM_LeafArea(int leafnum);

void CM_AdjustAreaPortalState(int area1, int area2, bool open);
bool CM_AreasConnected(int area1, int area2);

int CM_WriteAreaBits(byte* buffer, int area);

// a brush model the renderer draws in the scene, where it draws it
struct debugDrawModel_t {
    int inlineModel; // its number in its file: "*1" is the world's model 1, "*2-1" the second sub-BSP's model 1
    int subBsp;      // 0: the world's file; k: the k-th map misc_bsp placed
    vec3_t origin;
    matrix3_t axis;
};

// what the renderer gives the debug drawing at each view while r_debugSurface is set: the view, the brush models it
// draws, and how to draw
struct debugDrawView_t {
    int value; // r_debugSurface's
    vec3_t origin;
    vec3_t forward;
    const debugDrawModel_t* models;
    int numModels;
    void (*polygon)(int color, int numPoints, float* points); // the bots' areas: a colour of three bits
    // a colour is red, green, blue; a face is filled, hidden by what is in front of it, outlined
    void (*face)(const float* color, int numPoints, const float* points);
    void (*line)(const float* color, const float* from, const float* to, bool depthTest);
};

// the debug drawing the renderer asks for: the collision around the view with r_debugSurface 1 (its polygons built
// when it is turned on, the modules' traces recorded meanwhile), the bots' areas with 2 and above
void CM_DrawDebugSurface(const debugDrawView_t* view);
// the collision's debug drawing turned off: its polygons and traces freed, the modules' traces no longer recorded
void CM_FreeDebugSurface();
// whether the modules' traces are recorded: a module loaded again records its traces from its start
bool CM_DebugRecordsTraces();
// a trace the cgame or the game asked for, recorded while the collision's debug drawing is on: from start to where
// it stopped
void CM_DebugRecordTrace(const trace_t* trace, const vec3_t start, const vec3_t mins, const vec3_t maxs);

// the maps placed in the world by misc_bsp, each its own clip map; their models' handles follow the world's
int CM_LoadSubBSP(const char* name, bool clientload);
int CM_FindSubBSP(int modelIndex);
char* CM_SubBSPEntityString(int index);
contentsFlags_t CM_ModelContents(clipHandle_t model, int subBSPIndex);

// the map's file kept for the renderer after the load, which frees it once read (CM_GetCachedMapDiskImage), freed when
// the memory runs short; true when something was freed
extern void* gpvCachedMapDiskImage;
extern bool gbUsingCachedMapDataRightNow;
bool CM_DeleteCachedMap(bool bGuaranteedOkToDelete);
