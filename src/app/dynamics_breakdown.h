// Per-pad ghost/accent/normal note counts for a parsed chart.
//
// count_dynamics walks the Song's sequence once and bins every ChordNote by
// pad, cymbal flag, and dynamic type. ui/dynamics_tab.cpp draws the result;
// this module is pure data, no UI dependency.

#ifndef HYDRA_APP_DYNAMICS_BREAKDOWN_H
#define HYDRA_APP_DYNAMICS_BREAKDOWN_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "parse/chart_reading.h"
#include "parse/song.h"
#include "store/record_store.h"
#include "store/stored_versions.h"

namespace hydra {
namespace app {

struct DynamicsCounts {
    int ghost = 0, accent = 0, normal = 0;
    int all() const { return ghost + accent + normal; }
    // The dynamic notes: ghosts and accents, never normals. The one place
    // they are added; the Dynamics tab's "Dynamic notes" line reads it.
    int dynamic() const { return ghost + accent; }
    bool has_dynamics() const { return dynamic() > 0; }
    // Field-by-field addition: the one sum every total below is built from.
    DynamicsCounts& operator+=(const DynamicsCounts& o) {
        ghost += o.ghost;
        accent += o.accent;
        normal += o.normal;
        return *this;
    }
    // Spelled out rather than defaulted: this project builds as C++17.
    bool operator==(const DynamicsCounts& o) const {
        return ghost == o.ghost && accent == o.accent && normal == o.normal;
    }
    bool operator!=(const DynamicsCounts& o) const { return !(*this == o); }
};

enum class DynamicsRow {
    RedSnare,
    YellowCymbal,
    YellowTom,
    BlueCymbal,
    BlueTom,
    GreenCymbal,
    GreenTom,
    Kick,
    Kick2x,
    // The notes on no pad (NoteColor::NoPad), which only Clone Hero 1.0's
    // Note Shuffle leaves (core/model.h). It sits in the Pads table, last.
    NoPad,
    Count
};

// What one Dynamics row holds: the notes of one lane, cymbal or not, 2x kick
// or not, or the notes on no pad. One table in dynamics_breakdown.cpp lists
// every row, and every question about a row reads it: which row a note counts
// in, the row's name, its dot colour, whether it hides with Pro Drums off and
// whether it hides while it holds no note.
struct DynamicsRowInfo {
    DynamicsRow row;
    NoteColor color;
    bool cymbal;             // a cymbal row: hidden when Pro Drums is off
    bool is2x;               // the 2x kick row
    bool hidden_when_empty;  // shown only on a chart that has such notes
};

// The table entry for row `r`. `r` must be a real row, not Count.
const DynamicsRowInfo& dynamics_row_info(DynamicsRow r);

// Whether row `r` is a pad row, read from its table entry: the one answer to
// which rows the Pads table may list and pads_total() sums. The no-pad row is
// one, so the Totals count its notes. `r` must be a real row, not Count.
bool is_pad_row(DynamicsRow r);

// The row a note is counted in.
DynamicsRow dynamics_row_for(const ChordNote& note);

// The note row `r` holds, built from its table entry: its lane, a cymbal flag
// for a cymbal row and the 2x flag for the 2x kick row. `r` must be a real
// row, not Count.
ChordNote dynamics_row_note(DynamicsRow r);

struct DynamicsBreakdown {
    std::array<DynamicsCounts, static_cast<size_t>(DynamicsRow::Count)> rows{};
    bool dynamics_enabled = false;
    // A late .mid dynamics tag (finding 64): its time in chart ms, and how
    // many marked notes came before it. nullopt and 0 when the tag came first
    // or there is none. The time is kept in ms so the Dynamics tab can show
    // it as m:ss without a tempo map.
    std::optional<uint32_t> late_tag_ms;
    int marks_before_tag = 0;

    // Every field. Spelled out rather than defaulted: this project builds as
    // C++17.
    bool operator==(const DynamicsBreakdown& o) const {
        return rows == o.rows && dynamics_enabled == o.dynamics_enabled &&
               late_tag_ms == o.late_tag_ms && marks_before_tag == o.marks_before_tag;
    }
    bool operator!=(const DynamicsBreakdown& o) const { return !(*this == o); }

    const DynamicsCounts& row(DynamicsRow r) const;
    DynamicsCounts pads_total() const;
    // The kick notes that count under this 2x Bass setting: the Kick row,
    // plus the 2x kick row when 2x Bass is on. The one answer to "which kicks
    // count" (finding 12): "All kicks" and Totals both read it.
    // Built from kick_row_counts, row by row.
    DynamicsCounts kicks_total(bool bass2x) const;
    // Every note that counts: pads_total() plus kicks_total(bass2x).
    DynamicsCounts played_total(bool bass2x) const;
};

// Whether kick row `r` (Kick or Kick2x) counts under this 2x Bass setting:
// the one answer kicks_total sums and the Kicks table fades by. `r` must be
// a kick row (not is_pad_row, not Count).
bool kick_row_counts(DynamicsRow r, bool bass2x);

// The rows the Dynamics tab's Pads table lists, in DynamicsRow order: every
// pad row (is_pad_row), less a cymbal row with Pro Drums off (`pro` false)
// and a row its table entry hides while `bd` holds no note in it. The one
// answer to which pad rows show.
std::vector<DynamicsRow> dynamics_pad_rows_shown(const DynamicsBreakdown& bd, bool pro);

// A line drawn in two parts, so the UI can colour each: `lead`, then `tail`
// one space after it. whole() is the line as it reads, the one place the two
// parts are joined. `tail` is empty when the line has no second part. The
// parts never start or end with a space: the UI leaves the gap, so the text
// a test reads off the screen carries one space, not two.
struct TwoPartLine {
    std::string lead, tail;
    std::string whole() const { return tail.empty() ? lead : lead + " " + tail; }
};

// The dot of kFactSeparator (app/display_format.h) without the space each
// side, for a line drawn in parts (TwoPartLine).
std::string fact_separator_dot();

// A row's name in the Dynamics tab, from note_label (core/model.h), the one
// name of a drum note: "Red snare", "Yellow cymbal", "2x kick", and "Red" or
// "Yellow" for a pad with Pro Drums off.
std::string dynamics_row_label(DynamicsRow r, bool pro);

// The Dynamics tab's 2x kick line: how many of the chart's kick notes are 2x,
// counted or not, as "2x kicks: 300 of 2,000 kick notes (15%)". The noun is
// counted from the total, so one kick reads "1 of 1 kick note". With no
// kicks the percent reads 0%.
std::string dynamics_kick2x_line(const DynamicsBreakdown& bd);

// Whether 2x kicks count under this 2x Bass setting, as "counted (2x Bass on)"
// or "not counted (2x Bass off)". The one home of those words.
std::string dynamics_kick2x_status(bool bass2x);

// The song header's 2x kick fact, as "37 2x kicks (8%)", from the same kicks
// dynamics_kick2x_line reads. Empty when the chart has no 2x kicks, so the
// header then shows nothing extra.
std::string dynamics_kick2x_fact(const DynamicsBreakdown& bd);

// The Dynamics tab's Kicks line. Its lead is dynamics_kick2x_line. With 2x
// Bass off its tail is the fact dot and the dynamics_kick2x_status of 2x Bass
// off; with it on there is no tail.
TwoPartLine dynamics_kicks_heading(const DynamicsBreakdown& bd, bool bass2x);

// The 2x kick row's name in the Kicks table. Its lead is dynamics_row_label's;
// with 2x Bass off its tail is "(not counted)", and with it on there is none.
TwoPartLine dynamics_kick2x_row_label(bool pro, bool bass2x);

// The Dynamics tab's whole-number share of a count, as "15%". A total of 0
// reads "0%": the tab shows every line even for a chart with nothing to count.
std::string dynamics_share(int part, int total);

DynamicsBreakdown count_dynamics(const Song& song);

// ---- the count's parse, in one place --------------------------------------

// The Dynamics tab's background count always parses with 2x kicks kept, so
// the "2x kick" row is known even while the "2x Bass" box is off. The parser
// reads only the parsed difficulty's own 2x kicks (D20), so below Expert this
// row never holds Expert's.
constexpr bool kDynamicsParseBass2x = true;

// The Dynamics count's own parse of a chart as `reading` (ChartReading, in
// parse/chart_reading.h), with the parser's default rules and no notes check,
// so a difficulty with no charting counts as all zero. The reading's 2x Bass
// is overridden: the parse always uses kDynamicsParseBass2x. Its Note Shuffle
// switch is the same one the analysis reads (D104 item 1): a shuffled note
// keeps its ghost or accent but can land on another pad, or on no pad under
// Clone Hero 1.0's shuffle (the no-pad row). `fills` is the run's
// fill rule, the one its analysis parses under (core/fill_rule.h's
// fill_rule_for), because the chart reader's chords can depend on it.
Song load_dynamics_song(const std::string& notespath, const ChartReading& reading,
                        FillDeadlineRule fills);

// Whether a song an analysis parsed with `bass2x`, at the count's own
// difficulty, pro, Note Shuffle switch and fill rule, counts exactly as
// load_dynamics_song's would, so the count can reuse it. The rules never
// change the count (pinned in test_dynamics_breakdown), so only the 2x kicks
// decide.
bool analysis_parse_counts_dynamics(bool bass2x);

// The Dynamics tab's count for a chart under the click's settings: the one
// owner of which parse each row reads. `analysis_song` is the song the
// click's analysis parsed under the same settings, or null when it has none.
// Pad rows follow the shuffle the analysis saw; kick rows always come from
// the count's own parse, so the 2x kick row is known with 2x Bass off.
// `reading` is the click's ChartReading (parse/chart_reading.h), and `fills`
// the fill rule its analysis ran under; every parse here reads under both.
DynamicsBreakdown dynamics_for_settings(const std::string& notespath, const ChartReading& reading,
                                        FillDeadlineRule fills, const Song* analysis_song);

}  // namespace app
}  // namespace hydra

#endif  // HYDRA_APP_DYNAMICS_BREAKDOWN_H
