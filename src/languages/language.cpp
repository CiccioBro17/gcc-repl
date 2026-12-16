#include "languages/language.h"

#include <cstdlib>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace grepl {
namespace {

#ifdef _WIN32
constexpr char kPathSeparator = ';';
#else
constexpr char kPathSeparator = ':';
#endif

std::vector<std::string> split_path(const std::string& path) {
    std::vector<std::string> entries;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = path.find(kPathSeparator, start);
        entries.push_back(path.substr(start, end == std::string::npos ? std::string::npos
                                                                     : end - start));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return entries;
}

bool is_executable_file(const std::filesystem::path& candidate) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(candidate, ec)) {
        return false;
    }
#ifdef _WIN32
    return true;
#else
    return ::access(candidate.c_str(), X_OK) == 0;
#endif
}

}  // namespace

const std::vector<LanguageSpec>& language_catalog() {
    static const std::vector<LanguageSpec> catalog = {
        {"c", "C", "gcc", ".c", "-std=c11", {}, "int main(void)", true},
        {"cpp", "C++", "g++", ".cpp", "-std=c++20", {}, "int main()", true},
        {"objc", "Objective-C", "gcc", ".m", "", {"-x", "objective-c"}, "int main(void)", false},
        {"objcpp", "Objective-C++", "g++", ".mm", "", {"-x", "objective-c++"}, "int main()",
         false},
        {"fortran", "Fortran", "gfortran", ".f90", "", {}, "", false},
        {"ada", "Ada", "gnatmake", ".adb", "", {}, "", false},
        {"go", "Go", "gccgo", ".go", "", {}, "", false},
        {"d", "D", "gdc", ".d", "", {}, "", false},
        {"modula2", "Modula-2", "gm2", ".mod", "", {}, "", false},
        {"rust", "Rust", "gccrs", ".rs", "", {}, "", false},
        {"cobol", "COBOL", "gcobol", ".cob", "", {}, "", false},
        {"algol68", "ALGOL 68", "ga68", ".a68", "", {}, "", false},
    };
    return catalog;
}

std::optional<std::filesystem::path> find_executable(std::string_view name) {
    const std::filesystem::path requested{name};
    if (requested.has_parent_path()) {
        std::error_code ec;
        const auto absolute = std::filesystem::absolute(requested, ec);
        if (!ec && is_executable_file(absolute)) {
            return absolute;
        }
        return std::nullopt;
    }

    const char* path_env = std::getenv("PATH");
    if (path_env == nullptr) {
        return std::nullopt;
    }

    for (const std::string& directory : split_path(path_env)) {
        if (directory.empty()) {
            continue;
        }
        std::filesystem::path candidate = std::filesystem::path{directory} / requested;
#ifdef _WIN32
        candidate += ".exe";
#endif
        if (is_executable_file(candidate)) {
            std::error_code ec;
            const auto canonical = std::filesystem::weakly_canonical(candidate, ec);
            return ec ? std::optional<std::filesystem::path>{candidate}
                      : std::optional<std::filesystem::path>{canonical};
        }
    }
    return std::nullopt;
}

std::optional<LanguageAvailability> describe_language(std::string_view id) {
    for (const LanguageSpec& spec : language_catalog()) {
        if (spec.id == id) {
            return LanguageAvailability{&spec, find_executable(spec.compiler)};
        }
    }
    return std::nullopt;
}

std::vector<LanguageAvailability> detect_languages() {
    std::vector<LanguageAvailability> languages;
    for (const LanguageSpec& spec : language_catalog()) {
        languages.push_back(LanguageAvailability{&spec, find_executable(spec.compiler)});
    }
    return languages;
}

std::optional<LanguageAvailability> default_language() {
    for (const LanguageAvailability& language : detect_languages()) {
        if (language.usable()) {
            return language;
        }
    }
    return std::nullopt;
}

}  // namespace grepl
