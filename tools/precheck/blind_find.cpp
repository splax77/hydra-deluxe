#include "blind_find.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blind_formats.h"
#include "blind_grade.h"
#include "code_mask.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "definitions.h"
#include "git_text.h"
#include "range.h"

namespace precheck {

namespace {

constexpr const char* kCodePrefix = "code/";

// The label of the forms file's form for a seam wrapper object
// (tools/blind_copy/seam_patterns.txt). Such a line's kind word is the
// wrapper's type, read from the form's own match.
constexpr const char* kWrapperLabel = "seam wrapper object";

// seams.tsv's test_case word for a test that is not a test case.
constexpr const char* kNotTestCaseWord = "no";

// file_kinds.tsv's suffix for a file name with none.
constexpr const char* kNoSuffix = "(no suffix)";

// The folders of the copy whose files are graded, and the ones the coverage
// table reads its declarations and its names from.
const std::vector<std::string>& graded_folders() {
    static const std::vector<std::string> folders{"tests", "tools"};
    return folders;
}
constexpr const char* kDeclaringFolder = "src";
constexpr const char* kNamingFolder = "tests";

// Each run of word characters (definitions.h, word_char) of `text`, in order.
std::vector<std::string> word_runs(const std::string& text) {
    std::vector<std::string> out;
    for (size_t i = 0; i < text.size();) {
        if (!word_char(text[i])) {
            ++i;
            continue;
        }
        size_t e = i;
        while (e < text.size() && word_char(text[e])) ++e;
        out.push_back(text.substr(i, e - i));
        i = e;
    }
    return out;
}

// The suffix of a file name as file_kinds.tsv shows it: from its last ".",
// lower case, where dots that lead the name start no suffix; kNoSuffix when
// it has none.
std::string suffix_of(const std::string& name) {
    const size_t lead = name.find_first_not_of('.');
    const size_t dot = name.rfind('.');
    if (lead == std::string::npos || dot == std::string::npos || dot <= lead) return kNoSuffix;
    std::string ext = name.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

// A repo path's file kind: its folder and its suffix.
std::string file_kind(const std::string& path) {
    const size_t slash = path.rfind('/');
    const std::string folder = slash == std::string::npos ? std::string() : path.substr(0, slash);
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    return folder + " " + suffix_of(name);
}

// A copy path as the tables cite it, without its leading "code/".
std::string shown(const std::string& copy_path) {
    return hydra::starts_with(copy_path, kCodePrefix) ? copy_path.substr(std::char_traits<char>::length(kCodePrefix))
                                                      : copy_path;
}

// Each copy file's lines (split_lines), read once, by copy path.
class CopyLines {
public:
    explicit CopyLines(const std::string& copy) : copy_(copy) {}

    const std::string& text(const std::string& copy_path) {
        auto it = texts_.find(copy_path);
        if (it == texts_.end()) {
            const std::optional<std::string> real = copy_file(copy_, copy_path);
            if (!real || !hydra::file_exists_utf8(*real))
                throw std::invalid_argument("a file is not in the copy: " + copy_path);
            it = texts_.emplace(copy_path, hydra::read_file_text(*real)).first;
        }
        return it->second;
    }

    const std::vector<std::string>& lines(const std::string& copy_path) {
        auto it = lines_.find(copy_path);
        if (it == lines_.end()) it = lines_.emplace(copy_path, split_lines(text(copy_path))).first;
        return it->second;
    }

    // Line `n` (from 1) of the file.
    const std::string& line(const std::string& copy_path, int n) {
        const std::vector<std::string>& all = lines(copy_path);
        if (n < 1 || static_cast<size_t>(n) > all.size())
            throw std::invalid_argument("the copy's " + copy_path + " has no line " + std::to_string(n));
        return all[static_cast<size_t>(n) - 1];
    }

    // The file's lines with comments and the inside of strings blanked
    // (code_mask.h).
    std::vector<std::string> masked_lines(const std::string& copy_path) {
        const std::optional<std::string> masked = code_mask(text(copy_path), copy_path);
        if (!masked) throw std::invalid_argument("code_mask does not read " + copy_path);
        return split_lines(*masked);
    }

private:
    std::string copy_;
    std::map<std::string, std::string> texts_;
    std::map<std::string, std::vector<std::string>> lines_;
};

// The kind word of the hit line `line` the forms `labels` find: its first
// hook word (hook_word_in); else, for a wrapper line, the first word of the
// wrapper form's match past a leading "const"; else the first label.
std::string kind_word(const std::string& line, const std::vector<std::string>& labels,
                      const std::vector<SeamForm>& forms) {
    if (const auto hook = hook_word_in(line)) return hook->second;
    if (std::find(labels.begin(), labels.end(), kWrapperLabel) != labels.end()) {
        const auto form = std::find_if(forms.begin(), forms.end(),
                                       [](const SeamForm& f) { return f.label == kWrapperLabel; });
        std::smatch m;
        if (form == forms.end() || !std::regex_search(line, m, form->regex))
            throw std::runtime_error("the wrapper form does not match its own hit line: " + line);
        std::vector<std::string> words = word_runs(m[0].str());
        if (!words.empty() && words.front() == "const") words.erase(words.begin());
        if (words.empty()) throw std::runtime_error("the wrapper form's match names no type: " + line);
        return words.front();
    }
    if (labels.empty()) throw std::runtime_error("a seam hit has no form label: " + line);
    return labels.front();
}

std::string joined_labels(const std::vector<std::string>& labels) {
    std::string out;
    for (const std::string& l : labels) out += (out.empty() ? "" : ", ") + l;
    return out;
}

// One file_kinds.tsv row's counts.
struct KindCount {
    std::string state;
    long long files = 0;
    long long no_test = 0;
    long long tests = 0;
    long long hits = 0;
};

// The coverage table: each seam name a src/ header declares as a call and a
// tests/ C++ file names, by name in byte order.
Table coverage_table(const std::string& copy, CopyLines& lines, const std::set<std::pair<std::string, int>>& hits) {
    static const std::regex called(R"(\b\w+(?=\s*\())");
    std::map<std::string, std::string> declared;
    for (const std::string& path : copy_files_under(copy, kDeclaringFolder)) {
        if (!is_cpp(path) || is_cpp_implementation(path)) continue;
        const std::vector<std::string> code = lines.masked_lines(kCodePrefix + path);
        for (size_t i = 0; i < code.size(); ++i)
            for (std::sregex_iterator it(code[i].begin(), code[i].end(), called), end; it != end; ++it)
                if (is_hook_word(it->str())) declared.emplace(it->str(), path + ":" + std::to_string(i + 1));
    }
    std::map<std::string, std::vector<std::string>> named;
    for (const std::string& path : copy_files_under(copy, kNamingFolder)) {
        if (!seam_finder_reads(path)) continue;
        const std::vector<std::string> code = lines.masked_lines(kCodePrefix + path);
        for (size_t i = 0; i < code.size(); ++i) {
            std::set<std::string> words;
            for (std::string& w : word_runs(code[i]))
                if (declared.count(w)) words.insert(std::move(w));
            for (const std::string& w : words) named[w].push_back(path + ":" + std::to_string(i + 1));
        }
    }
    std::set<std::string> hit_words;
    for (const auto& [path, n] : hits)
        for (std::string& w : word_runs(lines.line(path, n))) hit_words.insert(std::move(w));
    Table t;
    t.columns = {"name", "state", "declared_at", "named_at"};
    for (const auto& [name, places] : named) {
        std::string at;
        for (const std::string& p : places) at += (at.empty() ? "" : ", ") + p;
        t.rows.push_back({name, hit_words.count(name) ? "covered" : "uncovered", declared.at(name), at});
    }
    return t;
}

}  // namespace

FoundSeams find_copy_seams(const std::string& copy, const std::vector<SeamForm>& forms) {
    CopyLines lines(copy);
    FoundSeams found;
    found.seams.columns = {"test", "test_file", "test_line", "test_case", "hit_file", "hit_line", "patterns", "kind"};
    std::set<std::pair<std::string, int>> hit_lines;  // copy path, line
    std::map<std::string, KindCount> kinds;
    std::vector<std::string> skipped;
    for (const std::string& folder : graded_folders()) {
        for (const std::string& path : copy_files_under(copy, folder)) {
            if (!seam_finder_reads(path)) {
                skipped.push_back(path);
                continue;
            }
            const std::string copy_path = kCodePrefix + path;
            const long long last = std::max<long long>(1, static_cast<long long>(lines.lines(copy_path).size()));
            GradeResult result;
            try {
                result = own_seams(copy, {SliceRange{copy_path, 1, last}}, forms);
            } catch (const std::exception& e) {
                throw std::runtime_error("own_seams failed on " + copy_path + ": " + e.what());
            }
            long long tests = 0;
            for (const GradedTest& t : result.tests)
                if (t.listed) ++tests;
            for (const GradedHit& h : result.hits) {
                std::vector<std::string> row;
                row.push_back(test_label(result, h.test));
                if (h.test < 0) {
                    for (int cell = 0; cell < 3; ++cell) row.emplace_back();  // test_file, test_line, test_case
                } else {
                    const GradedTest& t = result.tests[static_cast<size_t>(h.test)];
                    row.push_back(shown(t.path));
                    row.push_back(std::to_string(t.test.first_line));
                    row.push_back(t.test_case ? kTestCaseWord : kNotTestCaseWord);
                }
                row.push_back(shown(h.path));
                row.push_back(std::to_string(h.line));
                row.push_back(joined_labels(h.labels));
                row.push_back(kind_word(lines.line(h.path, h.line), h.labels, forms) + " (" + shown(h.path) + ")");
                found.seams.rows.push_back(std::move(row));
                hit_lines.emplace(h.path, h.line);
            }
            KindCount& k = kinds.try_emplace(file_kind(path), KindCount{kReadState}).first->second;
            ++k.files;
            if (tests == 0) ++k.no_test;
            k.tests += tests;
            k.hits += static_cast<long long>(result.hits.size());
        }
    }
    for (const std::string& path : skipped) ++kinds.try_emplace(file_kind(path), KindCount{kSkippedState}).first->second.files;

    found.coverage = coverage_table(copy, lines, hit_lines);
    found.file_kinds.columns = {"file_kind", "state", "files", "no_test", "tests", "hits"};
    for (const auto& [name, k] : kinds) {
        if (k.state == kSkippedState)
            found.file_kinds.rows.push_back({name, k.state, std::to_string(k.files), "", "", ""});
        else
            found.file_kinds.rows.push_back({name, k.state, std::to_string(k.files), std::to_string(k.no_test),
                                             std::to_string(k.tests), std::to_string(k.hits)});
    }
    return found;
}

}  // namespace precheck
