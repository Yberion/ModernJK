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

// G2_bolts.cpp -- a model's bolts, so that entities can attach themselves to any surface or bone of it: the same in the
// three games' renderers, each compiling it against its own headers (ghoul2/G2_skeleton.h, its renderer's tr_local.h)
#include <ghoul2/G2_skeleton.h>

#include "tr_local.h"

int G2_Add_Bolt(CGhoul2Info* ghlInfo, boltInfo_v& bltlist, surfaceInfo_v& slist, const char* boneName)
{
    assert(ghlInfo && ghlInfo->mValid);
    int surfNum = -1;
    mdxaSkel_t* skel;
    mdxaSkelOffsets_t* offsets;
    boltInfo_t tempBolt;
    g2SurfaceFlags_t flags;

    // first up, we'll search for that which this bolt names in all the surfaces
    surfNum = G2_IsSurfaceLegal(ghlInfo->currentModel, boneName, &flags);

    // did we find it as a surface?
    if (surfNum != -1) {
        // look through entire list - see if it's already there first
        for (size_t i = 0; i < bltlist.size(); i++) {
            // already there??
            if (bltlist[i].surfaceNumber == surfNum) {
                // increment the usage count
                bltlist[i].boltUsed++;
                return i;
            }
        }

        // look through entire list - see if we can re-use one
        for (size_t i = 0; i < bltlist.size(); i++) {
            // if this surface entry has info in it, bounce over it
            if (bltlist[i].boneNumber == -1 && bltlist[i].surfaceNumber == -1) {
                // if we found an entry that had a -1 for the bone / surface number, then we hit a surface / bone slot that was empty
                bltlist[i].surfaceNumber = surfNum;
                bltlist[i].boltUsed = 1;
                return i;
            }
        }

        // ok, we didn't find an existing surface of that name, or an empty slot. Lets add an entry
        tempBolt.surfaceNumber = surfNum;
        tempBolt.boneNumber = -1;
        tempBolt.boltUsed = 1;
        bltlist.push_back(tempBolt);
        return bltlist.size() - 1;
    }

    // no, check to see if it's a bone then

    offsets = (mdxaSkelOffsets_t*)((byte*)ghlInfo->aHeader + sizeof(mdxaHeader_t));

    int x;
    // walk the entire list of bones in the gla file for this model and see if any match the name of the bone we want to find
    for (x = 0; x < ghlInfo->aHeader->numBones; x++) {
        skel = (mdxaSkel_t*)((byte*)ghlInfo->aHeader + sizeof(mdxaHeader_t) + offsets->offsets[x]);
        // if name is the same, we found it
        if (!Q_stricmp(skel->name, boneName)) {
            break;
        }
    }

    // check to see we did actually make a match with a bone in the model
    if (x == ghlInfo->aHeader->numBones) {
        // didn't find it? Error
        return -1;
    }

    // look through entire list - see if it's already there first
    for (size_t i = 0; i < bltlist.size(); i++) {
        // already there??
        if (bltlist[i].boneNumber == x) {
            // increment the usage count
            bltlist[i].boltUsed++;
            return i;
        }
    }

    // look through entire list - see if we can re-use it
    for (size_t i = 0; i < bltlist.size(); i++) {
        // if this bone entry has info in it, bounce over it
        if (bltlist[i].boneNumber == -1 && bltlist[i].surfaceNumber == -1) {
            // if we found an entry that had a -1 for the bonenumber, then we hit a bone slot that was empty
            bltlist[i].boneNumber = x;
            bltlist[i].boltUsed = 1;
            return i;
        }
    }

    // ok, we didn't find an existing bone of that name, or an empty slot. Lets add an entry
    tempBolt.boneNumber = x;
    tempBolt.surfaceNumber = -1;
    tempBolt.boltUsed = 1;
    bltlist.push_back(tempBolt);
    return bltlist.size() - 1;
}

// remove a use of a bolt; unused, it is freed, and the free bolts at the list's end are removed
bool G2_Remove_Bolt(boltInfo_v& bltlist, int index)
{
    // one of the list's bolts: a caller may give any int
    if (index < 0 || index >= (int)bltlist.size()) {
        return false;
    }
    bltlist[index].boltUsed--;
    if (!bltlist[index].boltUsed) {
        // set this bone to not used
        bltlist[index].boneNumber = -1;
        bltlist[index].surfaceNumber = -1;

        unsigned int newSize = bltlist.size();
        // now look through the list from the back and see if there is a block of -1's we can resize off the end of the list
        for (int i = bltlist.size() - 1; i > -1; i--) {
            if ((bltlist[i].surfaceNumber == -1) && (bltlist[i].boneNumber == -1)) {
                newSize = i;
            }
            // once we hit one that isn't a -1, we are done.
            else {
                break;
            }
        }
        // do we need to resize?
        if (newSize != bltlist.size()) {
            // yes, so lets do it
            bltlist.resize(newSize);
        }
    }
    return true;
}

// set the bolt list to all unused so the bone transformation routine ignores it.
void G2_Init_Bolt_List(boltInfo_v& bltlist)
{
    bltlist.clear();
}

// remove any bolts that reference surfaces or bones that aren't active anymore
void G2_RemoveRedundantBolts(boltInfo_v& bltlist, int* activeSurfaces, int* activeBones)
{
    // walk the bolt list
    for (size_t i = 0; i < bltlist.size(); i++) {
        // are we using this bolt?
        if ((bltlist[i].surfaceNumber != -1) || (bltlist[i].boneNumber != -1)) {
            // is this referenceing a surface?
            if (bltlist[i].surfaceNumber != -1) {
                // look for it in the active surfaces list
                if (!activeSurfaces[bltlist[i].surfaceNumber]) {
                    // no - we want to remove this bolt, regardless of how many people are using it
                    bltlist[i].boltUsed = 1;
                    G2_Remove_Bolt(bltlist, i);
                }
            }
            // no, must be looking at a bone then
            else {
                // is that bone active then?
                if (!activeBones[bltlist[i].boneNumber]) {
                    // no - we want to remove this bolt, regardless of how many people are using it
                    bltlist[i].boltUsed = 1;
                    G2_Remove_Bolt(bltlist, i);
                }
            }
        }
    }
}
