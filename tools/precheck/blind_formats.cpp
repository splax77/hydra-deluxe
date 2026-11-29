#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "blind_formats.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
#include <map>
#include <regex>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "blind_strip.h"
#include "code_lexer.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "git_text.h"

namespace precheck {

namespace {

// ---- Text helpers shared by the three checks ----

bool ident(char c) { return codelex::detail::ident_char(c); }

bool ascii_digit(char c) { return c >= '0' && c <= '9'; }

bool all_digits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), ascii_digit);
}

// A run of digits as a line number. A number with more digits than a long
// long always holds is held as the largest long long, which no file reaches.
long long line_number(const std::string& digits) {
    if (digits.size() > static_cast<size_t>(std::numeric_limits<long long>::digits10))
        return std::numeric_limits<long long>::max();
    return std::stoll(digits);
}

std::vector<std::string> split_on(const std::string& s, const std::string& sep) {
    std::vector<std::string> out;
    size_t at = 0;
    for (;;) {
        const size_t next = s.find(sep, at);
        if (next == std::string::npos) {
            out.push_back(s.substr(at));
            return out;
        }
        out.push_back(s.substr(at, next - at));
        at = next + sep.size();
    }
}

std::string join_on(const std::vector<std::string>& parts, const std::string& sep, size_t from = 0) {
    std::string out;
    for (size_t i = from; i < parts.size(); ++i) {
        if (i > from) out += sep;
        out += parts[i];
    }
    return out;
}

// Every run of blanks made one space, with none at either end.
std::string squash(const std::string& s) {
    std::string out;
    bool gap = false;
    for (char c : s) {
        if (hydra::is_ascii_space(c)) {
            gap = !out.empty();
            continue;
        }
        if (gap) out += ' ';
        gap = false;
        out += c;
    }
    return out;
}

bool blank(const std::string& s) { return hydra::trim(s).empty(); }

// Text before the first ": ", the separator and the rest, as a key line is
// split. `found` is false when the line holds no ": ".
struct KeyLine {
    std::string key;
    bool found = false;
    std::string rest;
};

KeyLine split_key(const std::string& line) {
    const size_t at = line.find(": ");
    if (at == std::string::npos) return {line, false, ""};
    return {line.substr(0, at), true, line.substr(at + 2)};
}

// A text quoted for a message: between single quotes, or double quotes when
// it holds a single quote and no double one, with backslashes, the chosen
// quote and line breaks written as escapes, so the reader sees exactly what
// the file holds.
std::string quoted(const std::string& s) {
    const bool has_single = s.find('\'') != std::string::npos;
    const bool has_double = s.find('"') != std::string::npos;
    const char q = (has_single && !has_double) ? '"' : '\'';
    std::string out(1, q);
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == q) out += std::string("\\") + q;
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else out += c;
    }
    out += q;
    return out;
}

// How many characters UTF-8 text holds: every byte that does not continue a
// character starts one.
size_t char_count(const std::string& s) {
    size_t count = 0;
    for (char c : s)
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++count;
    return count;
}

// The first `n` characters of UTF-8 text, never cutting a character.
std::string first_chars(const std::string& s, size_t n) {
    size_t count = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if ((c & 0xC0) != 0x80) {
            if (count == n) return s.substr(0, i);
            ++count;
        }
    }
    return s;
}

// A file's lines, split at \n, \r\n and \r, with no empty line after a final
// break: how a text file read line by line is numbered.
std::vector<std::string> universal_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n' || text[i] == '\r') {
            out.push_back(text.substr(start, i - start));
            if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
            start = i + 1;
        }
    }
    if (start < text.size()) out.push_back(text.substr(start));
    return out;
}

// The facts file's lines. Besides \n, \r\n and \r, each of these ends a line
// too: vertical tab, form feed, the file, group and record separators, the
// next-line character and the line and paragraph separators. An agent's file
// that holds one gets a line number for each piece, so a cite of the facts
// file counts its lines the way the check does.
std::vector<std::string> facts_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t start = 0;
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        size_t width = 0;
        if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') width = 2;
        else if (c == '\n' || c == '\r' || c == 0x0B || c == 0x0C || (c >= 0x1C && c <= 0x1E)) width = 1;
        else if (c == 0xC2 && i + 1 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0x85) width = 2;
        else if (c == 0xE2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0x80 &&
                 (static_cast<unsigned char>(text[i + 2]) == 0xA8 || static_cast<unsigned char>(text[i + 2]) == 0xA9))
            width = 3;
        if (width) {
            out.push_back(text.substr(start, i - start));
            i += width;
            start = i;
        } else {
            ++i;
        }
    }
    if (start < text.size()) out.push_back(text.substr(start));
    return out;
}

// The comparison file's lines, numbered as an editor numbers them: the lines
// split_lines gives, after a UTF-8 byte order mark at the start is dropped,
// because the mark is not text.
std::vector<std::string> editor_lines(std::string text) {
    if (text.rfind("\xEF\xBB\xBF", 0) == 0) text.erase(0, 3);
    return split_lines(text);
}

std::string base_name(const std::string& path) {
    for (size_t i = path.size(); i > 0; --i)
        if (hydra::is_path_separator(path[i - 1])) return path.substr(i);
    return path;
}

bool is_file(const std::string& path) {
    return hydra::file_exists_utf8(path) && !hydra::is_directory_utf8(path);
}

// ---- The copy's files, read once each ----

class CitedFiles {
public:
    explicit CitedFiles(std::string copy) : copy_(std::move(copy)) {}

    const std::string& copy() const { return copy_; }

    // How many lines the file of a cite has, or nothing when it is not a
    // file in the copy. A line ends at \n, \r\n or \r.
    std::optional<long long> line_count(const std::string& cite_path) {
        const std::optional<std::string> path = copy_file(copy_, cite_path);
        if (!path || !is_file(*path)) return std::nullopt;
        auto it = counts_.find(*path);
        if (it == counts_.end())
            it = counts_.emplace(*path, static_cast<long long>(universal_lines(hydra::read_file_text(*path)).size()))
                     .first;
        return it->second;
    }

    // The file of a cite with its comments blanked, line breaks kept, or ""
    // when it is not a file in the copy. Which bytes are a comment is the
    // strip step's reading of that file (blind_strip.h); a file the strip
    // step does not read is taken as it is.
    const std::string& code_text(const std::string& cite_path) {
        static const std::string kNone;
        const std::optional<std::string> path = copy_file(copy_, cite_path);
        if (!path || !is_file(*path)) return kNone;
        auto it = texts_.find(*path);
        if (it == texts_.end()) {
            std::string text = hydra::read_file_text(*path);
            const std::string repo_path = cite_path.size() > 5 ? cite_path.substr(5) : std::string();
            if (const std::optional<CommentReading> reading = comment_reading(repo_path))
                text = strip_comments(text, *reading);
            it = texts_.emplace(*path, std::move(text)).first;
        }
        return it->second;
    }

    // The lines a line cite names, comments blanked, joined by spaces.
    std::string range_text(const Cite& c) {
        const std::vector<std::string> lines = universal_lines(code_text(c.path));
        std::vector<std::string> picked;
        for (long long n = std::max(1LL, c.a); n <= c.b && n <= static_cast<long long>(lines.size()); ++n)
            picked.push_back(lines[static_cast<size_t>(n - 1)]);
        return join_on(picked, " ");
    }

private:
    std::string copy_;
    std::map<std::string, long long> counts_;
    std::map<std::string, std::string> texts_;
};

// A line cite's own checks, shared by the facts and traces checks: its file
// is in the copy, its lines are in the file, and it is no wider than
// kMaxRangeLines. The reason it fails, or nothing.
std::optional<std::string> line_cite_problem(CitedFiles& files, const Cite& c, const std::string& lead) {
    const std::optional<long long> count = files.line_count(c.path);
    if (!count) return lead + "file of " + quoted(c.text) + " is not in the copy";
    if (c.a < 1 || c.b < c.a || c.b > *count)
        return lead + "line of " + quoted(c.text) + " is not in the file, which has " + std::to_string(*count) +
               " lines";
    if (c.b - c.a + 1 > kMaxRangeLines)
        return lead + "range " + quoted(c.text) + " is wider than " + std::to_string(kMaxRangeLines) + " lines";
    return std::nullopt;
}

const char* const kCodeSuffixes[] = {".cpp", ".h", ".hpp", ".c", ".cc", ".py", ".cmake"};

}  // namespace

// ---- The facts format ----

const std::vector<std::string>& source_words() {
    static const std::vector<std::string> words = {kSourceTestdata,   kSourceWritesItself,   kSourceBuildsInCode,
                                                   kSourceReplaces,   kSourceProducesItself, kSourceNetwork,
                                                   kCannotTell};
    return words;
}

const std::vector<std::string>& seam_sources() {
    static const std::vector<std::string> words = {kSourceReplaces, kSourceProducesItself, kSourceBuildsInCode};
    return words;
}

const std::vector<std::string>& made_up_sources() {
    static const std::vector<std::string> words = {kSourceReplaces, kSourceProducesItself, kSourceBuildsInCode,
                                                   kSourceWritesItself, kCannotTell};
    return words;
}

const std::vector<std::string>& stand_in_words() {
    static const std::vector<std::string> words = {
        "throws",
        "returns a value the test builds",
        "returns a file's content",
        "waits then calls the real function",
        "records its arguments",
        kCannotTell,
    };
    return words;
}

std::string facts_format_text() {
    const std::string sep = kFieldSep;
    std::string t;
    t += "The facts file has these line kinds and no others. Blank lines are allowed.\n";
    t += "Fields are separated by \"" + sep + "\". No field except a check's two sides may hold\n";
    t += "parentheses or brackets, and nothing may follow the last field. An input name\n";
    t += "is at most " + std::to_string(kMaxInputName) + " characters.\n";
    t += "\n";
    t += "## <test name: the test function's name, or the TEST_CASE string, as it is written in the code>\n";
    t += "location: <cite of the test's first line>\n";
    t += "check: <left> | <right> | left made at: <cites> | right made at: <cites> | same function: <yes <line "
         "cite>, no, or cannot tell>\n";
    t += "input: <name> | source: <source word> | trace: <cites>\n";
    t += "\n";
    t += "An input whose source is \"" + std::string(kSourceReplaces) + "\" has two more fields\n";
    t += "between source and trace:\n";
    t += "\n";
    t += "input: <name> | source: " + std::string(kSourceReplaces) +
         " | replaces: <function name> | stands in: <stand-in word> <cite> | trace: <cites>\n";
    t += "\n";
    t += "A check's left and right are code copied from the copy (comments do not count),\n";
    t += "or the word true or false. Cites in a \"made at\" field are joined by \"" +
         hydra::trim(kCiteSep) + "\" with a space each side.\n";
    t += "Cites in a trace are joined by \"" + hydra::trim(kTraceSep) + "\" with a space each side.\n";
    t += "\n";
    t += "A cite is one of:\n";
    t += "  code/<path>:<N>          one line\n";
    t += "  code/<path>:<A>-<B>      a range of at most " + std::to_string(kMaxRangeLines) + " lines\n";
    t += "  code/<path>              a file or folder under code/testdata or code/tests\n";
    t += "  library                  code outside the copy\n";
    t += "  cannot tell\n";
    t += "\n";
    t += "An input whose source is \"" + std::string(kSourceTestdata) + "\" cites the file or folder inside\n";
    t += "code/testdata it comes from (never code/testdata itself), with no line. An\n";
    t += "input whose source is \"" + std::string(kSourceNetwork) + "\" cites the recorded reply file, which is not\n";
    t += "source code, inside code/testdata or code/tests, with no line. In both, the\n";
    t += "code that the trace's line cites show must name that file or folder.\n";
    t += "\n";
    t += "Source words, one of:\n";
    for (const std::string& w : source_words()) t += "  " + w + "\n";
    t += "\n";
    t += "Stand-in words, one of:\n";
    for (const std::string& w : stand_in_words()) t += "  " + w + "\n";
    return t;
}

std::string cite_path_key(const std::string& path) {
    std::string p = hydra::replace_all(path, "\\", "/");
    const size_t first = p.find_first_not_of('/');
    if (first == std::string::npos) return "";
    p = p.substr(first, p.find_last_not_of('/') - first + 1);
    return hydra::to_lower_ascii(p);
}

bool Cite::covers(const std::string& p, long long line) const {
    return kind == Kind::Line && cite_path_key(path) == cite_path_key(p) && a <= line && line <= b;
}

std::optional<Cite> parse_cite(const std::string& text) {
    if (text == "library" || text == kCannotTell) {
        Cite c;
        c.kind = Cite::Kind::Word;
        c.text = text;
        return c;
    }
    if (text.rfind("code/", 0) != 0) return std::nullopt;
    const size_t colon = text.find(':');
    if (colon != std::string::npos) {
        // code/<path>:<A> or code/<path>:<A>-<B>, the path holding no ':' or '|'.
        const std::string path = text.substr(5, colon - 5);
        if (path.empty() || path.find('|') != std::string::npos) return std::nullopt;
        const std::string tail = text.substr(colon + 1);
        const size_t dash = tail.find('-');
        const std::string first = tail.substr(0, dash);
        const std::string last = dash == std::string::npos ? std::string() : tail.substr(dash + 1);
        if (!all_digits(first) || (dash != std::string::npos && !all_digits(last))) return std::nullopt;
        Cite c;
        c.kind = Cite::Kind::Line;
        c.text = text;
        c.path = "code/" + path;
        c.a = line_number(first);
        c.b = dash == std::string::npos ? c.a : line_number(last);
        return c;
    }
    if (hydra::trim(text) != text) return std::nullopt;
    Cite c;
    c.kind = Cite::Kind::Bare;
    c.text = text;
    std::string path = text;
    while (!path.empty() && path.back() == '/') path.pop_back();
    c.path = path;
    return c;
}

std::vector<Cite> cites_anywhere(const std::string& line) {
    // code/<path>:<A>[-<B>] anywhere, the path holding no blank and none of
    // : | ; , ( ) [ ].
    const auto path_char = [](char ch) {
        return !hydra::is_ascii_space(ch) && std::string(":|;,()[]").find(ch) == std::string::npos;
    };
    std::vector<Cite> out;
    size_t at = 0;
    while ((at = line.find("code/", at)) != std::string::npos) {
        size_t i = at + 5;
        while (i < line.size() && path_char(line[i])) ++i;
        size_t d = i + 1;
        while (d < line.size() && ascii_digit(line[d])) ++d;
        if (i == at + 5 || i >= line.size() || line[i] != ':' || d == i + 1) {
            ++at;
            continue;
        }
        Cite c;
        c.kind = Cite::Kind::Line;
        c.path = "code/" + line.substr(at + 5, i - at - 5);
        c.a = line_number(line.substr(i + 1, d - i - 1));
        c.b = c.a;
        size_t end = d;
        if (d < line.size() && line[d] == '-') {
            size_t e = d + 1;
            while (e < line.size() && ascii_digit(line[e])) ++e;
            if (e > d + 1) {
                c.b = line_number(line.substr(d + 1, e - d - 1));
                end = e;
            }
        }
        c.text = line.substr(at, end - at);
        out.push_back(c);
        at = end;
    }
    return out;
}

std::optional<std::string> copy_file(const std::string& copy, const std::string& cite_path) {
    const std::string rel = hydra::replace_all(cite_path, "\\", "/");
    const std::vector<std::string> parts = split_on(rel, "/");
    if (parts[0] != "code" || rel.find(':') != std::string::npos) return std::nullopt;
    for (const std::string& p : parts)
        if (p.empty() || p == "." || p == "..") return std::nullopt;
    std::string out = copy;
    for (const std::string& p : parts) out = hydra::join_folder(out, p);
    return out;
}

bool contains_code(const std::string& haystack, const std::string& needle) {
    // An empty side or name names no code.
    if (needle.empty()) return false;
    size_t start = 0;
    for (;;) {
        const size_t at = haystack.find(needle, start);
        if (at == std::string::npos) return false;
        const char before = at ? haystack[at - 1] : ' ';
        const size_t after_at = at + needle.size();
        const char after = after_at < haystack.size() ? haystack[after_at] : ' ';
        const bool start_ok = !ident(needle.front()) || !ident(before);
        const bool end_ok = !ident(needle.back()) || !ident(after);
        if (start_ok && end_ok) return true;
        start = at + 1;
    }
}

bool excusing_bare(const std::string& source, const Cite& cite) {
    if (cite.kind != Cite::Kind::Bare) return false;
    const std::vector<std::string> parts = split_on(cite.path, "/");
    if (parts.size() < 3) return false;
    if (source == kSourceTestdata) return parts[1] == "testdata";
    if (source == kSourceNetwork) {
        if (parts[1] != "testdata" && parts[1] != "tests") return false;
        for (const char* suffix : kCodeSuffixes)
            if (hydra::ends_with_ci(parts.back(), suffix)) return false;
        return true;
    }
    return false;
}

std::optional<std::string> field_value(const std::string& field, const std::string& key) {
    const std::string prefix = key + ": ";
    if (field.rfind(prefix, 0) == 0) return field.substr(prefix.size());
    return std::nullopt;
}

std::vector<FactsSection> read_facts_lenient(const std::string& path) {
    std::vector<FactsSection> sections;
    const std::vector<std::string> lines = universal_lines(hydra::read_file_text(path));
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        const int n = static_cast<int>(i + 1);
        if (line.rfind("## ", 0) == 0) {
            FactsSection s;
            s.name = hydra::trim(line.substr(3));
            s.line = n;
            sections.push_back(std::move(s));
            continue;
        }
        if (sections.empty()) continue;
        FactsSection& cur = sections.back();
        if (line.rfind("location: ", 0) == 0) {
            const std::vector<Cite> cites = cites_anywhere(line);
            cur.location = cites.empty() ? std::nullopt : std::optional<Cite>(cites[0]);
        } else if (line.rfind("input: ", 0) == 0) {
            const std::vector<std::string> fields = split_on(line.substr(7), kFieldSep);
            FactsInput in;
            in.line = n;
            in.name = fields[0];
            for (size_t f = 1; f < fields.size(); ++f) {
                if (!in.source)
                    if (auto v = field_value(fields[f], "source")) in.source = v;
                if (!in.replaces)
                    if (auto v = field_value(fields[f], "replaces")) in.replaces = v;
                if (!in.stands_in)
                    if (auto v = field_value(fields[f], "stands in")) in.stands_in = v;
            }
            in.trace = cites_anywhere(line);
            in.raw = line;
            cur.inputs.push_back(std::move(in));
        }
    }
    return sections;
}

// ---- The made-up-input list ----

namespace {

constexpr const char* kTraceKey = "trace: ";
constexpr const char* kMissHead = "miss: ";
constexpr const char* kNone = "-";
constexpr const char* kByFacts = "pass 1";
constexpr const char* kBySearch = "found by search, not by pass 1";
constexpr const char* kOpen = "open";

// The text after the input line's first "trace: ", or empty when it has none.
std::string trace_text(const FactsInput& in) {
    const size_t at = in.raw.find(kTraceKey);
    return at == std::string::npos ? std::string() : in.raw.substr(at + std::string(kTraceKey).size());
}

bool listed_source(const std::string& source) {
    const std::vector<std::string>& listed = made_up_sources();
    const std::vector<std::string>& known = source_words();
    return std::find(listed.begin(), listed.end(), source) != listed.end() ||
           std::find(known.begin(), known.end(), source) == known.end();
}

// The stand-in word `text` opens with, or `text` itself when it opens with
// none; "-" when there is no stand-in.
std::string stand_in_word(const std::optional<std::string>& text) {
    if (!text || text->empty()) return kNone;
    std::vector<std::string> words = stand_in_words();
    std::stable_sort(words.begin(), words.end(),
                     [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    for (const std::string& w : words)
        if (*text == w || text->rfind(w + " ", 0) == 0) return w;
    return *text;
}

std::string table_cell(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (c == '|') out += '\\';
        out += c;
    }
    return out;
}

using ListRow = std::array<std::string, 7>;  // every column but the status, which is always open

const std::array<const char*, 8> kListColumns = {"test",     "input", "source word", "replaced function",
                                                 "stand-in word", "cites", "found by", "status"};

}  // namespace

bool is_made_up(const FactsInput& in) {
    const std::string source = in.source.value_or("");
    if (listed_source(source)) return true;
    for (const std::string& part : split_on(trace_text(in), kTraceSep)) {
        const std::optional<Cite> c = parse_cite(hydra::trim(part));
        if (c && excusing_bare(source, *c)) return false;
    }
    return true;
}

MadeUpList made_up_list(const std::string& facts, const std::string& grader_output) {
    std::vector<ListRow> rows;
    for (const FactsSection& s : read_facts_lenient(facts)) {
        for (const FactsInput& in : s.inputs) {
            if (!is_made_up(in)) continue;
            std::string cites = trace_text(in);
            if (cites.empty()) {
                for (size_t i = 0; i < in.trace.size(); ++i) cites += (i ? "; " : "") + in.trace[i].text;
            }
            if (cites.empty()) cites = kNone;
            const std::string source = in.source && !in.source->empty() ? *in.source : "no source word";
            const std::string replaced = in.replaces && !in.replaces->empty() ? *in.replaces : kNone;
            rows.push_back({s.name, in.name, source, replaced, stand_in_word(in.stands_in), cites, kByFacts});
        }
    }
    for (const std::string& line : universal_lines(hydra::read_file_text(grader_output))) {
        if (line.rfind(kMissHead, 0) != 0) continue;
        const std::vector<std::string> parts = split_on(line.substr(std::string(kMissHead).size()), kFieldSep);
        if (parts.size() != 3) throw std::runtime_error("grader miss line needs three fields: " + line);
        rows.push_back({parts[0], "seam: " + parts[2], kNone, kNone, kNone, parts[1], kBySearch});
    }
    MadeUpList list;
    list.text = "|";
    for (const char* c : kListColumns) list.text += std::string(" ") + c + " |";
    list.text += "\n|";
    for (size_t i = 0; i < kListColumns.size(); ++i) list.text += "---|";
    list.text += "\n";
    for (const ListRow& r : rows) {
        list.text += "|";
        for (const std::string& c : r) list.text += " " + table_cell(c) + " |";
        list.text += std::string(" ") + kOpen + " |\n";
    }
    list.rows = static_cast<int>(rows.size());
    return list;
}

// ---- check_facts ----

namespace {

bool function_name(const std::string& s) {
    // One identifier, or identifiers joined by "::".
    const std::vector<std::string> parts = split_on(s, "::");
    for (const std::string& p : parts) {
        if (p.empty() || ascii_digit(p[0])) return false;
        for (char c : p)
            if (!(std::isalnum(static_cast<unsigned char>(c)) && static_cast<unsigned char>(c) < 0x80) && c != '_')
                return false;
    }
    return true;
}

class FactsChecker {
public:
    explicit FactsChecker(const std::string& copy) : files_(copy) {}

    FactsCheck result;

    void err(int n, std::string why) { result.errors.emplace_back(n, std::move(why)); }

    std::optional<Cite> cite(int n, const std::string& text, const std::string& what) {
        const std::optional<Cite> c = parse_cite(text);
        if (!c) {
            err(n, what + ": " + quoted(text) + " is not a cite");
            return std::nullopt;
        }
        if (c->kind == Cite::Kind::Word) {
            if (c->text == kCannotTell) ++result.cannot_tell;
            return c;
        }
        if (c->kind == Cite::Kind::Bare) {
            const std::vector<std::string> parts = split_on(c->path, "/");
            const std::optional<std::string> path = copy_file(files_.copy(), c->path);
            if (parts.size() < 2 || (parts[1] != "testdata" && parts[1] != "tests")) {
                err(n, what + ": a cite with no line must name a path under code/testdata or code/tests: " +
                           quoted(text));
                return std::nullopt;
            }
            if (!path || !hydra::file_exists_utf8(*path)) {
                err(n, what + ": " + quoted(text) + " is not in the copy");
                return std::nullopt;
            }
            return c;
        }
        if (std::optional<std::string> why = line_cite_problem(files_, *c, what + ": ")) {
            err(n, *why);
            return std::nullopt;
        }
        return c;
    }

    std::vector<Cite> cites(int n, const std::string& text, const std::string& sep, const std::string& what) {
        std::vector<Cite> out;
        for (const std::string& part : split_on(text, sep))
            if (std::optional<Cite> c = cite(n, part, what)) out.push_back(*c);
        return out;
    }

    void plain_field(int n, const std::string& text, const std::string& what) {
        if (text.empty()) err(n, what + " is empty");
        else if (text.find_first_of("()[]{}") != std::string::npos)
            err(n, what + " holds parentheses or brackets: " + quoted(text));
    }

    std::optional<std::string> keyed(int n, const std::string& field, const std::string& key) {
        std::optional<std::string> v = field_value(field, key);
        if (!v) err(n, "expected the field " + quoted(key) + ", found " + quoted(field));
        return v;
    }

    bool in_code(const std::string& cite_path, const std::string& want) {
        return contains_code(squash(files_.code_text(cite_path)), want);
    }

    void code_side(int n, const std::string& side, const std::string& what, const std::vector<std::string>& paths) {
        if (side.empty()) {
            err(n, "check's " + what + " side is empty");
            return;
        }
        if (side == "true" || side == "false") return;
        const std::string want = squash(side);
        for (const std::string& p : paths)
            if (in_code(p, want)) return;
        err(n, "check's " + what + " side is not code (outside comments) in the test's file or its cited files: " +
                   quoted(side));
    }

    void check_line(int n, const std::string& body, const FactsSection& section) {
        const std::vector<std::string> fields = split_on(body, kFieldSep);
        const std::array<std::string, 3> keys = {"left made at", "right made at", "same function"};
        if (fields.size() < 5) {
            std::vector<std::string> missing;
            for (const std::string& k : keys) {
                bool have = false;
                for (const std::string& f : fields)
                    if (f.rfind(k + ": ", 0) == 0) have = true;
                if (!have) missing.push_back(k);
            }
            std::string names;
            const std::vector<std::string> list = missing.empty() ? std::vector<std::string>(keys.begin(), keys.end())
                                                                  : missing;
            for (size_t i = 0; i < list.size(); ++i) names += (i ? ", " : "") + quoted(list[i]);
            err(n, "check is missing the field " + names);
            return;
        }
        if (fields.size() > 5) {
            err(n, "text after the last field: " + quoted(join_on(fields, kFieldSep, 5)));
            return;
        }
        std::vector<Cite> made;
        for (size_t i = 0; i < 2; ++i)
            if (std::optional<std::string> v = keyed(n, fields[2 + i], keys[i])) {
                const std::vector<Cite> got = cites(n, *v, kCiteSep, keys[i]);
                made.insert(made.end(), got.begin(), got.end());
            }
        std::vector<std::string> paths;
        for (const Cite& c : made)
            if (c.kind == Cite::Kind::Line) paths.push_back(c.path);
        if (section.location) paths.push_back(section.location->path);
        code_side(n, fields[0], "left", paths);
        code_side(n, fields[1], "right", paths);
        const std::optional<std::string> same = keyed(n, fields[4], "same function");
        if (!same || *same == "no") return;
        if (*same == kCannotTell) {
            ++result.cannot_tell;
            return;
        }
        if (same->rfind("yes ", 0) == 0) {
            const std::optional<Cite> c = cite(n, same->substr(4), "same function");
            if (c && (c->kind != Cite::Kind::Line || c->a != c->b))
                err(n, "same function: yes needs one line cite, found " + quoted(same->substr(4)));
            return;
        }
        err(n, "same function must be yes with a line cite, no, or cannot tell: " + quoted(*same));
    }

    void excuse(int n, const std::string& source, const std::vector<Cite>& trace) {
        std::string traced;
        bool first = true;
        for (const Cite& c : trace) {
            if (c.kind != Cite::Kind::Line) continue;
            if (!first) traced += ' ';
            traced += files_.range_text(c);
            first = false;
        }
        traced = hydra::to_lower_ascii(traced);
        for (const Cite& c : trace) {
            if (!excusing_bare(source, c)) continue;
            const std::optional<std::string> path = copy_file(files_.copy(), c.path);
            if (source == kSourceNetwork && (!path || !is_file(*path))) continue;
            const std::vector<std::string> parts = split_on(c.path, "/");
            if (traced.find(hydra::to_lower_ascii(parts.back())) != std::string::npos) return;
        }
        if (source == kSourceTestdata)
            err(n, "an input from a file under testdata must cite a file or folder inside code/testdata, "
                   "with no line, and the trace's code must name it");
        else
            err(n, "a real network reply must cite its recorded reply file (not source code) under "
                   "code/testdata or code/tests, with no line, and the trace's code must name it");
    }

    void stands_in(int n, const std::string& text) {
        std::vector<std::string> words = stand_in_words();
        std::stable_sort(words.begin(), words.end(),
                         [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
        for (const std::string& word : words) {
            if (text.rfind(word + " ", 0) == 0) {
                if (word == kCannotTell) ++result.cannot_tell;
                cite(n, text.substr(word.size() + 1), "stands in");
                return;
            }
        }
        err(n, "stands in must be a stand-in word from the list and a cite: " + quoted(text));
    }

    void input_line(int n, const std::string& body) {
        const std::vector<std::string> fields = split_on(body, kFieldSep);
        if (fields.size() < 3) {
            err(n, "input needs a name, a source and a trace");
            return;
        }
        plain_field(n, fields[0], "input name");
        if (char_count(fields[0]) > kMaxInputName)
            err(n, "input name is longer than " + std::to_string(kMaxInputName) + " characters: " + quoted(fields[0]));
        const std::optional<std::string> source = keyed(n, fields[1], "source");
        if (!source) return;
        const std::vector<std::string>& words = source_words();
        if (std::find(words.begin(), words.end(), *source) == words.end()) {
            err(n, "source word is not on the list: " + quoted(*source));
            return;
        }
        if (*source == kCannotTell) ++result.cannot_tell;
        const size_t want = *source == kSourceReplaces ? 5 : 3;
        if (fields.size() < want) {
            err(n, "input with source " + quoted(*source) + " needs " + std::to_string(want) + " fields, found " +
                       std::to_string(fields.size()));
            return;
        }
        if (fields.size() > want) {
            err(n, "text after the last field: " + quoted(join_on(fields, kFieldSep, want)));
            return;
        }
        if (*source == kSourceReplaces) {
            const std::optional<std::string> name = keyed(n, fields[2], "replaces");
            if (name && !function_name(*name)) err(n, "replaces must be one function name: " + quoted(*name));
            if (const std::optional<std::string> stand = keyed(n, fields[3], "stands in")) stands_in(n, *stand);
        }
        const std::optional<std::string> trace = keyed(n, fields.back(), "trace");
        if (!trace) return;
        const std::vector<Cite> got = cites(n, *trace, kTraceSep, "trace");
        if (*source == kSourceTestdata || *source == kSourceNetwork) excuse(n, *source, got);
    }

    void run(const std::string& facts) {
        const std::vector<std::string> lines = facts_lines(hydra::read_file_text(facts));
        std::optional<FactsSection> section;
        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string& line = lines[i];
            const int n = static_cast<int>(i + 1);
            if (blank(line)) {
                if (!line.empty()) err(n, "a blank line holds spaces");
                continue;
            }
            if (line.rfind("## ", 0) == 0) {
                if (section && !section->location) err(section->line, "test section has no location line");
                section = FactsSection{};
                section->name = line.substr(3);
                section->line = n;
                ++result.tests;
                if (blank(section->name)) err(n, "test name is empty");
                continue;
            }
            const KeyLine kl = split_key(line);
            if (kl.key != "location" && kl.key != "check" && kl.key != "input") {
                err(n, "not one of the four line kinds");
                continue;
            }
            if (!section) {
                err(n, kl.key + " line before any test section");
                continue;
            }
            if (kl.key == "location") {
                if (section->location) {
                    err(n, "second location line in one test section");
                    continue;
                }
                const std::optional<Cite> c = cite(n, kl.rest, "location");
                if (c && (c->kind != Cite::Kind::Line || c->a != c->b)) {
                    err(n, "location must be one line cite: " + quoted(kl.rest));
                    continue;
                }
                section->location = c;
                if (c) {
                    std::string name = hydra::trim(section->name);
                    while (!name.empty() && name.front() == '"') name.erase(0, 1);
                    while (!name.empty() && name.back() == '"') name.pop_back();
                    if (!in_code(c->path, name))
                        err(section->line, "test name is not code in " + c->path + ": " + precheck::quoted(section->name));
                }
            } else if (kl.key == "check") {
                ++result.checks;
                check_line(n, kl.rest, *section);
            } else {
                ++result.inputs;
                input_line(n, kl.rest);
            }
        }
        if (section && !section->location) err(section->line, "test section has no location line");
        std::stable_sort(result.errors.begin(), result.errors.end());
    }

private:
    CitedFiles files_;
};

}  // namespace

FactsCheck check_facts(const std::string& copy, const std::string& facts) {
    FactsChecker checker(copy);
    checker.run(facts);
    return checker.result;
}

std::string facts_report(const FactsCheck& check) {
    std::string out;
    for (const auto& [n, why] : check.errors) out += "line " + std::to_string(n) + ": " + why + "\n";
    const std::string summary = std::to_string(check.tests) + " tests, " + std::to_string(check.checks) +
                                " checks, " + std::to_string(check.inputs) + " inputs, " +
                                std::to_string(check.cannot_tell) + " cannot tell fields";
    if (!check.errors.empty())
        out += "rejected: " + std::to_string(check.errors.size()) + " problems; " + summary + "\n";
    else
        out += "ok: " + summary + "\n";
    return out;
}

// ---- The traces format ----

namespace {

const char* const kKindHeading = "## ";
const char* const kReturns = "returns";
const char* const kReadFrom = "read from";
const char* const kChanges = "changes before use";
const char* const kNotTraced = "not traced";
const char* const kNoneWord = "none";
const char* const kNothingWord = "nothing";
const char* const kCitesKey = "cites";

const std::array<std::string, 3>& case_keys() {
    static const std::array<std::string, 3> keys = {kReturns, kReadFrom, kChanges};
    return keys;
}

// A trace states facts. These words state what someone wanted or where a
// finding stands, which only the main session and the user decide. The first
// four are the claim words of docs/agents/audit-method.md, "The four exits";
// the rest are the recheck plan's states and the exit names.
const std::vector<std::string>& status_words() {
    static const std::vector<std::string> words = {
        "by design", "on purpose", "deliberately", "kept", "flagged", "contradicted",
        "says something else", "no record", "stand-in found", "not a problem", "covered by a ruling",
    };
    return words;
}

bool word_char(char c) {
    return (std::isalnum(static_cast<unsigned char>(c)) && static_cast<unsigned char>(c) < 0x80) || c == '_';
}

// Every status word in `line`, in any letter case, standing alone (no letter,
// digit or underscore touching either end), as written in the line. A match
// ends where the next search starts, and at one place the words are tried in
// their list's order.
std::vector<std::string> status_hits(const std::string& line) {
    const std::string lower = hydra::to_lower_ascii(line);
    std::vector<std::string> out;
    size_t i = 0;
    while (i < line.size()) {
        bool hit = false;
        if (i == 0 || !word_char(line[i - 1])) {
            for (const std::string& w : status_words()) {
                const size_t end = i + w.size();
                if (lower.compare(i, w.size(), w) == 0 && (end >= line.size() || !word_char(line[end]))) {
                    out.push_back(line.substr(i, w.size()));
                    i = end;
                    hit = true;
                    break;
                }
            }
        }
        if (!hit) ++i;
    }
    return out;
}

// Every piece of `text` shaped like a file and a line: a run of letters,
// digits, _ . / \ and -, ending in a dot, letters or digits, a ':' and a
// line or range, with no letter, digit, _ / . or - just before it. A cite
// written without its leading code/ is caught by this and refused.
std::vector<std::string> cite_like(const std::string& text) {
    const auto run_char = [](char c) { return word_char(c) || c == '.' || c == '/' || c == '\\' || c == '-'; };
    const auto before_bad = [](char c) { return word_char(c) || c == '/' || c == '.' || c == '-'; };
    const auto alnum = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) && static_cast<unsigned char>(c) < 0x80; };
    std::vector<std::string> out;
    size_t i = 0;
    while (i < text.size()) {
        if (!run_char(text[i]) || (i > 0 && before_bad(text[i - 1]))) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j < text.size() && run_char(text[j])) ++j;
        // The run must end in .<letters or digits> and be followed by :<digits>.
        const size_t dot = text.rfind('.', j - 1);
        bool ok = dot != std::string::npos && dot > i && dot + 1 < j && j < text.size() && text[j] == ':';
        if (ok)
            for (size_t k = dot + 1; k < j; ++k) ok = ok && alnum(text[k]);
        size_t d = j + 1;
        while (ok && d < text.size() && ascii_digit(text[d])) ++d;
        if (!ok || d == j + 1) {
            ++i;
            continue;
        }
        size_t end = d;
        if (d < text.size() && text[d] == '-') {
            size_t e = d + 1;
            while (e < text.size() && ascii_digit(text[e])) ++e;
            if (e > d + 1) end = e;
        }
        out.push_back(text.substr(i, end - i));
        i = end;
    }
    return out;
}

class TracesChecker {
public:
    explicit TracesChecker(const std::string& copy) : files_(copy) {}

    std::vector<std::string> errors;

    void err(const std::string& where, const std::string& why) { errors.push_back(where + ": " + why); }

    bool line_cite(const std::string& where, const std::string& text) {
        const std::optional<Cite> c = parse_cite(text);
        if (!c || c->kind != Cite::Kind::Line) {
            err(where, quoted(text) + " is not a line cite of the form code/<path>:<N> or code/<path>:<A>-<B>");
            return false;
        }
        if (std::optional<std::string> why = line_cite_problem(files_, *c, "the ")) {
            err(where, *why);
            return false;
        }
        return true;
    }

    void read_from(const std::string& where, const std::string& value) {
        if (value == kNoneWord || value == kCannotTell) return;
        const std::optional<Cite> c = parse_cite(value);
        if (!c || c->kind != Cite::Kind::Bare) {
            err(where, std::string(kReadFrom) + " must be a file or folder cite with no line, " + kNoneWord + " or " +
                           kCannotTell + ", not " + quoted(value));
            return;
        }
        const std::vector<std::string> parts = split_on(c->path, "/");
        if (parts.size() < 3 || (parts[1] != "testdata" && parts[1] != "tests")) {
            err(where, std::string(kReadFrom) + " " + quoted(value) +
                           " is not a file or folder inside code/testdata or code/tests");
            return;
        }
        const std::optional<std::string> path = copy_file(files_.copy(), c->path);
        if (!path || !hydra::file_exists_utf8(*path))
            err(where, std::string(kReadFrom) + " " + quoted(value) + " is not in the copy");
    }

    void stray_cites(const std::string& where, const std::string& text) {
        for (const std::string& c : cite_like(text)) line_cite(where, c);
    }

    void answer(const std::string& where, const std::string& key, const std::string& rest) {
        const std::string marker = std::string(kFieldSep) + kCitesKey + ": ";
        const size_t at = rest.rfind(marker);
        if (at == std::string::npos) {
            err(where, "a " + key + " line ends with \"" + kFieldSep + kCitesKey + ": <cites>\"");
            return;
        }
        const std::string value = hydra::trim(rest.substr(0, at));
        const std::string cites = rest.substr(at + marker.size());
        if (value.empty()) err(where, "a " + key + " line has no answer before its cites");
        const std::vector<std::string> parts = split_on(cites, kCiteSep);
        bool empty_part = blank(cites);
        for (const std::string& p : parts) empty_part = empty_part || blank(p);
        if (empty_part)
            err(where, "a " + key + " line needs at least one cite, joined by \"" + kCiteSep + "\"");
        for (const std::string& p : parts)
            if (!blank(p)) line_cite(where, hydra::trim(p));
        if (key == kReadFrom) read_from(where, value);
        else stray_cites(where, value);
    }

    // traced holds each kind traced so far, across files, with the file and
    // line that traced it, in the order they came.
    void trace_file(const std::string& path, std::vector<std::pair<std::string, std::pair<std::string, int>>>& traced) {
        const std::string name = base_name(path);
        std::optional<std::string> kind;
        int kind_line = 0;
        std::vector<std::string> body;
        const auto close = [&]() {
            if (!kind) return;
            const std::string where = name + ":" + std::to_string(kind_line);
            if (body.size() == 1 && body[0] == kNotTraced) return;
            if (body.empty()) {
                err(where, "the trace of " + precheck::quoted(*kind) + " has no case and no \"" + kNotTraced + "\" line");
                return;
            }
            if (std::find(body.begin(), body.end(), kNotTraced) != body.end()) {
                err(where, "the trace of " + precheck::quoted(*kind) + " holds \"" + kNotTraced + "\" beside other lines");
                return;
            }
            bool whole = body.size() % 3 == 0;
            for (size_t i = 0; whole && i < body.size(); ++i) whole = body[i] == case_keys()[i % 3];
            if (!whole)
                err(where, "the trace of " + precheck::quoted(*kind) + " is not whole cases of " + kReturns + ", " + kReadFrom +
                               ", " + kChanges + ", in that order");
        };
        const std::vector<std::string> lines = universal_lines(hydra::read_file_text(path));
        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string& line = lines[i];
            const int n = static_cast<int>(i + 1);
            const std::string where = name + ":" + std::to_string(n);
            if (blank(line)) continue;
            if (line.rfind(kKindHeading, 0) == 0) {
                // The heading is the kind's own text, copied from the kinds
                // file, so it is not read for status words.
                close();
                kind = hydra::trim(line.substr(3));
                kind_line = n;
                body.clear();
                const auto seen = std::find_if(traced.begin(), traced.end(),
                                               [&](const auto& t) { return t.first == *kind; });
                if (seen != traced.end())
                    err(where, precheck::quoted(*kind) + " is traced twice; the first is at " + seen->second.first + ":" +
                                   std::to_string(seen->second.second));
                else
                    traced.push_back({*kind, {name, n}});
                continue;
            }
            for (const std::string& w : status_hits(line)) err(where, "holds the status or claim word " + quoted(w));
            if (!kind) {
                err(where, "a line outside any kind's trace");
                continue;
            }
            const KeyLine kl = split_key(line);
            const bool known = kl.key == kReturns || kl.key == kReadFrom || kl.key == kChanges || kl.key == kNotTraced;
            if (!kl.found || !known) {
                err(where, "a line the trace format does not have");
                continue;
            }
            body.push_back(kl.key);
            if (kl.key == kNotTraced) {
                if (blank(kl.rest)) err(where, std::string("a \"") + kNotTraced + "\" line says what stopped the trace");
                stray_cites(where, kl.rest);
            } else {
                answer(where, kl.key, kl.rest);
            }
        }
        close();
    }

private:
    CitedFiles files_;
};

}  // namespace

std::string traces_format_text() {
    const std::string h = kKindHeading;
    const std::string c = kCitesKey;
    const std::string sep = kFieldSep;
    std::string t;
    t += "The trace file has these line kinds and no others. Blank lines are allowed.\n";
    t += "Nothing comes before the first heading.\n";
    t += "\n";
    t += h + "<kind, copied exactly from its heading in the kinds you were given>\n";
    t += std::string(kReturns) + ": <what the stand-in gives back when the code under test calls it> | " + c +
         ": <cites>\n";
    t += std::string(kReadFrom) + ": <a file or folder cite, " + kNoneWord + ", or " + kCannotTell + "> | " + c +
         ": <cites>\n";
    t += std::string(kChanges) + ": <what the test rewrites in it before the stand-in hands it over, or " +
         kNothingWord + "> | " + c + ": <cites>\n";
    t += "\n";
    t += "A traced kind holds one or more cases. A case is the three lines above, in that\n";
    t += "order. When the kind's stand-ins do not all give back the same thing, write one\n";
    t += "case per different thing.\n";
    t += "\n";
    t += "A kind you did not trace holds one line and nothing else:\n";
    t += "\n";
    t += std::string(kNotTraced) + ": <what stopped you>\n";
    t += "\n";
    t += "Cites in a \"" + c + "\" field are joined by \"" + hydra::trim(kCiteSep) + "\" with a space each side, and\n";
    t += "there is at least one. A cite is one of:\n";
    t += "  code/<path>:<N>          one line\n";
    t += "  code/<path>:<A>-<B>      a range of at most " + std::to_string(kMaxRangeLines) + " lines\n";
    t += "\n";
    t += "The \"" + std::string(kReadFrom) + "\" answer is a cite with no line, of a file or folder inside\n";
    t += "code/testdata or code/tests (never one of those two folders itself); or\n";
    t += std::string(kNoneWord) + ", when the cites show the value built in code; or " + kCannotTell + ".\n";
    t += "Any other text shaped like a file and a line, anywhere in the file, must\n";
    t += "also be a cite of the form above, of a line that exists.\n";
    t += "\n";
    t += "No line holds any of these words or phrases, in any letter case:\n";
    for (const std::string& w : status_words()) t += "  " + w + "\n";
    return t;
}

TracesCheck check_traces(const std::string& copy, const std::string& kinds_md,
                         const std::vector<std::string>& trace_files) {
    TracesChecker checker(copy);
    const std::string kinds_name = base_name(kinds_md);
    std::vector<std::string> kinds;
    std::set<std::string> seen;
    for (const std::string& line : universal_lines(hydra::read_file_text(kinds_md))) {
        if (line.rfind(kKindHeading, 0) != 0) continue;
        const std::string kind = hydra::trim(line.substr(3));
        if (seen.count(kind)) checker.err(kinds_name, "the kind " + quoted(kind) + " has two sections");
        seen.insert(kind);
        kinds.push_back(kind);
    }
    if (kinds.empty()) checker.err(kinds_name, "holds no kind heading");
    std::vector<std::pair<std::string, std::pair<std::string, int>>> traced;
    for (const std::string& p : trace_files) checker.trace_file(p, traced);
    for (const auto& [kind, at] : traced)
        if (!seen.count(kind))
            checker.err(at.first + ":" + std::to_string(at.second), quoted(kind) + " is not a kind in " + kinds_name);
    for (const std::string& kind : kinds) {
        const bool done = std::any_of(traced.begin(), traced.end(), [&](const auto& t) { return t.first == kind; });
        if (!done)
            checker.err(kinds_name, "the kind " + quoted(kind) + " has no trace and no \"" + kNotTraced + "\" line");
    }
    TracesCheck out;
    out.errors = std::move(checker.errors);
    out.kinds = static_cast<int>(kinds.size());
    out.traced = static_cast<int>(traced.size());
    return out;
}

std::string traces_report(const TracesCheck& check) {
    std::string out;
    for (const std::string& e : check.errors) out += e + "\n";
    if (!check.errors.empty())
        out += "FAIL: " + std::to_string(check.errors.size()) + " problems; " + std::to_string(check.kinds) +
               " kinds, " + std::to_string(check.traced) + " traced or marked not traced\n";
    else
        out += "OK: " + std::to_string(check.kinds) +
               " kinds, each traced or marked not traced once; every cite is in the copy\n";
    return out;
}

// ---- The comparison format ----

namespace {

const std::vector<std::string>& claim_kinds() {
    static const std::vector<std::string> v = {"comment", "name", "message", "record"};
    return v;
}
const std::vector<std::string>& rests_words() {
    static const std::vector<std::string> v = {"nothing", "a comment", "a name", "a claim word"};
    return v;
}
const char* const kBacked = "the facts back this";
const char* const kUnbacked = "no fact backs this";
const char* const kContradict = "the facts contradict this";
const std::vector<std::string>& result_words() {
    static const std::vector<std::string> v = {kBacked, kUnbacked, kContradict};
    return v;
}
const std::vector<std::string>& count_labels() {
    static const std::vector<std::string> v = {"records the facts contradict",
                                               "records resting on a comment, name or claim word",
                                               "total records in either count, each counted once"};
    return v;
}

bool listed(const std::vector<std::string>& list, const std::string& s) {
    return std::find(list.begin(), list.end(), s) != list.end();
}

std::string joined_list(const std::vector<std::string>& list, const std::string& sep) { return join_on(list, sep); }

// Verdict words pass 2 may never write of a comment or record, with their
// other forms. Quotes, and the from: path (it must name a real file on main),
// are exempt.
const std::regex& verdict_words() {
    static const std::regex re(
        R"(\b(tru(?:e|ly|th)|hold(?:s|ing)?|held|(?:in)?consisten\w*|(?:in)?correct\w*|)"
        R"((?:in)?accura\w*|match(?:es|ed|ing)?|(?:in)?valid\w*|confirm\w*|verif\w*|false|wrong|)"
        R"(agree\w*|accept\w*|as\s+designed|by\s+design|works\s+as)\b)",
        std::regex::ECMAScript | std::regex::icase);
    return re;
}

// The Unicode format characters (general category Cf, Unicode 16.0): zero
// width spaces and joiners, direction marks and the like, which show nothing
// and can split a word so a scan misses it.
bool format_char(char32_t c) {
    static const std::pair<char32_t, char32_t> kRanges[] = {
        {0xAD, 0xAD},       {0x600, 0x605},     {0x61C, 0x61C},     {0x6DD, 0x6DD},   {0x70F, 0x70F},
        {0x890, 0x891},     {0x8E2, 0x8E2},     {0x180E, 0x180E},   {0x200B, 0x200F}, {0x202A, 0x202E},
        {0x2060, 0x2064},   {0x2066, 0x206F},   {0xFEFF, 0xFEFF},   {0xFFF9, 0xFFFB}, {0x110BD, 0x110BD},
        {0x110CD, 0x110CD}, {0x13430, 0x1343F}, {0x1BCA0, 0x1BCA3}, {0x1D173, 0x1D17A}, {0xE0001, 0xE0001},
        {0xE0020, 0xE007F},
    };
    for (const auto& [lo, hi] : kRanges)
        if (c >= lo && c <= hi) return true;
    return false;
}

// Text with look-alike letters folded (Unicode compatibility composition,
// NFKC, by Windows' NormalizeString) and format characters dropped, for the
// verdict word scan.
std::string plain(const std::string& text) {
    if (text.empty()) return text;
    const std::wstring wide = hydra::utf8_to_wide(text);
    std::wstring folded = wide;
    int size = NormalizeString(NormalizationKC, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0);
    for (int tries = 0; size > 0 && tries < 4; ++tries) {
        std::wstring buf(static_cast<size_t>(size), L'\0');
        const int got = NormalizeString(NormalizationKC, wide.c_str(), static_cast<int>(wide.size()), buf.data(), size);
        if (got > 0) {
            buf.resize(static_cast<size_t>(got));
            folded = buf;
            break;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            throw std::runtime_error("NormalizeString could not fold a comparison line");
        size = -got;
    }
    std::wstring kept;
    for (size_t i = 0; i < folded.size(); ++i) {
        // A UTF-16 surrogate pair is one character past U+FFFF: the high
        // half gives its top ten bits and the low half its bottom ten, over
        // the first code point such a pair can name.
        constexpr char32_t kFirstPairCodePoint = 0x10000;
        char32_t c = folded[i];
        size_t width = 1;
        if (i + 1 < folded.size() && IS_SURROGATE_PAIR(folded[i], folded[i + 1])) {
            c = kFirstPairCodePoint + ((static_cast<char32_t>(folded[i]) - HIGH_SURROGATE_START) << 10) +
                (static_cast<char32_t>(folded[i + 1]) - LOW_SURROGATE_START);
            width = 2;
        }
        if (!format_char(c)) kept.append(folded, i, width);
        i += width - 1;
    }
    return hydra::wide_to_utf8(kept);
}

// The quote and the rest of a field list that opens with a double-quoted
// quote. The quote ends at the first `" | `, so a quote may hold double
// quotes of its own. The rest starts with " | ".
std::optional<std::pair<std::string, std::string>> split_quote(const std::string& body) {
    if (body.empty() || body[0] != '"') return std::nullopt;
    const size_t end = body.find(std::string("\"") + kFieldSep, 1);
    if (end == std::string::npos) return std::nullopt;
    return std::make_pair(body.substr(1, end - 1), body.substr(end + 1));
}

// The values of `| name: value` pieces in the order `names` gives, or the
// reason they are not that.
struct Fields {
    std::vector<std::string> values;
    std::optional<std::string> problem;
};

Fields parse_fields(const std::string& rest, const std::vector<std::string>& names) {
    std::vector<std::string> pieces = split_on(rest, kFieldSep);
    if (!pieces.empty() && pieces[0].empty()) pieces.erase(pieces.begin());
    std::vector<std::pair<std::string, std::optional<std::string>>> got;
    for (const std::string& piece : pieces) {
        const KeyLine kl = split_key(piece);
        got.emplace_back(kl.key, kl.found ? std::optional<std::string>(hydra::trim(kl.rest)) : std::nullopt);
    }
    Fields out;
    for (size_t i = 0; i < names.size(); ++i) {
        if (i >= got.size()) {
            out.problem = "missing field '" + names[i] + "'";
            return out;
        }
        if (got[i].first != names[i]) {
            out.problem = "missing field '" + names[i] + "' (found '" + got[i].first + "' in its place)";
            return out;
        }
        if (!got[i].second || got[i].second->empty()) {
            out.problem = "field '" + names[i] + "' is empty";
            return out;
        }
    }
    if (got.size() > names.size()) {
        out.problem = "text after the last field: '" + join_on(pieces, kFieldSep, names.size()) + "'";
        return out;
    }
    for (const auto& g : got) out.values.push_back(*g.second);
    return out;
}

// A number with its leading zeros dropped ("0" for all zeros), so two whole
// numbers of any length compare as text.
std::string number_text(const std::string& digits) {
    const size_t first = digits.find_first_not_of('0');
    return first == std::string::npos ? "0" : digits.substr(first);
}

// Main's checkout, read one file at a time, each file once.
class MainLines {
public:
    explicit MainLines(std::string root) : root_(std::move(root)) {}

    // The text of line n of `rel` under main's root, or the reason there is none.
    std::pair<std::optional<std::string>, std::string> line(const std::string& rel, long long n) {
        const std::string norm = hydra::replace_all(rel, "\\", "/");
        const bool drive = norm.size() >= 2 && std::isalpha(static_cast<unsigned char>(norm[0])) &&
                           static_cast<unsigned char>(norm[0]) < 0x80 && norm[1] == ':';
        if (drive || (!norm.empty() && norm[0] == '/'))
            return {std::nullopt, "cited path '" + rel + "' is not relative to main's root"};
        // The path's parts with "." and empty parts dropped and each ".."
        // taking back the part before it. A ".." with nothing left to take
        // back leaves main's root. The path is read as names only: a link
        // inside main that leads out of it is not followed.
        std::vector<std::string> kept;
        for (const std::string& part : split_on(norm, "/")) {
            if (part.empty() || part == ".") continue;
            if (part != "..") {
                kept.push_back(part);
            } else if (kept.empty()) {
                return {std::nullopt, "cited path '" + rel + "' leaves main's root"};
            } else {
                kept.pop_back();
            }
        }
        std::string key = root_;
        for (const std::string& part : kept) key = hydra::join_folder(key, part);
        auto it = files_.find(key);
        if (it == files_.end()) {
            std::optional<std::vector<std::string>> lines;
            if (is_file(key)) lines = editor_lines(hydra::read_file_text(key));
            it = files_.emplace(key, std::move(lines)).first;
        }
        if (!it->second) return {std::nullopt, "cited file '" + rel + "' is not on main"};
        const std::vector<std::string>& lines = *it->second;
        if (n < 1 || n > static_cast<long long>(lines.size()))
            return {std::nullopt, "cited line " + rel + ":" + std::to_string(n) + " is past the end of the file (" +
                                      std::to_string(lines.size()) + " lines)"};
        return {lines[static_cast<size_t>(n - 1)], ""};
    }

private:
    std::string root_;
    std::map<std::string, std::optional<std::vector<std::string>>> files_;
};

// The facts line numbers a claim's facts: field names, [] for "none", or the
// reason it does not. Every line must be in the facts section of the claim's
// own test, `span` (first and last line under its heading).
struct FactsField {
    std::vector<long long> lines;
    std::optional<std::string> problem;
};

FactsField parse_facts_field(const std::string& value, const std::vector<std::string>& facts,
                             const std::optional<std::pair<int, int>>& span, const std::string& test) {
    FactsField out;
    if (value == "none") return out;
    for (const std::string& part : split_on(value, ", ")) {
        const size_t dash = part.find('-');
        const std::string first = part.substr(0, dash);
        const std::string last = dash == std::string::npos ? first : part.substr(dash + 1);
        if (!all_digits(first) || !all_digits(last)) {
            out.problem = "facts field '" + value + "' is not line numbers joined by ', '";
            return out;
        }
        const long long a = line_number(first);
        const long long b = line_number(last);
        if (b < a) {
            out.problem = "facts range " + part + " runs backwards";
            return out;
        }
        for (long long n = a; n <= b; ++n) {
            if (n < 1 || n > static_cast<long long>(facts.size())) {
                out.problem = "facts line " + std::to_string(n) + " is not in the facts file (it has " +
                              std::to_string(facts.size()) + " lines)";
                return out;
            }
            if (blank(facts[static_cast<size_t>(n - 1)])) {
                out.problem = "facts line " + std::to_string(n) + " is blank";
                return out;
            }
            if (!span || n < span->first || n > span->second) {
                out.problem = "facts line " + std::to_string(n) + " is not in the facts section of '" + test + "'";
                return out;
            }
            out.lines.push_back(n);
        }
    }
    return out;
}

}  // namespace

std::string compare_format_text() {
    std::string t;
    t += "Every line of the file is blank or one of these five kinds:\n";
    t += "\n";
    t += "    ## <test name>\n";
    t += "    claim: \"<exact quote>\" | from: <kind> <path>:<line> | rests on: <rest> | facts: <lines> | result: "
         "<phrase>\n";
    t += "    claims: none\n";
    t += "    open: \"<exact quote of a claim row in the same section>\" | settled by: <the search or run>\n";
    t += "    count: " + count_labels()[0] + ": <N> | " + count_labels()[1] + ": <M> | " + count_labels()[2] +
         ": <T>\n";
    t += "\n";
    t += "<kind> is one of: " + joined_list(claim_kinds(), ", ") + ".\n";
    t += "<rest> is one of: " + joined_list(rests_words(), "; ") + ".\n";
    t += "<phrase> is one of: " + joined_list(result_words(), "; ") + ".\n";
    t += "<path> is relative to main's root, forward or back slashes. <lines> is none, or line\n";
    t += "numbers of the facts file, single (12) or ranges (12-14), joined by \", \". The count\n";
    t += "line comes once, last. Its total counts a record row once even when the row is in\n";
    t += "both counts. A facts: line number must lie in the facts section of the claim's own\n";
    t += "test. A quote must be a whole phrase of at least " + std::to_string(kMinQuote) + " characters.\n";
    t += "No line outside a quote and the from: field holds a word that judges a comment or record.\n";
    return t;
}

std::vector<std::pair<int, std::string>> check_compare(const std::string& compare, const std::string& facts,
                                                       const std::string& main_root) {
    std::vector<std::pair<int, std::string>> out;
    const std::vector<std::string> lines = editor_lines(hydra::read_file_text(compare));
    const std::vector<std::string> facts_text = editor_lines(hydra::read_file_text(facts));

    // The facts file's tests in order, and the lines under each heading.
    std::vector<std::string> wanted;
    std::map<std::string, std::pair<int, int>> spans;
    {
        std::optional<std::string> name;
        for (size_t i = 0; i < facts_text.size(); ++i) {
            const int n = static_cast<int>(i + 1);
            const std::string& ln = facts_text[i];
            if (ln.rfind("## ", 0) == 0) {
                name = hydra::trim(ln.substr(3));
                wanted.push_back(*name);
                spans.emplace(*name, std::make_pair(n + 1, n));
            } else if (name && spans[*name].second == n - 1) {
                spans[*name].second = n;
            }
        }
    }
    MainLines src(main_root);

    std::vector<std::pair<std::string, int>> sections;  // test name, line of its heading, in order
    std::optional<std::string> section;
    std::map<std::string, std::set<std::string>> claims;
    std::vector<std::pair<std::string, int>> has_none;  // test name, line of its "claims: none", in order
    std::map<std::string, int> rows;
    std::vector<std::tuple<int, std::string, std::string>> opens;
    int tally_contra = 0;
    int tally_rest = 0;
    int tally_either = 0;
    std::optional<int> count_at;
    std::optional<std::array<std::string, 3>> count_vals;
    int last_content = 0;

    const auto section_line = [&](const std::string& name) -> std::optional<int> {
        for (const auto& [s, n] : sections)
            if (s == name) return n;
        return std::nullopt;
    };

    for (size_t i = 0; i < lines.size(); ++i) {
        const int n = static_cast<int>(i + 1);
        const std::string& ln = lines[i];
        if (blank(ln)) continue;
        last_content = n;
        if (count_at) out.emplace_back(n, "line after the count line; the count line comes last");

        // Verdict words: checked on the line with its quote taken out.
        std::string outside = ln;
        for (const std::string prefix : {"claim: ", "open: "}) {
            if (ln.rfind(prefix, 0) != 0) continue;
            if (const auto q = split_quote(ln.substr(prefix.size()))) {
                std::vector<std::string> pieces;
                for (const std::string& p : split_on(q->second, kFieldSep))
                    if (p.rfind("from: ", 0) != 0) pieces.push_back(p);
                outside = prefix + join_on(pieces, kFieldSep);
            }
        }
        if (ln.rfind("## ", 0) == 0 && listed(wanted, hydra::trim(ln.substr(3)))) outside.clear();
        std::smatch m;
        const std::string folded = plain(outside);
        if (std::regex_search(folded, m, verdict_words()))
            out.emplace_back(n, "the word '" + m[1].str() + "' outside a quote; pass 2 never judges a comment or record");

        if (ln.rfind("## ", 0) == 0) {
            const std::string name = hydra::trim(ln.substr(3));
            if (name.empty()) {
                out.emplace_back(n, "a '## ' line with no test name");
                section.reset();
                continue;
            }
            if (const std::optional<int> first = section_line(name))
                out.emplace_back(n, "test '" + name + "' has a second section (first at line " +
                                        std::to_string(*first) + ")");
            else if (!listed(wanted, name))
                out.emplace_back(n, "test '" + name + "' is not in the facts file");
            if (!section_line(name)) sections.emplace_back(name, n);
            section = name;
            claims[name];
            rows[name];
            continue;
        }

        if (ln.rfind("count: ", 0) == 0) {
            count_at = n;
            count_vals.reset();
            const Fields got = parse_fields(std::string(kFieldSep) + ln.substr(7), count_labels());
            if (got.problem) {
                out.emplace_back(n, "count line: " + *got.problem);
                continue;
            }
            std::array<std::string, 3> vals;
            bool whole = true;
            for (size_t k = 0; k < 3; ++k) {
                if (!all_digits(got.values[k])) {
                    out.emplace_back(n, "count '" + count_labels()[k] + "' is not a whole number: '" + got.values[k] +
                                            "'");
                    whole = false;
                    break;
                }
                vals[k] = number_text(got.values[k]);
            }
            if (whole) count_vals = vals;
            continue;
        }

        if (!section) {
            out.emplace_back(n, "line outside any '## <test name>' section: '" + first_chars(ln, 80) + "'");
            continue;
        }

        if (ln == "claims: none") {
            const auto had = std::find_if(has_none.begin(), has_none.end(),
                                          [&](const auto& h) { return h.first == *section; });
            if (had != has_none.end()) {
                out.emplace_back(n, "a second 'claims: none' in '" + *section + "'");
                had->second = n;
            } else {
                has_none.emplace_back(*section, n);
            }
            ++rows[*section];
            continue;
        }

        if (ln.rfind("claim: ", 0) == 0) {
            ++rows[*section];
            const auto q = split_quote(ln.substr(7));
            if (!q) {
                out.emplace_back(n, "claim row does not open with a double-quoted quote then ' | '");
                continue;
            }
            const std::string& quote = q->first;
            if (char_count(quote) < kMinQuote || quote != hydra::trim(quote)) {
                out.emplace_back(n, "claim row's quote is under " + std::to_string(kMinQuote) +
                                        " characters or has spaces at its ends; quote a whole phrase");
                continue;
            }
            const Fields got = parse_fields(q->second, {"from", "rests on", "facts", "result"});
            if (got.problem) {
                out.emplace_back(n, *got.problem);
                continue;
            }
            const std::string& frm = got.values[0];
            const std::string& rest_on = got.values[1];
            const std::string& facts_field = got.values[2];
            const std::string& result = got.values[3];
            claims[*section].insert(quote);

            // from: <kind> <path>:<line>, the kind running to the first space
            // and the line being the digits after the last ':'.
            std::optional<std::string> from_kind;
            const size_t space = frm.find(' ');
            const size_t colon = frm.rfind(':');
            const bool kind_ok = space != std::string::npos && space > 0 &&
                                 std::none_of(frm.begin(), frm.begin() + static_cast<std::ptrdiff_t>(space),
                                              [](char c) { return hydra::is_ascii_space(c); });
            if (kind_ok && colon != std::string::npos && colon > space + 1 && all_digits(frm.substr(colon + 1)) &&
                frm.substr(space + 1, colon - space - 1).find('\n') == std::string::npos)
                from_kind = frm.substr(0, space);
            if (!from_kind || !listed(claim_kinds(), *from_kind)) {
                out.emplace_back(n, "from field '" + frm + "' is not '<" + joined_list(claim_kinds(), ", ") +
                                        "> <path>:<line>'");
            } else {
                const std::string path = frm.substr(space + 1, colon - space - 1);
                const std::string num = frm.substr(colon + 1);
                const auto [text, why] = src.line(path, line_number(num));
                if (!text) out.emplace_back(n, why);
                else if (text->find(quote) == std::string::npos)
                    out.emplace_back(n, "quote not found at " + path + ":" + num + " on main");
            }

            if (!listed(rests_words(), rest_on))
                out.emplace_back(n, "rests on '" + rest_on + "' is not one of: " + joined_list(rests_words(), "; "));

            const auto span_it = spans.find(*section);
            const FactsField nums =
                parse_facts_field(facts_field, facts_text,
                                  span_it == spans.end() ? std::nullopt : std::optional<std::pair<int, int>>(span_it->second),
                                  *section);
            if (nums.problem) out.emplace_back(n, *nums.problem);

            if (!listed(result_words(), result)) {
                std::optional<std::string> lead;
                for (const std::string& r : result_words())
                    if (!lead && result.rfind(r, 0) == 0) lead = r;
                if (lead)
                    out.emplace_back(n, "text after the result: '" + result.substr(lead->size()) + "'");
                else
                    out.emplace_back(n, "result '" + result + "' is not one of: " + joined_list(result_words(), "; "));
            } else if (!nums.problem) {
                if ((result == kBacked || result == kContradict) && nums.lines.empty())
                    out.emplace_back(n, "result '" + result + "' with facts: none; it needs a facts line");
                if (result == kUnbacked && !nums.lines.empty())
                    out.emplace_back(n, "result '" + result + "' names facts lines; use none or another result");
            }

            if (from_kind && *from_kind == "record") {
                if (result == kContradict) ++tally_contra;
                const bool rests = rest_on == "a comment" || rest_on == "a name" || rest_on == "a claim word";
                if (rests) ++tally_rest;
                if (rests || result == kContradict) ++tally_either;
            }
            continue;
        }

        if (ln.rfind("open: ", 0) == 0) {
            const auto q = split_quote(ln.substr(6));
            if (!q) {
                out.emplace_back(n, "open row does not open with a double-quoted quote then ' | '");
                continue;
            }
            const Fields got = parse_fields(q->second, {"settled by"});
            if (got.problem) {
                out.emplace_back(n, "open row: " + *got.problem);
                continue;
            }
            opens.emplace_back(n, *section, q->first);
            continue;
        }

        out.emplace_back(n, "not one of the five line kinds: '" + first_chars(ln, 80) + "'");
    }

    for (const auto& [name, n] : has_none)
        if (!claims[name].empty())
            out.emplace_back(n, "'claims: none' in '" + name + "', which also has claim rows");
    for (const auto& [n, name, quote] : opens)
        if (!claims[name].count(quote))
            out.emplace_back(n, "open row's quote is not the quote of a claim row in '" + name + "'");
    for (const auto& [name, n] : sections)
        if (rows[name] == 0) out.emplace_back(n, "test '" + name + "' has no claim row and no 'claims: none'");
    for (const std::string& name : wanted)
        if (!section_line(name)) out.emplace_back(0, "test '" + name + "' in the facts file has no section");

    if (!count_at) {
        out.emplace_back(last_content, "no count line");
    } else if (count_vals) {
        const std::array<std::string, 3>& v = *count_vals;
        if (v[0] != std::to_string(tally_contra))
            out.emplace_back(*count_at, "count of records the facts contradict is " + v[0] + "; the rows give " +
                                            std::to_string(tally_contra));
        if (v[1] != std::to_string(tally_rest))
            out.emplace_back(*count_at, "count of records resting on a comment, name or claim word is " + v[1] +
                                            "; the rows give " + std::to_string(tally_rest));
        if (v[2] != std::to_string(tally_either))
            out.emplace_back(*count_at, "total is " + v[2] + "; the rows give " + std::to_string(tally_either) +
                                            " records in either count");
    }

    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return out;
}

std::string compare_report(const std::string& compare, const std::vector<std::pair<int, std::string>>& rejections) {
    std::string out;
    for (const auto& [n, why] : rejections) out += compare + ":" + std::to_string(n) + ": " + why + "\n";
    if (!rejections.empty()) out += std::to_string(rejections.size()) + " rejections\n";
    else out += "ok\n";
    return out;
}

}  // namespace precheck
