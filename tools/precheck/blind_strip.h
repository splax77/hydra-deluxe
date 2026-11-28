// The strip step of hydra_precheck --blind-copy (blind_copy.h): which files
// of the copy hold comments, where each comment is, and the file with them
// removed. A removed comment's bytes become spaces and its line breaks stay,
// so every byte and every line of a stripped file sits where it sat at the
// commit, and a line the auditor cites in the copy is that line at the
// commit.
//
// The languages the code lexer reads are its to split (tests/code_lexer.h).
// The other forms here are file formats the lexer does not read; each one's
// reader in the .cpp names the program whose reading it follows.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "blind_copy.h"
#include "code_lexer.h"

namespace precheck {

// How a file's comments are written.
enum class CommentForm {
    Lexed,          // a language of the code lexer, in `lang`
    Cmake,          // CMake's language
    HashAtStart,    // a line whose first character is '#' is a comment
    HashAfterBlanks,  // a line whose first character after blanks is '#' is a comment
    Xml,            // XML's <!-- --> comments
};

struct CommentReading {
    CommentForm form = CommentForm::Lexed;
    codelex::Lang lang = codelex::Lang::Cpp;  // read only for CommentForm::Lexed
};

// How the comments of `path` (a repo path with "/" separators) are read, or
// nothing when the strip step does not read such a file.
std::optional<CommentReading> comment_reading(const std::string& path);

// Every comment of `text` as a [begin, end) byte span, in order.
std::vector<std::pair<size_t, size_t>> comment_spans(const std::string& text, const CommentReading& reading);

// `text` with every comment's bytes but its line breaks turned into spaces.
std::string strip_comments(const std::string& text, const CommentReading& reading);

// The leak check: the lines (1-based) of `stripped` that still hold a
// comment with any byte that is not blank, read the same way again. Empty
// for a clean strip.
std::vector<int> comment_leaks(const std::string& stripped, const CommentReading& reading);

// The step make_blind_copy is handed: it reads every file comment_reading
// reads, and its strip throws std::runtime_error naming the leaked lines when
// the leak check finds any.
BlindStrip blind_strip();

}  // namespace precheck
