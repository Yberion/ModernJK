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
# whose files are kept in reference/ as they were, with the few engine functions they call (reference/stubs.cpp), and
# the multiplayer renderer's subdivision and stitching of the patches the library's patches are checked against
# (reference/tr_patch.cpp, its functions copied as they are),
# built against the multiplayer's headers
add_library(collision_reference STATIC reference/cm_load.cpp reference/cm_patch.cpp reference/cm_polylib.cpp reference/cm_test.cpp reference/tr_patch.cpp
	reference/cm_trace.cpp reference/stubs.cpp)
target_include_directories(collision_reference PRIVATE "${PROJECT_SOURCE_DIR}/src/codemp/qcommon" "${PROJECT_SOURCE_DIR}/src/codemp"
	"${PROJECT_SOURCE_DIR}/src")
target_link_libraries(collision_reference PRIVATE modernjk_shared_common modernjk_version modernjk_options modernjk_warnings modernjk_defines)

# the collision library as it was at the end of plan step 24's part 2, in floats (part2/, the namespace collision_part2,
# copied unchanged but for its name and an accessor of its geometry in oracle.h): what the library computed in double
# since part 3 is compared with
add_library(collision_part2 STATIC part2/debug.cpp part2/hierarchy.cpp part2/load.cpp part2/patch.cpp part2/trace.cpp part2/vector.cpp
	part2/winding.cpp part2/world.cpp)
target_include_directories(collision_part2 PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(collision_part2 PUBLIC qlibm PRIVATE modernjk_options modernjk_defines netcodec_warnings vendored::fmt)

# the collision library as it was at the end of plan step 24's part 5 (part5/, the namespace collision_part5, copied
# unchanged but for its name): what part 6's decided fixes are told apart from, call by call, and what part 2's floats
# and the oracle of precision are compared with, as they were then
add_library(collision_part5 STATIC part5/debug.cpp part5/hierarchy.cpp part5/load.cpp part5/patch.cpp part5/trace.cpp part5/vector.cpp
	part5/world.cpp)
target_include_directories(collision_part5 PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(collision_part5 PUBLIC qlibm PRIVATE modernjk_options modernjk_defines netcodec_warnings vendored::fmt)

add_executable(collision_replay replay.cpp judge.cpp precision.cpp shots.cpp)
target_link_libraries(collision_replay PRIVATE modernjk_collision collision_part2 collision_part5 collision_reference modernjk_options modernjk_defines
	netcodec_warnings vendored::fmt)
if(WIN32)
	# windows.h (its sampler) defines min and max as macros, which break std::min and std::max
	target_compile_definitions(collision_replay PRIVATE NOMINMAX)
endif()

# the single player's collision before the library (reference_sp/, its files as they were, with the single player's
# qcommon.h of then, which declares the interface they define), with the few engine functions they call
# (reference_sp/stubs.cpp), built against the single player's headers, for Jedi Academy and for Jedi Outcast (JK2_MODE:
# its swamp water); tools of their own, its functions having the names of the multiplayer's (replay_sp.cpp)
foreach(game sp jo)
	add_executable(collision_replay_${game} replay_sp.cpp reference_sp/cm_load.cpp reference_sp/cm_patch.cpp reference_sp/cm_polylib.cpp
		reference_sp/cm_test.cpp reference_sp/cm_trace.cpp reference_sp/stubs.cpp)
	target_include_directories(collision_replay_${game} PRIVATE "${PROJECT_SOURCE_DIR}/src/code/qcommon" "${PROJECT_SOURCE_DIR}/src/code"
		"${PROJECT_SOURCE_DIR}/src")
	target_compile_definitions(collision_replay_${game} PRIVATE _JK2EXE)
	target_link_libraries(collision_replay_${game} PRIVATE modernjk_collision modernjk_shared_common modernjk_options modernjk_warnings
		modernjk_defines vendored::fmt)
endforeach()
target_compile_definitions(collision_replay_jo PRIVATE JK2_MODE)

# the files kept as they were count a facet's planes without reading the count, which GCC sees from its version 16
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	set_source_files_properties(reference/cm_patch.cpp reference_sp/cm_patch.cpp PROPERTIES COMPILE_OPTIONS -Wno-unused-but-set-variable)
endif()
