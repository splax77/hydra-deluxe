#include "handoff_scrape.h"

#include <cctype>
#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "pointers/doc_names.h"

namespace doctext {

namespace {

bool all_digits(std::string_view s) {
    for (char c : s)
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    return !s.empty();
}

// The kinds of name scrape mode looks up, as docs/agents/handoff.md sorts
// them.
enum class Kind { commit, branch, function, path };

const char* kind_word(Kind k) {
    switch (k) {
    case Kind::commit: return "commit";
    case Kind::branch: return "branch";
    case Kind::function: return "function";
    case Kind::path: return "path";
    }
    return "path";
}

// Whether `hash`, in full or cut short, names one commit in `repo`. An old
// handoff may write a short hash, so scrape mode takes one; a short hash two
// commits share names neither, and git says so.
bool names_commit(const GitRepo& repo, std::string_view hash) {
    if (hash.empty() || hash.front() == '-') return false;
    return run_git(repo.root(), {"rev-parse", "--verify", "--quiet", std::string(hash) + "^{commit}"}).exit_code == 0;
}

// Whether `repo` holds the name `t` of kind `k`.
bool found_in(const GitRepo& repo, Kind k, const std::string& t) {
    switch (k) {
    case Kind::commit: return names_commit(repo, t);
    case Kind::branch: return repo.branch_exists(t);
    case Kind::function: return repo.name_in_code(docnames::function_name(t));
    case Kind::path: {
        const std::string p = docnames::strip_line_ref(t);
        return !p.empty() && repo.path_exists_exact_case(p);
    }
    }
    return false;
}

// One name the handoff writes: the first line it is on, and the repos it is
// looked up in (the judged repo first, then any other repo a line holding it
// names).
struct Claim {
    int line = 0;
    std::vector<const GitRepo*> repos;
};

// The other repos the handoff's lines name. A line that writes a folder
// which is the top of a git work tree other than `main`'s has its names
// looked up there too, as docs/agents/handoff.md says for the hooks repo.
class OtherRepos {
public:
    explicit OtherRepos(const GitRepo& main) : main_(main) {}

    // The repo whose top folder `path` is, or null when it is none or is the
    // judged repo itself. git says which folder is a work tree's top: the
    // top is the one folder whose path inside the tree is empty.
    const GitRepo* at(std::string_view path) {
        const std::string folder = docnames::strip_line_ref(std::string(path));
        const auto known = by_path_.find(folder);
        if (known != by_path_.end()) return known->second.get();
        std::unique_ptr<GitRepo> repo;
        const GitRun prefix = run_git(folder, {"rev-parse", "--show-prefix"});
        if (prefix.exit_code == 0 && prefix.out.find_first_not_of("\r\n") == std::string::npos) {
            try {
                repo = std::make_unique<GitRepo>(folder);
            } catch (const RepoError&) {
                // git answered the first question but not the second; the
                // folder is then judged as no repo.
            }
            if (repo && repo->root() == main_.root()) repo.reset();
        }
        const GitRepo* p = repo.get();
        by_path_.emplace(folder, std::move(repo));
        return p;
    }

private:
    const GitRepo& main_;
    std::map<std::string, std::unique_ptr<GitRepo>> by_path_;
};

// The subjects of the commits that touched `path` since the start of `since`,
// newest first, on the checkout's HEAD and on main. Main is read too because
// a checkout that has fallen behind main would miss its changes. The day
// starts at midnight, so a change made on the day the handoff was written
// counts: the session then reads the file again rather than trust it.
std::vector<std::string> changes_since(const GitRepo& repo, const std::string& path, std::string_view since) {
    const GitRun r = run_git(repo.root(), {"log", "--since=" + std::string(since) + " 00:00:00", "--format=%s",
                                           "HEAD", "--branches=main", "--", path});
    if (r.exit_code != 0) throw RepoError("git log failed in " + repo.root() + " for " + path + ": " + r.err);
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < r.out.size()) {
        std::size_t nl = r.out.find('\n', at);
        if (nl == std::string::npos) nl = r.out.size();
        std::string line = r.out.substr(at, nl - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") != std::string::npos) out.push_back(std::move(line));
        at = nl + 1;
    }
    return out;
}

void print_section(std::ostream& out, const std::string& title, const std::vector<std::string>& lines) {
    out << title << "\n";
    if (lines.empty()) out << "  (none)\n";
    for (const std::string& l : lines) out << "  " << l << "\n";
}

}  // namespace

bool is_iso_date(std::string_view s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    if (!all_digits(s.substr(0, 4)) || !all_digits(s.substr(5, 2)) || !all_digits(s.substr(8, 2))) return false;
    const int year = std::stoi(std::string(s.substr(0, 4)));
    const int month = std::stoi(std::string(s.substr(5, 2)));
    const int day = std::stoi(std::string(s.substr(8, 2)));
    if (year < 1 || month < 1 || month > 12 || day < 1) return false;
    static constexpr int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    const int last = month == 2 && leap ? 29 : kDays[month - 1];
    return day <= last;
}

std::string date_from_file_name(std::string_view path) {
    const std::size_t sep = path.find_last_of("/\\");
    const std::string_view name = sep == std::string_view::npos ? path : path.substr(sep + 1);
    if (name.size() < 10 || !is_iso_date(name.substr(0, 10))) return {};
    // The date is the name's first part, so what follows it starts a new one.
    if (name.size() > 10 && name[10] != '-') return {};
    return std::string(name.substr(0, 10));
}

int check_scrape(std::string_view markdown, const GitRepo& repo, std::string_view since, std::ostream& out) {
    // The names are the document checkers' one tokeniser's.
    const std::vector<docnames::DocName> tokens = docnames::doc_names(std::string(markdown));

    // The other repos each line names, from the absolute paths on it.
    OtherRepos others(repo);
    std::map<int, std::vector<const GitRepo*>> line_repos;
    for (const docnames::DocName& t : tokens) {
        if (!docnames::is_absolute(docnames::strip_line_ref(t.text))) continue;
        if (const GitRepo* other = others.at(t.text)) {
            std::vector<const GitRepo*>& on_line = line_repos[t.line];
            bool listed = false;
            for (const GitRepo* r : on_line) listed = listed || r == other;
            if (!listed) on_line.push_back(other);
        }
    }

    // Each name once, in the order the handoff first writes it.
    std::vector<std::string> order;
    std::map<std::string, Claim> claims;
    for (const docnames::DocName& t : tokens) {
        auto [it, added] = claims.try_emplace(t.text);
        Claim& c = it->second;
        if (added) {
            order.push_back(t.text);
            c.line = t.line;
            c.repos.push_back(&repo);
        }
        const auto extra = line_repos.find(t.line);
        if (extra == line_repos.end()) continue;
        for (const GitRepo* r : extra->second) {
            bool listed = false;
            for (const GitRepo* have : c.repos) listed = listed || have == r;
            if (!listed) c.repos.push_back(r);
        }
    }

    std::vector<std::string> exists, missing, changed;
    std::set<std::pair<std::string, std::string>> change_checked;
    for (const std::string& t : order) {
        const Claim& c = claims.at(t);
        Kind kind = Kind::path;
        if (docnames::is_commit(t)) {
            kind = Kind::commit;
        } else {
            bool branch = false;
            for (const GitRepo* r : c.repos) branch = branch || r->branch_exists(t);
            const docnames::Shape s = docnames::shape(t);
            if (branch || s == docnames::Shape::Branch) {
                kind = Kind::branch;
            } else {
                // Prose in backticks has no shape and is not a claim.
                if (s == docnames::Shape::Prose) continue;
                kind = s == docnames::Shape::Commit     ? Kind::commit
                       : s == docnames::Shape::Function ? Kind::function
                                                        : Kind::path;
            }
        }

        const GitRepo* where = nullptr;
        for (const GitRepo* r : c.repos)
            if (found_in(*r, kind, t)) {
                where = r;
                break;
            }
        const std::string at_line = t + "  line " + std::to_string(c.line) + ": " + kind_word(kind);
        if (!where) {
            missing.push_back(at_line + " not found");
            continue;
        }
        exists.push_back(where == &repo ? at_line : at_line + " (in " + where->root() + ")");

        // A change is looked for on a path inside the repo that holds it.
        // A path from a drive root names a file outside any one repo's
        // tree as written, and a function or commit names no one file.
        if (kind != Kind::path) continue;
        std::string rel = docnames::strip_line_ref(t);
        if (docnames::is_absolute(rel)) continue;
        for (char& ch : rel)
            if (ch == '\\') ch = '/';
        if (!change_checked.insert({where->root(), rel}).second) continue;
        const std::vector<std::string> subjects = changes_since(*where, rel, since);
        if (subjects.empty()) continue;
        changed.push_back(rel + (where == &repo ? "" : " (in " + where->root() + ")") + ": newest \"" +
                          subjects.front() + "\", " + std::to_string(subjects.size()) + " in all");
    }

    const std::string since_s(since);
    print_section(out, "EXISTS", exists);
    print_section(out, "MISSING", missing);
    print_section(out, "CHANGED SINCE " + since_s, changed);
    out << "checked " << exists.size() + missing.size() << " claims: " << exists.size() << " exist, "
        << missing.size() << " missing, " << changed.size() << " changed since " << since_s << "\n";
    return missing.empty() ? 0 : 1;
}

}  // namespace doctext
