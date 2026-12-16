#include "util/process.h"

#include <cerrno>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <thread>

#ifdef _WIN32
#error "gcc-repl currently supports POSIX process management only."
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace grepl {
namespace {

#ifndef _WIN32

int open_output_file(const std::filesystem::path& path) {
    return ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
}

[[noreturn]] void fail_in_child(int error_pipe, int code) {
    const int saved = errno;
    const ssize_t ignored = ::write(error_pipe, &saved, sizeof(saved));
    (void)ignored;
    ::_exit(code);
}

void redirect_standard_streams(const ProcessRequest& request, int error_pipe) {
    const int dev_null = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
    const int input = request.stdin_path.empty()
                          ? dev_null
                          : ::open(request.stdin_path.c_str(), O_RDONLY | O_CLOEXEC);
    if (input < 0 || ::dup2(input, STDIN_FILENO) < 0) {
        fail_in_child(error_pipe, 126);
    }
    if (input != dev_null) {
        ::close(input);
    }
    if (dev_null >= 0) {
        ::close(dev_null);
    }

    const int output = open_output_file(request.stdout_path);
    if (output < 0 || ::dup2(output, STDOUT_FILENO) < 0) {
        fail_in_child(error_pipe, 126);
    }
    ::close(output);

    const int error = open_output_file(request.stderr_path);
    if (error < 0 || ::dup2(error, STDERR_FILENO) < 0) {
        fail_in_child(error_pipe, 126);
    }
    ::close(error);
}

std::string describe_errno(int code) {
    return std::strerror(code);
}

#endif  // !_WIN32

}  // namespace

std::string read_file_best_effort(const std::filesystem::path& path) {
    std::ifstream stream{path, std::ios::binary};
    if (!stream) {
        return {};
    }
    return std::string{std::istreambuf_iterator<char>{stream},
                       std::istreambuf_iterator<char>{}};
}

ProcessOutcome run_process(const ProcessRequest& request) {
    ProcessOutcome outcome;
    if (request.argv.empty()) {
        outcome.error = "empty argument vector";
        return outcome;
    }

#ifndef _WIN32
    int error_pipe[2];
    if (::pipe(error_pipe) != 0) {
        outcome.error = "cannot create pipe: " + describe_errno(errno);
        return outcome;
    }
    ::fcntl(error_pipe[0], F_SETFD, FD_CLOEXEC);
    ::fcntl(error_pipe[1], F_SETFD, FD_CLOEXEC);

    const pid_t child = ::fork();
    if (child < 0) {
        ::close(error_pipe[0]);
        ::close(error_pipe[1]);
        outcome.error = "cannot fork: " + describe_errno(errno);
        return outcome;
    }

    if (child == 0) {
        ::close(error_pipe[0]);

        if (!request.working_directory.empty() &&
            ::chdir(request.working_directory.c_str()) != 0) {
            fail_in_child(error_pipe[1], 126);
        }
        redirect_standard_streams(request, error_pipe[1]);

        std::vector<char*> argv;
        argv.reserve(request.argv.size() + 1);
        for (const std::string& argument : request.argv) {
            argv.push_back(const_cast<char*>(argument.c_str()));
        }
        argv.push_back(nullptr);

        ::execvp(argv[0], argv.data());
        fail_in_child(error_pipe[1], 127);
    }

    ::close(error_pipe[1]);

    int spawn_errno = 0;
    const ssize_t read_result = ::read(error_pipe[0], &spawn_errno, sizeof(spawn_errno));
    ::close(error_pipe[0]);

    int status = 0;
    if (read_result > 0) {
        ::waitpid(child, &status, 0);
        outcome.error = "cannot start '" + request.argv.front() + "': " +
                        describe_errno(spawn_errno);
        return outcome;
    }

    outcome.started = true;
    const auto deadline = std::chrono::steady_clock::now() + request.timeout;

    while (true) {
        const pid_t result = ::waitpid(child, &status, WNOHANG);
        if (result == child) {
            break;
        }
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            outcome.error = "waitpid failed: " + describe_errno(errno);
            return outcome;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            ::kill(child, SIGKILL);
            ::waitpid(child, &status, 0);
            outcome.timed_out = true;
            outcome.exit_code = 128 + SIGKILL;
            return outcome;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    if (WIFEXITED(status)) {
        outcome.exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        outcome.exit_code = 128 + WTERMSIG(status);
    } else {
        outcome.error = "process ended abnormally";
    }
    return outcome;
#else
    outcome.error = "unsupported platform";
    return outcome;
#endif
}

}  // namespace grepl
