// PreviewTransport — the Preview's Transport (CONTEXT.md): play, pause and
// seek together with the master clock, and the audio playhead that follows it
// (docs/adr/0008).
//
// The clock is the master. It is the song time the highway is drawn at, and
// the audio is seeked to it on play and then just follows. A seek re-syncs
// the audio to the clock: while the clock plays, the playhead is set playing
// again, even if it had paused itself at the end of its audio. A chart with
// no audio still plays and scrubs — the clock runs on its own.
//
// The playhead is shared with the audio thread, so every access to it goes
// through this object's lock, including the device's pull via read_frames().
// The clock is GUI-thread state and is not locked. The transport also holds
// the stop-at-end rule: tick() pauses and pins the time at the end of the
// song, so call it once per frame where the highway is drawn.

#ifndef HYDRA_UI_PREVIEW_TRANSPORT_H
#define HYDRA_UI_PREVIEW_TRANSPORT_H

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

#include "app/preview_clock.h"
#include "app/preview_source.h"  // audio_ms_of_chart_ms, chart_ms_of_audio_ms
#include "audio/frames.h"
#include "audio/player.h"
#include "core/audio_time.h"  // AudioFileMs, AudioOffsetMs, PlayedMs

namespace hydra::ui {

// The chart sync rule lives in app/preview_source.h, so code outside the UI
// can ask it without reaching into the UI.
using app::audio_ms_of_chart_ms;
using app::chart_ms_of_audio_ms;

class PreviewTransport {
public:
    explicit PreviewTransport(app::PreviewClock::Now now = &app::PreviewClock::steady_now);

    PreviewTransport(const PreviewTransport&) = delete;
    PreviewTransport& operator=(const PreviewTransport&) = delete;

    // Load a chart's audio (may be null/empty for a chart with no audio),
    // where chart time 0 sits in the audio (audio_ms_of_chart_ms; never
    // negative, see audio::mix_song_stems), and the song speed the chart is
    // timed at (SongTiming::speed_ratio). Away from a ratio of 1 the playhead
    // must play the stretched mix (audio::play_at_speed), whose frames are
    // played frames. Resets the playhead to chart time 0, paused. Where
    // playback ends is set apart, by set_song_length_ms: the audio's own
    // length never decides it.
    void load(std::unique_ptr<audio::Playhead> playhead,
              audio::AudioOffsetMs audio_offset_ms = audio::AudioOffsetMs{}, double speed_ratio = 1.0);
    void unload();  // drop the playhead, back to an empty paused transport

    void play();    // seeks the playhead to the clock and starts both
    void pause();
    void toggle();
    // Clamped to [0, length_ms()]. Moves the playhead with the clock and,
    // while the clock plays, sets the playhead playing again.
    void seek_ms(double ms);
    bool playing() const;
    // Where playback stops: the song's length when has_song_length accepts
    // it, else 0, and with 0 nothing stops the clock. The time box, the
    // scrubber and its gold marks read this one end (D255, the user's
    // answer 5).
    double length_ms() const;
    bool has_audio() const;  // a loaded playhead with > 0 frames

    // The song's length as the load worked out (app::song_length_ms), or
    // none; length_ms() follows it. The audio, the play state and the clock
    // stay as they are, except that a clock past a shorter end is pulled back
    // to it, as seek_ms clamps. unload() clears it.
    void set_song_length_ms(std::optional<double> song_length_ms);
    std::optional<double> song_length_ms() const { return song_length_ms_; }

    // The loaded song timed again: new notes of the same chart at
    // `speed_ratio` (SongTiming::speed_ratio), whose length is
    // `song_length_ms`. At the loaded ratio this is set_song_length_ms. At
    // another ratio the same audio plays at the new speed from the same place
    // in the file (file_ms), and plays on if it was playing: the playhead's
    // plain mix (audio::plain_of) is wrapped again (audio::play_at_speed),
    // with nothing opened or decoded again. The wrap is built on this thread
    // between two swaps under the lock (audio::Playhead::swap_source), so the
    // device's pull never waits on it; meanwhile the paused playhead has no
    // source and the pull writes nothing into the device's buffer, which
    // miniaudio hands over silenced. If play_at_speed throws, the mix is
    // lost: the song stays paused with no audio at the new timing, and the
    // error goes on to the caller.
    void set_timing(double speed_ratio, std::optional<double> song_length_ms);
    double speed_ratio() const { return speed_ratio_; }

    // The song time now. If playing and at/after the end, pauses and pins the
    // time to length_ms() (the stop-at-end rule) — so call this once per frame
    // where the highway is drawn.
    double tick();
    double now_ms() const;  // read-only, no end handling

    // The clock's place in the audio file: now_ms() through the chart sync
    // rule (audio_ms_of_chart_ms) at the loaded offset and speed. Unlike
    // now_ms(), it does not change with the song speed, so it is what a
    // reload at another speed carries across (PreviewController::open).
    audio::AudioFileMs file_ms() const;
    // Seek to the clock time that file place `file_ms` plays at under the
    // loaded offset and speed (chart_ms_of_audio_ms); seek_ms clamps it.
    void seek_file_ms(audio::AudioFileMs file_ms);
    // Where chart time 0 sits in the loaded audio, as load() got it.
    audio::AudioOffsetMs audio_offset_ms() const { return audio_offset_ms_; }

    // Applied to the playhead if any (audio::Playhead::set_gain owns the
    // floor at 0), and remembered as given for the next load.
    void set_gain(float gain);
    float gain() const { return gain_; }

    // Device-facing: the pull source. Locks internally. Returns real frames
    // written.
    int64_t read_frames(float* out, int64_t frame_count);
    int channels() const;  // 0 when no audio
    int sample_rate() const;

private:
    // Where the playhead goes for chart time `chart_ms`
    // (app::played_ms_of_chart_ms). Called under mu_.
    audio::PlayedMs playhead_ms(double chart_ms) const;

    app::PreviewClock clock_;  // GUI thread only
    std::optional<double> song_length_ms_;
    audio::AudioOffsetMs audio_offset_ms_;  // as audio_ms_of_chart_ms takes it
    double speed_ratio_ = 1.0;              // as audio_ms_of_chart_ms takes it
    float gain_ = 1.0f;
    mutable std::mutex mu_;  // guards playhead_ (device thread pulls, GUI controls)
    std::unique_ptr<audio::Playhead> playhead_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_TRANSPORT_H
