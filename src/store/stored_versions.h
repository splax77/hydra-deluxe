// Every version stamp on stored, computed data, in one file (ADR 0018).
//
// A saved row was computed by some build of Hydra. Before this build shows
// it, it asks one question: would this build have computed the same thing?
// Each kind of stored data answers with a stamp saved on the row. A StampRule
// holds the stamp this build writes and every stamp it reads as current, and
// StampRule::is_current is the only place a stored stamp is compared. The
// store's SQL twin of the results check (record_store.cpp) is built from the
// same lists.
//
// None of these is the app version. A release that changes nothing a stamp
// covers keeps every saved row.

#ifndef HYDRA_STORE_STORED_VERSIONS_H
#define HYDRA_STORE_STORED_VERSIONS_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace hydra::store {

template <typename T, size_t N>
struct StampRule {
    T written;                  // the stamp this build writes
    std::array<T, N> accepted;  // every stamp read as current; holds `written`

    constexpr bool is_current(const T& stored) const {
        for (const T& a : accepted)
            if (a == stored) return true;
        return false;
    }
};

// ---- Results (the profiles, records and record_paths tables) ----------------

// The stamp lives on the profile row a record is filed under, not on the
// record itself: RecordStore::profile_id_for finds or files that row
// (record_store.cpp).

// The analysis version. BUMP IT, to the version of the release that ships the
// change, whenever analysis output changes in a way the hydra_rules.ini
// fingerprint doesn't already catch: the engine (src/search), the scoring
// (src/core), the chart readers (src/parse) when a chart reads differently:
// anything a fresh analysis would compute differently. Then shrink `accepted`
// to the new stamp alone. A stale result reads Stale and asks for
// re-analysis. Changes that ship in the same release share one bump (decision
// D23, 2026-10-03). A change to how a saved figure is shown is not a bump:
// Stale is for a change in the analysis, and display text reads what the
// engine already saved (the user's ruling, 2026-10-31). hardest_ms is the
// example: the store saves the engine's own figure (engine_hardest_ms,
// core/model.h) and the screens apply shown_timing when they show it. The
// stamp is only compared as a whole string, never parsed.
inline constexpr StampRule<std::string_view, 1> kResultsStamp{"3.5.2+passedfill", {"3.5.2+passedfill"}};

// The Stage Tour analysis version: kResultsStamp's twin for Stage Tour's own
// database (app::database_file_name), which holds only Stage Tour results.
// BUMP IT by the same rule as kResultsStamp, whenever a Stage Tour analysis
// would compute differently, and only then: a change that alters only Clone
// Hero's results bumps kResultsStamp alone, and the reverse. Changes that
// ship in the same release share one bump. The stamp is only compared as a
// whole string, never parsed.
inline constexpr StampRule<std::string_view, 1> kStageTourResultsStamp{"3.5.2+stagetour",
                                                                       {"3.5.2+stagetour"}};

// Which game's results a database holds, and so which of the two results
// stamps above its rows are written with and read against.
enum class ResultsGame { CloneHero, StageTour };

// The results a store holds: whose (ResultsGame), and for Stage Tour, the
// install they were computed from. A store is told when it opens
// (RecordStore's constructors); Clone Hero's is the default. The install's
// numbers are added after every stamp of kStageTourResultsStamp, the written
// one and each accepted one, so a game update makes every row stamped before
// it read Stale, and a bump of kStageTourResultsStamp still works as it says.
class StoreResults {
public:
    // `game`'s results, with no install named: that game's StampRule as it
    // stands. Implicit, so every opener that names only a game keeps working.
    StoreResults(ResultsGame game = ResultsGame::CloneHero) : game_(game) {}

    // Stage Tour's results for one install: the game's package version, its
    // compiled chart version and Steam's build id for the install. A game
    // update changes the build id, and may change the other two. The caller
    // passes each number from its owner (stagetour::kPackageVersion,
    // parse/stagetour_chart.h kChartVersion, stagetour::InstallSearch::build_id).
    // Throws std::invalid_argument for an empty build id, which could never
    // tell one install's rows from the next.
    static StoreResults stage_tour_install(uint32_t package_version, uint32_t chart_version,
                                           std::string_view steam_build_id) {
        if (steam_build_id.empty())
            throw std::invalid_argument("A Stage Tour store needs the install's Steam build id.");
        StoreResults out(ResultsGame::StageTour);
        out.install_ = " package " + std::to_string(package_version) + " chart " +
                       std::to_string(chart_version) + " build " + std::string(steam_build_id);
        return out;
    }

    ResultsGame game() const { return game_; }

    // Calls `use` with the StampRule this store's rows are written with and
    // read against: the game's own, with the install's numbers after each
    // stamp. The one place that rule is made; the three functions below ask it.
    template <typename Use>
    auto with_rule(Use use) const {
        return game_ == ResultsGame::StageTour ? use(with_install(kStageTourResultsStamp))
                                               : use(with_install(kResultsStamp));
    }

private:
    template <size_t N>
    StampRule<std::string, N> with_install(const StampRule<std::string_view, N>& rule) const {
        StampRule<std::string, N> out;
        out.written = std::string(rule.written) + install_;
        for (size_t i = 0; i < N; ++i) out.accepted[i] = std::string(rule.accepted[i]) + install_;
        return out;
    }

    ResultsGame game_;
    // The install's part of every stamp; empty for a store with no install
    // named, and always for Clone Hero, which stage_tour_install never makes.
    std::string install_;
};

// The Stage Tour results stamp for one install: the stamp a store opened with
// StoreResults::stage_tour_install for the same numbers writes on a row.
inline std::string stage_tour_install_stamp(uint32_t package_version, uint32_t chart_version,
                                            std::string_view steam_build_id) {
    return StoreResults::stage_tour_install(package_version, chart_version, steam_build_id)
        .with_rule([](const auto& rule) { return rule.written; });
}

// The stamp a store holding `results` writes on a row.
inline std::string written_results_stamp(const StoreResults& results) {
    return results.with_rule([](const auto& rule) { return rule.written; });
}

// Whether a row stamped `stored` is current in a store holding `results`:
// that store's StampRule::is_current.
inline bool results_stamp_is_current(const StoreResults& results, std::string_view stored) {
    return results.with_rule([&](const auto& rule) { return rule.is_current(std::string(stored)); });
}

// Every stamp a store holding `results` reads as current: its rule's
// `accepted` list, for the store's SQL twin of results_stamp_is_current.
inline std::vector<std::string> accepted_results_stamps(const StoreResults& results) {
    return results.with_rule([](const auto& rule) {
        return std::vector<std::string>(rule.accepted.begin(), rule.accepted.end());
    });
}

// ---- Scanned chart facts (the charts table) --------------------------------

// How a scan reads a chart's identity and names. BUMP IT (add 1) whenever any
// of these changes what an unchanged file reads as: hash_chart_file (the song
// id rule, song_id_read in app/analysis.cpp), sig_of (the size and mtime fingerprint
// the rescan cache is keyed on), and the song.ini, .sng and .srb metadata
// readers (names, stated length and delay). The sig only says a file is
// unchanged; this stamp says the rows
// read from it still hold what this build would read. Stored once per file,
// as the meta row chart_meta_version. A stale or missing stamp drops the
// whole rescan cache, so the next scan reads every chart once (D51 call 12).
inline constexpr StampRule<int, 1> kChartMetaStamp{6, {6}};

// A build always reads back what it writes.
static_assert(kResultsStamp.is_current(kResultsStamp.written));
static_assert(kStageTourResultsStamp.is_current(kStageTourResultsStamp.written));
static_assert(kChartMetaStamp.is_current(kChartMetaStamp.written));

}  // namespace hydra::store

#endif  // HYDRA_STORE_STORED_VERSIONS_H
