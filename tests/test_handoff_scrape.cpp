// The handoff checker's scrape mode (tools/handoff/handoff_scrape.h) on
// handoff text written below as the tests' input, judged against this repo.
// The text holds lines taken word for word from older handoffs, only the ones
// the tests check. A case that needs a different name takes that text and
// changes one thing in it, so every name looked up is one a handoff wrote.

#include "doctest.h"

#include <cstddef>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "core/strutil.h"
#include "handoff/git_lookup.h"
#include "handoff/handoff_scrape.h"
#include "handoff_test_util.h"
#include "pointers/doc_names.h"
#include "source_tree.h"

namespace {

using handofftest::replaced;
using hydra::starts_with;

// A commit on this repo's main branch, written bare into a handoff's text.
constexpr const char* kRepoCommit = "283e0288f819012b432eeb195007a5b6343606fd";

// A handoff written on 2026-09-25 with no Claims table, so it is read in
// scrape mode. It names the replay's header in backticks, beside backticked
// prose (a button label, a time box's format) that has no file's shape.
constexpr const char* kPreviewHandoff = R"md(# Handoff: Preview score box and finer time control (2026-09-25)

## The design as presented

The score isn't worked out again from scratch. It comes from the existing replay (`replay_path` in `src/core/replay.h`), which is already proven to match the engine's totals on every corpus path. The replay runs once whenever the Preview scene is built.

A 5-second jump keeps playing if it was playing, and stops at the song's start or end. A tick step pauses first. Each press changes the time box's `[measure:beat:tick]` by exactly one.

The box sits under the time box in the same see-through dark panel. The transport row becomes `-5s`, `< Tick`, `Play`, `Tick >`, `+5s`. Each button's hover hint names its key.
)md";

// A handoff whose prose holds a bare link to a web page and names a source
// file in backticks.
constexpr const char* kRedesignHandoff = R"md(# Handoff: Interface redesign

## Where things stand

The mockup lives at https://claude.ai/artifact/TRLProeKnWPrDmmD1dtacM, and its five screens are already copied into `docs/superpowers/specs/2026-09-27-ui-redesign-mockup/`.

## Things to watch

One thing is outside this plan on purpose. Closing Hydra while a cancelled leaderboard download is still waiting can pause the exit for up to two minutes. The fix belongs in `src/net/dmbot_client.cpp`, and it was filed as its own follow-up task.
)md";

std::string preview_handoff() { return kPreviewHandoff; }

struct ScrapeRun {
    int exit_code = 0;
    std::vector<std::string> out;
};

ScrapeRun run_scrape(const std::string& markdown, std::string_view since) {
    const doctext::GitRepo repo(sourcetree::root().u8string());
    std::ostringstream out;
    ScrapeRun r;
    r.exit_code = doctext::check_scrape(markdown, repo, since, out);
    std::istringstream printed(out.str());
    for (std::string line; std::getline(printed, line);) r.out.push_back(line);
    return r;
}

// The lines printed under the section whose title starts with `title`, each
// with its two-space indent taken off; "(none)" is no line.
std::vector<std::string> printed_section(const ScrapeRun& r, std::string_view title) {
    std::vector<std::string> lines;
    bool in = false;
    for (const std::string& l : r.out) {
        if (!starts_with(l, "  ")) {
            in = starts_with(l, title);
            continue;
        }
        if (in && l != "  (none)") lines.push_back(l.substr(2));
    }
    return lines;
}

// Whether a section holds a line for the name `name`.
bool lists(const std::vector<std::string>& lines, std::string_view name) {
    for (const std::string& l : lines)
        if (starts_with(l, std::string(name) + "  line ") || starts_with(l, std::string(name) + ": ")) return true;
    return false;
}

}  // namespace

TEST_CASE("handoff_scrape: the date is the one the file name starts with") {
    CHECK(doctext::date_from_file_name("notes/2026-09-25-preview-score-and-stepping.md") == "2026-09-25");
    CHECK(doctext::date_from_file_name("notes\\2026-09-27-ui-redesign.md") == "2026-09-27");
    // This page's name holds no date, so it gives none.
    CHECK(doctext::date_from_file_name("docs/agents/handoff.md").empty());
}

TEST_CASE("handoff_scrape: three sections, then a summary line that counts them") {
    const ScrapeRun r = run_scrape(preview_handoff(), "2026-09-25");
    REQUIRE(r.out.size() >= 4);
    std::vector<std::string> titles;
    for (const std::string& l : r.out)
        if (!starts_with(l, "  ")) titles.push_back(l);
    REQUIRE(titles.size() == 4);
    CHECK(titles[0] == "EXISTS");
    CHECK(titles[1] == "MISSING");
    CHECK(titles[2] == "CHANGED SINCE 2026-09-25");

    const std::size_t exist = printed_section(r, "EXISTS").size();
    const std::size_t missing = printed_section(r, "MISSING").size();
    const std::size_t changed = printed_section(r, "CHANGED SINCE").size();
    CHECK(titles[3] == "checked " + std::to_string(exist + missing) + " claims: " + std::to_string(exist) +
                           " exist, " + std::to_string(missing) + " missing, " + std::to_string(changed) +
                           " changed since 2026-09-25");
    CHECK(r.exit_code == (missing == 0 ? 0 : 1));
}

TEST_CASE("handoff_scrape: a path is found only as spelled, and prose in backticks is no claim") {
    const std::string text = preview_handoff();
    const ScrapeRun r = run_scrape(text, "2026-09-25");
    // The replay header the handoff names is still the replay's home.
    CHECK(lists(printed_section(r, "EXISTS"), "src/core/replay.h"));
    // Backticked prose with no shape is not looked up at all.
    for (const char* prose : {"-5s", "Play", "[measure:beat:tick]"}) {
        CHECK_FALSE(lists(printed_section(r, "EXISTS"), prose));
        CHECK_FALSE(lists(printed_section(r, "MISSING"), prose));
    }

    const ScrapeRun wrong_case = run_scrape(replaced(text, "`src/core/replay.h`", "`src/core/Replay.h`"), "2026-09-25");
    CHECK(lists(printed_section(wrong_case, "MISSING"), "src/core/Replay.h"));
    CHECK(wrong_case.exit_code == 1);
}

TEST_CASE("handoff_scrape: a file changed since the date is listed, and a later date lists no more") {
    const std::string text = preview_handoff();
    const ScrapeRun since_written = run_scrape(text, "2026-09-25");
    const std::vector<std::string> changed = printed_section(since_written, "CHANGED SINCE");
    // Every changed file is one that exists.
    for (const std::string& l : changed) {
        const std::string path = l.substr(0, l.find(": "));
        CHECK(lists(printed_section(since_written, "EXISTS"), path));
    }
    // git's own log says the replay header changed after the handoff's day.
    const doctext::GitRun log = doctext::run_git(sourcetree::root().u8string(),
                                                 {"log", "-1", "--format=%H", "--since=2026-09-25 00:00:00",
                                                  "HEAD", "--", "src/core/replay.h"});
    REQUIRE(log.exit_code == 0);
    REQUIRE(!log.out.empty());
    CHECK(lists(changed, "src/core/replay.h"));

    // A later date can only drop files from the list, never add one.
    for (const std::string& l : printed_section(run_scrape(text, "2026-11-01"), "CHANGED SINCE")) {
        const std::string path = l.substr(0, l.find(": "));
        CHECK(lists(changed, path));
    }
}

TEST_CASE("handoff_scrape: a bare hex word is a commit, unless an id label comes before it") {
    // A commit of this repo, written bare into the handoff's first line.
    const std::string text = preview_handoff();
    const std::string bare = "Written in " + std::string(kRepoCommit) + ".\n" + text;
    const ScrapeRun r = run_scrape(bare, "2026-09-25");
    CHECK(lists(printed_section(r, "EXISTS"), kRepoCommit));

    const std::string labelled = "Agent: " + std::string(kRepoCommit) + "\n" + text;
    const ScrapeRun as_id = run_scrape(labelled, "2026-09-25");
    CHECK_FALSE(lists(printed_section(as_id, "EXISTS"), kRepoCommit));
    CHECK_FALSE(lists(printed_section(as_id, "MISSING"), kRepoCommit));
}

TEST_CASE("handoff_scrape: a bare path counts, a bare web link does not") {
    const std::string text = kRedesignHandoff;
    // Scrape mode reads the names the document checkers' one tokeniser finds.
    bool link = false;
    for (const docnames::DocName& t : docnames::doc_names(text))
        link = link || (!t.backticked && t.text.find("://") != std::string::npos);
    CHECK_FALSE(link);

    // The same handoff with one backticked path written bare: it is still read.
    const std::string path = "src/net/dmbot_client.cpp";
    bool found = false;
    for (const docnames::DocName& t : docnames::doc_names(replaced(text, "`" + path + "`", path)))
        found = found || (!t.backticked && t.text == path);
    CHECK(found);
}
