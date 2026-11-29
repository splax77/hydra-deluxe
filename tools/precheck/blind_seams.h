// hydra_precheck --seams: the lines of a C++ file where a test swaps a
// production function, or a production object's field, for its own (a
// "seam"). Which text counts as a seam is the forms file,
// tools/blind_copy/seam_patterns.txt; this file adds no form of its own.
#pragma once

#include <regex>
#include <string>
#include <vector>

namespace precheck {

// One seam form: its label, its pattern, and one real line of one repo file
// the pattern must find.
struct SeamForm {
    std::string label;
    std::string pattern;  // the pattern as the forms file writes it
    std::regex regex;     // pattern, read as an ECMAScript regex
    std::string example_file;  // a repo path, with forward slashes
    std::string example;       // a whole line of example_file, trimmed
};

// The forms file's path under a repo root.
inline constexpr const char* kSeamFormsFile = "tools/blind_copy/seam_patterns.txt";

// Every form in the forms file's text, in its order. A blank line or one that
// starts with # holds none; every other line is four fields joined by " | ".
// Throws std::invalid_argument naming the line when one has fewer fields or
// a pattern that is not a valid regex.
std::vector<SeamForm> parse_seam_forms(const std::string& text);

// One line that holds a seam: its line number, from 1, and the label of every
// form that finds it, in the forms file's order.
struct SeamHit {
    int line = 0;
    std::vector<std::string> labels;
};

// Whether the seam finder reads `file`: whether codelex reads it as C++ by
// its extension (codelex::language_of_extension).
bool seam_finder_reads(const std::string& file);

// Every line of `text`, the source of the C++ file `file`, that a form finds.
// Each form searches the line with its comments and the inside of its string
// literals blanked (code_mask.h), so a seam's name in a comment or a string
// is not a seam. Throws std::invalid_argument when seam_finder_reads refuses
// `file`.
std::vector<SeamHit> find_seams(const std::string& text, const std::string& file,
                                const std::vector<SeamForm>& forms);

}  // namespace precheck
