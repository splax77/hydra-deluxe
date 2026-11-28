#include "rewrite.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <system_error>

#include "../../tests/code_lexer.h"
#include "core/winstr.h"
#include "json.hpp"

namespace mutate {

namespace {

namespace fs = std::filesystem;

const std::string kMacro = "HYDRA_MUT";

bool is_blank(char c) { return c == ' ' || c == '\t'; }

bool ident_byte(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
           static_cast<unsigned char>(c) >= 0x80;
}

// The helper in hydra_mutant.h that a compare replacement is written as. A
// replacement with no helper is a finder kind this writer cannot write, so it
// stops rather than writing the flipped operator, which might not build.
std::string helper_for(const std::string& replacement) {
    static const std::map<std::string, std::string> helpers = {
        {"==", "eq"}, {"!=", "ne"}, {"<", "lt"}, {"<=", "le"}, {">", "gt"}, {">=", "ge"}};
    const auto it = helpers.find(replacement);
    if (it == helpers.end())
        throw RewriteError("rewrite: the compare replacement `" + replacement + "` has no helper in hydra_mutant.h");
    return it->second;
}

int line_at(const std::string& text, size_t offset) {
    return static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(offset), '\n')) + 1;
}

// One preprocessor directive of a code view: where its line starts and the
// name after its `#`. A line that a trailing backslash continues belongs to
// the directive above it, so it starts none of its own.
struct Directive {
    size_t start;
    std::string name;
};

std::vector<Directive> directives(const std::string& view) {
    std::vector<Directive> out;
    const size_t n = view.size();
    size_t pos = 0;
    bool continued = false;
    while (pos < n) {
        size_t e = view.find('\n', pos);
        if (e == std::string::npos) e = n;
        size_t k = pos;
        while (k < e && is_blank(view[k])) ++k;
        if (!continued && k < e && view[k] == '#') {
            size_t a = k + 1;
            while (a < e && is_blank(view[a])) ++a;
            size_t b = a;
            while (b < e && ident_byte(view[b])) ++b;
            out.push_back({pos, view.substr(a, b - a)});
        }
        const bool directive_line = continued || (k < e && view[k] == '#');
        size_t last = e;
        if (last > pos && view[last - 1] == '\r') --last;
        continued = directive_line && e < n && last > pos && view[last - 1] == '\\';
        pos = e + 1;
    }
    return out;
}

std::string changed_text(const std::string& text, size_t start, size_t end, int number, const Spot& s) {
    const Change c = changed_span(text, number, s);
    return text.substr(start, c.start - start) + c.text + text.substr(c.end, end - c.end);
}

using Interval = std::pair<size_t, size_t>;

// Offset of the `)` that closes the `(` at `open_at` of a code view.
size_t closing_bracket(const std::string& view, size_t open_at) {
    int depth = 0;
    for (size_t k = open_at; k < view.size(); ++k) {
        if (view[k] == '(') {
            ++depth;
        } else if (view[k] == ')') {
            if (--depth == 0) return k;
        }
    }
    throw RewriteError("rewrite: the bracket at offset " + std::to_string(open_at) + " of a copy never closes");
}

// The start of the next `HYDRA_MUT(<digits>, (` in view[from, to), with its
// number and the offset of the `(` that opens its off side.
struct Head {
    size_t start;
    int number;
    size_t off_open;
};

std::optional<Head> next_head(const std::string& view, size_t from, size_t to) {
    for (size_t at = view.find(kMacro, from); at != std::string::npos && at < to; at = view.find(kMacro, at + 1)) {
        if (at > 0 && ident_byte(view[at - 1])) continue;
        size_t k = at + kMacro.size();
        if (k >= to || view[k] != '(') continue;
        ++k;
        const size_t digits = k;
        while (k < to && view[k] >= '0' && view[k] <= '9') ++k;
        if (k == digits || k + 3 > to || view.compare(k, 3, ", (") != 0) continue;
        return Head{at, std::stoi(view.substr(digits, k - digits)), k + 2};
    }
    return std::nullopt;
}

std::vector<CopyPiece> parse_copy(const std::string& copy, const std::string& view, size_t a, size_t b) {
    std::vector<CopyPiece> out;
    size_t pos = a;
    for (;;) {
        const std::optional<Head> h = next_head(view, pos, b);
        if (!h) break;
        const size_t off_close = closing_bracket(view, h->off_open);
        if (view.compare(off_close, 4, "), (") != 0)
            throw RewriteError("rewrite: a " + kMacro + " at offset " + std::to_string(h->start) +
                               " of a copy has no second side");
        const size_t on_open = off_close + 3;
        const size_t on_close = closing_bracket(view, on_open);
        if (on_close + 1 >= view.size() || view[on_close + 1] != ')')
            throw RewriteError("rewrite: a " + kMacro + " at offset " + std::to_string(h->start) +
                               " of a copy does not close");
        CopyPiece plain;
        plain.text = copy.substr(pos, h->start - pos);
        out.push_back(std::move(plain));
        CopyPiece sw;
        sw.is_switch = true;
        sw.number = h->number;
        sw.start = h->start;
        sw.end = on_close + 2;
        sw.off = parse_copy(copy, view, h->off_open + 1, off_close);
        sw.on = parse_copy(copy, view, on_open + 1, on_close);
        out.push_back(std::move(sw));
        pos = on_close + 2;
    }
    CopyPiece rest;
    rest.text = copy.substr(pos, b - pos);
    out.push_back(std::move(rest));
    return out;
}

void collect_switches(const std::vector<CopyPiece>& pieces, std::vector<const CopyPiece*>& out) {
    for (const CopyPiece& p : pieces) {
        if (!p.is_switch) continue;
        out.push_back(&p);
        collect_switches(p.off, out);
        collect_switches(p.on, out);
    }
}

// Every offset of a line in `text` that is exactly the include line, its
// line break included, as (offset, length).
std::vector<Interval> include_lines(const std::string& text) {
    std::vector<Interval> out;
    const std::string& want = include_text();
    size_t pos = 0;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) break;  // the line the writer adds always ends in a line break
        size_t last = e;
        if (last > pos && text[last - 1] == '\r') --last;
        if (text.compare(pos, last - pos, want) == 0 && last - pos == want.size()) out.push_back({pos, e + 1 - pos});
        pos = e + 1;
    }
    return out;
}

// --- files -------------------------------------------------------------------

fs::path as_path(const std::string& utf8) { return fs::u8path(utf8); }

// A path as UTF-8 for the file calls, with Windows' own separators.
std::string utf8_of(const fs::path& p) { return p.u8string(); }

// A path as UTF-8 with forward slashes, for what the listing names.
std::string posix_of(const fs::path& p) { return p.generic_u8string(); }

fs::path absolute_of(const std::string& utf8, const fs::path& base) {
    fs::path p = as_path(utf8);
    if (p.is_relative()) p = base / p;
    return fs::absolute(hydra::os_path(utf8_of(p))).lexically_normal();
}

// The names of `p`'s folders and file below `folder`, outermost first, or
// nothing when `p` is not inside it. hydra::same_folder says when the walk up
// from `p` has reached `folder`.
std::optional<std::vector<std::string>> names_below(const fs::path& p, const fs::path& folder) {
    const std::string top = utf8_of(folder);
    std::vector<std::string> names;
    std::string here = utf8_of(p);
    for (;;) {
        // Both are absolute and normal, so a folder holding `p` is never
        // spelled shorter than `folder`. Stopping there also keeps a bare
        // drive such as "C:", which Windows reads as that drive's current
        // folder, from ever being compared.
        if (here.size() < top.size()) return std::nullopt;
        if (hydra::same_folder(here, top)) return std::vector<std::string>(names.rbegin(), names.rend());
        const std::string up = hydra::parent_folder(here);
        if (up.empty() || up.size() >= here.size()) return std::nullopt;
        names.push_back(as_path(here).filename().u8string());
        here = up;
    }
}

bool inside(const fs::path& p, const fs::path& folder) { return names_below(p, folder).has_value(); }

// `file` relative to `root`, each part spelled as its folder lists it, with
// forward slashes. The mutation build matches a copy to its source by this
// path, and CMake compares it with the case the source list uses.
std::string true_case_rel(const fs::path& file, const fs::path& root) {
    const std::optional<std::vector<std::string>> below = names_below(file, root);
    if (!below) throw RewriteError("rewrite: " + utf8_of(file) + " lies outside --root " + utf8_of(root));
    std::string here = utf8_of(root);
    std::string rel;
    for (const std::string& part : *below) {
        std::string name = part;
        for (const hydra::DirEntry& e : hydra::list_dir(here)) {
            if (hydra::same_folder(hydra::join_folder(here, e.name), hydra::join_folder(here, part))) {
                name = e.name;
                break;
            }
        }
        here = hydra::join_folder(here, name);
        if (!rel.empty()) rel += '/';
        rel += name;
    }
    return rel;
}

bool is_file(const std::string& utf8) {
    std::error_code ec;
    return fs::is_regular_file(hydra::os_path(utf8), ec);
}

bool is_folder(const std::string& utf8) {
    std::error_code ec;
    return fs::is_directory(hydra::os_path(utf8), ec);
}

void write_file(const std::string& utf8_path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(hydra::os_path(utf8_of(as_path(utf8_path).parent_path())), ec);
    std::FILE* f = hydra::fopen_utf8(utf8_path, L"wb");
    if (f == nullptr) throw RewriteError("rewrite: cannot write " + utf8_path);
    const size_t wrote = text.empty() ? 0 : std::fwrite(text.data(), 1, text.size(), f);
    const bool closed = std::fclose(f) == 0;
    if (wrote != text.size() || !closed) throw RewriteError("rewrite: cannot write all of " + utf8_path);
}

// Removes the copies the last run listed; stops on any file it did not write.
void clear_old_copies(const fs::path& out) {
    const fs::path mutated = out / "mutated";
    const std::string mutated_utf8 = utf8_of(mutated);
    if (!is_folder(mutated_utf8)) return;
    std::set<std::string> old;
    const std::string listing = utf8_of(out / "mutants.json");
    if (is_file(listing)) {
        try {
            const nlohmann::json j = nlohmann::json::parse(hydra::read_file_text(listing));
            if (j.contains("copies"))
                for (const auto& c : j.at("copies")) old.insert(c.get<std::string>());
        } catch (const std::exception& e) {
            throw RewriteError("rewrite: cannot read the last run's " + listing + ": " + e.what());
        }
    }
    const fs::path base = hydra::os_path(mutated_utf8);
    std::vector<std::string> present;
    std::vector<std::string> dirs;
    for (const fs::directory_entry& e : fs::recursive_directory_iterator(hydra::os_path(mutated_utf8))) {
        if (e.is_directory()) {
            dirs.push_back(utf8_of(e.path()));
        } else {
            present.push_back(e.path().lexically_relative(base).generic_u8string());
        }
    }
    std::sort(present.begin(), present.end());
    std::string unknown;
    for (const std::string& rel : present) {
        if (old.count(rel)) continue;
        if (!unknown.empty()) unknown += ", ";
        unknown += rel;
    }
    if (!unknown.empty())
        throw RewriteError("rewrite: " + mutated_utf8 + " holds files no earlier run of this tool listed in " + listing +
                           ", so it will not remove them: " + unknown + ". Remove them by hand, or name another --out.");
    for (const std::string& rel : present) {
        std::error_code ec;
        const std::string old_copy = utf8_of(mutated / fs::u8path(rel));
        if (!fs::remove(hydra::os_path(old_copy), ec) || ec)
            throw RewriteError("rewrite: cannot remove the old copy " + old_copy);
    }
    // Deepest first, so a folder whose folders are gone is empty by its turn.
    std::sort(dirs.begin(), dirs.end(),
              [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    for (const std::string& d : dirs) {
        std::error_code ec;
        if (fs::is_empty(hydra::os_path(d), ec) && !ec) fs::remove(hydra::os_path(d), ec);
    }
}

}  // namespace

const std::vector<std::pair<std::string, std::string>>& rewrite_skip_reasons() {
    static const std::vector<std::pair<std::string, std::string>> r = {
        {"not_copied", "in a file the mutation build takes no copy of (it takes only .c and .cpp sources)"},
        {"crossing", "its expression crosses another spot's expression, so no wrapping holds both"},
        {"no_include", "in a file with no #include line, so the tool has no place to include the switches"},
        {"include_in_if",
         "in a file whose first #include sits inside an #if block, so no place to include the switches is sure to "
         "be compiled"},
        {"before_include", "it comes before the file's first #include, where the switches are not yet included"},
    };
    return r;
}

std::vector<std::pair<std::string, std::string>> all_skip_reasons() {
    std::vector<std::pair<std::string, std::string>> out = skip_reasons();
    std::set<std::string> keys;
    for (const auto& r : out) keys.insert(r.first);
    for (const auto& r : rewrite_skip_reasons()) {
        if (!keys.insert(r.first).second)
            throw std::logic_error("rewrite: the skip reason key `" + r.first + "` has two meanings");
        out.push_back(r);
    }
    return out;
}

bool takes_copy(const std::string& path) {
    const std::string ext = as_path(path).extension().u8string();
    return ext == ".c" || ext == ".cpp";
}

const std::string& include_text() {
    static const std::string t = "#include \"hydra_mutant.h\"";
    return t;
}

Change changed_span(const std::string& text, int number, const Spot& s) {
    if (s.kind != "compare") return {s.offset, s.offset + s.length, s.replacement};
    if (!s.lhs_start || !s.lhs_end || !s.rhs_start || !s.rhs_end)
        throw RewriteError("rewrite: compare spot " + std::to_string(s.number) + " on line " + std::to_string(s.line) +
                           " has no operands");
    const std::string lhs = text.substr(*s.lhs_start, *s.lhs_end - *s.lhs_start);
    const std::string rhs = text.substr(*s.rhs_start, *s.rhs_end - *s.rhs_start);
    return {*s.lhs_start, *s.rhs_end,
            "::hydra_mutant::" + helper_for(s.replacement) + "<" + std::to_string(number) + ">((" + lhs + "), (" +
                rhs + "))"};
}

std::string wrap_text(const std::string& text, const std::vector<Numbered>& numbered) {
    std::map<Interval, std::vector<const Numbered*>> by_interval;
    for (const Numbered& n : numbered) {
        const Spot& s = n.spot;
        const std::string where = "spot " + std::to_string(s.number) + " on line " + std::to_string(s.line);
        if (!s.expr_start || !s.expr_end || !(*s.expr_start <= s.offset && s.offset + s.length <= *s.expr_end) ||
            *s.expr_end > text.size())
            throw RewriteError("rewrite: " + where + " lies outside its own expression");
        if (text.compare(s.offset, s.length, s.original) != 0 || s.original.size() != s.length)
            throw RewriteError("rewrite: " + where + " does not match the file's text");
        if (s.kind == "compare" &&
            (!s.lhs_start || !s.lhs_end || !s.rhs_start || !s.rhs_end ||
             !(*s.expr_start <= *s.lhs_start && *s.lhs_start < *s.lhs_end && *s.lhs_end <= s.offset &&
               s.offset + s.length <= *s.rhs_start && *s.rhs_start < *s.rhs_end && *s.rhs_end <= *s.expr_end)))
            throw RewriteError("rewrite: compare " + where + " has no operands inside its expression");
        by_interval[{*s.expr_start, *s.expr_end}].push_back(&n);
    }
    // Outer first among those that start together, so a walk in this order
    // meets each expression before the ones inside it.
    std::vector<Interval> intervals;
    for (const auto& kv : by_interval) intervals.push_back(kv.first);
    std::sort(intervals.begin(), intervals.end(), [](const Interval& a, const Interval& b) {
        return a.first != b.first ? a.first < b.first : a.second > b.second;
    });

    // render(a, b, skip): text[a, b) with each outermost expression inside it,
    // other than `skip`, wrapped.
    std::function<std::string(size_t, size_t, const Interval*)> render;
    std::function<std::string(const Interval&)> wrap = [&](const Interval& iv) {
        std::string inner = render(iv.first, iv.second, &iv);
        std::vector<const Numbered*> here = by_interval.at(iv);
        std::sort(here.begin(), here.end(), [](const Numbered* a, const Numbered* b) { return a->number < b->number; });
        for (const Numbered* n : here)
            inner = kMacro + "(" + std::to_string(n->number) + ", (" + inner + "), (" +
                    changed_text(text, iv.first, iv.second, n->number, n->spot) + "))";
        return inner;
    };
    render = [&](size_t a, size_t b, const Interval* skip) {
        std::string out;
        size_t pos = a;
        for (const Interval& iv : intervals) {
            if ((skip != nullptr && iv == *skip) || iv.first < pos || iv.second > b) continue;
            out += text.substr(pos, iv.first - pos);
            out += wrap(iv);
            pos = iv.second;
        }
        out += text.substr(pos, b - pos);
        return out;
    };
    return render(0, text.size(), nullptr);
}

std::vector<int> crossing_spots(const std::vector<Spot>& planted) {
    std::set<int> bad;
    for (const Spot& a : planted)
        for (const Spot& b : planted) {
            if (&a == &b || !a.expr_start || !b.expr_start) continue;
            if (*a.expr_start < *b.expr_start && *b.expr_start < *a.expr_end && *a.expr_end < *b.expr_end) {
                bad.insert(a.number);
                bad.insert(b.number);
            }
        }
    return {bad.begin(), bad.end()};
}

std::string code_view(const std::string& text) {
    std::string view = text;
    for (const codelex::Piece& p : codelex::split(text, codelex::Lang::Cpp)) {
        if (p.kind == codelex::Kind::Code) continue;
        size_t b = p.begin;
        size_t e = p.end;
        if (p.kind == codelex::Kind::String) {
            ++b;  // keep the quotes, so the view still shows a literal stands there
            if (e > b) --e;
        }
        for (size_t i = b; i < e; ++i)
            if (view[i] != '\n' && view[i] != '\r') view[i] = ' ';
    }
    return view;
}

IncludePlace include_at(const std::string& text) {
    int depth = 0;
    for (const Directive& d : directives(code_view(text))) {
        if (d.name == "if" || d.name == "ifdef" || d.name == "ifndef") {
            ++depth;
        } else if (d.name == "endif") {
            --depth;
        } else if (d.name == "include") {
            if (depth == 0) return {d.start, std::nullopt};
            return {std::nullopt, "include_in_if"};
        }
    }
    return {std::nullopt, "no_include"};
}

std::string include_line(const std::string& text, size_t at) {
    const size_t end = text.find('\n', at);
    const bool crlf = end != std::string::npos && end > 0 && text[end - 1] == '\r';
    return include_text() + (crlf ? "\r\n" : "\n");
}

ReadBack read_back(const std::string& copy) {
    const std::string view = code_view(copy);
    std::vector<Interval> found;
    for (const Interval& iv : include_lines(copy))
        if (view[iv.first] == '#') found.push_back(iv);
    if (found.size() != 1)
        throw RewriteError("rewrite: a copy holds " + std::to_string(found.size()) + " '" + include_text() +
                           "' lines, not the one the tool adds");
    const size_t at = found[0].first;
    const size_t len = found[0].second;
    const std::string bare = copy.substr(0, at) + copy.substr(at + len);
    const std::string bare_view = view.substr(0, at) + view.substr(at + len);
    ReadBack rb;
    rb.pieces = parse_copy(bare, bare_view, 0, bare.size());
    rb.include_offset = at;
    rb.include_length = len;
    return rb;
}

std::string take_sides(const std::vector<CopyPiece>& pieces, std::optional<int> on) {
    std::string out;
    for (const CopyPiece& p : pieces) {
        if (!p.is_switch) {
            out += p.text;
        } else {
            out += take_sides(on && p.number == *on ? p.on : p.off, on);
        }
    }
    return out;
}

std::vector<const CopyPiece*> switches_in(const std::vector<CopyPiece>& pieces) {
    std::vector<const CopyPiece*> out;
    collect_switches(pieces, out);
    return out;
}

ReadBack check_copy(const std::string& copy, const std::string& original, const std::vector<Numbered>& numbered,
                    size_t at) {
    ReadBack rb = read_back(copy);
    if (rb.include_offset != at)
        throw RewriteError("rewrite: a copy holds its include line at offset " + std::to_string(rb.include_offset) +
                           ", not " + std::to_string(at));
    if (take_sides(rb.pieces) != original)
        throw RewriteError("rewrite: a copy with every switch off is not the original");
    std::vector<int> found;
    for (const CopyPiece* w : switches_in(rb.pieces)) found.push_back(w->number);
    std::vector<int> wanted;
    for (const Numbered& n : numbered) wanted.push_back(n.number);
    std::sort(found.begin(), found.end());
    std::sort(wanted.begin(), wanted.end());
    if (found != wanted) throw RewriteError("rewrite: a copy holds other switches than the ones it was written with");
    for (const Numbered& n : numbered)
        if (take_sides(rb.pieces, n.number) != changed_text(original, 0, original.size(), n.number, n.spot))
            throw RewriteError("rewrite: a copy with switch " + std::to_string(n.number) +
                               " on differs from its one change");
    return rb;
}

FilePlan plan_file(const std::string& rel, const std::string& text, int first_number) {
    FilePlan plan;
    plan.rel = rel;
    const std::vector<Spot> spots = spots_in(text);
    std::map<int, std::string> reasons;
    std::vector<Spot> planted;
    for (const Spot& s : spots) {
        if (s.skip) {
            reasons[s.number] = *s.skip;
        } else {
            planted.push_back(s);
        }
    }
    std::optional<size_t> at;
    if (!takes_copy(rel)) {
        for (const Spot& s : planted) reasons[s.number] = "not_copied";
        planted.clear();
    } else if (!planted.empty()) {
        if (!include_lines(text).empty())
            throw RewriteError("rewrite: " + rel + " already holds a '" + include_text() +
                               "' line, so its copy could not be read back");
        const IncludePlace place = include_at(text);
        at = place.at;
        for (const Spot& s : planted) {
            if (place.skip) {
                reasons[s.number] = *place.skip;
            } else if (*s.expr_start < *at) {
                reasons[s.number] = "before_include";
            }
        }
    }
    std::vector<Spot> kept;
    for (const Spot& s : planted)
        if (!reasons.count(s.number)) kept.push_back(s);
    for (const int k : crossing_spots(kept)) reasons[k] = "crossing";
    planted.clear();
    for (const Spot& s : kept)
        if (!reasons.count(s.number)) planted.push_back(s);
    for (const Spot& s : spots)
        if (reasons.count(s.number)) plan.skipped.push_back({rel, s.line, s.kind, s.change, s.number, reasons[s.number]});
    if (planted.empty()) return plan;
    int n = first_number;
    for (const Spot& s : planted) plan.planted.push_back({n++, s});
    // Every planted spot lies after the include line's place, so wrapping
    // leaves the text before it as it was and the line goes in at that offset.
    const std::string wrapped = wrap_text(text, plan.planted);
    plan.include_at = at;
    plan.copy = wrapped.substr(0, *at) + include_line(text, *at) + wrapped.substr(*at);
    return plan;
}

std::string listing_json(const Listing& listing, bool complete) {
    nlohmann::ordered_json j;
    j["format"] = kMutantsFormat;
    j["complete"] = complete;
    if (!complete) {
        j["copies"] = listing.copies;
        return j.dump() + "\n";
    }
    j["root"] = listing.root;
    nlohmann::ordered_json k = nlohmann::ordered_json::object();
    for (const BugKind& b : kinds()) k[b.key] = b.words;
    j["kinds"] = k;
    nlohmann::ordered_json r = nlohmann::ordered_json::object();
    for (const auto& reason : all_skip_reasons()) r[reason.first] = reason.second;
    j["skip_reasons"] = r;
    j["copies"] = listing.copies;
    nlohmann::ordered_json mutants = nlohmann::ordered_json::array();
    for (const Mutant& m : listing.mutants) {
        nlohmann::ordered_json x;
        x["number"] = m.number;
        x["file"] = m.file;
        x["copy"] = m.copy;
        x["line"] = m.line;
        x["copy_lines"] = {m.copy_first, m.copy_last};
        x["kind"] = m.kind;
        x["change"] = m.change;
        x["spot"] = m.spot;
        mutants.push_back(std::move(x));
    }
    j["mutants"] = std::move(mutants);
    nlohmann::ordered_json skipped = nlohmann::ordered_json::array();
    for (const Skipped& s : listing.skipped) {
        nlohmann::ordered_json x;
        x["file"] = s.file;
        x["line"] = s.line;
        x["kind"] = s.kind;
        x["change"] = s.change;
        x["spot"] = s.spot;
        x["reason"] = s.reason;
        skipped.push_back(std::move(x));
    }
    j["skipped"] = std::move(skipped);
    return j.dump(1, ' ', true) + "\n";
}

std::string skipped_text(const Listing& listing) {
    std::map<std::string, std::string> words;
    for (const auto& r : all_skip_reasons()) words[r.first] = r.second;
    std::string out;
    for (const Skipped& s : listing.skipped)
        out += s.file + ":" + std::to_string(s.line) + "  " + s.kind + "  " + s.change + "  skipped: " +
               words.at(s.reason) + "\n";
    return out;
}

Listing rewrite(const std::vector<std::string>& files, const std::string& out_utf8, const std::string& root_utf8) {
    const fs::path cwd = fs::current_path();
    const fs::path root = absolute_of(root_utf8, cwd);
    const fs::path out = absolute_of(out_utf8, cwd);
    if (inside(out, root / "src"))
        throw RewriteError("rewrite: --out " + utf8_of(out) + " lies inside " + utf8_of(root / "src") +
                           "; copies never go there");
    std::map<std::string, fs::path> rels;  // byte order of UTF-8 is code point order
    for (const std::string& f : files) {
        const fs::path p = absolute_of(f, root);
        const std::string pu = utf8_of(p);
        if (!is_file(pu)) throw RewriteError("rewrite: no such file " + pu);
        if (!inside(p, root)) throw RewriteError("rewrite: " + pu + " lies outside --root " + utf8_of(root));
        if (inside(p, out)) throw RewriteError("rewrite: " + pu + " lies inside --out " + utf8_of(out));
        const std::string rel = true_case_rel(p, root);
        rels[rel] = root / fs::u8path(rel);
    }

    const fs::path mutated = out / "mutated";
    clear_old_copies(out);
    const std::string listing_path = utf8_of(out / "mutants.json");
    {
        std::error_code ec;
        fs::remove(hydra::os_path(utf8_of(out / "skipped.txt")), ec);
    }

    Listing listing;
    listing.root = posix_of(root);
    int next = 1;
    for (const auto& [rel, src] : rels) {
        const std::string src_utf8 = utf8_of(src);
        if (!reads_as_cpp(src_utf8)) throw RewriteError("rewrite: reads C++ files only, not " + src_utf8);
        std::string text;
        try {
            text = hydra::read_file_text(src_utf8);
        } catch (const std::exception& e) {
            throw RewriteError("rewrite: cannot read " + src_utf8 + ": " + e.what());
        }
        FilePlan plan = plan_file(rel, text, next);
        for (Skipped& s : plan.skipped) listing.skipped.push_back(std::move(s));
        if (plan.planted.empty()) continue;
        next += static_cast<int>(plan.planted.size());
        const fs::path copy_path = mutated / fs::u8path(rel);
        if (hydra::same_folder(utf8_of(copy_path), utf8_of(src)))
            throw RewriteError("rewrite: the copy of " + rel + " would overwrite it");
        // Listed before it is written, so a run that stops part way still
        // names every copy it left, and the next run can clear them.
        listing.copies.push_back(rel);
        write_file(listing_path, listing_json(listing, false));
        write_file(utf8_of(copy_path), plan.copy);
        const std::string written = hydra::read_file_text(utf8_of(copy_path));
        if (written != plan.copy) throw RewriteError("rewrite: " + utf8_of(copy_path) + " did not read back as written");
        const ReadBack rb = check_copy(written, text, plan.planted, *plan.include_at);
        std::map<int, Interval> spans;
        for (const CopyPiece* w : switches_in(rb.pieces)) spans[w->number] = {w->start, w->end};
        for (const Numbered& n : plan.planted) {
            // The pieces' offsets leave the added line out; in the copy each
            // switch sits that line's length further on.
            const size_t a = spans.at(n.number).first + rb.include_length;
            const size_t b = spans.at(n.number).second + rb.include_length;
            listing.mutants.push_back({n.number, rel, rel, n.spot.line, line_at(written, a), line_at(written, b),
                                       n.spot.kind, n.spot.change, n.spot.number});
        }
    }
    write_file(utf8_of(out / "skipped.txt"), skipped_text(listing));
    write_file(listing_path, listing_json(listing, true));
    return listing;
}

}  // namespace mutate
