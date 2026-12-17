#include "core/game_rules.h"

#include <array>

#include "core/model.h"

namespace hydra {

namespace {

// Clone Hero's star multipliers, from 1 star to 7, copied from the game
// (v1.1.0.6142, decoded from GameAssembly.dll on 2026-09-27). The game's
// table has two more entries (5.2 and 6.0), but its star counter stops at 7,
// so they are never reached. Both tables are private to this file: everyone
// else reads them through a game's GameRules.
constexpr std::array<float, 7> kStarMultipliers{0.1f, 0.5f, 1.0f, 2.0f, 2.8f, 3.6f, 4.4f};

// Stage Tour's star multipliers, from 1 star to 6: the six floats of
// ScoringConstants (its static constructor makes a float array of 6), which
// BaseHitLogic.SetStarThresholds (0x3F99BE0) multiplies the base score by.
// docs/stage-tour/README.md, section 4, "Stars".
constexpr std::array<float, 6> kStageTourStarMultipliers{0.5f, 1.0f, 1.75f,
                                                         2.5f, 3.4f, 4.2f};

}  // namespace

// Today's rules, each moved from its owner's named constant or, for an enum,
// the owner's branch.
const GameRules kCloneHeroRules{
    kCymbalBonusPoints,               // cymbal_bonus_points (core/model.h)
    DynamicsPay::Doubled,             // dynamics_pay: ChordNote::basescore
    SameColourNotes::Refused,         // same_colour_notes: Chord::add_note
    kStarMultipliers.data(),          // star_multipliers, above
    static_cast<int>(kStarMultipliers.size()),  // star_count
    static_cast<int>(kStarMultipliers.size()),  // star_icons: one per star
    kMinSpeedPercent,                 // min_speed_percent (core/model.h)
    kMaxSpeedPercent,                 // max_speed_percent (core/model.h)
    FillDeadline::ByFillRule,         // fill_deadline: fill_refuses
    FillSource::ChartOrGenerated,     // fill_source: Song::check_activations
    FillLanding::NearestChord,        // fill_landing: place_authored_fills
    std::nullopt,                     // fixed_window_side_ms: window_side_ms
    WindowSpeedScale::None,           // window_speed_scale: window_side_ms
    DrumLanePick::FirstChords,        // drum_lane_pick: light_drum_lanes
    "Clone Hero",                     // game_name: app::game_name
    "Star Power",                     // power_name: app::power_name
    "SP",                             // power_short: app::power_short
    DifficultyList::Four,             // difficulty_list: offered_difficulties
    DefaultDifficulty::Expert,        // default_difficulty: app::default_difficulty
    true,                             // sp_cap_row: the SP cap box is drawn
    true,                             // chart_modifier_rows: 2x Bass, Note Shuffle
    LibraryKind::UserFolders,         // song_source: the user's chart folders
    "chart",                          // song_word
    "charts",                         // songs_word
    false,                            // average_multiplier_counts_solo:
                                      // Path::avg_mult's score without solo
    SongLengthRule::ChartEnd,         // song_length: song_length_ms
};

// Stage Tour's rules, each read from the game's code. The method each comes
// from is named beside it; docs/stage-tour/README.md gives the reading.
const GameRules kStageTourRules{
    // cymbal_bonus_points: DrumsHitLogic.GetScoreForNote (0x4CA1780) pays
    // every pad press the same; a cymbal adds nothing (section 4, "Notes").
    0,
    // dynamics_pay: the same method; accent and ghost add nothing.
    DynamicsPay::Plain,
    // same_colour_notes: in Pro Drums DrumTrack.Create (0x4C9F020) skips the
    // four-lane cymbal fold, and DrumsHitLogic.CanNoteBeHit matches a press
    // to any note that still holds its lane, so a pad and the same colour's
    // cymbal are two presses (section 2, "Four-lane folding"). In four-lane
    // drums the reader folds them before the chord is built.
    SameColourNotes::PadAndCymbalApart,
    // star_multipliers and star_count: ScoringConstants and
    // BaseHitLogic.SetStarThresholds, above.
    kStageTourStarMultipliers.data(),
    static_cast<int>(kStageTourStarMultipliers.size()),
    // star_icons: the user's choice (the field's Rests on line in
    // game_rules.h). Every star below the gold tier has its own icon.
    static_cast<int>(kStageTourStarMultipliers.size()) - 1,
    // min_speed_percent and max_speed_percent: SongPlayer.MIN_SONG_SPEED and
    // SongPlayer.MAX_SONG_SPEED (section 6, "Song speed").
    75,
    125,
    // fill_deadline: StarPowerProvider.get_CanActivate (0x4CB04C0), which
    // DrumsHitLogic.HitNote (0x4CA1CB0) asks at the press, tests only the
    // meter and whether Stage Power is on (section 3, "No fill deadline").
    FillDeadline::None,
    // fill_source: fills are read from the chart's list in
    // FourLaneDrumTrack.LoadFromDat (0x4C5AE10), and DrumTrack.Create is the
    // only writer of a note's activation mark (section 3, "Fills come only
    // from the chart").
    FillSource::ChartOnly,
    // fill_landing: DrumTrack.Create walks the notes inside each fill by
    // DrumTrack.IsInActivation (0x4CA0C20), end included, and the last one
    // with a non-kick lane carries the activation (section 3, "The
    // activation note").
    FillLanding::LastPaddedChordInside,
    // fixed_window_side_ms: DrumFactory..cctor (0x4C9EBA0) sets both drum
    // window edges from one double, 0.07 seconds (section 5).
    70.0,
    // window_speed_scale: Band.SetBandSpeed (0x4C541B0) multiplies both
    // edges by max(1, speed / 100%) (section 5, "Song speed").
    WindowSpeedScale::WidenAboveNormal,
    // drum_lane_pick: DrumTrack.Create (0x4C9F020) asks
    // CommonTrackOps.IsInPhrase<LanePhrase> for each note, and for a note
    // inside a roll sets the note's lane bits from snare (bit 1) up to green
    // cymbal (bit 7) into the roll's mask, skipping bits it already holds,
    // until the roll's count runs out. DrumTrack.InitLanePhrases (0x4CA0890)
    // gives a single-lane roll a count of 1 and a double-lane roll 2
    // (section 5, "Drum rolls").
    DrumLanePick::LowestLanesInside,
    // game_name: the game's own name.
    "Stage Tour",
    // power_name and power_short: the game's name for star power (section 1,
    // "Star power (Stage Power)"), in full in both places.
    "Stage Power",
    "Stage Power",
    // difficulty_list: Beginner to Expert+ (section 2, "The chart").
    DifficultyList::Six,
    // default_difficulty: the user's choice of Expert+, not a game fact (the
    // field's Rests on line in game_rules.h).
    DefaultDifficulty::ExpertPlus,
    // sp_cap_row: StarPowerProvider.AddTicks (0x4CAC5E0) cuts the meter back
    // to the game's own cap (section 1, "The cap throws the excess away").
    false,
    // chart_modifier_rows: NoteModifierSets.GetModifiers offers drums only No
    // Kicks (section 6, "No Kicks"), and 2x kicks are Expert+'s own chart
    // (section 2, "Kicks").
    false,
    // song_source: every song lives in one package, songs.pac (section 2,
    // "Where everything is").
    LibraryKind::GameInstall,
    // song_word and songs_word: the library's heading counts songs.
    "song",
    "songs",
    // average_multiplier_counts_solo: PlayerResultStats..ctor (0x4C6EC50)
    // divides the whole score, solo payout included, by the base score
    // (section 4, "Where it shows").
    true,
    // song_length: GameplayManager.Awake (0x4BB4A60) ends the run at the
    // stated audio length plus END_DELAY (section 2, "What ends the song").
    SongLengthRule::StatedAudioPlusEndDelay,
};

}  // namespace hydra
