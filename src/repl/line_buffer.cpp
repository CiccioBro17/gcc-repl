#include "repl/line_buffer.h"

#include <cctype>

namespace grepl {
namespace {

bool is_space(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

}  // namespace

bool LineBuffer::is_continuation_byte(char c) noexcept {
    return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

void LineBuffer::clear() {
    text_.clear();
    cursor_ = 0;
}

void LineBuffer::set_text(std::string text) {
    text_ = std::move(text);
    cursor_ = text_.size();
}

void LineBuffer::insert(std::string_view text) {
    if (text.empty()) {
        return;
    }
    text_.insert(cursor_, text);
    cursor_ += text.size();
}

bool LineBuffer::move_left() {
    if (cursor_ == 0) {
        return false;
    }
    --cursor_;
    while (cursor_ > 0 && is_continuation_byte(text_[cursor_])) {
        --cursor_;
    }
    return true;
}

bool LineBuffer::move_right() {
    if (cursor_ >= text_.size()) {
        return false;
    }
    ++cursor_;
    while (cursor_ < text_.size() && is_continuation_byte(text_[cursor_])) {
        ++cursor_;
    }
    return true;
}

bool LineBuffer::erase_before() {
    if (cursor_ == 0) {
        return false;
    }
    const std::size_t end = cursor_;
    move_left();
    text_.erase(cursor_, end - cursor_);
    return true;
}

bool LineBuffer::erase_after() {
    if (cursor_ >= text_.size()) {
        return false;
    }
    std::size_t end = cursor_ + 1;
    while (end < text_.size() && is_continuation_byte(text_[end])) {
        ++end;
    }
    text_.erase(cursor_, end - cursor_);
    return true;
}

bool LineBuffer::move_word_left() {
    if (cursor_ == 0) {
        return false;
    }
    std::size_t position = cursor_;
    while (position > 0 && is_space(text_[position - 1])) {
        --position;
    }
    while (position > 0 && !is_space(text_[position - 1])) {
        --position;
    }
    if (position == cursor_) {
        return false;
    }
    cursor_ = position;
    return true;
}

bool LineBuffer::move_word_right() {
    if (cursor_ >= text_.size()) {
        return false;
    }
    std::size_t position = cursor_;
    while (position < text_.size() && !is_space(text_[position])) {
        ++position;
    }
    while (position < text_.size() && is_space(text_[position])) {
        ++position;
    }
    if (position == cursor_) {
        return false;
    }
    cursor_ = position;
    return true;
}

bool LineBuffer::erase_to_start() {
    if (cursor_ == 0) {
        return false;
    }
    text_.erase(0, cursor_);
    cursor_ = 0;
    return true;
}

bool LineBuffer::erase_to_end() {
    if (cursor_ >= text_.size()) {
        return false;
    }
    text_.erase(cursor_);
    return true;
}

bool LineBuffer::erase_word_before() {
    if (cursor_ == 0) {
        return false;
    }
    std::size_t start = cursor_;
    while (start > 0 && is_space(text_[start - 1])) {
        --start;
    }
    while (start > 0 && !is_space(text_[start - 1])) {
        --start;
    }
    text_.erase(start, cursor_ - start);
    cursor_ = start;
    return true;
}

bool LineBuffer::erase_word_after() {
    if (cursor_ >= text_.size()) {
        return false;
    }
    std::size_t end = cursor_;
    while (end < text_.size() && !is_space(text_[end])) {
        ++end;
    }
    while (end < text_.size() && is_space(text_[end])) {
        ++end;
    }
    text_.erase(cursor_, end - cursor_);
    return true;
}

}  // namespace grepl
