#include "blind_copy.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <system_error>

#include "core/strutil.h"
#include "core/winstr.h"

namespace precheck {

namespace {

namespace fs = std::filesystem;

// The folders a test's code, its inputs and the code it tests live in. The
// auditor reads tests, so the copy holds what a test can reach: Hydra's code
// (src, tools), the tests, every file a test reads (testdata, assets,
// resource, data) and the build file that says which test is in which target.
// docs is prose about the code, which the auditor must not read; third_party
// is vendored code whose comments are not Hydra's.
const std::vector<std::string>& copied_folders() {
    static const std::vector<std::string> folders = {"src", "tests", "tools", "testdata", "assets", "resource", "data"};
    return folders;
}
const std::vector<std::string>& copied_root_files() {
    static const std::vector<std::string> files = {"CMakeLists.txt"};
    return files;
}

// Files written byte for byte: recorded output, charts, audio, images, fonts,
// models, archives and signed binaries. None is written by hand, so none holds
// a comment that explains the code. An extension that can hold a hand-written
// comment is not here, so until the strip step reads it, it stops the run.
const std::set<std::string>& data_extensions() {
    static const std::set<std::string> exts = {
        ".chart", ".mid", ".ini", ".csv", ".tsv", ".jsonl", ".log", ".db",  ".ogg", ".opus",
        ".mp3",   ".flac", ".wav", ".png", ".jpg", ".ico",   ".ttf", ".obj", ".bin", ".gz",
        ".sng",   ".sig", ".srb", ".reg", ".after-run", ".exe", ".gitkeep",
    };
    return exts;
}

// Files the copy leaves out: docs, and git's own settings files, which no test
// reads and which hold comments.
const std::set<std::string>& left_out_extensions() {
    static const std::set<std::string> exts = {".md", ".gitignore", ".gitattributes"};
    return exts;
}

// Folders of recorded output: what a run of Clone Hero, a probe or a grader
// printed, kept as a test's or a tool's input. A program wrote every .txt and
// .cs file in them, so none holds a comment that explains the code, and a
// reader such as tools/ch_mcp/tests/test_mono_facts.py (removed; git show b205e16ed:tools/ch_mcp/tests/test_mono_facts.py) reads the comments of
// the recorded dump testdata/ch_runs/ch-dumps-6142/6142/dump-param-markers.cs
// as data.
const std::vector<std::string>& recorded_folders() {
    static const std::vector<std::string> folders = {
        "testdata/ch_runs/", "tools/ch_probe/experiments/results/", "tools/blind_copy/fixtures/"};
    return folders;
}
const std::set<std::string>& recorded_extensions() {
    static const std::set<std::string> exts = {".txt", ".cs"};
    return exts;
}

// Text files whose one reader takes every line as data and skips none as a
// comment: edge_listed in tests/test_song_parse.cpp reads list.txt, and
// read_test_public_key in tests/update_reply.h reads the key's hex digits.
const std::set<std::string>& plain_data_files() {
    static const std::set<std::string> files = {"testdata/parse_edge/list.txt", "testdata/update/test-public-key.txt"};
    return files;
}

// The file name's text from its last dot, in lower case: ".cpp" for
// "a/b.CPP", ".gitkeep" for "a/.gitkeep", empty for a name with no dot.
std::string extension_of(const std::string& path) {
    const size_t slash = path.rfind('/');
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos) return "";
    return hydra::to_lower_ascii(name.substr(dot));
}

size_t line_breaks(const std::string& bytes) {
    return static_cast<size_t>(std::count(bytes.begin(), bytes.end(), '\n'));
}

// `dest` joined with a repo path, in the OS's separators.
std::string under(const std::string& dest, const std::string& repo_path) {
    std::string name = repo_path;
    std::replace(name.begin(), name.end(), '/', '\\');
    return hydra::join_folder(dest, name);
}

void make_folders(const std::string& folder) {
    std::error_code ec;
    fs::create_directories(hydra::os_path(folder), ec);
    if (ec) throw BlindCopyError("cannot make folder " + folder + ": " + ec.message());
}

void write_file(const std::string& file, const std::string& bytes) {
    const std::string folder = hydra::parent_folder(file);
    if (!folder.empty()) make_folders(folder);
    std::ofstream out(hydra::os_path(file), std::ios::binary | std::ios::trunc);
    if (!out) throw BlindCopyError("cannot write " + file);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out) throw BlindCopyError("cannot write " + file);
}

std::string read_file(const std::string& file) {
    std::ifstream in(hydra::os_path(file), std::ios::binary);
    if (!in) throw BlindCopyError("cannot read " + file);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Throws one BlindCopyError holding `why` and then every line of `files`.
void stop_on(const std::vector<std::string>& files, const std::string& why) {
    if (files.empty()) return;
    std::string what = "stopped, nothing written: " + std::to_string(files.size()) + " " + why;
    for (const std::string& f : files) what += "\n  " + f;
    throw BlindCopyError(what);
}

}  // namespace

const char* fate_word(BlindFate fate) {
    switch (fate) {
        case BlindFate::Stripped: return "stripped";
        case BlindFate::Copied: return "copied";
        case BlindFate::LeftOut: return "left out";
        case BlindFate::Outside: return "outside";
        case BlindFate::Unknown: return "unknown";
    }
    return "unknown";
}

bool in_copied_folders(const std::string& path) {
    for (const std::string& f : copied_root_files())
        if (path == f) return true;
    for (const std::string& f : copied_folders())
        if (path.size() > f.size() && path.compare(0, f.size(), f) == 0 && path[f.size()] == '/') return true;
    return false;
}

BlindFate blind_fate(const std::string& path, const BlindStrip& strip) {
    if (!in_copied_folders(path)) return BlindFate::Outside;
    if (strip.reads && strip.reads(path)) return BlindFate::Stripped;
    const std::string ext = extension_of(path);
    if (left_out_extensions().count(ext)) return BlindFate::LeftOut;
    // A README.txt is a doc written in plain text.
    const size_t slash = path.rfind('/');
    if (hydra::to_lower_ascii(slash == std::string::npos ? path : path.substr(slash + 1)) == "readme.txt")
        return BlindFate::LeftOut;
    if (data_extensions().count(ext)) return BlindFate::Copied;
    if (plain_data_files().count(path)) return BlindFate::Copied;
    if (recorded_extensions().count(ext))
        for (const std::string& f : recorded_folders())
            if (path.compare(0, f.size(), f) == 0) return BlindFate::Copied;
    return BlindFate::Unknown;
}

std::vector<TreeEntry> tree_entries(const Repo& repo, const std::string& commit) {
    // -z keeps each path as stored; Repo::git splits its output at "\n",
    // which -z output holds only inside a path, so the lines are joined back.
    const std::vector<std::string> lines = repo.git({"ls-tree", "-r", "-z", commit});
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) out += '\n';
        out += lines[i];
    }
    std::vector<TreeEntry> entries;
    size_t at = 0;
    while (at < out.size()) {
        size_t end = out.find('\0', at);
        if (end == std::string::npos) end = out.size();
        const std::string rec = out.substr(at, end - at);
        at = end + 1;
        if (rec.empty()) continue;
        // "<mode> <type> <hash>\t<path>"
        const size_t tab = rec.find('\t');
        const size_t sp = rec.find(' ');
        if (tab == std::string::npos || sp == std::string::npos || sp > tab)
            throw GitError("git ls-tree printed an entry it does not document: " + rec);
        entries.push_back({rec.substr(0, sp), rec.substr(tab + 1)});
    }
    return entries;
}

BlindCopyCounts make_blind_copy(Repo& repo, const std::string& commit, const std::string& dest,
                                const std::optional<std::string>& preamble, const BlindStrip& strip) {
    {
        std::error_code ec;
        if (fs::exists(hydra::os_path(dest), ec) &&
            !(fs::is_directory(hydra::os_path(dest), ec) && fs::is_empty(hydra::os_path(dest), ec)))
            throw BlindCopyError("the destination is not an empty folder: " + dest);
    }
    const std::string rev = repo.resolve_commit(commit);
    const std::optional<std::string> preamble_text =
        preamble ? std::optional<std::string>(read_file(*preamble)) : std::nullopt;

    // A link or a submodule in the copy would lead the auditor's searches
    // outside it, so the copy holds plain files only.
    std::map<std::string, BlindFate> fates;  // repo path -> fate, in byte order
    std::vector<std::string> not_plain, unknown;
    for (const TreeEntry& e : tree_entries(repo, rev)) {
        if (!in_copied_folders(e.path)) continue;
        if (e.mode != "100644" && e.mode != "100755") {
            not_plain.push_back(e.path + " (git mode " + e.mode + ")");
            continue;
        }
        const BlindFate fate = blind_fate(e.path, strip);
        if (fate == BlindFate::Unknown) unknown.push_back(e.path + " (extension '" + extension_of(e.path) + "')");
        fates[e.path] = fate;
    }
    stop_on(not_plain, "tracked entries that are not plain files:");
    stop_on(unknown, "files the copy has no rule for (neither stripped, data nor a doc):");

    // Every file is stripped before the first write, so a strip that fails
    // leaves nothing behind.
    std::map<std::string, std::string> stripped;
    std::vector<std::string> failed;
    for (const auto& [path, fate] : fates) {
        if (fate != BlindFate::Stripped) continue;
        const std::optional<std::string> bytes = repo.files().raw(rev, path);
        if (!bytes) throw GitError("git cat-file: " + rev + " has no file " + path);
        try {
            std::string out = strip.strip(path, *bytes);
            // A line in the copy must be the same line at the commit.
            if (line_breaks(out) != line_breaks(*bytes)) {
                failed.push_back(path + ": " + std::to_string(line_breaks(*bytes)) + " line breaks became " +
                                 std::to_string(line_breaks(out)));
                continue;
            }
            stripped[path] = std::move(out);
        } catch (const std::runtime_error& e) {
            failed.push_back(path + ": " + e.what());
        }
    }
    stop_on(failed, "files did not strip cleanly:");

    const std::string code = under(dest, "code");
    make_folders(code);
    make_folders(under(dest, "out"));
    BlindCopyCounts counts;
    std::string manifest = "path\tfate\n";
    for (const auto& [path, fate] : fates) {
        manifest += path + "\t" + fate_word(fate) + "\n";
        if (fate == BlindFate::Stripped) {
            write_file(under(code, path), stripped[path]);
            ++counts.stripped;
        } else if (fate == BlindFate::Copied) {
            const std::optional<std::string> bytes = repo.files().raw(rev, path);
            if (!bytes) throw GitError("git cat-file: " + rev + " has no file " + path);
            write_file(under(code, path), *bytes);
            ++counts.copied;
        } else {
            ++counts.left_out;
        }
    }
    write_file(under(dest, "manifest.tsv"), manifest);
    if (preamble_text) write_file(under(dest, "BLIND-PREAMBLE.md"), *preamble_text);
    return counts;
}

}  // namespace precheck
