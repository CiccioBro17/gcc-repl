#include "repl/repl.h"

#include <iostream>

namespace grepl {
namespace {

std::string trim_copy(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

}  // namespace

Repl::Repl(std::istream& in, std::ostream& out, std::ostream& err)
    : in_(in), out_(out), err_(err) {}

std::string Repl::prompt() const {
    return "gcc-repl> ";
}

int Repl::run() {
    out_ << "gcc-repl 0.1.0 - type :help for commands, :quit to exit\n";

    std::string line;
    while (true) {
        out_ << prompt() << std::flush;
        if (!std::getline(in_, line)) {
            out_ << "\n";
            break;
        }
        const std::string trimmed = trim_copy(line);
        if (trimmed.empty()) {
            continue;
        }

        history_.push_back(trimmed);

        if (const auto command = parse_command(trimmed)) {
            if (!handle_command(*command)) {
                break;
            }
            continue;
        }

        err_ << "No language selected. Use :lang <id> to choose one.\n";
    }
    return 0;
}

void Repl::show_help() const {
    out_ << help_text();
}

void Repl::show_history() const {
    for (std::size_t i = 0; i < history_.size(); ++i) {
        out_ << "  " << (i + 1) << "  " << history_[i] << '\n';
    }
}

bool Repl::handle_command(const Command& command) {
    switch (command.kind) {
        case CommandKind::Help:
            show_help();
            return true;
        case CommandKind::Quit:
            return false;
        case CommandKind::History:
            show_history();
            return true;
        case CommandKind::Unknown:
            break;
    }
    err_ << "Unknown command. Type :help for the list of commands.\n";
    return true;
}

}  // namespace grepl
