#include "pointers/cites.h"

#include <cctype>
#include <cstring>

#include "core/winstr.h"
#include "precheck/git_text.h"

namespace pointers {

namespace {

// The folder handoffs live in, as its two parts below the repo root. A path
// to a handoff may be written with either slash between them, so the scan
// looks for the folder's own name and checks the part before it.
const char kDocsPart[] = "docs";
const char kHandoffsPart[] = "handoffs";

// The folders, below the repo root, whose pages quote people word for word:
// the session cards and the rulings pages.
const char* const kQuotingFolders[] = {"docs/sessions/", "docs/agents/rulings/"};

// The bytes that end a path written in a line: a space of any kind, a quote
// or backtick around it, or a bracket that closes around it.
const char kPathEnds[] = " \t\r\n\f\v`'\")]";

// The punctuation that ends a sentence, which a path at the end of one picks
// up and does not own.
const char kSentenceEnds[] = ".,;:";

bool is_sep(char c) { return c == '/' || c == '\\'; }

bool is_digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

// The start of a handoff's file name: its date, year-month-day, then the dash
// before the rest of the name. Each '0' stands for one digit.
const char kDatedStart[] = "0000-00-00-";

// The length of the dated start at `at` in `s`, or 0 when none is there.
size_t dated_name_at(const std::string& s, size_t at) {
    const size_t n = sizeof(kDatedStart) - 1;
    if (at + n > s.size()) return 0;
    for (size_t i = 0; i < n; ++i) {
        const char want = kDatedStart[i];
        if (want == '0' ? !is_digit(s[at + i]) : s[at + i] != want) return 0;
    }
    return n;
}

std::string slashes(std::string s) {
    for (char& c : s)
        if (c == '\\') c = '/';
    return s;
}

// The lines of a text, each without its line feed or the carriage return
// just before it.
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t stop = text.find('\n', at);
        if (stop == std::string::npos) stop = text.size();
        std::string line = text.substr(at, stop - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(std::move(line));
        at = stop + 1;
    }
    return out;
}

}  // namespace

bool in_quotes(const std::string& line, size_t column) {
    size_t quotes = 0;
    const size_t stop = column < line.size() ? column : line.size();
    for (size_t i = 0; i < stop; ++i)
        if (line[i] == '"') ++quotes;
    return quotes % 2 == 1;
}

bool quotes_people(const std::string& shown) {
    const std::string s = slashes(shown);
    for (const char* f : kQuotingFolders)
        if (s.compare(0, std::strlen(f), f) == 0) return true;
    return false;
}

std::vector<std::string> handoff_paths(const std::string& line, bool quotes_people) {
    std::vector<std::string> out;
    const size_t docs_len = sizeof(kDocsPart) - 1;
    const size_t handoffs_len = sizeof(kHandoffsPart) - 1;
    size_t from = 0;
    while (true) {
        const size_t h = line.find(kHandoffsPart, from);
        if (h == std::string::npos) break;
        from = h + 1;
        // "docs", a slash, "handoffs", a slash, then the dated name.
        if (h < docs_len + 1 || !is_sep(line[h - 1])) continue;
        const size_t start = h - docs_len - 1;
        if (line.compare(start, docs_len, kDocsPart) != 0) continue;
        const size_t sep = h + handoffs_len;
        if (sep >= line.size() || !is_sep(line[sep])) continue;
        const size_t dated = dated_name_at(line, sep + 1);
        if (!dated) continue;
        size_t end = line.find_first_of(kPathEnds, sep + 1 + dated);
        if (end == std::string::npos) end = line.size();
        from = end;
        if (quotes_people && in_quotes(line, start)) continue;
        std::string path = line.substr(start, end - start);
        const size_t keep = path.find_last_not_of(kSentenceEnds);
        path.resize(keep == std::string::npos ? 0 : keep + 1);
        out.push_back(std::move(path));
    }
    return out;
}

std::string cite_line(const std::string& shown, int line, const std::string& path) {
    return shown + ":" + std::to_string(line) + ": " + path + " (cites a handoff)";
}

std::vector<std::string> handoff_cites(const std::string& repo_root,
                                       const std::vector<std::pair<std::string, std::string>>& outside_pages) {
    std::vector<std::string> cites;
    // git grep finds the lines that hold the folder's name, and handoff_paths
    // alone decides which of them name a dated handoff. -z keeps each file's
    // name as stored and puts a NUL after it and after the line number.
    const std::string handoffs_folder = std::string(kDocsPart) + "/" + kHandoffsPart + "/";
    precheck::ChildProcess git({"git", "-C", repo_root, "grep", "-z", "-n", "-I", "-F", "-e", kHandoffsPart, "--",
                                ".", ":!" + handoffs_folder});
    git.close_stdin();
    const std::string out = git.read_all();
    std::string err;
    const int code = git.wait(err);
    if (code != 0 && code != 1)  // 1 is git grep's "nothing found"
        throw precheck::GitError("git grep failed in " + repo_root + ": " + err);
    for (const std::string& hit : split_lines(out)) {
        const size_t name_end = hit.find('\0');
        if (name_end == std::string::npos) continue;
        const size_t number_end = hit.find('\0', name_end + 1);
        if (number_end == std::string::npos) continue;
        const std::string shown = hit.substr(0, name_end);
        const int n = std::stoi(hit.substr(name_end + 1, number_end - name_end - 1));
        const bool quoting = quotes_people(shown);
        for (const std::string& path : handoff_paths(hit.substr(number_end + 1), quoting))
            cites.push_back(cite_line(shown, n, path));
    }
    for (const auto& [shown, full] : outside_pages) {
        const std::vector<std::string> lines = split_lines(hydra::read_file_text(full));
        for (size_t i = 0; i < lines.size(); ++i)
            for (const std::string& path : handoff_paths(lines[i], false))
                cites.push_back(cite_line(shown, static_cast<int>(i + 1), path));
    }
    return cites;
}

}  // namespace pointers
