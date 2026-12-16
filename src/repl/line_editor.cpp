#include "repl/line_editor.h"

#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <ostream>
#include <string_view>

#include "repl/highlighter.h"
#include "util/terminal.h"

#ifdef _WIN32
// No raw-mode implementation on Windows yet: the editor falls back to plain
// line input, which keeps the REPL fully usable.
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace grepl {
namespace {

constexpr int kKeyBackspace = 127;
bool standard_streams_are_terminal(std::istream& in, std::ostream& out) {
#ifdef _WIN32
    (void)in;
    (void)out;
    return false;
#else
    return &in == &std::cin && &out == &std::cout && ::isatty(STDIN_FILENO) == 1 &&
           ::isatty(STDOUT_FILENO) == 1;
#endif
}

bool color_disabled_by_environment() {
    if (std::getenv("NO_COLOR") != nullptr) {
        return true;
    }
    const char* term = std::getenv("TERM");
    return term != nullptr && std::strcmp(term, "dumb") == 0;
}

int utf8_extra_bytes(unsigned char lead) {
    if (lead >= 0xC0 && lead <= 0xDF) {
        return 1;
    }
    if (lead >= 0xE0 && lead <= 0xEF) {
        return 2;
    }
    if (lead >= 0xF0 && lead <= 0xF7) {
        return 3;
    }
    return 0;
}

#ifndef _WIN32
/// Puts the terminal in raw-ish mode for the lifetime of the object and
/// always restores the previous settings.
class RawMode {
public:
    RawMode() {
        if (::tcgetattr(STDIN_FILENO, &original_) != 0) {
            return;
        }
        termios raw = original_;
        raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO | IEXTEN | ISIG));
        raw.c_iflag &= static_cast<tcflag_t>(~(IXON | ICRNL | BRKINT | INPCK | ISTRIP));
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        // TCSANOW keeps keystrokes that arrived while the REPL was busy.
        active_ = ::tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
    }

    ~RawMode() {
        if (active_) {
            ::tcsetattr(STDIN_FILENO, TCSANOW, &original_);
        }
    }

    RawMode(const RawMode&) = delete;
    RawMode& operator=(const RawMode&) = delete;

    bool active() const noexcept { return active_; }

private:
    termios original_{};
    bool active_ = false;
};
#endif

}  // namespace

LineEditor::LineEditor(std::istream& in, std::ostream& out)
    : in_(in),
      out_(out),
      interactive_(standard_streams_are_terminal(in, out)),
      colors_enabled_(interactive_ && !color_disabled_by_environment()) {}

void LineEditor::finish_submission() {
    pending_lines_.clear();
    recall_tail_.clear();
}

LineEditor::Read LineEditor::read_line(const std::string& prompt,
                                       const std::vector<std::string>& history,
                                       HighlightLanguage language) {
    language_ = language;
    if (!interactive_) {
        return read_plain(prompt);
    }
    return read_interactive(prompt, history);
}

LineEditor::Read LineEditor::read_plain(const std::string& prompt) {
    out_ << prompt << std::flush;
    std::string line;
    if (!std::getline(in_, line)) {
        return {Read::Status::EndOfFile, {}};
    }
    return {Read::Status::Line, std::move(line)};
}

LineEditor::Read LineEditor::read_interactive(const std::string& prompt,
                                              const std::vector<std::string>& history) {
    prompt_ = prompt;
    recall_tail_.clear();

    if (!pending_lines_.empty()) {
        buffer_.set_text(std::move(pending_lines_.front()));
        pending_lines_.pop_front();
    } else {
        buffer_.clear();
    }

#ifndef _WIN32
    const RawMode raw;
    if (!raw.active()) {
        return read_plain(prompt);
    }
#else
    return read_plain(prompt);
#endif

    out_ << prompt_ << std::flush;
    redraw();

    std::size_t history_index = history.size();
    std::string draft;
    bool draft_captured = false;

    auto recall_previous = [&] {
        if (history.empty()) {
            return;
        }
        if (history_index == history.size() && !draft_captured) {
            draft = buffer_.text();
            draft_captured = true;
        }
        if (history_index == 0) {
            return;
        }
        --history_index;
        load_history_entry(history[history_index]);
        redraw();
    };

    auto recall_next = [&] {
        if (history_index >= history.size()) {
            return;
        }
        ++history_index;
        recall_tail_.clear();
        if (history_index == history.size()) {
            buffer_.set_text(draft);
            draft_captured = false;
        } else {
            load_history_entry(history[history_index]);
        }
        redraw();
    };

    while (true) {
        const int key = read_byte();
        if (key < 0) {
            return {Read::Status::EndOfFile, {}};
        }

        switch (key) {
            case '\r':
            case '\n': {
                out_ << '\n' << std::flush;
                if (!recall_tail_.empty()) {
                    pending_lines_ = std::move(recall_tail_);
                    recall_tail_.clear();
                }
                return {Read::Status::Line, buffer_.text()};
            }
            case 3:  // Ctrl+C
                out_ << "^C\n" << std::flush;
                return {Read::Status::Interrupted, {}};
            case 4:  // Ctrl+D: EOF on an empty line, delete forward otherwise
                if (buffer_.empty()) {
                    return {Read::Status::EndOfFile, {}};
                }
                buffer_.erase_after();
                redraw();
                break;
            case 1:  // Ctrl+A
                buffer_.move_home();
                redraw();
                break;
            case 5:  // Ctrl+E
                buffer_.move_end();
                redraw();
                break;
            case 2:  // Ctrl+B
                buffer_.move_left();
                redraw();
                break;
            case 6:  // Ctrl+F
                buffer_.move_right();
                redraw();
                break;
            case 11:  // Ctrl+K
                buffer_.erase_to_end();
                redraw();
                break;
            case 21:  // Ctrl+U
                buffer_.erase_to_start();
                redraw();
                break;
            case 23:  // Ctrl+W
                buffer_.erase_word_before();
                redraw();
                break;
            case 12:  // Ctrl+L
                (void)terminal::clear_screen(out_);
                redraw();
                break;
            case 14:  // Ctrl+N
                recall_next();
                break;
            case 16:  // Ctrl+P
                recall_previous();
                break;
            case 8:
            case kKeyBackspace:
                if (buffer_.erase_before()) {
                    redraw();
                }
                break;
            case 27: {  // escape sequence or Alt+key
                const int second = read_byte();
                if (second < 0) {
                    return {Read::Status::EndOfFile, {}};
                }
                if (second == 'b' || second == 'B') {  // Alt+B
                    buffer_.move_word_left();
                    redraw();
                    break;
                }
                if (second == 'f' || second == 'F') {  // Alt+F
                    buffer_.move_word_right();
                    redraw();
                    break;
                }
                if (second == 'd' || second == 'D') {  // Alt+D
                    if (buffer_.erase_word_after()) {
                        redraw();
                    }
                    break;
                }
                if (second == 8 || second == kKeyBackspace) {  // Alt+Backspace
                    if (buffer_.erase_word_before()) {
                        redraw();
                    }
                    break;
                }
                if (second != '[') {
                    break;
                }

                // Collect a CSI sequence: parameter bytes, then a final byte.
                std::string parameters;
                int final = -1;
                while (true) {
                    const int byte = read_byte();
                    if (byte < 0) {
                        return {Read::Status::EndOfFile, {}};
                    }
                    if (byte >= 0x40 && byte <= 0x7E) {
                        final = byte;
                        break;
                    }
                    if (byte >= 0x30 && byte <= 0x3F) {
                        parameters.push_back(static_cast<char>(byte));
                    }
                    // Intermediates (0x20-0x2F) are ignored.
                }

                // Parameters are semicolon-separated integers, e.g. "1;5".
                int first_parameter = 0;
                int second_parameter = 0;
                bool has_first = false;
                bool has_second = false;
                std::size_t position = 0;
                while (position < parameters.size()) {
                    const std::size_t separator = parameters.find(';', position);
                    const std::size_t length =
                        (separator == std::string::npos ? parameters.size() : separator) -
                        position;
                    int value = 0;
                    if (length > 0) {
                        for (std::size_t i = 0; i < length; ++i) {
                            const char digit = parameters[position + i];
                            if (digit < '0' || digit > '9') {
                                value = 0;
                                break;
                            }
                            value = value * 10 + (digit - '0');
                        }
                    }
                    if (!has_first) {
                        first_parameter = value;
                        has_first = true;
                    } else if (!has_second) {
                        second_parameter = value;
                        has_second = true;
                    }
                    if (separator == std::string::npos) {
                        break;
                    }
                    position = separator + 1;
                }

                // Modifier 3 = Alt, 5 = Ctrl. Some terminals encode Ctrl+Arrow
                // as a single parameter (e.g. ESC[5D).
                const bool single_parameter_is_modifier =
                    has_first && !has_second && (final == 'C' || final == 'D');
                const int modifier =
                    has_second
                        ? second_parameter
                        : (single_parameter_is_modifier && first_parameter != 1
                               ? first_parameter
                               : 0);
                const bool word_modifier = modifier == 3 || modifier == 5 || modifier == 7;

                if (final == '~') {
                    if (first_parameter == 3) {
                        if (word_modifier) {
                            if (buffer_.erase_word_after()) {
                                redraw();
                            }
                        } else {
                            buffer_.erase_after();
                            redraw();
                        }
                    } else if (first_parameter == 1 || first_parameter == 7) {
                        buffer_.move_home();
                        redraw();
                    } else if (first_parameter == 4 || first_parameter == 8) {
                        buffer_.move_end();
                        redraw();
                    }
                    break;
                }
                switch (final) {
                    case 'A':
                        recall_previous();
                        break;
                    case 'B':
                        recall_next();
                        break;
                    case 'C':
                        if (word_modifier) {
                            buffer_.move_word_right();
                        } else {
                            buffer_.move_right();
                        }
                        redraw();
                        break;
                    case 'D':
                        if (word_modifier) {
                            buffer_.move_word_left();
                        } else {
                            buffer_.move_left();
                        }
                        redraw();
                        break;
                    case 'H':
                        buffer_.move_home();
                        redraw();
                        break;
                    case 'F':
                        buffer_.move_end();
                        redraw();
                        break;
                    default:
                        break;
                }
                break;
            }
            default:
                if (key >= 32 && key != kKeyBackspace) {
                    std::string bytes(1, static_cast<char>(key));
                    const int extra = utf8_extra_bytes(static_cast<unsigned char>(key));
                    for (int i = 0; i < extra; ++i) {
                        const int next = read_byte();
                        if (next < 0) {
                            break;
                        }
                        bytes.push_back(static_cast<char>(next));
                    }
                    buffer_.insert(bytes);
                    redraw();
                }
                break;
        }
    }
}

int LineEditor::read_byte() {
#ifndef _WIN32
    unsigned char byte = 0;
    while (true) {
        const ssize_t count = ::read(STDIN_FILENO, &byte, 1);
        if (count == 1) {
            return byte;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        return -1;
    }
#else
    return -1;
#endif
}

void LineEditor::redraw() {
    const std::string& text = buffer_.text();
    const std::string rendered = render_highlighted(text, language_, colors_enabled_);
    out_ << '\r' << prompt_ << rendered << "\x1b[K";
    // ANSI color sequences occupy no columns, so cursor movement is based on
    // the original buffer bytes, not the rendered string.
    const std::size_t tail = text.size() - buffer_.cursor();
    if (tail > 0) {
        out_ << "\x1b[" << tail << 'D';
    }
    out_.flush();
}

void LineEditor::load_history_entry(const std::string& entry) {
    recall_tail_.clear();

    const std::size_t newline = entry.find('\n');
    if (newline == std::string::npos) {
        buffer_.set_text(entry);
        return;
    }

    buffer_.set_text(entry.substr(0, newline));
    std::size_t start = newline + 1;
    while (start <= entry.size()) {
        const std::size_t end = entry.find('\n', start);
        const std::size_t length = (end == std::string::npos ? entry.size() : end) - start;
        recall_tail_.push_back(entry.substr(start, length));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
}

}  // namespace grepl
