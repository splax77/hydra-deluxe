#include "uitest_harness.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <utility>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_te_context.h"
#include "imgui_te_internal.h"

#include "../doors/background_jobs_door.h"
#include "../scratch_settings.h"
#include "../wait_util.h"  // tests/ is not on the runner's include path

#include "app/analysis.h"
#include "app/config.h"
#include "app/launch.h"         // set_sibling_launch_for_test
#include "app/stagetour_song.h" // set_stage_tour_decrypt_for_test
#include "app/user_messages.h"  // plain_error_block
#include "audio/device.h"
#include "core/winstr.h"
#include "net/dmbot_client.h"
#include "ui/app_state.h"
#include "ui/details_view.h"  // kMinSongPanelW
#include "ui/fonts.h"         // px
#include "ui/library_jobs.h"
#include "ui/library_model.h"
#include "ui/library_parts.h"  // detail::library_table_id
#include "ui/preview_controller.h"

namespace fs = std::filesystem;

namespace uitest {

using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;

namespace {

// Hydra's scratch files in the engine's temp_dir, and the app's path
// overrides (db, ini, preview assets).
void init_scratch(Harness& h) {
    h.db_path = h.temp_dir + "\\hydra.db";
    h.ini_path = h.temp_dir + "\\hydra_settings.ini";
    h.rules_path = h.temp_dir + "\\hydra_rules.ini";
    h.stagetour_db_path =
        hydra::join_folder(h.temp_dir, std::string(hydra::app::database_file_name(hydra::app::GameMode::StageTour)));
    h.stagetour_ini_path =
        hydra::join_folder(h.temp_dir, std::string(hydra::app::settings_file_name(hydra::app::GameMode::StageTour)));

    // The app's own path lookups now resolve to the scratch files; the real
    // app never sets these.
    hydra::app::PathOverrides po;
    po.db_path = h.db_path;
    po.ini_path = h.ini_path;
    po.rules_path = h.rules_path;
    po.stagetour_db_path = h.stagetour_db_path;
    po.stagetour_ini_path = h.stagetour_ini_path;
    h.stagetour_dir = hydra::join_folder(h.temp_dir, "stagetour");
    po.asset_dir = HYDRA_ASSET_DIR;
    hydra::app::set_path_overrides(po);
}

// Whether the library shows every row: the search box is empty.
// EngineHooks::library_unfiltered, and the first half of library_row_title.
bool library_unfiltered(const Harness& h) { return h.app && h.app->search.empty(); }

// Whether a lookup of `label` would scroll the library: the library is
// unfiltered and `label` is a row's Title text (the row's Selectable in
// library_table.cpp). EngineHooks::is_library_row_title.
bool library_row_title(const Harness& h, const std::string& label) {
    if (!library_unfiltered(h)) return false;
    for (const hydra::ui::LibraryRow& row : h.app->library.rows())
        if (hydra::ui::library_cell_text(row, hydra::ui::kColumnTitle) == label) return true;
    return false;
}

// What a fetch in a GUI test fails with, held first or not (FetchHold).
std::string no_network_text(const std::string& url) {
    return "hydra_uitest has no network: the GUI tests never fetch " + url;
}

}  // namespace

Harness::Harness() {
    hooks.draw_frame = [this] {
        if (app && !app_hidden) hydra::ui::run_frame(*app);
    };
    hooks.frame_drawn = [this] {
        if (!recording || !app || app_hidden) return;
        RecordedFrame f;
        f.text = frame_text.text;
        f.mode = app->game_mode();
        f.switch_pending = app->mode_switch_pending();
        f.view_state = app->viewed.state;
        if (const hydra::ui::PreviewController* pc = app->preview.get()) {
            f.overlay = pc->overlay_path_key();
            f.activations = pc->has_activations();
            f.scrub_marks = pc->scrub_marks().size();
            f.sp_gauge = pc->has_sp_gauge();
            f.scene_swaps = pc->scene_swap_count();
        }
        recording->push_back(std::move(f));
    };
    hooks.frame_signals = [this] {
        return app ? app->frame_signals() : hydra::ui::FrameSignals{};
    };
    hooks.jobs_busy = [this] { return uitest::jobs_busy(*this); };
    hooks.state_text = [this] { return uitest::state_text(*this); };
    hooks.reset = [this] { reset_app(*this); };
    hooks.reset_drawing = [this](ImGuiTestContext* ctx, double seconds) {
        return reset_app_drawing(ctx, *this, seconds);
    };
    hooks.is_library_row_title = [this](const std::string& label) {
        return library_row_title(*this, label);
    };
    hooks.library_unfiltered = [this] { return library_unfiltered(*this); };
    hooks.open_song = [](ImGuiTestContext* ctx, const std::string& title, double settle_seconds,
                         std::string* note) {
        return open_titled_reason(ctx, title, title, settle_seconds, note);
    };
    hooks.status_line = [this]() -> std::optional<std::string> {
        if (!app) return std::nullopt;
        return app->status_message();
    };
}

bool Harness::init_attached(ID3D11Device* dev, ID3D11DeviceContext* ctx, IDXGISwapChain* sc) {
    if (!Engine::init_attached(dev, ctx, sc)) return false;
    init_scratch(*this);
    return true;
}

const SeedFlag* find_seed_flag(const std::string& flag) {
    for (const SeedFlag& s : kSeedFlags)
        if (flag == s.flag) return &s;
    return nullptr;
}

std::string seed_problem(const std::string& flag, const std::string& path) {
    const SeedFlag* seed = find_seed_flag(flag);
    if (!seed) return flag + " is not a seed flag";
    std::error_code ec;
    if (fs::is_regular_file(hydra::os_path(path), ec)) return "";
    return flag + " \"" + path + "\" is not a " + seed->kind + " file";
}

bool searches_real_install(const Harness& h) { return h.attached && h.live; }

std::string pipe_problem(bool live, const std::string& pipe_name) {
    if (live == !pipe_name.empty()) return "";
    return "--live needs --pipe <name>, and --pipe needs --live";
}

bool Harness::queue(const std::string& what) {
    if (fs::exists(fs::u8path(what)) && !fs::is_directory(fs::u8path(what))) {
        script_path = what;
        register_script_test(*this);
        ImGuiTestEngine_QueueTest(engine, ImGuiTestEngine_FindTestByName(engine, "hydra", "script"),
                                  ImGuiTestRunFlags_RunFromCommandLine);
        return true;
    }
    ImVector<ImGuiTest*> tests;
    ImGuiTestEngine_GetTestList(engine, &tests);
    int queued = 0;
    for (ImGuiTest* t : tests) {
        if (std::strcmp(t->Name, "script") == 0) continue;
        if (selects(what, t->Name)) {
            ImGuiTestEngine_QueueTest(engine, t, ImGuiTestRunFlags_RunFromCommandLine);
            ++queued;
        }
    }
    return queued > 0;
}

bool Harness::init() {
    hydra::ui::ImGuiSetupOptions opts;
    opts.dpi_scale = 1.0f;
    opts.ini_file = "-";  // no persisted ImGui layout between runs
    opts.resource_dir = HYDRA_RESOURCE_DIR;
    opts.before_ini_load = hydra::ui::install_placement_handler;
    if (!Engine::init(opts)) return false;
    init_scratch(*this);
    return true;
}

// Waits until the GPU has drawn every frame sent so far, so nothing it still
// holds keeps a texture alive past its owner's release.
static void wait_for_gpu(Harness& h) {
    D3D11_QUERY_DESC qd = {D3D11_QUERY_EVENT, 0};
    Microsoft::WRL::ComPtr<ID3D11Query> done;
    if (FAILED(h.device->CreateQuery(&qd, &done))) return;
    h.context->End(done.Get());
    BOOL finished = FALSE;
    try {
        testwait::wait_until(
            [&] { return h.context->GetData(done.Get(), &finished, sizeof(finished), 0) != S_FALSE; },
            "the GPU to finish its frames");
    } catch (const testwait::WaitTimeout& e) {
        // This runs on the test engine's thread, where a throw would end the
        // process with no message, so say why and stop here.
        std::fprintf(stderr, "hydra_uitest: %s\n", e.what());
        std::fflush(stderr);
        std::_Exit(1);
    }
}

void Harness::stop() {
    Engine::stop();
    if (app && app->preview) app->preview->close();
    app.reset();
}

void reset_app(Harness& h, const std::string& rules_text, bool wait_store,
               const std::string& settings_text) {
    // The engine runs this step inside ImGui's end-of-frame hook: the app has
    // drawn this frame and it hasn't rendered yet, so an Image the Preview drew
    // still points at its texture (the warning on PreviewController::close).
    // Let this frame render, then run one with no app drawn, before freeing.
    // The GPU wait makes a missed case fail every run instead of now and then.
    if (h.app && h.app->preview && !h.attached && h.engine && h.engine->TestContext) {
        h.app_hidden = true;
        h.engine->TestContext->Yield();
        h.app_hidden = false;
        wait_for_gpu(h);
    }
    if (h.app && h.app->preview) h.app->preview->close();
    h.app.reset();

    // The real window (Hydra.exe attached) keeps the real sound device, so an
    // agent driving it hears what the user would. Headless, no sound card is
    // touched (audio/device.h, set_headless).
    hydra::audio::set_headless(!h.attached);
    // The real window (Hydra.exe attached) keeps the app's own fetcher, so
    // the dmleaderboards picker talks to the real server and shows its real
    // errors. Headless, the GUI tests have no network: a fake server's reply
    // says nothing about real data, so any fetch fails loudly instead. The
    // update tests clear this fetcher for their length, so GitHubReplay's
    // address map answers (uitest_library.cpp, UpdateSeams).
    if (!h.attached) {
        hydra::net::set_fetcher([](const std::string& url, const std::atomic<bool>*) -> std::string {
            throw std::runtime_error(no_network_text(url));
        });
    }
    // No test downloads from the network. The update tests clear this
    // downloader for their length, so the address map answers
    // (uitest_library.cpp, UpdateSeams).
    hydra::net::set_downloader([](const std::string& url, const std::string&, uint64_t,
                                  std::atomic<uint64_t>*, const std::atomic<bool>*) {
        throw std::runtime_error("hydra_uitest has no canned download for " + url);
    });

    std::error_code ec;
    fs::remove(fs::u8path(h.db_path), ec);
    // Stage Tour's database and settings start absent, as on a first switch
    // to Stage Tour.
    for (const char* suffix : {"", "-wal", "-shm"}) fs::remove(fs::u8path(h.stagetour_db_path + suffix), ec);
    fs::remove(fs::u8path(h.stagetour_ini_path), ec);
    // --db and --ini: start from a copy of the given file (a database with
    // its WAL and SHM, if any), so the app never opens the original. main()
    // already refused a missing seed. A copy that fails (a locked file, say)
    // stops the run: the tests must not go on against an empty database or
    // the default settings.
    auto copy_seed = [&ec](const std::string& seed, const std::string& dest,
                           std::initializer_list<const char*> suffixes, const char* flag) {
        for (const char* suffix : suffixes) {
            fs::remove(fs::u8path(dest + suffix), ec);
            const fs::path from = fs::u8path(seed + suffix);
            if (!fs::exists(from, ec)) continue;
            if (!fs::copy_file(from, fs::u8path(dest + suffix),
                               fs::copy_options::overwrite_existing, ec)) {
                std::fprintf(stderr, "hydra_uitest: could not copy %s file \"%s\": %s\n", flag,
                             (seed + suffix).c_str(), ec.message().c_str());
                std::exit(1);
            }
        }
    };
    if (!h.seed_db.empty()) copy_seed(h.seed_db, h.db_path, {"", "-wal", "-shm"}, "--db");
    // Stage Tour's: with no seed they stay absent, as above.
    if (!h.seed_stagetour_db.empty())
        copy_seed(h.seed_stagetour_db, h.stagetour_db_path, {"", "-wal", "-shm"}, "--stagetour-db");
    if (!h.seed_stagetour_ini.empty())
        copy_seed(h.seed_stagetour_ini, h.stagetour_ini_path, {""}, "--stagetour-ini");
    // The settings: the test's own bytes, else --ini's copy, else the GUI
    // tests' settings (tests/scratch_settings.h), written the way the app
    // writes its own ini.
    if (!settings_text.empty()) {
        std::ofstream f(fs::u8path(h.ini_path), std::ios::binary | std::ios::trunc);
        f << settings_text;
        if (!f) {
            std::fprintf(stderr, "hydra_uitest: could not write \"%s\"\n", h.ini_path.c_str());
            std::exit(1);
        }
    } else if (!h.seed_ini.empty()) {
        copy_seed(h.seed_ini, h.ini_path, {""}, "--ini");
    } else if (!scratch_settings().save_file(h.ini_path)) {
        std::fprintf(stderr, "hydra_uitest: could not write \"%s\"\n", h.ini_path.c_str());
        std::exit(1);
    }
    if (rules_text.empty()) {
        fs::remove(fs::u8path(h.rules_path), ec);
    } else {
        std::ofstream f(fs::u8path(h.rules_path), std::ios::trunc);
        f << rules_text;
    }
    h.frame_text.text.clear();
    // The split outlives an AppState (it is hydra_ui.ini's), so a test that
    // dragged it would hand its split to the next test.
    hydra::ui::remember_library_share(hydra::ui::kDefaultLibraryShare);
    hydra::ui::remember_library_hidden(false);
    // Whether the settings column is open is hydra_ui.ini's too, and AppState
    // opens with it, so a test that left it open would start the next one open.
    hydra::ui::remember_settings_column_open(false);
    // The mode is hydra_ui.ini's too, and AppState opens in it
    // (saved_game_mode), so a test that switched to Stage Tour would start the
    // next test there.
    hydra::ui::remember_game_mode(hydra::app::GameMode::CloneHero);
    hydra::app::set_game_mode(hydra::app::GameMode::CloneHero);
    // Stage Tour's two test seams and the install the test wrote, so the next
    // test reads the real decryptor, launches for real and finds no install.
    hydra::app::set_stage_tour_decrypt_for_test(hydra::stagetour::Decrypt::Dll);
    hydra::app::set_sibling_launch_for_test({});
    fs::remove_all(fs::u8path(h.stagetour_dir), ec);

    start_app(h, searches_real_install(h));
    h.app->set_render_device(h.device.Get(), h.context.Get());
    if (!wait_store) return;
    // A deliberate block, in the harness only: the tests click at once.
    h.app->wait_store_open();
    if (const std::string why = store_open_failure(h); !why.empty()) IM_ERRORF("%s", why.c_str());
}

void start_app(Harness& h, bool search_installs) {
    // The startup searches for Stage Tour's install while the app is built
    // (AppState::start_other_library_scan scans that library too). Unless
    // `search_installs`, it searches a scratch folder that never exists. The
    // folder is put back to none right after, because the app's Steam seam is
    // read only while no install folder is set.
    hydra::app::PathOverrides po = hydra::app::path_overrides();
    if (!search_installs) po.stagetour_install_folder = hydra::join_folder(h.temp_dir, "no stagetour install");
    hydra::app::set_path_overrides(po);
    h.app = std::make_unique<hydra::ui::AppState>();
    po.stagetour_install_folder.clear();
    hydra::app::set_path_overrides(po);
}

std::string store_open_failure(const Harness& h) {
    if (!h.app || !h.app->store_open_failed()) return "";
    // The text the startup message box would show (D72 item 1).
    std::string why = "unknown error";
    try {
        std::rethrow_exception(h.app->store_open_error());
    } catch (const std::exception& e) {
        why = hydra::app::plain_error_block(e);
    } catch (...) {
    }
    return "The scratch library did not open:\n" + why;
}

DrawnStart wait_store_drawing(ImGuiTestContext* ctx, Harness& h, double seconds) {
    const auto settled = [&] {
        if (h.app->store_ready() || h.app->store_open_failed()) return true;
        // The startup screen's words for the open's step now. The text is
        // last frame's, so after a step change they match a frame later.
        if (on_screen(h, h.app->store_open_progress().label())) OpenGate::note_startup_drawn();
        return false;
    };
    wait_until(ctx, settled, seconds);
    DrawnStart out;
    out.still_starting = !h.app->store_ready() && !h.app->store_open_failed();
    out.failure = store_open_failure(h);
    return out;
}

DrawnStart reset_app_drawing(ImGuiTestContext* ctx, Harness& h, double seconds) {
    reset_app(h, "", /*wait_store=*/false);
    return wait_store_drawing(ctx, h, seconds);
}

// A scan also counts before the main window has picked its request up, and
// until it is collected: Scan library is greyed until then.
bool jobs_busy(Harness& h) {
    return h.app->request_scan || BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Scan) ||
           h.app->any_job_running();
}

namespace {
// Statics, not gate members: a batch job keeps its copy of the analyzer and
// can outlive the gate (until reset_app tears the app down), so the analyzer
// must never point into a gate that is gone.
std::atomic<int> g_gate_allowed{0};
std::atomic<int> g_gate_started{0};
}  // namespace

BatchGate::BatchGate(int workers)
    : seam_(hydra::ui::set_app_batch_analyzer_for_test,
            [](const std::string& path, const hydra::app::AnalysisSettings& settings,
               const std::function<void(float)>& on_progress,
               const std::optional<hydra::ChartDrumKeys>&) {
                const int n = ++g_gate_started;
                job_wait_until(
                    [&] {
                        if (n <= g_gate_allowed.load()) return true;
                        on_progress(0.0f);  // throws once Stop is pressed
                        return false;
                    },
                    "the test to let chart " + std::to_string(n) + " through the batch gate");
                return hydra::app::analyze_chart_file(path, settings, on_progress);
            },
            workers) {
    g_gate_allowed = 0;
    g_gate_started = 0;
}

// The gate opens here; seam_ removes the seam after.
BatchGate::~BatchGate() { g_gate_allowed = INT_MAX; }

void BatchGate::allow(int charts) { g_gate_allowed = charts; }

int BatchGate::started() const { return g_gate_started.load(); }

namespace {
// Statics, like the batch gate's: a click's job keeps its copy of the
// analyzer and can outlive the gate.
std::atomic<bool> g_view_gate_open{true};
std::atomic<int> g_view_gate_started{0};
}  // namespace

ViewGate::ViewGate()
    : seam_(hydra::ui::set_view_analyzer_for_test,
            [](const std::string& path, const hydra::app::AnalysisSettings& settings,
               const std::function<void(float)>& on_progress,
               const std::optional<hydra::ChartDrumKeys>&) {
                ++g_view_gate_started;
                job_wait_until(
                    [&] {
                        if (g_view_gate_open.load()) return true;
                        on_progress(0.0f);  // throws once Cancel or a setting change stops it
                        return false;
                    },
                    "the test to open the click's gate");
                return hydra::app::analyze_chart_file(path, settings, on_progress);
            }) {
    g_view_gate_open = false;
    g_view_gate_started = 0;
}

// The gate opens here; seam_ removes the seam after.
ViewGate::~ViewGate() { g_view_gate_open = true; }

void ViewGate::open() { g_view_gate_open = true; }

int ViewGate::started() const { return g_view_gate_started.load(); }

namespace {
// A static, like the other gates': a report's job keeps its copy of the hold
// and can outlive the ReportHold.
std::atomic<bool> g_report_release{true};
}  // namespace

ReportHold::ReportHold() {
    g_report_release = false;
    seam_.emplace(hydra::ui::set_report_hold_for_test, [] {
        job_wait_until([] { return g_report_release.load(); },
                       "the test to release the path report's build");
    });
}

ReportHold::~ReportHold() { release(); }

void ReportHold::release() {
    g_report_release = true;
    seam_.reset();
}

namespace {
// A static, like the other gates', so the fetcher captures nothing.
std::atomic<bool> g_fetch_release{true};
}  // namespace

FetchHold::FetchHold(Harness& h)
    : h_(h),
      seam_(hydra::net::set_fetcher,
            [](const std::string& url, const std::atomic<bool>* cancel) -> std::string {
                job_wait_until(
                    [cancel] { return g_fetch_release.load() || (cancel && cancel->load()); },
                    "the test to release the fetch");
                throw std::runtime_error(no_network_text(url));
            }) {
    g_fetch_release = false;
}

// The app's jobs are joined here, so no thread is inside the fetcher when
// seam_ removes it after.
FetchHold::~FetchHold() {
    g_fetch_release = true;
    h_.app.reset();
}

namespace {
// Statics, like the other gates': a scan's job keeps its copy of the hold and
// can outlive the ScanHold.
std::atomic<bool> g_scan_released{true};
std::atomic<int> g_scans_held{0};
}  // namespace

ScanHold::ScanHold() {
    g_scan_released = false;
    g_scans_held = 0;
    seam_.emplace(hydra::ui::set_scan_hold_for_test, [] {
        ++g_scans_held;
        job_wait_until([] { return g_scan_released.load(); },
                       "the test to release the held scan");
    });
}

ScanHold::~ScanHold() { release(); }

void ScanHold::release() {
    g_scan_released = true;
    seam_.reset();
}

int ScanHold::held() const { return g_scans_held.load(); }

namespace {
// Statics, like the other gates': the open's job keeps its copy of the gate
// and can outlive the OpenGate.
std::atomic<bool> g_open_gate_open{true};
std::atomic<int> g_open_gate_started{0};
std::atomic<bool> g_open_gate_startup_drawn{false};
// Set once a StartupDrawn hold has let go: that hold ends on its own timer,
// not through open(), so without it every later report would hold again.
std::atomic<bool> g_open_gate_held_once{false};
}  // namespace

OpenGate::OpenGate(OpenHold hold, double min_hold_s)
    : seam_(hydra::ui::set_store_open_gate_for_test,
            [hold, min_hold_s](const hydra::ui::StoreOpenProgress& progress,
                               const std::function<bool()>& cancelled) {
                using Step = hydra::ui::StoreOpenProgress::Step;
                // The conversion is where the upgrade's screen has all its
                // words; the library read is the step every open reaches.
                const Step at = hold == OpenHold::Conversion ? Step::ConvertingRecords
                                                             : Step::ReadingCharts;
                if (progress.step != at) return;
                if (g_open_gate_open.load()) return;
                // The library read reports once per row; a StartupDrawn gate
                // holds at the first of them (0 of N) and lets the rest through.
                if (hold == OpenHold::StartupDrawn && g_open_gate_held_once.load()) return;
                ++g_open_gate_started;
                const auto held_from = std::chrono::steady_clock::now();
                const auto min_hold = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::duration<double>(hold == OpenHold::StartupDrawn ? min_hold_s : 0));
                const auto let_go = [&] {
                    if (g_open_gate_open.load() || cancelled()) return true;
                    return hold == OpenHold::StartupDrawn && g_open_gate_startup_drawn.load() &&
                           std::chrono::steady_clock::now() - held_from >= min_hold;
                };
                job_wait_until(let_go, "the test to open the startup open's gate",
                               testwait::kWaitCap + min_hold);
                if (hold == OpenHold::StartupDrawn) g_open_gate_held_once = true;
            }) {
    g_open_gate_open = false;
    g_open_gate_started = 0;
    g_open_gate_startup_drawn = false;
    g_open_gate_held_once = false;
}

// The gate opens here; seam_ removes the seam after.
OpenGate::~OpenGate() { g_open_gate_open = true; }

void OpenGate::open() { g_open_gate_open = true; }

int OpenGate::started() const { return g_open_gate_started.load(); }

void OpenGate::note_startup_drawn() { g_open_gate_startup_drawn = true; }

FrameRecorder::FrameRecorder(Harness& h) : h_(h) {
    IM_ASSERT(h_.recording == nullptr && "only one FrameRecorder at a time");
    h_.recording = &frames_;
}

FrameRecorder::~FrameRecorder() { h_.recording = nullptr; }

size_t count_on_screen(Harness& h, const std::string& s) {
    const std::string all = visible_text(h);
    size_t n = 0;
    for (size_t at = all.find(s); at != std::string::npos; at = all.find(s, at + 1)) ++n;
    return n;
}

namespace {

const char* yes_no(bool b) { return b ? "yes" : "no"; }

// The open song's state as the state verb prints it, one case per
// ViewedSong::State value by name, so the words cannot drift from the enum's
// order. A value with no case here prints as its number, never as another
// value's word.
std::string view_state_word(hydra::ui::ViewedSong::State s) {
    using State = hydra::ui::ViewedSong::State;
    switch (s) {
        case State::None: return "none";
        case State::Analyzing: return "analyzing";
        case State::Ready: return "ready";
        case State::Cancelled: return "cancelled";
        case State::Failed: return "failed";
        case State::FileMissing: return "file-missing";
        case State::AnalysisOff: return "analysis-off";
    }
    return "state-" + std::to_string(static_cast<int>(s));
}

}  // namespace

std::string state_text(Harness& h) {
    auto& a = *h.app;
    ImGuiTextBuffer out;
    out.appendf("state:\n");
    out.appendf("  store=%s\n", a.store_open_failed() ? "failed"
                                : a.store_ready()      ? "ready"
                                                       : "opening");
    out.appendf("  charts=%zu shown=%zu search=\"%s\"\n", a.library.rows().size(),
                a.library_shown_count(), a.search.c_str());
    for (size_t i = 0; i < a.library_shown_count() && i < 20; ++i) {
        const auto& r = a.library_row_at(i);
        // The status chip's word: "Analyzed", "Stale" or "Not analyzed".
        out.appendf("    row[%zu] \"%s\" - %s (%s) md5=%s status=%s\n", i, r.title.c_str(),
                    r.artist.c_str(), r.charter.c_str(), r.entry.md5.text().c_str(),
                    hydra::ui::status_label(r.status));
    }
    out.appendf("  selected=%s panel_open=%s viewed_record=%s paths=%zu\n",
                a.open_song_entry() ? a.open_song_entry()->title.c_str() : "(none)",
                yes_no(a.details_open()),
                yes_no(a.viewed.record.has_value()),
                a.viewed.record ? a.viewed.record->paths.size() : 0);
    if (a.viewed.record && !a.viewed.record->paths.empty())
        out.appendf("  best_path=%s\n", a.viewed.record->best_path().pathstring().c_str());
    out.appendf("  chartmode=\"%s\" prodrums=%s bass2x=%s depth=%d auto_open_report=%s\n",
                a.settings.chartmode_key().c_str(), yes_no(a.settings.view_prodrums),
                yes_no(a.settings.view_bass2x), a.settings.depth_value,
                yes_no(a.settings.auto_open_report));
    const hydra::ui::BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(a);
    const auto job_word = [&](JobKind kind) {
        return jobs.held(kind) ? (jobs.finished(kind) ? "finished" : "running") : "-";
    };
    out.appendf("  viewed=%s view_job=%s view_pending=%s\n", view_state_word(a.viewed.state).c_str(),
                job_word(JobKind::View), yes_no(a.view_pending));
    out.appendf("  jobs: scan=%s batch=%s report=%s dm_fetch=%s dm_report=%s\n",
                job_word(JobKind::Scan), job_word(JobKind::Batch), job_word(JobKind::Report),
                job_word(JobKind::DmFetch), job_word(JobKind::DmReport));
    if (a.preview)
        out.appendf("  preview: active=%s loading=%s playing=%s error=\"%s\"\n",
                    yes_no(a.preview->active()), yes_no(a.preview->loading()),
                    yes_no(a.preview->playing()), a.preview->error().c_str());
    out.appendf("  status=\"%s\" dm_users=%zu\n", a.status_message().c_str(), a.dm_users.size());
    return out.c_str();
}

float drawn_font_size() {
    const ImGuiStyle& st = ImGui::GetStyle();
    return st.FontSizeBase * st.FontScaleMain * st.FontScaleDpi;
}

// Scan testdata/input through the UI and land on the populated library.
void scan_library(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    ctx->SetRef("//Hydra");
    // The open's own scan first: the button is greyed while it is pending or
    // running.
    const auto no_scan = [&] {
        return !h.app->request_scan && !BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Scan);
    };
    IM_CHECK(wait_until(ctx, no_scan, 60));
    h.app->last_scan.reset();  // so the wait below sees only the clicked scan's end
    ctx->Yield(2);
    ctx->ItemClick("Scan library");
    IM_CHECK(wait_until(ctx, [&] { return no_scan() && h.app->last_scan.has_value(); }, 60));
    // State, not the strip's wording.
    IM_CHECK_NO_RET(h.app->last_scan->charts_found > 0);
    if (h.app->library.rows().empty()) {
        std::string problems;
        for (const std::string& e : h.app->last_scan->errors) problems += "\n  " + e;
        if (problems.empty()) problems = " none";
        IM_ERRORF("the library is empty after the scan; status line: \"%s\"; scan problems:%s",
                  h.app->status_message().c_str(), problems.c_str());
        return;
    }
    if (ctx->IsError()) return;
    // What the scan leaves under the toolbar goes now: the status line's news
    // would fade on its own clock and move the library under a later click.
    ctx->Yield(2);
    if (ctx->ItemExists("**/X##dismissscan")) ctx->ItemClick("**/X##dismissscan");
    if (!h.app->status_is_problem()) h.app->dismiss_status();
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->library_shown_count() > 0);
}

// Point the ref at the song panel. It is a child window of the main window,
// and child window names are mangled, so go through WindowInfo.
void set_panel_ref(ImGuiTestContext* ctx) {
    ImGuiWindow* panel = ctx->WindowInfo("//Hydra/##songpanel").Window;
    IM_CHECK(panel != nullptr);
    ctx->SetRef(panel);
}

// Click row `index` of the library view and wait for the song panel.
void open_details(ImGuiTestContext* ctx, size_t index) {
    IM_CHECK_NO_RET(open_details_within(ctx, index, kSettleWaitSeconds));
}

namespace {
// Whether the tab bar can no longer move within `seconds`; the wait
// open_details_within makes before it clicks a tab.
bool tabs_placed_within(ImGuiTestContext* ctx, double seconds) {
    Harness& h = harness(ctx);
    return wait_until(ctx, [&] { return h.app->view_settled() || !g_view_gate_open.load(); },
                      seconds);
}
}  // namespace

// The table, under the open game's id (detail::library_table_id), sits in the
// library's child window, and each row's Selectable under a PushID of its
// index in the library's rows, labelled with its title cell
// (library_table.cpp). The child window is named in full, its '/' escaped,
// because its ID hashes its whole name.
std::string library_row_ref(const hydra::ui::AppState& app, size_t row_index) {
    const std::vector<hydra::ui::LibraryRow>& rows = app.library.rows();
    if (row_index >= rows.size()) return "";
    const std::string table_id = hydra::ui::detail::library_table_id(app);
    const ImGuiWindow* list = window_named(table_id.c_str());
    if (list == nullptr || list->ParentWindow == nullptr) return "";
    std::string library_window;
    for (const char* c = list->ParentWindow->Name; *c; ++c)
        library_window += *c == '/' ? std::string("\\/") : std::string(1, *c);
    return "//" + library_window + "/" + table_id + "/$$" + std::to_string(row_index) + "/" +
           escape_ref(hydra::ui::library_cell_text(rows[row_index], hydra::ui::kColumnTitle));
}

bool open_details_within(ImGuiTestContext* ctx, size_t index, double settle_seconds) {
    Harness& h = harness(ctx);
    IM_CHECK_RETV(index < h.app->library_shown_count(), true);
    const hydra::ui::LibraryRow& row = h.app->library_row_at(index);
    const std::string title = row.title;
    const std::string notespath = row.entry.notespath;
    // The row's own ref, not its title: rows that share a title share that
    // label, and a click by label could land on another of them.
    const std::string ref = library_row_ref(*h.app, h.app->library_view_order()[index]);
    IM_CHECK_RETV(!ref.empty(), true);
    ctx->SetRef("//Hydra");
    ctx->ItemClick(ref.c_str());
    ctx->Yield(3);
    IM_CHECK_RETV(h.app->details_open(), true);
    IM_CHECK_RETV(h.app->open_song_entry() && h.app->open_song_entry()->title == title, true);
    IM_CHECK_RETV(h.app->open_song_entry()->notespath == notespath, true);
    set_panel_ref(ctx);
    if (ctx->IsError()) return true;
    // The ImGui context outlives reset_app, so the tab bar remembers the tab a
    // previous test left selected. Land on Paths deterministically.
    if (!tabs_placed_within(ctx, settle_seconds)) return false;
    ctx->ItemClick("##DetailsTabs/Paths");
    return true;
}

// Narrow the library with `search` typed into the search box, then open the
// row titled `title`.
std::string open_titled_reason(ImGuiTestContext* ctx, const std::string& search,
                               const std::string& title, double settle_seconds,
                               std::string* note) {
    Harness& h = harness(ctx);
    if (note) note->clear();
    ctx->SetRef("//Hydra");
    ctx->ItemInputValue("**/##search", search.c_str());
    if (ctx->IsError()) return "";  // the engine's own failure is in the log
    // The box applies typing at most once per its throttle, so until the
    // applied search is the typed text the list may still show the last
    // search's rows (library_table.cpp).
    auto applied = [&] { return h.app->search == search && !h.app->library_ui.search_pending; };
    // The shown rows titled `title`, in view order.
    auto matches = [&] {
        std::vector<size_t> found;
        for (size_t i = 0; i < h.app->library_shown_count(); ++i)
            if (h.app->library_row_at(i).title == title) found.push_back(i);
        return found;
    };
    std::vector<size_t> rows;
    if (wait_until(ctx, [&] { return applied() && !matches().empty(); }, 5)) {
        // One more frame draws the list the applied search shows, rows held
        // in place for an open song included, before a row is picked.
        ctx->Yield();
        rows = matches();
    }
    if (rows.empty()) {
        if (ctx->IsError()) return "";
        const size_t shown = h.app->library_shown_count();
        std::string why = "no row titled \"" + title + "\" after searching \"" + search +
                          "\": the search shows " + std::to_string(shown) +
                          (shown == 1 ? " row" : " rows");
        const size_t kNamed = 5;
        for (size_t i = 0; i < shown && i < kNamed; ++i)
            why += (i == 0 ? ", titled \"" : "\", \"") + h.app->library_row_at(i).title;
        if (shown > 0) why += shown > kNamed ? "\" and more" : "\"";
        return why;
    }
    // The first match in view order, the one at the top of the list.
    const size_t idx = rows.front();
    std::string named;
    if (rows.size() > 1) {
        const hydra::ui::LibraryRow& row = h.app->library_row_at(idx);
        // The chart folder is the one holding the notes file: two copies of
        // one chart differ there.
        named = "opened row 1 of " + std::to_string(rows.size()) + " titled \"" + title + "\": " +
                hydra::ui::library_cell_text(row, hydra::ui::kColumnArtist) + ", charted by " +
                hydra::ui::library_cell_text(row, hydra::ui::kColumnCharter) + ", " +
                hydra::parent_folder(row.entry.notespath);
    }
    if (!open_details_within(ctx, idx, settle_seconds) && !ctx->IsError()) {
        char secs[32];
        std::snprintf(secs, sizeof(secs), "%g", settle_seconds);
        return "opened \"" + title + "\", but its analysis was still running after " + secs +
               " s; use wait-idle";
    }
    if (note && !ctx->IsError()) *note = std::move(named);
    return "";
}

void open_titled(ImGuiTestContext* ctx, const std::string& search, const std::string& title) {
    const std::string why = open_titled_reason(ctx, search, title);
    if (!why.empty()) IM_ERRORF("%s", why.c_str());
}

// Wait for the open song's analysis and a Ready record.
void wait_song_analyzed(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    set_panel_ref(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->view_settled(); }, kSettleWaitSeconds));
    IM_CHECK_NO_RET(h.app->viewed.ready());
    // Only now: the headline has landed, so the tab bar stays put.
    if (ctx->IsError()) return;
    ctx->ItemClick("##DetailsTabs/Paths");
}

bool wait_best_path_shown(ImGuiTestContext* ctx, std::string& best) {
    Harness& h = harness(ctx);
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return false;
    IM_CHECK_RETV(!h.app->viewed.record->paths.empty(), false);
    best = h.app->viewed.record->best_path().pathstring();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return visible_text(h).find(best) != std::string::npos; }, 5));
    // The library row's Best Path cell now shows it too.
    IM_CHECK_NO_RET(h.app->library_row_at(0).status ==
             hydra::store::RecordStatus::Ready);
    return true;
}

void start_preview(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Preview");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->preview && h.app->preview->active(); }, 10));
}

// Shared: open chart 0's Preview and wait for the load. Returns false on error.
bool open_preview(ImGuiTestContext* ctx) {
    start_preview(ctx);
    if (ctx->IsError()) return false;
    Harness& h = harness(ctx);
    IM_CHECK_RETV(wait_until(ctx, [&] { return !h.app->preview->loading(); }, 120), false);
    IM_CHECK_RETV(h.app->preview->error().empty(), false);
    return true;
}

bool narrowest_panel(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    hydra::ui::remember_library_share(0.99f);
    h.app->library_ui.panel_was_open = false;  // the split sets its width next frame
    ctx->Yield(3);
    ImGuiWindow* panel = ctx->WindowInfo("//Hydra/##songpanel").Window;
    IM_CHECK_RETV(panel != nullptr, false);
    IM_CHECK_RETV(std::fabs(panel->Size.x - hydra::ui::px(hydra::ui::kMinSongPanelW)) <= 1.0f,
                  false);
    return true;
}

ImGuiWindow* settings_column(ImGuiTestContext* ctx) {
    ImGuiWindow* column = ctx->WindowInfo("//Hydra/##settingscolumn", ImGuiTestOpFlags_NoError).Window;
    // Dear ImGui keeps a child's window after the frames stop drawing it. The
    // test function runs at the end of each frame, after Hydra has drawn it
    // (the engine's PreEndFrame hook), so Active says whether this frame drew
    // the column, the frame whose slide and width the test reads beside it.
    // WasActive would say it of the frame before.
    return column != nullptr && column->Active ? column : nullptr;
}

bool settings_panel_opened(ImGuiTestContext* ctx) {
    const hydra::ui::LibraryViewState& ui = harness(ctx).app->library_ui;
    return ui.settings_column_open && ui.settings_column_slide >= 1.0f && settings_column(ctx) != nullptr;
}

ImGuiWindow* open_settings_panel(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const hydra::ui::LibraryViewState& ui = h.app->library_ui;
    ctx->SetRef("//Hydra");
    if (!ui.settings_column_open) ctx->ItemClick("###analysissettings");
    IM_CHECK_RETV(wait_frames_until(ctx, [ctx] { return settings_panel_opened(ctx); },
                                    kSettingsOpenWaitSeconds),
                  nullptr);
    ImGuiWindow* column = settings_column(ctx);
    ctx->SetRef(column);
    return column;
}

ImGuiID settings_control(ImGuiTestContext* ctx, const char* sibling, const char* label) {
    const ImGuiID parent = ctx->ItemInfo((std::string("**/") + sibling).c_str()).ParentID;
    return ctx->GetID(label, parent);
}

std::vector<ImGuiTable*> settings_form_tables(ImGuiTestContext* ctx) {
    std::vector<ImGuiTable*> out;
    const ImGuiWindow* column = settings_column(ctx);
    if (column == nullptr) return out;
    ImGuiContext& g = *ImGui::GetCurrentContext();
    for (int i = 0; i < g.Tables.GetMapSize(); ++i)
        if (ImGuiTable* t = g.Tables.TryGetMapData(i))
            if (t->InnerWindow == column && t->LastFrameActive == column->LastFrameActive)
                out.push_back(t);
    return out;
}

float number_box_right(ImGuiTestContext* ctx, const char* label) {
    return ctx->ItemInfo((std::string("**/") + label + "/+").c_str()).RectFull.Max.x;
}

void settings_combo_pick(ImGuiTestContext* ctx, const char* sibling, const char* combo,
                         const char* item) {
    ctx->ItemClick(settings_control(ctx, sibling, combo));
    ImGuiWindow* list = ctx->GetWindowByRef("//$FOCUSED");
    IM_CHECK(list != nullptr);
    if (list == nullptr) return;
    ctx->ItemClick((std::string("//") + list->Name + "/**/" + item).c_str());
}

void close_settings_panel(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const hydra::ui::LibraryViewState& ui = h.app->library_ui;
    ctx->SetRef("//Hydra");
    if (ui.settings_column_open) ctx->ItemClick("###analysissettings");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return !ui.settings_column_open && ui.settings_column_slide <= 0.0f && settings_column(ctx) == nullptr;
    }, 5));
}

void close_settings_and_stop_batch(ImGuiTestContext* ctx) {
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    Harness& h = harness(ctx);
    BackgroundJobsTestDoor::jobs(*h.app).stop_batch();
    IM_CHECK_NO_RET(wait_until(
        ctx, [&] { return h.app->settings_lock() != hydra::ui::AppState::SettingsLock::Batch; }, 300));
}

}  // namespace uitest
