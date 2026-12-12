// The game's own per-note hit window, and the Dynamic Hit Window row each
// timing badge shows.
//
// Clone Hero sizes each note's window from the gaps to its two neighbours, in
// normal mode. The rule is TM-17 to TM-22 and TM-51 on
// docs/clone-hero/03-timing.md, and it is worked out here only. A game whose
// window is one fixed size, and what song speed does to it, are read from the
// game's GameRules (core/game_rules.h). The hydra_replay schedule tool and the
// Paths tab's row both call it.
//
// Three readers ask the row: the Paths tab, the hydra_replay schedule tool
// and the safe-paths search (EngineOptions::safe_paths, search/engine.h).
// Hydra's ratings, tiers and badges still keep kTimingStepMs (core/model.h),
// a separate number (D270 call 8).

#ifndef HYDRA_CORE_NOTE_WINDOW_H
#define HYDRA_CORE_NOTE_WINDOW_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/game_rules.h"  // GameRules, kCloneHeroRules
#include "core/model.h"
#include "core/rules.h"  // SqOutRule
#include "core/song.h"
#include "core/squeeze_rating.h"  // Press, PricedScale, squeeze_multiplier

namespace hydra {

// ---- the game's per-note window ------------------------------------------
// hydra_replay schedule writes each of these into its file's "constants"
// object, where its tests pin them.

// The game's normal-mode clamps on one half-gap: TM-18 on
// docs/clone-hero/03-timing.md (0.0375 s and 0.085 s).
inline constexpr double kWindowFrontMs = 37.5;
inline constexpr double kWindowBackMs = 85.0;

// The normal-mode window formula's constants: TM-21 on
// docs/clone-hero/03-timing.md.
inline constexpr double kFormulaLinear = 0.0110924369747899;
inline constexpr double kFormulaSquare = 2.628539e-05;
inline constexpr double kFormulaScale = 170.0;
inline constexpr double kFormulaOffsetMs = 20.0;

// One side's clamped half-gap to a neighbour `gap_ms` away; unset means no
// neighbour.
double half_gap_ms(std::optional<double> gap_ms);

// The whole window the formula gives for a summed gap of `summed_gap_ms`.
double whole_window_ms(double summed_gap_ms);

// How far the window reaches on each side of a note under `game`'s rules, at
// song speed `speed_ratio` (SongTiming::speed_ratio; 1 is the chart's own
// speed). A game with a fixed side (GameRules::fixed_window_side_ms) uses it
// whatever the gaps; any other works the side out from the gaps to the notes
// before and after (unset where there is none). GameRules::window_speed_scale
// says what the speed does to the side.
double window_side_ms(std::optional<double> gap_before_ms, std::optional<double> gap_after_ms,
                      const GameRules& game = kCloneHeroRules, double speed_ratio = 1.0);

// Each chord's side, from the chords' times in chart order, under `game`'s
// rules at `speed_ratio` (window_side_ms). A chord's neighbours are the
// chords either side of it; its own gems are never each other's neighbours.
std::vector<double> chord_sides_ms(const std::vector<double>& chord_ms, const GameRules& game = kCloneHeroRules,
                                   double speed_ratio = 1.0);

// The earliest and latest song time a press of the chord at `chord_ms` with
// side `side_ms` may be judged at and still hit it (TM-27: equal is inside).
// The window is the same on both sides of the chord (chord_sides_ms).
double first_judge_ms(double chord_ms, double side_ms);
double last_judge_ms(double chord_ms, double side_ms);

// ---- a song's chords -------------------------------------------------------

// A song's chords in chart order (Song::sequence): each one's tick, time,
// window side and chord. Built once from the song by chord_times, so every
// reader sees the same list.
struct ChordTimes {
    std::vector<int64_t> ticks;
    std::vector<double> ms;
    std::vector<double> sides_ms;  // chord_sides_ms over `ms`, `game`, `speed_ratio`
    std::vector<Chord> chords;     // SongTimestamp::chord at each place
    // The game and song speed the sides were worked out under: the song's
    // Song::game_rules, and its SongTiming::speed_ratio when that game's
    // window has a speed term (chord_times).
    const GameRules* game = &kCloneHeroRules;
    double speed_ratio = 1.0;
    // The chord on `tick`, by its place in the lists, or unset when no chord
    // sits there.
    std::optional<int> at(int64_t tick) const;
    // The widest side any chord here can have: window_side_ms with no
    // neighbours, under this list's game and speed.
    double widest_side_ms() const;
};
ChordTimes chord_times(const Song& song);

// ---- the Dynamic Hit Window row --------------------------------------------
// Each sum is "what the game's windows give, minus what the timing needs".

// The anchor's side after the multiplier: how far the anchor's window moves
// the SP end, at `ratio` per ms. The row's "Effective: frontend" figure is
// this number, and squeeze_safe_ms adds it.
double scaled_anchor_ms(double anchor_side_ms, double ratio);

// A squeeze's safe sum: the anchor's side moves the SP end by `ratio` per ms
// (scaled_anchor_ms), and the squeezed note's side covers the rest of the
// `needed_ms` it must cross (SPSqueeze::difficulty). Squeeze in and squeeze
// out share it; squeeze_window_ends takes `ratio` from squeeze_multiplier.
double squeeze_safe_ms(double anchor_side_ms, double ratio, double squeeze_side_ms, double needed_ms);

// An early fill's safe sum: the side of the note that makes Star Power ready,
// less the early fill figure (early_fill_difficulty).
double early_fill_safe_ms(double ready_side_ms, double early_fill_ms);

// Whether a safe sum reads "short" rather than "safe". The user's ruling of
// 2026-11-13 sets the edge: "xx ms safe >=0 ms, xx ms short <0ms".
bool safe_is_short(double safe_ms);

// ---- which way each squeeze note is pressed ---------------------------------
// A squeeze's two notes are each pressed off their chart time, one early and
// one late. This is the one owner of which way each goes. The Press enum
// itself is declared in core/squeeze_rating.h, whose squeeze_multiplier reads
// the answer.

// The way each of a squeeze's two notes is pressed: the squeezed note (the SP
// phrase's last note, Activation::squeeze_chord_tick) and the anchor (the
// note whose timing moves that SP end, Activation::squeeze_anchor_tick). The
// anchor is always pressed the other way from the squeezed note.
struct SqueezePresses {
    Press squeezed;
    Press anchor;
};

// The squeezed note's way is the word the squeeze sentence prints for it,
// "early" or "late". It follows the squeeze's kind and
// SPSqueeze::needs_no_timing together, never the kind alone.
SqueezePresses squeeze_presses(const SPSqueeze& q);

// Which side of a stored transfer scale a note pressed `press` counts
// through: the early side for an early press, the late side for a late one.
// Which stored scale belongs to a squeeze is stored_scale's question
// (core/squeeze_rating.h).
double transfer_side(const TransferScale& scale, Press press);

// ---- the row's word for each note ------------------------------------------
// The Dynamic Hit Window row names a squeeze's notes by the user's words,
// frontend and backend, in the sense CONTEXT.md's "Frontend squeeze" and
// "Backend squeeze" give them: the activation side and the SP-end side. An
// early fill row's one note gets no word (the user's ruling: "No word").

// The part a row's note plays: a squeeze's anchor (the frontend), its
// squeezed note (the backend), or an early fill's SP-ready note.
enum class EndRole { Frontend, Backend, SpReady };

// The word the row prints before a note's window: "frontend", "backend", or
// empty for the SP-ready note.
const char* role_word(EndRole role);

// One end of a row: the part its note plays, the tick of its note (a place in
// ChordTimes, which also names the chord there) and that note's window side.
struct WindowEnd {
    EndRole role = EndRole::Frontend;
    int64_t tick = 0;
    double side_ms = 0.0;
};

// A row's ends, frontend first (one end for an early fill, two for a
// squeeze), and the safe sum. A squeeze's row also keeps the multiplier its
// sum used (`priced`) and the frontend's side after it
// (`frontend_effective_ms`, scaled_anchor_ms); an early fill's row has no
// multiplier and leaves both unset.
//
// A squeeze's row also keeps the answers of the two checks squeeze_window_ends
// asks when the sum is not short. `overlap_chord` is the overlap check's
// failure: the place in ChordTimes of the same-pad chord same_pad_walk
// (core/pad_order.h) found cannot be hit, unset when the check passed or was
// not asked. `forces_sqout` is the note-order check's failure:
// sqin_forces_sqout (core/scoring.h) said the squeeze-in forces the window's
// squeezed-out chord. Neither changes safe_ms, the ends or the Effective
// figure; they change only whether the row reads short.
struct WindowEnds {
    std::vector<WindowEnd> ends;
    double safe_ms = 0.0;
    std::optional<PricedScale> priced;
    std::optional<double> frontend_effective_ms;
    std::optional<int> overlap_chord;
    bool forces_sqout = false;
    bool overlap_failed() const { return overlap_chord.has_value(); }
    bool is_short() const { return safe_is_short(safe_ms) || overlap_failed() || forces_sqout; }
};

// Squeeze `k` of `act`, of either kind: the anchor as the frontend, then the
// squeezed note as the backend. The anchor's side counts through the
// multiplier squeeze_multiplier hands out for the squeeze.
// Unset when `act` has no squeeze `k`, squeeze_multiplier is unset for it, the
// record names no chord or no end for it, or no chord in `chords` sits on
// either tick.
//
// When the sum is not short, the row asks two more questions, the user's "two
// extra checks". The overlap check places the squeeze's two hits once, at the
// even split (squeeze_geometry and squeeze_judge_times, core/squeeze_split.h),
// and walks each moved hit with the other as its `other` (same_pad_walk). A
// squeeze-out's squeezed hit walks only the gems `sqout_rule` pays outside
// (sqout_late_notes, core/scoring.h); `sqout_rule` is the one the song was
// analysed under, and has no default so every reader asks with it. It
// is skipped when no chord sharing a pad with either hit's chord sits within
// reach of that chord's window, because no hit inside that window could then
// meet one; it is also skipped when `timing` is null or the squeeze has no
// geometry, because there is then no placement to walk. The note-order check
// asks sqin_forces_sqout of a squeeze-in against the window's final end
// (Activation::deact_tick) and its squeezed-out chord. `timing` is the song's,
// the one `chords` was built under.
std::optional<WindowEnds> squeeze_window_ends(const Activation& act, size_t k, const ChordTimes& chords,
                                              const SongTiming* timing, core::SqOutRule sqout_rule);

// The early fill of `act`: the note that made Star Power ready
// (Activation::sp_ready_tick), as the SpReady end.
// Unset when the record holds too few bar arrivals to name that note, or no
// chord sits on its tick (a bar that arrived at the previous SP end). Whether
// the row shows at all is early_fill_row's question.
std::optional<WindowEnds> early_fill_window_end(const Activation& act, const ChordTimes& chords);

// The early fill row `act` shows: early_fill_window_end on an activation that
// shows the early fill badge and the "Early fill" line
// (Activation::is_e_critical, the test badge_timings uses), required,
// optional or with time to spare alike; unset on any other. The Paths tab and
// the safe-paths search both ask it. Unset for a game with no fill deadline
// (has_early_fill), whatever the activation's e_offset holds.
std::optional<WindowEnds> early_fill_row(const Activation& act, const ChordTimes& chords);

// ---- whether a game has an early fill ---------------------------------------
// A fill's early fill is how long SP was ready before the fill's deadline, so
// a game with no fill deadline (GameRules::fill_deadline) has none. This is the
// one place that asks.
bool has_early_fill(const GameRules& game);

// An activation's early-fill offset at a fill: fill_e_offset (core/model.h)
// when `game` has an early fill. Without one it is `window_ms` itself, the
// least offset is_e0 and fill_refuses both pass over, so every reader of
// Activation::e_offset (the E mark, the early-fill timing, the Path limit, the
// early fill row) finds no early fill and no refusal. The search stamps every
// e_offset it records through this.
double early_fill_offset(const GameRules& game, double deadline_ms, double ready_ms,
                         double window_ms);

}  // namespace hydra

#endif  // HYDRA_CORE_NOTE_WINDOW_H
