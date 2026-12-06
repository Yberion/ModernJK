/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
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

// G2_skeleton.h -- the single player's Ghoul2 types, then the skeleton's engine side the three games share
#pragma once

#include <qcommon/q_shared.h>

#include <ghoul2/G2.h>

// the generation of the renderer's models' cache, changed whenever it frees or resets models (tr_model.cpp)
int R_ModelGeneration(void);

#include <shared/ghoul2/engine/G2_skeleton.h>
