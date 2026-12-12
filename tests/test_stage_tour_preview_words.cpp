// The meter's name in the Preview's drain box, the Path Builder's timeline
// labels and the Open in Path Builder hint: Stage Tour's say Stage Power
// (app::power_name, app::power_short), and Clone Hero's read as they always
// have, word for word.

#include "doctest.h"

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"  // GameMode, Settings
#include "app/path_view.h"
#include "app/preview_view.h"
#include "corpus_util.h"
#include "preview_song_fixtures.h"
#include "record_fixtures.h"
#include "scoped_game_mode.h"
#include "ui/details_parts.h"     // path_builder_hint
#include "ui/preview_timeline.h"  // timeline_saved_label, timeline_phrases_label

using namespace hydra;
using namespace hydra::app;
using namespace hydra::preview_fixtures;

namespace {

// True when `text` names the meter in Clone Hero's words anywhere: "Star
// Power", or "SP" as a word of its own.
bool has_clone_hero_name(const std::string& text) {
    if (text.find("Star Power") != std::string::npos) return true;
    for (size_t at = text.find("SP"); at != std::string::npos; at = text.find("SP", at + 1)) {
        const bool starts = at == 0 || text[at - 1] == ' ';
        const bool ends = at + 2 == text.size() || text[at + 2] == ' ';
        if (starts && ends) return true;
    }
    return false;
}

// A drain box in both modes at one playhead: the box with `game`, and the
// form with no mode while `game` is the open mode.
struct BothForms {
    PreviewDrainBox given;
    PreviewDrainBox open;
};
BothForms drain_in(const PreviewScene& scene, double now_ms, GameMode game) {
    // No end to playback, so shown_ms leaves the playhead where it is.
    const double no_end = std::numeric_limits<double>::infinity();
    BothForms out;
    out.given = build_drain_box(scene, now_ms, no_end, game);
    const ScopedGameMode mode(game);
    out.open = build_drain_box(scene, now_ms, no_end);
    return out;
}

}  // namespace

TEST_CASE("Preview drain box: Stage Tour's header says Stage Power, Clone Hero's reads as before") {
    // Idle: a song with notes and no path, so the box shows its idle form.
    const Song idle_song = make_sp_song({}, /*last_tick=*/3840);
    const PreviewScene idle_scene = build_preview_scene(idle_song, nullptr);

    // Running: Pitch Dark's path, with the playhead on an activation's own
    // moment, where its stored SP window starts.
    const AnalysisSettings cfg = Settings().to_analysis_settings();
    const std::string chart = corpus::chart_named("test_pitch_dark_ratio");
    REQUIRE_FALSE(chart.empty());
    const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
    const Path* path = test::path_named(corpus::analyzed(chart, cfg).all_paths(), "3+ 2+ 1");
    REQUIRE(path != nullptr);
    const PreviewScene running_scene = build_preview_scene(song, path, cfg.sp_cap, cfg.rules);
    REQUIRE_FALSE(running_scene.activations.empty());
    REQUIRE(running_scene.activations.front().sp_window().has_value());
    const double running_ms = running_scene.activations.front().sp_window()->first;

    struct Case {
        const char* name;
        const PreviewScene* scene;
        double now_ms;
        bool active;
        const char* clone_hero;
        const char* stage_tour;
    };
    const std::vector<Case> cases = {
        {"idle", &idle_scene, 1000.0, false, "SP drain (if activated)", "Stage Power drain (if activated)"},
        {"running", &running_scene, running_ms, true, "SP drain", "Stage Power drain"},
    };
    for (const Case& c : cases) {
        CAPTURE(c.name);
        const BothForms ch = drain_in(*c.scene, c.now_ms, GameMode::CloneHero);
        const BothForms st = drain_in(*c.scene, c.now_ms, GameMode::StageTour);
        REQUIRE(ch.given.shown);
        REQUIRE(ch.given.active == c.active);

        CHECK(ch.given.header == c.clone_hero);
        CHECK(st.given.header == c.stage_tour);
        CHECK_FALSE(has_clone_hero_name(st.given.header));

        // The form with no mode reads the open one.
        CHECK(ch.open.header == ch.given.header);
        CHECK(st.open.header == st.given.header);

        // Only the header's words change: the state and the figures are the
        // same in both modes.
        CHECK(st.given.shown == ch.given.shown);
        CHECK(st.given.active == ch.given.active);
        CHECK(st.given.rate == ch.given.rate);
        CHECK(st.given.detail == ch.given.detail);
    }
}

TEST_CASE("Path Builder timeline labels: Stage Tour's say Stage Power, Clone Hero's read as before") {
    CHECK(ui::timeline_saved_label(GameMode::CloneHero) == "Star Power saved");
    CHECK(ui::timeline_phrases_label(GameMode::CloneHero) == "Star Power phrases");

    const std::string saved = ui::timeline_saved_label(GameMode::StageTour);
    const std::string phrases = ui::timeline_phrases_label(GameMode::StageTour);
    CHECK(saved == "Stage Power saved");
    CHECK(phrases == "Stage Power phrases");
    CHECK_FALSE(has_clone_hero_name(saved));
    CHECK_FALSE(has_clone_hero_name(phrases));
}

TEST_CASE("Open in Path Builder hint: Stage Tour's says Stage Power, Clone Hero's reads as before") {
    CHECK(ui::detail::path_builder_hint(GameMode::CloneHero) ==
          "Build your own Star Power path for this song and see what each choice costs");

    const std::string st = ui::detail::path_builder_hint(GameMode::StageTour);
    CHECK(st == "Build your own Stage Power path for this song and see what each choice costs");
    CHECK_FALSE(has_clone_hero_name(st));
}

TEST_CASE("the Clone Hero name test catches both spellings and nothing inside a word") {
    // The check the cases above lean on, tried on each form it must catch
    // and on words that only hold the letters.
    CHECK(has_clone_hero_name("SP drain"));
    CHECK(has_clone_hero_name("the SP end"));
    CHECK(has_clone_hero_name("SP"));
    CHECK(has_clone_hero_name("Star Power saved"));
    CHECK_FALSE(has_clone_hero_name("Stage Power drain"));
    CHECK_FALSE(has_clone_hero_name("SPEED and CLASP"));
}
