#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace grepl {

/// Commands reserved for the REPL itself. Every command starts with ':'.
enum class CommandKind {
    Help,
    Quit,
    History,
    Languages,
    Lang,
    Compile,
    Run,
    Clear,
    Reset,
    Status,
    Unknown,
};

struct Command {
    CommandKind kind = CommandKind::Unknown;
    /// Text following the command name, trimmed. Empty when no argument.
    std::string argument;
};

/// Parse a REPL command.
///
/// Returns std::nullopt when the line is not a command (i.e. it does not start
/// with ':'), in which case the caller treats it as source code.
std::optional<Command> parse_command(std::string_view line);

/// Help text shown by :help.
std::string help_text();

}  // namespace grepl
