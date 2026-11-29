// ch_install_chart: copy one chart folder's song.ini and notes file into the
// game's probe song folder, with a silent song.ogg as long as Hydra's song end
// and a title marked as a probe, so nobody mistakes a song with no audio for a
// real one in the game's or Hydra's list.
//
// Port of tools/ch_mcp/install_chart.py (removed; git show b205e16ed:tools/ch_mcp/install_chart.py) and game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) ch_install_chart
// (task NP-CH1-R3d). The notes file and the song end come from
// `hydra_replay limits --song` (game_files::song_limits); the host reads no
// chart. The ffmpeg call runs under INSTALL_CAP_S (run_limits.json).

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>

#include "core/winstr.h"
#include "game_files.h"
#include "json.hpp"
#include "tools.h"

namespace fs = std::filesystem;

namespace ch_host::install {

namespace {

// tools/ch_probe/probe_songs.py (removed; git show b205e16ed:tools/ch_probe/probe_songs.py)'s DEFAULT_OUT, NAME_PREFIX and SONG_OGG.
constexpr const char* kProbeSongs = "C:\\Clone Hero\\songs\\Hydra Probe";
constexpr const char* kNamePrefix = "Hydra Probe - ";
constexpr const char* kSongOgg = "song.ogg";

struct Refused {
    std::string why;
};

// Why `name` cannot be the copy's folder name, or nullopt for a plain folder
// name, one a path join cannot carry out of the songs folder.
std::optional<std::string> plain_name_refusal(const std::string& name) {
    const fs::path p = fs::u8path(name);
    if (name.empty() || name == "." || name == ".." || p.filename().u8string() != name || p.has_root_name())
        return "'" + name + "' is not a plain folder name, so the copy could land outside the songs folder";
    return std::nullopt;
}

// The title a copy in `folder_name` lists: its own title, or the folder name
// when it has none, marked as a probe once.
std::string probe_title(const std::string& title, const std::string& folder_name) {
    const std::string t = title.empty() ? folder_name : title;
    return t.rfind(kNamePrefix, 0) == 0 ? t : kNamePrefix + t;
}

std::string ffmpeg_on_path() {
    wchar_t buf[MAX_PATH + 1] = {};
    const DWORD n = SearchPathW(nullptr, L"ffmpeg.exe", nullptr, MAX_PATH + 1, buf, nullptr);
    if (n == 0 || n > MAX_PATH) throw std::runtime_error("ffmpeg not on PATH; needed to write song.ogg");
    return hydra::wide_to_utf8(std::wstring(buf, n));
}

// The silent song.ogg at `path`, `length_ms` long: probe_songs.py's (removed; git show b205e16ed:tools/ch_probe/probe_songs.py)
// write_silent_ogg call.
void write_silent_ogg(const std::string& path, double length_ms) {
    char seconds[32];
    std::snprintf(seconds, sizeof seconds, "%.3f", length_ms / 1000.0);
    game_files::run_program(ffmpeg_on_path(),
                            {"-y", "-loglevel", "error", "-f", "lavfi", "-i", "anullsrc=r=44100:cl=stereo", "-t",
                             seconds, "-c:a", "libvorbis", "-q:a", "0", path},
                            "INSTALL_CAP_S");
}

// Copy and mark; returns the copy's notes file. Throws Refused, with the
// reason, before anything is written.
std::string install(const std::string& chart_folder, const std::optional<std::string>& name) {
    const std::string src = fs::absolute(hydra::os_path(chart_folder)).u8string();
    if (!fs::is_directory(hydra::os_path(src))) throw Refused{src + " is not a folder"};
    const std::string folder_name = name ? *name : fs::u8path(src).filename().u8string();
    if (auto refusal = plain_name_refusal(folder_name)) throw Refused{*refusal};
    const std::string ini = hydra::join_folder(src, game_files::kSongIni);
    if (!fs::is_regular_file(hydra::os_path(ini))) throw Refused{src + " has no " + game_files::kSongIni};
    const std::string dest = hydra::join_folder(kProbeSongs, folder_name);
    if (fs::exists(hydra::os_path(dest))) throw Refused{dest + " already exists; not overwritten"};
    game_files::SongLimits limits;
    try {
        limits = game_files::song_limits(src);
    } catch (const std::exception& e) {
        throw Refused{std::string("the song's facts could not be read (") + e.what() + ")"};
    }
    if (!limits.song_length_ms)
        throw Refused{"Hydra finds no song end for " + src + "; the silent audio would have no length"};
    const std::string notes_name = fs::u8path(limits.notes_file).filename().u8string();
    try {
        fs::create_directories(hydra::os_path(dest));
        for (const std::string& file : {ini, limits.notes_file}) {
            const std::string copy = hydra::join_folder(dest, fs::u8path(file).filename().u8string());
            fs::copy_file(hydra::os_path(file), hydra::os_path(copy));
            fs::last_write_time(hydra::os_path(copy), fs::last_write_time(hydra::os_path(file)));
            // The copy keeps the source's mode, and a read-only file can't be edited.
            fs::permissions(hydra::os_path(copy), fs::perms::owner_write, fs::perm_options::add);
        }
        game_files::set_song_title(dest, [&](const std::string& title) { return probe_title(title, folder_name); });
        write_silent_ogg(hydra::join_folder(dest, kSongOgg), static_cast<double>(*limits.song_length_ms));
    } catch (...) {
        // `dest` did not exist a moment ago, so it is ours: a half-made folder
        // would show in the game's list and could not be played, and the next
        // try would refuse it as already existing.
        std::error_code ec;
        fs::remove_all(hydra::os_path(dest), ec);
        throw;
    }
    return hydra::join_folder(dest, notes_name);
}

const ch_host::ToolFile kInstallFile("install", [](ch_host::Registry& r) {
    r.add_tool({"ch_install_chart",
                "Copy one chart folder's song.ini and notes file into the probe song folder with a silent song.ogg "
                "and a marked title. The ffmpeg step waits at most INSTALL_CAP_S.",
                {{"type", "object"},
                 {"properties", {{"chart_folder", {{"type", "string"}}}, {"name", {{"type", "string"}}}}},
                 {"required", {"chart_folder"}}},
                nullptr,
                [](const nlohmann::json& args) {
                    if (!args.contains("chart_folder") || !args["chart_folder"].is_string())
                        return mcp::ToolResult::ok("refused: chart_folder must be a folder path");
                    std::optional<std::string> name;
                    if (args.contains("name") && args["name"].is_string()) name = args["name"].get<std::string>();
                    try {
                        return mcp::ToolResult::ok("installed; its chart file is " +
                                                   install(args["chart_folder"].get<std::string>(), name));
                    } catch (const Refused& e) {
                        return mcp::ToolResult::ok("refused: " + e.why);
                    } catch (const std::exception& e) {
                        return mcp::ToolResult::ok(std::string("install failed: ") + e.what());
                    }
                }});
});

}  // namespace

}  // namespace ch_host::install
