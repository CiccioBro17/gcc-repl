// Dependency-free unit tests for the gcc-repl core library.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "compiler/compiler.h"
#include "languages/language.h"
#include "repl/command.h"
#include "repl/highlighter.h"
#include "repl/input.h"
#include "repl/line_buffer.h"
#include "session/session.h"
#include "util/process.h"
#include "util/temp_dir.h"
#include "util/terminal.h"

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool passed, const char* expression, const char* file, int line) {
    ++g_checks;
    if (!passed) {
        ++g_failures;
        std::cerr << file << ":" << line << ": check failed: " << expression << '\n';
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)

const grepl::LanguageSpec* spec_for(const std::string& id) {
    return grepl::describe_language(id)->spec;
}

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

void test_command_parser() {
    {
        const auto command = grepl::parse_command(":help");
        CHECK(command.has_value());
        CHECK(command->kind == grepl::CommandKind::Help);
        CHECK(command->argument.empty());
    }
    CHECK(grepl::parse_command(":quit")->kind == grepl::CommandKind::Quit);
    CHECK(grepl::parse_command("  :exit  ")->kind == grepl::CommandKind::Quit);
    CHECK(grepl::parse_command(":history")->kind == grepl::CommandKind::History);
    CHECK(grepl::parse_command(":languages")->kind == grepl::CommandKind::Languages);
    CHECK(grepl::parse_command(":compile")->kind == grepl::CommandKind::Compile);
    CHECK(grepl::parse_command(":run")->kind == grepl::CommandKind::Run);
    CHECK(grepl::parse_command(":clear")->kind == grepl::CommandKind::Clear);
    CHECK(grepl::parse_command(":reset")->kind == grepl::CommandKind::Reset);
    CHECK(grepl::parse_command(":status")->kind == grepl::CommandKind::Status);

    {
        const auto command = grepl::parse_command(":lang   cpp  ");
        CHECK(command.has_value());
        CHECK(command->kind == grepl::CommandKind::Lang);
        CHECK(command->argument == "cpp");
    }
    {
        const auto command = grepl::parse_command(":lang");
        CHECK(command.has_value());
        CHECK(command->argument.empty());
    }
    CHECK(grepl::parse_command(":bogus")->kind == grepl::CommandKind::Unknown);
    CHECK(grepl::parse_command(":")->kind == grepl::CommandKind::Unknown);

    // Ordinary source is never a command, even with leading whitespace.
    CHECK(!grepl::parse_command("int x = 1;").has_value());
    CHECK(!grepl::parse_command("").has_value());
    CHECK(!grepl::parse_command("printf(\":help\");").has_value());
}

void test_continuation_heuristic() {
    CHECK(!grepl::needs_continuation("#include <stdio.h>"));
    CHECK(!grepl::needs_continuation("int x = 1;"));
    CHECK(!grepl::needs_continuation("printf(\"{\");"));
    CHECK(!grepl::needs_continuation("printf(\"a\\\"b\");"));
    CHECK(!grepl::needs_continuation("int x = 1; // trailing comment"));

    CHECK(grepl::needs_continuation("int add(int a, int b) {"));
    CHECK(grepl::needs_continuation("if (x) {\n  y();"));
    CHECK(!grepl::needs_continuation("if (x) {\n  y();\n}"));
    CHECK(grepl::needs_continuation("int x = 1 +"));
    CHECK(grepl::needs_continuation("int x = (1 +"));
    CHECK(grepl::needs_continuation("#define X \\"));
    CHECK(!grepl::needs_continuation("std::cout << \"ok\" << std::endl;"));
}

void test_line_buffer() {
    grepl::LineBuffer buffer;
    CHECK(buffer.empty());
    buffer.set_text("hello");
    CHECK(buffer.text() == "hello");
    CHECK(buffer.cursor() == 5);

    // Cursor boundaries.
    buffer.move_home();
    CHECK(buffer.cursor() == 0);
    CHECK(!buffer.move_left());
    CHECK(buffer.move_right());
    CHECK(buffer.cursor() == 1);
    buffer.move_end();
    CHECK(buffer.cursor() == 5);
    CHECK(!buffer.move_right());

    // Insertion in the middle: "Helo World" -> "Hello World".
    buffer.set_text("Helo World");
    for (int i = 0; i < 7; ++i) {
        CHECK(buffer.move_left());
    }
    CHECK(buffer.cursor() == 3);
    buffer.insert("l");
    CHECK(buffer.text() == "Hello World");
    CHECK(buffer.cursor() == 4);

    // Backspace at the cursor and Delete after the cursor.
    buffer.erase_before();
    CHECK(buffer.text() == "Helo World");
    CHECK(buffer.cursor() == 3);
    buffer.erase_after();
    CHECK(buffer.text() == "Hel World");
    buffer.move_end();
    CHECK(!buffer.erase_after());
    buffer.move_home();
    CHECK(!buffer.erase_before());

    // Kill to start / kill to end.
    buffer.set_text("int x = 42;");
    for (int i = 0; i < 4; ++i) {
        buffer.move_left();
    }
    CHECK(buffer.erase_to_end());
    CHECK(buffer.text() == "int x =");
    CHECK(buffer.cursor() == 7);
    buffer.set_text("int y = 1; int z = 2;");
    buffer.move_end();
    CHECK(buffer.erase_to_start());
    CHECK(buffer.empty());
    CHECK(buffer.cursor() == 0);
    CHECK(!buffer.erase_to_start());
    CHECK(!buffer.erase_to_end());

    // Delete previous word, including trailing whitespace first.
    buffer.set_text("int ww = 5;");
    CHECK(buffer.erase_word_before());
    CHECK(buffer.text() == "int ww = ");
    CHECK(buffer.cursor() == 9);
    CHECK(buffer.erase_word_before());
    CHECK(buffer.text() == "int ww ");
    CHECK(buffer.cursor() == 7);
    buffer.clear();
    CHECK(buffer.empty());
    CHECK(!buffer.erase_word_before());

    // Word navigation across whitespace-delimited words.
    buffer.set_text("int x = 10 ;");
    CHECK(buffer.move_word_left());
    CHECK(buffer.cursor() == 11);  // before ';'
    CHECK(buffer.move_word_left());
    CHECK(buffer.cursor() == 8);   // before "10"
    CHECK(buffer.move_word_left());
    CHECK(buffer.cursor() == 6);   // before '='
    CHECK(buffer.move_word_left());
    CHECK(buffer.cursor() == 4);   // before 'x'
    CHECK(buffer.move_word_left());
    CHECK(buffer.cursor() == 0);   // before "int"
    CHECK(!buffer.move_word_left());
    CHECK(buffer.move_word_right());
    CHECK(buffer.cursor() == 4);
    CHECK(buffer.move_word_right());
    CHECK(buffer.cursor() == 6);
    CHECK(buffer.move_word_right());
    CHECK(buffer.cursor() == 8);
    CHECK(buffer.move_word_right());
    CHECK(buffer.cursor() == 11);
    CHECK(buffer.move_word_right());
    CHECK(buffer.cursor() == 12);  // end of line after ';'
    CHECK(!buffer.move_word_right());
    // From whitespace, moving right reaches the next word start.
    buffer.set_text("abc   def");
    buffer.move_home();
    CHECK(buffer.move_right());
    CHECK(buffer.move_right());
    CHECK(buffer.move_right());
    CHECK(buffer.cursor() == 3);  // first space
    CHECK(buffer.move_word_right());
    CHECK(buffer.cursor() == 6);  // 'd'

    // Delete next word with trailing whitespace.
    buffer.set_text("int alpha beta = 1;");
    buffer.move_home();
    CHECK(buffer.erase_word_after());
    CHECK(buffer.text() == "alpha beta = 1;");
    CHECK(buffer.cursor() == 0);
    CHECK(buffer.erase_word_after());
    CHECK(buffer.text() == "beta = 1;");
    buffer.move_end();
    CHECK(!buffer.erase_word_after());
    buffer.set_text("one two");
    buffer.move_home();
    for (int i = 0; i < 4; ++i) {
        buffer.move_right();
    }
    CHECK(buffer.erase_word_after());
    CHECK(buffer.text() == "one ");

    // UTF-8: one code point moves and deletes as one unit.
    buffer.set_text("a\xc3\xa8z");  // "aèz": 4 bytes
    CHECK(buffer.cursor() == 4);
    CHECK(buffer.move_left());
    CHECK(buffer.cursor() == 3);
    CHECK(buffer.move_left());
    CHECK(buffer.cursor() == 1);
    CHECK(buffer.move_right());
    CHECK(buffer.cursor() == 3);
    buffer.move_end();
    CHECK(buffer.erase_before());
    CHECK(buffer.text() == "a\xc3\xa8");  // 'z' removed
    CHECK(buffer.cursor() == 3);
    buffer.move_home();
    CHECK(buffer.move_right());
    CHECK(buffer.cursor() == 1);
    CHECK(buffer.erase_after());  // removes the whole 'è'
    CHECK(buffer.text() == "a");
}

std::string strip_ansi(std::string_view text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
            i += 2;
            while (i < text.size() && !(text[i] >= '@' && text[i] <= '~')) {
                ++i;
            }
            continue;
        }
        out.push_back(text[i]);
    }
    return out;
}

std::optional<grepl::TokenKind> kind_at(const std::vector<grepl::TokenSpan>& spans,
                                        std::size_t offset) {
    for (const auto& span : spans) {
        if (offset >= span.offset && offset < span.offset + span.length) {
            return span.kind;
        }
    }
    return std::nullopt;
}

void test_syntax_highlighter() {
    using grepl::HighlightLanguage;
    using grepl::TokenKind;

    // Empty spans for non-languages and REPL commands.
    CHECK(grepl::highlight_line("int x = 1;", HighlightLanguage::None).empty());
    CHECK(grepl::highlight_line("  :lang cpp", HighlightLanguage::Cpp).empty());

    // Preprocessor directives are one span, including leading whitespace.
    {
        const auto spans = grepl::highlight_line("  #include <stdio.h>", HighlightLanguage::C);
        CHECK(spans.size() == 1);
        if (spans.size() == 1) {
            CHECK(spans[0].offset == 0);
            CHECK(spans[0].length == 20);
            CHECK(spans[0].kind == TokenKind::Preprocessor);
        }
    }

    // Types, keywords, numbers, operators, comments, and identifiers.
    {
        const std::string line = "int x = 42; // note";
        const auto spans = grepl::highlight_line(line, HighlightLanguage::Cpp);
        CHECK(kind_at(spans, 0) == TokenKind::Type);       // int
        CHECK(!kind_at(spans, 4).has_value());             // x
        CHECK(kind_at(spans, 6) == TokenKind::Operator);   // =
        CHECK(kind_at(spans, 8) == TokenKind::Number);     // 42
        CHECK(kind_at(spans, 10) == TokenKind::Operator);  // ;
        CHECK(kind_at(spans, 12) == TokenKind::Comment);   // // note
        CHECK(kind_at(spans, 18) == TokenKind::Comment);

        // Spans are sorted, in bounds, non-overlapping, and reconstruct the line.
        std::size_t position = 0;
        for (const auto& span : spans) {
            CHECK(span.offset >= position);
            CHECK(span.length > 0);
            CHECK(span.offset + span.length <= line.size());
            position = span.offset + span.length;
        }
        CHECK(position <= line.size());
    }

    // Identifiers that merely contain a keyword stay plain.
    {
        const auto spans = grepl::highlight_line("int returned = 0;", HighlightLanguage::Cpp);
        CHECK(kind_at(spans, 0) == TokenKind::Type);
        CHECK(!kind_at(spans, 5).has_value());  // returned
        CHECK(!kind_at(spans, 10).has_value());
    }

    // Strings and characters skip escapes and ignore comment markers inside.
    {
        const auto spans =
            grepl::highlight_line("const char* s = \"/* not */ \\\"x\";", HighlightLanguage::C);
        CHECK(kind_at(spans, 0) == TokenKind::Keyword);   // const
        CHECK(kind_at(spans, 6) == TokenKind::Type);      // char
        CHECK(kind_at(spans, 16) == TokenKind::String);   // "/* not */ \"x\"
        CHECK(kind_at(spans, 31) == TokenKind::Operator); // ;
        const auto chars = grepl::highlight_line("char c = '\\n';", HighlightLanguage::C);
        CHECK(kind_at(chars, 9) == TokenKind::Char);
    }

    // Block comments (including an unterminated one) and line-local behavior.
    {
        const auto spans = grepl::highlight_line("/* fake */ int y;", HighlightLanguage::C);
        CHECK(kind_at(spans, 0) == TokenKind::Comment);
        CHECK(kind_at(spans, 9) == TokenKind::Comment);
        CHECK(kind_at(spans, 11) == TokenKind::Type);  // int
        const auto open = grepl::highlight_line("int x; /* still open", HighlightLanguage::C);
        CHECK(kind_at(open, 7) == TokenKind::Comment);
        CHECK(kind_at(open, 18) == TokenKind::Comment);
    }

    // C and C++ differ on C++-only keywords; C bool is not a keyword.
    {
        const auto cpp = grepl::highlight_line("class Widget { true; };", HighlightLanguage::Cpp);
        CHECK(kind_at(cpp, 0) == TokenKind::Keyword);   // class
        CHECK(!kind_at(cpp, 6).has_value());            // Widget
        CHECK(kind_at(cpp, 15) == TokenKind::Keyword);  // true
        const auto c = grepl::highlight_line("class Widget { true; };", HighlightLanguage::C);
        CHECK(!kind_at(c, 0).has_value());              // class is plain in C
        CHECK(!kind_at(c, 15).has_value());
        const auto c_bool = grepl::highlight_line("bool flag = true;", HighlightLanguage::C);
        CHECK(!kind_at(c_bool, 0).has_value());
    }

    // Numeric literal forms.
    {
        const auto spans =
            grepl::highlight_line("auto n = 0xFFu + 1.5e-3f;", HighlightLanguage::Cpp);
        CHECK(kind_at(spans, 0) == TokenKind::Keyword);  // auto
        CHECK(kind_at(spans, 10) == TokenKind::Number);   // 0xFFu
        CHECK(kind_at(spans, 15) == TokenKind::Operator); // +
        CHECK(kind_at(spans, 17) == TokenKind::Number);   // 1.5e-3f
    }

    // Rendering: disabled returns input verbatim; enabled adds SGR codes and
    // strips back to the exact original text.
    {
        const std::string line = "int x = 42; // note";
        CHECK(grepl::render_highlighted(line, HighlightLanguage::Cpp, false) == line);
        CHECK(grepl::render_highlighted(line, HighlightLanguage::None, true) == line);
        const std::string colored =
            grepl::render_highlighted(line, HighlightLanguage::Cpp, true);
        CHECK(contains(colored, "\x1b[36mint\x1b[0m"));
        CHECK(contains(colored, "\x1b[33m42\x1b[0m"));
        CHECK(contains(colored, "\x1b[1;30m// note\x1b[0m"));
        CHECK(strip_ansi(colored) == line);
        CHECK(grepl::render_highlighted("  :history", HighlightLanguage::Cpp, true) ==
              "  :history");
    }
}

void test_session_build_program() {
    {
        grepl::Session session{*spec_for("c")};
        CHECK(session.empty());
        CHECK(session.build_program().find("int main(void)") != std::string::npos);

        session.append("#include <stdio.h>\nprintf(\"hi\\n\");");
        CHECK(!session.empty());
        CHECK(session.submissions() == 1);
        CHECK(session.prologue_lines() == 1);
        CHECK(session.body_lines() == 1);

        const std::string program = session.build_program();
        const auto include_pos = program.find("#include <stdio.h>");
        const auto main_pos = program.find("int main(void)");
        const auto printf_pos = program.find("printf(\"hi\\n\");");
        CHECK(include_pos != std::string::npos);
        CHECK(main_pos != std::string::npos);
        CHECK(printf_pos != std::string::npos);
        CHECK(include_pos < main_pos);
        CHECK(main_pos < printf_pos);
    }
    {
        // Function definitions belong outside main(), statements inside.
        grepl::Session session{*spec_for("cpp")};
        session.append("int square(int x) {\n    return x * x;\n}");
        CHECK(session.prologue_lines() == 3);
        CHECK(session.body_lines() == 0);

        session.append("if (true) {\n    int y = 1;\n}");
        CHECK(session.prologue_lines() == 3);
        CHECK(session.body_lines() == 3);

        session.append("auto twice = [](int v) { return v * 2; };");
        CHECK(session.body_lines() == 4);
    }
}

void test_session_checkpoint_and_reset() {
    grepl::Session session{*spec_for("c")};
    session.append("int a = 1;");
    const auto checkpoint = session.checkpoint();
    session.append("int broken = ;");
    CHECK(session.body_lines() == 2);
    CHECK(session.submissions() == 2);

    session.restore(checkpoint);
    CHECK(session.body_lines() == 1);
    CHECK(session.submissions() == 1);
    CHECK(!contains(session.build_program(), "broken"));

    session.reset();
    CHECK(session.empty());
    CHECK(session.body_lines() == 0);
    CHECK(session.prologue_lines() == 0);
}

void test_language_catalog() {
    const auto& catalog = grepl::language_catalog();
    CHECK(catalog.size() >= 12);

    for (const grepl::LanguageSpec& spec : catalog) {
        CHECK(!spec.id.empty());
        CHECK(!spec.name.empty());
        CHECK(!spec.compiler.empty());
        CHECK(!spec.source_extension.empty());
    }

    CHECK(spec_for("c")->implemented);
    CHECK(spec_for("cpp")->implemented);
    CHECK(!spec_for("fortran")->implemented);
    CHECK(!spec_for("rust")->implemented);

    CHECK(!grepl::describe_language("no-such-language").has_value());
    CHECK(!grepl::find_executable("gcc-repl-definitely-not-installed").has_value());

    if (grepl::find_executable("gcc")) {
        const auto c = grepl::describe_language("c");
        CHECK(c.has_value() && c->compiler_found() && c->usable());
    }
    if (grepl::find_executable("gfortran").has_value()) {
        // Installed but unimplemented must never be reported as usable.
        CHECK(!grepl::describe_language("fortran")->usable());
    }
}

void test_temp_dir_lifecycle() {
    std::string error;
    std::filesystem::path path;
    {
        auto dir = grepl::TempDir::create(error);
        CHECK(dir.has_value());
        path = dir->path();
        CHECK(std::filesystem::is_directory(path));

        std::ofstream{path / "file.txt"} << "content";
        CHECK(std::filesystem::is_regular_file(path / "file.txt"));
    }
    CHECK(!std::filesystem::exists(path));

    // Move transfers ownership; the moved-from directory must survive.
    auto first = grepl::TempDir::create(error);
    auto second = std::move(*first);
    const auto second_path = second.path();
    first.reset();
    CHECK(std::filesystem::is_directory(second_path));
}

void test_process_runner() {
    std::string error;
    auto dir = grepl::TempDir::create(error);
    CHECK(dir.has_value());
    if (!dir) {
        return;
    }

    {
        grepl::ProcessRequest request;
        request.argv = {"/bin/sh", "-c", "echo out; echo err >&2; exit 3"};
        request.working_directory = dir->path();
        request.stdout_path = dir->path() / "out.txt";
        request.stderr_path = dir->path() / "err.txt";
        const auto outcome = grepl::run_process(request);
        CHECK(outcome.started);
        CHECK(!outcome.timed_out);
        CHECK(outcome.exit_code == 3);
        CHECK(grepl::read_file_best_effort(request.stdout_path) == "out\n");
        CHECK(grepl::read_file_best_effort(request.stderr_path) == "err\n");
    }
    {
        // Arguments are passed literally: no shell interpretation.
        grepl::ProcessRequest request;
        request.argv = {"/bin/echo", "$HOME; echo injected"};
        request.working_directory = dir->path();
        request.stdout_path = dir->path() / "echo.txt";
        request.stderr_path = dir->path() / "echo.err";
        const auto outcome = grepl::run_process(request);
        CHECK(outcome.started);
        CHECK(outcome.exit_code == 0);
        const std::string output = grepl::read_file_best_effort(request.stdout_path);
        CHECK(output == "$HOME; echo injected\n");
    }
    {
        grepl::ProcessRequest request;
        request.argv = {"/bin/sleep", "5"};
        request.working_directory = dir->path();
        request.stdout_path = dir->path() / "sleep.txt";
        request.stderr_path = dir->path() / "sleep.err";
        request.timeout = std::chrono::milliseconds{200};
        const auto outcome = grepl::run_process(request);
        CHECK(outcome.started);
        CHECK(outcome.timed_out);
    }
    {
        grepl::ProcessRequest request;
        request.argv = {"gcc-repl-no-such-binary"};
        request.working_directory = dir->path();
        request.stdout_path = dir->path() / "missing.txt";
        request.stderr_path = dir->path() / "missing.err";
        const auto outcome = grepl::run_process(request);
        CHECK(!outcome.started);
        CHECK(!outcome.error.empty());
    }
}

void test_terminal_clear() {
    std::ostringstream stream;
    const auto result = grepl::terminal::clear_screen(stream);
    CHECK(result == grepl::terminal::ClearResult::Cleared);
    CHECK(stream.str() == "\x1b[2J\x1b[H");
}

void test_c_compile_and_execute() {
    const auto compiler = grepl::find_executable("gcc");
    if (!compiler) {
        std::cout << "SKIP test_c_compile_and_execute: gcc not found\n";
        return;
    }

    const grepl::LanguageSpec& spec = *spec_for("c");
    std::string error;
    auto dir = grepl::TempDir::create(error);
    CHECK(dir.has_value());
    if (!dir) {
        return;
    }

    grepl::Session session{spec};
    session.append("#include <stdio.h>\nprintf(\"value=%d\\n\", 6 * 7);");
    const auto compiled = grepl::compile_source(spec, *compiler, dir->path(), session.build_program());
    CHECK(compiled.success);
    CHECK(compiled.infrastructure_error.empty());
    CHECK(std::filesystem::is_regular_file(compiled.executable_path));
    CHECK(compiled.diagnostics.empty());

    if (compiled.success) {
        const auto ran = grepl::run_binary(compiled.executable_path, dir->path());
        CHECK(ran.started);
        CHECK(ran.exit_code == 0);
        CHECK(ran.standard_output == "value=42");
    }

    grepl::Session failing{spec};
    failing.append("int broken = ;");
    const auto failed = grepl::compile_source(spec, *compiler, dir->path(), failing.build_program());
    CHECK(!failed.success);
    CHECK(contains(failed.diagnostics, "error:"));
    CHECK(contains(failed.diagnostics, "<repl>"));

    grepl::Session crashing{spec};
    crashing.append("return 7;");
    const auto crash_binary =
        grepl::compile_source(spec, *compiler, dir->path(), crashing.build_program());
    CHECK(crash_binary.success);
    if (crash_binary.success) {
        const auto ran = grepl::run_binary(crash_binary.executable_path, dir->path());
        CHECK(ran.started);
        CHECK(ran.exit_code == 7);
    }

    grepl::Session writing{spec};
    writing.append("#include <stdio.h>\nprintf(\"out\\n\");\nfprintf(stderr, \"bad\\n\");");
    const auto writer_binary =
        grepl::compile_source(spec, *compiler, dir->path(), writing.build_program());
    CHECK(writer_binary.success);
    if (writer_binary.success) {
        const auto ran = grepl::run_binary(writer_binary.executable_path, dir->path());
        CHECK(ran.standard_output == "out");
        CHECK(ran.standard_error == "bad");
    }
}

void test_cpp_compile_and_execute() {
    const auto compiler = grepl::find_executable("g++");
    if (!compiler) {
        std::cout << "SKIP test_cpp_compile_and_execute: g++ not found\n";
        return;
    }

    const grepl::LanguageSpec& spec = *spec_for("cpp");
    std::string error;
    auto dir = grepl::TempDir::create(error);
    CHECK(dir.has_value());
    if (!dir) {
        return;
    }

    grepl::Session session{spec};
    session.append("#include <iostream>\nint answer = 40 + 2;");
    session.append("std::cout << \"answer=\" << answer << std::endl;");
    const auto compiled = grepl::compile_source(spec, *compiler, dir->path(), session.build_program());
    CHECK(compiled.success);
    CHECK(compiled.diagnostics.empty());
    if (compiled.success) {
        const auto ran = grepl::run_binary(compiled.executable_path, dir->path());
        CHECK(ran.started);
        CHECK(ran.exit_code == 0);
        CHECK(ran.standard_output == "answer=42");
    }

    grepl::Session failing{spec};
    failing.append("std::string s = ;");
    const auto failed = grepl::compile_source(spec, *compiler, dir->path(), failing.build_program());
    CHECK(!failed.success);
    CHECK(contains(failed.diagnostics, "error:"));
}

}  // namespace

int main() {
    test_command_parser();
    test_continuation_heuristic();
    test_line_buffer();
    test_syntax_highlighter();
    test_session_build_program();
    test_session_checkpoint_and_reset();
    test_language_catalog();
    test_temp_dir_lifecycle();
    test_process_runner();
    test_terminal_clear();
    test_c_compile_and_execute();
    test_cpp_compile_and_execute();

    if (g_failures != 0) {
        std::cerr << g_failures << " of " << g_checks << " checks failed\n";
        return 1;
    }
    std::cout << "all " << g_checks << " checks passed\n";
    return 0;
}
