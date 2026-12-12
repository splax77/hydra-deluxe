// Starting another program: Hydra's own sibling exes (the Path Builder) and
// the browser that opens a long report page (report_files.cpp). Starting any
// program, and quoting its command line, is app/launch_program.h's. The Path
// Builder's own command line (which song it opens, in which game) is written
// and read here, so the launch and the builder share one reading of it.

#ifndef HYDRA_APP_LAUNCH_H
#define HYDRA_APP_LAUNCH_H

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "app/config.h"  // GameMode
#include "app/launch_program.h"

namespace hydra::app {

// The Path Builder's file name. The installer puts it beside Hydra.exe, and
// its Start Menu shortcut points at it (installer/hydra.iss).
inline constexpr const char* kPathBuilderExe = "HydraPathBuilder.exe";

// The full path (UTF-8) of the program called `name` in Hydra's own folder
// (exe_dir), or nullopt when no such file is there. The answer for Hydra's
// folder is read once per name and kept, because the folder's contents don't
// change while Hydra runs.
std::optional<std::string> sibling_exe_path(const std::string& name);

// Test seam: a folder sibling_exe_path looks in instead of Hydra's own, read
// afresh on every call; empty puts Hydra's folder back. Tests set it through
// ScopedHook.
void set_sibling_dir_for_test(std::optional<std::string> dir);

// What a sibling launch hands the test seam below: the sibling's file name
// and the arguments it would start with, each in UTF-8.
using SiblingLaunchSeam =
    std::function<void(const std::string& name, const std::vector<std::string>& args)>;

// Test seam: when set, a sibling launch (launch_sibling, launch_path_builder)
// hands the sibling's name and its arguments to `seam` in place of starting a
// program. The sibling must still be found (sibling_exe_path) first. Empty
// starts programs again. Tests set it through ScopedHook.
void set_sibling_launch_for_test(SiblingLaunchSeam seam);

// Starts the sibling program `name` with `paths` (UTF-8 file paths, each
// handed over in win32_path's form) as its arguments. Throws like
// launch_program, and also when sibling_exe_path finds no such file.
void launch_sibling(const std::string& name, const std::vector<std::string>& paths);

// The song a Path Builder launch opens. A Clone Hero song is a chart file. A
// Stage Tour song has no file of its own: it is named by its text id (the
// library entry's id, ChartLibraryEntry::md5) and read from the install.
struct PathBuilderSong {
    GameMode game = GameMode::CloneHero;
    // Clone Hero: the chart file's path (UTF-8). Stage Tour: the song's text id.
    std::string chart;
};
bool operator==(const PathBuilderSong& a, const PathBuilderSong& b);

// The Path Builder's command-line arguments for `song`, after the program's
// name. A Clone Hero song is its chart file alone, as every launch was before
// Stage Tour. A Stage Tour song is the game flag and the song flag, each with
// its word (app/game_flag.h).
std::vector<std::string> path_builder_args(const PathBuilderSong& song);

// What a Path Builder command line names: the song, or why it names none the
// builder can open. Both empty when the line names nothing at all.
struct PathBuilderArgs {
    std::optional<PathBuilderSong> song;
    std::string error;
};

// Reads `args`, the Path Builder's command-line arguments after the program's
// name, back into the song path_builder_args wrote them from.
PathBuilderArgs read_path_builder_args(const std::vector<std::string>& args);

// Starts the Path Builder on `song`, with path_builder_args' arguments. Throws
// like launch_sibling.
void launch_path_builder(const PathBuilderSong& song);

}  // namespace hydra::app

#endif  // HYDRA_APP_LAUNCH_H
