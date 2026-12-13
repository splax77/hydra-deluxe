// Tests of the pointer checker as a whole and its command line, in
// tools/pointers/check.h. The Hydra side is the real repo: its CLAUDE.md, its
// docs/agents/ pages, its branches and its real commits. The hooks side and
// the memory folder are folders this test writes in the temp folder, because
// neither the hooks repo nor the memory notes are on every machine that runs
// the tests. Every file in them is input the real code reads, and the lines
// in the memory note are built from the repo's own paths and commits.

#include "doctest.h"

#include "pointers/check.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <map>

#include "audio_chart_fixtures.h"
#include "precheck_fixture.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "json.hpp"
#include "pointers/cites.h"
#include "precheck/git_text.h"
#include "source_tree.h"
#include "temp_util.h"
#include "text_split.h"  // printed_lines

namespace {

namespace fs = std::filesystem;

using audiochart::write_text_file;
using hydra::ends_with;
using hydra::starts_with;

// The repo root in the form the checker shows and joins paths: "\" between
// its parts, as Windows writes them.
std::string shown_repo_root() {
    std::string r = sourcetree::root().u8string();
    for (char& c : r)
        if (c == '/') c = '\\';
    return hydra::trim_trailing_separators(r);
}

// A path below shown_repo_root(), "\" between its parts.
std::string below_root(const std::string& rel) { return hydra::join_folder(shown_repo_root(), rel); }

// The repo's own git show of a file that left it, from src/parse/note_shuffle.h:
// the backticked span, and the path it shows.
struct RealGitShow {
    std::string span;
    std::string path;
};

RealGitShow real_git_show() {
    const std::string text = hydra::read_file_text(below_root("src/parse/note_shuffle.h"));
    const size_t at = text.find("`git show ");
    REQUIRE(at != std::string::npos);
    const size_t end = text.find('`', at + 1);
    REQUIRE(end != std::string::npos);
    RealGitShow g;
    g.span = text.substr(at, end + 1 - at);
    const size_t colon = g.span.find(':');
    REQUIRE(colon != std::string::npos);
    g.path = g.span.substr(colon + 1, g.span.size() - colon - 2);
    return g;
}

// A handoff the repo once held and has since removed, as git's history names
// it. It is read from git, not written here, so no line of this file cites a
// handoff.
std::string removed_handoff() {
    const std::vector<std::string> names =
        precheck::run_git(shown_repo_root(), {"log", "--format=", "--name-only", "--diff-filter=D", "--", "docs/handoffs"});
    for (const std::string& n : names)
        if (!pointers::handoff_paths(n, false).empty()) return n;
    FAIL("git's history names no removed handoff");
    return {};
}

// A hooks repo and a memory folder laid out in the temp folder, removed again
// at the end. The memory folder holds one note, a file that is not a page and
// an archive subfolder with a page of its own.
struct Folders {
    std::string root = testtemp::temp_path("pointers_main", "");
    std::string gates = hydra::join_folder(root, "gates");
    std::string memory = hydra::join_folder(root, "memory");

    // The note's lines, numbered from 1 in order.
    std::string live_line = "See `docs/agents/handoff.md` for what a handoff holds.";
    std::string gone_line = "The old page was `docs/agents/handoff.md.gone`.";
    std::string sessions_line = "Sessions: docs/agents/handoff.md.gone";
    std::string fallback_line;
    std::string handoff = removed_handoff();
    std::string handoff_line = "Read " + handoff + " first.";

    Folders() {
        testtemp::remove_dir(root);  // an earlier run's leftovers
        for (const char* sub : {"gates/lib", "gates/tests", "hooks", "memory/archive"})
            fs::create_directories(hydra::os_path(hydra::join_folder(root, sub)));
        const RealGitShow g = real_git_show();
        fallback_line = "`" + g.path + "` (removed; " + g.span + ")";
        write_text_file(hydra::join_folder(memory, "note.md"),
                   live_line + "\n" + gone_line + "\n" + sessions_line + "\n" + fallback_line + "\n" + handoff_line +
                       "\n");
        write_text_file(hydra::join_folder(memory, "notes.txt"), gone_line + "\n");
        write_text_file(hydra::join_folder(memory, "archive\\retired.md"), gone_line + "\n");
    }
    ~Folders() { testtemp::remove_dir(root); }
    std::vector<std::string> args() const { return {"--memory", memory, "--gates", gates, "--repo", shown_repo_root()}; }
};

// The lines of the checker's findings that come from the memory note.
std::vector<std::string> note_lines(const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& l : lines)
        if (starts_with(l, "memory\\note.md:")) out.push_back(l);
    return out;
}

bool all_ascii(const std::string& s) {
    for (unsigned char c : s)
        if (c >= 0x80) return false;
    return true;
}

}  // namespace

TEST_CASE("the pages read are CLAUDE.md, every docs/agents page, and the memory folder's top") {
    Folders f;
    const std::vector<pointers::Page> pages = pointers::documents(shown_repo_root(), f.memory);
    REQUIRE(pages.size() > 2);
    CHECK(pages.front().shown == "CLAUDE.md");
    CHECK(pages.front().full == below_root("CLAUDE.md"));
    CHECK(pages.back().shown == "memory\\note.md");
    CHECK_FALSE(pages.back().in_repo);

    // Every .md page git tracks under docs/agents/ is read, and nothing else
    // of the repo.
    std::vector<std::string> tracked;
    for (const std::string& p : precheck::run_git(shown_repo_root(), {"ls-files", "--", "docs/agents"}))
        if (ends_with(p, ".md")) {
            std::string s = p;
            for (char& c : s)
                if (c == '/') c = '\\';
            tracked.push_back(s);
        }
    REQUIRE_FALSE(tracked.empty());
    std::vector<std::string> agents;
    for (const pointers::Page& p : pages)
        if (starts_with(p.shown, "docs\\agents\\")) {
            agents.push_back(p.shown);
            CHECK(p.in_repo);
            CHECK(p.full == below_root(p.shown));
            CHECK(p.ruling == starts_with(p.shown, "docs\\agents\\rulings\\"));
        }
    for (const std::string& t : tracked) CHECK(std::find(agents.begin(), agents.end(), t) != agents.end());
    CHECK(pages.size() == agents.size() + 2);

    // A folder's own pages come before its subfolders' pages.
    size_t last_top = 0, first_rulings = pages.size();
    for (size_t i = 0; i < pages.size(); ++i) {
        const std::string& s = pages[i].shown;
        if (!starts_with(s, "docs\\agents\\")) continue;
        if (s.find('\\', std::string("docs\\agents\\").size()) == std::string::npos) last_top = i;
        if (starts_with(s, "docs\\agents\\rulings\\") && i < first_rulings) first_rulings = i;
    }
    REQUIRE(first_rulings < pages.size());
    CHECK(last_top < first_rulings);
}

TEST_CASE("the ref names are the repo's branches and its remote's owner/name") {
    Folders f;
    const std::set<std::string> refs = pointers::ref_names(shown_repo_root(), hydra::parent_folder(f.gates));
    for (const std::string& b :
         precheck::run_git(shown_repo_root(), {"for-each-ref", "--format=%(refname:short)", "refs/heads"}))
        CHECK(refs.count(b) == 1);
    for (const std::string& line : precheck::run_git(shown_repo_root(), {"remote"})) {
        const std::vector<std::string> url = precheck::run_git(shown_repo_root(), {"remote", "get-url", line});
        CHECK(url.size() == 1);
        if (url.size() != 1) continue;
        bool found = false;
        for (const std::string& r : refs)
            if (r.find('/') != std::string::npos &&
                (ends_with(url[0], "/" + r) || ends_with(url[0], "/" + r + ".git") || ends_with(url[0], ":" + r) ||
                 ends_with(url[0], ":" + r + ".git")))
                found = true;
        CHECK(found);
    }
}

TEST_CASE("a check finds the memory note's broken pointer and its handoff cite, and nothing else of it") {
    Folders f;
    const pointers::Findings found = pointers::check(shown_repo_root(), f.memory, f.gates);
    CHECK(found.checked > 0);
    // Line 1 leads to a live page, line 3 is a Sessions line and line 4's
    // pointer left the repo but its git show opens. Line 2 names a page that
    // never was, and line 5 a handoff no longer in the work tree, so both are
    // broken; line 5 is a handoff cite as well.
    for (const std::string& gone : {std::string("handoff.md.gone"), std::string("docs/handoffs/")})
        for (const std::string& t : precheck::run_git(shown_repo_root(), {"ls-files"}))
            CHECK(t.find(gone) == std::string::npos);
    const std::vector<std::string> broken = note_lines(found.broken);
    REQUIRE(broken.size() == 2);
    CHECK(broken[0] == "memory\\note.md:2: docs/agents/handoff.md.gone (missing)");
    CHECK(broken[1] == "memory\\note.md:5: " + f.handoff + " (missing)");
    // The archive page and the file that is not a page are never read.
    for (const std::string& l : found.broken) CHECK_FALSE(starts_with(l, "memory\\archive"));
    for (const std::string& l : found.broken) CHECK_FALSE(starts_with(l, "memory\\notes.txt"));
    const std::vector<std::string> cites = note_lines(found.cites);
    REQUIRE(cites.size() == 1);
    CHECK(cites[0] == "memory\\note.md:5: " + f.handoff + " (cites a handoff)");
    CHECK(pointers::summary(found) == "pointers: " + std::to_string(found.checked) + " checked, " +
                                          std::to_string(found.broken.size()) +
                                          " broken; handoff cites: " + std::to_string(found.cites.size()));
    CHECK_FALSE(found.clean());
}

TEST_CASE("by hand, a run prints each finding and the summary and exits 1 when anything is broken") {
    Folders f;
    const pointers::Findings found = pointers::check(shown_repo_root(), f.memory, f.gates);
    const pointers::Outcome o = pointers::run(f.args(), shown_repo_root());
    CHECK(o.code == 1);
    CHECK(o.err.empty());
    std::vector<std::string> want = found.broken;
    want.insert(want.end(), found.cites.begin(), found.cites.end());
    want.push_back(pointers::summary(found));
    CHECK(printed_lines(o.out) == want);

    // With no --repo, the repo is the work tree holding the program's folder.
    std::vector<std::string> no_repo = {"--memory", f.memory, "--gates", f.gates};
    const pointers::Outcome d = pointers::run(no_repo, below_root("tools\\pointers"));
    CHECK(d.code == o.code);
    CHECK(d.out == o.out);
}

TEST_CASE("a bad argument exits 2 with the usage line and the reason") {
    Folders f;
    const std::string missing = hydra::join_folder(f.root, "no-such-folder");
    const std::vector<std::vector<std::string>> bad = {
        {"--frobnicate"},
        {"--memory"},
        {"--memory", missing, "--gates", f.gates, "--repo", shown_repo_root()},
        {"--memory", f.memory, "--gates", missing, "--repo", shown_repo_root()},
        {"--memory", f.memory, "--gates", f.gates, "--repo", f.root},
    };
    for (const std::vector<std::string>& args : bad) {
        const pointers::Outcome o = pointers::run(args, shown_repo_root());
        CHECK(o.code == 2);
        CHECK(o.out.empty());
        CHECK(starts_with(o.err, "usage: hydra_pointers "));
        CHECK(o.err.find("error: ") != std::string::npos);
    }
    const pointers::Outcome m = pointers::run(bad[2], shown_repo_root());
    CHECK(m.err.find("--memory is not a folder: " + missing) != std::string::npos);
    const pointers::Outcome r = pointers::run(bad[4], shown_repo_root());
    CHECK(r.err.find("not a git repo: " + f.root) != std::string::npos);
}

TEST_CASE("at session start a broken pointer is handed over as additionalContext, and the run exits 0") {
    Folders f;
    std::vector<std::string> args = f.args();
    args.push_back("--session-start");
    const pointers::Outcome o = pointers::run(args, shown_repo_root());
    CHECK(o.code == 0);
    CHECK(o.err.empty());
    CHECK(all_ascii(o.out));
    REQUIRE(ends_with(o.out, "\n"));
    CHECK(o.out.find('\n') == o.out.size() - 1);
    const nlohmann::json j = nlohmann::json::parse(o.out);
    REQUIRE(j.size() == 1);
    const nlohmann::json& h = j.at("hookSpecificOutput");
    CHECK(h.size() == 2);
    CHECK(h.at("hookEventName") == "SessionStart");
    const std::string context = h.at("additionalContext").get<std::string>();
    CHECK(context.find(f.memory) != std::string::npos);
    // The first line says what follows and where the memory notes are; then
    // the broken lines and the cites, as a run by hand prints them.
    const std::vector<std::string> lines = printed_lines(context);
    REQUIRE_FALSE(lines.empty());
    CHECK(ends_with(lines[0], "Fix them alongside the user's request:"));
    const pointers::Outcome by_hand = pointers::run(f.args(), shown_repo_root());
    CHECK(std::vector<std::string>(lines.begin() + 1, lines.end()) == printed_lines(by_hand.out));
    CHECK(note_lines(lines).size() == 3);
}

TEST_CASE("at session start a check that cannot run says so as a systemMessage, and still exits 0") {
    Folders f;
    const std::string missing = hydra::join_folder(f.root, "no-such-folder");
    for (const std::vector<std::string>& args : std::vector<std::vector<std::string>>{
             {"--session-start", "--frobnicate"},
             {"--session-start", "--memory", missing, "--gates", f.gates, "--repo", shown_repo_root()},
             {"--session-start", "--memory", f.memory, "--gates", f.gates, "--repo", f.root},
         }) {
        const pointers::Outcome o = pointers::run(args, shown_repo_root());
        CHECK(o.code == 0);
        CHECK(o.err.empty());
        CHECK(all_ascii(o.out));
        const nlohmann::json j = nlohmann::json::parse(o.out);
        CHECK(j.size() == 1);
        if (j.size() != 1) continue;
        const std::string msg = j.at("systemMessage").get<std::string>();
        CHECK(starts_with(msg, "hydra_pointers could not check the doc pointers, so nothing was checked: "));
    }
}

// ---- --rev and --since: a check of a commit, on a small repo this test
// writes. Its page, files and .gitignore are input the real checker reads.

namespace {

// The page every case below writes, below the fixture repo's root.
const char kRevPage[] = "docs/agents/page.md";
// That page as the checker shows it.
const char kRevPageShown[] = "docs\\agents\\page.md";

// A fixture repo, and a memory folder and gates folder beside it, all in the
// temp folder. The gates folder's parent is the hooks root, which is in no
// git repo.
struct RevRepo {
    precheck_fixture::FixtureRepo repo;
    std::string side = testtemp::temp_path("pointers_rev_side", "");
    std::string gates = hydra::join_folder(side, "gates");
    std::string memory = hydra::join_folder(side, "memory");

    explicit RevRepo(const std::map<std::string, std::string>& base) : repo("pointers_rev_repo", base) {
        testtemp::remove_dir(side);
        fs::create_directories(hydra::os_path(gates));
        fs::create_directories(hydra::os_path(memory));
    }
    ~RevRepo() { testtemp::remove_dir(side); }

    std::string head() const { return precheck::run_git(repo.dir, {"rev-parse", "HEAD"}).at(0); }
    void write(const std::string& rel, const std::string& text) const {
        precheck_fixture::write_fixture_file(repo.dir, rel, text);
    }
    pointers::Outcome run(const std::vector<std::string>& more) const {
        std::vector<std::string> a = {"--memory", memory, "--gates", gates, "--repo", repo.dir};
        a.insert(a.end(), more.begin(), more.end());
        return pointers::run(a, repo.dir);
    }
    std::vector<std::string> broken(const std::string& rev) const {
        return pointers::check(repo.dir, memory, gates, rev).broken;
    }
};

// The findings among `lines` that are on `shown` and name `pointer`.
std::vector<std::string> naming(const std::vector<std::string>& lines, const std::string& shown,
                                const std::string& pointer) {
    std::vector<std::string> out;
    for (const std::string& l : lines)
        if (starts_with(l, shown + ":") && l.find(": " + pointer + " (") != std::string::npos) out.push_back(l);
    return out;
}

// The lines a --since run printed before its summary line, and that line.
struct SinceOutput {
    std::vector<std::string> findings;
    std::string summary;
};

SinceOutput since_output(const pointers::Outcome& o) {
    std::vector<std::string> lines = printed_lines(o.out);
    REQUIRE_FALSE(lines.empty());
    SinceOutput s;
    s.summary = lines.back();
    lines.pop_back();
    s.findings = lines;
    return s;
}

}  // namespace

TEST_CASE("--rev reads the committed page and files, never an uncommitted edit") {
    SUBCASE("a break made on disk only is not reported") {
        RevRepo r({{"tools/live.cpp", "x\n"}, {kRevPage, "# Page\n\nSee `tools/live.cpp`.\n"}});
        r.write(kRevPage, "# Page\n\nSee `tools/gone.cpp`.\n");
        fs::remove(fs::path(hydra::os_path(r.repo.dir)) / "tools" / "live.cpp");
        // The disk really is broken: a check of the work tree finds the break.
        CHECK(naming(r.broken(""), kRevPageShown, "tools/gone.cpp").size() == 1);
        CHECK(naming(r.broken(r.head()), kRevPageShown, "tools/gone.cpp").empty());
        CHECK(naming(r.broken(r.head()), kRevPageShown, "tools/live.cpp").empty());
        const pointers::Outcome o = r.run({"--rev", "HEAD"});
        CHECK(naming(printed_lines(o.out), kRevPageShown, "tools/live.cpp").empty());
        CHECK(naming(printed_lines(o.out), kRevPageShown, "tools/gone.cpp").empty());
    }
    SUBCASE("a folder written with a trailing slash is found in the commit as on disk") {
        RevRepo r({{"tools/live.cpp", "x\n"}, {kRevPage, "# Page\n\nThe folder `tools/` holds `tools/live.cpp`.\n"}});
        CHECK(naming(r.broken(""), kRevPageShown, "tools/").empty());
        CHECK(naming(r.broken(r.head()), kRevPageShown, "tools/").empty());
    }
    SUBCASE("a break committed and fixed on disk only is still reported") {
        RevRepo r({{"tools/live.cpp", "x\n"}, {kRevPage, "# Page\n\nSee `tools/gone.cpp`.\n"}});
        r.write(kRevPage, "# Page\n\nSee `tools/live.cpp`.\n");
        CHECK(naming(r.broken(""), kRevPageShown, "tools/gone.cpp").empty());
        const pointers::Outcome o = r.run({"--rev", "HEAD"});
        CHECK(o.code == 1);
        CHECK(naming(printed_lines(o.out), kRevPageShown, "tools/gone.cpp").size() == 1);
    }
}

TEST_CASE("--since prints only the break the newer commit adds, though the old one moved down a line") {
    RevRepo r({{"tools/live.cpp", "x\n"}, {kRevPage, "# Page\n\nSee `tools/one.cpp`.\n"}});
    const std::string a = r.head();
    r.repo.commit_tip({{kRevPage, "# Page\n\nA new line.\n\nSee `tools/one.cpp`.\nAlso `tools/two.cpp`.\n"}});
    const std::string b = r.head();
    // Both commits hold the first break, on different lines.
    REQUIRE(naming(r.broken(a), kRevPageShown, "tools/one.cpp").size() == 1);
    REQUIRE(naming(r.broken(b), kRevPageShown, "tools/one.cpp").size() == 1);
    CHECK(naming(r.broken(a), kRevPageShown, "tools/one.cpp") != naming(r.broken(b), kRevPageShown, "tools/one.cpp"));

    const pointers::Outcome o = r.run({"--rev", b, "--since", a});
    CHECK(o.code == 1);
    CHECK(o.err.empty());
    const SinceOutput s = since_output(o);
    CHECK(s.findings == naming(r.broken(b), kRevPageShown, "tools/two.cpp"));
    CHECK(s.findings.size() == 1);
    CHECK(starts_with(s.summary, "pointers: 1 added since " + a + "; "));

    const pointers::Outcome same = r.run({"--rev", a, "--since", a});
    CHECK(same.code == 0);
    CHECK(since_output(same).findings.empty());
}

TEST_CASE("--since finds the break a commit makes by deleting a file an unchanged page names") {
    RevRepo r({{"tools/live.cpp", "x\n"}, {kRevPage, "# Page\n\nSee `tools/live.cpp`.\n"}});
    r.repo.commit_delete("tools/live.cpp");
    const pointers::Outcome o = r.run({"--rev", "HEAD", "--since", "HEAD~1"});
    CHECK(o.code == 1);
    const SinceOutput s = since_output(o);
    REQUIRE(s.findings.size() == 1);
    CHECK(naming(s.findings, kRevPageShown, "tools/live.cpp").size() == 1);
}

TEST_CASE("with --rev an ignored path is judged by the disk, the same at both commits") {
    RevRepo r({{".gitignore", "cache/\n"},
               {"tools/live.cpp", "x\n"},
               {kRevPage, "# Page\n\nBuilt into `cache/built.cpp`.\n"}});
    r.repo.commit_tip({{"tools/live.cpp", "y\n"}});
    SUBCASE("the folder is on disk") {
        r.write("cache/built.cpp", "z\n");
        CHECK(naming(r.broken(""), kRevPageShown, "cache/built.cpp").empty());
        CHECK(naming(r.broken("HEAD"), kRevPageShown, "cache/built.cpp").empty());
        CHECK(naming(r.broken("HEAD~1"), kRevPageShown, "cache/built.cpp").empty());
        const pointers::Outcome o = r.run({"--rev", "HEAD", "--since", "HEAD~1"});
        CHECK(o.code == 0);
        CHECK(since_output(o).findings.empty());
    }
    SUBCASE("the folder is not on disk") {
        CHECK(naming(r.broken(""), kRevPageShown, "cache/built.cpp").size() == 1);
        CHECK(naming(r.broken("HEAD"), kRevPageShown, "cache/built.cpp").size() == 1);
        CHECK(naming(r.broken("HEAD~1"), kRevPageShown, "cache/built.cpp").size() == 1);
        const pointers::Outcome o = r.run({"--rev", "HEAD", "--since", "HEAD~1"});
        CHECK(o.code == 0);
        CHECK(since_output(o).findings.empty());
    }
}

TEST_CASE("--since names a memory note the commit breaks, and never one broken at both commits") {
    RevRepo r({{"tools/live.cpp", "x\n"}, {kRevPage, "# Page\n"}});
    audiochart::write_text_file(hydra::join_folder(r.memory, "note.md"),
                                "See `tools/live.cpp`.\nAnd `tools/never.cpp`.\n");
    r.repo.commit_delete("tools/live.cpp");
    const pointers::Outcome o = r.run({"--rev", "HEAD", "--since", "HEAD~1"});
    CHECK(o.code == 1);
    const SinceOutput s = since_output(o);
    CHECK(naming(s.findings, "memory\\note.md", "tools/live.cpp").size() == 1);
    CHECK(naming(s.findings, "memory\\note.md", "tools/never.cpp").empty());
    // The note's other pointer is broken at both commits.
    CHECK(naming(r.broken("HEAD~1"), "memory\\note.md", "tools/never.cpp").size() == 1);
    CHECK(s.findings.size() == 1);
}

TEST_CASE("--since passes a commit that adds a handoff cite and no break") {
    const std::string handoff = removed_handoff();
    RevRepo r({{"tools/live.cpp", "x\n"}, {handoff, "# Old\n"}, {kRevPage, "# Page\n"}});
    r.repo.commit_tip({{kRevPage, "# Page\n\nRead `" + handoff + "` first.\n"}});
    // The commit does cite a handoff, and the plain --rev exit code counts it.
    const pointers::Outcome plain = r.run({"--rev", "HEAD"});
    CHECK(plain.code == 1);
    CHECK(pointers::check(r.repo.dir, r.memory, r.gates, "HEAD").cites.size() == 1);
    CHECK(naming(r.broken("HEAD"), kRevPageShown, handoff).empty());
    const pointers::Outcome o = r.run({"--rev", "HEAD", "--since", "HEAD~1"});
    CHECK(o.code == 0);
    CHECK(since_output(o).findings.empty());
}

TEST_CASE("--since needs --rev, neither goes with --session-start, and a name that is no commit checks nothing") {
    RevRepo r({{kRevPage, "# Page\n"}});
    const pointers::Outcome no_rev = r.run({"--since", "HEAD"});
    CHECK(no_rev.code == 2);
    CHECK(no_rev.out.empty());
    CHECK(starts_with(no_rev.err, "usage: hydra_pointers "));
    CHECK(no_rev.err.find("error: ") != std::string::npos);

    for (const std::vector<std::string>& args : std::vector<std::vector<std::string>>{
             {"--session-start", "--rev", "HEAD"}, {"--session-start", "--rev", "HEAD", "--since", "HEAD"}}) {
        const pointers::Outcome hook = r.run(args);
        CHECK(hook.code == 0);
        const nlohmann::json j = nlohmann::json::parse(hook.out);
        CHECK(starts_with(j.at("systemMessage").get<std::string>(), "hydra_pointers could not check"));
    }

    for (const std::vector<std::string>& args : std::vector<std::vector<std::string>>{
             {"--rev", "no-such-commit"}, {"--rev", "HEAD", "--since", "no-such-commit"}}) {
        const pointers::Outcome o = r.run(args);
        CHECK(o.code == 1);
        CHECK(o.out.empty());
        CHECK(o.err.find("nothing was checked") != std::string::npos);
    }
}
