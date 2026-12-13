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
// Clone Hero's value picks that branch. Stage Tour's table names beside each
// value where it comes from; a value read from the game's code names the game
// method (docs/stage-tour/README.md).
//
// Each field's comment ends with a line starting "Rests on:". It says what
// Stage Tour's value stands on, as one of three sources. A game fact is a
// section of docs/stage-tour/README.md, read from the game's code. The user's
// choice is the user's own words or the answer they clicked, with the session
// it was given in. Today's screen means Stage Tour keeps what it shows now,
// and nothing is taken away.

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

// Which list of difficulties the game offers. app::offered_difficulties
// (app/config.cpp) is the owner, and keeps both lists (parse/song.h), since
// the difficulty type lives in the parse library.
enum class DifficultyList {
    Four,  // the owner's kAllDifficulties branch
    Six,   // the owner's kStageTourDifficulties branch
};

// Which difficulty a fresh settings file starts on. app::default_difficulty
// (app/config.cpp) is the owner, and turns it into a Difficulty, since the
// difficulty type lives in the parse library.
enum class DefaultDifficulty {
    Expert,      // Difficulty::Expert
    ExpertPlus,  // Difficulty::ExpertPlus
};

// Where the library's songs come from. The library table, its heading and
// search hint (ui/library_table.cpp, ui/library_model.cpp) and the search
// tips (app/library_query.cpp) read it.
enum class LibraryKind {
    UserFolders,  // chart folders the user points Hydra at, each its own song
    GameInstall,  // the game's own install, with no song folders
};

// How a song's length is worked out. song_length_ms (app/song_length.h) is
// the owner.
enum class SongLengthRule {
    ChartEnd,                 // the owner's branch that weighs the last note,
                              // the end event and the stated length
    StatedAudioPlusEndDelay,  // the stated audio length plus the game's end
                              // delay
};

struct GameRules {
    // A cymbal note's points on top of a plain note's. ChordNote::basescore
    // (core/model.cpp) is the owner.
    // Rests on: game fact, section 4, "Notes": "HOPO, tap, cymbal, accent and
    // ghost notes are worth no extra."
    int cymbal_bonus_points;
    // What a ghost or accent mark pays (DynamicsPay).
    // Rests on: game fact, section 4, "Notes", as above.
    DynamicsPay dynamics_pay;
    // Whether a chord may hold a pad and the same colour's cymbal
    // (SameColourNotes).
    // Rests on: game fact, section 2, "Four-lane folding".
    SameColourNotes same_colour_notes;

    // The star multipliers, one per star from 1 star up. core/stars.cpp is
    // the owner.
    // Rests on: game fact, section 4, "Stars".
    const float* star_multipliers;
    // How many stars the game has, and so how many multipliers.
    // Rests on: game fact, section 4, "Stars".
    int star_count;

    // The lowest song speed, whole percent. The speed key in app/config.cpp
    // clamps to it, and the Settings panel prints it.
    // Rests on: game fact, section 6, "Song speed".
    int min_speed_percent;
    // The highest song speed, whole percent, read by the same owners.
    // Rests on: game fact, section 6, "Song speed".
    int max_speed_percent;

    // Whether a fill must have Star Power ready by a deadline (FillDeadline).
    // Rests on: game fact, section 3, "No fill deadline".
    FillDeadline fill_deadline;
    // Where a chart's fills come from (FillSource).
    // Rests on: game fact, section 3, "Fills come only from the chart".
    FillSource fill_source;
    // Which chord a chart's fill lands on (FillLanding).
    // Rests on: game fact, section 3, "The activation note".
    FillLanding fill_landing;

    // The hit window's side, in ms, when the game's window is one fixed
    // size. Unset when the window is worked out per note from its
    // neighbours (core/note_window.h).
    // Rests on: game fact, section 5.
    std::optional<double> fixed_window_side_ms;
    // How song speed changes the hit window (WindowSpeedScale).
    // Rests on: game fact, section 5, "Song speed".
    WindowSpeedScale window_speed_scale;

    // Which chords a drum lane reads, and which pads it lights (DrumLanePick).
    // Rests on: game fact, section 5, "Drum rolls".
    DrumLanePick drum_lane_pick;

    // The game's name as the screens print it. app::game_name
    // (app/config.cpp) is the owner.
    // Rests on: today's screen; each game is called by its own name.
    const char* game_name;
    // The game's name for Star Power. app::power_name (app/path_view.cpp) is
    // the owner.
    // Rests on: the user's choice "Keep it, Stage Power words" (session
    // 14c20574), and the game fact in section 1's own title, "Star power
    // (Stage Power)".
    const char* power_name;
    // The short name the screens print where Clone Hero's say "SP".
    // app::power_short (app/path_view.cpp) is the owner.
    // Rests on: the user's choice "Keep it, Stage Power words" (session
    // 14c20574).
    const char* power_short;
    // Which difficulties the game offers (DifficultyList).
    // Rests on: game fact, section 2, "The chart" (Beginner plays the Easy
    // notes, Expert+ the Expert notes) and "Kicks".
    DifficultyList difficulty_list;
    // Which difficulty a fresh settings file starts on (DefaultDifficulty).
    // Rests on: the user's choice. Offered "Make Expert+ Stage Tour's default,
    // which matches Clone Hero's default of 2x Bass on.", the user answered
    // "plan all of the fixes." (session b1bd4715).
    DefaultDifficulty default_difficulty;
    // The word for the streak in the Score breakdown's bonus row.
    // build_score_breakdown (app/path_view.cpp) is the owner.
    // Rests on: today's screen; the game's own word is the streak (section
    // 1, "What it does", "streak multiplier").
    const char* streak_word;
    // Whether the Settings panel offers the SP cap box. render_panel
    // (ui/settings_bar.cpp) is the owner.
    // Rests on: game fact, section 1, "The cap throws the excess away": the
    // cap is the game's own, not a setting.
    bool sp_cap_row;
    // Whether the Settings panel's Chart group offers 2x Bass and Note
    // Shuffle. That group, in ui/settings_bar.cpp, is the owner.
    // Rests on: game fact, section 6, "No Kicks" (the only drum modifier), and
    // section 2, "Kicks" (2x kicks are Expert+'s own chart).
    bool chart_modifier_rows;
    // Whether the rules group prints the speed box's range under it. The
    // rules group in ui/settings_bar.cpp is the owner.
    // Rests on: today's screen; nothing is taken away.
    bool speed_range_note;
    // Where the library's songs come from (LibraryKind).
    // Rests on: game fact, section 2, "Where everything is": every song lives
    // in one package, with no song folders.
    LibraryKind song_source;
    // The word for one song in the scan and batch texts, which pass it to
    // counted(...) (ui/library_dialogs.cpp, ui/app_state.cpp).
    // Rests on: the user's choice "Stage Tour words" (session 14c20574), and
    // the library's own heading, which already counts Stage
    // Tour's songs as songs (ui/library_model.cpp).
    const char* song_word;
    // The word for several songs, read by the same texts as song_word.
    // Rests on: the same words and heading as song_word.
    const char* songs_word;
    // Whether a path's average multiplier divides the whole score, solo
    // points included, by the chart's base score. Path::avg_mult
    // (core/model.cpp) reads it through one asker.
    // Rests on: game fact: the results screen sets its average multiplier to
    // the whole score over the base score (PlayerResultStats..ctor, RVA
    // 0x4C6EC50), and that score includes the solo payout (section 4, "Where
    // it shows").
    bool average_multiplier_counts_solo;
    // How a song's length is worked out (SongLengthRule). song_length_ms
    // (app/song_length.h) reads it through Song::game_rules.
    // Rests on: today's rule for each game; nothing is taken away. Stage
    // Tour's is the game fact in section 2, "What ends the song".
    SongLengthRule song_length;
    // Whether the Activations line ends with the chart's fill and phrase
    // counts (app::chart_counts_text). build_activations (app/path_view.cpp)
    // is the owner.
    // Rests on: the user's clicked-through two-mode mockup,
    // docs/mockups/two-modes/Main.dc.html. Clone Hero's line there ends "no
    // SP left over", and Stage Tour's ends "11 fills, 13 Stage Power phrases
    // in the chart".
    bool activations_chart_counts;
};

extern const GameRules kCloneHeroRules;
extern const GameRules kStageTourRules;

// Does `game` work a note's hit window out from its neighbours? A game with
// one fixed window side (GameRules::fixed_window_side_ms) does not. This is
// the one place that asks.
inline bool has_per_note_window(const GameRules& game) {
    return !game.fixed_window_side_ms.has_value();
}

// Does a ghost or accent mark change what a note pays under `game`
// (GameRules::dynamics_pay)? This is the one place that asks.
inline bool dynamics_change_pay(const GameRules& game) {
    return game.dynamics_pay == DynamicsPay::Doubled;
}

// Can two notes of one chord pay differently under `game`, so that a chord
// can have a multiplier squeeze (MultSqueeze::applies, core/model.cpp, which
// compares the notes' ChordNote::basescore)? It reads the two fields that
// ChordNote::basescore marks a note's pay up by. This is the one place that
// asks.
inline bool can_have_multiplier_squeeze(const GameRules& game) {
    return game.cymbal_bonus_points != 0 || dynamics_change_pay(game);
}

}  // namespace hydra

#endif  // HYDRA_CORE_GAME_RULES_H
