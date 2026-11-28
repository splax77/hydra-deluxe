// hydra_check_handoff: checks the facts a handoff names against a repo.
//
// What the checker does, its command line and its exit codes are
// docs/agents/handoff.md's, "The handoff checker". Table mode is
// handoff_table.h and scrape mode handoff_scrape.h. This file reads the
// command line and the handoff file, opens the repo and picks the mode.

#include <cstddef>
#include <exception>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/unknown_option.h"
#include "core/winstr.h"
#include "handoff/git_lookup.h"
#include "handoff/handoff_scrape.h"
#include "handoff/handoff_table.h"
#include "pointers/doc_names.h"

namespace {

constexpr const char* kUsage =
    "usage: hydra_check_handoff <handoff.md> [--repo <root>] [--since <YYYY-MM-DD>]\n"
    "Checks the facts a handoff names against a repo; docs/agents/handoff.md says how.\n"
    "--repo   the repo to check against (default: the one that holds this program)\n"
    "--since  scrape mode's date (default: the handoff's date)\n";

// The exit code for a bad argument, docs/agents/handoff.md.
constexpr int kBadArgument = 2;

int bad_argument(const std::string& message) {
    std::cerr << kUsage << "error: " << message << "\n";
    return kBadArgument;
}

struct Args {
    std::string handoff;
    std::optional<std::string> repo;
    std::optional<std::string> since;
};

// Reads the arguments after the program's name. Returns an error message
// when they are not the documented command line, else empty; `help` is set
// when help was asked for.
std::string parse_args(const std::vector<std::string>& argv, Args& args, bool& help) {
    std::vector<std::string> positional;
    for (std::size_t i = 1; i < argv.size(); ++i) {
        const std::string& a = argv[i];
        if (a == "-h" || a == "--help") {
            help = true;
            return {};
        }
        std::optional<std::string>* slot = a == "--repo" ? &args.repo : a == "--since" ? &args.since : nullptr;
        if (slot) {
            if (slot->has_value()) return a + " is given twice";
            if (i + 1 >= argv.size()) return a + " needs a value";
            *slot = argv[++i];
            continue;
        }
        if (a.size() > 1 && a[0] == '-') return hydra::unknown_option_line(a);
        positional.push_back(a);
    }
    if (positional.empty()) return "no handoff file given";
    if (positional.size() > 1) return "one handoff file at a time, not " + std::to_string(positional.size());
    args.handoff = positional.front();
    return {};
}

}  // namespace

int main() {
    Args args;
    bool help = false;
    const std::string problem = parse_args(hydra::utf8_argv(), args, help);
    if (help) {
        std::cout << kUsage;
        return 0;
    }
    if (!problem.empty()) return bad_argument(problem);
    if (!hydra::file_exists_utf8(args.handoff)) return bad_argument("no such handoff file: " + args.handoff);
    if (args.since && !doctext::is_iso_date(*args.since))
        return bad_argument("--since takes a date written YYYY-MM-DD, not " + *args.since);

    // With no --repo, the repo is the checkout that holds this program, as
    // docs/agents/handoff.md says.
    const std::string root = args.repo ? *args.repo : hydra::parent_folder(hydra::exe_path_utf8());
    std::optional<doctext::GitRepo> repo;
    try {
        repo.emplace(root);
    } catch (const doctext::RepoError&) {
        return bad_argument("not a git repo: " + root);
    }

    std::string text;
    try {
        text = hydra::read_file_text(args.handoff);
    } catch (const std::exception& e) {
        return bad_argument("cannot read " + args.handoff + ": " + e.what());
    }

    const bool table = docnames::has_claims_heading(text);
    // Scrape mode's date: --since, else the date in the file name. A name
    // with no date gives none, and no other date stands for the day the
    // handoff was written, so the run asks for --since instead.
    std::string since;
    if (!table) {
        since = args.since ? *args.since : doctext::date_from_file_name(args.handoff);
        if (since.empty())
            return bad_argument(args.handoff + " has no date at the start of its name; pass --since <YYYY-MM-DD>");
    }

    try {
        if (table) return doctext::check_table(text, *repo, std::cout, std::cerr);
        return doctext::check_scrape(text, *repo, since, std::cout);
    } catch (const doctext::RepoError& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
