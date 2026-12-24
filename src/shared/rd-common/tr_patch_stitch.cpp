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

// tr_patch_stitch.cpp -- the cracks between neighbouring curved patches closed: a point of a patch's edge inserted into
// the coarser neighbour's edge that lacks it (R_StitchAllPatches), and the levels of detail of the points they share
// made the same (R_FixSharedVertexLodError), so that two patches drawn at different subdivisions meet. The
// multiplayer's and the single player's OpenGL renderers each compile it against their own headers.

#include <rd-vanilla/tr_local.h>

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
=================
R_FixSharedVertexLodError_r

NOTE: never sync LoD through grid edges with merged points!

FIXME: write generalized version that also avoids cracks between a patch and one that meets half way?
=================
*/
void R_FixSharedVertexLodError_r(int start, srfGridMesh_t* grid1, world_t& worldData)
{
    int j, k, l, m, n, offset1, offset2, touch;
    srfGridMesh_t* grid2;

    for (j = start; j < worldData.numsurfaces; j++) {
        //
        grid2 = (srfGridMesh_t*)worldData.surfaces[j].data;
        // if this surface is not a grid
        if (*worldData.surfaces[j].data != surfaceType_t::SF_GRID)
            continue;
        // if the LOD errors are already fixed for this patch
        if (grid2->lodFixed == 2)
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
        touch = false;
        for (n = 0; n < 2; n++) {
            //
            if (n)
                offset1 = (grid1->height - 1) * grid1->width;
            else
                offset1 = 0;
            if (R_MergedWidthPoints(grid1, offset1))
                continue;
            for (k = 1; k < grid1->width - 1; k++) {
                for (m = 0; m < 2; m++) {

                    if (m)
                        offset2 = (grid2->height - 1) * grid2->width;
                    else
                        offset2 = 0;
                    if (R_MergedWidthPoints(grid2, offset2))
                        continue;
                    for (l = 1; l < grid2->width - 1; l++) {
                        //
                        if (Q_fabs(grid1->verts[k + offset1].xyz[0] - grid2->verts[l + offset2].xyz[0]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[k + offset1].xyz[1] - grid2->verts[l + offset2].xyz[1]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[k + offset1].xyz[2] - grid2->verts[l + offset2].xyz[2]) > .1)
                            continue;
                        // ok the points are equal and should have the same lod error
                        grid2->widthLodError[l] = grid1->widthLodError[k];
                        touch = true;
                    }
                }
                for (m = 0; m < 2; m++) {

                    if (m)
                        offset2 = grid2->width - 1;
                    else
                        offset2 = 0;
                    if (R_MergedHeightPoints(grid2, offset2))
                        continue;
                    for (l = 1; l < grid2->height - 1; l++) {
                        //
                        if (Q_fabs(grid1->verts[k + offset1].xyz[0] - grid2->verts[grid2->width * l + offset2].xyz[0]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[k + offset1].xyz[1] - grid2->verts[grid2->width * l + offset2].xyz[1]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[k + offset1].xyz[2] - grid2->verts[grid2->width * l + offset2].xyz[2]) > .1)
                            continue;
                        // ok the points are equal and should have the same lod error
                        grid2->heightLodError[l] = grid1->widthLodError[k];
                        touch = true;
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
            for (k = 1; k < grid1->height - 1; k++) {
                for (m = 0; m < 2; m++) {

                    if (m)
                        offset2 = (grid2->height - 1) * grid2->width;
                    else
                        offset2 = 0;
                    if (R_MergedWidthPoints(grid2, offset2))
                        continue;
                    for (l = 1; l < grid2->width - 1; l++) {
                        //
                        if (Q_fabs(grid1->verts[grid1->width * k + offset1].xyz[0] - grid2->verts[l + offset2].xyz[0]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[grid1->width * k + offset1].xyz[1] - grid2->verts[l + offset2].xyz[1]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[grid1->width * k + offset1].xyz[2] - grid2->verts[l + offset2].xyz[2]) > .1)
                            continue;
                        // ok the points are equal and should have the same lod error
                        grid2->widthLodError[l] = grid1->heightLodError[k];
                        touch = true;
                    }
                }
                for (m = 0; m < 2; m++) {

                    if (m)
                        offset2 = grid2->width - 1;
                    else
                        offset2 = 0;
                    if (R_MergedHeightPoints(grid2, offset2))
                        continue;
                    for (l = 1; l < grid2->height - 1; l++) {
                        //
                        if (Q_fabs(grid1->verts[grid1->width * k + offset1].xyz[0] - grid2->verts[grid2->width * l + offset2].xyz[0]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[grid1->width * k + offset1].xyz[1] - grid2->verts[grid2->width * l + offset2].xyz[1]) > .1)
                            continue;
                        if (Q_fabs(grid1->verts[grid1->width * k + offset1].xyz[2] - grid2->verts[grid2->width * l + offset2].xyz[2]) > .1)
                            continue;
                        // ok the points are equal and should have the same lod error
                        grid2->heightLodError[l] = grid1->heightLodError[k];
                        touch = true;
                    }
                }
            }
        }
        if (touch) {
            grid2->lodFixed = 2;
            R_FixSharedVertexLodError_r(start, grid2, worldData);
            // NOTE: this would be correct but makes things really slow
            // grid2->lodFixed = 1;
        }
    }
}

/*
=================
R_FixSharedVertexLodError

This function assumes that all patches in one group are nicely stitched together for the highest LoD.
If this is not the case this function will still do its job but won't fix the highest LoD cracks.
=================
*/
void R_FixSharedVertexLodError(world_t& worldData)
{
    int i;
    srfGridMesh_t* grid1;

    for (i = 0; i < worldData.numsurfaces; i++) {
        //
        grid1 = (srfGridMesh_t*)worldData.surfaces[i].data;
        // if this surface is not a grid
        if (*worldData.surfaces[i].data != surfaceType_t::SF_GRID)
            continue;
        //
        if (grid1->lodFixed)
            continue;
        //
        grid1->lodFixed = 2;
        // recursively fix other patches in the same LOD group
        R_FixSharedVertexLodError_r(i + 1, grid1, worldData);
    }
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
                    grid2 = R_GridInsertColumn(grid2, l + 1, row, grid1->verts[k - 1 + offset1].xyz, grid1->widthLodError[k - 1]);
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
                    grid2 = R_GridInsertRow(grid2, l + 1, column, grid1->verts[k - 1 + offset1].xyz, grid1->widthLodError[k - 1]);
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
                    grid2 = R_GridInsertColumn(grid2, l + 1, row, grid1->verts[grid1->width * (k - 1) + offset1].xyz, grid1->heightLodError[k - 1]);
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
                    grid2 = R_GridInsertRow(grid2, l + 1, column, grid1->verts[grid1->width * (k - 1) + offset1].xyz, grid1->heightLodError[k - 1]);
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
        if (*worldData.surfaces[j].data != surfaceType_t::SF_GRID)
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
            if (*worldData.surfaces[i].data != surfaceType_t::SF_GRID)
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
