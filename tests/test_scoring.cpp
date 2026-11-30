// The squeeze-out rule's one body (core/scoring.h): sqout_late_notes names
// the notes a squeezed-out chord pays outside Star Power, and category_scores
// takes exactly their doubling away.

#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "core/model.h"
#include "core/replay.h"
#include "core/rules.h"
#include "core/scoring.h"
#include "core/timing.h"
#include "corpus_util.h"
#include "replay_schedule.h"  // schedule::press_groups and schedule::kept_gems, the schedule's copies

using namespace hydra;

namespace {

// The first combo the game pays at x2, read from to_multiplier, the owner of
// the multiplier steps.
int first_x2_combo() {
    int combo = 0;
    while (to_multiplier(combo) < 2) ++combo;
    return combo;
}

// Calls visit(chart, song, act_ticks, replay) for every stored path of every
// corpus chart at the app's default settings: `act_ticks` holds the tick of
// each activation the path walks, and `replay` is replay_stored_path's
// result. A chart that loads empty or throws fails the running case by name,
// so no chart is passed over quietly.
template <typename Visit>
void for_each_corpus_path(Visit&& visit) {
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for (const std::string& chart : corpus::chart_paths()) {
        CAPTURE(chart);
        try {
            const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
            if (song.is_empty()) {
                FAIL_CHECK(chart + " loads with no notes");
                continue;
            }
            const HydraRecord& rec = corpus::analyzed(chart, cfg);
            for (const Path* p : rec.all_paths()) {
                std::vector<int64_t> act_ticks;
                for (const Activation& a : p->walk_activations()) act_ticks.push_back(a.timecode.ticks());
                const PathReplay replay = replay_stored_path(song, *p, cfg.rules);
                visit(chart, song, act_ticks, replay.result);
            }
        } catch (const std::exception& e) {
            FAIL_CHECK(chart + ": " + e.what());
        }
    }
}

// The place, in a replay chord's notes (Chord::note_list(true) order), of the
// gem Chord::activation_note names on `chord`. Unset when no replay note has
// its colour.
std::optional<size_t> activating_place(const hydra::Chord& chord, const std::vector<ReplayNote>& notes) {
    if (notes.empty()) return std::nullopt;
    const NoteColor top = chord.activation_note().colortype;
    for (size_t k = 0; k < notes.size(); ++k)
        if (notes[k].color == top) return k;
    return std::nullopt;
}

}  // namespace

TEST_CASE("scoring: a squeezed-out chord pays its first note outside Star Power, or every note under the whole-chord rule") {
    // A kick, a red and a blue: three plain notes of one price, so the
    // base-sorted order keeps lane order and the kick is the first note.
    hydra::Chord three;  // qualified: windows.h declares a Chord too
    three.add_note(NoteColor::Kick);
    three.add_note(NoteColor::Red);
    three.add_note(NoteColor::Blue);
    const hydra::Chord::NoteList order = three.note_list(true);
    REQUIRE(order.size() == 3);
    const size_t kick_place = 0;
    CHECK(order[kick_place].colortype == NoteColor::Kick);

    CHECK(sqout_late_notes(three, core::SqOutRule::FirstNote) == std::vector<size_t>{kick_place});
    std::vector<size_t> every_place;
    for (size_t place = 0; place < order.size(); ++place) every_place.push_back(place);
    CHECK(sqout_late_notes(three, core::SqOutRule::WholeChord) == every_place);
    CHECK(sqout_late_notes(hydra::Chord{}, core::SqOutRule::WholeChord).empty());
}

TEST_CASE("scoring: a chord crossing the x2 step pays each note at its own multiplier and a squeeze-out loses the late notes' doubling") {
    // A red and a kick hit two short of the x2 combo: the first note lands
    // one short of it and pays at x1, the second lands on it and pays at x2.
    const int x2_from = first_x2_combo();
    const int combo_before = x2_from - 2;

    hydra::Chord chord;
    chord.add_note(NoteColor::Red);
    chord.add_note(NoteColor::Kick);
    // Both are plain pads, each worth kNoteBasePoints at 1x (model.h).
    const int first_paid = kNoteBasePoints * 1;
    const int second_paid = kNoteBasePoints * 2;
    // Star Power pays kStarPowerMultiplier copies of each paid value; its
    // share is the copies beyond the one already paid.
    const int sp_share = (kStarPowerMultiplier - 1) * (first_paid + second_paid);

    const CategoryScores first = category_scores(chord, combo_before, nullptr, core::SqOutRule::FirstNote);
    const CategoryScores whole = category_scores(chord, combo_before, nullptr, core::SqOutRule::WholeChord);
    for (const CategoryScores* s : {&first, &whole}) {
        CHECK(s->notes == kNoteBasePoints + kNoteBasePoints);
        CHECK(s->combo == second_paid - kNoteBasePoints);
        CHECK(s->sp == sp_share);
        CHECK(s->accent == 0);
        CHECK(s->ghost == 0);
        CHECK(s->multiplier == 1);
        CHECK(s->multiplier_after == 2);
        CHECK(s->combo_after == x2_from);
    }
    // A lost doubling is the note's paid value: FirstNote loses the first
    // note's, WholeChord both.
    CHECK(first.sqout_reduction == first_paid);
    CHECK(whole.sqout_reduction == first_paid + second_paid);
    CHECK(first.sqout_sp() == sp_share - first_paid);
    CHECK(whole.sqout_sp() == sp_share - first_paid - second_paid);
}

// press_groups sends the activating gem alone first, while category_scores
// prices a chord's gems cheapest first (multsqueeze_gain). The two agree on
// what the game pays only while the activating gem is the one Hydra paid at
// the chord's lowest multiplier. On every activation chord of every corpus
// path whose gems Hydra paid at more than one multiplier
// (ReplayNote::multiplier), the gem Chord::activation_note names must be paid
// at the lowest of them. A failure names the chart and chord: the plan's P21
// split, which goes to the user and is not settled here.
TEST_CASE("scoring: on every corpus activation chord across a multiplier step, the activating gem is paid at the lowest multiplier") {
    int activation_chords = 0;
    int across_a_step = 0;
    for_each_corpus_path([&](const std::string& chart, const Song& song, const std::vector<int64_t>& act_ticks,
                             const ReplayResult& replay) {
        REQUIRE(replay.chords.size() <= song.sequence.size());
        std::map<int64_t, size_t> place_of_tick;
        for (size_t i = 0; i < replay.chords.size(); ++i) place_of_tick[replay.chords[i].tick] = i;
        for (const int64_t tick : act_ticks) {
            const auto found = place_of_tick.find(tick);
            CHECK_MESSAGE(found != place_of_tick.end(), chart << ": no replay chord on activation tick " << tick);
            if (found == place_of_tick.end()) continue;
            const ReplayChord& c = replay.chords[found->second];
            ++activation_chords;
            const std::optional<size_t> gem = activating_place(song.sequence[found->second].chord, c.notes);
            CHECK_MESSAGE(gem.has_value(), chart << ": chord " << c.index << " has no replay note on its activating gem");
            if (!gem) continue;
            int lowest = c.notes.front().multiplier;
            int highest = lowest;
            for (const ReplayNote& n : c.notes) {
                lowest = std::min(lowest, n.multiplier);
                highest = std::max(highest, n.multiplier);
            }
            if (lowest == highest) continue;
            ++across_a_step;
            CHECK_MESSAGE(c.notes[*gem].multiplier == lowest,
                          chart << ": activation chord " << c.index << " (tick " << c.tick << ") pays its activating gem at x"
                                << c.notes[*gem].multiplier << " and its lowest gem at x" << lowest);
        }
    });
    CHECK(activation_chords > 0);
    MESSAGE("activation chords read: " << activation_chords << ", across a multiplier step: " << across_a_step);
}

TEST_CASE("scoring: press groups send the activating gem alone first, then the rest lower multiplier first") {
    // Places: 0 the flagged activation gem, then 1 and 2. The flagged gem
    // goes alone first; the rest share one press at one multiplier.
    CHECK(press_groups({2, 2, 2}, {0, 1, 2}, size_t{0}) == std::vector<std::vector<size_t>>{{0}, {1, 2}});
    CHECK(press_groups({2, 2, 2}, {0, 1, 2}, size_t{2}) == std::vector<std::vector<size_t>>{{2}, {0, 1}});
    // No flagged gem, one multiplier: one group.
    CHECK(press_groups({1, 1}, {0, 1}, std::nullopt) == std::vector<std::vector<size_t>>{{0, 1}});
    // A chord across a multiplier step: the lower multiplier first, each
    // group in its places' order.
    CHECK(press_groups({3, 2, 3}, {0, 1, 2}, std::nullopt) == std::vector<std::vector<size_t>>{{1}, {0, 2}});
    CHECK(press_groups({4, 3, 3}, {0, 1, 2}, size_t{0}) == std::vector<std::vector<size_t>>{{0}, {1, 2}});
    // A flagged gem that is not among the places sent goes in no group.
    CHECK(press_groups({1, 2, 2}, {1, 2}, size_t{0}) == std::vector<std::vector<size_t>>{{1, 2}});
    // A declined chord that sends nothing is still one press.
    CHECK(press_groups({}, {}, std::nullopt) == std::vector<std::vector<size_t>>(1));
}

// The engine's press_groups and the schedule's copy (schedule::press_groups,
// which T3 of the range-and-order plan deletes) give the same groups for every
// chord of every corpus path, on each set of gems the schedule sends: every
// gem, and a declined chord's kept gems (schedule::kept_gems), each with the
// activating gem flagged on an activation's chord and with none flagged.
TEST_CASE("scoring: press groups match the schedule's copy on every corpus chord") {
    int compared = 0;
    for_each_corpus_path([&](const std::string& chart, const Song& song, const std::vector<int64_t>& act_ticks,
                             const ReplayResult& replay) {
        REQUIRE(replay.chords.size() <= song.sequence.size());
        for (size_t i = 0; i < replay.chords.size(); ++i) {
            const ReplayChord& c = replay.chords[i];
            const hydra::Chord& chord = song.sequence[i].chord;
            std::vector<int> mults;
            for (const ReplayNote& n : c.notes) mults.push_back(n.multiplier);
            std::vector<size_t> every;
            for (size_t k = 0; k < c.notes.size(); ++k) every.push_back(k);
            const bool is_activation = std::find(act_ticks.begin(), act_ticks.end(), c.tick) != act_ticks.end();
            const std::optional<size_t> first = is_activation ? activating_place(chord, c.notes) : std::nullopt;
            const std::vector<size_t> kept = schedule::kept_gems(chord, c.notes).places;
            const std::vector<size_t>* const gem_sets[] = {&every, &kept};
            for (const std::vector<size_t>* places : gem_sets) {
                for (const std::optional<size_t> flag : {first, std::optional<size_t>{}}) {
                    CHECK_MESSAGE(press_groups(mults, *places, flag) == schedule::press_groups(mults, *places, flag),
                                  chart << ": chord " << c.index << " groups differ from the schedule's");
                    ++compared;
                }
            }
        }
    });
    CHECK(compared > 0);
}
