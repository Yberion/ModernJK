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

// G2_gore.h -- the gore marks a model holds, the same in the three games' renderers (G2_gore.cpp): each mark's
// texture coordinates per level of detail, kept by a tag, and the marks of a model (a gore set, its mGoreSetTag),
// which the drawing reads
#pragma once

#include <shared/qcommon/q_renderer.h>

#include <map>
#include <utility>

struct GoreTextureCoordinates {
    float* tex[MAX_LODS];

    GoreTextureCoordinates();
    ~GoreTextureCoordinates();
};

int AllocGoreRecord();
GoreTextureCoordinates* FindGoreRecord(int tag);
void DeleteGoreRecord(int tag);
void ResetGoreTag();
void* G2_GetGoreRecord(int tag);

struct SGoreSurface {
    int shader;
    int mGoreTag;
    int mDeleteTime;
    int mFadeTime;
    bool mFadeRGB;

    int mGoreGrowStartTime;
    int mGoreGrowEndTime; // set this to -1 to disable growing
    // curscale = (curtime-mGoreGrowStartTime)*mGoreGrowFactor + mGoreGrowOffset;
    float mGoreGrowFactor;
    float mGoreGrowOffset;
};

class CGoreSet {
public:
    int mMyGoreSetTag;
    unsigned char mRefCount;
    std::multimap<int, SGoreSurface> mGoreRecords; // a map from surface index
    CGoreSet(int tag) : mMyGoreSetTag(tag), mRefCount(0) {}
    ~CGoreSet();
};

CGoreSet* FindGoreSet(int goreSetTag);
CGoreSet* NewGoreSet();
void DeleteGoreSet(int goreSetTag);

// the gore marks' records of the mark being made (G2_GorePolys): one per model of the instance and surface, so that each
// level of detail fills the same record
std::map<std::pair<int, int>, int>& G2_GoreTagsTemp();
