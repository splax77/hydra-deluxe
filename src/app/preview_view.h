// Preview view-model — the note highway as plain data, built here so the
// derivation is testable without a Direct3D frame or an audio device.
//
// The Preview tab renders a chart's notes — at the difficulty and drum mode
// the library's View row selects — as a scrolling 3D highway (see
// docs/adr/0005). This module turns a parsed Song (and, when the
// chart has been analyzed, the selected Path) into a PreviewScene: notes with
// their lane and drum attributes at resolved ms/measure positions, plus the
// spans the highway shades — SP phrases, solos, and activation fills — and the
// path overlay's activation moments. The renderer and the transport UI consume
// this; they compute no timing of their own.
//
// Everything here derives from one SongTiming (the song's own), so every ms in
// a scene shares the engine's timing truth and cannot drift between notes and
// overlay. Follows the path_view.h pattern: resolve the facts once, render dumb.

#ifndef HYDRA_APP_PREVIEW_VIEW_H
#define HYDRA_APP_PREVIEW_VIEW_H

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/break_list.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/song.h"  // FillDeadlineRule
#include "core/stars.h"
#include "core/timing.h"
#include "app/path_view.h"
#include "parse/song.h"

namespace hydra::app {

// The five drum lanes, in KRYBG order, matching core NoteColor, and NoPad for
// a note on no pad (has_pad in core/model.h), which Clone Hero 1.0's Note
// Shuffle can leave. NoPad is no lane of the highway: the renderer draws such
// a note beside it and never hits it. A dedicated enum keeps the renderer off
// the parser's NoteColor (whose values start at 1).
enum class PreviewLane { Kick = 0, Red = 1, Yellow = 2, Blue = 3, Green = 4, NoPad = 5 };

PreviewLane lane_of(NoteColor color);

// The colour a lane is drawn from: lane_of read backwards, so a renderer
// holding only the lane can still ask the core's colour rules
// (allows_cymbals).
NoteColor color_of(PreviewLane lane);

// One drawn note. A chord at a tick expands to one PreviewNote per note of
// Chord::note_list, so two notes on one pad are two PreviewNotes on one spot.
struct PreviewNote {
    int64_t tick = 0;
    double ms = 0.0;       // onset, from the song's ms index
    double measure = 0.0;  // decimal measure position (for barlines/labels)
    PreviewLane lane = PreviewLane::Kick;
    bool cymbal = false;       // pro-drums cymbal (Yellow/Blue/Green only)
    bool ghost = false;        // dynamics: quiet
    bool accent = false;       // dynamics: loud
    bool double_kick = false;  // the 2x-kick note
    // A Stage Tour flam: the chart marks this note's chord as a flam
    // (stagetour::StageTourChart::flam_chords), and this is the chord's pad or
    // cymbal, never its kick. build_preview_base sets it from the list it is
    // handed. The game draws a flam gem with its own model; the Preview's
    // look for it is not chosen yet, so nothing draws the mark.
    bool flam = false;
};

// A shaded time span on the highway: SP phrase, solo, or activation fill. Both
// tick and ms endpoints are carried so the renderer can place it by whichever
// axis it scrolls on.
struct PreviewSpan {
    int64_t start_tick = 0;
    int64_t end_tick = 0;
    double start_ms = 0.0;
    double end_ms = 0.0;
};

// What the game would have done with one candidate activation fill, read off
// the path's stored passed-over fills (see build_preview_scene):
//   Hidden  — never shown: not enough SP banked, or SP was already running.
//   Offered — shown and passed over: the path could have activated here.
//   Taken   — the fill the path activates on.
enum class PreviewFillState { Hidden, Offered, Taken };

// One candidate activation fill and what the path did with it. `chord_tick`
// is the chord the fill rides on: the tick an activation and a stored
// passed-over fill name it by. `span` is the window the highway draws, which
// need not end on that chord. Where it starts is drawn_fill_start_tick's
// answer (preview_view.cpp): build_preview_base draws it from the chart, and
// apply_preview_overlay draws it again with the path's meter.
struct PreviewFill {
    PreviewSpan span;
    int64_t chord_tick = 0;
    PreviewFillState state = PreviewFillState::Hidden;
};

// One Clone Hero drum lane (a roll or trill marker): a strip down each pad
// column it lights, over the lane's span. Which pads it lights is
// light_drum_lanes's rule in parse/song.cpp. A kick has no column, so it is never
// one.
struct PreviewDrumLane {
    PreviewSpan span;
    std::vector<PreviewLane> pads;
};

struct PreviewScene;

// One activation the selected path takes: where the player deploys banked SP.
struct PreviewActivation {
    int64_t tick = 0;
    double ms = 0.0;
    // The fills the path was shown and passed over before this activation,
    // copied from the record (Activation::skipped_fill_ticks).
    std::vector<int64_t> skipped_fill_ticks;
    // The fill this activation stands on: an index into PreviewScene::fills,
    // set by apply_preview_overlay when it marks that fill Taken (or finds an
    // earlier activation already took it). Empty when the activation's tick
    // ends no fill. The highway's fill-lane colour reads it.
    std::optional<size_t> taken_fill;
    // Where this activation's SP is over: Activation::window_end_tick, read
    // off the record.
    int64_t sp_end_tick = 0;
    // The stretch this activation's Star Power runs over, {ms, sp_end_ms}.
    // Empty without a stored end, or when the end is not after the start (a
    // window of no length is no window). The drain box, the score box, the
    // SP gauge's drain and the highway's tinted floor and lit railings
    // (through the track state's sp_active intervals) all read it. Whether SP
    // runs at a moment of it is sp_running_in's answer, for the boxes and the
    // highway alike.
    std::optional<std::pair<double, double>> sp_window() const {
        if (!has_sp_end || !(sp_end_ms > ms)) return std::nullopt;
        return std::make_pair(ms, sp_end_ms);
    }

private:
    // The stored end behind sp_window, its one reader. has_sp_end is false
    // for an activation with no SP-end steps, which is a hand-built one;
    // sp_end_ms is sp_end_tick's ms. Only the builder sets them.
    bool has_sp_end = false;
    double sp_end_ms = 0.0;
    friend PreviewScene apply_preview_overlay(PreviewScene base, const Song& song,
                                              const Path* path, int sp_cap,
                                              const core::Rules& rules,
                                              const Path* ghost_path,
                                              FillDeadlineRule fill_rule);
    // Tests that build an activation by hand reach the two fields through
    // this door (tests/doors/preview_activation_door.h).
    friend struct PreviewActivationTestDoor;

public:
    // Is this activation's Star Power running with the playhead at `now`
    // (ms)? Defined after struck_at below, through sp_running_in, the rule's
    // one home. The drain and score boxes ask it through running_activation.
    bool sp_running_at(double now) const;
    // Where this window's SP end changed, copied off the record as stored:
    // each step's tick (SpEndStep::tick) and the end after it. The first
    // entry is the activation itself; a squeezed-out phrase has no entry. The
    // window's end is sp_end_tick, not the last entry's end, and the gauge
    // reads its level from the record (Activation::meter_bars_at).
    struct SpEndChange {
        int64_t at_tick = 0;
        int64_t end_tick = 0;
        bool operator==(const SpEndChange& o) const {
            return at_tick == o.at_tick && end_tick == o.end_tick;
        }
        bool operator!=(const SpEndChange& o) const { return !(*this == o); }
    };
    std::vector<SpEndChange> sp_end_changes;
    // Where each bar this activation spends arrived (Path::bank_arrivals).
    std::vector<int64_t> bank_rise_ticks;
    // The activation note's lane (the chord's highest-priority note, Green
    // first): the lane the activated fill lights. Kick when the record has no
    // chord.
    PreviewLane lane = PreviewLane::Kick;
    bool has_lane = false;
    // The activation's position as the Paths tab prints it (format_measure)
    // and its chord, which build_next_act_box names in the Pro Drums
    // setting's words; chord is empty when the record has none.
    std::string measure;
    Chord chord;
    // The activation in path notation with its timings, copied whole from
    // Activation::notationstr_verbose (its one owner) for the next-activation
    // box.
    std::string notation;
};

// A line on the highway: a measure line, a beat line, or the fainter line
// (Onyx line-1/2/3). Where the first two fall is MeasureIndex::walk's, and
// where the third falls is build_beat_events's; it maps the walk's kinds onto
// these.
enum class PreviewBeatKind { MeasureLine, Beat, Half };

struct PreviewBeat {
    int64_t tick = 0;
    double ms = 0.0;
    PreviewBeatKind kind = PreviewBeatKind::Beat;
};

// A tempo change, for the time box's BPM readout.
struct PreviewTempo {
    int64_t tick = 0;
    double ms = 0.0;
    double bpm = 0.0;
};

// A practice section, for the time box's section readout.
struct PreviewSection {
    int64_t tick = 0;
    double ms = 0.0;
    std::string name;
};

// One span of the continuous measure count (MeasureCount), flattened for the
// parts of the Preview that drain by measures: it starts at a time
// signature's own tick and runs at `tpm` ticks per measure. The drawn lines
// read the grid instead (MeasureIndex, through build_beat_events).
struct PreviewMeasureSpan {
    int64_t tick = 0;
    int64_t tpm = 0;
};

// The time signature the time box shows. A scene with a song reads it from
// SongTiming::time_signature_at; these defaults are what a scene built from
// nothing shows.
struct PreviewTimeSig {
    int numerator = kDefaultTimeSigNumerator;  // Song's default (core/song.h)
    int denominator = kDefaultTimeSigDenominator;
};

// One straight stretch of the Star Power meter: the banked bars run linearly
// in ms from start_bars at start_ms to end_bars at end_ms.
//
// SP drains at one bar per two measures — linear in MEASURES, not in ms. Inside
// a single tempo section crossed with a single meter section, measures are
// linear in ms, so cutting the curve at every tempo change, meter change,
// stored SP end step, activation and window end makes it exactly piecewise
// linear in ms. Nothing here is an approximation.
struct SpMeterSegment {
    double start_ms = 0.0;
    double end_ms = 0.0;
    double start_bars = 0.0;
    double end_bars = 0.0;
};

// The meter over the whole chart: contiguous segments in time order, each
// one's end_ms the next one's start_ms. The meter's jumps — a phrase
// collecting, an activation spending the bank — are discontinuities BETWEEN
// two adjacent segments, not slopes inside one.
struct SpMeterCurve {
    std::vector<SpMeterSegment> segments;
    int cap = kCloneHeroSpCap;  // the ceiling in bars
};

// One step of the running score: what the game's counter reads from the
// moment this chord is hit until the next one. Copied from core/replay.h,
// which is proven equal to the engine's own totals for every corpus path.
struct PreviewScoreStep {
    double ms = 0.0;      // the chord's onset
    int64_t total = 0;    // on-screen total: a solo's bonus lands on its last chord
    int multiplier = 1;   // the game's disc once the chord is hit (ReplayChord::multiplier_shown)
    int multiplier_plain = 1;  // the combo multiplier alone, never doubled (ReplayChord::multiplier_after)
    int combo = 0;        // notes hit so far, this chord included
    // The running score the star counter reads: the score stars count, as
    // core/stars.h says, taken off the replay's running sums (ReplayChord::cum).
    int64_t score_without_solo = 0;
};

// The running score for the path the overlay shows.
//   None        — no path: the chart is not analyzed, so there is no score.
//   Unavailable — the path cannot be replayed faithfully (an activation
//                 without a stored deactivation node or squeeze-out tick),
//                 or the replay's total is not the stored one. The box says
//                 so rather than show a number nobody can vouch for.
//   Ready       — `steps` holds one entry per chord, in time order.
struct PreviewScore {
    enum class State { None, Unavailable, Ready };
    State state = State::None;
    // Why the score is Unavailable, as one plain line (build_score); empty
    // in every other state.
    std::string reason;
    std::vector<PreviewScoreStep> steps;
    // The path's star cutoffs under the song's game (core/stars.h's
    // star_cutoffs), which the score box's star counter reads. Filled
    // whenever there is a path.
    StarCutoffs cutoffs;
};

// One solo section's notes, as the solo box counts them. Path-free: a Hydra
// path hits every note, so the notes hit at a moment are those of the chords
// struck by then (struck_at). Every figure is the engine's SoloFigures
// (core/scoring.h, solo_figures); this adds only each chord's onset.
struct PreviewSoloNotes {
    // One of the solo's chords: its onset, and SoloFigures::AtChord::notes_hit.
    struct Step {
        double ms = 0.0;
        int notes_hit = 0;
    };
    std::vector<Step> steps;  // in time order, never empty
    int notes = 0;            // SoloFigures::notes
    int64_t bonus = 0;        // SoloFigures::bonus
};

// The whole chart as the Preview draws it. Notes are in tick order. Spans are
// in start order and do not overlap within their own list.
struct PreviewScene {
    std::vector<PreviewNote> notes;
    std::vector<PreviewSpan> sp_phrases;    // from the song's SP-phrase flags
    // The part of each phrase that gives no Star Power (Song::
    // cancelled_sp_phrases) still drawn as star notes: from the phrase's start
    // to the chord before its first stripped chord (CancelledSpPhrase::
    // first_stripped). A phrase stripped from its first chord has none. Drawn
    // like sp_phrases, but it gives no bar, so the SP meter never reads it.
    std::vector<PreviewSpan> cancelled_sp_star_spans;
    std::vector<PreviewSpan> solos;         // from the song's solo sections
    // The same solo sections' notes, for the solo box: one entry per entry
    // of `solos`, in the same order.
    std::vector<PreviewSoloNotes> solo_notes;
    std::vector<PreviewDrumLane> drum_lanes;  // from the song's drum lanes
    std::vector<PreviewFill> fills;         // candidate activation-fill windows
    std::vector<PreviewActivation> activations;  // overlay: the path's activations
    // Overlay: the fills a second, "ghost" path activates on, as indices into
    // `fills` in chart order. apply_preview_overlay names them by the rule
    // that names the drawn path's Taken fill. Empty with no ghost path.
    std::vector<size_t> ghost_fills;
    // Overlay: the window each of `ghost_fills` draws for the ghost path, one
    // per entry and in the same order. It is the window that fill draws when
    // the ghost is the drawn path: drawn_fill_start_tick (preview_view.cpp)
    // read with the ghost's own meter. The highway draws the ghost's fills
    // from here. Empty with no ghost path.
    std::vector<PreviewSpan> ghost_fill_spans;
    // Overlay: the ghost path's Star Power windows, {start ms, end ms}, in
    // order. Each is the sp_window() of the PreviewActivation the overlay
    // builds for one of the ghost's activations, the same build the drawn
    // path's activations get; an activation with no window adds none. Empty
    // with no ghost path.
    std::vector<std::pair<double, double>> ghost_windows;
    // Overlay: where each bar banked after the path's last window arrived
    // (Path::bank_arrivals for the trailing bars). Empty without a path.
    std::vector<int64_t> trailing_bank_ticks;
    // Overlay: the fills the path passed over after its last activation
    // (Path::trailing_skipped_fill_ticks). Empty without a path.
    std::vector<int64_t> trailing_skipped_fill_ticks;
    std::vector<PreviewBeat> beats;   // measure/beat/half lines, tick order
    std::vector<SongBreak> breaks;    // the song's breaks (find_breaks), time order
    // The onset in ms of every measure line and strong beat of the grid
    // (MeasureIndex::walk), through the first measure line past the last note,
    // which no break outlasts. The countdown's pulse reads it; `beats` cannot
    // serve, because it draws a weak beat as a Beat.
    std::vector<double> strong_beat_ms;
    std::vector<PreviewTempo> tempos;  // tempo changes, tick order
    std::vector<PreviewSection> sections;  // practice sections, tick order
    std::vector<PreviewMeasureSpan> measure_spans;  // one per time signature, tick order
    // Banked SP over time, for the meter gauge. With a path every value is
    // the record's: the bank steps at each stored bar arrival, and each
    // window reads its level from the record (Activation::meter_bars_at) up
    // to the window's end, where what is left is dropped. Without
    // a path there is no record, so it fills one bar per phrase and pins at
    // the cap: that chart-only view has nothing to spend the bank. Empty when
    // the chart has no SP phrase and the path stamps no bar.
    SpMeterCurve sp_meter;
    // The running score the score box reads. None when built without a path.
    PreviewScore score;
    // The song's own timing. The time box asks it for ms->tick, for
    // measure:beat:tick and for the tempo and time signature in force rather
    // than re-deriving any of them from the flattened lists above. Empty only
    // on a default-built PreviewScene (no
    // song to read); build_preview_scene always fills it.
    std::optional<SongTiming> timing;
    // The song's length, as app::song_length_ms answers it (D255), handed to
    // build_preview_base. 0 when the song has none. The SP curve closes here.
    // The Preview's playback, time box, scrubber and gold marks end at the
    // same length (PreviewTransport::length_ms).
    double song_length_ms = 0.0;
    bool has_notes = false;

    // Does the scene have an SP gauge? Yes whenever it was built from a song
    // (it has timing), Star Power or not: a chart with no SP phrase shows an
    // empty gauge. The gauge and the drain box both ask this.
    bool has_sp_gauge() const { return timing.has_value(); }
};

// The index in scene.fills of the fill riding on the chord at `tick`, or none:
// the same lookup apply_preview_overlay makes to mark a fill, for a caller that
// asks about one tick.
std::optional<size_t> fill_index_on_chord(const PreviewScene& scene, int64_t tick);

// The last note the highway draws, or null when the scene has none. The one
// answer to "when is the scene's last note": a song with no length ends its
// beat grid past it (build_preview_base). It
// is not the song's length (PreviewScene::song_length_ms, app::song_length_ms).
const PreviewNote* last_drawn_note(const PreviewScene& scene);

// last_drawn_note's onset in ms, or 0 when the scene has no notes.
double last_note_ms(const PreviewScene& scene);

// The highway's lines from the song's timing alone: every line of the
// measure grid (MeasureIndex::walk) from tick 0 to last_tick, each with a Half
// line halfway back to the line before it (none before tick 0). A weak beat
// is drawn as a Beat (D115 item 5). ms from the timing's own ms
// index.
std::vector<PreviewBeat> build_beat_events(const SongTiming& timing, int64_t last_tick);

// The Preview's time readouts at `now_ms`. `timestamp` is the clock beside the
// scrubber, playhead and where playback ends as "m:ss.mmm / m:ss.mmm". The time box
// over the highway shows the two same points through format_measure, the BPM
// and time signature in force, and the practice section in force.
struct PreviewTimeBox {
    std::string timestamp;     // "0:35.000 / 2:06.253"
    std::string position;      // format_measure at the playhead, "m27.2.450"
    std::string length;        // format_measure where playback ends, "m96.3.240"
    std::string tempo;         // "BPM 191.001 · 4/4"
    std::string section_line;  // "Section chorus_1"; empty when no section is in force
};

PreviewTimeBox build_time_box(const PreviewScene& scene, double now_ms,
                              double length_ms);

// The break countdown's two moments, in seconds left: solid until the first,
// gone at the second (IN-125 on docs/clone-hero/07-internals.md).
inline constexpr double kCountdownFadeFromS = 3.0;
inline constexpr double kCountdownGoneS = 2.0;

// The break countdown the Preview draws over the highway, at the moment the
// time box shows for `now_ms` and `length_ms` (shown_ms). Hidden (`shown`
// false, the rest at its defaults) outside PreviewScene::breaks and once it
// has faded out.
struct PreviewCountdown {
    bool shown = false;
    int seconds = 0;          // the time left, to the nearest whole second
    double ring_share = 0.0;  // how much of the break is still to go, 0 to 1
    double opacity = 0.0;     // 0 to 1
    // How far the moment is from the last line of strong_beat_ms to the next,
    // 0 to 1: 0 on a measure line or strong beat. The rim's pulse.
    double beat_share = 0.0;
};

PreviewCountdown build_countdown(const PreviewScene& scene, double now_ms, double length_ms);

// The score box the Preview draws under the time box, at the moment the time
// box shows for `now_ms` and `length_ms` (shown_ms in preview_view.cpp). `score`
// is the total with thousands separators ("12,345"), and `detail` is
// "x<multiplier> · combo <n>", both as the last chord hit left them. The
// multiplier is the replay's. While Star Power runs at the playhead (the
// same test the drain box uses) it is the disc as that chord left it:
// doubled when SP paid the chord. Once SP has ended it is the plain combo
// multiplier, as the game's disc drops at the SP end rather than at the next
// chord. Hidden (`shown` false) when the scene has no path; "Score
// unavailable" when the replay could not be trusted, with `detail` the reason
// build_score recorded (PreviewScore::reason).
//
// The star counter reads the same last chord. `stars` is stars_for_score
// (core/stars.h, the rule's home) on that chord's score_without_solo, so a
// solo's bonus raises `score` but never the stars. `star_icons` is how many
// stars the row draws and `gold_stars` whether they are all gold
// (GameRules::star_icons, is_gold_star_count); `stars` counts past the icons
// when they are. `next_star` is next_star_text (app/display_format.h), empty
// once the game has no more stars to give. None of them is set unless
// `available`.
struct PreviewScoreBox {
    bool shown = false;
    bool available = false;
    std::string score;
    std::string detail;
    int stars = 0;
    int star_icons = 0;
    bool gold_stars = false;
    std::string next_star;
};

PreviewScoreBox build_score_box(const PreviewScene& scene, double now_ms, double length_ms);

// Is a note at `note_ms` struck with the playhead at `now_ms`? Yes when it is
// at or before the playhead, so a note exactly on the playhead counts as hit
// and a jump to an activation lands on a struck chord (D48, Q27). The score
// box, the highway's gem flash and PreviewActivation::sp_running_at all ask
// this.
inline bool struck_at(double now_ms, double note_ms) { return note_ms <= now_ms; }

// Is Star Power running at `now` in the window `w`, {start, end}? The one
// home of that rule (M48): SP is entered when the window's chord is struck
// (struck_at) and left at the window's end. `now` and `w` share one unit.
// PreviewActivation::sp_running_at asks it in ms on its sp_window; the
// highway's sp_active field (render::SpRunSweep) asks it in seconds on the
// same windows.
inline bool sp_running_in(const std::pair<double, double>& w, double now) {
    return struck_at(now, w.first) && now < w.second;
}

// PreviewActivation::sp_running_at, declared in the struct above: the
// activation's sp_window, asked through sp_running_in.
inline bool PreviewActivation::sp_running_at(double now) const {
    const std::optional<std::pair<double, double>> w = sp_window();
    return w && sp_running_in(*w, now);
}

// The Star Power drain box the Preview draws beside the SP gauge, at the
// moment the time box shows for `now_ms` and `length_ms` (shown_ms). `rate` is how long one bar of SP lasts at the playhead ("1 bar / 4.0 s"):
// kMeasuresPerSpBar measures at the local measure length the song's timing
// gives (SongTiming::ms_per_measure_at). The box is `active` when the path has
// SP running at the playhead (PreviewActivation::sp_running_at).
// Then `detail` is "empties in X s", the end of that activation's sp_window()
// minus the playhead.
// Otherwise `detail` is "full meter X s": the meter's cap in bars at that same
// bar time, so it jumps exactly when the rate does. A chart with no Star Power
// never has SP running, so its box always reads that idle form.
// Hidden (`shown` false) when the scene has no SP gauge (has_sp_gauge).
// Nothing here re-derives Star Power: it reads the record and the song's own
// timing. The header is one text in both games: "SP drain", or "SP drain (if
// activated)" when SP is not running.
struct PreviewDrainBox {
    bool shown = false;
    bool active = false;
    std::string header;  // "SP drain" or "SP drain (if activated)"
    std::string rate;    // "1 bar / 4.0 s"
    std::string detail;  // "empties in 7.3 s" or "full meter 16.0 s"
};

PreviewDrainBox build_drain_box(const PreviewScene& scene, double now_ms, double length_ms);

// How long Clone Hero's solo box shows each result after a solo's last note:
// first the end message, then the bonus, then the box hides. Both read the
// game's own code.
inline constexpr double kSoloResultMs = 1500.0;
inline constexpr double kSoloTailMs = 2.0 * kSoloResultMs;

// The percent of a solo's notes the game's box shows with `hit` of `total`
// notes hit: the game's own sum, done in 32-bit float and truncated, so it
// can read one below the exact percent (53 of 100 shows 52). 0 when `total`
// is 0.
int solo_percent(int hit, int total);

// The message the game's solo box shows at a solo's end, with `hit` of
// `total` notes hit. A Hydra path hits every note it can, so `hit` is below
// `total` only for a solo holding a note on no pad, which only Clone Hero
// 1.0's Note Shuffle leaves (NL-95 on docs/clone-hero/02-note-list.md). So
// this is 1.0's ladder on solo_percent (SC-45 on docs/clone-hero/
// 06-scoring.md, code/4045/missed_note.cs lines 411 to 450): "Perfect Solo!"
// when every note is hit.
std::string solo_end_message(int hit, int total);

// The solo box the Preview draws right of the highway, at the moment the
// time box shows for `now_ms` and `length_ms` (shown_ms). It follows the
// solo whose first chord was struck last (struck_at), so a solo that starts
// while the one before still shows its result takes over. From its first
// chord until its last, `headline` is solo_percent of the notes hit so far
// ("85%") and `detail` is "102 / 120 notes". Once the last chord is struck
// the solo is over: `headline` is solo_end_message of the solo's notes hit
// and size for kSoloResultMs, then the bonus ("+12,000") for kSoloResultMs,
// with `detail` empty. Then the box hides until the next solo. Every moment
// is timed off the chords' onsets, so scrubbing shows what playback shows.
// Works with or without a path.
struct PreviewSoloBox {
    bool shown = false;
    std::string headline;
    std::string detail;
};

PreviewSoloBox build_solo_box(const PreviewScene& scene, double now_ms, double length_ms);

// The boxes the scene's solos show at their widest: for each solo, the box
// on its first chord, on its last chord before the end (the most digits),
// its end message and its bonus. The panel reserves the largest of them so
// the overlay's scale holds still through a solo.
std::vector<PreviewSoloBox> build_solo_box_samples(const PreviewScene& scene);

// The playhead `delta_ms` from `now_ms`, for the Preview's step buttons and
// keys. It starts from the moment build_time_box shows for the same `now_ms`
// and `length_ms` (one shared helper computes that moment), so a playhead past
// the end steps from the end. The result is held inside [0, length_ms], so a
// step never lands before 0 or past where playback ends.
double step_shown_ms(double now_ms, double length_ms, double delta_ms);

// Where each activation of the shown path sits on the scrubber: its onset over
// `length_ms` (the song's length, PreviewTransport::length_ms), clamped to
// 0..1, in activation order. Empty with no path or no length.
std::vector<double> build_scrub_marks(const PreviewScene& scene, double length_ms);

// Where the scrubber's thumb sits with the playhead at `now_ms`. It follows
// the playhead and stays parked at `scrub_end_ms` (the scrubber's right edge)
// should the clock run past it between frames.
double scrub_thumb_ms(double now_ms, double scrub_end_ms);

// Is `length_ms` a song length the timeline can use? Only a positive length
// is. song_fraction and the Paths tab's end-measure label both ask it, so the
// marks and the label appear and vanish together. The length each caller
// passes is app::song_length_ms's answer (D75).
bool has_song_length(double length_ms);

// How far into the song `ms` is: its share of a song length, clamped to 0..1.
// No value when has_song_length says the length is unusable. The length each
// caller passes is app::song_length_ms's answer (D75).
std::optional<double> song_fraction(double ms, double length_ms);

// Where "< Act" (direction -1) or "Act >" (+1) moves the playhead from
// `now_ms`: the onset of the nearest activation strictly before or after it.
// Half a millisecond of slack each way, so a playhead parked on an activation
// moves past it. nullopt when there is none that way.
std::optional<double> activation_jump_ms(const PreviewScene& scene, double now_ms,
                                         int direction);

// The box under the SP drain box, top right: the first activation at or after the
// playhead (the same half-millisecond slack), read at the moment the time box
// shows for `now_ms` and `length_ms` (shown_ms), "Next: activation 1 of 3",
// then the activation's notation, then "at m32.1.0 · [Kick - Green cymbal]".
// The chord's notes are named by Chord::rowstr in the words of `pro_drums`,
// the Pro Drums setting: "Red snare" with it on, plain "Red" with it off (D48,
// Q11). Hidden past the last activation and when the scene has no path.
struct PreviewNextActBox {
    bool shown = false;
    std::string header;
    // The activation's PreviewActivation::notation, whose owner is
    // Activation::notationstr_verbose. The Preview draws it as one piece.
    std::string notation;
    std::string detail;
};
PreviewNextActBox build_next_act_box(const PreviewScene& scene, double now_ms, double length_ms,
                                     bool pro_drums);

// The number under the SP gauge: bars banked at `now_ms` over the cap, one
// decimal ("2.5/4"). A curve with no segments reads 0.0 bars ("0.0/4").
std::string sp_meter_readout(const SpMeterCurve& curve, double now_ms);

// One entry of the Preview's "Showing" list: the path's notation, with
// "  (optimal)" on an Optimal path, and on the all-0 path two spaces and then
// the all-0 name (kBestAllZeroLabel) in brackets.
std::string preview_path_label(const PathButtonView& button);

// Bars banked at `ms`: 0 before the curve begins, its final value after the
// curve ends, and interpolated inside a segment. On a boundary shared by two
// segments the LATER one wins — that is how a collection step or an
// activation's snap reads as an instant jump rather than a ramp.
double sp_meter_bars_at(const SpMeterCurve& curve, double ms);

// Build the scene from a parsed song. `path` may be null (the chart is not
// analyzed yet): then `activations` is empty, every candidate fill reads
// Offered, and everything else is present, so the Preview works for any
// selected chart. When `path` is given, every one of its activations becomes
// the overlay, their ms resolved against the song's own
// timing so they line up with the notes exactly, and each candidate fill is
// classified Hidden / Offered / Taken from the activations' stored
// passed-over fills and the path's own after its last activation
// (Path::trailing_skipped_fill_ticks).
//
// `sp_cap` is the SP meter's ceiling in bars — the viewed record's own sp_cap,
// which is 4 for any normal Clone Hero run and differs only on a what-if
// record analyzed at another cap. It scales the meter curve and nothing else;
// no note, span or fill in the scene depends on it.
//
// `rules` prices the running score (the replay reads the backend leeway and
// the squeeze-out rule from it); nothing else in the scene depends on it.
//
// `song_length_ms` is the song's length (app::song_length_ms, D255): it
// becomes song_length_ms, where the SP meter curve closes and the beat lines
// stop (D266). The audio's end is never an input. See build_preview_base for
// the beat lines without a length.
//
// `ghost_path` (may be null) is a second path drawn faintly beside the first:
// it fills ghost_fills, ghost_fill_spans and ghost_windows and nothing else.
// Without one, all three stay empty.
//
// `fill_rule` is the game version the path was analysed under (the
// kLegacyFillsName setting, through fill_rule_for in search/graph.h). The running score's
// replay reads it (replay_stored_path); nothing else in the scene does.
PreviewScene build_preview_scene(const Song& song, const Path* path,
                                 int sp_cap = kCloneHeroSpCap,
                                 const core::Rules& rules = core::default_rules(),
                                 std::optional<double> song_length_ms = std::nullopt,
                                 const Path* ghost_path = nullptr,
                                 FillDeadlineRule fill_rule = FillDeadlineRule::Ch11);

// The same scene in two halves, so a path change rebuilds only what the path
// changes. build_preview_scene(song, path, cap, rules) is exactly
// apply_preview_overlay(build_preview_base(song), song, path, cap, rules).
//
// The base reads the song alone. It owns these fields: notes, sp_phrases,
// cancelled_sp_star_spans, solos, solo_notes, drum_lanes, beats, breaks, strong_beat_ms, tempos,
// sections, measure_spans, timing, song_length_ms and has_notes. It also places the fills, each
// fills[i].span drawn from the chart alone. Every fill in a base reads
// Hidden, the field's default.
//
// `flam_chords` names the chords the chart marks as flams, as indexes into
// song.sequence (stagetour::StageTourChart::flam_chords); each one's pad or
// cymbal note gets PreviewNote::flam. Empty for a chart with none, which is
// every Clone Hero chart. An index past the sequence throws std::out_of_range.
//
// The overlay owns the rest: activations, every fill's state and its span
// drawn again with the path's meter (drawn_fill_start_tick in
// preview_view.cpp), ghost_fills, ghost_fill_spans, ghost_windows, score and
// sp_meter. Those
// read the path, the ghost path, the SP cap or the rules. The SP meter is
// overlay even without a path: its ceiling is the record's cap and its drain
// is the path's activations.
//
// apply_preview_overlay clears whatever overlay `base` already carries before
// it builds the new one, so a scene built for another path works as a base too.
// An empty song gives the empty scene build_preview_scene gives.
//
// The beat lines stop at the song's length, where playback stops (D266): the
// last one sits at or before `song_length_ms`. With no length has_song_length
// accepts, they run two measures past the last note.
PreviewScene build_preview_base(const Song& song,
                                std::optional<double> song_length_ms = std::nullopt,
                                const std::vector<size_t>& flam_chords = {});
PreviewScene apply_preview_overlay(PreviewScene base, const Song& song, const Path* path,
                                   int sp_cap = kCloneHeroSpCap,
                                   const core::Rules& rules = core::default_rules(),
                                   const Path* ghost_path = nullptr,
                                   FillDeadlineRule fill_rule = FillDeadlineRule::Ch11);

// Identity of the path an overlay was built from: path_identity, the same
// rule the Paths tab's all-0 dedupe reads. Callers that must notice a changed
// selection compare these keys. A null path (no overlay) gives an empty key.
std::string path_overlay_key(const Path* path);

}  // namespace hydra::app

#endif  // HYDRA_APP_PREVIEW_VIEW_H
