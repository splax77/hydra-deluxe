// Domain model: charts, chords, squeezes, activations and paths.
//
// The note/chord/path/record types the parser fills and the search produces.
// The *string* forms here (Path::pathstring/pathstring_verbose,
// Activation::notationstr) are user-visible and pinned by the tests:
// comma-grouped scores, timings in ms to one decimal (format_ms), the
// exact +/- squeeze symbols and [KRYBG] slot layout.
//
// hydra.db keeps one record per chart and profile, with its top paths
// (docs/adr/0031). The HydraRecord here is the full analysis: it lives in
// memory only, and a song is analyzed again to get it.

#ifndef HYDRA_CORE_MODEL_H
#define HYDRA_CORE_MODEL_H

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/backend_value.h"
#include "core/error_kind.h"
#include "core/fill_rule.h"  // FillDeadlineRule
#include "core/game_rules.h"
#include "core/rules.h"
#include "core/timing.h"

namespace hydra {

// Clone Hero's Star Power meter holds this many bars and no more. It is the
// default SP cap; records analyzed at a different cap answer what-if questions
// whose scores are not achievable in game.
inline constexpr int kCloneHeroSpCap = 4;

// Whether an SP cap is Clone Hero's rule rather than a what-if. The batch
// confirm's words and the leaderboard gate both ask here.
constexpr bool is_clone_hero_cap(int sp_cap) { return sp_cap == kCloneHeroSpCap; }

// A chart file that does not work. Chord and
// the parsers raise it; the parsers swallow it per-op.
// Its kind is ChartUnreadable unless the thrower names another (a refused
// timing line, or NoNotesError's sentence).
class ChartFileError : public KindedError {
public:
    explicit ChartFileError(const std::string& what)
        : KindedError(ErrorKind::ChartUnreadable, what) {}
    ChartFileError(ErrorKind kind, const std::string& what) : KindedError(kind, what) {}
};

// ---- enums --------------------------------------------------------------

// One byte each, so a ChordNote is four bytes and a Chord, which holds up to
// eight of them (Chord::kMostNotes), stays small: Chord and NoteList sit in
// the search's hot path.
//
// NoPad is a note on no pad at all: Clone Hero 1.0's Note Shuffle can leave a
// note with lane 0 (NL-95 on docs/clone-hero/02-note-list.md), and the game
// keeps it as a note that is never hit (NL-96). It has no lane in a chord, so
// it is not one of Chord::kLanes; has_pad is the one answer to whether a note
// has one. Only Chord::place_shuffled_note puts such a note in a chord.
enum class NoteColor : uint8_t { Kick = 1, Red = 2, Yellow = 3, Blue = 4, Green = 5, NoPad = 6 };
enum class NoteDynamicType : uint8_t { Normal = 1, Ghost = 2, Accent = 3 };
enum class NoteCymbalType : uint8_t { Normal = 1, Cymbal = 2 };

constexpr bool allows_cymbals(NoteColor c) {
    return c == NoteColor::Yellow || c == NoteColor::Blue || c == NoteColor::Green;
}
struct ChordNote;
// A lane's one flag, the upper-case letter of Chord::code: 2x on the kick, a
// cymbal on a cymbal pad (allows_cymbals). lane_allows_flag says whether the
// lane has one, set_lane_flag is the one writer of it, and lane_flag reads
// it back.
bool lane_allows_flag(NoteColor c);
void set_lane_flag(ChordNote& note);
bool lane_flag(const ChordNote& note);
// Clone Hero 1.1's drum lane bit for a note: its colour, and for a pad that
// has both, its cymbal flag. The game's lane bit is the note's pad, so this is
// also the one answer to whether two notes share a pad (TM-50 on
// docs/clone-hero/03-timing.md). The one home of the game's lane bit values
// and of their order (every cymbal bit above every tom bit): the note shuffle
// (parse/note_shuffle.cpp), a drum lane's lowest and highest pads (lane_pads
// in parse/song.cpp), Chord::activation_note and same_pad (core/pad_order.h)
// all read it. Throws std::logic_error for a note with no lane, a note on no
// pad (has_pad) among them: the game gives that note no bit at all.
uint32_t lane_bit(const ChordNote& note);
// Whether a note sits on one of a chord's lanes (the kick's included), or is
// a note on no pad (NoteColor::NoPad). The one answer to that question: ask
// it before lane_bit or Chord::at for a note that may have come out of 1.0's
// shuffle.
bool has_pad(const ChordNote& note);
std::string color_str(NoteColor c);         // "Kick"/"Red"/...
std::string dynamic_str(NoteDynamicType t); // "none"/"ghost"/"accent"
// The display word for a dynamic: dynamic_str capitalised, and "" for
// Normal, which has no word on screen.
std::string dynamic_label(NoteDynamicType t);
std::string color_notationstr(NoteColor c); // "K"/"R"/"Y"/"B"/"G"

struct ChordNote;
// What a drum note is called on screen, in the Dynamics tab's words: "Kick",
// "2x kick", "Red snare", "Yellow tom", "Yellow cymbal". With Pro Drums off
// a pad has no tom or snare, so the type word goes ("Red", "Yellow"); a
// cymbal still says "cymbal". A note on no pad (has_pad) is "No pad".
// Ghost and accent are not part of the name.
std::string note_label(const ChordNote& note, bool pro);

// ---- squeeze thresholds -------------------------------------------------
// One home for the ms thresholds that define squeeze semantics. The value is
// the interface, so a change here is a deliberate rule change, not a stray
// edit.

// A squeeze (or early fill) tighter than this many ms counts as
// difficult: it turns on warning colors, and it is the "Normal" floor of the
// report's timing tiers.
constexpr double kDifficultMs = 2.0;

// Is a timing past the difficult floor? A timing exactly on the floor is
// inside it, so 2.0 ms is not difficult and reads Normal (D48 Q3). Every
// is_difficult asks this.
inline bool past_difficult_floor(double ms) { return ms > kDifficultMs; }

// The backend leeway edge is a user rule: core::Rules::backend_leeway_ms
// (hydra_rules.ini), read by the engine and BackendSqueeze::summarystr.

// The timing step, in ms. It is the step the report's timing tiers are cut in
// (timing_tiers in core/squeeze_rating.cpp), the per-side unit of the squeeze
// budget (squeeze_budget_ms), and the cap of the Early fill window setting.
// The Rating words band on those tiers. It is one fixed number for the search
// and the display alike, and no setting changes it (D270 call 8). It is not
// the game's hit window: that is worked out per note in core/note_window.h.
constexpr double kTimingStepMs = 85.0;

// The early-fill window's default, in ms: the user's own number, "default
// 60ms, supports 0ms to 85ms" (docs/agents/rulings/code-and-engine.md,
// 2026-11-15). Every default of the setting (Settings, SearchSettings, the
// search graph, Activation, HydraRecord) is this one constant.
constexpr double kDefaultEarlyFillWindowMs = 60.0;

// The most the Early fill window setting allows, in whole ms: the timing step.
constexpr int kMaxEarlyFillWindowMs = static_cast<int>(kTimingStepMs);

// Clone Hero's song speed setting, a whole percent: its default and its two
// limits (TM-34 on docs/clone-hero/03-timing.md). The default is the speed a
// chart plays at as its file is written. Every default of the speed (Song,
// ChartReading, Settings, store::Lens, HydraRecord, a leaderboard score's
// base speed) is kNormalSpeedPercent, and the settings file's key table
// (app/config.cpp) holds the setting to the two limits.
inline constexpr int kNormalSpeedPercent = 100;
inline constexpr int kMinSpeedPercent = 10;
inline constexpr int kMaxSpeedPercent = 5000;

// The squeeze horizon in ms. The search graph only looks this far from the SP
// end for a reachable squeeze, and backends within it of the deactivation are
// stored and shown, so nothing the engine collects is trimmed. The Backend
// limit setting narrows the display from here. hydra_batch prints it.
constexpr double kSqueezeWindowMs = 500.0;

// How far a note sits from a Star Power end, in ms: negative before it,
// positive after. Every backend row's offset (BackendSqueeze::offset) is this number.
inline double offset_from_sp_end(double note_ms, double sp_end_ms) {
    return note_ms - sp_end_ms;
}

// Is a note close enough to a Star Power end to matter for a squeeze?
// Strictly inside kSqueezeWindowMs on either side; exactly 500 ms away is
// out. The one window check: the search graph, the engine's tail rows, the
// stored rows (Activation::display_backends) and hydra_replay all ask it.
inline bool within_squeeze_window(double offset_from_sp_end_ms) {
    return std::fabs(offset_from_sp_end_ms) < kSqueezeWindowMs;
}

// The early-fill (E) window is one window, the user's early-fill setting
// (window_ms below), on both sides of a fill's deadline, measured on
// e_offset. The search graph carries it (ScoreGraph::early_fill_window_ms)
// and the engine writes it on each activation (Activation::e_window_ms).
//
// After the deadline it is the reach: the latest Star Power may come ready
// and still summon the fill with an early hit. fill_refuses reads it, so it
// decides which activations the search can find.
//
// Before the deadline it is how little time to spare still marks the
// activation E-critical. is_e0 reads it. The early-fill rule below states
// both sides, so one number sets both.

// ---- note value ----------------------------------------------------------
// What one note is worth before any multiplier. ChordNote::basescore and
// category_scores both read these, so the price has one home.
// The cymbal's +15, the solo bonus (its one home is solo_bonus in
// core/scoring.cpp), and the multiplier steps (kX2StartCombo, kX3StartCombo
// and kX4StartCombo in timing.h) are Clone Hero's values, recorded as they
// are by D51 call 13 (audit finding 335).
inline constexpr int kNoteBasePoints = 50;
inline constexpr int kCymbalBonusPoints = 15;

// A path's total score: the one sum of the six stored score categories, in
// the order Path stores them. Path::totalscore calls it; a free function so
// a caller with no Path can too.
inline int64_t score_total(int64_t notes, int64_t combo, int64_t sp, int64_t solo,
                           int64_t accents, int64_t ghosts) {
    return notes + combo + sp + solo + accents + ghosts;
}

// A chart's base score from its stored score categories: the one sum behind
// Path::chart_base_score. A free function so a caller with no Path can too
// (ReplayScore::chart_base_score in core/replay.h).
inline int64_t base_score_total(int64_t notes, int64_t ghosts, int64_t accents) {
    return notes + ghosts + accents;
}

// ---- ChordNote ----------------------------------------------------------

struct ChordNote {
    NoteColor colortype;
    NoteDynamicType dynamictype = NoteDynamicType::Normal;
    NoteCymbalType cymbaltype = NoteCymbalType::Normal;
    bool is2x = false;

    bool operator==(const ChordNote& o) const;
    bool operator!=(const ChordNote& o) const { return !(*this == o); }
    // The note's name (note_label, in the words of the Pro Drums setting
    // `pro`), then a ghost or accent in parentheses.
    std::string str(bool pro = true) const;
    // What the note is worth at 1x under `game`'s rules: plain_basescore,
    // and for a ghost or accent what GameRules::dynamics_pay says. A chord
    // prices its notes by its own game (Chord::game_rules); a note priced
    // with no game named is priced by Clone Hero's, as a Song or Chord with
    // no game named is Clone Hero's.
    int basescore(const GameRules& game = kCloneHeroRules) const;
    // What the note is worth at 1x with no ghost or accent mark on it: a
    // plain note plus GameRules::cymbal_bonus_points for a cymbal. The price
    // basescore marks up, and the one category_scores prices an unmarked
    // copy of the note at.
    int plain_basescore(const GameRules& game = kCloneHeroRules) const;
    bool is_dynamic() const { return dynamictype != NoteDynamicType::Normal; }
    bool is_accent() const { return dynamictype == NoteDynamicType::Accent; }
    bool is_ghost() const { return dynamictype == NoteDynamicType::Ghost; }
    bool is_cymbal() const { return cymbaltype == NoteCymbalType::Cymbal; }
};

static_assert(sizeof(ChordNote) == 4, "a ChordNote is four one-byte fields");

// ---- Chord --------------------------------------------------------------

// How many colours with a value below `value` can carry a cymbal
// (allows_cymbals), counting up from the kick. Chord sizes and indexes its
// second-note slots by it.
constexpr size_t cymbal_lanes_below(int value) {
    size_t n = 0;
    for (int v = static_cast<int>(NoteColor::Kick); v < value; ++v)
        if (allows_cymbals(static_cast<NoteColor>(v))) ++n;
    return n;
}

class Chord {
public:
    // A chord read under Clone Hero's rules.
    Chord() = default;
    // A chord read under `game`'s rules, one of the two tables in
    // core/game_rules.h. The reader names the game its Song carries.
    explicit Chord(const GameRules& game) : game_rules_(&game) {}

    // The game this chord was read under. Every price of its notes
    // (ChordNote::basescore, through note_list's order, category_scores and
    // MultSqueeze) reads this table.
    const GameRules& game_rules() const { return *game_rules_; }

    // The chord spelled one character per lane, in KRYBG order: "." for an
    // empty lane, otherwise n/g/a for a normal/ghost/accent note, upper case
    // for a cymbal or a 2x kick. Red + yellow cymbal + green cymbal is
    // ".nN.N". Every chord a chart can express has one; nothing is looked up.
    // A chord holding a pad and its cymbal as two notes (add_note) adds a
    // "+" and its second notes spelled the same way, so a yellow pad with a
    // yellow cymbal is "..n..+..N..". A chord with odd notes
    // (place_shuffled_note) then adds, for its further notes on a held pad,
    // "=" groups five slots wide, the k-th holding each lane's k-th such note
    // in the order placed, and for its notes on no pad one "-" group of one
    // n/g/a per note in the order placed: two yellow cymbals are
    // "..N..=..N..", and a note on no pad beside a blue cymbal is
    // "...N.-n". A chord with no odd note spells as above.
    std::string code() const;

    bool operator==(const Chord& o) const;
    bool operator!=(const Chord& o) const { return !(*this == o); }

    // How many lanes a chord has: one per NoteColor that has a lane (every
    // colour but NoPad). Every array and loop over a chord's lanes is sized
    // by it.
    static constexpr size_t kLanes = 5;
    // How many lanes can carry a cymbal (allows_cymbals). Under a game whose
    // GameRules::same_colour_notes keeps a pad and its cymbal apart, each of
    // these lanes can hold a second note, its cymbal beside its pad.
    static constexpr size_t kCymbalLanes =
        cymbal_lanes_below(static_cast<int>(NoteColor::Kick) + static_cast<int>(kLanes));
    // The most notes a chord can hold: one per lane, and a second on each
    // lane that can carry a cymbal. A chord with odd notes
    // (place_shuffled_note) holds no more than this either: the writers
    // refuse a note past it.
    static constexpr size_t kMostNotes = kLanes + kCymbalLanes;
    // The most odd notes a chord can hold: the hand notes a chord read under
    // Clone Hero's rules can have, one per lane that is not the kick. Every
    // odd note is one of those notes moved by 1.0's shuffle, which never
    // moves the kick (NL-86).
    static constexpr size_t kMostOddNotes = kLanes - 1;

    // notemap access (KRYBG order), mirroring __getitem__/__setitem__. When
    // the lane holds a pad and its cymbal as two notes (add_note), this is
    // the pad. When it holds further notes (place_shuffled_note), this is
    // still the lane's first note. Throws std::logic_error for NoPad, which
    // has no lane.
    std::optional<ChordNote>& at(NoteColor c);
    const std::optional<ChordNote>& at(NoteColor c) const;

    // A chord's notes held in place, so listing them never allocates.
    // note_list fills it.
    class NoteList {
    public:
        size_t size() const { return count_; }
        const ChordNote& operator[](size_t i) const { return notes_[i]; }
        const ChordNote* begin() const { return notes_.data(); }
        const ChordNote* end() const { return notes_.data() + count_; }

    private:
        friend class Chord;
        std::array<ChordNote, kMostNotes> notes_{};
        size_t count_ = 0;
    };

    // Non-empty notes, in lane order (KRYBG), a lane's cymbal straight after
    // its pad when the lane holds both. A chord with odd notes
    // (place_shuffled_note) lists its notes on no pad first, in the order
    // they were placed, and each lane's further notes after that lane's own,
    // in the order they were placed. basesorted uses a *stable* sort on
    // basescore, which the scoring tie-break depends on, and never moves a
    // note ahead of an earlier note on its own pad: two notes on one pad keep
    // the order they were placed in, the order Clone Hero 1.0 pays them in
    // (owner map O34 of docs/plans/2026-12-19-ch10-note-shuffle.md). The one
    // owner of a chord's note order.
    NoteList note_list(bool basesorted = false) const;
    // note_list copied into a vector.
    std::vector<ChordNote> notes(bool basesorted = false) const;

    // How many notes note_list holds.
    int count() const;
    int hands_count() const;

    // "[Kick - Red snare - Green cymbal]": each note's str(pro), where `pro`
    // is the Pro Drums setting the chart was read with, in note_list's order,
    // so every note of a chord with odd notes is named.
    std::string rowstr(bool pro = true) const;
    // The short form: five slots in KRYBG order, each the colour's letter
    // (color_notationstr) when its lane holds a note and a space when not,
    // so red with a yellow cymbal is "[ RY  ]". A chord with odd notes
    // (place_shuffled_note) writes a colour's letter once per note of that
    // colour in its slot, and a "-" for each note on no pad in front of the
    // slots: two yellow cymbals are "[  YY  ]", and a note on no pad beside
    // a blue cymbal is "[-   B ]". A pad and its cymbal held as two notes
    // write the letter twice too, except under a game whose
    // GameRules::same_colour_notes keeps them apart, where the pair is the
    // chart's own and keeps one letter.
    std::string notationstr() const;

    // Throws std::logic_error on a chord whose red or yellow holds more than
    // one note (a pad and its cymbal, or an odd note): Clone Hero's flip has
    // no reading for that chord.
    void apply_disco_flip();
    // The flam step on a chord the chart marks with a flam. `rule` is the
    // game version the chart is read under: the pads each version gives are
    // NL-37 and NL-97 on docs/clone-hero/02-note-list.md.
    void apply_flam_conversion(FillDeadlineRule rule);

    // Adds a fresh normal note of this color, a cymbal when `cymbal` says so
    // (set_lane_flag; std::logic_error on a lane that cannot carry one).
    // Returns a reference so the caller can set its dynamics/cymbal/2x, as
    // MidiParser.op_note does. A second note of a colour already present is
    // the owner of GameRules::same_colour_notes: Refused raises
    // ChartFileError, and PadAndCymbalApart takes it as a second note only
    // when one of the two is the lane's pad and the other its cymbal, and
    // raises ChartFileError otherwise.
    ChordNote& add_note(NoteColor color, NoteCymbalType cymbal = NoteCymbalType::Normal);
    // Puts `note` in its colour's lane, replacing what is there. Throws
    // std::logic_error when the lane holds more than one note.
    void insert_note(const ChordNote& note);
    // The one way a note that Clone Hero 1.0's Note Shuffle moved enters a
    // chord, odd notes included (NL-95, NL-96): each note stays a note. A
    // note goes in its lane when the lane is free; beside its lane's note in
    // the second-note slot when one is the colour's pad and the other its
    // cymbal (the pad stays in the lane, as add_note keeps it); and otherwise,
    // a further note on a pad the chord already holds or a note on no pad,
    // in the chord's odd notes, in the order placed. It reads no
    // GameRules::same_colour_notes, so a chart file's duplicate note is still
    // add_note's to refuse. Throws std::logic_error for a second kick (the
    // shuffle never moves the kick), for a note on no pad that carries a lane
    // flag, and for a note past kMostNotes or kMostOddNotes.
    void place_shuffled_note(const ChordNote& note);
    // Adds a kick, a 2x kick when `is2x`, with the dynamic `dyn`. A 2x kick
    // and a normal kick on one tick become one 2x kick, as Clone Hero merges
    // them (D105), and their ghost or accent marks combine by
    // add_dynamic_mark in model.cpp. A second kick of the same kind is a
    // duplicate, as in add_note. Returns the kick.
    ChordNote& add_kick(bool is2x, NoteDynamicType dyn);
    void add_2x();
    // Clone Hero's 2x Bass setting: off removes every 2x kick (D105,
    // 0x20EFF60). Both parsers call it once a tick's notes are read, after
    // add_kick's merge. Returns whether the chord lost its kick.
    bool apply_2x_bass(bool bass2x);
    // Each raises ChartFileError when the colour has no note (a stray marker).
    // A ghost or accent mark on a note that already has one combines by
    // add_dynamic_mark in model.cpp. Each throws std::logic_error when the
    // colour holds more than one note, since a marker names a colour and not
    // which of its notes it marks.
    void apply_cymbal(NoteColor color);
    void apply_ghost(NoteColor color);
    void apply_accent(NoteColor color);

    // The note Clone Hero flags to activate Star Power on this chord; the
    // rank and its sources are in model.cpp. Of two notes on that pad, the
    // first placed. Throws if the chord has no note on a pad and no kick:
    // an empty chord, or one whose only notes are on no pad.
    const ChordNote& activation_note() const;

private:
    // The second-note slot of a lane that can carry a cymbal: the lane's
    // cymbal, held beside the pad in notemap_ (add_note).
    std::optional<ChordNote>& second_note(NoteColor c);
    const std::optional<ChordNote>& second_note(NoteColor c) const;
    // Throws std::logic_error when the colour holds more than one note: a
    // pad and its cymbal, or an odd note of that colour. Every writer that
    // names a colour and not a note asks it.
    void refuse_if_two_notes(NoteColor c, const char* what) const;
    // Appends `note` to odd_notes_; throws std::logic_error when it is full.
    void add_odd_note(const ChordNote& note);

    // Index = color value - 1 (Kick..Green), preserving KRYBG iteration order.
    std::array<std::optional<ChordNote>, kLanes> notemap_{};
    // One slot per lane that can carry a cymbal, in KRYBG order
    // (second_note). Empty under Clone Hero's rules.
    std::array<std::optional<ChordNote>, kCymbalLanes> second_notes_{};
    // How many second_notes_ slots are full. A chord with none, every Clone
    // Hero chord, reads only notemap_.
    uint8_t second_count_ = 0;
    // The chord's odd notes, the first odd_count_ of them, in the order
    // place_shuffled_note placed them: notes on no pad, and further notes on
    // a pad the lane or second-note slots already hold. Empty on every chord
    // a chart file gives, so a chord with none reads only the slots above.
    std::array<ChordNote, kMostOddNotes> odd_notes_{};
    uint8_t odd_count_ = 0;
    // Never null: one of the two tables, never a copy.
    const GameRules* game_rules_ = &kCloneHeroRules;
};

// ---- squeezes -----------------------------------------------------------

enum class SqueezeKind { SqIn, SqOut };

// How hard a squeeze is, in ms: a SqIn's offset, or a SqOut's offset negated.
// "-x + 0.0" turns -0.0 into +0.0 so a dead-on SqOut prints "0.0".
// SPSqueeze::difficulty calls this; the engine's limit check asks that.
inline double squeeze_difficulty(bool is_sqin, double offset_ms) {
    return is_sqin ? offset_ms : (-offset_ms + 0.0);
}

// The timing, in ms, the player needs for one Backend timings row: the one
// figure its Rating word is banded on (D269). Every row is measured from the
// one SP end (D269 call 4). The squeezed-out row needs how far it sits from
// that end, on whichever side core::paid_by_sp_walk puts it. Inside SP that is
// its SqOut's squeeze_difficulty, the late hit that pushes it out; at 0 that
// is still a timing to hit (timing_needs_hitting, D302). Past the end it is
// what a plain row there needs: nothing within the leeway, else its offset,
// the early hit that would pull it back in. A plain row the engine counts
// (core::counted_without_squeeze) needs nothing, and only there does 0 mean
// nothing; one it does not count needs its offset, the early hit that would
// win it. The leeway only decides which of those two a plain row is. The
// badges and the search read SPSqueeze::needs_no_timing, not this.
// `forced_sp_points` is the row's BackendSqueeze::forced_sp_points, which
// counted_without_squeeze reads beside the offset.
inline double backend_row_timing(double offset_ms, bool squeezed_out, double leeway_ms,
                                 int forced_sp_points = 0) {
    const bool counted = core::counted_without_squeeze(offset_ms, leeway_ms, forced_sp_points);
    if (squeezed_out)
        return core::paid_by_sp_walk(offset_ms)
                   ? squeeze_difficulty(/*is_sqin=*/false, offset_ms)
                   : counted ? 0.0 : offset_ms;
    return counted ? 0.0 : offset_ms;
}

// Is one timing (a squeeze's or an early fill's difficulty, in ms) inside a
// ms limit? The one comparison every limit check makes: the user's Path limit
// in the search, and the all-0 pass's 0 ms limit (D85). SPSqueeze::within_limit
// and fill_within_limit ask it.
inline bool timing_within_limit(double ms, double limit_ms) { return ms <= limit_ms; }

// Does one timing reach a ms floor, the floor itself included? The library
// search's squeeze>=N filter asks it, and squeeze<N asks its negation;
// squeeze>N asks !timing_within_limit.
inline bool timing_reaches_floor(double ms, double floor_ms) { return ms >= floor_ms; }

// ---- where a fill starts -------------------------------------------------
// The tick a fill starts at. A fill rides on the chord that ends it, and that
// chord (SongTimestamp::activation_length) stores how long the fill is, so the
// start is the chord's tick minus that length. The search's fill deadline and
// hydra_replay's "fill_start" both ask here; how the length was set (an
// authored marker or a generated fill) does not matter to this.
inline int64_t fill_start_tick(int64_t chord_tick, int64_t activation_length) {
    return chord_tick - activation_length;
}

// ---- the early-fill rule -------------------------------------------------
// Clone Hero's early-fill rule and the E0, stated once around one window,
// window_ms, on both sides of the deadline. A fill spawns only when SP was
// ready by the fill's deadline, or late by no more than the window. The
// e_offset is how long before the deadline SP became ready (negative: after
// it). The search's branch_activate and its group key (ready_class) ask
// these; so do Activation's E tests. Every caller passes the window its
// search ran under, so both sides read the same number.
//
// Each rule below takes the game it is asked under. A game with no early fill
// (has_early_fill) gets "no early fill" and "no refusal" from every one of
// them, whatever offset it is handed. The search asks with the song's game,
// an Activation with its chord's (Chord::game_rules). A rule asked with no
// game named is asked under Clone Hero's, as a Chord with no game named is
// Clone Hero's.

// Does `game` have an early fill? A fill's early fill is how long SP was
// ready before the fill's deadline, so a game with no fill deadline
// (GameRules::fill_deadline) has none. This is the one place that asks.
inline bool has_early_fill(const GameRules& game) {
    return game.fill_deadline == FillDeadline::ByFillRule;
}

inline double fill_e_offset(double deadline_ms, double ready_ms) { return deadline_ms - ready_ms; }
// The fill refuses to spawn: SP became ready later than the window allows.
// The game-free form is Clone Hero's rule; a game with no early fill has no
// deadline for a fill to refuse by.
inline bool fill_refuses(double e_offset, double window_ms) { return e_offset < -window_ms; }
inline bool fill_refuses(const GameRules& game, const std::optional<double>& e_offset,
                         double window_ms) {
    return has_early_fill(game) && fill_refuses(e_offset.value(), window_ms);
}

// E0: SP came ready less than the window before the deadline, and nothing
// was skipped. is_e0(game, e_offset, 0, window_ms) alone is "E-critical".
// The game-free form is Clone Hero's rule; a game with no early fill has no E0.
inline bool is_e0(double e_offset, int skips, double window_ms) {
    return e_offset < window_ms && skips == 0;
}
inline bool is_e0(const GameRules& game, const std::optional<double>& e_offset, int skips,
                  double window_ms) {
    return has_early_fill(game) && is_e0(e_offset.value(), skips, window_ms);
}

// How hard an E0 activation's early fill is, in ms.
inline double early_fill_difficulty(double e_offset) { return -e_offset + 0.0; }

// Does a timing (a squeeze's or an early fill's difficulty, in ms) need
// hitting? A figure of 0.0 ms is still a timing to hit, not "no timing"
// (D302). early_fill_needs_timing and SPSqueeze::needs_no_timing ask it.
inline bool timing_needs_hitting(double difficulty_ms) { return difficulty_ms >= 0.0; }

// The timing a screen shows for a saved figure (engine_hardest_ms, kept as
// the library saved it): the figure when it needs hitting
// (timing_needs_hitting), else none. This is the one place a stored figure
// becomes a shown timing; Path::difficulty() is the same rule on a live
// path. The library saves the engine's own figure and applies this when it
// shows it, so a change to this rule is a display change, not a re-analysis
// (see the analysis version in store/stored_versions.h).
inline std::optional<double> shown_timing(std::optional<double> saved) {
    if (saved && timing_needs_hitting(*saved)) return saved;
    return std::nullopt;
}

// Does an early fill need timing (timing_needs_hitting)? A fill with time to
// spare spawns however the player hits the activation. Activation::hardest
// and the engine's limit check ask it.
inline bool early_fill_needs_timing(double e_offset) {
    return timing_needs_hitting(early_fill_difficulty(e_offset));
}

// Is an activation's early fill inside a ms limit? An optional fill is never
// a limit's business, as in Activation::difficulty. The engine's limit checks
// and Activation::within_ms_limit ask it.
inline bool fill_within_limit(const GameRules& game, const std::optional<double>& e_offset,
                              int skips, double limit_ms, double window_ms) {
    return !is_e0(game, e_offset, skips, window_ms) ||
           timing_within_limit(early_fill_difficulty(e_offset.value()), limit_ms);
}
inline bool fill_within_limit(double e_offset, int skips, double limit_ms, double window_ms) {
    return fill_within_limit(kCloneHeroRules, e_offset, skips, limit_ms, window_ms);
}

// Does an activation fit the all-0 rule (D102)? It passed over no fill, or
// exactly one that was its early fill (is_e0 holds for it: an E1). A player
// whose SP comes ready a little later never sees that early fill and
// activates on the next fill, so they skipped nothing. `e_offset` is the
// activation's own (Activation::e_offset): with one fill passed over, it
// was measured at that fill. Path::is_allzero and the all-0 pass's engine
// rule both ask it.
inline bool allzero_activation(const GameRules& game, const std::optional<double>& e_offset,
                               int skips, double window_ms) {
    return skips == 0 || (skips == 1 && is_e0(game, e_offset, 0, window_ms));
}
inline bool allzero_activation(double e_offset, int skips, double window_ms) {
    return allzero_activation(kCloneHeroRules, e_offset, skips, window_ms);
}

// How frontend (activation-hit) timing error transfers to the SP end. SP
// length is measure-based, so hitting the frontend d ms off moves the SP end
// by r*d ms, where r = ms-per-measure at the SP end / ms-per-measure at the
// frontend. The two directions differ when the activation or SP end sits
// exactly on a meter/tempo change: an early (-) hit moves into the section
// before the tick, a late (+) hit into the section at/after it.
struct TransferScale {
    double early = 1.0;  // r- : early (-) hits — notes inside Star Power
                         //      (core::paid_by_sp_walk)
    double late = 1.0;   // r+ : late (+) hits — notes past the SP end,
                         //      backend squeezes
    // Plain == on both doubles, no tolerance: a stored scale equals only the
    // same values (not bit-exact: -0.0 equals 0.0 and NaN equals nothing;
    // real scales are positive and finite, so that never arises).
    bool operator==(const TransferScale& o) const { return early == o.early && late == o.late; }
    bool operator!=(const TransferScale& o) const { return !(*this == o); }
};

struct Activation;

// A SqIn (+) or SqOut (-): which way the note is squeezed across the SP end,
// and by how many ms.
struct SPSqueeze {
    SqueezeKind kind;
    double offset_ms = 0.0;

    // The private transfer scale below stops brace initialisation, so these
    // two keep every SPSqueeze{kind, offset_ms} and plain SPSqueeze working.
    SPSqueeze() = default;
    SPSqueeze(SqueezeKind k, double off) : kind(k), offset_ms(off) {}

    double offset() const { return offset_ms; }
    double timing() const { return -offset_ms + 0.0; }
    double difficulty() const { return squeeze_difficulty(kind == SqueezeKind::SqIn, offset_ms); }
    const char* symbol() const {
        return kind == SqueezeKind::SqIn ? "+" : "-";
    }
    bool is_difficult() const { return past_difficult_floor(difficulty()); }
    // Is this squeeze inside a ms limit (timing_within_limit)? A squeeze that
    // needs no timing is asked too, by its own figure. The engine's limit
    // checks and Activation::within_ms_limit ask it.
    bool within_limit(double limit_ms) const { return timing_within_limit(difficulty(), limit_ms); }
    // Whether the squeeze is already done with no frontend timing: its
    // figure does not need hitting (timing_needs_hitting, D302). The badges,
    // hardest() and the Paths tab's sentences read it. Which side of the SP
    // end the note sits on is core::paid_by_sp_walk's question, not this
    // one.
    bool needs_no_timing() const { return !timing_needs_hitting(difficulty()); }
    const char* type_name() const {
        return kind == SqueezeKind::SqIn ? "SqIn" : "SqOut";
    }

    // Store this squeeze's transfer scale, or clear it with std::nullopt. The
    // search's copy-out stamps it; read it through stored_scale
    // (core/squeeze_rating.h).
    void set_transfer(std::optional<TransferScale> scale) { transfer = scale; }

private:
    // The one reader: it answers "which stored scale belongs to squeeze k".
    friend const std::optional<TransferScale>& stored_scale(const Activation& act, size_t k);
    // The one other place that reads it: tests/doors/sp_squeeze_door.h.
    friend struct SPSqueezeTestDoor;

    // A SqIn's frontend transfer scale: at squeeze_end_tick, measured from
    // squeeze_anchor_tick. Stamped by the search at copy-out through
    // frontend_transfer_scales and stored, so the details view never needs a
    // SongTiming. Unset means the search could not compute it, a bug guard
    // like transfer_post's (D4). A SqOut's is always unset: that is not an
    // unknown, because no reader asks a SqOut for one. Its row is rated at
    // transfer_post.
    std::optional<TransferScale> transfer;
};

// The kind whose type_name is `name`; empty for any other word.
std::optional<SqueezeKind> squeeze_kind_from_name(std::string_view name);

// A backend row's offset from the SP end it is measured against
// (offset_from_sp_end), or none. It answers only whether it holds one and,
// through the throwing read, what it is: nothing hands the stored optional out.
class SqueezeOffset {
public:
    bool has() const { return ms_.has_value(); }
    void set(double ms) { ms_ = ms; }
    void clear() { ms_.reset(); }
    // The offset. Throws std::logic_error naming `tick` (the row's own) when
    // there is none (audit finding 346).
    double read(int64_t tick) const;

    bool operator==(const SqueezeOffset& o) const { return ms_ == o.ms_; }

private:
    std::optional<double> ms_;
};

struct BackendSqueeze {
    Timecode timecode;
    Chord chord;
    int sp_points = 0;
    int sqout_sp_points = 0;
    // The SP points this row's activation pays it because the same-pad order
    // forces its notes before a squeeze-in's press: its row of
    // forced_sp_points (core/scoring.h), or 0. Set where the engine builds
    // the activation's rows; the Points cell, the Rating word and the press
    // side all read it through core::counted_without_squeeze.
    int forced_sp_points = 0;

    // The one reader of the row's offset. The engine always stores one; a row
    // without it (hand-built or corrupt) throws std::logic_error naming its
    // tick instead of showing a confident 0 ms (audit finding 346).
    double offset() const { return offset_.read(timecode.ticks()); }
    // Whether the row holds an offset: offset() throws exactly when it does not.
    bool has_offset() const { return offset_.has(); }
    // The row's offset from the SP end it is measured against
    // (offset_from_sp_end).
    void set_offset(double ms) { offset_.set(ms); }
    // Drops the row's offset, so offset() throws on it.
    void clear_offset() { offset_.clear(); }

    bool operator==(const BackendSqueeze& o) const;
    // The Rating word: backend_row_timing banded on the report's timing
    // tiers (timing_tiers, tier_for), one rule for every row (D269), and the
    // "(uncounted)" tag where the engine does not count the row. Every row,
    // squeezed out or not, is banded on its distance from the one SP end.
    // squeezed_out: this row is the activation's squeezed-out chord
    // (Activation::is_sqout_backend).
    // effective_ms: the row's eff. figure (NoteRating::effective_ms), banded
    // in place of the raw one when backend_row_timing is above 0.
    // leeway_ms: the backend leeway edge (Rules::backend_leeway_ms).
    std::string summarystr(bool squeezed_out, std::optional<double> effective_ms,
                           double leeway_ms = core::default_rules().backend_leeway_ms) const;

private:
    SqueezeOffset offset_;
};

// Multiplier squeeze. Construction validates the chord+combo and throws
// std::invalid_argument when it is not a squeezable situation.
class MultSqueeze {
public:
    MultSqueeze(Chord chord, int combo);
    // Whether a chord hit at this combo is a multiplier squeeze: exactly the
    // cases the constructor accepts, answered without throwing. The graph
    // asks this of every chord, and "no" is the usual answer.
    static bool applies(const Chord& chord, int combo);

    int multiplier() const;     // the multiplier past the step, from the payout
    std::string direction() const;
    int gain() const;
    std::string notationstr() const;
    // "Hit X and Y last/first." guidance text: the notes that must be placed.
    // Each note is named by Chord::rowstr(pro), where `pro` is the Pro Drums
    // setting the chart was read with: "[Red snare]" on, "[Red]" off.
    std::string howto(bool pro = true) const;

    const Chord& chord() const { return chord_; }
    int combo() const { return combo_; }

    bool operator==(const MultSqueeze& o) const {
        return chord_ == o.chord_ && combo_ == o.combo_;
    }

private:
    void validate() const;
    Chord chord_;
    int combo_;
};

// ---- Activation ---------------------------------------------------------

// Why an activation's SP end moved (Activation::sp_end_steps).
//   Activation - the activation itself: the end its banked bars give.
//   Collected  - a phrase collected while active: two measures more.
//   Clamped    - a phrase collected with the meter full: the end pinned to
//                the cap's length past that phrase (ADR 0013).
//   SqIn       - the squeeze-in phrase, early or late.
enum class SpEndKind : uint8_t { Activation = 0, Collected = 1, Clamped = 2, SqIn = 3 };
// The last valid kind: the codec refuses any stored value past it.
constexpr SpEndKind kLastSpEndKind = SpEndKind::SqIn;

// Is this step a squeeze-in? The one statement of that rule: the engine's
// running window (Engine::squeezed_in) and SpEndStep::is_sqin ask it.
inline bool is_sqin_kind(SpEndKind kind) { return kind == SpEndKind::SqIn; }

// Is this step a clamp (the cap pinned the end on its phrase)? The one
// statement of that rule: SpEndStep::is_clamp asks it.
inline bool is_clamp_kind(SpEndKind kind) { return kind == SpEndKind::Clamped; }

// Is this step the activation's own (the end its banked bars give)? The one
// statement of that rule: SpEndStep::is_activation and the engine's running
// window (Engine::is_sqin_step) ask it.
inline bool is_activation_kind(SpEndKind kind) { return kind == SpEndKind::Activation; }

// Did this step squeeze in the phrase on `tick`?
inline bool is_sqin_step_on(int64_t step_tick, SpEndKind kind, int64_t tick) {
    return step_tick == tick && is_sqin_kind(kind);
}

// Why an SP end step moved. It answers only through its predicates: nothing
// hands the stored kind out, so no reader compares it to a kind itself. The
// test doors (tests/doors/sp_end_step_door.h) are the one reader of the kind.
class SpEndStepKind {
public:
    explicit SpEndStepKind(SpEndKind kind) : kind_(kind) {}

    bool is_activation() const { return is_activation_kind(kind_); }
    bool is_collected() const { return kind_ == SpEndKind::Collected; }
    bool is_clamp() const { return is_clamp_kind(kind_); }
    bool is_sqin() const { return is_sqin_kind(kind_); }
    void relabel_sqin() { kind_ = SpEndKind::SqIn; }

    bool operator==(const SpEndStepKind& o) const { return kind_ == o.kind_; }

private:
    friend struct SpEndStepKindTestDoor;
    SpEndKind kind_;
};

// One place an activation's SP end moved: `tick` is the note that moved it,
// `end_tick` the SP end in force after it. Why it moved is asked through the
// predicates below.
struct SpEndStep {
    SpEndStep() = default;
    SpEndStep(int64_t step_tick, int64_t step_end_tick, SpEndKind step_kind = SpEndKind::Activation)
        : tick(step_tick), end_tick(step_end_tick), kind_(step_kind) {}

    int64_t tick = 0;
    int64_t end_tick = 0;

    bool is_activation() const { return kind_.is_activation(); }
    bool is_collected() const { return kind_.is_collected(); }
    bool is_clamp() const { return kind_.is_clamp(); }
    bool is_sqin() const { return kind_.is_sqin(); }
    // Relabels the step SqIn: the engine's folded-variant copy-out
    // (Engine::close_folded_act) gives a variant's step its leader's label.
    void relabel_sqin() { kind_.relabel_sqin(); }

    bool operator==(const SpEndStep& o) const {
        return tick == o.tick && end_tick == o.end_tick && kind_ == o.kind_;
    }
    bool operator!=(const SpEndStep& o) const { return !(*this == o); }

private:
    friend struct SpEndStepTestDoor;
    SpEndStepKind kind_{SpEndKind::Activation};
};

// The n-th SqIn step (counting from 0) in a run of SP-end steps: the n-th
// SqIn squeeze owns it, because both lists are kept in time order. `last`
// when the run holds fewer. Activation::squeeze_end_step and the engine's
// folded-variant copy-out (Engine::close_folded_act) both pair them here.
template <class It>
It nth_sqin_step(It first, It last, size_t n) {
    for (; first != last; ++first)
        if (first->is_sqin() && n-- == 0) return first;
    return last;
}

// Which SqIn a squeeze is, counting from 0 in list order: how many SqIn
// squeezes come before position `at`. That rank picks its step
// (nth_sqin_step) and its transfer scale. `is_sqin` says which entries are
// SqIns, so the engine's own squeeze records can be counted too.
// Activation::squeeze_end_step, the engine's folded-variant copy-out and its
// transfer-scale stamp all count here.
template <class It, class IsSqIn>
size_t sqin_rank(It first, It at, IsSqIn is_sqin) {
    size_t n = 0;
    for (; first != at; ++first)
        if (is_sqin(*first)) ++n;
    return n;
}

// Is this squeeze a squeeze-in? For sqin_rank over an activation's sqinouts.
inline bool is_sqin_squeeze(const SPSqueeze& q) { return q.kind == SqueezeKind::SqIn; }

// A read-only walk over an activation's SP end steps, first to last
// (Activation::sp_end_walk). It steps forward only and has no back(), so no
// reader takes the last step's end for itself: Activation::deact_tick
// answers that. It holds pointers into the Activation, so it is valid only
// while that Activation is alive and unchanged.
class SpEndStepWalk {
public:
    class iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = SpEndStep;
        using difference_type = std::ptrdiff_t;
        using pointer = const SpEndStep*;
        using reference = const SpEndStep&;

        iterator() = default;
        explicit iterator(const SpEndStep* at) : at_(at) {}
        reference operator*() const { return *at_; }
        pointer operator->() const { return at_; }
        iterator& operator++() {
            ++at_;
            return *this;
        }
        iterator operator++(int) {
            iterator was = *this;
            ++at_;
            return was;
        }
        bool operator==(const iterator& o) const { return at_ == o.at_; }
        bool operator!=(const iterator& o) const { return at_ != o.at_; }

    private:
        const SpEndStep* at_ = nullptr;
    };

    SpEndStepWalk(const SpEndStep* first, const SpEndStep* last) : first_(first), last_(last) {}
    iterator begin() const { return iterator(first_); }
    iterator end() const { return iterator(last_); }

private:
    const SpEndStep* first_;
    const SpEndStep* last_;
};

// Which part of an activation is its hardest timing (Activation::hardest).
enum class TimingPart { SqueezeIn, SqueezeOut, EarlyFill };

// An activation's hardest part and how hard it is, in raw ms (no transfer
// scale, no rounding).
struct HardestTiming {
    TimingPart part = TimingPart::EarlyFill;
    double ms = 0.0;
    bool operator==(const HardestTiming& o) const { return part == o.part && ms == o.ms; }
    bool operator!=(const HardestTiming& o) const { return !(*this == o); }
};

// One timing an activation has, as Activation::badge_timings lists it.
struct ActivationTiming {
    TimingPart part = TimingPart::EarlyFill;
    double ms = 0.0;  // raw, as HardestTiming
    // Must the path hit it? A squeeze that needs timing
    // (SPSqueeze::needs_no_timing false) or a required (E0) fill. hardest()
    // weighs these; it weighs an optional fill only when nothing else is, and
    // never a squeeze that needs no timing or a fill with time to spare
    // (early_fill_needs_timing). Both ask timing_needs_hitting (D302).
    bool required = false;
    // Warn-coloured on its own: SPSqueeze::is_difficult for a squeeze; for a
    // fill, required and past_difficult_floor.
    bool difficult = false;
};

// Where the meter reached the activation level (kSpActivationBars), read off
// a stored list of bar arrivals in order (Activation::bank_rise_ticks, or
// Path::trailing_bank_ticks after the last window): that bar's arrival.
// Unset when fewer bars are stored, never a guess. The one home of "enough
// Star Power saved to activate" for a stored list.
std::optional<int64_t> sp_ready_tick(const std::vector<int64_t>& bank_ticks);

struct Activation {
    // The search sets these on every activation it makes, so they are
    // plain values (docs/adr/0017).
    Timecode timecode;
    Chord chord;
    int frontend_sp_points = 0;
    std::vector<BackendSqueeze> backends;
    std::vector<SPSqueeze> sqinouts;
    // How long before its early fill's deadline SP came ready (fill_e_offset),
    // as the search measured it. A game with no early fill (has_early_fill,
    // asked of chord's game) has no deadline to measure from, so the search
    // records no offset there: it stays empty, and every reader asks the game
    // before it reads this.
    std::optional<double> e_offset = 0.0;
    // The early-fill window, in ms, the search that made this activation ran
    // under (ScoreGraph::early_fill_window_ms). The E tests below read it, so
    // a drawn activation keeps its own search's answer.
    double e_window_ms = kDefaultEarlyFillWindowMs;

    // The deactivation node, the cap's clamp note and the collected phrases
    // are not fields: they are read from sp_end_steps, below.

    // The cap's clamp: when the meter was full and a phrase extended the
    // window, the end sat a fixed distance from that phrase's note, not from
    // the activation. That note is a Clamped step (clamp_tick()).

    // The squeezed-out chord's tick (the private sqout_tick, at the end of
    // this struct), read-only.
    std::optional<int64_t> squeezed_out_tick() const { return sqout_tick; }

    // Each phrase chord collected while active is a step of sp_end_steps,
    // a late-SqIn phrase and a cap-clamped phrase included. A squeezed-out
    // phrase has no step (collected_phrase_ticks()).

    // The SP end steps (the private sp_end_steps, at the end of this struct),
    // read by count, by index and by walk, and written whole.

    // How many SP end steps are stored.
    size_t sp_end_step_count() const { return sp_end_steps.size(); }
    // Step `i`, counting the activation's own as 0. Throws std::out_of_range
    // past the last.
    const SpEndStep& sp_end_step(size_t i) const { return sp_end_steps.at(i); }
    // Every step, first to last, read-only.
    SpEndStepWalk sp_end_walk() const {
        return SpEndStepWalk(sp_end_steps.data(), sp_end_steps.data() + sp_end_steps.size());
    }
    // Replace the whole history. The search's copy-out stamps it here.
    void set_sp_end_steps(std::vector<SpEndStep> steps) { sp_end_steps = std::move(steps); }

    // Where each bar this activation spends arrived, since the previous window
    // closed (or the chart began), in order. A phrase hit at the cap gains
    // nothing and is not here. A squeezed-out phrase's bar is the first
    // entry (search/engine.cpp, the SqOut branch). Stamped by the search.
    // sp_meter() is its size.
    std::vector<int64_t> bank_rise_ticks;

    // Bars of SP this activation spends: one per stored arrival.
    int sp_meter() const { return static_cast<int>(bank_rise_ticks.size()); }

    // The free sp_ready_tick over bank_rise_ticks. Unset on a hand-built
    // activation that stores too few bars.
    std::optional<int64_t> sp_ready_tick() const;

    // The fills the path was shown and passed over before this activation,
    // in chart order. The search charges a skip only on a fill it could have
    // taken (enough SP, deadline open) and stamps that fill's tick here.
    // Under the 1.0 fill rule these need not be the fills nearest the
    // activation. skips() is its size. The Preview lights exactly these.
    std::vector<int64_t> skipped_fill_ticks;
    // Beside skipped_fill_ticks, one per fill and in the same order: the
    // fill's e_offset (fill_e_offset) as the search worked it out when it
    // passed that fill over (search/engine.cpp, branch_activate). The first
    // is e_offset. Empty on a hand-built activation, and under a game with no
    // early fill (has_early_fill), where no fill has an offset.
    std::vector<double> skipped_fill_e_offsets;

    // Fills passed over before this activation: one per stored fill.
    int skips() const { return static_cast<int>(skipped_fill_ticks.size()); }

    // Read from sp_end_steps; see each body in model.cpp.
    //   deact_tick()             - the deactivation node D, the last stored
    //                              step's end: the node every backend row's
    //                              offset was measured against (the search's
    //                              copy-out in search/engine.cpp says so). Where
    //                              SP ends as played is window_end_tick().
    //   clamp_tick()             - the collecting note the SP cap last pinned
    //                              the end to (ADR 0013); unset if none.
    //   collected_phrase_ticks() - every phrase chord the gauge received while
    //                              active, in chart order, a late-SqIn phrase
    //                              and a clamped phrase included; never a
    //                              squeezed-out phrase.
    std::optional<int64_t> deact_tick() const;           // the last step's end
    // Where this window's Star Power is over as played: the squeezed-out
    // chord when core::after_sp_end says it is not after deact_tick(), since
    // set_sqout treats every chord past it as hit after SP ended; otherwise
    // deact_tick(). The search asks the same function of the same two ticks
    // (SqueezeChoice::late).
    std::optional<int64_t> window_end_tick() const;
    // Bars of SP left in the meter at `tick` while this window runs: the
    // measures from `tick` to the SP end in force there (the last step at or
    // before `tick`, or strictly before it when `just_before`, so a step's
    // own tick can be read from either side), two to a bar, never below
    // empty. The first step stands for every tick before it. It does not stop
    // at window_end_tick(): on an early squeeze-out SP ends with bars still in
    // the meter, and the caller drops them there (docs/clone-hero/
    // 05-star-power.md, SP-25). Unset with no stored step. The Preview's gauge
    // reads every level inside a window here.
    std::optional<double> meter_bars_at(int64_t tick, const SongTiming& timing,
                                        bool just_before = false) const;
    std::optional<int64_t> clamp_tick() const;           // the last Clamped step's tick
    std::vector<int64_t> collected_phrase_ticks() const; // every step after the first
    std::optional<int64_t> nominal_end() const;          // the first step's end
    std::optional<size_t> squeeze_end_step(size_t squeeze_index) const;
    std::optional<int64_t> squeeze_end_tick(size_t squeeze_index) const;
    int64_t end_anchor_tick(size_t step_index) const;
    // The note whose timing moves D: end_anchor_tick of the last step.
    std::optional<int64_t> deact_anchor_tick() const;
    // The note whose timing moves the end squeeze k was measured from.
    std::optional<int64_t> squeeze_anchor_tick(size_t squeeze_index) const;
    // The chord squeeze k names: a SqIn's is the SP-end step it set, a
    // SqOut's is sqout_tick. Unset when the record holds neither.
    std::optional<int64_t> squeeze_chord_tick(size_t squeeze_index) const;

    // The frontend transfer scale at the deact node D, measured from
    // deact_anchor_tick() (the activation, or the cap's collecting note).
    // Computed by the search at copy-out and stored, so the details view
    // never needs a SongTiming. Display-only: difficulty and everything the
    // search, filter and report derive stay raw gap ms. Each SqIn stores the
    // scale at its own end (SPSqueeze::transfer). Unset means the search
    // could not compute it. That is a bug guard, never an expected state
    // (D4): a test proves no fresh record has it.
    std::optional<TransferScale> transfer_post;

    std::string notationstr() const;
    std::string notationstr_verbose() const;
    // The early-fill tests, each asked under chord's game: an activation
    // whose game has no early fill (has_early_fill) is never E-critical or an
    // E0, has no early-fill difficulty, lists no early-fill badge and is never
    // over a limit for one, whatever e_offset holds.
    bool is_e_critical() const;  // is_e0 with no skips, at e_window_ms
    bool is_E0() const;
    // The early fill's difficulty (early_fill_difficulty) when this is an E0,
    // or with `verbose` whenever the game has an early fill; unset otherwise.
    std::optional<double> e_difficulty(bool verbose = false) const;

    // The hardest part of this activation and its raw ms: the largest of
    // its squeeze-in and squeeze-out difficulties and its required (E0)
    // early fill. A squeeze and an early fill that tie exactly name the
    // squeeze (D48 Q2); two squeezes that tie name the first in list order.
    // With none of those, an E-critical activation that skipped fills still
    // answers with its optional early fill (D48 Q10): that fill's timing
    // decides whether the first fill shows up at all, which is what the skip
    // count counts. Only timings that need hitting take part (D51 call 4;
    // timing_needs_hitting, D302): a squeeze that needs no timing
    // (SPSqueeze::needs_no_timing) or a fill with time to spare never names
    // it.
    // Empty means nothing to time.
    std::optional<HardestTiming> hardest() const;
    // Every timing this activation has, in the notation's order: the early
    // fill first when the activation is E-critical, then each squeeze in
    // sqinouts order. A fill with time to spare is listed too (D261), its
    // figure below 0 ("early fill -56.2 ms": SP was ready 56.2 ms before the
    // deadline). So is a squeeze that needs no timing
    // (SPSqueeze::needs_no_timing, D80); its figure is
    // below 0 (timing_needs_hitting, D302; "squeeze in -315.8 ms": the note
    // already lands 315.8 ms inside SP). hardest() picks from this list,
    // leaving those two out. The Paths tab's row shows one badge per entry;
    // empty means no badge.
    std::vector<ActivationTiming> badge_timings() const;
    // hardest()'s ms when it is a squeeze or a required fill; empty for an
    // optional early fill, so the search, filter and warning colors never
    // count one. Empty, too, for an activation with nothing to time, so a
    // value here means the activation needs timing. The Paths tab's path
    // button and the stored summary read Path::difficulty(), which rests on
    // this (D51 call 4, D302). The row badges alone also show a squeeze that
    // needs no timing (SPSqueeze::needs_no_timing; badge_timings, D80) and a
    // fill with time to spare (D261).
    std::optional<double> difficulty() const;
    // Is every timing of this activation inside `limit_ms`? Each squeeze
    // answers through SPSqueeze::within_limit and the early fill through
    // fill_within_limit, the same pieces the search's Engine::act_within_limit
    // asks. The per-activation half of Path::within_ms_limit.
    bool within_ms_limit(double limit_ms) const;
    bool is_difficult() const;

    // Is this backend the note squeezed out of SP? Compares against the
    // sqout_tick the engine stored (ADR 0014), so no display re-derives it.
    bool is_sqout_backend(const BackendSqueeze& bsq) const;

    // The squeezed-out chord's row, or nullptr when the activation did not
    // squeeze out. The one way to ask "which row, and how far from the SP
    // end": its offset() is the SqOut's offset.
    const BackendSqueeze* sqout_row() const;

    // Mark this activation as squeezing out the phrase chord at `tick`. The
    // only writer of a squeeze-out: it stamps sqout_tick, drops every row
    // past the chord (hit after SP ended), and appends the SqOut entry built
    // from the chord's own row. Throws std::logic_error when no row with an
    // offset sits on `tick`. The engine's copy-out and the codec call it.
    void set_sqout(int64_t tick);

    // Backends worth keeping: those near the deactivation, plus whatever note
    // is being squeezed out of SP however far out it lands. The details view
    // shows exactly these, and the path codec stores only these, so a stored
    // record shows the same rows as a fresh one.
    std::vector<BackendSqueeze> display_backends() const;

private:
    // The one other place that writes sqout_tick: tests/doors/activation_door.h.
    friend struct ActivationTestDoor;

    // The chart tick of the SP phrase chord this activation squeezed out:
    // the phrase its deact edge offered it when the path took the SqOut
    // branch (core::offered_phrase).
    // Stamped by the search at copy-out (ADR 0014).
    // Unset when the activation did not squeeze out.
    // Nothing re-derives it. Read it through squeezed_out_tick(); set_sqout
    // is its one writer outside the test door.
    std::optional<int64_t> sqout_tick;

    // Every place this window's SP end moved, in order, as the search did it.
    // The first step is the activation. A squeezed-out phrase has no step. A
    // tail activation's last end is the end the search tracked. Stamped at
    // copy-out; empty only on a hand-built activation. Every SP-end fact the
    // record holds is read from this list (the accessors above). Nothing
    // re-derives it. Outside Activation it is read through
    // sp_end_step_count, sp_end_step and sp_end_walk, and written by
    // set_sp_end_steps.
    std::vector<SpEndStep> sp_end_steps;
};

// sp_end_steps and the scales above are stored data only. Everything that
// derives or judges them — transfer_scale_between, frontend_transfer_scales,
// and the display-layer rating built on them — lives in
// core/squeeze_rating.h. The deactivation node itself is read through
// Activation::deact_tick, here.

// A read-only walk over a path's activations: its own, then the variant tail
// it shares with its parent -- the order all_activations() copies them in.
// It holds pointers into the Path and copies nothing, so it is valid only
// while that Path is alive and unchanged.
class ActivationWalk {
public:
    class iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = Activation;
        using difference_type = std::ptrdiff_t;
        using pointer = const Activation*;
        using reference = const Activation&;

        iterator(const std::vector<Activation>* own, const std::vector<Activation>* tail,
                 size_t i)
            : own_(own), tail_(tail), i_(i) {}
        reference operator*() const {
            return i_ < own_->size() ? (*own_)[i_] : (*tail_)[i_ - own_->size()];
        }
        pointer operator->() const { return &**this; }
        iterator& operator++() {
            ++i_;
            return *this;
        }
        iterator operator++(int) {
            iterator old = *this;
            ++i_;
            return old;
        }
        bool operator==(const iterator& o) const { return i_ == o.i_; }
        bool operator!=(const iterator& o) const { return i_ != o.i_; }

    private:
        const std::vector<Activation>* own_;
        const std::vector<Activation>* tail_;
        size_t i_;
    };

    ActivationWalk(const std::vector<Activation>& own, const std::vector<Activation>& tail)
        : own_(&own), tail_(&tail) {}

    size_t size() const { return own_->size() + tail_->size(); }
    bool empty() const { return size() == 0; }
    const Activation& operator[](size_t i) const {
        return i < own_->size() ? (*own_)[i] : (*tail_)[i - own_->size()];
    }
    const Activation& front() const { return (*this)[0]; }
    const Activation& back() const { return (*this)[size() - 1]; }
    iterator begin() const { return iterator(own_, tail_, 0); }
    iterator end() const { return iterator(own_, tail_, size()); }

private:
    const std::vector<Activation>* own_;
    const std::vector<Activation>* tail_;
};

// ---- Path ---------------------------------------------------------------

// What Path::pathstring_verbose writes between its sections. Whatever reads
// that text back (search/pathstring_read.cpp) cuts it here.
inline constexpr std::string_view kPathSectionSeparator = " | ";

struct Path {
    std::vector<Activation> activations;
    int notecount = 0;
    // Where each bar banked after the path's last window closed arrived, in
    // order, as Activation::bank_rise_ticks. leftover_sp() is its size. A
    // variant's is its own: the engine stores it and the record keeps it per
    // variant (D3, finding 89), so prepare_variants leaves it alone.
    std::vector<int64_t> trailing_bank_ticks;
    // The fills passed over after the path's last activation, in chart order:
    // what Activation::skipped_fill_ticks lists before each activation, for
    // the stretch after the last one. The search's branch_activate decides
    // which fills count as passed over. A path with no activation lists them
    // from the start of the song. A variant's is its own, as
    // trailing_bank_ticks is, so prepare_variants leaves it alone too.
    std::vector<int64_t> trailing_skipped_fill_ticks;

    // Bars left after the last window: one per stored arrival.
    int leftover_sp() const { return static_cast<int>(trailing_bank_ticks.size()); }

    // Where enough is saved to activate again after the last window: the free
    // sp_ready_tick over trailing_bank_ticks.
    std::optional<int64_t> trailing_sp_ready_tick() const;

    // Where the bars spent by activation i (walk_activations order) arrived;
    // i equal to the activation count means the trailing bars, and i is never
    // more than that. The stored list as the search stamped it
    // (Activation::bank_rise_ticks, trailing_bank_ticks), unchanged.
    std::vector<int64_t> bank_arrivals(size_t i) const;

    int64_t notes_points = 0;
    int64_t score_combo = 0;
    int64_t score_sp = 0;
    int64_t score_solo = 0;
    int64_t score_accents = 0;
    int64_t score_ghosts = 0;
    // What the fills the path passed over took off notes_points,
    // score_accents and score_ghosts: the base-score part of each one's
    // ChordScoreRow::fill_note_loss that the search charged. Not part of
    // totalscore, which lost those points; chart_base_score adds it back.
    // A tied variant's six lines and base_unpaid are its own, set by the
    // search (Engine::emit_variant); prepare_variants leaves them alone.
    int64_t base_unpaid = 0;

    std::vector<Path> variants;
    std::optional<int> var_point;

    // _activations then _variant_tail, as all_activations() yields.
    std::vector<Activation> all_activations() const;
    // The same activations, read in place. Prefer this unless the caller
    // really needs its own copy.
    ActivationWalk walk_activations() const { return ActivationWalk(activations, variant_tail); }
    bool has_activations() const;

    int64_t totalscore() const;
    std::string pathstring() const;
    // The Ctrl+C string: the chart's multiplier squeezes (from the record,
    // HydraRecord::multsqueezes), the verbose activations, the score.
    std::string pathstring_verbose(const std::vector<MultSqueeze>& multsqueezes) const;

    int recount_tied_paths();
    void prepare_variants();
    // Turns a tied variant into a path of its own: its whole walk becomes its
    // own activations, and its link to the parent's walk (the shared tail and
    // var_point) is cleared.
    void make_standalone();

    // The hardest Activation::difficulty() on the path. Empty when no
    // activation needs timing, and for a path with no activations.
    std::optional<double> difficulty() const;
    // Is every timing on this path at or below `limit_ms`
    // (Activation::within_ms_limit)? True for a path with no activations.
    // The all-0 pass's shortcut asks it at its 0 ms limit (search/pather.cpp).
    bool within_ms_limit(double limit_ms) const;
    // True when the hardest squeeze or E0 fill is past kDifficultMs: the
    // warning color's rule, asked of the path instead of re-derived by callers.
    bool is_difficult() const;

    // An "all-0" path: it has activations and every one of them fits the
    // all-0 rule (allzero_activation: no skips, or an E1). False for a path
    // with no activations.
    bool is_allzero() const;

    // The chart's base score: every note at 1x with no Star Power (each
    // note's value is ChordNote::basescore). Clone Hero divides by
    // this for the average multiplier and multiplies it for star cutoffs.
    // Every path hits every note, so it is the same on every path: the lines
    // base_score_total sums, plus base_unpaid.
    int64_t chart_base_score() const;

    // Average multiplier under `game`: average_multiplier_score divided by
    // the base score (every note at 1x). 0.0 for a path with no base score,
    // instead of dividing by zero. A caller that knows the song's game passes
    // it; Clone Hero's table is the default, as for path_stars.
    double avg_mult(const GameRules& game = kCloneHeroRules) const;

private:
    // The one other place that reads these two: tests/doors/path_door.h.
    friend struct PathTestDoor;

    // This path and every tied variant under it, as recount_tied_paths last
    // counted them.
    int tied_count = 1;
    // The parent's activations from var_point on, which a tied variant shares:
    // prepare_variants fills it, make_standalone clears it, walk_activations
    // reads it.
    std::vector<Activation> variant_tail;
};

// The score `game`'s average multiplier divides by the base score: the whole
// score where the game counts solo points in it
// (GameRules::average_multiplier_counts_solo), the score without them
// (score_without_solo) where it does not. This is the one place that asks.
int64_t average_multiplier_score(const Path& path, const GameRules& game);

// The engine's own hardest figure for a path, sign included: the largest of
// every squeeze's difficulty() and every E0 fill's e_difficulty() over the
// activations the path walks, none when it has neither. It does not ask
// whether a figure needs hitting (timing_needs_hitting), so the library saves
// it whole and shown_timing applies that rule when the figure is shown. It has
// two callers, so a saved figure is worked out one way: the store's summary of
// a fresh analysis (path_row_of) and the one-time fill of rows an older build
// left empty (app::fill_saved_hardest).
inline std::optional<double> engine_hardest_ms(const Path& path) {
    std::optional<double> best;
    auto take = [&best](double ms) {
        if (!best || ms > *best) best = ms;
    };
    for (const Activation& act : path.walk_activations()) {
        for (const SPSqueeze& sq : act.sqinouts) take(sq.difficulty());
        if (const std::optional<double> e = act.e_difficulty()) take(*e);
    }
    return best;
}

// Which path this is, as a string. It names the path by its score and, for
// every activation the path walks (walk_activations, the variant tail
// included), that activation's tick and its deact tick. Two paths with the
// same identity are the same path. The string is only compared, never parsed.
// The Paths tab's all-0 dedupe and the Preview's overlay key both read it.
std::string path_identity(const Path& path);

// ---- HydraRecord --------------------------------------------------------

struct HydraRecord {
    std::optional<double> ms_limit;
    // The "Safe paths" option the main search ran under
    // (SearchSettings::safe_paths); set beside ms_limit.
    bool safe_paths = false;
    std::optional<int> sp_cap;
    // The fingerprint of the rules the search ran under: Rules::fingerprint().
    // A saved record's profile stores it in its rules_fp column
    // (store::prepare_record).
    // A record built in memory starts with the default rules' fixed-cap
    // fingerprint, computed once (core::default_stamp); analyze_chart stamps
    // the real one.
    uint64_t rules_fingerprint = core::default_stamp().fixed;
    // The fill version the search ran under. analyze_chart sets it. A saved
    // record's profile carries the rule (store::Lens::fill_rule), and
    // prepare_record refuses a profile that names the other rule.
    FillDeadlineRule fill_rule = FillDeadlineRule::Ch11;
    // The early-fill window, in ms, the search ran under
    // (SearchSettings::early_fill_window_ms). analyze_chart sets it. A saved
    // record's profile carries it (store::Lens::efill_window_ms), and
    // prepare_record refuses a profile that names another window.
    double early_fill_window_ms = kDefaultEarlyFillWindowMs;
    // The song speed, in whole percent, of the Song the search ran on
    // (Song::speed_percent). analyze_chart sets it. A saved record's profile
    // carries it (store::Lens::speed_percent), and prepare_record refuses a
    // profile that names another speed.
    int speed_percent = kNormalSpeedPercent;
    // The game of the Song the search ran on (Song::game_rules): one of the
    // two tables in core/game_rules.h, never a copy. analyze_chart sets it.
    // Whatever a record works out under its game's rules, such as the stored
    // star count (store::record_of), asks this. A record built in memory is
    // Clone Hero's, as a Song no reader has set is.
    const GameRules* game_rules = &kCloneHeroRules;
    std::vector<Path> paths;

    // The chart's multiplier squeezes, in chart order. They depend on the
    // combo alone, never on the path, so a record holds one list rather than
    // one per path (docs/adr/0017).
    std::vector<MultSqueeze> multsqueezes;

    // The best all-0 path: the highest-scoring path whose activations all
    // fit the all-0 rule (Path::is_allzero), found under the all-0 pass's 0 ms limit
    // (search/pather.cpp, allzero_options), plus the tied variations an
    // early fill or a squeeze in/out produces. The main
    // search keeps paths by score band, not by shape, so this path is usually
    // below the band and absent from `paths`. Empty when the search did not run,
    // found nothing, or was not needed because the best path is already all-0
    // (attach_allzero in search/pather.cpp). The chart's all-0 answer is
    // best_allzero_paths (search/pather.h), which reads this field and the best
    // path both; ask it, not this field. Deliberately NOT part of all_paths():
    // the reports and the summary columns must keep counting generated paths only.
    std::vector<Path> allzero_paths;

    const Path& best_path() const { return paths.at(0); }
    Path& best_path() { return paths.at(0); }

    // The record's optimal score: the top total any path reaches. Every
    // screen that asks "what is the top score" reads this. Empty when the
    // record has no paths.
    std::optional<int64_t> optimal_score() const;

    // Is this path optimal? True for every path whose total score equals
    // optimal_score(), so a tied variant is optimal too (D48 Q1). False when
    // the record has no paths.
    bool is_optimal(const Path& path) const;

    // Depth-first traversal of the path tree (root paths + their nested
    // variants), each path before its variants. Pointers into
    // `paths`; valid until the record is modified or moved.
    std::vector<const Path*> all_paths() const;

    // The same traversal over allzero_paths.
    std::vector<const Path*> all_allzero_paths() const;
};

// The traversal all_paths() uses, over any root list (a search's output, for
// one): each path, then its nested variants. Pointers into `roots`.
std::vector<const Path*> flatten_paths(const std::vector<Path>& roots);

// Format an integer with thousands separators, matching Python's `{:,}`.
std::string group_thousands(int64_t n);

// A count next to its noun: "1 bar", "2 bars", "1,000 bars". Singular at
// exactly 1, commas from 1,000 (D48 Q12). Every screen writes counts here.
std::string counted(int64_t n, const std::string& one, const std::string& many);

// The verb a sentence puts after such a count: "has" at exactly 1, else "have".
const char* has_have(int64_t n);

// The other verb a sentence puts after a count: "is" at exactly 1, else "are".
const char* is_are(int64_t n);

// Every timing a window needs, wherever a screen or the copied path shows
// it: one decimal, a space, the unit ("163.5 ms", D57 item 1; D265). The
// caller decides the sign; the early fill passes
// Activation::e_difficulty(true), which is positive when the fill is hit
// early.
std::string format_ms(double ms);

// A ms limit the user sets, in whole ms with its unit: 12.4 reads "12 ms",
// 12.6 reads "13 ms". Rounds to nearest; an exact half rounds away from zero
// (std::lround), D48 Q2. A timing a window needs is format_ms's (D265).
std::string format_ms_whole(double ms);

}  // namespace hydra

#endif  // HYDRA_CORE_MODEL_H
