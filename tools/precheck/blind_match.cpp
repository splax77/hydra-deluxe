#include "blind_match.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <stdexcept>
#include <system_error>

#include "blind_formats.h"
#include "blind_grade.h"
#include "blind_tests.h"
#include "core/winstr.h"
#include "definitions.h"
#include "range.h"

namespace precheck {

namespace {

// The identifier that starts at `at` in `line`, or "" when none does.
std::string identifier_at(const std::string& line, size_t at) {
    if (at >= line.size() || !ident_start(line[at])) return {};
    size_t end = at;
    while (end < line.size() && word_char(line[end])) ++end;
    return line.substr(at, end - at);
}

// Whether `line` holds the keyword `word` at `at`, followed by a space or tab.
bool keyword_at(const std::string& line, size_t at, const std::string& word) {
    return line.compare(at, word.size(), word) == 0 && at + word.size() < line.size() &&
           (line[at + word.size()] == ' ' || line[at + word.size()] == '\t');
}

size_t skip_blanks(const std::string& line, size_t at) {
    while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) ++at;
    return at;
}

// The name a statement starting at `at` defines, and whether it is a class:
// "def <name>", "async def <name>" or "class <name>". Nothing otherwise.
std::optional<std::pair<std::string, bool>> def_at(const std::string& line, size_t at) {
    if (keyword_at(line, at, "async")) {
        at = skip_blanks(line, at + 5);
        if (!keyword_at(line, at, "def")) return std::nullopt;
    }
    for (const char* word : {"def", "class"}) {
        const std::string w = word;
        if (!keyword_at(line, at, w)) continue;
        const std::string name = identifier_at(line, skip_blanks(line, at + w.size()));
        if (name.empty()) return std::nullopt;
        return std::make_pair(name, w == "class");
    }
    return std::nullopt;
}

// A C++ test case's name as the string its literal means: each backslash
// escape read as the character after the backslash.
std::string literal_meaning(const std::string& written) {
    std::string out;
    for (size_t i = 0; i < written.size(); ++i) {
        if (written[i] == '\\' && i + 1 < written.size()) ++i;
        out += written[i];
    }
    return out;
}

}  // namespace

std::vector<std::pair<std::string, int>> python_defs(const View& view) {
    std::vector<std::pair<std::string, int>> out;
    int depth = 0;           // open brackets carried from earlier lines
    bool continued = false;  // the line before ended in a backslash
    std::string triple;      // the quotes of a triple-quoted string still open, or ""
    bool in_class = false;   // inside the body of a top-level class
    long body_indent = -1;   // the indent of that body's statements, once seen
    for (int n = 1; n <= view.line_count(); ++n) {
        const std::string line = view.line(view.code, n);
        const size_t first = skip_blanks(line, 0);
        const bool statement = depth == 0 && !continued && triple.empty() && first < line.size();
        if (statement) {
            if (first == 0) {
                in_class = false;
                if (auto d = def_at(line, 0)) {
                    out.emplace_back(d->first, n);
                    if (d->second) {
                        in_class = true;
                        body_indent = -1;
                    }
                }
            } else if (in_class) {
                if (body_indent < 0) body_indent = static_cast<long>(first);
                if (static_cast<long>(first) == body_indent) {
                    if (auto d = def_at(line, first); d && !d->second) out.emplace_back(d->first, n);
                }
            }
        }
        // The code view blanks the inside of each string and keeps its
        // quotes, so a quote here always opens or closes one.
        for (size_t i = 0; i < line.size(); ++i) {
            const char c = line[i];
            if (!triple.empty()) {
                if (line.compare(i, 3, triple) == 0) {
                    triple.clear();
                    i += 2;
                }
                continue;
            }
            if (c == '"' || c == '\'') {
                const std::string three(3, c);
                if (line.compare(i, 3, three) == 0) {
                    triple = three;
                    i += 2;
                } else {
                    const size_t close = line.find(c, i + 1);
                    i = close == std::string::npos ? line.size() : close;
                }
                continue;
            }
            if (c == '(' || c == '[' || c == '{') ++depth;
            else if ((c == ')' || c == ']' || c == '}') && depth > 0) --depth;
        }
        size_t last = line.find_last_not_of(" \t");
        continued = last != std::string::npos && line[last] == '\\';
    }
    return out;
}

CopyTests::CopyTests(std::string copy) : copy_(std::move(copy)) {}

std::optional<std::string> CopyTests::resolve(const std::string& file, std::string& note) {
    if (file.find('/') != std::string::npos) return file;
    if (!by_base_) {
        by_base_.emplace();
        const std::filesystem::path root = hydra::os_path(hydra::join_folder(copy_, "code"));
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->is_directory(ec)) continue;
            std::string rel = it->path().lexically_relative(root).generic_u8string();
            (*by_base_)[it->path().filename().u8string()].push_back(std::move(rel));
        }
        if (ec) throw std::runtime_error("cannot list the copy's code folder under " + copy_ + ": " + ec.message());
    }
    const auto hit = by_base_->find(file);
    const size_t count = hit == by_base_->end() ? 0 : hit->second.size();
    if (count == 1) return hit->second.front();
    note = "bare file name " + file + " names " + std::to_string(count) + " files in the copy";
    return std::nullopt;
}

const std::optional<std::map<std::string, std::vector<int>>>& CopyTests::names(const std::string& path) {
    auto it = cache_.find(path);
    if (it != cache_.end()) return it->second;
    std::optional<std::map<std::string, std::vector<int>>> got;
    const auto real = copy_file(copy_, "code/" + path);
    if (real && hydra::file_exists_utf8(*real) && !hydra::is_directory_utf8(*real)) {
        got.emplace();
        if (is_py(path) || is_cpp(path)) {
            const View view = make_view(tip_text_form(hydra::read_file_text(*real)), view_lang(path));
            if (is_py(path)) {
                for (const auto& [name, line] : python_defs(view)) (*got)[name].push_back(line);
            } else {
                for (const Unit& u : top_units(view, path, 0, test_cases(view.raw, path)))
                    if (!u.name.empty()) (*got)[u.test_case ? literal_meaning(u.name) : u.name].push_back(u.start);
            }
        }
    }
    return cache_.emplace(path, std::move(got)).first->second;
}

MatchedRecord match_record(const AuditRecord& record, CopyTests& tests) {
    MatchedRecord m;
    m.record = &record;
    m.note = record.note;
    m.verdict = record_flag(record);
    if (record.place.file.empty()) return m;
    const std::optional<std::string> file = tests.resolve(record.place.file, m.note);
    if (!file) return m;
    m.test_file = *file;
    const auto& names = tests.names(*file);
    if (!names) {
        m.match = kTestGone;
        return m;
    }
    auto hits_in = [&](const std::vector<std::string>& candidates) {
        std::vector<std::string> hits;
        for (const std::string& c : candidates)
            if (names->count(c) && std::find(hits.begin(), hits.end(), c) == hits.end()) hits.push_back(c);
        return hits;
    };
    std::vector<std::string> hits = hits_in(record.names.names);
    if (hits.empty()) hits = hits_in(record.names.tail_names);
    if (hits.size() > 1) {
        m.note = "the heading names more than one test: ";
        for (size_t i = 0; i < hits.size(); ++i) m.note += (i ? ", " : "") + hits[i];
        return m;
    }
    if (hits.empty()) return m;
    m.test_name = hits.front();
    m.test_lines = names->at(m.test_name);
    const bool same = std::find(m.test_lines.begin(), m.test_lines.end(), record.place.line) != m.test_lines.end();
    m.match = same ? kSamePlace : kMoved;
    return m;
}

std::vector<MatchedRecord> match_records(const RecordsRead& read, CopyTests& tests, const Repo& repo,
                                         const std::string& commit, const std::string& folder) {
    std::vector<MatchedRecord> rows;
    std::vector<std::string> keys;
    for (const AuditRecord& r : read.records) {
        rows.push_back(match_record(r, tests));
        keys.push_back(rows.back().test_name.empty() ? "" : rows.back().test_file + "\t" + rows.back().test_name);
    }
    const NewestPick pick = pick_newest(read.records, keys, repo, commit, folder);
    for (size_t i = 0; i < rows.size(); ++i) {
        rows[i].newest = pick.newest[i];
        if (!pick.newest[i].empty()) rows[i].test_state = flag_word(pick.test_state[i]);
    }
    return rows;
}

namespace {

// A record's answer 9 or 11 rows as one cell: "<file>:<line>: <text>" each,
// joined by " | ".
std::string rows_cell(const std::string& file, const std::vector<RecordRow>& rows) {
    std::string out;
    for (size_t i = 0; i < rows.size(); ++i)
        out += (i ? " | " : "") + file + ":" + std::to_string(rows[i].line) + ": " + rows[i].text;
    return out;
}

}  // namespace

Table matched_table(const std::vector<MatchedRecord>& rows) {
    Table t;
    t.columns = {"record",
                 "heading",
                 "match",
                 "match note",
                 "test file",
                 "test name",
                 std::string("test lines at ") + kKindsBase,
                 "state",
                 "flagged by or missing",
                 "newest copy",
                 "test state",
                 "line 9",
                 "line 11"};
    for (const MatchedRecord& m : rows) {
        const AuditRecord& r = *m.record;
        std::string lines;
        for (size_t i = 0; i < m.test_lines.size(); ++i) lines += (i ? "," : "") + std::to_string(m.test_lines[i]);
        t.rows.push_back({r.file + ":" + std::to_string(r.line), r.title, m.match, m.note, m.test_file, m.test_name,
                          lines, flag_word(m.verdict.flag), m.verdict.why, m.newest, m.test_state,
                          rows_cell(r.file, r.stand_in), rows_cell(r.file, r.real)});
    }
    return t;
}

std::vector<MatchedRecord> unmatched_rows(const std::vector<MatchedRecord>& rows) {
    std::vector<MatchedRecord> out;
    for (const MatchedRecord& m : rows)
        if (m.match == kTestGone || m.match == kNoTest) out.push_back(m);
    return out;
}

}  // namespace precheck
