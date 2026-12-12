// The rules that differ between the two games Hydra paths, Clone Hero and
// Stage Tour, as one table per game.
//
// These are facts about a game. The user's own judgment calls are core::Rules
// (core/rules.h, read from hydra_rules.ini), and the two stay apart.
//
// There are exactly two tables, kCloneHeroRules and kStageTourRules. A Song
// carries the one it was read under (Song::game_rules). Each owner of a rule
// that differs keeps its name and its job, and reads its field here.
//
// Clone Hero's table is filled from the owners' own named constants. Where
// the owner's rule is a branch and not a number, the field is an enum, and
// Clone Hero's value picks that branch. Stage Tour's table holds only values
// read from the game's code, and each one names the game method it was read
// from (docs/stage-tour/README.md).

#ifndef HYDRA_CORE_GAME_RULES_H
#define HYDRA_CORE_GAME_RULES_H

#include <optional>

namespace hydra {

// What a ghost or accent mark does to a note's points. ChordNote::basescore
// (core/model.cpp) is the owner.
enum class DynamicsPay {
    Doubled,  // the owner's doubling branch
    Plain,    // a marked note pays what an unmarked one does
};

// Whether a chord may hold a pad and the same colour's cymbal at once.
// Chord::add_note (core/model.cpp) is the owner.
enum class SameColourNotes {
    Refused,            // the owner's duplicate-note refusal
    PadAndCymbalApart,  // both are kept, each its own note and press
};

// Whether a fill must have Star Power ready by a deadline. fill_refuses
// (core/model.h), as the engine calls it, is the owner.
enum class FillDeadline {
    ByFillRule,  // the deadline of the run's FillDeadlineRule (core/song.h)
    None,        // only the meter and Star Power being off are tested
};

// Where a chart's fills come from. Song::check_activations (core/song.cpp)
// is the owner.
enum class FillSource {
    ChartOrGenerated,  // the owner's generators run for a chart with none
    ChartOnly,         // no fill is ever generated
};

// Which chord a chart's fill lands on. place_authored_fills
// (parse/song.cpp) is the owner.
enum class FillLanding {
    NearestChord,           // the owner's chords_around pick
    LastPaddedChordInside,  // the last chord inside the fill, its end
                            // included, that has a pad or cymbal
};

// How song speed changes the hit window. window_side_ms (core/note_window.h)
// is the owner.
enum class WindowSpeedScale {
    None,              // the owner has no speed term
    WidenAboveNormal,  // the side times the speed ratio above
                       // kNormalSpeedPercent, unchanged below
};

// Which chords a drum lane reads, and which pads it lights from them.
// light_drum_lanes (parse/song.h) is the owner.
enum class DrumLanePick {
    FirstChords,        // the owner's Clone Hero branch (game_lane_pads)
    LowestLanesInside,  // the chords inside the lane in time order, each
                        // one's lanes lowest lane_bit first, until the lane
                        // has one (single) or two (double); a pad and the
                        // same colour's cymbal are two lanes
};

struct GameRules {
    // A cymbal note's points on top of a plain note's.
    int cymbal_bonus_points;
    DynamicsPay dynamics_pay;
    SameColourNotes same_colour_notes;

    // The star multipliers, one per star from 1 star up, and how many.
    const float* star_multipliers;
    int star_count;

    // The song speed limits, whole percent.
    int min_speed_percent;
    int max_speed_percent;

    FillDeadline fill_deadline;
    FillSource fill_source;
    FillLanding fill_landing;

    // The hit window's side, in ms, when the game's window is one fixed
    // size. Unset when the window is worked out per note from its
    // neighbours (core/note_window.h).
    std::optional<double> fixed_window_side_ms;
    WindowSpeedScale window_speed_scale;

    DrumLanePick drum_lane_pick;
};

extern const GameRules kCloneHeroRules;
extern const GameRules kStageTourRules;

}  // namespace hydra

#endif  // HYDRA_CORE_GAME_RULES_H
