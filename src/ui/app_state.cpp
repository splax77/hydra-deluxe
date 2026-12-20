#include "ui/app_state.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>

#include "app/config.h"
#include "app/dm_report.h"  // settings_change_touches
#include "app/report.h"     // settings_change_touches
#include "app/report_export.h"  // write_sheet
#include "app/xlsx.h"           // Sheet
#include "app/rules_file.h"
#include "app/stagetour_song.h"  // stage_tour_decrypt
#include "app/update_key.h"
#include "app/user_messages.h"
#include "core/app_version.h"
#include "core/model.h"  // counted, has_have, group_thousands
#include "core/winstr.h"
#include "parse/song.h"  // display_title
#include "stagetour/install.h"  // find_install
#include "ui/preview_controller.h"
#include "ui/win32_dialogs.h"  // browse_for_save_file

namespace hydra::ui {

namespace {

// set_steam_folder_for_test's folder; empty = the user's own Steam folder.
std::string g_steam_folder_for_test;

// The Stage Tour install, searched for now: app::find_stage_tour_install, or
// set_steam_folder_for_test's Steam folder when a test set one and set no
// install folder.
stagetour::InstallSearch search_stage_tour_install() {
    if (app::path_overrides().stagetour_install_folder.empty() && !g_steam_folder_for_test.empty())
        return stagetour::find_install(g_steam_folder_for_test);
    return app::find_stage_tour_install();
}

// `mode`'s settings plus hydra_rules.ini, read with no change to the open mode
// (app::game_mode): the caller makes `mode` the open one when it should be. A
// bad file is not fatal: the app still opens so the user can read the error,
// but analysis stays off. A bad settings file leaves `mode`'s defaults (D276
// item 1; Settings::defaults).
StartupSettings load_startup_settings(app::GameMode mode) {
    StartupSettings start;
    start.settings = Settings::defaults(mode);
    try {
        start.settings = Settings::load_file(app::ini_path(mode), mode);
    } catch (const app::SettingsFileError& e) {
        start.settings_error = app::plain_error_detail(e);
    }
    try {
        start.settings.rules = app::load_rules_file(app::default_rules_path());
    } catch (const app::RulesFileError& e) {
        start.rules_error = app::plain_error_detail(e);
    }
    return start;
}

// The startup's settings, in the mode used last (saved_game_mode). Stage Tour
// opens even when the search finds no install: the mode then holds no store,
// and the search's reason stays in `install` (AppState::stage_tour_install).
StartupSettings load_startup_settings() {
    const app::GameMode mode = saved_game_mode();
    app::set_game_mode(mode);
    StartupSettings start = load_startup_settings(mode);
    if (mode == app::GameMode::StageTour)
        start.install = search_stage_tour_install();
    return start;
}

// Where a Stage Tour job reads songs from for `install`, decrypted as
// app::stage_tour_decrypt says.
StageTourPlace stage_tour_place_of(const stagetour::InstallSearch& install) {
    return StageTourPlace{install.folder, app::stage_tour_decrypt(), install.build_id};
}

// The rules stamp a library opens under: a bad rules file gates it on
// RulesStamp::none(), so no row reads Ready under the defaults the settings
// still hold.
core::RulesStamp open_rules_stamp(const app::Settings& settings, const std::string& rules_error) {
    return rules_error.empty() ? core::RulesStamp::of(settings.rules) : core::RulesStamp::none();
}

}  // namespace

void set_steam_folder_for_test(std::string folder) { g_steam_folder_for_test = std::move(folder); }

AppState::AppState() : AppState(load_startup_settings()) {}

AppState::AppState(StartupSettings start)
    : AppState(std::move(start.settings), nullptr, std::move(start.settings_error)) {
    rules_error = std::move(start.rules_error);
    set_stage_tour_install(std::move(start.install));
    start_store_open(game_mode(), settings, rules_error, stage_tour_install_);
    startup_open_pending_ = jobs_.held(JobKind::StoreOpen);
    // "auto scan both libraries on startup" (session
    // e9d7e7c6-8e21-4827-88e2-8b996d90625e): tick() scans the other mode's
    // library once the open one's own startup scan is done.
    other_library_scan_due_ = true;
    // The startup searches for Stage Tour's install once, whichever mode
    // opens: here when Stage Tour is the other library, as
    // load_startup_settings does when it is the open one.
    startup_other_install_ =
        app::game_rules(app::other_game(game_mode())).song_source == LibraryKind::GameInstall
            ? search_stage_tour_install()
            : stage_tour_install_;
}

// The store opens on its own thread, so the window draws while an old file
// upgrades, under open_rules_stamp.
void AppState::start_store_open(app::GameMode mode, const app::Settings& open_settings,
                                const std::string& open_rules_error,
                                const stagetour::InstallSearch& install) {
    const bool stage_tour = mode == app::GameMode::StageTour;
    // With no Stage Tour install the mode holds no store, and the window shows
    // the install's reason instead (stage_tour_without_install).
    if (stage_tour && !install.found()) return;
    jobs_.start_store_open(app::db_path(mode), mode, open_rules_stamp(open_settings, open_rules_error),
                           open_settings);
}

void AppState::start_other_library_scan() {
    if (!other_library_scan_due_) return;
    // One after the other: the open library's startup scan goes first, and a
    // switch still under way settles which library is the other one.
    if (jobs_.held(JobKind::StoreOpen) || pending_mode_ || scan_coming()) return;
    other_library_scan_due_ = false;
    using Skip = OtherLibraryScanSkip;
    OtherLibraryScan& other = other_library_scan_.emplace();
    other.mode = app::other_game(game_mode());
    // That mode's own settings and rules, as its open would read them.
    const StartupSettings start = load_startup_settings(other.mode);
    // can_scan's rule: a refused settings file scans nothing (D276 item 1).
    // A failure, so it fails loudly ("the preview never breaks silently, it
    // always fails loudly", session e9d7e7c6-8e21-4827-88e2-8b996d90625e),
    // naming that mode's own file.
    if (!start.settings_error.empty()) {
        other.skip = Skip::SettingsFileError;
        other.reason = start.settings_error;
        add_problem(other.mode, app::ini_file_tool_text(app::settings_file_name(other.mode),
                                                        std::runtime_error(start.settings_error)));
        return;
    }
    ScanStoreToOpen target{app::db_path(other.mode),
                           open_rules_stamp(start.settings, start.rules_error),
                           app::store_results(other.mode)};
    if (app::game_rules(other.mode).song_source == LibraryKind::GameInstall) {
        // The startup's own search, whichever mode has been switched to since.
        const stagetour::InstallSearch& install = startup_other_install_;
        if (!install.found()) {
            other.skip = Skip::NoStageTourInstall;
            other.reason = install.reason;
            return;
        }
        jobs_.start_other_library_scan(stage_tour_place_of(install), std::move(target));
        return;
    }
    if (start.settings.chartfolders.empty()) {
        other.skip = Skip::NoChartFolders;
        return;
    }
    // The open library's scan refuses on the same answer, with the same
    // sentence (scan_blocked_by_missing_folder); User, as the open library's
    // own startup scan of a current library asks.
    if (const std::optional<std::string> missing =
            app::first_missing_chart_folder(start.settings.chartfolders)) {
        other.skip = Skip::MissingChartFolder;
        other.reason = *missing;
        add_problem(other.mode, app::library_scan_blocked_notice(*missing, app::ScanAsker::User));
        return;
    }
    jobs_.start_other_library_scan(start.settings.chartfolders, std::move(target));
}

void AppState::add_problem(app::GameMode game, std::string message) {
    const StatusLine& line = status_line(game);
    if (line.is_problem && !line.message.empty()) message = line.message + "\n" + message;
    set_problem(game, std::move(message));
}

std::optional<ScanProgress> AppState::other_library_scan_progress() const {
    return jobs_.other_library_scan_snapshot();
}

void AppState::cancel_other_library_scan() { jobs_.cancel(JobKind::OtherLibraryScan); }

const ScanProgress* AppState::other_library_scan_result_to_show() const {
    if (!other_library_scan_ || !other_library_scan_->result) return nullptr;
    // "Stage Tour tab only" (session 89dc36b0-da5b-44ab-a547-79f1d61fcc9e):
    // a library's scan result shows on its own game's tab.
    if (other_library_scan_->mode != game_mode()) return nullptr;
    return &*other_library_scan_->result;
}

void AppState::dismiss_other_library_scan_result() {
    if (other_library_scan_) other_library_scan_->result.reset();
}

void AppState::collect_other_library_scan() {
    if (!jobs_.finished(JobKind::OtherLibraryScan)) return;
    std::optional<ScanProgress> done = jobs_.other_library_scan_snapshot();
    if (other_library_scan_) other_library_scan_->result = std::move(done);
    jobs_.drop(JobKind::OtherLibraryScan);
}

bool AppState::other_library_scan_held() const { return jobs_.held(JobKind::OtherLibraryScan); }

AppState::AppState(app::Settings initial_settings,
                   std::unique_ptr<store::RecordStore> initial_store)
    : AppState(std::move(initial_settings), std::move(initial_store), std::string()) {}

AppState::AppState(app::Settings initial_settings,
                   std::unique_ptr<store::RecordStore> initial_store,
                   std::string initial_settings_error)
    : settings(std::move(initial_settings)),
      store(std::move(initial_store)),
      settings_error(std::move(initial_settings_error)),
      update_public_key(app::kUpdatePublicKey),
      committed_settings_(settings) {
    // The injecting form's store was opened for the open mode (game_mode).
    // No store: the default constructor's open job brings it, and the
    // library with it (collect_store_open).
    if (store) reload_library();
    start_updates();
}

// Out-of-line so the unique_ptr<PreviewController> can be a forward declaration
// in the header (its destructor needs the full type, which lives here).
AppState::~AppState() { flush_settings(); }  // an edit in progress still lands

StoreOpenProgress AppState::store_open_progress() const { return jobs_.store_open_progress(); }

bool AppState::store_open_shown() const {
    return jobs_.working(JobKind::StoreOpen) && progress_delay_passed(jobs_.store_open_elapsed_s());
}

void AppState::wait_store_open() {
    // A failed Stage Tour open at a start starts Clone Hero's
    // (collect_store_open), and a waiting switch starts its open here as
    // tick() would, so the loop waits for those too.
    for (;;) {
        start_mode_switch_open();
        if (!jobs_.held(JobKind::StoreOpen)) return;
        jobs_.wait_store_open();
        collect_store_open();
        // A switch's finished open that still waits for the old store's
        // jobs stays uncollected: nothing here can end that wait.
        if (jobs_.held(JobKind::StoreOpen)) return;
    }
}

void AppState::collect_store_open() {
    if (!jobs_.finished(JobKind::StoreOpen)) return;
    // An open a waiting switch started (start_mode_switch_open) is the new
    // mode's. Its store moves in only once nothing still reads the old one,
    // so the job stays held until then.
    const bool switch_open = pending_start_.has_value();
    if (switch_open && jobs_.store_open_ok() && store_in_use()) return;
    std::optional<StoreOpenResult> opened = jobs_.take_store_open();
    if (!opened) return;
    if (!opened->ok) {
        // The mode is saved before its store opens, so a Stage Tour store
        // that closed Hydra would close it on every start. It goes back to
        // Clone Hero instead, which is remembered again. The choice reads
        // the mode the job opened: while a switch opens, the open mode is
        // still the old one.
        if (opened->mode == app::GameMode::StageTour) {
            stage_tour_open_error_ = opened->failure;
            if (switch_open) {
                // Clone Hero's store, settings and library never left, so
                // dropping the switch is the whole way back. The song and
                // the report builds the click stopped end as they would have
                // at the click.
                end_switch_holds();
                pending_mode_.reset();
                pending_start_.reset();
                remember_game_mode(app::GameMode::CloneHero);
            } else {
                // startup_open_pending_ stays set, so Clone Hero's open asks
                // for the startup's scan.
                begin_mode_switch(app::GameMode::CloneHero);
            }
            return;
        }
        store_open_error_ = opened->failure;
        return;
    }
    if (switch_open) finish_mode_switch();
    take_opened_store(*opened);
}

void AppState::take_opened_store(StoreOpenResult& opened) {
    store = std::move(opened.store);
    library = std::move(opened.library);
    library.set_query(search, app::game_rules(game_mode()));
    startup_notice_ = std::move(opened.startup_notice);
    // Only the window's startup open asks for a scan (startup_open_pending_);
    // a switch the user asks for asks for none here. A set-aside file asks
    // for its scan when its box closes (startup_notice_closed), so it never
    // asks here too.
    const bool startup_open = std::exchange(startup_open_pending_, false);
    if (startup_open && startup_notice_.empty()) request_rescan_on_open(/*older_version=*/false);
    // The library read failed after the store opened: the same problem line
    // a failed reload shows, over an empty library. Set after the scan's ask,
    // so a missing chart folder's line does not replace it.
    if (!opened.library_problem.empty()) set_problem(opened.library_problem);
}

void AppState::request_rescan_on_open(bool older_version) {
    // When start_scan would refuse, ask for nothing: the open's marks would
    // otherwise wait for a later scan the app did not start.
    if (!can_scan()) return;
    // Checked here as well as in start_scan, so the open asks for no scan and
    // its marks never wait for one.
    if (scan_blocked_by_missing_folder(older_version ? app::ScanAsker::Open
                                                     : app::ScanAsker::User))
        return;
    request_scan = true;
    scan_started_by_open = true;
    scan_for_older_version = older_version;
}

void AppState::clear_open_scan_marks() {
    scan_started_by_open = false;
    scan_for_older_version = false;
}

bool AppState::scan_blocked_by_missing_folder(app::ScanAsker asker) {
    // A Stage Tour scan reads no chart folder.
    if (stage_tour_mode()) return false;
    const std::optional<std::string> missing =
        app::first_missing_chart_folder(settings.chartfolders);
    if (!missing) return false;
    set_problem(app::library_scan_blocked_notice(*missing, asker));
    return true;
}

void AppState::startup_notice_closed() {
    if (startup_notice_.empty()) return;
    startup_notice_.clear();
    // The fresh library is empty; the chart folders came from the ini, so
    // the scan finds the same songs. An older Hydra made the file set aside,
    // so this scan's refusal is worded for that (D268).
    request_rescan_on_open(/*older_version=*/true);
}

void AppState::set_render_device(ID3D11Device* device, ID3D11DeviceContext* context) {
    render_device_ = device;
    render_context_ = context;
}

PreviewController* AppState::preview_controller() {
    if (!preview && render_device_) {
        preview = std::make_unique<PreviewController>(render_device_, render_context_);
        preview->set_stage_tour_finder(stage_tour_finder());
    }
    return preview.get();
}

StageTourFinder AppState::stage_tour_finder() const {
    if (!stage_tour_install_.found()) return {};
    const StageTourPlace place = stage_tour_place();
    return [place] { return place; };
}

StageTourPlace AppState::stage_tour_place() const { return stage_tour_place_of(stage_tour_install_); }

void AppState::set_stage_tour_install(stagetour::InstallSearch install) {
    stage_tour_install_ = std::move(install);
    if (preview) preview->set_stage_tour_finder(stage_tour_finder());
}

bool AppState::read_store(const std::function<void()>& read) {
    try {
        read();
        return true;
    } catch (const std::exception& e) {
        set_problem(app::plain_error(e));
        return false;
    }
}

void AppState::reload_library() {
    if (!store) return;
    const std::string problem = read_library(*store, settings, library);
    library.set_query(search, app::game_rules(game_mode()));
    if (!problem.empty()) set_problem(problem);
    follow_selected_row();
}

// The open song panel follows its library row after a reload (a rescan, or
// reidentify_chart after a click found edited files): its entry is read
// again by row_key, the lookup select uses (D114 item 7). A chart the reload
// dropped keeps the panel as it was.
void AppState::follow_selected_row() {
    if (!open_song_entry()) return;
    for (const LibraryRow& r : library.rows()) {
        if (!is_selected_row(r.entry)) continue;
        if (std::optional<store::ChartLibraryEntry> entry = read_entry(row_key(r.entry), r.entry.md5))
            open_song_.replace(std::move(*entry));
        return;
    }
}

const LibraryChart* AppState::library_row_for(const std::string& key) const {
    for (const LibraryRow& r : library.rows())
        if (row_key(r.entry) == key) return &r.entry;
    return nullptr;
}

std::optional<store::ChartLibraryEntry> AppState::read_entry(const std::string& key,
                                                             const store::ChartHash& md5) {
    if (!store) return std::nullopt;
    std::vector<store::ChartLibraryEntry> copies;
    if (!read_store([&] { copies = store->reader().list_chart_library_copies(md5); }))
        return std::nullopt;
    for (store::ChartLibraryEntry& copy : copies)
        if (row_key(copy) == key) return std::move(copy);
    return std::nullopt;
}

void AppState::read_summaries_in_place() {
    if (!store) return;
    read_store([&] { read_library_summaries(store->reader(), settings, library); });
}

void AppState::refresh_library_summaries() {
    read_summaries_in_place();
    library.sort_if_out_of_date();
}

bool AppState::refresh_library_row(const store::ChartHash& md5) {
    if (!store) return false;
    bool changed = false;
    read_store([&] {
        changed =
            library.set_summary_for(md5, store->reader().lookup_one(md5, settings.profile())) > 0;
    });
    return changed;
}

void AppState::set_search(std::string text) {
    search = std::move(text);
    library.set_query(search, app::game_rules(game_mode()));
}

std::vector<store::ChartLibraryEntry> AppState::library_matches() const {
    if (!store) return {};
    const std::vector<size_t>& matched = library.order();
    // Each matched row's place in the answer, by row_key.
    std::unordered_map<std::string_view, size_t> place;
    place.reserve(matched.size());
    for (size_t k = 0; k < matched.size(); ++k)
        place.emplace(row_key(library.rows()[matched[k]].entry), k);
    std::vector<std::optional<store::ChartLibraryEntry>> found(matched.size());
    for (store::ChartLibraryEntry& e : store->reader().list_chart_library(0, -1)) {  // -1 = no limit
        const auto it = place.find(row_key(e));
        if (it != place.end()) found[it->second] = std::move(e);
    }
    // A row the store no longer lists is left out. The confirm reloads after
    // a scan first (reload_after_scan), so that happens only when that reload
    // failed and said so.
    std::vector<store::ChartLibraryEntry> out;
    out.reserve(matched.size());
    for (std::optional<store::ChartLibraryEntry>& e : found)
        if (e) out.push_back(std::move(*e));
    return out;
}

namespace {

// What the path report and the comparison take from one library row: the
// chart's hash, which says it is listed and, over all rows, how many copies it
// has, and its shown names (place_record in app/report.cpp, collect_dm_rows in
// app/dm_report.cpp). Neither shows a chart's file, folder, album or length.
using ReportedChart = std::array<std::string, 4>;

// Every row's ReportedChart, grouped by chart. The copies of one chart keep
// their scan order, because the first of them names the chart on both reports
// (store::ChartIndex::from_rows); two libraries that list the charts in a
// different order otherwise compare equal.
std::vector<ReportedChart> reported_charts(const LibraryModel& library) {
    std::vector<ReportedChart> out;
    out.reserve(library.rows().size());
    for (const LibraryRow& r : library.rows())
        out.push_back({r.entry.md5.text(), r.title, r.artist, r.charter});
    std::stable_sort(out.begin(), out.end(),
                     [](const ReportedChart& a, const ReportedChart& b) { return a[0] < b[0]; });
    return out;
}

}  // namespace

bool AppState::reload_after_scan() {
    if (scan_reloaded_ || !jobs_.finished(JobKind::Scan)) return false;
    scan_reloaded_ = true;
    // A scan often runs with no report in memory, so the rows are compared
    // only when there is one to mark.
    const bool compare = any_report_to_mark();
    std::vector<ReportedChart> before;
    if (compare) before = reported_charts(library);
    reload_library();
    if (compare && reported_charts(library) != before)
        mark_reports_out_of_date(ReportOutOfDate::Library, /*path=*/true, /*dm=*/true,
                                 std::nullopt);
    return true;
}

void AppState::collect_scan() {
    // Not before the rows are read: a scan that ends between
    // reload_after_scan's look and this one waits for the next frame.
    if (!scan_reloaded_) return;
    std::optional<ScanProgress> done = jobs_.scan_snapshot();
    if (!done || !done->finished) return;
    last_scan = std::move(done);
    jobs_.drop(JobKind::Scan);
    clear_open_scan_marks();
    // Written once: every start of Hydra scans, and a second write would
    // only repeat the file's warning when it cannot be written.
    if (!last_scan->cancelled && !settings.is_rescan) {
        settings.is_rescan = true;
        commit_settings();
    }
    // The path report's question was planned over the rows before the scan.
    // It ends as close_path_report ends it and is asked again, planned over
    // the rows the scan wrote. The job is gone by here, so a question small
    // enough to run unasked can start its batch.
    if (path_report_awaits_confirm()) {
        const PathReportCause cause = report_wait_cause_;
        close_batch_confirm();
        report_wait_ = ReportWait::None;
        request_path_report(cause);
    }
}

void AppState::tick_library(double now) {
    reload_after_scan();
    collect_scan();
    // A batch stores results on its own threads and leaves the store's
    // answer for each chart it saved in its tray (BatchJob::take_saved_rows),
    // so a tick never reads the store and never waits on the batch's saves.
    // The tray is emptied onto the rows at most once per
    // kBatchRefreshSeconds, and on every tick once the batch has ended so the
    // last answers show. The rows hold their order through this.
    bool batch_over = true;  // the finished strip's X can let the job go first
    if (const std::optional<BatchJob::Snapshot> held = jobs_.batch_snapshot()) {
        const BatchJob::Snapshot& snap = *held;
        batch_over = snap.finished;
        // Taken after the snapshot: a finished snapshot means the tray
        // already holds the run's last answers.
        if (snap.finished || now - batch_refreshed_at_ >= kBatchRefreshSeconds) {
            BatchJob::SavedRows saved = jobs_.take_batch_saved_rows();
            if (!saved.answers.empty() || !saved.problem.empty()) {
                batch_refreshed_at_ = now;
                // The open song's panel shows the engine's own result, which
                // a batch under the same settings finds again, so only the
                // rows take the answers. No filed decision says whether the
                // panel should follow a batch instead.
                library.set_summaries_for(saved.answers);
                // A lookup the batch could not make reads as any failed store
                // read does (read_store).
                if (!saved.problem.empty()) set_problem(saved.problem);
            }
        }
        // A run that failed as a whole reports none of the charts its open
        // save group stored (run_batch), so their answers never reach the
        // tray. Once, when it ends, every row is read again; the batch is
        // over, so nothing holds the store. batch_end_sort_due_ is cleared
        // below in this same tick, which keeps it to one read.
        if (snap.finished && batch_end_sort_due_ && !snap.run_error.empty())
            read_summaries_in_place();
    }
    // The list sorts once when a batch ends, however it ended. It goes by the
    // same snapshot as the tray taken above, so it can't run ahead of the
    // last answers.
    if (batch_over && batch_end_sort_due_) {
        batch_end_sort_due_ = false;
        library.sort_if_out_of_date();
    }
}

// The rows the library table shows, in its current order and filter.
size_t AppState::view_row_count() const { return library_shown_count(); }

const LibraryChart& AppState::view_row(size_t i) const {
    return library_row_at(i).entry;
}

store::RecordStatus AppState::view_row_status(size_t i) const {
    return library_row_at(i).status;
}

std::optional<size_t> AppState::relative_row(int delta) const {
    if (!open_song_entry() || delta == 0) return std::nullopt;
    const size_t n = view_row_count();
    for (size_t i = 0; i < n; ++i) {
        if (!is_selected_row(view_row(i))) continue;
        const long long j = static_cast<long long>(i) + delta;
        if (j < 0 || j >= static_cast<long long>(n)) return std::nullopt;
        return static_cast<size_t>(j);
    }
    return std::nullopt;
}

bool AppState::can_select_relative(int delta) const { return relative_row(delta).has_value(); }

void AppState::select_relative(int delta) {
    reload_after_scan();  // the neighbour in the rows the store holds now
    if (std::optional<size_t> i = relative_row(delta)) select(view_row(*i), SelectionSource::Step);
}

void AppState::select(const store::ChartLibraryEntry& entry, SelectionSource source) {
    // The previous chart's panel, torn down the one way: a row click or
    // previous / next swaps the song while the panel stays open.
    close_details();
    open_song_.replace(entry);
    last_selection_source = source;
    show_details = true;
    start_view();
}

void AppState::select(const LibraryChart& row, SelectionSource source) {
    // Kept by value: a reload replaces the rows `row` may live in.
    const std::string key = row_key(row);
    store::ChartHash md5 = row.md5;
    if (reload_after_scan()) {
        // The clicked row as the new scan wrote it, which may be under a new
        // hash. None: the scan removed it, and the click opens nothing.
        const LibraryChart* now = library_row_for(key);
        if (!now) return;
        md5 = now->md5;
    }
    // None: the rows are older than the store only when the reload after a
    // scan failed, and that read said so.
    if (std::optional<store::ChartLibraryEntry> entry = read_entry(key, md5)) select(*entry, source);
}

void AppState::close_details() {
    show_details = false;
    // The audio device must stop, and the GPU and decode work must not keep
    // running behind a hidden panel.
    if (preview) preview->close();
    drop_view_job();
    view_box_hold_.reset();
    if (viewed.state == ViewedSong::State::Analyzing) {
        viewed = ViewedSong{};
        record_generation.bump();
    }
    // The next song opened is not a re-analysis, and no held height pads it.
    view_reanalysis_ = false;
    details_ui.headline = {};
    details_ui.path_picker = {};
    // The next open looks at the chart file at once.
    details_ui.file_check.forget();
}

void AppState::drop_view_job() {
    // A click's analysis that hasn't finished is cancelled, and its result,
    // even one that finished this frame, is dropped by generation (D87 item
    // 11). The job writes nothing more once it sees the cancel at one of its
    // checks before a write (ViewJob::write_results); a write it already made
    // still reaches the row when the job is collected (take_view_outcome).
    jobs_.cancel(JobKind::View);
    view_pending = false;
    view_generation.bump();
}

void AppState::release_open_song() {
    close_details();
    open_song_.clear();
    if (viewed.state != ViewedSong::State::None) {
        viewed = ViewedSong{};
        record_generation.bump();
    }
}

void AppState::start_view() {
    // A mode switch that waits to finish starts nothing more on the store it
    // lets go of.
    if (pending_mode_) return;
    view_generation.bump();
    view_requested_at_ = std::chrono::steady_clock::now();
    viewed = ViewedSong{};
    record_generation.bump();
    // A finished job not yet collected is an older request's: let it go,
    // after the window follows what it wrote.
    if (std::optional<ViewResult> older = jobs_.take_view()) take_view_outcome(*older);
    jobs_.cancel(JobKind::View);
    view_pending = false;
    if (!open_song_entry() || !store) {
        view_reanalysis_ = false;
        return;
    }
    // A Stage Tour song has no chart file: it lives in the game's package.
    if (!stage_tour_mode() && !file_exists_utf8(open_song_entry()->notespath)) {
        viewed.state = ViewedSong::State::FileMissing;
        view_reanalysis_ = false;
        return;
    }
    viewed.state = ViewedSong::State::Analyzing;
    // One job at a time: this request waits for the cancelled one to exit.
    if (jobs_.held(JobKind::View))
        view_pending = true;
    else
        launch_view_job();
}

void AppState::launch_view_job() {
    std::optional<StageTourPlace> stage_tour;
    if (stage_tour_mode()) stage_tour = stage_tour_place();
    jobs_.start_view(*open_song_entry(), settings.profile(), settings.to_analysis_settings(),
                     analysis_blocked(), view_generation.n, *store, std::move(stage_tour));
}

void AppState::cancel_view() {
    if (view_pending) {
        // The waiting request never started; the job still running is an
        // older request's, and its result is dropped by generation.
        view_pending = false;
        viewed = ViewedSong{};
        viewed.state = ViewedSong::State::Cancelled;
        view_reanalysis_ = false;
        record_generation.bump();
        return;
    }
    if (view_thread_alive()) jobs_.cancel(JobKind::View);
}

bool AppState::view_thread_alive() const { return jobs_.working(JobKind::View); }

void AppState::dismiss_view_error() {
    if (viewed.state != ViewedSong::State::Failed) return;
    viewed = ViewedSong{};
    record_generation.bump();
}

bool AppState::view_running() const {
    if (view_box_hold_) return view_box_hold_->running;
    return view_pending ||
           (view_thread_alive() && jobs_.view_generation() == view_generation.n);
}

bool AppState::view_cancelling() const {
    if (view_box_hold_) return view_box_hold_->cancelling;
    // The latest request's own job; none while it waits for an older,
    // cancelled one to exit (view_pending).
    return !view_pending && jobs_.view_cancelled();
}

float AppState::view_fraction() const {
    if (view_box_hold_) return view_box_hold_->fraction;
    // view_progress reads -1, the job's own "no report yet", with none held.
    return view_pending ? -1.0f : jobs_.view_progress();
}

double AppState::view_box_clock(double now) const {
    return view_box_hold_ ? view_box_hold_->clock : now;
}

bool AppState::view_holds_space() const {
    return viewed.state == ViewedSong::State::Analyzing && view_reanalysis_;
}

bool AppState::view_progress_shown() const {
    if (view_box_hold_) return view_box_hold_->shown;
    return view_running() &&
           progress_delay_passed(
               std::chrono::duration<double>(std::chrono::steady_clock::now() - view_requested_at_)
                   .count());
}

void AppState::update_view_job() {
    std::optional<ViewResult> job = jobs_.take_view();
    if (!job) return;
    // Whatever happens to the result below, the rows follow what the job
    // wrote first.
    ViewOutcome out = take_view_outcome(*job);
    // The cancelled job has exited, so the latest request starts now.
    if (view_pending) {
        view_pending = false;
        launch_view_job();
        return;
    }
    // A late result from an older request: dropped by generation.
    if (job->generation != view_generation.n) return;

    JobOutcome outcome = job->outcome;
    // The click's one exception to outcome()'s order: a run that finished
    // and was then cancelled is dropped, not shown. That Cancel is the
    // panel's Cancel button (closing the panel drops the run above, by
    // generation). A cancel the job saw before its save saved nothing
    // (ViewJob::write_results); one that came after it is still dropped here,
    // and the row already shows the save (D87 item 11).
    if (outcome == JobOutcome::Done && job->cancelled) outcome = JobOutcome::Cancelled;

    ViewedSong v;
    if (outcome == JobOutcome::Cancelled) {
        v.state = ViewedSong::State::Cancelled;
    } else if (outcome == JobOutcome::Failed) {
        v.state = ViewedSong::State::Failed;
        v.message = std::move(job->message);
        v.error = std::move(job->error);
    } else {
        // A new hash the job could not write failed the job above, with
        // nothing saved (ViewJob::write_results).
        v.dynamics = std::move(out.dynamics);
        v.dynamics_message = std::move(out.dynamics_message);
        v.dynamics_error = std::move(out.dynamics_error);
        const store::ChartHash& song_id = out.stored_id(job->song_md5);
        if (job->analysis_off) {
            v.state = ViewedSong::State::AnalysisOff;
        } else if (!out.analysis) {
            v.state = ViewedSong::State::Failed;
            v.message = std::move(out.analysis_message);
            v.error = std::move(out.analysis_error);
            // The job stored a failure the store remembers; the panel shows
            // the failure either way.
            if (!out.save_error.empty()) set_problem(out.save_error);
        } else {
            if (!out.save_error.empty())
                set_problem("Analyzed, but saving failed. " + out.save_error);
            // The engine's own summary, the one the job's save stored.
            // record_of skips the profile check, so this shows the analysis
            // even when the save refused it for not fitting.
            v.summary = store::record_of(song_id, out.analysis->record).summary();
            v.state = ViewedSong::State::Ready;
            v.timing = out.analysis->song.timing();
            v.chords = hydra::chord_times(out.analysis->song);
            v.reading = job->reading;
            v.song_length_ms = out.length.ms();
            v.record = std::move(out.analysis->record);
        }
    }
    viewed = std::move(v);
    view_reanalysis_ = viewed.ready();
    record_generation.bump();
}

ViewOutcome AppState::take_view_outcome(ViewResult& result) {
    ViewOutcome out = std::move(result.found);
    if (out.wrote_hash) reload_library();  // the panel's entry follows its row (follow_selected_row)
    if (out.wrote_save) {
        refresh_library_row(out.stored_id(result.song_md5));  // its row's Best path cell and chip
        // Both open reports now read an older library (D115 question 4). No
        // batch finished, so the strip names no time.
        mark_reports_out_of_date(ReportOutOfDate::Library, /*path=*/true, /*dm=*/true,
                                 std::nullopt);
    }
    return out;
}

bool AppState::selected_file_ok(double now) {
    if (!open_song_entry()) return false;
    // A Stage Tour song has no chart file to go missing.
    if (stage_tour_mode()) return true;
    const bool ok = details_ui.file_check.check(
        now, [this] { return file_exists_utf8(open_song_entry()->notespath); });
    deadlines.add(details_ui.file_check.next_due());
    return ok;
}

bool AppState::batch_running() const { return jobs_.working(JobKind::Batch); }

bool AppState::scan_running() const { return jobs_.working(JobKind::Scan); }

bool AppState::scan_coming() const {
    return request_scan || jobs_.held(JobKind::Scan) || !startup_notice_.empty();
}

std::optional<ScanProgress> AppState::scan_progress() const { return jobs_.scan_snapshot(); }

bool AppState::scan_held() const { return jobs_.held(JobKind::Scan); }

void AppState::cancel_scan() { jobs_.cancel(JobKind::Scan); }

std::optional<BatchJob::Snapshot> AppState::batch_progress() const { return jobs_.batch_snapshot(); }

bool AppState::batch_cancelled() const { return jobs_.batch_cancelled(); }

void AppState::pause_batch() { jobs_.pause_batch(); }

void AppState::resume_batch() { jobs_.resume_batch(); }

void AppState::stop_batch() { jobs_.stop_batch(); }

void AppState::dismiss_batch() { jobs_.drop(JobKind::Batch); }

AppState::SettingsLock AppState::settings_lock() const {
    return batch_running() ? SettingsLock::Batch : SettingsLock::None;
}

template <class Row>
bool AppState::is_selected_row(const Row& row) const {
    const std::optional<store::ChartLibraryEntry>& open = open_song_entry();
    return open && row_key(row) == row_key(*open);
}
template bool AppState::is_selected_row(const store::ChartLibraryEntry& row) const;
template bool AppState::is_selected_row(const LibraryChart& row) const;

bool AppState::can_scan() const {
    // A scan rewrites the saved library, so a refused settings file, which
    // saves nothing, scans nothing either (D276 item 1). A mode switch that
    // waits to finish starts nothing more on the store it lets go of.
    // A Stage Tour scan reads the install's package, not chart folders.
    return settings_error.empty() && (stage_tour_mode() || !settings.chartfolders.empty()) &&
           !jobs_.held(JobKind::Scan) && !batch_running() && !pending_mode_ &&
           !stage_tour_without_install();
}

bool AppState::can_switch_mode() const {
    return (store_ready() || stage_tour_without_install()) &&
           settings_lock() == SettingsLock::None && !scan_running() && !other_library_scan_held() &&
           !pending_mode_;
}

bool AppState::stage_tour_without_install() const {
    // No job is asked about: a switch away from this mode opens the new
    // mode's store while this one is still on screen.
    return game_mode() == app::GameMode::StageTour && !store && !stage_tour_install_.found();
}

bool AppState::refuse_for_missing_install() {
    if (!stage_tour_without_install()) return false;
    set_problem(stage_tour_install_.reason);
    return true;
}

bool AppState::set_game_mode(app::GameMode mode) {
    if (mode == game_mode() && !pending_mode_) return true;
    if (!can_switch_mode()) {
        if (batch_running()) set_status(kBatchRunningStatus);
        else if (scan_running() || other_library_scan_held()) set_status(kScanRunningStatus);
        return false;
    }
    // A switch to Stage Tour goes through with no install found: the mode
    // then holds no store (stage_tour_without_install). Its install is
    // searched once its own settings are read (start_mode_switch_open).
    begin_mode_switch(mode);
    return true;
}

void AppState::begin_mode_switch(app::GameMode mode) {
    // An edit not saved yet lands in the old mode's own file.
    flush_settings();
    // Nothing more is asked of the old store: the open song's analysis is
    // cancelled, the confirm closes, a report build stops (parked until it
    // has), and so does a comparison. The open song's panel stays on screen,
    // locked, until the swap lets it go (release_open_song), and a report
    // build stopped here still reads as building until then
    // (path_report_build), so nothing drawn changes at the click. A playing
    // Preview plays on until the swap closes it (render_preview_panel). The
    // click's progress box, a loading Preview's bar and a comparison build
    // keep the look they had too (view_box_hold_,
    // PreviewController::hold_load_progress, dm_stopped_by_switch_).
    if (preview) preview->hold_load_progress();
    view_box_hold_.reset();
    view_box_hold_ = ViewBoxHold{view_running(), view_progress_shown(), view_cancelling(), view_fraction(),
                                 frame_clock_};
    drop_view_job();
    report_stopped_by_switch_ = path_report_build() == ReportBuild::Building;
    close_batch_confirm();
    report_wait_ = ReportWait::None;
    jobs_.park_working(JobKind::Report);
    dm_stopped_by_switch_ = park_dm_report();
    dm_picker_open = false;
    dm_picker_popup_pending = false;
    // The rest of this frame draws the old mode untouched: a later tick()
    // starts the new mode's open (start_mode_switch_open).
    pending_mode_ = mode;
}

std::vector<AppState::BackgroundJob> AppState::background_jobs() const {
    using Store = BackgroundJob::Store;
    using Place = BackgroundJob::Place;
    return {
        // Opens a store of its own, never the one in `store`.
        {jobs_.working(JobKind::StoreOpen), Store::Unused, Place::Current},
        {scan_running(), Store::Held, Place::Current},
        // Opens and holds the other mode's file, never the one in `store`.
        {jobs_.working(JobKind::OtherLibraryScan), Store::Unused, Place::Current},
        {batch_running(), Store::Held, Place::Current},
        // The click's job works until it exits, even when cancelled: tick()
        // still has to collect it, and start a request that waits for it.
        {view_pending || view_thread_alive(), Store::Held, Place::Current},
        {jobs_.working(JobKind::Report), Store::Held, Place::Current},
        {jobs_.working(JobKind::DmFetch), Store::Unused, Place::Current},
        {jobs_.working(JobKind::DmReport), Store::Held, Place::Current},
        {preview && preview->threads_running(), Store::Unused, Place::Current,
         preview && preview->busy()},
        {jobs_.working(JobKind::UpdateCheck), Store::Unused, Place::Current},
        {jobs_.working(JobKind::UpdateDownload), Store::Unused, Place::Current},
        {jobs_.parked_unfinished(JobKind::Report), Store::Held, Place::Parked},
        {jobs_.parked_unfinished(JobKind::DmReport), Store::Held, Place::Parked},
        {jobs_.parked_unfinished(JobKind::DmFetch), Store::Unused, Place::Parked},
    };
}

bool AppState::store_in_use() const {
    const std::vector<BackgroundJob> jobs = background_jobs();
    return std::any_of(jobs.begin(), jobs.end(), [](const BackgroundJob& j) {
        return j.working && j.store == BackgroundJob::Store::Held;
    });
}

bool AppState::any_job_running() const {
    const std::vector<BackgroundJob> jobs = background_jobs();
    return std::any_of(jobs.begin(), jobs.end(), [](const BackgroundJob& j) {
        return (j.working || j.uncollected) && j.place == BackgroundJob::Place::Current;
    });
}

void AppState::start_mode_switch_open() {
    if (!pending_mode_ || pending_start_ || jobs_.held(JobKind::StoreOpen) || store_in_use()) return;
    const app::GameMode mode = *pending_mode_;
    // The new mode's settings and rules are read without touching the open
    // mode's; they move in at the swap (finish_mode_switch).
    StartupSettings start = load_startup_settings(mode);
    // The one-time Safe paths switch runs before the store open takes these
    // settings; the file is saved at the swap (finish_mode_switch).
    start.version_adopted = app::adopt_running_version(start.settings);
    if (mode == app::GameMode::StageTour) start.install = search_stage_tour_install();
    remember_game_mode(mode);
    start_store_open(mode, start.settings, start.rules_error, start.install);
    pending_start_ = std::move(start);
    // Stage Tour with no install has no store to open, so nothing is waited
    // for (stage_tour_without_install).
    if (!jobs_.held(JobKind::StoreOpen)) finish_mode_switch();
}

void AppState::finish_mode_switch() {
    const app::GameMode mode = *pending_mode_;
    StartupSettings start = std::move(*pending_start_);
    pending_start_.reset();
    // The song panel the wait kept on screen goes with the old mode.
    end_switch_holds();
    // Every job left has finished, and each holds the old store: they go
    // before it does, with the reports they built from it.
    jobs_.drop(JobKind::Scan);
    jobs_.drop(JobKind::Batch);
    jobs_.drop(JobKind::View);
    jobs_.drop(JobKind::Report);
    jobs_.drop(JobKind::DmReport);
    jobs_.join_parked(JobKind::Report);
    jobs_.join_parked(JobKind::DmReport);
    path_report = PathReportSlot{};
    dm_report = DmReportSlot{};
    report_started = false;
    batch_end_sort_due_ = false;
    request_scan = false;
    clear_open_scan_marks();
    last_scan.reset();  // the old mode's library
    scan_reloaded_ = true;
    store.reset();
    library = LibraryModel{};
    // The fresh model reads the table header's sort on its first frame.
    library_ui.sort_synced = false;

    app::set_game_mode(mode);
    settings = std::move(start.settings);
    committed_settings_ = settings;
    settings_unsaved_ = false;
    settings_error = std::move(start.settings_error);
    rules_error = std::move(start.rules_error);
    // The one-time Safe paths switch start_mode_switch_open made reaches the
    // new mode's own file. Here, after app::set_game_mode and settings_error,
    // because save_settings writes the open mode's file and skips one that
    // failed to load.
    if (start.version_adopted) save_settings();
    if (mode == app::GameMode::StageTour) set_stage_tour_install(std::move(start.install));
    // Cleared before the new store moves in: the startup open's scan request
    // (take_opened_store), which a failed Stage Tour start's Clone Hero open
    // makes here, asks can_scan, which refuses while a switch waits.
    pending_mode_.reset();
}

std::vector<AnalysisOffLine> AppState::analysis_off_lines() const {
    std::vector<AnalysisOffLine> lines;
    if (!settings_error.empty()) lines.push_back({app::settings_off_sentence(), settings_error});
    if (!rules_error.empty()) lines.push_back({app::kAnalysisOffSentence, rules_error});
    return lines;
}

bool AppState::can_analyze() const {
    // No scan job at all, not only none running: a scan that ended this frame
    // has not had its rows read yet (collect_scan), and a plan made before it
    // must not start.
    return !analysis_blocked() && !batch_running() && !jobs_.held(JobKind::Scan) && !pending_mode_ &&
           !stage_tour_without_install();
}

FrameSignals AppState::frame_signals() const {
    FrameSignals s;
    // `uncollected` does not count here: a frame that does not draw the
    // Preview tab brings its job no nearer to being collected, and the first
    // frame that does draw the tab collects it.
    const std::vector<BackgroundJob> jobs = background_jobs();
    s.working = std::any_of(jobs.begin(), jobs.end(), [](const BackgroundJob& j) {
        return j.working && j.place == BackgroundJob::Place::Current;
    });
    s.playing = preview && preview->playing();
    // Parked jobs are left out above, and a switch waits for them.
    s.switching = mode_switch_pending();
    s.installing = static_cast<bool>(installer_ended_);  // tick_updates asks it every frame
    s.jobs_started = jobs_started();
    s.deadline = deadlines.nearest();
    return s;
}

void AppState::tick(double now) {
    frame_clock_ = now;
    deadlines.clear();  // the views add theirs again as they draw
    collect_store_open();
    collect_other_library_scan();
    start_other_library_scan();
    if (!show_details && details_ui.prev_open) close_details();
    details_ui.prev_open = show_details;
    update_view_job();
    start_mode_switch_open();
    tick_updates();
    if (open_report_when_shown_ && path_report_button_shown()) {
        open_report_when_shown_ = false;
        show_path_report();
    }
}

void AppState::select_chart(const store::ChartHash& hyhash) {
    if (!store) return;
    reload_after_scan();  // the copies the store holds now
    // Ids are lowercase hex everywhere (the scan writes them, the store
    // lowercases old ones), so a copy is an exact match.
    const std::vector<LibraryRow>& rows = library.rows();
    auto is_copy = [&](size_t i) { return rows[i].entry.md5 == hyhash; };
    // The first copy the table shows; a copy the search or chip hides is
    // still the chart, so the rest of the library comes after.
    for (size_t i : library.order()) {
        if (is_copy(i)) {
            select(rows[i].entry, SelectionSource::Elsewhere);
            return;
        }
    }
    // Every copy is hidden: the first copy by name (LibraryOrder::ByName), as
    // the user ruled (docs/agents/rulings/ui-and-display.md, "Keep today's
    // pick"). The rows are not kept in that order, so the store lists
    // this chart's copies in it.
    std::vector<store::ChartLibraryEntry> copies;
    if (!read_store([&] { copies = store->reader().list_chart_library_copies(hyhash); })) return;
    for (const store::ChartLibraryEntry& copy : copies) {
        if (const LibraryChart* row = library_row_for(row_key(copy))) {
            select(*row, SelectionSource::Elsewhere);
            return;
        }
    }
}

void AppState::start_scan() {
    if (refuse_for_missing_install()) return;
    if (!can_scan()) {
        // The toolbar's button is off during a batch or a scan, but "Scan now"
        // and the panel's "Rescan library" ask from here: say why nothing
        // happened.
        if (batch_running()) set_status(kBatchRunningStatus);
        else if (scan_running()) set_status(kScanRunningStatus);
        // The scan the app asked for on open never started, so its marks must
        // not wait for a later scan the user starts. A scan already running
        // keeps its own.
        if (!jobs_.held(JobKind::Scan)) clear_open_scan_marks();
        return;
    }
    // Every scan, the button's included, stops here, so the toolbar's button
    // stays on and the click shows the notice instead (D266). ScanAsker says
    // which scan gets which sentence (D268).
    if (scan_blocked_by_missing_folder(scan_for_older_version ? app::ScanAsker::Open
                                                              : app::ScanAsker::User)) {
        clear_open_scan_marks();
        return;
    }
    last_scan.reset();
    scan_reloaded_ = false;
    if (stage_tour_mode())
        jobs_.start_scan(stage_tour_place(), *store);
    else
        jobs_.start_scan(settings.chartfolders, *store);
}

void AppState::open_batch_confirm() {
    if (refuse_for_missing_install()) return;
    // Exactly the rows on screen (library_matches). The plans made here are
    // the ones the batch runs (D79), so the confirm, the strip and the
    // finished counts come from one plan. Rows older than the store would
    // count fewer charts than the button's N.
    // The report window's question gives way to the user's own confirm.
    if (path_report_awaits_confirm()) decline_report_batch();
    reload_after_scan();
    if (!plan_batches([&] { return library_matches(); })) {
        // The database failed: the confirm stays closed (D72 item 4).
        close_batch_confirm();
        return;
    }
    batch_confirm_pending = true;
}

bool AppState::plan_batches(const std::function<std::vector<app::ScanItem>()>& list_items) {
    const app::BatchRun run = settings.batch_run();
    return read_store([&] {
        const std::vector<app::ScanItem> items = list_items();
        batch_plan = app::plan_batch(items, app::charts_with_result(store->reader(), run, false));
        batch_redo_plan =
            app::plan_batch(items, app::charts_with_result(store->reader(), run, true));
    });
}

void AppState::close_batch_confirm() {
    batch_confirm_pending = false;
    batch_plan = {};
    batch_redo_plan = {};
}

std::string AppState::batch_question(bool redo) const {
    // Library rows, each copy of a chart counted, like the library's own
    // counts (D76). What runs is the plan `redo` picks (D79).
    const int64_t with = batch_scope_with_result();
    const int64_t to_run = batch_plan_for(redo).todo_rows();
    const GameRules& game = app::game_rules(game_mode());
    if (to_run == 0) return std::string("Every ") + game.song_word + " here already has a result.";
    if (redo && with > 0)
        return "Analyze " + counted(to_run, game.song_word, game.songs_word) + ", re-analyzing " +
               group_thousands(with) + " that already " + has_have(with) + " a result?";
    return "Analyze " + counted(to_run, game.song_word, game.songs_word) + " that " + has_have(to_run) +
           " no result yet?";
}

void AppState::start_batch(bool redo) {
    if (refuse_for_missing_install()) return;
    if (!can_analyze()) return;
    // A direct call (a test) has no confirm open: plan here. When the store
    // can't answer, the confirm stays closed and nothing starts.
    if (!batch_confirm_pending) open_batch_confirm();
    if (!batch_confirm_pending) return;
    // Exactly the plan the confirm counted -- not a search string that SQL
    // would match differently from the library's own search, and not a
    // second store read.
    app::BatchPlan plan = redo ? std::move(batch_redo_plan) : std::move(batch_plan);
    close_batch_confirm();
    report_started = false;
    batch_refreshed_at_ = -1.0;
    batch_end_sort_due_ = true;
    batch_finish_seen_ = false;
    std::optional<StageTourPlace> stage_tour;
    if (stage_tour_mode()) stage_tour = stage_tour_place();
    jobs_.start_batch(std::move(plan), settings.batch_run(), *store, std::move(stage_tour));
}

void AppState::update_background_jobs() {
    settle_report_wait();
    if (!batch_finish_seen_ && jobs_.finished(JobKind::Batch)) {
        batch_finish_seen_ = true;
        // tick_library puts the batch's last answers on their rows once it
        // ends. Stopped
        // or not, the run stored results, so both reports in memory now
        // read an older library (D103). Their windows name this moment as
        // the batch's finish time (D103 item 21).
        mark_reports_out_of_date(ReportOutOfDate::Library, /*path=*/true, /*dm=*/true,
                                 std::chrono::system_clock::now());
        // One path report per finished run. A stopped run keeps its results
        // but builds no report: a report of part of the library would read
        // as the whole of it.
        const bool stopped = jobs_.batch_cancelled();
        const bool waited = path_report_waits_on_batch();
        if (!stopped && !report_started) {
            report_started = true;
            // The report lists the records the batch filed: its cap and lens,
            // not whatever the analysis settings hold now, analyzed under the
            // batch's settings. A report that waited on this batch is the
            // window's own build, with the window's cause.
            launch_path_report(jobs_.batch_run(),
                               waited ? report_wait_cause_ : PathReportCause::Batch);
        }
        if (waited) {
            // A wait on a stopped batch ends as a cancelled build: Try again.
            if (stopped) path_report.mark_cancelled();
            report_wait_ = ReportWait::None;
        }
    }

    collect_path_report();
    collect_dm_report();

    // Let go of cancelled jobs once they have returned.
    jobs_.sweep_parked();
}

void AppState::cancel_dm_fetch() { jobs_.cancel_dm_fetch(); }

bool AppState::dm_fetch_working() const { return jobs_.working(JobKind::DmFetch); }

bool AppState::dm_fetch_finished() const { return jobs_.finished(JobKind::DmFetch); }

bool AppState::dm_fetch_ok() const { return jobs_.dm_fetch_ok(); }

std::string AppState::dm_fetch_message() const { return jobs_.dm_fetch_message(); }

std::string AppState::dm_fetch_error() const { return jobs_.dm_fetch_error(); }

void AppState::dismiss_dm_fetch() { jobs_.drop(JobKind::DmFetch); }

void AppState::land_dm_fetch_users() {
    // A list the picker already holds stays; an empty fetch replaces nothing.
    std::vector<net::DmUser> users = jobs_.take_dm_fetch_users();
    if (dm_users.empty() && !users.empty()) dm_users = std::move(users);
    jobs_.drop(JobKind::DmFetch);
}

void AppState::cancel_dm_report() {
    if (park_dm_report()) dm_report.mark_cancelled();
}

bool AppState::park_dm_report() {
    if (!jobs_.held(JobKind::DmReport)) return false;
    // One that already finished has its result: keep it, not the cancel.
    if (jobs_.finished(JobKind::DmReport)) {
        collect_dm_report();
        return false;
    }
    jobs_.cancel_and_park_dm_report();
    return true;
}

void AppState::end_switch_holds() {
    release_open_song();
    report_stopped_by_switch_ = false;
    if (dm_stopped_by_switch_) dm_report.mark_cancelled();
    dm_stopped_by_switch_ = false;
}

void AppState::start_dm_fetch() {
    if (jobs_.working(JobKind::DmFetch)) return;
    dm_users.clear();
    jobs_.start_dm_fetch();
}

void AppState::reopen_dm_picker() {
    dm_picker_open = true;
    dm_picker_popup_pending = true;
    if (dm_users.empty()) start_dm_fetch();
}

void AppState::start_dm_report(const std::string& discord_id, const std::string& username) {
    if (!dm_comparison_offered()) return;
    // A new player replaces one still building (D103 item 9). Parked, never
    // joined here.
    jobs_.park_working(JobKind::DmReport);
    jobs_.drop(JobKind::DmReport);
    dm_player_id_ = discord_id;
    dm_player_name_ = username;
    // Remember the choice so the picker can pre-select it next time.
    settings.dm_last_user = discord_id;
    commit_settings();
    dm_report.window_open = true;
    launch_dm_report();
}

void AppState::export_report(const app::xlsx::Sheet& sheet, const std::string& file_name,
                             void* owner, ExportNote& note) {
    bool failed = false;
    // Excel's own name for an .xlsx file.
    const std::optional<std::string> file = browse_for_save_file(
        static_cast<HWND>(owner), {FileTypeFilter{L"Excel Workbook", L"*.xlsx"}}, L"xlsx",
        &failed, SaveDialogStart{file_name, settings.export_folder});
    if (failed) {
        note = {kExportDialogFailedText, true};
        return;
    }
    if (!file) return;  // cancelled
    save_report_export(sheet, *file, note);
}

void AppState::save_report_export(const app::xlsx::Sheet& sheet, const std::string& file,
                                  ExportNote& note) {
    const std::filesystem::path path = std::filesystem::u8path(file);
    try {
        app::report_export::write_sheet(path, sheet);
    } catch (const std::exception& e) {
        note = {app::plain_error(e), true};
        return;
    }
    note = {kExportSavedPrefix + file, false};
    settings.export_folder = path.parent_path().u8string();
    commit_settings();
}

void AppState::request_dm_report() {
    if (!store || dm_player_id_.empty()) return;
    if (jobs_.working(JobKind::DmReport)) return;
    collect_dm_report();  // one that finished this frame lands first
    launch_dm_report();
}

bool AppState::dm_comparison_shown() const { return game_mode() == app::GameMode::CloneHero; }

bool AppState::dm_comparison_offered() const { return dm_comparison_shown() && !pending_mode_; }

void AppState::launch_dm_report() {
    // Every route to a comparison build comes here; Stage Tour has none.
    if (!dm_comparison_offered()) return;
    dm_report.out_of_date_during_build = ReportOutOfDate::None;
    jobs_.start_dm_report(*store, dm_player_id_, dm_player_name_,
                          settings.profile_at_clone_hero_cap());
}

ReportBuild AppState::path_report_build() const {
    if (report_stopped_by_switch_) return ReportBuild::Building;
    if (jobs_.working(JobKind::Report)) return ReportBuild::Building;
    return report_wait_ != ReportWait::None ? ReportBuild::Building : path_report.last_build();
}

bool AppState::path_report_waits_on_batch() const {
    const bool on_batch = report_wait_ == ReportWait::OwnBatch || report_wait_ == ReportWait::Batch;
    return on_batch && jobs_.held(JobKind::Batch);
}

void AppState::settle_report_wait() {
    if (report_wait_ == ReportWait::Confirm && !batch_confirm_pending) {
        // The window's question was answered. Analyze ran the batch, which
        // the report now waits on; Cancel (decline_report_batch) leaves the
        // report to list what is stored.
        if (jobs_.held(JobKind::Batch) && !batch_finish_seen_) {
            report_wait_ = ReportWait::OwnBatch;
        } else {
            report_wait_ = ReportWait::None;
            launch_path_report(settings.batch_run(), report_wait_cause_);
        }
    }
    // The batch was let go before its finish was seen here: nothing says how
    // it ended, so the build counts as cancelled.
    if ((report_wait_ == ReportWait::OwnBatch || report_wait_ == ReportWait::Batch) &&
        !jobs_.held(JobKind::Batch)) {
        report_wait_ = ReportWait::None;
        path_report.mark_cancelled();
    }
}

ReportBuild AppState::dm_report_build() const {
    if (dm_stopped_by_switch_) return ReportBuild::Building;
    return jobs_.working(JobKind::DmReport) ? ReportBuild::Building : dm_report.last_build();
}

void AppState::request_path_report() { request_path_report(PathReportCause::Request); }

void AppState::request_path_report(PathReportCause cause) {
    if (!store || analysis_blocked()) return;
    if (path_report_build() == ReportBuild::Building) return;
    collect_path_report();  // one that finished this frame lands first
    // A batch still running builds the report when it finishes; the window
    // shows its progress meanwhile.
    if (jobs_.held(JobKind::Batch) && !batch_finish_seen_) {
        report_wait_ = ReportWait::Batch;
        report_wait_cause_ = cause;
        return;
    }
    const app::BatchRun run = settings.batch_run();
    // The user's own confirm is open: the report lists what is stored, as
    // the confirm's plans are the user's to run.
    if (batch_confirm_pending) {
        launch_path_report(run, cause);
        return;
    }
    // Every library row, planned as a batch plans it, so the run's counts
    // and the strip's are one plan's (D79).
    reload_after_scan();
    if (!plan_batches([&] { return store->reader().list_chart_library(0, -1); })) {  // -1 = no limit
        // The database failed and the status line says so; the build reads
        // the store too and shows its own failure in the window.
        close_batch_confirm();
        launch_path_report(run, cause);
        return;
    }
    if (batch_plan.todo_rows() == 0) {
        close_batch_confirm();
        launch_path_report(run, cause);
        return;
    }
    // The plans the window's question counts and start_batch runs. The
    // question is the report's own, so the main window's popup stays shut
    // (batch_confirm_in_main_window).
    batch_confirm_pending = true;
    report_wait_cause_ = cause;
    report_wait_ = ReportWait::Confirm;
    // Few enough just run, as the window's Analyze runs them.
    if (batch_plan.todo_rows() <= report_confirm_above) start_path_report_batch();
}

void AppState::start_path_report_batch() {
    if (!path_report_awaits_confirm()) return;
    // The plan the question counted, never redone. A batch that can't start
    // leaves the window asking, its Analyze greyed.
    start_batch(false);
    settle_report_wait();
}

void AppState::decline_report_batch() {
    close_batch_confirm();
    settle_report_wait();
}

void AppState::launch_path_report(app::BatchRun run, PathReportCause cause) {
    // A build still running read an older library: it stops between charts,
    // and waits parked rather than freezing the window until then.
    // start_report parks it.
    jobs_.start_report(*store, std::move(run));
    path_report_cause_ = cause;
    path_report.out_of_date_during_build = ReportOutOfDate::None;
}

void AppState::cancel_path_report() {
    // While the window asks, its Cancel means "don't analyze".
    if (path_report_awaits_confirm()) {
        decline_report_batch();
        return;
    }
    if (jobs_.working(JobKind::Report)) jobs_.cancel(JobKind::Report);
    if (report_wait_ == ReportWait::None) return;
    // The report's own batch stops as the strip's Stop stops it. A batch the
    // user started is the user's to stop.
    if (report_wait_ == ReportWait::OwnBatch) jobs_.stop_batch();
    report_wait_ = ReportWait::None;
    path_report.mark_cancelled();
}

void AppState::show_path_report() {
    path_report.window_open = true;
    if (!path_report.result && path_report_build() == ReportBuild::None)
        request_path_report(PathReportCause::Open);
}

void AppState::close_path_report() {
    // Closing only hides the window, as the comparison's close does (D271
    // item 7). The slot keeps its rows, its outcome and its out-of-date mark,
    // and a build or a batch wait still running carries on and lands.
    path_report.window_open = false;
    path_report.export_note = {};
    // A question the window was asking ends as a "no" that runs nothing
    // (D276 item 6), so no popup takes it up in the main window, and a
    // reopen with nothing built asks again.
    if (!path_report_awaits_confirm()) return;
    close_batch_confirm();
    report_wait_ = ReportWait::None;
}

bool AppState::path_report_offered() const {
    return !library.rows().empty() && !analysis_blocked();
}

bool AppState::path_report_button_shown() const {
    // store_ready: the toolbar is part of the main window, which run_frame
    // draws only once the store is ready. The rest is D103's: a build under
    // way or rows in memory, or path_report_offered.
    return store_ready() && (path_report_build() == ReportBuild::Building ||
                             path_report.result || path_report_offered());
}

void AppState::open_path_report_once_shown() { open_report_when_shown_ = true; }

namespace {

// How a finished report job's outcome (BackgroundJobs::take_report and
// take_dm_report) ends up in its slot. The one spelling both collect_*
// functions share. Returns the job's outcome.
template <class Result>
ReportBuild land_report(ReportSlot<Result>& slot, const ReportOutcome<Result>& job) {
    const ReportOutOfDate during =
        std::exchange(slot.out_of_date_during_build, ReportOutOfDate::None);
    switch (job.outcome) {
        case JobOutcome::Done:
            slot.result = job.result;
            slot.built_at = std::chrono::system_clock::now();
            slot.out_of_date = during;
            slot.mark_ready();
            // The line spoke of the rows just replaced.
            slot.export_note = {};
            break;
        case JobOutcome::Cancelled:
            slot.mark_cancelled();
            break;
        case JobOutcome::Failed:
            slot.mark_failed(job.message, job.error);
            break;
    }
    return slot.last_build();
}

}  // namespace

void AppState::collect_path_report() {
    const std::optional<ReportOutcome<app::report::GeneratedReport>> job = jobs_.take_report();
    if (!job) return;
    const ReportBuild outcome = land_report(path_report, *job);
    // Only new rows carry a cause; a cancelled or failed build leaves the
    // rows, and what they were built for, as they were.
    if (outcome == ReportBuild::Ready)
        path_report.built_on_open = path_report_cause_ == PathReportCause::Open;
    if (path_report_cause_ != PathReportCause::Batch) return;
    // The batch's own report: "Open automatically" opens it (D103 item 13).
    if (outcome == ReportBuild::Ready && settings.auto_open_report)
        path_report.window_open = true;
    // The finished strip shows the outcome. Dismissed before the report
    // landed, the outcome goes to the status line instead.
    if (jobs_.held(JobKind::Batch)) return;
    if (outcome == ReportBuild::Ready)
        set_status(app::kPathReportReady);
    else if (outcome == ReportBuild::Failed)
        set_problem(std::string(app::kPathReportFailed) + " " + path_report.message);
}

void AppState::collect_dm_report() {
    const std::optional<ReportOutcome<app::dm_report::GeneratedDmReport>> job =
        jobs_.take_dm_report();
    if (!job) return;
    land_report(dm_report, *job);
}

bool AppState::any_report_to_mark() const {
    return path_report.result || dm_report.result ||
           path_report_build() == ReportBuild::Building ||
           dm_report_build() == ReportBuild::Building;
}

void AppState::mark_reports_out_of_date(
    ReportOutOfDate reason, bool path, bool dm,
    std::optional<std::chrono::system_clock::time_point> batch_finished) {
    auto mark = [&](auto& slot, bool building) {
        if (!slot.result && !building) return;
        if (slot.result) slot.out_of_date = reason;
        if (building) slot.out_of_date_during_build = reason;
        // A library change no batch made clears an earlier batch's time, or
        // the window's sentence would blame that batch for it.
        if (reason == ReportOutOfDate::Library) slot.batch_finished = batch_finished;
    };
    if (path) mark(path_report, path_report_build() == ReportBuild::Building);
    if (dm) mark(dm_report, dm_report_build() == ReportBuild::Building);
}

void AppState::set_status(app::GameMode game, std::string message) {
    StatusLine& line = status_lines_[game_slot(game)];
    line.message = std::move(message);
    line.is_problem = false;
    line.generation.bump();
}

void AppState::set_problem(app::GameMode game, std::string message) {
    StatusLine& line = status_lines_[game_slot(game)];
    line.message = std::move(message);
    line.is_problem = true;
    line.generation.bump();
}

void AppState::dismiss_status() {
    StatusLine& line = status_lines_[game_slot(game_mode())];
    line.message.clear();
    line.is_problem = false;
    line.generation.bump();
}

void AppState::commit_settings() {
    save_settings();
    apply_settings();
}

void AppState::edit_settings() {
    settings_unsaved_ = true;
    apply_settings();
}

void AppState::flush_settings() {
    if (settings_unsaved_) save_settings();
}

void AppState::save_settings() {
    settings_unsaved_ = false;
    // A refused file keeps its bytes: saving the defaults over it would lose
    // the user's settings (D276 item 1).
    if (!settings_error.empty()) return;
    if (!settings.save())
        set_problem("Settings could not be saved — " + app::ini_path() +
                   " is not writable.");
}

void AppState::apply_settings() {
    // Which record a chart shows is (chart, chart mode, SP cap, lens). When
    // any of the last three moves, every cached lookup is answering the old
    // question and has to be re-asked.
    const app::Settings& before = committed_settings_;
    if (settings.profile() != before.profile()) {
        // The rows themselves come from the scan and stay; their summaries
        // are read again, and the open song is analyzed again under the new
        // settings, as a click would (D90 item 1).
        refresh_library_summaries();
        if (show_details && open_song_entry()) start_view();
    }
    // Each report's own settings_change_touches says whether the change
    // reaches what that report read (D103 item 22).
    mark_reports_out_of_date(ReportOutOfDate::Settings,
                       /*path=*/app::report::settings_change_touches(before, settings),
                       /*dm=*/app::dm_report::settings_change_touches(before, settings));
    committed_settings_ = settings;
}

// ---- updates ----------------------------------------------------------------

namespace {

// The version bar's fixed sentences are in ui/update_job.h.

// "Hydra Deluxe 9.9.9 is available.": the offer's sentence and the resting
// bar's after Later or Skip this version.
std::string available_text(const core::AppVersion& version) {
    return core::named_version(version) + " is available.";
}

}  // namespace

std::string installer_log_path() { return join_folder(update_folder(), "setup.log"); }

void AppState::record_running_version() {
    if (!app::adopt_running_version(settings)) return;
    committed_settings_.safe_paths = settings.safe_paths;
    committed_settings_.last_run_version = settings.last_run_version;
    save_settings();
}

void AppState::start_updates() {
    // The first start after any version change says so once. An empty value
    // is a first start, which has nothing to compare.
    const core::AppVersion running = core::running_version();
    const std::optional<core::AppVersion> last = core::parse_version(settings.last_run_version);
    if (!settings.last_run_version.empty() && last != running)
        set_update_phase(UpdateState::Phase::Updated,
                         "Updated to " + core::named_version(running) + ".");
    record_running_version();
    // The installer a declined start kept goes at the next start.
    try {
        std::error_code ec;
        std::filesystem::remove_all(os_path(update_folder()), ec);
    } catch (const std::exception&) {
        // No temp folder: there is no leftover to remove either.
    }
    check_updates_on_start();
}

void AppState::set_update_phase(UpdateState::Phase phase, std::string text) {
    update.phase = phase;
    update.text = std::move(text);
    update.detail.clear();
}

void AppState::offer_update(const app::UpdateRelease& release) {
    update.release = release;
    set_update_phase(UpdateState::Phase::Offered, available_text(release.version));
}

void AppState::check_updates_on_start() {
    if (jobs_.held(JobKind::UpdateCheck) || !app::installed_by_setup()) return;
    jobs_.start_update_check();
}

bool AppState::update_check_running() const { return jobs_.held(JobKind::UpdateCheck); }

bool AppState::found_release_skipped() const {
    return update.found &&
           core::parse_version(settings.skipped_update_version) == update.found->version;
}

VersionBarStatus AppState::version_bar_status() const {
    using Dot = VersionBarStatus::Dot;
    using LastCheck = UpdateState::LastCheck;
    VersionBarStatus status;
    if (update.phase != UpdateState::Phase::None) {
        // The phase's own sentence; the bar adds its buttons and detail line.
        status.dot = update.phase == UpdateState::Phase::Offered ? Dot::Available : Dot::Neutral;
        status.text = update.text;
        return status;
    }
    if (!app::installed_by_setup()) {
        status.dimmed = kOnlyInstalledChecksText;
        return status;
    }
    if (update_check_running()) {
        status.text = kCheckingForUpdatesText;
        return status;
    }
    if (update.last_check == LastCheck::Failed) {
        status.text = kCouldNotCheckText;
        status.dimmed = update.check_error;
        return status;
    }
    if (update.last_check == LastCheck::Newer && update.found) {
        status.dot = Dot::Available;
        status.text = available_text(update.found->version);
        const bool skipped = found_release_skipped();
        if (skipped) status.dimmed = kSkippedText;
        status.update_button = !skipped;
        return status;
    }
    status.dot = Dot::UpToDate;
    status.text = kUpToDateText;
    return status;
}

const app::UpdateRelease* AppState::bar_release() const {
    if (update.phase != UpdateState::Phase::None) return update.release ? &*update.release : nullptr;
    if (version_bar_status().dot == VersionBarStatus::Dot::Available && update.found)
        return &*update.found;
    return nullptr;
}

void AppState::tick_updates() {
    collect_update_check();
    collect_update_download();
    // The installer closes Hydra through Restart Manager once its UAC prompt
    // is accepted. Its process ending while Hydra still runs means it did
    // not update (decision 10); the download stays for Update to try again.
    if (installer_ended_ && installer_ended_()) {
        installer_ended_ = nullptr;
        set_update_phase(UpdateState::Phase::Declined, kUpdateDeclinedText);
    }
}

void AppState::collect_update_check() {
    const std::optional<UpdateCheckResult> job = jobs_.take_update_check();
    if (!job) return;
    if (job->outcome == JobOutcome::Cancelled) return;
    // What the check found is kept whatever the bar shows, so the Updated
    // note's OK can still offer it (dismiss_update_note).
    if (!job->ok) {
        // A failed check shows in the resting status, with the plain_error
        // sentence; the next start tries again.
        update.last_check = UpdateState::LastCheck::Failed;
        update.check_error = job->message;
        update.found.reset();
        return;
    }
    const app::UpdateRelease& release = job->release;
    update.check_error.clear();
    if (!core::is_newer_version(release.version, core::running_version())) {
        update.last_check = UpdateState::LastCheck::UpToDate;
        update.found.reset();
        return;
    }
    update.last_check = UpdateState::LastCheck::Newer;
    update.found = release;
    // The offer replaces only the resting status; a skipped release is named
    // there, not offered.
    if (update.phase == UpdateState::Phase::None && !found_release_skipped()) offer_update(release);
}

void AppState::update_now() {
    using Phase = UpdateState::Phase;
    if (jobs_.held(JobKind::UpdateDownload)) return;
    // The resting bar's Update starts the download as the offer's does.
    if (update.phase == Phase::None && version_bar_status().update_button) update.release = update.found;
    if (!update.release) return;
    if (update.phase != Phase::None && update.phase != Phase::Offered &&
        update.phase != Phase::Declined && update.phase != Phase::Failed)
        return;
    // After a declined start the kept download is checked again, not fetched.
    const bool reuse = update.phase == Phase::Declined;
    std::string folder;
    try {
        folder = update_folder();
    } catch (const std::exception& e) {
        set_update_phase(Phase::Failed, app::plain_error(e));
        update.detail = app::plain_error_detail(e);
        return;
    }
    jobs_.start_update_download(*update.release, std::move(folder), update_public_key, reuse);
    set_update_phase(Phase::Downloading, "Downloading " + core::named_version(update.release->version) + "...");
}

void AppState::collect_update_download() {
    using Phase = UpdateState::Phase;
    if (!jobs_.held(JobKind::UpdateDownload)) return;
    const std::optional<UpdateDownloadResult> job = jobs_.take_update_download();
    if (!job) {
        if (jobs_.update_download_verifying() && update.phase == Phase::Downloading)
            set_update_phase(Phase::Verifying, kUpdateVerifyingText);
        return;
    }
    switch (job->outcome) {
        case JobOutcome::Cancelled:
            // Decision 4: Cancel goes back to the offer.
            offer_update(*update.release);
            return;
        case JobOutcome::Failed:
            set_update_phase(Phase::Failed, job->message);
            update.detail = job->error;
            return;
        case JobOutcome::Done: break;
    }
    set_update_phase(Phase::Launching, kUpdateLaunchingText);
    try {
        installer_ended_ = launch_installer(job->installer_path, installer_log_path());
    } catch (const std::exception& e) {
        // The user's ruling during T3a: a start that fails is decision 10's
        // state, with Windows' reason under it; the download stays.
        installer_ended_ = nullptr;
        set_update_phase(Phase::Declined, kUpdateDeclinedText);
        update.detail = app::plain_error_detail(e);
    }
}

void AppState::skip_version() {
    if (!update.release || jobs_.held(JobKind::UpdateDownload) ||
        update.phase == UpdateState::Phase::Launching)
        return;
    settings.skipped_update_version = core::version_text(update.release->version);
    committed_settings_.skipped_update_version = settings.skipped_update_version;
    save_settings();
    later();
}

void AppState::later() {
    if (jobs_.held(JobKind::UpdateDownload) || update.phase == UpdateState::Phase::Launching) return;
    update.release.reset();
    set_update_phase(UpdateState::Phase::None, {});
}

void AppState::cancel_update() {
    jobs_.cancel(JobKind::UpdateDownload);
}

void AppState::dismiss_update_note() {
    using Phase = UpdateState::Phase;
    if (update.phase != Phase::Updated) return;
    set_update_phase(Phase::None, {});
    if (update.last_check == UpdateState::LastCheck::Newer && update.found &&
        !found_release_skipped())
        offer_update(*update.found);
}

uint64_t AppState::update_received() const {
    if (!jobs_.held(JobKind::UpdateDownload) || update.phase != UpdateState::Phase::Downloading)
        return 0;
    return jobs_.update_download_received();
}

std::string AppState::update_megabytes_text() const {
    if (update.phase != UpdateState::Phase::Downloading || !update.release) return {};
    char text[64];
    std::snprintf(text, sizeof(text), "%.1f of %.1f MB",
                  static_cast<double>(update_received()) / 1e6,
                  static_cast<double>(update.release->installer_size) / 1e6);
    return text;
}

}  // namespace hydra::ui
