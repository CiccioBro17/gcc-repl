#include "repl/repl.h"

#include <algorithm>
#include <iostream>
#include <string_view>

#include "compiler/compiler.h"
#include "repl/input.h"
#include "util/temp_dir.h"
#include "util/terminal.h"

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

const char* availability_label(const LanguageAvailability& language) {
    if (!language.spec->implemented) {
        return "not implemented";
    }
    return language.compiler_found() ? "ready" : "compiler not found";
}

void print_block(std::ostream& stream, const std::string& text) {
    if (text.empty()) {
        return;
    }
    stream << text;
    if (text.back() != '\n') {
        stream << '\n';
    }
}

}  // namespace

Repl::Repl(std::istream& in, std::ostream& out, std::ostream& err)
    : in_(in), out_(out), err_(err), editor_(in, out) {
    if (const auto language = default_language()) {
        select_language(language->spec->id, /*announce=*/false);
    }
}

std::string Repl::prompt() const {
    if (current_language_.empty()) {
        return "gcc-repl> ";
    }
    return "gcc-repl[" + current_language_ + "]> ";
}

int Repl::run() {
    out_ << "gcc-repl 0.1.0 - type :help for commands, :quit to exit\n";
    if (current_language_.empty()) {
        err_ << "No usable language found. Use :languages to inspect your installation.\n";
    }

    std::string pending;
    while (true) {
        const std::string current_prompt = pending.empty() ? prompt() : std::string{"... "};
        HighlightLanguage highlight = HighlightLanguage::None;
        if (current_language_ == "c") {
            highlight = HighlightLanguage::C;
        } else if (current_language_ == "cpp") {
            highlight = HighlightLanguage::Cpp;
        }
        const LineEditor::Read read =
            editor_.read_line(current_prompt, history_, highlight);

        if (read.status == LineEditor::Read::Status::EndOfFile) {
            out_ << "\n";
            if (!pending.empty()) {
                submit(pending);
            }
            break;
        }
        if (read.status == LineEditor::Read::Status::Interrupted) {
            pending.clear();
            editor_.finish_submission();
            continue;
        }

        const std::string trimmed = trim_copy(read.text);

        if (pending.empty()) {
            if (trimmed.empty()) {
                continue;
            }
            if (const auto command = parse_command(trimmed)) {
                remember(trimmed);
                if (!handle_command(*command)) {
                    break;
                }
                editor_.finish_submission();
                continue;
            }
            if (current_session() == nullptr) {
                err_ << "No language selected. Use :lang <id> to choose one.\n";
                continue;
            }
            pending = read.text;
        } else {
            if (trimmed.empty()) {
                // A blank line forces the pending input to be submitted.
                submit(pending);
                pending.clear();
                continue;
            }
            pending += '\n';
            pending += read.text;
        }

        if (!needs_continuation(pending)) {
            submit(pending);
            pending.clear();
        }
    }
    return 0;
}

void Repl::remember(const std::string& entry) {
    const std::string trimmed = trim_copy(entry);
    if (trimmed.empty()) {
        return;
    }
    if (!history_.empty() && history_.back() == trimmed) {
        return;
    }
    history_.push_back(trimmed);
}

void Repl::submit(const std::string& text) {
    remember(text);

    Session* session = current_session();
    if (session == nullptr) {
        err_ << "No language selected. Use :lang <id> to choose one.\n";
        editor_.finish_submission();
        return;
    }
    const Session::Checkpoint checkpoint = session->checkpoint();
    session->append(text);
    if (!run_session(/*execute=*/true)) {
        session->restore(checkpoint);
        err_ << "Submission discarded; the session source is unchanged.\n";
    }
    editor_.finish_submission();
}

void Repl::show_help() const {
    out_ << help_text();
}

void Repl::show_history() const {
    for (std::size_t i = 0; i < history_.size(); ++i) {
        out_ << "  " << (i + 1) << "  ";
        std::size_t start = 0;
        bool first_line = true;
        while (start <= history_[i].size()) {
            const std::size_t end = history_[i].find('\n', start);
            const std::size_t length =
                (end == std::string::npos ? history_[i].size() : end) - start;
            if (!first_line) {
                out_ << "     ";
            }
            out_ << history_[i].substr(start, length);
            if (end == std::string::npos) {
                break;
            }
            out_ << '\n';
            first_line = false;
            start = end + 1;
        }
        out_ << '\n';
    }
}

void Repl::show_languages() const {
    const auto languages = detect_languages();
    std::size_t width = 0;
    for (const LanguageAvailability& language : languages) {
        width = std::max(width, language.spec->id.size());
    }
    out_ << "Languages:\n";
    for (const LanguageAvailability& language : languages) {
        out_ << "  [" << (language.usable() ? 'x' : ' ') << "] " << language.spec->id
             << std::string(width - language.spec->id.size() + 2, ' ') << "("
             << language.spec->name << ") via " << language.spec->compiler << ": "
             << availability_label(language);
        if (language.compiler_found()) {
            out_ << " [" << language.compiler_path->string() << "]";
        }
        out_ << '\n';
    }
}

void Repl::show_status() const {
    const Session* session = current_session();
    if (session == nullptr) {
        out_ << "No language selected.\n";
        return;
    }
    const LanguageSpec& spec = session->language();
    const auto availability = describe_language(spec.id);
    out_ << "Language:   " << spec.id << " (" << spec.name << ")\n";
    out_ << "Compiler:   " << spec.compiler << " ("
         << (availability && availability->compiler_found()
                 ? availability->compiler_path->string()
                 : std::string{"not found"})
         << ")\n";
    out_ << "Session:    " << session->submissions() << " submission(s), "
         << session->body_lines() << " statement line(s), " << session->prologue_lines()
         << " prologue line(s)\n";
}

bool Repl::select_language(std::string_view id, bool announce) {
    const auto availability = describe_language(id);
    if (!availability) {
        err_ << "Unknown language: " << id << ". Use :languages to list them.\n";
        return false;
    }
    if (!availability->spec->implemented) {
        err_ << availability->spec->name << " (" << availability->spec->id
             << ") is known but not implemented yet.\n";
        return false;
    }
    if (!availability->compiler_found()) {
        err_ << "Compiler '" << availability->spec->compiler << "' for "
             << availability->spec->name << " was not found in PATH.\n";
        return false;
    }

    const bool is_new = !sessions_.contains(availability->spec->id);
    if (is_new) {
        sessions_.try_emplace(availability->spec->id, *availability->spec);
    }
    current_language_ = availability->spec->id;

    if (announce) {
        if (is_new) {
            out_ << "Language set to " << availability->spec->name << " ("
                 << availability->spec->compiler << ").\n";
        } else {
            out_ << "Switched to " << availability->spec->name << " (existing session: "
                 << sessions_.at(current_language_).submissions() << " submission(s)).\n";
        }
    }
    return true;
}

Session* Repl::current_session() {
    const auto it = sessions_.find(current_language_);
    return it == sessions_.end() ? nullptr : &it->second;
}

const Session* Repl::current_session() const {
    const auto it = sessions_.find(current_language_);
    return it == sessions_.end() ? nullptr : &it->second;
}

bool Repl::run_session(bool execute) {
    Session* session = current_session();
    if (session == nullptr) {
        err_ << "No language selected. Use :lang <id> to choose one.\n";
        return false;
    }
    if (session->empty()) {
        err_ << "Nothing to " << (execute ? "run" : "compile")
             << ": the session is empty. Enter some source code first.\n";
        return false;
    }

    const LanguageSpec& spec = session->language();
    const auto availability = describe_language(spec.id);
    if (!availability || !availability->compiler_found()) {
        err_ << "Compiler '" << spec.compiler << "' for " << spec.name
             << " was not found in PATH.\n";
        return false;
    }

    std::string directory_error;
    auto temp_dir = TempDir::create(directory_error);
    if (!temp_dir) {
        err_ << directory_error << '\n';
        return false;
    }

    const CompileOutcome compiled = compile_source(spec, *availability->compiler_path,
                                                   temp_dir->path(), session->build_program());
    if (!compiled.diagnostics.empty()) {
        err_ << compiled.diagnostics << '\n';
    }
    if (!compiled.success) {
        if (!compiled.infrastructure_error.empty()) {
            err_ << "Compilation error: " << compiled.infrastructure_error << '\n';
        }
        err_ << "Compilation failed.\n";
        return false;
    }
    if (!execute) {
        out_ << "Compilation succeeded.\n";
        return true;
    }

    const RunOutcome ran = run_binary(compiled.executable_path, temp_dir->path());
    if (!ran.started) {
        err_ << "Execution failed: " << ran.error << '\n';
        return true;
    }
    print_block(out_, ran.standard_output);
    print_block(err_, ran.standard_error);
    if (ran.timed_out) {
        err_ << "[execution timed out]\n";
    } else if (ran.exit_code != 0) {
        err_ << "[process exited with status " << ran.exit_code << "]\n";
    }
    return true;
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
        case CommandKind::Languages:
            show_languages();
            return true;
        case CommandKind::Lang:
            if (command.argument.empty()) {
                if (current_language_.empty()) {
                    out_ << "No language selected.\n";
                } else {
                    out_ << current_language_ << '\n';
                }
                return true;
            }
            select_language(command.argument);
            return true;
        case CommandKind::Compile:
            run_session(/*execute=*/false);
            return true;
        case CommandKind::Run:
            run_session(/*execute=*/true);
            return true;
        case CommandKind::Clear: {
            const terminal::ClearResult result = terminal::clear_screen(out_);
            if (result == terminal::ClearResult::Unsupported) {
                err_ << "Screen clearing is not available: standard output is not an "
                        "interactive terminal.\n";
            } else if (result == terminal::ClearResult::Failed) {
                err_ << "Failed to clear the screen.\n";
            }
            return true;
        }
        case CommandKind::Reset: {
            Session* session = current_session();
            if (session == nullptr) {
                err_ << "No language selected.\n";
                return true;
            }
            session->reset();
            out_ << "Session reset.\n";
            return true;
        }
        case CommandKind::Status:
            show_status();
            return true;
        case CommandKind::Unknown:
            break;
    }
    err_ << "Unknown command. Type :help for the list of commands.\n";
    return true;
}

}  // namespace grepl
