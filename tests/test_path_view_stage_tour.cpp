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
#include "app/display_format.h"  // kFactSeparator
#include "app/path_view.h"
#include "core/model.h"
#include "core/note_window.h"  // ChordTimes
#include "core/rules.h"
#include "search/pather.h"     // analyze_chart, SearchSettings
#include "stage_tour_songs.h"  // stage_tour_song, stage_tour_test_plans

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

// Every label a breakdown line holds, its leading '\n' and the padding after
// its colon left out.
std::vector<std::string> labels_of(const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& line : lines) {
        const std::string body = !line.empty() && line.front() == '\n' ? line.substr(1) : line;
        out.push_back(body.substr(0, body.find(':') + 1));
    }
    return out;
}

}  // namespace

TEST_CASE("Stage Tour score breakdown: one group of rows, each read from its own field, summing to the total") {
    for_each_stage_tour_record([](const HydraRecord& rec) {
        for (const Path* p : rec.all_paths()) {
            CAPTURE(p->pathstring());
            // Stage Tour pays a marked note as a plain one (GameRules::
            // dynamics_pay), so the engine books nothing on the accent and
            // ghost lines, and the shown rows hold the whole score.
            REQUIRE(p->score_accents == 0);
            REQUIRE(p->score_ghosts == 0);
            const std::vector<std::string> values = {
                group_thousands(p->notes_points), group_thousands(p->score_combo),
                group_thousands(p->score_sp), group_thousands(p->score_solo),
                group_thousands(p->totalscore())};
            CHECK(p->notes_points + p->score_combo + p->score_sp + p->score_solo == p->totalscore());

            const std::vector<std::string> lines = build_score_breakdown(*p, GameMode::StageTour);
            REQUIRE(lines.size() == values.size());
            const std::vector<std::string> labels = labels_of(lines);
            size_t longest = 0;
            for (const std::string& label : labels) longest = (std::max)(longest, label.size());
            for (size_t i = 0; i < lines.size(); ++i) {
                CAPTURE(i);
                // No blank line splits the rows, and every value starts two
                // columns after the longest label.
                CHECK(lines[i].front() != '\n');
                REQUIRE(lines[i].size() >= longest + 2);
                CHECK(lines[i].substr(longest + 2) == values[i]);
                for (size_t j = 0; j < i; ++j) CHECK(labels[j] != labels[i]);
            }
            // The rows Clone Hero adds are not drawn: its average multiplier
            // and its accent and ghost lines are Clone Hero's own.
            const std::vector<std::string> clone_hero = labels_of(build_score_breakdown(*p));
            CHECK(clone_hero.size() == lines.size() + 3);
            CHECK(labels.back() == clone_hero.back());  // the total ends both
        }
    });
}

TEST_CASE("Stage Tour activation rows: the length counts phrases, and with no chart counts passed the summary is the count alone") {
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
            build_activations(best, rec, nullptr, no_chords, std::nullopt, core::default_rules(),
                              std::nullopt, true, GameMode::StageTour);
        const ActivationsView ch = build_activations(best, rec, nullptr, no_chords);
        REQUIRE(st.acts.size() == acts.size());
        REQUIRE(ch.acts.size() == acts.size());
        for (size_t i = 0; i < acts.size(); ++i) {
            CAPTURE(i);
            CHECK(st.acts[i].sp_bars == acts[i].sp_meter());
            CHECK(st.acts[i].bars == counted(acts[i].sp_meter(), "phrase", "phrases"));
            // Clone Hero's row keeps its bars for the same activation.
            CHECK(ch.acts[i].bars == bars_text(acts[i].sp_meter()));
        }
        CHECK(st.summary == std::to_string(acts.size()));
        CHECK(ch.summary != st.summary);
    });
}

TEST_CASE("Stage Tour activation rows hold no early fill, no Dynamic Hit Window row and no badge tag") {
    const ChordTimes no_chords;
    for_each_stage_tour_record([&](const HydraRecord& rec) {
        for (const Path* p : rec.all_paths()) {
            CAPTURE(p->pathstring());
            const ActivationsView st =
                build_activations(*p, rec, nullptr, no_chords, std::nullopt, core::default_rules(),
                                  std::nullopt, true, GameMode::StageTour);
            for (const ActivationRowView& a : st.acts) {
                CHECK(a.early_fill.empty());
                CHECK_FALSE(a.early_fill_window.has_value());
                for (const std::optional<WindowRowView>& w : a.squeeze_windows)
                    CHECK_FALSE(w.has_value());
                for (const ActivationBadge& b : a.badges) CHECK_FALSE(b.tag.has_value());
            }
            PathsTabCache cache;
            CHECK(cache.details(*p, rec, 1, nullptr, no_chords, std::nullopt, core::default_rules(),
                                std::nullopt, true, GameMode::StageTour)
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
        const PathsTabCache::Details& ch = cache.details(best, rec, 1, nullptr, no_chords,
                                                          std::nullopt, core::default_rules());
        CHECK(ch.breakdown == build_score_breakdown(best));
        const PathsTabCache::Details& st =
            cache.details(best, rec, 1, nullptr, no_chords, std::nullopt, core::default_rules(),
                          std::nullopt, true, GameMode::StageTour);
        CHECK(cache.details_builds() == 2);
        CHECK(st.breakdown == build_score_breakdown(best, GameMode::StageTour));
    });
}
