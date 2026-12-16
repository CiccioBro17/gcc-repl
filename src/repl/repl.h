#pragma once

#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "languages/language.h"
#include "repl/command.h"
#include "repl/line_editor.h"
#include "session/session.h"

namespace grepl {

/// The interactive Read-Eval-Print Loop.
///
/// Owns all interactive state. One instance corresponds to one shell process.
/// Every language gets its own Session, so switching languages never discards
/// accumulated source.
class Repl {
public:
    Repl(std::istream& in, std::ostream& out, std::ostream& err);

    /// Run until :quit, :exit or end of input. Returns the process exit code.
    int run();

private:
    std::string prompt() const;
    void show_help() const;
    void show_history() const;
    void show_languages() const;
    void show_status() const;
    bool handle_command(const Command& command);

    /// Append one complete submission to the session and compile/run it.
    /// A submission that fails to compile is rolled back.
    void submit(const std::string& text);

    /// Add a logical entry to command history, skipping empty entries and
    /// consecutive duplicates.
    void remember(const std::string& entry);

    /// Create and select a session for the given language.
    bool select_language(std::string_view id, bool announce = true);

    /// Compile the current session's program, optionally executing it.
    /// Returns true when compilation succeeded.
    bool run_session(bool execute);

    Session* current_session();
    const Session* current_session() const;

    std::istream& in_;
    std::ostream& out_;
    std::ostream& err_;
    LineEditor editor_;
    std::map<std::string, Session> sessions_;
    std::string current_language_;
    std::vector<std::string> history_;
};

}  // namespace grepl
