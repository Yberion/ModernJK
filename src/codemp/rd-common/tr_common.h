/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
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

#ifndef TR_COMMON_H
#define TR_COMMON_H

#include "tr_public.h"
#include "tr_font.h"

extern refimport_t ri;

/*
================================================================================
 Noise Generation
================================================================================
*/
// Initialize the noise generator.
void R_NoiseInit(void);

// Get random 4-component vector.
float R_NoiseGet4f(float x, float y, float z, float t);

// Get the noise time.
float GetNoiseTime(int t);

/*
================================================================================
 Image Loading
================================================================================
*/
// Initialize the image loader.
void R_ImageLoader_Init();

typedef void (*ImageLoaderFn)(const char* filename, byte** pic, int* width, int* height);

// Adds a new image loader to handle a new image type. The extension should not
// begin with a period (a full stop).
bool R_ImageLoader_Add(const char* extension, ImageLoaderFn imageLoader);

// Load an image from file.
void R_LoadImage(const char* shortname, byte** pic, int* width, int* height);

// Decode an image file held in memory (JPEG, PNG or TGA, told from its content) to RGBA from R_ImageMalloc; nullptr after
// a warning when it cannot. shared/rd-common/tr_image_codec.cpp, the only file that knows the image libraries.
byte* R_DecodeImage(const char* name, const byte* file, int length, int* width, int* height);

/*
================================================================================
 Image saving
================================================================================
*/
// Convert raw image data to JPEG format and store in buffer. The rows' padding is removed in place: image_buffer is changed.
size_t RE_SaveJPGToBuffer(byte* buffer, size_t bufSize, int quality, int image_width, int image_height, byte* image_buffer, int padding, bool flip_vertical);

// Save raw image data as JPEG image file.
void RE_SaveJPG(const char* filename, int quality, int image_width, int image_height, byte* image_buffer, int padding);

// Save raw image data as PNG image file.
int RE_SavePNG(const char* filename, byte* buf, size_t width, size_t height, int byteDepth);

// A screenshot's name: screenshots/shot, the local date and time to the millisecond, then ext; several screenshots in a
// second each get a name of their own.
void R_ScreenshotFilename(char* buf, int bufSize, const char* ext);

// The memory of the images the shared image files allocate (shared/rd-common), in this renderer's allocator.
inline byte* R_ImageMalloc(int size, bool zero)
{
    return (byte*)Z_Malloc(size, memtag::TAG_TEMP_WORKSPACE, zero);
}
inline void R_ImageFree(void* ptr)
{
    Z_Free(ptr);
}

// whether a model is registered by the server's registration (each renderer's tr_ghoul2.cpp: the dedicated server's
// always, the listen server's for its game's calls while the client's assets are not loading)
bool G2_RegistersOnServer();

// The memory of the models' code the renderers share (shared/rd-common/tr_model.cpp, shared/ghoul2/engine), under the
// single player renderer's names, in this renderer's allocator: its hunk the engine's, freed at a new map (Hunk_Clear),
// whose blocks always start at zero
inline void* R_Malloc(int iSize, memtag_t eTag, bool bZeroit = false)
{
    return Z_Malloc(iSize, eTag, bZeroit);
}
inline void R_Free(void* ptr)
{
    Z_Free(ptr);
}
inline int R_MemSize(memtag_t eTag)
{
    return Z_MemSize(eTag);
}
inline void R_MorphMallocTag(void* pvBuffer, memtag_t eDesiredTag)
{
    Z_MorphMallocTag(pvBuffer, eDesiredTag);
}
inline void* R_Hunk_Alloc(int iSize, bool /*bZeroit*/ = true)
{
    return Hunk_Alloc(iSize, ha_pref::h_low);
}

#endif
