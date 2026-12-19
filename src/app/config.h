// Persisted user settings + user file locations, shared by the GUI
// shells and the command-line tools. Kept apart from ui/app_state so a console
// exe can read the same INI the app writes.
//

#ifndef HYDRA_APP_CONFIG_H
#define HYDRA_APP_CONFIG_H

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "app/analysis.h"
#include "search/engine.h"  // DepthMode
#include "search/graph.h"   // fill_rule_name
#include "core/app_version.h"
#include "core/error_kind.h"
#include "core/fill_rule.h"  // FillDeadlineRule
#include "core/game_rules.h"
#include "core/rules.h"
#include "store/record_store.h"

namespace hydra::app {

// Directory containing the running executable (UTF-8): the exe path's
// parent_folder, or "." in the impossible case of a path with no folder.
// User files live here.
std::string exe_dir();

// Whether the running exe is the one Hydra's installer put in place: the one
// rule for "is this the installed exe" (D259 call 14). Only the installed exe
// checks for updates, so a dev build, a worktree build, the test runner or a
// copy of the exe elsewhere never does.
bool installed_by_setup();

// Hydra's installer AppId, without its braces. installed_by_setup opens the
// uninstall key Inno Setup names after it. installer/hydra.iss types the same
// ID as its AppId, and tests/test_installer_app_id.cpp fails when the two
// differ.
extern const wchar_t kInstallerAppId[];

// Test seam: true or false makes installed_by_setup answer that; empty puts
// the registry check back. Tests set it through ScopedHook.
void set_installed_for_test(std::optional<bool> installed);

// The app's fonts and icons: the "resource" folder beside the exe (the build
// copies resource/ there; see CMakeLists.txt).
std::string resource_dir();

// Which game the app paths. Each mode has its own database and its own
// settings file, so a result or a setting saved in one never reaches the
// other.
enum class GameMode { CloneHero, StageTour };

// The game's rules a mode analyzes under (core/game_rules.h).
const GameRules& game_rules(GameMode mode);

// The other game: the mode the window does not have open. The startup scan of
// the other library (AppState::start_other_library_scan) asks it.
GameMode other_game(GameMode mode);

// The difficulties a mode's settings offer, in the order the Analysis
// settings panel lists them. The mode's game names its list
// (GameRules::difficulty_list); the lists themselves are in parse/song.h.
// The mode's settings file takes only these names.
const std::vector<Difficulty>& offered_difficulties(GameMode mode);

// The difficulty a mode's fresh settings start on. The mode's game names it
// (GameRules::default_difficulty); this is that field's one reader.
// Settings::defaults starts on it, and Settings::difficulty falls back to it.
Difficulty default_difficulty(GameMode mode);

// The open mode: Clone Hero until set_game_mode says otherwise. Nothing here
// saves it; the app keeps which mode it opens in. Every function in this
// file that takes no mode and reads a mode's file or limits reads this one,
// and so do the database sentences (app/user_messages.cpp). Safe to read from
// any thread.
void set_game_mode(GameMode mode);
GameMode game_mode();

// Clone Hero's settings file's name, beside the exe.
inline constexpr std::string_view kSettingsFileName = "hydra_settings.ini";

// Each mode's database and settings file names, beside the exe.
std::string_view database_file_name(GameMode mode);
std::string_view settings_file_name(GameMode mode);

// The results a store for the mode holds, so which results stamp it writes
// and reads (store::StoreResults). Every store the app opens takes it from
// here. Nothing about the game's install goes into it.
store::StoreResults store_results(GameMode mode);

// The user's database and settings file, next to the exe
// (database_file_name / settings_file_name), or the mode's PathOverrides
// path when one is set. The forms with no mode are the open mode's.
std::string db_path();
std::string ini_path();
std::string db_path(GameMode mode);
std::string ini_path(GameMode mode);

// The folder that holds Hydra's stored Stage Tour charts
// (app/stagetour_chart_store.h): a folder of this name in the folder that
// holds Stage Tour's database, db_path(GameMode::StageTour), so it moves with
// that database, a harness's override included. The one place the folder's
// name and place are written. Nothing is read or made.
inline constexpr std::string_view kStageTourChartFolderName = "hydra_stagetour_charts";
std::string stage_tour_chart_folder();

// A line of hydra_settings.ini that can't be read. Its text comes from
// app/ini_errors.h, the wording hydra_rules.ini's errors share; its kind is
// SettingsFile.
struct SettingsFileError : KindedError {
    explicit SettingsFileError(const std::string& what)
        : KindedError(ErrorKind::SettingsFile, what) {}
};

// The command-line switch that runs a tool under Clone Hero 1.0's fill rule.
// Every tool that takes it compares against this one spelling.
inline constexpr std::string_view kLegacyFillsFlag = "--legacy-fills";

// The one line a tool prints when given kLegacyFillsFlag for `game`, a game
// with no fill rule (has_early_fill, core/model.h), and so refuses the run
// before it opens anything. Empty for a game that takes the flag.
std::string legacy_fills_flag_error(GameMode game);

// Whether `mode`'s game has no early fill (has_early_fill, core/model.h). Its
// settings file neither takes nor writes the two fill settings, which only a
// fill rule reads.
bool without_early_fill(GameMode mode);

// The two fill settings' keys in hydra_settings.ini: Settings::fill_rule
// and Settings::early_fill_window_ms. The key table in config.cpp and
// kRetiredSettingsKeys both name them.
inline constexpr char kLegacyFillsKey[] = "legacy_fills";
inline constexpr char kEarlyFillWindowKey[] = "early_fill_window_ms";

// A key a released Hydra stopped reading. A file that still sets one keeps
// loading, its value is ignored, and the next save leaves it out (D270 call
// 7). Each file reader keeps its own list:
// kRetiredSettingsKeys below for hydra_settings.ini, and kRetiredRulesKeys in
// app/rules_file.cpp for hydra_rules.ini.
struct RetiredKey {
    std::string_view name;
    std::string_view retired_in;  // the first release that no longer read it
    // The games whose file no longer takes it; null for every game.
    bool (*retired_for)(GameMode) = nullptr;
};

// Whether `key` is on a reader's retired list for `game`'s file. A reader
// whose file belongs to no game names none, and then only a key retired in
// every game counts.
template <size_t N>
constexpr bool is_retired_key(const RetiredKey (&list)[N], std::string_view key,
                              std::optional<GameMode> game = std::nullopt) {
    for (const RetiredKey& r : list)
        if (r.name == key && (!r.retired_for || (game && r.retired_for(*game)))) return true;
    return false;
}

// Whether `mode` is Stage Tour: the path overrides and a key only Stage
// Tour's file took ask it.
constexpr bool is_stage_tour(GameMode mode) { return mode == GameMode::StageTour; }

// hydra_settings.ini's retired keys: Settings::load_file skips them, and
// refuses any other key no setting has.
inline constexpr RetiredKey kRetiredSettingsKeys[] = {
    {"sp_cap_enabled", "1.6.0"},  // replaced by sp_cap
    {"sp_cap_value", "1.6.0"},    // replaced by sp_cap
    {"check_updates", "2.12.0"},      // every installed start checks (D260)
    {"last_update_check", "2.12.0"},  // every installed start checks (D260)
    {"hit_window_ms", "2.14.0"},      // one fixed timing step, kTimingStepMs (D270 call 8)
    // Live in a game with an early fill (the key table in config.cpp), so a
    // game with none drops the lines its earlier saves wrote.
    {kLegacyFillsKey, "3.5.2", &without_early_fill},
    {kEarlyFillWindowKey, "3.5.2", &without_early_fill},
    // Hydra finds Stage Tour only through Steam's library list.
    {"stage_tour_folder", "3.5.2", &is_stage_tour},
};

// Opens the store at `db`. `rules` gates Ready: a row analyzed
// under other rules reads Stale. The open mode's game picks the results it
// holds (store_results).
std::unique_ptr<store::RecordStore> open_store(
    const std::string& db, core::RulesStamp rules = core::default_stamp());

// The Preview's authored highway art (exe_dir()\assets\preview by default).
std::string asset_dir();

// Process-wide overrides for the three locations above. Empty = default.
// Set once at startup by harnesses that must run the real app code on scratch
// files (the GUI test runner, docs/agents/ui-testing.md); the app never sets
// them.
// db_path and ini_path are Clone Hero's; Stage Tour's are their own, so a
// harness that sets only Clone Hero's and opens Stage Tour reaches the
// Stage Tour files beside the exe.
struct PathOverrides {
    std::string db_path;
    std::string ini_path;
    std::string asset_dir;
    std::string rules_path;  // hydra_rules.ini (app/rules_file.h)
    std::string stagetour_db_path;
    std::string stagetour_ini_path;
    // A Stage Tour install folder searched in place of the one Steam's
    // library list names. app::find_stage_tour_install is its one reader.
    std::string stagetour_install_folder;
};
void set_path_overrides(PathOverrides overrides);
const PathOverrides& path_overrides();

// ChartReading (the four choices that pick a chart's notes) lives in
// parse/chart_reading.h, beside the parser's loaders that take it.
// Settings::reading() and Settings::with_reading read it off and write it onto
// the settings.

// The stored chart mode a reading is filed under in a game with `rules`:
// "Expert Pro Drums, 2x Bass". With Note Shuffle on it gains an ending
// (D104); with it off it has none. A game whose rules offer no 2x Bass or
// Note Shuffle choice (GameRules::chart_modifier_rows) names neither, so a
// reading that differs only in those two gets the same key there.
std::string chartmode_key(const ChartReading& reading, const GameRules& rules);

// The instrument a reading plays, in the words chartmode_key stores and the
// Stage Tour Stars tab prints: "Pro Drums" with Pro Drums on, "Drums" with it
// off. The one place both are spelled.
const char* drums_name(bool prodrums);

// The settings the Analysis settings panel shows, in the panel's order.
// kAnalysisFields says which Settings fields make up each one.
enum class AnalysisSetting {
    Difficulty,
    ProDrums,
    Bass2x,
    NoteShuffle,
    SpCap,
    Fills,
    EarlyFillWindow,
    SongSpeed,
    ScoreRange,
    PathLimit,
    SafePaths
};

// The part of a stored result's key an analysis field is filed under:
// Settings::chartmode_key(), cap_query() or lens().
enum class KeyPart { ChartMode, Cap, Lens };

// Persisted user settings. The app loads them once at startup, and AppState's
// commit_settings and flush_settings write them back (ui/app_state.h says
// when).
struct Settings {
    std::vector<std::string> chartfolders;
    bool is_rescan = false;

    // A mode's own starting difficulty is the one Settings::defaults sets.
    std::string view_difficulty = "Expert";
    bool view_prodrums = true;
    bool view_bass2x = true;
    // Score the chart as Note Shuffle rearranges it (D104), in the game
    // version note_shuffle_version_text names. Off by default. Part of a
    // result's key through chartmode_key(), like Pro Drums and 2x Bass, in a
    // game that offers it. INI line:
    // view_noteshuffle=0.
    bool view_noteshuffle = false;

    int depth_value = kDefaultDepthValue;
    // The score range's mode. The settings file, the panel's combo and the
    // store's lens hold it as an integer; app/depth_mode_int.h is the one
    // crossing.
    DepthMode depth_mode = DepthMode::Scores;

    bool mslimit_enabled = true;
    int mslimit_value = 10;

    // The "Safe paths" option. It rides SearchSettings::safe_paths into the
    // main search, which says which paths it drops. Its own switch: it reads
    // nothing of the Path limit above, and the Path limit reads nothing of
    // it. On by default; a file saved by an earlier release that started it
    // off gets it turned on once (turn_safe_paths_on_once). Part of a
    // result's key through lens(). INI line: safe_paths=1.
    bool safe_paths = true;

    // The backend tables' display window: when enabled, only backend rows
    // within +/- this many ms are shown (squeezed-out rows always show).
    // Display-layer only: it never reaches the search, so changing it never
    // invalidates stored records.
    bool backendlimit_enabled = false;
    int backendlimit_value = 50;

    // Preview playback volume in percent. A summed multi-stem mix at 100 % is
    // loud and clips, so the default sits well below it.
    int preview_volume = 40;

    // The Star Power meter ceiling in bars, at least 1. 4 is Clone Hero's
    // rule (the default); other values are what-ifs. INI line: sp_cap=4.
    // The keys it replaced are in kRetiredSettingsKeys.
    int sp_cap = kCloneHeroSpCap;

    // The fill version (FillDeadlineRule, core/fill_rule.h). 1.1 by default:
    // it is the game people play now. Part of a result's key, like the SP cap.
    // Its INI line is kLegacyFillsKey with fill_rule_text's value. A tool that
    // takes its own kLegacyFillsFlag ignores it: see load_for_command_line.
    // (The path report follows it, docs/adr/0010.)
    FillDeadlineRule fill_rule = FillDeadlineRule::Ch11;

    // The early-fill window in whole ms, on both sides of a fill's deadline
    // (the early-fill rule in core/model.h). Its default is
    // kDefaultEarlyFillWindowMs and its range is the key table's in
    // config.cpp. Part of a result's key, like the fill rule. INI line:
    // early_fill_window_ms=60.
    int early_fill_window_ms = static_cast<int>(kDefaultEarlyFillWindowMs);

    // The song speed in whole percent, as the game's speed setting holds it
    // (kNormalSpeedPercent in core/model.h; the key table in config.cpp holds
    // it to the game's limits, GameRules). It rides the chart reading (reading()) into
    // the parsers, and is part of a result's key through lens(). INI line:
    // speed_percent=100.
    int speed_percent = kNormalSpeedPercent;

    // Open the batch's path report window as soon as Hydra builds it. It
    // covers only the path report, not the leaderboard comparison (D103 item
    // 13): AppState::collect_path_report is its one reader. Off by default
    // (the finished strip offers an "Open report" button).
    bool auto_open_report = false;

    // The dmleaderboards user (Discord ID) last compared against, so the
    // "Compare dmleaderboards user" picker can pre-select it. Empty = none yet.
    std::string dm_last_user;

    // The folder the last "Export to Excel..." saved into, where the next
    // export's save dialog opens. Empty until the first export.
    std::string export_folder;

    // The updater's two keys (D259 and D260 in
    // docs/audit/2026-10-03-fix-decisions.md). Neither is part of a result's
    // profile, so "Reset to defaults" leaves them alone.
    // The release version "Skip this version" hid, as version_text writes it;
    // empty when none.
    std::string skipped_update_version;
    // The version the last start ran, as version_text writes it; empty before
    // the first start that wrote it.
    std::string last_run_version;

    // The rules this process runs under, loaded from hydra_rules.ini at
    // startup. Never written to hydra_settings.ini: the rules file is the
    // user's to edit, the app only reads it.
    core::Rules rules = core::default_rules();

    // The settings `mode` starts on: a default-constructed Settings with the
    // mode's own default_difficulty. A missing file loads these, and the
    // reset and analysis_changes compare against the open mode's. Read a
    // mode's defaults here, never from a default-constructed Settings.
    static Settings defaults(GameMode mode);

    static Settings load();
    // The settings a command-line run works under: load()'s, except the fill
    // rule, which comes from the run's own kLegacyFillsFlag and never from
    // the app's kLegacyFillsName setting. So a run means the same thing whatever
    // the app was left on. The tools with that flag reach it through
    // load_tool_settings.
    static Settings load_for_command_line(FillDeadlineRule run_rule);
    // False when the INI can't be written (the GUI surfaces this; the CLIs
    // never call save()).
    bool save() const;

    // Explicit-path forms, so tests can round-trip through a temp file
    // without touching the real INI. load/save delegate here. A missing file
    // loads the mode's defaults (defaults). A line the file can't hold throws
    // SettingsFileError naming the file, the key and the value (D270 call 4);
    // a retired key (kRetiredSettingsKeys) is skipped. `mode` is the game
    // whose file it is: its limits hold the numbers (clamp), its difficulties
    // (offered_difficulties) are the ones the file takes, and a key that
    // belongs to the other game's file is refused or left out as unknown.
    // With no mode, the open mode's.
    static Settings load_file(const std::string& path);
    static Settings load_file(const std::string& path, GameMode mode);
    bool save_file(const std::string& path) const;
    bool save_file(const std::string& path, GameMode mode) const;

    // A number setting pulled into its allowed range: the one the key table
    // in config.cpp keeps, which its box reads too. A value outside the range
    // lands on the nearest edge (D51 Q14, D270 calls 1 and 2). Name the
    // setting by its field: clamp(&Settings::mslimit_value, 900) is 500.
    // A range that is a game's own (the song speed) is `mode`'s, read from
    // game_rules; with no mode, the open mode's. load_file runs every
    // whole-number setting through here.
    static int clamp(int Settings::* field, int value);
    static int clamp(int Settings::* field, int value, GameMode mode);

    // The mode the search runs with. Every reader of the mode as a search
    // setting asks here.
    DepthMode search_depth_mode() const;

    // A Preview volume percent as a playback gain, clamped first like the
    // preview_volume key in config.cpp. The one percent-to-gain rule.
    static float volume_gain(int percent);

    // view_difficulty as the parsers' enum, among `mode`'s
    // offered_difficulties. The name matches in any case ("hard" reads as
    // Hard). An unrecognized string, which only a caller setting the field
    // can leave (load_file refuses one), reads as `mode`'s
    // default_difficulty. With no mode, the open mode's.
    // chartmode_key() names the difficulty through here, so a junk word never
    // reaches a key.
    Difficulty difficulty() const;
    Difficulty difficulty(GameMode mode) const;

    // Whether an analysis, the Preview and a record's key read 2x kicks: the
    // 2x Bass box, at every difficulty (D20). Callers ask here rather than
    // reading view_bass2x, so the rule has one owner.
    bool effective_bass2x() const;

    // The chart reading these settings ask for in `mode`: difficulty(mode),
    // view_prodrums, effective_bass2x(), view_noteshuffle and speed_percent
    // (ChartReading). With no mode, the open mode's.
    ChartReading reading() const;
    ChartReading reading(GameMode mode) const;

    // These settings with the view fields set to ask for `reading`, the rest
    // kept as they are; reading() of the result gives `reading` back. The one
    // place a whole reading is written onto the settings.
    Settings with_reading(const ChartReading& reading) const;

    // app::chartmode_key of reading(mode), under `mode`'s game_rules. With no
    // mode, the open mode's.
    std::string chartmode_key() const;
    std::string chartmode_key(GameMode mode) const;

    // These settings with the Difficulty, Pro Drums, 2x Bass and Note Shuffle
    // choices that make chartmode_key() spell `chartmode` in Clone Hero, the
    // rest (the song speed among them) kept as they are. Only Clone Hero
    // results are read back this way (the leaderboard compare), so the keys
    // tried are Clone Hero's whatever mode is open. When several choices
    // spell it, the first one this function tries wins. nullopt when no
    // choice spells it.
    std::optional<Settings> with_chartmode(const std::string& chartmode) const;

    // with_chartmode for a caller that cannot go on without the mode: throws
    // std::runtime_error, naming the text, when no choice spells it.
    Settings with_known_chartmode(const std::string& chartmode) const;

    // These settings with every field in kAnalysisFields put back to the open
    // mode's defaults (defaults); the rest (folders, volume, rules) are
    // kept. The panel's "Reset to defaults" button applies it.
    Settings with_analysis_defaults() const;

    // The panel settings with a field in kAnalysisFields that differs from
    // the open mode's defaults (defaults), each once, in the panel's order: what
    // with_analysis_defaults would undo. The settings button's summary words
    // these, so it only names what a reset undoes.
    std::vector<AnalysisSetting> analysis_changes() const;

    // The search settings these settings ask for in `mode`, whose reading is
    // reading(mode). With no mode, the open mode's.
    AnalysisSettings to_analysis_settings() const;
    AnalysisSettings to_analysis_settings(GameMode mode) const;

    // The backend display window as the view-model wants it: the value when
    // the limit is on, nullopt (show every stored row) when off.
    std::optional<double> backend_limit() const;

    // Which stored record the current SP cap asks for (store::CapQuery).
    store::CapQuery cap_query() const;

    // The rest of the settings a stored result is keyed by: the ms limit, the
    // score range, the fill rule, the early-fill window, the song speed and
    // Safe paths, in the store's canonical form.
    store::Lens lens() const;

    // The profile a chart is analyzed and filed under with these settings in
    // `mode`: the chartmode (chartmode_key(mode)), the SP cap and the lens.
    // With no mode, the open mode's. Callers ask here, or through the named
    // variants below, which start from it.
    store::Profile profile() const;
    store::Profile profile(GameMode mode) const;

    // profile() at Clone Hero's own SP cap (kCloneHeroSpCap) and the default
    // song speed (kNormalSpeedPercent), whatever cap and speed these
    // settings hold: the profile the leaderboard comparison reads.
    store::Profile profile_at_clone_hero_cap() const;

    // profile() with its lens's fill rule set to `rule`, the rest kept: the
    // fill comparison reads one profile per rule.
    store::Profile profile_with_fills(FillDeadlineRule rule) const;

    // Everything a batch run under these settings needs: profile(), which its
    // records are filed under, and the search settings. Both come from this
    // one Settings, so they cannot disagree.
    BatchRun batch_run() const;
};

// How a command-line tool loads its settings: Settings::load_for_command_line
// when the tool has a fill-rule flag of its own (`run_rule`, the rule its
// kLegacyFillsFlag names), else
// Settings::load. On success it fills `out` and returns 0. A refused file
// prints ini_file_tool_text (app/user_messages.h) on stderr and returns the
// tool's exit code, before the tool opens anything (D270 call 4). It is the
// settings file's twin of load_tool_rules (app/rules_file.h). The app does not
// call this: it keeps running on the defaults instead (AppState::settings_error).
int load_tool_settings(Settings& out, std::optional<FillDeadlineRule> run_rule);

// The last release that started Safe paths off. Every save writes the
// safe_paths line, so a file that release or an earlier one saved holds
// "off" whether or not the user chose it.
inline constexpr core::AppVersion kLastSafePathsOffRelease{3, 5, 1};

// The one-time switch for people who already had Hydra: turns `s`'s Safe
// paths on when its last_run_version names kLastSafePathsOffRelease or an
// earlier release, or is empty. Every load the app makes now records a
// version (adopt_running_version), so an empty one comes from an earlier
// release that saved the file after a game switch, or from a missing file,
// which already has the default. One parse_version cannot read changes
// nothing. Only adopt_running_version calls it, so it fires once per
// settings file.
void turn_safe_paths_on_once(Settings& s);

// The settings file's first load by this release: when `s`'s
// last_run_version is not the running version (core::running_version), it
// runs turn_safe_paths_on_once and sets last_run_version to the running
// version, and returns true, so the caller saves the file. It changes nothing
// and returns false when the file already names the running version. The app
// runs it on every settings file it loads, before that file's settings open a
// store: AppState::record_running_version at a start, and
// AppState::start_mode_switch_open after a game switch reads the new mode's
// file.
bool adopt_running_version(Settings& s);

// The label of the panel button that applies Settings::with_analysis_defaults.
// render_reset_button (src/ui/settings_bar.cpp) draws it, and the leaderboard
// comparison's footer names it, so the footer's advice says what the button says.
inline constexpr const char* kResetToDefaultsLabel = "Reset to defaults";

// The safe-paths switch's name, as the panel row, the settings button's
// phrase, the batch confirm's line and the Path Builder's refusal of a
// window that reads short all print it.
inline constexpr const char* kSafePathsName = "Safe paths";

// The Settings::fill_rule switch's name, as the panel row, the settings
// button's phrase and the leaderboard comparison's refusal all print it.
inline constexpr const char* kLegacyFillsName = "1.0 rules";

// The one sentence that says which game version's Note Shuffle a shuffled
// chart follows: the fill rule picks it (Settings::fill_rule), so it names
// both versions by fill_rule_name and the switch by kLegacyFillsName. The
// Settings panel's Note Shuffle row and hydra_replay's --noteshuffle help
// both print it.
inline std::string note_shuffle_version_text() {
    return std::string(fill_rule_name(FillDeadlineRule::Ch10, FillRuleNameStyle::Long)) +
           " rearranges it under the \"" + kLegacyFillsName + "\" setting, and " +
           fill_rule_name(FillDeadlineRule::Ch11, FillRuleNameStyle::Long) + " without it.";
}

// One field of the analysis set: the Settings member, the panel setting it
// belongs to and the key part it is filed under. Its default is the one
// Settings::defaults holds for the open mode.
struct AnalysisField {
    std::variant<std::string Settings::*, bool Settings::*, int Settings::*,
                 FillDeadlineRule Settings::*, DepthMode Settings::*>
        member;
    AnalysisSetting setting;
    KeyPart part;
};

// The analysis set, stated once: every field the Analysis settings panel
// sets, in the panel's order. Settings::with_analysis_defaults and
// Settings::analysis_changes read it, and the Reset test in
// tests/test_config.cpp walks it, so a new analysis setting is a new row here
// (concept audit M13). The second half of that test catches a keyed setting
// left out of it.
inline const std::array<AnalysisField, 13> kAnalysisFields{{
    {&Settings::view_difficulty, AnalysisSetting::Difficulty, KeyPart::ChartMode},
    {&Settings::view_prodrums, AnalysisSetting::ProDrums, KeyPart::ChartMode},
    {&Settings::view_bass2x, AnalysisSetting::Bass2x, KeyPart::ChartMode},
    {&Settings::view_noteshuffle, AnalysisSetting::NoteShuffle, KeyPart::ChartMode},
    {&Settings::sp_cap, AnalysisSetting::SpCap, KeyPart::Cap},
    {&Settings::fill_rule, AnalysisSetting::Fills, KeyPart::Lens},
    {&Settings::early_fill_window_ms, AnalysisSetting::EarlyFillWindow, KeyPart::Lens},
    {&Settings::speed_percent, AnalysisSetting::SongSpeed, KeyPart::Lens},
    {&Settings::depth_value, AnalysisSetting::ScoreRange, KeyPart::Lens},
    {&Settings::depth_mode, AnalysisSetting::ScoreRange, KeyPart::Lens},
    {&Settings::mslimit_enabled, AnalysisSetting::PathLimit, KeyPart::Lens},
    {&Settings::mslimit_value, AnalysisSetting::PathLimit, KeyPart::Lens},
    {&Settings::safe_paths, AnalysisSetting::SafePaths, KeyPart::Lens},
}};

// A count of Star Power bars in words, "4 bars" or "1 bar": the SP cap and
// the meter both read it.
std::string bars_text(int bars);

// A mode's game by its own name (GameRules::game_name).
const char* game_name(GameMode game);

// The SP cap's name in a mode's words: the meter's short name (power_short,
// app/path_view.h) and "cap", as the path report names it.
std::string cap_name(GameMode game);

// The SP cap's value with whose rule it is, as the batch confirm shows it:
// the cap in bars (bars_text), then the game's rule (game_name) at the game's
// own cap, or a what-if at any other. Stage Tour's meter holds the same bars
// as Clone Hero's (docs/stage-tour/README.md, "Meter cap"), so both games ask
// is_clone_hero_cap (core/model.h).
std::string cap_value_text(int sp_cap, GameMode game);

// A score range in words, the number before its unit: "4 scores", "1 point",
// "2,000 points".
std::string score_range_text(DepthMode depth_mode, int depth_value);

// The search settings a run uses, in the app's words (D114 item 9). The batch
// confirm, the settings button and hydra_batch's header read the same values;
// each caller supplies its own labels.
struct SettingsText {
    std::string depth;   // the score range: score_range_text
    std::string cap;     // the SP cap: bars_text
    std::string timing;  // the path limit: "10 ms", or "off"
    std::string early_fill;  // the early-fill window: "60 ms"
    std::string speed;       // the song speed: "100%"
    std::string safe_paths;  // Safe paths: "on" or "off"
};
SettingsText describe_settings(const AnalysisSettings& settings);

}  // namespace hydra::app

#endif  // HYDRA_APP_CONFIG_H
