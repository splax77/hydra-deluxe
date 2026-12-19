// The Song class: a parsed chart's tick-ordered sequence of SongTimestamps (a
// Timecode + Chord + solo/SP/fill flags), plus the tempo and meter maps, and
// the small record types it holds. The readers that build one from a file
// (the load_songpath_* functions) live in parse/song.h, which includes this.

#ifndef HYDRA_CORE_SONG_H
#define HYDRA_CORE_SONG_H

#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/fill_rule.h"  // FillDeadlineRule
#include "core/game_rules.h"
#include "core/model.h"
#include "core/rules.h"
#include "core/timing.h"

namespace hydra {

// A timecode paired with a chord and gameplay modifiers.
struct SongTimestamp {
    SongTimestamp() = default;
    SongTimestamp(Timecode at, Chord notes) : timecode(at), chord(std::move(notes)) {}

    Timecode timecode;
    Chord chord;
    bool flag_solo = false;
    std::optional<int64_t> activation_length;
    // On the note that ends an SP phrase (ends_sp_phrase()), the tick the phrase
    // began at. The parser otherwise discards the phrase start once the end
    // flag is set; the Preview needs the whole span to shade the phrase, so it
    // is kept here. nullopt on every other note. Not part of the search or the
    // stored record — a display-only addition.
    std::optional<int64_t> sp_phrase_start;

    bool has_activation() const { return activation_length.has_value(); }

    // Whether this chord ends an SP phrase, so hitting it awards the phrase.
    // Which chord that is: close_sp_phrase in parse/song.cpp.
    bool ends_sp_phrase() const { return flag_sp_; }
    // Marks this chord as the end of the SP phrase that began at `start_tick`:
    // the end flag and the phrase start, written together.
    void mark_sp_phrase_end(int64_t start_tick) {
        flag_sp_ = true;
        sp_phrase_start = start_tick;
    }
    // Takes the phrase's award off this chord, so it ends no phrase: the end
    // flag and the phrase start, cleared together. Its one caller is the
    // loader's cancelled-phrase step (Song::cancelled_sp_phrases).
    void cancel_sp_phrase_end() {
        flag_sp_ = false;
        sp_phrase_start.reset();
    }

private:
    bool flag_sp_ = false;
};

// The chords either side of a tick, and the one a fill takes there. Each is
// an index into the chord sequence, or nullopt when there is none.
struct ChordsAround {
    std::optional<size_t> before;  // the last chord at or before the tick
    std::optional<size_t> after;   // the first chord after the tick
    std::optional<size_t> pick;    // the nearer of the two, a tie going to `after`
};

// The one owner of "which chord is nearest this tick", a tie going to the
// later chord. It is Clone Hero's own search (docs/clone-hero/code/4045/
// fill_generator.cs, section F4, the tie at line 164). `sequence` must be in
// tick order, as both parsers emit it. A caller with a range drops the chord
// before the tick when it sits earlier than `earliest`, and the chord after
// it when it sits later than `latest`; the pick is made from what is left.
// A caller that searches on from a chord, as Clone Hero 1.0's generator does,
// passes its index as `search_from`: no chord before that index is `after`.
ChordsAround chords_around(const std::vector<SongTimestamp>& sequence, int64_t tick,
                           int64_t earliest = (std::numeric_limits<int64_t>::min)(),
                           int64_t latest = (std::numeric_limits<int64_t>::max)(),
                           size_t search_from = 0);

// A practice section ("Verse 2B", "Chorus 1"), from the chart's own section
// markers. Display only: nothing in the search or the stored record reads these.
struct SongSection {
    int64_t tick = 0;
    std::string name;
};

// One solo section: first and last positions (both inclusive) into
// Song::sequence. What makes a section: find_solo_sections in parse/song.cpp.
struct SoloSection {
    size_t first = 0;
    size_t last = 0;
};

// One drum lane: the coloured strip the game shows down one pad column (a
// single lane) or two (a double lane) during a roll or trill. It runs from
// start_tick to end_tick. A Clone Hero lane ends before end_tick; a Stage
// Tour lane's end_tick is the last tick a chord inside the roll can sit on,
// so the span includes it (read_stagetour_chart sets it so, and
// light_drum_lanes reads each game's span). `pads` holds the colour columns it
// lights, in red-to-green order; which ones is light_drum_lanes's rule in
// parse/song.cpp, chosen by the song's game (GameRules::drum_lane_pick).
// Display only: nothing in the search or the stored record reads it.
struct DrumLane {
    int64_t start_tick = 0;
    int64_t end_tick = 0;
    bool double_lane = false;
    std::vector<NoteColor> pads;
};

// A Star Power phrase that gives no Star Power because Clone Hero 1.0's Note
// Shuffle left a note of it on no pad: the note is missed, and the miss strips
// the phrase (SP-56 and SP-57 on docs/clone-hero/05-star-power.md). Which
// phrases these are is the loader's cancelled-phrase step in parse/song.cpp.
// `start_tick` is the tick the phrase began at, as
// SongTimestamp::sp_phrase_start held it. `last` is the index in
// Song::sequence of the phrase's last chord, the one that would have awarded
// it. `first_stripped` is the index of the first chord the strip takes the
// phrase off: the chords of the phrase before it keep their Star Power look,
// and it and every later chord of the phrase through `last` lose it.
struct CancelledSpPhrase {
    int64_t start_tick = 0;
    size_t last = 0;
    size_t first_stripped = 0;
};

// The order one chord's notes were read from the chart file in, each named by
// the lane it sits on in the finished chord. Clone Hero 1.0's Note Shuffle
// walks a chord's notes in this order, where 1.1 walks note_list's (NL-91 on
// docs/clone-hero/02-note-list.md). A chord the Clone Hero readers build holds
// one note per lane, so a lane names one note. Which note goes where is
// emit_chord_timestamp's, in parse/song.cpp.
class ChordReadOrder {
public:
    size_t size() const { return count_; }
    const NoteColor* begin() const { return lanes_.data(); }
    const NoteColor* end() const { return lanes_.data() + count_; }
    // Adds `lane` after the lanes already held. Throws std::logic_error when
    // the order is full, since a chord holds at most one note per lane.
    void push_back(NoteColor lane) {
        if (count_ == lanes_.size()) throw std::logic_error("ChordReadOrder: more notes than lanes");
        lanes_[count_++] = lane;
    }

private:
    std::array<NoteColor, Chord::kLanes> lanes_{};
    uint8_t count_ = 0;
};

// How a refused-timing message starts. check_timing_maps and apply_timesig in
// core/song.cpp and the .chart Resolution reader in parse/song.cpp build their
// messages from these; the error's kind, ChartTimingRefused, is what picks its
// sentence.
inline constexpr std::string_view kResolutionRefusalPrefix = "the chart's resolution is ";
inline constexpr std::string_view kTimeSignatureRefusalPrefix = "the time signature at tick ";
inline constexpr std::string_view kTempoRefusalPrefix = "the tempo at tick ";

// Throws ChartFileError, naming the tick, unless every measure in these maps
// lasts a positive, finite time: resolution above 0, a tempo at tick 0, every
// measure at least one tick long, every tempo a finite BPM above 0 (a .mid
// tempo of 0 microseconds per beat is named infinite). Song::build_timing calls it
// first, so both parsers pass through it.
void check_timing_maps(int64_t tick_resolution,
                       const std::map<int64_t, int64_t>& tpm_changes,
                       const std::map<int64_t, double>& bpm_changes);

// The meter a chart has before its first time signature: 4/4. Song's
// constructor writes it through apply_timesig, and the Preview's
// PreviewTimeSig reads it for a scene with no song.
inline constexpr int kDefaultTimeSigNumerator = 4;
inline constexpr int kDefaultTimeSigDenominator = 4;

class Song;

// A song's two meter maps, both keyed by tick: ticks per measure, and the
// chart's own time signatures as (numerator, denominator). std::map keeps
// them sorted, which the timing indexes rely on. The signature map is display
// only (the Preview's time box): the engine reads the ticks per measure, and a
// length alone cannot tell 6/8 from 3/4. Nothing hands either map out.
// apply_timesig is the one writer and build_timing the one reader; the test
// door (tests/doors/song_door.h) is the only other place that reads them.
class SongMeter {
public:
    // Refuses maps that cannot measure time (check_timing_maps), then builds
    // `timing` from these maps and `bpm_changes` at `speed_ratio`. Its one
    // caller is Song::build_timing.
    void build_timing(std::optional<SongTiming>& timing, int64_t resolution,
                      const std::map<int64_t, double>& bpm_changes, double speed_ratio) const;

private:
    friend struct SongMeterTestDoor;
    // The free apply_timesig (below Song) is the only caller of the writer.
    friend void apply_timesig(Song& song, int64_t tick, int numerator, int denominator);

    // Records the time signature at `tick` in both maps together, at the
    // song's `resolution`.
    void apply_timesig(int64_t resolution, int64_t tick, int numerator, int denominator);

    std::map<int64_t, int64_t> tpm_changes_;
    std::map<int64_t, std::pair<int, int>> timesig_changes_;
};

// The feature name Song::check_activations adds to Song::features when it
// places fills for a chart that has none of its own.
inline constexpr const char* kGeneratedFillsFeature = "Auto-Generated Fills";

// Declared here only so Song can name the Stage Tour reader as a friend; both
// live in parse/stagetour_chart.h, and ChartReading in parse/chart_reading.h.
struct ChartReading;
namespace stagetour {
struct StageTourChart;
StageTourChart read_stagetour_chart(const std::vector<uint8_t>& song_file, const ChartReading& reading,
                                    const core::Rules& rules, FillDeadlineRule fills);
}  // namespace stagetour

// A parsed chart: the timestamp sequence plus the tempo/meter maps it was built
// from. Timing is snapshotted once the maps are complete (build_timing).
class Song {
public:
    // Starts at the default meter (kDefaultTimeSig*), written by apply_timesig
    // like every other meter.
    explicit Song(int64_t resolution);

    int64_t tick_resolution() const { return tick_resolution_; }

    // The game this song was read under: one of the two tables in
    // core/game_rules.h, never a copy. The reader sets it; a song no reader
    // has set is Clone Hero's.
    const GameRules* game_rules = &kCloneHeroRules;

    // Tick-keyed tempo (BPM) map, filled during parsing. std::map keeps it
    // sorted, which the timing indexes rely on. The meter maps are SongMeter's.
    std::map<int64_t, double> bpm_changes;

    std::vector<SongTimestamp> sequence;
    // The order each chord's notes were read in, one entry per chord of
    // `sequence`, in step with it. The .mid and .chart readers keep it only
    // when the chart is read under FillDeadlineRule::Ch10, the rules whose
    // Note Shuffle walks this order (ChordReadOrder); under Ch11, and from
    // the Stage Tour reader, it is empty. Once 1.0's Note Shuffle has moved
    // the notes, the lanes it names are gone, so the loader empties it then
    // (apply_shuffle_switch in parse/song.cpp).
    std::vector<ChordReadOrder> chord_file_order;

    // The Star Power phrases that give none, in song order (CancelledSpPhrase).
    // Only a chart loaded under Clone Hero 1.0's Note Shuffle has any; a
    // cancelled phrase has no chord whose ends_sp_phrase() is true.
    std::vector<CancelledSpPhrase> cancelled_sp_phrases;
    std::vector<std::string> features;
    bool dynamics_enabled = false;
    // .mid only (finding 64, D24). When the drum track's dynamics tag came
    // after at least one ghost- or accent-velocity note, the tag's tick and
    // how many such notes came before it (Clone Hero prices them as plain).
    // nullopt and 0 when the tag came before every marked note, or there is
    // no tag (dynamics_enabled says which). The .mid parser stores them and
    // count_dynamics reads them.
    std::optional<int64_t> dynamics_late_tag_tick;
    int dynamics_marks_before_tag = 0;
    // .chart [Song] Offset, in seconds, when the file sets one. The Preview
    // and app::song_length_ms read it to line the audio up with the chart
    // (preview_audio_offset_ms); scoring works in chart time.
    std::optional<double> chart_offset_s;

    // Practice sections in tick order. A section marker can sit past the last
    // note, so these ticks are not bounded by the sequence.
    std::vector<SongSection> practice_sections;

    // Solo sections in song order. Both parsers fill it once the sequence is
    // finished; see find_solo_sections in parse/song.cpp. Display and replay
    // only; nothing stores it.
    std::vector<SoloSection> solo_sections;

    // Drum lanes shown at the loaded difficulty, in lane-start order. The
    // loaders light them once, after Note Shuffle, so with Note Shuffle on
    // the pads are the shuffled notes' pads: the game's lane holds its notes,
    // which the shuffle recolours. With Note Shuffle on the pad rule also
    // leaves the game's on purpose (D254). See light_drum_lanes in
    // parse/song.cpp. Display only; nothing in the search or the stored record
    // reads it.
    std::vector<DrumLane> drum_lanes;

    // Which game version's generator placed this song's fills, set by
    // check_activations; nullopt when the chart wrote its own fills (or none
    // has run). The one answer to "was this fill generated". Display only:
    // the Preview draws a generated fill's span from it.
    std::optional<FillDeadlineRule> generated_fills;

    // Whether the chart wrote a fill that the coda skipped, set by
    // place_authored_fills in parse/song.cpp, which owns the skip. Such a
    // fill places no chord, yet it still stops check_activations from
    // generating: Clone Hero 1.1's note builder runs its generator only when
    // the track's fill list is empty (0x20D3375), and a skipped fill stays in
    // that list (FL-27 and FL-08 on docs/clone-hero/04-fills.md). A written
    // fill that lands on no chord does not set it (FL-28).
    bool coda_skipped_fill = false;

    // The song speed the chart is timed at, a whole percent (kNormalSpeedPercent
    // until set). Every tick-to-time answer follows it, through
    // SongTiming::speed_ratio (TM-56 on docs/clone-hero/03-timing.md). Set it
    // before build_timing: the timecodes a song holds are made from its
    // timing, so a later change would leave them at the old speed, and this
    // throws std::logic_error then. A percent of 0 or below throws
    // std::invalid_argument. The one place the percent becomes the ratio.
    void set_speed_percent(int percent) {
        if (timing_) throw std::logic_error("song speed set after build_timing");
        if (percent <= 0) throw std::invalid_argument("song speed percent must be above 0");
        speed_percent_ = percent;
        speed_ratio_ = static_cast<double>(percent) / static_cast<double>(kNormalSpeedPercent);
    }
    int speed_percent() const { return speed_percent_; }

    // Snapshot the timing indexes from the current maps, at the song speed.
    // Called once the tempo track has been fully mapped and before any
    // timecode is made. Timing that can't measure time is refused here
    // (check_timing_maps).
    void build_timing() { meter_.build_timing(timing_, tick_resolution_, bpm_changes, speed_ratio_); }
    const SongTiming& timing() const { return *timing_; }
    Timecode timecode(int64_t ticks) const { return timing_->timecode(ticks); }
    Timecode start_time() const { return timing_->timecode(0); }

    bool is_empty() const { return sequence.empty(); }

    // How many SP phrases the chart offers. No run can bank more bars than
    // this, so it's the natural clamp on how tall a search graph is worth
    // building.
    int sp_phrase_count() const;

    // The index in `sequence` of the first chord whose game (Chord::game_rules)
    // is not the song's own (game_rules), or nullopt when every chord carries
    // it. A note is priced by its chord's game, and the window, the fills and
    // the search's early fill follow the song's, so a song where the two
    // differ is read under one game and searched under the other.
    std::optional<size_t> first_chord_off_game() const;

    // Throws std::logic_error naming the first chord first_chord_off_game
    // finds, because such a song is the caller's bug. The search refuses one
    // where it takes a song in (ScoreGraph's constructor).
    void require_chords_carry_game() const;

    // How many notes the chart has, at the difficulty and drum options it was
    // loaded with: every chord's Chord::count(), added up. The one answer to
    // the chart's note total. The engine stores it on every path (the Notes
    // column), and the Dynamics tab's Totals are pinned against it by test.
    int note_count() const;

    // Where the file's last note ends (last_note_end_tick_), in chart time;
    // nullopt when the file has no note. Its reader is app::song_length_ms.
    // The song's timing must be built.
    std::optional<double> last_note_end_ms() const;

    // Where the chart's end event sits, in chart time, when it counts toward
    // the song's length; nullopt when it does not count or the chart has
    // none. It counts only when it sits at or past beat_past_last_note_tick,
    // compared in ticks, as Clone Hero compares it (D255, the user's answer
    // 4). The one answer to "does the end event count"; its reader is
    // app::song_length_ms. The song's timing must be built.
    std::optional<double> counted_end_event_ms() const;

    // One beat past the tick where the file's last note ends, that end read
    // as 0 when the file has no note. The beat is the game's:
    // SongTiming::working_resolution cut to a whole tick, as the game's
    // (uint) cast does (CR-41 on docs/clone-hero/01-reading-a-chart.md, FL-49
    // on docs/clone-hero/04-fills.md), so it follows the song speed. Its
    // readers are counted_end_event_ms and ch10_last_line_tick. The song's
    // timing must be built.
    int64_t beat_past_last_note_tick() const;

private:
    // The test door to the meter maps, the two stored ticks below and
    // check_activations: tests/doors/song_door.h.
    friend struct SongTestDoor;
    // The one writer of the meter maps, through SongMeter::apply_timesig.
    friend void apply_timesig(Song& song, int64_t tick, int numerator, int denominator);
    // The three chart readers. Each stores the two ticks below and then calls
    // check_activations: the .mid and .chart parsers in parse/song.cpp, and
    // the Stage Tour reader.
    friend class MidiParser;
    friend class ChartParser;
    friend stagetour::StageTourChart stagetour::read_stagetour_chart(
        const std::vector<uint8_t>& song_file, const ChartReading& reading, const core::Rules& rules,
        FillDeadlineRule fills);

    // If the chart has no drum fills, synthesize them as the game version
    // `fills` names would. No default: a caller names the game version.
    void check_activations(const core::Rules& rules, FillDeadlineRule fills);

    // The two generators check_activations chooses between. 1.0's reads no
    // rule: its numbers are the game's own literals.
    void place_fills_ch10();
    void place_fills_ch11(const core::Rules& rules);

    // The tick of the chart's end event, the first one in file order, or
    // nullopt when it has none. Which text counts is is_end_event in
    // parse/song.cpp. Read through counted_end_event_ms.
    std::optional<int64_t> end_event_tick_;

    // The tick where the file's last note ends, over every instrument chart
    // at every difficulty, not only the drums parsed into `sequence`; nullopt
    // when the file has no such note. Clone Hero measures a song's last note
    // this way. In a .mid, MidiFile::last_note_end_tick says which tracks
    // count; in a .chart, ChartParser::load_sections reads every section's
    // note lines. Read through last_note_end_ms and beat_past_last_note_tick.
    std::optional<int64_t> last_note_end_tick_;

    int64_t tick_resolution_;
    SongMeter meter_;
    int speed_percent_ = kNormalSpeedPercent;
    double speed_ratio_ = 1.0;
    std::optional<SongTiming> timing_;
};

// A time signature at `tick`: ticks per measure = resolution * 4 * num / den,
// and the signature itself for display, written together. The one way in to
// the meter rule, which SongMeter::apply_timesig works out: both parsers,
// Song's default and test fixtures call it. A numerator of 0 is ignored; a
// bottom number of 0 or less refuses the chart.
void apply_timesig(Song& song, int64_t tick, int numerator, int denominator);

// The last tick of Clone Hero 1.0's measure-line walk, which the walk
// includes: F10 of docs/clone-hero/code/4045/fill_generator.md, the chart's
// last note end plus one beat. Song::beat_past_last_note_tick is the one
// answer to that tick.
int64_t ch10_last_line_tick(const Song& song);

// Clone Hero 1.0's measure lines, in tick order: the list its fill generator
// walks (FL-40 on docs/clone-hero/04-fills.md). They are the measure lines of
// MeasureIndex::walk from tick 0 to `last_tick`, that tick included, less the
// ones 1.0 stores as beats (fill_generator.cs lines 223 to 233). MeasureIndex
// is not changed for it, so the 1.1 generator's lines stay as they are.
std::vector<int64_t> ch10_measure_lines(const MeasureIndex& grid, int64_t last_tick);

// Whether a cymbal marker on `pad` counts, with Pro Drums on (`pro`) or off.
// The one home of that rule: the chart readers and the Preview's gem builder
// ask it instead of keeping their own copy. Which pads can carry a cymbal at
// all is allows_cymbals' question (core/model.h), and this reads it.
bool cymbal_counts(NoteColor pad, bool pro);

}  // namespace hydra

#endif  // HYDRA_CORE_SONG_H
