#include "parse/stagetour_chart.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "core/bounds.h"
#include "core/game_rules.h"
#include "core/little_endian.h"
#include "core/model.h"
#include "parse/song.h"

namespace hydra::stagetour {

namespace {

ChartFileError damaged(const std::string& detail) {
    return ChartFileError("The Stage Tour chart is damaged: " + detail + ".");
}

// The chart's numbers, read in order from one span of the file. Every read is
// checked against the span's end first.
class Reader {
public:
    Reader(const std::vector<uint8_t>& data, uint64_t start, uint64_t length, std::string name)
        : data_(data), pos_(start), end_(start + length), name_(std::move(name)) {
        if (!core::fits(data, start, length)) throw damaged(name_ + " runs past the end of the file");
    }

    uint32_t u32() { return core::read_le_u32(take(4)); }
    int32_t i32() { return static_cast<int32_t>(u32()); }
    int64_t i64() { return static_cast<int64_t>(core::read_le_u64(take(8))); }
    uint8_t u8() { return *take(1); }

    // The game's CompiledReader.Read7BitEncodedInt (0x4C575E0): 7 bits per
    // byte, lowest first, each byte's top bit saying another follows, at most
    // five bytes.
    uint32_t v7() {
        uint32_t v = 0;
        for (int i = 0; i < 5; ++i) {
            const uint8_t b = u8();
            v |= static_cast<uint32_t>(b & 0x7F) << (7 * i);
            if ((b & 0x80) == 0) return v;
        }
        throw damaged(name_ + " holds a 7-bit number longer than five bytes");
    }

    // A count read as an int32, refused when negative or when that many
    // entries of at least `min_bytes` each could not fit in what is left of
    // this span. A count is read out of the file, so it never sizes a buffer
    // before the bytes that back it are known to exist.
    int32_t count(const char* what, uint64_t min_bytes) {
        const int32_t n = i32();
        if (n < 0) throw damaged(name_ + "'s " + what + " count is negative");
        if (static_cast<uint64_t>(n) > (end_ - pos_) / min_bytes)
            throw damaged(name_ + "'s " + what + " count is more than the bytes left can hold");
        return n;
    }

    // The next `length` bytes as a reader of their own; this one moves past
    // them.
    Reader slice(uint64_t length, const std::string& name) {
        Reader r(data_, pos_, length, name);
        if (pos_ + length > end_) throw damaged(name + " runs past the end of " + name_);
        pos_ += length;
        return r;
    }

    // The game's CompiledReader.ReadString: a 7-bit length in bytes, then
    // that many bytes of UTF-8.
    std::string str() {
        const uint32_t length = v7();
        const uint8_t* p = take(length);
        return std::string(p, p + length);
    }

    void require_done() const {
        if (pos_ != end_) throw damaged(name_ + " has " + std::to_string(end_ - pos_) + " bytes left over");
    }

private:
    const uint8_t* take(uint64_t n) {
        if (pos_ + n > end_) throw damaged(name_ + " ends early");
        const uint8_t* p = data_.data() + pos_;
        pos_ += n;
        return p;
    }

    const std::vector<uint8_t>& data_;
    uint64_t pos_;
    uint64_t end_;
    std::string name_;
};

void require_version(const char* what, uint32_t found, uint32_t expected) {
    if (found != expected)
        throw ChartFileError(std::string("The Stage Tour chart's ") + what + " version is " + std::to_string(found) +
                             "; Hydra reads version " + std::to_string(expected) + ".");
}

// One phrase: a span of microseconds, start included, end excluded where the
// game asks IsInPhrase and included where it asks IsInActivation.
struct Phrase {
    int64_t start_us = 0;
    int64_t end_us = 0;
};

// A phrase list: a count, then each phrase's start measured from the previous
// phrase's end, and its length (README section 2, "Guitar and bass").
std::vector<Phrase> read_phrases(Reader& r) {
    const int32_t n = r.count("phrase", 2);
    std::vector<Phrase> out;
    out.reserve(static_cast<size_t>(n));
    int64_t prev_end = 0;
    for (int32_t i = 0; i < n; ++i) {
        Phrase p;
        p.start_us = prev_end + r.v7();
        p.end_us = p.start_us + r.v7();
        prev_end = p.end_us;
        out.push_back(p);
    }
    return out;
}

// The game's CommonTrackOps.IsInPhrase (0x17857D0): a time is inside a phrase
// when start <= t < end, and the game asks it for times in rising order,
// moving on past each phrase a time has reached the end of. The walk does the
// same, so a list is read once however many notes ask it.
class PhraseWalk {
public:
    explicit PhraseWalk(const std::vector<Phrase>& phrases) : phrases_(phrases) {}

    bool contains(int64_t us) {
        while (at_ < phrases_.size() && us >= phrases_[at_].end_us) ++at_;
        return at_ < phrases_.size() && phrases_[at_].start_us <= us;
    }

private:
    const std::vector<Phrase>& phrases_;
    size_t at_ = 0;
};

// One drum note as the chart stores it: its time, its lanes byte, its
// dynamics byte, and the flags the Expert flag list sets on it.
struct RawNote {
    int64_t us = 0;
    uint8_t lanes = 0;
    uint8_t dynamics = 0;
    uint8_t flags = 0;
};

// The dynamics byte, the game's DrumDynamicsMask: an accent bit per colour in
// the low four bits (snare 1, yellow 2, blue 4, green 8) and a ghost bit per
// colour in the high four (snare 16 to green 128). A cymbal reads its pad's
// colour, and the kick has none (the DrumDynamicsMask enum in the game's
// metadata; DrumNoteGroup.GetDynamics, which checks the accent bit first).
constexpr uint8_t kSnareDynamics = 0x11;
constexpr uint8_t kYellowDynamics = 0x22;
constexpr uint8_t kBlueDynamics = 0x44;
constexpr uint8_t kGreenDynamics = 0x88;

// The lanes byte (README section 2, "Drums").
constexpr uint8_t kKick = 1;
constexpr uint8_t kSnare = 2;
constexpr uint8_t kYellowPad = 4;
constexpr uint8_t kBluePad = 8;
constexpr uint8_t kGreenPad = 16;
constexpr uint8_t kYellowCymbal = 32;
constexpr uint8_t kBlueCymbal = 64;
constexpr uint8_t kGreenCymbal = 128;

// The game's DrumFlags (PlusKickOnly 1, NonPlusKickOnly 2, Flam 4).
constexpr uint8_t kPlusKickOnly = 1;
constexpr uint8_t kNonPlusKickOnly = 2;
constexpr uint8_t kFlam = 4;

// The tempo map as the game converts with it: each tempo's start tick, its
// microseconds per quarter note, and its start in microseconds.
struct Tempo {
    int64_t tick = 0;
    int64_t us_per_quarter = 0;
    int64_t start_us = 0;
};

// Which of the chart's four stored difficulties (Easy, Medium, Hard, Expert)
// a reading plays: Beginner plays the Easy notes and Expert+ the Expert notes
// (InstrumentTrack.get_Item, 0x24B8940).
size_t stored_difficulty(Difficulty d) {
    switch (d) {
        case Difficulty::Beginner:
        case Difficulty::Easy: return 0;
        case Difficulty::Medium: return 1;
        case Difficulty::Hard: return 2;
        case Difficulty::Expert:
        case Difficulty::ExpertPlus: return 3;
    }
    return 3;
}
constexpr size_t kExpertIndex = 3;

class ChartTiming {
public:
    explicit ChartTiming(int64_t resolution) : resolution_(resolution) {}

    // A tempo at `tick`. Its start in microseconds is the previous tempo's
    // start plus the ticks between, turned into time by the game's
    // Tempo.QuarterTickOffsetToMicroseconds (0x4C4C190), which truncates.
    // A second tempo on one tick replaces the first.
    void add_tempo(int64_t tick, int64_t us_per_quarter) {
        Tempo t{tick, us_per_quarter, 0};
        if (!tempos_.empty()) {
            const Tempo& prev = tempos_.back();
            t.start_us = prev.start_us +
                         static_cast<int64_t>(static_cast<double>(tick - prev.tick) /
                                              static_cast<double>(resolution_) *
                                              static_cast<double>(prev.us_per_quarter));
            if (prev.tick == tick) tempos_.pop_back();
        }
        tempos_.push_back(t);
    }

    // The game's Tempo.MicrosecondsToQuarterTickOffset (0x4C4C090) from the
    // last tempo starting at or before `us`.
    int64_t tick_of(int64_t us) const {
        auto it = std::upper_bound(tempos_.begin(), tempos_.end(), us,
                                   [](int64_t v, const Tempo& t) { return v < t.start_us; });
        const Tempo& t = it == tempos_.begin() ? tempos_.front() : *(it - 1);
        const double quarters =
            static_cast<double>(us - t.start_us) / static_cast<double>(t.us_per_quarter);
        return t.tick + static_cast<int64_t>(round_half_to_even(static_cast<double>(resolution_) * quarters));
    }

    bool empty() const { return tempos_.empty(); }

private:
    int64_t resolution_;
    std::vector<Tempo> tempos_;
};

// The sync track: tempos (a tick difference, then microseconds per quarter
// note) and time signatures (a tick difference, the top number, and the
// bottom number as a power of two). Positions are ticks at the chart's
// resolution (README section 2, "The chart").
void read_sync(Reader r, Song& song, ChartTiming& timing) {
    const int32_t nt = r.count("tempo", 5);
    int64_t tick = 0;
    for (int32_t i = 0; i < nt; ++i) {
        tick += r.v7();
        // A tempo of 0 or less is refused by check_timing_maps, which
        // Song::build_timing calls before any note is timed.
        const int32_t us_per_quarter = r.i32();
        timing.add_tempo(tick, us_per_quarter);
        song.bpm_changes[tick] = 60'000'000.0 / static_cast<double>(us_per_quarter);
    }
    const int32_t ns = r.count("time signature", 3);
    tick = 0;
    for (int32_t i = 0; i < ns; ++i) {
        tick += r.v7();
        const int numerator = r.u8();
        const int power = r.u8();
        // A power this large is no bottom number an int can hold.
        if (power > 30) throw damaged("a time signature's bottom number is too large");
        apply_timesig(song, tick, numerator, 1 << power);
    }
    r.require_done();
    if (timing.empty()) throw damaged("the sync track has no tempo");
}

// The sections track, as Chart.LoadSectionsTrack_Compiled (0x4C393C0) reads
// it: a count, then each section's start measured from the previous one's and
// its name (README section 2, "The chart"). No difference is negative, so the
// list comes out in the tick order Song promises.
std::vector<SongSection> read_sections(Reader r, const ChartTiming& timing) {
    const int32_t n = r.count("section", 2);
    std::vector<SongSection> out;
    out.reserve(static_cast<size_t>(n));
    int64_t us = 0;
    for (int32_t i = 0; i < n; ++i) {
        us += r.v7();
        out.push_back({timing.tick_of(us), r.str()});
    }
    r.require_done();
    return out;
}

struct DrumTrack {
    std::vector<Phrase> sp, solos, single_rolls, double_rolls, fills, flips;
    std::array<std::vector<RawNote>, 4> notes;
};

// FourLaneDrumTrack.LoadFromDat (0x4C5AE10).
DrumTrack read_drums(Reader r) {
    DrumTrack d;
    d.sp = read_phrases(r);
    d.solos = read_phrases(r);
    d.single_rolls = read_phrases(r);
    d.double_rolls = read_phrases(r);
    d.fills = read_phrases(r);
    d.flips = read_phrases(r);
    read_phrases(r);  // face-off, first list
    read_phrases(r);  // face-off, second list
    // Three animation lists.
    for (int32_t i = 0, n = r.count("animation", 6); i < n; ++i) {
        r.v7();
        r.u8();
        r.i32();
    }
    for (int list = 0; list < 2; ++list)
        for (int32_t i = 0, n = r.count("animation", 2); i < n; ++i) {
            r.v7();
            r.u8();
        }
    // Four difficulties, each timed from 0.
    for (std::vector<RawNote>& notes : d.notes) {
        const int32_t n = r.count("note", 3);
        notes.reserve(static_cast<size_t>(n));
        int64_t us = 0;
        for (int32_t i = 0; i < n; ++i) {
            us += r.v7();
            RawNote note;
            note.us = us;
            note.lanes = r.u8();
            // Stage Tour pays a marked note as a plain one
            // (GameRules::dynamics_pay); the marks are read for the chords
            // and the Preview.
            note.dynamics = r.u8();
            notes.push_back(note);
        }
    }
    // The Expert flag list: each flag lands on the first Expert note at or
    // after its time, and the walk goes on from the note after it.
    std::vector<RawNote>& expert = d.notes[kExpertIndex];
    size_t at = 0;
    int64_t us = 0;
    for (int32_t i = 0, n = r.count("flag", 2); i < n; ++i) {
        us += r.v7();
        const uint8_t flag = r.u8();
        while (at < expert.size() && expert[at].us < us) ++at;
        if (at == expert.size())
            throw damaged("an Expert note flag at " + std::to_string(us) + " microseconds has no note at or after it");
        expert[at].flags = flag;
        ++at;
    }
    r.require_done();
    return d;
}

// The accent half and the ghost half of the dynamics byte.
constexpr uint8_t kAccentBits = 0x0F;
constexpr uint8_t kGhostBits = 0xF0;

// Moves the colour `from`'s marks to the colour `to`, for a note the flip
// moves to a colour no other note of its chord holds.
uint8_t move_dynamics(uint8_t dynamics, uint8_t from, uint8_t to) {
    const bool accent = (dynamics & from & kAccentBits) != 0;
    const bool ghost = (dynamics & from & kGhostBits) != 0;
    return static_cast<uint8_t>((dynamics & ~(from | to)) | (accent ? to & kAccentBits : 0) |
                                (ghost ? to & kGhostBits : 0));
}

// The disco flip as DrumTrack.Create writes it: a snare with no yellow
// becomes a yellow cymbal, a yellow with no snare a snare, and a note with
// both turns its yellow pad into a yellow cymbal. A moved note keeps its own
// accent or ghost mark: the mark moves to its new colour's bits.
void disco_flip(uint8_t& lanes, uint8_t& dynamics) {
    if ((lanes & (kYellowPad | kYellowCymbal)) == 0) {
        if (lanes & kSnare) {
            lanes = static_cast<uint8_t>((lanes & ~kSnare) | kYellowCymbal);
            dynamics = move_dynamics(dynamics, kSnareDynamics, kYellowDynamics);
        }
    } else if ((lanes & kSnare) == 0) {
        lanes = static_cast<uint8_t>((lanes & ~(kYellowPad | kYellowCymbal)) | kSnare);
        dynamics = move_dynamics(dynamics, kYellowDynamics, kSnareDynamics);
    } else {
        lanes = static_cast<uint8_t>((lanes & ~kYellowPad) | kYellowCymbal);
    }
}

// The four-lane fold: each cymbal onto its pad.
uint8_t fold_cymbals(uint8_t lanes) {
    return static_cast<uint8_t>((lanes & 0x1F) | ((lanes >> 3) & 0xFC));
}

// Whether a note holds exactly one lane besides the kick. DrumTrack.Create
// (0x4C9F020) gives a flamed note its flam lane only then: with two lanes, a
// pad and its cymbal in Pro Drums among them, the flag is dropped.
bool has_one_lane(uint8_t lanes) {
    const uint8_t pads = static_cast<uint8_t>(lanes & ~kKick);
    return pads != 0 && (pads & (pads - 1)) == 0;
}

// A colour's mark in the dynamics byte; the accent bit is read first, as the
// game's GetDynamics reads it.
NoteDynamicType dynamic_of(uint8_t dynamics, uint8_t colour_bits) {
    if (dynamics & colour_bits & kAccentBits) return NoteDynamicType::Accent;
    if (dynamics & colour_bits & kGhostBits) return NoteDynamicType::Ghost;
    return NoteDynamicType::Normal;
}

Chord chord_of(uint8_t lanes, uint8_t dynamics) {
    Chord chord(kStageTourRules);
    const auto add = [&](uint8_t lane, NoteColor color, NoteCymbalType cymbal, uint8_t colour_bits) {
        if (lanes & lane) chord.add_note(color, cymbal).dynamictype = dynamic_of(dynamics, colour_bits);
    };
    if (lanes & kKick) chord.add_kick(false, NoteDynamicType::Normal);
    add(kSnare, NoteColor::Red, NoteCymbalType::Normal, kSnareDynamics);
    add(kYellowPad, NoteColor::Yellow, NoteCymbalType::Normal, kYellowDynamics);
    add(kYellowCymbal, NoteColor::Yellow, NoteCymbalType::Cymbal, kYellowDynamics);
    add(kBluePad, NoteColor::Blue, NoteCymbalType::Normal, kBlueDynamics);
    add(kBlueCymbal, NoteColor::Blue, NoteCymbalType::Cymbal, kBlueDynamics);
    add(kGreenPad, NoteColor::Green, NoteCymbalType::Normal, kGreenDynamics);
    add(kGreenCymbal, NoteColor::Green, NoteCymbalType::Cymbal, kGreenDynamics);
    return chord;
}

// The chords a span of microseconds holds, as tick bounds a tick-based owner
// can test: every chord whose time lies in the span has a tick in
// [first_tick, end_tick], and every other chord a tick outside it. The game
// decides membership on microseconds, before any rounding to ticks, so two
// times within half a tick of each other can round to one tick; the bounds
// are taken from the chords next to the span so that rounding never moves a
// chord across a bound. `us` and `ticks` are the chords' times, both strictly
// rising. `end_included` says whether a chord at end_us is inside.
struct TickSpan {
    int64_t first_tick = 0;
    int64_t last_tick = 0;  // the last tick inside (end included)
    size_t first = 0;       // the chords inside are [first, last)
    size_t last = 0;
};

TickSpan tick_span(const std::vector<int64_t>& us, const std::vector<int64_t>& ticks,
                   const ChartTiming& timing, int64_t start_us, int64_t end_us, bool end_included) {
    TickSpan s;
    s.first = static_cast<size_t>(std::lower_bound(us.begin(), us.end(), start_us) - us.begin());
    s.last = static_cast<size_t>(
        (end_included ? std::upper_bound(us.begin(), us.end(), end_us) : std::lower_bound(us.begin(), us.end(), end_us)) -
        us.begin());
    s.first_tick = timing.tick_of(start_us);
    if (s.first > 0) s.first_tick = std::max(s.first_tick, ticks[s.first - 1] + 1);
    s.last_tick = timing.tick_of(end_us);
    if (s.last < ticks.size()) s.last_tick = std::min(s.last_tick, ticks[s.last] - 1);
    return s;
}

// One roll the game keeps, and whether it is a double roll.
struct Roll {
    Phrase span;
    bool double_lane = false;
};

// The rolls the game keeps, as DrumTrack.InitLanePhrases (0x4CA0890) builds
// them: the single-lane and double-lane lists merged by start, a double roll
// first when both start together, and a roll that starts before the end of
// the last roll kept is dropped. Both lists are in start order, as
// read_phrases reads them.
std::vector<Roll> kept_rolls(const std::vector<Phrase>& singles, const std::vector<Phrase>& doubles) {
    std::vector<Roll> merged;
    merged.reserve(singles.size() + doubles.size());
    size_t i = 0, j = 0;
    while (i < singles.size() || j < doubles.size()) {
        const bool take_double = j < doubles.size() && (i == singles.size() || doubles[j].start_us <= singles[i].start_us);
        merged.push_back(take_double ? Roll{doubles[j++], true} : Roll{singles[i++], false});
    }
    std::vector<Roll> kept;
    kept.reserve(merged.size());
    for (const Roll& roll : merged)
        if (kept.empty() || roll.span.start_us >= kept.back().span.end_us) kept.push_back(roll);
    return kept;
}

}  // namespace

double round_half_to_even(double exact_ticks) {
    const double size = std::fabs(exact_ticks);
    double whole = std::floor(size);
    const double fraction = size - whole;
    if (fraction > 0.5 || (fraction == 0.5 && std::fmod(whole, 2.0) != 0.0)) whole += 1.0;
    return exact_ticks < 0 ? -whole : whole;
}

StageTourChart read_stagetour_chart(const std::vector<uint8_t>& song_file, const ChartReading& reading,
                                    const core::Rules& rules, FillDeadlineRule fills) {
    // The game has no Note Shuffle, so a reading that asks for it is one this
    // reader cannot honour; reading the chart as written would show the user a
    // chart they did not ask for.
    if (reading.noteshuffle) throw ChartFileError("Stage Tour has no Note Shuffle.");

    // SongFile.ReadHeader: magic, version, then (position, length) for the
    // album art, the chart data and the lip sync.
    Reader header(song_file, 0, song_file.size(), "the song file");
    if (header.u32() != kSongFileMagic) throw damaged("the song file does not start with STSG");
    require_version("STSG", header.u32(), kSongFileVersion);
    std::array<int64_t, 6> sections{};
    for (int64_t& v : sections) v = header.i64();
    if (sections[2] < 0 || sections[3] < 0) throw damaged("the chart data's place in the file is negative");

    // Chart.LoadCompiled: magic, version, resolution, song end, ten tracks.
    Reader chart(song_file, static_cast<uint64_t>(sections[2]), static_cast<uint64_t>(sections[3]),
                 "the chart data");
    if (chart.u32() != kChartMagic) throw damaged("the chart data does not start with STct");
    require_version("STct", chart.u32(), kChartVersion);
    const int32_t resolution = chart.i32();
    if (resolution <= 0) throw damaged("the resolution is not above 0");
    // The header's song end. The game ends a song on the audio's length, not
    // on this (README section 2, "What ends the song"), so no note is cut by
    // it.
    chart.i64();

    StageTourChart out{Song(resolution), {}};
    Song& song = out.song;
    song.game_rules = &kStageTourRules;
    ChartTiming timing(resolution);
    std::optional<DrumTrack> drums;

    static const char* const kTrackNames[] = {"sync",   "beat lines", "sections", "venue",          "guitar",
                                              "rhythm", "drums",      "vocals",   "four-lane pad", "five-lane pad"};
    for (int t = 0; t < 10; ++t) {
        const std::string name = std::string("the ") + kTrackNames[t] + " track";
        if (chart.u32() != kTrackMagic) throw damaged(name + " does not start with STtk");
        const int32_t length = chart.i32();
        if (length < 0) throw damaged(name + "'s length is negative");
        Reader track = chart.slice(static_cast<uint64_t>(length), name);
        if (t == 0) {
            if (length == 0) throw damaged("the sync track is empty");
            read_sync(track, song, timing);
        } else if (t == 2 && length > 0) {
            song.practice_sections = read_sections(track, timing);
        } else if (t == 6 && length > 0) {
            drums = read_drums(track);
        }
    }
    chart.require_done();

    song.set_speed_percent(reading.speed_percent);
    song.build_timing();
    if (!drums.has_value()) return out;

    // DrumTrack.Create (0x4C9F020), in its order: kicks, flips, the fold.
    const bool pro = reading.prodrums;
    const uint8_t drop_kick_flag = reading.difficulty == Difficulty::ExpertPlus ? kNonPlusKickOnly : kPlusKickOnly;
    const std::vector<RawNote>& stored = drums->notes[stored_difficulty(reading.difficulty)];
    std::vector<SongTimestamp> chords;
    chords.reserve(stored.size());
    std::vector<int64_t> kept_us, kept_ticks;
    PhraseWalk flips(drums->flips), solos(drums->solos);
    for (const RawNote& note : stored) {
        uint8_t lanes = note.lanes;
        uint8_t dynamics = note.dynamics;
        if ((lanes & kKick) && (note.flags & drop_kick_flag) == drop_kick_flag) lanes &= static_cast<uint8_t>(~kKick);
        if (lanes == 0) continue;
        if (!pro && flips.contains(note.us)) disco_flip(lanes, dynamics);
        if (!pro) lanes = fold_cymbals(lanes);

        const int64_t tick = timing.tick_of(note.us);
        if (!kept_ticks.empty() && tick <= kept_ticks.back())
            throw damaged("two drum notes fall on tick " + std::to_string(tick));
        if ((note.flags & kFlam) && has_one_lane(lanes)) out.flam_chords.push_back(chords.size());
        SongTimestamp ts{song.timecode(tick), chord_of(lanes, dynamics)};
        ts.flag_solo = solos.contains(note.us);
        chords.push_back(ts);
        kept_us.push_back(note.us);
        kept_ticks.push_back(tick);
    }

    // Stage Power phrases (start <= t < end, the game's IsInPhrase) go to
    // their chord through close_sp_phrase, called as its definition asks:
    // before the first chord at or past the phrase's end is added, and once
    // more after the last chord.
    std::vector<TickSpan> phrases;
    phrases.reserve(drums->sp.size());
    for (const Phrase& p : drums->sp)
        phrases.push_back(tick_span(kept_us, kept_ticks, timing, p.start_us, p.end_us, /*end_included=*/false));
    song.sequence.reserve(chords.size());
    size_t next_phrase = 0;
    const auto close_phrases_before = [&](size_t chord) {
        for (; next_phrase < phrases.size() && phrases[next_phrase].last <= chord; ++next_phrase)
            close_sp_phrase(song, phrases[next_phrase].first_tick, phrases[next_phrase].last_tick + 1);
    };
    for (size_t i = 0; i < chords.size(); ++i) {
        close_phrases_before(i);
        song.sequence.push_back(std::move(chords[i]));
    }
    close_phrases_before(chords.size());
    song.solo_sections = find_solo_sections(song.sequence);

    // Drum rolls: a note is inside a roll when start <= t < end
    // (CommonTrackOps.IsInPhrase<LanePhrase>, which DrumTrack.Create asks).
    // Each roll's tick bounds hold exactly those chords, end tick included,
    // and light_drum_lanes picks its pads under the song's game. The reader
    // shuffles no notes, so the lanes read the chords as charted.
    std::vector<DrumLane> lanes;
    for (const Roll& roll : kept_rolls(drums->single_rolls, drums->double_rolls)) {
        const TickSpan s =
            tick_span(kept_us, kept_ticks, timing, roll.span.start_us, roll.span.end_us, /*end_included=*/false);
        lanes.push_back({s.first_tick, s.last_tick, roll.double_lane, {}});
    }
    song.drum_lanes = light_drum_lanes(std::move(lanes), song.sequence, /*noteshuffle=*/false, *song.game_rules);

    // A fill holds start <= t <= end (DrumTrack.IsInActivation). A fill with
    // no chord inside has no activation note in the game, so it is not
    // placed.
    std::vector<AuthoredFill> authored;
    authored.reserve(drums->fills.size());
    for (const Phrase& f : drums->fills) {
        const TickSpan s = tick_span(kept_us, kept_ticks, timing, f.start_us, f.end_us, /*end_included=*/true);
        if (s.last > s.first) authored.push_back({s.first_tick, s.last_tick});
    }
    place_authored_fills(song, authored, rules.fill_land_slop_beats, std::nullopt, fills);
    song.check_activations(rules, fills);
    return out;
}

}  // namespace hydra::stagetour
