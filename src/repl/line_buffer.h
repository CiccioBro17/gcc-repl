#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace grepl {

/// Pure text buffer for single-line interactive editing.
///
/// Cursor and positions are byte offsets. Movement, insertion and deletion
/// respect UTF-8 continuation bytes so a multibyte character behaves as one
/// unit. No terminal or stream access happens here, which keeps the editing
/// rules unit-testable.
class LineBuffer {
public:
    void clear();
    /// Replace the content; the cursor moves to the end.
    void set_text(std::string text);

    const std::string& text() const noexcept { return text_; }
    std::size_t cursor() const noexcept { return cursor_; }
    bool empty() const noexcept { return text_.empty(); }

    /// Insert text at the cursor and advance past it.
    void insert(std::string_view text);

    bool move_left();
    bool move_right();
    /// Move to the start of the previous whitespace-delimited word.
    bool move_word_left();
    /// Move to the start of the next whitespace-delimited word (or the end).
    bool move_word_right();
    void move_home() noexcept { cursor_ = 0; }
    void move_end() noexcept { cursor_ = text_.size(); }

    /// Delete the character before the cursor (backspace).
    bool erase_before();
    /// Delete the character after the cursor (delete key).
    bool erase_after();
    /// Delete everything before the cursor.
    bool erase_to_start();
    /// Delete everything after the cursor.
    bool erase_to_end();
    /// Delete the word (non-whitespace run) before the cursor, including
    /// whitespace between it and the cursor.
    bool erase_word_before();
    /// Delete the word after the cursor, including whitespace between the
    /// cursor and the word and trailing whitespace after the word.
    bool erase_word_after();

private:
    static bool is_continuation_byte(char c) noexcept;

    std::string text_;
    std::size_t cursor_ = 0;
};

}  // namespace grepl
