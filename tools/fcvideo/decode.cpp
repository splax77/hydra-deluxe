#include "decode.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <regex>
#include <sstream>
#include <thread>
#include <utility>

#include "app/launch_program.h"
#include "core/winstr.h"

namespace fcvideo {

namespace {

// ffmpeg's arguments as Windows takes them; both ways of running ffmpeg below
// call this.
std::vector<std::wstring> wide_args(const std::vector<std::string>& args) {
    std::vector<std::wstring> wargs;
    for (const std::string& a : args) wargs.push_back(hydra::utf8_to_wide(a));
    return wargs;
}

// ffmpeg running with its output read a piece at a time, for a pass the
// reader may stop part-way (run_ffmpeg below runs a pass to its end). Standard
// input is the null device. The error text is read on its own thread so a
// chatty ffmpeg never blocks on a full pipe while the output is read.
class Ffmpeg {
public:
    Ffmpeg(const Programs& p, const std::vector<std::string>& args) {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE out_write = nullptr, err_write = nullptr;
        if (!CreatePipe(&out_read_, &out_write, &sa, 1 << 20) || !CreatePipe(&err_read_, &err_write, &sa, 0))
            throw RunError("could not make the pipes to start " + p.ffmpeg);
        SetHandleInformation(out_read_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(err_read_, HANDLE_FLAG_INHERIT, 0);
        HANDLE in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                                OPEN_EXISTING, 0, nullptr);
        if (in == INVALID_HANDLE_VALUE) {
            CloseHandle(out_write);
            CloseHandle(err_write);
            throw RunError("could not open the null device to start " + p.ffmpeg);
        }
        const std::vector<std::wstring> wargs = wide_args(args);
        hydra::app::ChildStdio stdio{in, out_write, err_write};
        try {
            process_ = hydra::app::start_child_process(hydra::win32_path(p.ffmpeg), wargs, &stdio);
        } catch (const std::exception& e) {
            CloseHandle(in);
            CloseHandle(out_write);
            CloseHandle(err_write);
            throw RunError("could not start " + p.ffmpeg + ": " + e.what());
        }
        // Only the child holds the write ends now, so a read sees the end of
        // the output when ffmpeg exits.
        CloseHandle(in);
        CloseHandle(out_write);
        CloseHandle(err_write);
        err_thread_ = std::thread([this] {
            char chunk[4096];
            DWORD got = 0;
            while (ReadFile(err_read_, chunk, sizeof(chunk), &got, nullptr) && got > 0) err_.append(chunk, got);
        });
    }
    Ffmpeg(const Ffmpeg&) = delete;
    Ffmpeg& operator=(const Ffmpeg&) = delete;
    ~Ffmpeg() {
        if (process_) {
            if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) TerminateProcess(process_, 1);
            WaitForSingleObject(process_, INFINITE);
        }
        if (out_read_) CloseHandle(out_read_);
        if (err_thread_.joinable()) err_thread_.join();
        if (err_read_) CloseHandle(err_read_);
        if (process_) CloseHandle(process_);
    }

    // Reads into `buf` until it holds `n` bytes or the output ends, and
    // returns how many bytes it holds.
    size_t read_up_to(uint8_t* buf, size_t n) {
        size_t have = 0;
        while (have < n) {
            DWORD got = 0;
            const DWORD want = static_cast<DWORD>(std::min<size_t>(n - have, 1u << 20));
            if (!ReadFile(out_read_, buf + have, want, &got, nullptr) || got == 0) break;
            have += got;
        }
        return have;
    }

    // Fills `buf` with exactly `n` bytes; false when the output ends first.
    bool read_exact(uint8_t* buf, size_t n) { return read_up_to(buf, n) == n; }

    // Waits for ffmpeg to exit and returns its exit code. The error text is
    // whole once this returns.
    DWORD finish() {
        WaitForSingleObject(process_, INFINITE);
        if (err_thread_.joinable()) err_thread_.join();
        DWORD code = 1;
        GetExitCodeProcess(process_, &code);
        return code;
    }

    // Stops ffmpeg before its output ends, when the reader has what it needs.
    void stop() {
        if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) TerminateProcess(process_, 0);
        finish();
    }

    const std::string& error_text() const { return err_; }

private:
    HANDLE out_read_ = nullptr;
    HANDLE err_read_ = nullptr;
    HANDLE process_ = nullptr;
    std::thread err_thread_;
    std::string err_;
};

// ffmpeg run to its end through hydra_platform's run_program, for a pass whose
// whole output is wanted at once. The streaming passes use Ffmpeg above.
hydra::app::ProgramOutput run_ffmpeg(const Programs& p, const std::vector<std::string>& args) {
    try {
        return hydra::app::run_program(hydra::win32_path(p.ffmpeg), wide_args(args));
    } catch (const std::exception& e) {
        throw RunError("could not start " + p.ffmpeg + ": " + e.what());
    }
}

std::string seconds_text(double s) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.6f", s);
    return buf;
}

// The last line ffmpeg wrote to its error output, for a failure message.
std::string last_line(const std::string& text) {
    std::string t = text;
    while (!t.empty() && (t.back() == '\n' || t.back() == '\r')) t.pop_back();
    const size_t at = t.find_last_of('\n');
    return at == std::string::npos ? t : t.substr(at + 1);
}

// atempo takes one rate between 0.5 and 100 per filter, so a rate below that
// is reached by chaining filters of 0.5.
std::string atempo_chain(double tempo) {
    std::string chain;
    while (tempo < 0.5) {
        chain += "atempo=0.5,";
        tempo /= 0.5;
    }
    return chain + "atempo=" + seconds_text(tempo);
}

Samples to_samples(const std::string& bytes) {
    Samples s(bytes.size() / 2);
    std::memcpy(s.data(), bytes.data(), s.size() * 2);
    return s;
}

std::string crop_filter(const Rect& r) {
    return "crop=" + std::to_string(r.w) + ":" + std::to_string(r.h) + ":" + std::to_string(r.x) + ":" +
           std::to_string(r.y);
}

// The card's decoder name for a codec, or empty when the card has none.
std::string card_decoder(const std::string& codec) {
    if (codec == "av1") return "av1_cuvid";
    if (codec == "vp9") return "vp9_cuvid";
    if (codec == "hevc") return "hevc_cuvid";
    return "";
}

// The card's own crop and the rectangle left inside what it hands back. Each
// of its four amounts is rounded down to a multiple of 16, because the card
// does not keep every offset (README, "Decoder"); rounding down only grows
// what is kept.
struct CardCrop {
    int top = 0, bottom = 0, left = 0, right = 0;
    Rect inner;
};

CardCrop card_crop(const VideoInfo& info, const Rect& r) {
    auto down16 = [](int v) { return std::max(0, v / 16 * 16); };
    CardCrop c;
    c.top = down16(r.y);
    c.left = down16(r.x);
    c.bottom = down16(info.height - (r.y + r.h));
    c.right = down16(info.width - (r.x + r.w));
    c.inner = Rect{r.x - c.left, r.y - c.top, r.w, r.h};
    return c;
}

std::vector<std::string> cpu_frame_args(const std::string& video, const Rect& crop, int frames) {
    std::vector<std::string> a = {"-v", "error", "-i", video, "-map", "0:v:0", "-vf", crop_filter(crop),
                                  "-fps_mode", "passthrough"};
    if (frames > 0) a.insert(a.end(), {"-frames:v", std::to_string(frames)});
    a.insert(a.end(), {"-f", "rawvideo", "-pix_fmt", "rgb24", "-"});
    return a;
}

std::vector<std::string> card_frame_args(const std::string& video, const VideoInfo& info, const Rect& crop,
                                         const std::string& decoder, int frames) {
    const CardCrop c = card_crop(info, crop);
    std::vector<std::string> a = {
        "-v", "error", "-c:v", decoder, "-crop",
        std::to_string(c.top) + "x" + std::to_string(c.bottom) + "x" + std::to_string(c.left) + "x" +
            std::to_string(c.right),
        "-i", video, "-map", "0:v:0",
        // The card hands back nv12, whose conversion to RGB is not the
        // processor's yuv420p arithmetic (README, "Decoder").
        "-vf", "format=yuv420p," + crop_filter(c.inner), "-fps_mode", "passthrough"};
    if (frames > 0) a.insert(a.end(), {"-frames:v", std::to_string(frames)});
    a.insert(a.end(), {"-f", "rawvideo", "-pix_fmt", "rgb24", "-"});
    return a;
}

// The first frame as one decoder gives it, or empty when it gives none.
std::string first_frame(const Programs& p, const std::vector<std::string>& args, size_t frame_bytes,
                        std::string* error) {
    hydra::app::ProgramOutput f = run_ffmpeg(p, args);
    if (f.exit_code != 0 || f.out.size() != frame_bytes) {
        *error = "exit code " + std::to_string(f.exit_code) + ", " + std::to_string(f.out.size()) + " of " +
                 std::to_string(frame_bytes) + " bytes" + (f.err.empty() ? std::string() : ": " + last_line(f.err));
        return "";
    }
    return std::move(f.out);
}

// Runs one frame pass. Returns false when ffmpeg ended before its first
// frame, with the reason in `error`; throws once frames were handed on.
bool run_frames(const Programs& p, const std::vector<std::string>& args, const Rect& crop,
                const std::function<void(const Frame&)>& on_frame, std::string* error) {
    const size_t frame_bytes = static_cast<size_t>(crop.w) * crop.h * 3;
    std::vector<uint8_t> buf(frame_bytes);
    Ffmpeg f(p, args);
    int64_t index = 0;
    while (f.read_exact(buf.data(), frame_bytes)) {
        on_frame(Frame{index, buf.data(), crop});
        ++index;
    }
    const DWORD code = f.finish();
    if (code == 0 && index > 0) return true;
    const std::string why = "ffmpeg exit code " + std::to_string(code) + " after " + std::to_string(index) +
                            " frames" + (f.error_text().empty() ? std::string() : ": " + last_line(f.error_text()));
    if (index > 0) throw RunError("the frame pass stopped part-way: " + why);
    *error = why;
    return false;
}

}  // namespace

Programs find_programs(const std::string& ffmpeg_path) {
    Programs p;
    if (!ffmpeg_path.empty()) {
        require_file(ffmpeg_path, "ffmpeg");
        p.ffmpeg = ffmpeg_path;
        return p;
    }
    wchar_t found[MAX_PATH * 4];
    const DWORD n = SearchPathW(nullptr, L"ffmpeg.exe", nullptr, static_cast<DWORD>(std::size(found)), found, nullptr);
    if (n == 0 || n >= std::size(found))
        throw RunError("ffmpeg.exe was not found on PATH; pass --ffmpeg <path to ffmpeg.exe>");
    p.ffmpeg = hydra::wide_to_utf8(found);
    return p;
}

void require_file(const std::string& path, const std::string& what) {
    if (!hydra::file_exists_utf8(path)) throw RunError(what + " not found: " + path);
}

VideoInfo probe_video(const Programs& p, const std::string& video) {
    require_file(video, "video");
    // With no output named, ffmpeg lists the streams on its error output and
    // exits; that listing is what is read here.
    const hydra::app::ProgramOutput f = run_ffmpeg(p, {"-hide_banner", "-i", video});
    const std::string& t = f.err;
    VideoInfo info;
    std::smatch m;
    if (std::regex_search(t, m, std::regex(R"(Duration: (\d+):(\d+):(\d+(?:\.\d+)?))")))
        info.duration_s = std::stod(m[1]) * 3600 + std::stod(m[2]) * 60 + std::stod(m[3]);
    std::istringstream lines(t);
    std::string line;
    bool have_video = false, have_audio = false;
    while (std::getline(lines, line)) {
        if (!have_video && line.find("Stream #") != std::string::npos) {
            const size_t v = line.find(": Video: ");
            if (v != std::string::npos) {
                have_video = true;
                const std::string rest = line.substr(v + 9);
                info.codec = rest.substr(0, rest.find_first_of(" ,"));
                if (std::regex_search(rest, m, std::regex(R"((?:^|[ ,])(\d{2,5})x(\d{2,5})(?:[ ,]|$))"))) {
                    info.width = std::stoi(m[1]);
                    info.height = std::stoi(m[2]);
                }
                if (std::regex_search(rest, m, std::regex(R"(([\d.]+) fps)"))) info.fps = std::stod(m[1]);
            }
        }
        if (!have_audio && line.find("Stream #") != std::string::npos) {
            const size_t a = line.find(": Audio: ");
            if (a != std::string::npos) {
                have_audio = true;
                if (std::regex_search(line, m, std::regex(R"((\d+) Hz)"))) info.audio_rate = std::stoi(m[1]);
            }
        }
    }
    if (!have_video || info.width <= 0 || info.height <= 0 || info.fps <= 0)
        throw RunError("ffmpeg lists no readable video stream in " + video + ": " + last_line(t));
    if (!have_audio) throw RunError("ffmpeg lists no audio stream in " + video);
    if (info.duration_s <= 0) throw RunError("ffmpeg gives no duration for " + video);
    return info;
}

Samples decode_audio(const Programs& p, const std::string& file, double seek_s, int64_t skip, int64_t count,
                     int rate, double tempo) {
    require_file(file, "audio source");
    std::vector<std::string> a = {"-v", "error"};
    if (seek_s > 0) a.insert(a.end(), {"-ss", seconds_text(seek_s)});
    a.insert(a.end(), {"-i", file, "-map", "0:a:0", "-ac", "1"});
    if (tempo != 1.0) a.insert(a.end(), {"-af", atempo_chain(tempo)});
    a.insert(a.end(), {"-ar", std::to_string(rate), "-f", "s16le", "-"});
    Ffmpeg f(p, a);
    const size_t want = static_cast<size_t>(skip + count) * 2;
    std::string bytes(want, '\0');
    // Read until the stretch is whole or the file ends. A whole stretch stops
    // ffmpeg there; an output that ended first must have ended cleanly.
    const size_t have = f.read_up_to(reinterpret_cast<uint8_t*>(bytes.data()), want);
    if (have < want) {
        const DWORD code = f.finish();
        if (code != 0) throw RunError("ffmpeg could not decode the audio of " + file + ": " + last_line(f.error_text()));
        bytes.resize(have);
    } else {
        f.stop();
    }
    Samples all = to_samples(bytes);
    if (static_cast<int64_t>(all.size()) <= skip) return {};
    return Samples(all.begin() + skip, all.begin() + std::min<int64_t>(skip + count, all.size()));
}

Samples decode_mix(const Programs& p, const std::vector<std::string>& stems, int rate) {
    if (stems.empty()) throw RunError("no song audio was given (--stem)");
    std::vector<std::string> a = {"-v", "error"};
    for (const std::string& s : stems) {
        require_file(s, "song stem");
        a.insert(a.end(), {"-i", s});
    }
    if (stems.size() > 1) {
        std::string graph;
        for (size_t i = 0; i < stems.size(); ++i) graph += "[" + std::to_string(i) + ":a:0]";
        graph += "amix=inputs=" + std::to_string(stems.size()) + ":duration=longest[m]";
        a.insert(a.end(), {"-filter_complex", graph, "-map", "[m]"});
    } else {
        a.insert(a.end(), {"-map", "0:a:0"});
    }
    a.insert(a.end(), {"-ac", "1", "-ar", std::to_string(rate), "-f", "s16le", "-"});
    const hydra::app::ProgramOutput f = run_ffmpeg(p, a);
    if (f.exit_code != 0) throw RunError("ffmpeg could not decode the song's stems: " + last_line(f.err));
    return to_samples(f.out);
}

DecoderRequest parse_decoder_request(const std::string& text) {
    if (text == "auto") return DecoderRequest::automatic;
    if (text == "cpu") return DecoderRequest::cpu;
    if (text == "nvdec") return DecoderRequest::nvdec;
    throw RunError("--decoder takes auto, cpu or nvdec, not " + text);
}

DecoderChoice decode_frames(const Programs& p, const std::string& video, const VideoInfo& info, const Rect& crop,
                            DecoderRequest request, const std::function<void(const Frame&)>& on_frame) {
    if (crop.w <= 0 || crop.h <= 0 || crop.x < 0 || crop.y < 0 || crop.x + crop.w > info.width ||
        crop.y + crop.h > info.height)
        throw RunError("the crop rectangle lies outside the " + std::to_string(info.width) + "x" +
                       std::to_string(info.height) + " picture of " + video);
    DecoderChoice choice;
    std::string error;
    const std::string card = card_decoder(info.codec);
    bool try_card = false;
    if (info.codec == "h264") {
        // NVIDIA's own h264 parser reads part of a reference file wrong
        // (README, "Why h264 never goes to the card"). This is the codec
        // rule, so it is not a fallback.
        choice.decoder_reason = "h264 never goes to the card: NVIDIA's h264 parser decodes some frames wrong";
    } else if (request == DecoderRequest::cpu) {
        choice.decoder_reason = "--decoder cpu";
    } else if (card.empty()) {
        choice.decoder_reason = "the card has no decoder for " + info.codec;
        if (request == DecoderRequest::nvdec) choice.fallback_reason = choice.decoder_reason;
    } else {
        try_card = true;
        choice.decoder_reason = request == DecoderRequest::nvdec ? "--decoder nvdec" : info.codec + " goes to the card";
    }
    if (try_card) {
        const size_t frame_bytes = static_cast<size_t>(crop.w) * crop.h * 3;
        std::string cpu_error, card_error;
        const std::string on_cpu = first_frame(p, cpu_frame_args(video, crop, 1), frame_bytes, &cpu_error);
        if (on_cpu.empty()) throw RunError("ffmpeg could not decode the first frame of " + video + ": " + cpu_error);
        const std::string on_card = first_frame(p, card_frame_args(video, info, crop, card, 1), frame_bytes, &card_error);
        if (on_card.empty()) {
            choice.fallback_reason = "the card's first frame did not come back (" + card_error + ")";
        } else if (on_card != on_cpu) {
            choice.fallback_reason = "the card's first frame differs from the processor's";
        } else {
            choice.decoder = "nvdec";
            if (run_frames(p, card_frame_args(video, info, crop, card, 0), crop, on_frame, &error)) return choice;
            choice.fallback_reason = "the card's frame pass handed back nothing (" + error + ")";
        }
    }
    choice.decoder = "cpu";
    if (!run_frames(p, cpu_frame_args(video, crop, 0), crop, on_frame, &error))
        throw RunError("ffmpeg could not decode the frames of " + video + ": " + error);
    return choice;
}

}  // namespace fcvideo
