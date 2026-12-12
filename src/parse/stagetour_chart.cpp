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

    // A count read as an int32, refused when negative.
    int32_t count(const char* what) {
        const int32_t n = i32();
        if (n < 0) throw damaged(name_ + "'s " + what + " count is negative");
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
    const int32_t n = r.count("phrase");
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

// The game's CommonTrackOps.IsInPhrase (0x17857D0): start <= t < end.
bool in_phrase(const Phrase& p, int64_t us) { return p.start_us <= us && us < p.end_us; }

// One drum note as the chart stores it: its time, its lanes byte, and the
// flags the Expert flag list sets on it.
struct RawNote {
    int64_t us = 0;
    uint8_t lanes = 0;
    uint8_t flags = 0;
};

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
    const int32_t nt = r.count("tempo");
    int64_t tick = 0;
    for (int32_t i = 0; i < nt; ++i) {
        tick += r.v7();
        // A tempo of 0 or less is refused by check_timing_maps, which
        // Song::build_timing calls before any note is timed.
        const int32_t us_per_quarter = r.i32();
        timing.add_tempo(tick, us_per_quarter);
        song.bpm_changes[tick] = 60'000'000.0 / static_cast<double>(us_per_quarter);
    }
    const int32_t ns = r.count("time signature");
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

struct DrumTrack {
    std::vector<Phrase> sp, solos, fills, flips;
    std::array<std::vector<RawNote>, 4> notes;
};

// FourLaneDrumTrack.LoadFromDat (0x4C5AE10).
DrumTrack read_drums(Reader r) {
    DrumTrack d;
    d.sp = read_phrases(r);
    d.solos = read_phrases(r);
    read_phrases(r);  // single-lane rolls
    read_phrases(r);  // double-lane rolls
    d.fills = read_phrases(r);
    d.flips = read_phrases(r);
    read_phrases(r);  // face-off, first list
    read_phrases(r);  // face-off, second list
    // Three animation lists.
    for (int32_t i = 0, n = r.count("animation"); i < n; ++i) {
        r.v7();
        r.u8();
        r.i32();
    }
    for (int list = 0; list < 2; ++list)
        for (int32_t i = 0, n = r.count("animation"); i < n; ++i) {
            r.v7();
            r.u8();
        }
    // Four difficulties, each timed from 0.
    for (std::vector<RawNote>& notes : d.notes) {
        const int32_t n = r.count("note");
        notes.reserve(static_cast<size_t>(n));
        int64_t us = 0;
        for (int32_t i = 0; i < n; ++i) {
            us += r.v7();
            RawNote note;
            note.us = us;
            note.lanes = r.u8();
            r.u8();  // dynamics: Stage Tour pays a marked note as a plain one (GameRules::dynamics_pay)
            notes.push_back(note);
        }
    }
    // The Expert flag list: each flag lands on the first Expert note at or
    // after its time, and the walk goes on from the note after it.
    std::vector<RawNote>& expert = d.notes[kExpertIndex];
    size_t at = 0;
    int64_t us = 0;
    for (int32_t i = 0, n = r.count("flag"); i < n; ++i) {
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

// The disco flip as DrumTrack.Create writes it: a snare with no yellow
// becomes a yellow cymbal, a yellow with no snare a snare, and a note with
// both turns its yellow pad into a yellow cymbal.
uint8_t disco_flip(uint8_t lanes) {
    if ((lanes & (kYellowPad | kYellowCymbal)) == 0) {
        if (lanes & kSnare) lanes = static_cast<uint8_t>((lanes & ~kSnare) | kYellowCymbal);
    } else if ((lanes & kSnare) == 0) {
        lanes = static_cast<uint8_t>((lanes & ~(kYellowPad | kYellowCymbal)) | kSnare);
    } else {
        lanes = static_cast<uint8_t>((lanes & ~kYellowPad) | kYellowCymbal);
    }
    return lanes;
}

// The four-lane fold: each cymbal onto its pad.
uint8_t fold_cymbals(uint8_t lanes) {
    return static_cast<uint8_t>((lanes & 0x1F) | ((lanes >> 3) & 0xFC));
}

Chord chord_of(uint8_t lanes) {
    Chord chord(kStageTourRules);
    if (lanes & kKick) chord.add_kick(false, NoteDynamicType::Normal);
    if (lanes & kSnare) chord.add_note(NoteColor::Red);
    if (lanes & kYellowPad) chord.add_note(NoteColor::Yellow);
    if (lanes & kYellowCymbal) chord.add_note(NoteColor::Yellow, NoteCymbalType::Cymbal);
    if (lanes & kBluePad) chord.add_note(NoteColor::Blue);
    if (lanes & kBlueCymbal) chord.add_note(NoteColor::Blue, NoteCymbalType::Cymbal);
    if (lanes & kGreenPad) chord.add_note(NoteColor::Green);
    if (lanes & kGreenCymbal) chord.add_note(NoteColor::Green, NoteCymbalType::Cymbal);
    return chord;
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
    std::vector<int64_t> kept_us;
    for (const RawNote& note : drums->notes[stored_difficulty(reading.difficulty)]) {
        uint8_t lanes = note.lanes;
        if ((lanes & kKick) && (note.flags & drop_kick_flag) == drop_kick_flag) lanes &= static_cast<uint8_t>(~kKick);
        if (lanes == 0) continue;
        if (!pro && std::any_of(drums->flips.begin(), drums->flips.end(),
                                [&](const Phrase& p) { return in_phrase(p, note.us); }))
            lanes = disco_flip(lanes);
        if (!pro) lanes = fold_cymbals(lanes);

        const int64_t tick = timing.tick_of(note.us);
        if (!song.sequence.empty() && tick <= song.sequence.back().timecode.ticks())
            throw damaged("two drum notes fall on tick " + std::to_string(tick));
        if ((note.flags & kFlam) && lanes > kKick) out.flam_chords.push_back(song.sequence.size());
        SongTimestamp ts{song.timecode(tick), chord_of(lanes)};
        ts.flag_solo = std::any_of(drums->solos.begin(), drums->solos.end(),
                                   [&](const Phrase& p) { return in_phrase(p, note.us); });
        song.sequence.push_back(ts);
        kept_us.push_back(note.us);
    }

    // A Stage Power phrase is paid on its last note (start <= t < end).
    for (const Phrase& p : drums->sp) {
        for (size_t i = kept_us.size(); i-- > 0;) {
            if (kept_us[i] < p.start_us) break;
            if (in_phrase(p, kept_us[i])) {
                song.sequence[i].flag_sp = true;
                song.sequence[i].sp_phrase_start = timing.tick_of(p.start_us);
                break;
            }
        }
    }

    std::vector<AuthoredFill> authored;
    authored.reserve(drums->fills.size());
    for (const Phrase& f : drums->fills) authored.push_back({timing.tick_of(f.start_us), timing.tick_of(f.end_us)});
    place_authored_fills(song, authored, rules.fill_land_slop_beats, std::nullopt, fills);
    song.check_activations(rules, fills);
    return out;
}

}  // namespace hydra::stagetour
