// Decoding a video's frames and audio by starting ffmpeg as a child program.
// Nothing here knows what a chart is: it hands back samples and pixels. The
// program is started through hydra_platform's one starter
// (app/launch_program.h); this file only reads its output pipes.
//
// Requirements come from the video-tools README, "Decoder" and "Line the video
// up with the song", never from the Python's code.

#ifndef HYDRA_FCVIDEO_DECODE_H
#define HYDRA_FCVIDEO_DECODE_H

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace fcvideo {

// A run that cannot go on: a missing program or file, a program that failed.
// main prints what() and ends the run; nothing catches it to skip a step.
struct RunError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Where ffmpeg is. ffprobe is not always installed beside it (a download of
// ffmpeg.exe alone has none), so ffmpeg answers the stream questions too.
struct Programs {
    std::string ffmpeg;
};

// `ffmpeg_path` is the --ffmpeg option; empty means the first ffmpeg.exe on
// PATH. A missing one throws RunError naming the path it looked for.
Programs find_programs(const std::string& ffmpeg_path);

// Throws RunError naming `path` when no file is there.
void require_file(const std::string& path, const std::string& what);

// What ffmpeg's stream listing says about a video's first video stream, its
// first audio stream and the container.
struct VideoInfo {
    std::string codec;          // ffmpeg's name for the video codec, such as "h264"
    int width = 0;
    int height = 0;
    double fps = 0;             // the video's own frame rate
    double duration_s = 0;      // the container's duration
    int audio_rate = 0;         // the first audio stream's sample rate
};
VideoInfo probe_video(const Programs& p, const std::string& video);

// Mono samples, as 16-bit integers so two decodes can be compared sample for
// sample.
using Samples = std::vector<int16_t>;

// `count` mono samples at `rate` of `file`'s first audio stream, starting
// `skip` samples after the point ffmpeg is seeked to (`seek_s`). The cut is
// counted in samples from where the decode started, never read off
// timestamps. `tempo` other than 1 plays the audio back at that rate first,
// with its pitch kept. Fewer samples come back when the file ends first.
Samples decode_audio(const Programs& p, const std::string& file, double seek_s, int64_t skip,
                     int64_t count, int rate, double tempo = 1.0);

// Every stem played together, mono at `rate`, from the start of the song:
// what the song sounds like with nothing muted.
Samples decode_mix(const Programs& p, const std::vector<std::string>& stems, int rate);

// A rectangle of the picture, in pixels.
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

// Which decoder ran a frame pass, and why. Written to the readings file's
// timings block. fallback_reason stays empty unless the card was tried and
// given up.
struct DecoderChoice {
    std::string decoder;           // "cpu" or "nvdec"
    std::string decoder_reason;
    std::string fallback_reason;
};

// What --decoder asked for.
enum class DecoderRequest { automatic, cpu, nvdec };
DecoderRequest parse_decoder_request(const std::string& text);  // throws RunError

// One frame: its index from the start of the video and its RGB bytes, `crop`
// sized, three bytes a pixel, rows top to bottom.
struct Frame {
    int64_t index = 0;
    const uint8_t* rgb = nullptr;
    Rect crop;
};

// Decodes every frame of `video`, cropped to `crop`, and hands each to
// `on_frame` in order. The decoder follows the README's "Decoder" section:
// h264 always on the processor; AV1, VP9 and HEVC on the card unless told
// otherwise; the card handed a crop rounded out to multiples of 16, its frames
// converted through yuv420p, and its first frame checked against the
// processor's before any frame is used. A card run that fails that check, has
// no decoder for the codec, or dies or hands back nothing before its first
// frame is run on the processor instead, and the reason is recorded. A run
// that dies after frames were handed on throws RunError, because those frames
// cannot be taken back.
DecoderChoice decode_frames(const Programs& p, const std::string& video, const VideoInfo& info,
                            const Rect& crop, DecoderRequest request,
                            const std::function<void(const Frame&)>& on_frame);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_DECODE_H
