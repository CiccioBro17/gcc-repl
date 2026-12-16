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

}  // namespace

Session::Session(const LanguageSpec& spec) : spec_(&spec) {}

void Session::append(const std::string& text) {
    std::istringstream lines{text};
    std::string line;
    while (std::getline(lines, line)) {
        const std::string_view trimmed = trim(line);
        if (trimmed.empty()) {
            continue;
        }
        if (trimmed.front() == '#') {
            prologue_.append(line).push_back('\n');
        } else {
            body_.append(line).push_back('\n');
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
