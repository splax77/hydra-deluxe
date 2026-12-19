// hydra_uitest — Hydra's half of the headless GUI test runner
// (docs/agents/ui-testing.md).
//
// The engine (uitest_engine.h) runs a UI with no window and reads it back;
// this file hands it Hydra: the AppState it draws, the hooks the command
// verbs reach Hydra through, the seams, the gates and the helpers every
// test calls. Tests find widgets by label ("Scan library"), click them, and
// read back the app's state and the text on screen. Everything runs on
// scratch files in a temp folder; no browser, sound card, or network is
// touched.

#ifndef HYDRA_TESTS_UI_UITEST_HARNESS_H
#define HYDRA_TESTS_UI_UITEST_HARNESS_H

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The engine first: its Windows headers come before the test engine's.
#include "uitest_engine.h"

#include "../scoped_hook.h"
#include "ui/app_shell.h"
#include "ui/app_state.h"
#include "ui/column_widths.h"
#include "ui/preview_overlay_key.h"


namespace uitest {

// One frame as a FrameRecorder kept it: what it drew, the app's mode and
// switch state, the open song's view state and the Preview's picture once it
// was drawn. Each Preview value is the controller's own accessor, the one the
// panel draws from; with no controller made yet each keeps its default.
struct RecordedFrame {
    std::string text;  // everything the frame drew (Engine::frame_text)
    hydra::app::GameMode mode = hydra::app::GameMode::CloneHero;  // AppState::game_mode()
    bool switch_pending = false;                                  // AppState::mode_switch_pending()
    hydra::ui::ViewedSong::State view_state = hydra::ui::ViewedSong::State::None;  // viewed.state
    hydra::ui::PreviewOverlayKey overlay;  // PreviewController::overlay_path_key()
    bool activations = false;     // PreviewController::has_activations()
    size_t scrub_marks = 0;       // PreviewController::scrub_marks().size()
    bool sp_gauge = false;        // PreviewController::has_sp_gauge()
    int scene_swaps = 0;          // PreviewController::scene_swap_count()
};

struct Harness : Engine {
    // Installs the engine's hooks (EngineHooks) on this harness's AppState.
    Harness();

    // Hydra's scratch files, in the engine's temp_dir.
    std::string db_path;
    std::string ini_path;
    std::string rules_path;
    // Stage Tour's own database and settings, apart from Clone Hero's
    // (app::database_file_name, app::settings_file_name).
    std::string stagetour_db_path;
    std::string stagetour_ini_path;
    // The folder a Stage Tour test writes its made-up Steam tree and builder
    // folder into. reset_app removes it, with the Stage Tour seams.
    std::string stagetour_dir;
    // --db: each test starts from a copy of this database instead of an
    // empty one. The file itself is only read, never opened by the app.
    std::string seed_db;
    // --ini: each test starts from a copy of this settings file instead of
    // scratch_settings(). Copied the same way as seed_db.
    std::string seed_ini;
    // --stagetour-db and --stagetour-ini: Stage Tour's own database and
    // settings start from a copy of these, at stagetour_db_path and
    // stagetour_ini_path, instead of absent. Copied the same way as seed_db.
    std::string seed_stagetour_db;
    std::string seed_stagetour_ini;
    // This process runs the live test (register_live_test sets it), in either
    // exe. searches_real_install reads it.
    bool live = false;

    std::unique_ptr<hydra::ui::AppState> app;
    // Set by reset_app for the one frame that runs with the old app undrawn,
    // so nothing it drew is still waiting to render when it is freed.
    bool app_hidden = false;
    // Where every drawn frame of the app goes while a FrameRecorder lives
    // (EngineHooks::frame_drawn); null otherwise.
    std::vector<RecordedFrame>* recording = nullptr;

    // The live test's pipe, exactly as --pipe gave it. The live channel opens
    // this name and never makes one up.
    std::string pipe_name;
    // The file the process's output goes to: Hydra.exe's attached-mode log.
    // Empty means stdout, as in hydra_uitest. The live hello line reports it.
    std::string log_path;
    // Where a crash's minidump is written, set by whoever installs the crash
    // handler that writes it (hydra_uitest's main). Empty when nothing
    // writes one. The live hello line reports it.
    std::string crash_dump;

    // Headless: Engine::init with Hydra's ImGui options, then Hydra's
    // scratch paths.
    bool init();

    // Attached (Hydra.exe --uitest): Engine::init_attached, then Hydra's
    // scratch paths. main.cpp drives the frames itself and calls
    // ImGuiTestEngine_PostSwap after Present.
    bool init_attached(ID3D11Device* dev, ID3D11DeviceContext* ctx, IDXGISwapChain* swapchain);
    // Queue a test by name or, when `what` names a file, as a script.
    bool queue(const std::string& what);
    // Stop the engine and drop the app (Engine::stop).
    void stop() override;
};

// A seed the command line may give: its flag, what kind of file it names (for
// seed_problem's message), and the Harness field it fills. kSeedFlags is the
// one list of them: hydra_uitest's main and Hydra.exe read their seeds through
// it, seed_problem checks each, and the live test's seed_refused guards each.
struct SeedFlag {
    const char* flag;
    const char* kind;
    std::string Harness::*field;
};
inline constexpr SeedFlag kSeedFlags[] = {
    {"--db", "database", &Harness::seed_db},
    {"--ini", "settings", &Harness::seed_ini},
    {"--stagetour-db", "database", &Harness::seed_stagetour_db},
    {"--stagetour-ini", "settings", &Harness::seed_stagetour_ini},
};
// The kSeedFlags entry for `flag`, or null when it is no seed's flag.
const SeedFlag* find_seed_flag(const std::string& flag);

// Why a seed the command line gave (`flag` is a kSeedFlags flag) cannot be
// used: it is not an existing file. Empty when it can. A mistyped seed would
// otherwise start every test on an empty library or the default settings.
// The one place that decides; hydra_uitest's main and Hydra.exe --uitest/--live
// both ask it.
std::string seed_problem(const std::string& flag, const std::string& path);

// Whether a new start of the app searches this machine's real Stage Tour
// install, as Hydra does: only in the real window's live session (Hydra.exe
// --live, which hydra_start('window') runs), so that session scans the user's
// Stage Tour library at startup like the app. Every other run, headless or a
// checked-in test in the real window (Hydra.exe --uitest), searches a folder
// that never exists, so no test reads this machine's install. reset_app asks
// it; it is the one place that decides.
bool searches_real_install(const Harness& h);

// Why the --live and --pipe flags the command line gave cannot be used
// together: --live needs a pipe name and a pipe name needs --live. Empty when
// they can. The client picks the name; Hydra never makes one up. The one place
// that decides; hydra_uitest's main and Hydra.exe both ask it.
std::string pipe_problem(bool live, const std::string& pipe_name);

// Fresh app state for a test: rewrite the scratch INI from
// scratch_settings() (tests/scratch_settings.h) or copy --ini's seed over it,
// delete the DB or copy --db's seed over it, delete Stage Tour's DB and
// settings or copy their seeds over them, rebuild AppState on those paths
// (start_app, searching the install as searches_real_install says), and
// (re)install the headless seams. Call at the start of TestFunc —
// the GUI thread is parked between frames while TestFunc runs, so swapping
// the AppState here is safe.
// rules_text: the scratch hydra_rules.ini's contents. Empty (the default)
// means no rules file, so every other test runs today's rules.
// wait_store: the app opens its store on a worker thread. True (the default)
// blocks in AppState::wait_store_open until the store is ready, so the test
// can click at once and no frame of the new app has been drawn, and fails the
// test with store_open_failure's text if the open failed. Checked-in tests
// and command files wait this way. A test that looks at the startup screen
// passes false, and a live session waits by drawing instead
// (reset_app_drawing).
// settings_text: the scratch hydra_settings.ini's exact bytes. Empty (the
// default) means the INI described above.
void reset_app(Harness& h, const std::string& rules_text = "", bool wait_store = true,
               const std::string& settings_text = "");

// A new start of the app into h.app, as reset_app and a restart make it: the
// startup's search for Stage Tour's install finds none, and never searches
// this machine's real install. A test's own Steam seam
// (set_steam_folder_for_test) answers every search after the start. With
// `search_installs`, the start searches too, so a test that set that seam first
// starts with the install it wrote (the other library's startup scan finds it),
// and a window session (searches_real_install) starts with the user's own.
void start_app(Harness& h, bool search_installs = false);

// Why the app's store did not open, in the words the startup message box
// would show, or "" when it has not failed. Both waits for the store report
// a failed open through it.
std::string store_open_failure(const Harness& h);

// Yields frames until the app's store is ready, its open has failed,
// `seconds` have passed or the engine is stopping, so the window keeps
// drawing the startup screen meanwhile. A frame with the startup screen's
// words on it lets a StartupDrawn OpenGate go (OpenGate::note_startup_drawn).
// The result's failure is store_open_failure's text.
DrawnStart wait_store_drawing(ImGuiTestContext* ctx, Harness& h, double seconds);

// reset_app without its block, then wait_store_drawing: how a live session
// starts and resets (EngineHooks::reset_drawing).
DrawnStart reset_app_drawing(ImGuiTestContext* ctx, Harness& h, double seconds);

// Register every C++ test (the uitest_<area>.cpp files, in the order
// uitest_tests.cpp fixes) through register_test (uitest_engine.h). Each
// test's UserData is h's Engine.
void register_tests(Harness& h);
// Register the "live" test (uitest_live.cpp), which --live queues: it takes
// command lines from a named pipe. What ends it is run_live's loop
// (uitest_live.cpp). It sets h.live: both exes call it exactly when --live
// was given.
void register_live_test(Harness& h);
// Register the "process-report" test (uitest_processes.cpp), the test of
// report_processes (uitest_engine.h). hydra_uitest's main registers it; the
// file is compiled into that runner only.
void register_process_report_test(Engine& e);

// ---- helpers shared by the tests ------------------------------------------

// The Harness a test runs under (Hydra's tests are all registered on one).
inline Harness& harness(ImGuiTestContext* ctx) {
    return static_cast<Harness&>(engine_of(ctx));
}

// True while a background job is running. AppState::any_job_running owns which
// jobs count.
bool jobs_busy(Harness& h);

// Holds a batch's charts at a gate until the test lets them through. The test
// library analyzes in a blink, so an ungated run can start and finish between
// two frames, and a test that looks at the running batch races it. While a
// gate lives, every batch the app starts runs on `workers` workers (default
// one). Each chart waits at the gate, ticking progress so Stop still reaches
// it, until allow() has let that many charts through, counted in the order
// they reached it. The "Now:" title is set before a chart reaches the gate,
// so with one worker started() == n means chart n is on screen and held.
// With several, started() - allowed is how many are held at once.
// Make the gate before starting the batch. Its destructor opens the gate and
// removes the seam, so a check that fails early leaves nothing stuck.
// Only one gate can exist at a time (it resets shared counters): make it after reset_app.
class BatchGate {
public:
    explicit BatchGate(int workers = 1);
    ~BatchGate();
    BatchGate(const BatchGate&) = delete;
    BatchGate& operator=(const BatchGate&) = delete;
    // Let the first `charts` charts of the run through the gate.
    void allow(int charts);
    // Charts that have reached the gate so far (1 = the first is held there).
    int started() const;

private:
    ScopedHook seam_;
};

// Holds a click's analysis open until the test lets it through. A test chart
// analyzes in a few milliseconds, so a test that looks at the running click
// (its progress box, Cancel, a setting changed under it) would race it. While
// a gate lives, every click's job waits at the gate, ticking progress so
// Cancel and a setting change still stop it, until open(). started() counts
// the jobs that reached it. Make it after reset_app; its destructor opens it
// and removes the seam. Only one gate can exist at a time.
class ViewGate {
public:
    ViewGate();
    ~ViewGate();
    ViewGate(const ViewGate&) = delete;
    ViewGate& operator=(const ViewGate&) = delete;
    void open();
    int started() const;

private:
    ScopedHook seam_;
};

// Holds every path report build before it reads the store until release(),
// so a test can look at the building state. The job copies the hold when it
// is made; the destructor lets any held build go and removes the seam.
class ReportHold {
public:
    ReportHold();
    ~ReportHold();
    ReportHold(const ReportHold&) = delete;
    ReportHold& operator=(const ReportHold&) = delete;
    void release();

private:
    std::optional<ScopedHook> seam_;
};

// Holds every fetch (net::http_get) on the thread that made it until the hold
// goes away or the fetch's job is cancelled, so a test can look at what Hydra
// shows while it waits for a server. The fetch then fails, as every fetch in a
// headless run does; nothing is ever sent, in the real window (Hydra.exe
// --uitest) either. Make it after reset_app, which installs its own fetcher,
// and before the job that fetches.
//
// A job calls the fetcher through the global, not a copy of its own, so the
// destructor lets the fetch go and drops the app, which joins its jobs, before
// the seam is removed. So it is the last thing a test uses the app for, and
// not for a test whose last frame drew the Preview (reset_app says why).
class FetchHold {
public:
    explicit FetchHold(Harness& h);
    ~FetchHold();
    FetchHold(const FetchHold&) = delete;
    FetchHold& operator=(const FetchHold&) = delete;

private:
    Harness& h_;
    ScopedHook seam_;
};

// Holds every scan job built while it lives on its own thread, before the
// scan reads anything, until release(). The job copies the hold when it is
// made; the destructor lets a held scan go and removes the seam, so a check
// that fails early leaves nothing stuck. To hold the scan an open asks for,
// make it before the frame that starts that scan. Only one can exist at a
// time.
class ScanHold {
public:
    ScanHold();
    ~ScanHold();
    ScanHold(const ScanHold&) = delete;
    ScanHold& operator=(const ScanHold&) = delete;
    void release();
    // Scans that have reached the hold (1 = the first is held there).
    int held() const;

private:
    std::optional<ScopedHook> seam_;
};

// Where an OpenGate holds the open, and what lets it go besides open().
enum class OpenHold {
    // At the conversion to records, until open(). Only an old library file
    // reaches that step.
    Conversion,
    // At the library read, which every open reaches, until open().
    LibraryRead,
    // At the library read, until a frame with the startup screen's words on
    // it has been drawn (OpenGate::note_startup_drawn) and the gate's
    // minimum hold has passed. It holds once, at the read's first report;
    // every later report goes through. Code that blocks while the store
    // opens draws no such frame, so the open is held until the gate's own
    // wait gives up.
    StartupDrawn,
};

// Holds the app's store open on its worker thread until the test lets it
// through. A scratch library opens in a blink, so a test that looks at the
// startup screen would race it. While a gate lives, the open's progress waits
// at the gate once it reaches the step `hold` names, until open() or what
// `hold` says. `min_hold_s` is for StartupDrawn only: the least time, in
// seconds, the gate holds before it lets go, counted from when it starts
// holding. The gate's own wait is testwait::kWaitCap on top of that hold;
// past it, the open fails. started() counts the opens that reached it. Make
// it BEFORE reset_app (the open starts in AppState's constructor) and pass
// wait_store=false, or reset through a wait that draws; its destructor opens
// it and removes the seam. Only one gate can exist at a time.
class OpenGate {
public:
    explicit OpenGate(OpenHold hold = OpenHold::Conversion, double min_hold_s = 0);
    ~OpenGate();
    OpenGate(const OpenGate&) = delete;
    OpenGate& operator=(const OpenGate&) = delete;
    void open();
    int started() const;
    // A frame with the startup screen's words on it has been drawn: what
    // lets a StartupDrawn gate go. The wait that draws while the store opens
    // calls it; nothing else does.
    static void note_startup_drawn();

private:
    ScopedHook seam_;
};

// Keeps every frame the app draws while it lives, one RecordedFrame each, in
// draw order. It reads each frame where the engine draws it
// (EngineHooks::frame_drawn), so frames drawn inside one engine action, such
// as the several frames of an ItemClick, are all kept; a wait that polls sees
// only one frame per poll. A frame with no app drawn is not kept. Headless
// only: attached mode draws its own frames, so nothing is kept there. Only
// one recorder can live at a time.
class FrameRecorder {
public:
    explicit FrameRecorder(Harness& h);
    ~FrameRecorder();
    FrameRecorder(const FrameRecorder&) = delete;
    FrameRecorder& operator=(const FrameRecorder&) = delete;
    const std::vector<RecordedFrame>& frames() const { return frames_; }

private:
    Harness& h_;
    std::vector<RecordedFrame> frames_;
};

// How many times `s` appears in visible_text(h).
size_t count_on_screen(Harness& h, const std::string& s);

// The key AppState fields, one per line, each ending in a newline. The
// state verb's text (EngineHooks::state_text).
std::string state_text(Harness& h);

// The pixel size ImGui draws text at now, for a test that measures text itself.
float drawn_font_size();

// ---- the checked-in C++ tests ---------------------------------------------

// One checked-in test: the name --test and --list use, and its body.
struct TestEntry {
    const char* name;
    void (*fn)(ImGuiTestContext*);
};

// Each area file's tests, in the order that file lists them.
const std::vector<TestEntry>& library_tests();       // uitest_library.cpp
const std::vector<TestEntry>& details_tests();       // uitest_details.cpp
const std::vector<TestEntry>& preview_tests();       // uitest_preview.cpp
const std::vector<TestEntry>& batch_report_tests();  // uitest_batch_reports.cpp
const std::vector<TestEntry>& stagetour_tests();     // uitest_stagetour.cpp

// Opens what the Paths tab starts with folded (defined in uitest_paths.cpp),
// for tests outside that file that check the whole tab.
void open_paths_folds(ImGuiTestContext* ctx);

// Steps most tests start with (defined in uitest_harness.cpp).
// Scan testdata/input through the UI and land on the populated library.
void scan_library(ImGuiTestContext* ctx);
// Copies the corpus chart Allister - Overrated (its notes.mid and song.ini)
// into a fresh scratch folder `folder` under the harness's temp dir, makes
// that folder the only song folder and scans it. Returns the chart's copied
// folder; the corpus itself is never touched (defined in uitest_details.cpp).
std::filesystem::path scan_scratch_overrated(ImGuiTestContext* ctx, const std::string& folder);
// Point the ref at the song panel child (//Hydra/##songpanel).
void set_panel_ref(ImGuiTestContext* ctx);
// The longest the open helpers wait for the tabs to settle, in seconds.
constexpr double kSettleWaitSeconds = 300;
// The ref of row `row_index` of app.library.rows() in the library table: the
// row's own ID path (its PushID in library_table.cpp), so it names that one
// row even when other rows carry the same title. Empty when the table is not
// drawn.
std::string library_row_ref(const hydra::ui::AppState& app, size_t row_index);
// Click row `index` of the library view, by library_row_ref, wait for the song panel, point the
// ref at it, and land on its Paths tab. Waits for the tab bar to stop moving
// first (the headline above it grows when the click's record lands and pushes
// the tabs down; a closed ViewGate holds it), so
// without a ViewGate the click's analysis has settled when it returns.
void open_details(ImGuiTestContext* ctx, size_t index);
// open_details with its own wait cap. False when the tabs had not settled
// within `settle_seconds` (the song is open, the Paths tab is not clicked, and
// no failure is recorded); true otherwise, also after an engine action failed.
bool open_details_within(ImGuiTestContext* ctx, size_t index, double settle_seconds);
// Type `search` into the library's search box, then open the row titled `title`.
void open_titled(ImGuiTestContext* ctx, const std::string& search, const std::string& title);
// open_titled's one sequence, which fails no test itself when no shown row has
// that exact title or the tabs do not settle within `settle_seconds`: it
// returns the plain reason (the search, how many rows it shows, a few of their
// titles; or that the analysis is still running). Empty when the row opened,
// or when an engine action failed instead (ctx->IsError(), its reason in the log).
// It picks a row only once the search box's text is the applied search and a
// frame has drawn since, so the list it reads is the one the search shows. It
// opens the first row in view order whose title is `title`; when several rows
// carry it and `note` is given, *note names the row it opened (one line, no
// line break), and is left empty otherwise.
std::string open_titled_reason(ImGuiTestContext* ctx, const std::string& search,
                               const std::string& title,
                               double settle_seconds = kSettleWaitSeconds,
                               std::string* note = nullptr);
// Wait for the open song's analysis (the click, or a setting changed with the
// song open, starts it: D87 item 1, D90 item 1) and check it is Ready. Then
// lands the panel on its Paths tab.
void wait_song_analyzed(ImGuiTestContext* ctx);
// wait_song_analyzed, then checks the record found paths, sets `best` to its
// best path's text, waits for that text to show and checks library row 0
// reads Ready. False when the test must stop there: the wait failed or the
// record has no paths. A failed check of the shown text or the row still
// returns true, as those checks let the test go on.
bool wait_best_path_shown(ImGuiTestContext* ctx, std::string& best);
// Fresh app, scan, open chart 0's details, click Preview and wait up to 10 s
// for the Preview to start; it may still be loading. Check ctx->IsError() after.
void start_preview(ImGuiTestContext* ctx);
// start_preview, then wait for the load and check it has no error. False on error.
bool open_preview(ImGuiTestContext* ctx);
// The narrowest song panel: the library as wide as it goes, which leaves the
// panel kMinSongPanelW wide (details_view.h) on any frame with room for both.
// False, with the check failed, when the panel is not that wide.
bool narrowest_panel(ImGuiTestContext* ctx);

// ---- the Analysis settings panel (settings_bar.cpp) ------------------------
// The panel is a column inside //Hydra, //Hydra/##settingscolumn, that the
// button opens and folds; whether it is open is
// LibraryViewState::settings_column_open. Its controls sit in tables, so refs
// to them start with **/. Its lists (a combo's) are still popups.
// The column's window when the frame the test is at drew it, else null.
ImGuiWindow* settings_column(ImGuiTestContext* ctx);
// How long open_settings_panel waits for the column, in seconds of the frame
// clock (wait_frames_until): the click's open flag, the slide and the
// column's window all move only when frames run, so real seconds say nothing
// about how far they got.
constexpr double kSettingsOpenWaitSeconds = 5;
// Whether the column is open as open_settings_panel waits for it: the one
// home of that condition, which the helper and its slow-frame test
// (uitest_waits_settings.cpp) both ask.
bool settings_panel_opened(ImGuiTestContext* ctx);
// Open the column from its button, wait until its slide has ended, and leave
// the ref on it. Called while the column is open, it does not click.
ImGuiWindow* open_settings_panel(ImGuiTestContext* ctx);
// The ID of the open column's control `label` that sits in the same group as
// `sibling`, a checkbox ("##prodrums"). A **/ ref can't find a combo (the test engine files
// combos with an empty label), so a combo is found through a checkbox beside
// it: both share their group table's ID scope. (A number box won't do as the
// sibling: its parts sit in an ID scope of their own.)
ImGuiID settings_control(ImGuiTestContext* ctx, const char* sibling, const char* label);
// The tables the open column drew on the last frame. Its three groups' forms
// share one table ID (settings_bar.cpp's begin_group), so a column whose
// groups are synced holds one table, drawn once per group as an instance.
std::vector<ImGuiTable*> settings_form_tables(ImGuiTestContext* ctx);
// A number box's whole width, from its text field to the end of its "+" step
// button: `**/<label>` finds only the text field.
float number_box_right(ImGuiTestContext* ctx, const char* label);
// Pick `item` from the open column's combo `combo` ("##difficulty"), found
// beside `sibling` (settings_control).
void settings_combo_pick(ImGuiTestContext* ctx, const char* sibling, const char* combo,
                         const char* item);
// Fold the column with its button when it is open, wait until its slide has
// ended and the column is gone, and point refs back at //Hydra. A list the
// test opened in it must be closed first: an open popup keeps the button
// from being hovered.
void close_settings_panel(ImGuiTestContext* ctx);
// close_settings_panel, then stops the running batch and waits for it to
// end. It returns early when folding the column failed; the caller
// checks ctx->IsError() after it.
void close_settings_and_stop_batch(ImGuiTestContext* ctx);

}  // namespace uitest

#endif  // HYDRA_TESTS_UI_UITEST_HARNESS_H
