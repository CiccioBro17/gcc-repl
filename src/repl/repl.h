#pragma once

#include <iosfwd>
#include <string>
#include <vector>

#include "repl/command.h"

namespace grepl {

/// The interactive Read-Eval-Print Loop.
///
/// Owns the input/output streams it was given (by reference) and all
/// interactive state. One instance corresponds to one shell process.
class Repl {
public:
    Repl(std::istream& in, std::ostream& out, std::ostream& err);

    /// Run until :quit, :exit or end of input. Returns the process exit code.
    int run();

private:
    std::string prompt() const;
    void show_help() const;
    void show_history() const;
    /// Handle a REPL command. Returns false when the REPL should stop.
    bool handle_command(const Command& command);

    std::istream& in_;
    std::ostream& out_;
    std::ostream& err_;
    std::vector<std::string> history_;
};

}  // namespace grepl
