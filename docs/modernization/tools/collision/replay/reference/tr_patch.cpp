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

// tr_patch.cpp -- the multiplayer renderer's subdivision of the curved patches and its stitching of neighbouring ones
// (src/codemp/rd-vanilla/tr_curve.cpp and tr_bsp.cpp), its functions copied as they are; before them the types they
// use, defined as the renderer defines them, and MakeMeshNormals left empty (a normal moves no point); after them the
// replay's driver, every patch of a map's file subdivided and the drawn ones stitched as the renderer loads a world:
// what the library's patches are checked against.

#include "tr_patch.h"

#include <qcommon/qcommon.h>
#include <qcommon/qfiles.h>
#include <shared/collision/bsp_file.h>
#include <shared/qcommon/q_renderer.h>

#include <cstring>

namespace {

inline constexpr int MAX_GRID_SIZE = 65; // max dimensions of a grid mesh in memory

enum class surfaceType_t {
    SF_BAD,
    SF_SKIP, // ignore
    SF_GRID,
};

typedef struct srfGridMesh_s {
    surfaceType_t surfaceType;

    // dynamic lighting information
    int dlightBits;

    // culling information
    vec3_t meshBounds[2];
    vec3_t localOrigin;
    float meshRadius;

    // lod information, which may be different
    // than the culling information to allow for
    // groups of curves that LOD as a unit
    vec3_t lodOrigin;
    float lodRadius;
    int lodFixed;
    int lodStitched;

    // vertexes
    int width, height;
    float* widthLodError;
    float* heightLodError;
    drawVert_t verts[1]; // variable sized
} srfGridMesh_t;

struct msurface_t {
    surfaceType_t* data;
};

struct world_t {
    int numsurfaces;
    msurface_t* surfaces;
};

// r_subdivisions at its default, set by the driver
cvar_t subdivisions{};
cvar_t* r_subdivisions = &subdivisions;

// the normals are not compared: no point moves
void MakeMeshNormals(int, int, drawVert_t[MAX_GRID_SIZE][MAX_GRID_SIZE]) {}

// ---- copied from src/codemp/rd-vanilla/tr_curve.cpp and tr_bsp.cpp ----

/*
============
LerpDrawVert
============
*/
static void LerpDrawVert(drawVert_t* a, drawVert_t* b, drawVert_t* out)
{
    int k;

    out->xyz[0] = 0.5 * (a->xyz[0] + b->xyz[0]);
    out->xyz[1] = 0.5 * (a->xyz[1] + b->xyz[1]);
    out->xyz[2] = 0.5 * (a->xyz[2] + b->xyz[2]);

    out->st[0] = 0.5 * (a->st[0] + b->st[0]);
    out->st[1] = 0.5 * (a->st[1] + b->st[1]);

    out->normal[0] = 0.5 * (a->normal[0] + b->normal[0]);
    out->normal[1] = 0.5 * (a->normal[1] + b->normal[1]);
    out->normal[2] = 0.5 * (a->normal[2] + b->normal[2]);

    for (k = 0; k < MAXLIGHTMAPS; k++) {
        out->lightmap[k][0] = 0.5 * (a->lightmap[k][0] + b->lightmap[k][0]);
        out->lightmap[k][1] = 0.5 * (a->lightmap[k][1] + b->lightmap[k][1]);

        out->color[k][0] = (a->color[k][0] + b->color[k][0]) >> 1;
        out->color[k][1] = (a->color[k][1] + b->color[k][1]) >> 1;
        out->color[k][2] = (a->color[k][2] + b->color[k][2]) >> 1;
        out->color[k][3] = (a->color[k][3] + b->color[k][3]) >> 1;
    }
}

/*
============
Transpose
============
*/
static void Transpose(int width, int height, drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE])
{
    int i, j;
    drawVert_t temp;

    if (width > height) {
        for (i = 0; i < height; i++) {
            for (j = i + 1; j < width; j++) {
                if (j < height) {
                    // swap the value
                    temp = ctrl[j][i];
                    ctrl[j][i] = ctrl[i][j];
                    ctrl[i][j] = temp;
                }
                else {
                    // just copy
                    ctrl[j][i] = ctrl[i][j];
                }
            }
        }
    }
    else {
        for (i = 0; i < width; i++) {
            for (j = i + 1; j < height; j++) {
                if (j < width) {
                    // swap the value
                    temp = ctrl[i][j];
                    ctrl[i][j] = ctrl[j][i];
                    ctrl[j][i] = temp;
                }
                else {
                    // just copy
                    ctrl[i][j] = ctrl[j][i];
                }
            }
        }
    }
}

/*
============
InvertCtrl
============
*/
static void InvertCtrl(int width, int height, drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE])
{
    int i, j;
    drawVert_t temp;

    for (i = 0; i < height; i++) {
        for (j = 0; j < width / 2; j++) {
            temp = ctrl[i][j];
            ctrl[i][j] = ctrl[i][width - 1 - j];
            ctrl[i][width - 1 - j] = temp;
        }
    }
}

/*
=================
InvertErrorTable
=================
*/
static void InvertErrorTable(float errorTable[2][MAX_GRID_SIZE], int width, int height)
{
    int i;
    float copy[2][MAX_GRID_SIZE];

    memcpy(copy, errorTable, sizeof(copy));

    for (i = 0; i < width; i++) {
        errorTable[1][i] = copy[0][i]; //[width-1-i];
    }

    for (i = 0; i < height; i++) {
        errorTable[0][i] = copy[1][height - 1 - i];
    }
}

/*
==================
PutPointsOnCurve
==================
*/
static void PutPointsOnCurve(drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE], int width, int height)
{
    int i, j;
    drawVert_t prev, next;

    for (i = 0; i < width; i++) {
        for (j = 1; j < height; j += 2) {
            LerpDrawVert(&ctrl[j][i], &ctrl[j + 1][i], &prev);
            LerpDrawVert(&ctrl[j][i], &ctrl[j - 1][i], &next);
            LerpDrawVert(&prev, &next, &ctrl[j][i]);
        }
    }

    for (j = 0; j < height; j++) {
        for (i = 1; i < width; i += 2) {
            LerpDrawVert(&ctrl[j][i], &ctrl[j][i + 1], &prev);
            LerpDrawVert(&ctrl[j][i], &ctrl[j][i - 1], &next);
            LerpDrawVert(&prev, &next, &ctrl[j][i]);
        }
    }
}

/*
=================
R_CreateSurfaceGridMesh
=================
*/
srfGridMesh_t* R_CreateSurfaceGridMesh(int width, int height, drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE], float errorTable[2][MAX_GRID_SIZE])
{
    int i, j, size;
    drawVert_t* vert;
    vec3_t tmpVec;
    srfGridMesh_t* grid;

    // copy the results out to a grid
    size = (width * height - 1) * sizeof(drawVert_t) + sizeof(*grid);

    grid = (struct srfGridMesh_s*)/*Hunk_Alloc*/ Z_Malloc(size, memtag::TAG_GRIDMESH, false);
    memset(grid, 0, size);

    grid->widthLodError = (float*)/*Hunk_Alloc*/ Z_Malloc(width * 4, memtag::TAG_GRIDMESH, false);
    memcpy(grid->widthLodError, errorTable[0], width * 4);

    grid->heightLodError = (float*)/*Hunk_Alloc*/ Z_Malloc(height * 4, memtag::TAG_GRIDMESH, false);
    memcpy(grid->heightLodError, errorTable[1], height * 4);

    grid->width = width;
    grid->height = height;
    grid->surfaceType = surfaceType_t::SF_GRID;
    ClearBounds(grid->meshBounds[0], grid->meshBounds[1]);
    for (i = 0; i < width; i++) {
        for (j = 0; j < height; j++) {
            vert = &grid->verts[j * width + i];
            *vert = ctrl[j][i];
            AddPointToBounds(vert->xyz, grid->meshBounds[0], grid->meshBounds[1]);
        }
    }

    // compute local origin and bounds
    VectorAdd(grid->meshBounds[0], grid->meshBounds[1], grid->localOrigin);
    VectorScale(grid->localOrigin, 0.5f, grid->localOrigin);
    VectorSubtract(grid->meshBounds[0], grid->localOrigin, tmpVec);
    grid->meshRadius = VectorLength(tmpVec);

    VectorCopy(grid->localOrigin, grid->lodOrigin);
    grid->lodRadius = grid->meshRadius;
    //
    return grid;
}

/*
=================
R_FreeSurfaceGridMesh
=================
*/
void R_FreeSurfaceGridMesh(srfGridMesh_t* grid)
{
    Z_Free(grid->widthLodError);
    Z_Free(grid->heightLodError);
    Z_Free(grid);
}

/*
=================
R_SubdividePatchToGrid
=================
*/
srfGridMesh_t* R_SubdividePatchToGrid(int width, int height, drawVert_t points[MAX_PATCH_SIZE * MAX_PATCH_SIZE])
{
    int i, j, k, l;
    drawVert_t prev, next, mid;
    float len, maxLen;
    int dir;
    int t;
    drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE];
    float errorTable[2][MAX_GRID_SIZE];

    for (i = 0; i < width; i++) {
        for (j = 0; j < height; j++) {
            ctrl[j][i] = points[j * width + i];
        }
    }

    for (dir = 0; dir < 2; dir++) {

        for (j = 0; j < MAX_GRID_SIZE; j++) {
            errorTable[dir][j] = 0;
        }

        // horizontal subdivisions
        for (j = 0; j + 2 < width; j += 2) {
            // check subdivided midpoints against control points

            // FIXME: also check midpoints of adjacent patches against the control points
            // this would basically stitch all patches in the same LOD group together.

            maxLen = 0;
            for (i = 0; i < height; i++) {
                vec3_t midxyz;
                vec3_t dir;
                vec3_t projected;
                float d;

                // calculate the point on the curve
                for (l = 0; l < 3; l++) {
                    midxyz[l] = (ctrl[i][j].xyz[l] + ctrl[i][j + 1].xyz[l] * 2 + ctrl[i][j + 2].xyz[l]) * 0.25f;
                }

                // see how far off the line it is
                // using dist-from-line will not account for internal
                // texture warping, but it gives a lot less polygons than
                // dist-from-midpoint
                VectorSubtract(midxyz, ctrl[i][j].xyz, midxyz);
                VectorSubtract(ctrl[i][j + 2].xyz, ctrl[i][j].xyz, dir);
                VectorNormalize(dir);

                d = DotProduct(midxyz, dir);
                VectorScale(dir, d, projected);
                VectorSubtract(midxyz, projected, midxyz);
                len = VectorLengthSquared(midxyz); // we will do the sqrt later

                if (len > maxLen) {
                    maxLen = len;
                }
            }

            maxLen = Q_sqrt(maxLen);
            // if all the points are on the lines, remove the entire columns
            if (maxLen < 0.1f) {
                errorTable[dir][j + 1] = 999;
                continue;
            }

            // see if we want to insert subdivided columns
            if (width + 2 > MAX_GRID_SIZE) {
                errorTable[dir][j + 1] = 1.0f / maxLen;
                continue; // can't subdivide any more
            }

            if (maxLen <= r_subdivisions->value) {
                errorTable[dir][j + 1] = 1.0f / maxLen;
                continue; // didn't need subdivision
            }

            errorTable[dir][j + 2] = 1.0f / maxLen;

            // insert two columns and replace the peak
            width += 2;
            for (i = 0; i < height; i++) {
                LerpDrawVert(&ctrl[i][j], &ctrl[i][j + 1], &prev);
                LerpDrawVert(&ctrl[i][j + 1], &ctrl[i][j + 2], &next);
                LerpDrawVert(&prev, &next, &mid);

                for (k = width - 1; k > j + 3; k--) {
                    ctrl[i][k] = ctrl[i][k - 2];
                }
                ctrl[i][j + 1] = prev;
                ctrl[i][j + 2] = mid;
                ctrl[i][j + 3] = next;
            }

            // back up and recheck this set again, it may need more subdivision
            j -= 2;
        }

        Transpose(width, height, ctrl);
        t = width;
        width = height;
        height = t;
    }

    // put all the aproximating points on the curve
    PutPointsOnCurve(ctrl, width, height);

    // cull out any rows or columns that are colinear
    for (i = 1; i < width - 1; i++) {
        if (errorTable[0][i] != 999) {
            continue;
        }
        for (j = i + 1; j < width; j++) {
            for (k = 0; k < height; k++) {
                ctrl[k][j - 1] = ctrl[k][j];
            }
            errorTable[0][j - 1] = errorTable[0][j];
        }
        width--;
    }

    for (i = 1; i < height - 1; i++) {
        if (errorTable[1][i] != 999) {
            continue;
        }
        for (j = i + 1; j < height; j++) {
            for (k = 0; k < width; k++) {
                ctrl[j - 1][k] = ctrl[j][k];
            }
            errorTable[1][j - 1] = errorTable[1][j];
        }
        height--;
    }

#if 1
    // flip for longest tristrips as an optimization
    // the results should be visually identical with or
    // without this step
    if (height > width) {
        Transpose(width, height, ctrl);
        InvertErrorTable(errorTable, width, height);
        t = width;
        width = height;
        height = t;
        InvertCtrl(width, height, ctrl);
    }
#endif

    // calculate normals
    MakeMeshNormals(width, height, ctrl);

    return R_CreateSurfaceGridMesh(width, height, ctrl, errorTable);
}

/*
===============
R_GridInsertColumn
===============
*/
srfGridMesh_t* R_GridInsertColumn(srfGridMesh_t* grid, int column, int row, vec3_t point, float loderror)
{
    int i, j;
    int width, height, oldwidth;
    drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE];
    float errorTable[2][MAX_GRID_SIZE];
    float lodRadius;
    vec3_t lodOrigin;

    oldwidth = 0;
    width = grid->width + 1;
    if (width > MAX_GRID_SIZE)
        return nullptr;
    height = grid->height;
    for (i = 0; i < width; i++) {
        if (i == column) {
            // insert new column
            for (j = 0; j < grid->height; j++) {
                LerpDrawVert(&grid->verts[j * grid->width + i - 1], &grid->verts[j * grid->width + i], &ctrl[j][i]);
                if (j == row)
                    VectorCopy(point, ctrl[j][i].xyz);
            }
            errorTable[0][i] = loderror;
            continue;
        }
        errorTable[0][i] = grid->widthLodError[oldwidth];
        for (j = 0; j < grid->height; j++) {
            ctrl[j][i] = grid->verts[j * grid->width + oldwidth];
        }
        oldwidth++;
    }
    for (j = 0; j < grid->height; j++) {
        errorTable[1][j] = grid->heightLodError[j];
    }
    // put all the aproximating points on the curve
    // PutPointsOnCurve( ctrl, width, height );
    // calculate normals
    MakeMeshNormals(width, height, ctrl);

    VectorCopy(grid->lodOrigin, lodOrigin);
    lodRadius = grid->lodRadius;
    // free the old grid
    R_FreeSurfaceGridMesh(grid);
    // create a new grid
    grid = R_CreateSurfaceGridMesh(width, height, ctrl, errorTable);
    grid->lodRadius = lodRadius;
    VectorCopy(lodOrigin, grid->lodOrigin);
    return grid;
}

/*
===============
R_GridInsertRow
===============
*/
srfGridMesh_t* R_GridInsertRow(srfGridMesh_t* grid, int row, int column, vec3_t point, float loderror)
{
    int i, j;
    int width, height, oldheight;
    drawVert_t ctrl[MAX_GRID_SIZE][MAX_GRID_SIZE];
    float errorTable[2][MAX_GRID_SIZE];
    float lodRadius;
    vec3_t lodOrigin;

    oldheight = 0;
    width = grid->width;
    height = grid->height + 1;
    if (height > MAX_GRID_SIZE)
        return nullptr;
    for (i = 0; i < height; i++) {
        if (i == row) {
            // insert new row
            for (j = 0; j < grid->width; j++) {
                LerpDrawVert(&grid->verts[(i - 1) * grid->width + j], &grid->verts[i * grid->width + j], &ctrl[i][j]);
                if (j == column)
                    VectorCopy(point, ctrl[i][j].xyz);
            }
            errorTable[1][i] = loderror;
            continue;
        }
        errorTable[1][i] = grid->heightLodError[oldheight];
        for (j = 0; j < grid->width; j++) {
            ctrl[i][j] = grid->verts[oldheight * grid->width + j];
        }
        oldheight++;
    }
    for (j = 0; j < grid->width; j++) {
        errorTable[0][j] = grid->widthLodError[j];
    }
    // put all the aproximating points on the curve
    // PutPointsOnCurve( ctrl, width, height );
    // calculate normals
    MakeMeshNormals(width, height, ctrl);

    VectorCopy(grid->lodOrigin, lodOrigin);
    lodRadius = grid->lodRadius;
    // free the old grid
    R_FreeSurfaceGridMesh(grid);
    // create a new grid
    grid = R_CreateSurfaceGridMesh(width, height, ctrl, errorTable);
    grid->lodRadius = lodRadius;
    VectorCopy(lodOrigin, grid->lodOrigin);
    return grid;
}

/*
=================
R_MergedWidthPoints

returns true if there are grid points merged on a width edge
=================
*/
int R_MergedWidthPoints(srfGridMesh_t* grid, int offset)
{
    int i, j;

    for (i = 1; i < grid->width - 1; i++) {
        for (j = i + 1; j < grid->width - 1; j++) {
            if (Q_fabs(grid->verts[i + offset].xyz[0] - grid->verts[j + offset].xyz[0]) > .1)
                continue;
            if (Q_fabs(grid->verts[i + offset].xyz[1] - grid->verts[j + offset].xyz[1]) > .1)
                continue;
            if (Q_fabs(grid->verts[i + offset].xyz[2] - grid->verts[j + offset].xyz[2]) > .1)
                continue;
            return true;
        }
    }
    return false;
}

/*
=================
R_MergedHeightPoints

returns true if there are grid points merged on a height edge
=================
*/
int R_MergedHeightPoints(srfGridMesh_t* grid, int offset)
{
    int i, j;

    for (i = 1; i < grid->height - 1; i++) {
        for (j = i + 1; j < grid->height - 1; j++) {
            if (Q_fabs(grid->verts[grid->width * i + offset].xyz[0] - grid->verts[grid->width * j + offset].xyz[0]) > .1)
                continue;
            if (Q_fabs(grid->verts[grid->width * i + offset].xyz[1] - grid->verts[grid->width * j + offset].xyz[1]) > .1)
                continue;
            if (Q_fabs(grid->verts[grid->width * i + offset].xyz[2] - grid->verts[grid->width * j + offset].xyz[2]) > .1)
                continue;
            return true;
        }
    }
    return false;
}

/*
===============
R_StitchPatches
===============
*/
int R_StitchPatches(int grid1num, int grid2num, world_t& worldData)
{
    int k, l, m, n, offset1, offset2, row, column;
    srfGridMesh_t *grid1, *grid2;
    float *v1, *v2;

    grid1 = (srfGridMesh_t*)worldData.surfaces[grid1num].data;
    grid2 = (srfGridMesh_t*)worldData.surfaces[grid2num].data;
    for (n = 0; n < 2; n++) {
        //
        if (n)
            offset1 = (grid1->height - 1) * grid1->width;
        else
            offset1 = 0;
        if (R_MergedWidthPoints(grid1, offset1))
            continue;
        for (k = 0; k < grid1->width - 2; k += 2) {

            for (m = 0; m < 2; m++) {

                if (grid2->width >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = (grid2->height - 1) * grid2->width;
                else
                    offset2 = 0;
                // if (R_MergedWidthPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->width - 1; l++) {
                    //
                    v1 = grid1->verts[k + offset1].xyz;
                    v2 = grid2->verts[l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[k + 2 + offset1].xyz;
                    v2 = grid2->verts[l + 1 + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[l + offset2].xyz;
                    v2 = grid2->verts[l + 1 + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert column into grid2 right after after column l
                    if (m)
                        row = grid2->height - 1;
                    else
                        row = 0;
                    grid2 = R_GridInsertColumn(grid2, l + 1, row, grid1->verts[k + 1 + offset1].xyz, grid1->widthLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
            for (m = 0; m < 2; m++) {

                if (grid2->height >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = grid2->width - 1;
                else
                    offset2 = 0;
                // if (R_MergedHeightPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->height - 1; l++) {
                    //
                    v1 = grid1->verts[k + offset1].xyz;
                    v2 = grid2->verts[grid2->width * l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[k + 2 + offset1].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[grid2->width * l + offset2].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert row into grid2 right after after row l
                    if (m)
                        column = grid2->width - 1;
                    else
                        column = 0;
                    grid2 = R_GridInsertRow(grid2, l + 1, column, grid1->verts[k + 1 + offset1].xyz, grid1->widthLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
        }
    }
    for (n = 0; n < 2; n++) {
        //
        if (n)
            offset1 = grid1->width - 1;
        else
            offset1 = 0;
        if (R_MergedHeightPoints(grid1, offset1))
            continue;
        for (k = 0; k < grid1->height - 2; k += 2) {
            for (m = 0; m < 2; m++) {

                if (grid2->width >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = (grid2->height - 1) * grid2->width;
                else
                    offset2 = 0;
                // if (R_MergedWidthPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->width - 1; l++) {
                    //
                    v1 = grid1->verts[grid1->width * k + offset1].xyz;
                    v2 = grid2->verts[l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[grid1->width * (k + 2) + offset1].xyz;
                    v2 = grid2->verts[l + 1 + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[l + offset2].xyz;
                    v2 = grid2->verts[(l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert column into grid2 right after after column l
                    if (m)
                        row = grid2->height - 1;
                    else
                        row = 0;
                    grid2 = R_GridInsertColumn(grid2, l + 1, row, grid1->verts[grid1->width * (k + 1) + offset1].xyz, grid1->heightLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
            for (m = 0; m < 2; m++) {

                if (grid2->height >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = grid2->width - 1;
                else
                    offset2 = 0;
                // if (R_MergedHeightPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->height - 1; l++) {
                    //
                    v1 = grid1->verts[grid1->width * k + offset1].xyz;
                    v2 = grid2->verts[grid2->width * l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[grid1->width * (k + 2) + offset1].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[grid2->width * l + offset2].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert row into grid2 right after after row l
                    if (m)
                        column = grid2->width - 1;
                    else
                        column = 0;
                    grid2 = R_GridInsertRow(grid2, l + 1, column, grid1->verts[grid1->width * (k + 1) + offset1].xyz, grid1->heightLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
        }
    }
    for (n = 0; n < 2; n++) {
        //
        if (n)
            offset1 = (grid1->height - 1) * grid1->width;
        else
            offset1 = 0;
        if (R_MergedWidthPoints(grid1, offset1))
            continue;
        for (k = grid1->width - 1; k > 1; k -= 2) {

            for (m = 0; m < 2; m++) {

                if (grid2->width >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = (grid2->height - 1) * grid2->width;
                else
                    offset2 = 0;
                // if (R_MergedWidthPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->width - 1; l++) {
                    //
                    v1 = grid1->verts[k + offset1].xyz;
                    v2 = grid2->verts[l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[k - 2 + offset1].xyz;
                    v2 = grid2->verts[l + 1 + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[l + offset2].xyz;
                    v2 = grid2->verts[(l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert column into grid2 right after after column l
                    if (m)
                        row = grid2->height - 1;
                    else
                        row = 0;
                    grid2 = R_GridInsertColumn(grid2, l + 1, row, grid1->verts[k - 1 + offset1].xyz, grid1->widthLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
            for (m = 0; m < 2; m++) {

                if (grid2->height >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = grid2->width - 1;
                else
                    offset2 = 0;
                // if (R_MergedHeightPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->height - 1; l++) {
                    //
                    v1 = grid1->verts[k + offset1].xyz;
                    v2 = grid2->verts[grid2->width * l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[k - 2 + offset1].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[grid2->width * l + offset2].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert row into grid2 right after after row l
                    if (m)
                        column = grid2->width - 1;
                    else
                        column = 0;
                    grid2 = R_GridInsertRow(grid2, l + 1, column, grid1->verts[k - 1 + offset1].xyz, grid1->widthLodError[k + 1]);
                    if (!grid2)
                        break;
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
        }
    }
    for (n = 0; n < 2; n++) {
        //
        if (n)
            offset1 = grid1->width - 1;
        else
            offset1 = 0;
        if (R_MergedHeightPoints(grid1, offset1))
            continue;
        for (k = grid1->height - 1; k > 1; k -= 2) {
            for (m = 0; m < 2; m++) {

                if (grid2->width >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = (grid2->height - 1) * grid2->width;
                else
                    offset2 = 0;
                // if (R_MergedWidthPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->width - 1; l++) {
                    //
                    v1 = grid1->verts[grid1->width * k + offset1].xyz;
                    v2 = grid2->verts[l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[grid1->width * (k - 2) + offset1].xyz;
                    v2 = grid2->verts[l + 1 + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[l + offset2].xyz;
                    v2 = grid2->verts[(l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert column into grid2 right after after column l
                    if (m)
                        row = grid2->height - 1;
                    else
                        row = 0;
                    grid2 = R_GridInsertColumn(grid2, l + 1, row, grid1->verts[grid1->width * (k - 1) + offset1].xyz, grid1->heightLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
            for (m = 0; m < 2; m++) {

                if (grid2->height >= MAX_GRID_SIZE)
                    break;
                if (m)
                    offset2 = grid2->width - 1;
                else
                    offset2 = 0;
                // if (R_MergedHeightPoints(grid2, offset2))
                //	continue;
                for (l = 0; l < grid2->height - 1; l++) {
                    //
                    v1 = grid1->verts[grid1->width * k + offset1].xyz;
                    v2 = grid2->verts[grid2->width * l + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;

                    v1 = grid1->verts[grid1->width * (k - 2) + offset1].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) > .1)
                        continue;
                    if (Q_fabs(v1[1] - v2[1]) > .1)
                        continue;
                    if (Q_fabs(v1[2] - v2[2]) > .1)
                        continue;
                    //
                    v1 = grid2->verts[grid2->width * l + offset2].xyz;
                    v2 = grid2->verts[grid2->width * (l + 1) + offset2].xyz;
                    if (Q_fabs(v1[0] - v2[0]) < .01 && Q_fabs(v1[1] - v2[1]) < .01 && Q_fabs(v1[2] - v2[2]) < .01)
                        continue;
                    //
                    // Q_Println("found highest LoD crack between two patches");
                    // insert row into grid2 right after after row l
                    if (m)
                        column = grid2->width - 1;
                    else
                        column = 0;
                    grid2 = R_GridInsertRow(grid2, l + 1, column, grid1->verts[grid1->width * (k - 1) + offset1].xyz, grid1->heightLodError[k + 1]);
                    grid2->lodStitched = false;
                    worldData.surfaces[grid2num].data = (surfaceType_t*)grid2;
                    return true;
                }
            }
        }
    }
    return false;
}

/*
===============
R_TryStitchPatch

This function will try to stitch patches in the same LoD group together for the highest LoD.

Only single missing vertice cracks will be fixed.

Vertices will be joined at the patch side a crack is first found, at the other side
of the patch (on the same row or column) the vertices will not be joined and cracks
might still appear at that side.
===============
*/
int R_TryStitchingPatch(int grid1num, world_t& worldData)
{
    int j, numstitches;
    srfGridMesh_t *grid1, *grid2;

    numstitches = 0;
    grid1 = (srfGridMesh_t*)worldData.surfaces[grid1num].data;
    for (j = 0; j < worldData.numsurfaces; j++) {
        //
        grid2 = (srfGridMesh_t*)worldData.surfaces[j].data;
        // if this surface is not a grid
        if (grid2->surfaceType != surfaceType_t::SF_GRID)
            continue;
        // grids in the same LOD group should have the exact same lod radius
        if (grid1->lodRadius != grid2->lodRadius)
            continue;
        // grids in the same LOD group should have the exact same lod origin
        if (grid1->lodOrigin[0] != grid2->lodOrigin[0])
            continue;
        if (grid1->lodOrigin[1] != grid2->lodOrigin[1])
            continue;
        if (grid1->lodOrigin[2] != grid2->lodOrigin[2])
            continue;
        //
        while (R_StitchPatches(grid1num, j, worldData)) {
            numstitches++;
        }
    }
    return numstitches;
}

/*
===============
R_StitchAllPatches
===============
*/
void R_StitchAllPatches(world_t& worldData)
{
    int i, stitched;
    srfGridMesh_t* grid1;

    do {
        stitched = false;
        for (i = 0; i < worldData.numsurfaces; i++) {
            //
            grid1 = (srfGridMesh_t*)worldData.surfaces[i].data;
            // if this surface is not a grid
            if (grid1->surfaceType != surfaceType_t::SF_GRID)
                continue;
            //
            if (grid1->lodStitched)
                continue;
            //
            grid1->lodStitched = true;
            stitched = true;
            //
            R_TryStitchingPatch(i, worldData);
        }
    } while (stitched);
}

// ---- end of the copy ----

} // namespace

namespace reference {

std::vector<std::optional<RendererGrid>> RendererGrids(std::span<const std::byte> file)
{
    namespace bsp = collision::detail::bsp;
    subdivisions.value = 4.0f;
    subdivisions.integer = 4;

    bsp::Header header;
    if (file.size() < sizeof(header)) {
        return {};
    }
    std::memcpy(&header, file.data(), sizeof(header));
    const auto lump = [&header](bspLump_t l) { return header.lumps[static_cast<std::size_t>(std::to_underlying(l))]; };
    const auto shaders = bsp::ReadRecords<bsp::Shader>(file, lump(bspLump_t::LUMP_SHADERS), "shaders");
    const auto verts = bsp::ReadRecords<bsp::DrawVert>(file, lump(bspLump_t::LUMP_DRAWVERTS), "vertices");
    const auto surfaces = bsp::ReadRecords<bsp::Surface>(file, lump(bspLump_t::LUMP_SURFACES), "surfaces");
    if (!shaders || !verts || !surfaces) {
        return {};
    }

    // the world's surfaces as R_LoadSurfaces leaves them: a patch a grid (ParseMesh), a patch with SURF_NODRAW skipped,
    // which the collision subdivides the same way without stitching it
    static surfaceType_t skipData = surfaceType_t::SF_SKIP;
    std::vector<msurface_t> list(surfaces->size(), msurface_t{&skipData});
    std::vector<srfGridMesh_t*> notDrawn(surfaces->size(), nullptr);
    for (std::size_t s = 0; s < surfaces->size(); s++) {
        const bsp::Surface& ds = (*surfaces)[s];
        if (ds.surfaceType != bsp::SurfaceType::PATCH) {
            continue;
        }
        static drawVert_t points[MAX_PATCH_SIZE * MAX_PATCH_SIZE];
        const int width = ds.patchWidth;
        const int height = ds.patchHeight;
        for (int i = 0; i < width * height; i++) {
            const bsp::DrawVert& v = (*verts)[static_cast<std::size_t>(ds.firstVert + i)];
            for (int j = 0; j < 3; j++) {
                points[i].xyz[j] = v.xyz[static_cast<std::size_t>(j)];
                points[i].normal[j] = v.normal[static_cast<std::size_t>(j)];
            }
            for (int j = 0; j < 2; j++) {
                points[i].st[j] = v.st[static_cast<std::size_t>(j)];
                for (int k = 0; k < MAXLIGHTMAPS; k++) {
                    points[i].lightmap[k][j] = v.lightmap[static_cast<std::size_t>((k * 2) + j)];
                }
            }
            for (int k = 0; k < MAXLIGHTMAPS; k++) {
                for (int j = 0; j < 4; j++) {
                    points[i].color[k][j] = v.color[static_cast<std::size_t>((k * 4) + j)];
                }
            }
        }

        // pre-tesseleate
        srfGridMesh_t* grid = R_SubdividePatchToGrid(width, height, points);
        if (Any(static_cast<surfaceFlags_t>((*shaders)[static_cast<std::size_t>(ds.shaderNum)].surfaceFlags) & surfaceFlags_t::SURF_NODRAW)) {
            notDrawn[s] = grid;
            continue;
        }
        list[s].data = (surfaceType_t*)grid;

        // copy the level of detail origin, which is the center
        // of the group of all curves that must subdivide the same
        // to avoid cracking
        vec3_t bounds[2];
        vec3_t tmpVec;
        for (int i = 0; i < 3; i++) {
            bounds[0][i] = ds.lightmapVecs[0][static_cast<std::size_t>(i)];
            bounds[1][i] = ds.lightmapVecs[1][static_cast<std::size_t>(i)];
        }
        VectorAdd(bounds[0], bounds[1], bounds[1]);
        VectorScale(bounds[1], 0.5f, grid->lodOrigin);
        VectorSubtract(bounds[0], grid->lodOrigin, tmpVec);
        grid->lodRadius = VectorLength(tmpVec);
    }

    world_t world{.numsurfaces = static_cast<int>(list.size()), .surfaces = list.data()};
    R_StitchAllPatches(world);

    std::vector<std::optional<RendererGrid>> out(surfaces->size());
    for (std::size_t s = 0; s < surfaces->size(); s++) {
        srfGridMesh_t* grid = notDrawn[s];
        if (grid == nullptr && *list[s].data == surfaceType_t::SF_GRID) {
            grid = (srfGridMesh_t*)list[s].data;
        }
        if (grid == nullptr) {
            continue;
        }
        RendererGrid g{.width = grid->width, .height = grid->height, .points = {}};
        for (int i = 0; i < grid->width * grid->height; i++) {
            g.points.push_back({grid->verts[i].xyz[0], grid->verts[i].xyz[1], grid->verts[i].xyz[2]});
        }
        out[s] = std::move(g);
        R_FreeSurfaceGridMesh(grid);
    }
    return out;
}

} // namespace reference
