#pragma once

#include <cstddef>
#include <string>

#include "languages/language.h"

namespace grepl {

/// One independent interactive session per language.
///
/// The session accumulates submitted source. Preprocessor directives are kept
/// in a prologue emitted before `main`; all other source goes inside `main`.
/// This "wrapped main" model keeps the implementation simple and makes every
/// submission produce one self-contained program.
class Session {
public:
    explicit Session(const LanguageSpec& spec);

    const LanguageSpec& language() const noexcept { return *spec_; }

    /// Append one logical submission (possibly multiline).
    void append(const std::string& text);

    /// Snapshot of the source buffers, used to roll back a failed submission.
    struct Checkpoint {
        std::size_t prologue_size = 0;
        std::size_t body_size = 0;
        std::size_t submissions = 0;
    };
    Checkpoint checkpoint() const noexcept;
    void restore(const Checkpoint& checkpoint) noexcept;

    /// Drop all accumulated source and submission statistics.
    void reset();

    bool empty() const noexcept { return submissions_ == 0; }
    std::size_t submissions() const noexcept { return submissions_; }
    std::size_t prologue_lines() const noexcept;
    std::size_t body_lines() const noexcept;

    /// Build the complete translation unit for the accumulated source.
    std::string build_program() const;

private:
    const LanguageSpec* spec_;
    std::string prologue_;
    std::string body_;
    std::size_t submissions_ = 0;
};

}  // namespace grepl
