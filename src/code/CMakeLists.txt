#============================================================================
# Copyright (C) 2013 - 2018, OpenJK contributors
# Copyright (C) 2026, ModernJK contributors
#
# This file is part of the OpenJK source code.
#
# OpenJK is free software; you can redistribute it and/or modify it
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

# Jedi Academy's single player: its game module and the renderers (each in its folder), and the engine, defined here
# since its sources span the tree. Jedi Outcast's engine and renderer are the same sources built with JK2_MODE.

if(modernjk_BUILD_SP)
	add_subdirectory(game)
endif()
add_subdirectory(rd-vanilla)

add_library(sp_engine_common INTERFACE)
target_sources(sp_engine_common INTERFACE
	client/cl_cgame.cpp
	client/cl_cin.cpp
	client/cl_console.cpp
	client/cl_input.cpp
	client/cl_keys.cpp
	client/cl_main.cpp
	client/cl_parse.cpp
	client/cl_scrn.cpp
	client/cl_ui.cpp
	client/vmachine.cpp
	qcommon/cm_engine.cpp
	qcommon/cmd.cpp
	qcommon/common.cpp
	qcommon/cvar.cpp
	qcommon/md4.cpp
	qcommon/msg.cpp
	qcommon/net_chan.cpp
	qcommon/ojk_saved_game.cpp
	qcommon/persistence.cpp
	qcommon/q_shared.cpp
	qcommon/stringed_ingame.cpp
	qcommon/stringed_interface.cpp
	qcommon/strip.cpp
	qcommon/mem_engine.cpp
	server/exe_headers.cpp
	server/sv_ccmds.cpp
	server/sv_client.cpp
	server/sv_game.cpp
	server/sv_init.cpp
	server/sv_main.cpp
	server/sv_savegame.cpp
	server/sv_snapshot.cpp
	server/sv_world.cpp
	ui/ui_atoms.cpp
	ui/ui_connect.cpp
	ui/ui_main.cpp
	ui/ui_saber.cpp
	ui/ui_shared.cpp
	ui/ui_syscalls.cpp)
target_include_directories(sp_engine_common INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
# _JK2EXE: the single player's engine (Jedi Academy's as well as Jedi Outcast's)
target_compile_definitions(sp_engine_common INTERFACE _JK2EXE)
target_link_libraries(sp_engine_common INTERFACE modernjk_version vendored::gsl_lite modernjk_shared_common
	modernjk_filesystem modernjk_safe_string modernjk_safe_files modernjk_sys_platform modernjk_client_engine modernjk_sound_engine
	modernjk_ui_menus modernjk_collision_engine modernjk_memory_engine)

if(modernjk_BUILD_SP)
	add_executable(modernjk_sp WIN32)
	set_target_properties(modernjk_sp PROPERTIES OUTPUT_NAME "modernjk_sp.${modernjk_ARCH}")
	if(WIN32)
		target_sources(modernjk_sp PRIVATE win32/winquake.rc)
	endif()
	target_link_libraries(modernjk_sp PRIVATE sp_engine_common modernjk_options modernjk_warnings modernjk_defines)
	install(TARGETS modernjk_sp RUNTIME DESTINATION "${modernjk_INSTALL_JKA}")
endif()

if(modernjk_BUILD_JK2)
	add_executable(openjo_sp WIN32)
	set_target_properties(openjo_sp PROPERTIES OUTPUT_NAME "openjo_sp.${modernjk_ARCH}")
	if(WIN32)
		target_sources(openjo_sp PRIVATE ../codeJK2/win32/winquake.rc)
	endif()
	target_compile_definitions(openjo_sp PRIVATE JK2_MODE)
	target_link_libraries(openjo_sp PRIVATE sp_engine_common modernjk_options modernjk_warnings modernjk_defines)
	install(TARGETS openjo_sp RUNTIME DESTINATION "${modernjk_INSTALL_JK2}")
endif()

# The single player's renderer fuzzed through the Ghoul2 calls its game module makes (ghoul2/fuzz/fuzz_calls_sp.cpp):
# the renderer's Ghoul2 files and its models' cache built here as the renderer builds them, the engine's parts and the
# drawing they call given by the target; Jedi Academy's (ghoul2_fuzz_calls_sp) on its models extracted into
# build/ghoul2/models, Jedi Outcast's (ghoul2_fuzz_calls_jo, JK2_MODE) on its own in build/ghoul2/jo/models
# (GHOUL2_FUZZ_MODELS for another folder). Clang only, instrumented for libFuzzer as the multiplayer's (src/codemp)
if(modernjk_BUILD_FUZZ_TESTS)
	# Ghoul2's engine side keeps the engine's shape and is not run through clang-tidy (GUIDELINES section 5): the library's
	# checks (src/shared/ghoul2/.clang-tidy, every finding an error) would otherwise apply to its files here
	set_source_files_properties(
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_API.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bolts.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bones.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_file.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_gore.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_misc.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skeleton.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skin_cache.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_surfaces.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_trace.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_triangle_trees.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_load.cpp
		PROPERTIES SKIP_LINTING ON)
	foreach(game IN ITEMS sp jo)
		set(fuzzer ghoul2_fuzz_calls_${game})
		add_executable(${fuzzer}
			ghoul2/fuzz/fuzz_calls_sp.cpp
			qcommon/q_shared.cpp
			rd-vanilla/G2_save.cpp
			rd-vanilla/tr_ghoul2.cpp
			rd-vanilla/tr_model.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_API.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bolts.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bones.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_file.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_gore.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_misc.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skeleton.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skin_cache.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_surfaces.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_trace.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_triangle_trees.cpp
			${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_load.cpp
			${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_model.cpp)
		# rd-vanilla: the renderer's tr_local.h for Ghoul2's shared files (src/shared/ghoul2/engine)
		target_include_directories(${fuzzer} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/rd-vanilla" "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
		target_compile_definitions(${fuzzer} PRIVATE RENDERER _JK2EXE)
		if(game STREQUAL "jo")
			target_compile_definitions(${fuzzer} PRIVATE JK2_MODE "GHOUL2_FUZZ_MODELS_DEFAULT=\"${PROJECT_SOURCE_DIR}/build/ghoul2/jo/models\"")
		else()
			target_compile_definitions(${fuzzer} PRIVATE "GHOUL2_FUZZ_MODELS_DEFAULT=\"${PROJECT_SOURCE_DIR}/build/ghoul2/models\"")
		endif()
		target_link_libraries(${fuzzer} PRIVATE vendored::gsl_lite modernjk_shared_common modernjk_safe_string modernjk_ghoul2 modernjk_options
			modernjk_warnings modernjk_defines)
		if(MINGW)
			target_compile_options(${fuzzer} PRIVATE -fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp)
			execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-resource-dir OUTPUT_VARIABLE clang_resources OUTPUT_STRIP_TRAILING_WHITESPACE)
			target_link_libraries(${fuzzer} PRIVATE "${clang_resources}/lib/windows/libclang_rt.fuzzer-x86_64.a")
		else()
			target_compile_options(${fuzzer} PRIVATE -fsanitize=fuzzer-no-link)
			target_link_options(${fuzzer} PRIVATE -fsanitize=fuzzer)
		endif()
	endforeach()
endif()
