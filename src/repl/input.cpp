#include "repl/input.h"

namespace grepl {
namespace {

bool is_operator_char(char c) {
    switch (c) {
        case '+':
        case '-':
        case '*':
        case '/':
        case '%':
        case '=':
        case '&':
        case '|':
        case '^':
        case '!':
        case ',':
        case '<':
        case '>':
        case '?':
        case ':':
            return true;
        default:
            return false;
    }
}

/// Net bracket depth over the text, skipping string/char literals and comments.
int bracket_depth(std::string_view text) {
    int depth = 0;
    char quote = '\0';
    bool line_comment = false;
    bool block_comment = false;

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const char next = i + 1 < text.size() ? text[i + 1] : '\0';

        if (line_comment) {
            if (c == '\n') {
                line_comment = false;
            }
            continue;
        }
        if (block_comment) {
            if (c == '*' && next == '/') {
                block_comment = false;
                ++i;
            }
            continue;
        }
        if (quote != '\0') {
            if (c == '\\') {
                ++i;  // skip escaped character
            } else if (c == quote || c == '\n') {
                quote = '\0';
            }
            continue;
        }

        if (c == '/' && next == '/') {
            line_comment = true;
            ++i;
        } else if (c == '/' && next == '*') {
            block_comment = true;
            ++i;
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '{' || c == '(' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ')' || c == ']') {
            --depth;
        }
    }
    return depth;
}

char last_meaningful_char(std::string_view text) {
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text.empty() ? '\0' : text.back();
}

}  // namespace

bool needs_continuation(std::string_view pending) {
    if (bracket_depth(pending) > 0) {
        return true;
    }
    const char last = last_meaningful_char(pending);
    if (last == '\\') {
        return true;
    }

    // Preprocessor lines such as `#include <stdio.h>` end with '>' but are
    // complete; only a trailing backslash continues them.
    std::size_t first = pending.find_first_not_of(" \t\r\n");
    if (first != std::string_view::npos && pending[first] == '#') {
        return false;
    }
    return is_operator_char(last);
}

}  // namespace grepl
