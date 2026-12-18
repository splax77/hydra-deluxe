// See song_audio.h.

#include "audio/song_audio.h"

#include <exception>
#include <utility>

#include "app/user_messages.h"  // plain_error_line
#include "audio/frames.h"
#include "audio/mapped_file.h"
#include "audio/stream_mix.h"
#include "audio/stretch_mix.h"
#include "core/error_kind.h"

namespace hydra::audio {

std::vector<MappedStem> map_labelled_stems(std::vector<app::PreviewAudioStem> stems) {
    std::vector<MappedStem> out;
    out.reserve(stems.size());
    for (app::PreviewAudioStem& s : stems) {
        MappedStem m;
        m.label = std::move(s.label);
        if (s.from_file()) {
            try {
                m.bytes.emplace();
                m.bytes->mapped = MappedFile::open(s.path);
            } catch (const std::exception& e) {
                m.bytes.reset();
                m.error = app::plain_error_line(e);
            }
        } else {
            m.bytes.emplace();
            m.bytes->owned = std::move(s.bytes);
        }
        out.push_back(std::move(m));
    }
    return out;
}

std::vector<std::optional<StemBytes>> map_song_stems(std::vector<app::PreviewAudioStem> stems) {
    std::vector<MappedStem> mapped = map_labelled_stems(std::move(stems));
    std::vector<std::optional<StemBytes>> out;
    out.reserve(mapped.size());
    for (MappedStem& m : mapped) out.push_back(std::move(m.bytes));
    return out;
}

uint64_t stems_total_bytes(const std::vector<MappedStem>& stems) {
    uint64_t total = 0;
    for (const MappedStem& m : stems)
        if (m.bytes) total += m.bytes->size();
    return total;
}

uint64_t stems_total_bytes(const std::vector<std::optional<StemBytes>>& stems) {
    uint64_t total = 0;
    for (const std::optional<StemBytes>& bytes : stems)
        if (bytes) total += bytes->size();
    return total;
}

OpenedStems open_labelled_stems(std::vector<MappedStem> stems, const OpenProgress& progress) {
    const uint64_t total = stems_total_bytes(stems);

    OpenedStems out;
    uint64_t before = 0;  // bytes of the stems already opened
    for (MappedStem& m : stems) {
        if (!m.bytes) {
            // It would not map: no bytes, no reader.
            out.skipped.push_back({std::move(m.label), std::move(m.error)});
            continue;
        }
        const uint64_t size = m.bytes->size();
        std::unique_ptr<StemReader> reader;
        try {
            // The Opus index reports every 4 MB; returning false stops it there.
            OpenProgress stem_progress;
            if (progress)
                stem_progress = [&progress, before, total](uint64_t done, uint64_t) {
                    return progress(before + done, total);
                };
            reader = open_stem_reader(std::move(*m.bytes), stem_progress);
        } catch (const OpenCancelled&) {
            throw;
        } catch (const std::exception& e) {
            // A stem that won't open is skipped (see the header).
            out.skipped.push_back({std::move(m.label), app::plain_error_line(e)});
        }
        if (reader && !stem_reader_playable(reader.get())) {
            // It opened but has no channels or no sample rate, so the mix
            // would drop it: skipped and recorded like a stem that won't open.
            out.skipped.push_back(
                {std::move(m.label),
                 app::plain_error_line(KindedError(
                     ErrorKind::AudioDecode, "stem opened with no channels or no sample rate"))});
            reader.reset();
        }
        if (reader) {
            out.readers.push_back(std::move(reader));
            out.labels.push_back(std::move(m.label));
        }
        before += size;
        if (progress && !progress(before, total)) throw OpenCancelled{};
    }
    return out;
}

std::vector<std::unique_ptr<StemReader>> open_song_stems(
    std::vector<std::optional<StemBytes>> stems, const OpenProgress& progress) {
    std::vector<MappedStem> unnamed;
    unnamed.reserve(stems.size());
    for (std::optional<StemBytes>& bytes : stems) {
        MappedStem m;
        m.bytes = std::move(bytes);
        unnamed.push_back(std::move(m));
    }
    return open_labelled_stems(std::move(unnamed), progress).readers;
}

SongMix mix_labelled_stems(OpenedStems opened, AudioOffsetMs offset_ms, double speed_ratio) {
    SongMix out;
    out.audio_offset_ms = offset_ms;
    int64_t front_pad = 0;
    // The sign check reads the offset out (AudioOffsetMs::ms).
    if (offset_ms.ms() < 0.0) {
        // Silence in front, rounded to whole frames (see SongMix), as long
        // as the offset: frames_of_ms's rounding is the same either side of
        // zero, so the negated count is the negated offset's count.
        front_pad = -frames_of_ms(offset_ms, kOutRate).count();
        out.audio_offset_ms = AudioOffsetMs{};
    }
    // StreamMix's constructor is private to this function, and make_unique
    // cannot reach a private constructor, so the mix is built with new here.
    auto stream = std::unique_ptr<StreamMix>(
        new StreamMix(std::move(opened.readers), kOutRate, kOutChannels, front_pad));
    out.stopped = stream->stopped_early();
    out.labels = std::move(opened.labels);
    out.labels.resize(out.stopped->size());  // one label per flag, as SongMix says
    out.mix = play_at_speed(std::move(stream), speed_ratio);
    return out;
}

SongMix mix_song_stems(std::vector<std::unique_ptr<StemReader>> readers, AudioOffsetMs offset_ms,
                       double speed_ratio) {
    OpenedStems unnamed;
    unnamed.readers = std::move(readers);
    return mix_labelled_stems(std::move(unnamed), offset_ms, speed_ratio);
}

std::vector<std::string> stopped_stem_labels(const StemsStopped& stopped,
                                             const std::vector<std::string>& labels) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < stopped.size() && i < labels.size(); ++i)
        if (stopped.stopped(i)) out.push_back(labels[i]);
    return out;
}

}  // namespace hydra::audio
