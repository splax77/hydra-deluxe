// The menu driver's checks of one game read, and the step file's loader,
// ported from tools/ch_mcp/menu_tools.py.
//
// This file holds the parts of ch_open_song that read a state read and the
// step file and decide nothing else: the expect words, the instrument and
// difficulty check, the Online refusal (Safety rule S10 on
// docs/agents/clone-hero-mcp.md) and load_steps. The walk itself (pressing a
// step's items, reading the game after each press) needs the kit's presses
// and the state agent's read, which live in kit_tools.cpp and read_tools.cpp;
// it is not registered yet. The state read's shape is agent/menu.ts's and
// agent/state.ts's; menu_fields.json names each field the agent reads.

#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "json.hpp"

namespace ch_host::menu {

using nlohmann::json;

namespace {

// The block of a state read agent/menu.ts sends (frida_tools.py's MENU_BLOCK).
constexpr const char* kMenuBlock = "menu";

// The menu classes the expect words look at, by the name agent/menu.ts sends.
constexpr const char* kProfileScreen = "PlayerProfileMenu";
constexpr const char* kMainMenu = "MainMenu";
constexpr const char* kSongSelect = "SongSelect";
constexpr const char* kPlayerScreen = "PlayerSelectionMenu";

// The two player-screen fields the instrument and difficulty check reads, by
// their menu_fields.json keys.
constexpr const char* kInstrumentKey = "instrument";
constexpr const char* kDifficultyKey = "difficulty";

// The prefix a step's item carries to name a kit element (kit_tools.py's
// KIT_PREFIX).
constexpr const char* kKitPrefix = "kit:";

// A value as Python's json.dumps writes it by default, so a reply names a
// read the way the Python tool did: ", " between items, ": " after a key,
// and non-ASCII escaped.
std::string py_json(const json& value) {
    if (value.is_array()) {
        std::string out = "[";
        bool first = true;
        for (const json& item : value) {
            if (!first) out += ", ";
            first = false;
            out += py_json(item);
        }
        return out + "]";
    }
    if (value.is_object()) {
        std::string out = "{";
        bool first = true;
        for (auto it = value.begin(); it != value.end(); ++it) {
            if (!first) out += ", ";
            first = false;
            out += json(it.key()).dump(-1, ' ', true) + ": " + py_json(it.value());
        }
        return out + "}";
    }
    return value.dump(-1, ' ', true);
}

// A text as Python's repr writes a str: single quotes, or double quotes when
// the text holds a single quote and no double one.
std::string py_repr(const std::string& text) {
    const bool has_single = text.find('\'') != std::string::npos;
    const bool has_double = text.find('"') != std::string::npos;
    const char quote = (has_single && !has_double) ? '"' : '\'';
    std::string out(1, quote);
    for (char c : text) {
        if (c == '\\' || c == quote) out += '\\';
        out += c;
    }
    return out + quote;
}

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

std::string strip(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return "";
    const auto end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

const json& menu_of(const json& state) {
    static const json empty = json::object();
    if (!state.is_object()) return empty;
    auto it = state.find(kMenuBlock);
    return (it != state.end() && it->is_object()) ? *it : empty;
}

const json& class_entry(const json& state, const std::string& name) {
    static const json empty = json::object();
    const json& menu = menu_of(state);
    auto classes = menu.find("classes");
    if (classes == menu.end() || !classes->is_object()) return empty;
    auto entry = classes->find(name);
    return (entry != classes->end() && entry->is_object()) ? *entry : empty;
}

// A value Python's bool() reads as true. Only the kinds a state read holds.
bool truthy(const json& value) {
    if (value.is_boolean()) return value.get<bool>();
    if (value.is_number()) return value.get<double>() != 0;
    if (value.is_string()) return !value.get<std::string>().empty();
    if (value.is_array() || value.is_object()) return !value.empty();
    return false;
}

bool found(const json& entry) {
    auto it = entry.find("found");
    return it != entry.end() && truthy(*it);
}

bool class_live(const json& state, const std::string& name) {
    const json& entry = class_entry(state, name);
    auto live = entry.find("live");
    const bool live_count = live != entry.end() && live->is_number() && live->get<double>() > 0;
    return found(entry) && live_count;
}

// Whether some live instance of the menu class reads `active` true, as
// agent/menu.ts sent it. Null, false and an error text are not true.
bool class_active(const json& state, const std::string& name) {
    const json& entry = class_entry(state, name);
    auto reads = entry.find("active");
    if (!found(entry) || reads == entry.end() || !reads->is_array()) return false;
    for (const json& read : *reads) {
        if (read.is_boolean() && read.get<bool>()) return true;
    }
    return false;
}

bool state_flag(const json& state, const char* key) {
    if (!state.is_object()) return false;
    auto it = state.find(key);
    return it != state.end() && truthy(*it);
}

}  // namespace

// Whether two folder paths name the same folder, ignoring case, slash
// direction and a trailing slash. Both are resolved first, so a junction, a
// symbolic link or an 8.3 short name cannot make one folder look like two.
bool same_folder(const std::optional<std::string>& a, const std::optional<std::string>& b) {
    if (!a || !b || a->empty() || b->empty()) return false;
    auto resolve = [](const std::string& path) {
        std::error_code ec;
        std::filesystem::path p = std::filesystem::u8path(path);
        std::filesystem::path resolved = std::filesystem::weakly_canonical(hydra::os_path(p), ec);
        if (ec) resolved = std::filesystem::absolute(hydra::os_path(p), ec).lexically_normal();
        std::string text = resolved.make_preferred().u8string();
        while (text.size() > 1 && (text.back() == '\\' || text.back() == '/')) text.pop_back();
        return lower(text);
    };
    return resolve(*a) == resolve(*b);
}

// The folder of the song the first live SongSelect has selected, as
// agent/menu.ts sent it.
std::optional<std::string> selected_folder(const json& state) {
    const json& menu = menu_of(state);
    auto song = menu.find("selectedSong");
    if (song == menu.end() || !song->is_object()) return std::nullopt;
    auto folder = song->find("folderPath");
    if (folder == song->end() || !folder->is_string()) return std::nullopt;
    return folder->get<std::string>();
}

// GlobalVariables' current song folder, as agent/menu.ts sent it.
std::optional<std::string> loaded_folder(const json& state) {
    const json& menu = menu_of(state);
    auto globals = menu.find("globals");
    if (globals == menu.end() || !globals->is_object()) return std::nullopt;
    auto folder = globals->find("currentSongFolder");
    if (folder == globals->end() || !folder->is_string()) return std::nullopt;
    return folder->get<std::string>();
}

using ExpectTest = std::function<bool(const json& state, const std::string& target)>;

// The expect words a step may name, each a test of one read against the
// target folder, in the order menu_tools.py lists them. The _live words take
// a live object for a menu on screen: the state agent counts a menu as live
// once its per-frame Update has run since the attach. The _active words take
// a live object whose GameObject is active. menu_steps.json marks the steps
// that rest on either "unproven"; what live step LS-K3's runs read is on
// Clone Hero page 07 (IN-79).
const std::vector<std::pair<std::string, ExpectTest>>& expect_words() {
    static const std::vector<std::pair<std::string, ExpectTest>> words = {
        {"song_select_live", [](const json& s, const std::string&) { return class_live(s, kSongSelect); }},
        {"selected_folder_is_target",
         [](const json& s, const std::string& target) { return same_folder(selected_folder(s), target); }},
        {"player_screen_live", [](const json& s, const std::string&) { return class_live(s, kPlayerScreen); }},
        {"game_manager_live", [](const json& s, const std::string&) { return state_flag(s, "found"); }},
        {"song_loaded",
         [](const json& s, const std::string&) { return state_flag(s, "found") && state_flag(s, "songLoaded"); }},
        {"profile_screen_active", [](const json& s, const std::string&) { return class_active(s, kProfileScreen); }},
        {"main_menu_active", [](const json& s, const std::string&) { return class_active(s, kMainMenu); }},
        {"song_select_active", [](const json& s, const std::string&) { return class_active(s, kSongSelect); }},
        {"player_screen_active", [](const json& s, const std::string&) { return class_active(s, kPlayerScreen); }},
    };
    return words;
}

const ExpectTest* expect_test(const std::string& word) {
    for (const auto& [name, test] : expect_words()) {
        if (name == word) return &test;
    }
    return nullptr;
}

// menu_fields.json's word table for the enum field `key`, by number.
json field_words(const json& menu_fields, const std::string& key) {
    for (const json& field : menu_fields.at("fields")) {
        if (field.value("key", std::string()) == key) return field.at("values");
    }
    throw std::out_of_range("menu_fields.json has no " + key + " field");
}

// The instrument and difficulty words `player` names, in ch_start's
// "<Instrument>,<Difficulty>" form. Throws std::invalid_argument when it is
// not two words that menu_fields.json's tables hold.
std::pair<std::string, std::string> player_target(const json& menu_fields, const std::string& player) {
    std::vector<std::string> parts;
    std::stringstream in(player);
    std::string part;
    while (std::getline(in, part, ',')) parts.push_back(strip(part));
    if (!player.empty() && player.back() == ',') parts.push_back("");
    if (parts.size() != 2) {
        throw std::invalid_argument("player " + py_repr(player) + " is not <Instrument>,<Difficulty>");
    }
    const char* keys[2] = {kInstrumentKey, kDifficultyKey};
    for (int i = 0; i < 2; ++i) {
        const json words = field_words(menu_fields, keys[i]);
        bool known = false;
        std::string list;
        for (auto it = words.begin(); it != words.end(); ++it) {
            if (!list.empty()) list += ", ";
            list += it.value().get<std::string>();
            if (it.value() == parts[i]) known = true;
        }
        if (!known) {
            throw std::invalid_argument("player " + py_repr(player) + ": " + py_repr(parts[i]) + " is not a " +
                                        keys[i] + " word in menu_fields.json (" + list + ")");
        }
    }
    return {parts[0], parts[1]};
}

// Why this read does not show every live player screen set to `instrument`
// and `difficulty`, or nullopt when it does. The numbers are the agent's
// PlayerSelectionMenu fields, read as words through menu_fields.json's
// tables.
std::optional<std::string> player_screen_refusal(const json& menu_fields, const json& state,
                                                 const std::string& instrument, const std::string& difficulty) {
    const json& entry = class_entry(state, kPlayerScreen);
    auto fields = entry.find("fields");
    if (fields == entry.end() || !fields->is_object()) {
        return std::string("the read has no ") + kPlayerScreen + " fields, so it cannot show the instrument " +
               "and difficulty";
    }
    const std::pair<const char*, const std::string*> wants[2] = {{kInstrumentKey, &instrument},
                                                                 {kDifficultyKey, &difficulty}};
    for (const auto& [key, want] : wants) {
        auto reads = fields->find(key);
        const json read_value = reads == fields->end() ? json(nullptr) : *reads;
        if (!read_value.is_array() || read_value.empty()) {
            return std::string(kPlayerScreen) + "'s " + key + " read is " + py_json(read_value) +
                   ", so the read cannot show the " + key + " is " + *want;
        }
        const json words = field_words(menu_fields, key);
        for (std::size_t i = 0; i < read_value.size(); ++i) {
            const json& value = read_value[i];
            std::optional<std::string> word;
            if (value.is_number_integer()) {
                auto it = words.find(std::to_string(value.get<long long>()));
                if (it != words.end()) word = it->get<std::string>();
            }
            if (word != *want) {
                return std::string(kPlayerScreen) + " object " + std::to_string(i) + " reads " + key + " " +
                       py_json(value) + (word ? " (" + *word + ")" : std::string()) + ", not " + *want;
            }
        }
    }
    return std::nullopt;
}

// Why this read does not show the Online menu closed, or nullopt when it
// does. Each onlineMenuActive entry agent/menu.ts sends is false (closed),
// null (no live Online object), true (open) or an error text (the call
// threw); only false and null show it closed. A menu block that is missing or
// failed shows nothing.
std::optional<std::string> online_refusal(const json& state) {
    auto menu = state.is_object() ? state.find(kMenuBlock) : state.end();
    if (!state.is_object() || menu == state.end() || !menu->is_object()) {
        return std::string("the read has no menu block, so it cannot show the Online menu is closed");
    }
    if (menu->contains("error")) {
        const json& error = (*menu)["error"];
        const std::string text = error.is_string() ? error.get<std::string>() : py_json(error);
        return "the menu read failed (" + text + "), so it cannot show the Online menu is closed";
    }
    auto classes = menu->find("classes");
    if (classes == menu->end() || !classes->is_object()) {
        return std::string("the menu block has no classes, so it cannot show the Online menu is closed");
    }
    for (auto it = classes->begin(); it != classes->end(); ++it) {
        json reads = json::array();
        if (it.value().is_object()) {
            auto found_reads = it.value().find("onlineMenuActive");
            if (found_reads != it.value().end() && truthy(*found_reads)) reads = *found_reads;
        }
        if (!reads.is_array()) {
            return it.key() + "'s Online read is " + py_json(reads) +
                   ", not a list, so it cannot show the Online menu is closed";
        }
        for (std::size_t i = 0; i < reads.size(); ++i) {
            const json& value = reads[i];
            if (value.is_boolean() && value.get<bool>()) {
                return "the Online menu is on screen (" + it.key() + " object " + std::to_string(i) +
                       " reads onlineMenuActive true)";
            }
            if (!value.is_null() && !value.is_boolean()) {
                return it.key() + " object " + std::to_string(i) + "'s Online read is " + py_json(value) +
                       ", so the read cannot show the Online menu is closed";
            }
        }
    }
    return std::nullopt;
}

// Why `item` is not an item a step may list, or nullopt when it is. A step
// lists only kit items: the kit prefix and one of `kit_names`, the names the
// kit can press. Anything else (a key name, a lane, typed text) is refused,
// because the kit route presses no keys. `kit_names` is the caller's: the
// kit's elements are Clone Hero facts with one home (see the CH1 plan, "The
// schedule-to-press step").
std::optional<std::string> item_problem(const std::string& item, const std::vector<std::string>& kit_names) {
    const std::string name = lower(strip(item));
    const std::string prefix = kKitPrefix;
    if (name.rfind(prefix, 0) != 0) {
        return py_repr(item) + " is not a " + prefix + " item, and the kit route presses no keys";
    }
    std::string list;
    for (const std::string& known : kit_names) list += (list.empty() ? "" : ", ") + known;
    const std::string bare = strip(name.substr(prefix.size()));
    if (bare.empty()) return "no kit items given; kit items: " + list;
    for (const std::string& known : kit_names) {
        if (known == bare) return std::nullopt;
    }
    return "unknown kit item \"" + strip(item) + "\"; kit items: " + list;
}

// menu_steps.json, or the file is missing, unreadable or breaks the format;
// the text says which.
class StepsInvalid : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The step file, checked: a list of steps, each with a name, a list of items
// that pass item_problem and an expect word from expect_words. Throws
// StepsInvalid naming what is wrong.
json load_steps(const std::string& path, const std::vector<std::string>& kit_names) {
    json data;
    try {
        std::ifstream in(hydra::os_path(path), std::ios::binary);
        if (!in) throw std::runtime_error("the file could not be opened");
        data = json::parse(in);
    } catch (const std::exception& e) {
        throw StepsInvalid("could not read " + path + ": " + e.what());
    }
    const json* steps = nullptr;
    if (data.is_object()) {
        auto it = data.find("steps");
        if (it != data.end()) steps = &*it;
    }
    if (steps == nullptr || !steps->is_array() || steps->empty()) {
        throw StepsInvalid(path + " has no steps list");
    }
    for (std::size_t n = 0; n < steps->size(); ++n) {
        const json& step = (*steps)[n];
        const std::string at = path + ": step " + std::to_string(n + 1);
        if (!step.is_object() || !step.contains("name") || !step["name"].is_string()) {
            throw StepsInvalid(at + " has no name");
        }
        const std::string name = step["name"].get<std::string>();
        auto items = step.find("items");
        bool all_text = items != step.end() && items->is_array();
        if (all_text) {
            for (const json& item : *items) all_text = all_text && item.is_string();
        }
        if (!all_text) throw StepsInvalid(at + " (" + name + ") has no items list");
        for (const json& item : *items) {
            auto problem = item_problem(item.get<std::string>(), kit_names);
            if (problem) {
                throw StepsInvalid(at + " (" + name + ") lists an item that cannot be pressed: " + *problem);
            }
        }
        auto expect = step.find("expect");
        const bool known = expect != step.end() && expect->is_string() && expect_test(expect->get<std::string>());
        if (!known) {
            std::string words;
            for (const auto& entry : expect_words()) words += (words.empty() ? "" : ", ") + entry.first;
            const std::string named = (expect == step.end() || expect->is_null()) ? "None"
                                      : expect->is_string()                      ? py_repr(expect->get<std::string>())
                                                                                 : py_json(*expect);
            throw StepsInvalid(at + " (" + name + ") expects " + named + "; the words are " + words);
        }
    }
    return data;
}

}  // namespace ch_host::menu
