#include "blind_records.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <string_view>
#include <utility>

#include "core/strutil.h"

namespace precheck {

namespace {

// A records file's own short names for its files, defined on one line such
// as "Short names. T = tests/test_preview_boxes.cpp. PV = ..." (T3.md line 5).
constexpr std::string_view kAliasLine = "Short names. ";

const std::regex& heading_re() {
    static const std::regex re(R"(^(#{2,4}) (.*)$)");
    return re;
}
// A title split at the bracket group that ends it: the text before the group,
// right-trimmed, and the text inside it. Read by hand, not by a regex, because
// a record line runs to 2,207 characters and a backtracking regex over a line
// that long can run out of stack.
struct Tail {
    std::string rest;
    std::string inner;
};

std::optional<Tail> split_tail(const std::string& text) {
    size_t end = text.size();
    while (end > 0 && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    if (end == 0 || text[end - 1] != ')') return std::nullopt;
    const size_t open = text.rfind('(', end - 1);
    if (open == std::string::npos) return std::nullopt;
    const std::string inner = text.substr(open + 1, end - 1 - (open + 1));
    if (inner.find(')') != std::string::npos) return std::nullopt;
    size_t rest_end = open;
    while (rest_end > 0 && std::isspace(static_cast<unsigned char>(text[rest_end - 1]))) --rest_end;
    return Tail{text.substr(0, rest_end), inner};
}

const std::regex& full_place_re() {
    static const std::regex re(R"(^([^\s:]+\.[A-Za-z0-9]+):(\d+))");
    return re;
}
const std::regex& short_place_re() {
    static const std::regex re(R"(^(?::|line )(\d+))");
    return re;
}
const std::regex& bare_line_re() {
    static const std::regex re(R"(^(\d+)(?:-\d+)?$)");
    return re;
}
const std::regex& file_only_re() {
    static const std::regex re(R"(^[^\s:]+\.[A-Za-z0-9]+$)");
    return re;
}
const std::regex& at_line_re() {
    static const std::regex re(R"(^`?([\w.]+)`? at line (\d+)$)");
    return re;
}
const std::regex& file_token_re() {
    static const std::regex re(R"([\w./-]*[\w-]\.(?:cpp|h|hpp|cc|cxx|py)\b)");
    return re;
}
const std::regex& bold_title_re() {
    static const std::regex re(R"(^\*\*([^*]+?)\s*\*\*\s*(\([^()]*\)))");
    return re;
}
const std::regex& place_only_re() {
    static const std::regex re(R"(^\s*(\([^()]*\))\s*$)");
    return re;
}
const std::regex& alias_re() {
    static const std::regex re(R"(^([A-Za-z]+) = ([\w./-]+\.[A-Za-z0-9]+)$)");
    return re;
}
const std::regex& shared_heading_re() {
    static const std::regex re(R"(\b(?:shared|group)\b)", std::regex::icase);
    return re;
}

// Spaces, then quotes and backticks, then spaces, taken off both ends.
std::string unquote(std::string_view s) {
    std::string t = hydra::trim(s);
    size_t a = 0, b = t.size();
    while (a < b && (t[a] == '`' || t[a] == '"' || t[a] == '\'')) ++a;
    while (b > a && (t[b - 1] == '`' || t[b - 1] == '"' || t[b - 1] == '\'')) --b;
    return hydra::trim(std::string_view(t).substr(a, b - a));
}

// The text split at ", " (a comma and any spaces) and at " and ".
std::vector<std::string> place_parts(const std::string& inner) {
    static const std::regex sep(R"(,\s*|\s+and\s+)");
    std::vector<std::string> out;
    std::sregex_token_iterator it(inner.begin(), inner.end(), sep, -1), end;
    for (; it != end; ++it) out.push_back(unquote(it->str()));
    return out;
}

// A number written as digits, with more joined by "-" or "/" ("4-8", "4/8"),
// read at `at`. Returns the end of the number, or `at` when none is there.
size_t read_number(const std::string& s, size_t at) {
    size_t i = at;
    if (i >= s.size() || !std::isdigit(static_cast<unsigned char>(s[i]))) return at;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    while (i + 1 < s.size() && (s[i] == '-' || s[i] == '/') &&
           std::isdigit(static_cast<unsigned char>(s[i + 1]))) {
        ++i;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    }
    return i;
}

// The numbers of an answer's number as written: "4-8" is {4, 8}, "9" is {9}.
std::vector<int> number_parts(const std::string& number) {
    std::vector<int> out;
    int v = 0;
    bool any = false;
    for (char c : number) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            v = v * 10 + (c - '0');
            any = true;
        } else {
            if (any) out.push_back(v);
            v = 0;
            any = false;
        }
    }
    if (any) out.push_back(v);
    return out;
}

// The files a heading names. A bare file name beside the same name with its
// folder is one file, not two.
std::vector<std::string> files_named(const std::string& text) {
    std::vector<std::string> found;
    std::set<std::string> seen;
    for (std::sregex_iterator it(text.begin(), text.end(), file_token_re()), end; it != end; ++it) {
        std::string f = unquote(it->str());
        if (seen.insert(f).second) found.push_back(f);
    }
    std::set<std::string> bases;
    for (const auto& f : found) {
        size_t slash = f.rfind('/');
        if (slash != std::string::npos) bases.insert(f.substr(slash + 1));
    }
    std::vector<std::string> out;
    for (const auto& f : found)
        if (f.find('/') != std::string::npos || !bases.count(f)) out.push_back(f);
    return out;
}

std::map<std::string, std::string> read_aliases(const std::vector<std::string>& lines) {
    std::map<std::string, std::string> out;
    static const std::regex sep(R"(\.\s+)");
    for (const auto& line : lines) {
        if (!hydra::starts_with(line, kAliasLine)) continue;
        std::string rest = line.substr(kAliasLine.size());
        while (!rest.empty() && std::isspace(static_cast<unsigned char>(rest.back()))) rest.pop_back();
        while (!rest.empty() && rest.back() == '.') rest.pop_back();
        std::sregex_token_iterator it(rest.begin(), rest.end(), sep, -1), end;
        for (; it != end; ++it) {
            std::smatch m;
            const std::string part = it->str();
            if (std::regex_match(part, m, alias_re())) out[m[1].str()] = m[2].str();
        }
    }
    return out;
}

bool path_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '/' || c == '-';
}

// A place written with the file's short name ("T:120"), with the file put
// back. A short name the file does not define is left as written.
std::string expand_aliases(const std::string& place, const std::map<std::string, std::string>& aliases) {
    if (aliases.empty()) return place;
    std::string out;
    size_t i = 0;
    while (i < place.size()) {
        const bool starts = std::isalpha(static_cast<unsigned char>(place[i])) && (i == 0 || !path_char(place[i - 1]));
        if (starts) {
            size_t j = i;
            while (j < place.size() && std::isalpha(static_cast<unsigned char>(place[j]))) ++j;
            if (j + 1 < place.size() && place[j] == ':' && std::isdigit(static_cast<unsigned char>(place[j + 1]))) {
                auto a = aliases.find(place.substr(i, j - i));
                if (a != aliases.end()) {
                    out += a->second;
                    i = j;
                    continue;
                }
            }
            out += place.substr(i, j - i);
            i = j;
            continue;
        }
        out += place[i++];
    }
    return out;
}

// A line that could be a plain record title: not indented, not a heading, a
// fence, a table row, a list item, a "Read:" line, a bold line or an answer.
bool plain_line(const std::string& line) {
    if (hydra::trim(line).empty() || std::isspace(static_cast<unsigned char>(line[0]))) return false;
    for (std::string_view p : {"#", "```", "|", "- ", "Read:", "**"})
        if (hydra::starts_with(line, p)) return false;
    return record_answers(line).empty();
}

// A record title that is not a heading, starting at lines[i]: the title as
// written, its place, and how many lines it takes. A plain title must name
// its file in its place; a bold title may give any place a heading may.
struct Title {
    std::string text;     // as written
    std::string read_as;  // what title_place read: bold marks dropped, short names put back
    RecordPlace place;
    int takes = 1;
};

std::optional<Title> read_title(const std::vector<std::string>& lines, size_t i,
                                const std::map<std::string, std::string>& aliases) {
    const std::string& line = lines[i];
    std::smatch m;
    if (std::regex_search(line, m, bold_title_re())) {
        const std::string read_as = m[1].str() + " " + expand_aliases(m[2].str(), aliases);
        auto place = title_place(read_as);
        if (!place) return std::nullopt;
        return Title{line, read_as, *place, 1};
    }
    if (!plain_line(line)) return std::nullopt;
    if (auto tail = split_tail(line); tail && !hydra::trim(tail->rest).empty()) {
        const std::string read_as = tail->rest + " " + expand_aliases("(" + tail->inner + ")", aliases);
        auto place = title_place(read_as);
        if (place && !place->file.empty()) return Title{line, read_as, *place, 1};
    }
    if (i + 1 < lines.size() && std::regex_match(lines[i + 1], m, place_only_re())) {
        const std::string read_as = line + " " + expand_aliases(m[1].str(), aliases);
        auto place = title_place(read_as);
        if (place && !place->file.empty()) return Title{line + " " + m[1].str(), read_as, *place, 2};
    }
    return std::nullopt;
}

AuditRecord open_record(const std::string& name, int line, const std::string& title, const std::string& read_as,
                        const RecordPlace& place, const std::vector<std::string>& file_above, int level) {
    AuditRecord rec;
    rec.file = name;
    rec.line = line;
    rec.title = title;
    rec.level = level;
    rec.place = place;
    rec.names = title_names(read_as);
    if (rec.place.file.empty()) {
        // A short place takes its file from the nearest heading above that names one.
        if (file_above.size() == 1) rec.place.file = file_above[0];
        else if (file_above.size() > 1) rec.note = "the nearest heading above names more than one file";
        else rec.note = "no heading above names a file";
    }
    return rec;
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t at = 0;
    while (true) {
        size_t nl = text.find('\n', at);
        std::string line = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(std::move(line));
        if (nl == std::string::npos) break;
        at = nl + 1;
    }
    return out;
}

}  // namespace

std::vector<AnswerMark> record_answers(const std::string& line) {
    struct Mark {
        size_t start, end;
        std::string number;
        bool inline_mark;
    };
    std::vector<Mark> marks;
    int last = 0;
    size_t from = 0;
    if (hydra::starts_with(line, "Read:")) {
        from = 0;
    } else {
        size_t i = 0;
        if (hydra::starts_with(line, "- ")) i += 2;
        if (line.compare(i, 2, "**") == 0) i += 2;
        const size_t num_end = read_number(line, i);
        if (num_end == i) return {};
        size_t j = num_end;
        if (line.compare(j, 2, "**") == 0) j += 2;
        if (j >= line.size() || (line[j] != ' ' && line[j] != ':')) return {};
        const std::string number = line.substr(i, num_end - i);
        const std::vector<int> nums = number_parts(number);
        if (nums.empty() || nums[0] < 1 || nums[0] > kLastAnswer) return {};
        for (int v : nums) last = std::max(last, v);
        marks.push_back({i, j + 1, number, false});
        from = j + 1;
    }
    // Each later answer follows ". " and carries a higher number.
    size_t p = std::max<size_t>(from, 2);
    while (p < line.size()) {
        if (line[p - 2] == '.' && line[p - 1] == ' ') {
            const size_t num_end = read_number(line, p);
            if (num_end != p && num_end < line.size() && (line[num_end] == ' ' || line[num_end] == ':')) {
                const std::string number = line.substr(p, num_end - p);
                const std::vector<int> nums = number_parts(number);
                if (nums[0] > last && nums[0] <= kLastAnswer) {
                    marks.push_back({p, num_end + 1, number, true});
                    for (int v : nums) last = std::max(last, v);
                }
                p = num_end + 1;
                continue;
            }
        }
        ++p;
    }
    std::vector<AnswerMark> out;
    for (size_t k = 0; k < marks.size(); ++k) {
        const size_t stop = k + 1 < marks.size() ? marks[k + 1].start : line.size();
        out.push_back({marks[k].number, hydra::trim(std::string_view(line).substr(marks[k].end, stop - marks[k].end)),
                       marks[k].inline_mark});
    }
    return out;
}

std::string answer_body(int answer, const std::string& text) {
    const std::string_view label = answer == 9 ? "Stand-in:" : answer == 11 ? "Real:" : "";
    auto drop_stars = [](std::string t) {
        size_t a = 0;
        while (a < t.size() && t[a] == '*') ++a;
        return hydra::trim(std::string_view(t).substr(a));
    };
    std::string t = drop_stars(hydra::trim(text));
    if (!label.empty() && hydra::starts_with(t, label)) t = t.substr(label.size());
    return drop_stars(t);
}

std::optional<RecordPlace> title_place(const std::string& title) {
    const std::optional<Tail> tail = split_tail(title);
    if (!tail) return std::nullopt;
    const std::string inner = hydra::trim(tail->inner);
    const std::string whole = unquote(inner);
    std::smatch b;
    if (std::regex_match(whole, b, bare_line_re())) return RecordPlace{"", std::stoi(b[1].str())};
    const std::vector<std::string> parts = place_parts(inner);
    for (const auto& part : parts) {
        std::smatch p;
        if (std::regex_search(part, p, full_place_re())) return RecordPlace{p[1].str(), std::stoi(p[2].str())};
        if (std::regex_search(part, p, short_place_re())) return RecordPlace{"", std::stoi(p[1].str())};
    }
    // "file, name at line N": the file is one part and the line follows "at line".
    std::string file;
    for (const auto& part : parts)
        if (std::regex_match(part, file_only_re())) {
            file = part;
            break;
        }
    if (file.empty()) return std::nullopt;
    for (const auto& part : parts) {
        std::smatch a;
        if (std::regex_match(part, a, at_line_re())) return RecordPlace{file, std::stoi(a[2].str())};
    }
    return std::nullopt;
}

TitleNames title_names(const std::string& title) {
    TitleNames out;
    const std::optional<Tail> tail = split_tail(title);
    if (!tail || !title_place(title)) return out;
    const std::string inner = hydra::trim(tail->inner);
    const std::vector<std::string> parts = place_parts(inner);

    // The bracket group's parts that are not the place. A bare line number
    // is the whole group; "file, name at line N" names the test after "at".
    std::vector<std::string> tail_names;
    if (!std::regex_match(unquote(inner), bare_line_re())) {
        bool placed = false;
        for (const auto& part : parts) {
            const bool full = std::regex_search(part, full_place_re());
            const bool short_place = std::regex_search(part, short_place_re());
            if (!placed && (full || short_place)) placed = true;
            else if (!part.empty() && !full && !short_place) tail_names.push_back(part);
        }
        if (!placed) {
            tail_names.clear();
            for (const auto& part : parts) {
                std::smatch a;
                if (std::regex_match(part, a, at_line_re())) {
                    tail_names.push_back(a[1].str());
                    break;
                }
            }
        }
    }

    static const std::regex lead_number(R"(^\d+[a-z]?\.\s+)");
    static const std::regex lead_label(R"(^[A-Z]{1,4}-?\d+[a-z]?\.?\s+)");
    static const std::regex lead_bare_number(R"(^\d+\s+(?=[A-Za-z_]\w*$))");
    static const std::regex identifier(R"(^\w+$)");
    const std::string rest = unquote(tail->rest);
    std::set<std::string> seen;
    auto add = [&](const std::string& name) {
        if (!name.empty() && seen.insert(name).second) out.names.push_back(name);
    };
    for (const std::string& stripped :
         {rest, std::regex_replace(rest, lead_number, ""), std::regex_replace(rest, lead_label, ""),
          std::regex_replace(rest, lead_bare_number, "")}) {
        const std::string base = unquote(stripped);
        add(base);
        const size_t colon = base.find(": ");
        if (colon != std::string::npos) {
            // "group: name" names the test after the colon; "test_name: what it
            // checks" names it before. Both are tried; a name no test has
            // matches nothing.
            add(base.substr(colon + 2));
            const std::string head = base.substr(0, colon);
            if (std::regex_match(head, identifier)) add(head);
        }
    }
    std::set<std::string> tail_seen;
    for (const auto& name : tail_names)
        if (!seen.count(name) && tail_seen.insert(name).second) out.tail_names.push_back(name);
    return out;
}

void read_record_file(const std::string& name, const std::string& text, RecordsRead& into) {
    const std::vector<std::string> lines = split_lines(text);
    const auto aliases = read_aliases(lines);
    // The open record, as an index into into.records; -1 when none is open.
    long cur = -1;
    std::vector<std::string> file_above;
    std::optional<std::pair<int, Title>> pending;  // a title waiting for its first answer row
    std::string above;  // the nearest heading's text
    bool ended = false;  // a section heading ended the last record
    for (size_t i = 0; i < lines.size(); ++i) {
        const int n = static_cast<int>(i) + 1;
        const std::string& line = lines[i];
        std::smatch h;
        if (std::regex_match(line, h, heading_re())) {
            const std::string htext = h[2].str();
            const int level = static_cast<int>(h[1].length());
            pending.reset();
            above = htext;
            const auto place = title_place(htext);
            if (place) {
                into.records.push_back(open_record(name, n, htext, htext, *place, file_above, level));
                cur = static_cast<long>(into.records.size()) - 1;
                ended = false;
            } else {
                // A section heading ends a record from a title that is not a
                // heading, and a heading record of its level or a deeper one.
                if (cur >= 0 && (into.records[cur].level == 0 || level <= into.records[cur].level)) {
                    cur = -1;
                    ended = true;
                }
                if (std::regex_search(htext, shared_heading_re())) cur = -1;
            }
            const std::vector<std::string> named =
                place && !place->file.empty() ? std::vector<std::string>{place->file} : files_named(htext);
            if (!named.empty()) file_above = named;
            continue;
        }
        if (hydra::starts_with(line, "# ")) {
            cur = -1;
            pending.reset();
            above = line.substr(2);
            ended = false;
            file_above = files_named(line);
            continue;
        }
        if (cur < 0 || into.records[cur].level == 0) {
            if (auto title = read_title(lines, i, aliases)) {
                const int takes = title->takes;
                pending.emplace(n, std::move(*title));
                i += static_cast<size_t>(takes - 1);
                continue;
            }
        }
        const std::vector<AnswerMark> found = record_answers(line);
        if (!found.empty() && pending) {
            into.records.push_back(open_record(name, pending->first, pending->second.text, pending->second.read_as,
                                               pending->second.place, file_above, 0));
            cur = static_cast<long>(into.records.size()) - 1;
            pending.reset();
            ended = false;
        }
        bool has9 = false, has11 = false;
        for (const auto& mark : found) {
            const std::vector<int> nums = number_parts(mark.number);
            if (nums.size() > 1) {
                const bool range = mark.number.find('-') != std::string::npos;
                bool covers = false;
                for (int k : {9, 11}) {
                    if (range ? (nums.front() <= k && k <= nums.back())
                              : std::find(nums.begin(), nums.end(), k) != nums.end())
                        covers = true;
                }
                if (covers) into.unread.push_back(name + ":" + std::to_string(n) + ": " + line);
                continue;
            }
            const int k = nums[0];
            if (k != 9 && k != 11) continue;
            (k == 9 ? has9 : has11) = true;
            const std::string body = answer_body(k, mark.text);
            if (cur < 0) {
                if (std::regex_search(above, shared_heading_re()))
                    into.shared.push_back({name, n, above, k, body, kUnderShared});
                else if (ended)
                    into.shared.push_back({name, n, above, k, body, kEndedByHeading});
                else
                    into.orphans.push_back(name + ":" + std::to_string(n));
                continue;
            }
            auto& rows = k == 9 ? into.records[cur].stand_in : into.records[cur].real;
            rows.push_back({n, body});
        }
        if (has9) ++into.lines9;
        if (has11) ++into.lines11;
    }
}

std::string records_grep_pattern(int n) {
    const std::string num = std::to_string(n);
    const std::string lead = "([1-9]|1[0-" + std::to_string(kLastAnswer - 10) + "])([-/][0-9]+)*";
    return "^((- )?(\\*\\*)?(" + num + "(\\*\\*)?[ :]|" + lead + "(\\*\\*)?[ :].*\\. " + num + "[ :])" +
           "|Read:.*\\. " + num + "[ :])";
}

int records_grep_count(const Repo& repo, const std::string& commit, const std::string& folder, int n) {
    // Each line git prints is "<commit>:<path>:<count>". git grep exits 1
    // when nothing matches, which Repo::git reports as a failure; the
    // records folder holds rows of both answers.
    int total = 0;
    for (const auto& line : repo.git({"grep", "-c", "-E", records_grep_pattern(n), commit, "--", folder})) {
        const size_t colon = line.rfind(':');
        if (colon == std::string::npos) throw GitError("git grep -c printed a line with no count: " + line);
        total += std::stoi(line.substr(colon + 1));
    }
    return total;
}

RecordsRead read_records(Repo& repo, const std::string& commit, const std::string& folder) {
    RecordsRead got;
    const std::string rev = repo.resolve_commit(commit);
    for (const auto& path : repo.git({"ls-tree", "--name-only", rev, folder})) {
        if (path.empty()) continue;
        if (path.front() == '"') throw GitError("git ls-tree quoted a records path it could not print plainly: " + path);
        const size_t slash = path.rfind('/');
        read_record_file(slash == std::string::npos ? path : path.substr(slash + 1), repo.files().text(rev, path), got);
    }
    if (!got.orphans.empty()) {
        std::string msg = "answer 9 or 11 rows under no record and no shared heading:";
        for (const auto& o : got.orphans) msg += "\n" + o;
        throw RecordsError(msg);
    }
    const int grep9 = records_grep_count(repo, rev, folder, 9);
    const int grep11 = records_grep_count(repo, rev, folder, 11);
    if (got.lines9 != grep9 || got.lines11 != grep11)
        throw RecordsError("the reader found " + std::to_string(got.lines9) + " line 9 rows and " +
                           std::to_string(got.lines11) + " line 11 rows; git grep finds " + std::to_string(grep9) +
                           " and " + std::to_string(grep11));
    return got;
}

namespace {

// The commit time of each line of `path` at `commit`, by its line number in
// the file, from `git blame --line-porcelain`. In that form every line of the
// file gets a header that opens with its commit hash, its line in that commit
// and its line now, then a "committer-time" line; the file's own text comes
// after a tab, so it never looks like a header.
std::map<int, long long> blame_times(const Repo& repo, const std::string& commit, const std::string& path) {
    static const std::regex header(R"(^[0-9a-f]{40} \d+ (\d+))");
    std::map<int, long long> times;
    int line = 0;
    for (const auto& out : repo.git({"blame", "--line-porcelain", commit, "--", path})) {
        std::smatch m;
        if (std::regex_search(out, m, header)) {
            line = std::stoi(m[1].str());
        } else if (hydra::starts_with(out, "committer-time ")) {
            times[line] = std::stoll(out.substr(std::string_view("committer-time ").size()));
        }
    }
    return times;
}

}  // namespace

NewestPick pick_newest(const std::vector<AuditRecord>& records, const std::vector<std::string>& keys,
                       const Repo& repo, const std::string& commit, const std::string& folder) {
    if (keys.size() != records.size()) throw std::invalid_argument("pick_newest needs one key per record");
    NewestPick pick;
    pick.newest.assign(records.size(), "");
    pick.test_state.assign(records.size(), RecordFlag::SomethingElse);
    std::map<std::string, std::vector<size_t>> by_test;
    for (size_t i = 0; i < records.size(); ++i)
        if (!keys[i].empty()) by_test[keys[i]].push_back(i);
    std::map<std::string, std::map<int, long long>> blames;  // by records file name
    for (const auto& [key, copies] : by_test) {
        std::vector<size_t> timed;
        std::map<size_t, long long> time9;
        for (size_t i : copies)
            if (!records[i].stand_in.empty()) timed.push_back(i);
        if (copies.size() > 1) {
            ++pick.repeated;
            for (size_t i : timed) {
                const AuditRecord& r = records[i];
                auto b = blames.find(r.file);
                if (b == blames.end()) {
                    const std::string dir = hydra::ends_with(folder, "/") ? folder : folder + "/";
                    b = blames.emplace(r.file, blame_times(repo, commit, dir + r.file)).first;
                }
                long long latest = 0;
                for (const auto& row : r.stand_in) {
                    auto t = b->second.find(row.line);
                    if (t == b->second.end())
                        throw RecordsError("git blame gave no time for " + r.file + ":" + std::to_string(row.line));
                    latest = std::max(latest, t->second);
                }
                time9[i] = latest;
            }
            if (timed.size() > 1) {
                ++pick.timed_repeated;
                std::set<long long> distinct;
                for (size_t i : timed) distinct.insert(time9[i]);
                if (distinct.size() == 1) ++pick.all_tied;
            }
        }
        std::vector<size_t> newest;
        if (copies.size() > 1 && !timed.empty()) {
            long long top = 0;
            for (size_t i : timed) top = std::max(top, time9[i]);
            for (size_t i : timed)
                if (time9[i] == top) newest.push_back(i);
        } else {
            newest = copies;
        }
        RecordFlag state = RecordFlag::SomethingElse;
        for (size_t i : newest)
            if (record_flag(records[i]).flag == RecordFlag::Flagged) state = RecordFlag::Flagged;
        for (size_t i : copies) {
            const bool is_newest = std::find(newest.begin(), newest.end(), i) != newest.end();
            pick.newest[i] = !is_newest ? "no" : newest.size() > 1 ? "tie" : "yes";
            pick.test_state[i] = state;
        }
    }
    if (pick.timed_repeated != 0 && pick.all_tied == pick.timed_repeated)
        throw RecordsError("git blame gives every timed copy of each repeated test one time, so it tells no test's "
                           "copies apart (" + std::to_string(pick.timed_repeated) + " tests)");
    return pick;
}

const char* flag_word(RecordFlag flag) {
    return flag == RecordFlag::Flagged ? "flagged" : "says something else";
}

RecordVerdict record_flag(const AuditRecord& record) {
    RecordVerdict v;
    std::vector<std::string> by, unread;
    auto read_one = [&](const std::vector<RecordRow>& rows, const char* what, const char* word) {
        if (rows.empty()) {
            unread.push_back(std::string("no ") + what);
            return;
        }
        if (rows.size() > 1) {
            unread.push_back(std::string("two or more rows for ") + what);
            return;
        }
        if (hydra::starts_with_ci(rows[0].text, word)) by.push_back(what);
    };
    read_one(record.stand_in, "line 9", "none");
    read_one(record.real, "line 11", "yes");
    v.flag = by.empty() ? RecordFlag::SomethingElse : RecordFlag::Flagged;
    for (const auto& part : by) v.why += (v.why.empty() ? "" : " and ") + part;
    for (const auto& part : unread) v.why += (v.why.empty() ? "" : "; ") + part;
    return v;
}

}  // namespace precheck
