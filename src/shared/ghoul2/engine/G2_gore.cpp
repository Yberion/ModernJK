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

// G2_gore.cpp -- the gore marks' records, the same in the three games' renderers, each compiling it against its own
// headers (ghoul2/G2_skeleton.h, its renderer's tr_local.h); the marks' texture coordinates in the engine's zone
#include <ghoul2/G2_skeleton.h>

#include "tr_local.h"

#include <cstring>

GoreTextureCoordinates::GoreTextureCoordinates()
{
    std::memset(tex, 0, sizeof(tex));
}

GoreTextureCoordinates::~GoreTextureCoordinates()
{
    for (int i = 0; i < MAX_LODS; i++) {
        if (tex[i]) {
            Z_Free(tex[i]);
            tex[i] = nullptr;
        }
    }
}

constexpr int GORE_TAG_UPPER = 256;
constexpr int GORE_TAG_MASK = ~255;

static int CurrentTag = GORE_TAG_UPPER + 1;
static int CurrentTagUpper = GORE_TAG_UPPER;

static std::map<int, GoreTextureCoordinates> GoreRecords;
static std::map<std::pair<int, int>, int> GoreTagsTemp; // this is a surface index to gore tag map used only
                                                        // temporarily during the generation phase so we reuse gore tags per LOD

std::map<std::pair<int, int>, int>& G2_GoreTagsTemp()
{
    return GoreTagsTemp;
}

static inline void DestroyGoreTexCoordinates(int tag)
{
    GoreTextureCoordinates* gTC = FindGoreRecord(tag);
    if (!gTC) {
        return;
    }
    gTC->~GoreTextureCoordinates();
    // I don't know what's going on here, it should call the destructor for
    // this when it erases the record but sometimes it doesn't. -rww
}

// TODO: This needs to be set via a scalability cvar with some reasonable minimum value if pgore is used at all
constexpr int MAX_GORE_RECORDS = 500;

int AllocGoreRecord()
{
    while (GoreRecords.size() > MAX_GORE_RECORDS) {
        int tagHigh = (*GoreRecords.begin()).first & GORE_TAG_MASK;
        std::map<int, GoreTextureCoordinates>::iterator it;
        GoreTextureCoordinates* gTC;

        it = GoreRecords.begin();
        gTC = &(*it).second;

        if (gTC) {
            gTC->~GoreTextureCoordinates();
        }
        GoreRecords.erase(GoreRecords.begin());
        while (GoreRecords.size()) {
            if (((*GoreRecords.begin()).first & GORE_TAG_MASK) != tagHigh) {
                break;
            }
            it = GoreRecords.begin();
            gTC = &(*it).second;

            if (gTC) {
                gTC->~GoreTextureCoordinates();
            }
            GoreRecords.erase(GoreRecords.begin());
        }
    }
    int ret = CurrentTag;
    GoreRecords[CurrentTag] = GoreTextureCoordinates();
    CurrentTag++;
    return ret;
}

void ResetGoreTag()
{
    GoreTagsTemp.clear();
    CurrentTag = CurrentTagUpper;
    CurrentTagUpper += GORE_TAG_UPPER;
}

GoreTextureCoordinates* FindGoreRecord(int tag)
{
    std::map<int, GoreTextureCoordinates>::iterator i = GoreRecords.find(tag);
    if (i != GoreRecords.end()) {
        return &(*i).second;
    }
    return nullptr;
}

void* G2_GetGoreRecord(int tag)
{
    return FindGoreRecord(tag);
}

void DeleteGoreRecord(int tag)
{
    DestroyGoreTexCoordinates(tag);
    GoreRecords.erase(tag);
}

static int CurrentGoreSet = 1;            // this is a UUID for gore sets
static std::map<int, CGoreSet*> GoreSets; // map from uuid to goreset

CGoreSet* FindGoreSet(int goreSetTag)
{
    std::map<int, CGoreSet*>::iterator f = GoreSets.find(goreSetTag);
    if (f != GoreSets.end()) {
        return (*f).second;
    }
    return nullptr;
}

CGoreSet* NewGoreSet()
{
    CGoreSet* ret = new CGoreSet(CurrentGoreSet++);
    GoreSets[ret->mMyGoreSetTag] = ret;
    ret->mRefCount = 1;
    return ret;
}

void DeleteGoreSet(int goreSetTag)
{
    std::map<int, CGoreSet*>::iterator f = GoreSets.find(goreSetTag);
    if (f != GoreSets.end()) {
        if ((*f).second->mRefCount == 0 || (*f).second->mRefCount - 1 == 0) {
            delete (*f).second;
            GoreSets.erase(f);
        }
        else {
            (*f).second->mRefCount--;
        }
    }
}

CGoreSet::~CGoreSet()
{
    std::multimap<int, SGoreSurface>::iterator i;
    for (i = mGoreRecords.begin(); i != mGoreRecords.end(); ++i) {
        DeleteGoreRecord((*i).second.mGoreTag);
    }
}
