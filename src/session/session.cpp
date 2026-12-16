#include "session/session.h"

#include <sstream>
#include <string_view>

namespace grepl {
namespace {

std::string_view trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::size_t count_lines(const std::string& text) {
    std::size_t lines = 0;
    for (const char ch : text) {
        if (ch == '\n') {
            ++lines;
        }
    }
    return lines;
}

bool starts_with(std::string_view text, std::string_view prefix) {
    return text.substr(0, prefix.size()) == prefix;
}

/// Heuristic: does this submission define a top-level entity (function,
/// namespace, ...) that must live outside main()?
bool looks_like_definition(std::string_view text) {
    const std::string_view trimmed = trim(text);
    if (trimmed.empty() || trimmed.back() != '}') {
        return false;
    }

    int parens = 0;
    char quote = '\0';
    std::size_t brace = std::string_view::npos;
    for (std::size_t i = 0; i < trimmed.size(); ++i) {
        const char c = trimmed[i];
        if (quote != '\0') {
            if (c == '\\') {
                ++i;
            } else if (c == quote) {
                quote = '\0';
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '(') {
            ++parens;
        } else if (c == ')') {
            --parens;
        } else if (c == '{' && parens == 0) {
            brace = i;
            break;
        }
    }
    if (brace == std::string_view::npos) {
        return false;
    }

    const std::string_view header = trim(trimmed.substr(0, brace));
    if (header.empty()) {
        return false;
    }
    if (header.back() != ')' && !starts_with(header, "namespace ")) {
        return false;
    }

    // A prototype, initialiser or assignment in the header means this is not
    // a definition (e.g. a lambda assigned to a variable).
    int depth = 0;
    for (const char c : header) {
        if (c == '(') {
            ++depth;
        } else if (c == ')') {
            --depth;
        } else if (depth == 0 && (c == ';' || c == '=')) {
            return false;
        }
    }

    const std::string_view keyword = header.substr(0, header.find_first_of(" \t("));
    static constexpr std::string_view kControl[] = {
        "if", "for", "while", "switch", "else", "do", "try", "catch", "return",
    };
    for (const std::string_view control : kControl) {
        if (keyword == control) {
            return false;
        }
    }
    return true;
}

void append_line(std::string& target, std::string_view line) {
    target.append(line).push_back('\n');
}

}  // namespace

Session::Session(const LanguageSpec& spec) : spec_(&spec) {}

void Session::append(const std::string& text) {
    if (looks_like_definition(text)) {
        append_line(prologue_, text);
        ++submissions_;
        return;
    }

    std::istringstream lines{text};
    std::string line;
    while (std::getline(lines, line)) {
        const std::string_view trimmed = trim(line);
        if (trimmed.empty()) {
            continue;
        }
        if (trimmed.front() == '#') {
            append_line(prologue_, line);
        } else {
            append_line(body_, line);
        }
    }
    ++submissions_;
}

void Session::reset() {
    prologue_.clear();
    body_.clear();
    submissions_ = 0;
}

Session::Checkpoint Session::checkpoint() const noexcept {
    return Checkpoint{prologue_.size(), body_.size(), submissions_};
}

void Session::restore(const Checkpoint& checkpoint) noexcept {
    prologue_.resize(checkpoint.prologue_size);
    body_.resize(checkpoint.body_size);
    submissions_ = checkpoint.submissions;
}

std::size_t Session::prologue_lines() const noexcept {
    return count_lines(prologue_);
}

std::size_t Session::body_lines() const noexcept {
    return count_lines(body_);
}

std::string Session::build_program() const {
    if (!spec_->implemented) {
        return {};
    }

    std::string program;
    program.reserve(prologue_.size() + body_.size() + 128);
    program.append(prologue_);
    program.append(spec_->main_declaration).append(" {\n");
    program.append(body_);
    program.append("    return 0;\n");
    program.append("}\n");
    return program;
}

}  // namespace grepl
