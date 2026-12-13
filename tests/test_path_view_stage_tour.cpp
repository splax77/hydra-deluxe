// The Paths tab's views in Stage Tour's words (app/path_view.h): the score
// breakdown's rows and the activation rows' length, on records the engine
// worked out for test-written Stage Tour songs (stage_tour_songs.h).

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "app/config.h"  // GameMode, bars_text
#include "app/display_format.h"  // kFactSeparator, kAverageMultiplierLabel, format_avg_mult
#include "app/path_view.h"
#include "core/game_rules.h"  // kStageTourRules, can_have_multiplier_squeeze
#include "core/model.h"
#include "core/note_window.h"  // ChordTimes
#include "core/rules.h"
#include "core/stars.h"        // score_without_solo
#include "search/pather.h"     // analyze_chart, SearchSettings
#include "stage_tour_songs.h"  // stage_tour_song, stage_tour_test_plans
#include "store/record_store.h"  // record_of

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

TEST_CASE("Stage Tour activation rows hold no early fill, no Dynamic Hit Window row and no badge tag") {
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
                for (const ActivationBadge& b : a.badges) CHECK_FALSE(b.tag.has_value());
            }
            PathsTabCache cache;
            CHECK(cache.details(*p, rec, 1, nullptr, no_chords, GameMode::StageTour, std::nullopt,
                                core::default_rules())
                      .squeezes.empty());
        }
    });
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
