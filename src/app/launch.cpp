#include "app/launch.h"

#include <map>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "app/config.h"     // exe_dir
#include "app/game_flag.h"  // kGameFlag, kSongFlag and the games' words
#include "core/winstr.h"

namespace hydra::app {

namespace {

std::optional<std::string> g_sibling_dir_for_test;
SiblingLaunchSeam g_sibling_launch_for_test;

// The program called `name` in `dir`, or nullopt when no such file is there.
std::optional<std::string> exe_in(const std::string& dir, const std::string& name) {
    const std::string path = join_folder(dir, name);
    if (!file_exists_utf8(path) || is_directory_utf8(path)) return std::nullopt;
    return path;
}

}  // namespace

std::optional<std::string> sibling_exe_path(const std::string& name) {
    if (g_sibling_dir_for_test) return exe_in(*g_sibling_dir_for_test, name);
    // The song panel asks every frame; the file system is asked once per name.
    static std::mutex mutex;
    static std::map<std::string, std::optional<std::string>> found;
    const std::lock_guard<std::mutex> lock(mutex);
    const auto it = found.find(name);
    if (it != found.end()) return it->second;
    return found.emplace(name, exe_in(exe_dir(), name)).first->second;
}

void set_sibling_dir_for_test(std::optional<std::string> dir) {
    g_sibling_dir_for_test = std::move(dir);
}

void set_sibling_launch_for_test(SiblingLaunchSeam seam) {
    g_sibling_launch_for_test = std::move(seam);
}

namespace {

// Starts the sibling program `name` with `wide_args` as they are, or hands
// them to the test seam when one is set.
void launch_sibling_wide(const std::string& name, const std::vector<std::wstring>& wide_args) {
    const std::optional<std::string> exe = sibling_exe_path(name);
    if (!exe) throw std::runtime_error(name + " is not in Hydra's folder.");
    if (g_sibling_launch_for_test) {
        std::vector<std::string> args;
        args.reserve(wide_args.size());
        for (const std::wstring& arg : wide_args) args.push_back(wide_to_utf8(arg));
        g_sibling_launch_for_test(name, args);
        return;
    }
    launch_program(win32_path(*exe), wide_args);
}

}  // namespace

void launch_sibling(const std::string& name, const std::vector<std::string>& paths) {
    std::vector<std::wstring> wide;
    wide.reserve(paths.size());
    for (const std::string& path : paths) wide.push_back(win32_path(path));
    launch_sibling_wide(name, wide);
}

bool operator==(const PathBuilderSong& a, const PathBuilderSong& b) {
    return a.game == b.game && a.chart == b.chart;
}

std::vector<std::string> path_builder_args(const PathBuilderSong& song) {
    if (song.game != GameMode::StageTour) return {song.chart};
    return {std::string(kGameFlag), std::string(kStageTourGameWord), std::string(kSongFlag), song.chart};
}

PathBuilderArgs read_path_builder_args(const std::vector<std::string>& args) {
    PathBuilderArgs out;
    if (args.empty()) return out;
    // A line without the game flag is a Clone Hero chart file, as before Stage
    // Tour.
    if (args[0] != kGameFlag) {
        out.song = PathBuilderSong{GameMode::CloneHero, args[0]};
        return out;
    }
    if (args.size() < 2) {
        out.error = unknown_game_error("");
        return out;
    }
    const std::optional<GameMode> game = game_from_word(args[1]);
    if (!game) {
        out.error = unknown_game_error(args[1]);
        return out;
    }
    if (*game == GameMode::CloneHero) {
        if (args.size() >= 3) out.song = PathBuilderSong{GameMode::CloneHero, args[2]};
        return out;
    }
    if (args.size() < 4 || args[2] != kSongFlag || args[3].empty()) {
        out.error = std::string(kGameFlag) + " " + std::string(kStageTourGameWord) + " needs " +
                    std::string(kSongFlag) + " and the song's id after it.";
        return out;
    }
    out.song = PathBuilderSong{GameMode::StageTour, args[3]};
    return out;
}

void launch_path_builder(const PathBuilderSong& song) {
    // A chart file goes over in win32_path's form, as launch_sibling hands any
    // path; the game's words and a song's id are not paths and go as written.
    if (song.game != GameMode::StageTour) {
        launch_sibling(kPathBuilderExe, path_builder_args(song));
        return;
    }
    std::vector<std::wstring> wide;
    for (const std::string& arg : path_builder_args(song)) wide.push_back(utf8_to_wide(arg));
    launch_sibling_wide(kPathBuilderExe, wide);
}

}  // namespace hydra::app
