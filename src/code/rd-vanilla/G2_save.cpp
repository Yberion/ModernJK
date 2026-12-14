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

// G2_save.cpp -- the models of an instance in a single player's saved game: each model's record, its surface, bone and
// bolt overrides (the records' archivers, qcommon/ojk_saved_game_class_archivers.h)
#include <server/exe_headers.h>

#include <qcommon/q_shared.h>
#include "tr_local.h"
#include <ghoul2/G2.h>

#include <qcommon/ojk_saved_game_helper.h>

// a list's count as a saved game gives it: within 0 and most (a list's entries freed in its middle are kept, so that
// its model's count does not bound it), else the saved game damaged
static int G2_SavedCount(int count, int most)
{
    if (count < 0 || count > most) {
        ::ri.saved_game->throw_error();
    }
    return count;
}

// a number a saved game gives a model's override, bolt or root: none (-1) when allowed, else within the model's count
static void G2_CheckSavedNumber(int number, int count, bool noneAllowed)
{
    if ((number == -1 && noneAllowed) || (number >= 0 && number < count)) {
        return;
    }
    ::ri.saved_game->throw_error();
}

void G2_SaveGhoul2Models(CGhoul2Info_v& ghoul2)
{
    ojk::SavedGameHelper saved_game(::ri.saved_game);

    saved_game.reset_buffer();

    // is there anything to save?
    if (!ghoul2.IsValid() || ghoul2.size() == 0) {
        const int zero_size = 0;

#ifdef JK2_MODE
        saved_game.write<int32_t>(zero_size);

        saved_game.write_chunk_and_size<int32_t>(INT_ID('G', 'L', '2', 'S'), INT_ID('G', 'H', 'L', '2'));
#else
        saved_game.write_chunk<int32_t>(INT_ID('G', 'H', 'L', '2'),
                                        zero_size); // write out a zero buffer
#endif // JK2_MODE

        return;
    }

    // save out how many ghoul2 models we have
    const int model_count = static_cast<int>(ghoul2.size());

    saved_game.write<int32_t>(model_count);

    for (int i = 0; i < model_count; ++i) {
        // first save out the ghoul2 details themselves
        saved_game.write<>(ghoul2[i]);

        // save out how many surfaces we have
        const int surface_count = static_cast<int>(ghoul2[i].mSlist.size());

        saved_game.write<int32_t>(surface_count);

        // now save the all the surface list info
        for (int x = 0; x < surface_count; ++x) {
            saved_game.write<>(ghoul2[i].mSlist[x]);
        }

        // save out how many bones we have
        const int bone_count = static_cast<int>(ghoul2[i].mBlist.size());

        saved_game.write<int32_t>(bone_count);

        // now save the all the bone list info
        for (int x = 0; x < bone_count; ++x) {
            saved_game.write<>(ghoul2[i].mBlist[x]);
        }

        // save out how many bolts we have
        const int bolt_count = static_cast<int>(ghoul2[i].mBltlist.size());

        saved_game.write<int32_t>(bolt_count);

        // lastly save the all the bolt list info
        for (int x = 0; x < bolt_count; ++x) {
            saved_game.write<>(ghoul2[i].mBltlist[x]);
        }
    }

#ifdef JK2_MODE
    saved_game.write_chunk_and_size<int32_t>(INT_ID('G', 'L', '2', 'S'), INT_ID('G', 'H', 'L', '2'));
#else
    saved_game.write_chunk(INT_ID('G', 'H', 'L', '2'));
#endif // JK2_MODE
}

// FIXME Remove 'buffer' parameter
void G2_LoadGhoul2Model(CGhoul2Info_v& ghoul2, char* buffer)
{
    static_cast<void>(buffer);

    ojk::SavedGameHelper saved_game(::ri.saved_game);

    // first thing, lets see how many ghoul2 models we have, and resize our buffers accordingly
    int model_count = 0;

#ifdef JK2_MODE
    if (saved_game.get_buffer_size() > 0) {
#endif // JK2_MODE

        saved_game.read<int32_t>(model_count);

#ifdef JK2_MODE
    }
#endif // JK2_MODE

    // the models an instance holds at most: a saved game naming more is damaged (the skeletons' construction lists the
    // models of an instance in as many entries)
    if (model_count < 0 || model_count > G2_MAX_INSTANCE_MODELS) {
        ::ri.saved_game->throw_error();
    }

    ghoul2.resize(model_count);

    // did we actually resize to a value?
    if (model_count == 0) {
        // no, ok, well, done then.
        return;
    }

    // now we have enough instances, lets go through each one and load up the relevant details
    for (decltype(model_count) i = 0; i < model_count; ++i) {
        ghoul2[i].mSkelFrameNum = 0;
        ghoul2[i].mModelindex = -1;
        ghoul2[i].mFileName[0] = 0;
        ghoul2[i].mValid = false;

        // load the ghoul2 info from the buffer
        saved_game.read<>(ghoul2[i]);
        // the gore sets are not saved, and a new session numbers its own from 1: a tag kept would name another model's
        ghoul2[i].mGoreSetTag = 0;

        if (ghoul2[i].mModelindex != -1 && ghoul2[i].mFileName[0]) {
            ghoul2[i].mModelindex = i;

            ::G2_SetupModelPointers(&ghoul2[i]);
        }

        // the model's surfaces and bones, which its lists' numbers name (a damaged saved game refused); a model not set
        // up (its file missing) is refused by every call and never drawn, its lists never followed
        constexpr int ANY = 1 << 16;
        const bool checked = ghoul2[i].mValid && ghoul2[i].currentModel && ghoul2[i].currentModel->mdxm && ghoul2[i].aHeader;
        const int numSurfaces = checked ? ghoul2[i].currentModel->mdxm->numSurfaces : ANY;
        const int numBones = checked ? ghoul2[i].aHeader->numBones : ANY;
        if (checked) {
            G2_CheckSavedNumber(ghoul2[i].mSurfaceRoot, numSurfaces, false);
        }

        // give us enough surfaces to load up the data
        int surface_count = 0;

        saved_game.read<int32_t>(surface_count);

        ghoul2[i].mSlist.resize(G2_SavedCount(surface_count, ANY));

        // now load all the surfaces
        for (decltype(surface_count) x = 0; x < surface_count; ++x) {
            saved_game.read<>(ghoul2[i].mSlist[x]);
            G2_CheckSavedNumber(ghoul2[i].mSlist[x].surface, numSurfaces, true);
        }

        // give us enough bones to load up the data
        int bone_count = 0;

        saved_game.read<int32_t>(bone_count);

        ghoul2[i].mBlist.resize(G2_SavedCount(bone_count, ANY));

        // now load all the bones
        for (decltype(bone_count) x = 0; x < bone_count; ++x) {
            saved_game.read<>(ghoul2[i].mBlist[x]);
            ghoul2[i].mBlist[x].anglesInputs.valid = false;
            G2_CheckSavedNumber(ghoul2[i].mBlist[x].boneNumber, numBones, true);
        }
        ghoul2[i].mBlist.Changed();

        // give us enough bolts to load up the data
        int bolt_count = 0;

        saved_game.read<int32_t>(bolt_count);

        ghoul2[i].mBltlist.resize(G2_SavedCount(bolt_count, ANY));

        // now load all the bolts
        for (decltype(bolt_count) x = 0; x < bolt_count; ++x) {
            saved_game.read<>(ghoul2[i].mBltlist[x]);
            G2_CheckSavedNumber(ghoul2[i].mBltlist[x].boneNumber, numBones, true);
            G2_CheckSavedNumber(ghoul2[i].mBltlist[x].surfaceNumber, numSurfaces, true);
        }
    }

    saved_game.ensure_all_data_read();
}

// the game's calls: an instance's models written to the saved game, read from it, and the instance destroyed in place
// before the saved game's bytes are loaded over it
void G2API_SaveGhoul2Models(CGhoul2Info_v& ghoul2)
{
    G2_SaveGhoul2Models(ghoul2);
}

void G2API_LoadGhoul2Models(CGhoul2Info_v& ghoul2, char* buffer)
{
    G2_LoadGhoul2Model(ghoul2, buffer);
}

void G2API_LoadSaveCodeDestructGhoul2Info(CGhoul2Info_v& ghoul2)
{
    ghoul2.~CGhoul2Info_v(); // so I can load junk over it then memset to 0 without orphaning
}
