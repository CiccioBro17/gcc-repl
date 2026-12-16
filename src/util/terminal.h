#pragma once

#include <iosfwd>

namespace grepl::terminal {

enum class ClearResult {
    Cleared,      ///< The screen was cleared.
    Unsupported,  ///< The output is not an interactive supported terminal.
    Failed,       ///< The terminal reported an error.
};

/// Clear the visible screen and move the cursor to the top-left corner.
///
/// On POSIX this emits the standard ANSI sequence when `out` refers to an
/// interactive terminal; a non-terminal stream (a pipe, a file or a test
/// string stream) is told apart from the real standard output to avoid writing
/// escape codes into logs. On Windows the console API is preferred and ANSI
/// is used for redirected/ANSI-capable streams.
///
/// Only the display is affected: no REPL state, session or history is touched.
ClearResult clear_screen(std::ostream& out);

}  // namespace grepl::terminal
