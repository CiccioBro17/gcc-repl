#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

namespace grepl {

/// Result of running an external program (compiler or generated executable).
struct ProcessOutcome {
    bool started = false;  ///< exec succeeded and the child ran.
    int exit_code = -1;    ///< 128+signal when terminated by a signal.
    bool timed_out = false;
    std::string error;  ///< Human readable reason when the process failed.
};

struct ProcessRequest {
    /// argv[0] is looked up in PATH (or used as a path when it contains one).
    std::vector<std::string> argv;
    /// Child's working directory. Empty means inherit.
    std::filesystem::path working_directory;
    /// Files receiving the child's stdout/stderr. Must be writable.
    std::filesystem::path stdout_path;
    std::filesystem::path stderr_path;
    /// Hard limit on the child's lifetime.
    std::chrono::milliseconds timeout{std::chrono::seconds(60)};
    /// Optional input file; defaults to the null device.
    std::filesystem::path stdin_path;
};

/// Run a program without a shell, capturing output into files.
///
/// The argument vector is passed directly to execvp: no command string is
/// ever built or interpreted, so user input can never become shell syntax.
ProcessOutcome run_process(const ProcessRequest& request);

/// Read a text file, returning an empty string on failure.
std::string read_file_best_effort(const std::filesystem::path& path);

}  // namespace grepl
