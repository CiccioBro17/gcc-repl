#pragma once

#include <chrono>
#include <filesystem>
#include <string>

#include "languages/language.h"

namespace grepl {

struct CompileOutcome {
    bool success = false;
    /// Combined compiler stdout and stderr, preserved verbatim.
    std::string diagnostics;
    std::filesystem::path executable_path;
    /// Set when the compiler could not be run or the source file could not be
    /// written; `diagnostics` is empty in that case.
    std::string infrastructure_error;
};

struct RunOutcome {
    bool started = false;
    int exit_code = -1;
    bool timed_out = false;
    std::string standard_output;
    std::string standard_error;
    std::string error;  ///< Infrastructure failure reason.
};

/// Write `source` to the working directory and invoke the language compiler.
///
/// The compiler is started directly with an argument vector; no shell is
/// involved. Output and diagnostics are captured in `outcome.diagnostics`.
CompileOutcome compile_source(const LanguageSpec& spec,
                              const std::filesystem::path& compiler_path,
                              const std::filesystem::path& working_directory,
                              const std::string& source);

/// Execute a compiled binary, capturing stdout and stderr.
RunOutcome run_binary(const std::filesystem::path& executable_path,
                      const std::filesystem::path& working_directory,
                      std::chrono::milliseconds timeout = std::chrono::seconds(10));

}  // namespace grepl
