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

#pragma once

#include <utility>
#include <vector>
#include <map>

#include <shared/ghoul2/skeleton.h>
#include <shared/rd-common/mdx_format.h>
#include <rd-common/tr_types.h>
#include "G2_gore.h"
#include "G2.h"

// rww - RAGDOLL_BEGIN
inline constexpr int NUM_G2T_TIME = 2;

// rww - RAGDOLL_END

// the instances and their models' records, the three games'
#include <shared/ghoul2/engine/G2_types.h>
