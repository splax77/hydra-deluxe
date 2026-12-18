// Invariant tests for search/ (ScoreGraph + engine + pather).
//
// The engine's best score must be stable across the config knobs that are not
// supposed to change it (search depth, the ms filter), every reported path
// must be internally consistent, and the all-0 pass must honor its contract.
// Most cases here sweep the whole chart corpus; the rest check settings_key
// and graph_build_cap. The SP end cases live in
// test_sp_end.cpp, the passed-over fills in test_fills_and_skips.cpp and the
// tied variants in test_tied_variants.cpp.

#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/dynamics_breakdown.h"
#include "app/path_costs.h"     // build_ladder, cost_list, cost_tier
#include "app/user_messages.h"  // kSomethingWentWrong
#include "chart_text.h"  // testchart::line, section, chart_bytes
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"  // same_pad
#include "core/replay.h"
#include "core/scoring.h"
#include "core/sqout_chord.h"
#include "core/squeeze_rating.h"
#include "corpus_fixtures.h"  // sweep_settings, kSweepDepthScores
#include "corpus_util.h"
#include "doors/path_door.h"
#include "doors/score_graph_door.h"
#include "load_util.h"  // load_songbytes_chart
#include "overlap_chart.h"  // overlap_song
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "pathbuilder/pb_coach.h"  // impossible_window_text, coach_list
#include "record_fixtures.h"
#include "search/engine.h"
#include "search/graph.h"
#include "search/pather.h"
#include "song_digest.h"  // record_hash
#include "store/record_store.h"

using namespace hydra;

namespace {

// What a sweep over the corpus found, one chart at a time.
struct SweepTally {
    int mismatches = 0;
    int rejected = 0;  // charts the engine threw ChartFileError on
};

// Runs one chart's `check`, which returns "" when the chart passes, or what is
// wrong. A ChartFileError is counted as a reject, so the sweep cannot quietly
// shrink; the first eight bad charts fail by name.
template <class Check>
void sweep_chart(SweepTally& tally, const std::string& path, Check check) {
    std::string d;
    try {
        d = check();
    } catch (const ChartFileError&) {
        ++tally.rejected;
        return;
    }
    if (!d.empty() && ++tally.mismatches <= 8)
        CHECK_MESSAGE(false, path << " " << d);
}

// Every sweep that uses sweep_chart ends with no mismatches and no rejects.
void check_sweep_tally(const SweepTally& tally) {
    CHECK(tally.mismatches == 0);
    CHECK(tally.rejected == 0);
}

// The number of charts the corpus scan lists: every sweep below visits each
// one, so a sweep that checked fewer lost a chart on the way.
int corpus_chart_count() { return static_cast<int>(corpus::chart_paths().size()); }

// Does the corpus chart at `path` load with notes? Every chart the corpus scan
// lists has Expert drum notes, so one that loads empty fails here by name
// rather than being passed over.
bool loads_notes(const Song& song, const std::string& path) {
    CHECK_MESSAGE(!song.is_empty(), path << " loads with no notes");
    return !song.is_empty();
}

// The sweeps' depth and settings live in corpus_fixtures.h, so another file's
// corpus loop can ask for the same records.
using corpus::kSweepDepthScores;
using corpus::sweep_settings;

// The Path limit the sweeps search under, in ms: one player-pickable limit
// that every sweep shares, so the limit-walk case reuses the invariants
// case's cached records.
constexpr double kSweepLimitMs = 20.0;

// Adds `why` to a list of what went wrong, so a chart reports every reason.
void add_reason(std::string& d, const std::string& why) {
    if (!d.empty()) d += "; ";
    d += why;
}

}  // namespace

TEST_CASE("search invariants hold across the corpus and config knobs") {
    int charts = 0;
    SweepTally tally;

    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;

        sweep_chart(tally, path, [&]() -> std::string {
            std::string d;
            // Depth asks for more alternate paths and must not move the
            // optimum; the ms filter is a constraint, so a path it keeps
            // can tie the unconstrained best but never score above it.
            const HydraRecord& shallow = corpus::analyzed(path, sweep_settings(0, std::nullopt));
            const HydraRecord& deep =
                corpus::analyzed(path, sweep_settings(kSweepDepthScores, std::nullopt));
            const HydraRecord& filtered =
                corpus::analyzed(path, sweep_settings(kSweepDepthScores, kSweepLimitMs));

            if (shallow.paths.empty()) add_reason(d, "no paths");
            if (deep.paths.empty()) add_reason(d, "no paths at the sweep depth");
            if (!d.empty()) return d;

            const int64_t best = shallow.paths.front().totalscore();
            if (deep.paths.front().totalscore() != best)
                add_reason(d, "depth changed the best score");
            if (!filtered.paths.empty() && filtered.paths.front().totalscore() > best)
                add_reason(d, "ms filter scored above the unconstrained best");
            if (deep.paths.size() < shallow.paths.size())
                add_reason(d, "deeper search returned fewer paths");

            // Paths come out best-first, and every path in a record
            // reports the same chart notecount.
            int64_t prev = INT64_MAX;
            const int notecount = deep.paths.front().notecount;
            for (const Path& p : deep.paths) {
                std::string bad;
                if (p.totalscore() > prev) add_reason(bad, "paths not sorted by score");
                prev = p.totalscore();
                if (p.notecount != notecount) add_reason(bad, "notecount varies between paths");
                if (PathTestDoor::tied_count(p) < 1) add_reason(bad, "stored tied count below 1");
                if (!bad.empty()) {
                    add_reason(d, p.pathstring() + ": " + bad);
                    break;
                }
            }
            return d;
        });
    }

    check_sweep_tally(tally);
    CHECK(charts == corpus_chart_count());
    MESSAGE("checked " << charts << " charts");
}

// The engine walks an activation's timings on its own flat records
// (Engine::act_within_limit); the stored record walks them again
// (Path::within_ms_limit, through Activation::within_ms_limit). Both must give
// one answer. Two directions, on the invariants case's cached records:
// every path the engine kept under the limit passes the model's walk (a path
// that ties the unconstrained optimum is exempt on purpose, D51 call 2), and
// no path the model's walk passes outscores the engine's filtered best.
TEST_CASE("the engine's limit walk agrees with Activation::within_ms_limit") {
    constexpr double kLimitMs = kSweepLimitMs;
    int charts = 0, kept_checked = 0, model_rejected = 0;
    SweepTally tally;

    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        if (!loads_notes(song, path)) continue;

        sweep_chart(tally, path, [&]() -> std::string {
            std::string d;
            const HydraRecord& deep =
                corpus::analyzed(path, sweep_settings(kSweepDepthScores, std::nullopt));
            const HydraRecord& filtered =
                corpus::analyzed(path, sweep_settings(kSweepDepthScores, kLimitMs));
            if (deep.paths.empty()) return "no paths at the sweep depth";
            ++charts;
            const int64_t optimum = deep.paths.front().totalscore();

            for (const Path& p : filtered.paths) {
                if (p.totalscore() == optimum) continue;
                ++kept_checked;
                if (!p.within_ms_limit(kLimitMs)) {
                    d = "engine kept a path the model's walk rejects: " + p.pathstring();
                    break;
                }
            }

            std::optional<int64_t> model_best;
            for (const Path& p : deep.paths) {
                if (!p.within_ms_limit(kLimitMs)) {
                    ++model_rejected;
                    continue;
                }
                if (!model_best) model_best = p.totalscore();
            }
            if (d.empty() && model_best &&
                (filtered.paths.empty() || *model_best > filtered.paths.front().totalscore()))
                d = "engine dropped a path the model's walk keeps, scoring " +
                    std::to_string(*model_best);
            return d;
        });
    }

    check_sweep_tally(tally);
    CHECK(charts == corpus_chart_count());
    // Each direction above is a check only if the corpus gave it a path to
    // judge; a direction with none would pass with nothing tested.
    const std::string no_kept =
        "no kept path below the optimum: the engine-keeps direction tested nothing";
    CHECK_MESSAGE(kept_checked > 0, no_kept);
    const std::string no_rejected =
        "no deep path over the limit: the engine-drops direction tested nothing";
    CHECK_MESSAGE(model_rejected > 0, no_rejected);
    MESSAGE("checked " << charts << " charts, " << kept_checked << " kept paths, "
                       << model_rejected << " deep paths over the limit");
}

namespace {

// Every stored path of `rec`, variants included, in walk order.
void each_stored_path(const std::vector<Path>& paths, const std::function<void(const Path&)>& f) {
    for (const Path& p : paths) {
        f(p);
        each_stored_path(p.variants, f);
    }
}

}  // namespace

// The Notes column is the chart's note total, one fact about the chart, so
// every path and variant stores the same number.
TEST_CASE("note total: the engine, the Song and the Dynamics tab agree on every corpus chart") {
    // Under each 2x Bass setting: the Song's note count, every stored path's
    // notecount, and the Dynamics tab's Totals (counted from its own 2x-kept
    // parse, then played_total for the setting) are one number. The sweep
    // depth keeps many paths and variants for the check to walk.
    int checked_off = 0, checked_on = 0, rejected = 0;
    for (const std::string& path : corpus::chart_paths()) {
        for (const bool bass2x : {false, true}) {
            CAPTURE(path);
            CAPTURE(bass2x);
            const Song& song = corpus::song(path, ChartReading{Difficulty::Expert, true, bass2x});
            if (!loads_notes(song, path)) continue;
            const int total = song.note_count();

            const app::DynamicsBreakdown bd =
                app::count_dynamics(corpus::song(
                    path, ChartReading{Difficulty::Expert, true, app::kDynamicsParseBass2x}));
            CHECK(bd.played_total(bass2x).all() == total);

            app::AnalysisSettings a;
            static_cast<SearchSettings&>(a) = sweep_settings(kSweepDepthScores, std::nullopt);
            a.bass2x = bass2x;
            const HydraRecord* rec = nullptr;
            try {
                rec = &corpus::analyzed(path, a);
            } catch (const ChartFileError&) {
                ++rejected;  // counted, so the sweep cannot quietly shrink
                continue;
            }
            each_stored_path(rec->paths,
                             [&](const Path& p) { CHECK(p.notecount == total); });
            ++(bass2x ? checked_on : checked_off);
        }
    }
    CHECK(rejected == 0);
    // Each listed chart, once with 2x Bass off and once on.
    CHECK(checked_off == corpus_chart_count());
    CHECK(checked_on == corpus_chart_count());
    MESSAGE("checked " << checked_off << " charts with 2x Bass off and " << checked_on << " on");
}

// A multiplier squeeze depends on the combo alone, and a full-combo path
// never breaks combo, so the list is one fact about the chart. The graph
// finds it once; analyze_chart hands that one list to the record.
TEST_CASE("the graph finds the chart's multiplier squeezes once in chart order") {
    int charts = 0, with_squeezes = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;

        // Every chord, at the combo before it read off chord_score_table's
        // row for that chord, that MultSqueeze::applies (the rule's owner)
        // calls a multiplier squeeze.
        const ChordScoreTable table = chord_score_table(song, core::SqOutRule::FirstNote);
        std::vector<MultSqueeze> want;
        for (size_t i = 0; i < song.sequence.size(); ++i)
            if (MultSqueeze::applies(song.sequence[i].chord, table.rows[i].combo_before))
                want.emplace_back(song.sequence[i].chord, table.rows[i].combo_before);

        const ScoreGraph graph = ScoreGraphTestDoor::build(song, kCloneHeroSpCap);
        CHECK_MESSAGE(graph.multsqueezes() == want, path);
        // The record holds the graph's one list, on every chart. Depth 0 is
        // the invariants case's shallow record, so this reuses its cache.
        CHECK_MESSAGE(
            corpus::analyzed(path, sweep_settings(0, std::nullopt)).multsqueezes == want, path);
        if (!want.empty()) ++with_squeezes;
    }
    CHECK(charts == corpus_chart_count());
    // The corpus holds such chords: a reading of the .chart files' Expert
    // drums finds a chord of a cymbal and a tom or kick (notes worth different
    // points) whose first and last notes sit either side of a 10-note
    // multiplier step on several charts, Polyphia - 87 among them. So a list empty
    // on every chart means the rule stopped finding them.
    CHECK(with_squeezes > 0);
}

// The legacy Clone Hero 1.0 fill rule is a whole different spawn deadline, so
// it reshapes which activations exist at all. That must still produce a normal,
// complete record -- the score itself is not pinned here (it is a different
// game's answer, and tests/test_fill_deadline.cpp pins the math instead).
TEST_CASE("legacy fill deadline analyzes every corpus chart end to end") {
    int charts = 0, analyzed = 0;
    SweepTally tally;

    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;

        sweep_chart(tally, path, [&]() -> std::string {
            SearchSettings cfg = sweep_settings(0, std::nullopt);
            cfg.fill_rule = FillDeadlineRule::Ch10;
            const HydraRecord legacy = analyze_chart(song, cfg);
            std::string d;
            // The record names the rule it ran under (analyze_chart stamps
            // it from the settings) and the cap it was given. The search
            // always returns a path, one with no activations at the least.
            if (legacy.fill_rule != FillDeadlineRule::Ch10)
                add_reason(d, "record does not name the 1.0 fill rule");
            if (legacy.sp_cap != cfg.sp_cap) add_reason(d, "record lost the SP cap");
            if (legacy.paths.empty()) add_reason(d, "no paths");
            if (d.empty()) ++analyzed;
            return d;
        });
    }

    check_sweep_tally(tally);
    CHECK(charts == corpus_chart_count());
    CHECK(analyzed == charts);
}

namespace {

// What a walk over every activation of every corpus chart found.
struct CorpusActivationRun {
    int charts = 0, mismatches = 0;
    int rejected = 0;  // charts the engine threw ChartFileError on
};

// Walks every activation of every corpus chart, analyzed with the settings
// below. `check` is called with the chart's song and one activation; it
// returns "" when the activation passes, or what is wrong. A chart stops at
// its first bad activation, and the first eight bad charts fail by name.
template <class Check>
CorpusActivationRun check_every_corpus_activation(Check check) {
    CorpusActivationRun run;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        if (!loads_notes(song, path)) continue;

        const HydraRecord* record = nullptr;
        try {
            record = &corpus::analyzed(path, sweep_settings(kDefaultDepthValue, std::nullopt));
        } catch (const ChartFileError&) {
            ++run.rejected;
            continue;
        }
        ++run.charts;

        std::string d;
        for (const Path* p : record->all_paths()) {
            for (const Activation& act : p->all_activations()) {
                d = check(song, act);
                if (!d.empty()) break;
            }
            if (!d.empty()) break;
        }
        if (!d.empty() && ++run.mismatches <= 8)
            CHECK_MESSAGE(false, path << " " << d);
    }
    return run;
}

}  // namespace

// The engine stamps each activation with its frontend transfer scales and its
// SP-end steps at copy-out. Across the corpus, every fresh activation holds a
// known, positive scale for its SP end and each SqIn (the ratios the squeeze
// detail lines and eff. figures show), a deactivation tick, and backend rows
// that all measure from that one SP end.
TEST_CASE("every fresh activation stores known transfer scales and backends from its SP end") {
    int acts = 0, nonflat = 0;

    const CorpusActivationRun run = check_every_corpus_activation(
        [&](const Song& song, const Activation& act) -> std::string {
            ++acts;
            if (const std::string why = corpus::unknown_scale_reason(act); !why.empty())
                return why;
            // Non-flat counts the SP end's scale and every SqIn's scale.
            // unknown_scale_reason above proved each one known.
            auto flat = [](const TransferScale& s) {
                return !is_scaled(s.early) && !is_scaled(s.late);
            };
            bool any_scaled = !flat(*act.transfer_post);
            for (size_t k = 0; k < act.sqinouts.size(); ++k)
                if (act.sqinouts[k].kind == SqueezeKind::SqIn && !flat(*stored_scale(act, k)))
                    any_scaled = true;
            if (any_scaled) ++nonflat;

            // Copy-out stamps deact_tick on every activation it produces, so
            // a record fresh off the engine should never be missing it.
            if (!act.deact_tick().has_value()) return "activation missing deact_tick";

            // Every backend row's offset is offset_from_sp_end from the
            // node deact_tick names. If a row measured from any other SP end,
            // the backend rows and deact_tick would describe two different SP
            // ends. Both sides read the same Timecodes, so they agree exactly.
            const double sp_end_ms = song.timecode(*act.deact_tick()).ms();
            for (const BackendSqueeze& b : act.backends) {
                if (!b.has_offset()) continue;
                if (b.offset() != offset_from_sp_end(b.timecode.ms(), sp_end_ms))
                    return "a backend row measures from another SP end than deact_tick";
            }
            return "";
        });

    CHECK(run.mismatches == 0);
    CHECK(run.rejected == 0);
    CHECK(run.charts == corpus_chart_count());
    // A walk that met no activation checked nothing, so it fails.
    CHECK(acts > 0);
    MESSAGE("checked " << acts << " activations on " << run.charts << " charts ("
                       << nonflat << " with a non-flat scale)");
}

// An activation that squeezes a note out of SP ends its SP on that note, so
// the note is hit after SP is gone -- and every note after it is hit later
// still. None of them can be a backend squeeze. The deactivation edge holds
// backends for every path that deactivates there, squeezed out or not, so the
// record build has to trim per activation; this pins that it does.
TEST_CASE("no activation keeps backends past its squeezed-out note") {
    int sqout_acts = 0;

    const CorpusActivationRun run = check_every_corpus_activation(
        [&](const Song&, const Activation& act) -> std::string {
            bool has_sqout = false;
            for (const SPSqueeze& sq : act.sqinouts)
                if (sq.kind == SqueezeKind::SqOut) has_sqout = true;
            if (!has_sqout) return "";
            ++sqout_acts;

            // The engine stamps the squeezed-out chord's tick; everything is
            // compared by tick, never by ms.
            if (!act.squeezed_out_tick()) return "squeeze-out activation missing sqout_tick";
            int on_sqout = 0;
            for (const BackendSqueeze& b : act.backends) {
                const core::SqOutPosition pos =
                    core::sqout_position(b.timecode.ticks(), act.squeezed_out_tick());
                if (pos == core::SqOutPosition::After) return "backend past the sqout note";
                if (pos == core::SqOutPosition::Exact) ++on_sqout;
            }
            if (on_sqout != 1) return "not exactly one backend row on the sqout tick";
            return "";
        });

    CHECK(run.mismatches == 0);
    CHECK(run.rejected == 0);
    CHECK(run.charts == corpus_chart_count());
    // The corpus holds squeeze-outs (I'm A Believer's path 4 has one at the SP
    // end, as test_activation_rows.cpp reads); a walk that met none checked
    // nothing, so it fails.
    CHECK(sqout_acts > 0);
    MESSAGE("checked " << sqout_acts << " squeeze-out activations on " << run.charts
                       << " charts");
}

// The all-0 pass is a second, constrained search: the best path that skips no
// fill (or passes over only an E1, D102) and whose every timing is 0 ms or
// easier (D85). Two searches answer the same question from both sides. The
// all-0 pass never scores above the unconstrained optimum. And no path the
// full search keeps at the sweep depth that the all-0 rule and the 0 ms limit
// accept (a 0 ms timing or an E1 included) outscores the all-0 pass's best,
// nor exists on a chart where the all-0 pass found nothing.
TEST_CASE("search_allzero finds the best all-0 path the full search holds") {
    int charts = 0, mismatches = 0, found = 0;

    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;

        const ScoreGraph graph = ScoreGraphTestDoor::build(song, kCloneHeroSpCap);
        const std::vector<Path> allzero = search_allzero(graph);
        std::optional<int64_t> allzero_best;
        for (const Path& p : allzero)
            if (!allzero_best || p.totalscore() > *allzero_best) allzero_best = p.totalscore();
        if (allzero_best) ++found;

        const HydraRecord& full =
            corpus::analyzed(path, sweep_settings(kSweepDepthScores, std::nullopt));
        std::string d;
        if (full.paths.empty()) add_reason(d, "no paths at the sweep depth");
        if (allzero_best && !full.paths.empty() &&
            *allzero_best > full.paths.front().totalscore())
            add_reason(d, "all-0 best scores above the optimum");
        for (const Path* p : full.all_paths()) {
            if (!p->is_allzero() || !p->within_ms_limit(0.0)) continue;
            if (!allzero_best)
                add_reason(d, "all-0 pass found nothing, full search holds " + p->pathstring());
            else if (p->totalscore() > *allzero_best)
                add_reason(d, "full search's all-0 path outscores the all-0 pass: " +
                                  p->pathstring());
            if (!d.empty()) break;
        }
        if (!d.empty() && ++mismatches <= 8)
            CHECK_MESSAGE(false, path << " " << d);
    }

    CHECK(mismatches == 0);
    CHECK(charts == corpus_chart_count());
    MESSAGE("checked " << charts << " charts, " << found << " with an all-0 path");
}

// A squeeze-in whose note sits exactly on the SP end needs 0.0 ms
// (SPSqueeze::needs_no_timing), and the library saves the engine's own figure
// (engine_hardest_ms) and shows it through shown_timing. So on every corpus
// chart, at the GUI's default settings, each activation with a squeeze-in at
// exactly 0 has a timing, and every saved row shows the timing its path's
// difficulty() gives, the squeeze-in at 0 included.
TEST_CASE("corpus: squeeze-ins at exactly 0 and what they change") {
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int charts = 0;
    // Activations with a squeeze-in at 0, over every kept path, the main
    // search's and the all-0 pass's, as test_pathstring_read.cpp walks them.
    int sqin_at_zero_acts = 0;
    // Saved rows whose path walks such an activation.
    int sqin_at_zero_rows = 0;

    for (const std::string& chart : corpus::chart_paths()) {
        const Song& song = corpus::song(chart, cfg.reading());
        ++charts;
        if (!loads_notes(song, chart)) continue;
        const HydraRecord& rec = corpus::analyzed(chart, cfg);

        // Does this activation hold a squeeze-in on exactly the SP end?
        const auto has_sqin_at_zero = [](const Activation& a) {
            return std::any_of(a.sqinouts.begin(), a.sqinouts.end(), [](const SPSqueeze& sq) {
                return sq.kind == SqueezeKind::SqIn && sq.offset_ms == 0.0;
            });
        };

        std::vector<const Path*> kept = rec.all_paths();
        const std::vector<const Path*> allzero = rec.all_allzero_paths();
        kept.insert(kept.end(), allzero.begin(), allzero.end());
        for (const Path* p : kept)
            for (const Activation& a : p->walk_activations()) {
                if (!has_sqin_at_zero(a)) continue;
                ++sqin_at_zero_acts;
                CHECK_MESSAGE(a.difficulty().has_value(),
                              chart << " " << p->pathstring()
                                    << ": a squeeze-in at 0 left the activation untimed");
            }

        const store::RecordRow row = store::record_of(store::ChartHash(), rec);
        const std::vector<const Path*> ranked = rec.all_paths();
        // record_of counts every kept path but saves only the first
        // kPathsPerRecord of them (record_store.h).
        CHECK(row.pathcount == static_cast<int>(ranked.size()));
        CHECK(row.paths.size() ==
              (std::min)(ranked.size(), static_cast<size_t>(store::kPathsPerRecord)));
        if (row.paths.size() != (std::min)(ranked.size(), static_cast<size_t>(store::kPathsPerRecord)))
            continue;
        for (size_t i = 0; i < row.paths.size(); ++i) {
            const store::PathRow& saved = row.paths[i];
            const Path& path = *ranked[i];
            // record_of keeps all_paths() in order; a row paired with another
            // path would make the comparison below meaningless.
            CHECK(saved.path == path.pathstring());
            CHECK(saved.score == path.totalscore());
            // A fresh row shows what Path::difficulty() shows: saving the
            // engine's figure changes nothing on screen.
            CHECK_MESSAGE(shown_timing(saved.hardest_ms) == path.difficulty(),
                          chart << " " << saved.path << ": shown timing differs");
            const ActivationWalk acts = path.walk_activations();
            if (std::any_of(acts.begin(), acts.end(), has_sqin_at_zero)) {
                ++sqin_at_zero_rows;
                CHECK_MESSAGE(shown_timing(saved.hardest_ms).has_value(),
                              chart << " " << saved.path
                                    << ": a squeeze-in at 0 saved a row that shows no timing");
            }
        }
    }

    CHECK(charts == corpus_chart_count());
    // The corpus holds best paths whose hardest timing is a squeeze-in at
    // exactly 0, so a walk that meets none lost them on the way.
    CHECK(sqin_at_zero_acts > 0);
    CHECK(sqin_at_zero_rows > 0);
}

// The graph stores one backend row per chord, in chart order: row i is the
// song's chord i, at its tick.
TEST_CASE("score graph: one backend row per chord, in chart order") {
    int charts = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;
        const ScoreGraph graph = ScoreGraphTestDoor::build(song, kCloneHeroSpCap);
        const std::vector<BackendSqueeze>& rows = graph.all_backends();
        CHECK_MESSAGE(rows.size() == song.sequence.size(), path);
        if (rows.size() != song.sequence.size()) continue;
        for (size_t i = 0; i < rows.size(); ++i) {
            const SongTimestamp& chord = song.sequence[i];
            if (rows[i].timecode.ticks() != chord.timecode.ticks() ||
                !(rows[i].chord == chord.chord)) {
                CHECK_MESSAGE(false, path << ": backend row " << i << " is not the chord at tick "
                                          << chord.timecode.ticks());
                break;
            }
        }
    }
    CHECK(charts == corpus_chart_count());
}

namespace {

// The hand-built three-phrase song (record_fixtures.h), for the 4-bar case
// below.
using test::mid_sp_phrase_song;

}  // namespace

// run_search takes its knobs in one EngineOptions value, so no two flags can
// be swapped at a call site. Each knob must still do its own job, on every
// corpus chart: the all-0 options' hard 0 ms limit holds every path the
// search returns inside 0 ms (search_allzero's own filter reads no timing),
// and pinning the best path's activation ticks hands that path back.
TEST_CASE("run_search: EngineOptions carries each knob to the engine") {
    int charts = 0, pinned_charts = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;
        CAPTURE(path);
        const ScoreGraph graph = ScoreGraphTestDoor::build(song, kCloneHeroSpCap);

        for (const Path& p : search_allzero(graph))
            CHECK_MESSAGE(p.within_ms_limit(0.0), "all-0 path past 0 ms: " << p.pathstring());

        // The defaults are a plain best-path search: score depth 0, no limit.
        const std::vector<Path> best = run_search(graph, EngineOptions{});
        CHECK_FALSE(best.empty());
        if (best.empty()) continue;
        // A chart with no Star Power phrase has nothing to pin.
        if (best.front().activations.empty()) continue;
        ++pinned_charts;

        EngineOptions pinned;
        pinned.depth_mode = DepthMode::Points;
        pinned.depth_value = kKeepEveryPathBand;
        const std::vector<int64_t> ticks = test::act_ticks(best.front());
        pin_windows(pinned, activation_pins(ticks));
        const std::vector<Path> again = run_search(graph, pinned);
        CHECK_FALSE(again.empty());
        if (again.empty()) continue;
        CHECK(again.front().pathstring() == best.front().pathstring());
        CHECK(again.front().totalscore() == best.front().totalscore());
    }
    CHECK(charts == corpus_chart_count());
    // Most corpus charts have Star Power phrases, so a walk that pinned
    // none lost them on the way.
    CHECK(pinned_charts > 0);
}

// The test cache keys a stored analysis by corpus::settings_key. Equal
// settings give equal keys, and each SearchSettings field must move the key,
// so a field left out of it shows up here.
TEST_CASE("settings_key: equal settings share a key, and every field moves it") {
    const SearchSettings plain{};
    const std::string key = corpus::settings_key(plain);
    CHECK(corpus::settings_key(SearchSettings{}) == key);

    // This binding names every SearchSettings field in declaration order
    // (src/search/pather.h), so a new field stops the build here until it
    // gets its own binding name and its own moved() line below.
    [[maybe_unused]] const auto& [field_depth_mode, field_depth_value, field_ms_filter,
                                  field_safe_paths, field_sp_cap, field_fill_rule,
                                  field_early_fill_window_ms, field_rules] = plain;

    // One field moved off the default must move the key.
    const auto moved = [&](const char* field, SearchSettings s) {
        INFO("changed field " << field);
        CHECK(corpus::settings_key(s) != key);
    };
    SearchSettings s = plain;
    s.depth_mode = DepthMode::Points;
    moved("depth_mode", s);
    s = plain;
    s.depth_value = plain.depth_value + 1;
    moved("depth_value", s);
    s = plain;
    s.ms_filter = 10.0;
    moved("ms_filter", s);
    s = plain;
    s.safe_paths = !plain.safe_paths;
    moved("safe_paths", s);
    s = plain;
    s.sp_cap = plain.sp_cap - 1;
    moved("sp_cap", s);
    s = plain;
    s.fill_rule = plain.fill_rule == FillDeadlineRule::Ch10 ? FillDeadlineRule::Ch11
                                                            : FillDeadlineRule::Ch10;
    moved("fill_rule", s);
    s = plain;
    s.early_fill_window_ms = plain.early_fill_window_ms + 25.0;
    moved("early_fill_window_ms", s);
    s = plain;
    s.rules.max_tied_paths += 1;
    moved("rules", s);
}

// analyze_chart builds the graph for Clone Hero's 4 bars only as tall as the
// song has phrases (graph_build_cap). A graph built a flat 4 bars tall gives
// the same answer: a song with p phrases never holds more than p bars, so a
// p-bar ceiling clamps nothing a 4-bar ceiling would not. This pins it field by
// field (digest::record_hash).
TEST_CASE("a 4-bar graph built at the song's phrase count stores the same paths") {
    // Builds `song` both ways and checks the two records hash the same; `name`
    // says which song failed.
    const auto same_paths = [](const Song& song, const std::string& name) {
        const int build_cap = graph_build_cap(kCloneHeroSpCap, song.sp_phrase_count());
        CHECK_MESSAGE(build_cap < kCloneHeroSpCap, name);

        const ScoreGraph g_tall = ScoreGraphTestDoor::build(song, kCloneHeroSpCap);
        const ScoreGraph g_built = ScoreGraphTestDoor::build(song, build_cap);
        // The app's default depth, so each record keeps alternate paths too.
        EngineOptions options;
        options.depth_value = kDefaultDepthValue;
        HydraRecord tall, built;
        tall.sp_cap = kCloneHeroSpCap;
        built.sp_cap = kCloneHeroSpCap;
        tall.paths = run_search(g_tall, options);
        built.paths = run_search(g_built, options);
        tall.allzero_paths = search_allzero(g_tall);
        built.allzero_paths = search_allzero(g_built);

        const auto tall_hash = digest::record_hash(tall);
        const auto built_hash = digest::record_hash(built);
        CHECK_MESSAGE(tall_hash == built_hash,
                      name << " (" << song.sp_phrase_count() << " phrases): 4-bar hash "
                           << tall_hash << ", built hash " << built_hash);
    };

    // Hand-built, three phrases, one of them collected mid-SP.
    same_paths(mid_sp_phrase_song(), "mid_sp_phrase_song");

    int charts = 0, real_compared = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;
        if (song.sp_phrase_count() >= kCloneHeroSpCap) continue;  // nothing to clamp
        same_paths(song, path);
        ++real_compared;
    }
    CHECK(charts == corpus_chart_count());
    // The corpus holds charts with no Expert drums Star Power phrase at all
    // (IB24's Apex and Blight among them), so a walk that compared no real
    // chart lost them on the way.
    CHECK(real_compared > 0);
}

TEST_CASE("graph_build_cap: never taller than the song's phrases, never below one") {
    const int cap = kCloneHeroSpCap;
    const int more_phrases_than_cap = cap * 2;
    const int fewer_phrases_than_cap = cap - 1;
    const int no_phrases = 0;
    const int one_level = 1;

    CHECK(graph_build_cap(cap, more_phrases_than_cap) == cap);
    CHECK(graph_build_cap(cap, fewer_phrases_than_cap) == fewer_phrases_than_cap);
    CHECK(graph_build_cap(cap, no_phrases) == one_level);
    // The meter's own height, which graph_build_cap reads, has no floor of
    // its own, and with no cap it is the phrase count.
    CHECK(max_sp_bars(cap, more_phrases_than_cap) == cap);
    CHECK(max_sp_bars(cap, fewer_phrases_than_cap) == fewer_phrases_than_cap);
    CHECK(max_sp_bars(cap, no_phrases) == no_phrases);
    CHECK(max_sp_bars(std::nullopt, more_phrases_than_cap) == more_phrases_than_cap);
}

// ---- Safe paths (EngineOptions::safe_paths) --------------------------------
// Every check below judges a path by the two Dynamic Hit Window owners
// themselves, squeeze_window_ends and early_fill_row (core/note_window.h),
// never by a rule of its own.

namespace {

// How many of `act`'s rows read short: each squeeze's row and its early fill
// row. An owner that gives no row adds nothing. `timing` is the song's, the
// one `chords` was built under. Every search these tests judge runs under the
// default rules (SearchSettings), so the row asks with their squeeze-out rule.
int act_short_rows(const Activation& act, const ChordTimes& chords, const SongTiming& timing) {
    int n = 0;
    for (size_t k = 0; k < act.sqinouts.size(); ++k) {
        const std::optional<WindowEnds> row =
            squeeze_window_ends(act, k, chords, &timing, core::default_rules().sqout_rule);
        if (row && row->is_short()) ++n;
    }
    const std::optional<WindowEnds> fill = early_fill_row(act, chords);
    if (fill && fill->is_short()) ++n;
    return n;
}

// The same over every activation `path` walks, its variant tail included.
int short_rows(const Path& path, const ChordTimes& chords, const SongTiming& timing) {
    int n = 0;
    for (const Activation& act : path.walk_activations()) n += act_short_rows(act, chords, timing);
    return n;
}

// `path`'s activations in the order it walks them, its variant tail included.
std::vector<const Activation*> walked(const Path& path) {
    std::vector<const Activation*> out;
    for (const Activation& act : path.walk_activations()) out.push_back(&act);
    return out;
}

// Test::path_identities, keeping only the paths with no short row.
std::set<std::string> safe_identities(const std::vector<Path>& roots, const ChordTimes& chords,
                                      const SongTiming& timing) {
    std::set<std::string> out;
    for (const Path* p : flatten_paths(roots))
        if (short_rows(*p, chords, timing) == 0) out.insert(path_identity(*p));
    return out;
}

// The app's default settings with Safe paths set to `on`.
SearchSettings safe_settings(bool on) {
    SearchSettings s;
    s.safe_paths = on;
    return s;
}

}  // namespace

// Tests A, G, H and I over the corpus (testdata/input), at the default
// settings with Safe paths on. A: no returned main-list path, nor any tied
// variant under it, holds a short row. G: the main search never empties. H:
// the all-0 paths' short rows are counted and printed; a count above 0 goes
// to the user with the chart, it does not fail here. I: early_fill_row is
// unset on every activation without the early fill badge and is
// early_fill_window_end on every one with it.
TEST_CASE("safe paths: no main-list path holds a short row, and the search never empties") {
    int charts = 0, searched = 0, paths_walked = 0, short_found = 0, emptied = 0;
    int allzero_walked = 0, allzero_short = 0, badge_acts = 0, plain_acts = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;
        CAPTURE(path);
        const ChordTimes chords = chord_times(song);
        HydraRecord record;
        try {
            record = analyze_chart(song, safe_settings(true));
        } catch (const std::exception& e) {
            ++emptied;
            MESSAGE("safe paths: the main search emptied on " << path << ": " << e.what());
            continue;
        }
        ++searched;
        CHECK(record.safe_paths);
        for (const Path* p : record.all_paths()) {
            ++paths_walked;
            const int n = short_rows(*p, chords, song.timing());
            short_found += n;
            CHECK_MESSAGE(n == 0, "short row on " << p->pathstring());
            for (const Activation& act : p->walk_activations()) {
                const std::optional<WindowEnds> row = early_fill_row(act, chords);
                if (!act.is_e_critical()) {
                    ++plain_acts;
                    CHECK_FALSE(row.has_value());
                    continue;
                }
                ++badge_acts;
                const std::optional<WindowEnds> owner = early_fill_window_end(act, chords);
                CHECK(row.has_value() == owner.has_value());
                if (row.has_value() != owner.has_value()) continue;
                if (row) CHECK(row->safe_ms == owner->safe_ms);
            }
        }
        for (const Path* p : best_allzero_paths(record)) {
            ++allzero_walked;
            const int n = short_rows(*p, chords, song.timing());
            allzero_short += n;
            if (n > 0) MESSAGE("safe paths: all-0 short row on " << path << ": " << p->pathstring());
        }
    }
    MESSAGE("safe paths main list: " << searched << " charts searched, " << paths_walked
                                     << " paths walked, " << short_found << " short rows found");
    MESSAGE("safe paths emptied: " << emptied << " charts");
    MESSAGE("safe paths all-0: " << allzero_walked << " paths walked, " << allzero_short
                                 << " short rows found");
    CHECK(charts == corpus_chart_count());
    CHECK(short_found == 0);
    CHECK(emptied == 0);
    // Test I needs both kinds of activation to mean anything.
    CHECK(badge_acts > 0);
    CHECK(plain_acts > 0);
}

// Test B, on real corpus charts. With every path kept (kKeepEveryPathBand,
// option off), the safe search's list is exactly that list with its
// short-row paths taken out by the owners, the same path strings at the same
// scores, and the safe top is the best of those. A path judged too late could
// knock a safe path out before it was dropped, and this fails then.
//
// Which charts: every corpus chart, in corpus order, that passes two rules.
// Size: a keep-everything search keeps every distinct score, so it is run
// only where the sweeps' own "Within kSweepDepthScores scores" search of the
// same chart (cached by corpus::analyzed) kept fewer scores than that depth
// allows, which means its depth cut nothing and the keep-everything search is
// no bigger than the one every sweep already runs. Short row: the
// keep-everything list holds at least one path with a short row, so there is
// something for the option to take out. A test that found no such chart
// would check nothing, so it fails.
TEST_CASE("safe paths: nothing safe is lost at the keep-everything band") {
    // Each of `paths` as its path string and score. A multiset, so two paths
    // that read alike both count.
    const auto strings_and_scores = [](const std::vector<const Path*>& paths) {
        std::multiset<std::pair<std::string, int64_t>> out;
        for (const Path* p : paths) out.insert({p->pathstring(), p->totalscore()});
        return out;
    };
    int used = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        if (!loads_notes(song, path)) continue;
        CAPTURE(path);
        const SearchSettings sweep = sweep_settings(kSweepDepthScores, std::nullopt);
        // The size rule above. Which scores the band cuts is
        // Engine::outside_depth_band's; a list with no more roots than the
        // depth is one it never had to cut.
        if (corpus::analyzed(path, sweep).paths.size() > static_cast<size_t>(kSweepDepthScores))
            continue;

        const ScoreGraph graph = search_graph(song, sweep);
        const ChordTimes chords = chord_times(song);
        EngineOptions off = test::wide_search();
        EngineOptions on = off;
        on.safe_paths = true;
        const std::vector<Path> plain = run_search(graph, off);

        std::vector<const Path*> kept;
        int filtered_out = 0;
        for (const Path* p : flatten_paths(plain)) {
            if (short_rows(*p, chords, song.timing()) == 0)
                kept.push_back(p);
            else
                ++filtered_out;
        }
        if (filtered_out == 0) continue;  // the short-row rule above
        ++used;
        MESSAGE("safe paths keep-everything chart: " << path << ", " << filtered_out
                                                     << " short paths filtered out of "
                                                     << static_cast<size_t>(filtered_out) + kept.size());

        std::vector<Path> safe;
        try {
            safe = run_search(graph, on);
        } catch (const std::runtime_error& e) {
            // The safe search may come up empty only when no path is safe.
            CHECK_MESSAGE(kept.empty(), "the safe search emptied with safe paths left: " << e.what());
            continue;
        }
        CHECK(test::path_identities(safe) == safe_identities(plain, chords, song.timing()));
        CHECK(strings_and_scores(flatten_paths(safe)) == strings_and_scores(kept));

        CHECK_FALSE(kept.empty());
        if (kept.empty()) continue;
        CHECK_FALSE(safe.empty());
        if (safe.empty()) continue;
        int64_t best_safe = kept.front()->totalscore();
        for (const Path* p : kept) best_safe = std::max(best_safe, p->totalscore());
        CHECK(safe.front().totalscore() == best_safe);
    }
    MESSAGE("safe paths keep-everything: " << used << " charts used");
    // A walk that found no chart with a short row tested nothing.
    REQUIRE(used > 0);
}

// Test C. Off is the default, and an explicit off runs the same search.
TEST_CASE("safe paths: off changes nothing") {
    CHECK_FALSE(EngineOptions{}.safe_paths);
    CHECK_FALSE(SearchSettings{}.safe_paths);
    int charts = 0;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        ++charts;
        if (!loads_notes(song, path)) continue;
        CAPTURE(path);
        const ScoreGraph graph = ScoreGraphTestDoor::build(song, kCloneHeroSpCap);
        EngineOptions explicit_off;
        explicit_off.safe_paths = false;
        const std::vector<Path> plain = run_search(graph, EngineOptions{});
        const std::vector<Path> off = run_search(graph, explicit_off);
        CHECK(plain.size() == off.size());
        if (plain.size() != off.size()) continue;
        for (size_t i = 0; i < plain.size(); ++i)
            CHECK(path_identity(plain[i]) == path_identity(off[i]));
        CHECK(test::path_identities(plain) == test::path_identities(off));
    }
    CHECK(charts == corpus_chart_count());
}

// Test D. On the first corpus chart whose top path the option changes, the
// option and the Path limit (the app's default value, Settings::mslimit_value)
// work apart: with the option on, the list has no short row whatever the
// limit; with it off, the limit's result is the plain limit search's.
TEST_CASE("safe paths: separate from the Path limit") {
    const double limit = static_cast<double>(app::Settings{}.mslimit_value);
    bool found = false;
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, ChartReading{});
        if (song.is_empty()) continue;
        HydraRecord plain_off, plain_on;
        try {
            plain_off = analyze_chart(song, safe_settings(false));
            plain_on = analyze_chart(song, safe_settings(true));
        } catch (const std::exception&) {
            continue;  // test G names any chart the safe search empties
        }
        if (path_identity(plain_off.best_path()) == path_identity(plain_on.best_path())) continue;
        found = true;
        CAPTURE(path);
        MESSAGE("safe paths separate-from-limit chart: " << path);
        const ChordTimes chords = chord_times(song);

        SearchSettings limit_only;
        limit_only.ms_filter = limit;
        SearchSettings limit_off_safe_on = safe_settings(true);
        SearchSettings limit_on_safe_off = safe_settings(false);
        limit_on_safe_off.ms_filter = limit;
        SearchSettings both = safe_settings(true);
        both.ms_filter = limit;

        for (const SearchSettings& s : {limit_off_safe_on, both}) {
            const HydraRecord r = analyze_chart(song, s);
            for (const Path* p : r.all_paths())
                CHECK_MESSAGE(short_rows(*p, chords, song.timing()) == 0, "short row on " << p->pathstring());
        }
        const HydraRecord today = analyze_chart(song, limit_only);
        const HydraRecord off = analyze_chart(song, limit_on_safe_off);
        CHECK(test::path_identities(off.paths) == test::path_identities(today.paths));
        CHECK(path_identity(off.best_path()) == path_identity(today.best_path()));
        CHECK(off.ms_limit == today.ms_limit);
        break;
    }
    // P15: the corpus holds a chart the option changes; none means test A's
    // log has nothing to show the user.
    CHECK(found);
}

// Test E. The all-0 pass never runs a safe search, so its paths are the same
// with the option on and off.
TEST_CASE("safe paths: the all-0 section does not change") {
    CHECK_FALSE(allzero_options().safe_paths);
    int compared = 0;
    for (const std::string& path : corpus::chart_paths()) {
        if (compared == 5) break;
        const Song& song = corpus::song(path, ChartReading{});
        if (song.is_empty()) continue;
        CAPTURE(path);
        HydraRecord off, on;
        try {
            off = analyze_chart(song, safe_settings(false));
            on = analyze_chart(song, safe_settings(true));
        } catch (const std::exception&) {
            continue;  // test G names any chart the safe search empties
        }
        // The record holds its all-0 paths only when its best path is not
        // already one (attach_allzero), and the option can move the best path.
        if (best_path_is_allzero(off) || best_path_is_allzero(on)) continue;
        ++compared;
        CHECK(test::path_identities(off.allzero_paths) == test::path_identities(on.allzero_paths));
    }
    CHECK(compared > 0);
}

// Test F. The Path Builder's best finish follows the Safe paths setting the
// way the main search does (best_finish_options carries it), and judges every
// activation, the pinned one too: with the option on, a pinned window that
// reads short comes back refused ("short", on its tick), and otherwise every
// path it returns starts with the pinned window and no activation reads short.
// search_target judges nothing, so it gives the same result for the same
// windows with the option on and off.
TEST_CASE("safe paths: the Path Builder's best finish follows the setting, search_target does not") {
    const std::vector<PinnedWindow> none;
    CHECK(best_finish_options(safe_settings(true), none).safe_paths);
    CHECK_FALSE(best_finish_options(safe_settings(false), none).safe_paths);
    int compared = 0;
    for (const std::string& path : corpus::chart_paths()) {
        if (compared == 3) break;
        const Song& song = corpus::song(path, ChartReading{});
        if (song.is_empty()) continue;
        CAPTURE(path);
        const HydraRecord& rec = corpus::analyzed(path, safe_settings(false));
        if (rec.paths.empty() || rec.best_path().activations.empty()) continue;
        ++compared;
        const ChordTimes chords = chord_times(song);
        std::vector<PinnedWindow> first = pinned_windows(rec.best_path());
        first.resize(1);
        CHECK(best_finish_options(safe_settings(true), first).safe_paths);
        // The full pin fixes the window, so whether it reads short is read
        // off the path it came from.
        const bool pinned_short =
            act_short_rows(*walked(rec.best_path()).front(), chords, song.timing()) > 0;
        CAPTURE(pinned_short);
        const TargetResult finish_on = best_finish(song, safe_settings(true), first);
        CHECK(finish_on.paths.empty() == pinned_short);
        if (pinned_short) {
            CHECK(finish_on.failed_reason == "short");
            CHECK(finish_on.failed_tick == std::optional<int64_t>(first.front().act_tick));
        }
        for (const Path* p : flatten_paths(finish_on.paths)) {
            CAPTURE(p->pathstring());
            const std::vector<const Activation*> acts = walked(*p);
            REQUIRE_FALSE(acts.empty());
            CHECK(acts.front()->timecode.ticks() == first.front().act_tick);
            for (const Activation* act : acts) CHECK(act_short_rows(*act, chords, song.timing()) == 0);
        }
        const std::vector<PinnedWindow> all = pinned_windows(rec.best_path());
        const TargetResult target_off = search_target(song, safe_settings(false), all);
        const TargetResult target_on = search_target(song, safe_settings(true), all);
        CHECK(test::path_identities(target_off.paths) == test::path_identities(target_on.paths));
        CHECK(target_off.failed_reason == target_on.failed_reason);
    }
    CHECK(compared > 0);
}

// Test F2. With Safe paths on, a window the caller pins is judged like any
// other, so a best finish through a pinned window that reads short is
// refused: nothing comes back, the window's tick is failed_tick and the
// reason is "short", the one the Path Builder words for it. With Safe paths
// off the same pins come back, and search_target, which judges nothing,
// realizes them either way. The Path Builder's ladder over those pins stops
// there with the same reason, and its cost list prices the windows before it
// without a negative cost. Tapped Out (testdata/input) has paths with such a
// window under Safe paths off; the case pins, in full, the first path in that
// list that holds one, up to and including its first activation that reads
// short. Were pins exempt from Safe paths, the window would come back.
TEST_CASE("safe paths: a pinned window that reads short is refused as short, and the ladder stops there") {
    const std::string chart = corpus::chart_named("Mike Orlando - Tapped Out");
    REQUIRE_FALSE(chart.empty());
    const Song& song = corpus::song(chart, ChartReading{});
    const ChordTimes chords = chord_times(song);
    const HydraRecord& rec = corpus::analyzed(chart, safe_settings(false));
    const Path* holder = nullptr;
    size_t short_at = 0;
    for (const Path* p : flatten_paths(rec.paths)) {
        const std::vector<const Activation*> acts = walked(*p);
        for (size_t i = 0; i < acts.size() && holder == nullptr; ++i)
            if (act_short_rows(*acts[i], chords, song.timing()) > 0) {
                holder = p;
                short_at = i;
            }
        if (holder != nullptr) break;
    }
    REQUIRE_MESSAGE(holder != nullptr, "no path in Tapped Out's list with Safe paths off reads short");
    CAPTURE(holder->pathstring());
    std::vector<PinnedWindow> pins = pinned_windows(*holder);
    pins.resize(short_at + 1);

    const std::optional<int64_t> short_tick = pins[short_at].act_tick;

    // Safe paths on: refused at the window that reads short.
    const TargetResult refused = best_finish(song, safe_settings(true), pins);
    CHECK(refused.paths.empty());
    CHECK(refused.realized_prefix == short_at);
    CHECK(refused.failed_tick == short_tick);
    CHECK(refused.failed_reason == "short");
    for (const bool at_click : {true, false}) {
        CAPTURE(at_click);
        CHECK(hydra::pathbuilder::impossible_window_text(refused.failed_reason, at_click) !=
              std::string(hydra::app::kSomethingWentWrong));
        CHECK(hydra::pathbuilder::impossible_window_text(refused.failed_reason, at_click) !=
              hydra::pathbuilder::impossible_window_text("activation", at_click));
    }

    // Safe paths off: the same pins come back, through the window that reads
    // short.
    const TargetResult kept = best_finish(song, safe_settings(false), pins);
    REQUIRE_FALSE(kept.paths.empty());
    CHECK(kept.realized_prefix == pins.size());
    const std::vector<const Activation*> front = walked(kept.paths.front());
    REQUIRE(front.size() >= pins.size());
    for (size_t i = 0; i < pins.size(); ++i) CHECK(front[i]->timecode.ticks() == pins[i].act_tick);
    CHECK(act_short_rows(*front[short_at], chords, song.timing()) > 0);

    // search_target prices the windows named, whatever Safe paths says.
    CHECK_FALSE(search_target(song, safe_settings(true), pins).paths.empty());

    // The ladder stops at the refused window with the same answer; every
    // window before it is priced, and no cost is below zero.
    const ScoreGraph graph = search_graph(song, safe_settings(true));
    hydra::app::LadderRun run;
    REQUIRE_NOTHROW(run = hydra::app::build_ladder(graph, safe_settings(true), pins));
    CHECK_FALSE(run.complete);
    CHECK(run.failed_reason == "short");
    CHECK(run.failed_tick == short_tick);
    CHECK(run.realized_prefix == short_at);
    REQUIRE(run.ladder.bf.size() == short_at + 1);
    const hydra::app::CostList costs = hydra::app::cost_list(run.ladder);
    for (const int64_t cost : costs.windows) {
        CHECK(cost >= 0);
        CHECK_NOTHROW(hydra::app::cost_tier(cost, run.ladder.bf.front()));
    }
    hydra::pathbuilder::CoachList list;
    REQUIRE_NOTHROW(list = hydra::pathbuilder::coach_list(*holder, run, safe_settings(true)));
    CHECK(list.failure == hydra::pathbuilder::impossible_window_text("short", false));

    // A path opened from a file is realized without Safe paths judging it, so
    // its window that reads short stays in the player's list. Removing a
    // later window keeps that one, and the removal is refused with the
    // sentence for it, not thrown as a broken state. The holder's own windows
    // run past the short one on Tapped Out's first such path; when they do
    // not, there is no later window to remove and this part has nothing to
    // check.
    const std::vector<PinnedWindow> held = pinned_windows(*holder);
    if (held.size() > short_at + 1) {
        hydra::pathbuilder::ClickResult removed;
        REQUIRE_NOTHROW(removed = hydra::pathbuilder::remove_window(
                            graph, safe_settings(true), held, held.back().act_tick));
        CHECK_FALSE(removed.windows.has_value());
        CHECK(removed.detail.empty());
        CHECK(removed.message.find(hydra::app::kSafePathsName) != std::string::npos);
        CHECK(removed.message != std::string(hydra::app::kSomethingWentWrong));
    }
}

// ---- the overlap check on a written chart ---------------------------------

namespace {

using overlapchart::overlap_song;  // the written chart, tests/overlap_chart.h

// Whether the chords at ticks `a` and `b` have a note on one pad: their places
// (ChordTimes::at), asked of the engine's chords_share_pad.
bool ticks_share_pad(const ChordTimes& chords, int64_t a, int64_t b) {
    const std::optional<int> ca = chords.at(a);
    const std::optional<int> cb = chords.at(b);
    REQUIRE(ca.has_value());
    REQUIRE(cb.has_value());
    return hydra::chords_share_pad(chords, static_cast<size_t>(*ca), static_cast<size_t>(*cb));
}

// One squeeze as a path holds it: its activation, its kind, its anchor, its
// squeezed chord and the end it moved.
struct SqueezeKey {
    int64_t act_tick = 0;
    SqueezeKind kind = SqueezeKind::SqIn;
    std::optional<int64_t> anchor;
    std::optional<int64_t> chord;
    std::optional<int64_t> end;
    bool operator==(const SqueezeKey& o) const {
        return act_tick == o.act_tick && kind == o.kind && anchor == o.anchor && chord == o.chord && end == o.end;
    }
};

SqueezeKey squeeze_key(const Activation& act, size_t k) {
    return SqueezeKey{act.timecode.ticks(), act.sqinouts[k].kind, act.squeeze_anchor_tick(k),
                      act.squeeze_chord_tick(k), act.squeeze_end_tick(k)};
}

bool holds_squeeze(const Path& path, const SqueezeKey& key) {
    for (const Activation& act : path.walk_activations())
        for (size_t k = 0; k < act.sqinouts.size(); ++k)
            if (squeeze_key(act, k) == key) return true;
    return false;
}

}  // namespace

// A3.2. At the top speed, some returned path holds a squeeze whose sum is
// safe, whose anchor and squeezed chord share a pad, and whose overlap check
// fails, so its row reads short. With Safe paths off that path is returned;
// with Safe paths on no returned path holds that squeeze.
TEST_CASE("safe paths: at top speed a squeeze whose same-pad note cannot be hit is dropped") {
    const Song song = overlap_song(kMaxSpeedPercent);
    const ChordTimes chords = chord_times(song);
    const ScoreGraph graph = search_graph(song, safe_settings(false));
    EngineOptions off = test::wide_search();
    EngineOptions on = off;
    on.safe_paths = true;
    const std::vector<Path> plain = run_search(graph, off);

    std::optional<SqueezeKey> found;
    std::string found_identity;
    for (const Path* p : flatten_paths(plain)) {
        for (const Activation& act : p->walk_activations()) {
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, &song.timing(), graph.rules().sqout_rule);
                if (!row || safe_is_short(row->safe_ms) || !row->overlap_failed()) continue;
                if (!ticks_share_pad(chords, row->ends[0].tick, row->ends[1].tick)) continue;
                CHECK(row->is_short());
                found = squeeze_key(act, k);
                found_identity = path_identity(*p);
            }
        }
    }
    // The chart is written to hold such a squeeze; without one the case
    // checks nothing.
    REQUIRE(found.has_value());
    CHECK(test::path_identities(plain).count(found_identity) == 1);

    const std::vector<Path> safe = run_search(graph, on);
    for (const Path* p : flatten_paths(safe)) {
        CAPTURE(p->pathstring());
        CHECK_FALSE(holds_squeeze(*p, *found));
    }
}

// A3.3. The same chart at the normal speed: no squeeze row reads short by a
// check, so each reads short exactly when its sum does, and the walk meets a
// timed squeeze whose anchor and squeezed chord share a pad with a safe sum,
// which reads safe.
TEST_CASE("safe paths: the same chart at the normal speed reads short by its sums alone") {
    const Song song = overlap_song(kNormalSpeedPercent);
    const ChordTimes chords = chord_times(song);
    const ScoreGraph graph = search_graph(song, safe_settings(false));
    const std::vector<Path> plain = run_search(graph, test::wide_search());
    int shared_safe = 0;
    for (const Path* p : flatten_paths(plain)) {
        CAPTURE(p->pathstring());
        for (const Activation& act : p->walk_activations()) {
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, &song.timing(), graph.rules().sqout_rule);
                if (!row) continue;
                CAPTURE(k);
                CHECK_FALSE(row->overlap_failed());
                CHECK_FALSE(row->forces_sqout);
                CHECK(row->is_short() == safe_is_short(row->safe_ms));
                if (act.sqinouts[k].needs_no_timing() || safe_is_short(row->safe_ms)) continue;
                if (!ticks_share_pad(chords, row->ends[0].tick, row->ends[1].tick)) continue;
                CHECK_FALSE(row->is_short());
                ++shared_safe;
            }
        }
    }
    // The near squeeze-in is such a squeeze; without one the case checks
    // nothing the sum alone would not.
    CHECK(shared_safe > 0);
}
