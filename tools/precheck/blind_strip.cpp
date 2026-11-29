#include "blind_strip.h"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <stdexcept>

#include "core/strutil.h"

namespace precheck {

namespace {

using Spans = std::vector<std::pair<size_t, size_t>>;

// The end of the line that holds `i`: the index of its newline, or the end
// of the text.
size_t line_end(const std::string& t, size_t i) {
    const size_t e = t.find('\n', i);
    return e == std::string::npos ? t.size() : e;
}

Spans lexed_spans(const std::string& t, codelex::Lang lang) {
    Spans out;
    for (const codelex::Piece& p : codelex::split(t, lang))
        if (p.kind == codelex::Kind::Comment) out.emplace_back(p.begin, p.end);
    return out;
}

// The bracket "[" "="* "[" that opens at `at`, if one does: the text that
// closes it ("]" with as many "=" and "]"), and the index just past the open.
std::optional<std::pair<std::string, size_t>> cmake_bracket_open(const std::string& t, size_t at) {
    if (at >= t.size() || t[at] != '[') return std::nullopt;
    size_t j = at + 1;
    while (j < t.size() && t[j] == '=') ++j;
    if (j >= t.size() || t[j] != '[') return std::nullopt;
    return std::make_pair("]" + std::string(j - at - 1, '=') + "]", j + 1);
}

// One past the text `close` that ends a bracket opened before `from`, or
// the end of the text when it never closes.
size_t past_close(const std::string& t, size_t from, const std::string& close) {
    const size_t e = t.find(close, from);
    return e == std::string::npos ? t.size() : e + close.size();
}

// CMake's language, as cmake-language(7) writes it: "#" followed by a
// bracket opens a bracket comment that runs to its matching close, and any
// other "#" opens a line comment. A "#" inside a quoted argument, inside a
// bracket argument or escaped with a backslash is text.
Spans cmake_spans(const std::string& t) {
    Spans out;
    bool arg_start = true;  // the last byte ended an argument, or there is none
    size_t i = 0;
    while (i < t.size()) {
        const char c = t[i];
        if (c == '#') {
            size_t e;
            if (const auto open = cmake_bracket_open(t, i + 1))
                e = past_close(t, open->second, open->first);
            else
                e = line_end(t, i);
            out.emplace_back(i, e);
            i = e;
            arg_start = true;
            continue;
        }
        if (c == '"') {
            size_t j = i + 1;
            while (j < t.size() && t[j] != '"') j += t[j] == '\\' ? 2 : 1;
            i = j < t.size() ? j + 1 : t.size();
            arg_start = false;
            continue;
        }
        if (arg_start) {
            if (const auto open = cmake_bracket_open(t, i)) {
                i = past_close(t, open->second, open->first);
                arg_start = false;
                continue;
            }
        }
        if (c == '\\') {
            i += 2;
            arg_start = false;
            continue;
        }
        arg_start = c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '(' || c == ')';
        ++i;
    }
    return out;
}

// Lines whose '#' comes first, after any blanks when `after_blanks`. Each
// comment runs to the end of its line.
Spans hash_line_spans(const std::string& t, bool after_blanks) {
    Spans out;
    size_t at = 0;
    while (at < t.size()) {
        const size_t end = line_end(t, at);
        size_t i = at;
        if (after_blanks)
            while (i < end && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\v' || t[i] == '\f')) ++i;
        if (i < end && t[i] == '#') out.emplace_back(i, end);
        at = end + 1;
    }
    return out;
}

// XML's comments, as the XML 1.0 standard writes them: "<!--" to "-->". The
// same characters inside a CDATA section or a processing instruction are
// text. An attribute value cannot hold "<", so a tag holds no comment.
Spans xml_spans(const std::string& t) {
    Spans out;
    size_t i = 0;
    while (i < t.size()) {
        if (t.compare(i, 4, "<!--") == 0) {
            const size_t e = past_close(t, i + 4, "-->");
            out.emplace_back(i, e);
            i = e;
        } else if (t.compare(i, 9, "<![CDATA[") == 0) {
            i = past_close(t, i + 9, "]]>");
        } else if (t.compare(i, 2, "<?") == 0) {
            i = past_close(t, i + 2, "?>");
        } else {
            ++i;
        }
    }
    return out;
}

bool is_blank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }

}  // namespace

std::optional<CommentReading> comment_reading(const std::string& path) {
    const std::filesystem::path p(path);
    const std::string name = p.filename().string();
    const std::string ext = hydra::to_lower_ascii(p.extension().string());
    // CMake reads its own files.
    if (name == "CMakeLists.txt" || ext == ".cmake") return CommentReading{CommentForm::Cmake};
    // The slice list's reader is the file(STRINGS) call in CMakeLists.txt that
    // reads tests/shards.txt; this form follows which lines it skips.
    if (path == "tests/shards.txt") return CommentReading{CommentForm::HashAtStart};
    // The seam forms' reader is parse_seam_forms in blind_seams.cpp, which
    // skips a line that starts with '#'.
    if (path == "tools/blind_copy/seam_patterns.txt") return CommentReading{CommentForm::HashAtStart};
    // The first-use lines' reader is read_first_use_lines in tools/mutate/studies.cpp,
    // which skips a line that starts with '#'.
    if (path == "tools/mutate/first_use_lines.txt") return CommentReading{CommentForm::HashAtStart};
    // hydra_uitest --script reads a script through command_line in
    // tests/ui/uitest_script.cpp, which skips a line whose first character
    // after blanks is '#'.
    if (path.rfind("tests/ui/scripts/", 0) == 0 && ext == ".txt") return CommentReading{CommentForm::HashAfterBlanks};
    // tools/doc_shots.ps1 trims each line of the shot list and skips one
    // that then starts with '#'.
    if (path == "tools/doc_shots/shots.txt") return CommentReading{CommentForm::HashAfterBlanks};
    // A .mjs file is JavaScript that Node runs. TypeScript's comments,
    // strings, regular expressions and templates are JavaScript's, so the
    // lexer's TypeScript reading reads it.
    if (ext == ".mjs") return CommentReading{CommentForm::Lexed, codelex::Lang::TypeScript};
    // The fuzz targets' dictionaries (-dict=). Their reader is libFuzzer's
    // ParseDictionaryFile (compiler-rt/lib/fuzzer/FuzzerUtil.cpp); this form
    // follows which lines it skips as comments.
    if (path.rfind("tests/fuzz/", 0) == 0 && ext == ".dict") return CommentReading{CommentForm::HashAfterBlanks};
    // A JSON string is a C++ double-quoted string, and JSON outside its
    // strings holds no quote, "/" or "'", so the C++ reading changes nothing
    // in plain JSON and removes the comments a JSON-with-comments file holds.
    if (ext == ".json") return CommentReading{CommentForm::Lexed, codelex::Lang::Cpp};
    // The resource compiler runs a resource script through the C
    // preprocessor, so its comments are C's.
    if (ext == ".rc") return CommentReading{CommentForm::Lexed, codelex::Lang::Cpp};
    // A Windows manifest is an XML file.
    if (ext == ".xml" || ext == ".manifest") return CommentReading{CommentForm::Xml};
    if (const std::optional<codelex::Lang> lang = codelex::language_of_extension(ext))
        return CommentReading{CommentForm::Lexed, *lang};
    return std::nullopt;
}

std::vector<std::pair<size_t, size_t>> comment_spans(const std::string& text, const CommentReading& reading) {
    switch (reading.form) {
        case CommentForm::Lexed: return lexed_spans(text, reading.lang);
        case CommentForm::Cmake: return cmake_spans(text);
        case CommentForm::HashAtStart: return hash_line_spans(text, false);
        case CommentForm::HashAfterBlanks: return hash_line_spans(text, true);
        case CommentForm::Xml: return xml_spans(text);
    }
    throw std::logic_error("comment_spans: a comment form with no reader");
}

std::string strip_comments(const std::string& text, const CommentReading& reading) {
    std::string out = text;
    for (const auto& [b, e] : comment_spans(text, reading))
        for (size_t i = b; i < e; ++i)
            if (out[i] != '\n') out[i] = ' ';
    return out;
}

std::vector<int> comment_leaks(const std::string& stripped, const CommentReading& reading) {
    std::vector<int> lines;
    for (const auto& [b, e] : comment_spans(stripped, reading)) {
        for (size_t i = b; i < e; ++i) {
            if (is_blank(stripped[i])) continue;
            const int line = 1 + static_cast<int>(std::count(stripped.begin(), stripped.begin() + i, '\n'));
            if (lines.empty() || lines.back() != line) lines.push_back(line);
        }
    }
    return lines;
}

BlindStrip blind_strip() {
    BlindStrip s;
    s.reads = [](const std::string& path) { return comment_reading(path).has_value(); };
    s.strip = [](const std::string& path, const std::string& bytes) {
        const std::optional<CommentReading> reading = comment_reading(path);
        if (!reading) throw std::runtime_error("the strip step does not read this file");
        std::string out = strip_comments(bytes, *reading);
        const std::vector<int> leaks = comment_leaks(out, *reading);
        if (!leaks.empty()) {
            std::string what = "comment text is left after the strip, at line: ";
            for (size_t i = 0; i < leaks.size(); ++i) what += (i ? ", " : "") + std::to_string(leaks[i]);
            throw std::runtime_error(what);
        }
        return out;
    };
    return s;
}

}  // namespace precheck
