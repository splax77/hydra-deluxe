#include "pointers/judge.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>  // CharLowerBuffW, GetEnvironmentVariableW

#include <filesystem>
#include <functional>
#include <string_view>

#include "core/strutil.h"
#include "core/winstr.h"
#include "pointers/doc_names.h"
#include "precheck/git_text.h"

namespace pointers {

namespace {

namespace fs = std::filesystem;

// The extensions hook scripts are written in: the gates folder holds Python,
// PowerShell and shell hooks, and no other kind.
const char* const kHookExtensions[] = {".py", ".ps1", ".sh"};

// The folders of the gates folder that hold hook scripts and their tests: the
// gates folder itself, its shared code and its tests.
const char* const kHookFolders[] = {"", "lib", "tests"};

// Folders of the hooks repo that hold no file a page names: git's own folder,
// Python's byte-code caches and the hooks' runtime state.
const char* const kSkipFolders[] = {".git", "__pycache__", "state"};

// The words on a line that send its git show to the hooks repo.
const char kHooksRepoWords[] = "hooks repo";

// The opening of a backticked git show.
const char kGitShowStart[] = "`git show ";

// The retired hook folder's name, beside the gates folder.
const char kOldHooksFolder[] = "hooks";

// Where the docs name a built program: the build folder and configuration
// below the repo root, and a program's extension. The docs name programs
// under no other build folder.
const char kBuildOutputFolder[] = "build-cpp/Release/";
const char kProgramExtension[] = ".exe";

// The file at the repo root that says which programs the repo builds, and the
// opening of a line in it that defines one.
const char kCMakeFile[] = "CMakeLists.txt";
const char kAddExecutable[] = "add_executable(";

std::string slashes(std::string s) {
    for (char& c : s)
        if (c == '\\') c = '/';
    return s;
}

// The program a name gives as a build output, or empty when the name is not
// one. A leading "./" is allowed; "\" and "/" count the same.
std::string build_output_program(const std::string& name) {
    std::string s = slashes(name);
    if (hydra::starts_with(s, "./")) s = s.substr(2);
    const std::string folder = kBuildOutputFolder;
    const std::string ext = kProgramExtension;
    if (!hydra::starts_with(s, folder) || !hydra::ends_with(s, ext)) return "";
    if (s.size() <= folder.size() + ext.size()) return "";
    const std::string program = s.substr(folder.size(), s.size() - folder.size() - ext.size());
    return program.find('/') == std::string::npos ? program : "";
}

// A UTF-8 path as a std::filesystem path, through core/winstr.h's owner, and
// back. A page's bytes that are not UTF-8 come through replaced, never thrown.
fs::path wide_path(const std::string& utf8) { return hydra::os_path(utf8); }

std::string utf8_of(const fs::path& p) { return hydra::wide_to_utf8(p.wstring()); }

// Text in lower case, its letters folded the way Windows folds a file name's,
// any script. The text is a page line or a file name; it is never handed to a
// file call, so it crosses to UTF-16 as text, not through win32_path.
std::string lower(const std::string& text) {
    std::wstring w = hydra::utf8_to_wide(text);
    if (!w.empty()) CharLowerBuffW(w.data(), static_cast<DWORD>(w.size()));
    return hydra::wide_to_utf8(w);
}

// The last part of a path, trailing separators dropped.
std::string last_part(const std::string& path) {
    const std::string t = hydra::trim_trailing_separators(path);
    const size_t at = t.find_last_of("/\\");
    return at == std::string::npos ? t : t.substr(at + 1);
}

bool skipped_folder(const std::string& name) {
    for (const char* s : kSkipFolders)
        if (name == s) return true;
    return false;
}

// Whether `full`, a path made full and normal, is spelled as the folders hold
// it below `root`. A path that climbs out of `root` is compared from its
// drive instead, so no part of it goes unchecked.
bool leads_as_written(const fs::path& root, const fs::path& full) {
    fs::path base = root.lexically_normal();
    fs::path rel = full.lexically_relative(base);
    if (rel.empty() || rel.begin()->native() == L"..") {
        base = full.root_path();
        rel = full.relative_path();
    }
    if (rel.empty() || rel.native() == L".") return hydra::file_exists_utf8(utf8_of(base));
    return exact_case(utf8_of(base), utf8_of(rel));
}

// "~" at the start of a name means the user's own folder.
std::string expand_home(const std::string& p) {
    if (p.empty() || p[0] != '~' || (p.size() > 1 && p[1] != '/' && p[1] != '\\')) return p;
    const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", nullptr, 0);
    if (n <= 1) return p;
    std::wstring home(n, L'\0');
    home.resize(GetEnvironmentVariableW(L"USERPROFILE", home.data(), n));
    return hydra::wide_to_utf8(home) + p.substr(1);
}

// Whether `spec` ("<commit>:<path>") names an object in the repo at `root`.
bool opens(const std::string& root, const std::string& spec) {
    precheck::ChildProcess git({"git", "-C", root, "cat-file", "-e", spec});
    git.close_stdin();
    git.read_all();
    std::string err;
    return git.wait(err) == 0;
}

// Every backticked `git show <commit>:<path>` on a line, as (commit, path).
std::vector<std::pair<std::string, std::string>> git_shows(const std::string& line) {
    std::vector<std::pair<std::string, std::string>> out;
    const size_t start_len = sizeof(kGitShowStart) - 1;
    size_t at = line.find(kGitShowStart);
    while (at != std::string::npos) {
        const size_t from = at + start_len;
        const size_t close = line.find('`', from);
        if (close == std::string::npos) break;
        const std::string body = line.substr(from, close - from);
        const size_t colon = body.find(':');
        const bool ok = colon != std::string::npos && colon + 1 < body.size() &&
                        body.find_first_of(" \t") == std::string::npos &&
                        docnames::is_commit(body.substr(0, colon));
        if (ok) {
            out.emplace_back(body.substr(0, colon), body.substr(colon + 1));
            at = line.find(kGitShowStart, close + 1);
        } else {
            at = line.find(kGitShowStart, at + 1);
        }
    }
    return out;
}

// The names a git command lists with -z, each as stored. The git runner
// splits at line breaks, which a -z list holds only inside a name, so they go
// back first.
std::vector<std::string> nul_list(const std::string& root, const std::vector<std::string>& args) {
    std::string all;
    const std::vector<std::string> lines = precheck::run_git(root, args);
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) all += '\n';
        all += lines[i];
    }
    std::vector<std::string> out;
    size_t at = 0;
    while (at < all.size()) {
        size_t stop = all.find('\0', at);
        if (stop == std::string::npos) stop = all.size();
        if (stop > at) out.push_back(all.substr(at, stop - at));
        at = stop + 1;
    }
    return out;
}

}  // namespace

Commit read_commit(const std::string& repo_root, const std::string& name) {
    Commit c;
    c.hash = precheck::Repo(repo_root).resolve_commit(name);
    for (const std::string& f : nul_list(repo_root, {"ls-tree", "-r", "-z", "--name-only", c.hash})) {
        c.file_paths.insert(f);
        for (size_t at = f.find('/'); at != std::string::npos; at = f.find('/', at + 1))
            c.folders.insert(f.substr(0, at));
    }
    return c;
}

bool exact_case(const std::string& root, const std::string& rel) {
    std::string cur = root;
    size_t at = 0;
    while (at <= rel.size()) {
        size_t stop = rel.find_first_of("/\\", at);
        if (stop == std::string::npos) stop = rel.size();
        const std::string part = rel.substr(at, stop - at);
        at = stop + 1;
        if (part.empty() || part == ".") continue;
        bool found = false;
        for (const hydra::DirEntry& e : hydra::list_dir(cur))
            if (e.name == part) {
                found = true;
                break;
            }
        if (!found) return false;
        cur = hydra::join_folder(cur, part);
    }
    return true;
}

bool inside(const std::string& folder, const std::string& path) {
    for (std::string p = hydra::parent_folder(path); !p.empty(); p = hydra::parent_folder(p)) {
        // The walk ends at a bare drive ("C:"). Windows reads a bare drive as
        // that drive's current folder, not its root, so the root is "C:\".
        const bool drive = p.back() == ':';
        if (hydra::same_folder(drive ? p + "\\" : p, folder)) return true;
        if (drive) break;
    }
    return false;
}

bool is_hook_name(const std::string& name) {
    if (docnames::has_separator(name)) return false;
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || name.find_first_not_of('.') >= dot) return false;
    const std::string ext = lower(name.substr(dot));
    for (const char* e : kHookExtensions)
        if (ext == e) return true;
    return false;
}

Judge::Judge(Places places) : places_(std::move(places)) {
    hooks_root_ = hydra::parent_folder(places_.gates);
    old_hooks_ = hydra::join_folder(hooks_root_, kOldHooksFolder);
}

std::optional<std::string> Judge::judge(const std::string& name, const std::string& page_folder) {
    const std::string p = docnames::strip_line_ref(name);
    if (docnames::is_absolute(p)) {
        const fs::path full = wide_path(expand_home(p)).lexically_normal();
        if (leads(full.root_path(), full)) return live(utf8_of(full));
        return broken(p);
    }
    std::vector<std::string> roots = {page_folder, places_.repo_root, hooks_root_};
    if (is_hook_name(p))
        for (const char* f : kHookFolders)
            roots.push_back(*f ? hydra::join_folder(places_.gates, f) : places_.gates);
    for (const std::string& root : roots) {
        const fs::path full = (wide_path(root) / wide_path(p)).lexically_normal();
        if (leads(wide_path(root), full)) return live(utf8_of(full));
    }
    const std::string program = build_output_program(p);
    if (!program.empty() && built_programs().count(program)) return std::nullopt;
    return broken(p);
}

bool Judge::has_fallback(const std::string& name, const std::string& line) {
    const std::string p = slashes(docnames::strip_line_ref(name));
    const std::string& root =
        lower(line).find(kHooksRepoWords) != std::string::npos ? hooks_root_ : places_.repo_root;
    for (const auto& [commit, path] : git_shows(line)) {
        const std::string target = slashes(docnames::strip_line_ref(path));
        if (target != p) continue;
        const auto key = std::make_pair(root, commit + ":" + target);
        auto it = opens_.find(key);
        if (it == opens_.end()) it = opens_.emplace(key, opens(root, key.second)).first;
        if (it->second) return true;
    }
    return false;
}

bool Judge::leads(const fs::path& root, const fs::path& full) {
    if (places_.commit) {
        // A trailing separator ("docs/agents/") names the folder, as the disk read does.
        const std::string s = hydra::trim_trailing_separators(utf8_of(full));
        const std::string& repo = places_.repo_root;
        std::optional<std::string> rel;
        if (hydra::same_folder(s, repo))
            rel = "";
        else if (inside(repo, s) && s.size() > repo.size())
            rel = hydra::relative_slash_path(s, repo);
        if (rel) {
            if (rel->empty() || places_.commit->file_paths.count(*rel) || places_.commit->folders.count(*rel)) return true;
            if (!ignored_on_disk(*rel)) return false;
        }
    }
    return leads_as_written(root, full);
}

bool Judge::ignored_on_disk(const std::string& rel) {
    if (!ignored_) {
        // --directory lists an ignored folder once, with "/" at its end.
        ignored_ = nul_list(places_.repo_root,
                            {"ls-files", "-z", "--others", "--ignored", "--exclude-standard", "--directory"});
    }
    for (const std::string& e : *ignored_) {
        if (e == rel) return true;
        if (hydra::ends_with(e, "/") && (rel + "/" == e || hydra::starts_with(rel, e))) return true;
    }
    return false;
}

std::optional<std::string> Judge::live(const std::string& full) const {
    if (inside(old_hooks_, full)) return "retired";
    return std::nullopt;
}

std::string Judge::broken(const std::string& written_name) {
    std::string written = lower(slashes(written_name));
    const size_t b = written.find_first_not_of('/');
    written = b == std::string::npos ? "" : written.substr(b, written.find_last_not_of('/') - b + 1);
    const size_t cut = written.rfind('/');
    const std::string base = cut == std::string::npos ? written : written.substr(cut + 1);
    const auto file_part = [](const std::string& k) {
        const size_t at = k.rfind('/');
        return at == std::string::npos ? k : k.substr(at + 1);
    };
    // The written name as a whole file, then as the end of a longer path,
    // then by its last part alone: the first that finds anything is the hint.
    const std::function<bool(const std::string&)> tests[] = {
        [&](const std::string& k) { return k == written; },
        [&](const std::string& k) {
            return k.size() > written.size() && k[k.size() - written.size() - 1] == '/' &&
                   hydra::ends_with(k, written);
        },
        [&](const std::string& k) { return file_part(k) == base; },
    };
    for (const auto& test : tests) {
        std::vector<std::string> matches;
        for (const auto& [key, shown] : index())
            if (test(key)) matches.push_back(shown);
        if (matches.empty()) continue;
        std::string out = "found at " + matches[0];
        if (matches.size() > 1) out += " and " + std::to_string(matches.size() - 1) + " more";
        return out;
    }
    if (old_names().count(base)) return "retired";
    return "missing";
}

const std::vector<std::pair<std::string, std::string>>& Judge::index() {
    if (index_) return *index_;
    index_.emplace();
    // The Hydra repo's files: the commit's when one is read, else the work
    // tree's, each as git stores it.
    if (places_.commit)
        for (const std::string& f : places_.commit->file_paths) index_->emplace_back(lower(f), f);
    else
        for (const std::string& f : nul_list(places_.repo_root, {"ls-files", "-z"}))
            index_->emplace_back(lower(f), f);
    // The hooks repo: its top-level files and its gates folder, shown by full
    // path, each folder's files before the folders inside it.
    const std::string gates_name = last_part(places_.gates);
    std::function<void(const std::string&, const std::string&, bool)> walk =
        [&](const std::string& folder, const std::string& rel, bool top) {
            const std::vector<hydra::DirEntry> entries = hydra::list_dir(folder);
            for (const hydra::DirEntry& e : entries)
                if (!e.is_dir) index_->emplace_back(lower(rel + e.name), hydra::join_folder(folder, e.name));
            for (const hydra::DirEntry& e : entries) {
                if (!e.is_dir) continue;
                if (top ? e.name != gates_name : skipped_folder(e.name)) continue;
                walk(hydra::join_folder(folder, e.name), rel + e.name + "/", false);
            }
        };
    walk(hooks_root_, "", true);
    return *index_;
}

const std::set<std::string>& Judge::built_programs() {
    if (built_programs_) return *built_programs_;
    built_programs_.emplace();
    std::string text;
    if (places_.commit) {
        precheck::CatFileBatch files(places_.repo_root);
        const std::optional<std::string> raw = files.raw(places_.commit->hash, kCMakeFile);
        if (!raw) return *built_programs_;
        text = precheck::tip_text_form(*raw);
    } else {
        const std::string file = hydra::join_folder(places_.repo_root, kCMakeFile);
        if (!hydra::file_exists_utf8(file)) return *built_programs_;
        text = hydra::read_file_text(file);
    }
    const size_t open_len = sizeof(kAddExecutable) - 1;
    for (std::string_view line : precheck::split_line_views(text)) {
        const size_t b = line.find_first_not_of(" \t");
        if (b == std::string_view::npos) continue;
        line.remove_prefix(b);
        if (line.substr(0, open_len) != kAddExecutable) continue;
        line.remove_prefix(open_len);
        // The name ends at a blank, a ")" or the line's end. A name given by
        // a variable is not a program's own name, so it is left out.
        const std::string_view program = line.substr(0, line.find_first_of(" \t)"));
        if (!program.empty() && program.find('$') == std::string_view::npos)
            built_programs_->insert(std::string(program));
    }
    return *built_programs_;
}

const std::set<std::string>& Judge::old_names() {
    if (old_names_) return *old_names_;
    old_names_.emplace();
    std::function<void(const std::string&)> walk = [&](const std::string& folder) {
        for (const hydra::DirEntry& e : hydra::list_dir(folder)) {
            if (!e.is_dir) old_names_->insert(lower(e.name));
            else if (!skipped_folder(e.name)) walk(hydra::join_folder(folder, e.name));
        }
    };
    walk(old_hooks_);
    return *old_names_;
}

}  // namespace pointers
