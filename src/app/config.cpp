#include "app/config.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <variant>

#include "app/depth_mode_int.h"
#include "app/ini_errors.h"
#include "app/path_view.h"     // power_short
#include "app/report_files.h"  // write_file_replacing
#include "app/user_messages.h"  // ini_file_tool_text

#include "core/game_rules.h"
#include "core/model.h"
#include "core/registry.h"
#include "core/strutil.h"
#include "core/winstr.h"

namespace hydra::app {

std::string exe_dir() {
    const std::string dir = parent_folder(exe_path_utf8());
    // A module path with no folder (Windows never hands one over) keeps the
    // files beside the exe relative to the working folder.
    return dir.empty() ? std::string(".") : dir;
}

const wchar_t kInstallerAppId[] = L"638FCDD7-88E0-438D-9C52-388C6C9CF4E3";

namespace {

std::optional<bool> g_installed_for_test;

// The folder the installer registered under kInstallerAppId, empty when Hydra
// was never installed. Inno Setup names the uninstall key after the AppId,
// braces included, with "_is1" after it. The installer runs in 64-bit mode,
// so its uninstall key is in the 64-bit view.
std::wstring registered_install_location() {
    const std::wstring path =
        std::wstring(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{") +
        kInstallerAppId + L"}_is1";
    return read_registry_text(RegistryRoot::LocalMachine, path, L"InstallLocation",
                              RegistryView::Wide64)
        .value_or(std::wstring());
}

}  // namespace

bool installed_by_setup() {
    if (g_installed_for_test) return *g_installed_for_test;
    // The exe's folder and the registered install folder can't change while
    // Hydra runs, so one read of the registry is enough.
    static const bool answer = [] {
        const std::wstring registered = registered_install_location();
        if (registered.empty()) return false;
        const std::string here = exe_dir();
        if (here.empty()) return false;
        return same_folder(here, wide_to_utf8(registered));
    }();
    return answer;
}

void set_installed_for_test(std::optional<bool> installed) { g_installed_for_test = installed; }

std::string resource_dir() { return join_folder(exe_dir(), "resource"); }

namespace {
PathOverrides g_overrides;
std::atomic<GameMode> g_game_mode{GameMode::CloneHero};

}  // namespace

const GameRules& game_rules(GameMode mode) {
    return is_stage_tour(mode) ? kStageTourRules : kCloneHeroRules;
}

GameMode other_game(GameMode mode) {
    return is_stage_tour(mode) ? GameMode::CloneHero : GameMode::StageTour;
}

const std::vector<Difficulty>& offered_difficulties(GameMode mode) {
    static const std::vector<Difficulty> four(std::begin(kAllDifficulties), std::end(kAllDifficulties));
    static const std::vector<Difficulty> six(std::begin(kStageTourDifficulties),
                                             std::end(kStageTourDifficulties));
    switch (game_rules(mode).difficulty_list) {
        case DifficultyList::Four: return four;
        case DifficultyList::Six: return six;
    }
    throw std::logic_error("offered_difficulties: a difficulty list with no reading");
}

Difficulty default_difficulty(GameMode mode) {
    switch (game_rules(mode).default_difficulty) {
        case DefaultDifficulty::Expert: return Difficulty::Expert;
        case DefaultDifficulty::ExpertPlus: return Difficulty::ExpertPlus;
    }
    throw std::logic_error("default_difficulty: a default difficulty with no reading");
}

void set_game_mode(GameMode mode) { g_game_mode.store(mode); }
GameMode game_mode() { return g_game_mode.load(); }

store::StoreResults store_results(GameMode mode) {
    if (!is_stage_tour(mode)) return store::StoreResults();
    return store::StoreResults::stage_tour();
}

std::string_view database_file_name(GameMode mode) {
    return is_stage_tour(mode) ? "hydra_stagetour.db" : "hydra.db";
}

std::string_view settings_file_name(GameMode mode) {
    return is_stage_tour(mode) ? "hydra_stagetour_settings.ini" : kSettingsFileName;
}

void set_path_overrides(PathOverrides overrides) { g_overrides = std::move(overrides); }
const PathOverrides& path_overrides() { return g_overrides; }

std::string db_path(GameMode mode) {
    const std::string& over = is_stage_tour(mode) ? g_overrides.stagetour_db_path : g_overrides.db_path;
    if (!over.empty()) return over;
    return join_folder(exe_dir(), std::string(database_file_name(mode)));
}

std::string ini_path(GameMode mode) {
    const std::string& over =
        is_stage_tour(mode) ? g_overrides.stagetour_ini_path : g_overrides.ini_path;
    if (!over.empty()) return over;
    return join_folder(exe_dir(), std::string(settings_file_name(mode)));
}

std::string stage_tour_chart_folder() {
    return join_folder(parent_folder(db_path(GameMode::StageTour)), std::string(kStageTourChartFolderName));
}

std::string db_path() { return db_path(game_mode()); }
std::string ini_path() { return ini_path(game_mode()); }

std::unique_ptr<store::RecordStore> open_store(const std::string& db, core::RulesStamp rules) {
    // The command-line tools never rename a library file; the app does.
    return std::make_unique<store::RecordStore>(db, store::OldFilePolicy::Refuse, rules,
                                                store::OpenProgressFn{},
                                                store_results(game_mode()));
}

std::string asset_dir() {
    if (!g_overrides.asset_dir.empty()) return g_overrides.asset_dir;
    return join_folder(join_folder(exe_dir(), "assets"), "preview");
}

Settings Settings::defaults(GameMode mode) {
    Settings s;
    s.view_difficulty = difficulty_name(default_difficulty(mode));
    return s;
}

Settings Settings::load() { return load_file(ini_path(), game_mode()); }

Settings Settings::load_for_command_line(FillDeadlineRule run_rule) {
    Settings s = load();
    s.fill_rule = run_rule;
    return s;
}

int load_tool_settings(Settings& out, std::optional<FillDeadlineRule> run_rule) {
    try {
        out = run_rule ? Settings::load_for_command_line(*run_rule) : Settings::load();
    } catch (const SettingsFileError& e) {
        std::fprintf(stderr, "%s\n", ini_file_tool_text(settings_file_name(game_mode()), e).c_str());
        return 2;
    }
    return 0;
}

void turn_safe_paths_on_once(Settings& s) {
    if (s.last_run_version.empty()) {
        s.safe_paths = true;
        return;
    }
    const std::optional<core::AppVersion> last = core::parse_version(s.last_run_version);
    if (last && !core::is_newer_version(*last, kLastSafePathsOffRelease)) s.safe_paths = true;
}

bool adopt_running_version(Settings& s) {
    const core::AppVersion running = core::running_version();
    if (core::parse_version(s.last_run_version) == running) return false;
    turn_safe_paths_on_once(s);
    s.last_run_version = core::version_text(running);
    return true;
}

namespace {

// ---- the key table: every hydra_settings.ini key, once ----------------------

struct Key {
    const char* name;
    std::variant<bool Settings::*, int Settings::*, std::string Settings::*,
                 std::vector<std::string> Settings::*, FillDeadlineRule Settings::*,
                 DepthMode Settings::*>
        member;
    // Number keys and the score range's mode: the allowed range, both edges
    // allowed. A value outside it
    // lands on the nearest edge (D51 Q14, D270 calls 1 and 2).
    int lo = 0;
    int hi = 0;
    // Number keys whose range is the game's own: the two GameRules fields
    // that hold its edges, read for the mode the value is for. lo and hi are
    // then unused.
    int GameRules::* game_lo = nullptr;
    int GameRules::* game_hi = nullptr;
    // Text keys: whether a # is part of the value (a folder path, a user id)
    // rather than the start of a comment (D51 Q15).
    bool free_text = false;
    // Text keys: whether the value is a difficulty name (difficulty_from_name).
    bool difficulty = false;
    // The games whose file neither writes nor takes this key; null for none.
    bool (*left_out_of)(GameMode) = nullptr;

    bool belongs_to(GameMode mode) const { return !(left_out_of && left_out_of(mode)); }
};

constexpr int kNoCeiling = std::numeric_limits<int>::max();
// The Path and Backend limits' edge: the engine's squeeze window (D41).
constexpr int kWindowMs = static_cast<int>(kSqueezeWindowMs);

Key on_off(const char* name, bool Settings::* m) { return Key{name, m}; }
// The fill version's key: 0/1 text read and written by fill_rule_from_text and
// fill_rule_text (core/fill_rule.h).
Key fill_version(const char* name, FillDeadlineRule Settings::* m) { return Key{name, m}; }
Key number(const char* name, int Settings::* m, int lo, int hi) { return Key{name, m, lo, hi}; }
// The score range's mode's key: a whole number pulled onto its range, then
// read and written through app/depth_mode_int.h.
Key mode_number(const char* name, DepthMode Settings::* m, int lo, int hi) {
    return Key{name, m, lo, hi};
}
Key game_number(const char* name, int Settings::* m, int GameRules::* lo, int GameRules::* hi) {
    Key k{name, m};
    k.game_lo = lo;
    k.game_hi = hi;
    return k;
}
Key word(const char* name, std::string Settings::* m) { return Key{name, m}; }
Key difficulty_word(const char* name, std::string Settings::* m) {
    Key k{name, m};
    k.difficulty = true;
    return k;
}
Key free_text(const char* name, std::string Settings::* m) {
    Key k{name, m};
    k.free_text = true;
    return k;
}
Key free_text_list(const char* name, std::vector<std::string> Settings::* m) {
    Key k{name, m};
    k.free_text = true;
    return k;
}
// A key only a fill rule reads. kRetiredSettingsKeys names it for the same
// games, so their files drop a line an earlier save wrote.
Key only_with_early_fill(Key k) {
    k.left_out_of = &without_early_fill;
    return k;
}

// In the order save_file writes them. Each key's default is the file's
// mode's Settings::defaults; the boxes and clamp take their ranges from here.
const std::vector<Key>& keys() {
    static const std::vector<Key> k = {
        on_off("is_rescan", &Settings::is_rescan),
        difficulty_word("view_difficulty", &Settings::view_difficulty),
        on_off("view_prodrums", &Settings::view_prodrums),
        on_off("view_bass2x", &Settings::view_bass2x),
        on_off("view_noteshuffle", &Settings::view_noteshuffle),
        // Below 0 the search crashes (finding 311).
        number("depth_value", &Settings::depth_value, 0, kNoCeiling),
        // A switch: 0 is scores, 1 is points.
        mode_number("depth_mode", &Settings::depth_mode, 0, 1),
        on_off("mslimit_enabled", &Settings::mslimit_enabled),
        number("mslimit_value", &Settings::mslimit_value, -kWindowMs, kWindowMs),
        on_off("safe_paths", &Settings::safe_paths),
        on_off("backendlimit_enabled", &Settings::backendlimit_enabled),
        number("backendlimit_value", &Settings::backendlimit_value, 0, kWindowMs),
        number("preview_volume", &Settings::preview_volume, 0, 100),
        // The smallest cap is 1 bar: it can never activate SP, but it stays
        // allowed as a what-if (D51 Q16).
        number("sp_cap", &Settings::sp_cap, 1, kNoCeiling),
        only_with_early_fill(fill_version(kLegacyFillsKey, &Settings::fill_rule)),
        only_with_early_fill(number(kEarlyFillWindowKey, &Settings::early_fill_window_ms, 0,
                                    kMaxEarlyFillWindowMs)),
        // The game's own speed limits (TM-34).
        game_number("speed_percent", &Settings::speed_percent, &GameRules::min_speed_percent,
                    &GameRules::max_speed_percent),
        on_off("auto_open_report", &Settings::auto_open_report),
        free_text("dm_last_user", &Settings::dm_last_user),
        free_text("export_folder", &Settings::export_folder),
        word("skipped_update_version", &Settings::skipped_update_version),
        word("last_run_version", &Settings::last_run_version),
        free_text_list("chartfolder", &Settings::chartfolders),
    };
    return k;
}

// `value` on k's range for `mode`, at its nearest edge when outside it.
int pull_into_range(const Key& k, int value, GameMode mode) {
    if (k.game_lo) {
        const GameRules& rules = game_rules(mode);
        return std::clamp(value, rules.*k.game_lo, rules.*k.game_hi);
    }
    return std::clamp(value, k.lo, k.hi);
}

// The names of `mode`'s offered_difficulties, as a refused view_difficulty
// line lists them: "Expert, Hard, Medium or Easy" for Clone Hero.
std::string difficulty_names(GameMode mode) {
    const std::vector<Difficulty>& list = offered_difficulties(mode);
    std::string out;
    const size_t n = list.size();
    for (size_t i = 0; i < n; ++i) {
        if (i > 0) out += i + 1 == n ? " or " : ", ";
        out += difficulty_name(list[i]);
    }
    return out;
}

// Sets k's field of `s` from one line of `mode`'s file at `path`, or throws
// SettingsFileError naming the line.
void read_value(const std::string& path, const Key& k, const IniPair& line, GameMode mode,
                Settings& s) {
    auto refuse = [&](std::string_view want) {
        throw SettingsFileError(ini_bad_value_text(path, line.key, line.value, want));
    };
    if (auto b = std::get_if<bool Settings::*>(&k.member)) {
        const std::optional<bool> on = parse_bool(line.value);
        if (!on) refuse("0 or 1");
        s.**b = *on;
    } else if (auto r = std::get_if<FillDeadlineRule Settings::*>(&k.member)) {
        const std::optional<FillDeadlineRule> rule = fill_rule_from_text(line.value);
        if (!rule) refuse("0 or 1");
        s.**r = *rule;
    } else if (auto n = std::get_if<int Settings::*>(&k.member)) {
        const std::optional<int> whole = parse_whole_number(line.value);
        if (!whole) refuse(kWantWholeNumber);
        s.**n = pull_into_range(k, *whole, mode);
    } else if (auto depth = std::get_if<DepthMode Settings::*>(&k.member)) {
        const std::optional<int> whole = parse_whole_number(line.value);
        if (!whole) refuse(kWantWholeNumber);
        s.**depth = depth_mode_from_int(pull_into_range(k, *whole, mode));
    } else if (auto t = std::get_if<std::string Settings::*>(&k.member)) {
        if (k.difficulty) {
            // What the app carries is one of the real names, whatever the
            // file's case.
            const std::optional<Difficulty> d =
                difficulty_from_name(line.value, offered_difficulties(mode));
            if (!d) refuse(difficulty_names(mode));
            s.**t = difficulty_name(*d);
        } else {
            s.**t = k.free_text ? line.whole_value : line.value;
        }
    } else {
        auto list = std::get<std::vector<std::string> Settings::*>(k.member);
        (s.*list).push_back(k.free_text ? line.whole_value : line.value);
    }
}

}  // namespace

Settings Settings::load_file(const std::string& path) { return load_file(path, game_mode()); }

Settings Settings::load_file(const std::string& path, GameMode mode) {
    Settings s = defaults(mode);
    std::ifstream f(os_path(path));
    if (!f) return s;  // defaults

    std::string line;
    while (std::getline(f, line)) {
        const std::optional<IniPair> kv = split_ini_line(line);
        if (!kv) {
            // A blank or comment-only line is fine; any other line needs an =.
            const std::string_view text = ini_line_text(line);
            if (text.empty()) continue;
            throw SettingsFileError(ini_not_key_value_text(path, text));
        }
        const Key* key = nullptr;
        for (const Key& k : keys())
            if (kv->key == k.name && k.belongs_to(mode)) key = &k;
        // A live key wins, so a name brought back is never skipped.
        if (!key && is_retired_key(kRetiredSettingsKeys, kv->key, mode)) continue;
        if (!key) throw SettingsFileError(ini_unknown_key_text(path, kv->key));
        read_value(path, *key, *kv, mode, s);
    }
    return s;
}

bool Settings::save() const { return save_file(ini_path()); }

bool Settings::save_file(const std::string& path) const { return save_file(path, game_mode()); }

bool Settings::save_file(const std::string& path, GameMode mode) const {
    // Built in memory, then saved through write_file_replacing (D114 item 20),
    // so a stopped write leaves the old file whole. The file keeps Windows
    // CRLF line ends (D114 item 28).
    std::ostringstream f;
    for (const Key& k : keys()) {
        if (!k.belongs_to(mode)) continue;
        if (auto b = std::get_if<bool Settings::*>(&k.member)) {
            f << k.name << "=" << (this->**b ? 1 : 0) << "\n";
        } else if (auto r = std::get_if<FillDeadlineRule Settings::*>(&k.member)) {
            f << k.name << "=" << fill_rule_text(this->**r) << "\n";
        } else if (auto n = std::get_if<int Settings::*>(&k.member)) {
            f << k.name << "=" << this->**n << "\n";
        } else if (auto d = std::get_if<DepthMode Settings::*>(&k.member)) {
            f << k.name << "=" << depth_mode_int(this->**d) << "\n";
        } else if (auto t = std::get_if<std::string Settings::*>(&k.member)) {
            // An empty text is left out, so it loads as its default.
            if (!(this->**t).empty()) f << k.name << "=" << this->**t << "\n";
        } else {
            for (const std::string& item : this->*std::get<std::vector<std::string> Settings::*>(k.member))
                f << k.name << "=" << item << "\n";
        }
    }
    return write_file_replacing(std::filesystem::u8path(path), f.str(), LineEnds::Crlf);
}

int Settings::clamp(int Settings::* field, int value) { return clamp(field, value, game_mode()); }

int Settings::clamp(int Settings::* field, int value, GameMode mode) {
    for (const Key& k : keys()) {
        auto n = std::get_if<int Settings::*>(&k.member);
        if (n && *n == field) return pull_into_range(k, value, mode);
    }
    return value;  // not a number setting: every int field is in the table
}

DepthMode Settings::search_depth_mode() const { return depth_mode; }

float Settings::volume_gain(int percent) {
    return static_cast<float>(clamp(&Settings::preview_volume, percent)) / 100.0f;
}

Difficulty Settings::difficulty() const { return difficulty(game_mode()); }

Difficulty Settings::difficulty(GameMode mode) const {
    return difficulty_from_name(view_difficulty, offered_difficulties(mode))
        .value_or(default_difficulty(mode));
}

// 2x Bass applies at every difficulty, as Clone Hero's Double Kick modifier
// does (D20; its only gate, 0x20D32B7, has no difficulty check). Each
// difficulty has its own 2x kicks; the box decides whether they are read.
bool Settings::effective_bass2x() const { return view_bass2x; }

// These words are stored with every result (chartmode_key), so a new spelling
// would no longer find the results already in the store.
const char* drums_name(bool prodrums) { return prodrums ? "Pro Drums" : "Drums"; }

std::string chartmode_key(const ChartReading& reading, const GameRules& rules) {
    const std::string prodrums = drums_name(reading.prodrums);
    std::string key = std::string(difficulty_name(reading.difficulty)) + " " + prodrums;
    // A game that offers no 2x Bass or Note Shuffle choice files its results
    // under the difficulty and the drums word alone, so a choice it does not
    // offer never reaches its results' names.
    if (!rules.chart_modifier_rows) return key;
    // These words are stored with every result, so a new spelling would no
    // longer find the results already in the store.
    key += reading.bass2x ? ", 2x Bass" : ", 1x Bass";
    // Only an ending, so a key stored before Note Shuffle existed still names
    // the unshuffled result (D104).
    if (reading.noteshuffle) key += ", Note Shuffle";
    return key;
}

ChartReading Settings::reading() const { return reading(game_mode()); }

ChartReading Settings::reading(GameMode mode) const {
    // The difficulty comes from difficulty(), so an uncleaned view_difficulty
    // ("easy", "Legendary") still names a real difficulty (finding 134).
    return ChartReading{difficulty(mode), view_prodrums, effective_bass2x(), view_noteshuffle,
                        speed_percent};
}

Settings Settings::with_reading(const ChartReading& r) const {
    Settings out = *this;
    out.view_difficulty = difficulty_name(r.difficulty);
    out.view_prodrums = r.prodrums;
    out.view_bass2x = r.bass2x;
    out.view_noteshuffle = r.noteshuffle;
    out.speed_percent = r.speed_percent;
    return out;
}

std::string Settings::chartmode_key() const { return chartmode_key(game_mode()); }

std::string Settings::chartmode_key(GameMode mode) const {
    return app::chartmode_key(reading(mode), game_rules(mode));
}

Settings Settings::with_analysis_defaults() const {
    const Settings d = defaults(game_mode());
    Settings out = *this;
    for (const AnalysisField& f : kAnalysisFields)
        std::visit([&](auto member) { out.*member = d.*member; }, f.member);
    return out;
}

std::vector<AnalysisSetting> Settings::analysis_changes() const {
    const Settings d = defaults(game_mode());
    std::vector<AnalysisSetting> out;
    for (const AnalysisField& f : kAnalysisFields) {
        const bool differs =
            std::visit([&](auto member) { return this->*member != d.*member; }, f.member);
        if (differs && std::find(out.begin(), out.end(), f.setting) == out.end())
            out.push_back(f.setting);
    }
    return out;
}

std::optional<Settings> Settings::with_chartmode(const std::string& chartmode) const {
    // Only Clone Hero results are read back this way (config.h), so the keys
    // tried are Clone Hero's.
    const GameRules& clone_hero = game_rules(GameMode::CloneHero);
    for (Difficulty d : kAllDifficulties) {
        for (bool prodrums : {true, false}) {
            for (bool bass2x : {true, false}) {
                for (bool noteshuffle : {false, true}) {
                    // Spelled by app::chartmode_key, as every other reader
                    // spells it, and written back through with_reading. The
                    // speed is no part of the chart mode, so it is this
                    // reading's own, kept.
                    const ChartReading r{d, prodrums, bass2x, noteshuffle, speed_percent};
                    if (app::chartmode_key(r, clone_hero) == chartmode) return with_reading(r);
                }
            }
        }
    }
    return std::nullopt;
}

Settings Settings::with_known_chartmode(const std::string& chartmode) const {
    std::optional<Settings> mode = with_chartmode(chartmode);
    if (!mode)
        throw std::runtime_error("No analysis settings give the chart mode \"" + chartmode + "\".");
    return std::move(*mode);
}

AnalysisSettings Settings::to_analysis_settings() const {
    return to_analysis_settings(game_mode());
}

AnalysisSettings Settings::to_analysis_settings(GameMode mode) const {
    AnalysisSettings s;
    s.reading() = reading(mode);
    s.depth_mode = search_depth_mode();
    s.depth_value = depth_value;
    s.ms_filter = mslimit_enabled ? std::optional<double>(mslimit_value) : std::nullopt;
    s.safe_paths = safe_paths;
    s.sp_cap = sp_cap;
    s.fill_rule = fill_rule;
    s.early_fill_window_ms = early_fill_window_ms;
    s.rules = rules;
    return s;
}

std::optional<double> Settings::backend_limit() const {
    // No sign flip: load_file and the box keep the value at 0 or above
    // (finding 31), so the shown value is the window the tables use.
    return backendlimit_enabled ? std::optional<double>(backendlimit_value) : std::nullopt;
}

store::CapQuery Settings::cap_query() const {
    return store::CapQuery::at(sp_cap);
}

store::Lens Settings::lens() const {
    return store::Lens::from(
        mslimit_enabled ? std::optional<int>(mslimit_value) : std::nullopt,
        // The unit the search runs with (search_depth_mode), as the store's
        // integer (concept audit M14).
        depth_mode_int(search_depth_mode()), depth_value, fill_rule,
        early_fill_window_ms, speed_percent, safe_paths);
}

store::Profile Settings::profile() const { return profile(game_mode()); }

store::Profile Settings::profile(GameMode mode) const { return join_profile(*this, mode); }

store::Profile join_profile(const Settings& settings, GameMode mode) {
    return {settings.chartmode_key(mode), settings.cap_query(), settings.lens()};
}

// The two variants change one setting on a copy and ask profile() again, so
// cap_query() and lens() (and through it Lens::from) stay the only encoders.
store::Profile Settings::profile_at_clone_hero_cap() const {
    Settings at_cap = *this;
    at_cap.sp_cap = kCloneHeroSpCap;
    // The leaderboard report compares with the default-speed result at any
    // speed setting; a score at another speed has its own status
    // (net::is_base_speed).
    at_cap.speed_percent = kNormalSpeedPercent;
    return at_cap.profile();
}

store::Profile Settings::profile_with_fills(FillDeadlineRule rule) const {
    Settings with_rule = *this;
    with_rule.fill_rule = rule;
    return with_rule.profile();
}

BatchRun Settings::batch_run() const { return BatchRun{profile(), to_analysis_settings()}; }

std::string bars_text(int bars) { return counted(bars, "bar", "bars"); }

const char* game_name(GameMode game) { return game_rules(game).game_name; }

std::string cap_name(GameMode game) { return power_short(game) + " cap"; }

bool without_early_fill(GameMode mode) { return !has_early_fill(game_rules(mode)); }

std::string legacy_fills_flag_error(GameMode game) {
    if (!without_early_fill(game)) return {};
    return std::string(kLegacyFillsFlag) + " does nothing in " + game_name(game) + ": it has no fill rule.";
}

std::string cap_value_text(int sp_cap, GameMode game) {
    return bars_text(sp_cap) +
           (is_clone_hero_cap(sp_cap) ? " (" + std::string(game_name(game)) + "'s rule)" : " (a what-if)");
}

std::string score_range_text(DepthMode depth_mode, int depth_value) {
    return depth_mode == DepthMode::Points ? counted(depth_value, "point", "points")
                                           : counted(depth_value, "score", "scores");
}

SettingsText describe_settings(const AnalysisSettings& settings) {
    SettingsText text;
    text.depth = score_range_text(settings.depth_mode, settings.depth_value);
    text.cap = bars_text(settings.sp_cap);
    text.timing = settings.ms_filter ? format_ms_whole(*settings.ms_filter) : std::string("off");
    text.early_fill = format_ms_whole(settings.early_fill_window_ms);
    text.speed = std::to_string(settings.reading().speed_percent) + "%";
    text.safe_paths = settings.safe_paths ? "on" : "off";
    return text;
}

}  // namespace hydra::app
