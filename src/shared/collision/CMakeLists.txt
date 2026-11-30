#============================================================================
# Copyright (C) 2026, ModernJK contributors
#
# This file is part of the ModernJK source code.
#
# ModernJK is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License version 2 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, see <http://www.gnu.org/licenses/>.
#============================================================================

# The collision of the three games without an engine (a map's clip map, the traces, the contents, the visible sets and
# the areas): one static library, built with the strict warnings netcodec has, its headers included from src/
# (<shared/collision/collision.h>). Without the engines' headers but q_libm.h: its vector operations are its own
# (vector.h, the engines' operations to the bit). The engines' definitions are needed by q_libm.h's q_platform.h
# (ARCH_STRING outside Windows), in its source files only
add_library(modernjk_collision STATIC debug.cpp load.cpp patch.cpp trace.cpp vector.cpp winding.cpp world.cpp)
target_include_directories(modernjk_collision PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_collision PUBLIC qlibm PRIVATE modernjk_options modernjk_defines netcodec_warnings vendored::fmt)
# clean under its own clang-tidy checks (.clang-tidy here), so their findings are errors in the clang-tidy preset
modernjk_clang_tidy_as_errors(modernjk_collision)

# The engines' CM_* functions over the library (engine/), which each engine compiles against its own headers
# (<qcommon/qcommon.h>): its maps and their handles, the file read, the errors
add_library(modernjk_collision_engine INTERFACE)
target_sources(modernjk_collision_engine INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/engine/cm_engine.cpp")
target_link_libraries(modernjk_collision_engine INTERFACE modernjk_collision)
