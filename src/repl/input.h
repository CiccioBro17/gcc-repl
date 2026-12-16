#pragma once

#include <string_view>

namespace grepl {

/// Decide whether accumulated interactive input is still incomplete.
///
/// Input continues when brackets/braces are unbalanced (ignoring literals and
/// comments) or when the last line ends with a backslash or an operator that
/// clearly expects more tokens. This is intentionally a small heuristic, not a
/// parser: if it guesses wrong, the compiler reports the error.
bool needs_continuation(std::string_view pending);

}  // namespace grepl
