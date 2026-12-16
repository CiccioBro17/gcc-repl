#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace grepl {

/// RAII owner of an isolated temporary directory.
///
/// The directory is created with a unique name under the system temporary
/// directory and removed recursively when the object is destroyed or moved
/// from. Move-only: copying would imply two owners of the same directory.
class TempDir {
public:
    /// Create a new unique directory. Returns std::nullopt on failure.
    static std::optional<TempDir> create(std::string& error);

    ~TempDir();

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    TempDir(TempDir&& other) noexcept;
    TempDir& operator=(TempDir&& other) noexcept;

    const std::filesystem::path& path() const noexcept { return path_; }

private:
    explicit TempDir(std::filesystem::path path) : path_(std::move(path)) {}

    void cleanup() noexcept;

    std::filesystem::path path_;
};

}  // namespace grepl
