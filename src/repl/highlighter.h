#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace grepl {

/// Languages the line highlighter understands. `None` means no highlighting
/// (commands, unknown languages, or non-interactive rendering).
enum class HighlightLanguage { None, C, Cpp };

enum class TokenKind {
    Keyword,
    Type,
    String,
    Char,
    Comment,
    Preprocessor,
    Number,
    Operator,
};

/// A contiguous highlighted region of one physical line. Spans are sorted,
/// non-overlapping and within the line bounds; unlisted bytes are plain text.
struct TokenSpan {
    std::size_t offset = 0;
    std::size_t length = 0;
    TokenKind kind = TokenKind::Keyword;
};

/// Tokenize a single physical line. This is a small lexer, not a parser, and
/// holds no state across lines: a block comment or string left open is styled
/// to the end of the line only.
std::vector<TokenSpan> highlight_line(std::string_view line, HighlightLanguage language);

/// ANSI SGR sequence for a token kind, or an empty string when the token uses
/// the terminal's default style.
std::string_view ansi_style(TokenKind kind);

/// Produce the text to print for `line`, with ANSI color sequences when
/// `color` is true. Concatenating the text between SGR sequences yields the
/// original line unchanged.
std::string render_highlighted(std::string_view line, HighlightLanguage language, bool color);

}  // namespace grepl
