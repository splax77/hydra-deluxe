#include "pointers/doc_names.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>  // GetStringTypeW

#include <algorithm>
#include <regex>
#include <string_view>

#include "core/winstr.h"

namespace docnames {

const char* const kKnownExtensions[] = {
    ".md",   ".py",  ".ps1",  ".psm1", ".sh",  ".bat",  ".cmd", ".cpp", ".cc", ".c",
    ".h",    ".hpp", ".inl",  ".json", ".jsonl", ".txt", ".yml", ".yaml", ".toml", ".cmake",
    ".iss",  ".js",  ".ts",   ".html", ".css", ".xml",  ".csv", ".svg", ".png",
};
const size_t kKnownExtensionCount = sizeof(kKnownExtensions) / sizeof(kKnownExtensions[0]);

const char* const kBranchPrefixes[] = {"claude/", "hx-"};
const size_t kBranchPrefixCount = sizeof(kBranchPrefixes) / sizeof(kBranchPrefixes[0]);

namespace {

// Characters that mark a placeholder or a pattern, never a real name.
constexpr std::string_view kPlaceholder = "<>*?{}$%|";
// Punctuation that ends a sentence and is not part of an absolute path.
constexpr std::wstring_view kTrail = L".,;:)]}'\"";
// Characters that end an absolute path written on a line.
constexpr std::wstring_view kPathStop = L"`'\"()<>|*?,;";

// How long a commit hash is written: from git's default short hash, 7 hex
// digits, up to a full SHA-1 hash, 40.
constexpr size_t kShortestHash = 7;
constexpr size_t kLongestHash = 40;

const std::regex& commit_re() {
    static const std::regex re("^[0-9a-fA-F]{" + std::to_string(kShortestHash) + "," +
                               std::to_string(kLongestHash) + "}$");
    return re;
}
const std::regex& call_re() {
    static const std::regex re(R"(^(?:[A-Za-z_][A-Za-z0-9_]*::)*([A-Za-z_][A-Za-z0-9_]*)\(.*\)$)");
    return re;
}
const std::regex& qualified_re() {
    static const std::regex re(R"(^(?:[A-Za-z_][A-Za-z0-9_]*::)+([A-Za-z_][A-Za-z0-9_]*)$)");
    return re;
}
const std::regex& line_ref_re() {
    static const std::regex re(R"((?::[0-9]+(?:-[0-9]+)?|#L[0-9]+(?:-L?[0-9]+)?)$)");
    return re;
}

// The Unicode character type of one UTF-16 unit, from the Windows table. A
// surrogate half has no type of its own, so it reads as none.
WORD char_type(wchar_t c) {
    WORD type = 0;
    if (IS_HIGH_SURROGATE(c) || IS_LOW_SURROGATE(c)) return 0;
    if (!GetStringTypeW(CT_CTYPE1, &c, 1, &type)) return 0;
    return type;
}

bool ascii_alpha(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); }
bool ascii_digit(wchar_t c) { return c >= L'0' && c <= L'9'; }
bool ascii_alnum(wchar_t c) { return ascii_alpha(c) || ascii_digit(c); }
bool lower_hex(wchar_t c) { return ascii_digit(c) || (c >= L'a' && c <= L'f'); }

// A letter, a digit or an underscore, in any script.
bool is_word(wchar_t c) {
    if (c < 0x80) return ascii_alnum(c) || c == L'_';
    return (char_type(c) & (C1_ALPHA | C1_DIGIT)) != 0;
}

bool is_alpha(wchar_t c) {
    if (c < 0x80) return ascii_alpha(c);
    return (char_type(c) & C1_ALPHA) != 0;
}

// White space in any script, as the Windows table says.
bool is_space(wchar_t c) { return (char_type(c) & C1_SPACE) != 0; }

bool is_separator_w(wchar_t c) { return c == L'/' || c == L'\\'; }

std::wstring_view strip_spaces(std::wstring_view s) {
    while (!s.empty() && is_space(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_space(s.back())) s.remove_suffix(1);
    return s;
}

// Page text, not a path, crosses between UTF-8 and UTF-16 here, so these call
// the UTF-8 owner directly and never win32_path.
std::string narrow(std::wstring_view w) { return hydra::wide_to_utf8(std::wstring(w)); }
std::wstring wide(const std::string& s) { return hydra::utf8_to_wide(s); }

// The words that end the text before a hex word that is an id, not a commit:
// "session" or "agent", an optional "id", an optional colon and an optional
// opening backtick ("session e3dd3907", "Agent: a57e624e").
const std::wregex& id_words_re() {
    static const std::wregex re(LR"((session|agent)(?:\s+id)?\s*:?\s*`?$)",
                                std::regex::ECMAScript | std::regex::icase);
    return re;
}

// Whether the text just before a hex word makes it an id. The id word must
// start a word of its own.
bool is_id(std::wstring_view before) {
    std::match_results<std::wstring_view::const_iterator> m;
    if (!std::regex_search(before.begin(), before.end(), m, id_words_re())) return false;
    const size_t start = static_cast<size_t>(m.position(1));
    return start == 0 || !is_word(before[start - 1]);
}

// A backticked span: a run of backticks, at least one character, then a run
// of the same number of backticks. The opening run may give up backticks to
// the content, and the content stops at the first closing run that fits.
struct Span {
    size_t start = 0;   // the opening backtick
    size_t end = 0;     // one past the closing run
    size_t inner = 0;   // the content's start
    size_t inner_end = 0;
};

bool span_at(std::wstring_view line, size_t i, Span& out) {
    if (line[i] != L'`') return false;
    size_t run = 0;
    while (i + run < line.size() && line[i + run] == L'`') ++run;
    for (size_t k = run; k >= 1; --k) {
        const size_t inner = i + k;
        for (size_t j = inner + 1; j + k <= line.size(); ++j) {
            size_t n = 0;
            while (n < k && line[j + n] == L'`') ++n;
            if (n == k) {
                out = {i, j + k, inner, j};
                return true;
            }
        }
    }
    return false;
}

std::vector<Span> spans(std::wstring_view line) {
    std::vector<Span> out;
    for (size_t i = 0; i < line.size();) {
        Span s;
        if (span_at(line, i, s)) {
            out.push_back(s);
            i = s.end;
        } else {
            ++i;
        }
    }
    return out;
}

// The end of a bare path that starts at `p`, or 0 when none starts there. A
// bare path is an optional drive, a name, a separator, then folders and names
// up to the last "." that a letter follows, and the letters and digits of the
// extension after it. It is never taken from the middle of a word or a URL.
size_t bare_path_end(std::wstring_view s, size_t p) {
    if (p > 0) {
        const wchar_t before = s[p - 1];
        if (is_word(before) || before == L'`' || before == L':' || is_separator_w(before)) return 0;
    }
    size_t a = p;
    if (a + 1 < s.size() && ascii_alpha(s[a]) && s[a + 1] == L':') a += 2;
    auto in_name = [](wchar_t c) { return is_word(c) || c == L'.' || c == L'~' || c == L'-'; };
    while (a < s.size() && in_name(s[a])) ++a;
    if (a >= s.size() || !is_separator_w(s[a])) return 0;
    const size_t run_start = a + 1;
    size_t run_end = run_start;
    auto in_run = [](wchar_t c) { return is_word(c) || c == L'.' || c == L'-' || is_separator_w(c); };
    while (run_end < s.size() && in_run(s[run_end])) ++run_end;
    for (size_t dot = run_end; dot-- > run_start;) {
        if (s[dot] != L'.' || dot + 1 >= run_end || !ascii_alpha(s[dot + 1])) continue;
        size_t end = dot + 2;
        while (end < s.size() && ascii_alnum(s[end])) ++end;
        return end;
    }
    return 0;
}

// The extension of the last part of a path, with its dot, or empty. Leading
// dots are part of the name, so ".bashrc" has none.
std::string extension(const std::string& p) {
    const size_t sep = p.find_last_of("/\\");
    const size_t dot = p.rfind('.');
    if (dot == std::string::npos || (sep != std::string::npos && dot < sep)) return {};
    const size_t name = sep == std::string::npos ? 0 : sep + 1;
    for (size_t i = name; i < dot; ++i)
        if (p[i] != '.') return p.substr(dot);
    return {};
}

std::string ascii_lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// Whether the parts of a path are a list of alternatives rather than folders:
// a file name before the last part (a path cannot run on past a file), or
// only bare extensions.
bool is_alternatives(const std::vector<std::string>& all) {
    std::vector<std::string> parts;
    for (const std::string& s : all)
        if (!s.empty()) parts.push_back(s);
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        const std::string ext = extension(parts[i]);
        if (ext.size() < 2) continue;
        const std::wstring after_dot = wide(ext.substr(1));
        if (!after_dot.empty() && is_alpha(after_dot[0])) return true;
    }
    if (parts.size() < 2) return false;
    for (const std::string& s : parts)
        if (s[0] != '.' || s.find('.', 1) != std::string::npos) return false;
    return true;
}

// Byte offset in UTF-8 of the UTF-16 offset `col` on `line`.
size_t byte_column(std::wstring_view line, size_t col) { return narrow(line.substr(0, col)).size(); }

}  // namespace

bool has_separator(const std::string& name) { return name.find_first_of("/\\") != std::string::npos; }

bool is_absolute(const std::string& name) {
    if (!name.empty() && name[0] == '~') return true;
    return name.size() >= 3 && ascii_alpha(static_cast<unsigned char>(name[0])) && name[1] == ':' &&
           (name[2] == '/' || name[2] == '\\');
}

bool is_commit(const std::string& name) { return std::regex_match(name, commit_re()); }

bool is_branch_shape(const std::string& name) {
    bool prefixed = false;
    for (size_t i = 0; i < kBranchPrefixCount; ++i)
        if (name.rfind(kBranchPrefixes[i], 0) == 0) prefixed = true;
    return prefixed && name.find(' ') == std::string::npos &&
           name.find_first_of(kPlaceholder.data(), 0, kPlaceholder.size()) == std::string::npos;
}

bool is_function(const std::string& name) {
    return std::regex_match(name, call_re()) || std::regex_match(name, qualified_re());
}

std::string function_name(const std::string& name) {
    std::smatch m;
    if (std::regex_match(name, m, call_re()) || std::regex_match(name, m, qualified_re())) return m[1].str();
    return {};
}

std::string strip_line_ref(const std::string& name) {
    std::smatch m;
    if (!std::regex_search(name, m, line_ref_re())) return name;
    return name.substr(0, static_cast<size_t>(m.position(0)));
}

bool is_path(const std::string& name) {
    const std::string p = strip_line_ref(name);
    if (p.empty() || p.find_first_of(kPlaceholder.data(), 0, kPlaceholder.size()) != std::string::npos ||
        p.find("://") != std::string::npos)
        return false;
    // A space outside an absolute path makes a command or a sentence.
    if (p.find(' ') != std::string::npos && !is_absolute(p)) return false;
    if (has_separator(p)) return true;
    const std::string ext = ascii_lower(extension(p));
    for (size_t i = 0; i < kKnownExtensionCount; ++i)
        if (ext == kKnownExtensions[i]) return true;
    return false;
}

Shape shape(const std::string& name) {
    if (is_commit(name)) return Shape::Commit;
    if (is_branch_shape(name)) return Shape::Branch;
    if (is_function(name)) return Shape::Function;
    if (is_path(name)) return Shape::Path;
    return Shape::Prose;
}

bool names_file(const std::string& name, const std::set<std::string>& refs) {
    if (shape(name) != Shape::Path) return false;
    const std::string p = strip_line_ref(name);
    const bool drive = is_absolute(p) && p[0] != '~';
    if (p.find(':', drive ? 2 : 0) != std::string::npos) return false;
    if (p[0] == '/' || p[0] == '\\' || p[0] == '[') return false;
    if (p.find("##") != std::string::npos) return false;
    std::vector<std::string> parts;
    size_t from = 0;
    for (;;) {
        const size_t sep = p.find_first_of("/\\", from);
        parts.push_back(p.substr(from, sep == std::string::npos ? std::string::npos : sep - from));
        if (sep == std::string::npos) break;
        from = sep + 1;
    }
    if (std::find(parts.begin(), parts.end(), "...") != parts.end() || parts[0] == ".git") return false;
    if (is_alternatives(parts)) return false;
    return refs.count(name) == 0;
}

std::vector<std::string> absolute_paths(const std::string& line_utf8) {
    const std::wstring line = wide(line_utf8);
    std::vector<std::string> out;
    for (size_t p = 0; p < line.size();) {
        const bool starts = (p == 0 || (!is_word(line[p - 1]) && line[p - 1] != L'/')) && p + 2 < line.size() &&
                            ascii_alpha(line[p]) && line[p + 1] == L':' && is_separator_w(line[p + 2]);
        if (!starts) {
            ++p;
            continue;
        }
        size_t end = p + 3;
        while (end < line.size() && !is_space(line[end]) && kPathStop.find(line[end]) == std::wstring_view::npos)
            ++end;
        std::wstring_view path(line.data() + p, end - p);
        while (!path.empty() && kTrail.find(path.back()) != std::wstring_view::npos) path.remove_suffix(1);
        out.push_back(narrow(path));
        p = end;
    }
    return out;
}

std::vector<DocName> doc_names(const std::string& page) {
    const std::wstring text = wide(page);
    std::vector<DocName> out;
    bool fenced = false;
    int number = 0;
    for (size_t at = 0; at <= text.size();) {
        size_t stop = text.find(L'\n', at);
        if (stop == std::wstring::npos) stop = text.size();
        std::wstring_view line(text.data() + at, stop - at);
        if (!line.empty() && line.back() == L'\r') line.remove_suffix(1);
        const bool last = stop == text.size();
        at = stop + 1;
        ++number;
        if (last && line.empty()) break;

        std::wstring_view lead = line;
        while (!lead.empty() && is_space(lead.front())) lead.remove_prefix(1);
        if (lead.substr(0, 3) == L"```" || lead.substr(0, 3) == L"~~~") {
            fenced = !fenced;
            continue;
        }

        std::vector<DocName> found;
        std::wstring rest(line);
        if (!fenced) {
            for (const Span& s : spans(line)) {
                const std::wstring_view inner = strip_spaces(line.substr(s.inner, s.inner_end - s.inner));
                const std::string t = narrow(inner);
                if (!t.empty() && !(is_commit(t) && is_id(line.substr(0, s.start))))
                    found.push_back({number, byte_column(line, s.start), t, true});
                std::fill(rest.begin() + s.start, rest.begin() + s.end, L' ');
            }
        }
        const std::wstring_view r(rest);
        for (size_t p = 0; p < r.size();) {
            if (!lower_hex(r[p]) || (p > 0 && (is_word(r[p - 1]) || r[p - 1] == L'-'))) {
                ++p;
                continue;
            }
            size_t end = p;
            while (end < r.size() && lower_hex(r[end])) ++end;
            const size_t len = end - p;
            const bool bounded = end == r.size() || (!is_word(r[end]) && r[end] != L'-');
            if (len >= kShortestHash && len <= kLongestHash && bounded) {
                const std::wstring_view word = r.substr(p, len);
                const bool digit = std::any_of(word.begin(), word.end(), ascii_digit);
                const bool letter = std::any_of(word.begin(), word.end(), [](wchar_t c) { return c >= L'a'; });
                if (digit && letter && !is_id(r.substr(0, p)))
                    found.push_back({number, byte_column(line, p), narrow(word), false});
            }
            p = end;
        }
        for (size_t p = 0; p < r.size();) {
            const size_t end = bare_path_end(r, p);
            if (end == 0) {
                ++p;
                continue;
            }
            const std::string t = narrow(r.substr(p, end - p));
            if (is_path(t)) found.push_back({number, byte_column(line, p), t, false});
            p = end;
        }
        std::stable_sort(found.begin(), found.end(),
                         [](const DocName& a, const DocName& b) { return a.column < b.column; });
        out.insert(out.end(), found.begin(), found.end());
    }
    return out;
}

}  // namespace docnames
