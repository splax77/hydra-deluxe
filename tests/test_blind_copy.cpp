// hydra_precheck --blind-copy (tools/precheck/blind_copy.h, blind_strip.h):
// the exe copies one real commit of this repo into a temp folder, and each
// case checks a property of every file in that copy against git's own bytes
// for the commit and against the strip step's own reading of each file.
#include "doctest.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "precheck/blind_copy.h"
#include "precheck/blind_strip.h"
#include "precheck/git_text.h"
#include "precheck_fixture.h"
#include "source_tree.h"
#include "temp_util.h"

#ifndef HYDRA_PRECHECK_EXE
#error "HYDRA_PRECHECK_EXE must be defined (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;
using namespace precheck;
using precheck_fixture::ExeOutput;
using precheck_fixture::run_precheck_exe;

namespace {

// A commit of this repo's own history: the main commit the blind-copy
// branch was cut from. Its copied folders hold C++, C++ headers, JSON,
// PowerShell, Python, TypeScript, CMake, XML, resource scripts, text files,
// charts, audio, images and docs, so every fate and every comment form the
// command knows meets a real file.
const char* const kCommit = "d279823520ede2b23a899b62e533c632cffac067";

std::string source_root() { return sourcetree::root().u8string(); }

// A file the copy is handed as its preamble: a real doc of this repo.
std::string preamble_path() { return hydra::join_folder(source_root(), "docs\\agents\\brief-preamble.md"); }

std::string read_bytes(const std::string& file) {
    std::ifstream in(hydra::os_path(file), std::ios::binary);
    REQUIRE_MESSAGE(in, "cannot read " << file);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// `dest` joined with a repo path ("/" separators), in the OS's separators.
std::string under(const std::string& dest, const std::string& repo_path) {
    std::string name = repo_path;
    for (char& c : name)
        if (c == '/') c = '\\';
    return hydra::join_folder(dest, name);
}

// The repo paths of every file under `folder`, with "/" separators.
std::set<std::string> files_under(const std::string& folder) {
    std::set<std::string> out;
    const fs::path base = hydra::os_path(folder);
    for (const fs::directory_entry& e : fs::recursive_directory_iterator(base))
        if (e.is_regular_file()) out.insert(fs::relative(e.path(), base).generic_u8string());
    return out;
}

// manifest.tsv read back: its header line, then each path and fate word.
struct Manifest {
    std::string header;
    std::vector<std::pair<std::string, std::string>> rows;
};

Manifest read_manifest(const std::string& file) {
    Manifest m;
    std::istringstream in(read_bytes(file));
    std::string line;
    std::getline(in, m.header);
    while (std::getline(in, line)) {
        const size_t tab = line.find('\t');
        REQUIRE_MESSAGE(tab != std::string::npos, "a manifest line with no tab: " << line);
        m.rows.emplace_back(line.substr(0, tab), line.substr(tab + 1));
    }
    return m;
}

// One run of the exe on kCommit into a fresh temp folder, made once and
// shared by the cases below, because the copy is the whole commit.
struct RealCopy {
    std::string dest;
    ExeOutput run;
    RealCopy() : dest(testtemp::temp_dir("blind_copy_real")) {
        // The command takes a missing or empty folder; a missing one it makes.
        testtemp::remove_dir(dest);
        run = run_precheck_exe({"--repo", source_root(), "--blind-copy", kCommit, dest, "--preamble", preamble_path()});
    }
    ~RealCopy() { testtemp::remove_dir(dest); }
};

const RealCopy& real_copy() {
    static const RealCopy copy;
    return copy;
}

// The run must have finished before any property of its copy is read.
const RealCopy& finished_copy() {
    const RealCopy& c = real_copy();
    INFO("stderr: " << c.run.err);
    REQUIRE(c.run.exit_code == 0);
    return c;
}

}  // namespace

TEST_CASE("precheck --blind-copy: the manifest lists each file of the copied folders once, with the fate the copy gives it") {
    const RealCopy& c = finished_copy();
    Repo repo(source_root());
    const std::string rev = repo.resolve_commit(kCommit);
    const BlindStrip strip = blind_strip();

    std::map<std::string, std::string> want;  // path -> fate word, from the commit's own entries
    for (const TreeEntry& e : tree_entries(repo, rev))
        if (in_copied_folders(e.path)) want[e.path] = fate_word(blind_fate(e.path, strip));

    const Manifest m = read_manifest(under(c.dest, "manifest.tsv"));
    std::map<std::string, std::string> got;
    for (const auto& [path, fate] : m.rows) {
        INFO(path);
        CHECK(got.count(path) == 0);
        got[path] = fate;
        // A finished copy holds no file it had no rule for, and lists none
        // outside its folders.
        CHECK(fate != fate_word(BlindFate::Unknown));
        CHECK(fate != fate_word(BlindFate::Outside));
    }
    CHECK(got == want);

    // The counts line the exe prints agrees with its own manifest.
    std::map<std::string, int> per_fate;
    for (const auto& [path, fate] : m.rows) ++per_fate[fate];
    const std::string counts = "blind copy: stripped " + std::to_string(per_fate[fate_word(BlindFate::Stripped)]) +
                               ", copied " + std::to_string(per_fate[fate_word(BlindFate::Copied)]) + ", left out " +
                               std::to_string(per_fate[fate_word(BlindFate::LeftOut)]);
    CHECK(c.run.out.find(counts) != std::string::npos);
}

TEST_CASE("precheck --blind-copy: code/ holds exactly the stripped and copied files, and out/ is empty") {
    const RealCopy& c = finished_copy();
    const Manifest m = read_manifest(under(c.dest, "manifest.tsv"));
    std::set<std::string> written;
    for (const auto& [path, fate] : m.rows)
        if (fate == fate_word(BlindFate::Stripped) || fate == fate_word(BlindFate::Copied)) written.insert(path);
    CHECK(files_under(under(c.dest, "code")) == written);

    REQUIRE(fs::is_directory(hydra::os_path(under(c.dest, "out"))));
    CHECK(fs::is_empty(hydra::os_path(under(c.dest, "out"))));

    // Beside code/ and out/ the copy holds only its manifest and preamble.
    std::set<std::string> top;
    for (const fs::directory_entry& e : fs::directory_iterator(hydra::os_path(c.dest)))
        top.insert(e.path().filename().u8string());
    CHECK(top == std::set<std::string>{"code", "out", "manifest.tsv", "BLIND-PREAMBLE.md"});
}

TEST_CASE("precheck --blind-copy: the preamble is copied byte for byte") {
    const RealCopy& c = finished_copy();
    CHECK(read_bytes(under(c.dest, "BLIND-PREAMBLE.md")) == read_bytes(preamble_path()));
}

TEST_CASE("precheck --blind-copy: a copied file is the commit's bytes") {
    const RealCopy& c = finished_copy();
    Repo repo(source_root());
    const std::string rev = repo.resolve_commit(kCommit);
    const std::string code = under(c.dest, "code");
    int copied = 0;
    for (const auto& [path, fate] : read_manifest(under(c.dest, "manifest.tsv")).rows) {
        if (fate != fate_word(BlindFate::Copied)) continue;
        INFO(path);
        const std::optional<std::string> at_commit = repo.files().raw(rev, path);
        REQUIRE(at_commit);
        CHECK(read_bytes(under(code, path)) == *at_commit);
        ++copied;
    }
    CHECK(copied > 0);
}

// Each stripped file differs from the commit's only inside the comments the
// strip step reads in the commit's file, and there only by spaces, so every
// line keeps its number and every byte outside a comment keeps its place.
TEST_CASE("precheck --blind-copy: a stripped file is the commit's file with its comments blanked and its lines kept") {
    const RealCopy& c = finished_copy();
    Repo repo(source_root());
    const std::string rev = repo.resolve_commit(kCommit);
    const std::string code = under(c.dest, "code");
    int stripped = 0;
    size_t comments = 0;
    std::set<CommentForm> forms;
    for (const auto& [path, fate] : read_manifest(under(c.dest, "manifest.tsv")).rows) {
        if (fate != fate_word(BlindFate::Stripped)) continue;
        INFO(path);
        const std::optional<std::string> at_commit = repo.files().raw(rev, path);
        REQUIRE(at_commit);
        const std::optional<CommentReading> reading = comment_reading(path);
        REQUIRE(reading);
        const std::string copy = read_bytes(under(code, path));
        REQUIRE(copy.size() == at_commit->size());

        std::vector<bool> in_comment(at_commit->size(), false);
        const std::vector<std::pair<size_t, size_t>> spans = comment_spans(*at_commit, *reading);
        for (const auto& [b, e] : spans)
            for (size_t i = b; i < e; ++i) in_comment[i] = true;
        comments += spans.size();
        if (!spans.empty()) forms.insert(reading->form);

        size_t first_bad = copy.size();
        for (size_t i = 0; i < copy.size() && first_bad == copy.size(); ++i) {
            const char orig = (*at_commit)[i];
            const char want = in_comment[i] && orig != '\n' ? ' ' : orig;
            if (copy[i] != want) first_bad = i;
        }
        CHECK_MESSAGE(first_bad == copy.size(), "first differing byte at offset " << first_bad);
        // Read again the same way, the copy holds no comment text.
        CHECK(comment_leaks(copy, *reading).empty());
        ++stripped;
    }
    CHECK(stripped > 0);
    // The commit's comments were there to remove, in more than the lexer's
    // languages.
    CHECK(comments > 0);
    CHECK(forms.count(CommentForm::Lexed) == 1);
    CHECK(forms.count(CommentForm::Cmake) == 1);
}

TEST_CASE("precheck --blind-copy: a doc or a file outside the copied folders is not written") {
    const RealCopy& c = finished_copy();
    Repo repo(source_root());
    const std::string rev = repo.resolve_commit(kCommit);
    const std::set<std::string> written = files_under(under(c.dest, "code"));
    const BlindStrip strip = blind_strip();
    int left_out = 0;
    int outside = 0;
    for (const TreeEntry& e : tree_entries(repo, rev)) {
        const BlindFate fate = blind_fate(e.path, strip);
        if (fate != BlindFate::LeftOut && fate != BlindFate::Outside) continue;
        INFO(e.path);
        CHECK(written.count(e.path) == 0);
        ++(fate == BlindFate::LeftOut ? left_out : outside);
    }
    // The commit holds both kinds: docs inside the copied folders, and the
    // docs/ folder outside them.
    CHECK(left_out > 0);
    CHECK(outside > 0);
}

TEST_CASE("precheck --blind-copy: a destination that already holds a file stops the run and is left as it was") {
    const std::string dest = testtemp::temp_dir("blind_copy_held");
    testtemp::remove_dir(dest);
    fs::create_directories(hydra::os_path(dest));
    // The one file in the destination is a real doc of this repo.
    const std::string held = read_bytes(preamble_path());
    {
        std::ofstream out(hydra::os_path(under(dest, "held.md")), std::ios::binary);
        out.write(held.data(), static_cast<std::streamsize>(held.size()));
    }
    const ExeOutput r = run_precheck_exe({"--repo", source_root(), "--blind-copy", kCommit, dest});
    CHECK(r.exit_code == 1);
    CHECK_FALSE(r.err.empty());
    CHECK(files_under(dest) == std::set<std::string>{"held.md"});
    CHECK(read_bytes(under(dest, "held.md")) == held);
    testtemp::remove_dir(dest);
}

TEST_CASE("precheck --blind-copy: --preamble without --blind-copy, or with a range, is refused") {
    const ExeOutput alone = run_precheck_exe({"--repo", source_root(), "--preamble", preamble_path()});
    CHECK(alone.exit_code != 0);
    const std::string dest = testtemp::temp_dir("blind_copy_refused");
    testtemp::remove_dir(dest);
    const ExeOutput with_range =
        run_precheck_exe({"--repo", source_root(), "--blind-copy", kCommit, dest, "--range", "main...HEAD"});
    CHECK(with_range.exit_code != 0);
    // A refused command writes nothing.
    CHECK_FALSE(fs::exists(hydra::os_path(dest)));
}
