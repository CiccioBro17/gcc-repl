#include "util/temp_dir.h"

#include <atomic>
#include <cerrno>
#include <cstring>
#include <random>
#include <system_error>

#ifdef _WIN32
#include <process.h>
#define GREPL_GETPID _getpid
#else
#include <cstdlib>
#include <unistd.h>
#define GREPL_GETPID getpid
#endif

namespace grepl {

TempDir::TempDir(TempDir&& other) noexcept : path_(std::move(other.path_)) {
    other.path_.clear();
}

TempDir& TempDir::operator=(TempDir&& other) noexcept {
    if (this != &other) {
        cleanup();
        path_ = std::move(other.path_);
        other.path_.clear();
    }
    return *this;
}

TempDir::~TempDir() {
    cleanup();
}

void TempDir::cleanup() noexcept {
    if (path_.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    path_.clear();
}

std::optional<TempDir> TempDir::create(std::string& error) {
    std::error_code ec;
    const std::filesystem::path base = std::filesystem::temp_directory_path(ec);
    if (ec) {
        error = "cannot determine temporary directory: " + ec.message();
        return std::nullopt;
    }

#ifdef _WIN32
    std::random_device entropy;
    for (int attempt = 0; attempt < 64; ++attempt) {
        const std::filesystem::path candidate =
            base / ("gcc-repl-" + std::to_string(GREPL_GETPID()) + "-" +
                    std::to_string(entropy()));
        if (std::filesystem::create_directory(candidate, ec)) {
            return TempDir{candidate};
        }
        if (ec) {
            error = "cannot create temporary directory: " + ec.message();
            return std::nullopt;
        }
    }
    error = "cannot create a unique temporary directory";
    return std::nullopt;
#else
    // mkdtemp creates the directory atomically with mode 0700.
    std::string pattern = (base / "gcc-repl-XXXXXX").string();
    if (::mkdtemp(pattern.data()) == nullptr) {
        error = std::string{"cannot create temporary directory: "} + std::strerror(errno);
        return std::nullopt;
    }
    return TempDir{std::filesystem::path{pattern}};
#endif
}

}  // namespace grepl
