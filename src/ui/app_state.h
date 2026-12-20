// Shared UI state. One AppState is built at startup and handed to every view's
// render function each frame.
//
// Settings live in their own INI next to the executable (app/config.h), and
// the chart library table lives on RecordStore (see store/record_store.h).

#ifndef HYDRA_UI_APP_STATE_H
#define HYDRA_UI_APP_STATE_H

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/dynamics_breakdown.h"
#include "app/path_view.h"
#include "app/user_messages.h"  // ScanAsker
#include "core/note_window.h"  // ChordTimes
#include "core/rules.h"
#include "stagetour/install.h"  // InstallSearch
#include "store/record_store.h"
#include "ui/app_shell.h"  // settings_column_open_saved
#include "ui/background_jobs.h"
#include "ui/column_widths.h"
#include "ui/dm_jobs.h"
#include "ui/frame_pacing.h"
#include "ui/generation.h"
#include "ui/library_jobs.h"
#include "ui/library_model.h"
#include "ui/list_scroll.h"  // SelectionSource
#include "ui/preview_load_job.h"  // StageTourFinder
#include "ui/report_state.h"  // ReportBuild, ReportOutOfDate
#include "ui/update_job.h"

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace hydra::app::xlsx {
struct Sheet;
}

namespace hydra::ui {

class PreviewController;

// What each report window keeps between frames (ui/report_window.h). Each
// struct lives in its window's file, and these make a fresh one.
struct PathWindow;
struct DmWindow;
std::shared_ptr<PathWindow> new_path_window();
std::shared_ptr<DmWindow> new_dm_window();

// The settings struct itself lives in app/config.h (shared with the CLI
// exes).
using Settings = app::Settings;

class AppState;
struct HeldRow;
namespace detail {
void draw_held_row(AppState& app, HeldRow& row, const std::function<void()>& draw);
}

// A song-panel row that keeps its place while the open song is re-analyzed
// (AppState::view_holds_space): the height it had when it was last drawn with
// content. The row draws that much empty space instead of nothing, so the
// rows under it don't jump up and back. detail::draw_held_row
// (ui/details_parts.h) draws every held row, and is the only code that
// reaches the height.
struct HeldRow {
private:
    friend void detail::draw_held_row(AppState& app, HeldRow& row, const std::function<void()>& draw);
    std::optional<float> height;
    // For a frame the row has nothing to draw: the height to keep, or none.
    // When it isn't holding, the row forgets its height, so a stale one never
    // pads it later.
    std::optional<float> keep(bool hold) {
        if (!hold) height.reset();
        return height;
    }
};

// The one cached "does this file exist" answer (D54): the song panel's chart
// file, for its "Song file not found" line. A look can stall a frame on a
// sleeping or network drive, so the answer is kept for kSeconds and looked
// at again only then. The answer and the time it was taken are reached only
// through check, next_due and forget.
class FileCheckCache {
public:
    // How long the UI trusts a kept answer.
    static constexpr double kSeconds = 2.0;
    // Calls `look` and keeps its answer when nothing is kept or the kept one
    // is kSeconds old; otherwise returns the kept answer.
    template <class Look>
    bool check(double now, Look look) {
        if (checked_at_ < 0.0 || now - checked_at_ >= kSeconds) {
            answer_ = look();
            checked_at_ = now;
        }
        return answer_;
    }
    // When the kept answer goes stale, so a frame can be asked for then.
    double next_due() const { return checked_at_ + kSeconds; }
    // Drops the kept answer: the next check looks at once.
    void forget() { checked_at_ = -1.0; }

private:
    friend struct FileCheckCacheTestDoor;
    // -1 = nothing kept: look now.
    double checked_at_ = -1.0;
    bool answer_ = true;
};

// Per-frame UI state of the song panel. Owned here, not as statics in the draw
// code: a static outlives this AppState (the UI test runner builds one per
// test) and a static pointer into `viewed`'s record can outlive the record
// itself. Everything in here is derived from, and must be re-synced against,
// the AppState fields it mirrors.
struct DetailsViewState {
    // show_details as of the last tick(); its true->false edge runs
    // close_details() once, whatever closed the panel.
    bool prev_open = false;
    // Points into `viewed`'s record; valid only for record_watcher's generation.
    const Path* selected_path = nullptr;
    GenerationWatcher record_watcher;
    // When "Copied!" last flashed after Copy path string; -1 = never.
    double copied_at = -1.0;
    // The Paths tab's built views, kept between frames (app::PathsTabCache).
    app::PathsTabCache paths_tab;
    // The Preview overlay's key for selected_path (app::path_overlay_key),
    // built when the selection or the record changes instead of every frame.
    std::string overlay_key;
    const Path* overlay_key_path = nullptr;
    int overlay_key_generation = -1;
    // The chart file's presence (the "Song file not found" line), as of the
    // last look (AppState::selected_file_ok).
    FileCheckCache file_check;
    // The headline (render_headline) and the Preview's "Showing" row
    // (render_path_picker), held while the open song is re-analyzed.
    // close_details forgets both.
    HeldRow headline;
    HeldRow path_picker;
};

// Each game's slot in a per-game array, such as its status line
// (AppState::status_line) and that line's fade (LibraryViewState::status_fade).
constexpr size_t game_slot(app::GameMode game) { return static_cast<size_t>(game); }
constexpr size_t kGameSlots = 2;
static_assert(game_slot(app::GameMode::StageTour) < kGameSlots, "a game added to GameMode needs a slot");

// Per-frame UI state of the main window's library view. Owned here, not as
// statics in the draw code, for the same reason as DetailsViewState: a static
// outlives this AppState, so the UI test runner's next app inherited the last
// test's search text and dmleaderboards filter.
struct LibraryViewState {
    // One game's status line fade. The watcher starts at "already seen" for
    // this app's counter (0), so app startup does not start a fade. A line's
    // fade starts the first frame its own game's tab draws it.
    struct StatusFade {
        GenerationWatcher watcher{/*seen=*/0};
        double shown_at = -1.0;
    };
    std::array<StatusFade, kGameSlots> status_fades;
    StatusFade& status_fade(app::GameMode game) { return status_fades[game_slot(game)]; }
    // The folder waiting on the "Remove folder?" confirm.
    std::optional<size_t> confirm_remove;
    // The search box's text and whether it was filled from `search` yet.
    // Typing is applied at most every AppState::kSearchThrottleSeconds:
    // `search_pending` holds an edit
    // not applied yet, `search_applied_at` when the last one was.
    char search_buf[256] = "";
    bool search_synced = false;
    bool search_pending = false;
    double search_applied_at = -1.0;
    // Whether the table's sort was read from its header yet. The ImGui
    // context outlives an AppState (the GUI tests build one per test), so a
    // fresh model reads the header's current sort on its first frame.
    bool sort_synced = false;
    // The panel state the table last fitted the columns that make way for the
    // song panel to (render_table); unset = fit them on the table's next frame
    // past its first.
    std::optional<bool> columns_for_panel;
    // The selection (notespath) the table last asked to scroll to, so it asks
    // only when the selected song changes. Whether and how far it then moves
    // is ui/list_scroll.h's call.
    std::string scrolled_to;
    // Where the selected row sat on screen last frame, keyed by row_key, so
    // a change of row height or of the search can keep it there or bring it
    // into view (ui/list_scroll.h decides).
    RowPlace row_place;
    // The dmleaderboards picker's name filter.
    char dm_filter[128] = "";
    // The split beside the song panel. The share itself lives in
    // hydra_ui.ini (library_share() in app_shell.h); these tell a drag apart
    // from a width the split set: the width the library had last frame, and
    // the room and UI scale it had when the split last set its width.
    float library_w = -1.0f;
    float split_set_for_w = -1.0f;
    float split_set_for_px = -1.0f;
    bool panel_was_open = false;
    // Song folders: a folder was added or removed since the dialog opened,
    // so it offers "Scan now".
    bool folders_changed = false;
    // The one owner of "is the Analysis settings column open". Its button
    // flips it (render_settings_button), and it starts as hydra_ui.ini left
    // it (settings_column_open_saved).
    bool settings_column_open = settings_column_open_saved();
    // How far the column has slid open: 0 folded, 1 open. It steps toward
    // settings_column_open each frame (render_settings_button).
    float settings_column_slide = settings_column_open ? 1.0f : 0.0f;
    // The column's full width, read from what it drew on an earlier frame
    // (render_settings_column); 0 until it has drawn once.
    float settings_column_w = 0.0f;
    // How wide the action row is after the settings button, read from what
    // it drew last frame (render_actions_row); 0 until it has drawn once.
    float actions_rest_w = 0.0f;
    // A list the column's form opened (Difficulty, the score range's unit)
    // was open at the end of last frame, so an Esc that closed it this frame
    // can be told apart (render_settings_button).
    bool settings_list_was_open = false;
    // The lock render_settings_button read this frame, which the column
    // draws from, so the button and the form never disagree.
    bool settings_lock_this_frame = false;
    // The table's column widths, from the one width rule (ui/column_widths.h):
    // the columns as the rule sees them and their measure (which keeps the UI
    // scale it was taken at). The room the table had this frame is kept too,
    // so a GUI test can hand the rule the same inputs the table did.
    struct ColumnWidths {
        std::vector<ColumnSpec> specs;
        MeasuredWidths measured;
        TableRoom room;
    } column_widths;
};

// The open song as the engine analyzed it on the click (D87 item 1). Nothing
// here is read from stored details: the record, its timing, the length and
// the Dynamics count all come from the click's ViewJob.
struct ViewedSong {
    enum class State {
        None,         // nothing selected, or an error was dismissed
        Analyzing,    // the click's job is running
        Ready,        // `record` holds the engine's result
        Cancelled,    // the panel's Cancel stopped it ("Analysis cancelled.")
        Failed,       // `message` and `error` say why
        FileMissing,  // the chart file is gone; the panel's notice says so
        AnalysisOff,  // analysis is off; only the Dynamics count ran
    };
    State state = State::None;
    std::optional<HydraRecord> record;     // set only when Ready
    std::optional<SongTiming> timing;      // the analyzed song's, when Ready
    std::optional<ChordTimes> chords;      // the analyzed song's chord_times, when Ready
    // The reading the click's job analyzed with (ViewJob::settings), when
    // Ready: the Stage Tour Stars line names its instrument and difficulty.
    std::optional<ChartReading> reading;
    // The song's length in chart time (app::analysis_song_length), when
    // Ready; empty when the owner gave none.
    std::optional<double> song_length_ms;
    // The best path's summary row (stars), as the click saved or found it.
    store::PathSummary summary;
    // Failed: the plain sentence and its details line (app::plain_error_detail,
    // empty when the sentence already quotes it).
    std::string message;
    std::string error;
    // The Dynamics count, or why it failed. Set in every state the job
    // finished in, AnalysisOff included.
    std::optional<app::DynamicsBreakdown> dynamics;
    std::string dynamics_message;
    std::string dynamics_error;

    bool ready() const { return state == State::Ready && record.has_value(); }
};

// What a report window's line under its subtitle says about its last Excel
// export: AppState::export_report and save_report_export set it. Empty text
// draws no line.
struct ExportNote {
    std::string text;
    bool problem = false;  // the save failed: drawn in the warning colour
};

// The export line's own words. A failed write reads plain_error's sentence
// instead (app/user_messages.h).
inline constexpr const char* kExportSavedPrefix = "Saved to ";
inline constexpr const char* kExportDialogFailedText =
    "The file dialog didn't open, so no file was saved.";

template <class Result>
struct ReportSlot;

// What a report window is drawn from, and the one function that copies a
// slot's fields into it (both in ui/report_window.h). ReportSlot names the
// function as a friend, so it is declared here exactly as defined there.
template <class Result>
struct ReportWindowInput;
template <template <class> class Slot, class Result>
ReportWindowInput<Result> input_from_slot(const Slot<Result>& slot, ReportBuild state);

// How a report's latest finished build ended: None (never built), Ready,
// Cancelled or Failed. Only ReportSlot's own transitions change it
// (mark_ready, mark_failed, mark_cancelled), so a cancel always drops the
// out-of-date event that landed during the stopped build.
class ReportBuildOutcome {
public:
    ReportBuild get() const { return value_; }

private:
    template <class Result>
    friend struct ReportSlot;
    void set(ReportBuild build) { value_ = build; }
    ReportBuild value_ = ReportBuild::None;
};

// One report as the app holds it (D103): the last good result, kept in memory
// so a window opens at once, when it was built, whether it is out of date,
// whether its window is open, and how the latest build ended. A failed or
// cancelled build keeps the last good result. ReportBuild and
// ReportOutOfDate live in ui/report_state.h, shared with the windows.
template <class Result>
struct ReportSlot {
    // Shared, never copied: the window reads the rows where the job left them.
    std::shared_ptr<const Result> result;
    std::chrono::system_clock::time_point built_at{};  // "Built HH:MM"
    ReportOutOfDate out_of_date = ReportOutOfDate::None;

private:
    // When the batch behind the last library change finished, for the window's
    // "(a batch finished at HH:MM)" (D103 item 21). Unset when no batch made
    // that change. AppState::mark_reports_out_of_date is its one writer and
    // input_from_slot (ui/report_window.h) its one reader.
    friend class AppState;
    template <template <class> class Slot, class R>
    friend ReportWindowInput<R> input_from_slot(const Slot<R>& slot, ReportBuild state);
    friend struct ReportSlotTestDoor;
    std::optional<std::chrono::system_clock::time_point> batch_finished;
    // How the latest finished build ended (ReportBuildOutcome above). Only
    // mark_ready, mark_failed and mark_cancelled below change it, and
    // last_build is the one reader, so no code can copy a whole outcome in.
    ReportBuildOutcome last;

public:
    bool window_open = false;
    // Failed carries the plain sentence and raw text.
    std::string message;
    std::string error;
    // An out-of-date event that landed while a build was running. That build
    // read the old library or settings, so its result starts out of date.
    ReportOutOfDate out_of_date_during_build = ReportOutOfDate::None;
    // `result` was built because its window opened with nothing in memory.
    // The window then keeps the search, timing, Optimal paths only and sort
    // the user left; a result from Refresh or a batch starts them over. The
    // path report only; AppState::collect_path_report sets it.
    bool built_on_open = false;
    // The window's line about its last Excel export. It stays until the next
    // export, a new result (land_report) or the window closing.
    ExportNote export_note;

    // A build stopped by Cancel. The outcome reads Cancelled, and an
    // out-of-date event that landed during the stopped build is dropped with
    // it. The last good result, its message and its out-of-date mark stay.
    // The path report lands here through land_report when its job stops; the
    // comparison calls it at the press, because its job is parked at once.
    void mark_cancelled() {
        last.set(ReportBuild::Cancelled);
        out_of_date_during_build = ReportOutOfDate::None;
    }
    // A build that finished with new rows: the outcome reads Ready, and the
    // last failure's sentence and raw text go.
    void mark_ready() {
        last.set(ReportBuild::Ready);
        message.clear();
        error.clear();
    }
    // A build that failed: the outcome reads Failed, with its plain sentence
    // and raw text. The last good result stays.
    void mark_failed(std::string failure_message, std::string failure_error) {
        last.set(ReportBuild::Failed);
        message = std::move(failure_message);
        error = std::move(failure_error);
    }
    // How the latest finished build ended.
    ReportBuild last_build() const { return last.get(); }
};

using PathReportSlot = ReportSlot<app::report::GeneratedReport>;
using DmReportSlot = ReportSlot<app::dm_report::GeneratedDmReport>;

// What the app reads before it opens a mode's store, for that mode: the
// settings, with hydra_rules.ini already loaded, and
// each loader's error if its file was bad. A bad settings file leaves
// `settings` at the mode's defaults (Settings::defaults); `install` is the
// Stage Tour install the store opens for when the mode is Stage Tour
// (stagetour::InstallSearch).
struct StartupSettings {
    app::Settings settings;
    std::string rules_error;
    std::string settings_error;
    stagetour::InstallSearch install;
    // Whether app::adopt_running_version changed `settings`, so the file is
    // saved once the mode is the open one. Only a game switch sets it; a
    // start saves through AppState::record_running_version.
    bool version_adopted = false;
};

// ---- the mode Hydra opens in -----------------------------------------------
// The mode used last, kept in hydra_ui.ini (app_shell.cpp reads and writes
// it with the window's placement). Clone Hero when the file names none, as
// on a first start. AppState's default constructor opens in it, and
// AppState::set_game_mode remembers each switch here.
app::GameMode saved_game_mode();
void remember_game_mode(app::GameMode mode);

// Test seam: the Steam folder AppState searches for the Stage Tour install
// (stagetour::find_install) in place of the user's own
// (stagetour::find_user_install), so a test can hand it a Steam tree it
// wrote. A test's install folder (app::PathOverrides::stagetour_install_folder)
// wins over it. An empty folder puts the user's own back. Only tests set it.
void set_steam_folder_for_test(std::string folder);

// How long a job runs before its progress shows, so a fast chart shows its
// paths with no box (D87 item 6). passed is the one test: the click's box
// (AppState::view_progress_shown) and the startup screen
// (AppState::store_open_shown) both ask it, through
// AppState::progress_delay_passed.
class ProgressDelay {
public:
    // Whether a job `elapsed_s` old has waited out the delay.
    static bool passed(double elapsed_s) { return elapsed_s >= kViewProgressDelaySeconds; }

private:
    friend struct ProgressDelayTestDoor;
    static constexpr double kViewProgressDelaySeconds = 0.15;
};

// The open song's library entry: the one the song panel shows, or none. It
// is replaced whole, by AppState::select and AppState::follow_selected_row,
// or cleared, never patched one field at a time, so no field goes stale
// after the library is read again (D114 item 7).
class OpenSongEntry {
public:
    const std::optional<store::ChartLibraryEntry>& get() const { return entry_; }
    void replace(store::ChartLibraryEntry entry) { entry_ = std::move(entry); }
    void clear() { entry_.reset(); }

private:
    friend struct OpenSongEntryTestDoor;
    std::optional<store::ChartLibraryEntry> entry_;
};

class AppState {
public:
    // Opens in the mode used last (saved_game_mode), Stage Tour included when
    // its install is not found (stage_tour_without_install). Reads that
    // mode's settings and the rules file, then starts opening its database on
    // a background job (StoreOpenJob): the window draws while it opens.
    AppState();
    // Injecting form, for tests and harnesses: same startup work as the
    // default constructor, but on a caller-supplied settings struct and store
    // instead of the user's INI and database. The store is ready at once.
    AppState(app::Settings settings, std::unique_ptr<store::RecordStore> store);
    ~AppState();  // out-of-line: PreviewController is only forward-declared here

    Settings settings;
    // Null until the startup open is collected (store_ready). Only the main
    // window reaches it, and run_frame draws that window only once it is
    // ready.
    std::unique_ptr<store::RecordStore> store;

    // The startup open, or a mode switch's open of the new mode, runs on a
    // StoreOpenJob that jobs_ holds. tick() collects it once it finishes
    // (collect_store_open): the store and the library move in, and the job
    // goes. A switch's open runs while the old mode's store and library stay
    // in place (set_game_mode).
    // Whether the store is open and the library read: the one gate run_frame
    // asks before drawing the main window.
    bool store_ready() const { return store != nullptr; }
    // Whether run_frame draws the main window: the store is open, or the mode
    // holds none (stage_tour_without_install), and the window then shows its
    // empty library and the reason.
    bool main_window_ready() const { return store_ready() || stage_tour_without_install(); }
    // Whether the startup open failed. The window then has nothing to show:
    // main.cpp shows the startup message box with store_open_error() and
    // Hydra closes (D72 item 1). Only a Clone Hero store's failure lands
    // here; a Stage Tour store's lands in stage_tour_open_error.
    bool store_open_failed() const { return store_open_error_ != nullptr; }
    std::exception_ptr store_open_error() const { return store_open_error_; }
    // Why the last Stage Tour store failed to open, at start or after a
    // switch, until main.cpp has shown it; null when nothing waits. Such a
    // failure does not close Hydra: the app goes back to Clone Hero, which it
    // remembers as the mode (remember_game_mode), and opens its store, so a
    // Stage Tour store that cannot open never blocks the next start.
    std::exception_ptr stage_tour_open_error() const { return stage_tour_open_error_; }
    // main.cpp has shown stage_tour_open_error: forgets it.
    void stage_tour_open_error_shown() { stage_tour_open_error_ = nullptr; }
    // The sentence the startup open left to show once, in an information box
    // over the window, or "" when it left none. Today only a set-aside library
    // file leaves one (StoreOpenJob::startup_notice). main.cpp shows it
    // between frames and then calls startup_notice_closed; a test reads it
    // here.
    const std::string& startup_notice() const { return startup_notice_; }
    // The box has closed: forgets the sentence and asks for the open's scan
    // (request_rescan_on_open), marked as an older Hydra's file's
    // (scan_for_older_version), so the scan starts after the box.
    // Does nothing when no sentence is waiting.
    void startup_notice_closed();
    // Where the startup open is, for the startup screen. A default progress
    // when no open is running.
    StoreOpenProgress store_open_progress() const;
    // Whether the startup screen shows its words yet: only once the open has
    // waited out the progress delay (ProgressDelay), so a fast open shows an
    // empty window and then the library.
    bool store_open_shown() const;
    // Blocks until the startup open has finished, then collects it as tick()
    // does; when a failed Stage Tour open started Clone Hero's, it waits for
    // that one too. A waiting mode switch is carried through its open and
    // swap as tick() would, so a test that switches and waits ends in the
    // new mode. For the test harness only, so a test can start from a ready
    // store; the app never waits on it.
    void wait_store_open();
    // Set at startup when hydra_rules.ini is bad (the loader's message, which
    // names the key). While set, analysis is off: start_batch does nothing
    // and a click counts only the Dynamics (ViewedSong::State::AnalysisOff).
    // It clears only on a restart with a fixed file; there is no fallback to
    // the default rules.
    std::string rules_error;
    // Set at startup when hydra_settings.ini is bad (the loader's message,
    // which names the file, the key and the value). While set, Hydra runs on
    // a default-constructed Settings, analysis is off as for rules_error, no
    // scan starts (can_scan) and save_settings writes nothing, so the file is
    // never touched (D276 item 1). It clears only on a restart with a fixed
    // file.
    std::string settings_error;
    // What the screens show while analysis is off: for each bad file, its
    // sentence from app/user_messages.h and the loader's error, the settings
    // file first (D103 item 24, D114 item 11, D276 item 1). Empty when
    // analysis is on.
    std::vector<AnalysisOffLine> analysis_off_lines() const;

    // ---- the two modes (Clone Hero and Stage Tour) ------------------------
    // The mode the app is in: the process-wide open mode, app::game_mode(),
    // which AppState keeps no copy of. `store`, `settings` and `library` are
    // this mode's. The default constructor opens in saved_game_mode(); the
    // injecting one in the open mode as it finds it.
    app::GameMode game_mode() const { return app::game_mode(); }
    // The mode a switch asked for is waiting to finish: from the click,
    // through the new mode's open, until the swap in tick() puts it in place.
    bool mode_switch_pending() const { return pending_mode_.has_value(); }
    // Whether the mode may change now: the same lock as the analysis
    // settings (settings_lock), plus no scan running (scan_running), no
    // other-library scan held (other_library_scan_held), and a
    // store that is open or a mode that holds none
    // (stage_tour_without_install).
    bool can_switch_mode() const;
    // The one entry point of the mode switch, the toolbar's. It closes the
    // open song and stops every job that reads this mode's store, and
    // changes nothing else: the mode, store, settings and library stay the
    // old mode's. Once those jobs have stopped, a later tick() reads `mode`'s
    // settings, remembers `mode` (remember_game_mode) and opens its store
    // and library on jobs_'s store open, as at startup. The tick() after that
    // open finishes swaps all of them in together. Stage Tour's store opens
    // only when its install is found (stage_tour_install). With no
    // install the switch still goes through and the mode holds no store
    // (stage_tour_without_install). Refused while can_switch_mode says no,
    // with kBatchRunningStatus during a batch and kScanRunningStatus during
    // either scan, which runs on.
    // True when the switch started, or `mode` is already the app's.
    bool set_game_mode(app::GameMode mode);
    // The Stage Tour install as the app last searched for it: at startup in
    // Stage Tour and at each switch to it. Each search is
    // app::find_stage_tour_install. Its `reason` says why none was found.
    // Empty before any search.
    const stagetour::InstallSearch& stage_tour_install() const { return stage_tour_install_; }
    // What the Preview reads a Stage Tour song from: the install
    // stage_tour_install() found. Empty when none was found. AppState hands
    // it to its Preview when it makes one and each time the install changes
    // (PreviewController::set_stage_tour_finder).
    StageTourFinder stage_tour_finder() const;
    // Stage Tour is the open mode and no install was found, so there is no
    // Stage Tour store: `store` is null, the library is empty, and a scan or
    // an analysis is refused with stage_tour_install().reason. It stays true
    // while a switch away opens Clone Hero's store, until the swap. False
    // while a Stage Tour store opens or is open, and in Clone Hero.
    bool stage_tour_without_install() const;

    // Library browsing: every scanned chart in memory, with its stored
    // summary, filtered by the search and the status chip and sorted by the
    // table (ui/library_model.h).
    LibraryModel library;
    // The applied search text; empty = no filter. How many charts the
    // library holds is library.rows().size(), read where it is needed.
    std::string search;
    // Applies a search at once (the box throttles its own calls).
    void set_search(std::string text);
    // Re-reads every chart and summary: at startup and after a scan. The open
    // song panel's entry follows its row (follow_selected_row).
    void reload_library();
    // Re-reads every row's summary and sorts on them at once: after a
    // settings change.
    void refresh_library_summaries();
    // Re-reads one chart's summary: after one song's analysis is stored. Its
    // row keeps its place until the next re-sort
    // (LibraryModel::sort_if_out_of_date). True when its row changed.
    bool refresh_library_row(const store::ChartHash& md5);
    // Once per frame, from the library pane: reloads after a scan finishes
    // and lets its job go (collect_scan), and while a batch runs puts the answers the batch left in its tray
    // (BatchJob::take_saved_rows) on their rows -- at most once per
    // kBatchRefreshSeconds, and every frame once the batch has ended. It
    // reads no summary from the store for that; only a batch that failed as
    // a whole has every row read again, once, when it ends. The rows stay in
    // place; the list sorts once when the batch ends.
    void tick_library(double now);

    // The rows on screen, in order, as indices into library.rows().
    const std::vector<size_t>& library_view_order() const { return library.order(); }
    size_t library_shown_count() const { return library.order().size(); }
    // The row at position `view_index` of library_view_order().
    const LibraryRow& library_row_at(size_t view_index) const {
        return library.rows()[library.order()[view_index]];
    }
    // The rows on screen (library_view_order), in table order: what the
    // Analyze button runs. The rows keep only part of each chart
    // (LibraryChart), so the entries are read from the store; throws when
    // that read fails.
    std::vector<store::ChartLibraryEntry> library_matches() const;

private:
    // The open song's entry (OpenSongEntry above).
    OpenSongEntry open_song_;
    friend struct OpenSongEntryTestDoor;

public:
    // Selection / song panel.
    // The open song's library entry, read-only, or none when no song is
    // selected. select and follow_selected_row replace it whole.
    const std::optional<store::ChartLibraryEntry>& open_song_entry() const { return open_song_.get(); }
    bool show_details = false;
    // Why the selection last changed, as the last select() was told. A table
    // hands it to selection_scroll (ui/list_scroll.h) when it moves its view
    // to the selected row.
    SelectionSource last_selection_source = SelectionSource::Elsewhere;
    void select(const store::ChartLibraryEntry& entry, SelectionSource source);
    // A library row's click: reads the row's whole entry from the store and
    // selects it. A failed read says so (set_problem) and selects nothing.
    void select(const LibraryChart& row, SelectionSource source);
    // Whether this library row (a LibraryChart or a store entry) is the
    // selected one, by row_key (ui/library_model.h).
    template <class Row>
    bool is_selected_row(const Row& row) const;

    // Whether the song panel is showing. Code outside the panel reads this,
    // not show_details (which the X, Escape and the tests write).
    bool details_open() const { return show_details; }

    // The rows the library currently shows, in order. Next / previous and
    // the GUI tests walk these.
    size_t view_row_count() const;
    const LibraryChart& view_row(size_t i) const;
    store::RecordStatus view_row_status(size_t i) const;

    // Opens the next (delta 1) or previous (delta -1) row of the current
    // view. Never wraps, and does nothing when the open song isn't in the view.
    void select_relative(int delta);
    bool can_select_relative(int delta) const;

    // Everything that must stop when the song panel closes. It runs once, on
    // the panel's open-to-closed edge (tick() watches it), whatever closed
    // it: the X, Escape, the Rescan library button, a new selection, or the
    // swap that ends a mode switch (release_open_song). The
    // Preview stops and lets go of its audio device, and the click's job is
    // cancelled: nothing is saved for a song whose analysis didn't finish
    // (D87 item 11). Safe to call when closed.
    void close_details();

    // A report row's click: selects the chart with hash `hyhash`, in the mode
    // the settings already hold (D310 item 3). A chart with several copies
    // selects the first in the library's current order. A hash the library
    // doesn't list selects nothing.
    void select_chart(const store::ChartHash& hyhash);

    // Whether the selected chart's file exists, as of the last look
    // (FileCheckCache, held in details_ui.file_check).
    bool selected_file_ok(double now);
    // How long the UI trusts a cached "this file exists" answer (D54):
    // FileCheckCache's own interval, named here for the tests.
    static constexpr double kFileCheckSeconds = FileCheckCache::kSeconds;
    // How long a neutral status line stays (set_status); a problem never
    // fades.
    static constexpr double kStatusFadeSeconds = 6.0;
    // Whether a job `elapsed_s` old has waited out the progress delay
    // (ProgressDelay::passed).
    static bool progress_delay_passed(double elapsed_s) { return ProgressDelay::passed(elapsed_s); }
    // How long "Copied!" stays after the path is copied.
    static constexpr double kCopiedSeconds = 2.0;
    // Typing in the library search re-filters at most this often, so a burst
    // of keys on a big library filters a few times rather than once per key.
    static constexpr double kSearchThrottleSeconds = 0.15;
    // A running batch refreshes the library's results at most this often.
    static constexpr double kBatchRefreshSeconds = 1.0;

    // The song panel's own per-frame state (see DetailsViewState above).
    DetailsViewState details_ui;
    // The library view's own per-frame state (see LibraryViewState above).
    LibraryViewState library_ui;
    // The report windows' own state, here because a static would outlive this
    // AppState. A shared_ptr needs only the struct's name in this header.
    std::shared_ptr<PathWindow> path_window_ui = new_path_window();
    std::shared_ptr<DmWindow> dm_window_ui = new_dm_window();

    // The open song as the click's analysis found it (ViewedSong above).
    ViewedSong viewed;
    // Bumped whenever `viewed` changes; invalidates the UI's selection caches.
    Generation record_generation;

    // Asks for the click's analysis of the open song (open_song_entry) under
    // the current settings (D87 item 1): a click, a setting change with a song open (D90 item 1)
    // and "Try again" all come here. It bumps view_generation, so an older
    // request's late result is dropped. At most one job runs at a time: when
    // one is still running, it is cancelled and this request waits in
    // view_pending until that job has exited, and only the latest request
    // then runs.
    void start_view();
    // The panel's Cancel: the job stops at its next progress tick, and the
    // panel then shows "Analysis cancelled." (D87 item 11).
    void cancel_view();
    // The panel's Continue under an error: the panel goes back to empty.
    void dismiss_view_error();
    // The generation of the latest request. The click's one job (JobKind::View
    // in jobs_) carries the generation it was started with; a finished job
    // whose generation is not the latest is dropped, never compared by
    // address. The job is held until it exits, even once cancelled: joining
    // it on the UI thread would freeze the window until its next progress
    // tick.
    Generation view_generation;
    // A request that waits for the cancelled click job to exit; tick() then
    // starts it under the settings and song current at that moment.
    bool view_pending = false;
    // Whether the latest request is still working (its job runs, or it waits
    // in view_pending), and whether its progress box shows yet: only once it
    // has waited out the progress delay (ProgressDelay) since start_view.
    bool view_running() const;
    bool view_progress_shown() const;
    // What the click's progress box draws: whether it reads "Cancelling...",
    // its bar's fraction (below 0 before the search reports one), and the
    // clock its animated dots read, given the frame's own clock `now`. While
    // a mode switch waits, these and view_running give what they gave at the
    // click (view_box_hold_), so the box draws as it did then.
    bool view_cancelling() const;
    float view_fraction() const;
    double view_box_clock(double now) const;
    // Whether the song panel holds its rows' places (HeldRow): the open song
    // is analyzing again after its result was shown, as after a setting
    // change. Which requests count as analyzing again is view_reanalysis_'s
    // to say. Every held row asks here, through detail::draw_held_row, and
    // the Preview tab passes it to PreviewController::open, which keeps its
    // picture while it holds.
    bool view_holds_space() const;
    // True once the click's job has been collected and nothing waits: the
    // click has settled. The one spelling tests wait on.
    bool view_settled() const { return !jobs_.held(JobKind::View) && !view_pending; }

    // 3D Preview (Phase 5). The GUI's shared D3D11 device is injected once at
    // startup (set_render_device, mirroring load_icons); the controller is
    // created lazily on first use -- a session that never opens the Preview tab
    // pays nothing. preview_controller() returns null when no device was set.
    void set_render_device(ID3D11Device* device, ID3D11DeviceContext* context);
    PreviewController* preview_controller();
    std::unique_ptr<PreviewController> preview;

    // Background jobs (at most one of each kind runs at a time), held in
    // jobs_. start_scan starts the scan; tick_library lets it go once it has
    // finished and its rows are read (collect_scan). No drawing code does.
    // How the last collected scan ended: its final ScanProgress, for the
    // screen. Empty before any scan ends, from the start of the next one, and
    // after a mode switch.
    std::optional<ScanProgress> last_scan;

    // ---- the scan and the batch, for the screens ----
    // A job finishes on its own thread, so two reads in one frame can
    // disagree: a strip reads its snapshot once per frame.
    // The held scan's snapshot; none when no scan is held.
    std::optional<ScanProgress> scan_progress() const;
    // Whether a scan job is held, running or finished and not yet collected.
    bool scan_held() const;
    // The scan strip's Cancel: the held scan stops at its next check.
    void cancel_scan();
    // The held batch's snapshot; none when no batch is held.
    std::optional<BatchJob::Snapshot> batch_progress() const;
    // Whether the held batch was stopped; false when none is held.
    bool batch_cancelled() const;
    // The batch strip's Pause, Resume and Stop.
    void pause_batch();
    void resume_batch();
    void stop_batch();
    // The finished strip's X: lets the batch go. update_background_jobs
    // collects its report after this.
    void dismiss_batch();

    // Why the settings are locked: a batch, or nothing. A job finishes on its
    // own thread, so two reads of batch_running() in one frame can disagree;
    // a caller that needs both "locked?" and "by what?" reads this once.
    enum class SettingsLock { None, Batch };
    SettingsLock settings_lock() const;
    // The one sentence for a request a running batch turns away: the status
    // line's, and the greyed Scan and Analyze buttons' tooltip (D51 call 24,
    // D114 item 12).
    static constexpr const char* kBatchRunningStatus = "A batch is running.";
    // True while a library scan is running: a scan job is held and has not
    // finished.
    bool scan_running() const;
    // True from the moment a scan is asked for until its rows are read in: a
    // request the next frame takes up (request_scan), a job not collected yet
    // (collect_scan), or the startup box whose close asks for one
    // (startup_notice_closed). The empty library reads it, so its sentence
    // never asks for a scan that is already on its way.
    bool scan_coming() const;
    // The one sentence for a request a running scan turns away
    // (start_scan, set_game_mode).
    static constexpr const char* kScanRunningStatus = "A scan is running.";
    // The window's startup scans both libraries: the open one through
    // request_rescan_on_open, then the other mode's through
    // start_other_library_scan. Why the other one did not run, when it could
    // not be scanned at all.
    enum class OtherLibraryScanSkip {
        None,
        NoStageTourInstall,  // the install search found none
        SettingsFileError,   // its settings file was refused (can_scan's rule)
        NoChartFolders,      // Clone Hero with no chart folder set
        MissingChartFolder,  // a chart folder that does not exist
    };
    struct OtherLibraryScan {
        app::GameMode mode{};
        OtherLibraryScanSkip skip = OtherLibraryScanSkip::None;
        // NoStageTourInstall: the search's reason. SettingsFileError: the
        // settings error. MissingChartFolder: the folder. Empty otherwise.
        std::string reason;
        // The finished scan's last snapshot, its errors included, until it is
        // said: its done strip's X on `mode`'s own tab, or its done line
        // written to `mode`'s status line (dismiss_other_library_scan_result).
        // Empty while it runs and when it was skipped.
        std::optional<ScanProgress> result;
    };
    // Empty until the startup's other-library scan starts or is skipped.
    const std::optional<OtherLibraryScan>& other_library_scan() const { return other_library_scan_; }
    // The other library's finished result for its done strip to show now:
    // only while that library's game is the open tab, and none otherwise,
    // while the result is kept for that tab (render_scan_done). Its done line
    // needs no hold: it goes on its own game's status line, whose fade starts
    // when that tab first draws it (announce_other_library_scan).
    const ScanProgress* other_library_scan_result_to_show() const;
    // True while the other library's scan job is held, running or finished
    // and not collected yet (its file stays open until it is let go).
    bool other_library_scan_held() const;
    // The held other-library scan's snapshot, read once; none with none held.
    std::optional<ScanProgress> other_library_scan_progress() const;
    // Its strip's Cancel: that scan stops at its next check; the open
    // library's scan, if one runs, goes on.
    void cancel_other_library_scan();
    // Lets the other library's finished result go, once the window has shown
    // it (OtherLibraryScan::result).
    void dismiss_other_library_scan_result();
    // Whether a library scan may start now (the conditions are in its body;
    // settings_error is one, because a scan rewrites the saved library).
    // start_scan enforces it; the toolbar button reads it.
    bool can_scan() const;
    // Whether a batch may start now, whatever it would cover: analysis is not
    // blocked (analysis_blocked), no batch is running (batch_running), no scan
    // job is left (jobs_ holds no scan: one that ended is let go once
    // collect_scan has read its rows), no mode switch waits to finish
    // (mode_switch_pending) and the mode holds a store
    // (stage_tour_without_install). start_batch enforces it; the toolbar's
    // Analyze button, the confirm's Start and the path report window's
    // Analyze read it. Each screen asks its own
    // "is there anything to analyze?" on top, because they count different
    // things (matched rows, rows still to do).
    bool can_analyze() const;
    // Whether any job in background_jobs is still working, parked ones left
    // out: they were cancelled, and nothing on screen waits on them. A
    // finished job waiting to be collected counts as done, except the
    // Preview's (BackgroundJob::uncollected). The GUI tests' wait-idle waits
    // on this.
    bool any_job_running() const;
    // Whether any job in background_jobs still holds a reference to `store`,
    // parked ones included. Finished ones that wait to be collected count as
    // done.
    bool store_in_use() const;

    // When each timed thing drawn this frame next changes by itself. Whatever
    // draws one adds its time beside the test that ends it; tick() clears the
    // list first.
    FrameDeadlines deadlines;
    // What this app tells its frame loop (ui/frame_pacing.h). The loop fills
    // in what only it knows.
    FrameSignals frame_signals() const;

    // Once per frame, before any view draws (run_frame). Collects the
    // startup open once it finishes. Owns the panel's
    // closing edge and the click's job: saving its summary, re-identifying
    // an edited chart, and showing its result. Opens the path report that
    // open_path_report_once_shown asked for. `now` is ImGui::GetTime() in
    // the app.
    void tick(double now);

    // Whether this batch run has already kicked off its path report — one
    // report per run, however long the finished strip stays open. The strip
    // shows the report's outcome only once this run started it.
    bool report_started = false;

    // The two reports (D103). Each job hands its result here when
    // update_background_jobs collects it; the windows, the toolbar and the
    // finished strip read these and never the jobs' results.
    PathReportSlot path_report;
    DmReportSlot dm_report;
    // Where each report's latest build stands: Building while its job runs
    // (for the path report, also while it waits on a batch or on the batch
    // confirm before its build, and while a mode switch that stopped its
    // build waits for the swap), otherwise how the last one ended
    // (ReportSlot::last).
    ReportBuild path_report_build() const;
    ReportBuild dm_report_build() const;

    // Builds the path report under the current settings, analyzing first
    // (D249 item 8). It plans a batch over every library row;
    // when that plan has rows to run, the batch runs (once the report window
    // asks and the user answers Analyze, when there are more than
    // report_confirm_above rows) and the report builds when it finishes, as
    // after any batch. With nothing to
    // run the build starts at once. A batch already running is waited on
    // instead. Does nothing while a build or a wait is under way. A window's
    // Refresh and Try again, and showing it with nothing built, all come
    // here. Off under a bad hydra_rules.ini, like a batch.
    void request_path_report();
    // The path report window's Cancel. A build: the job finishes its one read
    // of the store, drops the rows (generate_report checks the flag after the
    // read) and the window then shows the cancelled state. A wait: the
    // report's own batch stops as the strip's Stop stops it (a batch the user
    // started is left to the user), and the
    // window shows the cancelled state at once. While the window asks
    // whether to analyze (path_report_awaits_confirm), Cancel is its "no":
    // the confirm closes, nothing runs, and the report builds from the
    // results already stored.
    void cancel_path_report();
    // Opens the path report window: the toolbar's "Open path report", the
    // finished strip's "Open report". With nothing built this session it
    // requests a build whose result keeps the window's filters
    // (ReportSlot::built_on_open); otherwise it shows the slot as it is.
    void show_path_report();
    // Closes the path report window (D271 item 7): its X, Esc and Ctrl+W
    // all come here, through the window's close callback. It only hides the
    // window, as the comparison's close does: the rows, the outcome and a
    // build or batch wait still running all stay. A question the window was
    // asking ends as a "no" (D276 item 6): nothing runs, no confirm opens in
    // the main window, and a reopen with nothing built asks again.
    void close_path_report();
    // Whether the toolbar offers "Open path report" with nothing built: the
    // library has rows and analysis is on, since opening is how a library is
    // analyzed for the report.
    bool path_report_offered() const;
    // Whether the main window's toolbar shows its path report button this
    // frame. The toolbar and open_path_report_once_shown both ask here.
    bool path_report_button_shown() const;
    // `Hydra.exe --open-report`, a testing aid (docs/agents/ui-testing.md):
    // the first tick() at which path_report_button_shown holds opens the
    // window through show_path_report, as a click on the button would. It
    // opens once per call; a close afterwards stays closed.
    void open_path_report_once_shown();
    // More rows to run than this and opening the report asks first, in the
    // report window itself (the user's answer 8, 2026-10-15).
    static constexpr int kReportConfirmAbove = 500;
    // The threshold request_path_report reads: kReportConfirmAbove, lowered
    // only by tests, whose corpus is smaller.
    int report_confirm_above = kReportConfirmAbove;
    // Whether the path report waits on the held batch, whose snapshot its
    // window shows (batch_progress).
    bool path_report_waits_on_batch() const;
    // Whether the path report window asks whether to analyze: the batch
    // confirm is the report's own, answered by the window's Analyze
    // (start_path_report_batch) or Cancel (cancel_path_report), never by the main
    // window's popup.
    bool path_report_awaits_confirm() const { return report_wait_ == ReportWait::Confirm; }
    // The window's Analyze: runs the batch its question counted, which the
    // report then waits on. Does nothing unless the window asks, or while
    // can_analyze says no.
    void start_path_report_batch();

    // "Compare dmleaderboards user" picker + its two network jobs. The fetch
    // job loads the ladder into dm_users; the report job builds the
    // comparison into dm_report.
    bool dm_picker_open = false;
    // Set by reopen_dm_picker: the picker opens its popup on the main
    // window's next frame (render_dm_picker_modal), since a popup has to be
    // opened from the window that draws it.
    bool dm_picker_popup_pending = false;
    std::vector<net::DmUser> dm_users;

    // Starts a scan job, or refuses and starts nothing: when can_scan says no,
    // with kBatchRunningStatus or kScanRunningStatus on the status line when
    // one of those is why, or when scan_blocked_by_missing_folder does. The
    // scan runs on its own thread until tick_library collects it.
    void start_scan();
    void start_batch(bool redo);
    void start_dm_fetch();  // loads the dmleaderboards user list
    // Whether the open mode has a dmleaderboards comparison: only Clone Hero,
    // whose song ids the leaderboard keys on (app/dm_report.h). The toolbar
    // draws its button on every frame this holds, a mode switch's wait
    // included, so the row keeps its place until the swap.
    bool dm_comparison_shown() const;
    // Whether a dmleaderboards comparison may be built: dm_comparison_shown,
    // and no mode switch waits to finish. start_dm_report and every build
    // (launch_dm_report) ask here, so in Stage Tour no route starts one.
    bool dm_comparison_offered() const;
    // A player picked in the picker (D103 item 8): remembers the player, opens
    // the comparison window and builds the comparison, replacing one still
    // building for another player (D103 item 9). Does nothing unless
    // dm_comparison_offered.
    void start_dm_report(const std::string& discord_id, const std::string& username);
    // The comparison's Refresh and Try again (D103 item 11): builds it again
    // for the last player picked, under the current settings, when no build
    // is running. Does nothing before any player was picked.
    void request_dm_report();
    // Opens the player picker again: the toolbar's button, and the comparison
    // window's Cancel and "Compare another player..." (D103 item 10). Loads
    // the ladder when this session has none.
    void reopen_dm_picker();
    // The last player picked, whom the comparison window's title names even
    // while that player's scores still fetch.
    const std::string& dm_player_name() const { return dm_player_name_; }

    // A report window's "Export to Excel...": the system's save dialog over
    // `owner` (the report window's OS window, an HWND), its name box holding
    // `file_name` and opening in the folder last saved to
    // (Settings::export_folder), then save_report_export on the file picked.
    // A cancel changes nothing; a dialog that never opened says so in `note`.
    void export_report(const app::xlsx::Sheet& sheet, const std::string& file_name, void* owner,
                       ExportNote& note);
    // Saves `sheet` at `file` (UTF-8) through report_export::write_sheet and
    // says what became of it in `note`: kExportSavedPrefix and the file,
    // with the file's folder kept in Settings::export_folder, or plain_error's
    // sentence marked as a problem.
    void save_report_export(const app::xlsx::Sheet& sheet, const std::string& file,
                            ExportNote& note);

    // The confirm's "Also re-analyze ... that already have a result" box
    // (render_batch_confirm, ui/library_dialogs.cpp).
    bool batch_redo = false;

    // True while the "Analyze library" confirm shows. open_batch_confirm()
    // plans the batch over the rows it would analyze (the library, or the
    // search's matches) from one store read: one plan that skips the charts
    // with a result and one that redoes them (app::plan_batch). Every number
    // the confirm shows is read from those plans, every copy of a chart
    // counted like the library counts it (D76). start_batch() hands the batch
    // the plan the redo box picks, so the run is the plan the confirm showed
    // (D79).
    bool batch_confirm_pending = false;
    app::BatchPlan batch_plan;
    app::BatchPlan batch_redo_plan;
    // Whether the main window's "Analyze library" popup shows: a confirm is
    // open and it is not the path report's own (path_report_awaits_confirm),
    // which its window asks instead.
    bool batch_confirm_in_main_window() const {
        return batch_confirm_pending && !path_report_awaits_confirm();
    }
    // The confirm's question for the plan `redo` picks: the popup's heading,
    // and the path report window's line while it asks.
    std::string batch_question(bool redo) const;
    // The rows in scope: the redo plan runs every one of them.
    int64_t batch_scope_charts() const { return batch_redo_plan.todo_rows(); }
    // The rows in scope that already have a result: the skip plan's skipped.
    int64_t batch_scope_with_result() const { return batch_plan.skipped; }
    // The toolbar's Analyze. While the path report window asks, the user's
    // own confirm replaces that question, which is answered as its Cancel
    // answers it: the report lists what is stored.
    void open_batch_confirm();
    // The plan a batch started now would run: the redo plan when `redo`.
    const app::BatchPlan& batch_plan_for(bool redo) const {
        return redo ? batch_redo_plan : batch_plan;
    }
    // Closes the confirm without starting, letting go of its plans.
    void close_batch_confirm();

    // Once per frame (run_frame), after tick(): when a batch ends, mark both
    // reports out of date and start its path report (never for a stopped
    // batch); collect each finished report job into its slot, posting the
    // path report's outcome to the status line when the finished strip was
    // dismissed before it landed; let go of cancelled jobs once they finish.
    void update_background_jobs();

    // Leaderboard jobs cancelled while a request was in flight. WinHTTP only
    // checks the cancel flag between reads, so joining one on the spot could
    // freeze the window for up to two minutes. They wait in jobs_'s parked
    // lists instead, and update_background_jobs() drops each once it has
    // finished. A path report replaced while it builds waits the same way,
    // since it stops only once its read of the store is done.
    void cancel_dm_fetch();
    void cancel_dm_report();

    // ---- the leaderboard fetch, for the picker ----
    // Whether the fetch of the user list is held and still working.
    bool dm_fetch_working() const;
    // Whether it is held and done, waiting for the picker to read it.
    bool dm_fetch_finished() const;
    // The finished fetch's answers; false and empty when none is held.
    bool dm_fetch_ok() const;
    std::string dm_fetch_message() const;
    std::string dm_fetch_error() const;
    // The failed fetch's Close: lets the job go.
    void dismiss_dm_fetch();
    // Takes the fetched list into dm_users once, then lets the job go. A list
    // dm_users already holds stays, and an empty fetch replaces nothing.
    void land_dm_fetch_users();

    // Set by the song panel's "Rescan library" remedy, the Song folders'
    // "Scan now" and the app's own scan at the startup open
    // (request_rescan_on_open): the main window calls start_scan on its next
    // frame, which may refuse (start_scan).
    bool request_scan = false;
    // True while the scan the app asked for on its own (request_rescan_on_open)
    // is pending or running. Cleared when the scan is collected
    // (collect_scan) or refused (start_scan).
    bool scan_started_by_open = false;
    // True with scan_started_by_open when an older version of Hydra is why
    // the library needs that scan: the open set its file aside
    // (startup_notice_closed). Such a scan's refusal is worded for
    // app::ScanAsker::Open. Cleared with scan_started_by_open.
    bool scan_for_older_version = false;

    // The status line under the toolbar. Each game has its own, and a tab
    // draws only its own game's line (render_status_line), so a message about
    // one game never shows on the other game's tab. set_status is news ("Path
    // report saved"): neutral text that fades (kStatusFadeSeconds). set_problem
    // is something the user should act on: orange, and it stays until
    // dismissed. The view times the fade off a line's generation changing.
    struct StatusLine {
        std::string message;
        bool is_problem = false;
        Generation generation;
    };
    const StatusLine& status_line(app::GameMode game) const { return status_lines_[game_slot(game)]; }
    // The open game's line.
    const std::string& status_message() const { return status_line(game_mode()).message; }
    bool status_is_problem() const { return status_line(game_mode()).is_problem; }
    const Generation& status_generation() const { return status_line(game_mode()).generation; }
    // These two write the open game's line.
    void set_status(std::string message) { set_status(game_mode(), std::move(message)); }
    void set_problem(std::string message) { set_problem(game_mode(), std::move(message)); }
    void set_status(app::GameMode game, std::string message);
    void set_problem(app::GameMode game, std::string message);
    // Clears the open game's line: its X.
    void dismiss_status();

    // The one way to finish a settings change: write the INI (with a status
    // message when it can't be written — a silent failure made changes look
    // persisted when they weren't) and then refresh whatever the change
    // invalidated.
    //
    // It decides nothing itself: Settings::profile() says which settings name
    // a chart's record, and each report's settings_change_touches says which
    // changes reach that report; this compares and asks them. Every widget
    // just mutates `settings` and calls this, so none of them can forget a
    // refresh. A forgotten refresh would leave `viewed` pointing at the old
    // record while the library page moved on.
    void commit_settings();

    // The number boxes' form of commit_settings: the same refresh at once,
    // but the INI waits for flush_settings, because a held +/- button changes
    // the value every frame.
    void edit_settings();
    // Writes the INI if an edit_settings change is not saved yet. run_frame
    // calls it once no widget is active, which is when an edit has ended.
    void flush_settings();

    // ---- updates (D259 and D260 in docs/audit/2026-10-03-fix-decisions.md) ----
    // What the version bar shows (UpdateState). Both constructors set it up:
    // the first start after a version change lands in Updated, the leftover
    // download folder goes, and check_updates_on_start runs.
    UpdateState update;
    // The check and the download run on jobs_, at most one of each, and
    // tick() collects them.
    // The key a download is checked against: the shipped one.
    std::array<uint8_t, 64> update_public_key;
    // The start-up check: starts one when this is the installed exe
    // (app::installed_by_setup), whatever the bar shows. A failure shows in
    // the bar's resting status, not as a phase.
    void check_updates_on_start();
    // Whether a check is running.
    bool update_check_running() const;
    // What the bar says, and with which dot: the one answer the version bar
    // draws (VersionBarStatus).
    VersionBarStatus version_bar_status() const;
    // The release the bar's sentence names, whose notes show on hover: the one
    // offered or being installed during a phase, else the one the start-up
    // check found while the bar says it is available. Null otherwise.
    const app::UpdateRelease* bar_release() const;
    // The bar's update buttons. Update downloads, checks and starts the
    // installer (offered, declined, failed with a release, or the resting
    // bar's Update while VersionBarStatus::update_button is true); Skip this
    // version writes skipped_update_version and puts the buttons away; Later
    // puts them away until the next start and writes nothing.
    void update_now();
    void skip_version();
    void later();
    // The bar's Cancel while downloading: the download stops, its file goes,
    // and the bar offers the release again once the job has stopped.
    void cancel_update();
    // The OK in Updated: offers the release the start-up check found when it
    // is newer and not skipped, otherwise gives the bar back to its resting
    // status.
    void dismiss_update_note();
    // The download's progress for the strip: bytes so far, and the line's
    // "12.3 of 33.2 MB" in decision 4's unit. 0 and empty outside
    // Downloading.
    uint64_t update_received() const;
    std::string update_megabytes_text() const;

private:
    // The tests' one way to the jobs (tests/doors/background_jobs_door.h).
    friend struct BackgroundJobsTestDoor;

    // Whether either file is bad, which turns analysis off. Outside AppState,
    // analysis_off_lines answers it.
    bool analysis_blocked() const { return !rules_error.empty() || !settings_error.empty(); }
    // True while a batch is running. The analysis settings are locked then: a
    // result is filed under the settings it ran with. A click's analysis
    // does not lock it; a setting change restarts that one (D90 item 2).
    // Outside AppState, settings_lock answers it.
    bool batch_running() const;

    explicit AppState(StartupSettings start);
    // The injecting form's work, with settings_error set before it starts:
    // start_updates saves, and save_settings must already know the file was
    // refused.
    AppState(app::Settings settings, std::unique_ptr<store::RecordStore> store,
             std::string settings_error);

    // Moves a finished open into place: the store and library, or the
    // failure. A waiting switch's open swaps the new mode in first
    // (finish_mode_switch), and only once nothing still reads the old store
    // (store_in_use). Which failure outcome applies reads the mode the job
    // opened (StoreOpenJob::mode), not the open mode. tick() and
    // wait_store_open() both collect through it.
    void collect_store_open();
    // Moves a finished, working open's store and library in, with its
    // problem line, its notice and its scan request.
    void take_opened_store(StoreOpenResult& opened);
    // Starts the store's open job on `mode`'s database, under `open_settings` and
    // the rules (none when `open_rules_error` is set), for `install`'s build
    // id in Stage Tour; in Stage Tour with no install it starts none. The
    // startup open passes the open mode's own; a switch passes the new
    // mode's, which have not moved in yet.
    void start_store_open(app::GameMode mode, const app::Settings& open_settings,
                          const std::string& open_rules_error,
                          const stagetour::InstallSearch& install);
    // The mode switch's first step, for set_game_mode and a failed Stage
    // Tour open at a start: stops every job that reads the store, and
    // records `mode` as pending. A playing Preview plays on; nothing else
    // drawn changes, so every frame until the swap draws the old mode as it
    // was.
    void begin_mode_switch(app::GameMode mode);
    // A mode switch's begin_mode_switch stopped a path report build that was
    // under way; path_report_build reads it until the swap or a failed open
    // ends the switch.
    bool report_stopped_by_switch_ = false;
    // The same for a comparison build: dm_report_build reads it until the
    // swap, and a failed open marks the build cancelled then
    // (end_switch_holds).
    bool dm_stopped_by_switch_ = false;
    // The click's progress box as it stood when a mode switch's click
    // stopped its job: view_running, view_progress_shown, view_cancelling,
    // view_fraction and view_box_clock read it while it is set.
    // close_details clears it.
    struct ViewBoxHold {
        bool running = false;
        bool shown = false;
        bool cancelling = false;
        float fraction = -1.0f;
        double clock = 0.0;
    };
    std::optional<ViewBoxHold> view_box_hold_;
    // The clock tick() was last given: the frame's own, which the click's
    // box reads for its dots.
    double frame_clock_ = 0.0;
    // A comparison build still running is cancelled and parked; one that
    // already finished lands its result. Returns whether one was stopped.
    // cancel_dm_report and begin_mode_switch call it.
    bool park_dm_report();
    // Lets go of everything a mode switch held on screen: the song it kept
    // open (release_open_song) and the report builds it stopped, which end
    // as they would have at the click. The swap and a failed switch's open
    // call it.
    void end_switch_holds();
    // close_details for a song a mode switch kept on screen: the panel
    // closes, and the song is no longer selected or viewed. The swap and a
    // failed switch's open call it.
    void release_open_song();
    // The click's analysis job stops and its result is dropped, for
    // close_details and begin_mode_switch.
    void drop_view_job();
    // The second step, from tick() and wait_store_open(): once no job still
    // holds the old store (store_in_use), reads the new mode's settings and
    // rules into pending_start_, runs the one-time Safe paths switch on those
    // settings (app::adopt_running_version), searches for the Stage Tour
    // install, remembers the mode (remember_game_mode) and starts its open.
    // The old mode stays in place. With no store to open, the swap follows at
    // once.
    void start_mode_switch_open();
    // The third step, the swap: lets go of the old mode's jobs, reports and
    // store, makes the pending mode the open one, moves pending_start_ in,
    // saves the new mode's file when the switch changed it, and clears the
    // pending mode. The caller then moves the new store and
    // library in (take_opened_store), so both land in the same tick().
    void finish_mode_switch();
    // Every change of stage_tour_install_ goes through here, so the Preview,
    // when there is one, reads songs from the install the app holds.
    void set_stage_tour_install(stagetour::InstallSearch install);
    // The install the scan, the batch and a click read Stage Tour songs
    // from: stage_tour_install_, decrypted as app::stage_tour_decrypt
    // says.
    StageTourPlace stage_tour_place() const;
    // Whether the open mode is Stage Tour, whose songs live in the game's
    // package and not in chart files.
    bool stage_tour_mode() const { return game_mode() == app::GameMode::StageTour; }
    // One kind of background job, as background_jobs lists it.
    struct BackgroundJob {
        // Whether the job holds a reference to `store`.
        enum class Store { Held, Unused };
        // Whether the app still waits for the job's result, or cancelled or
        // replaced it and keeps it only until its thread ends (jobs_'s parked
        // lists, BackgroundJobs::parked_unfinished).
        enum class Place { Current, Parked };
        bool working;  // not finished; a finished one waiting to be collected is not working
        Store store;
        Place place;
        // The job counts for any_job_running until it is collected, not only
        // while it works. Only the Preview's do: a drawn Preview tab is what
        // collects them (PreviewController::busy).
        bool uncollected = false;
    };
    // Every background job the app can hold, one entry per kind: the one list
    // that any_job_running, store_in_use and frame_signals all read. A new kind of job is
    // added here.
    std::vector<BackgroundJob> background_jobs() const;
    // True, after saying why in the status line, when the open mode has no
    // store (stage_tour_without_install): the scan and the analysis start
    // through it.
    bool refuse_for_missing_install();
    std::optional<app::GameMode> pending_mode_;
    // The pending mode's settings, rules and install, read when its open
    // starts and moved in at the swap; empty until then.
    std::optional<StartupSettings> pending_start_;
    stagetour::InstallSearch stage_tour_install_;
    std::exception_ptr stage_tour_open_error_;  // what stage_tour_open_error returns
    // The scan the app starts on its own: for the window's startup open
    // (take_opened_store, when startup_open_pending_ is set), or after the
    // set-aside box when there is one (startup_notice_closed). A switch the
    // user asks for (set_game_mode) asks for it only through that box. Asks
    // for a scan (request_scan,
    // scan_started_by_open, and scan_for_older_version as `older_version`
    // says), or asks for nothing when can_scan or
    // scan_blocked_by_missing_folder turns it away.
    void request_rescan_on_open(bool older_version);
    // True from the moment the window starts its startup open (the
    // AppState(StartupSettings) constructor) until take_opened_store takes
    // that open's library. A failed Stage Tour open at a start leaves it set:
    // the Clone Hero open that follows (collect_store_open) is still the
    // startup's. A start in Stage Tour with no install opens nothing, so it
    // is never set.
    bool startup_open_pending_ = false;
    // Set by the AppState(StartupSettings) constructor, the window's startup
    // only; cleared when start_other_library_scan starts or skips the scan.
    bool other_library_scan_due_ = false;
    std::optional<OtherLibraryScan> other_library_scan_;
    // The window's startup search for Stage Tour's install, made once in the
    // AppState(StartupSettings) constructor (the open library's own when Stage
    // Tour opens). start_other_library_scan reads it, so the scan of Stage
    // Tour's library never searches again, whatever has been switched since.
    stagetour::InstallSearch startup_other_install_;
    // Called by tick(). Once the startup open is collected, no switch waits
    // and the open library's own scan is neither asked for nor held
    // (scan_coming), scans the mode that is not open into its own file, or
    // records why it cannot (OtherLibraryScanSkip).
    void start_other_library_scan();
    // Called by tick(): keeps a finished other-library scan's snapshot and
    // lets the job, and the file it opened, go.
    void collect_other_library_scan();
    // A problem that must not wipe one already on `game`'s status line
    // (set_problem replaces it): it goes on the line under the one there, or
    // alone when none is there. start_other_library_scan's failures use it on
    // the other game's line.
    void add_problem(app::GameMode game, std::string message);
    // Each game's status line, by game_slot.
    std::array<StatusLine, kGameSlots> status_lines_;
    // Clears scan_started_by_open and scan_for_older_version.
    void clear_open_scan_marks();
    // Asks app::first_missing_chart_folder before every scan starts
    // (request_rescan_on_open, start_scan). When it names a folder, this sets
    // the status line's problem to app::library_scan_blocked_notice for the
    // scan `asker` asked for, and returns true.
    bool scan_blocked_by_missing_folder(app::ScanAsker asker);
    std::exception_ptr store_open_error_;
    std::string startup_notice_;  // what startup_notice returns
    // Set by open_path_report_once_shown; tick() clears it when it opens the
    // window.
    bool open_report_when_shown_ = false;

    // The click's job lifecycle on the UI thread: drop a late result, follow
    // what the job wrote, and show the result. The job itself writes the new
    // hash and the save (ViewJob::write_results). tick() calls it every
    // frame, whichever tab shows.
    void update_view_job();
    // Whether the click's job thread is still working, cancelled or not. The
    // one spelling of that test.
    bool view_thread_alive() const;
    // Takes a finished click job's outcome and brings the window up to what
    // its worker wrote to the store, whatever becomes of the result: the
    // library is read again after a new hash (the panel's entry follows its
    // row, and the next row click looks its chart up by the row's hash), and
    // after a save the chart's row is read again and both open reports are
    // marked out of date (D115 question 4). Every place a finished click job
    // is let go calls it, so no row says less than the store holds. It moves
    // the outcome out of `result`.
    ViewOutcome take_view_outcome(ViewResult& result);
    // Starts the click's job for the latest request. None may be held.
    void launch_view_job();
    // When the latest request was made (start_view), for view_progress_shown.
    std::chrono::steady_clock::time_point view_requested_at_{};
    // For view_holds_space: the open song's last result landed Ready, so a
    // request for it now is a re-analysis. update_view_job sets it as each
    // result lands; start_view, cancel_view and close_details also clear it.
    bool view_reanalysis_ = false;
    // The row index select_relative would open, if there is one.
    std::optional<size_t> relative_row(int delta) const;
    // Runs one store read on the UI thread. A read that throws puts its
    // sentence in the status line and returns false, and the caller keeps
    // what it showed (D73 item 3). Every read whose answer a screen shows
    // goes through it.
    bool read_store(const std::function<void()>& read);
    // Makes batch_plan and batch_redo_plan over the rows `list_items` gives,
    // under the current settings, in one store read. False when the store
    // failed (read_store). The batch confirm and the path report's opening
    // both plan through here, so the plan a run takes is made one way (D79).
    bool plan_batches(const std::function<std::vector<app::ScanItem>()>& list_items);
    // Re-reads the open song's entry from its library row after reload_library.
    void follow_selected_row();
    // The library row for the chart `key` (row_key), or null.
    const LibraryChart* library_row_for(const std::string& key) const;
    // The store's entry for the chart `key`, listed under `md5`: the one
    // lookup select and follow_selected_row share. Empty when none, or when
    // the read failed (read_store said so).
    std::optional<store::ChartLibraryEntry> read_entry(const std::string& key,
                                                       const store::ChartHash& md5);
    bool batch_finish_seen_ = false;  // update_background_jobs saw this run end

    // Why a path report build started. Batch: the finished batch's own
    // report, whose outcome the strip shows and which "Open automatically"
    // opens. Open: show_path_report found nothing in memory, so its result
    // keeps the window's filters (ReportSlot::built_on_open). Request: the
    // window's Refresh or Try again.
    enum class PathReportCause { Request, Batch, Open };
    // Starts the path report's job (BackgroundJobs::start_report), parking
    // one still running. The report lists the
    // records filed under `run`.
    void launch_path_report(app::BatchRun run, PathReportCause cause);
    // request_path_report's work, for the cause given.
    void request_path_report(PathReportCause cause);
    PathReportCause path_report_cause_ = PathReportCause::Request;
    // What the path report waits on before its build: the batch confirm
    // request_path_report opened, which the report window asks (Confirm),
    // the batch it started, or a batch already
    // running when it was asked. The build that follows carries
    // report_wait_cause_.
    enum class ReportWait { None, Confirm, OwnBatch, Batch };
    ReportWait report_wait_ = ReportWait::None;
    PathReportCause report_wait_cause_ = PathReportCause::Request;
    // update_background_jobs' path report part: settles a wait on the
    // confirm or on a batch.
    void settle_report_wait();
    // The report window's question answered "no": its plans go, nothing
    // runs, and the report builds from what is stored (settle_report_wait).
    void decline_report_batch();
    // Starts the comparison's job (BackgroundJobs::start_dm_report) for the
    // last player picked. None may be running.
    void launch_dm_report();
    std::string dm_player_id_;
    std::string dm_player_name_;
    // Moves each finished report job's outcome into its slot.
    void collect_path_report();
    void collect_dm_report();
    // An out-of-date event for the reports that read what changed: `path`
    // and `dm` say which. A slot with a result goes out of date; a running
    // build remembers it for its own result. A batch's event passes the time
    // the batch finished, which the slot keeps for its window until a library
    // change with no batch behind it.
    void mark_reports_out_of_date(
        ReportOutOfDate reason, bool path, bool dm,
        std::optional<std::chrono::system_clock::time_point> batch_finished = std::nullopt);
    // Whether mark_reports_out_of_date has anything to mark: either report
    // has a result or a build under way.
    bool any_report_to_mark() const;
    ID3D11Device* render_device_ = nullptr;
    ID3D11DeviceContext* render_context_ = nullptr;

    // The settings as of the last commit, so apply_settings can tell an
    // identity change from any other settings edit, and which reports a
    // change reaches.
    app::Settings committed_settings_;

    // An edit_settings change the INI does not have yet.
    bool settings_unsaved_ = false;
    // The one writer of the INI. Writes nothing while settings_error is set.
    void save_settings();
    // The refresh half of commit_settings.
    void apply_settings();
    // A finished scan replaced the chart table: reloads the rows once, so
    // they match the store again. True when it reloaded. tick_library runs it
    // every frame; a click, previous / next and the batch confirm run it
    // first, so none of them reads rows older than the store. Marks both
    // reports out of date when the new rows change something they read.
    bool reload_after_scan();
    // tick_library's second step for a finished scan, once its rows are read:
    // keeps its last progress (last_scan), lets the job go, and saves
    // Settings::is_rescan unless the scan was cancelled. A path report
    // question planned before the scan is asked again over the new rows.
    void collect_scan();
    // Re-reads every row's summary and leaves the rows in place. A failed
    // read is the status line's problem.
    void read_summaries_in_place();
    // reload_after_scan's memory: whether the current scan's result was read
    // yet. Then tick_library's: the time it last put a batch's answers on
    // the rows, and whether the latest batch still owes the list its one
    // sort at the end.
    bool scan_reloaded_ = true;
    double batch_refreshed_at_ = -1.0;
    bool batch_end_sort_due_ = false;

    // The updater's start-up work, which both constructors run.
    void start_updates();
    // A start's app::adopt_running_version on the open settings: when it
    // changes them, committed_settings_ takes the same values and the file
    // is saved. start_updates runs it; a game switch runs
    // app::adopt_running_version itself (start_mode_switch_open).
    void record_running_version();
    // Whether the release the last check found is the one Skip this version
    // hid.
    bool found_release_skipped() const;
    // tick()'s part: collects the check and the download, and watches the
    // started installer.
    void tick_updates();
    void collect_update_check();
    void collect_update_download();
    // Puts the strip in `phase` with `text`, the detail line cleared.
    void set_update_phase(UpdateState::Phase phase, std::string text);
    // The strip offering `release` (decision 2).
    void offer_update(const app::UpdateRelease& release);
    // The started installer's "has it ended" check; empty when none runs.
    InstallerEnded installer_ended_;

    // Every background job and parked list (ui/background_jobs.h). Declared
    // last, after `store`, so the jobs, five of which read the store, are let
    // go before it.
    BackgroundJobs jobs_;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_APP_STATE_H
