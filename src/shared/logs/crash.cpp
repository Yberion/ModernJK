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

// The crashes: on Windows the unhandled exceptions, whatever the thread, and abort(); on Linux and macOS the signals of a
// faulty instruction. Out of reach: a program killed from outside, one that Windows ends at once (__fastfail: a damaged
// heap or stack), and a stack that overflows in another thread than the main one. SIGTRAP, SIGABRT and SIGBUS are the
// engines' on Linux (Sys_SigHandler), which end the program by exit(), where the logs are closed.

#include "logs.h"

#include <csignal>
#include <cstddef>
#include <tuple>

#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/common_interface_defs.h>
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h> // IWYU pragma: keep
#else
#include <array>
#include <signal.h> // NOLINT(modernize-deprecated-headers): sigaction is not in <csignal>
#endif

namespace logs {

namespace {

constexpr std::size_t HANDLER_STACK_SIZE = std::size_t{64} * 1024; // what is left to the handler of a stack that overflowed

#ifdef _WIN32

// NOLINTBEGIN(misc-include-cleaner): <windows.h> includes the headers of its parts

// What was there before; null: nothing
LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): the system gives a handler nothing of ours

LONG WINAPI OnException(EXCEPTION_POINTERS* exception) noexcept
{
    Rescue();
    return previousFilter != nullptr ? previousFilter(exception) : EXCEPTION_CONTINUE_SEARCH;
}

// abort() goes on when it returns
void OnAbort(int /*signal*/) noexcept
{
    Rescue();
}

void SetHandlers() noexcept
{
    ULONG keptStack = HANDLER_STACK_SIZE;
    std::ignore = SetThreadStackGuarantee(&keptStack);
    previousFilter = SetUnhandledExceptionFilter(&OnException);
    std::ignore = std::signal(SIGABRT, &OnAbort);
}

// NOLINTEND(misc-include-cleaner)

#else

// The system's own handling is back already (SA_RESETHAND): the faulty instruction runs again on return, and crashes as
// without us. A signal that a program sent, which Linux marks by a code of 0 or less, has nothing to run again.
extern "C" [[maybe_unused]] void OnCrash(int number, siginfo_t* info, void* /*context*/)
{
    Rescue();

    if (info->si_code <= 0)
        std::ignore = raise(number);
}

[[maybe_unused]] void SetHandlers() noexcept
{
    // Where the handler runs: a stack that overflowed has no room left for it
    alignas(std::max_align_t) static std::array<std::byte, HANDLER_STACK_SIZE> handlerStack;
    stack_t stack{};
    stack.ss_sp = handlerStack.data();
    stack.ss_size = handlerStack.size();
    std::ignore = sigaltstack(&stack, nullptr);

    struct sigaction action{};
    action.sa_sigaction = &OnCrash; // NOLINT(cppcoreguidelines-pro-type-union-access): the system's own union
    action.sa_flags = static_cast<int>(static_cast<unsigned>(SA_ONSTACK) | SA_SIGINFO | SA_NODEFER | SA_RESETHAND);
    std::ignore = sigemptyset(&action.sa_mask);

    for (const int number : {SIGSEGV, SIGILL, SIGFPE})
        std::ignore = sigaction(number, &action, nullptr);
}

#endif

} // namespace

void RescueOnCrash() noexcept
{
    Flush(); // the logs' memory taken now, not in a crash
#ifdef __SANITIZE_ADDRESS__
    // AddressSanitizer ends the program itself on what it finds; on Windows it leaves abort() and a stack that overflowed
    __sanitizer_set_death_callback(&Rescue);
#endif
#if defined(_WIN32) || !defined(__SANITIZE_ADDRESS__)
    SetHandlers();
#endif
}

} // namespace logs
