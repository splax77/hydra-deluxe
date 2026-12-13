// The Paths tab's views in Stage Tour's words (app/path_view.h): the score
// breakdown's rows and the activation rows' length, on records the engine
// worked out for test-written Stage Tour songs (stage_tour_songs.h). The
// squeeze badges' tags are checked on a chart written with the Stage Tour
// chart byte builder (stagetour_install.h), and on the Clone Hero corpus.

#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "app/analysis.h"  // AnalysisSettings
#include "app/config.h"  // GameMode, bars_text, Settings
#include "app/display_format.h"  // kFactSeparator, kAverageMultiplierLabel, format_avg_mult
#include "app/path_view.h"
#include "core/game_rules.h"  // kStageTourRules, can_have_multiplier_squeeze, has_per_note_window
#include "core/model.h"        // format_ms, badge_timings
#include "core/note_window.h"  // ChordTimes, chord_times, squeeze_window_ends
#include "core/rules.h"
#include "core/stars.h"        // score_without_solo
#include "core/timing.h"       // kSpActivationBars, sp_bars_to_measures
#include "corpus_util.h"       // corpus::chart_paths, song, analyzed
#include "parse/stagetour_chart.h"
#include "search/graph.h"      // fill_rule_for
#include "search/pather.h"     // analyze_chart, SearchSettings
#include "stage_tour_songs.h"  // stage_tour_song, stage_tour_test_plans
#include "store/record_store.h"  // record_of
#include "stagetour_install.h"   // stchart, the chart byte builder

using namespace hydra;
using namespace hydra::app;

namespace {

// Each Stage Tour test song's record, analyzed under the default search
// settings.
template <class Visit>
void for_each_stage_tour_record(Visit&& visit) {
    for (const test::stage_tour::NamedPlan& named : test::stage_tour::stage_tour_test_plans()) {
        CAPTURE(named.name);
        const Song song = test::stage_tour::stage_tour_song(named.plan);
        const HydraRecord rec = analyze_chart(song, SearchSettings{});
        REQUIRE_FALSE(rec.paths.empty());
        visit(rec);
    }
}

// A breakdown line without its leading '\n'.
std::string body_of(const std::string& line) {
    return !line.empty() && line.front() == '\n' ? line.substr(1) : line;
}

// Every label a breakdown line holds, its leading '\n' and the padding after
// its colon left out.
std::vector<std::string> labels_of(const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& line : lines) {
        const std::string body = body_of(line);
        out.push_back(body.substr(0, body.find(':') + 1));
    }
    return out;
}

bool any_holds(const std::vector<std::string>& labels, const std::string& word) {
    return std::any_of(labels.begin(), labels.end(),
                       [&](const std::string& l) { return l.find(word) != std::string::npos; });
}

}  // namespace

TEST_CASE("Stage Tour score breakdown: the average multiplier first, no accent or ghost row, each value read from its own field") {
    for_each_stage_tour_record([](const HydraRecord& rec) {
        for (const Path* p : rec.all_paths()) {
            CAPTURE(p->pathstring());
            // Stage Tour pays a marked note as a plain one (GameRules::
            // dynamics_pay), so the engine books nothing on the accent and
            // ghost lines, and the rows below the multiplier hold the whole
            // score.
            REQUIRE(p->score_accents == 0);
            REQUIRE(p->score_ghosts == 0);
            const std::vector<std::string> values = {
                format_avg_mult(p->avg_mult(kStageTourRules)) + "x",
                group_thousands(p->notes_points), group_thousands(p->score_combo),
                group_thousands(p->score_sp), group_thousands(p->score_solo),
                group_thousands(p->totalscore())};
            CHECK(p->notes_points + p->score_combo + p->score_sp + p->score_solo == p->totalscore());

            const std::vector<std::string> lines = build_score_breakdown(*p, GameMode::StageTour);
            REQUIRE(lines.size() == values.size());
            const std::vector<std::string> labels = labels_of(lines);
            CHECK(labels.front() == std::string(kAverageMultiplierLabel) + ":");
            size_t longest = 0;
            for (const std::string& label : labels) longest = (std::max)(longest, label.size());
            for (size_t i = 0; i < lines.size(); ++i) {
                CAPTURE(i);
                // Every value starts two columns after the longest label.
                const std::string body = body_of(lines[i]);
                REQUIRE(body.size() >= longest + 2);
                CHECK(body.substr(longest + 2) == values[i]);
                for (size_t j = 0; j < i; ++j) CHECK(labels[j] != labels[i]);
            }

            // Clone Hero's breakdown of the same path holds the accent and
            // ghost rows; Stage Tour's holds neither, and keeps every other
            // row in Clone Hero's groups: a row Clone Hero opens with a blank
            // line opens with one here too.
            const std::vector<std::string> ch_lines = build_score_breakdown(*p, GameMode::CloneHero);
            const std::vector<std::string> clone_hero = labels_of(ch_lines);
            REQUIRE(any_holds(clone_hero, "Accent"));
            REQUIRE(any_holds(clone_hero, "Ghost"));
            CHECK_FALSE(any_holds(labels, "Accent"));
            CHECK_FALSE(any_holds(labels, "Ghost"));
            CHECK(clone_hero.size() == lines.size() + 2);
            for (size_t i = 0; i < ch_lines.size(); ++i) {
                const auto at = std::find(labels.begin(), labels.end(), clone_hero[i]);
                if (at == labels.end()) continue;
                CAPTURE(clone_hero[i]);
                CHECK(lines[static_cast<size_t>(at - labels.begin())].front() == ch_lines[i].front());
            }
        }
    });
}

TEST_CASE("Stage Tour's average multiplier divides the whole score, solo points included, by the base score") {
    for_each_stage_tour_record([](const HydraRecord& rec) {
        REQUIRE(rec.game_rules == &kStageTourRules);
        const Path& best = rec.best_path();
        CAPTURE(best.pathstring());
        // The test songs' solo is paid on the best path, so the two scores
        // differ and the case can tell which one is divided.
        REQUIRE(best.score_solo > 0);
        const int64_t base = best.chart_base_score();
        REQUIRE(base > 0);
        const double whole = static_cast<double>(best.totalscore()) / static_cast<double>(base);
        const double without_solo =
            static_cast<double>(score_without_solo(best)) / static_cast<double>(base);
        REQUIRE(whole != without_solo);

        CHECK(best.avg_mult(*rec.game_rules) == whole);
        // Clone Hero's divides the score without solo points.
        CHECK(best.avg_mult(kCloneHeroRules) == without_solo);

        // Every reader gets the one figure: the Score breakdown's row and the
        // stored record's (store::record_of; rank 1 is best_path()).
        const std::vector<std::string> lines = build_score_breakdown(best, GameMode::StageTour);
        REQUIRE_FALSE(lines.empty());
        const std::string shown = format_avg_mult(whole) + "x";
        REQUIRE(lines.front().size() >= shown.size());
        CHECK(lines.front().substr(lines.front().size() - shown.size()) == shown);
        const store::RecordRow row = store::record_of("stage tour test song", rec);
        REQUIRE_FALSE(row.paths.empty());
        CHECK(row.paths.front().avgmult == whole);
    });
}

TEST_CASE("Stage Tour: no chord of a test song can hold a multiplier squeeze, as the asker says") {
    using namespace hydra::test::stage_tour;
    // The walk below finds a squeeze where one exists: the marked-notes
    // song read under Clone Hero's rules, where its marks pay more, holds one.
    REQUIRE(can_have_multiplier_squeeze(kCloneHeroRules));
    const Song clone_hero = song_from_plan(kCloneHeroRules, marked_notes_plan());
    bool clone_hero_has_one = false;
    for (const SongTimestamp& ts : clone_hero.sequence)
        for (int combo = 0; combo <= 60; ++combo)
            clone_hero_has_one = clone_hero_has_one || MultSqueeze::applies(ts.chord, combo);
    REQUIRE(clone_hero_has_one);

    REQUIRE_FALSE(can_have_multiplier_squeeze(kStageTourRules));
    for (const NamedPlan& named : stage_tour_test_plans()) {
        CAPTURE(named.name);
        const Song song = stage_tour_song(named.plan);
        for (size_t i = 0; i < song.sequence.size(); ++i)
            for (int combo = 0; combo <= 60; ++combo) {
                CAPTURE(i);
                CAPTURE(combo);
                CHECK_FALSE(MultSqueeze::applies(song.sequence[i].chord, combo));
            }
    }
}

TEST_CASE("Stage Tour activation rows: the length in bars, and with no chart counts passed the summary is Clone Hero's") {
    const ChordTimes no_chords;
    for_each_stage_tour_record([&](const HydraRecord& rec) {
        const Path& best = rec.best_path();
        CAPTURE(best.pathstring());
        // The activations the rows are built from (build_activations walks
        // them the same way).
        std::vector<Activation> acts;
        for (const Activation& act : best.walk_activations()) acts.push_back(act);
        REQUIRE_FALSE(acts.empty());

        const ActivationsView st =
            build_activations(best, rec, nullptr, no_chords, GameMode::StageTour);
        const ActivationsView ch = build_activations(best, rec, nullptr, no_chords, GameMode::CloneHero);
        REQUIRE(st.acts.size() == acts.size());
        REQUIRE(ch.acts.size() == acts.size());
        for (size_t i = 0; i < acts.size(); ++i) {
            CAPTURE(i);
            CHECK(st.acts[i].sp_bars == acts[i].sp_meter());
            // A Stage Tour phrase is a quarter of the meter, as a Clone Hero
            // bar is, so both rows say bars.
            CHECK(st.acts[i].bars == bars_text(acts[i].sp_meter()));
            CHECK(ch.acts[i].bars == st.acts[i].bars);
        }
        // The count and what is left over (Path::leftover_sp), as in Clone
        // Hero.
        CHECK(st.summary == ch.summary);
    });
}

// The badges' safe or short tags are the next case's: Stage Tour keeps them.
TEST_CASE("Stage Tour activation rows hold no early fill and no Dynamic Hit Window row") {
    const ChordTimes no_chords;
    for_each_stage_tour_record([&](const HydraRecord& rec) {
        for (const Path* p : rec.all_paths()) {
            CAPTURE(p->pathstring());
            const ActivationsView st =
                build_activations(*p, rec, nullptr, no_chords, GameMode::StageTour);
            for (const ActivationRowView& a : st.acts) {
                CHECK(a.early_fill.empty());
                CHECK_FALSE(a.early_fill_window.has_value());
                for (const std::optional<WindowRowView>& w : a.squeeze_windows)
                    CHECK_FALSE(w.has_value());
            }
            PathsTabCache cache;
            CHECK(cache.details(*p, rec, 1, nullptr, no_chords, GameMode::StageTour, std::nullopt,
                                core::default_rules())
                      .squeezes.empty());
        }
    });
}

namespace {

// A Stage Tour chart whose best path squeezes a phrase chord in or out at its
// last activation's Stage Power end. It is song_with_late_rich_fills in
// tests/ui/uitest_stagetour.cpp, built here the same way, because the GUI
// test's file is not part of hydra_tests; that function says why the chart
// holds the squeeze.
stchart::Chart late_rich_fills_chart() {
    const int64_t beat = stchart::kUsPerQuarter;
    constexpr int64_t kFills = 7;
    constexpr int64_t kFirstFillEnd = 32;  // in beats
    constexpr int64_t kFillGap = 32;       // eight measures of 4/4
    constexpr int64_t kChordsPerFill = 2;  // the fill numbered i is followed by i * this many chords
    const uint8_t chord = stchart::kKick | stchart::kSnare | stchart::kYellowPad | stchart::kBluePad |
                          stchart::kGreenPad;
    stchart::Chart chart;
    const int64_t beats_per_measure = chart.sigs.front().numerator;
    const int64_t sp_beats = sp_bars_to_measures(kSpActivationBars) * beats_per_measure;
    const int64_t last_fill_end = kFirstFillEnd + (kFills - 1) * kFillGap;
    const int64_t squeeze_beat = last_fill_end + sp_beats;
    const int64_t beats = squeeze_beat + sp_bars_to_measures(1) * beats_per_measure;
    std::vector<uint8_t> lanes(static_cast<size_t>(beats), stchart::kSnare);
    chart.sp = {{4 * beat, 8 * beat}, {12 * beat, 16 * beat}, {squeeze_beat * beat, (squeeze_beat + 1) * beat}};
    for (int64_t i = 0; i < kFills; ++i) {
        const int64_t end = kFirstFillEnd + i * kFillGap;
        chart.fills.push_back({(end - 4) * beat, end * beat});
        for (int64_t k = 1; k <= i * kChordsPerFill; ++k) lanes[static_cast<size_t>(end + k)] = chord;
    }
    for (int64_t n = 0; n < beats; ++n) chart.notes[3].push_back({n * beat, lanes[static_cast<size_t>(n)]});
    return chart;
}

// The badge of squeeze `k` of `act`: the badges run one per
// Activation::badge_timings entry, and that list keeps the squeezes in
// sqinouts order. Unset when the list has no squeeze `k`.
std::optional<size_t> squeeze_badge(const Activation& act, size_t k) {
    const std::vector<ActivationTiming> timings = act.badge_timings();
    size_t squeeze = 0;
    for (size_t b = 0; b < timings.size(); ++b) {
        if (timings[b].part == TimingPart::EarlyFill) continue;
        if (squeeze++ == k) return b;
    }
    return std::nullopt;
}

// Every squeeze of `path`'s rows in `view`, against the engine's own row for
// it (squeeze_window_ends). A squeeze with a row has a tag on its badge that
// starts with the row's safe sum as format_ms writes it and is short exactly
// when the row is (WindowEnds::is_short); a squeeze with no row has no tag.
// With `window_rows` the view also holds the row as the squeeze's Dynamic Hit
// Window row, with the badge's tag; without, it holds no such row. Returns
// how many rows the engine gave, so a caller can see the check was not empty.
int check_squeeze_tags(const Path& path, const ActivationsView& view, const ChordTimes& chords,
                       const SongTiming& timing, core::SqOutRule sqout_rule, bool window_rows) {
    std::vector<Activation> acts;
    for (const Activation& act : path.walk_activations()) acts.push_back(act);
    REQUIRE(view.acts.size() == acts.size());
    int rows = 0;
    for (size_t i = 0; i < acts.size(); ++i) {
        CAPTURE(i);
        const Activation& act = acts[i];
        const ActivationRowView& av = view.acts[i];
        REQUIRE(av.squeeze_windows.size() == act.sqinouts.size());
        REQUIRE(av.badges.size() == act.badge_timings().size());
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            CAPTURE(k);
            const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, &timing, sqout_rule);
            const std::optional<size_t> b = squeeze_badge(act, k);
            REQUIRE(b.has_value());
            const std::optional<BadgeTag>& tag = av.badges[*b].tag;
            if (!row) {
                CHECK_FALSE(tag.has_value());
                CHECK_FALSE(av.squeeze_windows[k].has_value());
                continue;
            }
            ++rows;
            REQUIRE(tag.has_value());
            CHECK(tag->is_short == row->is_short());
            const std::string figure = format_ms(std::fabs(row->safe_ms));
            CHECK(tag->text.compare(0, figure.size(), figure) == 0);
            if (window_rows) {
                REQUIRE(av.squeeze_windows[k].has_value());
                CHECK(av.squeeze_windows[k]->tag == tag->text);
                CHECK(av.squeeze_windows[k]->is_short == tag->is_short);
            } else {
                CHECK_FALSE(av.squeeze_windows[k].has_value());
            }
        }
    }
    return rows;
}

}  // namespace

// The user's words: "why is there no safe/short badge? i never asked for that
// to be removed". A squeeze's badge carries its tag in every game; only a game
// that prices each note's window (has_per_note_window) also draws the Dynamic
// Hit Window row.
TEST_CASE("Every squeeze badge carries its row's safe or short tag: Stage Tour with no Dynamic Hit Window row, Clone Hero with one") {
    SUBCASE("Stage Tour") {
        REQUIRE_FALSE(has_per_note_window(kStageTourRules));
        const Settings settings{};
        const Song song = stagetour::read_stagetour_chart(stchart::song_file(late_rich_fills_chart()),
                                                          settings.reading(), settings.rules,
                                                          fill_rule_for(settings.legacy_fills))
                              .song;
        REQUIRE(song.game_rules == &kStageTourRules);
        const HydraRecord rec = analyze_chart(song, settings.to_analysis_settings());
        REQUIRE_FALSE(rec.paths.empty());
        const ChordTimes chords = chord_times(song);
        int rows = 0;
        for (const Path* p : rec.all_paths()) {
            CAPTURE(p->pathstring());
            const ActivationsView st = build_activations(*p, rec, &song.timing(), chords, GameMode::StageTour,
                                                         std::nullopt, settings.rules);
            rows += check_squeeze_tags(*p, st, chords, song.timing(), settings.rules.sqout_rule, false);
        }
        // The chart is built so its best path holds a squeeze with a row.
        CHECK(rows > 0);
    }
    SUBCASE("Clone Hero, every corpus chart") {
        REQUIRE(has_per_note_window(kCloneHeroRules));
        const AnalysisSettings cfg = Settings().to_analysis_settings();
        int rows = 0;
        for (const std::string& chart : corpus::chart_paths()) {
            CAPTURE(chart);
            const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
            // A chart with no notes at this difficulty is one the app refuses
            // to analyze (require_notes).
            if (song.is_empty()) continue;
            const HydraRecord& rec = corpus::analyzed(chart, cfg);
            const ChordTimes chords = chord_times(song);
            for (const Path& path : rec.paths) {
                CAPTURE(path.pathstring());
                const ActivationsView ch = build_activations(path, rec, &song.timing(), chords,
                                                             GameMode::CloneHero, std::nullopt, cfg.rules);
                rows += check_squeeze_tags(path, ch, chords, song.timing(), cfg.rules.sqout_rule, true);
            }
        }
        CHECK(rows > 0);
    }
}

TEST_CASE("Path buttons: a path in a fold carries its score and notation as one line") {
    for_each_stage_tour_record([&](const HydraRecord& rec) {
        const PathButtonsView list = build_path_buttons(rec, /*depth_mode=*/0, 2);
        for (const PathButtonView& b : list.buttons) {
            CAPTURE(b.notation);
            if (b.fold.empty())
                CHECK(b.score_line.empty());
            else
                CHECK(b.score_line == b.fold + kFactSeparator + b.notation);
        }
    });
}

TEST_CASE("PathsTabCache: a new mode rebuilds the details in its words") {
    const ChordTimes no_chords;
    for_each_stage_tour_record([&](const HydraRecord& rec) {
        PathsTabCache cache;
        const Path& best = rec.best_path();
        const PathsTabCache::Details& ch =
            cache.details(best, rec, 1, nullptr, no_chords, GameMode::CloneHero, std::nullopt,
                          core::default_rules());
        CHECK(ch.breakdown == build_score_breakdown(best, GameMode::CloneHero));
        const PathsTabCache::Details& st =
            cache.details(best, rec, 1, nullptr, no_chords, GameMode::StageTour, std::nullopt,
                          core::default_rules());
        CHECK(cache.details_builds() == 2);
        CHECK(st.breakdown == build_score_breakdown(best, GameMode::StageTour));
    });
}

TEST_CASE("allzero_hint: Stage Tour has no early fill, so its all-0 hint names squeezes only") {
    CHECK(allzero_hint(kStageTourRules) ==
          "The best path that activates at the first chance every time (no skips). Every squeeze on it is 0 "
          "ms or easier.");
    CHECK(allzero_hint(kCloneHeroRules) ==
          "The best path that activates at the first chance every time (no skips). An early fill it lets "
          "pass (written E1 in the path) still counts as no skip. Every squeeze and early fill on it is 0 "
          "ms or easier.");
}
