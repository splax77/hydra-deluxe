// Text helpers for ch_facts. Every file ch_facts reads is UTF-8, and these
// work on UTF-8 bytes. Where a helper stands in for a Python string method
// that the old tool used, its comment names that method, so a reader can
// check the two split, strip and quote text the same way.

#ifndef HYDRA_CH_FACTS_TEXT_H
#define HYDRA_CH_FACTS_TEXT_H

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ch_facts {

// A refusal with one plain line: the dump, a page or a file cannot be read,
// or a lookup does not match. main() prints it after "ch_facts: ".
struct FactsError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Whether `name` is plain ASCII; the obfuscator's scrambled names are not.
bool is_readable(std::string_view name);

// The lines of a text, as Python's str.splitlines() gives them after a text
// read turned \r\n and \r into \n.
std::vector<std::string> split_lines(std::string_view text);

// Turns \r\n and a lone \r into \n, as a Python text read does.
std::string universal_newlines(std::string_view text);

// Python's str.strip(), str.rstrip() and str.split() with no argument: the
// whitespace is Python's str.isspace() set.
std::string_view strip(std::string_view s);
std::string_view rstrip(std::string_view s);
std::vector<std::string> split_ws(std::string_view s);

// Python's str.split(sep) for a one-character separator: empty pieces kept.
std::vector<std::string> split_on(std::string_view s, char sep);

std::string join(const std::vector<std::string>& parts, std::string_view sep);

bool starts_with(std::string_view s, std::string_view prefix);
bool ends_with(std::string_view s, std::string_view suffix);

bool is_ascii_digit(char c);
bool is_hex_digit(char c);
// [A-Za-z_] and \w, read as ASCII.
bool is_ident_start(char c);
bool is_ident_char(char c);
// The whole of `s` is [A-Za-z_]\w* in ASCII.
bool is_identifier(std::string_view s);

// Python's \w for one code point, which counts a letter or digit of any
// script. Used where the old tool's \b read text that may hold non-ASCII.
bool is_word_codepoint(uint32_t cp);
// The code point that ends just before `pos` and the one that starts at it.
uint32_t codepoint_before(std::string_view s, size_t pos);
uint32_t codepoint_at(std::string_view s, size_t pos);

// "0x" + upper-case hex, as Python's f"0x{n:X}".
std::string hex_upper(uint64_t n);

// A run of hex digits (no 0x) as a number. Throws FactsError past 64 bits.
uint64_t parse_hex(std::string_view digits);
// A run of decimal digits as a number. Throws FactsError past 64 bits.
int64_t parse_dec(std::string_view digits);

// Python's repr() of a str, for the messages and listings that print one.
std::string py_repr(std::string_view s);

// Python's repr() of a float: the shortest digits that read back, in Python's
// layout. The listings and ch_snapshot's ghost axis value print this way.
std::string py_float_repr(double x);

// A whole file's bytes, and a file written as given. Both throw FactsError
// naming the path.
std::string read_file(const std::string& path);
void write_file(const std::string& path, std::string_view text);

}  // namespace ch_facts

#endif  // HYDRA_CH_FACTS_TEXT_H
