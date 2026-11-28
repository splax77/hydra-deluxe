// hydra_fcvideo: reads a recorded Clone Hero run off its video and writes
// what it read, raw, to a readings file. It links no Hydra library but
// hydra_platform (CMakeLists.txt says why), so it opens no chart and answers
// no game question; Hydra's side reads the readings file.
//
// Each command is one row of FCVIDEO_COMMANDS below. A command's file defines
// fcvideo::run_<name>, taking the arguments after the command's name and
// returning the exit code; its row is the only line it adds here.

#include <chrono>
#include <cstdio>
#include <exception>
#include <optional>
#include <string>
#include <vector>

#include "album.h"
#include "align.h"
#include "core/unknown_option.h"
#include "core/winstr.h"
#include "decode.h"
#include "digits.h"  // read_json_file
#include "endscreen.h"
#include "json.hpp"
#include "report.h"

#define FCVIDEO_COMMANDS(X)                                                                          \
    X(read, "read <video> --stem <song audio> [--stem ...] --out <readings.json> [--speed <fraction>]" \
            " [--ffmpeg <ffmpeg.exe>] [--end-screen <frame.png>]"                                    \
            " [--score <hydra_replay score.json> --album <album chart folder>]")                     \
    X(report, "report <video-check.json> --out <report.md> --title <heading>")

namespace fcvideo {

#define FCVIDEO_DECLARE(name, usage) int run_##name(const std::vector<std::string>& args);
FCVIDEO_COMMANDS(FCVIDEO_DECLARE)
#undef FCVIDEO_DECLARE

// A command line the command cannot use. main prints the usage after it.
struct UsageError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

namespace {

struct Command {
    const char* name;
    const char* usage;
    int (*run)(const std::vector<std::string>& args);
};

const Command kCommands[] = {
#define FCVIDEO_ROW(name, usage) {#name, usage, &run_##name},
    FCVIDEO_COMMANDS(FCVIDEO_ROW)
#undef FCVIDEO_ROW
};

void print_usage() {
    std::fprintf(stderr, "usage: hydra_fcvideo <command> ...\n");
    for (const Command& c : kCommands) std::fprintf(stderr, "  hydra_fcvideo %s\n", c.usage);
}

double parse_fraction(const std::string& option, const std::string& text) {
    size_t used = 0;
    double v = 0;
    try {
        v = std::stod(text, &used);
    } catch (const std::exception&) {
        used = 0;
    }
    if (used != text.size() || !(v > 0)) throw UsageError(option + " takes a number above 0, not " + text);
    return v;
}

void write_json(const std::string& path, const nlohmann::ordered_json& doc) {
    std::FILE* f = hydra::fopen_utf8(path, L"wb");
    if (!f) throw RunError("could not write " + path);
    const std::string text = doc.dump(2) + "\n";
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (std::fclose(f) != 0 || !ok) throw RunError("could not write " + path);
}

nlohmann::ordered_json probes_json(const std::vector<Probe>& probes) {
    nlohmann::ordered_json out = nlohmann::ordered_json::array();
    for (const Probe& p : probes) {
        nlohmann::ordered_json j;
        j["video_ms"] = p.video_ms;
        if (!p.unread.empty()) {
            j["unread"] = p.unread;
        } else {
            j["song_ms"] = p.song_ms;
            j["offset_ms"] = p.offset_ms;
            j["score"] = p.score;
            j["agrees"] = p.agrees;
        }
        out.push_back(std::move(j));
    }
    return out;
}

// winocr.ps1, which the build copies beside the exe (CMakeLists.txt).
std::string winocr_script() { return hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), "winocr.ps1"); }

// The end-screen block: the frame read as it is, or every field unread when
// no frame was given.
nlohmann::ordered_json end_screen_block(const std::string& frame) {
    if (frame.empty()) {
        EndScreen e;
        e.unread_reason = "no end-screen frame was given (--end-screen)";
        return end_screen_json(e);
    }
    return end_screen_json(read_end_screen(winocr_script(), frame));
}

// The album split from `hydra_replay score`'s sections and the song.ini files
// beside the album chart. The chart's end is not in the score file, so the
// last song's end is left unknown.
nlohmann::ordered_json album_block(const std::string& score_path, const std::string& album_folder) {
    std::vector<AlbumSong> songs = split_songs(sections_from_score(read_json_file(score_path)), std::nullopt);
    name_songs(songs, read_siblings(album_folder));
    return album_json(songs);
}

}  // namespace

int run_read(const std::vector<std::string>& args) {
    std::string video, out, ffmpeg, end_screen, score, album;
    std::vector<std::string> stems;
    double speed = 1.0;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto value = [&]() -> const std::string& {
            if (i + 1 >= args.size()) throw UsageError(a + " needs a value");
            return args[++i];
        };
        if (a == "--stem") stems.push_back(value());
        else if (a == "--out") out = value();
        else if (a == "--speed") speed = parse_fraction(a, value());
        else if (a == "--ffmpeg") ffmpeg = value();
        else if (a == "--end-screen") end_screen = value();
        else if (a == "--score") score = value();
        else if (a == "--album") album = value();
        else if (!a.empty() && a[0] == '-') throw UsageError(hydra::unknown_option_line(a));
        else if (video.empty()) video = a;
        else throw UsageError("read takes one video, and was given a second: " + a);
    }
    if (video.empty()) throw UsageError("read needs a video");
    if (stems.empty()) throw UsageError("read needs the song's audio (--stem)");
    if (out.empty()) throw UsageError("read needs --out <readings.json>");
    if (album.empty() != score.empty()) throw UsageError("--album and --score go together: the split needs both");
    // Checked before the alignment, so a mistyped path ends the run at once.
    if (!end_screen.empty()) require_file(end_screen, "end-screen frame");
    if (!score.empty()) require_file(score, "score file");

    const Programs programs = find_programs(ffmpeg);
    const VideoInfo info = probe_video(programs, video);
    const auto started = std::chrono::steady_clock::now();
    const Alignment al = align(programs, video, info, stems, speed);
    const double align_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

    nlohmann::ordered_json doc;
    doc["video"] = video;
    doc["stems"] = stems;
    doc["video_info"] = {{"codec", info.codec},       {"width", info.width},
                         {"height", info.height},     {"fps", info.fps},
                         {"duration_ms", info.duration_s * 1000.0}, {"audio_rate", info.audio_rate}};
    nlohmann::ordered_json a;
    a["method"] = al.method;
    a["declared_speed"] = al.declared_speed;
    a["offset_ms"] = al.offset_ms;
    a["speed_traced"] = al.speed_traced;
    a["drift_ms"] = al.drift_ms;
    a["agreeing"] = al.agreeing;
    a["probes"] = probes_json(al.probes);
    if (!al.waveform_probes.empty()) a["waveform_probes"] = probes_json(al.waveform_probes);
    doc["alignment"] = std::move(a);
    doc["end_screen"] = end_screen_block(end_screen);
    if (!album.empty()) doc["album"] = album_block(score, album);
    doc["timings"] = {{"align_s", align_s}};
    write_json(out, doc);

    std::printf("aligned by %s: song starts %.1f ms into the video, playback speed %.4fx, drift %.1f ms over the "
                "song (%d probes agree)\n",
                al.method.c_str(), al.offset_ms, al.speed_traced, al.drift_ms, al.agreeing);
    return 0;
}

int run_report(const std::vector<std::string>& args) {
    std::string check, out, title;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto value = [&]() -> const std::string& {
            if (i + 1 >= args.size()) throw UsageError(a + " needs a value");
            return args[++i];
        };
        if (a == "--out") out = value();
        else if (a == "--title") title = value();
        else if (!a.empty() && a[0] == '-') throw UsageError(hydra::unknown_option_line(a));
        else if (check.empty()) check = a;
        else throw UsageError("report takes one video-check file, and was given a second: " + a);
    }
    if (check.empty()) throw UsageError("report needs video-check's JSON");
    if (out.empty()) throw UsageError("report needs --out <report.md>");
    if (title.empty()) throw UsageError("report needs --title <heading>");
    write_report(check, out, title);
    std::printf("wrote %s\n", out.c_str());
    return 0;
}

}  // namespace fcvideo

int wmain(int argc, wchar_t** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.push_back(hydra::wide_to_utf8(argv[i]));
    if (args.empty()) {
        fcvideo::print_usage();
        return 2;
    }
    for (const fcvideo::Command& c : fcvideo::kCommands) {
        if (args[0] != c.name) continue;
        try {
            return c.run(std::vector<std::string>(args.begin() + 1, args.end()));
        } catch (const fcvideo::UsageError& e) {
            std::fprintf(stderr, "%s\nusage: hydra_fcvideo %s\n", e.what(), c.usage);
            return 2;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "hydra_fcvideo %s: %s\n", c.name, e.what());
            return 1;
        }
    }
    std::fprintf(stderr, "unknown command: %s\n", args[0].c_str());
    fcvideo::print_usage();
    return 2;
}
