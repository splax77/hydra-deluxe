// Path view-model — the derived strings and flags the Song Details screen
// renders, built here so the derivation is testable without an ImGui frame.
//
// Every string below is exactly what the Paths tab shows; the view layer
// (ui/paths_tab.cpp) only lays these out. Resolve the display facts once,
// render dumb.
//

#ifndef HYDRA_APP_PATH_VIEW_H
#define HYDRA_APP_PATH_VIEW_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "app/config.h"  // GameMode
#include "core/model.h"
#include "core/note_window.h"  // ChordTimes
#include "core/rules.h"
#include "core/song.h"  // Song, for chart_counts
#include "core/squeeze_rating.h"
#include "core/timing.h"
#include "store/record_store.h"

namespace hydra::app {

// Where an effective figure sits inside a longer text: the piece eff_suffix
// (path_view.cpp) appended, its leading space included, as a start and a
// length in bytes. Empty when the text carries no effective figure. The code
// that appends the figure records the span, so nothing works the text out a
// second time.
struct TextSpan {
    size_t start = 0;
    size_t length = 0;
    bool empty() const { return length == 0; }
};

// One display line plus whether it renders warning-colored.
struct TextLine {
    std::string text;
    bool warn = false;
    TextSpan eff;  // where `text` holds its "(eff. ...)"; empty when it holds none
};

// ---- inks: which colour each piece of a text is drawn in --------------------

// The colour a piece of text is drawn in, named by what it means. The drawing
// maps each name to a colour in one place; the view decides which name a
// piece gets.
enum class Ink {
    Plain,      // the text colour already in force
    Warning,    // the warning colour: the piece shows a cost or a bug
    Effective,  // an effective figure, drawn gray
};

// One piece of text and the ink it is drawn in.
struct InkRun {
    std::string text;
    Ink ink = Ink::Plain;
};

// The pieces to draw for `text`, whose effective figure sits at `eff`.
// With `effective_figures` off: the text with the span left out, in one or two
// runs of `around` ink. With it on: the whole text, the span's piece in
// Effective ink and the pieces around it in `around` ink. A text with an
// empty span is one run of `around` ink either way. The one owner of how a
// text is cut at its span; sentence_runs and rating_runs call it.
std::vector<InkRun> effective_runs(const std::string& text, TextSpan eff, Ink around,
                                   bool effective_figures);

// ---- one measure format ------------------------------------------------------

// The first measure in format_measure's form, for a screen with no timing.
std::string first_measure_label();

// ---- multiplier squeezes ---------------------------------------------------

struct MultSqueezeView {
    std::string label;  // "3x   (+50 pts):   [Red - ...]"
    std::string howto;
    int gain = 0;  // MultSqueeze::gain()
};
std::vector<MultSqueezeView> build_multsqueezes(const HydraRecord& record);

// Beside the "Multiplier squeeze" fold: "none", "+15" for one squeeze, or
// "3 · +45" (how many, then their total) for several.
std::string multsqueeze_summary(const std::vector<MultSqueezeView>& squeezes);

// ---- activations -----------------------------------------------------------

struct BackendRowView {
    std::string timing;   // "%.1f" raw offset
    std::string tooltip;  // effective-ms explanation; empty when none
    std::string chord;
    std::string points;   // what the engine paid for the row; 0 when uncounted
    std::string rating;   // summarystr + " (eff. ...)" + " <-- squeezed out", then " (-N)" if counted
    TextSpan rating_eff;  // where `rating` holds its " (eff. ...)"; empty when it holds none
    bool warn = false;    // a squeezed-out row the engine counts (it costs points)
};

// The pieces of a backend row's Rating cell, for the Effective figures switch
// (PathsTabUi::effective_figures). The pieces around the figure are Warning
// ink on a row that costs points (BackendRowView::warn), Plain ink otherwise.
std::vector<InkRun> rating_runs(const BackendRowView& row, bool effective_figures);

// The hover note over a backend row's Timing cell: the row's tooltip when the
// Effective figures switch is on, empty (no note) when it is off.
std::string timing_hover_note(const BackendRowView& row, bool effective_figures);

// The Dynamic Hit Window tag a badge carries: its timing's
// WindowRowView::tag and is_short.
struct BadgeTag {
    std::string text;
    bool is_short = false;
};

// One timing badge on an activation row (activation_badges).
struct ActivationBadge {
    std::string text;
    bool warn = false;
    // The tag of this badge's own Dynamic Hit Window row, drawn under the
    // badge. build_activations pairs each badge with its row; unset when the
    // timing has no row, and always unset from activation_badges alone.
    std::optional<BadgeTag> tag;
};

// The label every Dynamic Hit Window row starts with.
inline constexpr const char* kDynamicHitWindowLabel = "Dynamic Hit Window:";
// The label of the line under a squeeze's Dynamic Hit Window row that shows
// the frontend's window after the multiplier (WindowRowView::effective).
inline constexpr const char* kEffectiveLabel = "Effective:";

// One Dynamic Hit Window row: the game's own windows for the notes a timing
// involves, beside Hydra's fixed one (core/note_window.h owns the numbers and
// each note's word, role_word). The view draws kDynamicHitWindowLabel, then
// each end; `tag` is drawn under the timing's badge (ActivationBadge::tag).
struct WindowFigure {
    std::string word;    // role_word of the end; empty on an early fill's one end
    std::string figure;  // that note's window side: "77.9 ms"
    std::string chord;   // that note's chord, Chord::notationstr: "[K   G]"
};

struct WindowRowView {
    // "frontend 77.9 ms [K   G]   backend 72.0 ms [ R B ]" for a squeeze;
    // "82.9 ms [K   G]", one end with no word, for an early fill. Built from
    // `figures`.
    std::string windows;
    // The ends in WindowEnds' order (the frontend first), split so the
    // drawing can colour each word, figure and chord apart.
    std::vector<WindowFigure> figures;
    std::string tag;      // "65.9 ms short" or "5.4 ms safe", never a minus sign
    bool is_short = false;  // WindowEnds::is_short: the windows cannot cover the timing
    // The line under the row, drawn after kEffectiveLabel: the frontend's
    // window after the multiplier its safe sum used
    // (WindowEnds::frontend_effective_ms), word "frontend", figure
    // "29.6 ms", no chord. Set exactly when that multiplier is shown
    // (PricedScale::shown); unset on an early fill's row, which has none.
    std::optional<WindowFigure> effective;
    // The note under the row when the overlap check failed
    // (WindowEnds::overlap_failed), in Warning ink: kOverlapFailureNote, then
    // the chord the check recorded (WindowEnds::overlap_chord), named by its
    // Chord::notationstr and its format_measure place. Unset on every other
    // row.
    std::optional<InkRun> overlap_note;
};

// The words the overlap note (WindowRowView::overlap_note) starts with, taken
// from the user's own words for a squeeze the overlap check marks short.
inline constexpr const char* kOverlapFailureNote = "Short by the overlap failure:";

// The number an activation shows on screen, from its `position` (from 0) in a
// path's activations. Every screen, tool line and test that names an
// activation by number asks this, so the screen and the files never count
// apart (files keep the position).
int activation_number(size_t position);

// One activation as the Paths tab lists it: a one-line row, and what the row
// shows when it is opened.
struct ActivationRowView {
    // The row.
    int number = 0;              // activation_number of its place; the row's ##act<number> id
    std::string notation;        // Activation::notationstr(), e.g. "3-"
    std::string measure;         // format_measure of the activation, e.g. "m32.1.0"
    int sp_bars = 0;             // bars banked when you activate
    // Activation::sp_meter in the game's word: "3 bars" / "1 bar" in Clone
    // Hero, "3 phrases" / "1 phrase" in Stage Tour.
    std::string bars;
    // activation_badges(), each with its window row's tag; empty = no badge.
    std::vector<ActivationBadge> badges;
    bool difficult = false;      // Activation::is_difficult(): the timeline mark warn-coloured
    // Where the activation falls in the song, 0..1: its onset over the song's
    // length. Unset when the caller passed no timing or no length.
    std::optional<double> song_fraction;

    // The opened row.
    std::string chord;           // Chord::rowstr(pro_drums), e.g. "[Kick - Green cymbal]"
    std::string early_fill;      // "Early fill: " + format_ms(positive = early); empty when not E-critical
    std::vector<TextLine> squeeze_sentences;  // one per SqIn/SqOut, see squeeze_sentences()
    // The Dynamic Hit Window rows, which build_activations decides to show.
    // squeeze_windows runs entry for entry with squeeze_sentences; an unset
    // entry, or an unset early_fill_window, draws nothing.
    std::vector<std::optional<WindowRowView>> squeeze_windows;
    std::optional<WindowRowView> early_fill_window;
    // The early fill line's warning border: the early fill entry of
    // Activation::badge_timings is difficult. False when the line is empty.
    bool early_fill_warn = false;
    // The transfer-scale lines. sqin_scale_warning names the SqIns' SP ends
    // and shows first; it is empty when no SqIn's scale prints differently
    // from the SP end's. scale_warning names the SP end; it is empty when the
    // scales are known and no side a row or squeeze reads there is scaled.
    // When the scales are unknown, scale_warning holds the guard instead
    // (scale_unknown).
    std::string sqin_scale_warning;
    std::string scale_warning;
    // The record stored no transfer scale for this activation: scale_warning
    // is the "Transfer scale unknown." guard, a sign of a bug, not a scale
    // line. Set by the branch that writes the guard.
    bool scale_unknown = false;
    std::string overfill_warning;  // cap-clamped anchor prose; empty when not clamped
    // The hover hints beside the scale lines and the overfill line, in the
    // record's mode's words (transfer_scale_hint, overfill_hint).
    std::string scale_hint;
    std::string overfill_hint;
    // "3 notes near the SP end": every stored row, with the hidden part after
    // it when the backend limit hides some. Written by build_activations.
    std::string backends_label;
    std::vector<BackendRowView> backends;  // the rows the backend limit leaves shown
    // What the backend limit hid, worded by build_activations from the loop
    // that hides the rows; the fold prints it in place of "None." or under
    // the table. Empty when nothing is hidden.
    std::string backends_hidden_line;
};

// What the analysed chart offers at the reading it was analysed with:
// Song::fill_count and Song::sp_phrase_count of that song (chart_counts).
// The view job carries them out beside the record (ViewedSong::chart_counts).
struct ChartCounts {
    int fills = 0;
    int sp_phrases = 0;

    bool operator==(const ChartCounts& o) const {
        return fills == o.fills && sp_phrases == o.sp_phrases;
    }
    bool operator!=(const ChartCounts& o) const { return !(*this == o); }
};

// The one place a song's counts are read into a ChartCounts.
ChartCounts chart_counts(const Song& song);

// What Stage Tour's Activations line says about the chart, in `game`'s
// meter name (power_name): "11 fills, 13 Stage Power phrases in the chart",
// each noun singular for a count of 1 (counted).
std::string chart_counts_text(const ChartCounts& counts, GameMode game);

struct ActivationsView {
    std::vector<ActivationRowView> acts;
    // Beside the "Activations" heading: "3 · no SP left over". In Stage Tour,
    // then chart_counts_text when the chart's counts are given:
    // "3 · no SP left over · 11 fills, 13 Stage Power phrases in the chart".
    // Empty when the path has no activations.
    std::string summary;
    // The timeline's two labels, measure_label of the song's first tick and
    // of the tick its length falls on ("m1" and "m96"). Both empty when there
    // is no timeline (no timing or no length).
    std::string timeline_start;
    std::string timeline_end;
};

// `timing` may be null: the record's own transfer scales are used
// (see rate_activation).
// `backend_limit_ms` hides backend rows beyond +/- that many ms, squeezed-out
// rows excepted; nullopt (the default) shows every stored row.
// `song_length_ms` is the song's length (app::analysis_song_length);
// with it and a `timing`, every row gets its song_fraction and the view its
// timeline_end. With none there is no timeline.
// `pro_drums` is the Pro Drums setting the record was analyzed with; the
// chord rows name their notes in its words (note_label).
// `chords` is the analysed song's chord_times; each Dynamic Hit Window row
// reads its notes from them (core::squeeze_window_ends,
// core::early_fill_window_end).
// `game` is the mode the record was analyzed in; its table (game_rules) says
// whether rows hold an early fill (has_early_fill) and Dynamic Hit Window rows
// (has_per_note_window), and its names word the rows.
// `chart` is the analysed chart's counts; Stage Tour's summary prints them,
// Clone Hero's does not read them.
ActivationsView build_activations(const Path& path, const HydraRecord& record,
                                  const SongTiming* timing, const ChordTimes& chords,
                                  std::optional<double> backend_limit_ms = std::nullopt,
                                  const core::Rules& rules = core::default_rules(),
                                  std::optional<double> song_length_ms = std::nullopt,
                                  bool pro_drums = true,
                                  GameMode game = GameMode::CloneHero,
                                  std::optional<ChartCounts> chart = std::nullopt);

// The badges on an activation row: one per Activation::badge_timings() entry,
// in its order, each worded with its ms as format_ms writes it (D265):
// "squeeze out 163.0 ms", "squeeze in 12.6 ms", "early fill 30.0 ms".
// Each is warn-coloured by its own
// ActivationTiming::difficult. Empty when the activation has no timing.
// No badge here has a tag; build_activations adds them.
std::vector<ActivationBadge> activation_badges(const Activation& act);

// The longest text one activation badge can hold, for laying out a row that
// must fit any badge. path_view.cpp says why it is the longest.
std::string longest_activation_badge();

// One plain sentence per SqIn/SqOut of `act`, in its order, warn-coloured when
// that squeeze is difficult. `squeezed_out` is the backend row the rating
// flagged as the squeezed-out note (nullptr when the record names none); it
// supplies the SqOut's chord. `note_effective_ms` is
// ActivationRating::note_effective_ms: a SqIn's sentence prints its figure as
// "(eff. N ms)" after the timing; a SqOut's figure is on its backend row.
// Each sentence's TextLine::eff is where its "(eff. N ms)" sits; empty on a
// SqOut and on a SqIn the rating gave no figure.
// `game` picks the meter's name in each sentence (power_name, power_short).
std::vector<TextLine> squeeze_sentences(const Activation& act,
                                        const BackendRating* squeezed_out,
                                        const std::vector<std::optional<double>>& note_effective_ms,
                                        GameMode game = GameMode::CloneHero);

// The meter's name in a mode's words, read from its table
// (GameRules::power_name, GameRules::power_short): "Star Power" in Clone
// Hero, "Stage Power" in Stage Tour. power_short is the form an opened row,
// the path report and its export write where Clone Hero writes "SP"; Stage
// Tour spells its name out.
std::string power_name(GameMode game);
std::string power_short(GameMode game);

// The pieces of a squeeze sentence, for the Effective figures switch
// (PathsTabUi::effective_figures). The pieces around the figure are Plain
// ink: a difficult squeeze (TextLine::warn) colours its box's border, not its
// words.
std::vector<InkRun> sentence_runs(const TextLine& sentence, bool effective_figures);

// The lines drawn under an activation's boxes, in order, one run per line.
// Unknown scales (ActivationRowView::scale_unknown): the guard, in Warning ink,
// whatever the switch says. Otherwise, with the Effective figures switch on,
// each non-empty scale line, the SqIn's first, in Effective ink; with it off,
// none.
std::vector<InkRun> scale_lines(const ActivationRowView& row, bool effective_figures);

// The hover hint shown next to a scale warning, in Clone Hero's words.
extern const char* const kTransferScaleHint;

// The hover hint shown next to an overfill (cap-clamped) warning, in Clone
// Hero's words.
extern const char* const kOverfillHint;

// The two hover hints in `game`'s words, one sentence each for both games,
// naming the meter by power_name and power_short. Under Clone Hero's names
// they read as the constants above.
// build_activations copies them onto each row (ActivationRowView::scale_hint,
// overfill_hint).
std::string transfer_scale_hint(GameMode game);
std::string overfill_hint(GameMode game);

// ---- score breakdown -------------------------------------------------------

// One line per row of `game`'s breakdown, leading '\n's included: they are
// the only separators between the groups of lines. One list for both games,
// in three groups: the average multiplier (Path::avg_mult under `game`); the
// notes, the streak bonus in the game's word (GameRules::streak_word), the
// meter's points in its name (power_name), the solo bonus, and the accent and
// ghost rows where marks change a note's pay (dynamics_change_pay); then the
// total.
std::vector<std::string> build_score_breakdown(const Path& path,
                                               GameMode game = GameMode::CloneHero);

// ---- Stage Tour's base score line --------------------------------------------

// The Stars tab's base score line in Stage Tour, in its approved mockup's
// words: "Base score: 63,150 (1,263 lanes × 50, Pro Drums Expert)". The base
// score is Path::chart_base_score, the lanes Path::notecount, the price
// kNoteBasePoints (Stage Tour pays every lane that: kStageTourRules in
// core/game_rules.cpp), the instrument drums_name and the difficulty
// difficulty_name, both of `reading`, the reading the record was analysed with.
std::string stage_tour_base_score_line(const Path& path, const ChartReading& reading);

// ---- path list -------------------------------------------------------------

struct PathGroupView {
    std::string score_label;  // comma-grouped score heading
    std::vector<const Path*> paths;
};

struct PathListView {
    // Groups in traversal order.
    std::vector<PathGroupView> groups;

    // The all-0 section: the all-0 paths the generated list does not already
    // contain (path_identity); a duplicate hides only itself (D51 call 4b).
    // Shown when any survive.
    bool show_allzero = false;
    std::string allzero_label;  // the first survivor's score
    std::vector<const Path*> allzero;
};
// Pointers into `record`; valid until the record is modified or moved.
PathListView build_path_list(const HydraRecord& record);

// ---- the path list as buttons (the Paths tab and the Preview's list) --------

// What every list calls the best all-0 path: the Paths tab's heading over its
// section, the Path Builder's left-list row and the Preview picker's all-0 item.
inline constexpr const char* kBestAllZeroLabel = "Best all-0 path";

// One path as a button in the list.
struct PathButtonView {
    enum class Group { Optimal, Within, AllZero };
    const Path* path = nullptr;
    Group group = Group::Optimal;
    std::string notation;   // Path::pathstring(), "3- 1 2"
    // The fold this button sits in: its score, "378,315", and how many paths
    // share that score, "2 paths". Both empty on the all-0 path, which has
    // no fold.
    std::string fold;
    std::string fold_count;
    // The text on the button: the notation inside a fold (the fold shows the
    // score), "375,955 · 0 0 0 0" on the all-0 path.
    std::string title;
    // The score and the notation on one line, "378,175 · 0 4 1": how Stage
    // Tour's Within group draws a path, with no fold. Empty on the all-0 path.
    std::string score_line;
    // Beside the title: this path's own hardest squeeze or fill, "163.0 ms",
    // empty when the path needs no timing.
    std::string timing;
    bool timing_warn = false;  // Path::is_difficult()
    // The line under the title: "2,360 below optimal" on the all-0 path;
    // on every path of a record whose cap is below kSpActivationBars
    // (core/timing.h), the all-0 path included, "A 1-bar cap can never
    // activate Star Power."; else empty.
    std::string detail;
};

struct PathButtonsView {
    // In drawn order; a button's index is its ##path<i> id. Optimal first
    // (every path tied at the best score), then the rest of the generated
    // list, then the all-0 path when build_path_list shows it. Optimal and
    // Within buttons come in runs of one score each, one fold per run.
    std::vector<PathButtonView> buttons;
    // The heading over the Within group: "Within 2 scores", "Within 1 score",
    // "Within 5,000 points".
    std::string within_label;
};

// Pointers into `record`, like build_path_list's. The viewed record is always
// the one stored under the current Score range (records are keyed by it), so
// the caller passes the current Settings::depth_mode and depth_value; the
// int is read through Settings::search_depth_mode.
PathButtonsView build_path_buttons(const HydraRecord& record, int depth_mode, int depth_value);

// The ImGui id of one item in the Preview's path picker: its shown `label`,
// then "##" and its place in build_path_buttons' list. The suffix keeps two
// paths with the same notation apart. The Preview picker and its GUI test
// both build ids here, so a test finds the item the tab drew.
inline std::string path_item_id(const std::string& label, size_t index) {
    return label + "##" + std::to_string(index);
}

// What the Paths tab has unfolded, and a pending "Show in Preview". Kept on
// AppState through PathsTabCache::ui(), so it dies with the app state.
struct PathsTabUi {
    std::vector<char> act_open;       // one per activation row; char, not vector<bool>
    std::vector<char> backends_open;  // one per activation row
    // The Multiplier squeeze and Score breakdown folds. They start open, and
    // reset() leaves them alone, so they keep the user's last choice from path
    // to path and from song to song while the app runs.
    bool mult_open = true;
    bool breakdown_open = true;
    // The Effective figures switch: whether the Activations list draws its
    // effective figures (effective_runs, scale_lines, timing_hover_note read
    // it). Off at the start; reset() leaves it alone like the folds above.
    // It only chooses what is drawn, so the details cache does not rebuild
    // on it.
    bool effective_figures = false;
    // The 0-based activation "Show in Preview" asked for, until the Preview
    // tab has moved its playhead there.
    std::optional<size_t> preview_jump;

    // A fresh path: `rows` rows, every row closed and every backend table
    // open, so a row the user opens shows its table at once.
    void reset(size_t rows);
    // Every row open; false when there are no rows.
    bool all_open() const;
    // Expand all / Collapse all.
    void set_all(bool open);
    // A click on row i: an open row closes; a closed row opens and every
    // other row closes. Past the end: nothing.
    void click_row(size_t i);
};

// ---- the Paths tab's views, kept between frames -----------------------------

// The Paths tab's views, built once and kept until what they show changes.
// Each view here is rebuilt only when its inputs move: the record (by its
// generation number), the selected path, or the display settings it reads.
// The rules are left out of the key because they only change when Hydra
// restarts.
// Pointers inside point into the record, like build_path_list's.
class PathsTabCache {
public:
    struct Details {
        std::vector<MultSqueezeView> squeezes;
        ActivationsView activations;
        std::vector<std::string> breakdown;
    };

    // The selected path's squeezes, activations and score breakdown, in
    // `game`'s words. `chart` is build_activations'. A new path or record
    // also resets ui() for it; a display setting does not.
    const Details& details(const Path& path, const HydraRecord& record, int record_generation,
                           const SongTiming* timing, const ChordTimes& chords,
                           std::optional<double> backend_limit_ms, const core::Rules& rules,
                           std::optional<double> song_length_ms = std::nullopt,
                           bool pro_drums = true, GameMode game = GameMode::CloneHero,
                           std::optional<ChartCounts> chart = std::nullopt);
    // The path list as buttons, rebuilt when the record or the score range moves.
    const PathButtonsView& buttons(const HydraRecord& record, int record_generation,
                                   int depth_mode, int depth_value);
    // What the Paths tab has unfolded (see PathsTabUi).
    PathsTabUi& ui() { return ui_; }
    const PathsTabUi& ui() const { return ui_; }

    // The details details() last built, as the tab drew them; null before
    // the first. For tests.
    const Details* built_details() const { return details_builds_ > 0 ? &details_ : nullptr; }
    // How many times each view was built; for tests.
    int details_builds() const { return details_builds_; }
    int buttons_builds() const { return buttons_builds_; }

private:
    int details_generation_ = -1;
    const Path* details_path_ = nullptr;
    std::optional<double> details_backend_limit_ms_;
    std::optional<double> details_song_length_ms_;
    bool details_pro_drums_ = true;
    GameMode details_game_ = GameMode::CloneHero;
    const ChordTimes* details_chords_ = nullptr;
    std::optional<ChartCounts> details_chart_;
    Details details_;
    int details_builds_ = 0;

    int buttons_generation_ = -1;
    int buttons_depth_mode_ = -1;
    int buttons_depth_value_ = -1;
    PathButtonsView buttons_;
    int buttons_builds_ = 0;

    PathsTabUi ui_;
};

}  // namespace hydra::app

#endif  // HYDRA_APP_PATH_VIEW_H
