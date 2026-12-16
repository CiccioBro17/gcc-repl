#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace grepl {

/// Static description of a GCC frontend.
///
/// A spec only says what *could* be supported. Whether the frontend is
/// actually installed is determined at runtime by `find_executable`, and
/// whether this REPL can drive it is recorded in `implemented`.
struct LanguageSpec {
    std::string id;               // "c", "cpp", ...
    std::string name;             // "C", "C++", ...
    std::string compiler;         // executable name, e.g. "gcc"
    std::string source_extension; // ".c"
    std::string standard_flag;    // e.g. "-std=c11", may be empty
    std::vector<std::string> extra_arguments;
    std::string main_declaration;  // used when wrapping statements in main()
    bool implemented = false;      // a working backend exists in this build
};

/// Runtime information about a language: its spec plus compiler lookup.
struct LanguageAvailability {
    const LanguageSpec* spec = nullptr;
    std::optional<std::filesystem::path> compiler_path;

    bool compiler_found() const { return compiler_path.has_value(); }
    bool usable() const { return spec->implemented && compiler_found(); }
};

/// All frontends the project knows about. Only C and C++ are implemented.
const std::vector<LanguageSpec>& language_catalog();

/// Look up a language by id (exact, lowercase match).
std::optional<LanguageAvailability> describe_language(std::string_view id);

/// Detect every catalog entry's compiler.
std::vector<LanguageAvailability> detect_languages();

/// Search PATH for an executable, following the platform conventions.
std::optional<std::filesystem::path> find_executable(std::string_view name);

/// The first usable language, preferring the catalog order. Used at startup.
std::optional<LanguageAvailability> default_language();

}  // namespace grepl
