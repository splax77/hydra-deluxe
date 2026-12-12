// Note values, multiplier squeezes and star cutoffs read the chord's or the
// caller's GameRules (core/game_rules.h). Each case builds its own chords with
// the parsers' own builders (Chord::add_note, add_kick and the markers), under
// each game's table, and checks what the owners answer. Every expected value
// is read from an owner or from the case's own input.

#include "doctest.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "core/game_rules.h"
#include "core/model.h"
#include "core/scoring.h"
#include "core/stars.h"
#include "core/timing.h"

using namespace hydra;

namespace {

// The marked notes a chart can write on a pad: a cymbal, an accent and a
// ghost, each on the yellow lane, which can carry all three.
enum class Mark { Cymbal, Accent, Ghost };

// A one-note chord under `game`: the yellow pad, with `mark` on it.
Chord marked_yellow(const GameRules& game, Mark mark) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    switch (mark) {
        case Mark::Cymbal: c.apply_cymbal(NoteColor::Yellow); break;
        case Mark::Accent: c.apply_accent(NoteColor::Yellow); break;
        case Mark::Ghost: c.apply_ghost(NoteColor::Yellow); break;
    }
    return c;
}

// A one-note chord under `game`: the plain yellow pad.
Chord plain_yellow(const GameRules& game) {
    Chord c(game);
    c.add_note(NoteColor::Yellow);
    return c;
}

// The one note of a one-note chord.
ChordNote only_note(const Chord& c) {
    const Chord::NoteList list = c.note_list();
    REQUIRE(list.size() == 1);
    return list[0];
}

// Every combo from 0 up to the first one at the top multiplier, so a walk
// over it meets every multiplier step.
std::vector<int> combos_through_top_multiplier() {
    const int last = (std::numeric_limits<int>::max)();
    const int top = to_multiplier(last);
    std::vector<int> out;
    for (int combo = 0;; ++combo) {
        out.push_back(combo);
        if (to_multiplier(combo) == top || combo == last) break;
    }
    return out;
}

// What one lane of a chord holds: nothing, or a note with a ghost or accent
// mark or none, and with its lane's flag (a cymbal, or a 2x kick) or not.
struct LaneState {
    bool present = false;
    NoteDynamicType dyn = NoteDynamicType::Normal;
    bool flagged = false;
};

std::vector<LaneState> lane_states(NoteColor colour) {
    std::vector<LaneState> out{LaneState{}};
    for (NoteDynamicType dyn :
         {NoteDynamicType::Normal, NoteDynamicType::Ghost, NoteDynamicType::Accent}) {
        out.push_back({true, dyn, false});
        if (lane_allows_flag(colour)) out.push_back({true, dyn, true});
    }
    return out;
}

void add_lane(Chord& c, NoteColor colour, const LaneState& s) {
    if (!s.present) return;
    if (colour == NoteColor::Kick) {
        c.add_kick(s.flagged, s.dyn);
        return;
    }
    c.add_note(colour);
    if (s.flagged) c.apply_cymbal(colour);
    if (s.dyn == NoteDynamicType::Ghost) c.apply_ghost(colour);
    if (s.dyn == NoteDynamicType::Accent) c.apply_accent(colour);
}

// Every non-empty chord one tick of a chart can hold under `game`: each lane
// empty or holding any note its lane can carry.
std::vector<Chord> every_chord(const GameRules& game) {
    const NoteColor lanes[Chord::kLanes] = {NoteColor::Kick, NoteColor::Red, NoteColor::Yellow,
                                            NoteColor::Blue, NoteColor::Green};
    std::vector<Chord> out{Chord(game)};
    for (NoteColor colour : lanes) {
        std::vector<Chord> next;
        for (const Chord& base : out) {
            for (const LaneState& s : lane_states(colour)) {
                Chord c = base;
                add_lane(c, colour, s);
                next.push_back(c);
            }
        }
        out = std::move(next);
    }
    std::vector<Chord> non_empty;
    for (const Chord& c : out)
        if (c.count() > 0) non_empty.push_back(c);
    return non_empty;
}

// The exact product of `base` and `multiplier`, in hundredths of a point.
// Every multiplier this is called with is a whole number of hundredths, which
// this checks, so the product is exact in integers.
int64_t exact_product_in_hundredths(int64_t base, float multiplier) {
    const long hundredths = std::lround(multiplier * 100.0f);
    REQUIRE(static_cast<float>(hundredths) / 100.0f == multiplier);
    return base * hundredths;
}

}  // namespace

TEST_CASE("game rules scoring: a chord carries the game it was read under") {
    CHECK(&Chord().game_rules() == &kCloneHeroRules);
    CHECK(&Chord(kStageTourRules).game_rules() == &kStageTourRules);
    // The same notes under two games are two chords: they are priced apart.
    CHECK(plain_yellow(kCloneHeroRules) != plain_yellow(kStageTourRules));
    CHECK(plain_yellow(kStageTourRules) == plain_yellow(kStageTourRules));
}

TEST_CASE("game rules scoring: under Stage Tour a cymbal, accent or ghost pays a plain pad's price") {
    for (Mark mark : {Mark::Cymbal, Mark::Accent, Mark::Ghost}) {
        CAPTURE(static_cast<int>(mark));
        {
            // Stage Tour: the note's price is the plain pad's.
            const GameRules& game = kStageTourRules;
            const ChordNote plain = only_note(plain_yellow(game));
            const ChordNote marked = only_note(marked_yellow(game, mark));
            CHECK(marked.basescore(game) == plain.basescore(game));
            CHECK(marked.plain_basescore(game) == plain.basescore(game));

            // The chord pays the same at every combo, in every score line,
            // and the mark earns nothing: no Accent or Ghost line, and a
            // fill's activation note loses nothing when it is hit plain.
            for (int combo : combos_through_top_multiplier()) {
                CAPTURE(combo);
                std::vector<CategoryScores> per_note;
                const CategoryScores m = category_scores(marked_yellow(game, mark), combo, &per_note);
                const CategoryScores p = category_scores(plain_yellow(game), combo);
                CHECK(m.notes == p.notes);
                CHECK(m.combo == p.combo);
                CHECK(m.sp == p.sp);
                CHECK(m.accent == 0);
                CHECK(m.ghost == 0);
                REQUIRE(per_note.size() == 1);
                CHECK(per_note[0].dynamics_bonus == 0);
                CHECK(per_note[0].dynamics_shares == LineShares{});
            }
        }
        {
            // Clone Hero: the same marked note pays more than the plain pad,
            // so the block above can fail. test_model's basescore cases
            // require the Clone Hero prices themselves.
            const GameRules& game = kCloneHeroRules;
            const ChordNote plain = only_note(plain_yellow(game));
            const ChordNote marked = only_note(marked_yellow(game, mark));
            CHECK(marked.basescore(game) > plain.basescore(game));
            CHECK(marked.basescore() == marked.basescore(game));
            const int combo = 0;
            const CategoryScores m = category_scores(marked_yellow(game, mark), combo);
            const CategoryScores p = category_scores(plain_yellow(game), combo);
            CHECK(m.notes + m.accent + m.ghost > p.notes + p.accent + p.ghost);
        }
    }
}

TEST_CASE("game rules scoring: under Stage Tour no chord has a multiplier squeeze") {
    const std::vector<int> combos = combos_through_top_multiplier();

    int stage_tour_squeezes = 0;
    for (const Chord& chord : every_chord(kStageTourRules))
        for (int combo : combos)
            if (MultSqueeze::applies(chord, combo)) ++stage_tour_squeezes;
    CHECK(stage_tour_squeezes == 0);

    // The same chords under Clone Hero's table do have squeezes, so the walk
    // above meets chords the rule would otherwise take.
    int clone_hero_squeezes = 0;
    for (const Chord& chord : every_chord(kCloneHeroRules))
        for (int combo : combos)
            if (MultSqueeze::applies(chord, combo)) ++clone_hero_squeezes;
    CHECK(clone_hero_squeezes > 0);
}

TEST_CASE("game rules scoring: Stage Tour's star cutoffs are its multipliers, rounded up") {
    const GameRules& game = kStageTourRules;
    // A chart of one plain pad under Stage Tour: its base is that pad's price.
    const int64_t base = only_note(plain_yellow(game)).basescore(game);

    Path path;
    path.notes_points = base;
    REQUIRE(path.chart_base_score() == base);
    const StarCutoffs sc = star_cutoffs(path, game);
    CHECK(sc.star_count == game.star_count);

    bool some_product_fractional = false;
    for (int stars = 1; stars <= game.star_count; ++stars) {
        CAPTURE(stars);
        const int64_t product = exact_product_in_hundredths(base, game.star_multipliers[stars - 1]);
        if (product % 100 != 0) some_product_fractional = true;
        const int64_t cutoff = star_cutoff(base, stars, game);
        CHECK(sc.cutoffs[static_cast<size_t>(stars - 1)] == cutoff);
        // Rounded up: at or above the product, and less than a point above.
        CHECK(cutoff * 100 >= product);
        CHECK((cutoff - 1) * 100 < product);
    }
    // The base must give a fractional product, or rounding up is untested.
    CHECK(some_product_fractional);

    // There is no star past the game's last.
    CHECK_THROWS_AS(star_cutoff(base, game.star_count + 1, game), std::out_of_range);

    // A score past every cutoff earns the game's last star and no more.
    const int64_t past_every_cutoff = (std::numeric_limits<int64_t>::max)();
    CHECK(stars_for_score(sc, past_every_cutoff) == game.star_count);
    CHECK(stars_for_score(star_cutoffs(path), past_every_cutoff) == kCloneHeroRules.star_count);
}

TEST_CASE("game rules scoring: Clone Hero's owners answer as they do with no game named") {
    Path path;
    path.notes_points = 1000;
    path.score_combo = 5000;
    for (int stars = 1; stars <= kCloneHeroRules.star_count; ++stars) {
        CAPTURE(stars);
        CHECK(star_cutoff(path.notes_points, stars, kCloneHeroRules) ==
              star_cutoff(path.notes_points, stars));
    }
    CHECK(star_cutoffs(path, kCloneHeroRules).cutoffs == star_cutoffs(path).cutoffs);
    CHECK(path_stars(path, kCloneHeroRules) == path_stars(path));
}

TEST_CASE("game rules scoring: under Clone Hero a second note of one colour is refused") {
    Chord c(kCloneHeroRules);
    c.add_note(NoteColor::Yellow);
    CHECK_THROWS_AS(c.add_note(NoteColor::Yellow), ChartFileError);
    CHECK(c.count() == 1);
}
