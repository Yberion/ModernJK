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

# The multiplayer: the message codec (netcodec), the bot library, the modules (each in its own folder) and the two
# engines, the client and the dedicated server, defined here since their sources span the tree.

if(modernjk_BUILD_MP_CLIENT OR modernjk_BUILD_MP_SERVER OR BUILD_TESTING OR modernjk_BUILD_BENCHMARKS
		OR modernjk_BUILD_TOOLS OR modernjk_BUILD_FUZZ_TESTS)
	add_subdirectory(netcodec)
endif()
if(modernjk_BUILD_MP_GAME)
	add_subdirectory(game)
endif()
if(modernjk_BUILD_MP_CLIENT)
	add_subdirectory(cgame)
	add_subdirectory(ui)
	add_subdirectory(rd-vanilla)
endif()
# The multiplayer's renderers fuzzed through the Ghoul2 calls their modules make (ghoul2/fuzz/fuzz_calls.cpp): the
# dedicated server's (ghoul2_fuzz_calls) through the server's game API, its sources built here as the server builds
# them, the engine's parts they call given by the target; the client's (ghoul2_fuzz_calls_cl) through the game's, the
# cgame's and the UI's, with the drawing, its Ghoul2 files and its models' cache built here as the renderer builds them,
# the rest of the renderer given by the target. The game's models extracted into build/ghoul2/models
# (GHOUL2_FUZZ_MODELS for another folder). Clang only, instrumented for libFuzzer as the other fuzzers (llvm-mingw's
# driver refuses -fsanitize=fuzzer: the coverage it implies and libFuzzer's archive)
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
	set(ghoul2_fuzz_shared
		ghoul2/fuzz/fuzz_calls.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_API.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bolts.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bones.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_file.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_gore.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_misc.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_surfaces.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skin_cache.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_trace.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_triangle_trees.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_load.cpp
		${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_model.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skeleton.cpp
		rd-common/tr_ghoul2_common.cpp
		qcommon/q_shared.cpp)
	add_executable(ghoul2_fuzz_calls
		${ghoul2_fuzz_shared}
		rd-dedicated/tr_backend.cpp
		rd-dedicated/tr_ghoul2.cpp
		rd-dedicated/tr_init.cpp
		rd-dedicated/tr_main.cpp
		rd-dedicated/tr_mesh.cpp
		rd-dedicated/tr_model.cpp
		rd-dedicated/tr_shader.cpp
		rd-dedicated/tr_skin.cpp)
	# the renderer's folder: its tr_local.h for Ghoul2's shared files (src/shared/ghoul2/engine)
	target_include_directories(ghoul2_fuzz_calls PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/rd-dedicated" "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	target_compile_definitions(ghoul2_fuzz_calls PRIVATE DEDICATED)
	add_executable(ghoul2_fuzz_calls_cl
		${ghoul2_fuzz_shared}
		rd-vanilla/tr_ghoul2.cpp
		rd-vanilla/tr_model.cpp)
	target_include_directories(ghoul2_fuzz_calls_cl PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/rd-vanilla" "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	foreach(fuzzer IN ITEMS ghoul2_fuzz_calls ghoul2_fuzz_calls_cl)
		# RENDERER: the instances reached as the renderer's own (G2_types.h)
		target_compile_definitions(${fuzzer} PRIVATE RENDERER "GHOUL2_FUZZ_MODELS_DEFAULT=\"${PROJECT_SOURCE_DIR}/build/ghoul2/models\"")
		target_link_libraries(${fuzzer} PRIVATE modernjk_shared_common modernjk_ghoul2 modernjk_options modernjk_warnings modernjk_defines)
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

if(NOT modernjk_BUILD_MP_CLIENT AND NOT modernjk_BUILD_MP_SERVER)
	return()
endif()

add_subdirectory(botlib)

# What both engines compile: the common layer, the server (the client hosts games too) and the scripts
add_library(mp_engine_common INTERFACE)
target_sources(mp_engine_common INTERFACE
	icarus/BlockStream.cpp
	icarus/GameInterface.cpp
	icarus/Instance.cpp
	icarus/Interface.cpp
	icarus/Memory.cpp
	icarus/Q3_Interface.cpp
	icarus/Q3_Registers.cpp
	icarus/Sequence.cpp
	icarus/Sequencer.cpp
	icarus/TaskManager.cpp
	qcommon/GenericParser2.cpp
	qcommon/RoffSystem.cpp
	qcommon/cm_engine.cpp
	qcommon/cmd.cpp
	qcommon/common.cpp
	qcommon/cvar.cpp
	qcommon/demo_record.cpp
	qcommon/huffman.cpp
	qcommon/md4.cpp
	qcommon/md5.cpp
	qcommon/msg.cpp
	qcommon/net_chan.cpp
	qcommon/net_ip.cpp
	qcommon/persistence.cpp
	qcommon/q_shared.cpp
	qcommon/stringed_ingame.cpp
	qcommon/stringed_interface.cpp
	qcommon/vm.cpp
	qcommon/mem_engine.cpp
	server/NPCNav/navigator.cpp
	server/sv_bot.cpp
	server/sv_ccmds.cpp
	server/sv_challenge.cpp
	server/sv_client.cpp
	server/sv_game.cpp
	server/sv_gameapi.cpp
	server/sv_init.cpp
	server/sv_main.cpp
	server/sv_net_chan.cpp
	server/sv_netcodec.cpp
	server/sv_snapshot.cpp
	server/sv_world.cpp
	../shared/sys/snapvector.cpp)
target_include_directories(mp_engine_common INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
# the network's receive thread (qcommon/net_ip.cpp)
find_package(Threads REQUIRED)
target_link_libraries(mp_engine_common INTERFACE botlib netcodec::netcodec modernjk_shared_common modernjk_filesystem
	modernjk_collision_engine modernjk_logs modernjk_memory_engine modernjk_version Threads::Threads)
if(WIN32)
	target_link_libraries(mp_engine_common INTERFACE wsock32)
endif()

if(modernjk_BUILD_MP_CLIENT)
	add_executable(modernjk WIN32)
	set_target_properties(modernjk PROPERTIES OUTPUT_NAME "modernjk.${modernjk_ARCH}")
	target_sources(modernjk PRIVATE
		client/FXExport.cpp
		client/FxPrimitives.cpp
		client/FxScheduler.cpp
		client/FxSystem.cpp
		client/FxTemplate.cpp
		client/FxUtil.cpp
		client/cl_cgame.cpp
		client/cl_cgameapi.cpp
		client/cl_cin.cpp
		client/cl_console.cpp
		client/cl_input.cpp
		client/cl_keys.cpp
		client/cl_lan.cpp
		client/cl_main.cpp
		client/cl_net_chan.cpp
		client/cl_netcodec.cpp
		client/cl_parse.cpp
		client/cl_scrn.cpp
		client/cl_ui.cpp
		client/cl_uiapi.cpp)
	if(WIN32)
		target_sources(modernjk PRIVATE win32/modernjk.rc)
	endif()
	target_link_libraries(modernjk PRIVATE mp_engine_common modernjk_sys_platform modernjk_client_engine modernjk_sound_engine modernjk_options
		modernjk_warnings modernjk_defines)
	install(TARGETS modernjk RUNTIME DESTINATION "${modernjk_INSTALL_JKA}")
endif()

if(modernjk_BUILD_MP_SERVER)
	add_executable(modernjkded)
	set_target_properties(modernjkded PROPERTIES OUTPUT_NAME "modernjkded.${modernjk_ARCH}")
	# the dedicated server's renderer (the models' bones and tags, for the server's traces) and the null client
	target_sources(modernjkded PRIVATE
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_API.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bolts.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bones.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_file.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_gore.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_misc.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_surfaces.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skin_cache.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_trace.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_triangle_trees.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_load.cpp
		${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_model.cpp
		${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skeleton.cpp
		null/null_client.cpp
		null/null_renderer.cpp
		rd-common/tr_ghoul2_common.cpp
		rd-dedicated/tr_backend.cpp
		rd-dedicated/tr_ghoul2.cpp
		rd-dedicated/tr_init.cpp
		rd-dedicated/tr_main.cpp
		rd-dedicated/tr_mesh.cpp
		rd-dedicated/tr_model.cpp
		rd-dedicated/tr_shader.cpp
		rd-dedicated/tr_skin.cpp)
	if(WIN32)
		target_sources(modernjkded PRIVATE win32/modernjkded.rc)
	endif()
	# RENDERER: the instances reached as its renderer's own (G2_types.h); rd-dedicated: the renderer's tr_local.h for
	# Ghoul2's shared files (src/shared/ghoul2/engine)
	target_compile_definitions(modernjkded PRIVATE DEDICATED RENDERER)
	target_include_directories(modernjkded PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/rd-dedicated")
	target_link_libraries(modernjkded PRIVATE mp_engine_common modernjk_sys_dedicated modernjk_ghoul2 modernjk_options
		modernjk_warnings modernjk_defines)
	install(TARGETS modernjkded RUNTIME DESTINATION "${modernjk_INSTALL_JKA}")
endif()
