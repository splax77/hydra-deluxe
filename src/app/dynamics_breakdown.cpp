#include "app/dynamics_breakdown.h"

#include <cstring>
#include <stdexcept>

#include "app/analysis.h"  // loader_chart_id
#include "app/display_format.h"
#include "core/model.h"
#include "parse/song.h"

namespace hydra {
namespace app {

// ---- DynamicsBreakdown --------------------------------------------------

const DynamicsCounts& DynamicsBreakdown::row(DynamicsRow r) const {
    return rows[static_cast<size_t>(r)];
}

DynamicsCounts DynamicsBreakdown::pads_total() const {
    DynamicsCounts t;
    for (size_t i = 0; i < rows.size(); ++i)
        if (is_pad_row(static_cast<DynamicsRow>(i))) t += rows[i];
    return t;
}

bool kick_row_counts(DynamicsRow r, bool bass2x) {
    return !dynamics_row_info(r).is2x || bass2x;
}

std::vector<DynamicsRow> dynamics_pad_rows_shown(const DynamicsBreakdown& bd, bool pro) {
    std::vector<DynamicsRow> shown;
    for (size_t i = 0; i < bd.rows.size(); ++i) {
        const auto r = static_cast<DynamicsRow>(i);
        if (!is_pad_row(r)) continue;
        const DynamicsRowInfo& info = dynamics_row_info(r);
        if (!pro && info.cymbal) continue;
        if (info.hidden_when_empty && bd.rows[i].all() == 0) continue;
        shown.push_back(r);
    }
    return shown;
}

DynamicsCounts DynamicsBreakdown::kicks_total(bool bass2x) const {
    DynamicsCounts t;
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto r = static_cast<DynamicsRow>(i);
        if (!is_pad_row(r) && kick_row_counts(r, bass2x)) t += rows[i];
    }
    return t;
}

DynamicsCounts DynamicsBreakdown::played_total(bool bass2x) const {
    DynamicsCounts t = pads_total();
    t += kicks_total(bass2x);
    return t;
}

// ---- the row table --------------------------------------------------------

namespace {

// Every row in DynamicsRow order, each with the notes it holds. Red has no
// cymbal row: a red note always counts as the snare. The no-pad row hides
// on a chart that has no note on no pad.
constexpr DynamicsRowInfo kDynamicsRows[] = {
    {DynamicsRow::RedSnare,     NoteColor::Red,    false, false, false},
    {DynamicsRow::YellowCymbal, NoteColor::Yellow, true,  false, false},
    {DynamicsRow::YellowTom,    NoteColor::Yellow, false, false, false},
    {DynamicsRow::BlueCymbal,   NoteColor::Blue,   true,  false, false},
    {DynamicsRow::BlueTom,      NoteColor::Blue,   false, false, false},
    {DynamicsRow::GreenCymbal,  NoteColor::Green,  true,  false, false},
    {DynamicsRow::GreenTom,     NoteColor::Green,  false, false, false},
    {DynamicsRow::Kick,         NoteColor::Kick,   false, false, false},
    {DynamicsRow::Kick2x,       NoteColor::Kick,   false, true,  false},
    {DynamicsRow::NoPad,        NoteColor::NoPad,  false, false, true},
};
static_assert(std::size(kDynamicsRows) == static_cast<size_t>(DynamicsRow::Count),
              "one table entry per Dynamics row");

constexpr bool rows_in_order() {
    for (size_t i = 0; i < std::size(kDynamicsRows); ++i)
        if (static_cast<size_t>(kDynamicsRows[i].row) != i) return false;
    return true;
}
static_assert(rows_in_order(), "the table lists the rows in DynamicsRow order");

// Does this row hold its lane's notes with the lane flag on (lane_flag)?
constexpr bool row_has_flag(const DynamicsRowInfo& info) {
    return info.cymbal || info.is2x;
}

}  // namespace

const DynamicsRowInfo& dynamics_row_info(DynamicsRow r) {
    return kDynamicsRows[static_cast<size_t>(r)];
}

bool is_pad_row(DynamicsRow r) { return dynamics_row_info(r).color != NoteColor::Kick; }

DynamicsRow dynamics_row_for(const ChordNote& note) {
    // A row is a lane with its flag on or off (lane_flag), or the notes on no
    // pad, which have no flag. A flag the lane cannot carry (a red cymbal, if
    // a chart ever set one) counts as off, so that note still counts as the
    // snare.
    const bool flag = lane_allows_flag(note.colortype) && lane_flag(note);
    for (const DynamicsRowInfo& info : kDynamicsRows)
        if (info.color == note.colortype && row_has_flag(info) == flag) return info.row;
    throw std::logic_error("dynamics_row_for: a note colour with no Dynamics row");
}

// ---- labels -------------------------------------------------------------

ChordNote dynamics_row_note(DynamicsRow r) {
    const DynamicsRowInfo& info = dynamics_row_info(r);
    ChordNote note{info.color};
    if (row_has_flag(info)) set_lane_flag(note);
    return note;
}

std::string dynamics_row_label(DynamicsRow r, bool pro) {
    if (r == DynamicsRow::Count) return std::string();
    return note_label(dynamics_row_note(r), pro);
}

namespace {

struct Kick2xShare {
    int twice;  // the 2x kicks
    int total;  // every kick note, 2x ones included
};

// The kicks every 2x kick sentence reads. Every kick, 2x Bass on or off: the
// share is a fact about the chart.
Kick2xShare kick2x_share(const DynamicsBreakdown& bd) {
    return {bd.row(DynamicsRow::Kick2x).all(), bd.kicks_total(/*bass2x=*/true).all()};
}

}  // namespace

std::string dynamics_kick2x_line(const DynamicsBreakdown& bd) {
    const Kick2xShare s = kick2x_share(bd);
    return "2x kicks: " + group_thousands(s.twice) + " of " +
           counted(s.total, "kick note", "kick notes") + " (" + dynamics_share(s.twice, s.total) +
           ")";
}

std::string dynamics_kick2x_status(bool bass2x) {
    return bass2x ? "counted (2x Bass on)" : "not counted (2x Bass off)";
}

std::string dynamics_kick2x_fact(const DynamicsBreakdown& bd) {
    const Kick2xShare s = kick2x_share(bd);
    if (s.twice == 0) return std::string();
    return counted(s.twice, "2x kick", "2x kicks") + " (" + dynamics_share(s.twice, s.total) + ")";
}

std::string fact_separator_dot() {
    static_assert(sizeof(kFactSeparator) > 3 && kFactSeparator[0] == ' ' &&
                      kFactSeparator[sizeof(kFactSeparator) - 2] == ' ',
                  "kFactSeparator is its dot with one space each side");
    return std::string(kFactSeparator + 1, sizeof(kFactSeparator) - 3);
}

TwoPartLine dynamics_kicks_heading(const DynamicsBreakdown& bd, bool bass2x) {
    TwoPartLine line{dynamics_kick2x_line(bd), ""};
    if (!bass2x) line.tail = fact_separator_dot() + " " + dynamics_kick2x_status(false);
    return line;
}

TwoPartLine dynamics_kick2x_row_label(bool pro, bool bass2x) {
    TwoPartLine label{dynamics_row_label(DynamicsRow::Kick2x, pro), ""};
    if (!bass2x) label.tail = "(not counted)";
    return label;
}

std::string dynamics_share(int part, int total) {
    return total > 0 ? format_percent(part, total, 0) : "0%";
}

DynamicsBreakdown count_dynamics(const Song& song) {
    DynamicsBreakdown bd;
    bd.dynamics_enabled = song.dynamics_enabled;
    if (song.dynamics_late_tag_tick)
        bd.late_tag_ms = static_cast<uint32_t>(song.timecode(*song.dynamics_late_tag_tick).ms());
    bd.marks_before_tag = song.dynamics_marks_before_tag;

    for (const SongTimestamp& ts : song.sequence) {
        for (const ChordNote& note : ts.chord.note_list(false)) {
            DynamicsCounts& c = bd.rows[static_cast<size_t>(dynamics_row_for(note))];
            switch (note.dynamictype) {
                case NoteDynamicType::Ghost:  ++c.ghost;  break;
                case NoteDynamicType::Accent: ++c.accent; break;
                case NoteDynamicType::Normal: ++c.normal; break;
            }
        }
    }
    return bd;
}

// ---- the count's parse ------------------------------------------------------

Song load_dynamics_song(const std::string& notespath, const ChartReading& reading,
                        FillDeadlineRule fills) {
    ChartReading counted = reading;
    counted.bass2x = kDynamicsParseBass2x;
    return load_songpath(notespath, counted, core::default_rules(), fills,
                         loader_chart_id(notespath, counted, fills).text());
}

bool analysis_parse_counts_dynamics(bool bass2x) { return bass2x == kDynamicsParseBass2x; }

DynamicsBreakdown dynamics_for_settings(const std::string& notespath, const ChartReading& reading,
                                        FillDeadlineRule fills, const Song* analysis_song) {
    if (analysis_song && analysis_parse_counts_dynamics(reading.bass2x))
        return count_dynamics(*analysis_song);
    // Whether the 2x kicks change where a shuffled chart's notes land is the
    // shuffle's own question (parse/note_shuffle.h for Clone Hero 1.1,
    // parse/note_shuffle_ch10.h for 1.0), so with 2x Bass off the pad rows
    // come from a parse under the click's own reading, never from the
    // count's 2x-kept one. Neither shuffle moves a kick, so the kick rows
    // still come from the count's own parse.
    const bool pads_differ = reading.noteshuffle && !analysis_parse_counts_dynamics(reading.bass2x);
    ChartReading counted = reading;
    counted.noteshuffle = reading.noteshuffle && !pads_differ;
    DynamicsBreakdown bd = count_dynamics(load_dynamics_song(notespath, counted, fills));
    if (!pads_differ) return bd;
    const DynamicsBreakdown pads = count_dynamics(
        analysis_song ? *analysis_song
                      : load_songpath(notespath, reading, core::default_rules(), fills,
                                      loader_chart_id(notespath, reading, fills).text()));
    for (size_t i = 0; i < bd.rows.size(); ++i)
        if (is_pad_row(static_cast<DynamicsRow>(i))) bd.rows[i] = pads.rows[i];
    return bd;
}

}  // namespace app
}  // namespace hydra
