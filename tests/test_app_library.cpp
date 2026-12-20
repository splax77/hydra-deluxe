// Tests for ui/app_state's library: the search, the rows a batch refreshes,
// scans, the batch confirm, the startup open (DBUP) and reads that fail.
// Split from test_app_click.cpp; the shared fixtures are in
// app_state_fixtures.h.

#include "doctest.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/dm_report.h"  // GeneratedDmReport
#include "app/user_messages.h"  // database_read_sentence, old_library_set_aside_notice, library_scan_blocked_notice
#include "app_state_fixtures.h"
#include "core/error_kind.h"
#include "core/stars.h"  // kCloneHeroRules.star_icons
#include "corpus_util.h"  // first_chart_with_paths, charts_with_paths
#include "db_file_util.h"  // exec_on_file, write_junk_db
#include "display_fixtures.h"  // save_batch_record
#include "doors/background_jobs_door.h"
#include "doors/library_row_door.h"
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "doors/report_slot_door.h"
#include "held_scan.h"
#include "library_fixtures.h"  // library_entry
#include "scoped_hook.h"
#include "scratch_paths.h"
#include "scratch_settings.h"
#include "store/record_store.h"
#include "store/upgrade_files.h"  // set_aside_path, with_side_files
#include "store_lock_holder.h"
#include "ui/app_state.h"
#include "ui/generation.h"
#include "wait_util.h"

using hydra::app::database_read_sentence;
using hydra::app::Settings;
using hydra::store::ChartLibraryEntry;
using hydra::store::RecordStatus;
using hydra::store::RecordStore;
using hydra::store::RecordStoreTestDoor;
using hydra::test::returns_while_held;
using hydra::ui::AppState;
using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::GenerationWatcher;
using hydra::ui::JobKind;
using hydra::ui::ReportOutOfDate;
using hydra::ui::ReportSlotTestDoor;
using hydra::ui::ViewedSong;
using testwait::wait_until;

// ---- a library the app's own scan made ---------------------------------------

namespace {

// An AppState on the scratch store whose library is its own scan of the
// corpus (scratch_settings' chart folders), read in by a frame as the
// window's frame would read it.
std::unique_ptr<AppState> app_on_scanned_corpus(const ScratchPaths& paths) {
    auto app =
        std::make_unique<AppState>(scratch_settings(), RecordStoreTestDoor::open_unique(paths.db));
    app->start_scan();
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Scan));
    wait_until([&] { return BackgroundJobsTestDoor::jobs(*app).finished(JobKind::Scan); },
               "the scan to finish");
    const hydra::ui::ScanProgress done =
        BackgroundJobsTestDoor::jobs(*app).scan_snapshot().value();
    REQUIRE_FALSE(done.cancelled);
    REQUIRE(done.charts_found > 0);
    app->tick_library(0.0);
    REQUIRE(app->library_shown_count() == static_cast<size_t>(done.charts_found));
    return app;
}

// Files the engine's analysis of corpus chart `chart` under the app's
// settings, the way a song's own analysis stores it: under the hash the scan
// gives the chart's file. The analysis must have been made under the app's
// settings.
void save_engine_result(AppState& app, const corpus::ChartWithPaths& chart) {
    app.store->save(hydra::store::prepare_record(hydra::app::hash_chart_file(chart.chart),
                                                 app.settings.profile(), chart.result.record));
}

// The first corpus chart with paths under scratch_settings, analyzed once per
// run.
const corpus::ChartWithPaths& scratch_chart_with_paths() {
    static const corpus::ChartWithPaths chart =
        corpus::first_chart_with_paths(scratch_settings().to_analysis_settings());
    return chart;
}

// Writes the app's own scan of the corpus to `paths.db`, with the engine's
// result for one corpus chart stored. Returns how many rows the library holds.
size_t seed_scanned_corpus(const ScratchPaths& paths) {
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    REQUIRE(app->settings.profile() == scratch_settings().profile());
    save_engine_result(*app, scratch_chart_with_paths());
    return app->library_shown_count();
}

// Starts the scan the open asked for, as the main window's next frame does.
void run_requested_scan(AppState& app) {
    REQUIRE(app.request_scan);
    app.request_scan = false;
    app.start_scan();
    REQUIRE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
}

void wait_scan_finished(const AppState& app) {
    wait_until([&] { return !app.scan_running(); }, "the scan to finish");
}

// scratch_settings with `charts`' own folders as the chart folders, so a scan
// reads only those.
Settings settings_over(const std::vector<ChartLibraryEntry>& charts) {
    Settings s = scratch_settings();
    s.chartfolders.clear();
    for (const ChartLibraryEntry& c : charts) s.chartfolders.push_back(c.rootfolder);
    return s;
}

// The rows on screen, top to bottom, as chart files.
std::vector<std::string> shown_notespaths(const AppState& app) {
    std::vector<std::string> out;
    for (size_t i = 0; i < app.library_shown_count(); ++i)
        out.push_back(app.library_row_at(i).entry.notespath);
    return out;
}

// Where chart file `notespath` sits in `order`; order.size() when it is not
// there.
size_t place_of(const std::vector<std::string>& order, const std::string& notespath) {
    for (size_t i = 0; i < order.size(); ++i)
        if (order[i] == notespath) return i;
    return order.size();
}

// Whether `title` holds only letters, digits and spaces, so a search for it
// in quotes is one phrase with no filter in it.
bool plain_title(const std::string& title) {
    if (title.empty()) return false;
    for (const char c : title)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != ' ') return false;
    return true;
}

}  // namespace

// ---- the search --------------------------------------------------------------

// The search runs in memory over every chart; a song's own title finds it.
TEST_CASE("set_search narrows the library and the match count") {
    ScratchPaths paths("appstate_search");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    const size_t all = app->library_shown_count();
    size_t pick = all;
    for (size_t i = all; i-- > 0;)
        if (plain_title(app->library_row_at(i).title)) {
            pick = i;
            break;
        }
    REQUIRE_MESSAGE(pick < all, "no corpus chart has a title of plain words");
    const hydra::ui::LibraryRow wanted = app->library_row_at(pick);

    app->set_search("\"" + wanted.title + "\"");
    CHECK(app->library.searching());
    const size_t found = app->library_shown_count();
    CHECK(found < all);
    CHECK(app->library.counts().of(hydra::ui::StatusChip::All) == found);
    CHECK(app->library_matches().size() == found);
    CHECK(place_of(shown_notespaths(*app), wanted.entry.notespath) < found);
    app->set_search("");
    CHECK_FALSE(app->library.searching());
    CHECK(app->library_shown_count() == all);
}

// A stars: value one past the most stars a path can earn (kCloneHeroRules.star_icons) is a
// filter that does not parse, so the search narrows nothing. The toolbar's
// batch button names the whole library unless LibraryModel::narrowed says
// otherwise (D48, Q15).
TEST_CASE("set_search: a filter that does not parse leaves the query empty") {
    ScratchPaths paths("appstate_badfilter");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    const size_t all = app->library_shown_count();
    app->set_search("stars:" + std::to_string(hydra::kCloneHeroRules.star_icons + 1));
    CHECK_FALSE(app->library.query().errors.empty());
    CHECK(app->library.query().empty());
    CHECK_FALSE(app->library.searching());
    CHECK_FALSE(app->library.narrowed());
    CHECK(app->library_shown_count() == all);
}

// ---- the rows a batch refreshes ---------------------------------------------

// After a batch the library rows refresh, and the open panel is not analyzed
// again: it keeps what its own click showed. The chart's file is gone before
// the click, so the click showed it missing.
TEST_CASE("a batch result for the open chart refreshes its row, not the panel") {
    ScratchPaths paths("appstate_batchpanel");
    const ChartLibraryEntry open = corpus_chart("batchpanel");
    // The engine's result for the chart, made before its file goes.
    const hydra::app::AnalysisResult result =
        hydra::app::analyze_chart_file(open.notespath, Settings{}.to_analysis_settings());
    REQUIRE_FALSE(result.record.paths.empty());
    std::filesystem::remove(std::filesystem::u8path(open.notespath));
    std::unique_ptr<AppState> app = app_with(paths, {open});
    app->select(open, hydra::ui::SelectionSource::Click);
    REQUIRE(app->viewed.state == ViewedSong::State::FileMissing);

    GenerationWatcher records;
    records.changed(app->record_generation);

    // The batch files that result; with the file gone, its analyzer hands
    // back the result the engine made from the file.
    start_redo_batch(*app, [result](const std::string&, const hydra::app::AnalysisSettings&,
                                    const std::function<void(float)>&,
                                    const std::optional<hydra::ChartDrumKeys>&) { return result; });
    wait_batch_finished(*app);
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().failed == 0);

    app->tick_library(0.0);  // the batch's last refresh
    app->tick(0.0);
    CHECK(row_of(*app, open.md5).status == RecordStatus::Ready);
    CHECK(hydra::ui::LibraryRowTestDoor::summary(row_of(*app, open.md5)).has_scored_best_path());
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::View));
    CHECK(app->viewed.state == ViewedSong::State::FileMissing);
    CHECK_FALSE(records.changed(app->record_generation));
}

// A batch that stores a different result for the open Ready chart changes
// its library row; the panel keeps the engine's own result from the click.
TEST_CASE("a batch result for an open Ready chart changes its row and keeps the panel") {
    ScratchPaths paths("appstate_batchredo");
    const ChartLibraryEntry song = corpus_chart("click_batchredo");
    std::unique_ptr<AppState> app = app_with(paths, {song});
    click(*app, song);
    REQUIRE(app->viewed.ready());
    const size_t shown_paths = app->viewed.record->paths.size();
    REQUIRE(shown_paths > 0);
    const std::string label_before = row_of(*app, song.md5).best_label();

    // The engine's result for the same chart with one more note, as a batch
    // that read the chart after an edit would file it.
    const hydra::app::AnalysisResult edited = hydra::app::analyze_chart_file(
        write_corpus_chart("click_batchredo_edited", true), app->settings.to_analysis_settings());
    REQUIRE_FALSE(edited.record.paths.empty());

    GenerationWatcher records;
    records.changed(app->record_generation);

    start_redo_batch(*app, [edited](const std::string&, const hydra::app::AnalysisSettings&,
                                    const std::function<void(float)>&,
                                    const std::optional<hydra::ChartDrumKeys>&) { return edited; });
    wait_batch_finished(*app);
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().failed == 0);

    app->tick_library(0.0);  // the batch's last refresh
    app->tick(0.0);
    CHECK(row_of(*app, song.md5).status == RecordStatus::Ready);
    CHECK(row_of(*app, song.md5).best_label() != label_before);
    // The row reads what the store now holds, as a second app's read of it.
    AppState second(Settings{}, RecordStoreTestDoor::open_unique(paths.db));
    second.refresh_library_row(song.md5);
    CHECK(row_of(*app, song.md5).best_label() == row_of(second, song.md5).best_label());
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::View));
    REQUIRE(app->viewed.ready());
    CHECK(app->viewed.record->paths.size() == shown_paths);
    CHECK_FALSE(records.changed(app->record_generation));
}

// A result stored behind the view's back shows once its row is re-read, and
// only that row is asked about: a second chart's result, stored as well,
// stays off its row.
TEST_CASE("refresh_library_row picks up one chart's new result") {
    ScratchPaths paths("appstate_row");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    const std::vector<corpus::ChartWithPaths> charts =
        corpus::charts_with_paths(app->settings.to_analysis_settings(), 3);
    REQUIRE_FALSE(charts.empty());
    const corpus::ChartWithPaths& asked = charts.front();
    const hydra::store::ChartHash refreshed = hydra::app::hash_chart_file(asked.chart);
    const corpus::ChartWithPaths* other = nullptr;
    for (const corpus::ChartWithPaths& c : charts)
        if (hydra::app::hash_chart_file(c.chart) != refreshed) {
            other = &c;
            break;
        }
    REQUIRE_MESSAGE(other != nullptr, "the first corpus charts with paths are one chart");

    std::vector<RecordStatus> before;
    for (size_t i = 0; i < app->library_shown_count(); ++i)
        before.push_back(app->library_row_at(i).status);
    const size_t analyzed_before = app->library.counts().analyzed;

    save_engine_result(*app, asked);
    save_engine_result(*app, *other);
    REQUIRE(app->refresh_library_row(refreshed));

    REQUIRE(app->library_shown_count() == before.size());
    size_t copies = 0;
    for (size_t i = 0; i < before.size(); ++i) {
        const hydra::ui::LibraryRow& row = app->library_row_at(i);
        if (row.entry.md5 == refreshed) {
            ++copies;
            CHECK(before[i] == RecordStatus::NotAnalyzed);
            CHECK(row.status == RecordStatus::Ready);
        } else {
            CHECK(row.status == before[i]);
        }
    }
    REQUIRE(copies > 0);
    CHECK(app->library.counts().analyzed == analyzed_before + copies);
}

// ---- the row order while results arrive -------------------------------------

namespace {

// How many charts the order tests' library holds.
constexpr int kHeldCharts = 4;

// Lets a batch's charts through one at a time, so a test knows exactly what the
// batch has stored at each tick with no sleep and no race. A chart waits here
// for its turn; its progress callback throws once Stop is pressed, so a chart
// still waiting is neither stored nor counted.
struct ChartGate {
    std::atomic<int> started{0};
    std::atomic<int> allowed{0};
};

// Lets `charts` charts in all through the gate and waits until the batch counts
// them and has put the store's answer for each in its tray. A chart is counted
// before its answer is made (BatchJob::answered_count), so the count alone
// would let a tick run ahead of the tray.
// It fails at once when the batch has finished short of that count.
void let_through(AppState& app, ChartGate& gate, int charts) {
    gate.allowed.store(charts);
    testwait::wait_until_or_gone(
        [&] {
            return BackgroundJobsTestDoor::jobs(app).batch_snapshot().value().completed == charts &&
                   BackgroundJobsTestDoor::batch_job(app)->answered_count() == charts;
        },
        [&] { return BackgroundJobsTestDoor::jobs(app).finished(JobKind::Batch); },
        "the batch to store its charts",
        "the batch finished before it stored and answered that many charts");
}

// The engine's own analysis of each chart, let through `gate` one at a time
// as ChartGate says. The batch stores what the engine makes of the chart.
hydra::app::ChartAnalyzer gated_engine(std::shared_ptr<ChartGate> gate) {
    return [gate](const std::string& path, const hydra::app::AnalysisSettings& settings,
                  const std::function<void(float)>& on_progress,
                  const std::optional<hydra::ChartDrumKeys>&) {
        const int turn = ++gate->started;
        wait_until(
            [&] {
                on_progress(0.0f);
                return gate->allowed.load() >= turn;
            },
            "the test to let a chart through");
        return hydra::app::analyze_chart_file(path, settings, on_progress);
    };
}

// kHeldCharts real corpus charts, one per song and each with its own best-path
// score under the default settings. Chart i is titled "Held i", and the charts
// go lowest score first, so with every row unscored the rows read in chart
// order, and each chart a batch runs in that order outscores the ones before.
struct HeldCharts {
    std::vector<ChartLibraryEntry> entries;   // chart i's library row
    std::vector<hydra::HydraRecord> records;  // the engine's analysis of chart i
    std::vector<int64_t> scores;              // the score chart i's row shows
};

const HeldCharts& held_charts() {
    static const HeldCharts held = [] {
        const std::vector<corpus::ChartWithPaths> found = corpus::charts_with_paths(
            Settings{}.to_analysis_settings(), static_cast<size_t>(2 * kHeldCharts));
        std::vector<const corpus::ChartWithPaths*> picked;
        std::vector<hydra::store::ChartHash> ids;
        std::vector<int64_t> scores;
        for (const corpus::ChartWithPaths& c : found) {
            if (picked.size() == static_cast<size_t>(kHeldCharts)) break;
            const hydra::store::ChartHash id = hydra::app::hash_chart_file(c.chart);
            const std::optional<int64_t> score =
                hydra::store::record_of(id, c.result.record).summary().score;
            if (!score) continue;
            if (std::find(ids.begin(), ids.end(), id) != ids.end()) continue;
            if (std::find(scores.begin(), scores.end(), *score) != scores.end()) continue;
            picked.push_back(&c);
            ids.push_back(id);
            scores.push_back(*score);
        }
        if (picked.size() != static_cast<size_t>(kHeldCharts))
            throw std::runtime_error("the corpus has too few charts with paths of their own score");
        std::vector<size_t> by_score;
        for (size_t i = 0; i < picked.size(); ++i) by_score.push_back(i);
        std::sort(by_score.begin(), by_score.end(),
                  [&](size_t a, size_t b) { return scores[a] < scores[b]; });
        HeldCharts out;
        for (size_t i = 0; i < by_score.size(); ++i) {
            const corpus::ChartWithPaths& c = *picked[by_score[i]];
            out.entries.push_back(corpus::scanned_entry(c.chart, "Held " + std::to_string(i)));
            out.records.push_back(c.result.record);
            out.scores.push_back(scores[by_score[i]]);
        }
        return out;
    }();
    return held;
}

// Held chart `chart`'s library row.
const ChartLibraryEntry& held_entry(int chart) {
    return held_charts().entries[static_cast<size_t>(chart)];
}

// The held chart with the highest score.
constexpr int kTopHeld = kHeldCharts - 1;

// A library of the held charts with no results, under Best path, highest
// first.
std::unique_ptr<AppState> app_on_held_charts(const ScratchPaths& paths) {
    std::unique_ptr<AppState> app = app_with(paths, held_charts().entries);
    app->library.set_sort(hydra::ui::LibrarySort::BestPath, false);
    return app;
}

// The rows on screen, top to bottom, as held chart numbers.
std::vector<int> shown_held(const AppState& app) {
    std::vector<int> out;
    for (size_t i = 0; i < app.library_shown_count(); ++i)
        for (int chart = 0; chart < kHeldCharts; ++chart)
            if (app.library_row_at(i).entry.md5 == held_entry(chart).md5) out.push_back(chart);
    return out;
}

// The held charts whose rows show a score, in chart order.
std::vector<int> scored_held(const AppState& app) {
    std::vector<int> out;
    for (int chart = 0; chart < kHeldCharts; ++chart)
        if (hydra::ui::LibraryRowTestDoor::summary(row_of(app, held_entry(chart).md5))
                .has_scored_best_path())
            out.push_back(chart);
    return out;
}

// The score held chart `chart`'s row shows, if any.
std::optional<int64_t> held_row_score(const AppState& app, int chart) {
    return hydra::ui::LibraryRowTestDoor::summary(row_of(app, held_entry(chart).md5)).score;
}

// The score the store's own read gives chart `md5` under the app's settings;
// none when the store holds no Ready, scored result for it.
std::optional<int64_t> stored_score(AppState& app, const hydra::store::ChartHash& md5) {
    const hydra::store::RecordLookup stored = app.store->lookup_one(md5, app.settings.profile());
    if (stored.status != RecordStatus::Ready) return std::nullopt;
    return stored.record.summary().score;
}

// Whether held chart `chart`'s row shows the score the store's own read gives
// for it under the app's settings, and the store holds a scored result for it.
bool row_shows_stored_score(AppState& app, int chart) {
    const std::optional<int64_t> score = stored_score(app, held_entry(chart).md5);
    return score.has_value() && held_row_score(app, chart) == score;
}

// The order Best path, highest first, gives the held charts when the charts in
// `scored` show their scores and the rest show none: the scored charts by
// score, highest first, then the rest in title order. With nothing scored it
// is the title order the rows start in.
std::vector<int> best_path_order(const std::vector<int>& scored) {
    const HeldCharts& held = held_charts();
    std::vector<int> out = scored;
    std::sort(out.begin(), out.end(), [&](int a, int b) {
        return held.scores[static_cast<size_t>(a)] > held.scores[static_cast<size_t>(b)];
    });
    for (int chart = 0; chart < kHeldCharts; ++chart)
        if (std::find(scored.begin(), scored.end(), chart) == scored.end()) out.push_back(chart);
    return out;
}

// Stores the engine's analysis of held chart `chart` behind the view's back,
// as one song's own analysis stores it.
void save_held_result(AppState& app, int chart) {
    app.store->save(hydra::store::prepare_record(
        held_entry(chart).md5, app.settings.profile(),
        held_charts().records[static_cast<size_t>(chart)]));
}

// The frame time `n` batch refresh gaps after the first frame, at 0: each such
// frame is due a refresh (AppState::kBatchRefreshSeconds).
double refresh_frame(int n) { return n * AppState::kBatchRefreshSeconds; }

// The held charts under Best path, whose batch has stored the first two
// charts and whose rows have read both. The second outscores the first, so a
// sort would lift it above the first; the rows still sit in title order.
struct HeldBatchAfterTwo {
    std::unique_ptr<AppState> app;
    std::shared_ptr<ChartGate> gate = std::make_shared<ChartGate>();

    explicit HeldBatchAfterTwo(const ScratchPaths& paths) : app(app_on_held_charts(paths)) {
        start_redo_batch(*app, gated_engine(gate));
        let_through(*app, *gate, 2);
        app->tick_library(refresh_frame(0));
        REQUIRE(scored_held(*app) == std::vector<int>{0, 1});
        REQUIRE(best_path_order(scored_held(*app)) != best_path_order({}));
        REQUIRE(shown_held(*app) == best_path_order({}));
    }
};

}  // namespace

TEST_CASE("a batch refresh fills scores in where the rows sit; the batch's end sorts them") {
    ScratchPaths paths("appstate_batchhold");
    HeldBatchAfterTwo batch(paths);
    AppState& app = *batch.app;
    CHECK(held_row_score(app, 1) == held_charts().scores[1]);
    CHECK(app.library.counts().analyzed == scored_held(app).size());

    let_through(app, *batch.gate, 3);
    app.tick_library(refresh_frame(1));
    CHECK(scored_held(app).size() == 3);
    CHECK(app.library.counts().analyzed == 3);
    CHECK(shown_held(app) == best_path_order({}));

    batch.gate->allowed.store(kHeldCharts);
    wait_batch_finished(app);
    app.tick_library(refresh_frame(2));
    REQUIRE(scored_held(app).size() == static_cast<size_t>(kHeldCharts));
    CHECK(shown_held(app) == best_path_order(scored_held(app)));
}

// Stop leaves the count where the last refresh read it, so the refresh's own
// check finds nothing new: the same ending as a batch whose last result was
// read just before it finished, held still for the test.
TEST_CASE("a batch whose last result was already read still sorts when it ends") {
    ScratchPaths paths("appstate_batchreadend");
    HeldBatchAfterTwo batch(paths);
    AppState& app = *batch.app;
    stop_batch(app);
    REQUIRE(BackgroundJobsTestDoor::jobs(app).batch_snapshot().value().completed == 2);
    app.tick_library(refresh_frame(1));
    CHECK(shown_held(app) == best_path_order(scored_held(app)));
}

TEST_CASE("a batch's end sorts once, and the next batch sorts when it ends") {
    ScratchPaths paths("appstate_batchonce");
    HeldBatchAfterTwo batch(paths);
    AppState& app = *batch.app;
    stop_batch(app);
    app.tick_library(refresh_frame(1));
    const std::vector<int> first_end = best_path_order(scored_held(app));
    REQUIRE(shown_held(app) == first_end);

    // A song's own result after the end holds its place, however many frames
    // the finished batch stays on its strip. The top chart outscores every
    // other, so a sort would move it.
    save_held_result(app, kTopHeld);
    REQUIRE(app.refresh_library_row(held_entry(kTopHeld).md5));
    REQUIRE(best_path_order(scored_held(app)) != first_end);
    app.tick_library(refresh_frame(2));
    app.tick_library(refresh_frame(3));
    CHECK(shown_held(app) == first_end);

    start_redo_batch(app, gated_engine(std::make_shared<ChartGate>()));
    stop_batch(app);
    app.tick_library(refresh_frame(4));
    CHECK(shown_held(app) == best_path_order(scored_held(app)));
}

// The finished strip's X can let the job go before the frame's tick reads it.
TEST_CASE("a batch dismissed before a tick saw it finish still sorts") {
    ScratchPaths paths("appstate_batchdismiss");
    HeldBatchAfterTwo batch(paths);
    AppState& app = *batch.app;
    stop_batch(app);
    BackgroundJobsTestDoor::jobs(app).drop(JobKind::Batch);
    app.tick_library(refresh_frame(1));
    CHECK(shown_held(app) == best_path_order(scored_held(app)));
}

// ---- the rows take the batch's answers, not a store read --------------------

// A tick takes the batch's tray and asks the store nothing, so a save group
// holding the store's lock does not hold the frame.
TEST_CASE("a tick during a batch does not wait for the store") {
    ScratchPaths paths("appstate_ticknowait");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    auto gate = std::make_shared<ChartGate>();
    start_redo_batch(*app, gated_engine(gate));
    let_through(*app, *gate, 2);  // both charts' answers are in the tray
    REQUIRE(scored_held(*app).empty());

    CHECK(returns_while_held(*app->store, [&] { app->tick_library(refresh_frame(0)); }));
    // The batch ran the first two charts; each row shows what the store holds.
    CHECK(scored_held(*app) == std::vector<int>{0, 1});
    CHECK(row_shows_stored_score(*app, 0));
    CHECK(row_shows_stored_score(*app, 1));
}

// Question 1 of the batch-rows plan: a result saved by someone other than the
// batch reaches its row at the next whole read, not at a batch tick.
TEST_CASE("a tick during a batch re-reads no row the batch did not save") {
    ScratchPaths paths("appstate_tickonlysaved");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    auto gate = std::make_shared<ChartGate>();
    start_redo_batch(*app, gated_engine(gate));
    let_through(*app, *gate, 1);       // held chart 0
    save_held_result(*app, kTopHeld);  // behind the batch's back
    REQUIRE(stored_score(*app, held_entry(kTopHeld).md5).has_value());
    app->tick_library(refresh_frame(0));
    CHECK(row_shows_stored_score(*app, 0));
    CHECK(row_of(*app, held_entry(kTopHeld).md5).status == RecordStatus::NotAnalyzed);
}

TEST_CASE("a batch's end re-reads no row the batch did not save") {
    ScratchPaths paths("appstate_endonlysaved");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    // A batch over held chart 0 alone, so it finishes with nothing stopped.
    app->set_search("\"" + held_entry(0).title + "\"");
    REQUIRE(app->library_shown_count() == 1);
    auto gate = std::make_shared<ChartGate>();
    start_redo_batch(*app, gated_engine(gate));
    app->set_search("");
    gate->allowed.store(1);
    wait_batch_finished(*app);
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().run_error.empty());
    REQUIRE_FALSE(BackgroundJobsTestDoor::jobs(*app).batch_cancelled());
    save_held_result(*app, kTopHeld);  // behind the batch's back, before the end's tick
    REQUIRE(stored_score(*app, held_entry(kTopHeld).md5).has_value());
    app->tick_library(0.0);
    CHECK(row_shows_stored_score(*app, 0));
    CHECK(row_of(*app, held_entry(kTopHeld).md5).status == RecordStatus::NotAnalyzed);
}

// The charts a run that fails as a whole saved never reach the tray
// (run_batch reports none of its open group), so its end reads every row. A
// pool of no workers is a run that fails as a whole (run_work_pool refuses
// it), so the engine never runs.
TEST_CASE("a batch that fails as a whole still re-reads every row when it ends") {
    ScratchPaths paths("appstate_errorreread");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    {
        const ScopedHook seam(hydra::ui::set_app_batch_analyzer_for_test,
                              gated_engine(std::make_shared<ChartGate>()), /*workers=*/0);
        app->start_batch(true);
    }
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
    wait_batch_finished(*app);
    REQUIRE_FALSE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().run_error.empty());
    save_held_result(*app, kTopHeld);  // behind the batch's back
    app->tick_library(0.0);
    CHECK(row_shows_stored_score(*app, kTopHeld));
}

// The batch's lookup fails once (the records table moved aside between chart
// 0's save and its lookup): the status line says what any failed store read
// says, and no row changes.
TEST_CASE("a lookup the batch could not make shows the store's problem") {
    ScratchPaths paths("appstate_traylookupfails");
    std::atomic<int> lookups{0};  // before the app, so it outlives the batch's thread
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    auto gate = std::make_shared<ChartGate>();
    start_redo_batch(*app, gated_engine(gate));
    // Set after start(), while the gate holds every chart: the batch thread
    // reads the seam only once a chart is through, and letting the chart
    // through (the gate's atomic, then run_batch's own hand-off) orders this
    // write before that read.
    BackgroundJobsTestDoor::batch_job(*app)->set_lookup_hold_for_test([&lookups, db = paths.db] {
        if (lookups++ == 0)
            hydra::test::exec_on_file(db, "ALTER TABLE records RENAME TO records_aside");
    });
    const std::vector<int> before = shown_held(*app);
    gate->allowed.store(1);
    double now = 0.0;
    wait_until(
        [&] {
            app->tick_library(now += 1.0);
            return app->status_is_problem();
        },
        "the batch's lookup to fail");
    const std::string from_tick = app->status_message();
    CHECK(row_of(*app, held_entry(0).md5).status == RecordStatus::NotAnalyzed);
    CHECK(shown_held(*app) == before);
    CHECK(app->library.counts().analyzed == 0);

    // The same failure through the window's own row read (read_store).
    app->dismiss_status();
    CHECK_FALSE(app->refresh_library_row(held_entry(0).md5));
    CHECK(app->status_is_problem());
    CHECK(app->status_message() == from_tick);
    CHECK_FALSE(from_tick.empty());

    hydra::test::exec_on_file(paths.db, "ALTER TABLE records_aside RENAME TO records");
}

namespace {

// A library row for a copy of testdata file `relative` (under testdata/) in
// folder `tag`, with the song.ini a folder chart needs to be scanned.
ChartLibraryEntry copied_testdata_chart(const std::string& relative, const std::string& tag) {
    const std::string dir = testtemp::temp_dir(tag);
    const std::vector<uint8_t> bytes =
        hydra::read_file_bytes(corpus::testdata_root() + "\\" + relative);
    const std::string notes = dir + "\\notes.chart";
    audiochart::write_text_file(notes, std::string(bytes.begin(), bytes.end()));
    write_click_ini(dir);
    return entry_for(notes, "Click " + tag);
}

}  // namespace

// O4: the one answer for a chart fills every row that lists it. The same
// corpus chart sits in two folders; a third chart, one note longer, hashes
// differently.
TEST_CASE("a chart in two folders gets both rows from one batch result") {
    ScratchPaths paths("appstate_traycopy");
    const ChartLibraryEntry first = corpus_chart("traycopy");
    const ChartLibraryEntry copy = corpus_chart("traycopy_copy");
    const ChartLibraryEntry other = corpus_chart("trayother", true);
    REQUIRE(first.md5 == copy.md5);
    REQUIRE(first.notespath != copy.notespath);
    REQUIRE(other.md5 != first.md5);
    std::unique_ptr<AppState> app = app_with(paths, {first, copy, other});
    app->set_search("traycopy");
    REQUIRE(app->library_shown_count() == 2);
    auto gate = std::make_shared<ChartGate>();
    gate->allowed.store(1);
    start_redo_batch(*app, gated_engine(gate));
    wait_batch_finished(*app);
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().failed == 0);
    // One chart, one answer.
    REQUIRE(BackgroundJobsTestDoor::batch_job(*app)->answered_count() == 1);
    app->set_search("");
    app->tick_library(0.0);

    const std::optional<int64_t> stored = stored_score(*app, first.md5);
    REQUIRE(stored.has_value());
    int rows = 0;
    for (size_t i = 0; i < app->library_shown_count(); ++i) {
        const hydra::ui::LibraryRow& row = app->library_row_at(i);
        if (row.entry.md5 != first.md5) continue;
        ++rows;
        CHECK(row.status == RecordStatus::Ready);
        CHECK(hydra::ui::LibraryRowTestDoor::summary(row).score == stored);
    }
    CHECK(rows == 2);
    CHECK(row_of(*app, other.md5).status == RecordStatus::NotAnalyzed);
}

// O7 and O13: a failure the store keeps reaches its row as the store's
// answer, read here by a second app's own row read on the same file; a
// failure the store does not keep leaves its row as it was. A chart with no
// Expert notes (testdata/parse_edge/c15_unterminated_drums.chart, which
// expected_expert.tsv lists as NoNotesError) is a failure the store keeps; a
// chart whose file is gone is one it does not keep.
TEST_CASE("a failed chart whose failure the batch stored shows on its row, and one it did not "
          "store keeps its row") {
    ScratchPaths paths("appstate_trayfailures");
    const ChartLibraryEntry no_notes =
        copied_testdata_chart("parse_edge\\c15_unterminated_drums.chart", "trayfailures_nonotes");
    const ChartLibraryEntry gone = corpus_chart("trayfailures_gone");
    REQUIRE(no_notes.md5 != gone.md5);
    std::filesystem::remove(std::filesystem::u8path(gone.notespath));
    std::unique_ptr<AppState> app = app_with(paths, {no_notes, gone});
    const hydra::store::ChartHash kept = no_notes.md5;
    const hydra::store::ChartHash not_kept = gone.md5;
    const RecordStatus not_kept_before = row_of(*app, not_kept).status;
    auto gate = std::make_shared<ChartGate>();
    gate->allowed.store(2);
    start_redo_batch(*app, gated_engine(gate));
    wait_batch_finished(*app);
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().failed == 2);
    app->tick_library(0.0);

    AppState second(Settings{}, RecordStoreTestDoor::open_unique(paths.db));
    second.refresh_library_row(kept);
    second.refresh_library_row(not_kept);
    CHECK(row_of(second, kept).status != RecordStatus::NotAnalyzed);  // the store kept it
    CHECK(row_of(*app, kept).status == row_of(second, kept).status);
    CHECK(row_of(*app, kept).best_label() == row_of(second, kept).best_label());
    CHECK(row_of(*app, not_kept).status == not_kept_before);
    CHECK(row_of(*app, not_kept).status == row_of(second, not_kept).status);
}

TEST_CASE("a paused batch's stored results reach their rows") {
    ScratchPaths paths("appstate_traypaused");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    auto gate = std::make_shared<ChartGate>();
    start_redo_batch(*app, gated_engine(gate));
    let_through(*app, *gate, 1);
    BackgroundJobsTestDoor::jobs(*app).pause_batch();
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value().paused);
    app->tick_library(0.0);
    CHECK(row_shows_stored_score(*app, 0));
    CHECK(app->library.counts().analyzed == 1);
}

// No tick ran while the batch ran: the stopped batch's end puts both answers
// on their rows, then sorts once.
TEST_CASE("a stopped batch's stored results reach their rows, then the list sorts") {
    ScratchPaths paths("appstate_traystopped");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    auto gate = std::make_shared<ChartGate>();
    start_redo_batch(*app, gated_engine(gate));
    let_through(*app, *gate, 2);
    stop_batch(*app);
    REQUIRE(scored_held(*app).empty());  // no tick has read the tray

    app->tick_library(refresh_frame(1));
    REQUIRE(scored_held(*app) == std::vector<int>{0, 1});
    CHECK(row_shows_stored_score(*app, 0));
    CHECK(row_shows_stored_score(*app, 1));
    // The second chart outscores the first, so the sort moves the rows.
    REQUIRE(best_path_order(scored_held(*app)) != best_path_order({}));
    CHECK(shown_held(*app) == best_path_order(scored_held(*app)));
}

// One song's result, stored while no batch runs, shows on its row, and the
// row stays where it sits until the next sort.
TEST_CASE("one song's stored result keeps its row in place, with no batch running") {
    ScratchPaths paths("appstate_rowhold");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    app->library.set_sort(hydra::ui::LibrarySort::BestPath, false);
    const std::vector<std::string> before = shown_notespaths(*app);
    // Two charts with paths: at most one of them is the top row, so a sort
    // would lift the lower one, the only row with a score, to the top.
    const std::vector<corpus::ChartWithPaths> charts =
        corpus::charts_with_paths(app->settings.to_analysis_settings(), 2);
    REQUIRE(charts.size() == 2);
    const corpus::ChartWithPaths& lower =
        place_of(before, charts[0].chart) > place_of(before, charts[1].chart) ? charts[0]
                                                                              : charts[1];
    const size_t at = place_of(before, lower.chart);
    REQUIRE(at > 0);
    REQUIRE(at < before.size());

    save_engine_result(*app, lower);
    REQUIRE(app->refresh_library_row(hydra::app::hash_chart_file(lower.chart)));
    CHECK(shown_notespaths(*app) == before);
    CHECK(app->library_row_at(at).status == RecordStatus::Ready);
    CHECK(hydra::ui::LibraryRowTestDoor::summary(app->library_row_at(at)).has_scored_best_path());
    app->tick_library(0.0);  // no batch, so no end to sort at
    CHECK(shown_notespaths(*app) == before);
}

TEST_CASE("a settings change's re-read of the summaries sorts a held order at once") {
    ScratchPaths paths("appstate_settingssort");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    // The top chart's own result: its row reads it in place, below the
    // unscored rows a sort would put after it.
    save_held_result(*app, kTopHeld);
    REQUIRE(app->refresh_library_row(held_entry(kTopHeld).md5));
    REQUIRE(scored_held(*app) == std::vector<int>{kTopHeld});
    REQUIRE(shown_held(*app) == best_path_order({}));
    app->refresh_library_summaries();
    CHECK(shown_held(*app) == best_path_order(scored_held(*app)));
}

// A reload replaces every row and then reads their summaries, and the list
// comes up sorted on them.
TEST_CASE("a reload comes up sorted under Best path") {
    ScratchPaths paths("appstate_reloadsort");
    std::unique_ptr<AppState> app = app_on_held_charts(paths);
    // The top chart's own result, behind the view's back. Its row sits last
    // in title order, and a sort lifts it above the unscored rows.
    save_held_result(*app, kTopHeld);
    REQUIRE(best_path_order({kTopHeld}) != best_path_order({}));
    app->reload_library();
    REQUIRE(scored_held(*app) == std::vector<int>{kTopHeld});
    CHECK(row_shows_stored_score(*app, kTopHeld));
    CHECK(shown_held(*app) == best_path_order(scored_held(*app)));
}

// ---- scans and the batch ----------------------------------------------------

namespace {

// Starts a Redo batch over the whole library that keeps running until the
// test presses Stop: each chart's analysis waits on the batch's own cancel
// check (its progress callback throws once Stop is pressed).
void start_batch_until_stopped(AppState& app) {
    start_redo_batch(app, [](const std::string&, const hydra::app::AnalysisSettings&,
                             const std::function<void(float)>& on_progress,
                  const std::optional<hydra::ChartDrumKeys>&)
                              -> hydra::app::AnalysisResult {
        testwait::tick_until_thrown([&] { on_progress(0.0f); }, "the test to press Stop");
    });
    REQUIRE(app.settings_lock() == AppState::SettingsLock::Batch);
}

}  // namespace

// The same chart can sit in two folders; only the copy that was clicked is
// the selected row.
TEST_CASE("is_selected_row: the selected row is the one with its notespath, not its md5") {
    ScratchPaths paths("appstate_selrow");
    // One corpus chart copied into two song folders.
    const ChartLibraryEntry first = corpus_chart("selrow_first");
    const ChartLibraryEntry twin = corpus_chart("selrow_twin");
    REQUIRE(first.md5 == twin.md5);
    REQUIRE(first.notespath != twin.notespath);
    std::unique_ptr<AppState> app = app_with(paths, {first, twin});
    hydra::ui::OpenSongEntryTestDoor::replace(*app, first);
    CHECK(app->is_selected_row(first));
    CHECK_FALSE(app->is_selected_row(twin));
    hydra::ui::OpenSongEntryTestDoor::clear(*app);
    CHECK_FALSE(app->is_selected_row(first));
}

// Every way to start a scan is refused while a batch runs, and the status
// line says why, as news that fades (D51 call 24, D62 item 4).
TEST_CASE("a scan cannot start during a batch, and the status line says so") {
    ScratchPaths paths("appstate_scanbatch");
    std::unique_ptr<AppState> app = app_on(paths);
    app->settings.chartfolders = {"C:\\charts"};
    start_batch_until_stopped(*app);

    CHECK_FALSE(app->can_scan());
    GenerationWatcher status;
    status.changed(app->status_generation());
    app->start_scan();
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Scan));
    CHECK(app->status_message() == AppState::kBatchRunningStatus);
    // News, which fades: set_status's form, not set_problem's. The view
    // times the fade off the status generation changing.
    CHECK_FALSE(app->status_is_problem());
    CHECK(status.changed(app->status_generation()));

    stop_batch(*app);
    CHECK(app->can_scan());
}

namespace {

// A library read before a scan that has since replaced the chart table, with
// no frame run in between, so the rows are older than the store. `kept` is
// what the scan wrote for a chart still in the folder, edited before the
// scan; `before_edit` is the row the library holds for it, the same folder's
// chart before the edit. `removed` is a corpus chart outside the scanned
// folder, so a row the scan dropped.
struct RowsOlderThanScan {
    ChartLibraryEntry kept;
    ChartLibraryEntry before_edit;
    ChartLibraryEntry removed;
    std::unique_ptr<AppState> app;
};

RowsOlderThanScan rows_older_than_scan(const ScratchPaths& paths, const std::string& tag) {
    RowsOlderThanScan s;
    // The edit takes out the note the first copy has at the top of its drums.
    s.before_edit = corpus_chart(tag, /*extra_note=*/true);
    s.kept = corpus_chart(tag);
    REQUIRE(s.kept.notespath == s.before_edit.notespath);
    REQUIRE(s.kept.md5 != s.before_edit.md5);
    REQUIRE(s.kept.sig != s.before_edit.sig);  // so the scan reads the file again
    s.removed = corpus::scanned_entry(corpus::first_chart_with_suffix(".mid"), "Removed");
    REQUIRE(s.removed.md5 != s.kept.md5);
    REQUIRE(s.removed.md5 != s.before_edit.md5);
    s.app = app_with(paths, {s.before_edit, s.removed});
    s.app->settings.chartfolders = {s.kept.rootfolder};
    s.app->start_scan();
    REQUIRE(BackgroundJobsTestDoor::jobs(*s.app).held(JobKind::Scan));
    wait_until([&] { return BackgroundJobsTestDoor::jobs(*s.app).finished(JobKind::Scan); },
               "the scan to finish");
    const auto progress = BackgroundJobsTestDoor::jobs(*s.app).scan_snapshot().value();
    REQUIRE(progress.charts_found == 1);
    REQUIRE(s.app->library_shown_count() == 2);  // no frame has read the new table
    return s;
}

}  // namespace

// A click in the frame a scan finishes acts like a click one frame later: it
// opens the chart the scan kept, under the hash the scan wrote.
TEST_CASE("a click right after a scan, before any frame, opens the chart the scan kept") {
    ScratchPaths paths("appstate_scanclick");
    RowsOlderThanScan s = rows_older_than_scan(paths, "scan_click");
    s.app->select(row_of(*s.app, s.before_edit.md5).entry, hydra::ui::SelectionSource::Click);
    REQUIRE(s.app->open_song_entry().has_value());
    CHECK(s.app->details_open());
    CHECK(s.app->open_song_entry()->notespath == s.kept.notespath);
    CHECK(s.app->open_song_entry()->md5 == s.kept.md5);
    settle(*s.app);
}

// The one silent no-op left: the scan really removed the clicked row.
TEST_CASE("a click right after a scan on a row the scan removed does nothing") {
    ScratchPaths paths("appstate_scanclickgone");
    RowsOlderThanScan s = rows_older_than_scan(paths, "scan_click_gone");
    s.app->select(row_of(*s.app, s.removed.md5).entry, hydra::ui::SelectionSource::Click);
    CHECK_FALSE(s.app->open_song_entry().has_value());
    CHECK_FALSE(s.app->details_open());
    CHECK(s.app->status_message().empty());
}

// The confirm's count and the button's N count one thing, so they agree even
// in the frame a scan finishes.
TEST_CASE("the batch confirm right after a scan, before any frame, counts the library's N") {
    ScratchPaths paths("appstate_scanconfirm");
    RowsOlderThanScan s = rows_older_than_scan(paths, "scan_confirm");
    s.app->open_batch_confirm();
    REQUIRE(s.app->batch_confirm_pending);
    CHECK(s.app->batch_scope_charts() == static_cast<int64_t>(s.app->library_shown_count()));
    CHECK(s.app->batch_scope_charts() == 1);
}

// wait-idle in the GUI tests waits on this one list (finding 109).
TEST_CASE("any_job_running counts a running batch, and a click's job until tick collects it") {
    ScratchPaths paths("appstate_anyjob");
    std::unique_ptr<AppState> app = app_on(paths);
    CHECK_FALSE(app->any_job_running());

    start_batch_until_stopped(*app);
    CHECK(app->any_job_running());
    stop_batch(*app);
    CHECK_FALSE(app->any_job_running());  // a finished batch is not running

    // The click's job counts while it runs, cancelled or not, until tick()
    // collects it. The latch holds it inside its analysis, so it is still
    // running when the check reads it.
    const ChartLibraryEntry song = corpus_chart("click_anyjob");
    RecordStoreTestDoor::rebuild_chart_library(*app->store, {song});
    ViewLatch latch;  // after the app: see ViewLatch
    app->select(song, hydra::ui::SelectionSource::Click);
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::View));
    latch.wait_entered(*app, 1);
    app->cancel_view();
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).working(JobKind::View));
    CHECK(app->any_job_running());
    latch.release();
    settle(*app);
    CHECK_FALSE(app->any_job_running());
}

// The confirm counts library rows, every copy included, like the library
// does (D76), and reads which have a result from the store, not from the
// library's cached rows.
TEST_CASE("the confirm counts every library row, and rows with a result from the store") {
    ScratchPaths paths("appstate_confirm");
    auto store = RecordStoreTestDoor::open_unique(paths.db);
    // One corpus chart in two song folders, and the same chart with one more
    // note, so a chart of its own.
    const ChartLibraryEntry first = corpus_chart("confirm_first");
    const ChartLibraryEntry copy = corpus_chart("confirm_copy");
    const ChartLibraryEntry other = corpus_chart("confirm_other", /*extra_note=*/true);
    REQUIRE(copy.md5 == first.md5);
    REQUIRE(other.md5 != first.md5);
    RecordStoreTestDoor::rebuild_chart_library(*store, {first, copy, other});
    AppState app(Settings{}, std::move(store));
    REQUIRE(app.library_shown_count() == 3);

    // The engine's result for the chart, stored behind the library's back: no
    // reload.
    save_engine_result(
        app, corpus::ChartWithPaths{first.notespath,
                                    hydra::app::analyze_chart_file(
                                        first.notespath, app.settings.to_analysis_settings())});
    app.open_batch_confirm();

    CHECK(app.batch_scope_charts() == app.library_shown_count());
    int64_t copies_of_first = 0;
    for (size_t i = 0; i < app.library_shown_count(); ++i)
        if (app.library_row_at(i).entry.md5 == first.md5) ++copies_of_first;
    REQUIRE(copies_of_first == 2);  // the two song folders holding the chart
    CHECK(app.batch_scope_with_result() == copies_of_first);
}

namespace {

// Opens the batch confirm on `app` and checks that the plan it shows runs the
// rows on screen and nothing else: the same charts, none of them with a
// result, and none of the charts in `with_result`.
void check_confirm_runs_shown_rows(AppState& app, const std::vector<int>& with_result) {
    std::vector<hydra::store::ChartHash> on_screen;
    for (size_t i = 0; i < app.library_shown_count(); ++i) {
        const hydra::ui::LibraryRow& row = app.library_row_at(i);
        CHECK(row.status == RecordStatus::NotAnalyzed);
        on_screen.push_back(row.entry.md5);
    }
    app.open_batch_confirm();
    REQUIRE(app.batch_confirm_pending);
    std::vector<hydra::store::ChartHash> planned;
    for (const ChartLibraryEntry& item : app.batch_plan_for(true).todo)
        planned.push_back(item.md5);
    std::sort(on_screen.begin(), on_screen.end());
    std::sort(planned.begin(), planned.end());
    CHECK(planned == on_screen);
    CHECK(app.batch_scope_charts() == static_cast<int64_t>(app.library_shown_count()));
    CHECK(app.batch_scope_charts() <
          static_cast<int64_t>(app.library.counts().of(hydra::ui::StatusChip::All)));
    CHECK(app.batch_scope_with_result() == 0);
    for (const int chart : with_result) {
        const hydra::store::ChartHash md5 = library_entry(chart).md5;
        CHECK(std::find(planned.begin(), planned.end(), md5) == planned.end());
    }
    app.close_batch_confirm();
}

}  // namespace

// D115: the Analyze button runs the rows on screen, the search and the chip
// both applied, not every row the search matches.
TEST_CASE("the batch confirm counts the rows on screen when a search and a chip narrow them") {
    ScratchPaths paths("appstate_confirmchip");
    auto store = RecordStoreTestDoor::open_unique(paths.db);
    std::vector<ChartLibraryEntry> charts;
    for (int i = 0; i < 20; ++i) charts.push_back(library_entry(i));
    RecordStoreTestDoor::rebuild_chart_library(*store, charts);
    // Charts the search below matches, each with a result, so the Not
    // analyzed chip hides them.
    const std::vector<int> with_result = {0, 3, 5, 8};
    for (const int i : with_result)
        hydra::test::save_batch_record(*store, library_entry(i).md5, Settings{}.sp_cap);
    AppState app(Settings{}, std::move(store));

    app.set_search("hash00");
    const size_t matches = app.library_shown_count();
    for (const int i : with_result)
        CHECK(row_of(app, library_entry(i).md5).status != RecordStatus::NotAnalyzed);
    app.library.set_chip(hydra::ui::StatusChip::NotAnalyzed);
    REQUIRE(app.library_shown_count() + with_result.size() == matches);
    check_confirm_runs_shown_rows(app, with_result);

    // The chip alone narrows the table too.
    app.set_search("");
    REQUIRE(app.library_shown_count() > matches - with_result.size());
    check_confirm_runs_shown_rows(app, with_result);
}

// D79: the plan the confirm showed is the plan the batch runs. A result that
// lands after the confirm opened changes nothing the batch does, because the
// run reads no second list from the store.
TEST_CASE("the batch runs the plan the confirm showed, with no second store read") {
    ScratchPaths paths("appstate_confirmplan");
    std::unique_ptr<AppState> app = app_with(paths, {held_entry(0), held_entry(1)});
    app->open_batch_confirm();
    REQUIRE(app->batch_scope_with_result() == 0);
    REQUIRE(app->batch_scope_charts() == 2);

    // The engine's result for chart 1, stored after the confirm opened: a
    // second read would now skip this chart.
    save_held_result(*app, 1);
    app->start_batch(false);  // the app's own analyzer
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
    wait_batch_finished(*app);

    const hydra::ui::BatchJob::Snapshot s =
        BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value();
    CHECK(s.run_error.empty());
    CHECK(s.total == 2);
    CHECK(s.skipped == 0);
    CHECK(s.analyzed == 2);
    CHECK(s.failed == 0);
}

// D72 item 2: the startup open reads "couldn't open" even when SQLite only
// notices the junk at its first statement. main() shows it in a message box.
TEST_CASE("an AppState whose database can't open fails its startup open with DatabaseOpen") {
    ScratchPaths paths("appstate_junkdb");  // puts the overrides back when it ends
    hydra::test::write_junk_db(paths.db);
    AppState app;
    app.wait_store_open();
    CHECK_FALSE(app.store_ready());
    REQUIRE(app.store_open_failed());
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
    try {
        std::rethrow_exception(app.store_open_error());
    } catch (const hydra::KindedError& e) {
        CHECK(e.kind() == hydra::ErrorKind::DatabaseOpen);
    }
}

// ---- the startup open (DBUP) ------------------------------------------------

TEST_CASE("the startup open runs on its own thread and tick collects the store and library") {
    ScratchPaths paths("appstate_startopen");
    seeded_store(paths.db).reset();

    // Hold the open at its first report, as the GUI test's gate does.
    std::atomic<bool> open{false};
    const ScopedHook gate(
        hydra::ui::set_store_open_gate_for_test,
        [&](const hydra::ui::StoreOpenProgress&, const std::function<bool()>& cancelled) {
            wait_until([&] { return open.load() || cancelled(); },
                       "the test to let the open go on");
        });
    AppState app;

    // The constructor returned with the open still held: nothing is ready,
    // the job counts as running, and a tick collects nothing.
    CHECK_FALSE(app.store_ready());
    CHECK_FALSE(app.store_open_failed());
    CHECK(app.any_job_running());
    CHECK_FALSE(app.store_in_use());  // the open builds a store of its own
    app.tick(0.0);
    CHECK_FALSE(app.store_ready());

    open = true;
    wait_until([&] { return !BackgroundJobsTestDoor::jobs(app).working(JobKind::StoreOpen); },
               "the startup open to finish");
    app.tick(0.0);

    REQUIRE(app.store_ready());
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::StoreOpen));
    CHECK_FALSE(app.any_job_running());
    CHECK(app.library_shown_count() == static_cast<size_t>(kChartCount));
    CHECK(app.status_message().empty());
    // The library's one chart count is the rows the model holds. The open's
    // steps and their counted bars are StoreOpenJob's own test's to check
    // ("jobs: the startup open reads saved paths with its own words, then the
    // library", test_library_jobs.cpp).
    const uint64_t charts = static_cast<uint64_t>(app.store->chart_library_count());
    CHECK(charts == static_cast<uint64_t>(kChartCount));
    CHECK(charts == app.library.rows().size());
}

TEST_CASE("an AppState closed during its startup open stops the open") {
    ScratchPaths paths("appstate_startclose");
    seeded_store(paths.db).reset();
    std::atomic<bool> gave_up{false};
    const ScopedHook gate(
        hydra::ui::set_store_open_gate_for_test,
        [&](const hydra::ui::StoreOpenProgress&, const std::function<bool()>& cancelled) {
            wait_until(cancelled, "the closing app to cancel the open");
            gave_up = true;
        });
    {
        AppState app;
        CHECK_FALSE(app.store_ready());
    }  // the destructor cancels the held open and joins it
    CHECK(gave_up);
}

TEST_CASE("a library read that fails after the startup open is the status line's problem") {
    ScratchPaths paths("appstate_startreadfail");
    REQUIRE(seed_scanned_corpus(paths) > 0);
    // Dropped once the store is open (it would make a missing table again),
    // at the chart list's first report, before any row is read.
    const ScopedHook gate(
        hydra::ui::set_store_open_gate_for_test,
        [&](const hydra::ui::StoreOpenProgress& p, const std::function<bool()>&) {
            if (p.step == hydra::ui::StoreOpenProgress::Step::ReadingCharts && p.rows_done == 0)
                hydra::test::exec_on_file(paths.db, "DROP TABLE charts; DROP TABLE records;");
        });
    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    CHECK(app.library.rows().empty());
    CHECK(app.status_is_problem());
    CHECK(app.status_message() == database_read_sentence());
}

// D115 A1-6b (user decision 2026-10-14): a library file older than 2.2.0 is
// set aside and a fresh library starts. The app says so once, in an
// information box, and the scan that refills the library waits for the box.
TEST_CASE("an AppState on a pre-2.2.0 library sets it aside, leaves one notice, then asks for "
          "a scan") {
    ScratchPaths paths("appstate_setaside");
    const std::string aside = hydra::store::set_aside_path(paths.db);
    auto remove_aside = [&] {
        for (const std::string& f : hydra::store::with_side_files(aside))
            std::filesystem::remove(std::filesystem::u8path(f));
    };
    remove_aside();
    REQUIRE(scratch_settings().save());  // chart folders that a scan could read
    // A copy: the checked-in file is never opened.
    std::filesystem::copy_file(
        std::filesystem::u8path(corpus::testdata_root() + "/store/v2.1.0-schema4.db"),
        std::filesystem::u8path(paths.db), std::filesystem::copy_options::overwrite_existing);
    {
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        CHECK(std::filesystem::exists(std::filesystem::u8path(aside)));
        CHECK(app.library.rows().empty());
        // The sentence waits for main.cpp's box, and the scan waits for the
        // box to close.
        CHECK(app.startup_notice() == hydra::app::old_library_set_aside_notice(paths.db));
        CHECK_FALSE(app.request_scan);
        CHECK_FALSE(app.scan_started_by_open);
        app.tick(0.0);
        CHECK_FALSE(app.request_scan);
        CHECK(app.startup_notice() == hydra::app::old_library_set_aside_notice(paths.db));

        app.startup_notice_closed();
        CHECK(app.startup_notice().empty());
        CHECK(app.request_scan);
        // Hydra starts this scan on its own after an older Hydra's file was
        // set aside, so it is the open's scan (D268).
        CHECK(app.scan_started_by_open);
        CHECK(app.scan_for_older_version);
        // Once: a second close asks for nothing more.
        app.request_scan = false;
        app.startup_notice_closed();
        CHECK_FALSE(app.request_scan);
    }
    remove_aside();
}

// D268: the scan after the set-aside box is one Hydra starts itself, so a chart
// folder it cannot read stops it with the open's sentence, not the manual one.
TEST_CASE("the scan after the set-aside box says the library needs a scan when a chart folder "
          "cannot be read") {
    ScratchPaths paths("appstate_setasidemissing");
    const std::string aside = hydra::store::set_aside_path(paths.db);
    auto remove_aside = [&] {
        for (const std::string& f : hydra::store::with_side_files(aside))
            std::filesystem::remove(std::filesystem::u8path(f));
    };
    remove_aside();
    const std::string missing = testtemp::temp_path("appstate_setasidemissing", "_nofolder");
    REQUIRE_FALSE(std::filesystem::exists(std::filesystem::u8path(missing)));
    Settings s = scratch_settings();
    s.chartfolders.push_back(missing);
    REQUIRE(s.save());
    std::filesystem::copy_file(
        std::filesystem::u8path(corpus::testdata_root() + "/store/v2.1.0-schema4.db"),
        std::filesystem::u8path(paths.db), std::filesystem::copy_options::overwrite_existing);
    {
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        REQUIRE_FALSE(app.startup_notice().empty());
        app.startup_notice_closed();
        CHECK_FALSE(app.request_scan);
        CHECK_FALSE(app.scan_started_by_open);
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
        CHECK(app.status_is_problem());
        CHECK(app.status_message() ==
              hydra::app::library_scan_blocked_notice(missing, hydra::app::ScanAsker::Open));
    }
    remove_aside();
}

namespace {

// Waits for `app`'s store to open, then checks the open asked for the startup
// scan with no notice and no status line, and did not mark it as an older
// version's scan.
void check_open_asked_startup_scan(AppState& app) {
    app.wait_store_open();
    REQUIRE(app.store_ready());
    CHECK(app.startup_notice().empty());
    CHECK(app.request_scan);
    CHECK(app.scan_started_by_open);
    CHECK_FALSE(app.scan_for_older_version);
    CHECK(app.status_message().empty());
}

}  // namespace

// Every open scans, a current library's too. Its scan is not marked as an
// older version's, so nothing says the library needs one.
TEST_CASE("an AppState on a current library leaves no notice and asks for a scan") {
    ScratchPaths paths("appstate_nosetaside");
    REQUIRE(scratch_settings().save());  // chart folders that a scan could read
    seeded_store(paths.db).reset();
    AppState app;
    check_open_asked_startup_scan(app);
    // No box was up, so its close asks for nothing more.
    app.request_scan = false;
    app.startup_notice_closed();
    CHECK_FALSE(app.request_scan);
    CHECK_FALSE(std::filesystem::exists(
        std::filesystem::u8path(hydra::store::set_aside_path(paths.db))));
}

// The open's scan is refused where a scan the user starts is.
TEST_CASE("an open that cannot scan asks for no scan and starts no job") {
    ScratchPaths paths("appstate_opennoscan");
    seeded_store(paths.db).reset();
    SUBCASE("no chart folders") {
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        REQUIRE(app.settings.chartfolders.empty());
        CHECK_FALSE(app.request_scan);
        CHECK_FALSE(app.scan_started_by_open);
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
        CHECK(app.status_message().empty());
    }
    SUBCASE("a settings file that cannot be read") {
        const std::string bad = "chartfolder=" + corpus::root() + "\nsp_cap=abc\n";
        testtemp::write_bytes(paths.ini, std::vector<uint8_t>(bad.begin(), bad.end()));
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        REQUIRE_FALSE(app.settings_error.empty());
        CHECK_FALSE(app.request_scan);
        CHECK_FALSE(app.scan_started_by_open);
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    }
    // The library needs no scan, so the line says nothing was scanned, the
    // sentence a scan the user starts gets.
    SUBCASE("a chart folder that cannot be read") {
        const std::string missing = testtemp::temp_path("appstate_opennoscan", "_nofolder");
        REQUIRE_FALSE(std::filesystem::exists(std::filesystem::u8path(missing)));
        Settings s = scratch_settings();
        s.chartfolders.push_back(missing);
        REQUIRE(s.save());
        AppState app;
        app.wait_store_open();
        REQUIRE(app.store_ready());
        CHECK_FALSE(app.request_scan);
        CHECK_FALSE(app.scan_started_by_open);
        CHECK_FALSE(app.scan_for_older_version);
        CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
        CHECK(app.status_is_problem());
        CHECK(app.status_message() ==
              hydra::app::library_scan_blocked_notice(missing, hydra::app::ScanAsker::User));
        CHECK(app.library_shown_count() == static_cast<size_t>(kChartCount));
    }
}

// ---- the scan on open of a library an older Hydra scanned --------------------

namespace {

// The scanned corpus library on `paths` (seed_scanned_corpus), with the
// song-list stamp row an older Hydra left in its file, and the corpus as the
// ini's chart folders plus `extra_folders`. Returns how many rows the library
// holds.
size_t seed_library_with_leftover_stamp(const ScratchPaths& paths,
                                        const std::vector<std::string>& extra_folders = {}) {
    const size_t charts = seed_scanned_corpus(paths);
    Settings s = scratch_settings();
    for (const std::string& f : extra_folders) s.chartfolders.push_back(f);
    REQUIRE(s.save());
    hydra::test::exec_on_file(
        paths.db, "INSERT OR REPLACE INTO meta (key, value) VALUES ('chart_meta_version', '5')");
    return charts;
}

}  // namespace

// The stamp row decides nothing: the open asks for the startup scan every
// open asks for, worded as the user's own, and every row keeps the length its
// scan stored.
TEST_CASE("an AppState on a library an older Hydra scanned asks for the startup scan, not as an "
          "older version's") {
    ScratchPaths paths("appstate_rescanopen");
    seed_library_with_leftover_stamp(paths);
    AppState app;
    check_open_asked_startup_scan(app);
    const std::vector<hydra::store::ChartLibraryEntry> stored = app.store->list_chart_library(0, -1);
    REQUIRE_FALSE(stored.empty());
    for (const hydra::store::ChartLibraryEntry& e : stored) {
        CAPTURE(e.notespath);
        CHECK(e.timing.has_value());
    }
}

TEST_CASE("an AppState on an empty library asks for a scan, not as an older version's") {
    ScratchPaths paths("appstate_rescanempty");
    REQUIRE(scratch_settings().save());
    RecordStoreTestDoor::open_unique(paths.db).reset();
    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    CHECK(app.library.rows().empty());
    CHECK(app.request_scan);
    CHECK(app.scan_started_by_open);
    CHECK_FALSE(app.scan_for_older_version);
}

// A cancelled scan writes nothing, so the library stays as it was; a finished
// one rewrites it from the chart folders.
TEST_CASE("a cancelled scan on open leaves the library as it was; a finished one rewrites it") {
    ScratchPaths paths("appstate_rescancancel");
    const size_t seeded = seed_library_with_leftover_stamp(paths);
    AppState app;
    app.wait_store_open();
    REQUIRE(app.request_scan);
    // Cancelled while it is held at its start, so the cancel cannot lose a
    // race with a scan that finishes first; the job checks the flag after
    // reading the charts.
    {
        HeldScan held;
        run_requested_scan(app);
        BackgroundJobsTestDoor::jobs(app).cancel(JobKind::Scan);
        held.release();
        wait_scan_finished(app);
    }
    CHECK(BackgroundJobsTestDoor::jobs(app).scan_snapshot().value().cancelled);
    app.tick_library(0.0);
    CHECK(app.library_shown_count() == seeded);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));

    app.start_scan();
    REQUIRE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    wait_until([&] { return BackgroundJobsTestDoor::jobs(app).finished(JobKind::Scan); },
               "the scan to finish");
    const hydra::ui::ScanProgress done = BackgroundJobsTestDoor::jobs(app).scan_snapshot().value();
    CHECK_FALSE(done.cancelled);
    app.tick_library(0.0);
    // The scan read the saved settings' one folder, the corpus, and found
    // every chart file in it.
    REQUIRE(app.settings.chartfolders == std::vector<std::string>{corpus::root()});
    CHECK(static_cast<size_t>(done.charts_found) == corpus::chart_paths().size());
    CHECK(app.library_shown_count() == static_cast<size_t>(done.charts_found));
}

TEST_CASE("a refused start_scan drops the open's mark so a later scan the user starts has no notice") {
    ScratchPaths paths("appstate_rescanrefused");
    seed_library_with_leftover_stamp(paths);
    AppState app;
    app.wait_store_open();
    REQUIRE(app.scan_started_by_open);
    app.settings.chartfolders.clear();  // can_scan says no
    app.start_scan();
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    CHECK_FALSE(app.scan_started_by_open);
    CHECK_FALSE(app.scan_for_older_version);
}

// A scan over a folder it cannot list would drop that folder's charts and
// their results, so the open asks for no scan and says which folder, worded
// as for any scan but the one after a set-aside file.
TEST_CASE("a library an older Hydra scanned with a chart folder that cannot be read starts no "
          "scan") {
    ScratchPaths paths("appstate_rescanmissing");
    const std::string missing = testtemp::temp_path("appstate_rescanmissing", "_nofolder");
    REQUIRE_FALSE(std::filesystem::exists(std::filesystem::u8path(missing)));
    const size_t seeded = seed_library_with_leftover_stamp(paths, {missing});
    int64_t records_before = 0;
    {
        RecordStore before = RecordStoreTestDoor::open(paths.db);
        records_before = RecordStoreTestDoor::record_count(before);
    }
    REQUIRE(records_before > 0);

    AppState app;
    app.wait_store_open();
    app.tick(0.0);
    REQUIRE(app.store_ready());
    CHECK_FALSE(app.request_scan);
    CHECK_FALSE(app.scan_started_by_open);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    CHECK(app.status_is_problem());
    CHECK(app.status_message() ==
          hydra::app::library_scan_blocked_notice(missing, hydra::app::ScanAsker::User));
    CHECK(app.library_shown_count() == seeded);
    CHECK(RecordStoreTestDoor::record_count(*app.store) == records_before);
}

// D266 (user ruling "Refuse, like on open"): the scan the user starts stops at
// a missing chart folder too, and writes nothing. D268 ("Its own sentence"):
// it says nothing was scanned, not that the library needs a scan.
TEST_CASE("start_scan with a chart folder that cannot be read starts no scan and keeps every "
          "result") {
    ScratchPaths paths("appstate_scanmissing");
    const std::string missing = testtemp::temp_path("appstate_scanmissing", "_nofolder");
    REQUIRE_FALSE(std::filesystem::exists(std::filesystem::u8path(missing)));
    const size_t seeded = seed_scanned_corpus(paths);
    Settings s = scratch_settings();
    s.chartfolders.push_back(missing);
    REQUIRE(s.save());
    int64_t records_before = 0;
    {
        RecordStore before = RecordStoreTestDoor::open(paths.db);
        records_before = RecordStoreTestDoor::record_count(before);
    }
    REQUIRE(records_before > 0);

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    REQUIRE_FALSE(app.request_scan);  // the open's own scan was refused
    REQUIRE(app.can_scan());          // and the toolbar's button stays on
    app.dismiss_status();             // the open's line, so the one below is the click's
    app.start_scan();
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    CHECK_FALSE(app.scan_started_by_open);
    CHECK(app.status_is_problem());
    CHECK(app.status_message() ==
          hydra::app::library_scan_blocked_notice(missing, hydra::app::ScanAsker::User));
    app.tick_library(0.0);
    CHECK(app.library_shown_count() == seeded);
    CHECK(RecordStoreTestDoor::record_count(*app.store) == records_before);
}

// ---- a scan in the background ------------------------------------------------

// While any scan runs, the library analysis and a second scan are turned
// away; both come back once the scan is collected, with no click.
TEST_CASE("a running scan turns away the library analysis and a second scan") {
    ScratchPaths paths("appstate_scangates");
    const ChartLibraryEntry song = corpus_chart("scan_gates");
    const Settings settings = settings_over({song});
    std::unique_ptr<AppState> app;
    bool by_open = false;
    SUBCASE("the open's own scan") {
        by_open = true;
        REQUIRE(settings.save());
        app_with(paths, {song}, settings).reset();  // writes the library
        app = std::make_unique<AppState>();
        app->wait_store_open();
        REQUIRE(app->store_ready());
    }
    SUBCASE("a scan started by hand") { app = app_with(paths, {song}, settings); }
    REQUIRE(app->can_analyze());

    HeldScan held;
    if (by_open)
        run_requested_scan(*app);
    else
        app->start_scan();
    REQUIRE(app->scan_running());
    CHECK(app->scan_started_by_open == by_open);

    CHECK_FALSE(app->can_analyze());
    app->start_batch(false);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
    CHECK_FALSE(app->batch_confirm_pending);

    const hydra::ui::ScanJob* running = BackgroundJobsTestDoor::scan_job(*app).get();
    CHECK_FALSE(app->can_scan());
    app->start_scan();
    CHECK(BackgroundJobsTestDoor::scan_job(*app).get() == running);
    CHECK(app->status_message() == AppState::kScanRunningStatus);
    CHECK_FALSE(app->status_is_problem());  // news, which fades
    CHECK(app->scan_started_by_open == by_open);  // the running scan keeps its mark

    held.release();
    wait_scan_finished(*app);
    app->tick_library(0.0);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Scan));
    CHECK_FALSE(app->scan_started_by_open);
    CHECK(app->can_analyze());
    CHECK(app->can_scan());
}

namespace {

// Waits for the running scan to end and ticks the library until it is
// collected: the job is gone, a new scan may start, and last_scan says how
// the old one ended.
void collect_ended_scan(AppState& app) {
    wait_scan_finished(app);
    app.tick_library(0.0);
    app.tick_library(0.0);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    CHECK(app.can_scan());
    REQUIRE(app.last_scan.has_value());
}

}  // namespace

// Nothing on screen has to be clicked for a finished scan to be let go.
TEST_CASE("tick_library collects a finished scan and keeps how it ended") {
    ScratchPaths paths("appstate_scancollect");
    const ChartLibraryEntry song = corpus_chart("scan_collect");
    std::unique_ptr<AppState> app = app_with(paths, {song}, settings_over({song}));
    REQUIRE_FALSE(app->settings.is_rescan);

    SUBCASE("a scan that found its chart") {
        app->start_scan();
        REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Scan));
        collect_ended_scan(*app);
        CHECK(app->last_scan->finished);
        CHECK_FALSE(app->last_scan->cancelled);
        CHECK(app->last_scan->charts_found == 1);
        CHECK(app->last_scan->errors.empty());
        CHECK(app->settings.is_rescan);
        CHECK(Settings::load_file(paths.ini).is_rescan);  // saved, not only set
        // The next scan's start takes the old one's end off the screen.
        app->start_scan();
        CHECK_FALSE(app->last_scan.has_value());
    }
    SUBCASE("a scan with a problem keeps the problem") {
        const std::runtime_error broke("scan broke");
        const ScopedHook hold(hydra::ui::set_scan_hold_for_test, [&broke] { throw broke; });
        app->start_scan();
        REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Scan));
        collect_ended_scan(*app);
        REQUIRE(app->last_scan->errors.size() == 1);
        CHECK(app->last_scan->errors[0] == hydra::app::plain_error_line(broke));
        CHECK(app->settings.is_rescan);
    }
    SUBCASE("a cancelled scan") {
        HeldScan held;
        app->start_scan();
        REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Scan));
        BackgroundJobsTestDoor::jobs(*app).cancel(JobKind::Scan);
        held.release();
        collect_ended_scan(*app);
        CHECK(app->last_scan->cancelled);
        CHECK_FALSE(app->settings.is_rescan);
    }
}

// The open's scan saves as a manual one does: the result of a chart whose
// file is gone goes with its row, and a listed chart's result stays.
TEST_CASE("the open's scan drops a gone chart's result and keeps a listed chart's") {
    ScratchPaths paths("appstate_scanpurge");
    const ChartLibraryEntry kept = corpus_chart("scan_purge_kept");
    const ChartLibraryEntry gone = corpus_chart("scan_purge_gone", /*extra_note=*/true);
    REQUIRE(kept.md5 != gone.md5);
    const Settings settings = settings_over({kept, gone});
    REQUIRE(settings.save());
    {
        std::unique_ptr<AppState> seed = app_with(paths, {kept, gone}, settings);
        for (const ChartLibraryEntry& chart : {kept, gone})
            save_engine_result(*seed, corpus::ChartWithPaths{
                                          chart.notespath,
                                          hydra::app::analyze_chart_file(
                                              chart.notespath, settings.to_analysis_settings())});
    }
    // The folder stays, so the scan is not refused.
    std::filesystem::remove(std::filesystem::u8path(gone.notespath));

    AppState app;
    app.wait_store_open();
    REQUIRE(app.store_ready());
    const hydra::store::Profile profile = app.settings.profile();
    const hydra::store::RecordLookup before = app.store->lookup_one(kept.md5, profile);
    REQUIRE(before.status == RecordStatus::Ready);
    REQUIRE(app.store->lookup_one(gone.md5, profile).status == RecordStatus::Ready);

    run_requested_scan(app);
    wait_scan_finished(app);
    app.tick_library(0.0);
    CHECK(app.library_shown_count() == 1);
    CHECK(row_of(app, kept.md5).status == RecordStatus::Ready);
    CHECK(app.store->lookup_one(gone.md5, profile).status == RecordStatus::NotAnalyzed);
    const hydra::store::RecordLookup after = app.store->lookup_one(kept.md5, profile);
    REQUIRE(after.status == RecordStatus::Ready);
    CHECK(after.record == before.record);
}

namespace {

// Runs one scan from its start until it is collected.
void scan_to_end(AppState& app) {
    app.start_scan();
    REQUIRE(BackgroundJobsTestDoor::jobs(app).held(JobKind::Scan));
    collect_ended_scan(app);
    REQUIRE(app.last_scan->errors.empty());
}

// An AppState whose library is its own scan of `charts`, each with a stored
// result, and a current path report built from them.
std::unique_ptr<AppState> app_with_report(const ScratchPaths& paths,
                                          const std::vector<ChartLibraryEntry>& charts) {
    std::unique_ptr<AppState> app = app_with(paths, charts, settings_over(charts));
    scan_to_end(*app);
    for (const ChartLibraryEntry& chart : charts) {
        click(*app, chart);
        REQUIRE(app->viewed.ready());
    }
    app->request_path_report();
    finish_path_report(*app);
    REQUIRE(app->path_report.result != nullptr);
    REQUIRE(app->path_report.out_of_date == ReportOutOfDate::None);
    return app;
}

}  // namespace

// Every open scans, so a scan marks a report in memory only when it changed
// something the report shows. The comparison is marked with the path report.
TEST_CASE("a scan marks the reports out of date only when it changes what they show") {
    ScratchPaths paths("appstate_scanmarks");
    const ChartLibraryEntry kept = corpus_chart("scan_marks_kept");
    const ChartLibraryEntry other = corpus_chart("scan_marks_other", /*extra_note=*/true);
    REQUIRE(kept.md5 != other.md5);
    std::unique_ptr<AppState> app = app_with_report(paths, {kept, other});
    // Only its presence counts here: a real one needs dmleaderboards.
    app->dm_report.result = std::make_shared<const hydra::app::dm_report::GeneratedDmReport>();
    REQUIRE(app->dm_report.out_of_date == ReportOutOfDate::None);

    ReportOutOfDate expected = ReportOutOfDate::Library;
    size_t rows = 2;
    SUBCASE("the same library") { expected = ReportOutOfDate::None; }
    SUBCASE("the same library in another order") {
        std::reverse(app->settings.chartfolders.begin(), app->settings.chartfolders.end());
        expected = ReportOutOfDate::None;
    }
    SUBCASE("a chart added") {
        // A copy of a listed chart: the path report counts copies.
        app->settings.chartfolders.push_back(corpus_chart("scan_marks_added").rootfolder);
        rows = 3;
    }
    SUBCASE("a chart removed") {
        std::filesystem::remove(std::filesystem::u8path(other.notespath));
        rows = 1;
    }
    SUBCASE("a chart renamed in its song.ini") {
        const std::string folder =
            std::filesystem::u8path(other.notespath).parent_path().u8string();
        audiochart::write_text_file(folder + "\\song.ini", "[song]\nname = Another name\n");
    }
    scan_to_end(*app);
    REQUIRE(app->library.rows().size() == rows);
    CHECK(app->path_report.out_of_date == expected);
    CHECK(app->dm_report.out_of_date == expected);
    // No batch finished, so neither window names a time.
    CHECK_FALSE(ReportSlotTestDoor::batch_finished(app->path_report).has_value());
    CHECK_FALSE(ReportSlotTestDoor::batch_finished(app->dm_report).has_value());
}

TEST_CASE("a scan with no report in memory marks nothing") {
    ScratchPaths paths("appstate_scanmarksnone");
    const ChartLibraryEntry song = corpus_chart("scan_marks_none");
    std::unique_ptr<AppState> app = app_with(paths, {}, settings_over({song}));
    scan_to_end(*app);
    REQUIRE(app->library.rows().size() == 1);
    CHECK(app->path_report.out_of_date == ReportOutOfDate::None);
    CHECK(app->dm_report.out_of_date == ReportOutOfDate::None);
}

// The build may have read the rows before the scan replaced them, so its
// report starts out of date.
TEST_CASE("a scan that changes the library during a report build leaves it out of date") {
    ScratchPaths paths("appstate_scanmarksbuild");
    const ChartLibraryEntry song = corpus_chart("scan_marks_build");
    std::atomic<bool> release{false};  // before the AppState, whose end joins the build
    std::unique_ptr<AppState> app = app_with_report(paths, {song});
    {
        const ScopedHook hold(hydra::ui::set_report_hold_for_test, [&release] {
            wait_until([&release] { return release.load(); }, "the test to release the report");
        });
        app->request_path_report();
    }
    REQUIRE(app->path_report_build() == hydra::ui::ReportBuild::Building);
    app->settings.chartfolders.push_back(
        corpus_chart("scan_marks_build_added", /*extra_note=*/true).rootfolder);
    scan_to_end(*app);
    REQUIRE(app->library.rows().size() == 2);
    release = true;
    finish_path_report(*app);
    REQUIRE(app->path_report_build() == hydra::ui::ReportBuild::Ready);
    CHECK(app->path_report.out_of_date == ReportOutOfDate::Library);
}

// The window names a batch's time only for the change that batch made: a
// later scan's change drops it.
TEST_CASE("a scan's change after a batch's names no batch") {
    ScratchPaths paths("appstate_scanafterbatch");
    const ChartLibraryEntry song = corpus_chart("scan_after_batch");
    std::unique_ptr<AppState> app = app_with_report(paths, {song});
    run_redo_batch_over(*app, app->library_row_at(0).title);
    app->update_background_jobs();
    REQUIRE(ReportSlotTestDoor::batch_finished(app->path_report).has_value());
    finish_path_report(*app);  // the batch's own report
    REQUIRE(app->path_report.out_of_date == ReportOutOfDate::None);

    app->settings.chartfolders.push_back(
        corpus_chart("scan_after_batch_added", /*extra_note=*/true).rootfolder);
    scan_to_end(*app);
    CHECK(app->path_report.out_of_date == ReportOutOfDate::Library);
    CHECK_FALSE(ReportSlotTestDoor::batch_finished(app->path_report).has_value());
}

// A song can be opened while a scan runs. The result its click stores is
// still there after the scan replaces the library's rows.
TEST_CASE("a click's result stored while a scan runs survives the scan's save") {
    ScratchPaths paths("appstate_scanclickresult");
    const ChartLibraryEntry song = corpus_chart("scan_click_result");
    std::unique_ptr<AppState> app = app_with(paths, {song}, settings_over({song}));
    const hydra::store::Profile profile = app->settings.profile();
    REQUIRE(app->store->lookup_one(song.md5, profile).status == RecordStatus::NotAnalyzed);

    HeldScan held;
    app->start_scan();
    REQUIRE(app->scan_running());
    click(*app, song);
    REQUIRE(app->viewed.ready());
    const hydra::store::RecordLookup stored = app->store->lookup_one(song.md5, profile);
    REQUIRE(stored.status == RecordStatus::Ready);
    REQUIRE(app->scan_running());  // the result landed before the scan's save

    held.release();
    wait_scan_finished(*app);
    app->tick_library(0.0);
    REQUIRE(app->last_scan.has_value());
    REQUIRE(app->last_scan->errors.empty());
    const hydra::store::RecordLookup after = app->store->lookup_one(song.md5, profile);
    REQUIRE(after.status == RecordStatus::Ready);
    CHECK(after.record == stored.record);
    CHECK(row_of(*app, song.md5).status == RecordStatus::Ready);
}

// The path report's question, asked while a scan runs, is asked again over
// the rows the scan wrote, so neither it nor its batch holds a chart the scan
// dropped.
TEST_CASE("a path report question asked during a scan is planned again when the scan ends") {
    ScratchPaths paths("appstate_scanreport");
    const ChartLibraryEntry kept = corpus_chart("scan_report_kept");
    const ChartLibraryEntry gone = corpus_chart("scan_report_gone", /*extra_note=*/true);
    REQUIRE(kept.md5 != gone.md5);
    std::unique_ptr<AppState> app = app_with(paths, {kept, gone}, settings_over({kept, gone}));
    app->report_confirm_above = 0;  // any row to run asks
    std::filesystem::remove(std::filesystem::u8path(gone.notespath));
    const auto plans = [](const hydra::app::BatchPlan& plan, const ChartLibraryEntry& chart) {
        return std::any_of(plan.todo.begin(), plan.todo.end(),
                           [&](const ChartLibraryEntry& e) { return e.md5 == chart.md5; });
    };

    HeldScan held;
    app->start_scan();
    REQUIRE(app->scan_running());
    app->show_path_report();
    REQUIRE(app->path_report_awaits_confirm());
    REQUIRE(plans(app->batch_plan, gone));  // the rows before the scan
    // Its Analyze runs nothing while the scan runs, and the window still asks.
    app->start_path_report_batch();
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
    REQUIRE(app->path_report_awaits_confirm());

    held.release();
    wait_scan_finished(*app);
    app->tick_library(0.0);
    REQUIRE(app->path_report_awaits_confirm());
    CHECK(plans(app->batch_plan, kept));
    CHECK_FALSE(plans(app->batch_plan, gone));
    CHECK_FALSE(plans(app->batch_redo_plan, gone));

    app->start_path_report_batch();
    REQUIRE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
    wait_batch_finished(*app);
    const hydra::ui::BatchJob::Snapshot run =
        BackgroundJobsTestDoor::jobs(*app).batch_snapshot().value();
    CHECK(run.total == 1);
    CHECK(run.analyzed == 1);
    CHECK(run.failed == 0);  // the gone chart's file would fail
    // The question kept its cause: an opening's report.
    app->update_background_jobs();
    finish_path_report(*app);
    CHECK(app->path_report.built_on_open);
}

TEST_CASE("the startup screen's line names what the open is doing") {
    using hydra::ui::StoreOpenProgress;
    using Step = StoreOpenProgress::Step;
    // The line for `step`, on an upgrading file or not.
    const auto line = [](Step step, bool upgrading) {
        StoreOpenProgress p;
        p.step = step;
        p.upgrading = upgrading;
        return p.label();
    };
    const std::string opening = line(Step::Opening, false);
    const std::string charts = line(Step::ReadingCharts, false);
    const std::string results = line(Step::ReadingResults, false);
    // Each step of a plain open has a line of its own.
    CHECK_FALSE(opening.empty());
    CHECK_FALSE(charts.empty());
    CHECK_FALSE(results.empty());
    CHECK(opening != charts);
    CHECK(opening != results);
    CHECK(charts != results);
    // The conversion's steps happen only on an upgrading file; anywhere else
    // they read as the open.
    CHECK(line(Step::ConvertingRecords, false) == opening);
    CHECK(line(Step::ReadingSavedPaths, false) == opening);

    // An upgrade names the library read's steps in the same words, and each
    // conversion step in words of its own.
    CHECK(line(Step::Opening, true) == opening);
    CHECK(line(Step::ReadingCharts, true) == charts);
    CHECK(line(Step::ReadingResults, true) == results);
    const std::string converting = line(Step::ConvertingRecords, true);
    const std::string saved_paths = line(Step::ReadingSavedPaths, true);
    CHECK(saved_paths == hydra::ui::kReadingSavedPathsLabel);
    for (const std::string& own : {converting, saved_paths}) {
        CHECK_FALSE(own.empty());
        CHECK(own != opening);
        CHECK(own != charts);
        CHECK(own != results);
    }
    CHECK(converting != saved_paths);
}

// D72 item 4: the Analyze-library click asks the store which charts already
// have a result. When that read fails, the status line says so, no confirm
// opens, and no batch starts.
TEST_CASE("Analyze library on a database that fails shows the sentence and opens no confirm") {
    ScratchPaths paths("appstate_confirmfail");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    hydra::test::exec_on_file(paths.db, "DROP TABLE records");

    app->open_batch_confirm();
    CHECK(app->status_message() == database_read_sentence());
    CHECK(app->status_is_problem());
    CHECK_FALSE(app->batch_confirm_pending);

    app->start_batch(false);
    CHECK_FALSE(BackgroundJobsTestDoor::jobs(*app).held(JobKind::Batch));
}

// D73 item 3: a read that fails while Hydra runs shows the read sentence in
// the status line, and the screens keep what they showed. The error never
// leaves the frame, which would close Hydra with no message.
TEST_CASE("a library reload whose reads fail keeps the library and says so") {
    ScratchPaths paths("appstate_reloadfail");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    const corpus::ChartWithPaths& analyzed = scratch_chart_with_paths();
    const hydra::store::ChartHash analyzed_md5 = hydra::app::hash_chart_file(analyzed.chart);
    save_engine_result(*app, analyzed);
    REQUIRE(app->refresh_library_row(analyzed_md5));
    REQUIRE(row_of(*app, analyzed_md5).status == RecordStatus::Ready);
    const std::vector<std::string> before = shown_notespaths(*app);
    hydra::test::exec_on_file(paths.db, "DROP TABLE charts; DROP TABLE records;");

    app->reload_library();

    CHECK(app->status_is_problem());
    CHECK(app->status_message() == database_read_sentence());
    CHECK(shown_notespaths(*app) == before);
    CHECK(row_of(*app, analyzed_md5).status == RecordStatus::Ready);
}

namespace {

// An AppState opened, as the window opens one, on the app's own scan of the
// corpus with the engine's result for one corpus chart stored
// (seed_scanned_corpus).
std::unique_ptr<AppState> app_on_seeded_corpus(const ScratchPaths& paths) {
    REQUIRE(seed_scanned_corpus(paths) > 0);
    return std::make_unique<AppState>(scratch_settings(),
                                      RecordStoreTestDoor::open_unique(paths.db));
}

// The first row on screen, other than chart `skip`'s, whose chart the library
// lists once, so the store's copies of it are that row alone.
size_t first_single_copy_row(const AppState& app, const hydra::store::ChartHash& skip) {
    for (size_t i = 0; i < app.library_shown_count(); ++i) {
        const hydra::store::ChartHash& md5 = app.library_row_at(i).entry.md5;
        if (md5 == skip) continue;
        size_t copies = 0;
        for (size_t j = 0; j < app.library_shown_count(); ++j)
            if (app.library_row_at(j).entry.md5 == md5) ++copies;
        if (copies == 1) return i;
    }
    FAIL("no chart in the library has a single copy");
    throw std::logic_error("unreachable");
}

}  // namespace

// ---- the window's reads go through the store's reader ------------------------

// Each test below holds a save group on the app's store from a helper thread,
// the way a batch's group holds the store's lock, and makes one of the
// window's reads. The read goes through store->reader(), whose own connection
// never waits for that lock. Of these reads, only opening a song can happen
// during a batch in the running app; the batch confirm and a settings change
// are closed then, so their tests prove the one-way rule only.

TEST_CASE("opening a song does not wait for a save") {
    ScratchPaths paths("appstate_readeropen");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    const auto chart =
        app->library_row_at(first_single_copy_row(*app, hydra::store::ChartHash())).entry;
    CHECK(returns_while_held(*app->store, [&] {
        app->select(chart, hydra::ui::SelectionSource::Click);
    }));
    REQUIRE(app->open_song_entry().has_value());
    const std::vector<ChartLibraryEntry> copies =
        app->store->list_chart_library_copies(chart.md5);
    REQUIRE(copies.size() == 1);
    CHECK(app->open_song_entry()->md5 == copies.front().md5);
    CHECK(app->open_song_entry()->notespath == copies.front().notespath);
    CHECK(app->open_song_entry()->title == copies.front().title);
    CHECK(app->open_song_entry()->sig == copies.front().sig);
}

// A report row's click on a chart the search hides: the store lists its
// copies, and the row's whole entry is read, both through the reader.
TEST_CASE("select_chart on a hidden chart does not wait for a save") {
    ScratchPaths paths("appstate_readerselectchart");
    std::unique_ptr<AppState> app = app_on_scanned_corpus(paths);
    const hydra::ui::LibraryRow& hidden_row =
        app->library_row_at(first_single_copy_row(*app, hydra::store::ChartHash()));
    const hydra::store::ChartHash hidden = hidden_row.entry.md5;
    const std::string hidden_title = hidden_row.title;
    // A search for another chart's title, in quotes, hides it.
    std::string other_title;
    for (size_t i = 0; i < app->library_shown_count() && other_title.empty(); ++i) {
        const hydra::ui::LibraryRow& row = app->library_row_at(i);
        if (row.entry.md5 != hidden && plain_title(row.title) &&
            hidden_title.find(row.title) == std::string::npos)
            other_title = row.title;
    }
    REQUIRE_MESSAGE(!other_title.empty(), "no other corpus chart has a title of plain words");
    app->set_search("\"" + other_title + "\"");
    REQUIRE(app->library_shown_count() > 0);
    for (size_t i = 0; i < app->library_shown_count(); ++i)
        CHECK(app->library_row_at(i).entry.md5 != hidden);
    CHECK(returns_while_held(*app->store, [&] { app->select_chart(hidden); }));
    REQUIRE(app->open_song_entry().has_value());
    const std::vector<ChartLibraryEntry> copies =
        app->store->list_chart_library_copies(hidden);
    REQUIRE(copies.size() == 1);
    CHECK(app->open_song_entry()->md5 == copies.front().md5);
    CHECK(app->open_song_entry()->notespath == copies.front().notespath);
}

// The running app cannot open the confirm during a batch (the Analyze button
// is off then), so the test calls open_batch_confirm directly.
TEST_CASE("opening the batch confirm does not wait for a save") {
    ScratchPaths paths("appstate_readerconfirm");
    std::unique_ptr<AppState> app = app_on_seeded_corpus(paths);
    CHECK(returns_while_held(*app->store, [&] { app->open_batch_confirm(); }));
    REQUIRE(app->batch_confirm_pending);

    // The same questions from a second app on the same file, nothing held.
    AppState second(scratch_settings(), RecordStoreTestDoor::open_unique(paths.db));
    second.open_batch_confirm();
    REQUIRE(second.batch_confirm_pending);
    CHECK(app->batch_question(false) == second.batch_question(false));
    CHECK(app->batch_question(true) == second.batch_question(true));
}

// The settings controls are locked during a batch, so the test changes the
// cap directly and makes the re-read a settings change makes.
TEST_CASE("a settings change re-reads the rows without waiting for a save") {
    ScratchPaths paths("appstate_readersettings");
    std::unique_ptr<AppState> app = app_on_seeded_corpus(paths);
    const hydra::store::ChartHash seeded = hydra::app::hash_chart_file(scratch_chart_with_paths().chart);
    const RecordStatus seeded_before = row_of(*app, seeded).status;
    REQUIRE(seeded_before == RecordStatus::Ready);
    app->settings.sp_cap = app->settings.sp_cap + 1;
    CHECK(returns_while_held(*app->store, [&] { app->refresh_library_summaries(); }));

    // A second app opened under the changed settings reads every row itself.
    AppState second(app->settings, RecordStoreTestDoor::open_unique(paths.db));
    REQUIRE(row_of(second, seeded).status != seeded_before);  // the change reaches a row
    REQUIRE(app->library_shown_count() == second.library_shown_count());
    for (size_t i = 0; i < app->library_shown_count(); ++i) {
        const hydra::store::ChartHash md5 = app->library_row_at(i).entry.md5;
        CHECK(row_of(*app, md5).status == row_of(second, md5).status);
        CHECK(row_of(*app, md5).best_label() == row_of(second, md5).best_label());
    }
}

// O22: a read the reader cannot make reads as any failed store read does.
TEST_CASE("a failed reader read shows the store's problem") {
    ScratchPaths paths("appstate_readerfails");
    std::unique_ptr<AppState> app = app_on_seeded_corpus(paths);
    REQUIRE_FALSE(app->open_song_entry().has_value());
    // The app's first read opened the reader. Closed here, so the next read
    // opens it again, and the store's seam makes that open fail.
    dynamic_cast<hydra::store::StoreReader&>(app->store->reader()).close();
    app->store->fail_next_reader_open_for_test();
    const auto chart =
        app->library_row_at(first_single_copy_row(*app, hydra::store::ChartHash())).entry;
    app->select(chart, hydra::ui::SelectionSource::Click);
    CHECK(app->status_is_problem());
    const std::string from_select = app->status_message();
    CHECK_FALSE(app->open_song_entry().has_value());  // the click selected nothing

    // The same failure, read straight from the reader.
    app->store->fail_next_reader_open_for_test();
    std::string from_reader;
    try {
        (void)app->store->reader().list_chart_library_copies(chart.md5);
    } catch (const std::exception& e) {
        from_reader = hydra::app::plain_error(e);
    }
    CHECK_FALSE(from_reader.empty());
    CHECK(from_select == from_reader);
}
