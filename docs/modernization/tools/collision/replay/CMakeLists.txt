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

# The replay of recorded collision calls (replay.cpp): the collision library against the engine's collision before it,
# whose files are kept in reference/ as they were, with the few engine functions they call (reference/stubs.cpp),
# built against the multiplayer's headers
add_library(collision_reference STATIC reference/cm_load.cpp reference/cm_patch.cpp reference/cm_polylib.cpp reference/cm_test.cpp
	reference/cm_trace.cpp reference/stubs.cpp)
target_include_directories(collision_reference PRIVATE "${PROJECT_SOURCE_DIR}/src/codemp/qcommon" "${PROJECT_SOURCE_DIR}/src/codemp"
	"${PROJECT_SOURCE_DIR}/src")
target_link_libraries(collision_reference PRIVATE modernjk_shared_common modernjk_version modernjk_options modernjk_warnings modernjk_defines)

add_executable(collision_replay replay.cpp)
target_link_libraries(collision_replay PRIVATE modernjk_collision collision_reference modernjk_options netcodec_warnings vendored::fmt)
if(WIN32)
	# windows.h (its sampler) defines min and max as macros, which break std::min and std::max
	target_compile_definitions(collision_replay PRIVATE NOMINMAX)
endif()
