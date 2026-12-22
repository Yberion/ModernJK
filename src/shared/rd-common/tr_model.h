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

// tr_model.h -- the renderers' models, the same in the three games' renderers: a model registered by its name, its
// files kept in a cache across the levels, the MD3 meshes and their tags (tr_model.cpp), the Ghoul2 files' loaders
// (src/shared/ghoul2/engine/G2_load.cpp); each renderer compiles them with its own tr_local.h, which includes this file
// once model_t is given; the functions each tree defines for them after
#pragma once

// who registers a model: the client, which draws it (every type of model, the shaders of its surfaces looked up), or
// the server's game, a listen server's or the dedicated server's (Ghoul2's files only, no shader looked up: the
// renderer may not be running)
enum class modelRegistration_t { CLIENT, SERVER };

// a model registered by its name: its handle, 0 when it does not load (asked again, 0 again without reading the disk)
qhandle_t R_RegisterModel(const char* name, modelRegistration_t registration);
qhandle_t RE_RegisterModel(const char* name); // the client's
model_t* R_GetModelByHandle(qhandle_t hModel);
model_t* R_AllocModel(void);
void RE_InsertModelIntoHash(const char* name, model_t* mod);
// the models' table set up empty but for the bad model 0; or emptied (the multiplayer's arenas emptied)
void R_ModelInit(void);
void R_ClearModels(void);
void R_Modellist_f(void);
// an MD3's tag between two frames: whether the model has it at both
int R_LerpTag(orientation_t* tag, qhandle_t handle, int startFrame, int endFrame, float frac, const char* tagName);
void R_ModelBounds(qhandle_t handle, vec3_t mins, vec3_t maxs);

// the models' files' cache: a file read once is kept, in the block it was read into, until a level's end frees the files
// of the levels before while the cache is above r_modelpoolmegs (every file not of this level when an allocation fails)
extern bool gbInsideRegisterModel;
void* RE_RegisterModels_Malloc(int iSize, void* pvDiskBufferIfJustLoaded, const char* psModelFileName, bool* pqbAlreadyFound, memory::Tag eTag,
                               modelRegistration_t registration);
void RE_RegisterModels_StoreShaderRequest(const char* psModelFileName, const char* psShaderName, const int* piShaderIndexPoke);
void RE_RegisterModels_LevelLoadBegin(const char* psMapName); // the level counted when its map's name changes
bool RE_RegisterModels_LevelLoadEnd(bool bDeleteEverythingNotUsedThisLevel = false);
void RE_RegisterModels_DeleteAll(void);
void RE_RegisterModels_DumpNonPure(void);                   // the files a pure server's pk3s do not give freed
void RE_RegisterModels_Forget(const char* psModelFileName); // a file the cache took for a model refused, freed
void RE_RegisterModels_Info_f(void);
int RE_RegisterMedia_GetLevel(void);

// a Ghoul2 mesh or animation loaded into a model, its file checked already (G2_load.cpp)
bool R_LoadMDXM(model_t* mod, void* buffer, const char* mod_name, bool& bAlreadyCached, modelRegistration_t registration);
bool R_LoadMDXA(model_t* mod, void* buffer, const char* mod_name, bool& bAlreadyCached, modelRegistration_t registration);

// each tree's (its tr_model.cpp): the checksum of the pk3 a model's file is read from, -1 for a file outside a pk3;
// whether a file still comes from there, as a pure server allows (the multiplayer's; the single player has no pure
// server)
int R_ModelPakChecksum(const char* name);
bool R_ModelFileStillPure(const char* name, int pakChecksum);
// a sub-BSP's map (a '#' model) loaded into its world: the drawing's renderers' (tr_bsp.cpp), nothing on the dedicated
// server, which registers no client model
void RE_LoadWorldMap_Actual(const char* name, world_t& worldData, int index);

// each tree's (its tr_ghoul2.cpp): the animations a mesh's registration adds beside the one it names (the single
// player's level's own copy of the humanoid's, which Jedi Academy's instances reach by their animModelIndexOffset)
void G2_RegisterLevelAnimations(const char* animName);
