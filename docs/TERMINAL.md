# Terminal Layer

The terminal experience is split into pure editing state (`LineBuffer`),
interactive I/O (`LineEditor`), and a small terminal utility
(`terminal::clear_screen`). No readline/libedit dependency is used.

## Activation

`LineEditor` checks that stdin and stdout are the real `std::cin`/`std::cout`
and that both file descriptors are TTYs (`isatty`). On Windows it currently
falls back to plain input. Otherwise `read_line` prints the prompt and calls
`std::getline`, keeping pipes, scripts, and tests deterministic.

`RawMode` is an RAII guard over `termios`: it disables canonical mode, echo,
signal keys (`ISIG`), `IEXTEN`, and software flow control/CR translation as
configured, sets `VMIN=1`/`VTIME=0`, and restores the saved attributes on
destruction.

## Editing model

`LineBuffer` stores a byte string and a byte cursor. Movement, insertion, and
deletion step over UTF-8 continuation bytes (`10xxxxxx`) so a multibyte code
point behaves as one unit for editing. Operations:

- `insert` at cursor, `move_left`/`move_right`, `move_home`/`move_end`;
- `erase_before` (Backspace), `erase_after` (Delete/Ctrl+D);
- `erase_to_start` (Ctrl+U), `erase_to_end` (Ctrl+K);
- `erase_word_before` (Ctrl+W) skipping trailing whitespace then a
  non-whitespace run.

`LineEditor` key map:

| Key | Action |
| --- | --- |
| Up / Ctrl+P, Down / Ctrl+N | history navigation with draft restore |
| Left/Right, Ctrl+B/F | cursor movement |
| Home/End, Ctrl+A/E, `ESC[H/F`, `ESC[1~/4~` | line start/end |
| Backspace (`8`/`127`) | delete before cursor |
| Delete (`ESC[3~`), Ctrl+D on non-empty | delete after cursor |
| Ctrl+U / Ctrl+K / Ctrl+W | kill to start / kill to end / delete word |
| Ctrl+L | `terminal::clear_screen` then redraw |
| Ctrl+C | cancel current line (`^C`), not stored/executed |
| Ctrl+D on empty line | end of input |
| Ctrl+E etc. | as listed above |

Escape parsing recognizes CSI sequences with an optional decimal parameter
ending in `~` (3, 1/7, 4/8). UTF-8 lead bytes determine how many continuation
bytes are read into the insertion buffer.

## Redrawing

Current redraw writes carriage return, prompt, text, `ESC[K` (erase to end of
line), and if the cursor is not at the end, `ESC[<tail>D` where `tail` is the
number of bytes after the cursor. This is simple and correct for single-row
ASCII/UTF-8 lines where every byte is one column.

## History integration

History lives in `Repl`, not in the editor. Entries are logical submissions
(possibly multiline), empty entries and consecutive duplicates are skipped,
and the list is passed to `read_line`. Recalling a multiline entry loads the
first physical line into the buffer and queues the remaining lines; at each
following `... ` continuation prompt the next line is prefilled. Recalling
saves the unfinished current line as a draft and Down returns to it.

History is in-memory only today.

## Known rendering limitations

- Cursor arithmetic treats each byte as one terminal column. Multi-byte UTF-8
  characters and double-width (CJK, many emoji) characters can misplace the
  cursor and cause wrong redraw offsets.
- No awareness of line wrapping: lines longer than the terminal width are not
  tracked across terminal rows.
- No `SIGWINCH` handling or resize redraw.
- Per-physical-line editing; no cross-line state for multiline constructs
  beyond the REPL's continuation prompts.
- Windows has no raw-mode editor.

## Screen clearing

`terminal::clear_screen(std::ostream&)` emits `ESC[2J ESC[H` on interactive
POSIX terminals whose `TERM` is not `dumb`; returns `Unsupported` for pipes,
logs, or non-stdout streams; on Windows uses
`FillConsoleOutputCharacterA`/`FillConsoleOutputAttribute`/
`SetConsoleCursorPosition` for the console and ANSI for non-console streams.
It never touches REPL state.

## Planned improvements

- `TERM-010` syntax highlighting: a pure tokenizer producing spans, colored
  only when rendering on a TTY and when color is enabled (`NO_COLOR` unset);
  keep tokenization out of `LineBuffer`.
- `TERM-003` persistent history in a per-user config directory.
- `TERM-005`/`006`/`007` display-column-aware editing, wrap-aware rendering,
  and resize handling, with PTY tests.
