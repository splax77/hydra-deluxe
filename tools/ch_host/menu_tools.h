// What other tool files read from the menu driver (menu_tools.cpp): which
// song folder the game has loaded, and whether two paths name one folder.
// ch_run_chart's song check calls both, as the Python's ch_run_chart called
// menu_tools.loaded_folder and same_folder.

#pragma once

#include <optional>
#include <string>

#include "json.hpp"

namespace ch_host::menu {

// Whether two folder paths name the same folder. Both are resolved first, so
// a junction, a symbolic link or an 8.3 short name cannot make one folder
// look like two. False when either is missing or empty.
bool same_folder(const std::optional<std::string>& a, const std::optional<std::string>& b);

// GlobalVariables' current song folder in one state read (read_tools.h's
// state_read), as agent/menu.ts sent it; nullopt when the read holds none.
std::optional<std::string> loaded_folder(const nlohmann::json& state);

}  // namespace ch_host::menu
