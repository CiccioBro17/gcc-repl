#pragma once

#include <deque>
#include <iosfwd>
#include <string>
#include <vector>

#include "repl/highlighter.h"
#include "repl/line_buffer.h"

namespace grepl {

/// Reads one physical input line with interactive editing when stdin/stdout
/// are a terminal, and plain std::getline otherwise.
///
/// The editor handles Up/Down history navigation, Left/Right cursor movement,
/// Home/End, Backspace/Delete, Ctrl+A/E/U/K/W, Ctrl+L (clear screen), Ctrl+C
/// (cancel the line) and Ctrl+D (end of input). History entries are logical
/// submissions: a recalled multiline entry is split and its remaining
/// physical lines are offered at the following continuation prompts.
class LineEditor {
public:
    struct Read {
        enum class Status { Line, EndOfFile, Interrupted };
        Status status = Status::Line;
        std::string text;
    };

    LineEditor(std::istream& in, std::ostream& out);

    LineEditor(const LineEditor&) = delete;
    LineEditor& operator=(const LineEditor&) = delete;

    bool interactive() const noexcept { return interactive_; }

    /// Read one physical line. `history` holds logical submissions, oldest
    /// first; the newest entry is index `history.size() - 1`. `language`
    /// selects syntax highlighting for interactive redraws; it never changes
    /// the text returned.
    Read read_line(const std::string& prompt, const std::vector<std::string>& history,
                   HighlightLanguage language = HighlightLanguage::None);

    /// Forget physical lines queued by a recalled multiline submission.
    void finish_submission();

private:
    Read read_plain(const std::string& prompt);
    Read read_interactive(const std::string& prompt, const std::vector<std::string>& history);

    /// Blocking read of one byte from the terminal; -1 on EOF/error.
    int read_byte();
    /// Repaint prompt and buffer at the current cursor position.
    void redraw();
    /// Load a history entry; remaining physical lines are queued on recall.
    void load_history_entry(const std::string& entry);

    std::istream& in_;
    std::ostream& out_;
    bool interactive_ = false;
    bool colors_enabled_ = false;
    HighlightLanguage language_ = HighlightLanguage::None;
    std::deque<std::string> pending_lines_;
    std::deque<std::string> recall_tail_;
    std::string prompt_;
    LineBuffer buffer_;
};

}  // namespace grepl
