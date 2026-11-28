// The copy writer: the switched copies the mutation build compiles.
//
// The spot finder (find.h) says where a bug can be planted. This file takes
// its spots and writes, for each .c or .cpp source, a copy in which every
// planted spot sits behind its own numbered switch, as a HYDRA_MUT call
// (tools/mutate/hydra_mutant.h is the one home of that macro, its compare
// helpers and the rule for passing a side that holds a comma). Each copy gets
// one added line that includes that header; include_at says where and why.
//
// With every switch off a copy, less its added line, reads exactly as its
// original, and with one switch on it differs from the original only by that
// switch's change. After writing each copy the writer reads it back and
// checks both, byte for byte; a copy that fails stops the run.
//
// What it writes, all under the out folder:
//
//     mutated/<path relative to root>   the copies; the HYDRA_MUTATION block of
//                                       CMakeLists.txt reads this folder
//     mutants.json                      every switch and every skipped spot
//     skipped.txt                       the skipped spots, one per line
//
// listing_json is the one home of mutants.json's shape, kMutantsFormat its
// version. Every offset here counts bytes of the file as it is on disk, as
// find.h's do. It decides nothing about the game and reads no chart.
#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "find.h"

namespace mutate {

// The version of mutants.json's shape, which the runner checks.
inline constexpr int kMutantsFormat = 1;

// The reasons the copy writer itself skips a spot, each key beside its words,
// in a fixed order. None shares a key with find.h's skip_reasons().
const std::vector<std::pair<std::string, std::string>>& rewrite_skip_reasons();

// find.h's skip reasons, then the copy writer's, in that order. Throws
// std::logic_error if a key appears twice.
std::vector<std::pair<std::string, std::string>> all_skip_reasons();

// Whether the mutation build takes a copy of the file at `path`. The
// HYDRA_MUTATION block of CMakeLists.txt says which sources it compiles from
// a copy and refuses a copy of any other; this must agree with it.
bool takes_copy(const std::string& path);

// The one line the writer adds to a copy, without its line break.
const std::string& include_text();

// A copy the writer cannot write or read back, or a request it refuses.
class RewriteError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// One planted spot with the switch number it is given.
struct Numbered {
    int number = 0;
    Spot spot;
};

// What switch `number`, on, writes in place of [start, end) of the source.
struct Change {
    size_t start = 0;
    size_t end = 0;
    std::string text;
};

// A compare spot becomes a call to its helper in hydra_mutant.h on its two
// operands, with the switch number as the helper's template argument, so a
// type with no usable operator fails to build naming the switch. Every other
// spot is its token's replacement.
Change changed_span(const std::string& text, int number, const Spot& s);

// `text` with every numbered spot wrapped in its switch. Spots whose
// expressions share one bound, or nest, wrap the whole expression once each,
// innermost first; the "on" side of each switch is the original expression
// with that one change. Throws RewriteError when a spot does not match the
// text, lies outside its expression, or (for a compare) has no operands
// inside it. The spots must not cross (crossing_spots).
std::string wrap_text(const std::string& text, const std::vector<Numbered>& numbered);

// Finder numbers of the planted spots whose expressions cross another's, so
// no wrapping can hold both.
std::vector<int> crossing_spots(const std::vector<Spot>& planted);

// The text with each comment and the inside of each string or character
// literal made spaces, line breaks kept, so every byte sits at its source
// offset. codelex (tests/code_lexer.h) decides what is code.
std::string code_view(const std::string& text);

// Where the include line goes: the start of the file's first #include line,
// or a rewrite_skip_reasons() key when the file gets no sure place for it.
// It goes there, not at the top, because the C runtime reads macros such as
// _CRT_SECURE_NO_WARNINGS when its headers are first included, and the
// switch header includes some, so the file's own leading #define, #undef and
// #pragma lines must come first. A first #include inside an #if block may not
// be compiled, so such a file, like a file with no #include, gets none.
struct IncludePlace {
    std::optional<size_t> at;
    std::optional<std::string> skip;
};
IncludePlace include_at(const std::string& text);

// The added line, ended the way the line it goes before is ended.
std::string include_line(const std::string& text, size_t at);

// One piece of a copy read back: plain text, or a switch with its two sides.
struct CopyPiece {
    bool is_switch = false;
    std::string text;              // plain text; empty for a switch
    int number = 0;                // the switch
    size_t start = 0;              // offset of HYDRA_MUT
    size_t end = 0;                // offset just past its closing bracket
    std::vector<CopyPiece> off;    // the side taken with the switch off
    std::vector<CopyPiece> on;     // the side taken with it on
};

// A copy read back: its pieces with the added include line left out (their
// offsets count in the copy without that line), and where that line was.
struct ReadBack {
    std::vector<CopyPiece> pieces;
    size_t include_offset = 0;
    size_t include_length = 0;
};

// Reads a copy's text back. Throws RewriteError unless it holds exactly one
// include line in code and every HYDRA_MUT in code has two sides that close.
ReadBack read_back(const std::string& copy);

// The text with switch `on` (or none) on: each switch replaced by the side it
// picks.
std::string take_sides(const std::vector<CopyPiece>& pieces, std::optional<int> on = std::nullopt);

// Every switch in the pieces, outer ones first.
std::vector<const CopyPiece*> switches_in(const std::vector<CopyPiece>& pieces);

// Reads a copy back and throws RewriteError unless it holds its one include
// line at `at`, every switch off gives `original`, it holds exactly the
// numbered switches, and each switch on alone gives the original with that
// one change. Returns what it read.
ReadBack check_copy(const std::string& copy, const std::string& original, const std::vector<Numbered>& numbered,
                    size_t at);

// One switch, as mutants.json lists it.
struct Mutant {
    int number = 0;
    std::string file;  // relative to root, forward slashes
    std::string copy;  // relative to mutated/
    int line = 0;      // the spot's line in the source
    int copy_first = 0;  // the switch's first and last line in the copy
    int copy_last = 0;
    std::string kind;
    std::string change;
    int spot = 0;  // the finder's number in the file
};

// One skipped spot, as mutants.json lists it.
struct Skipped {
    std::string file;
    int line = 0;
    std::string kind;
    std::string change;
    int spot = 0;
    std::string reason;  // an all_skip_reasons() key
};

// One source file's copy, worked out in memory: what rewrite writes for it.
struct FilePlan {
    std::string rel;                  // relative to root, forward slashes
    std::vector<Numbered> planted;    // numbered from first_number on
    std::vector<Skipped> skipped;     // in the finder's order
    std::optional<size_t> include_at; // set when there is a copy
    std::string copy;                 // the copy's text; empty when there is none
};

// The plan for the source `text` of the file `rel`, whose switches start at
// `first_number`. A file with no planted spot left gets no copy.
FilePlan plan_file(const std::string& rel, const std::string& text, int first_number);

// What one run wrote.
struct Listing {
    std::string root;  // absolute, forward slashes
    std::vector<std::string> copies;
    std::vector<Mutant> mutants;
    std::vector<Skipped> skipped;
};

// mutants.json's text. A listing that is not complete names only its copies,
// so a run that stops part way still tells the next run what to clear.
std::string listing_json(const Listing& listing, bool complete);

// skipped.txt's text: one line per skipped spot, with its reason's words.
std::string skipped_text(const Listing& listing);

// Writes the copies, mutants.json and skipped.txt under `out` for the given
// files (absolute, or relative to `root`), and returns what it wrote. Switch
// numbers run 1, 2, 3 ... over the files in path order, then the finder's
// order inside a file, so the same files always give the same numbers.
//
// It refuses an `out` inside root's src folder, a file outside root or inside
// out, and a file that already holds the include line. Before writing it
// removes the copies the last run's mutants.json listed, and stops if
// mutated/ holds any file that listing does not name.
Listing rewrite(const std::vector<std::string>& files, const std::string& out, const std::string& root);

}  // namespace mutate
