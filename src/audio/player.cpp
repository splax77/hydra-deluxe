#include "audio/player.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "audio/frames.h"

namespace hydra::audio {

Playhead::Playhead(std::unique_ptr<MixSource> source) : source_(std::move(source)) {
    take_format();
}

void Playhead::take_format() {
    channels_ = source_ ? source_->channels() : 0;
    sample_rate_ = source_ ? source_->sample_rate() : 0;
    length_ = source_ && channels_ > 0 ? std::max<int64_t>(source_->length_frames(), 0) : 0;
}

std::unique_ptr<MixSource> Playhead::swap_source(std::unique_ptr<MixSource> source) {
    std::swap(source_, source);
    take_format();
    position_ = std::clamp<int64_t>(position_, 0, length_);
    // Never equal to a position, so read_frames seeks the new source first.
    source_position_ = kUnknownCursor;
    return source;
}

void Playhead::play() { playing_ = true; }
void Playhead::pause() { playing_ = false; }
void Playhead::toggle() { playing_ = !playing_; }

void Playhead::seek_frames(int64_t frame) {
    position_ = std::clamp<int64_t>(frame, 0, length_);
}

void Playhead::seek_ms(PlayedMs ms) {
    if (sample_rate_ <= 0) return;
    seek_frames(frames_of_ms(ms, sample_rate_).count());
}

PlayedMs Playhead::position_ms() const { return ms_of_frames<PlayedMs>(Frames{position_}, sample_rate_); }

PlayedMs Playhead::length_ms() const { return ms_of_frames<PlayedMs>(Frames{length_}, sample_rate_); }

int64_t Playhead::read_frames(float* out, int64_t frame_count) {
    if (frame_count <= 0) return 0;
    std::size_t total = static_cast<std::size_t>(frame_count) * channels_;

    if (!playing_) {
        std::memset(out, 0, total * sizeof(float));
        return 0;
    }

    int64_t avail = length_ - position_;
    int64_t n = std::min<int64_t>(frame_count, std::max<int64_t>(avail, 0));

    int64_t got = 0;
    std::size_t written = 0;
    if (n > 0) {
        // A seek (or resume after one) moved the playhead: move the source
        // once, here on the device thread. A resume from where the source
        // already is needs no seek, so pause/play doesn't restart decoders.
        if (source_position_ != position_) {
            source_->seek(position_);
            source_position_ = position_;
        }
        got = std::clamp<int64_t>(source_->read(out, n), 0, n);
        source_position_ += got;
        written = static_cast<std::size_t>(got) * channels_;
        if (gain_ != 1.0f)
            for (std::size_t i = 0; i < written; ++i) out[i] *= gain_;
    }
    // Silence any frames past the end of the mix (or a source that came up
    // short, which then gets re-seeked on the next read).
    if (written < total)
        std::memset(out + written, 0, (total - written) * sizeof(float));

    // The clock moves the full span even when the source came up short, so
    // the audio stays in step with the master clock; only the return value
    // reports the shortfall.
    position_ += n;
    if (position_ >= length_) {
        position_ = length_;  // clamp; the master clock rests at the end
        playing_ = false;     // auto-pause at end of stream
    }
    return got;
}

}  // namespace hydra::audio
