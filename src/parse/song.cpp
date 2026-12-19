#include "parse/song.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <new>  // placement new, TickPads::reset
#include <optional>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <unordered_map>

#include "core/error_kind.h"
#include "core/strutil.h"
#include "core/winstr.h"  // read_file_bytes, file_byte_source, memory_byte_source
#include "parse/midi.h"
#include "parse/note_shuffle.h"
#include "parse/note_shuffle_ch10.h"
#include "parse/section_names.h"
#include "parse/sng.h"
#include "parse/chart_files.h"
#include "parse/srb.h"
#include "parse/text_decode.h"
#include "parse/timesig.h"

namespace hydra {

// ---- shared helpers -----------------------------------------------------

namespace {

// Whether a text event's body marks a practice section, and if so the name it
// shows. Both questions are answered in parse/section_names.cpp; this is the
// one door both readers use, and each says which reader it is.
bool section_name_of(std::string_view body, SectionReader reader, std::string* name) {
    if (!is_section_marker(body, reader)) return false;
    *name = section_display_name(body);
    return true;
}

// The body of the text event that marks where the song ends (Song::end_event_tick_).
constexpr std::string_view kEndEventBody = "end";

// Whether a text event's body, its brackets already taken off, is the end
// event. The match is exact and case-sensitive, as Clone Hero's own string
// compare is. Both readers ask here; each says which brackets it takes off.
bool is_end_event(std::string_view body) { return body == kEndEventBody; }

// The body of the text event that marks the coda. The first one in a chart
// gives the coda tick that place_authored_fills skips fills from.
constexpr std::string_view kCodaEventBody = "coda";

// Whether a text event's body, already trimmed and with its brackets taken
// off, is the coda. The match is exact and case-sensitive, as Clone Hero's own
// compare is (0x21544E0 for a .mid, 0x2151830 for a .chart). Both readers ask
// here; each says what it trims and which brackets it takes off, because the
// game's two readers differ there.
bool is_coda_event(std::string_view body) { return body == kCodaEventBody; }

// Practice sections in tick order, the order Song promises. A .chart's
// [Events] need not be sorted. A .mid's events track (MidiFile::events_track)
// is read in tick order already, but both parsers call this once at the end,
// so the promise has one keeper. The sort is stable, so two sections on one
// tick keep the file's order.
void sort_practice_sections(std::vector<SongSection>& sections) {
    std::stable_sort(sections.begin(), sections.end(),
                     [](const SongSection& a, const SongSection& b) { return a.tick < b.tick; });
}

}  // namespace

// The one place solo sections are found: each unbroken run of solo-flagged
// timestamps in the finished sequence is one section. Every reader calls it
// once its sequence is complete. Two solos with no plain chord between them
// read as one run, the same as the replay and the Preview have always read
// them.
std::vector<SoloSection> find_solo_sections(const std::vector<SongTimestamp>& sequence) {
    std::vector<SoloSection> sections;
    for (size_t i = 0; i < sequence.size(); ++i) {
        if (!sequence[i].flag_solo) continue;
        if (!sections.empty() && sections.back().last + 1 == i)
            sections.back().last = i;
        else
            sections.push_back({i, i});
    }
    return sections;
}

namespace {

// Whether a note can light a drum lane's column. Kicks never do: a lane runs
// down a pad column, and the kick has none. Nor does a note on no pad
// (has_pad), which Clone Hero 1.0's Note Shuffle can leave: it has no column
// either. Every lane helper below asks this before it reads a note's lane.
bool lights_lane_pad(const ChordNote& note) {
    return has_pad(note) && note.colortype != NoteColor::Kick;
}

// A chord's pads as a drum lane sees them: how many notes it has that light
// a pad (lights_lane_pad), and the lowest and highest of them in Clone Hero's
// note-bit order (the game's lane builder compares lane_bit values).
struct LanePads {
    int count = 0;
    NoteColor lowest = NoteColor::Red;
    NoteColor highest = NoteColor::Red;
};

// Where a note sits in that bit order: the position of its lane bit
// (lane_bit, core/model.h), so the order is read off the game's bit
// table and has no second copy here.
int lane_bit_rank(const ChordNote& note) {
    int rank = 0;
    for (uint32_t bit = lane_bit(note); (bit & 1u) == 0; bit >>= 1) ++rank;
    return rank;
}

LanePads lane_pads(const Chord& chord) {
    LanePads out;
    int low_rank = 0, high_rank = 0;
    for (const ChordNote& note : chord.note_list()) {
        if (!lights_lane_pad(note)) continue;
        const int rank = lane_bit_rank(note);
        if (out.count == 0 || rank < low_rank) {
            low_rank = rank;
            out.lowest = note.colortype;
        }
        if (out.count == 0 || rank > high_rank) {
            high_rank = rank;
            out.highest = note.colortype;
        }
        ++out.count;
    }
    return out;
}

// The chords a drum lane picks its pads from: those from one tick before the
// lane's start up to its end, as [first, last) in `sequence`.
using LaneSpan = std::pair<std::vector<SongTimestamp>::const_iterator,
                           std::vector<SongTimestamp>::const_iterator>;
LaneSpan lane_span(const DrumLane& lane, const std::vector<SongTimestamp>& sequence) {
    const auto first = std::lower_bound(sequence.begin(), sequence.end(), lane.start_tick - 1,
                                        [](const SongTimestamp& ts, int64_t tick) {
                                            return ts.timecode.ticks() < tick;
                                        });
    auto last = first;
    while (last != sequence.end() && last->timecode.ticks() < lane.end_tick) ++last;
    return {first, last};
}

// Clone Hero's pads for one lane (D112): picked from the first chords with a
// pad. Empty when the span has none. A double lane's second pad is picked the
// way the game's lane builder picks it, which NL-55 on
// docs/clone-hero/02-note-list.md records with its listings (D333). The case
// with no later chord is one the listings do not show, so it follows the
// user's choice in D333.
std::vector<NoteColor> game_lane_pads(const DrumLane& lane, const LaneSpan& span,
                                      const std::vector<SongTimestamp>& sequence) {
    auto it = span.first;
    LanePads first;
    for (; it != span.second; ++it) {
        first = lane_pads(it->chord);
        if (first.count > 0) break;
    }
    if (first.count == 0) return {};
    std::vector<NoteColor> pads = {first.lowest};
    if (lane.double_lane) {
        std::optional<NoteColor> second;
        for (auto next = it + 1; next != sequence.end(); ++next) {
            const LanePads p = lane_pads(next->chord);
            if (p.count > 0) {
                second = p.highest;
                break;
            }
        }
        if (second && *second != first.lowest) pads.push_back(*second);
    }
    return pads;
}

// Every pad a note in the span lands on (D254), each colour once. A yellow
// tom and a yellow cymbal share the yellow column, so they light it once.
std::vector<NoteColor> every_lane_pad(const LaneSpan& span) {
    std::vector<NoteColor> pads;
    for (auto it = span.first; it != span.second; ++it) {
        for (const ChordNote& note : it->chord.note_list()) {
            if (!lights_lane_pad(note)) continue;
            if (std::find(pads.begin(), pads.end(), note.colortype) == pads.end())
                pads.push_back(note.colortype);
        }
    }
    return pads;
}

// Stage Tour's chords for one roll: those from the lane's start tick to its
// end tick, both included. read_stagetour_chart sets the two ticks so that
// they hold exactly the chords the game counts inside the roll.
LaneSpan roll_span(const DrumLane& lane, const std::vector<SongTimestamp>& sequence) {
    const auto first = std::lower_bound(sequence.begin(), sequence.end(), lane.start_tick,
                                        [](const SongTimestamp& ts, int64_t tick) {
                                            return ts.timecode.ticks() < tick;
                                        });
    auto last = first;
    while (last != sequence.end() && last->timecode.ticks() <= lane.end_tick) ++last;
    return {first, last};
}

// Stage Tour's pads for one roll (GameRules::drum_lane_pick names the game's
// method): the chords in the span in time order, each chord's notes from the
// lowest lane bit up (lane_bit, core/model.h), each bit taken once, until the
// roll holds one lane, or two for a double roll. A pad and the same colour's
// cymbal are two lanes, and both light the one colour column, so that colour
// is listed once.
std::vector<NoteColor> roll_lane_pads(const DrumLane& lane, const LaneSpan& span) {
    const int wanted = lane.double_lane ? 2 : 1;
    int taken = 0;
    uint32_t taken_bits = 0;
    std::vector<NoteColor> pads;
    for (auto it = span.first; it != span.second && taken < wanted; ++it) {
        std::vector<std::pair<uint32_t, NoteColor>> lanes;
        for (const ChordNote& note : it->chord.note_list())
            if (lights_lane_pad(note)) lanes.emplace_back(lane_bit(note), note.colortype);
        std::sort(lanes.begin(), lanes.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [bit, colour] : lanes) {
            if (taken == wanted) break;
            if ((taken_bits & bit) != 0) continue;
            taken_bits |= bit;
            ++taken;
            if (std::find(pads.begin(), pads.end(), colour) == pads.end()) pads.push_back(colour);
        }
    }
    return pads;
}

}  // namespace

// The one place a drum lane's pads are worked out. The loader tail
// (finish_loaded_song) calls it once, with the lanes the parser recorded at
// the loaded difficulty, after the Note Shuffle switch, and passes that
// switch here. The Stage Tour reader (read_stagetour_chart) calls it too.
//
// Which chords a lane reads and which pads it takes from them follow the
// song's game (GameRules::drum_lane_pick). Clone Hero's branch is the rest of
// this comment; Stage Tour's is roll_span and roll_lane_pads.
//
// With Note Shuffle off, a lane follows Clone Hero's rule (game_lane_pads,
// chosen by the user in D112). With it on, a lane lights every pad its
// shuffled notes land on (every_lane_pad). That is a deliberate deviation
// from the game, which still picks from the first notes: the user ruled that
// a shuffled roll looks better with every pad lit (D254). Either way the
// lane sees the shuffled notes, because the game's lane holds references to
// its notes and the shuffle recolours them in place (D112's 2026-10-17
// correction names the listings).
//
// Both modes read the same span (lane_span), and a lane with no pad there is
// dropped. The game's own cut-off for a lane whose notes start late is
// unknown, so none is applied (the user's decision). Returned in lane-start
// order, each lane's pads in red-to-green order with a repeated colour once.
std::vector<DrumLane> light_drum_lanes(std::vector<DrumLane> lanes,
                                       const std::vector<SongTimestamp>& sequence,
                                       bool noteshuffle, const GameRules& game) {
    std::stable_sort(lanes.begin(), lanes.end(), [](const DrumLane& a, const DrumLane& b) {
        return a.start_tick < b.start_tick;
    });
    std::vector<DrumLane> lit;
    lit.reserve(lanes.size());
    for (DrumLane& lane : lanes) {
        switch (game.drum_lane_pick) {
            case DrumLanePick::FirstChords: {
                const LaneSpan span = lane_span(lane, sequence);
                lane.pads = noteshuffle ? every_lane_pad(span) : game_lane_pads(lane, span, sequence);
                break;
            }
            case DrumLanePick::LowestLanesInside: {
                const LaneSpan span = roll_span(lane, sequence);
                lane.pads = noteshuffle ? every_lane_pad(span) : roll_lane_pads(lane, span);
                break;
            }
        }
        if (lane.pads.empty()) continue;
        std::sort(lane.pads.begin(), lane.pads.end(), [](NoteColor a, NoteColor b) {
            return static_cast<int>(a) < static_cast<int>(b);
        });
        lit.push_back(std::move(lane));
    }
    return lit;
}

namespace {

// The chart readers' one integer fast path, for the common case of a plain
// number: reads the leading [-]digits of w, as std::strtol and std::strtoll
// read them, when there are 1 to max_digits of them, and says how many bytes
// it read. Returns false for anything else (a sign of '+', no digits, too
// many digits), and the caller then asks the std function, so that
// function's exact rules still decide every unusual spelling. max_digits
// keeps the value inside the caller's type: 9 digits always fit an int, 18 a
// long long.
bool fast_leading_int(std::string_view w, size_t max_digits, int64_t& out, size_t& used) {
    size_t i = 0;
    const bool neg = !w.empty() && w[0] == '-';
    if (neg) i = 1;
    const size_t first_digit = i;
    int64_t v = 0;
    while (i < w.size() && w[i] >= '0' && w[i] <= '9') {
        if (i - first_digit >= max_digits) return false;
        v = v * 10 + (w[i] - '0');
        ++i;
    }
    if (i == first_digit) return false;
    out = neg ? -v : v;
    used = i;
    return true;
}

// The digit counts above which fast_leading_int hands over to std::stoi and
// std::stoll: the most digits that cannot overflow an int and a long long.
constexpr size_t kFastIntDigits = 9;
constexpr size_t kFastLongLongDigits = 18;

// Whether all of s reads as one std::stoll number, and its value.
bool try_parse_int(std::string_view s, int64_t& out) {
    if (s.empty()) return false;
    int64_t fast = 0;
    size_t used = 0;
    if (fast_leading_int(s, kFastLongLongDigits, fast, used)) {
        // std::stoll stops where the digits stop too, so the number is whole
        // only when they run to the end.
        if (used != s.size()) return false;
        out = fast;
        return true;
    }
    // std::stoll reads nothing from a letter and throws; say no without the
    // throw. Property names ("Resolution", "Name") all land here.
    if (std::isalpha(static_cast<unsigned char>(s[0]))) return false;
    try {
        size_t idx = 0;
        long long v = std::stoll(std::string(s), &idx);
        if (idx == s.size()) {
            out = static_cast<int64_t>(v);
            return true;
        }
    } catch (...) {
    }
    return false;
}

// regex_dot means what `.` means to std::regex (ECMAScript, char).
bool regex_dot(char c) { return c != '\n' && c != '\r'; }

// The whole number `text` spells, read the way .NET's Int32.TryParse reads it
// by default (blanks around it and one leading sign allowed, nothing past 32
// bits), or nothing.
std::optional<int32_t> dotnet_int32(std::string_view text) {
    std::string_view s = trim_view(text);
    bool negative = false;
    if (!s.empty() && (s.front() == '+' || s.front() == '-')) {
        negative = s.front() == '-';
        s.remove_prefix(1);
    }
    if (s.empty()) return std::nullopt;
    int64_t magnitude = 0;
    for (const char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        magnitude = magnitude * 10 + (c - '0');
        if (magnitude > int64_t{std::numeric_limits<int32_t>::max()} + 1) return std::nullopt;
    }
    const int64_t value = negative ? -magnitude : magnitude;
    if (value > std::numeric_limits<int32_t>::max()) return std::nullopt;
    return static_cast<int32_t>(value);
}

// `s` without its leading ASCII whitespace (trim_view's set).
std::string_view trim_start_view(std::string_view s) {
    const std::string_view t = trim_view(s);
    return t.empty() ? t : s.substr(static_cast<size_t>(t.data() - s.data()));
}

// One mix event as Clone Hero 1.1's mix parser reads it: the difficulty number
// it names and its text from "drums" on.
struct MixEvent {
    int difficulty = 0;
    std::string body;
};

// Clone Hero 1.1's mix parser (NL-18): the mix event `text` spells, or nothing
// when it spells none. Each step follows that block's listing in order.
std::optional<MixEvent> parse_mix_event(std::string_view text) {
    std::string s(trim_view(text));
    if (!s.empty() && s.front() == '[') {
        s.erase(0, 1);
        if (!s.empty() && s.back() == ']') s.pop_back();
    }
    std::replace(s.begin(), s.end(), '_', ' ');
    std::string_view v = s;
    const size_t first_space = v.find(' ');
    if (first_space == std::string_view::npos || v.substr(0, first_space) != "mix")
        return std::nullopt;
    v = trim_start_view(v.substr(first_space + 1));
    const size_t number_end = v.find(' ');
    if (number_end == std::string_view::npos) return std::nullopt;
    const std::optional<int32_t> number = dotnet_int32(v.substr(0, number_end));
    // The game's digit map keeps 0 to 3, Easy to Expert (mix_digit_map_210D990).
    if (!number || *number < 0 || *number > 3) return std::nullopt;
    v = trim_start_view(v.substr(number_end + 1));
    if (!starts_with(v, "drums")) return std::nullopt;
    return MixEvent{*number, std::string(v)};
}

// The parts of `s` cut at every `sep`, empty parts kept, as .NET's
// String.Split(char[]) gives them.
std::vector<std::string_view> split_at(std::string_view s, char sep) {
    std::vector<std::string_view> parts;
    size_t from = 0;
    for (size_t at = s.find(sep); at != std::string_view::npos; at = s.find(sep, from)) {
        parts.push_back(s.substr(from, at - from));
        from = at + 1;
    }
    parts.push_back(s.substr(from));
    return parts;
}

// Clone Hero 1.0's .chart mix reader (NL-84, code/4045/mix_readers.cs lines 1
// to 16): the mix event `text` spells, or nothing. `text` is the line's text
// as 1.0 cuts it (chart_text_ch10). 1.0 refuses the whole chart when the
// number does not read; Hydra reads no marker there instead.
std::optional<MixEvent> parse_mix_event_ch10_chart(std::string_view text) {
    if (!starts_with(text, "mix") && !starts_with(text, "[mix")) return std::nullopt;
    if (text.find("drums") == std::string_view::npos) return std::nullopt;
    const std::vector<std::string_view> parts = split_at(text, '_');
    if (parts.size() != 3) return std::nullopt;
    const std::optional<int32_t> number = dotnet_int32(parts[1]);
    if (!number) return std::nullopt;
    std::string_view body = parts[2];
    if (ends_with(body, "]")) body.remove_suffix(1);
    return MixEvent{*number, std::string(body)};
}

// Clone Hero 1.0's .mid mix reader (NL-84, code/4045/mix_readers.cs lines 20
// and 26 to 33): the mix event a drum track's raw text spells, or nothing.
// 1.0 refuses the whole chart when the number does not read or the third part
// is shorter than 5 characters; Hydra reads no marker there instead.
std::optional<MixEvent> parse_mix_event_ch10_mid(std::string_view text) {
    if (text.size() <= 5 || !starts_with(text, "[mix ")) return std::nullopt;
    const std::vector<std::string_view> parts = split_at(text.substr(1, text.size() - 2), ' ');
    if (parts.size() != 3) return std::nullopt;
    const std::optional<int32_t> number = dotnet_int32(parts[1]);
    if (!number || parts[2].size() < 5) return std::nullopt;
    if (parts[2].substr(0, 5) != "drums" || parts[0] != "mix") return std::nullopt;
    return MixEvent{*number, std::string(parts[2])};
}

// One E line of a .chart drum section, with its text as each game version's
// .chart reader cuts it (DiscoSections::add_chart).
struct ChartText {
    int64_t tick = 0;
    // The text after "E", trimmed: what 1.1 hands its mix parser (NL-19).
    std::string trimmed;
    // The text 1.0 cuts from the line (chart_text_ch10), or nothing when 1.0
    // does not read the line as an E line.
    std::optional<std::string> cut;
};

// One difficulty's disco sections: the one owner of "is this tick inside a
// disco section of this difficulty", for both formats. A reader hands it every
// text the game would test as a mix event, in the order the game adds them to
// the difficulty's list, then calls finish() before it asks about any chord,
// because a section's end is searched over the whole list (NL-20, NL-83).
//
// `rule` is the game version the run follows: Clone Hero 1.1's mix reading
// and sections (NL-17 to NL-21) under FillDeadlineRule::Ch11, and Clone Hero
// 1.0's (NL-83, NL-84) under FillDeadlineRule::Ch10.
class DiscoSections {
public:
    DiscoSections(Difficulty difficulty, FillDeadlineRule rule)
        : difficulty_(difficulty_chart_codes(difficulty).mix_digit - '0'), rule_(rule) {}

    // A .mid drum track's text event at `tick`, raw (NL-17, NL-84).
    // `is_text_meta` says the event is a plain Text meta (type 0x01). Both
    // versions read that meta alone, never a marker, lyric, cue or copyright
    // text: 1.0 tests `is TextEvent` (NL-84) and 1.1 compares the event's
    // class with its Text event class (NL-17).
    void add_mid(int64_t tick, std::string_view text, bool is_text_meta) {
        if (!is_text_meta) return;
        keep(tick, rule_ == FillDeadlineRule::Ch10 ? parse_mix_event_ch10_mid(text)
                                                   : parse_mix_event_ch11(text));
    }

    // A .chart drum section's E line (NL-19, NL-84). 1.1 reads its trimmed
    // text, and 1.0 the text its own reader cuts.
    void add_chart(const ChartText& line) {
        if (rule_ == FillDeadlineRule::Ch10) {
            keep(line.tick, line.cut ? parse_mix_event_ch10_chart(*line.cut) : std::nullopt);
        } else {
            keep(line.tick, parse_mix_event_ch11(line.trimmed));
        }
    }

    // Works out the sections from every event added, by the rule's version.
    void finish() {
        spans_.clear();
        if (rule_ == FillDeadlineRule::Ch10) {
            finish_ch10();
        } else {
            finish_ch11();
        }
    }

    // Whether a note at `tick` lies inside a section: from its start tick to its
    // end tick minus 1, both included (NL-20, NL-83).
    bool covers(int64_t tick) const {
        for (const Span& s : spans_)
            if (tick >= s.first && tick <= s.last) return true;
        return false;
    }

private:
    struct Event {
        int64_t tick;
        std::string body;
    };
    struct Span {
        int64_t first;
        int64_t last;
    };

    // Clone Hero 1.1 hands a text to its mix parser only when it starts with
    // `[mix` or `mix`, in both formats (NL-17, NL-19).
    static std::optional<MixEvent> parse_mix_event_ch11(std::string_view text) {
        if (!starts_with(text, "[mix") && !starts_with(text, "mix")) return std::nullopt;
        return parse_mix_event(text);
    }

    // Both versions keep an event only for the difficulty it names (NL-17,
    // NL-84). 1.0 reads a section edge from a text's last character, which an
    // empty text lacks; what the game does with one was not read, so Hydra
    // keeps no empty text.
    void keep(int64_t tick, std::optional<MixEvent> mix) {
        if (!mix || mix->difficulty != difficulty_ || mix->body.empty()) return;
        events_.push_back({tick, std::move(mix->body)});
    }

    // Clone Hero 1.0's sections (NL-83, code/4045/disco_apply.cs): a text
    // ending in `d` starts one, unless its tick lies before the end of the
    // section found last; it ends at the next text that does not end in `d`,
    // so `drums0dnoflip` ends one. With no end it runs to the last note's tick
    // plus 2, which covers every note from its start.
    void finish_ch10() {
        int64_t last_end = 0;
        for (size_t i = 0; i < events_.size(); ++i) {
            const Event& start = events_[i];
            if (start.body.back() != 'd' || start.tick < last_end) continue;
            int64_t end = std::numeric_limits<int64_t>::max();
            for (size_t j = i + 1; j < events_.size(); ++j) {
                if (events_[j].body.back() != 'd') {
                    end = events_[j].tick;
                    break;
                }
            }
            last_end = end;
            const int64_t last = end == std::numeric_limits<int64_t>::max() ? end : end - 1;
            // The range helper finds nothing when the end is not past the
            // start (code/4045/disco_range.cs line 3).
            if (last >= start.tick) spans_.push_back({start.tick, last});
        }
    }

    // Clone Hero 1.1's sections (NL-20, NL-21). A text with `d` 7th starts
    // one, unless it reads `dnoflip` there: that start gives its notes only the
    // no-flip flag, which no step that swaps notes reads (NL-22). A section
    // ends at the next text of exactly 6 characters, so a longer one never
    // ends it. With no end it runs to the last note's tick plus 2, which covers
    // every note from its start.
    void finish_ch11() {
        for (size_t i = 0; i < events_.size(); ++i) {
            const std::string& body = events_[i].body;
            if (body.size() < 7 || body[6] != 'd') continue;
            if (body.size() >= 13 && body.compare(6, 7, "dnoflip") == 0) continue;
            int64_t last = std::numeric_limits<int64_t>::max();
            for (size_t j = i + 1; j < events_.size(); ++j) {
                if (events_[j].body.size() == 6) {
                    last = events_[j].tick - 1;
                    break;
                }
            }
            // The game's range search finds nothing when the end is not past
            // the start (tick_range_search_5FAD90).
            if (last >= events_[i].tick) spans_.push_back({events_[i].tick, last});
        }
    }

    int difficulty_;
    FillDeadlineRule rule_;
    std::vector<Event> events_;
    std::vector<Span> spans_;
};

// The dynamics marker is Clone Hero's two exact strings (finding 64);
// test_dynamics_tag.cpp pins them.
// Clone Hero 1.1 turns dynamics on only when a drum track text event is
// exactly one of these two strings (String.op_Equality at 0x21557A5 and
// 0x21557BB, on the raw text with no trim). One bracket, extra brackets or
// spaces do nothing (finding 64, D24).
bool is_dynamics_marker(std::string_view s) {
    return s == "ENABLE_CHART_DYNAMICS" || s == "[ENABLE_CHART_DYNAMICS]";
}

// The parser handlers MIDI and .chart share. Each parser decides when to
// call them (its own event phases); what they do to the Song lives here once.

}  // namespace

namespace {

// A placed fill: the chord at `index` becomes an activation chord whose fill
// began at `starttick`. A chord before the fill start takes nothing, so a
// .chart fill with a negative length never gets a negative one.
void apply_fill_end(Song& song, size_t index, int64_t starttick) {
    SongTimestamp& ts = song.sequence[index];
    if (ts.timecode.ticks() >= starttick)
        ts.activation_length = ts.timecode.ticks() - starttick;
}

// Stage Tour's landing (FillLanding::LastPaddedChordInside): the chord the
// game makes the activation note (`DrumTrack.Create` 0x4C9F020, with
// `DrumTrack.IsInActivation` 0x4CA0C20 deciding what is inside the fill;
// docs/stage-tour/README.md, section 3). nullopt when no chord qualifies, so
// the fill has no activation. `around_end` is chords_around's answer for the
// fill's end with the fill's start as its earliest tick: its `before` is the
// last chord inside the fill, and the walk goes back from there.
std::optional<size_t> last_padded_chord_inside(const Song& song, const ChordsAround& around_end,
                                               int64_t fill_start) {
    if (!around_end.before.has_value()) return std::nullopt;
    for (size_t i = *around_end.before + 1; i-- > 0;) {
        const SongTimestamp& ts = song.sequence[i];
        if (ts.timecode.ticks() < fill_start) break;
        if (ts.chord.hands_count() > 0) return i;
    }
    return std::nullopt;
}

}  // namespace

// The one owner of authored-fill placement, for both parsers, run once every
// chord is read. Which chord a fill lands on is the song's game's
// (GameRules::fill_landing). Under Stage Tour's rules it is
// last_padded_chord_inside's pick above, and the landing window below plays
// no part.
//
// Under Clone Hero's rules each fill is placed on its own, as Clone Hero 1.1
// does (0x20CFF60 calling 0x5DE030; finding 315, D30). The candidates are the last
// chord at or before the fill end, which must not be before the fill start,
// and the first chord after the end, which must be inside the landing window.
// When both qualify, the pick is chords_around's (core/song.h). A fill
// with neither is dropped, even when one side has no chord at all (Clone
// Hero's 0x5DE030 takes that side unbounded; D30 does not copy it). A later
// fill that picks the same chord replaces the earlier one's length.
//
// The window is Clone Hero 1.1's: the whole ticks of resolution x slop, plus
// one tick (cvttsd2si truncates at 0x20D0088, then inc adds one at
// 0x20D008D), and a chord exactly at its edge still lands (0x5DE17D; D22).
// The +1 sits on top of the rules value, so a hydra_rules.ini slop of 0 still
// lands a chord one tick late.
//
// A fill the coda skips is never placed. `coda_tick` is the chart's first coda
// event, which each reader finds through is_coda_event. Clone Hero 1.1's track
// finish marks the fills from the coda on (0x215DA70, the setge at 0x215DB6D)
// and the landing step passes over a marked fill (0x20CFF60). Build 1.0 skips
// only a fill on the coda tick (code/4045/fill_generator.cs line 90), and
// FillDeadlineRule::Ch10 follows it (FL-08, FL-39, Q-40). A skipped fill
// still marks the song (Song::coda_skipped_fill), so no fill is generated.
void place_authored_fills(Song& song, const std::vector<AuthoredFill>& fills,
                          double slop_beats, std::optional<int64_t> coda_tick,
                          FillDeadlineRule fills_rule) {
    if (fills.empty() || song.sequence.empty()) return;
    // chords_around needs the chords in tick order. Both parsers emit them so
    // (.mid by its event times, .chart by D47's one sort in ChartParser), so
    // no sort here.
    const int64_t window_ticks =
        static_cast<int64_t>(song.tick_resolution() * slop_beats) + 1;

    for (const AuthoredFill& f : fills) {
        if (coda_tick.has_value()) {
            const bool skipped = fills_rule == FillDeadlineRule::Ch10
                                     ? f.start == *coda_tick
                                     : f.start >= *coda_tick;
            if (skipped) {
                song.coda_skipped_fill = true;
                continue;
            }
        }
        const ChordsAround around =
            chords_around(song.sequence, f.end, f.start, f.end + window_ticks);
        const std::optional<size_t> landing =
            song.game_rules->fill_landing == FillLanding::LastPaddedChordInside
                ? last_padded_chord_inside(song, around, f.start)
                : around.pick;
        if (landing.has_value()) apply_fill_end(song, *landing, f.start);
    }
}

// The one owner of "which chord awards this SP phrase", for every reader. A
// phrase covers the ticks start <= t < end, as Clone Hero 1.1 assigns notes
// to phrases (0x20D2440), and the last chord inside it gets the phrase. So a
// zero-length phrase, or one with no chord inside, awards nothing, and a
// phrase running past the last note is awarded on that note (finding 21,
// D21). Each parser calls this once no later chord can fall inside the
// phrase, always before that tick's own chord is emitted: .mid at the 116
// note-off; .chart at the first tick at or past the end, and once more after
// the last tick for a phrase still open.
void close_sp_phrase(Song& song, int64_t start_tick, int64_t end_tick) {
    if (song.sequence.empty()) return;
    SongTimestamp& last = song.sequence.back();
    const int64_t t = last.timecode.ticks();
    if (t >= start_tick && t < end_tick) last.mark_sp_phrase_end(start_tick);
}

namespace {

// One tick's drum notes as the chart wrote them, before the five-lane
// conversion (convert_drum_pads). A chart can write five pads: red, yellow,
// blue, a fourth pad (the game's OrangeDrum, the pad Hydra's chord calls
// green) and a fifth pad (the game's GreenDrum). `four` holds the kick and the
// first four pads, each on its own lane, the fourth pad on the green lane.
// `fifth` holds the fifth pad alone, also on its green lane. Keeping it apart
// means a tick holding both the fourth and the fifth pad never puts two notes
// on one lane before the conversion decides where the fifth pad goes. Each
// holds its pads' ghost, accent and cymbal marks as the reader read them.
//
// `read` holds the tick's notes in the order the reader added them, each as
// its lane and whether it is the fifth pad: the start of the chord's file
// order (ChordReadOrder in core/song.h), which emit_chord_timestamp carries
// through the conversion, the flam and the disco flip.
struct TickPads {
    // One read note: its lane in `four`, or the fifth pad's lane in `fifth`.
    struct LaneRead {
        NoteColor lane = NoteColor::Kick;
        bool fifth_pad = false;
    };

    Chord four;
    Chord fifth;
    // The kick and the four pad lanes of `four`, and the fifth pad: the most
    // notes one tick's pads can hold.
    std::array<LaneRead, Chord::kLanes + 1> read{};
    uint8_t read_count = 0;

    Chord& pads(bool fifth_pad) { return fifth_pad ? fifth : four; }
    int count() const { return four.count() + fifth.count(); }

    // Records that the reader added a note on `lane`, once it is in the
    // chord. A second kick that Chord::add_kick merged into the first adds
    // no note, so a lane already recorded is not recorded again.
    void note_read(NoteColor lane, bool fifth_pad) {
        for (uint8_t i = 0; i < read_count; ++i)
            if (read[i].lane == lane && read[i].fifth_pad == fifth_pad) return;
        read[read_count++] = LaneRead{lane, fifth_pad};
    }

    // Makes this a fresh TickPads, built where it stands. Each parser's
    // push_timestamp calls it before reading a tick. Assigning TickPads()
    // would build a second one and then copy it over this one. The new one
    // is value-initialized, as TickPads() is, so every field and every byte
    // ends up as a fresh TickPads holds it.
    void reset() {
        static_assert(std::is_trivially_destructible_v<TickPads>,
                      "reset ends the old TickPads by building over it, with no destructor call");
        ::new (static_cast<void*>(this)) TickPads();
    }
};

// The facts about a whole drum chart that pick the conversion's branch: Clone
// Hero's track flags +0xA1 and +0xA2 (docs/clone-hero/01-reading-a-chart.md
// CR-18), and the song.ini switch that picks the five-lane branch on its own.
// Each reader works them out once, before its first chord: the .mid reader in
// midi_drum_chart_flags, the .chart reader in ChartParser::parse and
// ChartParser::load_sections.
struct DrumChartFlags {
    bool fifth_pad = false;  // a fifth-pad note on any difficulty
    bool pro_marks = false;  // a Pro Drums tom or cymbal marker
    // song.ini's five_lane_drums (ChartDrumKeys). Probes C and E on
    // v1.1.0.6142 (ch-mcp-runs/2026-11-12/five-lane) show the game takes the
    // five-lane branch whenever it is set, Pro marks or not, in a .chart too.
    bool five_lane_key = false;
};

// The five-lane conversion, Clone Hero's track step 0x215D450
// (docs/audit/note-shuffle/step0/open2-refute/f215D450.asm, rules NL-74 to
// NL-76 on docs/clone-hero/02-note-list.md): the one place a chart's raw pads
// become the chord's four lanes. It runs before the flam step and the disco
// flip, as the game converts at load and does those two later. Only the lane
// and the tom or cymbal mark change, so ghosts and accents stay on their
// notes. A cymbal is kept only where cymbal_counts says it counts, so with
// Pro Drums off a converted chart has none, as any other chart.
//
// The four-lane branch ends with the game's all-toms step (NL-74): on a chart
// with neither flag up every pad is a tom. A .chart reader's pads are toms
// already on such a chart, so the step changes only a .mid's.
Chord convert_drum_pads(const TickPads& raw, const DrumChartFlags& flags, bool pro) {
    Chord chord = raw.four;
    const std::optional<ChordNote>& fifth = raw.fifth.at(NoteColor::Green);
    const bool fourth_pad = chord.at(NoteColor::Green).has_value();
    const auto set_cymbal = [&](NoteColor color, bool cymbal) {
        std::optional<ChordNote>& note = chord.at(color);
        if (!note) return;
        note->cymbaltype = cymbal && cymbal_counts(color, pro) ? NoteCymbalType::Cymbal
                                                               : NoteCymbalType::Normal;
    };
    const bool five_lane = (flags.fifth_pad && !flags.pro_marks) || flags.five_lane_key;
    if (five_lane) {
        // Yellow and the fourth pad are cymbals, red and blue toms.
        set_cymbal(NoteColor::Yellow, true);
        set_cymbal(NoteColor::Blue, false);
        set_cymbal(NoteColor::Green, true);
    } else if (!flags.fifth_pad && !flags.pro_marks) {
        set_cymbal(NoteColor::Yellow, false);
        set_cymbal(NoteColor::Blue, false);
        set_cymbal(NoteColor::Green, false);
    }
    // Otherwise the four-lane branch keeps the first four pads as the reader
    // marked them. In both branches the fifth pad is a tom, on the green lane,
    // or on the blue lane when the fourth pad shares its tick.
    if (!fifth) return chord;
    ChordNote moved = *fifth;
    moved.cymbaltype = NoteCymbalType::Normal;
    moved.colortype = fourth_pad ? NoteColor::Blue : NoteColor::Green;
    if (!chord.at(moved.colortype)) {
        chord.insert_note(moved);
        return chord;
    }
    // A tick that also holds a blue note puts two blue toms on one lane. The
    // chord keeps the chart's own blue note. In the four-lane branch the game
    // gives the fifth pad that blue note's marks, so the two are alike. In the
    // five-lane branch the game keeps both until its track finalizer merges
    // them into one, or-ing their flags (NL-77, Q-14; probe D's 35 notes), so
    // the kept note also takes the fifth pad's ghost or accent, through the
    // chord's one owner of a second mark.
    if (five_lane) {
        if (moved.is_accent()) chord.apply_accent(moved.colortype);
        else if (moved.is_ghost()) chord.apply_ghost(moved.colortype);
    }
    return chord;
}

// The tick's read notes (TickPads::read) as lanes of the chord
// convert_drum_pads made from them. The conversion leaves each note of `four`
// on its lane, so a note `four` no longer holds is a kick the 2x Bass setting
// took out (Chord::apply_2x_bass), and it is left out. The fifth pad is on
// the one lane `converted` holds and `four` does not. When there is no such
// lane, the conversion kept the chart's own note on the fifth pad's lane, and
// the fifth pad is left out.
ChordReadOrder converted_read_order(const TickPads& raw, const Chord& converted) {
    std::optional<NoteColor> fifth_lane;
    for (const ChordNote& note : converted.note_list())
        if (!raw.four.at(note.colortype).has_value()) fifth_lane = note.colortype;
    ChordReadOrder order;
    for (uint8_t i = 0; i < raw.read_count; ++i) {
        const TickPads::LaneRead& read = raw.read[i];
        if (!read.fifth_pad) {
            if (raw.four.at(read.lane).has_value()) order.push_back(read.lane);
        } else if (fifth_lane) {
            order.push_back(*fifth_lane);
        }
    }
    return order;
}

// The order once the flam step (Chord::apply_flam_conversion) has turned the
// chord's one pad into two. Clone Hero 1.0's flam step leaves the flammed
// note in its place, on the pad it moves it to, and puts the added note right
// after it (code/4045/note_order.cs lines 116 to 167, the insert at line 165).
// For each of the seven pads that step flams, the moved note's pad is below
// the added note's in lane order, so the pad's place takes the flammed
// chord's two pads in note_list's order. A kick keeps its place.
ChordReadOrder flammed_read_order(const ChordReadOrder& order, const Chord& flammed) {
    ChordReadOrder out;
    for (NoteColor lane : order) {
        if (lane == NoteColor::Kick) out.push_back(lane);
        else
            for (const ChordNote& note : flammed.note_list())
                if (note.colortype != NoteColor::Kick) out.push_back(note.colortype);
    }
    return out;
}

// The order once the disco flip (Chord::apply_disco_flip) has run: each note
// keeps its place and takes the lane the flip moved it to. The flip moves each
// note by its own lane alone, so the lane is asked of the flip itself, on a
// chord holding that one note.
ChordReadOrder disco_flipped_read_order(const ChordReadOrder& order) {
    ChordReadOrder out;
    for (NoteColor lane : order) {
        Chord probe;
        probe.add_note(lane);
        probe.apply_disco_flip();
        out.push_back(probe.note_list()[0].colortype);
    }
    return out;
}

// Throws std::logic_error unless `order` holds each note of `chord` once, by
// its lane: a step in emit_chord_timestamp moved the chord's notes without
// moving the order's.
void require_read_order_matches(const ChordReadOrder& order, const Chord& chord) {
    const Chord::NoteList notes = chord.note_list();
    bool matches = order.size() == notes.size();
    for (const ChordNote& note : notes)
        matches = matches && std::count(order.begin(), order.end(), note.colortype) == 1;
    if (!matches) throw std::logic_error("a chord's file order does not hold its notes");
}

// Emit the tick's chord as a sequence timestamp, shared by both parsers. The
// raw pads are converted first (convert_drum_pads), by the chart's `flags`.
// `flam` is the rule the chart is read under when a flam marker covers the
// tick, and nothing when none does. Only the .mid path can pass a rule: MIDI
// charts carry a flam marker that converts the chord, while the .chart format
// has no such marker, so ChartParser always passes nothing.
// A disco section swaps red and yellow only under Pro Drums. That rule lives
// here, once, for both parsers (finding 250): `pro` is the Pro Drums setting
// and `in_disco` says whether a disco section of this difficulty covers the
// tick (DiscoSections).
//
// `rule` is the game version the chart is read under. Under Clone Hero 1.0's
// the chord's file order is kept too (Song::chord_file_order), because only
// 1.0's Note Shuffle walks it (NL-91 on docs/clone-hero/02-note-list.md).
// Each step below moves the order's notes as it moves the chord's.
void emit_chord_timestamp(Song& song, const TickPads& raw, const DrumChartFlags& flags,
                          int64_t tick, std::optional<FillDeadlineRule> flam, bool pro,
                          bool in_disco, bool solo, FillDeadlineRule rule) {
    const bool keep_file_order = rule == FillDeadlineRule::Ch10;
    Chord chord = convert_drum_pads(raw, flags, pro);
    ChordReadOrder order;
    if (keep_file_order) order = converted_read_order(raw, chord);
    if (flam) {
        const int before = chord.count();
        chord.apply_flam_conversion(*flam);
        if (keep_file_order && chord.count() != before) order = flammed_read_order(order, chord);
    }
    if (pro && in_disco) {
        chord.apply_disco_flip();
        if (keep_file_order) order = disco_flipped_read_order(order);
    }
    if (keep_file_order) {
        require_read_order_matches(order, chord);
        song.chord_file_order.push_back(order);
    }
    SongTimestamp ts;
    ts.chord = std::move(chord);
    ts.timecode = song.timecode(tick);
    ts.flag_solo = solo;
    song.sequence.push_back(std::move(ts));
}

}  // namespace

// Clone Hero's four names live in the chart codes table, with the rest of how a
// chart file spells them. Stage Tour's two have no chart codes, so their names
// live here; the game calls them Beginner and Expert+
// (docs/stage-tour/README.md, section 2).
const char* difficulty_name(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Beginner: return "Beginner";
        case Difficulty::ExpertPlus: return "Expert+";
        case Difficulty::Expert:
        case Difficulty::Hard:
        case Difficulty::Medium:
        case Difficulty::Easy: break;
    }
    return difficulty_chart_codes(difficulty).name;
}

std::optional<Difficulty> difficulty_from_name(std::string_view name,
                                               const std::vector<Difficulty>& among) {
    for (Difficulty d : among) {
        const std::string_view want = difficulty_name(d);
        if (equals_ci(name, want)) return d;
    }
    return std::nullopt;
}

std::optional<Difficulty> difficulty_from_name(std::string_view name) {
    static const std::vector<Difficulty> clone_hero(std::begin(kAllDifficulties),
                                                    std::end(kAllDifficulties));
    return difficulty_from_name(name, clone_hero);
}

namespace {
// The two ends of the no-notes sentence; no_notes_message writes them and
// no_notes_part reads them back.
constexpr std::string_view kNoNotesHead = "No ";
constexpr std::string_view kNoNotesTail = " in this chart.";
}  // namespace

std::string no_notes_message(Difficulty difficulty, bool prodrums) {
    return std::string(kNoNotesHead) + difficulty_name(difficulty) +
           (prodrums ? " Pro Drums" : " Drums") + " notes" + std::string(kNoNotesTail);
}

std::optional<std::string> no_notes_part(const std::string& message) {
    const size_t ends = kNoNotesHead.size() + kNoNotesTail.size();
    if (message.size() <= ends || !starts_with(message, kNoNotesHead) ||
        !ends_with(message, kNoNotesTail))
        return std::nullopt;
    return message.substr(kNoNotesHead.size(), message.size() - ends);
}

NoNotesError::NoNotesError(Difficulty difficulty, bool prodrums)
    : ChartFileError(ErrorKind::NoNotes, no_notes_message(difficulty, prodrums)) {}

namespace {

// The one test for "this name is missing": it is empty or holds the
// placeholder the scan stored for a missing one. Either way it reads
// kUnknownTitle.
std::string name_or_unknown(std::string name, std::string_view placeholder) {
    if (name.empty() || name == placeholder) return kUnknownTitle;
    return name;
}

}  // namespace

std::string title_or_unknown(std::string title) {
    return name_or_unknown(std::move(title), kOldTitlePlaceholder);
}

// ---- rich-text tags ---------------------------------------------------------

namespace {

struct RichTag {
    std::string_view name;
    bool takes_value;  // the opening tag is <name=value>
};

constexpr RichTag kRichTags[] = {
    {"color", true}, {"size", true}, {"b", false},   {"i", false},
    {"u", false},    {"s", false},   {"sub", false}, {"sup", false},
};

bool is_ascii_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// The byte length of the rich-text tag that starts at text[at] (a '<'), or 0
// when the text there is not one strip_rich_tags removes.
size_t rich_tag_length(std::string_view text, size_t at) {
    size_t i = at + 1;
    const bool closing = i < text.size() && text[i] == '/';
    if (closing) ++i;
    size_t name_end = i;
    while (name_end < text.size() && is_ascii_alpha(text[name_end])) ++name_end;
    if (name_end == i || name_end >= text.size()) return 0;

    const std::string name = to_lower_ascii(text.substr(i, name_end - i));
    for (const RichTag& tag : kRichTags) {
        if (name != tag.name) continue;
        if (text[name_end] == '>')
            return (closing || !tag.takes_value) ? name_end + 1 - at : 0;
        if (!closing && tag.takes_value && text[name_end] == '=') {
            const size_t close = text.find('>', name_end);
            const size_t reopen = text.find('<', name_end);
            if (close == std::string_view::npos || reopen < close) return 0;
            return close + 1 - at;
        }
        return 0;
    }
    return 0;
}

}  // namespace

std::string strip_rich_tags(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '<') {
            if (const size_t len = rich_tag_length(text, i)) {
                i += len;
                continue;
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    return out;
}

namespace {

// How every shown name is cleaned: the tags go and the ends are trimmed.
std::string clean_name(std::string_view text) { return trim(strip_rich_tags(text)); }

}  // namespace

std::string display_title(std::string_view title) {
    return title_or_unknown(clean_name(title));
}

std::string display_artist(std::string_view artist) {
    // display_title's rule, plus the artist placeholder the scan stores.
    return name_or_unknown(display_title(artist), kUnknownArtist);
}

std::string display_charter(std::string_view charter) {
    // The cleaned charter, then the same missing-name test as the artist.
    return name_or_unknown(clean_name(charter), kUnknownCharter);
}

std::string display_album(std::string_view album) { return clean_name(album); }

std::string artist_or_unknown(std::string artist) {
    return artist.empty() ? std::string(kUnknownArtist) : artist;
}

std::string charter_or_unknown(std::string charter) {
    return charter.empty() ? std::string(kUnknownCharter) : charter;
}

// ---- MidiParser ---------------------------------------------------------

namespace {

enum class MPhase { None, Time, Pre, PreDelayed, Notes, PostDelayed };

// What a MIDI message does to the parser, decided once when the message is
// classified and carried out later in its phase. A plain tagged struct, so a
// tick's handlers cost no allocation.
enum class MAct : uint8_t {
    None, Note, Kick, FillStart, StoreFillEnd, SpStart, SpEnd, Tom, Flam,
    Solo, Dynamics, Tempo, TimeSig, LaneStart, LaneEnd,
};

struct MOp {
    MPhase phase = MPhase::None;
    MAct act = MAct::None;
    NoteColor color = NoteColor::Kick;                  // Note, Tom
    NoteDynamicType dyn = NoteDynamicType::Normal;      // Note, Kick
    NoteCymbalType cymbal = NoteCymbalType::Normal;     // Tom
    bool flag = false;     // Kick: is2x; Flam/Solo: on; LaneStart/LaneEnd: double
    bool fifth_pad = false;  // Note: the fifth pad (TickPads::fifth)
    int64_t tick = 0;      // FillStart/StoreFillEnd/SpStart/SpEnd/Dynamics/Tempo/TimeSig/Lane*
    uint32_t tempo = 0;    // Tempo
    int num = 0, den = 0;  // TimeSig

    bool runs() const { return act != MAct::None; }
};

MOp mop(MPhase phase, MAct act) {
    MOp op;
    op.phase = phase;
    op.act = act;
    return op;
}

MOp mop_note(NoteColor color, NoteDynamicType dyn, bool fifth_pad = false) {
    MOp op = mop(MPhase::Notes, MAct::Note);
    op.color = color;
    op.dyn = dyn;
    op.fifth_pad = fifth_pad;
    return op;
}

MOp mop_kick(NoteDynamicType dyn, bool is2x) {
    MOp op = mop(MPhase::Notes, MAct::Kick);
    op.dyn = dyn;
    op.flag = is2x;
    return op;
}

MOp mop_tick(MPhase phase, MAct act, int64_t tick) {
    MOp op = mop(phase, act);
    op.tick = tick;
    return op;
}

MOp mop_flag(MAct act, bool on) {
    MOp op = mop(MPhase::Pre, act);
    op.flag = on;
    return op;
}

MOp mop_tom(NoteColor color, NoteCymbalType cymbal) {
    MOp op = mop(MPhase::Pre, MAct::Tom);
    op.color = color;
    op.cymbal = cymbal;
    return op;
}

}  // namespace

// The one table of how each difficulty is spelled in a chart file, in
// Difficulty enum order. All four difficulties share the one drum track
// (MidiFile::drums_track); each owns a block of five pitches starting at its
// kick (kick, then the four pads). Its 2x kick sits one below the kick
// (DifficultyChartCodes::kick2x_pitch).
namespace {
constexpr DifficultyChartCodes kDifficultyChartCodes[] = {
    {"Expert", 96, '3'},
    {"Hard", 84, '2'},
    {"Medium", 72, '1'},
    {"Easy", 60, '0'},
};
static_assert(std::size(kDifficultyChartCodes) == std::size(kAllDifficulties));
}  // namespace

const DifficultyChartCodes& difficulty_chart_codes(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Beginner:
        case Difficulty::ExpertPlus:
            throw std::logic_error(std::string("difficulty_chart_codes: ") + difficulty_name(difficulty) +
                                   " is a Stage Tour difficulty, and no Clone Hero chart spells it");
        case Difficulty::Expert:
        case Difficulty::Hard:
        case Difficulty::Medium:
        case Difficulty::Easy: break;
    }
    const auto i = static_cast<size_t>(difficulty);
    return kDifficultyChartCodes[i < std::size(kDifficultyChartCodes) ? i : 0];
}

namespace {

int difficulty_base_pitch(Difficulty difficulty) {
    return difficulty_chart_codes(difficulty).kick_pitch;
}

// A difficulty's pads sit on the pitches just above its kick: red, yellow,
// blue, the fourth pad and, this many above the kick, the fifth pad (TickPads
// names them). Clone Hero's pitch-to-type map says so
// (docs/audit/note-shuffle/step0/open2/midi_type_table.txt).
constexpr int kFifthPadAboveKick = 5;

// Whether `pitch` is the fifth pad of any difficulty in kDifficultyChartCodes.
// One on any difficulty raises the chart's first flag (DrumChartFlags), so it
// is read whichever difficulty is parsed.
constexpr bool is_midi_fifth_pad_pitch(int pitch) {
    for (const auto& d : kDifficultyChartCodes)
        if (pitch == d.kick_pitch + kFifthPadAboveKick) return true;
    return false;
}

// The marker pitches every difficulty shares on the drum track, each named
// once. kMarkerPitches is the one list of them: is_handled_note reads it, the
// note-off gate in midi_note_is_read reads it, and both of MidiParser::optype's
// switches use these names as their case labels.
constexpr int kSoloMarkerPitch = 103;
constexpr int kFlamMarkerPitch = 109;
constexpr int kYellowTomMarkerPitch = 110;
constexpr int kBlueTomMarkerPitch = 111;
constexpr int kGreenTomMarkerPitch = 112;
constexpr int kSpMarkerPitch = 116;
constexpr int kFillMarkerPitch = 120;
// Drum lanes (Song::drum_lanes): a single lane and a double lane, held from
// note-on to note-off. The note-on's velocity says which difficulties show
// it (midi_lane_lowest_difficulty).
constexpr int kSingleLaneMarkerPitch = 126;
constexpr int kDoubleLaneMarkerPitch = 127;
constexpr int kMarkerPitches[] = {
    kSoloMarkerPitch,     kFlamMarkerPitch, kYellowTomMarkerPitch, kBlueTomMarkerPitch,
    kGreenTomMarkerPitch, kSpMarkerPitch,   kFillMarkerPitch,      kSingleLaneMarkerPitch,
    kDoubleLaneMarkerPitch,
};

// The lowest difficulty a .mid drum lane shows on, from its note-on
// velocity: Clone Hero's rule, which the user chose for the Preview's lanes.
// The lane shows on that difficulty and every one above it.
Difficulty midi_lane_lowest_difficulty(int velocity) {
    if (velocity >= 21 && velocity <= 30) return Difficulty::Easy;
    if (velocity >= 31 && velocity <= 40) return Difficulty::Medium;
    if (velocity >= 41 && velocity <= 50) return Difficulty::Hard;
    return Difficulty::Expert;
}

// Whether a lane whose lowest difficulty is `lowest` shows at `difficulty`.
// Difficulty lists the hardest first, so every difficulty at or before
// `lowest` in it is at least as hard.
bool midi_lane_shows_at(Difficulty lowest, Difficulty difficulty) {
    return static_cast<int>(difficulty) <= static_cast<int>(lowest);
}

constexpr int lowest_marker_pitch() {
    int lowest = kMarkerPitches[0];
    for (int pitch : kMarkerPitches)
        if (pitch < lowest) lowest = pitch;
    return lowest;
}
// The solo marker divides the pitches: no marker sits below it and no pad at
// or above it. So no pad pitch is also a marker, and the note-off gate
// (midi_note_is_read) drops every pad's note-off.
static_assert(lowest_marker_pitch() == kSoloMarkerPitch,
              "a marker below the solo marker would change the note-off gate");
constexpr int highest_pad_pitch() {
    int highest = 0;
    for (const auto& d : kDifficultyChartCodes)
        if (d.kick_pitch + kFifthPadAboveKick > highest) highest = d.kick_pitch + kFifthPadAboveKick;
    return highest;
}
static_assert(highest_pad_pitch() < kSoloMarkerPitch,
              "a pad pitch at or above the solo marker would change the note-off gate");

// True for a .mid drum-track pitch the marker table holds: a marker shared by
// every difficulty rather than a note.
bool is_midi_marker_pitch(int pitch) {
    return std::find(std::begin(kMarkerPitches), std::end(kMarkerPitches), pitch) !=
           std::end(kMarkerPitches);
}

}  // namespace

bool MidiMarkerPitches::holds(int pitch) { return is_midi_marker_pitch(pitch); }

namespace {

// `base` is the difficulty's kick pitch and `kick2x` its 2x kick pitch, both
// from difficulty_chart_codes. The kick and its pads (kFifthPadAboveKick) are
// the note pitches, and the 2x kick sits one below the kick. The rest are the
// shared markers (is_midi_marker_pitch). A pitch outside this set belongs to
// another difficulty (or to another instrument) and is not read into a chord,
// so Expert's 95 is never read below Expert: Clone Hero reads each 2x kick
// only into its own difficulty (D20; 0x2155050 at 0x21555CD).
bool is_handled_note(int note, int base, int kick2x) {
    if (note >= base && note <= base + kFifthPadAboveKick) return true;
    if (note == kick2x) return true;
    return is_midi_marker_pitch(note);
}

// Whether the MIDI parser reads a note message at this pitch. `on` is
// Message::is_note_on. A note-on is read on any handled pitch, and on any
// difficulty's fifth pad, which midi_drum_chart_flags looks for; only a marker
// is read on a note-off: a pad or 2x kick note-off is dropped (see the
// static_assert beside kMarkerPitches). MidiParser::optype and the lean read's
// filter (parse_mid_lean) both ask here.
bool midi_note_is_read(int pitch, bool on, int base, int kick2x) {
    if (on && is_midi_fifth_pad_pitch(pitch)) return true;
    return on ? is_handled_note(pitch, base, kick2x) : is_midi_marker_pitch(pitch);
}

// The chart's two flags (DrumChartFlags), from the whole drum track before any
// chord is read: a note-on of any difficulty's fifth pad raises the first and
// a tom marker the second, as Clone Hero's .mid drum reader raises them
// (docs/clone-hero/code/6142/mid_drum_reader_2155050.md, lines 124 to 147 and
// 270 of its listing).
//
// The two flags do not start at zero in a .mid: the reader starts them from
// song.ini's five_lane_drums and pro_drums (`keys`), and the track can only
// raise them (mid_drum_reader_2155050.asm lines 80 to 99, CR-18 in
// docs/clone-hero/01-reading-a-chart.md). pro_drums's
// part in that is read from the game's code and not yet seen in a run: no
// probe has played a .mid with a fifth pad and pro_drums = True.
DrumChartFlags midi_drum_chart_flags(const MidiTrack& track, const ChartDrumKeys& keys) {
    DrumChartFlags flags;
    flags.fifth_pad = keys.five_lane_drums;
    flags.pro_marks = keys.pro_drums;
    flags.five_lane_key = keys.five_lane_drums;
    for (const Message& msg : track.messages) {
        if (!msg.is_note_on()) continue;
        if (is_midi_fifth_pad_pitch(msg.note)) flags.fifth_pad = true;
        if (msg.note == kYellowTomMarkerPitch || msg.note == kBlueTomMarkerPitch ||
            msg.note == kGreenTomMarkerPitch)
            flags.pro_marks = true;
    }
    return flags;
}

}  // namespace

// Outside the unnamed namespace so Song can name it as a friend: it writes
// Song's stored ticks and calls Song::check_activations.
class MidiParser {
public:
    // `speed_percent` is the chart reading's song speed (ChartReading).
    MidiParser(const core::Rules& rules, FillDeadlineRule fills, int speed_percent)
        : rules_(rules), fills_rule_(fills), speed_percent_(speed_percent) {}
    Song parse(const MidiFile& mid, bool pro, bool bass2x, Difficulty difficulty,
               const ChartDrumKeys& keys);

private:
    const core::Rules& rules_;
    FillDeadlineRule fills_rule_;
    int speed_percent_;

    MOp optype(const Message& msg, int64_t tick);
    void push_timestamp(int64_t tick);
    void run(const MOp& op);
    void run_ops(const std::vector<MOp>& ops);

    // op_* handlers
    void op_enable_dynamics(int64_t tick) {
        if (dynamics_enabled_) return;  // a second tag changes nothing
        dynamics_enabled_ = true;
        if (marks_before_tag_ > 0) {
            song_->dynamics_late_tag_tick = tick;
            song_->dynamics_marks_before_tag = marks_before_tag_;
        }
    }
    void op_tempo(int64_t tick, uint32_t miditempo) {
        song_->bpm_changes[tick] = 60000000.0 / static_cast<double>(miditempo);
    }
    void op_timesig(int64_t tick, int numerator, int denominator) {
        apply_timesig(*song_, tick, numerator, denominator);
    }
    void op_fillstart(int64_t tick) { fill_start_tick_ = tick; }
    // The fill marker's note-off: the fill is recorded whole and placed once
    // every chord is read (place_authored_fills). A note-off with no fill
    // open records nothing.
    void op_store_fillend(int64_t tick) {
        if (fill_start_tick_) fills_.push_back({*fill_start_tick_, tick});
        fill_start_tick_.reset();
    }
    void op_sp_start(int64_t tick) { sp_start_tick_ = tick; }
    void op_sp_end(int64_t end_tick) {
        // A note-off with no phrase open (a stray 116 off) closes nothing.
        if (sp_start_tick_) close_sp_phrase(*song_, *sp_start_tick_, end_tick);
        sp_start_tick_.reset();
    }
    void op_tom(NoteColor color, NoteCymbalType cymbal) {
        flag_cymbals_[static_cast<int>(color) - 1] = cymbal;
    }
    void op_flam(bool enabled) { flag_flam_ = enabled; }
    void op_solo(bool on) { flag_solo_ = on; }
    // A drum lane's note-on and note-off. The lane is recorded whole at its
    // note-off and lit in the loader tail (light_drum_lanes). A note-off
    // with no lane open records nothing, and a lane never closed is dropped,
    // as an open fill is.
    void op_lane_start(int64_t tick, bool double_lane) { lane_start_tick_[double_lane] = tick; }
    void op_lane_end(int64_t tick, bool double_lane) {
        std::optional<int64_t>& start = lane_start_tick_[double_lane];
        if (start) lanes_.push_back({*start, tick, double_lane, {}});
        start.reset();
    }
    // A pad note. The fifth pad takes no tom marker: the conversion makes it
    // a tom whatever the markers say (convert_drum_pads).
    void op_note(NoteColor color, NoteDynamicType dyn, bool fifth_pad) {
        ChordNote& note = pads_.pads(fifth_pad).add_note(color);  // may throw ChartFileError
        pads_.note_read(color, fifth_pad);
        note.dynamictype = dynamics_enabled_ ? dyn : NoteDynamicType::Normal;
        // A ghost or accent velocity before the tag: Clone Hero prices it as
        // plain, and the Dynamics tab reports how many there were.
        if (!dynamics_enabled_ && dyn != NoteDynamicType::Normal) ++marks_before_tag_;
        if (!fifth_pad && cymbal_counts(color, mode_pro_))
            note.cymbaltype = flag_cymbals_[static_cast<int>(color) - 1];
    }
    // A kick, a 2x kick when `is2x`. Chord::add_kick merges a 2x kick and a
    // normal kick on one tick into one kick, so a mark before the tag counts
    // once for it, as for any other note.
    void op_kick(NoteDynamicType dyn, bool is2x) {
        pads_.four.add_kick(is2x, dynamics_enabled_ ? dyn : NoteDynamicType::Normal);  // may throw
        pads_.note_read(NoteColor::Kick, false);
        if (!dynamics_enabled_ && dyn != NoteDynamicType::Normal && !kick_mark_before_tag_) {
            ++marks_before_tag_;
            kick_mark_before_tag_ = true;
        }
    }
    // Once the tick's notes are read: the 2x Bass setting may remove the kick
    // (Chord::apply_2x_bass). A removed kick is never priced, so a mark it
    // had before the tag stops counting, and comes out of the tag's count too
    // when the tag was read on this tick after it.
    void apply_2x_bass(int64_t tick) {
        if (!pads_.four.apply_2x_bass(mode_bass2x_) || !kick_mark_before_tag_) return;
        --marks_before_tag_;
        if (song_->dynamics_late_tag_tick != std::optional<int64_t>(tick)) return;
        if (--song_->dynamics_marks_before_tag == 0) song_->dynamics_late_tag_tick.reset();
    }

    Song* song_ = nullptr;
    bool mode_pro_ = false;
    bool mode_bass2x_ = false;
    int base_ = 0;          // set by parse() from difficulty_chart_codes
    int kick2x_pitch_ = 0;  // set by parse() from difficulty_chart_codes
    Difficulty difficulty_ = Difficulty::Expert;  // set by parse()
    DrumChartFlags flags_;  // set by parse() from midi_drum_chart_flags

    TickPads pads_;
    std::vector<const Message*> msg_buffer_;
    // One bucket per phase that push_timestamp runs, reused tick to tick so
    // their storage is allocated once per parse, not once per tick.
    std::vector<MOp> pre_, pre_delayed_, notes_, post_delayed_;
    bool flag_solo_ = false;
    std::array<NoteCymbalType, Chord::kLanes> flag_cymbals_{};
    bool flag_flam_ = false;
    // The difficulty's disco sections, filled from the whole drum track
    // before the first chord (parse()).
    std::optional<DiscoSections> disco_;
    std::optional<int64_t> fill_start_tick_;
    std::vector<AuthoredFill> fills_;  // every authored fill, placed after pass 2
    bool dynamics_enabled_ = false;
    int marks_before_tag_ = 0;  // ghost/accent velocities read before the tag
    bool kick_mark_before_tag_ = false;  // this tick's kick counted in marks_before_tag_
    std::optional<int64_t> sp_start_tick_;
    // The open single [0] and double [1] lane's note-on tick, and every lane
    // closed so far, handed on unlit after pass 2.
    std::array<std::optional<int64_t>, 2> lane_start_tick_{};
    std::vector<DrumLane> lanes_;
};

MOp MidiParser::optype(const Message& msg, int64_t tick) {
    using MType = Message::Type;
    const bool is_channel = (msg.type == MType::NoteOn || msg.type == MType::NoteOff);

    if (is_channel) {
        const int note = msg.note;
        const bool is_noteon = msg.is_note_on();
        if (!midi_note_is_read(note, is_noteon, base_, kick2x_pitch_)) return {};

        if (is_noteon) {
            const int velocity = msg.velocity;
            // The difficulty's own note pitches come first: base is the kick,
            // the next four are Red/Yellow/Blue/Green (the fourth pad), and
            // the one after them the fifth pad, held apart in TickPads.
            // Clone Hero reads the kick's velocity exactly as it reads a
            // pad's: 127 is an accent, 1 is a ghost, and both score double.
            const NoteDynamicType vel_dyn =
                velocity == 127   ? NoteDynamicType::Accent
                : velocity == 1   ? NoteDynamicType::Ghost
                                  : NoteDynamicType::Normal;
            if (note == base_) return mop_kick(vel_dyn, false);
            if (note > base_ && note < base_ + kFifthPadAboveKick) {
                // base+1 -> Red(2), as 97 -> Red(2) on Expert.
                NoteColor color = static_cast<NoteColor>(note - base_ + 1);
                return mop_note(color, vel_dyn);
            }
            if (note == base_ + kFifthPadAboveKick)
                return mop_note(NoteColor::Green, vel_dyn, /*fifth_pad=*/true);
            // The difficulty's own 2x kick, read whatever the 2x Bass setting:
            // it can take a normal kick on its tick with it (D105).
            if (note == kick2x_pitch_) return mop_kick(vel_dyn, true);
            switch (note) {
                case kFillMarkerPitch:
                    return mop_tick(MPhase::PostDelayed, MAct::FillStart, tick);
                case kSpMarkerPitch:
                    return mop_tick(sp_start_tick_.has_value() ? MPhase::PreDelayed
                                                               : MPhase::Pre,
                                    MAct::SpStart, tick);
                case kGreenTomMarkerPitch: return mop_tom(NoteColor::Green, NoteCymbalType::Normal);
                case kBlueTomMarkerPitch: return mop_tom(NoteColor::Blue, NoteCymbalType::Normal);
                case kYellowTomMarkerPitch: return mop_tom(NoteColor::Yellow, NoteCymbalType::Normal);
                case kFlamMarkerPitch: return mop_flag(MAct::Flam, true);
                case kSoloMarkerPitch: return mop_flag(MAct::Solo, true);
                case kSingleLaneMarkerPitch:
                case kDoubleLaneMarkerPitch: {
                    // A lane this difficulty does not show opens nothing, so
                    // its note-off closes nothing.
                    if (!midi_lane_shows_at(midi_lane_lowest_difficulty(velocity), difficulty_))
                        return {};
                    MOp op = mop_tick(MPhase::Pre, MAct::LaneStart, tick);
                    op.flag = note == kDoubleLaneMarkerPitch;
                    return op;
                }
                default:
                    return {};
            }
        }

        // A note-off.
        switch (note) {
            case kFillMarkerPitch:
                return mop_tick(MPhase::Pre, MAct::StoreFillEnd, tick);
            case kSpMarkerPitch:
                return mop_tick(sp_start_tick_.has_value() ? MPhase::Pre
                                                           : MPhase::PreDelayed,
                                MAct::SpEnd, tick);
            case kGreenTomMarkerPitch: return mop_tom(NoteColor::Green, NoteCymbalType::Cymbal);
            case kBlueTomMarkerPitch: return mop_tom(NoteColor::Blue, NoteCymbalType::Cymbal);
            case kYellowTomMarkerPitch: return mop_tom(NoteColor::Yellow, NoteCymbalType::Cymbal);
            case kFlamMarkerPitch: return mop_flag(MAct::Flam, false);
            case kSoloMarkerPitch:
                // A MIDI solo marker covers ticks up to its note-off, not
                // including it: end the solo before this tick's notes.
                // Pinned by ".mid: the note on the solo marker's note-off
                // tick is outside the solo".
                return mop_flag(MAct::Solo, false);
            case kSingleLaneMarkerPitch:
            case kDoubleLaneMarkerPitch: {
                MOp op = mop_tick(MPhase::Pre, MAct::LaneEnd, tick);
                op.flag = note == kDoubleLaneMarkerPitch;
                return op;
            }
            default:
                return {};
        }
    }

    // Meta family. Text-attribute metas carry `str`; name-attribute metas do
    // not match Python's `MetaMessage(text=...)` patterns.
    if (msg.str_attr == Message::StrAttr::Text) {
        const std::string& t = msg.str;
        // The tag runs with the notes, in file order, so a note written
        // before it at the same tick stays plain, as in Clone Hero, which
        // reads the flag at each note-on (0x21555F1).
        if (is_dynamics_marker(t)) return mop_tick(MPhase::Notes, MAct::Dynamics, tick);
    }
    if (msg.type == MType::SetTempo) {
        MOp op = mop_tick(MPhase::Time, MAct::Tempo, tick);
        op.tempo = msg.tempo;
        return op;
    }
    if (msg.type == MType::TimeSignature) {
        MOp op = mop_tick(MPhase::Time, MAct::TimeSig, tick);
        op.num = msg.numerator;
        op.den = msg.denominator;
        return op;
    }
    return {};
}

void MidiParser::run(const MOp& op) {
    switch (op.act) {
        case MAct::None: break;
        case MAct::Note: op_note(op.color, op.dyn, op.fifth_pad); break;
        case MAct::Kick: op_kick(op.dyn, op.flag); break;
        case MAct::FillStart: op_fillstart(op.tick); break;
        case MAct::StoreFillEnd: op_store_fillend(op.tick); break;
        case MAct::SpStart: op_sp_start(op.tick); break;
        case MAct::SpEnd: op_sp_end(op.tick); break;
        case MAct::Tom: op_tom(op.color, op.cymbal); break;
        case MAct::Flam: op_flam(op.flag); break;
        case MAct::Solo: op_solo(op.flag); break;
        case MAct::Dynamics: op_enable_dynamics(op.tick); break;
        case MAct::Tempo: op_tempo(op.tick, op.tempo); break;
        case MAct::TimeSig: op_timesig(op.tick, op.num, op.den); break;
        case MAct::LaneStart: op_lane_start(op.tick, op.flag); break;
        case MAct::LaneEnd: op_lane_end(op.tick, op.flag); break;
    }
}

void MidiParser::run_ops(const std::vector<MOp>& ops) {
    for (const MOp& op : ops) {
        try {
            run(op);
        } catch (const ChartFileError&) {
        }
    }
}

void MidiParser::push_timestamp(int64_t tick) {
    pads_.reset();
    kick_mark_before_tag_ = false;

    pre_.clear();
    pre_delayed_.clear();
    notes_.clear();
    post_delayed_.clear();
    for (const Message* msg : msg_buffer_) {
        MOp op = optype(*msg, tick);
        if (!op.runs()) continue;
        switch (op.phase) {
            case MPhase::Pre: pre_.push_back(op); break;
            case MPhase::PreDelayed: pre_delayed_.push_back(op); break;
            case MPhase::Notes: notes_.push_back(op); break;
            case MPhase::PostDelayed: post_delayed_.push_back(op); break;
            default: break;  // Time / None: not run from push_timestamp.
        }
    }

    run_ops(pre_);
    run_ops(pre_delayed_);
    run_ops(notes_);
    apply_2x_bass(tick);

    if (pads_.count())
        emit_chord_timestamp(*song_, pads_, flags_, tick,
                             flag_flam_ ? std::optional<FillDeadlineRule>(fills_rule_) : std::nullopt,
                             mode_pro_, disco_->covers(tick), flag_solo_, fills_rule_);

    run_ops(post_delayed_);

    msg_buffer_.clear();
}

namespace {

// Whether the drum track's timestamp so far ends before `msg`: the one owner
// of where one .mid timestamp gives way to the next.
bool opens_timestamp(const Message& msg) {
    return msg.time != 0;
}

}  // namespace

Song MidiParser::parse(const MidiFile& mid, bool pro, bool bass2x,
                       Difficulty difficulty, const ChartDrumKeys& keys) {
    mode_pro_ = pro;
    mode_bass2x_ = bass2x;
    base_ = difficulty_base_pitch(difficulty);
    kick2x_pitch_ = difficulty_chart_codes(difficulty).kick2x_pitch();
    difficulty_ = difficulty;

    Song song(mid.ticks_per_beat);
    song_ = &song;

    // Pass 1: tempo/time-signature marks from the timing track.
    int64_t elapsed = 0;
    for (const Message& msg : mid.timing_track().messages) {
        elapsed += msg.time;
        MOp op = optype(msg, elapsed);
        if (op.phase == MPhase::Time && op.runs()) run(op);
    }
    // The speed goes in before the timing is built, which reads it.
    song.set_speed_percent(speed_percent_);
    song.build_timing();

    // The coda tick, before the drum pass places fills, because the events
    // track may come after the drum track in the file. Clone Hero's events
    // reader (0x21544E0) trims the text and keeps the first coda; a body in
    // brackets loses one pair. Pass 3 reads the same track for other events.
    std::optional<int64_t> coda_tick;
    if (const MidiTrack* const events = mid.events_track()) {
        int64_t at = 0;
        for (const Message& msg : events->messages) {
            at += msg.time;
            if (msg.str_attr != Message::StrAttr::Text) continue;
            std::string_view body = trim_view(msg.str);
            if (body.size() >= 2 && body.front() == '[' && body.back() == ']')
                body = body.substr(1, body.size() - 2);
            if (is_coda_event(body)) {
                coda_tick = at;
                break;
            }
        }
    }

    // Pass 2: the drum track.
    if (const MidiTrack* const drums = mid.drums_track()) {
        const MidiTrack& track = *drums;
        flags_ = midi_drum_chart_flags(track, keys);
        elapsed = 0;
        msg_buffer_.clear();
        flag_solo_ = false;
        // Every text event of the track goes to the disco sections first, in
        // file order, since a section's end may come after the notes it
        // covers.
        disco_.emplace(difficulty, fills_rule_);
        {
            int64_t at = 0;
            for (const Message& msg : track.messages) {
                at += msg.time;
                if (msg.str_attr == Message::StrAttr::Text)
                    disco_->add_mid(at, msg.str, msg.type == Message::Type::Text);
            }
        }
        disco_->finish();
        flag_cymbals_[static_cast<int>(NoteColor::Green) - 1] =
            NoteCymbalType::Cymbal;
        flag_cymbals_[static_cast<int>(NoteColor::Blue) - 1] =
            NoteCymbalType::Cymbal;
        flag_cymbals_[static_cast<int>(NoteColor::Yellow) - 1] =
            NoteCymbalType::Cymbal;
        dynamics_enabled_ = false;
        fill_start_tick_.reset();
        fills_.clear();
        lane_start_tick_ = {};
        lanes_.clear();
        marks_before_tag_ = 0;
        // push_timestamp runs at each tick change and once at the end, and
        // emits at most one chord each time, so that count sizes the sequence
        // once.
        size_t pushes = 1;
        for (const Message& msg : track.messages)
            if (opens_timestamp(msg)) ++pushes;
        song.sequence.reserve(pushes);
        for (const Message& msg : track.messages) {
            if (opens_timestamp(msg)) {
                push_timestamp(elapsed);
                elapsed += msg.time;
            }
            msg_buffer_.push_back(&msg);
        }
        push_timestamp(elapsed);
        place_authored_fills(song, fills_, rules_.fill_land_slop_beats, coda_tick, fills_rule_);
        song.dynamics_enabled = dynamics_enabled_;
    }

    // Pass 3: practice sections and the end event, which live on the events
    // track as bracketed text metas. Sections are sorted once at the end; the
    // first end event is kept.
    if (const MidiTrack* const events = mid.events_track()) {
        elapsed = 0;
        for (const Message& msg : events->messages) {
            elapsed += msg.time;
            if (msg.str_attr != Message::StrAttr::Text) continue;
            const std::string& s = msg.str;
            if (s.size() < 2 || s.front() != '[' || s.back() != ']') continue;
            const std::string_view body = std::string_view(s).substr(1, s.size() - 2);
            if (is_end_event(body) && !song.end_event_tick_.has_value())
                song.end_event_tick_ = elapsed;
            std::string name;
            if (section_name_of(body, SectionReader::Mid, &name))
                song.practice_sections.push_back({elapsed, name});
        }
    }
    sort_practice_sections(song.practice_sections);
    song.last_note_end_tick_ = mid.last_note_end_tick();
    song.solo_sections = find_solo_sections(song.sequence);
    // Unlit: the loader tail picks their pads (finish_loaded_song).
    song.drum_lanes = std::move(lanes_);

    song.check_activations(rules_, fills_rule_);
    return song;
}

// ---- ChartParser --------------------------------------------------------

namespace {

// What one `key = value` line of a .chart says. Prop is a named property
// (its key is not a tick); None is a tick line that says nothing the readers
// use (an empty value, a word they don't know, or a known word with the wrong
// number of words). Every other kind is one event form.
enum class LineKind : uint8_t {
    Prop, None, TimeSig, Tempo, SoloStart, SoloEnd, Event, Note, Phrase,
};

// One classified line, as classify_chart_line reads it: a flat value, so the
// drum section is held as one vector of these.
struct ChartLine {
    int64_t tick = 0;
    LineKind kind = LineKind::None;
    int value = 0;       // Note, Phrase: the N or S number; TimeSig: numerator
    int den = 0;         // TimeSig: denominator
    int64_t length = 0;  // Note, Phrase
    double bpm = 0;      // Tempo
};

// The whitespace-separated words of an event value, as views into it. Only
// the first four are kept (no event reads further); `count` is the full count,
// which the event forms check exactly.
struct ChartWords {
    std::array<std::string_view, 4> w{};
    size_t count = 0;
};

ChartWords split_ws_view(std::string_view s) {
    ChartWords out;
    size_t i = 0, n = s.size();
    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        size_t start = i;
        while (i < n && !std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i > start) {
            if (out.count < out.w.size()) out.w[out.count] = s.substr(start, i - start);
            ++out.count;
        }
    }
    return out;
}

// A .chart `TS n` line with no second number: a missing exponent is 2 (a
// quarter note), per the .chart format, so `TS 3` is 3/4. This is a rule about
// how the file spells a written line, not Song's default meter
// (kDefaultTimeSig*), which is the meter before any line is written. The two
// are kept apart on purpose: if Song's default ever changed, `TS 3` in a file
// would still mean 3/4. The exponent still goes through timesig_denominator.
constexpr int kChartTsMissingExponent = 2;

// std::stoi / std::stoll on one word, with their exact acceptance rules
// (leading digits read, trailing junk ignored, throws on no digits). A plain
// number takes the fast path; everything else is the std call itself.
int word_stoi(std::string_view w) {
    int64_t v = 0;
    size_t used = 0;
    if (fast_leading_int(w, kFastIntDigits, v, used)) return static_cast<int>(v);
    return std::stoi(std::string(w));
}
long long word_stoll(std::string_view w) {
    int64_t v = 0;
    size_t used = 0;
    if (fast_leading_int(w, kFastLongLongDigits, v, used)) return v;
    return std::stoll(std::string(w));
}

// The one rule for what a .chart line says. Both sides arrive already
// trimmed. A disco marker is a text event here; the drum section hands its
// text to DiscoSections (load_sections). A number that std::stoi or
// std::stoll refuses throws their exception here, whichever section the line
// sits in. When `event` is given and the line is a generic text event, it gets
// the event's payload: the value with its leading "E" and any surrounding
// quotes taken off.
ChartLine classify_chart_line(std::string_view keystr, std::string_view valuestr,
                              std::string_view* event) {
    ChartLine out;
    if (!try_parse_int(keystr, out.tick)) {
        out.kind = LineKind::Prop;
        return out;
    }

    const ChartWords t = split_ws_view(valuestr);
    if (t.count == 0) return out;
    const std::string_view t0 = t.w[0];

    if (t0 == "TS" && t.count == 2) {
        out.kind = LineKind::TimeSig;
        out.value = word_stoi(t.w[1]);
        out.den = timesig_denominator(kChartTsMissingExponent);
    } else if (t0 == "TS" && t.count == 3) {
        out.kind = LineKind::TimeSig;
        out.value = word_stoi(t.w[1]);
        out.den = timesig_denominator(word_stoi(t.w[2]));
    } else if (t0 == "B" && t.count == 2) {
        out.kind = LineKind::Tempo;
        out.bpm = static_cast<double>(word_stoll(t.w[1])) / 1000.0;
    } else if (t0 == "E" && t.count == 2 && t.w[1] == "solo") {
        out.kind = LineKind::SoloStart;
    } else if (t0 == "E" && t.count == 2 && t.w[1] == "soloend") {
        out.kind = LineKind::SoloEnd;
    } else if (t0 == "E") {
        // Generic text event: no gameplay effect, but [Events] carries the
        // practice-section markers here.
        out.kind = LineKind::Event;
        if (event) {
            std::string_view rest = trim_view(valuestr.substr(1));
            if (rest.size() >= 2 && rest.front() == '"' && rest.back() == '"')
                rest = rest.substr(1, rest.size() - 2);
            *event = rest;
        }
    } else if (t0 == "N" && t.count == 3) {
        out.kind = LineKind::Note;
        out.value = word_stoi(t.w[1]);
        out.length = word_stoll(t.w[2]);
    } else if (t0 == "S" && t.count == 3) {
        out.kind = LineKind::Phrase;
        out.value = word_stoi(t.w[1]);
        out.length = word_stoll(t.w[2]);
    }
    return out;
}

// A line of a section kept whole (ChartParser::load_sections says which): the
// line as classify_chart_line reads it, and for a named property its key and raw
// (trimmed) value. Each reader of a property applies its own one number rule
// (Resolution, Offset).
struct ChartDataEntry {
    ChartLine line;
    std::string key_name;
    std::string property_str;

    ChartDataEntry(std::string_view keystr, std::string_view valuestr)
        : line(classify_chart_line(keystr, valuestr, nullptr)) {
        if (line.kind == LineKind::Prop) {
            key_name = std::string(keystr);
            property_str = std::string(valuestr);
        }
    }

    bool is_tick_data() const { return line.kind != LineKind::Prop; }
};

// A section kept whole. ChartParser::load_sections says which sections are
// kept this way and which are read into lighter forms.
struct ChartSection {
    std::string name;
    std::vector<int64_t> tick_order;
    std::unordered_map<int64_t, std::vector<ChartDataEntry>> tick_data;
    std::unordered_map<std::string, std::vector<ChartDataEntry>> prop_data;

    // Takes the entry by value and moves it into place: no copy per entry.
    void add(ChartDataEntry e) {
        if (e.is_tick_data()) {
            const int64_t key = e.line.tick;
            auto [it, inserted] = tick_data.try_emplace(key);
            if (inserted) tick_order.push_back(key);
            it->second.push_back(std::move(e));
        } else {
            std::vector<ChartDataEntry>& v = prop_data[e.key_name];
            v.push_back(std::move(e));
        }
    }
};

enum class CPhase { None, Time, Notes, NoteMods, Pre, Post, PostDelayed };

// What a .chart event does, decided when it is classified and carried out in
// its phase: a plain tagged struct, so a tick's handlers cost no allocation.
enum class CAct : uint8_t {
    None, Tempo, TimeSig, Solo, Note, Kick, Accent, Ghost, Cymbal,
    SpStart, SpEnd, FillStart, Lane,
};

struct COp {
    CPhase phase = CPhase::None;
    CAct act = CAct::None;
    NoteColor color = NoteColor::Kick;  // Note, Accent, Ghost, Cymbal
    bool flag = false;                  // Solo: on; Lane: double
    bool fifth_pad = false;             // Note, Accent, Ghost: the fifth pad (TickPads::fifth)
    int64_t a = 0;   // Tempo/TimeSig/SpStart/FillStart/Lane: tick; SpEnd: start
    int64_t b = 0;   // SpStart/FillStart/SpEnd/Lane: end tick
    double bpm = 0;  // Tempo
    int num = 0, den = 0;  // TimeSig

    bool runs() const { return act != CAct::None; }
};

COp cop(CPhase phase, CAct act) {
    COp op;
    op.phase = phase;
    op.act = act;
    return op;
}

COp cop_color(CPhase phase, CAct act, NoteColor color, bool fifth_pad = false) {
    COp op = cop(phase, act);
    op.color = color;
    op.fifth_pad = fifth_pad;
    return op;
}

COp cop_flag(CPhase phase, CAct act, bool on) {
    COp op = cop(phase, act);
    op.flag = on;
    return op;
}

COp cop_span(CPhase phase, CAct act, int64_t a, int64_t b) {
    COp op = cop(phase, act);
    op.a = a;
    op.b = b;
    return op;
}

// The .chart sections read by name, besides the difficulty's drum section
// (chart_section in DifficultyChartCodes). ChartParser::load_sections keeps
// them and ChartParser::parse reads them back.
constexpr std::string_view kSongSection = "Song";
constexpr std::string_view kSyncTrackSection = "SyncTrack";
constexpr std::string_view kEventsSection = "Events";

}  // namespace

// Outside the unnamed namespace so Song can name it as a friend: it writes
// Song's stored ticks and calls Song::check_activations.
class ChartParser {
public:
    // `speed_percent` is the chart reading's song speed (ChartReading).
    ChartParser(const core::Rules& rules, FillDeadlineRule fills, int speed_percent)
        : rules_(rules), fills_rule_(fills), speed_percent_(speed_percent) {}
    Song parse(const std::vector<uint8_t>& data, bool pro, bool bass2x,
               Difficulty difficulty, const ChartDrumKeys& keys);

private:
    const core::Rules& rules_;
    FillDeadlineRule fills_rule_;
    int speed_percent_;

    void load_sections(const std::vector<uint8_t>& data, std::string_view drum_section);
    COp optype(const ChartLine& e, int64_t tick);
    COp note_optype(int value) const;  // optype's answer for an N line
    void run(const COp& op);
    void push_timestamp(int64_t tick, const ChartLine* first, const ChartLine* last);

    void op_tempo(int64_t tick, double bpm) { song_->bpm_changes[tick] = bpm; }
    void op_timesig(int64_t tick, int numerator, int denominator) {
        apply_timesig(*song_, tick, numerator, denominator);
    }
    // An S 64 line: the fill is recorded whole and placed once every chord
    // is read (place_authored_fills).
    void op_fillstart(int64_t start, int64_t end) { fills_.push_back({start, end}); }
    // An S 65 or S 66 line: the lane is recorded whole and lit in the loader
    // tail (light_drum_lanes).
    void op_lane(int64_t start, int64_t end, bool double_lane) {
        lanes_.push_back({start, end, double_lane, {}});
    }
    void op_sp_start(int64_t start, int64_t end) {
        sp_start_tick_ = start;
        sp_end_tick_ = end;
    }
    void op_sp_end(int64_t start, int64_t end) {
        close_sp_phrase(*song_, start, end);
        sp_end_tick_.reset();
    }
    void op_solo(bool on) { flag_solo_ = on; }
    void op_note(NoteColor color, bool fifth_pad) {
        pads_.pads(fifth_pad).add_note(color);  // may throw ChartFileError
        pads_.note_read(color, fifth_pad);
    }
    void op_kick(bool is2x) {
        pads_.four.add_kick(is2x, NoteDynamicType::Normal);  // may throw ChartFileError
        pads_.note_read(NoteColor::Kick, false);
    }
    void op_accent(NoteColor color, bool fifth_pad) { pads_.pads(fifth_pad).apply_accent(color); }
    void op_ghost(NoteColor color, bool fifth_pad) { pads_.pads(fifth_pad).apply_ghost(color); }
    void op_cymbal(NoteColor color) { pads_.four.apply_cymbal(color); }

    Song* song_ = nullptr;
    bool mode_pro_ = false;
    bool mode_bass2x_ = false;

    // The sections load_sections keeps whole, by name.
    std::unordered_map<std::string, ChartSection> sections_;
    // The parsed difficulty's drum section as its tick lines in file order,
    // and the events section as its practice sections in file order; each is
    // unset when the file has no closed section of that name.
    std::optional<std::vector<ChartLine>> drum_lines_;
    // The same drum section's E lines, in file order: what DiscoSections is
    // filled from.
    std::vector<ChartText> drum_texts_;
    std::optional<std::vector<SongSection>> event_sections_;
    // The events section's first end event (Song::end_event_tick_).
    std::optional<int64_t> event_end_tick_;
    // The first coda event of any events section, which place_authored_fills
    // reads. Clone Hero keeps it on the chart, so a later [Events] section
    // never replaces it (0x2151830's null test at 0x21523A7).
    std::optional<int64_t> coda_tick_;
    // The latest note end over every section (Song::last_note_end_tick_).
    std::optional<int64_t> last_note_end_tick_;
    // The chart's two flags, from every drum section (load_sections).
    DrumChartFlags flags_;

    TickPads pads_;
    std::vector<COp> ops_;  // one tick's handlers, reused tick to tick
    bool flag_solo_ = false;
    // The difficulty's disco sections, filled from drum_texts_ before the
    // first chord (parse()).
    std::optional<DiscoSections> disco_;
    std::optional<int64_t> sp_start_tick_;
    std::optional<int64_t> sp_end_tick_;
    std::vector<AuthoredFill> fills_;  // every authored fill, placed after the section
    std::vector<DrumLane> lanes_;      // every drum lane, handed on unlit
};

namespace {

// A .chart pad: the lane the reader puts it on, and whether it is the fifth
// pad, which TickPads holds apart from the other four.
struct ChartPad {
    NoteColor color;
    bool fifth_pad = false;
};

// The pad of a .chart note number, or nullopt for a number that is not a pad.
// N 4 is the fourth pad and N 5 the fifth (TickPads names them).
std::optional<ChartPad> chart_pad_color(int value) {
    switch (value) {
        case 1: return ChartPad{NoteColor::Red};
        case 2: return ChartPad{NoteColor::Yellow};
        case 3: return ChartPad{NoteColor::Blue};
        case 4: return ChartPad{NoteColor::Green};
        case 5: return ChartPad{NoteColor::Green, true};
        default: return std::nullopt;
    }
}

// A Pro Drums cymbal marker's note number is its pad's number plus this
// (N 66 marks pad 2).
constexpr int kChartCymbalMarkerBase = 64;

// The pad a .chart cymbal marker marks, or nullopt for a number that is not
// one. Which pads can carry a cymbal is allows_cymbals' rule; the fifth pad
// carries none. ChartParser::note_optype reads the marker, and
// ChartParser::load_sections counts it as the chart's Pro Drums mark
// (DrumChartFlags).
std::optional<NoteColor> chart_cymbal_marker_pad(int value) {
    const std::optional<ChartPad> pad = chart_pad_color(value - kChartCymbalMarkerBase);
    if (!pad || pad->fifth_pad || !allows_cymbals(pad->color)) return std::nullopt;
    return pad->color;
}

// Whether a .chart section is a difficulty's drum section, whichever
// difficulty is parsed.
bool is_chart_drum_section(std::string_view name) {
    for (Difficulty d : kAllDifficulties)
        if (name == difficulty_chart_codes(d).chart_section()) return true;
    return false;
}

// The .chart phrase numbers of a single and a double drum lane
// (Song::drum_lanes), written in the difficulty's own drum section.
constexpr int kChartSingleLanePhrase = 65;
constexpr int kChartDoubleLanePhrase = 66;

// Sets `bracket` to the first bracketed run in `line`, brackets included. The
// loop says which '[' and ']' pair up, and the test ".chart: section headers
// are found as the pinned table says" pins it. Returns false when there is none.
bool find_section_header(std::string_view line, std::string_view* bracket) {
    size_t i = line.find('[');
    while (i != std::string_view::npos) {
        size_t close = std::string_view::npos;
        size_t k = i + 1;
        for (; k < line.size() && regex_dot(line[k]); ++k)
            if (line[k] == ']') close = k;
        if (close != std::string_view::npos) {
            *bracket = line.substr(i, close - i + 1);
            return true;
        }
        // Every '[' before k ends its run at k too, with no ']' in it.
        i = line.find('[', k);
    }
    return false;
}

// The line of `text` that starts at `pos`, trimmed, with `pos` moved to the
// start of the next one. ChartParser::load_sections says which lines count.
std::string_view next_chart_line(std::string_view text, size_t& pos) {
    const size_t nl = text.find('\n', pos);
    const size_t stop = nl == std::string_view::npos ? text.size() : nl;
    const std::string_view line = trim_view(text.substr(pos, stop - pos));
    pos = nl == std::string_view::npos ? text.size() : nl + 1;
    return line;
}

// The text Clone Hero 1.0's .chart reader cuts from a track line (NL-84,
// code/4045/chart_mix_text.cs lines 3, 10, 11 and 49 to 61): from five
// characters past the tick's last digit to the first '\r' or '\n', nothing
// trimmed. `tick` is the line's tick, a view into `text`. Nothing when the
// fourth of those five characters is not the `E` that makes it an E line in
// 1.0; an empty text when the line ends inside the five.
std::optional<std::string> chart_text_ch10(std::string_view text, std::string_view tick) {
    const size_t after_tick = static_cast<size_t>(tick.data() - text.data()) + tick.size();
    size_t line_end = text.find_first_of("\r\n", after_tick);
    if (line_end == std::string_view::npos) line_end = text.size();
    if (after_tick + 3 >= line_end || text[after_tick + 3] != 'E') return std::nullopt;
    const size_t from = after_tick + 5;
    if (from >= line_end) return std::string();
    return std::string(text.substr(from, line_end - from));
}

// The line that closes a section, for load_sections and the count below.
constexpr std::string_view kSectionCloseLine = "}";

// How many lines a section has from `pos` up to the line that closes it in
// ChartParser::load_sections. It sizes the drum section's line list once; the
// lines load_sections drops make it run high, never low.
size_t lines_to_section_close(std::string_view text, size_t pos) {
    size_t n = 0;
    while (pos < text.size() && next_chart_line(text, pos) != kSectionCloseLine) ++n;
    return n;
}

}  // namespace

void ChartParser::load_sections(const std::vector<uint8_t>& data,
                                std::string_view drum_section) {
    // Walk the file in place, one line per '\n' (a trailing '\r' is removed by
    // the trim). Every line ended by a '\n' counts, empty or not; the last
    // unterminated piece counts only when it is non-empty. The walk reads the
    // file's text as decode_chart_text_view gives it (parse/text_decode.h).
    std::string decoded;
    const std::string_view text = decode_chart_text_view(
        std::string_view(reinterpret_cast<const char*>(data.data()), data.size()), decoded);

    // Every line of every section is classified, so a number the reader
    // refuses throws wherever it sits. What is kept depends on the section:
    // [Song] and [SyncTrack] whole, the drum section as its tick lines,
    // [Events] as its practice sections and end event, any other section
    // nothing; every section also gives its latest note end. A section
    // counts once its '}' is read, and a later section of the same name
    // replaces an earlier one (the end event is the exception: the first one
    // in the file stays).
    enum class Keep { Whole, Drums, Events, Nothing };
    bool in_section = false;
    Keep keep = Keep::Nothing;
    bool in_drum_section = false;  // any difficulty's (is_chart_drum_section)
    std::optional<ChartSection> whole;
    std::vector<ChartLine> drums;
    std::vector<ChartText> drum_texts;
    std::vector<SongSection> events;
    std::optional<int64_t> events_end;
    // Every section's latest note end (an N line's tick plus its sustain,
    // Song::last_note_end_tick_), by section name, so a later section of the
    // same name replaces an earlier one here too.
    std::string_view section_name;
    std::optional<int64_t> section_note_end;
    std::unordered_map<std::string_view, std::optional<int64_t>> section_note_ends;
    const auto take_note_end = [&](const ChartLine& l) {
        if (l.kind != LineKind::Note) return;
        const int64_t note_end = l.tick + l.length;
        if (!section_note_end.has_value() || note_end > *section_note_end)
            section_note_end = note_end;
    };
    size_t pos = 0;
    while (pos < text.size()) {
        const std::string_view line = next_chart_line(text, pos);

        if (in_section) {
            if (line == "{") {
                // block open
            } else if (line == kSectionCloseLine) {
                switch (keep) {
                    case Keep::Whole:
                        sections_[whole->name] = std::move(*whole);
                        whole.reset();
                        break;
                    case Keep::Drums:
                        drum_lines_ = std::move(drums);
                        drum_texts_ = std::move(drum_texts);
                        break;
                    case Keep::Events:
                        event_sections_ = std::move(events);
                        // First end event over the whole file, as Clone Hero's
                        // setter keeps it: a later [Events] section adds none
                        // once one is set.
                        if (!event_end_tick_.has_value()) event_end_tick_ = events_end;
                        break;
                    case Keep::Nothing: break;
                }
                section_note_ends[section_name] = section_note_end;
                in_section = false;
            } else {
                // The key is what precedes the first '='; the value is what
                // lies between the first '=' and the next one (or line end).
                const size_t eq = line.find('=');
                std::string_view lhs = line.substr(0, eq), rhs;
                if (eq != std::string_view::npos) {
                    const size_t eq2 = line.find('=', eq + 1);
                    rhs = line.substr(eq + 1, eq2 == std::string_view::npos
                                                  ? std::string_view::npos
                                                  : eq2 - eq - 1);
                }
                lhs = trim_view(lhs);
                rhs = trim_view(rhs);
                if (keep == Keep::Whole) {
                    ChartDataEntry entry(lhs, rhs);
                    take_note_end(entry.line);
                    whole->add(std::move(entry));
                } else if (keep == Keep::Events) {
                    std::string_view event;
                    const ChartLine l = classify_chart_line(lhs, rhs, &event);
                    take_note_end(l);
                    std::string name;
                    if (l.kind == LineKind::Event &&
                        section_name_of(event, SectionReader::Chart, &name))
                        events.push_back({l.tick, std::move(name)});
                    // A .chart may write the end event with or without its
                    // brackets; one pair comes off when both are there.
                    std::string_view body = event;
                    if (body.size() >= 2 && body.front() == '[' && body.back() == ']')
                        body = body.substr(1, body.size() - 2);
                    if (l.kind == LineKind::Event && is_end_event(body) && !events_end.has_value())
                        events_end = l.tick;
                    // Clone Hero's [Events] reader trims the quoted text,
                    // then takes off a leading '[' and, when there is one,
                    // the closing ']' (0x2151830 at 0x2151D36 to 0x2151D9C).
                    std::string_view coda_body = trim_view(event);
                    if (!coda_body.empty() && coda_body.front() == '[') {
                        coda_body.remove_prefix(1);
                        if (!coda_body.empty() && coda_body.back() == ']') coda_body.remove_suffix(1);
                    }
                    if (l.kind == LineKind::Event && is_coda_event(coda_body) && !coda_tick_.has_value())
                        coda_tick_ = l.tick;
                } else {
                    const ChartLine l = classify_chart_line(lhs, rhs, nullptr);
                    take_note_end(l);
                    if (keep == Keep::Drums && l.kind != LineKind::Prop) drums.push_back(l);
                    // An E line goes to the disco sections with its text cut
                    // as each game version cuts it; `rhs` starts with the "E"
                    // word here, and `lhs` is the tick.
                    if (keep == Keep::Drums && l.kind == LineKind::Event)
                        drum_texts.push_back({l.tick, std::string(trim_view(rhs.substr(1))),
                                              chart_text_ch10(text, lhs)});
                    // The chart's two flags come from every difficulty's drum
                    // section, as Clone Hero's .chart loader shares them
                    // across its drum tracks (CR-18): a fifth-pad note raises
                    // the first and a cymbal marker the second.
                    if (in_drum_section && l.kind == LineKind::Note) {
                        const std::optional<ChartPad> pad = chart_pad_color(l.value);
                        if (pad && pad->fifth_pad) flags_.fifth_pad = true;
                        if (chart_cymbal_marker_pad(l.value)) flags_.pro_marks = true;
                    }
                }
            }
        } else {
            std::string_view bracket;
            if (!find_section_header(line, &bracket))
                throw ChartFileError("expected a [section] header");
            const std::string_view name = bracket.substr(1, bracket.size() - 2);
            in_section = true;
            section_name = name;
            section_note_end.reset();
            in_drum_section = is_chart_drum_section(name);
            if (name == kSongSection || name == kSyncTrackSection) {
                keep = Keep::Whole;
                whole.emplace();
                whole->name = std::string(name);
            } else if (name == drum_section) {
                keep = Keep::Drums;
                drums.clear();
                drum_texts.clear();
                drums.reserve(lines_to_section_close(text, pos));
            } else if (name == kEventsSection) {
                keep = Keep::Events;
                events.clear();
                events_end.reset();
            } else {
                keep = Keep::Nothing;
            }
        }
    }
    for (const auto& [name, note_end] : section_note_ends) {
        if (note_end.has_value() && (!last_note_end_tick_.has_value() || *note_end > *last_note_end_tick_))
            last_note_end_tick_ = note_end;
    }
}

COp ChartParser::optype(const ChartLine& e, int64_t tick) {
    switch (e.kind) {
        case LineKind::Tempo: {
            COp op = cop_span(CPhase::Time, CAct::Tempo, tick, 0);
            op.bpm = e.bpm;
            return op;
        }
        case LineKind::TimeSig: {
            COp op = cop_span(CPhase::Time, CAct::TimeSig, tick, 0);
            op.num = e.value;
            op.den = e.den;
            return op;
        }
        case LineKind::SoloStart: return cop_flag(CPhase::Pre, CAct::Solo, true);
        // A .chart `E soloend` sits on the solo's last note: end the solo
        // after this tick's notes. Pinned by ".chart: the note on the solo
        // end tick is in the solo".
        case LineKind::SoloEnd: return cop_flag(CPhase::Post, CAct::Solo, false);
        case LineKind::Note: return note_optype(e.value);
        case LineKind::Phrase:
            if (e.value == 2) return cop_span(CPhase::Pre, CAct::SpStart, tick, tick + e.length);
            if (e.value == 64)
                return cop_span(CPhase::PostDelayed, CAct::FillStart, tick, tick + e.length);
            if (e.value == kChartSingleLanePhrase || e.value == kChartDoubleLanePhrase) {
                COp op = cop_span(CPhase::Pre, CAct::Lane, tick, tick + e.length);
                op.flag = e.value == kChartDoubleLanePhrase;
                return op;
            }
            return {};
        case LineKind::Prop:
        case LineKind::None:
        case LineKind::Event: return {};
    }
    return {};
}

// An N line's op, by its note number.
COp ChartParser::note_optype(int value) const {
    constexpr CPhase N = CPhase::Notes, M = CPhase::NoteMods;
    if (const std::optional<ChartPad> pad = chart_pad_color(value))
        return cop_color(N, CAct::Note, pad->color, pad->fifth_pad);
    // Whether a cymbal marker counts is cymbal_counts'. A marker that does
    // not count is read and dropped.
    if (const std::optional<NoteColor> pad = chart_cymbal_marker_pad(value)) {
        if (cymbal_counts(*pad, mode_pro_)) return cop_color(M, CAct::Cymbal, *pad);
        return {};
    }
    switch (value) {
        case 0: return cop_flag(N, CAct::Kick, false);
        // The 2x kick, read whatever the 2x Bass setting: it can take a
        // normal kick on its tick with it (D105).
        case 32: return cop_flag(N, CAct::Kick, true);
        case 34: return cop_color(M, CAct::Accent, NoteColor::Red);
        case 35: return cop_color(M, CAct::Accent, NoteColor::Yellow);
        case 36: return cop_color(M, CAct::Accent, NoteColor::Blue);
        case 37: return cop_color(M, CAct::Accent, NoteColor::Green);
        case 38: return cop_color(M, CAct::Accent, NoteColor::Green, /*fifth_pad=*/true);
        case 40: return cop_color(M, CAct::Ghost, NoteColor::Red);
        case 41: return cop_color(M, CAct::Ghost, NoteColor::Yellow);
        case 42: return cop_color(M, CAct::Ghost, NoteColor::Blue);
        case 43: return cop_color(M, CAct::Ghost, NoteColor::Green);
        case 44: return cop_color(M, CAct::Ghost, NoteColor::Green, /*fifth_pad=*/true);
        default: return {};
    }
}

void ChartParser::run(const COp& op) {
    switch (op.act) {
        case CAct::None: break;
        case CAct::Tempo: op_tempo(op.a, op.bpm); break;
        case CAct::TimeSig: op_timesig(op.a, op.num, op.den); break;
        case CAct::Solo: op_solo(op.flag); break;
        case CAct::Note: op_note(op.color, op.fifth_pad); break;
        case CAct::Kick: op_kick(op.flag); break;
        case CAct::Accent: op_accent(op.color, op.fifth_pad); break;
        case CAct::Ghost: op_ghost(op.color, op.fifth_pad); break;
        case CAct::Cymbal: op_cymbal(op.color); break;
        case CAct::SpStart: op_sp_start(op.a, op.b); break;
        case CAct::SpEnd: op_sp_end(op.a, op.b); break;
        case CAct::FillStart: op_fillstart(op.a, op.b); break;
        case CAct::Lane: op_lane(op.a, op.b, op.flag); break;
    }
}

void ChartParser::push_timestamp(int64_t tick, const ChartLine* first, const ChartLine* last) {
    pads_.reset();

    std::vector<COp>& ops = ops_;
    ops.clear();
    for (const ChartLine* e = first; e != last; ++e) {
        COp op = optype(*e, tick);
        if (op.runs()) ops.push_back(op);
    }

    auto run_phase = [this, &ops](CPhase phase) {
        for (const COp& op : ops) {
            if (op.phase != phase) continue;
            try {
                run(op);
            } catch (const ChartFileError&) {
            }
        }
    };

    run_phase(CPhase::Notes);
    pads_.four.apply_2x_bass(mode_bass2x_);
    run_phase(CPhase::NoteMods);

    // Phrase end: SP.
    if (sp_end_tick_.has_value() && tick >= *sp_end_tick_) {
        const int64_t start = sp_start_tick_.value_or(0);
        ops.insert(ops.begin(), cop_span(CPhase::Pre, CAct::SpEnd, start, *sp_end_tick_));
    }

    run_phase(CPhase::Pre);

    if (pads_.count())
        emit_chord_timestamp(*song_, pads_, flags_, tick, /*flam=*/std::nullopt, mode_pro_,
                             disco_->covers(tick), flag_solo_, fills_rule_);

    run_phase(CPhase::Post);
    run_phase(CPhase::PostDelayed);
}

namespace {

// The line after the last one that shares `p`'s timestamp, in tick-sorted
// drum lines: the one owner of which lines make one .chart timestamp.
const ChartLine* tick_group_end(const ChartLine* p, const ChartLine* end) {
    const ChartLine* q = p + 1;
    while (q != end && q->tick == p->tick) ++q;
    return q;
}

// The chart's Resolution, read from [Song] (null when the chart has none).
// One number rule: std::stoll on the raw text, so leading digits are read and
// trailing junk is ignored. Text it can't read refuses the chart with a plain
// reason; a value at or below 0 is check_timing_maps's to refuse.
int64_t chart_resolution(const ChartSection* song_sec) {
    constexpr ErrorKind kRefused = ErrorKind::ChartTimingRefused;
    auto refuse = [&](const char* why) {
        return ChartFileError(kRefused, std::string(kResolutionRefusalPrefix) + why);
    };
    if (song_sec == nullptr) throw refuse("missing");
    const auto it = song_sec->prop_data.find("Resolution");
    if (it == song_sec->prop_data.end() || it->second.empty()) throw refuse("missing");
    try {
        return std::stoll(it->second.front().property_str);
    } catch (const std::invalid_argument&) {
        throw refuse("not a whole number");
    } catch (const std::out_of_range&) {
        throw refuse("too large");
    }
}

}  // namespace

Song ChartParser::parse(const std::vector<uint8_t>& data, bool pro,
                        bool bass2x, Difficulty difficulty, const ChartDrumKeys& keys) {
    load_sections(data, difficulty_chart_codes(difficulty).chart_section());
    // A .chart's two flags start at zero whatever song.ini says
    // (chart_loader_2161a80.asm lines 158 and 159, CR-18), so only
    // five_lane_drums reaches the branch here, and pro_drums does not.
    flags_.five_lane_key = keys.five_lane_drums;
    mode_pro_ = pro;
    mode_bass2x_ = bass2x;

    const auto song_it = sections_.find(std::string(kSongSection));
    const ChartSection* song_sec = song_it == sections_.end() ? nullptr : &song_it->second;
    const int64_t tick_resolution = chart_resolution(song_sec);

    Song song(tick_resolution);
    song_ = &song;

    // Offset is a decimal number of seconds, read from its raw text by the one
    // chart-number rule (parse_finite_number), integer or not, so "500ms" or
    // "nan" counts as absent, like Clone Hero's default 0.
    if (auto it = song_sec->prop_data.find("Offset");
        it != song_sec->prop_data.end() && !it->second.empty()) {
        song.chart_offset_s = parse_finite_number(it->second.at(0).property_str);
    }

    // Map tempo and time signatures from the sync track.
    auto sync_it = sections_.find(std::string(kSyncTrackSection));
    if (sync_it != sections_.end()) {
        const ChartSection& sync = sync_it->second;
        for (int64_t tk : sync.tick_order) {
            for (const ChartDataEntry& e : sync.tick_data.at(tk)) {
                COp op = optype(e.line, tk);
                if (op.phase == CPhase::Time && op.runs()) run(op);
            }
        }
    }
    // The speed goes in before the timing is built, which reads it.
    song.set_speed_percent(speed_percent_);
    song.build_timing();

    flag_solo_ = false;
    // Every text event of the drum section, in file order, before any chord,
    // since a section's end may come after the notes it covers.
    disco_.emplace(difficulty, fills_rule_);
    for (const ChartText& line : drum_texts_) disco_->add_chart(line);
    disco_->finish();

    // Each difficulty is its own section ("ExpertDrums", "HardDrums", ...);
    // everything inside one — notes, dynamics, cymbals, SP, fills, solos —
    // follows for free. A chart missing the section parses as an empty song.
    if (drum_lines_.has_value()) {
        // The one place chord order is settled for a .chart (D47): the drum
        // section is read in tick order, whatever order the file wrote its
        // ticks in, so the phrase rule (close_sp_phrase, D21) and the fill
        // rule (place_authored_fills, D30) see the same chords in the same
        // order. The sort is stable, so the lines at one tick keep the file's
        // order; a file already in order is not sorted again.
        std::vector<ChartLine>& lines = *drum_lines_;
        const auto by_tick = [](const ChartLine& a, const ChartLine& b) { return a.tick < b.tick; };
        if (!std::is_sorted(lines.begin(), lines.end(), by_tick))
            std::stable_sort(lines.begin(), lines.end(), by_tick);
        // push_timestamp runs once per tick and emits at most one chord, so
        // the tick count sizes the sequence once.
        const ChartLine* const end = lines.data() + lines.size();
        size_t ticks = 0;
        for (const ChartLine* p = lines.data(); p != end; p = tick_group_end(p, end)) ++ticks;
        song.sequence.reserve(ticks);
        for (const ChartLine* p = lines.data(); p != end;) {
            const ChartLine* q = tick_group_end(p, end);
            push_timestamp(p->tick, p, q);
            p = q;
        }
        // A phrase still open after the last tick runs past the last note.
        // Close it now, so that note awards it, as the 116 note-off does in
        // a .mid.
        if (sp_end_tick_.has_value())
            op_sp_end(sp_start_tick_.value_or(0), *sp_end_tick_);
        place_authored_fills(song, fills_, rules_.fill_land_slop_beats, coda_tick_, fills_rule_);
    }

    // Practice sections, in the file's order, which is not required to be
    // sorted; sort_practice_sections orders them.
    if (event_sections_.has_value()) {
        song.practice_sections = std::move(*event_sections_);
        sort_practice_sections(song.practice_sections);
    }
    song.end_event_tick_ = event_end_tick_;
    song.last_note_end_tick_ = last_note_end_tick_;
    song.solo_sections = find_solo_sections(song.sequence);
    // Unlit: the loader tail picks their pads (finish_loaded_song).
    song.drum_lanes = std::move(lanes_);

    // .chart ghosts and accents are explicit per-note flags (N 34-37 accent,
    // N 40-43 ghost), applied unconditionally, so a .chart has no opt-in
    // marker like MIDI's [ENABLE_CHART_DYNAMICS]. Dynamics are always on; the
    // Dynamics tab reads this flag.
    song.dynamics_enabled = true;
    song.check_activations(rules_, fills_rule_);
    return song;
}

// ---- public loaders -----------------------------------------------------

namespace {

// The chord list outlives the parse (the engine and the Preview read it), and
// each parser sizes it from a count that can run high. So its spare room goes
// back once the parser's own buffers are freed. Every loader ends at
// load_songbytes_mid or load_songbytes_chart, whose tail (finish_loaded_song)
// calls this.
void trim_parsed_song(Song& song) {
    song.sequence.shrink_to_fit();
}

Song parse_mid_lean(const std::vector<uint8_t>& data, bool pro, bool bass2x,
                    Difficulty difficulty, const ChartDrumKeys& keys, const core::Rules& rules,
                    FillDeadlineRule fills, int speed_percent) {
    // Only the notes MidiParser reads are decoded (midi_note_is_read).
    const int base = difficulty_base_pitch(difficulty);
    const int kick2x = difficulty_chart_codes(difficulty).kick2x_pitch();
    MidiLeanFilter filter;
    for (int pitch = 0; pitch < kMidiDataValues; ++pitch) {
        filter.note_on[pitch] = midi_note_is_read(pitch, true, base, kick2x);
        filter.note_off[pitch] = midi_note_is_read(pitch, false, base, kick2x);
    }
    const MidiFile mid = MidiFile::lean(data.data(), data.size(), filter);
    return MidiParser(rules, fills, speed_percent).parse(mid, pro, bass2x, difficulty, keys);
}

// The note `note` becomes once 1.0's shuffle has put it on `lane`, a value of
// lane_bit (core/model.h) or 0: the same ghost or accent mark, and the colour
// and cymbal flag of the pad whose lane_bit is `lane`, read off lane_bit
// itself so the bit table has one home. Lane 0 is a note on no pad (NL-95 on
// docs/clone-hero/02-note-list.md), which carries no cymbal flag. Throws
// std::logic_error for a lane no pad has, or the kick's, which the shuffle
// never gives a moved note.
ChordNote note_on_shuffled_lane(const ChordNote& note, uint32_t lane) {
    ChordNote out = note;
    out.cymbaltype = NoteCymbalType::Normal;
    out.is2x = false;
    if (lane == 0) {
        out.colortype = NoteColor::NoPad;
        return out;
    }
    for (NoteColor colour : {NoteColor::Red, NoteColor::Yellow, NoteColor::Blue, NoteColor::Green}) {
        out.colortype = colour;
        out.cymbaltype = NoteCymbalType::Normal;
        if (lane_bit(out) == lane) return out;
        if (!lane_allows_flag(colour)) continue;
        set_lane_flag(out);
        if (lane_bit(out) == lane) return out;
    }
    throw std::logic_error("1.0's note shuffle gave lane " + std::to_string(lane) + ", which no pad has");
}

bool holds_no_pad_note(const Chord& chord) {
    for (const ChordNote& note : chord.note_list())
        if (!has_pad(note)) return true;
    return false;
}

bool holds_pad_note(const Chord& chord) {
    for (const ChordNote& note : chord.note_list())
        if (has_pad(note)) return true;
    return false;
}

// Clone Hero 1.0's Note Shuffle on a finished song (NL-85 to NL-96 on
// docs/clone-hero/02-note-list.md). apply_note_shuffle_ch10 draws the lanes;
// this hands it each chord's notes in the order the chart file wrote them
// (Song::chord_file_order, NL-91) and writes the lanes back. Every note stays
// a note, odd ones included, through Chord::place_shuffled_note, and keeps its
// ghost or accent mark. The file order then names lanes that no longer hold
// those notes, so it is emptied.
void apply_ch10_note_shuffle(Song& song, bool pro, std::string_view chart_id) {
    if (song.chord_file_order.size() != song.sequence.size())
        throw std::logic_error("1.0's note shuffle needs each chord's file order (Song::chord_file_order)");
    std::vector<Ch10ShuffleNote> notes;
    std::vector<ChordNote> read;
    for (size_t i = 0; i < song.sequence.size(); ++i) {
        const SongTimestamp& ts = song.sequence[i];
        for (NoteColor lane : song.chord_file_order[i]) {
            const ChordNote& note = ts.chord.at(lane).value();
            notes.push_back({ts.timecode.ticks(), lane_bit(note), lane == NoteColor::Kick});
            read.push_back(note);
        }
    }
    const Ch10ShuffleResult shuffled = apply_note_shuffle_ch10(chart_id, notes, pro);
    if (shuffled.outcome == NoteShuffleResult::GameFreezes)
        throw KindedError(ErrorKind::NoteShuffleFreezes, kNoteShuffleFreezeDetail);
    size_t k = 0;
    for (size_t i = 0; i < song.sequence.size(); ++i) {
        Chord chord(song.sequence[i].chord.game_rules());
        for (size_t n = 0; n < song.chord_file_order[i].size(); ++n, ++k)
            chord.place_shuffled_note(notes[k].kick ? read[k] : note_on_shuffled_lane(read[k], shuffled.lanes[k]));
        song.sequence[i].chord = chord;
    }
    song.chord_file_order.clear();
    song.chord_file_order.shrink_to_fit();
}

// The cancelled-phrase step, run after 1.0's Note Shuffle. A note on no pad is
// never hit (NL-96), and its miss strips the Star Power phrase it sits in
// (SP-56 on docs/clone-hero/05-star-power.md), so a phrase holding one awards
// nothing: its last chord stops ending a phrase, and the song records the
// phrase (CancelledSpPhrase). A phrase's chords are those from its start tick
// through the chord that ends it (close_sp_phrase).
//
// The strip starts at the note cursor (SP-57), which sits on the chord of the
// first note on no pad: every chord of the phrase before it is hit, as Hydra
// judges every hit at its chart time. SP-57's backward walk could reach
// earlier chords only past a drum note that keeps a length, and Hydra's
// chords hold no note lengths (ChordNote in core/model.h), so the record names
// that first chord.
void cancel_sp_phrases_holding_no_pad_notes(Song& song) {
    std::vector<SongTimestamp>& seq = song.sequence;
    for (size_t last = 0; last < seq.size(); ++last) {
        if (!seq[last].ends_sp_phrase()) continue;
        const int64_t start_tick = seq[last].sp_phrase_start.value();
        const auto first = std::lower_bound(seq.begin(), seq.begin() + static_cast<std::ptrdiff_t>(last),
                                            start_tick, [](const SongTimestamp& ts, int64_t tick) {
                                                return ts.timecode.ticks() < tick;
                                            });
        for (size_t i = static_cast<size_t>(first - seq.begin()); i <= last; ++i) {
            if (!holds_no_pad_note(seq[i].chord)) continue;
            song.cancelled_sp_phrases.push_back({start_tick, last, i});
            seq[last].cancel_sp_phrase_end();
            break;
        }
    }
}

}  // namespace

// The two places a note on no pad is one Clone Hero 1.0 hits for the player,
// which Hydra does not model, so the load stops with NoPadNoteUnmodelled
// naming the tick. A fill whose last chord holds only notes on no pad: 1.0
// flags one of them as the activation note and hits it for the player when
// Star Power can start, so the streak depends on the path, where Hydra's
// chart has one streak (chord_score_table in core/scoring.h), and
// Chord::activation_note has no note to give. A double lane whose span
// (lane_span) holds a note on no pad: 1.0 hits it for the player while the
// lane runs, and a DrumLane keeps no notes to say when that is. Neither
// happens in testdata/input. Declared in parse/song.h, for the test that
// builds each case.
void require_no_pad_notes_modelled(const Song& song) {
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation() && !holds_pad_note(ts.chord))
            throw KindedError(ErrorKind::NoPadNoteUnmodelled,
                              "1.0's Note Shuffle leaves the fill ending at tick " +
                                  std::to_string(ts.timecode.ticks()) + " with only notes on no pad");
    for (const DrumLane& lane : song.drum_lanes) {
        if (!lane.double_lane) continue;
        const LaneSpan span = lane_span(lane, song.sequence);
        for (auto it = span.first; it != span.second; ++it)
            if (holds_no_pad_note(it->chord))
                throw KindedError(ErrorKind::NoPadNoteUnmodelled,
                                  "1.0's Note Shuffle leaves a note on no pad at tick " +
                                      std::to_string(it->timecode.ticks()) + ", inside a double drum lane");
    }
}

namespace {

// The Note Shuffle switch, applied once a parser has finished the song: the
// fill, solo and Star Power passes inside the parsers read only ticks and
// flags, never a pad, so they see the same chords either way. The drum-lane
// pass does read pads, so it runs after this (finish_loaded_song). `fills`
// picks the game version whose shuffle runs: 1.1's apply_note_shuffle, or
// 1.0's, seeded from `chart_id` (require_chart_id_for_shuffle has checked it).
void apply_shuffle_switch(Song& song, bool pro, bool noteshuffle, FillDeadlineRule fills,
                          std::string_view chart_id) {
    if (!noteshuffle) return;
    switch (fills) {
        case FillDeadlineRule::Ch11:
            if (apply_note_shuffle(song.sequence, pro) == NoteShuffleResult::GameFreezes)
                throw KindedError(ErrorKind::NoteShuffleFreezes, kNoteShuffleFreezeDetail);
            return;
        case FillDeadlineRule::Ch10:
            apply_ch10_note_shuffle(song, pro, chart_id);
            cancel_sp_phrases_holding_no_pad_notes(song);
            require_no_pad_notes_modelled(song);
            return;
    }
    throw std::logic_error("apply_shuffle_switch: unknown fill rule");
}

// Throws when the load needs the chart's id (load_needs_chart_id) and
// `chart_id` is empty, since 1.0 has no other seed. The two public byte
// loaders, which every loader ends at, ask here before they parse, so a load
// with no id fails before any work.
void require_chart_id_for_shuffle(const ChartReading& reading, FillDeadlineRule fills,
                                  std::string_view chart_id) {
    if (load_needs_chart_id(reading, fills) && chart_id.empty())
        throw KindedError(ErrorKind::HashFailed, kNoteShuffleNoIdDetail);
}

// The tail both public byte loaders end with, whichever parser read the
// chart. The drum lanes are lit here, after the Note Shuffle switch, because
// the game's lanes hold notes and its shuffle recolours them (see
// light_drum_lanes; D112's 2026-10-17 correction says what was and was not
// read in the game). The switch is passed on too, because with Note Shuffle
// on the lanes deliberately leave the game's rule (D254). `fills` is the rule
// the loader read the chart under, which picks the shuffle's game version.
// `chart_id` is the loader's, already checked by require_chart_id_for_shuffle.
void finish_loaded_song(Song& song, const ChartReading& reading, FillDeadlineRule fills,
                        std::string_view chart_id) {
    apply_shuffle_switch(song, reading.prodrums, reading.noteshuffle, fills, chart_id);
    song.drum_lanes = light_drum_lanes(std::move(song.drum_lanes), song.sequence,
                                       reading.noteshuffle, *song.game_rules);
    trim_parsed_song(song);
}

}  // namespace

// Only Clone Hero 1.0's Note Shuffle reads the chart's id (NL-85): 1.1's
// shuffle seeds from the notes, and no other step reads the id.
bool load_needs_chart_id(const ChartReading& reading, FillDeadlineRule fills) {
    return reading.noteshuffle && fills == FillDeadlineRule::Ch10;
}

// The whole file's bytes become text through decode_chart_text
// (parse/text_decode.h), the one rule for chart text encodings.
std::map<std::string, std::string> read_song_ini_keys(const std::string& path) {
    const std::vector<uint8_t> raw = read_file_bytes(path);
    const std::string text = decode_chart_text(raw.data(), raw.size());

    std::map<std::string, std::string> keys;
    bool in_song_section = false;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t eol = text.find('\n', pos);
        std::string line = text.substr(pos, eol == std::string::npos ? std::string::npos
                                                                      : eol - pos);
        pos = (eol == std::string::npos) ? text.size() + 1 : eol + 1;

        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' ||
                                 line.back() == '\t'))
            line.pop_back();
        size_t a = line.find_first_not_of(" \t");
        if (a == std::string::npos) continue;
        line = line.substr(a);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;

        if (line.front() == '[' && line.back() == ']') {
            std::string section = to_lower_ascii(line.substr(1, line.size() - 2));
            in_song_section = (section == "song");
            continue;
        }
        if (!in_song_section) continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = to_lower_ascii(line.substr(0, eq));
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        std::string value = line.substr(eq + 1);
        size_t vb = value.find_first_not_of(" \t");
        value = (vb == std::string::npos) ? std::string() : value.substr(vb);
        keys[key] = value;
    }
    return keys;
}

namespace {

// A song.ini's two drum keys. Clone Hero reads both through one bool getter
// (0x1D4480, called from ini_song_reader_1EFC60.asm lines 77 to 89, CR-18).
// This is that getter's text rule. The game's ini parser trims each value
// before the getter sees it (ini_parse_21695E0.md), so this trims too.
bool ini_drum_key_is_true(std::string_view value) {
    if (const std::optional<int32_t> number = dotnet_int32(value)) return *number != 0;
    return equals_ci(trim_view(value), "true");
}

// A .sng's two drum keys. Clone Hero reads both through its .sng bool getter
// (0x2642C0, called from sng_meta_reader_1EFF90.asm lines 46 to 56), which
// takes .NET's Boolean.TryParse and nothing else. This is that rule.
bool sng_drum_key_is_true(std::string_view value) { return equals_ci(trim_view(value), "true"); }

// The two keys from a key -> value lookup, whatever spells the keys, each
// read by `is_true`, the rule of the getter that reads that source.
template <typename Find>
ChartDrumKeys drum_keys_from(const Find& find, bool (*is_true)(std::string_view)) {
    ChartDrumKeys keys;
    if (const std::optional<std::string_view> v = find("five_lane_drums"))
        keys.five_lane_drums = is_true(*v);
    if (const std::optional<std::string_view> v = find("pro_drums")) keys.pro_drums = is_true(*v);
    return keys;
}

}  // namespace

ChartDrumKeys chart_drum_keys(const std::map<std::string, std::string>& ini) {
    return drum_keys_from(
        [&](std::string_view key) -> std::optional<std::string_view> {
            const auto it = ini.find(std::string(key));
            if (it == ini.end()) return std::nullopt;
            return std::string_view(it->second);
        },
        ini_drum_key_is_true);
}

ChartDrumKeys chart_drum_keys(const std::vector<std::pair<std::string, std::string>>& sng_metadata) {
    return drum_keys_from(
        [&](std::string_view key) -> std::optional<std::string_view> {
            // The last pair of a key wins, as a song.ini's last line does.
            std::optional<std::string_view> found;
            for (const auto& [k, v] : sng_metadata)
                if (equals_ci(k, key)) found = std::string_view(v);
            return found;
        },
        sng_drum_key_is_true);
}

ChartDrumKeys chart_drum_keys_beside(const std::string& notespath) {
    const std::string ini = find_song_ini(parent_folder(notespath));
    if (ini.empty()) return {};
    try {
        return chart_drum_keys(read_song_ini_keys(ini));
    } catch (const std::exception&) {
        return {};  // an unreadable song.ini sets neither key, as a missing one
    }
}

Song load_songbytes_mid(const std::vector<uint8_t>& data, const ChartDrumKeys& keys,
                        const ChartReading& reading, const core::Rules& rules,
                        FillDeadlineRule fills, std::string_view chart_id) {
    require_chart_id_for_shuffle(reading, fills, chart_id);
    // The lean file is gone once parse_mid_lean returns.
    Song song = parse_mid_lean(data, reading.prodrums, reading.bass2x, reading.difficulty, keys,
                               rules, fills, reading.speed_percent);
    finish_loaded_song(song, reading, fills, chart_id);
    return song;
}

Song load_songbytes_chart(const std::vector<uint8_t>& data, const ChartDrumKeys& keys,
                          const ChartReading& reading, const core::Rules& rules,
                          FillDeadlineRule fills, std::string_view chart_id) {
    require_chart_id_for_shuffle(reading, fills, chart_id);
    // The parser and its sections are gone by the end of this statement.
    Song song = ChartParser(rules, fills, reading.speed_percent)
                    .parse(data, reading.prodrums, reading.bass2x, reading.difficulty, keys);
    finish_loaded_song(song, reading, fills, chart_id);
    return song;
}

Song load_songbytes_mid(const std::vector<uint8_t>& data, const ChartReading& reading,
                        const core::Rules& rules, FillDeadlineRule fills,
                        std::string_view chart_id) {
    return load_songbytes_mid(data, ChartDrumKeys{}, reading, rules, fills, chart_id);
}

Song load_songbytes_chart(const std::vector<uint8_t>& data, const ChartReading& reading,
                          const core::Rules& rules, FillDeadlineRule fills,
                          std::string_view chart_id) {
    return load_songbytes_chart(data, ChartDrumKeys{}, reading, rules, fills, chart_id);
}

Song load_songpath_mid(const std::string& path, const ChartReading& reading,
                       const core::Rules& rules, FillDeadlineRule fills,
                       std::string_view chart_id) {
    return load_songbytes_mid(read_file_bytes(path), chart_drum_keys_beside(path), reading, rules,
                              fills, chart_id);
}

Song load_songpath_chart(const std::string& path, const ChartReading& reading,
                         const core::Rules& rules, FillDeadlineRule fills,
                         std::string_view chart_id) {
    return load_songbytes_chart(read_file_bytes(path), chart_drum_keys_beside(path), reading,
                                rules, fills, chart_id);
}

namespace {

// The one notes reader for each container kind, whether the bytes come from
// disk in pieces or from a buffer in memory (the Preview reads the whole file
// once and shares it; its notes are picked out the same way). A .sng carries
// its song.ini keys in its metadata block, so the drum keys come from there.
Song load_container_sng(const ByteSource& src, const ChartReading& reading,
                        const core::Rules& rules, FillDeadlineRule fills,
                        std::string_view chart_id) {
    const std::vector<uint8_t> head = sng_read_head(src);
    const ChartDrumKeys keys = chart_drum_keys(sng_read_metadata(head));
    const SngNotes notes = sng_read_notes(src, head);
    if (notes.format == ChartFormat::Mid)
        return load_songbytes_mid(notes.bytes, keys, reading, rules, fills, chart_id);
    return load_songbytes_chart(notes.bytes, keys, reading, rules, fills, chart_id);
}

Song load_container_srb(const ByteSource& src, const ChartReading& reading,
                        const core::Rules& rules, FillDeadlineRule fills,
                        std::string_view chart_id) {
    // Stream 1 (metadata) names the notes file; stream 2 is its bytes.
    // srb_read_metadata reads stream 1 and refuses a source too short for it.
    const SrbMetadataRead read = srb_read_metadata(src);
    const SrbMetadata& md = read.fields;

    std::vector<uint8_t> notebytes =
        srb_inflate_stream_reading(src, read.notes_offset, kSrbMaxStream, nullptr);

    // The notes stream's format comes from its name, by the exact-name rule a
    // .sng entry and a loose folder use (notes_file_format). An .srb's notes
    // are always stream 2, so a name outside that rule is not fatal: the
    // stream's own bytes decide below.
    const ChartFormat named = notes_file_format(md.notes_filename);
    bool is_mid;
    if (named == ChartFormat::Mid)
        is_mid = true;
    else if (named == ChartFormat::Chart)
        is_mid = false;
    else  // Unexpected filename: sniff the payload instead.
        is_mid = is_midi_header(notebytes.data(), notebytes.size());

    // SrbMetadata holds no song.ini drum keys, so both read as unset here.
    if (is_mid) return load_songbytes_mid(notebytes, reading, rules, fills, chart_id);
    return load_songbytes_chart(notebytes, reading, rules, fills, chart_id);
}

}  // namespace

Song load_songbytes_sng(const std::vector<uint8_t>& buf, const ChartReading& reading,
                        const core::Rules& rules, FillDeadlineRule fills,
                        std::string_view chart_id) {
    return load_container_sng(memory_byte_source(buf), reading, rules, fills, chart_id);
}

Song load_songbytes_srb(const std::vector<uint8_t>& buf, const ChartReading& reading,
                        const core::Rules& rules, FillDeadlineRule fills,
                        std::string_view chart_id) {
    return load_container_srb(memory_byte_source(buf), reading, rules, fills, chart_id);
}

// A container on disk is read in pieces: its header, then only the notes. The
// rest is audio and art, which the notes never need. ADR 0024 records how large
// a container can be: about 1 GB each for three .sng files in the library.
Song load_songpath_sng(const std::string& path, const ChartReading& reading,
                       const core::Rules& rules, FillDeadlineRule fills,
                       std::string_view chart_id) {
    return load_container_sng(file_byte_source(path), reading, rules, fills, chart_id);
}

Song load_songpath_srb(const std::string& path, const ChartReading& reading,
                       const core::Rules& rules, FillDeadlineRule fills,
                       std::string_view chart_id) {
    return load_container_srb(file_byte_source(path), reading, rules, fills, chart_id);
}

Song load_songpath_from_bytes(const std::string& path, const std::vector<uint8_t>& bytes,
                              const ChartReading& reading, const core::Rules& rules,
                              FillDeadlineRule fills, std::string_view chart_id) {
    return load_songpath_reading(memory_byte_source(bytes), path, reading, rules, fills, chart_id);
}

Song load_songpath_reading(const ByteSource& src, const std::string& path,
                           const ChartReading& reading, const core::Rules& rules,
                           FillDeadlineRule fills, std::string_view chart_id,
                           const std::optional<ChartDrumKeys>& known_keys) {
    // Only a loose .mid or .chart reads a song.ini; the two containers below
    // carry their own keys.
    const auto loose_keys = [&] {
        return known_keys ? *known_keys : chart_drum_keys_beside(path);
    };
    switch (chart_format_of(path)) {
        case ChartFormat::Mid:
            return load_songbytes_mid(read_all(src), loose_keys(), reading, rules, fills,
                                      chart_id);
        case ChartFormat::Chart:
            return load_songbytes_chart(read_all(src), loose_keys(), reading, rules, fills,
                                        chart_id);
        case ChartFormat::Sng: return load_container_sng(src, reading, rules, fills, chart_id);
        case ChartFormat::Srb: return load_container_srb(src, reading, rules, fills, chart_id);
        case ChartFormat::None: break;
    }
    throw KindedError(ErrorKind::ChartUnreadable, "unexpected chart type: " + path);
}

Song load_songpath(const std::string& path, const ChartReading& reading,
                   const core::Rules& rules, FillDeadlineRule fills, std::string_view chart_id,
                   const std::optional<ChartDrumKeys>& known_keys) {
    return load_songpath_reading(file_byte_source(path), path, reading, rules, fills, chart_id,
                                 known_keys);
}

void require_notes(const Song& song, Difficulty difficulty, bool prodrums) {
    if (song.is_empty()) throw NoNotesError(difficulty, prodrums);
}

Song load_songpath_with_notes(const std::string& path, const ChartReading& reading,
                              const core::Rules& rules, FillDeadlineRule fills,
                              std::string_view chart_id,
                              const std::optional<ChartDrumKeys>& known_keys) {
    Song song = load_songpath(path, reading, rules, fills, chart_id, known_keys);
    require_notes(song, reading.difficulty, reading.prodrums);
    return song;
}

}  // namespace hydra
