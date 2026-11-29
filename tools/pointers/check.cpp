#include "pointers/check.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

#include "core/strutil.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "json.hpp"
#include "pointers/cites.h"
#include "pointers/doc_names.h"
#include "pointers/judge.h"
#include "precheck/git_text.h"

namespace pointers {

const char kMemoryDefault[] = "C:\\Users\\Patrick\\.claude\\projects\\C--Users-Patrick-Downloads-Hydra-hydra-test\\memory";
const char kGatesDefault[] = "C:\\Users\\Patrick\\.claude\\gates";

namespace {

namespace fs = std::filesystem;

const char kProgram[] = "hydra_pointers";
const char kUsage[] = "usage: hydra_pointers [--memory <folder>] [--gates <folder>] [--repo <root>] [--rev <commit> [--since <commit>]] [--session-start]";

// The pages the checker reads, below the repo root.
const char kTopPage[] = "CLAUDE.md";
const char kAgentsFolder[] = "docs\\agents";
// The rulings pages' folder, below docs/agents/.
const char kRulingsFolder[] = "rulings";
const char kPageExtension[] = ".md";

// The line a memory note ends with, which names its session cards.
const char kSessionsLine[] = "Sessions:";

// The hook event the session-start reply answers.
const char kHookEvent[] = "SessionStart";

// A path in the form Windows writes it: "\" between its parts and none at
// its end, so two spellings of one folder compare and join alike.
std::string windows_form(std::string p) {
    for (char& c : p)
        if (c == '/') c = '\\';
    return hydra::trim_trailing_separators(p);
}

// The path made absolute against the current folder, in windows_form.
std::string absolute_form(const std::string& p) {
    const fs::path full = fs::absolute(hydra::os_path(p)).lexically_normal();
    return windows_form(hydra::wide_to_utf8(full.wstring()));
}

using hydra::ends_with;
using hydra::starts_with;

// A folder's entries, sorted by name.
std::vector<hydra::DirEntry> sorted_entries(const std::string& folder) {
    std::vector<hydra::DirEntry> entries = hydra::list_dir(folder);
    std::sort(entries.begin(), entries.end(),
              [](const hydra::DirEntry& a, const hydra::DirEntry& b) { return a.name < b.name; });
    return entries;
}

// The .md pages of `folder` and of every folder below it: the folder's own
// pages by name, then each subfolder by name. `rel` is the folder's path
// below the repo root.
void walk_pages(const std::string& folder, const std::string& rel, std::vector<Page>& out) {
    const std::vector<hydra::DirEntry> entries = sorted_entries(folder);
    const std::string rulings = std::string(kAgentsFolder) + "\\" + kRulingsFolder;
    for (const hydra::DirEntry& e : entries) {
        if (e.is_dir || !ends_with(e.name, kPageExtension)) continue;
        Page p;
        p.shown = rel + "\\" + e.name;
        p.full = hydra::join_folder(folder, e.name);
        p.in_repo = true;
        p.ruling = rel == rulings || starts_with(rel, rulings + "\\");
        out.push_back(std::move(p));
    }
    for (const hydra::DirEntry& e : entries)
        if (e.is_dir) walk_pages(hydra::join_folder(folder, e.name), rel + "\\" + e.name, out);
}

// The parts of a "/"-separated path.
std::vector<std::string> path_parts(const std::string& p) {
    std::vector<std::string> out;
    size_t at = 0;
    while (true) {
        const size_t stop = p.find('/', at);
        out.push_back(p.substr(at, stop == std::string::npos ? std::string::npos : stop - at));
        if (stop == std::string::npos) return out;
        at = stop + 1;
    }
}

// The .md pages a commit holds below docs/agents/, in walk_pages' order: a
// folder's own pages by name, then each subfolder by name.
void commit_pages(const std::string& repo_root, const Commit& commit, std::vector<Page>& out) {
    std::string prefix = kAgentsFolder;
    for (char& c : prefix)
        if (c == '\\') c = '/';
    prefix += "/";
    std::vector<std::vector<std::string>> found;
    for (const std::string& f : commit.file_paths)
        if (starts_with(f, prefix) && ends_with(f, kPageExtension)) found.push_back(path_parts(f));
    std::sort(found.begin(), found.end(), [](const std::vector<std::string>& a, const std::vector<std::string>& b) {
        for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
            const bool a_file = i + 1 == a.size(), b_file = i + 1 == b.size();
            if (a_file != b_file) return a_file;
            if (a[i] != b[i]) return a[i] < b[i];
        }
        return a.size() < b.size();
    });
    const std::string rulings = std::string(kAgentsFolder) + "\\" + kRulingsFolder;
    for (const std::vector<std::string>& parts : found) {
        std::string shown, stored;
        for (const std::string& part : parts) {
            shown += (shown.empty() ? "" : "\\") + part;
            stored += (stored.empty() ? "" : "/") + part;
        }
        const std::string rel = shown.substr(0, shown.find_last_of('\\'));
        Page p;
        p.shown = shown;
        p.full = hydra::join_folder(repo_root, shown);
        p.in_repo = true;
        p.ruling = rel == rulings || starts_with(rel, rulings + "\\");
        p.stored = stored;
        out.push_back(std::move(p));
    }
}

bool is_sessions_line(const std::string& line) {
    const size_t first = line.find_first_not_of(" \t\f\v");
    return first != std::string::npos && line.compare(first, sizeof(kSessionsLine) - 1, kSessionsLine) == 0;
}

// The words of a line, split at spaces and tabs.
std::vector<std::string> words(const std::string& line) {
    std::vector<std::string> out;
    size_t at = 0;
    while ((at = line.find_first_not_of(" \t", at)) != std::string::npos) {
        const size_t stop = line.find_first_of(" \t", at);
        out.push_back(line.substr(at, stop == std::string::npos ? std::string::npos : stop - at));
        at = stop;
    }
    return out;
}

// A remote URL's "owner/name": its last two parts, with a "host:" written as
// one more part and ".git" off its end.
std::string remote_slug(std::string url) {
    if (ends_with(url, ".git")) url.resize(url.size() - 4);
    for (char& c : url)
        if (c == ':') c = '/';
    const size_t last = url.rfind('/');
    if (last == std::string::npos || last == 0) return url;
    const size_t before = url.rfind('/', last - 1);
    return before == std::string::npos ? url : url.substr(before + 1);
}

// The ref names of one repo, added to `out`.
void add_refs(const precheck::Repo& repo, std::set<std::string>& out) {
    const char heads[] = "refs/heads/";
    const char remotes[] = "refs/remotes/";
    for (const std::string& ref : repo.git({"for-each-ref", "--format=%(refname)", heads, remotes})) {
        std::string short_name;
        if (starts_with(ref, heads))
            short_name = ref.substr(sizeof(heads) - 1);
        else if (starts_with(ref, remotes))
            short_name = ref.substr(sizeof(remotes) - 1);
        else
            continue;
        // "origin/HEAD" names the remote's default branch, not a branch.
        if (!short_name.empty() && !ends_with(short_name, "/HEAD")) out.insert(short_name);
    }
    // Each line is "<remote>\t<url> (fetch)" or "(push)".
    for (const std::string& line : repo.git({"remote", "-v"})) {
        const std::vector<std::string> w = words(line);
        if (w.size() >= 2) out.insert(remote_slug(w[1]));
    }
}

std::string join_lines(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += l + "\n";
    return out;
}

// One hook reply as a JSON line, every character past ASCII escaped and any
// byte that is not UTF-8 replaced.
std::string json_line(const nlohmann::json& j) {
    return j.dump(-1, ' ', true, nlohmann::json::error_handler_t::replace) + "\n";
}

struct Args {
    std::string memory = kMemoryDefault;
    std::string gates = kGatesDefault;
    std::optional<std::string> repo;
    std::optional<std::string> rev;
    std::optional<std::string> since;
    bool session_start = false;
    bool help = false;
};

// The arguments, or std::invalid_argument naming the one that is wrong.
Args parse(const std::vector<std::string>& args) {
    Args a;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--session-start") {
            a.session_start = true;
            continue;
        }
        if (arg == "-h" || arg == "--help") {
            a.help = true;
            continue;
        }
        bool matched = false;
        for (const char* flag : {"--memory", "--gates", "--repo", "--rev", "--since"}) {
            const std::string f(flag);
            std::optional<std::string> value;
            if (arg == f) {
                if (i + 1 >= args.size()) throw std::invalid_argument("argument " + f + ": expected one argument");
                value = args[++i];
            } else if (starts_with(arg, f + "=")) {
                value = arg.substr(f.size() + 1);
            } else {
                continue;
            }
            matched = true;
            if (f == "--repo")
                a.repo = *value;
            else if (f == "--rev")
                a.rev = *value;
            else if (f == "--since")
                a.since = *value;
            else if (f == "--memory")
                a.memory = *value;
            else
                a.gates = *value;
            break;
        }
        if (!matched) throw std::invalid_argument(hydra::unknown_option_line(arg));
    }
    if (a.since && !a.rev) throw std::invalid_argument("argument --since: needs --rev");
    if (a.session_start && (a.rev || a.since))
        throw std::invalid_argument("argument --session-start: not allowed with --rev or --since");
    if ((a.rev && a.rev->empty()) || (a.since && a.since->empty()))
        throw std::invalid_argument("argument --rev or --since: expected a commit");
    return a;
}

// The repo root, after checking the two folders, or std::invalid_argument
// naming what is wrong.
std::string folders(const Args& a, const std::string& exe_folder) {
    if (!hydra::is_directory_utf8(a.memory)) throw std::invalid_argument("--memory is not a folder: " + a.memory);
    if (!hydra::is_directory_utf8(a.gates)) throw std::invalid_argument("--gates is not a folder: " + a.gates);
    std::string root;
    try {
        root = a.repo ? *a.repo : precheck::Repo(exe_folder).root();
    } catch (const precheck::GitError&) {
        throw std::invalid_argument("not a git repo: " + exe_folder);
    }
    if (root.empty() || !hydra::is_directory_utf8(root)) throw std::invalid_argument("not a git repo: " + root);
    try {
        precheck::Repo probe(root);
    } catch (const precheck::GitError&) {
        throw std::invalid_argument("not a git repo: " + root);
    }
    return absolute_form(root);
}

}  // namespace

std::vector<Page> documents(const std::string& repo_root_in, const std::string& memory_in, const Commit* commit) {
    const std::string repo_root = windows_form(repo_root_in);
    const std::string memory = windows_form(memory_in);
    std::vector<Page> docs;
    Page top;
    top.shown = kTopPage;
    top.full = hydra::join_folder(repo_root, kTopPage);
    top.in_repo = true;
    if (commit) {
        top.stored = kTopPage;
        if (commit->file_paths.count(kTopPage)) docs.push_back(top);
        commit_pages(repo_root, *commit, docs);
    } else {
        if (hydra::file_exists_utf8(top.full) && !hydra::is_directory_utf8(top.full)) docs.push_back(top);
        walk_pages(hydra::join_folder(repo_root, kAgentsFolder), kAgentsFolder, docs);
    }
    const size_t cut = memory.find_last_of('\\');
    const std::string memory_name = cut == std::string::npos ? memory : memory.substr(cut + 1);
    for (const hydra::DirEntry& e : sorted_entries(memory)) {
        if (e.is_dir || !ends_with(e.name, kPageExtension)) continue;
        Page p;
        p.shown = memory_name + "\\" + e.name;
        p.full = hydra::join_folder(memory, e.name);
        p.in_repo = inside(repo_root, p.full);
        docs.push_back(std::move(p));
    }
    return docs;
}

std::set<std::string> ref_names(const std::string& repo_root, const std::string& hooks_root) {
    std::set<std::string> refs;
    add_refs(precheck::Repo(repo_root), refs);
    std::optional<precheck::Repo> hooks;
    try {
        hooks.emplace(hooks_root);
    } catch (const precheck::GitError&) {
        // Not in a git repo, so it has no branches and no remotes.
    }
    if (hooks) add_refs(*hooks, refs);
    return refs;
}

Findings check(const std::string& repo_root_in, const std::string& memory, const std::string& gates,
               const std::string& rev) {
    const std::string repo_root = windows_form(repo_root_in);
    std::optional<Commit> commit;
    if (!rev.empty()) commit = read_commit(repo_root, rev);
    const std::string hash = commit ? commit->hash : "";
    Judge judge(Places{repo_root, windows_form(gates), commit});
    const std::set<std::string> refs = ref_names(repo_root, judge.hooks_root());
    const std::vector<Page> pages = documents(repo_root, memory, commit ? &*commit : nullptr);
    std::optional<precheck::CatFileBatch> stored_files;
    if (commit) stored_files.emplace(repo_root);
    Findings f;
    // The verdict depends only on the pointer and the page's folder, so it is
    // asked once; the fallback depends on the line, so it is asked per line.
    std::map<std::pair<std::string, std::string>, std::optional<std::string>> verdicts;
    for (const Page& page : pages) {
        const std::string text =
            page.stored.empty() ? hydra::read_file_text(page.full) : stored_files->text(hash, page.stored);
        const std::vector<std::string> lines = precheck::split_lines(text);
        const std::string folder = hydra::parent_folder(page.full);
        for (const docnames::DocName& name : docnames::doc_names(text)) {
            if (name.line < 1 || static_cast<size_t>(name.line) > lines.size()) continue;
            const std::string& line = lines[static_cast<size_t>(name.line) - 1];
            if (is_sessions_line(line) || !docnames::names_file(name.text, refs)) continue;
            if (page.ruling && in_quotes(line, name.column)) continue;
            ++f.checked;
            const auto key = std::make_pair(name.text, folder);
            auto it = verdicts.find(key);
            if (it == verdicts.end()) it = verdicts.emplace(key, judge.judge(name.text, folder)).first;
            if (it->second && !judge.has_fallback(name.text, line)) {
                const std::string rest = name.text + " (" + *it->second + ")";
                f.broken.push_back(page.shown + ":" + std::to_string(name.line) + ": " + rest);
                f.keys.push_back(page.shown + ": " + rest);
            }
        }
    }
    std::vector<std::pair<std::string, std::string>> outside;
    for (const Page& page : pages)
        if (!page.in_repo) outside.emplace_back(page.shown, page.full);
    f.cites = handoff_cites(repo_root, outside, hash);
    return f;
}

std::string summary(const Findings& f) {
    return "pointers: " + std::to_string(f.checked) + " checked, " + std::to_string(f.broken.size()) +
           " broken; handoff cites: " + std::to_string(f.cites.size());
}

std::vector<std::string> added_breaks(const Findings& before, const Findings& now) {
    std::map<std::string, int> left;
    for (const std::string& k : before.keys) ++left[k];
    std::vector<std::string> out;
    for (size_t i = 0; i < now.broken.size() && i < now.keys.size(); ++i) {
        int& n = left[now.keys[i]];
        if (n > 0)
            --n;
        else
            out.push_back(now.broken[i]);
    }
    return out;
}

Outcome run(const std::vector<std::string>& args, const std::string& exe_folder) {
    Outcome o;
    const bool session_start = std::find(args.begin(), args.end(), "--session-start") != args.end();
    if (session_start) {
        // A hook that fails says so and never blocks the session.
        Args a;
        Findings f;
        try {
            a = parse(args);
            const std::string root = folders(a, exe_folder);
            f = check(root, a.memory, a.gates);
        } catch (const std::exception& e) {
            o.out = json_line({{"systemMessage", std::string(kProgram) +
                                                     " could not check the doc pointers, so nothing was checked: " +
                                                     e.what()}});
            return o;
        }
        if (!f.clean()) {
            std::vector<std::string> all = f.broken;
            all.insert(all.end(), f.cites.begin(), f.cites.end());
            const std::string context =
                "Broken file pointers in the agent docs and memory notes, and lines that cite a handoff (" +
                std::string(kProgram) + "; the memory notes are in " + a.memory +
                "). Fix them alongside the user's request:\n" + join_lines(all) + summary(f);
            o.out = json_line({{"hookSpecificOutput", {{"hookEventName", kHookEvent}, {"additionalContext", context}}}});
        }
        return o;
    }
    Args a;
    std::string root;
    try {
        a = parse(args);
        if (a.help) {
            o.out = std::string(kUsage) + "\n";
            return o;
        }
        root = folders(a, exe_folder);
    } catch (const std::invalid_argument& e) {
        o.err = std::string(kUsage) + "\n" + kProgram + ": error: " + e.what() + "\n";
        o.code = 2;
        return o;
    }
    Findings f, before;
    try {
        f = check(root, a.memory, a.gates, a.rev.value_or(""));
        if (a.since) before = check(root, a.memory, a.gates, *a.since);
    } catch (const std::exception& e) {
        o.err = std::string(kProgram) + ": the check failed, so nothing was checked: " + e.what() + "\n";
        o.code = 1;
        return o;
    }
    if (a.since) {
        const std::vector<std::string> added = added_breaks(before, f);
        o.out = join_lines(added) + "pointers: " + std::to_string(added.size()) + " added since " + *a.since +
                "; " + summary(f) + "\n";
        o.code = added.empty() ? 0 : 1;
        return o;
    }
    o.out = join_lines(f.broken) + join_lines(f.cites) + summary(f) + "\n";
    o.code = f.clean() ? 0 : 1;
    return o;
}

}  // namespace pointers
