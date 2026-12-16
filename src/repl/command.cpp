#include "repl/command.h"

#include <algorithm>
#include <cctype>

namespace grepl {
namespace {

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return text;
}

}  // namespace

std::optional<Command> parse_command(std::string_view line) {
    line = trim(line);
    if (line.empty() || line.front() != ':') {
        return std::nullopt;
    }

    const std::size_t name_end = line.find_first_of(" \t");
    const std::string_view name = line.substr(1, name_end == std::string_view::npos
                                                     ? std::string_view::npos
                                                     : name_end - 1);
    const std::string_view rest =
        name_end == std::string_view::npos ? std::string_view{} : trim(line.substr(name_end));

    Command command;
    command.argument = std::string{rest};

    if (name == "help") {
        command.kind = CommandKind::Help;
    } else if (name == "quit" || name == "exit") {
        command.kind = CommandKind::Quit;
    } else if (name == "history") {
        command.kind = CommandKind::History;
    } else {
        command.kind = CommandKind::Unknown;
    }
    return command;
}

std::string help_text() {
    return
        "Commands:\n"
        "  :help              Show this help.\n"
        "  :quit, :exit       Leave the REPL.\n"
        "  :history           Show input history.\n"
        "\n"
        "Any other input is treated as source code for the current language.\n";
}

}  // namespace grepl
