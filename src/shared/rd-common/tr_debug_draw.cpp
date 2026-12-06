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

// tr_debug_draw.cpp -- the collision drawn for debugging (r_debugSurface 1) and the bots' areas (2 and above), the
// renderer's side: the view, the brush models it draws and how to draw them given to the engine's collision
// (CM_DrawDebugSurface), which draws through them. The multiplayer's and the single player's OpenGL renderers each
// compile it against their own headers.

#include <rd-vanilla/tr_local.h>

#include <cstdlib>
#include <cstring>
#include <vector>

/*
================
R_DebugPolygon
================
*/
void R_DebugPolygon(int color, int numPoints, float* points)
{
    int i;

    GL_State(glStateBits_t::GLS_DEPTHMASK_TRUE | glStateBits_t::GLS_SRCBLEND_ONE | glStateBits_t::GLS_DSTBLEND_ONE);

    // draw solid shade

    qglColor3f(color & 1, (color >> 1) & 1, (color >> 2) & 1);
    qglBegin(GL_POLYGON);
    for (i = 0; i < numPoints; i++) {
        qglVertex3fv(points + i * 3);
    }
    qglEnd();

    // draw wireframe outline
    GL_State(glStateBits_t::GLS_POLYMODE_LINE | glStateBits_t::GLS_DEPTHMASK_TRUE | glStateBits_t::GLS_SRCBLEND_ONE | glStateBits_t::GLS_DSTBLEND_ONE);
    qglDepthRange(0, 0);
    qglColor3f(1, 1, 1);
    qglBegin(GL_POLYGON);
    for (i = 0; i < numPoints; i++) {
        qglVertex3fv(points + i * 3);
    }
    qglEnd();
    qglDepthRange(0, 1);
}

// a face of the collision's debug drawing: filled, hidden by what is in front of it and drawn a little in front of the
// world's surface it lies on, then its outline, darker, a little further in front
static void R_DebugFace(const float* color, int numPoints, const float* points)
{
    GL_Cull(cullType_t::CT_TWO_SIDED);

    GL_State(glStateBits_t::GLS_DEPTHMASK_TRUE);
    qglEnable(GL_POLYGON_OFFSET_FILL);
    qglPolygonOffset(-1, -1);
    qglColor3f(color[0], color[1], color[2]);
    qglBegin(GL_POLYGON);
    for (int i = 0; i < numPoints; i++) {
        qglVertex3fv(points + i * 3);
    }
    qglEnd();
    qglDisable(GL_POLYGON_OFFSET_FILL);

    GL_State(glStateBits_t::GLS_POLYMODE_LINE | glStateBits_t::GLS_DEPTHMASK_TRUE);
    qglEnable(GL_POLYGON_OFFSET_LINE);
    qglPolygonOffset(-2, -2);
    qglColor3f(color[0] * 0.5f, color[1] * 0.5f, color[2] * 0.5f);
    qglBegin(GL_POLYGON);
    for (int i = 0; i < numPoints; i++) {
        qglVertex3fv(points + i * 3);
    }
    qglEnd();
    qglDisable(GL_POLYGON_OFFSET_LINE);
}

// a line of the collision's debug drawing: a trace, a normal, the target's outline (seen through what is in front)
static void R_DebugLine(const float* color, const float* from, const float* to, bool depthTest)
{
    GL_State(depthTest ? glStateBits_t::GLS_DEPTHMASK_TRUE : glStateBits_t::GLS_DEPTHMASK_TRUE | glStateBits_t::GLS_DEPTHTEST_DISABLE);
    qglColor3f(color[0], color[1], color[2]);
    qglBegin(GL_LINES);
    qglVertex3fv(from);
    qglVertex3fv(to);
    qglEnd();
}

/*
====================
R_DebugGraphics

Visualization aid for movement clipping debugging: the collision around the view with r_debugSurface 1, the bots'
areas with 2 and above
====================
*/
void R_DebugGraphics(void)
{
    static bool drawn = false; // asked for since it was last freed

    if (!r_debugSurface->integer) {
        if (drawn) { // turned off: the collision frees what it built for it
            drawn = false;
            ri.CM_FreeDebugSurface();
        }
        return;
    }

    // the scene's main view only: not a portal's, not a menu's model
    if (tr.viewParms.isPortal || Any(tr.refdef.rdflags & refdefFlags_t::RDF_NOWORLDMODEL)) {
        return;
    }
    drawn = true;

    // the render thread can't make callbacks to the main thread
    R_IssuePendingRenderCommands();

    GL_Bind(tr.whiteImage);
    GL_Cull(cullType_t::CT_FRONT_SIDED);

    // the brush models (doors, lifts) where they are drawn, for the collision's drawing
    std::vector<debugDrawModel_t> models;
    if (r_debugSurface->integer == 1) {
        for (int i = 0; i < tr.refdef.num_entities; i++) {
            refEntity_t& e = tr.refdef.entities[i].e;
            if (e.reType != refEntityType_t::RT_MODEL) {
                continue;
            }
            const model_t* model = R_GetModelByHandle(e.hModel);
            if (model->type != modtype_t::MOD_BRUSH) {
                continue;
            }
            // "*1": the world's model 1; "*2-1": the second sub-BSP's model 1, the sub-BSPs counted in the order the
            // collision loaded them
            debugDrawModel_t entry{};
            const char* dash = strchr(model->name + 1, '-');
            entry.subBsp = model->bspInstance ? atoi(model->name + 1) : 0;
            entry.inlineModel = atoi(model->bspInstance && dash != nullptr ? dash + 1 : model->name + 1);
            VectorCopy(e.origin, entry.origin);
            AxisCopy(e.axis, entry.axis);
            models.push_back(entry);
        }
    }

    debugDrawView_t view{};
    view.value = r_debugSurface->integer;
    VectorCopy(tr.viewParms.ori.origin, view.origin);
    VectorCopy(tr.viewParms.ori.axis[0], view.forward);
    view.models = models.data();
    view.numModels = static_cast<int>(models.size());
    view.polygon = R_DebugPolygon;
    view.face = R_DebugFace;
    view.line = R_DebugLine;
    ri.CM_DrawDebugSurface(&view);
}
