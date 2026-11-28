#include "views.h"

#include <algorithm>

#include "range.h"

namespace precheck {

namespace {

// Every byte of [b, e) but a line break becomes a space.
void blank(std::string& s, size_t b, size_t e) {
    for (size_t i = b; i < e; ++i)
        if (s[i] != '\n') s[i] = ' ';
}

}  // namespace

View make_view(const std::string& text, codelex::Lang lang) {
    View v;
    v.raw = text;
    v.no_comments = text;
    v.code = text;
    for (const codelex::Piece& p : codelex::split(text, lang)) {
        if (p.kind == codelex::Kind::Comment) {
            blank(v.no_comments, p.begin, p.end);
            blank(v.code, p.begin, p.end);
        } else if (p.kind == codelex::Kind::String) {
            if (const auto inside = string_inside(text, p)) blank(v.code, inside->first, inside->second);
        }
    }
    v.line_starts.push_back(0);
    for (size_t i = 0; i < text.size(); ++i)
        if (text[i] == '\n') v.line_starts.push_back(i + 1);
    return v;
}

std::optional<std::pair<size_t, size_t>> string_inside(const std::string& text, const codelex::Piece& p) {
    // Keep any prefix and the opening quote, and the last character when it
    // closes the literal (an unclosed one ends at its line); the inside is
    // what is between.
    const char first = p.begin < p.end ? text[p.begin] : '\0';
    if (first == '/') {
        // A TypeScript regular expression: the inside ends at its last "/",
        // before the flags.
        const size_t close = text.rfind('/', p.end - 1);
        if (close == std::string::npos || close <= p.begin + 1) return std::nullopt;
        return std::make_pair(p.begin + 1, close);
    }
    if (first == '`' || first == '}') {
        // A TypeScript template's text: it opens with ` or with the } that
        // closes a ${, and ends with ` or with the next ${.
        size_t e = p.end;
        if (e - p.begin >= 3 && text.compare(e - 2, 2, "${") == 0) e -= 2;
        else if (e - p.begin >= 2 && text[e - 1] == '`') e -= 1;
        if (e <= p.begin + 1) return std::nullopt;
        return std::make_pair(p.begin + 1, e);
    }
    const size_t open = text.find_first_of("\"'", p.begin);
    if (open == std::string::npos || open + 1 >= p.end) return std::nullopt;
    const bool closed = text[p.end - 1] == text[open];
    return std::make_pair(open + 1, closed ? p.end - 1 : p.end);
}

int View::line_of(size_t offset) const {
    // The last line start at or before the offset.
    return static_cast<int>(std::upper_bound(line_starts.begin(), line_starts.end(), offset) - line_starts.begin());
}

std::string View::line(const std::string& text, int n) const {
    if (n < 1 || n > line_count()) return {};
    const size_t b = line_starts[n - 1];
    const size_t e = n < line_count() ? line_starts[n] - 1 : text.size();
    return text.substr(b, e - b);
}

codelex::Lang view_lang(const std::string& path) {
    if (is_py(path)) return codelex::Lang::Python;
    if (is_ts(path)) return codelex::Lang::TypeScript;
    return codelex::Lang::Cpp;
}

const View& ViewCache::get(const std::string& rev, const std::string& path) {
    auto key = std::make_pair(rev, path);
    auto it = views_.find(key);
    if (it == views_.end())
        it = views_.emplace(key, make_view(repo_.files().text(rev, path), view_lang(path))).first;
    return it->second;
}

}  // namespace precheck
