#include "util/terminal.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <ostream>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace grepl::terminal {
namespace {

constexpr const char* kAnsiClear = "\x1b[2J\x1b[H";

#ifndef _WIN32
bool is_standard_output(const std::ostream& out) {
    return &out == &std::cout;
}

bool destination_is_terminal(const std::ostream& out) {
    if (!is_standard_output(out)) {
        // Callers that pass another stream (tests, embedding) get ANSI output.
        return true;
    }
    if (::isatty(STDOUT_FILENO) == 0) {
        return false;
    }
    const char* term = std::getenv("TERM");
    return term == nullptr || std::strcmp(term, "dumb") != 0;
}
#endif

#ifdef _WIN32
bool clear_windows_console() {
    HANDLE handle = ::GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (handle == INVALID_HANDLE_VALUE || !::GetConsoleScreenBufferInfo(handle, &info)) {
        return false;
    }

    const DWORD cells = static_cast<DWORD>(info.dwSize.X) * static_cast<DWORD>(info.dwSize.Y);
    const COORD origin{0, 0};
    DWORD written = 0;
    if (!::FillConsoleOutputCharacterA(handle, ' ', cells, origin, &written)) {
        return false;
    }
    if (!::FillConsoleOutputAttribute(handle, info.wAttributes, cells, origin, &written)) {
        return false;
    }
    return ::SetConsoleCursorPosition(handle, origin) != 0;
}
#endif

}  // namespace

ClearResult clear_screen(std::ostream& out) {
#ifdef _WIN32
    if (&out == &std::cout) {
        if (clear_windows_console()) {
            return ClearResult::Cleared;
        }
        return ClearResult::Unsupported;
    }
    // Non-console streams (tests, embedding) get the standard sequence.
    out << kAnsiClear << std::flush;
    return out.good() ? ClearResult::Cleared : ClearResult::Failed;
#else
    if (!destination_is_terminal(out)) {
        return ClearResult::Unsupported;
    }
    out << kAnsiClear << std::flush;
    return out.good() ? ClearResult::Cleared : ClearResult::Failed;
#endif
}

}  // namespace grepl::terminal
