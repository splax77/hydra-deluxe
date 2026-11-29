// The menu driver, ch_open_song, ported from tools/ch_mcp/menu_tools.py (removed; git show b205e16ed:tools/ch_mcp/menu_tools.py).
//
// This file holds the checks of one state read and the step file: the expect
// words, the instrument and difficulty check, the Online refusal (Safety rule
// S10 on docs/agents/clone-hero-mcp.md) and load_steps. The walk calls the
// owners of the rest: kit_tools.h's press_items presses each kit item,
// read_tools.h's state_read reads the game, and run_state.h's ensure_backup
// takes the backup. ch_menu is here too: one state read printed as its menu block
// (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) menu_lines). The state read's shape is agent/menu.ts's and
// agent/state.ts's; menu_fields.json names each field the agent reads.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "json.hpp"
#include "kit_tools.h"
#include "menu_tools.h"
#include "play_message.h"
#include "read_tools.h"
#include "run_limits.h"
#include "run_state.h"
#include "text.h"
#include "tools.h"
#include "waits.h"

namespace ch_host::menu {

using nlohmann::json;

namespace {

// The block of a state read agent/menu.ts sends (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) MENU_BLOCK).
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

// The prefix a step's item carries to name a kit element (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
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
    if (value.is_number_float()) return ch_facts::py_float_repr(value.get<double>());
    return value.dump(-1, ' ', true);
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
// target folder, in the order menu_tools.py (removed; git show b205e16ed:tools/ch_mcp/menu_tools.py) lists them. The _live words take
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
        throw std::invalid_argument("player " + ch_facts::py_repr(player) + " is not <Instrument>,<Difficulty>");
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
            throw std::invalid_argument("player " + ch_facts::py_repr(player) + ": " + ch_facts::py_repr(parts[i]) + " is not a " +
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
        return ch_facts::py_repr(item) + " is not a " + prefix + " item, and the kit route presses no keys";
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
                                      : expect->is_string()                      ? ch_facts::py_repr(expect->get<std::string>())
                                                                                 : py_json(*expect);
            throw StepsInvalid(at + " (" + name + ") expects " + named + "; the words are " + words);
        }
    }
    return data;
}

// ---- ch_menu: the menu block as lines (frida_tools.py's (removed; git show b205e16ed:tools/ch_mcp/frida_tools.py) menu_lines) ----------

std::string highlighted_row_text(const json& menu_fields, const json& values);

namespace {

// menu_fields.json's kinds this prints differently; an entry with no kind is
// an enum (menu_fields.json's "about" says what each kind means).
constexpr const char* kEnumKind = "enum";
constexpr const char* kStringArray = "string_array";
constexpr const char* kEnumArray = "enum_array";
// The keys the highlighted row is worked out from: the BaseMenu cursor and
// scroll, and the two row arrays it indexes.
constexpr const char* kCursorKey = "cursor";
constexpr const char* kScrollKey = "scroll";
constexpr const char* kRowNamesKey = "rowNames";
constexpr const char* kRowIdsKey = "rowInstruments";
constexpr const char* kPageKey = "page";
// Which row Green acts on, by the page's word in menu_fields.json: the cursor
// alone on Confirm and Difficulty, cursor + scroll on Instrument and Modifiers
// (Clone Hero page 07, IN-58). On Ready, Green and the moves do nothing, so no
// row is highlighted.
const std::vector<std::pair<std::string, bool>> kRowAddsScroll = {
    {"Confirm", false}, {"Difficulty", false}, {"Instrument", true}, {"Modifiers", true}};
constexpr const char* kNoRowPage = "Ready";

const json* field_entry(const json& fields, const std::string& key) {
    for (const json& field : fields.at("fields")) {
        if (field.value("key", std::string()) == key) return &field;
    }
    return nullptr;
}

std::string kind_of(const json& fields, const std::string& key) {
    const json* entry = field_entry(fields, key);
    return entry == nullptr ? kEnumKind : entry->value("kind", std::string(kEnumKind));
}

bool is_array_kind(const std::string& kind) { return kind == kStringArray || kind == kEnumArray; }

const json* enum_words(const json& fields, const std::string& key) {
    const json* entry = field_entry(fields, key);
    if (entry == nullptr) return nullptr;
    if (entry->contains("words_from")) return enum_words(fields, (*entry)["words_from"].get<std::string>());
    auto values = entry->find("values");
    return values == entry->end() ? nullptr : &*values;
}

std::string number_text(const json& fields, const std::string& key, const json& value) {
    if (!value.is_number_integer()) return value_text(value);
    std::string word = "not in menu_fields.json";
    if (const json* words = enum_words(fields, key)) {
        auto it = words->find(std::to_string(value.get<long long>()));
        if (it != words->end()) word = it->get<std::string>();
    }
    return std::to_string(value.get<long long>()) + " (" + word + ")";
}

std::string one_value_text(const json& fields, const std::string& key, const json& value) {
    const std::string kind = kind_of(fields, key);
    if (is_array_kind(kind)) {
        if (value.is_null()) return "null (no array)";
        if (!value.is_array() || kind == kStringArray) return value_text(value);
        std::string out = "[";
        for (std::size_t i = 0; i < value.size(); ++i) out += (i ? ", " : "") + number_text(fields, key, value[i]);
        return out + "]";
    }
    if (kind == kEnumKind) return number_text(fields, key, value);
    return value_text(value);
}

std::string row_text(const json& fields, const std::string& key, const json& rows, long long index) {
    if (rows.is_null()) return "none (" + key + " is null)";
    if (!rows.is_array()) return value_text(rows);
    if (index < 0 || index >= static_cast<long long>(rows.size())) {
        return "none (index " + std::to_string(index) + " is outside the " + std::to_string(rows.size()) + " " +
               key + ")";
    }
    const json& value = rows[static_cast<std::size_t>(index)];
    // Quoted, so a row name never reads as one of these messages.
    if (kind_of(fields, key) == kStringArray) return value.dump(-1, ' ', false);
    return number_text(fields, key, value);
}

json value_at(const json& values, const char* key) {
    auto it = values.find(key);
    return it == values.end() ? json(nullptr) : *it;
}

// Instance i's value of one field: the agent sends a list with one value per
// live instance; anything that is not a list is printed as sent for every one.
json nth(const json& values, std::size_t i) {
    if (!values.is_array()) return values;
    return i < values.size() ? values[i] : json("not sent");
}

// The menu class's fields as lines, per live instance: the plain fields on
// one line in menu_fields.json's order with the highlighted row right after
// scroll, then the arrays on a `rows` line. Fields menu_fields.json does not
// name come last, as sent.
std::vector<std::string> instance_lines(const json& menu_fields, const std::string& name, const json& sent,
                                        long long count) {
    std::vector<std::string> keys;
    for (const json& field : menu_fields.at("fields")) {
        const std::string key = field.value("key", std::string());
        if (sent.contains(key)) keys.push_back(key);
    }
    for (auto it = sent.begin(); it != sent.end(); ++it) {
        if (std::find(keys.begin(), keys.end(), it.key()) == keys.end()) keys.push_back(it.key());
    }
    std::vector<std::string> lines;
    for (long long i = 0; i < count; ++i) {
        json values = json::object();
        for (const std::string& key : keys) values[key] = nth(sent.at(key), static_cast<std::size_t>(i));
        std::string plain;
        std::string rows;
        for (const std::string& key : keys) {
            const std::string text = key + ": " + one_value_text(menu_fields, key, values[key]);
            if (is_array_kind(kind_of(menu_fields, key))) {
                rows += (rows.empty() ? "" : "; ") + text;
                continue;
            }
            plain += (plain.empty() ? "" : "; ") + text;
            if (key == kScrollKey) plain += "; highlighted row: " + highlighted_row_text(menu_fields, values);
        }
        const std::string at = name + "[" + std::to_string(i) + "]";
        lines.push_back(at + ": " + plain);
        if (!rows.empty()) lines.push_back(at + " rows: " + rows);
    }
    return lines;
}

}  // namespace

std::string highlighted_row_text(const json& menu_fields, const json& values) {
    const json page = value_at(values, kPageKey);
    if (!page.is_number_integer()) return "not known (page was not read)";
    std::optional<std::string> word;
    if (const json* words = enum_words(menu_fields, kPageKey)) {
        auto it = words->find(std::to_string(page.get<long long>()));
        if (it != words->end()) word = it->get<std::string>();
    }
    if (word == kNoRowPage) return std::string("none on the ") + kNoRowPage + " page";
    const std::pair<std::string, bool>* rule = nullptr;
    for (const auto& entry : kRowAddsScroll) {
        if (word == entry.first) rule = &entry;
    }
    if (rule == nullptr) return "not known (page " + std::to_string(page.get<long long>()) + " has no row rule)";
    const json cursor = value_at(values, kCursorKey);
    const json scroll = value_at(values, kScrollKey);
    if (!cursor.is_number_integer()) return "not known (cursor was not read)";
    if (rule->second && !scroll.is_number_integer()) return "not known (scroll was not read)";
    const long long index = cursor.get<long long>() + (rule->second ? scroll.get<long long>() : 0);
    return std::to_string(index) + ", name " +
           row_text(menu_fields, kRowNamesKey, value_at(values, kRowNamesKey), index) + ", id " +
           row_text(menu_fields, kRowIdsKey, value_at(values, kRowIdsKey), index);
}

std::vector<std::string> menu_lines(const json& menu_fields, const json* menu) {
    if (menu == nullptr) return {"menu: not read (the agent sent no menu block)"};
    if (menu->contains("error")) return {"menu: " + value_text((*menu)["error"])};
    std::vector<std::string> lines;
    auto classes = menu->find("classes");
    if (classes != menu->end() && classes->is_object()) {
        for (auto it = classes->begin(); it != classes->end(); ++it) {
            const json& entry = it.value();
            if (!truthy(entry.value("found", json(false)))) {
                lines.push_back(it.key() + ": " + value_text(entry.value("reason", json(nullptr))));
                continue;
            }
            std::string line = it.key() + ": " + value_text(entry.at("live")) + " live, " +
                               value_text(entry.at("destroyed")) + " destroyed";
            if (entry.contains("active")) line += "; active: " + value_text(entry["active"]);
            if (entry.contains("onlineMenuActive")) line += "; onlineMenuActive: " + value_text(entry["onlineMenuActive"]);
            lines.push_back(line);
            auto fields = entry.find("fields");
            if (fields != entry.end() && fields->is_object()) {
                const auto more = instance_lines(menu_fields, it.key(), *fields, entry.at("live").get<long long>());
                lines.insert(lines.end(), more.begin(), more.end());
            }
        }
    }
    auto song = menu->find("selectedSong");
    if (song == menu->end() || song->is_null()) {
        lines.push_back("selected song: none");
    } else {
        lines.push_back("selected song folder: " + value_text(song->value("folderPath", json(nullptr))));
        lines.push_back("selected song chartName: " + value_text(song->value("chartName", json(nullptr))));
    }
    const json globals = menu->value("globals", json::object());
    if (!truthy(globals.value("found", json(false)))) {
        lines.push_back("GlobalVariables: " + value_text(globals.value("reason", json(nullptr))));
    } else {
        for (const char* key : {"currentSongFolder", "gameMode", "playerCount"}) {
            lines.push_back(std::string("GlobalVariables ") + key + ": " + value_text(globals.value(key, json(nullptr))));
        }
    }
    return lines;
}

// menu_fields.json, beside the agent folder in tools/ch_mcp (agent/menu.ts
// bundles the same file at build time).
std::string menu_fields_path() {
    return (std::filesystem::u8path(CH_AGENT_DIR).parent_path() / "menu_fields.json").u8string();
}

namespace {

std::string menu_tool() {
    json state;
    try {
        state = state_read(cap("READ_CAP_S"));
    } catch (const StateUnread& e) {
        return e.what();
    }
    json fields;
    try {
        std::ifstream in(hydra::os_path(std::filesystem::u8path(menu_fields_path())), std::ios::binary);
        if (!in) throw std::runtime_error("the file could not be opened");
        fields = json::parse(in);
    } catch (const std::exception& e) {
        return "cannot read " + menu_fields_path() + ": " + e.what();
    }
    auto block = state.find(kMenuBlock);
    std::vector<std::string> lines = menu_lines(fields, block == state.end() ? nullptr : &*block);
    lines.push_back("state: " + state_words(&state, true));
    std::string text;
    for (const std::string& line : lines) text += (text.empty() ? "" : "\n") + line;
    return text;
}

// ---- ch_open_song: the walk (menu_tools.py's (removed; git show b205e16ed:tools/ch_mcp/menu_tools.py) MenuTools) ----------------------

// menu_steps.json, beside menu_fields.json in tools/ch_mcp.
std::string steps_path() {
    return (std::filesystem::u8path(CH_AGENT_DIR).parent_path() / "menu_steps.json").u8string();
}

// The kit item the search step presses to move to the next song. Which pad
// scrolls the song list is not checked on the game, and docs/clone-hero has
// no page for it: the user's settings.ini has drum_pad_scrolling = 1, and How
// to Play says the Blue fret opens the search tool, so Blue is an unchecked
// pick (menu_tools.py's (removed; git show b205e16ed:tools/ch_mcp/menu_tools.py) SEARCH_NEXT_ITEM). The checked-in menu_steps.json has
// no search step.
const std::string kSearchNextItem = std::string(kKitPrefix) + "blue";
// The step that waits for this word is the search step.
constexpr const char* kSearchExpect = "selected_folder_is_target";

std::string g_num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

std::string one_place(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", v);
    return buf;
}

// One run stopped; the text is why, `state` the read to show with it.
struct Stopped {
    std::string why;
    std::optional<json> state;
};

std::mutex walk_lock;  // one walk at a time, as under the Python server's lock

// One run of ch_open_song.
class Walk {
public:
    Walk(json menu_fields, std::string target)
        : fields_(std::move(menu_fields)),
          target_(std::move(target)),
          step_cap_(cap("MENU_STEP_CAP_S")),
          poll_(cap("MENU_POLL_S")),
          gap_(cap("MENU_KEY_GAP_S")),
          read_cap_(cap("READ_CAP_S")),
          search_cap_(static_cast<int>(ch_machine::RunLimits::load(run_limits_path()).whole("SEARCH_DOWN_CAP"))) {}

    std::string run(const json& steps, const std::string& player, const std::string& instrument,
                    const std::string& difficulty) {
        std::optional<json> state;
        bool player_checked = false;
        std::string label;
        for (std::size_t n = 0; n < steps.size(); ++n) {
            const json& step = steps[n];
            label = "step " + std::to_string(n + 1) + " (" + step["name"].get<std::string>() + ")";
            current_label_ = label;
            Stopped stop;
            if (!run_step(step, n == 0, instrument, difficulty, &state, &player_checked, &stop))
                return stopped(label, stop.why, stop.state);
        }
        const json last = state ? *state : json::object();
        const std::optional<std::string> loaded = loaded_folder(last);
        if (!same_folder(loaded, target_)) {
            return stopped(label,
                           "refused: a song is loaded, but its folder is " +
                               (loaded ? py_json(json(*loaded)) : std::string("null")) + ", not the target " + target_,
                           state);
        }
        if (!player_checked) {
            return stopped(label,
                           "refused: no step pressed on the player screen, so its instrument and difficulty were "
                           "never checked against " + player,
                           state);
        }
        lines_.push_back("done: " + target_ + " is loaded, as " + instrument + " on " + difficulty);
        return joined(lines_);
    }

private:
    static std::string joined(const std::vector<std::string>& lines) {
        std::string text;
        for (const std::string& line : lines) text += (text.empty() ? "" : "\n") + line;
        return text;
    }

    // One step: the read before its presses and its refusals, the backup
    // before the run's first press, the presses and the wait. False with
    // `stop` filled when the run stops here.
    bool run_step(const json& step, bool first, const std::string& instrument, const std::string& difficulty,
                  std::optional<json>* state, bool* player_checked, Stopped* stop) {
        json before;
        if (!read(&before, stop)) return false;
        *state = before;
        if (auto refusal = online_refusal(before)) {
            *stop = {"refused before its presses: " + *refusal, before};
            return false;
        }
        const json& items = step["items"];
        if (!items.empty() && class_active(before, kPlayerScreen)) {
            if (auto refusal = player_screen_refusal(fields_, before, instrument, difficulty)) {
                *stop = {"refused before its presses: " + *refusal, before};
                return false;
            }
            *player_checked = true;
        }
        if (first) {
            try {
                for (std::string& line : run_state::ensure_backup()) lines_.push_back(std::move(line));
            } catch (const std::exception& e) {
                *stop = {std::string("the backup failed, so nothing was pressed: ") + e.what(), before};
                return false;
            }
        }
        const std::string expect = step["expect"].get<std::string>();
        const ExpectTest& holds = *expect_test(expect);
        const auto started = std::chrono::steady_clock::now();
        std::vector<std::string> names;
        for (const json& item : items) names.push_back(item.get<std::string>());
        if (!press(names, stop)) return false;
        json after;
        if (expect == kSearchExpect) {
            if (!search(before, !names.empty(), &after, stop)) return false;
        } else {
            bool held = false;
            if (!wait([&](const json& s) { return holds(s, target_); }, &held, &after, stop)) return false;
            if (!held) {
                *stop = {expect + " did not hold within " + g_num(step_cap_.seconds) +
                             " s (MENU_STEP_CAP_S) after its last press",
                         after};
                return false;
            }
        }
        *state = after;
        std::string pressed;
        for (const std::string& name : names) pressed += (pressed.empty() ? "" : ", ") + name;
        if (pressed.empty()) pressed = "no presses";
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        lines_.push_back(current_label_ + ": " + pressed + "; " + expect + " after " + one_place(took) + " s");
        return true;
    }

    // After the step's own presses, if it had any, wait for the selection to
    // reach the target or move; then press kSearchNextItem, at most
    // SEARCH_DOWN_CAP times, each time waiting for the selection to move,
    // until the target is selected.
    bool search(const json& before, bool pressed, json* state, Stopped* stop) {
        auto is_target = [this](const json& s) { return same_folder(selected_folder(s), target_); };
        *state = before;
        bool moved = false;
        if (pressed) {
            const std::optional<std::string> was = selected_folder(before);
            if (!wait([&](const json& s) { return is_target(s) || selected_folder(s) != was; }, &moved, state, stop))
                return false;
        }
        int scrolls = 0;
        while (!is_target(*state)) {
            if (scrolls == search_cap_) {
                *stop = {"the target was not selected after " + std::to_string(search_cap_) + " " + kSearchNextItem +
                             " presses (SEARCH_DOWN_CAP)",
                         *state};
                return false;
            }
            const std::optional<std::string> was = selected_folder(*state);
            if (!press({kSearchNextItem}, stop)) return false;
            ++scrolls;
            if (!wait([&](const json& s) { return is_target(s) || selected_folder(s) != was; }, &moved, state, stop))
                return false;
            if (!moved) {
                *stop = {kSearchNextItem + " press " + std::to_string(scrolls) + " did not move the selection within " +
                             g_num(step_cap_.seconds) + " s (MENU_STEP_CAP_S)",
                         *state};
                return false;
            }
        }
        if (scrolls > 0) {
            lines_.push_back(current_label_ + ": " + std::to_string(scrolls) + " " + kSearchNextItem +
                             " presses to reach the target");
        }
        return true;
    }

    // Press `names` in order, one kit press each through kit::press_items.
    // Every press after the run's first waits MENU_KEY_GAP_S first. A press
    // the kit refuses stops the run at once, naming the refusal.
    bool press(const std::vector<std::string>& names, Stopped* stop) {
        for (const std::string& name : names) {
            if (pressed_) wait_capped(gap_, [] { return false; });
            pressed_ = true;
            const kit::PressResult result = kit::press_items(json{{"items", json::array({name})}});
            if (!result.sent) {
                *stop = {"the kit refused the press of " + name + ", so nothing was pressed: " + result.text,
                         last_read_};
                return false;
            }
            std::stringstream in(result.text);
            for (std::string line; std::getline(in, line);) {
                if (!line.empty()) lines_.push_back("  " + line);
            }
            sent_.push_back(name);
        }
        return true;
    }

    // Read every MENU_POLL_S, the first read one poll after this call, until
    // `holds` is true of a read or MENU_STEP_CAP_S has passed. `held` says
    // which; `state` is the newest read. False with `stop` filled on a read
    // that fails or shows the Online menu not closed.
    bool wait(const std::function<bool(const json&)>& holds, bool* held, json* state, Stopped* stop) {
        *held = false;
        bool stopped_here = false;
        wait_capped(poll_, [] { return false; });
        const WaitResult waited = wait_capped(
            step_cap_,
            [&] {
                if (!read(state, stop)) return stopped_here = true;
                if (auto refusal = online_refusal(*state)) {
                    *stop = {"after its presses: " + *refusal, *state};
                    return stopped_here = true;
                }
                return *held = holds(*state);
            },
            nullptr, &poll_);
        (void)waited;
        return !stopped_here;
    }

    bool read(json* state, Stopped* stop) {
        try {
            *state = state_read(read_cap_);
            last_read_ = *state;
            return true;
        } catch (const StateUnread& e) {
            *stop = {std::string("no read came back: ") + e.what(), std::nullopt};
            return false;
        }
    }

    std::string stopped(const std::string& label, const std::string& why, const std::optional<json>& state) {
        std::vector<std::string> lines = lines_;
        lines.push_back("stopped at " + label + ": " + why);
        std::string sent;
        for (const std::string& name : sent_) sent += (sent.empty() ? "" : ", ") + name;
        lines.push_back("kit items pressed so far: " + (sent.empty() ? std::string("none") : sent));
        if (!state) {
            lines.push_back("last read: none");
        } else {
            lines.push_back("last read:");
            auto block = state->is_object() ? state->find(kMenuBlock) : state->end();
            const bool has_block = state->is_object() && block != state->end();
            for (const std::string& line : menu_lines(fields_, has_block ? &*block : nullptr))
                lines.push_back("  " + line);
            lines.push_back("  state: " + state_words(&*state, true));
        }
        return joined(lines);
    }

    json fields_;
    std::string target_;
    Cap step_cap_;
    Cap poll_;
    Cap gap_;
    Cap read_cap_;
    int search_cap_;
    bool pressed_ = false;
    std::vector<std::string> sent_;
    std::vector<std::string> lines_;
    std::optional<json> last_read_;
    std::string current_label_;  // the label of the step running now
};

}  // namespace

// ch_open_song: walk the menus toward the song in `song_folder`, to play it
// as `player` (ch_start's "<Instrument>,<Difficulty>"). The tool's text is
// its reply.
std::string open_song(const std::string& song_folder, const std::string& player) {
    std::lock_guard<std::mutex> g(walk_lock);
    json kit_facts;
    json fields;
    try {
        kit_facts = read_json(kit_facts_path());
        fields = read_json(menu_fields_path());
    } catch (const std::exception& e) {
        return std::string("refused: ") + e.what() + "; nothing pressed";
    }
    json steps;
    try {
        steps = load_steps(steps_path(), kit::item_names(kit_facts))["steps"];
    } catch (const StepsInvalid& e) {
        return std::string("refused: ") + e.what() + "; nothing pressed";
    }
    std::pair<std::string, std::string> target;
    try {
        target = player_target(fields, player);
    } catch (const std::invalid_argument& e) {
        return std::string("refused: ") + e.what() + "; nothing pressed";
    }
    Walk walk(fields, song_folder);
    return walk.run(steps, player, target.first, target.second);
}

namespace {

const ToolFile kMenuFile("menu_tools", [](Registry& r) {
    r.add_tool({"ch_open_song",
                "Start the song in song_folder by pressing, through the virtual kit inside the game, the kit items "
                "menu_steps.json lists, reading the menus before every step and refusing while the Online menu may "
                "be on screen. player is ch_start's \"<Instrument>,<Difficulty>\": a press on the player screen is "
                "refused while it shows another instrument or difficulty. One line per step, or the step it "
                "stopped on with the items pressed and the last read; a walk that loads another song, or never "
                "checks the player screen, ends refused. Needs ch_kit_setup on a game open at its menu. "
                "ch_start(song_folder, human=True) starts a song with no menu; this walk is kept for a day that "
                "route breaks.",
                {{"type", "object"},
                 {"properties", {{"song_folder", {{"type", "string"}}}, {"player", {{"type", "string"}}}}},
                 {"required", json::array({"song_folder"})}},
                nullptr,
                [](const json& args) {
                    const json folder = args.value("song_folder", json());
                    if (!folder.is_string()) return mcp::ToolResult::ok("song_folder is a folder path, not " + folder.dump());
                    const json player = args.value("player", json(run_state::kDefaultPlayer));
                    if (!player.is_string()) return mcp::ToolResult::ok("player is text, not " + player.dump());
                    return mcp::ToolResult::ok(open_song(folder.get<std::string>(), player.get<std::string>()));
                }});
    r.add_tool({"ch_menu",
                "One fresh read, printed as the menu block: each menu class's live and destroyed counts, its "
                "active and Online reads, each player screen's fields with the highlighted row, the selected "
                "song and GlobalVariables' fields; then the live-GameManager word from the same read.",
                {{"type", "object"}, {"properties", json::object()}}, nullptr,
                [](const json&) { return mcp::ToolResult::ok(menu_tool()); }});
});

}  // namespace

}  // namespace ch_host::menu
