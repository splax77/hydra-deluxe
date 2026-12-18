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
#include "core/timing.h"       // SongTiming
#include "corpus_util.h"       // corpus::chart_paths, song, analyzed
#include "parse/stagetour_chart.h"
#include "search/graph.h"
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
        CHECK_FALSE(rec.paths.empty());
        if (rec.paths.empty()) continue;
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
            CHECK(p->score_accents == 0);
            CHECK(p->score_ghosts == 0);
            const std::vector<std::string> values = {
                format_avg_mult(p->avg_mult(kStageTourRules)) + "x",
                group_thousands(p->notes_points), group_thousands(p->score_combo),
                group_thousands(p->score_sp), group_thousands(p->score_solo),
                group_thousands(p->totalscore())};
            CHECK(p->notes_points + p->score_combo + p->score_sp + p->score_solo == p->totalscore());

            const std::vector<std::string> lines = build_score_breakdown(*p, GameMode::StageTour);
            CHECK(lines.size() == values.size());
            if (lines.size() != values.size()) continue;
            const std::vector<std::string> labels = labels_of(lines);
            CHECK(labels.front() == std::string(kAverageMultiplierLabel) + ":");
            size_t longest = 0;
            for (const std::string& label : labels) longest = (std::max)(longest, label.size());
            for (size_t i = 0; i < lines.size(); ++i) {
                CAPTURE(i);
                // Every value starts two columns after the longest label.
                const std::string body = body_of(lines[i]);
                CHECK(body.size() >= longest + 2);
                if (body.size() < longest + 2) continue;
                CHECK(body.substr(longest + 2) == values[i]);
                for (size_t j = 0; j < i; ++j) CHECK(labels[j] != labels[i]);
            }

            // Clone Hero's breakdown of the same path holds the accent and
            // ghost rows; Stage Tour's holds neither, and keeps every other
            // row in Clone Hero's groups: a row Clone Hero opens with a blank
            // line opens with one here too.
            const std::vector<std::string> ch_lines = build_score_breakdown(*p, GameMode::CloneHero);
            const std::vector<std::string> clone_hero = labels_of(ch_lines);
            CHECK(any_holds(clone_hero, "Accent"));
            CHECK(any_holds(clone_hero, "Ghost"));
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

// The user asked for Clone Hero's label on the bonus row in Stage Tour too.
// Both breakdowns open with the average multiplier, then the notes, then the
// bonus row (the case above reads Stage Tour's values in that order).
TEST_CASE("Score breakdown: the bonus row's label is the same in both games, and its number is the path's score_combo") {
    for_each_stage_tour_record([](const HydraRecord& rec) {
        const size_t kBonusRow = 2;
        for (const Path* p : rec.all_paths()) {
            CAPTURE(p->pathstring());
            const std::vector<std::string> st = build_score_breakdown(*p, GameMode::StageTour);
            const std::vector<std::string> ch = build_score_breakdown(*p, GameMode::CloneHero);
            CHECK(st.size() > kBonusRow);
            if (st.size() <= kBonusRow) continue;
            CHECK(ch.size() > kBonusRow);
            if (ch.size() <= kBonusRow) continue;
            // The rows before it are the same rows in both games.
            const std::vector<std::string> st_labels = labels_of(st);
            const std::vector<std::string> ch_labels = labels_of(ch);
            for (size_t i = 0; i < kBonusRow; ++i) CHECK(st_labels[i] == ch_labels[i]);
            CHECK(st_labels[kBonusRow] == ch_labels[kBonusRow]);
            // The number after the label and its padding.
            for (const std::vector<std::string>* lines : {&st, &ch}) {
                const std::string body = body_of((*lines)[kBonusRow]);
                const size_t number = body.find_first_not_of(' ', body.find(':') + 1);
                CHECK(number != std::string::npos);
                if (number == std::string::npos) continue;
                CHECK(body.substr(number) == group_thousands(p->score_combo));
            }
        }
    });
}

TEST_CASE("Stage Tour's average multiplier divides the whole score, solo points included, by the base score") {
    for_each_stage_tour_record([](const HydraRecord& rec) {
        CHECK(rec.game_rules == &kStageTourRules);
        if (rec.game_rules != &kStageTourRules) return;
        const Path& best = rec.best_path();
        CAPTURE(best.pathstring());
        // The test songs' solo is paid on the best path, so the two scores
        // differ and the case can tell which one is divided.
        CHECK(best.score_solo > 0);
        const int64_t base = best.chart_base_score();
        CHECK(base > 0);
        const double whole = static_cast<double>(best.totalscore()) / static_cast<double>(base);
        const double without_solo =
            static_cast<double>(score_without_solo(best)) / static_cast<double>(base);
        CHECK(whole != without_solo);

        CHECK(best.avg_mult(*rec.game_rules) == whole);
        // Clone Hero's divides the score without solo points.
        CHECK(best.avg_mult(kCloneHeroRules) == without_solo);

        // Every reader gets the one figure: the Score breakdown's row and the
        // stored record's (store::record_of; rank 1 is best_path()).
        const std::vector<std::string> lines = build_score_breakdown(best, GameMode::StageTour);
        CHECK_FALSE(lines.empty());
        if (lines.empty()) return;
        const std::string shown = format_avg_mult(whole) + "x";
        CHECK(lines.front().size() >= shown.size());
        if (lines.front().size() < shown.size()) return;
        CHECK(lines.front().substr(lines.front().size() - shown.size()) == shown);
        const store::RecordRow row =
            store::record_of(store::ChartHash::from_stage_tour_id("stage tour test song"), rec);
        CHECK_FALSE(row.paths.empty());
        if (row.paths.empty()) return;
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

TEST_CASE("Stage Tour activation rows: the length in bars, and the summary is Clone Hero's") {
    const ChordTimes no_chords;
    for_each_stage_tour_record([&](const HydraRecord& rec) {
        const Path& best = rec.best_path();
        CAPTURE(best.pathstring());
        // The activations the rows are built from (build_activations walks
        // them the same way).
        std::vector<Activation> acts;
        for (const Activation& act : best.walk_activations()) acts.push_back(act);
        CHECK_FALSE(acts.empty());

        const ActivationsView st =
            build_activations(best, rec, nullptr, no_chords, GameMode::StageTour);
        const ActivationsView ch = build_activations(best, rec, nullptr, no_chords, GameMode::CloneHero);
        CHECK(st.acts.size() == acts.size());
        if (st.acts.size() != acts.size()) return;
        CHECK(ch.acts.size() == acts.size());
        if (ch.acts.size() != acts.size()) return;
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
        CHECK(av.squeeze_windows.size() == act.sqinouts.size());
        if (av.squeeze_windows.size() != act.sqinouts.size()) continue;
        CHECK(av.badges.size() == act.badge_timings().size());
        if (av.badges.size() != act.badge_timings().size()) continue;
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            CAPTURE(k);
            const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, &timing, sqout_rule);
            const std::optional<size_t> b = squeeze_badge(act, k);
            CHECK(b.has_value());
            if (!b.has_value()) continue;
            const std::optional<BadgeTag>& tag = av.badges[*b].tag;
            if (!row) {
                CHECK_FALSE(tag.has_value());
                CHECK_FALSE(av.squeeze_windows[k].has_value());
                continue;
            }
            ++rows;
            CHECK(tag.has_value());
            if (!tag.has_value()) continue;
            CHECK(tag->is_short == row->is_short());
            const std::string figure = format_ms(std::fabs(row->safe_ms));
            CHECK(tag->text.substr(0, figure.size()) == figure);
            if (window_rows) {
                CHECK(av.squeeze_windows[k].has_value());
                if (!av.squeeze_windows[k].has_value()) continue;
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
        const Song song = stagetour::read_stagetour_chart(stchart::song_file(stinstall::late_rich_fills_chart()),
                                                          settings.reading(), settings.rules,
                                                          settings.fill_rule)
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
        const PathButtonsView list = build_path_buttons(rec, hydra::DepthMode::Scores, 2);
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
