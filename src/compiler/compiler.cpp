#include "compiler/compiler.h"

#include <fstream>
#include <system_error>

#include "util/process.h"

namespace grepl {
namespace {

constexpr const char* kSourceStem = "session";
constexpr const char* kExecutableStem = "program";

std::string trim_trailing_newlines(std::string text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    return text;
}

/// Hide the temporary directory from diagnostics: show "<repl>" instead.
void replace_all(std::string& text, const std::string& from, const std::string& to) {
    if (from.empty()) {
        return;
    }
    std::size_t position = 0;
    while ((position = text.find(from, position)) != std::string::npos) {
        text.replace(position, from.size(), to);
        position += to.size();
    }
}

std::string combine_diagnostics(const std::filesystem::path& stdout_path,
                                const std::filesystem::path& stderr_path) {
    std::string combined = read_file_best_effort(stdout_path);
    const std::string errors = read_file_best_effort(stderr_path);
    if (!combined.empty() && !errors.empty() && combined.back() != '\n') {
        combined.push_back('\n');
    }
    combined += errors;
    return trim_trailing_newlines(std::move(combined));
}

}  // namespace

CompileOutcome compile_source(const LanguageSpec& spec,
                              const std::filesystem::path& compiler_path,
                              const std::filesystem::path& working_directory,
                              const std::string& source) {
    CompileOutcome outcome;

    const std::filesystem::path source_path =
        working_directory / (std::string{kSourceStem} + spec.source_extension);
    {
        std::ofstream stream{source_path, std::ios::binary | std::ios::trunc};
        if (!stream) {
            outcome.infrastructure_error =
                "cannot write source file: " + source_path.string();
            return outcome;
        }
        stream << source;
        stream.flush();
        if (!stream) {
            outcome.infrastructure_error =
                "cannot write source file: " + source_path.string();
            return outcome;
        }
    }

    outcome.executable_path = working_directory / kExecutableStem;
#ifdef _WIN32
    outcome.executable_path += ".exe";
#endif

    std::vector<std::string> arguments;
    arguments.push_back(compiler_path.string());
    if (!spec.standard_flag.empty()) {
        arguments.push_back(spec.standard_flag);
    }
    arguments.insert(arguments.end(), spec.extra_arguments.begin(), spec.extra_arguments.end());
    arguments.push_back("-O0");
    arguments.push_back("-o");
    arguments.push_back(outcome.executable_path.string());
    arguments.push_back(source_path.string());

    ProcessRequest request;
    request.argv = std::move(arguments);
    request.working_directory = working_directory;
    request.stdout_path = working_directory / "compiler.stdout";
    request.stderr_path = working_directory / "compiler.stderr";
    request.timeout = std::chrono::seconds(60);

    const ProcessOutcome process = run_process(request);
    if (!process.started) {
        outcome.infrastructure_error = process.error;
        return outcome;
    }

    outcome.diagnostics = combine_diagnostics(request.stdout_path, request.stderr_path);
    replace_all(outcome.diagnostics, source_path.string(), "<repl>");
    if (process.timed_out) {
        outcome.infrastructure_error = "compiler timed out";
        return outcome;
    }

    std::error_code ec;
    outcome.success =
        process.exit_code == 0 && std::filesystem::is_regular_file(outcome.executable_path, ec);
    return outcome;
}

RunOutcome run_binary(const std::filesystem::path& executable_path,
                      const std::filesystem::path& working_directory,
                      std::chrono::milliseconds timeout) {
    RunOutcome outcome;

    ProcessRequest request;
    request.argv = {executable_path.string()};
    request.working_directory = working_directory;
    request.stdout_path = working_directory / "program.stdout";
    request.stderr_path = working_directory / "program.stderr";
    request.timeout = timeout;

    const ProcessOutcome process = run_process(request);
    outcome.started = process.started;
    outcome.exit_code = process.exit_code;
    outcome.timed_out = process.timed_out;
    outcome.error = process.error;

    outcome.standard_output =
        trim_trailing_newlines(read_file_best_effort(request.stdout_path));
    outcome.standard_error = trim_trailing_newlines(read_file_best_effort(request.stderr_path));
    return outcome;
}

}  // namespace grepl
