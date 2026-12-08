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

# Ghoul2's skeleton and test of the traces for the engines (the models' files checked, the skeleton's evaluation, the
# models' skinning for the traces, its cache, the exact sweep of a sphere against their triangles): one static library,
# built with the collision's strict warnings, its headers included from src/ (<shared/ghoul2/skin.h>); the file
# format is <shared/rd-common/mdx_format.h>. Position independent, for the client's renderer, a module
add_library(modernjk_ghoul2 STATIC file.cpp skeleton.cpp skin_cache.cpp trace.cpp tree.cpp)
target_include_directories(modernjk_ghoul2 PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_ghoul2 PUBLIC qlibm PRIVATE modernjk_options modernjk_defines netcodec_warnings vendored::fmt)
set_target_properties(modernjk_ghoul2 PROPERTIES POSITION_INDEPENDENT_CODE ON)
modernjk_clang_tidy_as_errors(modernjk_ghoul2)

# Ghoul2's libFuzzer targets (clang only): the skeleton's evaluation over any animation, hierarchy and overrides, the
# test of the traces over any surface, and the check of any model's file, an accepted one read as the engines read it
# (fuzz/); the library instrumented for its coverage, libFuzzer giving main();
# llvm-mingw's driver refuses -fsanitize=fuzzer, so there the coverage it implies and libFuzzer's archive from the
# compiler's resource folder, as the collision's fuzzers do
if(modernjk_BUILD_FUZZ_TESTS)
	add_executable(ghoul2_fuzz_skeleton fuzz/fuzz_skeleton.cpp)
	add_executable(ghoul2_fuzz_mesh fuzz/fuzz_mesh.cpp)
	add_executable(ghoul2_fuzz_load fuzz/fuzz_load.cpp)
	set(fuzzers ghoul2_fuzz_skeleton ghoul2_fuzz_mesh ghoul2_fuzz_load)
	foreach(target ${fuzzers})
		target_link_libraries(${target} PRIVATE modernjk_ghoul2 modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
		modernjk_clang_tidy_as_errors(${target}) # the library's checks (fuzz/.clang-tidy)
	endforeach()
	foreach(target modernjk_ghoul2 ${fuzzers})
		if(MINGW)
			target_compile_options(${target} PRIVATE -fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp)
		else()
			target_compile_options(${target} PRIVATE -fsanitize=fuzzer-no-link)
		endif()
	endforeach()
	if(MINGW)
		execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-resource-dir OUTPUT_VARIABLE clang_resources
			OUTPUT_STRIP_TRAILING_WHITESPACE)
	endif()
	foreach(target ${fuzzers})
		if(MINGW)
			target_link_libraries(${target} PRIVATE "${clang_resources}/lib/windows/libclang_rt.fuzzer-x86_64.a")
		else()
			target_link_options(${target} PRIVATE -fsanitize=fuzzer)
		endif()
	endforeach()
endif()
