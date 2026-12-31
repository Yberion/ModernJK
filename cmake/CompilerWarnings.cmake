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

# The compiler warnings of the project's targets, after cpp-best-practices/cmake_template (cmake/CompilerWarnings.cmake),
# whose list is not taken as it is: each set below is chosen for this code.
#
# Two sets, each given to its targets through an interface target:
#  - modernjk_set_project_warnings: the game's and the engines' level, the same checks on the three compilers: -Wall
#    and -Wsign-compare for GCC and clang, MSVC's default level with the numbers that match them;
#  - modernjk_set_netcodec_warnings: netcodec's strict set, always as errors (netcodec is clean under it).
# They become one set once the game's code is clean under netcodec's.

function(modernjk_set_project_warnings target warnings_as_errors)
	if(MSVC)
		# MSVC's default level, and what GCC's and clang's -Wall and -Wsign-compare check that it does not report at
		# that level, raised to level 1 (Microsoft's table gives them level 3, 4 or off by default); a bool mixed with
		# an integer (C4805) is level 1 already
		set(warnings
			/W1
			/w14018 /w14389 # signed and unsigned mismatch, in a comparison and in == or !=
			/w14701 /w14703 # local variable or pointer perhaps used uninitialised
			/w14189 /w14101 # local variable initialised but not used, local variable not used
			/w14505 # unused function with internal linkage
			# an enumerator a switch without default does not handle
			/w14062)
		if(warnings_as_errors)
			list(APPEND warnings /WX)
		endif()
	else()
		set(warnings
			-Wall
			# a signed and unsigned comparison: GCC's -Wall has it in C++ only, clang's not at all
			-Wsign-compare
			# a /* inside a comment: OpenJK's code has many, harmless
			-Wno-comment
			# offsetof on classes that are not standard-layout: the field tables (msg.cpp, the save games) use it
			$<$<COMPILE_LANGUAGE:CXX>:-Wno-invalid-offsetof>)
		if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
			# a class enum given to a printf-like function's %i or %d, which -Wformat accepts
			list(APPEND warnings $<$<COMPILE_LANGUAGE:CXX>:-Wformat-pedantic>)
		endif()
		if(warnings_as_errors)
			list(APPEND warnings -Werror)
			if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
				# GCC's link-time optimization reports at the link what it finds across files (-Wodr,
				# -Wlto-type-mismatch, the warnings of the code inlined from another file): errors too
				target_link_options(${target} INTERFACE -Werror
					# GCC 16 sees there, in {fmt}'s write2digits, a write before a buffer; its sizes rule it out
					-Wno-stringop-overflow)
			endif()
		endif()
	endif()
	target_compile_options(${target} INTERFACE ${warnings})
endfunction()

function(modernjk_set_netcodec_warnings target)
	set(msvc_warnings
		/W4
		/w14242 # conversion, possible loss of data
		/w14254 # operator conversion of bit fields, possible loss of data
		/w14263 # member function does not override any base class virtual member function
		/w14265 # class has virtual functions, but its destructor is not virtual
		/w14287 # unsigned / negative constant mismatch
		/we4289 # loop control variable used outside the for-loop scope
		/w14296 # expression is always true or false
		/w14311 # pointer truncation
		/w14545 /w14546 /w14547 /w14549 # suspicious comma expressions
		/w14555 # expression has no effect
		/w14619 # pragma warning: there is no warning number
		/w14640 # thread-unsafe static member initialisation
		/w14826 # sign-extended conversion
		/w14905 /w14906 # string literal cast to LPSTR / LPWSTR
		/w14928 # illegal copy-initialisation
		/permissive-
		/WX)
	set(clang_warnings
		-Wall -Wextra -Wpedantic
		-Wshadow
		-Wnon-virtual-dtor
		-Wold-style-cast
		-Wcast-align
		-Wunused
		-Woverloaded-virtual
		-Wconversion
		-Wsign-conversion
		-Wnull-dereference
		-Wdouble-promotion
		-Wformat=2
		-Wimplicit-fallthrough
		-Werror)
	set(gcc_warnings
		${clang_warnings}
		-Wmisleading-indentation
		-Wduplicated-cond
		-Wduplicated-branches
		-Wlogical-op
		-Wuseless-cast
		-Wsuggest-override)
	if(MSVC)
		target_compile_options(${target} INTERFACE ${msvc_warnings})
	elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
		target_compile_options(${target} INTERFACE ${clang_warnings})
	elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		target_compile_options(${target} INTERFACE ${gcc_warnings})
		# the warnings of the link-time optimization, but for the one on {fmt} (above)
		target_link_options(${target} INTERFACE -Werror -Wno-stringop-overflow)
	else()
		message(AUTHOR_WARNING "No warning set for the compiler '${CMAKE_CXX_COMPILER_ID}'")
	endif()
endfunction()
