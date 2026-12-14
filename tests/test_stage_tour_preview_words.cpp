// The Preview's drain box, which reads the same in both games, and the
// meter's name in the Path Builder's timeline labels, the Open in Path Builder
// hint and the Path Builder's own messages: Stage Tour's say Stage Power
// (app::power_name, app::power_short), and Clone Hero's read as they always
// have, word for word.

#include "doctest.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"  // GameMode, Settings
#include "app/path_view.h"
#include "core/game_rules.h"  // kStageTourRules
#include "app/preview_view.h"
#include "corpus_default_cfg.h"  // default_cfg, song_named
#include "corpus_util.h"
#include "pathbuilder/pb_coach.h"  // impossible_window_text
#include "pathbuilder/pb_state.h"  // nothing_to_build_text
#include "pathbuilder/pb_text.h"   // fill_reason
#include "preview_song_fixtures.h"
#include "record_fixtures.h"
#include "scoped_game_mode.h"
#include "search/pather.h"  // search_target
#include "stage_tour_songs.h"  // stage_tour_song, marked_notes_plan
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

// The drain box at one playhead while `game` is the open mode.
PreviewDrainBox drain_in(const PreviewScene& scene, double now_ms, GameMode game) {
    // No end to playback, so shown_ms leaves the playhead where it is.
    const double no_end = std::numeric_limits<double>::infinity();
    const ScopedGameMode mode(game);
    return build_drain_box(scene, now_ms, no_end);
}

// `clone_hero` with every "Star Power" in it read as "Stage Power".
std::string with_stage_tour_name(std::string clone_hero) {
    const std::string star = "Star Power";
    for (size_t at = clone_hero.find(star); at != std::string::npos; at = clone_hero.find(star, at))
        clone_hero.replace(at, star.size(), "Stage Power");
    return clone_hero;
}

// A Path Builder message in both games: Clone Hero's names Star Power,
// Stage Tour's names Stage Power and never Clone Hero's name, and the meter's
// name is the only thing that differs between them.
void check_meter_named_by_game(const std::string& clone_hero, const std::string& stage_tour) {
    CAPTURE(clone_hero);
    CAPTURE(stage_tour);
    CHECK(clone_hero.find("Star Power") != std::string::npos);
    CHECK(stage_tour.find("Stage Power") != std::string::npos);
    CHECK_FALSE(has_clone_hero_name(stage_tour));
    CHECK(stage_tour == with_stage_tour_name(clone_hero));
}

}  // namespace

TEST_CASE("Preview drain box: one header in both games, whichever game is open or wrote the scene") {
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

    // Idle again, on a Stage Tour song (stage_tour_songs.h) with no path:
    // the same meter state as the Clone Hero idle scene, in the other game.
    const Song st_song = test::stage_tour::stage_tour_song(test::stage_tour::marked_notes_plan());
    REQUIRE(st_song.game_rules == &kStageTourRules);
    const PreviewScene stage_tour_idle = build_preview_scene(st_song, nullptr);

    struct Case {
        const char* name;
        const PreviewScene* scene;
        double now_ms;
        bool active;
        const char* header;  // the header Clone Hero's box has always shown
    };
    const std::vector<Case> cases = {
        {"idle", &idle_scene, 1000.0, false, "SP drain (if activated)"},
        {"running", &running_scene, running_ms, true, "SP drain"},
        {"Stage Tour idle", &stage_tour_idle, 1000.0, false, "SP drain (if activated)"},
    };
    for (const Case& c : cases) {
        CAPTURE(c.name);
        const PreviewDrainBox ch = drain_in(*c.scene, c.now_ms, GameMode::CloneHero);
        const PreviewDrainBox st = drain_in(*c.scene, c.now_ms, GameMode::StageTour);
        CHECK(ch.shown);
        CHECK(ch.active == c.active);
        // Clone Hero's text is unchanged, and the box reads no game: the open
        // mode changes nothing on it.
        CHECK(ch.header == c.header);
        CHECK(st.header == ch.header);
        CHECK(st.shown == ch.shown);
        CHECK(st.active == ch.active);
        CHECK(st.rate == ch.rate);
        CHECK(st.detail == ch.detail);
    }

    // The scene's own game changes nothing either: a Stage Tour scene and a
    // Clone Hero scene in the same meter state have the same header, and a
    // running box's header differs from an idle one's.
    const PreviewDrainBox ch_idle = drain_in(idle_scene, 1000.0, GameMode::CloneHero);
    const PreviewDrainBox st_idle = drain_in(stage_tour_idle, 1000.0, GameMode::StageTour);
    const PreviewDrainBox running = drain_in(running_scene, running_ms, GameMode::CloneHero);
    CHECK(st_idle.header == ch_idle.header);
    CHECK(running.header != ch_idle.header);
}

TEST_CASE("Path Builder timeline labels: Stage Tour's say Stage Power, Clone Hero's read as before") {
    // Clone Hero's are the words the timeline has always drawn, typed out so
    // they cannot drift. It fails if either label's Clone Hero text changes
    // by one character, or if Stage Tour's differs by more than the meter's
    // name.
    CHECK(ui::timeline_saved_label(GameMode::CloneHero) == "Star Power saved");
    CHECK(ui::timeline_phrases_label(GameMode::CloneHero) == "Star Power phrases");

    check_meter_named_by_game(ui::timeline_saved_label(GameMode::CloneHero),
                              ui::timeline_saved_label(GameMode::StageTour));
    check_meter_named_by_game(ui::timeline_phrases_label(GameMode::CloneHero),
                              ui::timeline_phrases_label(GameMode::StageTour));
}

TEST_CASE("Open in Path Builder hint: Stage Tour's says Stage Power, Clone Hero's reads as before") {
    // Clone Hero's hint, typed out; it fails if one character of it changes.
    CHECK(ui::detail::path_builder_hint(GameMode::CloneHero) ==
          "Build your own Star Power path for this song and see what each choice costs");
    check_meter_named_by_game(ui::detail::path_builder_hint(GameMode::CloneHero),
                              ui::detail::path_builder_hint(GameMode::StageTour));
}

TEST_CASE("Path Builder impossible window: Stage Tour's message says Stage Power, Clone Hero's reads as before") {
    using pathbuilder::impossible_window_text;
    // The reasons search_target gives for a window that cannot happen, and
    // best_finish's for one Safe paths refuses (TargetResult::failed_reason,
    // search/pather.h).
    const std::vector<std::string> reasons = {"activation", "window_end", "sqout", "short"};
    // The two whose message at the clicked window names the meter.
    for (const char* reason : {"activation", "window_end"}) {
        CAPTURE(reason);
        check_meter_named_by_game(impossible_window_text(reason, true, GameMode::CloneHero),
                                  impossible_window_text(reason, true, GameMode::StageTour));
    }
    for (const std::string& reason : reasons) {
        CAPTURE(reason);
        // Every message reads the same in both games apart from the meter's
        // name, and Stage Tour's never uses Clone Hero's.
        for (const bool at_click : {true, false}) {
            CAPTURE(at_click);
            const std::string st = impossible_window_text(reason, at_click, GameMode::StageTour);
            CHECK_FALSE(has_clone_hero_name(st));
            CHECK(st == with_stage_tour_name(impossible_window_text(reason, at_click, GameMode::CloneHero)));
        }
        // The form with no mode reads the open one.
        for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
            const std::string given = impossible_window_text(reason, true, game);
            const ScopedGameMode mode(game);
            CHECK(impossible_window_text(reason, true) == given);
        }
    }
}

TEST_CASE("Path Builder chart with no phrases: Stage Tour's message says Stage Power, Clone Hero's reads as before") {
    // Clone Hero's is the text the builder has always shown, typed out; it
    // fails if one character of it changes.
    CHECK(pathbuilder::nothing_to_build_text(GameMode::CloneHero) ==
          "This chart has no Star Power phrases, so there is no path to build.");
    check_meter_named_by_game(pathbuilder::nothing_to_build_text(GameMode::CloneHero),
                              pathbuilder::nothing_to_build_text(GameMode::StageTour));
}

TEST_CASE("Path Builder fill under a running window: Stage Tour's reason says Stage Power, Clone Hero's reads as before") {
    // Trivium "Feast of Fire" with one window at tick 180000: a fill sits on
    // that window's end tick, which is still under the meter
    // (core::after_sp_end), so the builder refuses it for the running window.
    const Song& song = corpus::song_named("Trivium - Feast of Fire");
    const TargetResult found = search_target(song, corpus::default_cfg(), activation_pins({180000}));
    REQUIRE_FALSE(found.paths.empty());
    const PreviewScene scene = build_preview_scene(song, &found.paths.front(), corpus::default_cfg().sp_cap,
                                                   corpus::default_cfg().rules);
    REQUIRE(scene.activations.size() == 1);
    const std::optional<size_t> fill = fill_index_on_chord(scene, scene.activations[0].sp_end_tick);
    REQUIRE(fill.has_value());

    pathbuilder::FillRefusal ch_kind = pathbuilder::FillRefusal::None;
    pathbuilder::FillRefusal st_kind = pathbuilder::FillRefusal::None;
    const std::string ch = pathbuilder::fill_reason(scene, *fill, ch_kind, GameMode::CloneHero);
    const std::string st = pathbuilder::fill_reason(scene, *fill, st_kind, GameMode::StageTour);
    REQUIRE(ch_kind == pathbuilder::FillRefusal::SpRunning);
    // Only the words change: the refusal is the same in both games.
    CHECK(st_kind == ch_kind);
    check_meter_named_by_game(ch, st);

    // The forms with no mode read the open one.
    for (const GameMode game : {GameMode::CloneHero, GameMode::StageTour}) {
        pathbuilder::FillRefusal kind = pathbuilder::FillRefusal::None;
        const std::string given = pathbuilder::fill_reason(scene, *fill, kind, game);
        const ScopedGameMode mode(game);
        CHECK(pathbuilder::fill_reason(scene, *fill) == given);
        CHECK(pathbuilder::fill_reason(scene, *fill, kind) == given);
    }
}

TEST_CASE("the Clone Hero name test catches both spellings and nothing inside a word") {
    // The check the cases above lean on, tried on each form it must catch
    // and on words that only hold the letters.
    CHECK(has_clone_hero_name("SP drain"));
    CHECK(has_clone_hero_name("the SP end"));
    CHECK(has_clone_hero_name("SP"));
    CHECK(has_clone_hero_name("Star Power saved"));
    CHECK_FALSE(has_clone_hero_name("Stage Power saved"));
    CHECK_FALSE(has_clone_hero_name("SPEED and CLASP"));
}
