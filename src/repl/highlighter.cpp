#include "repl/highlighter.h"

#include <cctype>
#include <string_view>
#include <unordered_set>

namespace grepl {
namespace {

bool is_ident_start(unsigned char c) {
    return std::isalpha(c) != 0 || c == '_' || c >= 0x80;
}

bool is_ident_char(unsigned char c) {
    return std::isalnum(c) != 0 || c == '_' || c >= 0x80;
}

bool is_operator_char(unsigned char c) {
    switch (c) {
        case '+':
        case '-':
        case '*':
        case '/':
        case '%':
        case '=':
        case '<':
        case '>':
        case '!':
        case '&':
        case '|':
        case '^':
        case '~':
        case '?':
        case ':':
        case ';':
        case ',':
        case '.':
        case '(':
        case ')':
        case '[':
        case ']':
        case '{':
        case '}':
            return true;
        default:
            return false;
    }
}

const std::unordered_set<std::string_view>& keywords(bool cpp) {
    static const std::unordered_set<std::string_view> c_keywords = {
        "auto",     "break",    "case",     "const",      "continue", "default",
        "do",       "else",     "enum",     "extern",     "for",      "goto",
        "if",       "inline",   "register", "restrict",   "return",   "sizeof",
        "static",   "struct",   "switch",   "typedef",    "union",    "volatile",
        "while",    "_Alignas", "_Alignof", "_Atomic",    "_Generic", "_Noreturn",
        "_Static_assert", "_Thread_local",
    };
    static const std::unordered_set<std::string_view> cpp_keywords = {
        "alignas",      "alignof",     "and",          "and_eq",      "asm",
        "atomic_cancel", "atomic_commit", "atomic_noexcept", "bitand",  "bitor",
        "catch",        "class",       "compl",        "concept",     "consteval",
        "constexpr",    "constinit",   "const_cast",   "co_await",    "co_return",
        "co_yield",     "decltype",    "delete",       "dynamic_cast", "explicit",
        "export",       "false",       "friend",       "mutable",     "namespace",
        "new",          "noexcept",    "not",          "not_eq",      "nullptr",
        "operator",     "or",          "or_eq",        "override",    "private",
        "protected",    "public",      "reflexpr",     "reinterpret_cast", "requires",
        "static_assert", "static_cast", "synchronized", "template",   "this",
        "thread_local", "throw",       "true",         "try",         "typeid",
        "typename",     "using",       "virtual",      "xor",         "xor_eq",
        "final",        "import",      "module",       "transaction_safe",
        "transaction_safe_dynamic",
    };
    return cpp ? cpp_keywords : c_keywords;
}

const std::unordered_set<std::string_view>& type_keywords() {
    static const std::unordered_set<std::string_view> types = {
        "bool",     "char",     "char8_t",  "char16_t", "char32_t",
        "double",   "float",    "int",      "long",     "short",
        "signed",   "unsigned", "void",     "wchar_t",
    };
    return types;
}

bool is_keyword(std::string_view word, HighlightLanguage language) {
    if (type_keywords().contains(word)) {
        return false;
    }
    if (keywords(language == HighlightLanguage::Cpp).contains(word)) {
        return true;
    }
    // C++ inherits the C keywords that are not also C++ keywords.
    return language == HighlightLanguage::Cpp && keywords(false).contains(word);
}

bool is_type(std::string_view word, HighlightLanguage language) {
    if (word == "bool" && language == HighlightLanguage::C) {
        // `bool` is a macro from <stdbool.h> in C, not a language keyword.
        return false;
    }
    return type_keywords().contains(word);
}

class Scanner {
public:
    Scanner(std::string_view line, HighlightLanguage language) : line_(line), language_(language) {}

    std::vector<TokenSpan> scan() {
        std::vector<TokenSpan> spans;
        if (language_ == HighlightLanguage::None) {
            return spans;
        }

        const std::size_t first = line_.find_first_not_of(" \t\r");
        if (first != std::string_view::npos && line_[first] == ':') {
            // REPL commands are never highlighted.
            return spans;
        }
        if (first != std::string_view::npos && line_[first] == '#') {
            spans.push_back({0, line_.size(), TokenKind::Preprocessor});
            return spans;
        }

        std::size_t i = 0;
        while (i < line_.size()) {
            const unsigned char c = static_cast<unsigned char>(line_[i]);
            if (std::isspace(c) != 0) {
                ++i;
                continue;
            }
            const std::size_t start = i;

            if (c == '/' && i + 1 < line_.size() && line_[i + 1] == '/') {
                spans.push_back({start, line_.size() - start, TokenKind::Comment});
                break;
            }
            if (c == '/' && i + 1 < line_.size() && line_[i + 1] == '*') {
                i += 2;
                while (i + 1 < line_.size() && !(line_[i] == '*' && line_[i + 1] == '/')) {
                    ++i;
                }
                i = (i + 1 < line_.size()) ? i + 2 : line_.size();
                spans.push_back({start, i - start, TokenKind::Comment});
                continue;
            }
            if (c == '"' || c == '\'') {
                const char quote = static_cast<char>(c);
                ++i;
                while (i < line_.size()) {
                    if (line_[i] == '\\' && i + 1 < line_.size()) {
                        i += 2;
                        continue;
                    }
                    const char current = line_[i++];
                    if (current == quote) {
                        break;
                    }
                }
                spans.push_back({start, i - start,
                                 quote == '"' ? TokenKind::String : TokenKind::Char});
                continue;
            }
            if (std::isdigit(c) != 0 ||
                (c == '.' && i + 1 < line_.size() &&
                 std::isdigit(static_cast<unsigned char>(line_[i + 1])) != 0)) {
                ++i;
                while (i < line_.size()) {
                    const unsigned char n = static_cast<unsigned char>(line_[i]);
                    const unsigned char prev = static_cast<unsigned char>(line_[i - 1]);
                    if (std::isalnum(n) != 0 || n == '_' || n == '.' || n == '\'') {
                        ++i;
                    } else if ((n == '+' || n == '-') &&
                               (prev == 'e' || prev == 'E' || prev == 'p' || prev == 'P')) {
                        ++i;
                    } else {
                        break;
                    }
                }
                spans.push_back({start, i - start, TokenKind::Number});
                continue;
            }
            if (is_ident_start(c)) {
                ++i;
                while (i < line_.size() &&
                       is_ident_char(static_cast<unsigned char>(line_[i]))) {
                    ++i;
                }
                const std::string_view word = line_.substr(start, i - start);
                if (is_type(word, language_)) {
                    spans.push_back({start, i - start, TokenKind::Type});
                } else if (is_keyword(word, language_)) {
                    spans.push_back({start, i - start, TokenKind::Keyword});
                }
                continue;
            }
            if (is_operator_char(c)) {
                ++i;
                while (i < line_.size() &&
                       is_operator_char(static_cast<unsigned char>(line_[i]))) {
                    ++i;
                }
                spans.push_back({start, i - start, TokenKind::Operator});
                continue;
            }
            ++i;  // unknown byte: leave plain
        }
        return spans;
    }

private:
    std::string_view line_;
    HighlightLanguage language_;
};

}  // namespace

std::vector<TokenSpan> highlight_line(std::string_view line, HighlightLanguage language) {
    return Scanner(line, language).scan();
}

std::string_view ansi_style(TokenKind kind) {
    switch (kind) {
        case TokenKind::Keyword:
            return "\x1b[1;34m";
        case TokenKind::Type:
            return "\x1b[36m";
        case TokenKind::String:
        case TokenKind::Char:
            return "\x1b[32m";
        case TokenKind::Comment:
            return "\x1b[1;30m";
        case TokenKind::Preprocessor:
            return "\x1b[35m";
        case TokenKind::Number:
            return "\x1b[33m";
        case TokenKind::Operator:
            return {};
    }
    return {};
}

std::string render_highlighted(std::string_view line, HighlightLanguage language, bool color) {
    if (!color || language == HighlightLanguage::None) {
        return std::string{line};
    }
    const std::vector<TokenSpan> spans = highlight_line(line, language);
    if (spans.empty()) {
        return std::string{line};
    }

    std::string rendered;
    rendered.reserve(line.size() + spans.size() * 12);
    std::size_t position = 0;
    for (const TokenSpan& span : spans) {
        if (span.offset > position) {
            rendered.append(line.substr(position, span.offset - position));
        }
        const std::string_view style = ansi_style(span.kind);
        if (!style.empty()) {
            rendered.append(style);
            rendered.append(line.substr(span.offset, span.length));
            rendered.append("\x1b[0m");
        } else {
            rendered.append(line.substr(span.offset, span.length));
        }
        position = span.offset + span.length;
    }
    if (position < line.size()) {
        rendered.append(line.substr(position));
    }
    return rendered;
}

}  // namespace grepl
