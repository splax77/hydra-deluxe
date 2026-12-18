#include "parse/midi.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "core/strutil.h"  // equals_ci
#include "core/winstr.h"  // read_file_bytes
#include "parse/text_decode.h"  // decode_chart_text, one text event at a time
#include "parse/timesig.h"

namespace hydra {
namespace {

using MType = Message::Type;

// The meta types the readers pick out by number: the track name (D78), and
// the tempo and meter the first track carries.
constexpr int kTrackNameMeta = 0x03;
constexpr int kSetTempoMeta = 0x51;
constexpr int kTimeSignatureMeta = 0x58;

// The track names the song parser finds its tracks by. is_drums_track_name
// and is_events_track_name are the only tests of them: MidiFile::drums_track
// and MidiFile::events_track ask them, and so does the reader when it picks a
// track's name (TrackNamePick, D78), so the lookups and that choice always
// agree.
//
// The names are spelled as Clone Hero 1.1 spells them.
constexpr std::string_view kDrumsTrackNames[] = {"part drums", "part drum"};
constexpr std::string_view kEventsTrackName = "events";

// Whether `name` is a drum track name (kDrumsTrackNames) in any ASCII case.
// Case is ignored because Clone Hero 1.1 lowercases each track name
// (ToLowerInvariant at 0x2155FDF) before it compares it (0x2156134 and
// 0x21564A8), with no trim, so the game plays "PART DRUM" and "Part Drums"
// alike (D252). ASCII lowering gives the same answer for these names: track
// names are UTF-8 (decode_chart_text), and no non-ASCII character lowercases
// to one of their letters.
bool is_drums_track_name(std::string_view name) {
    return std::any_of(std::begin(kDrumsTrackNames), std::end(kDrumsTrackNames),
                       [&](std::string_view drums) { return equals_ci(name, drums); });
}

// Whether `name` is the events track name (kEventsTrackName) in any ASCII
// case. Case is ignored because Clone Hero 1.1 compares each track name with
// it using OrdinalIgnoreCase (String.Equals with comparison type 5 at
// 0x2155F30 and 0x2155F36), so the game reads "EVENTS" and "Events" alike
// (D253). ASCII case folding gives the same answer for this name: track names
// are UTF-8 (decode_chart_text), and no non-ASCII character changes case to
// one of its letters.
bool is_events_track_name(std::string_view name) {
    return equals_ci(name, kEventsTrackName);
}

// The names TrackNamePick lets win (D78): a drum or events track name, by the
// two name tests above.
bool recognized_track_name(const std::string& name) {
    return is_drums_track_name(name) || is_events_track_name(name);
}

// mido splits the string-valued metas across two attribute names, and the
// split is load-bearing (see the header). These are the meta types that carry
// their string as `text`.
bool text_meta(int meta_type, MType* type) {
    switch (meta_type) {
        case 0x01: *type = MType::Text; return true;
        case 0x02: *type = MType::Copyright; return true;
        case 0x05: *type = MType::Lyrics; return true;
        case 0x06: *type = MType::Marker; return true;
        case 0x07: *type = MType::CueMarker; return true;
        default: return false;
    }
}

// These carry their string as `name`. 0x08 is deliberately absent: mido has no
// spec for it, so it arrives as an unknown meta with neither attribute.
bool name_meta(int meta_type, MType* type) {
    switch (meta_type) {
        case kTrackNameMeta: *type = MType::TrackName; return true;
        case 0x04: *type = MType::InstrumentName; return true;
        case 0x09: *type = MType::DeviceName; return true;
        default: return false;
    }
}

// How many data bytes follow each channel status, indexed by the status
// byte's high four bits; -1 marks a status that is not a channel status.
// A table rather than a switch, so this once-per-event read has no indirect
// jump for the CPU to mispredict.
constexpr int8_t kChannelDataLen[16] = {
    -1, -1, -1, -1, -1, -1, -1, -1,  // 0x00-0x70: data bytes, not statuses
    2,                               // 0x80 note-off
    2,                               // 0x90 note-on
    2,                               // 0xA0 aftertouch
    2,                               // 0xB0 control change
    1,                               // 0xC0 program change
    1,                               // 0xD0 channel pressure
    2,                               // 0xE0 pitch bend
    -1,                              // 0xF0 system messages
};

// `high` is the status byte with its low four bits cleared.
int channel_data_len(int high) {
    return kChannelDataLen[(high >> 4) & 0x0F];
}

uint32_t be32(const uint8_t* d, size_t at) {
    return (uint32_t(d[at]) << 24) | (uint32_t(d[at + 1]) << 16) |
           (uint32_t(d[at + 2]) << 8) | uint32_t(d[at + 3]);
}

int16_t be16(const uint8_t* d, size_t at) {
    return int16_t((uint16_t(d[at]) << 8) | uint16_t(d[at + 1]));
}

// A variable-length quantity, 7 bits per byte. Advances pos. Accumulates in
// 64 bits so a malformed 5+-byte quantity reads as mido reads it (Python
// integers do not wrap) instead of wrapping at 32 bits.
uint64_t read_varlen(const uint8_t* data, size_t& pos, size_t end) {
    uint64_t value = 0;
    while (pos < end) {
        uint8_t b = data[pos++];
        value = (value << 7) | (b & 0x7F);
        if (!(b & 0x80)) break;
    }
    return value;
}

// mido's MAX_MESSAGE_LENGTH. mido's read_bytes raises for any meta or sysex
// message longer than this, and nothing catches it, so mido refuses the whole
// file. Hydra refuses it too (D274 decision 25). The cap also keeps
// `pos += length` from wrapping the read position.
constexpr uint64_t kMaxMessageLength = 1000000;

// A meta or sysex length. Throws MidiError, with mido's wording, past the cap.
uint64_t read_message_length(const uint8_t* data, size_t& pos, size_t end) {
    const uint64_t length = read_varlen(data, pos, end);
    if (length > kMaxMessageLength)
        throw MidiError("Message length " + std::to_string(length) +
                        " exceeds maximum length " + std::to_string(kMaxMessageLength));
    return length;
}

// A note's data byte as mido reads it with clip=True: clamped, not rejected.
uint8_t clip_data_byte(uint8_t b) {
    return b < kMidiDataValues ? b : uint8_t{kMidiDataValues - 1};
}

// Build the meta events the song parser can act on; returns false to skip the
// rest.
bool meta_message(int meta_type, const uint8_t* payload, size_t len,
                  int64_t time, Message* out) {
    if (meta_type == kSetTempoMeta && len == 3) {
        out->type = MType::SetTempo;
        out->time = time;
        out->tempo = (uint32_t(payload[0]) << 16) |
                     (uint32_t(payload[1]) << 8) | uint32_t(payload[2]);
        return true;
    }

    if (meta_type == kTimeSignatureMeta && len >= 2) {
        out->type = MType::TimeSignature;
        out->time = time;
        out->numerator = payload[0];
        // Stored as a power of two, as mido. timesig_denominator owns the
        // conversion and what an out-of-range exponent reads as.
        out->denominator = timesig_denominator(payload[1]);
        return true;
    }

    MType type;
    if (text_meta(meta_type, &type)) {
        out->type = type;
        out->time = time;
        out->str = decode_chart_text(payload, len);
        out->str_attr = Message::StrAttr::Text;
        return true;
    }
    if (name_meta(meta_type, &type)) {
        out->type = type;
        out->time = time;
        out->str = decode_chart_text(payload, len);
        out->str_attr = Message::StrAttr::Name;
        return true;
    }

    return false;
}

// The header checks and the chunk walk both readers share. Sets the file's
// format and ticks per beat, then hands each MTrk chunk's byte range to
// on_track in file order. Throws MidiError on a file that is not MIDI, counts
// time in SMPTE frames, or holds no MTrk chunk (the song parser reads the
// timing track, MidiFile::timing_track, by its index).
template <class OnTrack>
void walk_chunks(const uint8_t* data, size_t size, int& format, int& ticks_per_beat,
                 OnTrack&& on_track) {
    if (size < 14 || !is_midi_header(data, size)) {
        throw MidiError("not a MIDI file: missing MThd header");
    }

    uint32_t header_len = be32(data, 4);
    format = be16(data, 8);
    // ntracks = be16(data, 10);  // not needed: chunks are walked directly.
    int16_t division = be16(data, 12);

    if (division < 0) {
        // SMPTE timing. Charts are all ticks-per-beat, and treating an SMPTE
        // division as one would silently misplace every note.
        throw MidiError("SMPTE time division is not supported");
    }
    ticks_per_beat = division;

    // Widened before the add, so a header length near 2^32 cannot wrap back
    // to the start of the file.
    size_t pos = 8 + size_t{header_len};
    bool any_track = false;
    while (pos < size) {
        // A chunk header cut short by the end of the file ends the walk, MTrk
        // or not, the way a chunk body cut short is clamped rather than
        // refused.
        if (pos + 8 > size) break;
        uint32_t chunk_len = be32(data, pos + 4);
        if (data[pos] != 'M' || data[pos + 1] != 'T' ||
            data[pos + 2] != 'r' || data[pos + 3] != 'k') {
            // Unknown chunk: the length field still tells us how to skip.
            // Widened before the add, so a length near 2^32 cannot wrap the
            // step to zero and stall the walk.
            pos += 8 + size_t{chunk_len};
            continue;
        }

        size_t start = pos + 8;
        size_t end = std::min(start + chunk_len, size);
        on_track(start, end);
        any_track = true;
        pos = start + chunk_len;
    }
    if (!any_track) throw MidiError("not a MIDI file: no MTrk track");
}

// The one walk over a track's bytes: deltas, running status, metas, sysex and
// channel events, with every length check and throw. What to keep is left to
// the callbacks. on_meta(meta_type, payload, plen, pending) sees every meta;
// on_note(high, d1, d2, pending) sees every note-on and note-off.
// Each returns true when it kept the message; the walk then starts
// a fresh delta, so a dropped message hands its delta to the next kept one
// and absolute time is preserved.
template <class OnMeta, class OnNote>
void walk_track(const uint8_t* data, size_t pos, size_t end, OnMeta&& on_meta,
                OnNote&& on_note) {
    // Ticks accumulated since the last kept message.
    int64_t pending = 0;
    int running = 0;

    while (pos < end) {
        pending += static_cast<int64_t>(read_varlen(data, pos, end));  // delta time

        if (pos >= end) break;

        uint8_t b = data[pos];
        int status;
        if (b & 0x80) {
            status = b;
            ++pos;
            // A meta event must not become the running status (mido excludes
            // only 0xFF). Rock Band rips use running status for the channel
            // event right after a meta event, so 0xFF must not clobber it.
            if (b != 0xFF) running = b;
        } else if (running) {
            status = running;
        } else {
            // Running status with nothing to run from: malformed past here.
            break;
        }

        if (status == 0xFF) {
            if (pos >= end) break;
            int meta_type = data[pos++];
            const uint64_t length = read_message_length(data, pos, end);
            const uint8_t* payload = data + pos;
            size_t avail = end - pos;
            size_t plen = std::min<size_t>(length, avail);
            pos += length;
            if (on_meta(meta_type, payload, plen, pending)) pending = 0;
            continue;
        }

        if (status == 0xF0 || status == 0xF7) {
            const uint64_t length = read_message_length(data, pos, end);
            pos += length;
            continue;
        }

        int high = status & 0xF0;
        int nbytes = channel_data_len(high);
        if (nbytes < 0) {
            // System-common byte we do not model; no length to resync on.
            break;
        }

        if (pos + static_cast<size_t>(nbytes) > end) break;
        uint8_t d1 = data[pos];
        uint8_t d2 = nbytes > 1 ? data[pos + 1] : 0;
        pos += nbytes;

        if (high == 0x90 || high == 0x80) {
            if (on_note(high, d1, d2, pending)) pending = 0;
        }
    }
}

// D78: the first recognized name (recognized_track_name) wins, else the first
// name. Charts carry extra 0x03 metas ("notes" before "PART DRUMS", "Drums"
// after it). YARG.Core's MidReader does the same with IsRecognizedTrackName,
// but only at tick 0; Hydra looks at every tick because some drum tracks get
// their only drum track name after tick 0.
class TrackNamePick {
public:
    // True once a recognized name is chosen; no later name can displace it.
    bool settled() const { return recognized_; }

    void offer(const std::string& candidate, std::string& name) {
        if (recognized_) return;
        const bool recognized = recognized_track_name(candidate);
        if (recognized || !named_) {
            name = candidate;
            named_ = true;
            recognized_ = recognized;
        }
    }

private:
    bool named_ = false;
    bool recognized_ = false;
};

// A note-on or note-off as the reader emits it.
Message note_message(int high, uint8_t d1, uint8_t d2, int64_t time) {
    Message msg;
    msg.type = (high == 0x90) ? MType::NoteOn : MType::NoteOff;
    msg.note = clip_data_byte(d1);
    msg.velocity = clip_data_byte(d2);
    msg.time = time;
    return msg;
}

// The metas the timing track's role keeps in MidiFile::lean.
bool timing_meta(int meta_type) {
    return meta_type == kSetTempoMeta || meta_type == kTimeSignatureMeta;
}

// Room for every message a track of these bytes can hold. A channel event
// with running status is three bytes (delta, two data bytes), the smallest
// message the readers emit, so bytes / 3 is a cheap upper estimate that saves
// the vector's repeated regrowth on huge tracks.
size_t most_messages(size_t pos, size_t end) {
    return (end - pos) / 3;
}

// What a track is to the song parser, and so what MidiFile::lean keeps from it
// (see the header). One track can be both the timing and the events track.
struct LeanRole {
    bool timing = false;
    bool drums = false;
    bool events = false;

    bool any() const { return timing || drums || events; }
    bool texts() const { return drums || events; }
};

// The role of `track`, the last track of `mf` so far, as its name stands.
// drums_track and events_track each take the first track in file order, so no
// later track can change the answer, and a name that TrackNamePick has not
// settled gives neither role.
LeanRole lean_role(const MidiFile& mf, const MidiTrack& track) {
    LeanRole role;
    role.timing = &track == &mf.timing_track();
    role.drums = &track == mf.drums_track();
    role.events = &track == mf.events_track();
    return role;
}

// Reads `track`, the last track of `mf`, from its bytes: its name, its last
// note ticks and the messages its role keeps. The role is known from the first
// byte on the timing track, and from the moment the name settles on the drum
// and events tracks. Returns false when a message the role keeps went by
// before that, so the messages are incomplete. The name is known by then, so a
// second call has the role from the first byte and returns true. Throws where
// the full read throws.
bool read_lean_track(const uint8_t* data, size_t pos, size_t end, const MidiLeanFilter& filter,
                     const MidiFile& mf, MidiTrack& track) {
    LeanRole role = lean_role(mf, track);
    const size_t room = most_messages(pos, end);
    track.messages.clear();
    if (role.any()) track.messages.reserve(room);

    TrackNamePick pick;
    // Whether a text meta, or a note `filter` keeps, was dropped because the
    // role known so far does not keep it.
    bool dropped_text = false;
    bool dropped_note = false;
    bool complete = true;

    // Both callbacks below return false, so walk_track never starts a fresh
    // delta and hands them the absolute tick. Each kept message's delta counts
    // from the kept one before it.
    int64_t kept_tick = 0;
    const auto keep = [&](Message&& msg, int64_t tick) {
        msg.time = tick - kept_tick;
        kept_tick = tick;
        track.messages.push_back(std::move(msg));
    };

    walk_track(
        data, pos, end,
        [&](int meta_type, const uint8_t* payload, size_t plen, int64_t tick) {
            if (meta_type == kTrackNameMeta && !pick.settled()) {
                pick.offer(decode_chart_text(payload, plen), track.name);
                if (!pick.settled()) return false;
                role = lean_role(mf, track);
                complete = !(role.texts() && dropped_text) && !(role.drums && dropped_note);
                if (!complete) role = LeanRole{};  // the second call keeps them all
                if (role.any()) track.messages.reserve(room);
                return false;
            }
            MType text_type;
            const bool text = text_meta(meta_type, &text_type);
            if ((role.timing && timing_meta(meta_type)) || (role.texts() && text)) {
                Message msg;
                if (meta_message(meta_type, payload, plen, tick, &msg)) keep(std::move(msg), tick);
            } else if (text) {
                dropped_text = true;
            }
            return false;
        },
        [&](int high, uint8_t d1, uint8_t d2, int64_t tick) {
            Message msg = note_message(high, d1, d2, tick);
            // Ticks only grow along a track, so the last one seen is the last.
            if (is_gem_pitch(msg.note)) track.last_note_tick = tick;
            if (is_low_vocal_pitch(msg.note)) track.last_low_note_tick = tick;
            if (!filter.keeps(msg)) return false;
            if (role.drums) {
                keep(std::move(msg), tick);
            } else {
                dropped_note = true;
            }
            return false;
        });
    return complete;
}

}  // namespace

bool is_midi_header(const uint8_t* data, size_t size) {
    return size >= 4 && data[0] == 'M' && data[1] == 'T' && data[2] == 'h' && data[3] == 'd';
}

MidiFile::MidiFile(const std::vector<uint8_t>& data) {
    parse(data.data(), data.size());
}

MidiFile::MidiFile(const uint8_t* data, size_t size) {
    parse(data, size);
}

void MidiFile::parse(const uint8_t* data, size_t size) {
    walk_chunks(data, size, format, ticks_per_beat, [&](size_t start, size_t end) {
        tracks.push_back(parse_track(data, start, end));
    });
}

MidiFile MidiFile::lean(const uint8_t* data, size_t size, const MidiLeanFilter& filter) {
    MidiFile mf;
    // Every track is walked, whatever its role, so a bad length anywhere
    // throws as the full read does.
    walk_chunks(data, size, mf.format, mf.ticks_per_beat, [&](size_t start, size_t end) {
        MidiTrack& track = mf.tracks.emplace_back();
        if (!read_lean_track(data, start, end, filter, mf, track))
            read_lean_track(data, start, end, filter, mf, track);
        // most_messages runs high, so the spare room goes back.
        track.messages.shrink_to_fit();
    });
    return mf;
}

bool is_other_instrument_track_name(std::string_view name) {
    return std::any_of(std::begin(kOtherInstrumentTrackNames), std::end(kOtherInstrumentTrackNames),
                       [&](std::string_view other) { return equals_ci(name, other); });
}

bool is_instrument_track_name(std::string_view name) {
    return is_drums_track_name(name) || is_other_instrument_track_name(name);
}

std::optional<int64_t> MidiFile::last_note_end_tick() const {
    std::optional<int64_t> last;
    const auto consider = [&](const MidiTrack& track) {
        // Only a vocals track reads the pitches below the gems as notes.
        std::optional<int64_t> track_last = track.last_note_tick;
        if (equals_ci(track.name, kVocalsTrackName) && track.last_low_note_tick.has_value() &&
            (!track_last.has_value() || *track.last_low_note_tick > *track_last))
            track_last = track.last_low_note_tick;
        if (track_last.has_value() && (!last.has_value() || *track_last > *last))
            last = track_last;
    };
    // The drum track is the one drums_track picks; the other instruments count
    // once per name, from the first track that carries it.
    if (const MidiTrack* const drums = drums_track()) consider(*drums);
    for (size_t i = kFirstInstrumentTrack; i < tracks.size(); ++i) {
        const MidiTrack& track = tracks[i];
        if (!is_other_instrument_track_name(track.name)) continue;
        const auto first = std::find_if(
            tracks.begin() + kFirstInstrumentTrack, tracks.begin() + i,
            [&](const MidiTrack& earlier) { return equals_ci(earlier.name, track.name); });
        if (first == tracks.begin() + i) consider(track);
    }
    return last;
}

const MidiTrack& MidiFile::timing_track() const {
    return tracks[kTimingTrack];
}

const MidiTrack* MidiFile::drums_track() const {
    for (size_t i = kFirstInstrumentTrack; i < tracks.size(); ++i)
        if (is_drums_track_name(tracks[i].name)) return &tracks[i];
    return nullptr;
}

const MidiTrack* MidiFile::events_track() const {
    for (const MidiTrack& track : tracks)
        if (is_events_track_name(track.name)) return &track;
    return nullptr;
}

MidiTrack MidiFile::parse_track(const uint8_t* data, size_t pos, size_t end) {
    MidiTrack track;
    track.messages.reserve(most_messages(pos, end));

    TrackNamePick pick;
    int64_t tick = 0;  // the absolute tick of the last kept message
    walk_track(
        data, pos, end,
        [&](int meta_type, const uint8_t* payload, size_t plen, int64_t pending) {
            Message msg;
            if (!meta_message(meta_type, payload, plen, pending, &msg)) return false;
            if (meta_type == kTrackNameMeta) pick.offer(msg.str, track.name);
            track.messages.push_back(std::move(msg));
            tick += pending;
            return true;
        },
        [&](int high, uint8_t d1, uint8_t d2, int64_t pending) {
            track.messages.push_back(note_message(high, d1, d2, pending));
            tick += pending;
            const int pitch = track.messages.back().note;
            if (is_gem_pitch(pitch)) track.last_note_tick = tick;
            if (is_low_vocal_pitch(pitch)) track.last_low_note_tick = tick;
            return true;
        });
    return track;
}

}  // namespace hydra
