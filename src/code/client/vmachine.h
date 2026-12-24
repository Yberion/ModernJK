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

// vmachine.h -- virtual machine header for client
#ifndef __VMACHINE_H__
#define __VMACHINE_H__

#include <code/qcommon/q_shared.h>

#include <array>
#include <type_traits>
#include <utility>

/*
==================================================================

functions exported to the main executable

==================================================================
*/

enum class cgameExport_t {
    CG_INIT,
    CG_SHUTDOWN,
    CG_CONSOLE_COMMAND,
    CG_DRAW_ACTIVE_FRAME,
    CG_CROSSHAIR_PLAYER,
    CG_CAMERA_POS,
    CG_CAMERA_ANG,
    CG_DRAW_DATAPAD_HUD,
    CG_DRAW_DATAPAD_OBJECTIVES,
    CG_DRAW_DATAPAD_WEAPONS,
    CG_DRAW_DATAPAD_INVENTORY,
    CG_DRAW_DATAPAD_FORCEPOWERS,
    // the picture's size changed: the cgame reads the rendering configuration again
    CG_DISPLAY_CHANGED
};

/*
==============================================================

VIRTUAL MACHINE

==============================================================
*/
typedef struct vm_s {
    // NOTE: arm64 mac has a different calling convention for fixed parameters vs. variadic parameters.
    //       As the cgame entryPoints (vmMain) in jk2 and jka use fixed arg0 to arg7 we can't use "..." around here or we end up with undefined behavior.
    //       See: https://developer.apple.com/documentation/apple-silicon/addressing-architectural-differences-in-your-macos-code
    intptr_t (*entryPoint)(int callNum, intptr_t arg0, intptr_t arg1, intptr_t arg2, intptr_t arg3, intptr_t arg4, intptr_t arg5, intptr_t arg6, intptr_t arg7);
} vm_t;

extern vm_t cgvm;

// the cgame's vmMain takes eight arguments: those a call does not give are 0
template <typename... Args> intptr_t VM_Call(cgameExport_t callnum, Args... args)
{
    static_assert(sizeof...(Args) <= 8 && !(std::is_floating_point_v<Args> || ...));
    const std::array<intptr_t, 8> a = {(intptr_t)args...};

    if (!cgvm.entryPoint) {
        return -1;
    }
    return cgvm.entryPoint(std::to_underlying(callnum), a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
}

intptr_t CL_CgameSystemCalls(intptr_t* args);
void CL_ShutdownCGame(void);

#endif //__VMACHINE_H__
