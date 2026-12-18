// hydra_batch — batch-analyze many charts straight into the record store.
//
//     hydra_batch --whole-library    # every folder in the app's settings; saves the scan as the library
//     hydra_batch <folder> [...]     # specific folders instead; the library is left alone
//     hydra_batch --redo             # re-analyze charts already stored
//     hydra_batch --db <path>        # target a specific database
//     hydra_batch --legacy-fills     # follow Clone Hero 1.0's fill and disco-marker rules
//     hydra_batch --rules <path>     # rule choices from this file, not the exe's hydra_rules.ini
//     hydra_batch --workers <n>      # analyze on n threads, not app::batch_worker_count()'s
//     hydra_batch --game stagetour --whole-library   # every song the Stage Tour install lists
//     hydra_batch --game stagetour --song <id> [...] # just these Stage Tour songs
//
// A Stage Tour run reads the user's install (app::find_stage_tour_install), its own settings file and
// its own database; which mixes of the two games a run refuses is
// cli::mixed_game_error's answer (batch_scope.h).
//
// Every result carries its fill rule in its key, so one file, the app's own
// hydra.db included, can hold a 1.0 run and a 1.1 run side by side, each read
// under its own rule; hydra_fillcompare compares the two.
//
// Reads difficulty / pro drums / 2x bass / depth / SP cap from the app's
// settings INI (app/config.h), so results match what the app would produce
// for the same songs. Safe to interrupt and re-run: a chart that already has a
// result is skipped unless --redo is given (RecordStore::settled_song_ids
// decides what counts).
//
// Charts are analyzed across a thread pool (the same pool the GUI's "Analyze
// library" uses), so lines can complete out of chart-discovery order.
//
// Which charts a run reads is hydra::cli::batch_scope's answer (batch_scope.h).

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/game_flag.h"  // the --game and --song flags hydra_replay shares
#include "app/ini_errors.h"  // parse_whole_number
#include "app/rules_file.h"
#include "app/stagetour_library.h"
#include "app/stagetour_song.h"
#include "app/user_messages.h"
#include "cli/batch_scope.h"
#include "core/model.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "parse/song.h"
#include "search/graph.h"
#include "search/pather.h"
#include "stagetour/song_file.h"
#include "store/record_store.h"

namespace {

// Codepoint-safe prefix of a UTF-8 string: it slices characters, not bytes.
// Multi-byte sequences count as one column — close enough for console
// alignment.
std::string clip_utf8(const std::string& s, size_t max_chars) {
    size_t chars = 0, i = 0;
    while (i < s.size() && chars < max_chars) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t len = (c < 0x80) ? 1 : (c < 0xE0) ? 2 : (c < 0xF0) ? 3 : 4;
        i += len;
        ++chars;
    }
    return s.substr(0, i) + std::string(max_chars > chars ? max_chars - chars : 0, ' ');
}

int run_and_report(const hydra::app::BatchPlan& plan, const hydra::app::BatchRun& run,
                   hydra::store::RecordStore& store, hydra::app::BatchItems from,
                   const hydra::app::ItemAnalyzer& analyze, int worker_count);

// The flag that sets how many threads analyze the charts. It reaches
// run_batch's pool only; the scan's own pools keep app::batch_worker_count().
constexpr const char* kWorkersFlag = "--workers";

// The line a --workers value is refused with. `typed` is the text after the
// flag, or nothing when the flag came last. The floor of 1 is
// run_work_pool's (app/work_pool.h).
std::string workers_refusal(const std::optional<std::string>& typed) {
    std::string line = std::string(kWorkersFlag) + " takes a whole number, 1 or more";
    if (typed) line += ", not \"" + *typed + "\"";
    return line;
}

// The run's database and settings, in the app's names and words for each
// setting (D114 items 9 and 23). The cap's name is the game's (app::cap_name).
// A game with no early fill (has_early_fill, core/model.h) has no fill rule
// either, so its run names neither.
void print_run_header(const std::string& db, const hydra::app::BatchRun& run,
                      hydra::FillDeadlineRule run_rule, hydra::app::GameMode game) {
    std::printf("Database   : %s\n", db.c_str());
    std::printf("Chart mode : %s\n", run.profile.chart_mode().c_str());
    const hydra::app::SettingsText described = hydra::app::describe_settings(run.settings);
    std::printf("Score range: %s\n", described.depth.c_str());
    // Padded to the other names' width; a longer name runs past it.
    std::printf("%-11s: %s\n", hydra::app::cap_name(game).c_str(), described.cap.c_str());
    std::printf("Path limit : %s\n", described.timing.c_str());
    std::printf("Safe paths : %s\n", described.safe_paths.c_str());
    std::printf("Squeeze win: %d ms\n", static_cast<int>(hydra::kSqueezeWindowMs));
    if (hydra::has_early_fill(hydra::app::game_rules(game))) {
        std::printf("Fills      : %s\n",
                    hydra::fill_rule_name(run_rule, hydra::FillRuleNameStyle::Long));
        std::printf("Early fill : %s\n", described.early_fill.c_str());
    }
    std::printf("Song speed : %s\n", described.speed.c_str());
}

// A Stage Tour run: the songs of the user's install (app::find_stage_tour_install),
// opened through app::open_stage_tour_songs and analyzed by
// app::stage_tour_item_analyzer, into Stage Tour's own database
// (cli::run_database). A whole-library run saves the scan as Stage Tour's
// library, as Scan library does; a run over --song ids leaves it alone.
// `game` is the run's game, whose songs come from its install. `worker_count`
// is run_and_report's.
int stage_tour_batch(const hydra::app::Settings& settings, hydra::app::GameMode game,
                     hydra::cli::BatchScope scope, const std::vector<std::string>& song_ids,
                     const std::optional<std::string>& dbpath, bool redo,
                     hydra::FillDeadlineRule run_rule, int worker_count) {
    namespace st = hydra::stagetour;
    const st::InstallSearch install = hydra::app::find_stage_tour_install();
    if (!install.found()) {
        std::fprintf(stderr, "%s\n", install.reason.c_str());
        return 2;
    }
    const hydra::app::BatchRun run = settings.batch_run();
    const std::string db = hydra::cli::run_database(game, dbpath);
    std::shared_ptr<hydra::app::StageTourSongs> songs;
    hydra::app::StageTourScan scan;
    std::unique_ptr<hydra::store::RecordStore> store_ptr;
    try {
        songs = hydra::app::open_stage_tour_songs(install.folder, st::Decrypt::Dll, install.build_id);
        scan = songs->scan();
        store_ptr = hydra::app::open_store(db, hydra::core::RulesStamp::of(settings.rules));
    } catch (const std::exception& e) {
        return hydra::app::tool_error(e, 2);
    }
    hydra::store::RecordStore& store = *store_ptr;

    print_run_header(db, run, run_rule, game);
    std::printf("Install    : %s\n", install.folder.c_str());

    std::vector<hydra::app::ScanItem> items;
    if (scope == hydra::cli::BatchScope::Library) {
        items = scan.entries;
        if (const std::optional<std::string> problem = hydra::app::save_scan_as_library(store, items))
            std::printf("  ! %s\n", problem->c_str());
    } else {
        for (const std::string& id : song_ids) {
            const hydra::app::ScanItem* listed = hydra::app::find_listed_song(scan.entries, id);
            if (!listed) {
                std::fprintf(stderr, "%s\n", hydra::app::unlisted_song_sentence(id).c_str());
                return 2;
            }
            items.push_back(*listed);
        }
    }
    const hydra::GameRules& rules = hydra::app::game_rules(game);
    std::printf("Found %s.\n\n",
                hydra::counted(static_cast<int64_t>(items.size()), rules.song_word, rules.songs_word)
                    .c_str());

    const hydra::app::BatchPlan plan =
        hydra::app::plan_batch(items, hydra::app::charts_with_result(store, run, redo));
    // The entry analyzer never reads drum keys; the items are the stored
    // library's in any case.
    return run_and_report(plan, run, store, hydra::app::BatchItems::StoredLibrary,
                          hydra::app::stage_tour_item_analyzer(std::move(songs)), worker_count);
}

int batch_main() {
    SetConsoleOutputCP(CP_UTF8);  // chart titles/artists are UTF-8
    const std::vector<std::string> args = hydra::utf8_argv();
    const int argc = static_cast<int>(args.size());
    using hydra::cli::BatchScope;
    using hydra::cli::kWholeLibraryFlag;

    bool redo = false, whole_library = false;
    // The run's fill version: kLegacyFillsFlag names Clone Hero 1.0's, and the
    // run never takes the app's setting (Settings::load_for_command_line).
    hydra::FillDeadlineRule run_rule = hydra::FillDeadlineRule::Ch11;
    std::optional<std::string> dbpath;
    std::optional<std::string> rulespath;
    std::vector<std::string> folder_args;
    hydra::app::GameMode game = hydra::app::GameMode::CloneHero;
    std::vector<std::string> song_args;  // Stage Tour song ids
    std::optional<int> workers;          // --workers; nothing means the app's count

    for (int i = 1; i < argc; ++i) {
        const std::string& arg = args[i];
        if (arg == hydra::app::kGameFlag && i + 1 < argc) {
            const std::optional<hydra::app::GameMode> named = hydra::app::game_from_word(args[++i]);
            if (!named) {
                std::fprintf(stderr, "%s\n", hydra::app::unknown_game_error(args[i]).c_str());
                return 2;
            }
            game = *named;
        } else if (arg == hydra::app::kSongFlag && i + 1 < argc) song_args.push_back(args[++i]);
        else if (arg == "--redo") redo = true;
        else if (arg == hydra::app::kLegacyFillsFlag) run_rule = hydra::FillDeadlineRule::Ch10;
        else if (arg == kWholeLibraryFlag) whole_library = true;
        else if (arg == "--db" && i + 1 < argc) dbpath = args[++i];
        else if (arg == "--rules" && i + 1 < argc) rulespath = args[++i];
        else if (arg == kWorkersFlag) {
            // A missing value gets this flag's line, not the unknown-option one.
            const std::optional<std::string> typed =
                i + 1 < argc ? std::optional<std::string>(args[++i]) : std::nullopt;
            const std::optional<int> n =
                typed ? hydra::app::parse_whole_number(*typed) : std::nullopt;
            if (!n || *n < 1) {
                std::fprintf(stderr, "%s\n", workers_refusal(typed).c_str());
                return 2;
            }
            workers = *n;
        } else if (arg.rfind("--", 0) == 0) {
            std::fprintf(stderr, "%s\n", hydra::unknown_option_line(arg).c_str());
            return 2;
        } else {
            folder_args.push_back(arg);
        }
    }

    // Settled before the settings or the store are touched, so a refused run
    // opens nothing. A run reads one game (cli::mixed_game_error); where the
    // game's songs come from its install (GameRules::song_source), its song
    // ids stand where chart folders do.
    const bool from_install =
        hydra::app::game_rules(game).song_source == hydra::LibraryKind::GameInstall;
    if (const std::string mixed =
            hydra::cli::mixed_game_error(game, !folder_args.empty(), !song_args.empty(), dbpath);
        !mixed.empty()) {
        std::fprintf(stderr, "%s\n", mixed.c_str());
        return 2;
    }
    // A game with no fill rule takes no fill-rule flag, so its run never
    // stores a non-default one.
    if (const std::string no_fill_rule = hydra::app::legacy_fills_flag_error(game);
        run_rule == hydra::FillDeadlineRule::Ch10 && !no_fill_rule.empty()) {
        std::fprintf(stderr, "%s\n", no_fill_rule.c_str());
        return 2;
    }
    const BatchScope scope =
        hydra::cli::batch_scope(whole_library, from_install ? !song_args.empty() : !folder_args.empty());
    if (scope == BatchScope::Refused || scope == BatchScope::Ambiguous) {
        std::fprintf(stderr, "%s\n", hydra::cli::batch_scope_error(scope, game).c_str());
        return 2;
    }
    // The settings file, the database and the settings' limits are the game's.
    hydra::app::set_game_mode(game);

    // A bad settings file stops the run before the store opens, as a bad
    // rules file does (D270 call 4).
    hydra::app::Settings settings;
    if (const int code = hydra::app::load_tool_settings(settings, run_rule)) return code;
    if (const int code = hydra::app::load_tool_rules(rulespath, settings.rules)) return code;
    const int worker_count = workers ? *workers : hydra::app::batch_worker_count();
    if (from_install)
        return stage_tour_batch(settings, game, scope, song_args, dbpath, redo, run_rule,
                                worker_count);
    // A whole-library run saves its scan as the library, so a chart folder it
    // cannot read stops it before the store opens, as Scan library stops
    // (D268). A run over folder arguments leaves the library alone and goes on.
    if (scope == BatchScope::Library) {
        if (const std::optional<std::string> missing =
                hydra::app::first_missing_chart_folder(settings.chartfolders)) {
            std::fprintf(stderr, "%s\n",
                         hydra::app::library_scan_blocked_notice(*missing,
                                                                 hydra::app::ScanAsker::User)
                             .c_str());
            return 2;
        }
    }
    hydra::app::BatchRun run = settings.batch_run();
    std::string db = hydra::cli::run_database(game, dbpath);

    // A database that won't open is a run that can't start (D72 item 5).
    std::unique_ptr<hydra::store::RecordStore> store_ptr;
    try {
        store_ptr = hydra::app::open_store(db, hydra::core::RulesStamp::of(settings.rules));
    } catch (const std::exception& e) {
        return hydra::app::tool_error(e, 2);
    }
    hydra::store::RecordStore& store = *store_ptr;
    // Each result is saved under this run's profile, which carries run_rule.

    std::vector<std::string> folders =
        scope == BatchScope::Library ? settings.chartfolders : folder_args;
    if (folders.empty()) {
        std::printf("No chart folders. Add them in Hydra, or pass folders as arguments.\n");
        return 1;
    }

    print_run_header(db, run, run_rule, game);
    std::printf("Folders    : %zu\n", folders.size());
    for (const std::string& f : folders) std::printf("    %s\n", f.c_str());

    // The scan and the plan it makes. The rescan cache and the scan's list are
    // read only here, so they go when this returns, before the first chart is
    // analyzed; the plan keeps its own copy of each item.
    const hydra::app::BatchPlan plan = [&] {
        std::printf("\nDiscovering charts...\n");
        // The last library scan, if this database has one. A chart whose files
        // are unchanged (sig_unchanged) reuses its hash and song fields instead
        // of being read again. A run over the app's own folders saves its scan
        // as the library afterwards, as Scan library does (D79); a run over
        // folder arguments leaves the library alone.
        auto [scanitems, folder_errors] = hydra::app::discover_charts(
            folders, hydra::app::ScanCallbacks{}, hydra::app::load_scan_cache(store));
        if (scope == BatchScope::Library) {
            if (const std::optional<std::string> problem =
                    hydra::app::save_scan_as_library(store, scanitems))
                std::printf("  ! %s\n", problem->c_str());
        }
        for (const std::string& err : folder_errors) std::printf("  ! %s\n", err.c_str());
        const hydra::GameRules& rules = hydra::app::game_rules(game);
        std::printf(
            "Found %s.\n\n",
            hydra::counted(static_cast<int64_t>(scanitems.size()), rules.song_word, rules.songs_word)
                .c_str());

        // The one plan for this run (D79). A run that fails as a whole (this
        // store read) ends through run_tool.
        return hydra::app::plan_batch(scanitems, hydra::app::charts_with_result(store, run, redo));
    }();

    // The plan was made from this run's own scan just above.
    return run_and_report(plan, run, store, hydra::app::BatchItems::ThisRunsScan, {},
                          worker_count);
}

// Runs `plan` and prints one line per chart and the closing counts. `from` is
// where the plan's items came from (run_batch's argument). `analyze` is
// run_batch's entry analyzer: empty for Clone Hero's chart files.
// `worker_count` is run_batch's: --workers when given, else
// app::batch_worker_count().
int run_and_report(const hydra::app::BatchPlan& plan, const hydra::app::BatchRun& run,
                   hydra::store::RecordStore& store, hydra::app::BatchItems from,
                   const hydra::app::ItemAnalyzer& analyze, int worker_count) {
    auto started = std::chrono::steady_clock::now();

    // Every number printed is run_batch's: the progress for a row arrives
    // before that row's line.
    hydra::app::BatchProgress last;
    std::vector<std::string> failures;

    hydra::app::BatchCallbacks callbacks;
    callbacks.on_progress = [&](const hydra::app::BatchProgress& p) { last = p; };
    // hydra_batch prints one line per failure: app::plain_error_line.
    callbacks.on_error = [&](const std::string& raw_title, const std::string& sentence,
                             const std::string& error) {
        const std::string title = hydra::display_title(raw_title);
        const std::string line = hydra::app::plain_error_line(sentence, error);
        failures.push_back(title + ": " + line);
        std::printf("[%d/%d] FAILED %s: %s\n", last.completed, last.total, title.c_str(),
                    line.c_str());
    };
    callbacks.on_result = [&](const hydra::app::ScanItem& item,
                              const hydra::store::PreparedRecord& prepared) {
        // The artist and the title read the one cleaned form every screen shows.
        std::string label =
            hydra::display_artist(item.artist) + " - " + hydra::display_title(item.title);
        // The score and best path are the record's rank-1 path; a record
        // with no paths has neither (PathSummary::has_scored_best_path).
        const hydra::store::PathSummary summary = prepared.record.summary();
        std::string score =
            summary.has_scored_best_path() ? hydra::group_thousands(*summary.score) : "-";
        const std::string best = prepared.record.best_path_text();
        std::printf("[%d/%d] %10s  %s %s\n", last.completed, last.total, score.c_str(),
                    clip_utf8(label, 52).c_str(), clip_utf8(best, 36).c_str());
        std::fflush(stdout);
    };
    callbacks.analyze_item = analyze;
    hydra::app::run_batch(plan, run, store, worker_count, from, callbacks);

    double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

    // Library rows, every copy of a chart counted (D76), in the app's words.
    std::printf("\n%s in %.1fs.\n",
                hydra::app::batch_counts_text(last.analyzed, last.failed, last.skipped).c_str(),
                elapsed);

    // The first 20 failure lines; the count is the progress's.
    constexpr int kFailuresShown = 20;
    if (last.failed > 0) {
        std::printf("\nFailures:\n");
        const int shown = std::min(last.failed, kFailuresShown);
        for (int i = 0; i < shown; ++i) std::printf("  %s\n", failures[i].c_str());
        if (last.failed > shown)
            std::printf("  ...and %s more.\n", hydra::group_thousands(last.failed - shown).c_str());
    }

    return 0;
}

}  // namespace

int main() { return hydra::app::run_tool(batch_main); }
