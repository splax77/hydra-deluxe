// The Preview draws Clone Hero 1.0's odd notes (NL-95 and NL-96 on
// docs/clone-hero/02-note-list.md): a note on no pad in its own lane beside
// the highway, never hit; two notes on one pad as two gems on one spot; and a
// Star Power phrase that gives none (Song::cancelled_sp_phrases) drawn as star
// notes only up to the chord before the first one its strip takes. Its solo
// box ends a solo with 1.0's message for the notes hit.
//
// The chart is Rush - YYZ from the test charts, read as the loader's own test
// reads it (tests/test_ch10_shuffle_load.cpp), with its id from
// hash_chart_file.

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "app/analysis.h"  // hash_chart_file
#include "app/preview_view.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/song.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "preview_config_util.h"
#include "preview_scene_fixtures.h"
#include "render/highway_draw.h"
#include "render/track_state.h"
#include "testdata_dirs.h"

using namespace hydra;
using app::PreviewLane;
using app::PreviewNote;
using app::PreviewScene;

// The whole file sits in its own namespace, so its short helper names never
// meet another test file's in a unity batch.
namespace preview_ch10_odd_notes_test {

// YYZ under `fills`, with its id as the app reads it (hash_chart_file).
Song load_yyz(FillDeadlineRule fills, bool noteshuffle) {
    const std::string path =
        corpus::root() + "/common/Summer Blast _25 Setlist/Tier 4/Rush - YYZ/notes.mid";
    ChartReading reading;
    reading.noteshuffle = noteshuffle;
    const std::string id = app::hash_chart_file(path).text();
    return load_songpath(path, reading, core::default_rules(), fills, id);
}

std::vector<PreviewNote> gems_at_tick(const PreviewScene& scene, int64_t tick) {
    std::vector<PreviewNote> out;
    for (const PreviewNote& n : scene.notes)
        if (n.tick == tick) out.push_back(n);
    return out;
}

// The track state's instant at `ms`, which holds the notes of the chord there.
const render::TrackInstant& instant_at(const render::TrackState& st, double ms) {
    const double t = ms / 1000.0;
    const auto it = std::find_if(st.instants().begin(), st.instants().end(),
                                 [t](const render::TrackInstant& i) { return i.t == t; });
    CAPTURE(ms);
    REQUIRE(it != st.instants().end());
    return *it;
}

std::vector<const render::DrawCommand*> of_mesh(const std::vector<render::DrawCommand>& cmds,
                                                render::MeshId mesh) {
    std::vector<const render::DrawCommand*> out;
    for (const render::DrawCommand& c : cmds)
        if (c.mesh == mesh) out.push_back(&c);
    return out;
}

TEST_CASE("preview ch10 odd notes: a note on no pad has its own lane, never the kick's") {
    CHECK(app::lane_of(NoteColor::NoPad) == PreviewLane::NoPad);
    CHECK(app::color_of(PreviewLane::NoPad) == NoteColor::NoPad);
    CHECK(app::lane_of(NoteColor::Kick) == PreviewLane::Kick);
}

// Fails if a note on no pad is drawn as a kick or dropped, or if the two notes
// of a doubled pad are merged into one gem.
TEST_CASE("preview ch10 odd notes: YYZ's 1.0 shuffle draws every note, odd ones included") {
    const Song song = load_yyz(FillDeadlineRule::Ch10, true);
    const PreviewScene scene = app::build_preview_base(song);

    // One gem per note of every chord, in note_list's order; a note on no pad
    // sits in the NoPad lane and only a kick in the Kick lane.
    size_t k = 0;
    for (const SongTimestamp& ts : song.sequence) {
        for (const ChordNote& n : ts.chord.note_list()) {
            REQUIRE(k < scene.notes.size());
            const PreviewNote& pn = scene.notes[k++];
            CHECK(pn.tick == ts.timecode.ticks());
            CHECK((pn.lane == PreviewLane::NoPad) == !has_pad(n));
            CHECK((pn.lane == PreviewLane::Kick) == (n.colortype == NoteColor::Kick));
        }
    }
    CHECK(k == scene.notes.size());

    // The two chords NL-95 records from the game: a note on no pad beside a
    // blue cymbal at tick 24960, and two yellow cymbals at tick 23760.
    const std::vector<PreviewNote> no_pad_chord = gems_at_tick(scene, 24960);
    CHECK(no_pad_chord.size() == 2);
    CHECK(std::count_if(no_pad_chord.begin(), no_pad_chord.end(),
                        [](const PreviewNote& n) { return n.lane == PreviewLane::NoPad; }) == 1);
    CHECK(std::count_if(no_pad_chord.begin(), no_pad_chord.end(), [](const PreviewNote& n) {
              return n.lane == PreviewLane::Blue && n.cymbal;
          }) == 1);
    const std::vector<PreviewNote> doubled = gems_at_tick(scene, 23760);
    CHECK(doubled.size() == 2);
    CHECK(std::count_if(doubled.begin(), doubled.end(), [](const PreviewNote& n) {
              return n.lane == PreviewLane::Yellow && n.cymbal;
          }) == 2);
}

// Fails either way round: a chord after the strip's start drawn as a star
// note, or a chord before it drawn plain. Also fails if the cancelled phrase
// is drawn as a phrase that gives Star Power.
TEST_CASE("preview ch10 odd notes: a cancelled phrase is star notes only before its first stripped chord") {
    const Song song = load_yyz(FillDeadlineRule::Ch10, true);
    REQUIRE(!song.cancelled_sp_phrases.empty());
    const PreviewScene scene = app::build_preview_base(song);
    const render::TrackState st = render::build_track_state(scene, render::TrackStateOptions{});

    for (const CancelledSpPhrase& c : song.cancelled_sp_phrases) {
        CAPTURE(c.start_tick);
        for (const app::PreviewSpan& p : scene.sp_phrases) CHECK(p.start_tick != c.start_tick);
        for (size_t i = 0; i <= c.last; ++i) {
            const SongTimestamp& ts = song.sequence[i];
            if (ts.timecode.ticks() < c.start_tick) continue;
            CAPTURE(ts.timecode.ticks());
            const render::TrackInstant& inst = instant_at(st, ts.timecode.ms());
            CHECK(render::toggle_on_after(inst.overdrive) == (i < c.first_stripped));
        }
    }
}

// Fails if the new lane or the odd-note path reached a chart with no odd note.
TEST_CASE("preview ch10 odd notes: under 1.1's shuffle every note sits in one of the five lanes") {
    const Song song = load_yyz(FillDeadlineRule::Ch11, true);
    const PreviewScene scene = app::build_preview_base(song);
    size_t notes = 0;
    for (const SongTimestamp& ts : song.sequence) notes += ts.chord.count();
    CHECK(scene.notes.size() == notes);
    for (const PreviewNote& n : scene.notes) CHECK(n.lane != PreviewLane::NoPad);
    CHECK(scene.cancelled_sp_star_spans.empty());
}

// Fails if a note on no pad flashes as hit, lights a target, or is drawn on
// the highway rather than left of its left railing.
TEST_CASE("preview ch10 odd notes: a note on no pad is an uncoloured cymbal beside the highway, never hit") {
    const render::PreviewConfig& cfg = shipped_preview_config();
    PreviewScene scene;
    scene.notes = {test_fixtures::note(1000.0, PreviewLane::NoPad)};
    const render::TrackState st = render::build_track_state(scene, render::TrackStateOptions{});

    // Midway into the time a hit note flashes for: the playhead is past it.
    const double now = 1.0 + cfg.gems.secs_fade / 2.0;
    const std::vector<render::DrawCommand> cmds = render::build_highway_draws(st, cfg, now, 1.0);
    const std::vector<const render::DrawCommand*> cymbals = of_mesh(cmds, render::MeshId::Cymbal);
    REQUIRE(cymbals.size() == 1);
    const render::DrawCommand& gem = *cymbals[0];
    CHECK(gem.material.kind == render::MaterialKind::Color);
    CHECK(gem.material.color.r == cfg.track.railing_color.r);
    CHECK(gem.material.color.g == cfg.track.railing_color.g);
    CHECK(gem.material.color.b == cfg.track.railing_color.b);
    CHECK(gem.alpha == 1.0f);
    // At its own time, gone past the strike line, not held on it.
    CHECK((gem.lo[2] + gem.hi[2]) * 0.5f ==
          doctest::Approx(render::time_to_z(cfg, now, 1.0, 1.0)));
    CHECK((gem.lo[2] + gem.hi[2]) * 0.5f != doctest::Approx(cfg.track.z_now));
    // Left of the left railing, so off the highway.
    CHECK(std::max(gem.lo[0], gem.hi[0]) <= render::railing_outer_x(cfg, false));
    for (const render::DrawCommand& c : cmds) {
        CHECK(c.material.texture != render::TextureId::TargetRedLight);
        CHECK(c.material.texture != render::TextureId::TargetYellowLight);
        CHECK(c.material.texture != render::TextureId::TargetBlueLight);
        CHECK(c.material.texture != render::TextureId::TargetGreenLight);
    }
}

// The steps are 1.0's ladder (code/4045/missed_note.cs lines 419 to 451).
// Fails if a solo with a miss still reads "Perfect Solo!", or if 1.1's "nice"
// step at 69 percent was carried over.
TEST_CASE("preview ch10 odd notes: a solo's end message follows 1.0's ladder") {
    CHECK(app::solo_end_message(10, 10) == "Perfect Solo!");
    CHECK(app::solo_end_message(9, 10) == "Awesome Choke!");
    CHECK(app::solo_end_message(95, 100) == "Awesome Solo!");
    CHECK(app::solo_end_message(90, 100) == "Great Solo!");
    CHECK(app::solo_end_message(80, 100) == "Good Solo!");
    CHECK(app::solo_end_message(70, 100) == "Solid Solo!");
    CHECK(app::solo_end_message(69, 100) == "Okay Solo...");
    CHECK(app::solo_end_message(60, 100) == "Okay Solo...");
    CHECK(app::solo_end_message(59, 100) == "Messy Solo...");
}

}  // namespace preview_ch10_odd_notes_test
