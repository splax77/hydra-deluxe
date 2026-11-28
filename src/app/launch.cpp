#include "app/launch.h"

#include <map>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "app/config.h"  // exe_dir
#include "core/winstr.h"

namespace hydra::app {

namespace {

std::optional<std::string> g_sibling_dir_for_test;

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

void launch_sibling(const std::string& name, const std::vector<std::string>& paths) {
    const std::optional<std::string> exe = sibling_exe_path(name);
    if (!exe) throw std::runtime_error(name + " is not in Hydra's folder.");
    std::vector<std::wstring> wide;
    wide.reserve(paths.size());
    for (const std::string& path : paths) wide.push_back(win32_path(path));
    launch_program(win32_path(*exe), wide);
}

}  // namespace hydra::app
