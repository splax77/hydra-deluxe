// Tests for app/analysis.{h,cpp}: discovery/hashing sanity over the real
// testdata/input corpus.

#include "doctest.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <unordered_set>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "app/user_messages.h"
#include "app/work_pool.h"
#include "core/error_kind.h"
#include "core/md5.h"
#include "audio_chart_fixtures.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "corpus_util.h"
#include "db_file_util.h"  // exec_on_file
#include "display_fixtures.h"  // save_batch_record, save_old_build_record
#include "doors/record_store_door.h"  // RecordStoreTestDoor
#include "doors/store_profile_door.h"  // ProfileTestDoor
#include "midi_util.h"
#include "parse/song.h"
#include "sng_util.h"
#include "srb_util.h"
#include "store/chart_fingerprint.h"
#include "store/chart_hash.h"
#include "store/chart_index.h"
#include "store/record_store.h"
#include "store_file_fixtures.h"  // StoreFile
#include "temp_util.h"
#include "wait_util.h"

using namespace hydra::app;

using hydra::file_exists_utf8;
using hydra::app::Settings;

TEST_CASE("discover_charts walks the corpus without throwing") {
    auto [items, errors] = discover_charts({corpus::root()});
    CHECK(errors.empty());
    // The corpus is checked in, so a scan that lists nothing is a failure,
    // never a quiet pass of the loop below.
    REQUIRE_FALSE(items.empty());

    for (const ScanItem& item : items) {
        CAPTURE(item.notespath);
        CHECK(file_exists_utf8(item.notespath));
        // The scan's id is the one hash_chart_file gives for the same file.
        CHECK(!item.md5.empty());
        CHECK(item.md5 == hash_chart_file(item.notespath));
    }
}

TEST_CASE("discover_charts returns nothing for an empty root list") {
    auto [items, errors] = discover_charts({});
    CHECK(items.empty());
    CHECK(errors.empty());
}

namespace {

// The chart id a test names by hand. Each one stands in for a scanned chart
// file's hash, so it is made as the scan makes one: a digest.
hydra::store::ChartHash chart_id(const std::string& text) {
    return hydra::store::ChartHash::from_digest_hex(text);
}

// A scan row for one real chart file, for the run_batch cases that analyze it.
ScanItem chart_item(const std::string& chart) {
    ScanItem item;
    item.md5 = hash_chart_file(chart);
    item.title = "t";
    item.notespath = chart;
    return item;
}

// Scan rows for real corpus charts that analyze to paths, in their order.
std::vector<ScanItem> chart_items(const std::vector<corpus::ChartWithPaths>& charts) {
    std::vector<ScanItem> items;
    for (const corpus::ChartWithPaths& c : charts) items.push_back(chart_item(c.chart));
    return items;
}

// `profile` under chart mode `chartmode`, its cap and lens unchanged. The
// run_batch cases file their results under a chart mode of their own.
hydra::store::Profile under_chartmode(const hydra::store::Profile& profile,
                                      std::string chartmode) {
    return hydra::store::ProfileTestDoor::make(std::move(chartmode), profile.cap_query(),
                                               profile.lens_part());
}

}  // namespace

namespace {

// The chart files a folder walk of `dir` holds, each keyed by its path below
// the walk's root with forward slashes (as hydra::relative_slash_path keys a
// scanned path), found by a plain recursive listing rather than the scan's
// threaded walk. A folder holds a chart when pick_notes_file picks one of its
// files and it has a song.ini (find_song_ini); every .sng or .srb file
// (chart_format_of) is a chart of its own.
void walk_chart_keys(const std::string& dir, const std::string& rel,
                     std::set<std::string>& keys) {
    const std::vector<hydra::DirEntry> listing = hydra::list_dir(dir);
    std::vector<std::string> file_names;
    for (const hydra::DirEntry& e : listing)
        if (!e.is_dir) file_names.push_back(e.name);
    const auto key_of = [&rel](const std::string& name) {
        return rel.empty() ? name : rel + "/" + name;
    };
    const std::optional<hydra::NotesFilePick> pick = hydra::pick_notes_file(file_names);
    if (pick && hydra::find_song_ini(listing)) keys.insert(key_of(file_names[pick->index]));
    for (const std::string& name : file_names) {
        const hydra::ChartFormat format = hydra::chart_format_of(name);
        if (format == hydra::ChartFormat::Sng || format == hydra::ChartFormat::Srb)
            keys.insert(key_of(name));
    }
    for (const hydra::DirEntry& e : listing)
        if (e.is_dir) walk_chart_keys(hydra::join_folder(dir, e.name), key_of(e.name), keys);
}

}  // namespace

// Every chart the corpus holds is listed once, and each row's names are what
// read_chart_meta reads from the chart's own files, after the scan's one
// stored fallback per field (title_or_unknown and its siblings, on the
// trimmed text; the album is trimmed and has no fallback).
TEST_CASE("discover_charts lists every corpus chart once, with the names its files give") {
    const std::string input = corpus::root();
    auto [items, errors] = discover_charts({input});
    CHECK(errors.empty());
    REQUIRE_FALSE(items.empty());

    std::set<std::string> expected;
    walk_chart_keys(input, "", expected);
    std::set<std::string> listed;
    for (const ScanItem& item : items)
        CHECK_MESSAGE(listed.insert(hydra::relative_slash_path(item.notespath, input)).second,
                      "listed twice: " << item.notespath);
    CHECK(listed == expected);

    for (const ScanItem& item : items) {
        CAPTURE(item.notespath);
        const ChartMeta meta = read_chart_meta(item.notespath);
        CHECK(item.title == hydra::title_or_unknown(hydra::trim(meta.title)));
        CHECK(item.artist == hydra::artist_or_unknown(hydra::trim(meta.artist)));
        CHECK(item.charter == hydra::charter_or_unknown(hydra::trim(meta.charter)));
        CHECK(item.album == hydra::trim(meta.album));
        CHECK(item.timing.has_value());
        if (!item.timing.has_value()) continue;
        CHECK(*item.timing == meta.timing);
    }
}

TEST_CASE("rescan cache reproduces the scan without reading chart files") {
    const std::string input = corpus::root();
    auto [items, errors] = discover_charts({input});
    REQUIRE(errors.empty());
    REQUIRE(!items.empty());

    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(store, items);

    const hydra::store::ChartLibraryCache cache = load_scan_cache(store);
    CHECK(cache.size() == items.size());

    int last_cached = 0, last_done = 0;
    ScanCallbacks callbacks;
    callbacks.on_charts = [&](int done, int, int cached) {
        last_done = done;
        last_cached = cached;
    };
    auto [items2, errors2] = discover_charts({input}, callbacks, cache);
    CHECK(errors2.empty());

    // Every chart came out of the cache (no file was opened for content)...
    CHECK(last_done == static_cast<int>(items.size()));
    CHECK(last_cached == static_cast<int>(items.size()));

    // ...and the results are identical, field for field, in the same order.
    REQUIRE(items2.size() == items.size());
    for (size_t i = 0; i < items.size(); ++i) {
        CHECK(items2[i].md5 == items[i].md5);
        CHECK(items2[i].title == items[i].title);
        CHECK(items2[i].artist == items[i].artist);
        CHECK(items2[i].charter == items[i].charter);
        CHECK(items2[i].notespath == items[i].notespath);
        CHECK(items2[i].rootfolder == items[i].rootfolder);
        CHECK(items2[i].sig == items[i].sig);
        CHECK(items2[i].album == items[i].album);
        CHECK(items2[i].timing == items[i].timing);
    }
}

namespace {

// A batch over `items` the way hydra_batch runs one: one plan from one store
// read (D79), then that plan, over items from the same run's scan.
void run_planned(const std::vector<ScanItem>& items, const BatchRun& run,
                 hydra::store::RecordStore& store, bool redo, int workers,
                 const hydra::app::BatchCallbacks& callbacks = {}) {
    hydra::app::run_batch(plan_batch(items, charts_with_result(store, run, redo)), run, store,
                          workers, hydra::app::BatchItems::ThisRunsScan, callbacks);
}

}  // namespace

TEST_CASE("run_batch saves a record with its top paths through the one save") {
    const BatchRun run = Settings{}.batch_run();
    const std::vector<corpus::ChartWithPaths> charts = corpus::charts_with_paths(run.settings, 3);
    REQUIRE(charts.size() == 3);

    const std::vector<ScanItem> items = chart_items(charts);
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned(items, run, store, /*redo=*/false, 1);

    for (size_t i = 0; i < charts.size(); ++i) {
        CAPTURE(charts[i].chart);
        const hydra::HydraRecord& engine = charts[i].result.record;
        const hydra::store::RecordLookup found = store.lookup_one(items[i].md5, run.profile);
        CHECK(found.status == hydra::store::RecordStatus::Ready);
        const std::vector<hydra::store::PathRow>& paths = found.record.paths;
        // The engine's paths in its own order, as many as a record keeps.
        const std::vector<const hydra::Path*> all = engine.all_paths();
        CHECK_FALSE(all.empty());
        CHECK(paths.size() ==
              (std::min)(all.size(), static_cast<size_t>(hydra::store::kPathsPerRecord)));
        if (paths.size() !=
            (std::min)(all.size(), static_cast<size_t>(hydra::store::kPathsPerRecord)))
            continue;
        for (size_t p = 0; p < paths.size(); ++p) {
            CAPTURE(p);
            CHECK(paths[p].rank == static_cast<int>(p + 1));
            CHECK(paths[p].path == all[p]->pathstring());
            CHECK(paths[p].score == all[p]->totalscore());
        }
    }
}

TEST_CASE("charts_with_result counts a Ready record and not a Stale or sibling-profile one") {
    Settings settings;
    settings.sp_cap = 4;
    const BatchRun run = settings.batch_run();
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    // Ready under the run's profile.
    hydra::test::save_batch_record(store, "ready", settings.sp_cap);
    // Ready, but under a sibling profile: the same chart mode at another cap.
    hydra::test::save_batch_record(store, "sibling", settings.sp_cap + 1);
    // Under the run's profile, but Stale: another build wrote it.
    hydra::test::save_old_build_record(
        store, hydra::store::prepare_record(
                   chart_id("stale"), settings.profile(),
                   analyze_chart_file(corpus::first_chart_with_notes(),
                                      settings.to_analysis_settings())
                       .record));
    REQUIRE(store.lookup_one(chart_id("stale"), run.profile).status ==
            hydra::store::RecordStatus::Stale);
    REQUIRE(store.lookup_one(chart_id("sibling"), run.profile).status ==
            hydra::store::RecordStatus::NotAnalyzed);

    CHECK(charts_with_result(store, run, /*redo=*/false) ==
          SettledCharts{{chart_id("ready"), hydra::store::RecordStatus::Ready}});
    CHECK(charts_with_result(store, run, /*redo=*/true).empty());
}

TEST_CASE("a result saved without the passed-over fill price reads Stale under both fill rules") {
    // "3.5.0+samepad" is the stamp on every result saved by a build that paid
    // a passed-over fill's accent or ghost double under 1.1 (SC-43). The user
    // chose that such results read Stale until re-analysed, 1.0 ones too.
    const std::string before_fill_price = "3.5.0+samepad";
    for (const hydra::FillDeadlineRule fill_rule :
         {hydra::FillDeadlineRule::Ch11, hydra::FillDeadlineRule::Ch10}) {
        CAPTURE(fill_rule);
        Settings settings;
        settings.fill_rule = fill_rule;
        const BatchRun run = settings.batch_run();
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
        store.save_under_build_for_test(
            hydra::store::prepare_record(
                chart_id("saved"), settings.profile(),
                analyze_chart_file(corpus::first_chart_with_notes(),
                                   settings.to_analysis_settings())
                    .record),
            before_fill_price);
        CHECK(store.lookup_one(chart_id("saved"), run.profile).status ==
              hydra::store::RecordStatus::Stale);
    }
}

TEST_CASE("run_work_pool hands every item to the consumer once") {
    std::vector<int> seen(100, 0);
    run_work_pool<size_t>(
        100, 8, nullptr, [](size_t i) { return i; }, [&](size_t&& i) { ++seen[i]; });
    for (int n : seen) CHECK(n == 1);
}

TEST_CASE("run_work_pool: a slow consumer holds the workers back") {
    // Workers can finish results faster than the one consumer takes them.
    // Finished results must wait in a bounded line, not an endless one, or
    // they fill the machine's memory.
    //
    // The consumer stalls on its first item until the workers stop making
    // progress (or have made everything), then counts what they produced.
    constexpr size_t kItems = 1000;
    constexpr int kWorkers = 4;
    std::atomic<size_t> produced{0};
    size_t produced_while_stalled = 0;
    bool stalled = false;
    std::vector<int> seen(kItems, 0);
    run_work_pool<size_t>(
        kItems, kWorkers, nullptr,
        [&](size_t i) {
            ++produced;
            return i;
        },
        [&](size_t&& i) {
            ++seen[i];
            if (stalled) return;
            stalled = true;
            size_t last = produced.load();
            for (int quiet = 0; quiet < 5 && last < kItems;) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                const size_t now = produced.load();
                quiet = (now == last) ? quiet + 1 : 0;
                last = now;
            }
            produced_while_stalled = last;
        });
    for (int n : seen) CHECK(n == 1);
    // In flight: one item with the consumer, the waiting line
    // (kWorkPoolWaitingPerWorker per worker), and one finished item per worker
    // waiting for room in it.
    CHECK(produced_while_stalled <=
          (kWorkPoolWaitingPerWorker + 1) * static_cast<size_t>(kWorkers) + 1);
}

TEST_CASE("run_work_pool: a consumer that throws while workers wait for room") {
    // Workers blocked on a full line must still leave once the consumer
    // gives up, or the pool never joins.
    // The consumer's first item sleeps long enough for trivial work to finish
    // every item if nothing held the workers back; it must not get that far.
    //
    // The pool runs on its own thread, so workers that never leave fail the
    // capped wait below instead of freezing the suite. The state is shared
    // because a failed wait leaves the test while that thread is still stuck.
    static constexpr size_t kItems = 1000;
    struct Shared {
        std::atomic<size_t> started{0};
        std::atomic<bool> threw{false};
        std::atomic<bool> returned{false};
    };
    auto s = std::make_shared<Shared>();
    std::thread([s] {
        try {
            run_work_pool<int>(
                kItems, 4, nullptr,
                [s](size_t i) {
                    ++s->started;
                    return static_cast<int>(i);
                },
                [](int&&) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    throw std::runtime_error("consumer failed");
                });
        } catch (const std::runtime_error&) {
            s->threw = true;
        } catch (...) {
            // Any other throw leaves `threw` false, which fails the check below.
        }
        s->returned = true;
    }).detach();

    testwait::wait_until([&] { return s->returned.load(); },
                         "run_work_pool to return after its consumer threw (workers waiting for"
                         " room never left)");
    CHECK(s->threw.load());
    CHECK(s->started.load() < kItems);
}

TEST_CASE("run_work_pool: a cancel mid-run never strands the consumer") {
    // A consumer that only waits for the next result hangs when every worker
    // sees the cancel between items: it waits for a result no worker will
    // make. This forces that timing once, with no retries. Every worker is
    // held inside its first item, so nothing has reached the consumer and it
    // is waiting. Then the cancel is set and the workers are let go. Each one
    // hands over its item, sees the cancel before it takes another, and
    // leaves, while the consumer waits for more.
    //
    // The pool runs on its own thread, so a hang fails the capped wait below
    // instead of freezing the suite. The state is shared because a failed
    // wait leaves the test while that thread is still stuck.
    static constexpr size_t kItems = 64;
    static constexpr int kWorkers = 4;
    struct Shared {
        std::atomic<bool> cancel{false};
        std::atomic<bool> release{false};
        std::atomic<int> held{0};
        std::atomic<int> consumed{0};
        std::atomic<bool> returned{false};
    };
    auto s = std::make_shared<Shared>();
    // Lets the workers go however the test leaves, so none is held forever.
    struct Release {
        Shared& s;
        ~Release() { s.release = true; }
    } release_on_exit{*s};
    std::thread([s] {
        run_work_pool<int>(
            kItems, kWorkers, &s->cancel,
            [s](size_t i) {
                ++s->held;
                while (!s->release.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                return static_cast<int>(i);
            },
            [s](int&&) { ++s->consumed; });
        s->returned = true;
    }).detach();

    testwait::wait_until([&] { return s->held.load() == kWorkers; },
                         "every worker to start its first item");
    s->cancel = true;
    s->release = true;
    testwait::wait_until([&] { return s->returned.load(); },
                         "run_work_pool to return after the cancel (a stranded consumer"
                         " never lets it)");
    // Each worker made one item, then saw the cancel; every one reached the
    // consumer.
    CHECK(s->consumed.load() == kWorkers);
}

// R7.22: workers_for_threads owns the floor of 1. The pool checks the count it
// is given instead of quietly raising it: with no workers nothing would ever
// reach the consumer.
TEST_CASE("run_work_pool refuses a worker count below 1") {
    int consumed = 0;
    CHECK_THROWS_AS(run_work_pool<size_t>(
                        100, 0, nullptr, [](size_t i) { return i; },
                        [&](size_t&&) { ++consumed; }),
                    std::invalid_argument);
    CHECK(consumed == 0);
    CHECK(batch_worker_count() >= 1);
}

// A cap fails the larger counts, and a thread held back fails 16 and 32. The
// last check sees either one added around workers_for_threads instead of in it,
// where this PC has enough threads to show it.
TEST_CASE("a batch gets one worker per processor thread, and one when the count is unknown") {
    CHECK(workers_for_threads(1) == 1);
    CHECK(workers_for_threads(16) == 16);
    CHECK(workers_for_threads(32) == 32);
    CHECK(workers_for_threads(0) == 1);
    CHECK(batch_worker_count() == workers_for_threads(std::thread::hardware_concurrency()));
}

// Concept audit M21 (audit finding 256 before it): a scan row is the library
// entry itself, so no copy between the two can drop or swap a field. The save
// stores every field the scan read.
TEST_CASE("save_scan_as_library stores every ScanItem field") {
    static_assert(std::is_same_v<ScanItem, hydra::store::ChartLibraryEntry>);
    ScanItem item;
    item.md5 = chart_id("the md5");
    item.title = "the title";
    item.artist = "the artist";
    item.charter = "the charter";
    item.album = "the album";
    item.notespath = "the notespath";
    item.rootfolder = "the rootfolder";
    item.sig = hydra::store::ChartFingerprint::from_text("the sig");
    item.timing = hydra::store::ChartTimingMeta{123000.0, 45.0};

    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    REQUIRE(!save_scan_as_library(store, {item}));
    const std::vector<hydra::store::ChartLibraryEntry> rows = store.list_chart_library(0, 10);
    REQUIRE(rows.size() == 1);
    const hydra::store::ChartLibraryEntry& e = rows[0];
    CHECK(e.md5.text() == "the md5");
    CHECK(e.title == "the title");
    CHECK(e.artist == "the artist");
    CHECK(e.charter == "the charter");
    CHECK(e.album == "the album");
    CHECK(e.notespath == "the notespath");
    CHECK(e.rootfolder == "the rootfolder");
    CHECK(e.sig == hydra::store::ChartFingerprint::from_text("the sig"));
    REQUIRE(e.timing);
    CHECK(*e.timing == hydra::store::ChartTimingMeta{123000.0, 45.0});
}

// Audit finding 192: one spelling of a chart hash for matching.
TEST_CASE("normalize_chart_hash lowers a hash and leaves a lowercase one alone") {
    CHECK(normalize_chart_hash("0123456789ABCDEFabcdef0123456789").text() ==
          "0123456789abcdefabcdef0123456789");
    CHECK(normalize_chart_hash("0123456789abcdefabcdef0123456789").text() ==
          "0123456789abcdefabcdef0123456789");
    // The scan's own hash is already in that spelling.
    const hydra::store::ChartHash md5 = hash_chart_file(corpus::first_chart_with_notes());
    REQUIRE(!md5.empty());
    CHECK(normalize_chart_hash(md5.text()) == md5);
}

namespace {

// Items for a fake analyzer: nothing is read from disk.
std::vector<ScanItem> fake_items(int n) {
    std::vector<ScanItem> items;
    for (int i = 0; i < n; ++i) {
        ScanItem item;
        item.md5 = chart_id("fake" + std::to_string(i));
        item.title = "fake " + std::to_string(i);
        item.notespath = "fake_" + std::to_string(i) + ".chart";
        item.timing = hydra::store::ChartTimingMeta{};  // states nothing, so no file is read
        items.push_back(item);
    }
    return items;
}

}  // namespace

TEST_CASE("run_batch: cancel stops the real searches it interrupts, and no chart starts after it") {
    // Four real corpus searches run at once, each held at its first progress
    // tick until the cancel is set, so the cancel lands mid-search in all
    // four. Only a progress callback that throws on cancel stops a search
    // there: one that ignored it would run each search to its end, and the
    // chart would come back as a result. More charts than workers wait in the
    // plan, so a pool that kept taking charts after the cancel would start a
    // fifth.
    //
    // The batch runs on its own thread, so a stuck batch fails the capped
    // wait below instead of freezing the suite. The state is shared because
    // a failed wait leaves the test while that thread is still running.
    static constexpr int kWorkers = 4;
    static constexpr size_t kCharts = 2 * kWorkers;
    const BatchRun run = Settings{}.batch_run();
    const std::vector<ScanItem> items = chart_items(corpus::charts_with_paths(run.settings, kCharts));
    REQUIRE(items.size() == kCharts);
    // The plan runs each chart once, so it needs more charts than workers.
    REQUIRE(hydra::store::ChartIndex::from_rows(items).song_ids().size() >
            static_cast<size_t>(kWorkers));

    struct Shared {
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
        std::atomic<bool> cancel{false};
        std::atomic<int> started{0};
        std::atomic<int> held{0};
        std::atomic<int> errors{0};
        std::atomic<int> results{0};
        std::atomic<bool> threw{false};
        std::atomic<bool> returned{false};
    };
    auto s = std::make_shared<Shared>();
    std::thread([s, run, items] {
        BatchCallbacks callbacks;
        callbacks.cancel = &s->cancel;
        // The real analysis. Each search waits at its first progress tick
        // for the cancel; a wait past its cap throws, which fails the chart.
        callbacks.analyze = [s](const std::string& path, const AnalysisSettings& settings,
                                const std::function<void(float)>& on_progress,
                                const std::optional<hydra::ChartDrumKeys>&) {
            ++s->started;
            std::atomic<bool> held{false};
            return analyze_chart_file(path, settings, [&](float f) {
                if (!held.exchange(true)) {
                    ++s->held;
                    testwait::wait_until([&] { return s->cancel.load(); },
                                         "the test to press cancel");
                }
                on_progress(f);
            });
        };
        callbacks.on_error = [s](const std::string&, const std::string&, const std::string&) {
            ++s->errors;
        };
        callbacks.on_result = [s](const ScanItem&, const hydra::store::PreparedRecord&) {
            ++s->results;
        };
        try {
            run_planned(items, run, s->store, /*redo=*/false, kWorkers, callbacks);
        } catch (...) {
            s->threw = true;
        }
        s->returned = true;
    }).detach();

    testwait::wait_until_or_gone([&] { return s->held.load() == kWorkers; },
                                 [&] { return s->returned.load(); },
                                 "every worker to be inside a real search",
                                 "the batch ended before four searches were running");
    s->cancel = true;
    testwait::wait_until([&] { return s->returned.load(); },
                         "run_batch to return after the cancel");

    CHECK_FALSE(s->threw.load());
    CHECK(s->started.load() == kWorkers);  // no chart started after the cancel
    CHECK(s->errors.load() == 0);          // a stopped search is not a failure...
    CHECK(s->results.load() == 0);         // ...and not a result
    CHECK(hydra::store::RecordStoreTestDoor::record_count(s->store) == 0);
}

TEST_CASE("run_batch: a cancelled real search is neither a result nor a failure") {
    const ScanItem item = chart_item(corpus::first_chart_with_notes());

    std::atomic<bool> cancel{false};
    BatchCallbacks callbacks;
    callbacks.cancel = &cancel;
    // The real analysis, with cancel pressed at the search's first progress
    // tick. The throw has to unwind the engine, the pather and the all-0 pass
    // without any of them catching it.
    callbacks.analyze = [&cancel](const std::string& path, const AnalysisSettings& s,
                                  const std::function<void(float)>& on_progress,
                                const std::optional<hydra::ChartDrumKeys>&) {
        return analyze_chart_file(path, s, [&](float f) {
            cancel = true;
            on_progress(f);
        });
    };
    int errors = 0, results = 0;
    callbacks.on_error = [&errors](const std::string&, const std::string&, const std::string&) {
        ++errors;
    };
    callbacks.on_result = [&results](const ScanItem&, const hydra::store::PreparedRecord&) {
        ++results;
    };

    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    BatchRun run;
    run.profile = under_chartmode(run.profile, "cancel-test");
    run_planned({item}, run, store, /*redo=*/false, 1, callbacks);

    CHECK(errors == 0);
    CHECK(results == 0);
    CHECK(hydra::store::RecordStoreTestDoor::record_count(store) == 0);
}

namespace {

// Four scan rows for the batch-count cases: chart A, chart B, a second copy
// of A in another folder, then chart C.
std::vector<ScanItem> items_with_a_copy() {
    std::vector<ScanItem> items = fake_items(3);
    ScanItem copy = items[0];
    copy.notespath = "copy_fake_0.chart";
    items.insert(items.begin() + 2, copy);
    return items;
}

}  // namespace

TEST_CASE("plan_batch: a second copy runs with its first and counts as a row") {
    // D51 call 10: the copy is not run again. D76: it adds a row to its
    // chart, so the plan's rows add up to the scan's.
    const std::vector<ScanItem> items = items_with_a_copy();
    const BatchPlan plan =
        plan_batch(items, {{chart_id("fake2"), hydra::store::RecordStatus::Ready}});

    REQUIRE(plan.todo.size() == 2);
    CHECK(plan.todo[0].md5.text() == "fake0");
    CHECK(plan.todo[0].notespath == "fake_0.chart");  // the first copy wins
    CHECK(plan.todo[1].md5.text() == "fake1");
    CHECK(plan.rows == std::vector<int>{2, 1});
    CHECK(plan.skipped == 1);
    CHECK(plan.todo_rows() + plan.skipped == static_cast<int>(items.size()));
}

TEST_CASE("plan_batch: every copy of a stored chart counts as skipped") {
    std::vector<ScanItem> items = items_with_a_copy();
    const BatchPlan plan =
        plan_batch(items, {{chart_id("fake0"), hydra::store::RecordStatus::Ready}});

    REQUIRE(plan.todo.size() == 2);
    CHECK(plan.todo[0].md5.text() == "fake1");
    CHECK(plan.todo[1].md5.text() == "fake2");
    CHECK(plan.skipped == 2);
    CHECK(plan.cant_analyze == 0);
    CHECK(plan.todo_rows() + plan.skipped == static_cast<int>(items.size()));
}

TEST_CASE("plan_batch: a stored failure is skipped and counted as can't analyze, every copy") {
    // The user's answer 6, 2026-10-15: a chart that can't be analyzed is
    // skipped like one with a result, and the confirm counts it in rows.
    std::vector<ScanItem> items = items_with_a_copy();
    const BatchPlan plan =
        plan_batch(items, {{chart_id("fake0"), hydra::store::RecordStatus::CantAnalyze},
                           {chart_id("fake2"), hydra::store::RecordStatus::Ready}});

    REQUIRE(plan.todo.size() == 1);
    CHECK(plan.todo[0].md5.text() == "fake1");
    CHECK(plan.skipped == 3);
    CHECK(plan.cant_analyze == 2);  // fake0 and its copy
    CHECK(plan.todo_rows() + plan.skipped == static_cast<int>(items.size()));
}

TEST_CASE("plan_batch takes its copies from ChartIndex") {
    // Chart A three times, chart B twice and chart C once, copies scattered;
    // C is already stored.
    std::vector<ScanItem> items = fake_items(3);
    for (const int i : {0, 1, 0}) {
        ScanItem copy = items[i];
        copy.notespath = "copy" + std::to_string(items.size()) + "_" + copy.notespath;
        items.push_back(copy);
    }
    const BatchPlan plan =
        plan_batch(items, {{chart_id("fake2"), hydra::store::RecordStatus::Ready}});

    // Each chart to run is ChartIndex's: its order, its naming copy and its
    // copy count.
    const hydra::store::ChartIndex index = hydra::store::ChartIndex::from_rows(items);
    REQUIRE(plan.todo.size() == 2);
    REQUIRE(plan.rows.size() == 2);
    for (size_t i = 0; i < plan.todo.size(); ++i) {
        const hydra::store::ChartHash& id = index.song_ids()[i];
        CAPTURE(id.text());
        CHECK(plan.todo[i].md5 == id);
        CHECK(index.naming(id) != nullptr);
        if (index.naming(id) == nullptr) continue;
        CHECK(plan.todo[i].notespath == index.naming(id)->notespath);
        CHECK(plan.rows[i] == index.copies(id));
    }
    // The numbers, from the six rows above: A has 3 rows, B 2, and C's one
    // row is skipped.
    CHECK(plan.rows == std::vector<int>{3, 2});
    CHECK(plan.skipped == index.copies(chart_id("fake2")));
    CHECK(plan.skipped == 1);
}

TEST_CASE("run_batch reports analyzed, skipped and failed itself") {
    const std::vector<ScanItem> items = items_with_a_copy();

    // Counts its runs; chart B fails and every other chart stores one real
    // chart's result.
    const AnalysisResult real = analyze_chart_file(corpus::first_chart_with_notes(), {});
    std::atomic<int> runs{0};
    BatchCallbacks callbacks;
    callbacks.analyze = [&runs, &real](const std::string& path, const AnalysisSettings&,
                                       const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        ++runs;
        if (path == "fake_1.chart") throw std::runtime_error("fake analyzer");
        return real;
    };

    BatchRun run;
    run.profile = under_chartmode(run.profile, "counts-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    // Chart C is stored before the batch starts.
    run_planned({items[3]}, run, store, /*redo=*/false, 1, callbacks);
    REQUIRE(runs.load() == 1);

    BatchProgress last;
    callbacks.on_progress = [&last](const BatchProgress& p) { last = p; };
    // The running count's calls, one at a time (run_batch's promise), so this
    // needs no lock of its own.
    std::vector<BatchProgress> running;
    callbacks.on_running_count = [&running](const BatchProgress& p) { running.push_back(p); };
    run_planned(items, run, store, /*redo=*/false, 1, callbacks);

    // One call before the first chart, then one for chart A and one for chart
    // B, each counting all of its chart's rows at once.
    REQUIRE(running.size() == 3);
    CHECK(running[0].completed == 0);
    CHECK(running[1].analyzed == 2);  // chart A and its copy
    CHECK(running[1].failed == 0);
    CHECK(running[2].analyzed == 2);
    CHECK(running[2].failed == 1);  // chart B
    for (const BatchProgress& p : running) {
        CHECK(p.total == 3);
        CHECK(p.skipped == 1);
        CHECK(p.completed == p.analyzed + p.failed);
    }

    // Chart A runs once for both its rows (D51 call 10), and both count (D76).
    CHECK(runs.load() == 3);
    CHECK(last.total == 3);
    CHECK(last.analyzed == 2);
    CHECK(last.failed == 1);
    CHECK(last.skipped == 1);
    CHECK(last.completed == 3);
    CHECK(last.analyzed + last.failed + last.skipped == static_cast<int>(items.size()));
}

TEST_CASE("run_batch reports a failed chart once per copy, under its first copy's name") {
    // D76: a failure list is as long as its count. D51 call 10: the first
    // copy names the chart.
    std::vector<ScanItem> items = items_with_a_copy();
    items[2].title = "a later copy's own name";
    BatchCallbacks callbacks;
    std::atomic<int> runs{0};
    callbacks.analyze = [&runs](const std::string&, const AnalysisSettings&,
                                const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        ++runs;
        throw std::runtime_error("fake analyzer");
    };
    std::vector<std::string> titles;
    callbacks.on_error = [&titles](const std::string& title, const std::string&,
                                   const std::string&) { titles.push_back(title); };
    BatchProgress last;
    callbacks.on_progress = [&last](const BatchProgress& p) { last = p; };

    BatchRun run;
    run.profile = under_chartmode(run.profile, "copy-fail-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned(items, run, store, /*redo=*/false, 1, callbacks);

    CHECK(runs.load() == 3);
    CHECK(last.failed == 4);
    REQUIRE(titles.size() == 4);
    CHECK(std::count(titles.begin(), titles.end(), items[0].title) == 2);
    CHECK(std::count(titles.begin(), titles.end(), items[2].title) == 0);
}

namespace {

// Callbacks whose analyzer hands back one real chart's result for every
// item, so a batch of fake items saves real rows.
BatchCallbacks real_result_callbacks(const AnalysisResult& real) {
    BatchCallbacks callbacks;
    callbacks.analyze = [&real](const std::string&, const AnalysisSettings&,
                                const std::function<void(float)>&,
                                const std::optional<hydra::ChartDrumKeys>&) { return real; };
    return callbacks;
}

// A batch whose fake items each save one real chart's result, keeping every
// on_error call as "title|sentence|error" and the last progress it was sent.
struct RecordedBatch {
    const AnalysisResult real = analyze_chart_file(corpus::first_chart_with_notes(), {});
    BatchCallbacks callbacks = real_result_callbacks(real);
    std::vector<std::string> errors;
    BatchProgress last;

    RecordedBatch() {
        callbacks.on_error = [this](const std::string& title, const std::string& sentence,
                                    const std::string& error) {
            errors.push_back(title + "|" + sentence + "|" + error);
        };
        callbacks.on_progress = [this](const BatchProgress& p) { last = p; };
    }
    // The callbacks point into this object, so it never moves.
    RecordedBatch(const RecordedBatch&) = delete;
    RecordedBatch& operator=(const RecordedBatch&) = delete;
};

// The on_error line RecordedBatch keeps for `item` when `store` refuses its
// record: the same save, made alone, and the failure it throws worded by
// plain_error and plain_error_detail.
std::string refused_save_line(hydra::store::RecordStore& store, const ScanItem& item,
                              const hydra::store::Profile& profile,
                              const hydra::HydraRecord& record) {
    try {
        store.save(hydra::store::prepare_record(item.md5, profile, record));
    } catch (const std::exception& e) {
        return item.title + "|" + plain_error(e) + "|" + plain_error_detail(e);
    }
    return "(the store took a save it should refuse)";
}

// A trigger on the store file at `path` that refuses every record saved for
// chart `md5`, the way a full disk or locked file refuses a save.
void refuse_records_for(const std::string& path, const hydra::store::ChartHash& md5) {
    const std::string sql = "CREATE TRIGGER refuse_chart BEFORE INSERT ON records"
                            " WHEN NEW.song_id = '" +
                            md5.text() + "' BEGIN SELECT RAISE(ABORT, 'refused'); END;";
    hydra::test::exec_on_file(path, sql.c_str());
}

}  // namespace

// Finding 193 (D71, open question 5): a save that fails during a batch makes
// that chart a failure like any other, and the batch goes on.
TEST_CASE("run_batch counts a failed save as a failed chart and goes on") {
    const BatchRun run = Settings{}.batch_run();
    const std::vector<corpus::ChartWithPaths> charts = corpus::charts_with_paths(run.settings, 2);
    REQUIRE(charts.size() == 2);
    const std::vector<ScanItem> items = chart_items(charts);
    REQUIRE(items[0].md5 != items[1].md5);
    RecordedBatch batch;
    batch.callbacks.analyze = nullptr;  // run_batch's own analyzer, on the real charts

    const std::string path = testtemp::temp_path("batch_save_fail", ".db");
    std::remove(path.c_str());
    { hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path); }
    // The second chart's save throws.
    refuse_records_for(path, items[1].md5);
    {
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path);
        run_planned(items, run, store, /*redo=*/false, 1, batch.callbacks);

        const std::vector<std::string>& errors = batch.errors;
        const BatchProgress& last = batch.last;
        REQUIRE(errors.size() == 1);
        CHECK(errors[0] ==
              refused_save_line(store, items[1], run.profile, charts[1].result.record));
        const SettledCharts stored = charts_with_result(store, run, false);
        CHECK(stored.count(items[0].md5) == 1);
        CHECK(stored.count(items[1].md5) == 0);
        CHECK(last.analyzed == 1);
        CHECK(last.failed == 1);
    }
    std::remove(path.c_str());
}

// The batch works the sentence out while the exception's type is known, so
// the screens never read an error's words (D71, ER2 open question 7).
TEST_CASE("run_batch hands on_error the sentence its exception's kind names") {
    BatchCallbacks callbacks;
    callbacks.analyze = [](const std::string&, const AnalysisSettings&,
                           const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        throw hydra::KindedError(hydra::ErrorKind::ChartUnreadable, "x");
    };
    std::vector<std::string> sentences;
    callbacks.on_error = [&sentences](const std::string&, const std::string& sentence,
                                      const std::string&) { sentences.push_back(sentence); };
    BatchRun run;
    run.profile = under_chartmode(run.profile, "sentence-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned(fake_items(1), run, store, /*redo=*/false, 1, callbacks);

    REQUIRE(sentences.size() == 1);
    // The kind's sentence, not the thrown words: "x" picks no sentence.
    const hydra::KindedError thrown(hydra::ErrorKind::ChartUnreadable, "x");
    CHECK(sentences[0] == plain_error(thrown));
    CHECK(sentences[0] != thrown.what());
}

// The user's rule (2026-10-15): every failure line is derived once. A chart
// with no notes reads its own sentence, so the batch hands on_error no details
// line to repeat it under (app::plain_error_detail).
TEST_CASE("run_batch hands on_error no details line for a chart with no notes") {
    BatchCallbacks callbacks;
    callbacks.analyze = [](const std::string&, const AnalysisSettings&,
                           const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        throw hydra::NoNotesError(hydra::Difficulty::Expert, true);
    };
    std::vector<std::string> lines;
    callbacks.on_error = [&lines](const std::string&, const std::string& sentence,
                                  const std::string& error) {
        lines.push_back(sentence + "|" + error);
    };
    BatchRun run;
    run.profile = under_chartmode(run.profile, "no-notes-detail-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned(fake_items(1), run, store, /*redo=*/false, 1, callbacks);

    REQUIRE(lines.size() == 1);
    // The sentence alone, with nothing after the bar: no details line.
    CHECK(lines[0] == plain_error(hydra::NoNotesError(hydra::Difficulty::Expert, true)) + "|");
}

// ---- stored failures (the user's answers 1 and 6, 2026-10-15) ---------------

// A chart the real analyzer finds no notes in fails in its first batch, and
// that failure is stored as its result. The next batch skips it as a chart
// with a result, and the redo plan runs it again.
TEST_CASE("run_batch stores a chart with no notes, and the next batch skips it") {
    Settings settings;
    settings.view_difficulty = "Hard";  // the corpus has charts with no Hard part
    const BatchRun run = settings.batch_run();
    const ScanItem item = chart_item(corpus::first_chart_without_notes(hydra::Difficulty::Hard));
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");

    BatchCallbacks callbacks;
    std::vector<std::string> lines;
    callbacks.on_error = [&lines](const std::string&, const std::string& sentence,
                                  const std::string& error) {
        lines.push_back(sentence + "|" + error);
    };
    BatchProgress last;
    callbacks.on_progress = [&last](const BatchProgress& p) { last = p; };
    run_planned({item}, run, store, /*redo=*/false, 1, callbacks);

    // This run still counts and reports it as failed.
    CHECK(last.failed == 1);
    CHECK(last.analyzed == 0);
    REQUIRE(lines.size() == 1);
    // The real analysis threw the no-notes error for Hard, Pro Drums.
    const hydra::NoNotesError no_hard(hydra::Difficulty::Hard, true);
    CHECK(lines[0] == plain_error(no_hard) + "|");
    const hydra::store::RecordLookup found = store.lookup_one(item.md5, run.profile);
    CHECK(found.status == hydra::store::RecordStatus::CantAnalyze);
    CHECK(found.failure_kind == hydra::ErrorKind::NoNotes);
    CHECK(found.failure_text == no_hard.what());

    // The next batch plans nothing and counts the row as skipped.
    const BatchPlan plan = plan_batch({item}, charts_with_result(store, run, /*redo=*/false));
    CHECK(plan.todo.empty());
    CHECK(plan.skipped == 1);
    CHECK(plan.cant_analyze == 1);
    lines.clear();
    run_batch(plan, run, store, 1, BatchItems::ThisRunsScan, callbacks);
    CHECK(last.skipped == 1);
    CHECK(last.failed == 0);
    CHECK(lines.empty());

    // The redo box tries it again.
    const BatchPlan redo = plan_batch({item}, charts_with_result(store, run, /*redo=*/true));
    CHECK(redo.todo.size() == 1);
    CHECK(redo.cant_analyze == 0);
}

// A failure that can pass on a retry is counted and reported, and never stored.
TEST_CASE("run_batch stores nothing for a song file it can't open") {
    BatchCallbacks callbacks;
    callbacks.analyze = [](const std::string&, const AnalysisSettings&,
                           const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        throw hydra::KindedError(hydra::ErrorKind::SongFileMissing, "cannot open file: x");
    };
    BatchProgress last;
    callbacks.on_progress = [&last](const BatchProgress& p) { last = p; };
    BatchRun run;
    run.profile = under_chartmode(run.profile, "transient-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned(fake_items(1), run, store, /*redo=*/false, 1, callbacks);

    CHECK(last.failed == 1);
    CHECK(store.lookup_one(chart_id("fake0"), run.profile).status ==
          hydra::store::RecordStatus::NotAnalyzed);
    CHECK(charts_with_result(store, run, /*redo=*/false).empty());
}

// ---- on_failure_saved: which failed chart the batch stored -----------------

namespace {

// The callback order a batch's failures come out in, one line per call:
// "error|<title>" for on_error, "saved|<md5>|<notespath>|<record's song_id>"
// for on_failure_saved and "result|<md5>" for on_result.
void record_failure_calls(BatchCallbacks& callbacks, std::vector<std::string>& calls) {
    callbacks.on_error = [&calls](const std::string& title, const std::string&,
                                  const std::string&) { calls.push_back("error|" + title); };
    callbacks.on_failure_saved = [&calls](const ScanItem& item,
                                          const hydra::store::PreparedRecord& rec) {
        calls.push_back("saved|" + item.md5.text() + "|" + item.notespath + "|" +
                        rec.record.song_id.text());
    };
    callbacks.on_result = [&calls](const ScanItem& item, const hydra::store::PreparedRecord&) {
        calls.push_back("result|" + item.md5.text());
    };
}

}  // namespace

// The chart with no notes of "run_batch stores a chart with no notes, and the
// next batch skips it", listed in two folders: each row gets its on_error and
// then its on_failure_saved, both under the first copy (D76, D51 call 10).
TEST_CASE("run_batch hands on_failure_saved the chart whose failure it stored") {
    Settings settings;
    settings.view_difficulty = "Hard";  // the corpus has charts with no Hard part
    const BatchRun run = settings.batch_run();
    const ScanItem item = chart_item(corpus::first_chart_without_notes(hydra::Difficulty::Hard));
    ScanItem copy = item;
    copy.title = "a later copy's own name";
    copy.notespath = item.notespath + ".copy";
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");

    BatchCallbacks callbacks;
    std::vector<std::string> calls;
    record_failure_calls(callbacks, calls);
    run_planned({item, copy}, run, store, /*redo=*/false, 1, callbacks);

    // The failure was stored, so the calls below name a stored failure.
    REQUIRE(store.lookup_one(item.md5, run.profile).status ==
            hydra::store::RecordStatus::CantAnalyze);
    const std::string error = "error|" + item.title;
    const std::string saved =
        "saved|" + item.md5.text() + "|" + item.notespath + "|" + item.md5.text();
    CHECK(calls == std::vector<std::string>{error, saved, error, saved});
}

// A failure that can pass on a retry is never stored ("run_batch stores
// nothing for a song file it can't open"), so nothing is handed out for it.
TEST_CASE("run_batch hands on_failure_saved nothing for a failure the store does not keep") {
    BatchCallbacks callbacks;
    callbacks.analyze = [](const std::string&, const AnalysisSettings&,
                           const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        throw hydra::KindedError(hydra::ErrorKind::SongFileMissing, "cannot open file: x");
    };
    std::vector<std::string> calls;
    record_failure_calls(callbacks, calls);
    BatchRun run;
    run.profile = under_chartmode(run.profile, "failure-saved-transient-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    const std::vector<ScanItem> items = fake_items(1);
    run_planned(items, run, store, /*redo=*/false, 1, callbacks);

    CHECK(calls == std::vector<std::string>{"error|" + items[0].title});
}

// The failure record's save is refused the way "run_batch counts a failed
// save as a failed chart and goes on" refuses a result's (O13): that chart is
// still a failure, and neither on_failure_saved nor on_result names it.
TEST_CASE("run_batch hands on_failure_saved nothing when the failure record's save fails") {
    BatchCallbacks callbacks;
    callbacks.analyze = [](const std::string&, const AnalysisSettings&,
                           const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        throw hydra::NoNotesError(hydra::Difficulty::Expert, true);
    };
    std::vector<std::string> calls;
    record_failure_calls(callbacks, calls);
    const std::vector<ScanItem> items = fake_items(2);

    const std::string path = testtemp::temp_path("batch_failure_save_fail", ".db");
    std::remove(path.c_str());
    { hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path); }
    // A trigger refuses chart fake1's record, so its save throws.
    hydra::test::exec_on_file(path,
                              "CREATE TRIGGER refuse_fake1 BEFORE INSERT ON records"
                              " WHEN NEW.song_id = 'fake1' BEGIN SELECT RAISE(ABORT, 'boom'); END;");
    BatchRun run;
    run.profile = under_chartmode(run.profile, "failure-saved-save-fail-test");
    {
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path);
        run_planned(items, run, store, /*redo=*/false, 1, callbacks);

        CHECK(store.lookup_one(chart_id("fake0"), run.profile).status ==
              hydra::store::RecordStatus::CantAnalyze);
        CHECK(store.lookup_one(chart_id("fake1"), run.profile).status ==
              hydra::store::RecordStatus::NotAnalyzed);
        const std::string saved0 = "saved|fake0|" + items[0].notespath + "|fake0";
        const std::vector<std::string> expected = {"error|" + items[0].title, saved0,
                                                   "error|" + items[1].title};
        CHECK(calls == expected);
    }
    std::remove(path.c_str());
}

// A callback that throws ends the run (run_batch's own catch). The first
// chart's failure is stored before any of its callbacks run, and the throw
// comes from the progress that counts it, so it and every chart stored behind
// it get neither on_failure_saved nor on_result.
TEST_CASE("run_batch hands on_failure_saved nothing after a run fails as a whole") {
    RecordedBatch batch;
    BatchCallbacks& callbacks = batch.callbacks;
    // fake1 saves a real result; fake0 and fake2 are stored failures.
    callbacks.analyze = [&batch](const std::string& path, const AnalysisSettings&,
                                 const std::function<void(float)>&,
                           const std::optional<hydra::ChartDrumKeys>&) -> AnalysisResult {
        if (path == "fake_1.chart") return batch.real;
        throw hydra::NoNotesError(hydra::Difficulty::Expert, true);
    };
    std::vector<std::string> calls;
    record_failure_calls(callbacks, calls);
    callbacks.on_progress = [](const BatchProgress& p) {
        if (p.completed >= 1) throw std::runtime_error("the caller's callback failed");
    };
    BatchRun run;
    run.profile = under_chartmode(run.profile, "failure-saved-run-fails-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");

    CHECK_THROWS_AS(run_planned(fake_items(3), run, store, /*redo=*/false, 1, callbacks),
                    std::runtime_error);
    // fake0 is on disk, yet no callback named it or anything after it.
    CHECK(store.lookup_one(chart_id("fake0"), run.profile).status ==
          hydra::store::RecordStatus::CantAnalyze);
    CHECK(calls.empty());
}

TEST_CASE("prepare_failed_chart: a remembered kind becomes a failure record, anything else nothing") {
    Settings settings;
    const hydra::store::Profile profile = settings.profile();

    const hydra::NoNotesError no_expert(hydra::Difficulty::Expert, true);
    const std::optional<hydra::store::PreparedRecord> no_notes =
        prepare_failed_chart(chart_id("h"), profile, no_expert);
    REQUIRE(no_notes.has_value());
    CHECK(no_notes->record.song_id.text() == "h");
    CHECK(no_notes->record.failure_kind == hydra::ErrorKind::NoNotes);
    CHECK(no_notes->record.failure_text == no_expert.what());

    const std::optional<hydra::store::PreparedRecord> unreadable =
        prepare_failed_chart(chart_id("h"), profile,
                             hydra::KindedError(hydra::ErrorKind::ChartUnreadable,
                                                "expected a header"));
    REQUIRE(unreadable.has_value());
    CHECK(unreadable->record.failure_kind == hydra::ErrorKind::ChartUnreadable);
    CHECK(unreadable->record.failure_text == "expected a header");

    CHECK_FALSE(prepare_failed_chart(
        chart_id("h"), profile, hydra::KindedError(hydra::ErrorKind::SongFileMissing, "x")));
    CHECK_FALSE(prepare_failed_chart(chart_id("h"), profile, std::runtime_error("no kind")));
    CHECK_FALSE(prepare_failed_chart(chart_id("h"), profile, std::bad_alloc()));
}

// A hand-built run can ask for a cap its search did not run at. Each chart's
// save then refuses it (store::prepare_record checks the profile against the
// analysis), so the run files nothing under the wrong profile.
TEST_CASE("run_batch: a run whose profile asks for another cap than its search fails each chart") {
    const ScanItem item = chart_item(corpus::first_chart_with_notes());
    int errors = 0;
    BatchCallbacks callbacks;
    callbacks.on_error = [&errors](const std::string&, const std::string&, const std::string&) {
        ++errors;
    };
    BatchProgress last;
    callbacks.on_progress = [&last](const BatchProgress& p) { last = p; };

    BatchRun run;
    run.profile = hydra::store::ProfileTestDoor::make(
        "cap-mismatch-test", hydra::store::CapQuery::at(run.settings.sp_cap + 1),
        run.profile.lens_part());
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned({item}, run, store, /*redo=*/false, 1, callbacks);

    CHECK(errors == 1);
    CHECK(last.failed == 1);
    CHECK(last.analyzed == 0);
    const hydra::store::Profile searched = hydra::store::ProfileTestDoor::make(
        run.profile.chart_mode(), hydra::store::CapQuery::at(run.settings.sp_cap),
        run.profile.lens_part());
    CHECK(store.lookup_one(item.md5, run.profile).status ==
          hydra::store::RecordStatus::NotAnalyzed);
    CHECK(store.lookup_one(item.md5, searched).status == hydra::store::RecordStatus::NotAnalyzed);
}

TEST_CASE("discover_charts: a song with no usable name reads (unknown)") {
    namespace fs = std::filesystem;
    const std::string chart = corpus::first_chart_with_suffix(".chart");
    REQUIRE(!chart.empty());

    const fs::path root = hydra::os_path(testtemp::temp_dir("unknown_title"));
    fs::remove_all(root);

    // An empty `name =` line.
    fs::create_directories(root / "empty_name");
    fs::copy_file(fs::u8path(chart), root / "empty_name" / "notes.chart");
    {
        std::ofstream ini(root / "empty_name" / "song.ini", std::ios::binary);
        ini << "[song]\nname =\nartist = Someone\n";
    }
    // No name line at all.
    fs::create_directories(root / "no_name");
    fs::copy_file(fs::u8path(chart), root / "no_name" / "notes.chart");
    {
        std::ofstream ini(root / "no_name" / "song.ini", std::ios::binary);
        ini << "[song]\nartist = Someone\n";
    }
    // A .sng whose embedded name is empty. It holds a notes file: without one
    // it has no id and the scan lists it as an error.
    {
        const std::vector<uint8_t> sng =
            testsng::make_sng({{"name", ""}, {"artist", "Someone"}, {"charter", "C"}},
                              {{"notes.chart", hydra::read_file_bytes(chart)}});
        std::ofstream f(root / "blank.sng", std::ios::binary);
        f.write(reinterpret_cast<const char*>(sng.data()),
                static_cast<std::streamsize>(sng.size()));
    }

    auto [items, errors] = discover_charts({root.u8string()});
    fs::remove_all(root);
    CHECK(errors.empty());
    REQUIRE(items.size() == 3);
    for (const ScanItem& it : items) {
        CAPTURE(it.notespath);
        CHECK(it.title == hydra::kUnknownTitle);
        CHECK(it.artist == "Someone");
    }
}

TEST_CASE("read_song_ini_keys reads a Windows-1252 song.ini as UTF-8") {
    namespace fs = std::filesystem;
    const fs::path dir = hydra::os_path(testtemp::temp_dir("ini_cp1252"));
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path ini = dir / "song.ini";
    {
        // "Szamár Madár" and "Mötley Crüe" as a Windows-1252 file writes them.
        std::ofstream f(ini, std::ios::binary);
        f << "[song]\r\nname = Szam\xE1r Mad\xE1r\r\nartist = M\xF6tley Cr\xFC" "e\r\n";
    }
    const std::map<std::string, std::string> keys = read_song_ini_keys(ini.u8string());
    fs::remove_all(dir);
    CHECK(keys.at("name") == "Szam\xC3\xA1r Mad\xC3\xA1r");
    CHECK(keys.at("artist") == "M\xC3\xB6tley Cr\xC3\xBC" "e");
}

TEST_CASE("rescan cache: an old placeholder or blank title reads (unknown)") {
    const std::string input = corpus::root();
    auto [items, errors] = discover_charts({input});
    REQUIRE(!items.empty());

    // Library rows from older scans (see title_or_unknown): a blank title from
    // an empty `name =`, or the old placeholder (kOldTitlePlaceholder).
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    std::vector<hydra::store::ChartLibraryEntry> entries;
    for (size_t i = 0; i < items.size(); ++i) {
        hydra::store::ChartLibraryEntry e = items[i];
        e.title = i % 2 ? hydra::kOldTitlePlaceholder : "";
        entries.push_back(std::move(e));
    }
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(store, entries);
    hydra::store::ChartLibraryCache cache = store.chart_library_cache();

    auto [items2, errors2] = discover_charts({input}, ScanCallbacks{}, cache);
    REQUIRE(items2.size() == items.size());
    for (const ScanItem& it : items2) CHECK(it.title == hydra::kUnknownTitle);
}

// The scan stores the placeholders song.h owns (kUnknownArtist,
// kUnknownCharter), not the screen text: display_charter owns that, and
// display_artist the artist's.
TEST_CASE("discover_charts: a blank or missing artist or charter reads the placeholder, "
          "fresh and from the rescan cache") {
    namespace fs = std::filesystem;
    const std::string chart = corpus::first_chart_with_suffix(".chart");
    REQUIRE(!chart.empty());
    const fs::path root = hydra::os_path(testtemp::temp_dir("blank_artist_charter"));
    fs::remove_all(root);
    // "artist =" and "charter =" present but blank.
    fs::create_directories(root / "blank");
    fs::copy_file(fs::u8path(chart), root / "blank" / "notes.chart");
    {
        std::ofstream ini(root / "blank" / "song.ini", std::ios::binary);
        ini << "[song]\nname = N\nartist =\ncharter =\n";
    }
    // Both keys missing.
    fs::create_directories(root / "missing");
    fs::copy_file(fs::u8path(chart), root / "missing" / "notes.chart");
    {
        std::ofstream ini(root / "missing" / "song.ini", std::ios::binary);
        ini << "[song]\nname = N\n";
    }

    auto [items, errors] = discover_charts({root.u8string()});
    CHECK(errors.empty());
    REQUIRE(items.size() == 2);
    for (const ScanItem& it : items) {
        CAPTURE(it.notespath);
        CHECK(it.artist == hydra::kUnknownArtist);
        CHECK(it.charter == hydra::kUnknownCharter);
    }

    // A rescan-cache row from before this change still holds the blanks. The
    // scan reads it through the same fallback.
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    std::vector<hydra::store::ChartLibraryEntry> entries;
    for (const ScanItem& it : items) {
        hydra::store::ChartLibraryEntry e = it;
        e.artist.clear();
        e.charter.clear();
        entries.push_back(std::move(e));
    }
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(store, entries);
    hydra::store::ChartLibraryCache cache = store.chart_library_cache();
    auto [cached, errors2] = discover_charts({root.u8string()}, ScanCallbacks{}, cache);
    CHECK(errors2.empty());
    REQUIRE(cached.size() == 2);
    for (const ScanItem& it : cached) {
        CHECK(it.artist == hydra::kUnknownArtist);
        CHECK(it.charter == hydra::kUnknownCharter);
    }
    fs::remove_all(root);
}

TEST_CASE("discover_charts reads the album from song.ini, a .sng and an .srb, trimmed, and a "
          "blank album stays blank") {
    namespace fs = std::filesystem;
    const std::string chart = corpus::first_chart_with_suffix(".chart");
    REQUIRE(!chart.empty());
    const std::vector<uint8_t> notes = hydra::read_file_bytes(chart);
    const fs::path root = hydra::os_path(testtemp::temp_dir("scan_album"));
    fs::remove_all(root);

    const auto folder_with_ini = [&](const char* name, const char* ini_text) {
        fs::create_directories(root / name);
        fs::copy_file(fs::u8path(chart), root / name / "notes.chart");
        std::ofstream ini(root / name / "song.ini", std::ios::binary);
        ini << ini_text;
    };
    const auto write_file = [&](const char* name, const std::vector<uint8_t>& bytes) {
        std::ofstream f(root / name, std::ios::binary);
        f.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
    };
    folder_with_ini("ini", "[song]\nname = Ini\nalbum = Ini Album  \n");
    folder_with_ini("ini_blank", "[song]\nname = Ini Blank\nalbum =\n");
    folder_with_ini("ini_missing", "[song]\nname = Ini Missing\n");
    write_file("named.sng", testsng::make_sng({{"name", "Sng"}, {"album", " X "}},
                                              {{"notes.chart", notes}}));
    write_file("blank.sng", testsng::make_sng({{"name", "Sng Blank"}, {"album", "  "}},
                                              {{"notes.chart", notes}}));
    write_file("bundle.srb",
               testsrb::make_srb(testsrb::make_metadata_with_length("notes.chart", 196905),
                                 notes));

    auto [items, errors] = discover_charts({root.u8string()});
    fs::remove_all(root);
    CHECK(errors.empty());
    std::map<std::string, std::string> album_by_title;
    for (const ScanItem& it : items) album_by_title[it.title] = it.album;
    // srb_util.h's metadata block names its album "Test Album".
    CHECK(album_by_title == std::map<std::string, std::string>{{"Ini", "Ini Album"},
                                                               {"Ini Blank", ""},
                                                               {"Ini Missing", ""},
                                                               {"Sng", "X"},
                                                               {"Sng Blank", ""},
                                                               {"Name", "Test Album"}});
}

// The Path Builder reads one chart's names through read_chart_meta; it must
// read what the scan reads for each of the three kinds of chart.
TEST_CASE("read_chart_meta reads the names the scan reads from song.ini, a .sng and an .srb") {
    namespace fs = std::filesystem;
    const std::string chart = corpus::first_chart_with_suffix(".chart");
    REQUIRE(!chart.empty());
    const std::vector<uint8_t> notes = hydra::read_file_bytes(chart);
    const fs::path root = hydra::os_path(testtemp::temp_dir("read_chart_meta"));
    fs::remove_all(root);

    fs::create_directories(root / "ini");
    fs::copy_file(fs::u8path(chart), root / "ini" / "notes.chart");
    {
        std::ofstream ini(root / "ini" / "song.ini", std::ios::binary);
        ini << "[song]\nname = Ini Song\nartist = Ini Artist\ncharter = Ini Charter\n"
               "album = Ini Album\nsong_length = 120000\n";
    }
    const auto write_file = [&](const char* name, const std::vector<uint8_t>& bytes) {
        std::ofstream f(root / name, std::ios::binary);
        f.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
    };
    write_file("named.sng", testsng::make_sng({{"name", "Sng Song"},
                                               {"artist", "Sng Artist"},
                                               {"charter", "Sng Charter"},
                                               {"album", "Sng Album"}},
                                              {{"notes.chart", notes}}));
    write_file("bundle.srb",
               testsrb::make_srb(testsrb::make_metadata_with_length("notes.chart", 196905),
                                 notes));

    auto [items, errors] = discover_charts({root.u8string()});
    CHECK(errors.empty());
    REQUIRE(items.size() == 3);
    std::vector<std::string> titles;
    for (const ScanItem& it : items) {
        CAPTURE(it.notespath);
        const hydra::app::ChartMeta meta = hydra::app::read_chart_meta(it.notespath);
        CHECK(meta.title == it.title);
        CHECK(meta.artist == it.artist);
        CHECK(meta.charter == it.charter);
        CHECK(meta.album == it.album);
        CHECK(it.timing.has_value());
        if (!it.timing.has_value()) {
            titles.push_back(meta.title);
            continue;
        }
        CHECK(meta.timing == *it.timing);
        titles.push_back(meta.title);
    }
    fs::remove_all(root);
    std::sort(titles.begin(), titles.end());
    // srb_util.h's metadata block names its song "Name".
    CHECK(titles == std::vector<std::string>{"Ini Song", "Name", "Sng Song"});
}

namespace {

// This process's scratch folder for one scan fixture (testtemp::temp_dir).
std::string scan_fixture_dir(const char* name) {
    return testtemp::temp_dir(std::string("scan_case_") + name);
}

using testtemp::write_bytes;

}  // namespace

TEST_CASE("discover_charts finds a folder whose notes and ini names are capitalized") {
    const std::string dir = scan_fixture_dir("caps");
    write_bytes(dir + "\\Notes.mid",
                  testmidi::smf_drums(testmidi::concat({testmidi::track_name("PART DRUMS"),
                                                        testmidi::note_on(96, 100),
                                                        testmidi::end_of_track()})));
    const std::string ini = "[song]\r\nname = Capital Case\r\nartist = Someone\r\n"
                            "charter = Someone Else\r\n";
    write_bytes(dir + "\\Song.ini", std::vector<uint8_t>(ini.begin(), ini.end()));

    auto [items, errors] = discover_charts({dir});
    REQUIRE(errors.empty());
    REQUIRE(items.size() == 1);
    CHECK(items[0].title == "Capital Case");
    CHECK(items[0].notespath == dir + "\\Notes.mid");
}

// D78: Hormone's Echo's drum track is named "notes" and then "PART DRUMS".
// It must analyze, not fail with "No Expert Pro Drums notes in this chart."
TEST_CASE("analyze_chart_file reads a drum track whose first name is unrecognized") {
    using namespace testmidi;
    const std::string dir = scan_fixture_dir("two_track_names");
    write_bytes(dir + "\\notes.mid",
                smf_tracks({concat({set_tempo(), end_of_track()}),
                            concat({track_name("notes"), track_name("PART DRUMS"),
                                    note_on(96, 100), after(120, note_on(96, 0)),
                                    end_of_track()})}));
    AnalysisSettings settings;
    settings.prodrums = true;
    const AnalysisResult result = analyze_chart_file(dir + "\\notes.mid", settings);
    CHECK_FALSE(result.song.is_empty());
}

// ---- the batch writer's save groups (D86 items 1 to 3, task W1) ------------

TEST_CASE("run_batch: a group commits before any of its charts is reported") {
    // A second connection only sees what the batch's connection committed, so
    // a chart it cannot see yet was reported before its group reached disk.
    const AnalysisResult real = analyze_chart_file(corpus::first_chart_with_notes(), {});
    BatchCallbacks callbacks = real_result_callbacks(real);
    BatchRun run;
    run.profile = under_chartmode(run.profile, "group-commit-test");
    const std::string path = testtemp::temp_path("batch_group_commit", ".db");
    std::remove(path.c_str());
    int reported = 0, visible = 0;
    callbacks.on_result = [&](const ScanItem& item, const hydra::store::PreparedRecord&) {
        ++reported;
        hydra::store::RecordStore reader = hydra::store::RecordStoreTestDoor::open(path);
        if (reader.lookup_one(item.md5, run.profile).status ==
            hydra::store::RecordStatus::Ready)
            ++visible;
    };
    {
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path);
        run_planned(fake_items(40), run, store, /*redo=*/false, 4, callbacks);
        CHECK(hydra::store::RecordStoreTestDoor::record_count(store) == 40);
    }
    CHECK(reported == 40);
    CHECK(visible == 40);
    std::remove(path.c_str());
}

TEST_CASE("run_batch: a group closes at kSaveGroupSize charts, and not before while results wait") {
    constexpr int kGroup = hydra::store::kSaveGroupSize;
    // Two full groups, then one chart on its own.
    constexpr int kCharts = 2 * kGroup + 1;
    // One real chart's record for every item, beside an empty song: run_batch
    // does not read the parsed one, so each item's copy of the result stays small.
    const AnalysisResult real{analyze_chart_file(corpus::first_chart_with_notes(), {}).record,
                              hydra::Song(192)};
    BatchCallbacks callbacks = real_result_callbacks(real);
    BatchRun run;
    run.profile = under_chartmode(run.profile, "group-size-test");
    const hydra::test::StoreFile file("batch_group_size");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(file.path);

    std::mutex mu;
    std::condition_variable moved;
    int started = 0;  // analyses begun; guarded by mu
    callbacks.analyze = [&, hand_back = callbacks.analyze](
                            const std::string& path, const AnalysisSettings& settings,
                            const std::function<void(float)>& on_progress,
                            const std::optional<hydra::ChartDrumKeys>& known_keys) {
        {
            std::lock_guard<std::mutex> lock(mu);
            ++started;
        }
        moved.notify_one();
        return hand_back(path, settings, on_progress, known_keys);
    };
    // Every save is held until the next chart's result is certain to be
    // waiting, so the saver never finds the line empty. The one worker hands
    // a chart over before it starts another, so with n charts saved, chart
    // n + 1 is waiting once the analysis of chart n + 2 has begun. The last
    // chart has none after it, and is the one after the second full group.
    bool wait_ran_out = false;
    store.set_after_save_step_for_test([&] {
        if (wait_ran_out) return;  // one wait past its cap is enough to fail
        const int64_t needed = (std::min)(
            hydra::store::RecordStoreTestDoor::record_count(store) + 2, int64_t{kCharts});
        std::unique_lock<std::mutex> lock(mu);
        wait_ran_out =
            !moved.wait_for(lock, testwait::kWaitCap, [&] { return started >= needed; });
    });
    // How many charts were reported at each count of records on disk. The
    // store's reader has a connection of its own, which sees only what the
    // batch's connection committed.
    std::map<int64_t, int> reports_at;
    callbacks.on_result = [&](const ScanItem&, const hydra::store::PreparedRecord&) {
        ++reports_at[hydra::store::RecordStoreTestDoor::record_count(store.reader())];
    };
    run_planned(fake_items(kCharts), run, store, /*redo=*/false, 1, callbacks);
    store.set_after_save_step_for_test({});

    CHECK_MESSAGE(!wait_ran_out, "gave up after " << testwait::cap_text(testwait::kWaitCap)
                                                  << " waiting for the worker's next result");
    // Each full group is on disk whole, and nothing past it, when its own
    // charts are reported.
    std::string seen;
    for (const auto& [on_disk, reports] : reports_at)
        seen += std::to_string(reports) + " reported at " + std::to_string(on_disk) + " on disk; ";
    CAPTURE(seen);
    const std::map<int64_t, int> whole_groups{{kGroup, kGroup}, {2 * kGroup, kGroup}, {kCharts, 1}};
    CHECK(reports_at == whole_groups);
}

TEST_CASE("run_batch folds the log in mid-run, every reported chart is on disk, and the log ends "
          "empty") {
    using hydra::store::RecordStatus;
    const BatchRun run = Settings{}.batch_run();
    auto [items, errors] = discover_charts({corpus::root()});
    REQUIRE(errors.empty());
    const hydra::test::StoreFile file("batch_mid_run_fold");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(file.path);
    // One page, the least there is, so every group's commit asks for a fold
    // while the next groups are being saved.
    store.set_wal_autocheckpoint_for_test(1);

    const BatchPlan plan = plan_batch(items, charts_with_result(store, run, /*redo=*/false));
    REQUIRE(plan.todo.size() > 1);

    BatchCallbacks callbacks;
    // Every chart but the first waits for the first report before it is
    // analyzed. So the first chart is saved with nothing else waiting, and
    // its group must commit then; every other chart commits after the first
    // report, however many a group may hold. A saver that waited to fill the
    // group would never report, and the wait would run out.
    std::atomic<bool> first_reported{false};
    std::atomic<bool> wait_ran_out{false};
    callbacks.analyze = [&, analyze = chart_file_analyzer()](
                            const std::string& path, const AnalysisSettings& settings,
                            const std::function<void(float)>& on_progress,
                            const std::optional<hydra::ChartDrumKeys>& known_keys) {
        if (path != plan.todo.front().notespath) {
            try {
                testwait::wait_until([&] { return first_reported.load() || wait_ran_out.load(); },
                                     "the first chart's report");
            } catch (const testwait::WaitTimeout&) {
                wait_ran_out = true;  // lets every other chart go, and fails the test below
            }
        }
        return analyze(path, settings, on_progress, known_keys);
    };
    SettledCharts on_disk_at_first;
    int64_t folds_at_first = 0, folds_at_last = 0;
    int reports = 0;
    // Each row is reported by one on_result or one on_error.
    const auto count_report = [&] {
        ++reports;
        if (reports == 1) {
            folds_at_first = store.wait_for_batch_checkpoints_for_test();
            on_disk_at_first = charts_with_result(store.reader(), run, /*redo=*/false);
            first_reported = true;
        }
        if (reports == plan.todo_rows())
            folds_at_last = store.wait_for_batch_checkpoints_for_test();
    };
    // The store's reader has a connection of its own, which sees only what
    // the batch's connection committed.
    std::vector<std::string> not_on_disk;
    const auto must_read = [&](const ScanItem& item, RecordStatus want) {
        if (store.reader().lookup_one(item.md5, run.profile).status != want)
            not_on_disk.push_back(item.notespath);
    };
    int results = 0, failures_saved = 0;
    std::vector<std::string> failures;
    callbacks.on_result = [&](const ScanItem& item, const hydra::store::PreparedRecord&) {
        count_report();
        ++results;
        must_read(item, RecordStatus::Ready);
    };
    callbacks.on_failure_saved = [&](const ScanItem& item, const hydra::store::PreparedRecord&) {
        ++failures_saved;
        must_read(item, RecordStatus::CantAnalyze);
    };
    callbacks.on_error = [&](const std::string& title, const std::string& sentence,
                             const std::string& detail) {
        count_report();
        failures.push_back(title + ": " + sentence + " " + detail);
    };
    run_batch(plan, run, store, batch_worker_count(), BatchItems::ThisRunsScan, callbacks);

    CHECK_MESSAGE(!wait_ran_out.load(), "gave up after " << testwait::cap_text(testwait::kWaitCap)
                                                         << " waiting for the first chart's report");
    // The first chart was on disk, and alone there, when it was reported.
    CHECK(on_disk_at_first.size() == 1);
    CHECK(on_disk_at_first.count(plan.todo.front().md5) == 1);
    CHECK(results > 0);
    const std::string first_not_on_disk = not_on_disk.empty() ? "" : not_on_disk.front();
    CAPTURE(first_not_on_disk);
    CHECK(not_on_disk.empty());
    // A fold never makes a save fail: every failure is a chart's own, which
    // the store keeps.
    const std::string first_failure = failures.empty() ? "" : failures.front();
    CAPTURE(first_failure);
    CHECK(failures.size() == static_cast<size_t>(failures_saved));
    // Folds ran during the batch, after its first group and again later.
    CHECK(folds_at_first > 0);
    CHECK(folds_at_last > folds_at_first);
    CHECK(std::filesystem::file_size(std::filesystem::u8path(file.path + "-wal")) == 0);
}

TEST_CASE("run_batch: cancel during a group starts no new chart, reports every chart it saved and "
          "leaves no transaction open") {
    const AnalysisResult real = analyze_chart_file(corpus::first_chart_with_notes(), {});
    BatchCallbacks callbacks = real_result_callbacks(real);
    std::atomic<bool> cancel{false};
    callbacks.cancel = &cancel;
    int results = 0;
    // Cancel is pressed once the consumer has reported a few charts, while
    // the workers are still handing it more.
    callbacks.on_result = [&](const ScanItem&, const hydra::store::PreparedRecord&) {
        if (++results == 5) cancel = true;
    };

    // The group being reported when cancel is pressed is still reported whole,
    // and so are the few charts the workers had already started, so only
    // charts well past one full group can show that cancel stopped the rest.
    constexpr int kCharts = 2 * hydra::store::kSaveGroupSize;
    BatchRun run;
    run.profile = under_chartmode(run.profile, "group-cancel-test");
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_planned(fake_items(kCharts), run, store, /*redo=*/false, 4, callbacks);

    CHECK(results >= 5);
    CHECK(results < kCharts);
    // Every stored chart was reported, and nothing was stored unreported.
    CHECK(hydra::store::RecordStoreTestDoor::record_count(store) == results);
    // No group was left open: a plain save still runs its own transaction.
    store.save(hydra::store::prepare_record(chart_id("after"), run.profile, real.record));
    CHECK(hydra::store::RecordStoreTestDoor::record_count(store) == results + 1);
}

TEST_CASE("run_batch: a failed group COMMIT saves each chart alone, and only a chart whose own "
          "save fails is failed") {
    // D86.1. The store's test seam fails the batch's first group COMMIT the
    // way a real one does; a trigger refuses the second chart's result.
    const BatchRun run = Settings{}.batch_run();
    const std::vector<corpus::ChartWithPaths> charts = corpus::charts_with_paths(run.settings, 3);
    REQUIRE(charts.size() == 3);
    const std::vector<ScanItem> items = chart_items(charts);
    REQUIRE(hydra::store::ChartIndex::from_rows(items).song_ids().size() == items.size());
    RecordedBatch batch;
    batch.callbacks.analyze = nullptr;  // run_batch's own analyzer, on the real charts

    const std::string path = testtemp::temp_path("batch_group_fail", ".db");
    std::remove(path.c_str());
    { hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path); }
    refuse_records_for(path, items[1].md5);
    {
        hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(path);
        store.fail_next_group_commit_for_test();
        run_planned(items, run, store, /*redo=*/false, 1, batch.callbacks);

        CHECK(batch.last.analyzed == 2);
        CHECK(batch.last.failed == 1);
        const std::vector<std::string>& errors = batch.errors;
        REQUIRE(errors.size() == 1);
        CHECK(hydra::store::RecordStoreTestDoor::record_count(store) == 2);
        const SettledCharts stored = charts_with_result(store, run, false);
        CHECK(stored.count(items[0].md5) == 1);
        CHECK(stored.count(items[2].md5) == 1);
        // The chart's line is its own save's failure, not the lost group's.
        CHECK(errors[0] ==
              refused_save_line(store, items[1], run.profile, charts[1].result.record));
        // The batch spent the armed failure: a group committed now succeeds.
        hydra::store::RecordStoreTestDoor::begin_save_group(store);
        CHECK_NOTHROW(hydra::store::RecordStoreTestDoor::commit_save_group(store));
    }
    std::remove(path.c_str());
}

// S1: the folder walk runs on several threads, but the folder count still
// reaches on_folders from the thread that called discover_charts (the
// ScanCallbacks promise), it only grows, and it ends at the walk's total.
TEST_CASE("the scan's folder count is reported while the walk runs, from the calling thread") {
    const std::thread::id caller = std::this_thread::get_id();
    std::mutex mu;  // only matters if a report wrongly comes from a worker
    std::vector<int> seen;
    bool all_on_caller = true;
    ScanCallbacks callbacks;
    callbacks.on_folders = [&](int n) {
        std::lock_guard<std::mutex> lock(mu);
        if (std::this_thread::get_id() != caller) all_on_caller = false;
        seen.push_back(n);
    };
    auto [items, errors] = discover_charts({corpus::root()}, callbacks);
    CHECK(errors.empty());
    CHECK(all_on_caller);
    REQUIRE(seen.size() > 1);
    CHECK(std::is_sorted(seen.begin(), seen.end()));
    // The corpus root and every folder under it, counted by a plain recursive
    // listing of the disk.
    namespace fs = std::filesystem;
    int folders = 1;
    for (const fs::directory_entry& e :
         fs::recursive_directory_iterator(hydra::os_path(corpus::root())))
        if (e.is_directory()) ++folders;
    CHECK(seen.back() == folders);
}

// S1: the read stage hashes the biggest files first, yet the items keep the
// walk's order. The walk visits the last-listed subfolder first, so "a_big"
// (listed first) is walked last while its 4 MB notes file is hashed first.
// The 4 MB file also spans several reads of the hashing buffer.
TEST_CASE("the scan's items come out in walk order whatever order they were hashed in") {
    namespace fs = std::filesystem;
    const std::string root = scan_fixture_dir("big_first");
    fs::remove_all(hydra::os_path(root));
    const auto plant = [&](const std::string& name, const std::vector<uint8_t>& notes) {
        const std::string dir = root + "\\" + name;
        fs::create_directories(hydra::os_path(dir));
        write_bytes(dir + "\\notes.chart", notes);
        const std::string ini = "[song]\r\nname = " + name + "\r\n";
        write_bytes(dir + "\\song.ini", std::vector<uint8_t>(ini.begin(), ini.end()));
    };
    std::vector<uint8_t> big(size_t{4} << 20);
    for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<uint8_t>(i % 251);
    plant("a_big", big);
    for (int i = 0; i < 12; ++i) {
        char name[8];
        std::snprintf(name, sizeof name, "f%02d", i);
        plant(name, {static_cast<uint8_t>(i)});
    }

    auto [items, errors] = discover_charts({root});
    fs::remove_all(hydra::os_path(root));
    CHECK(errors.empty());
    std::vector<std::string> titles;
    for (const ScanItem& it : items) titles.push_back(it.title);
    const std::vector<std::string> walk_order = {"f11", "f10", "f09", "f08", "f07",
                                                 "f06", "f05", "f04", "f03", "f02",
                                                 "f01", "f00", "a_big"};
    CHECK(titles == walk_order);
    REQUIRE(!items.empty());
    // The MD5 of the 4 MB pattern, from Python's hashlib.
    CHECK(items.back().md5.text() == "aad8b8e4d120d0df7a7fda991d5dab03");
}

// S1 review: two roots spelled differently can reach one folder, here
// R\sub\x through R and through "R\sub\". The walk lists x once; its
// rootfolder must come from the root the serial walk reaches it by, whichever
// thread listed it. The serial walk pops the last root first.
TEST_CASE("a folder two roots reach takes its rootfolder from the root the walk reaches it by") {
    namespace fs = std::filesystem;
    const std::string root = scan_fixture_dir("two_roots_one_folder");
    fs::remove_all(hydra::os_path(root));
    const std::string dir = root + "\\sub\\x";
    fs::create_directories(hydra::os_path(dir));
    write_bytes(dir + "\\notes.chart", {0});
    const std::string ini = "[song]\r\nname = x\r\n";
    write_bytes(dir + "\\song.ini", std::vector<uint8_t>(ini.begin(), ini.end()));
    const std::string sub_root = root + "\\sub\\";

    // R last: R is walked first, so x is reached through R\sub.
    auto [via_r, errors_r] = discover_charts({sub_root, root});
    // "R\sub\" last: it is walked first and reaches x directly.
    auto [via_sub, errors_sub] = discover_charts({root, sub_root});
    fs::remove_all(hydra::os_path(root));

    CHECK(errors_r.empty());
    CHECK(errors_sub.empty());
    REQUIRE(via_r.size() == 1);
    REQUIRE(via_sub.size() == 1);
    CHECK(via_r[0].notespath == dir + "\\notes.chart");
    CHECK(via_sub[0].notespath == dir + "\\notes.chart");
    CHECK(via_r[0].rootfolder == "sub");
    CHECK(via_sub[0].rootfolder == ".");
}

// A chart's Folder is the folder that holds the song. A .sng is the song, so a
// .sng and a song folder side by side in one folder both show that folder, and
// a .sng directly in the root shows the root itself, as a song folder there does.
TEST_CASE("a .sng's rootfolder is the folder holding it, as a song folder's is") {
    namespace fs = std::filesystem;
    const std::string chart = corpus::first_chart_with_suffix(".chart");
    REQUIRE(!chart.empty());
    const std::vector<uint8_t> notes = hydra::read_file_bytes(chart);
    const std::string root = scan_fixture_dir("sng_rootfolder");
    fs::remove_all(hydra::os_path(root));
    const std::string held = root + "\\songs\\Misc Downloads";
    fs::create_directories(hydra::os_path(held + "\\Folder Song"));
    write_bytes(held + "\\Archive Song.sng",
                testsng::make_sng({{"name", "Archive Song"}}, {{"notes.chart", notes}}));
    write_bytes(held + "\\Folder Song\\notes.chart", notes);
    const std::string ini = "[song]\r\nname = Folder Song\r\n";
    write_bytes(held + "\\Folder Song\\song.ini", std::vector<uint8_t>(ini.begin(), ini.end()));
    write_bytes(root + "\\Top Song.sng",
                testsng::make_sng({{"name", "Top Song"}}, {{"notes.chart", notes}}));

    auto [items, errors] = discover_charts({root});
    fs::remove_all(hydra::os_path(root));

    CHECK(errors.empty());
    std::map<std::string, std::string> folder_by_title;
    for (const ScanItem& it : items) folder_by_title[it.title] = it.rootfolder;
    CHECK(folder_by_title == std::map<std::string, std::string>{
                                 {"Archive Song", "songs\\Misc Downloads"},
                                 {"Folder Song", "songs\\Misc Downloads"},
                                 {"Top Song", "."}});
}

// AOA-W3 V3-SN5: one folder given twice as a root, the second time in other
// letter case, with backslashes and a trailing one, is walked once. Every
// chart comes out once, as the first spelling finds it.
TEST_CASE("discover_charts walks a folder given twice in two spellings once") {
    const std::string root = corpus::root();
    const std::string respelled =
        hydra::replace_all(hydra::to_lower_ascii(root), "/", "\\") + "\\";
    REQUIRE(respelled != root);

    auto [once, errors_once] = discover_charts({root});
    auto [twice, errors_twice] = discover_charts({root, respelled});
    CHECK(errors_once.empty());
    CHECK(errors_twice.empty());
    REQUIRE(!once.empty());

    std::vector<std::string> once_paths, twice_paths;
    for (const ScanItem& it : once) once_paths.push_back(it.notespath);
    for (const ScanItem& it : twice) twice_paths.push_back(it.notespath);
    CHECK(twice_paths == once_paths);
}

// The MD5 every chart id rests on (core/md5): RFC 1321's own test vectors, so a
// hash that read fewer bytes, spelled the digest differently or fed in another
// order fails.
TEST_CASE("Md5Hash gives RFC 1321's digests, fed whole or in pieces") {
    const hydra::Md5Provider provider;
    const auto hex_of = [&](const std::vector<std::string>& pieces) {
        hydra::Md5Hash hash(provider);
        for (const std::string& piece : pieces)
            hash.feed(reinterpret_cast<const uint8_t*>(piece.data()), piece.size());
        return hash.hex();
    };
    CHECK(hex_of({""}) == "d41d8cd98f00b204e9800998ecf8427e");
    CHECK(hex_of({"abc"}) == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(hex_of({"message digest"}) == "f96b697d7cb7938d525a2f31aaf161d0");
    CHECK(hex_of({"message ", "digest"}) == "f96b697d7cb7938d525a2f31aaf161d0");
    CHECK(hex_of({"12345678901234567890123456789012345678901234567890123456789012345678901234567890"}) ==
          "57edf4a22be3c955ac49da2e2107b67a");
}

// ---- song.ini drum keys from the scan to the batch ---------------------------
//
// The scan keeps each folder chart's drum keys and song.ini path
// (discover_charts), and a batch hands each chart the keys batch_known_keys
// allows. What a key does to the chart is the loader's, tested in
// test_five_lane.cpp ("five-lane known keys").

namespace {

using testtemp::empty_dir;

// A folder chart `name` under `root`: a notes.mid holding `notes` and a
// song.ini holding `ini_lines` under [song]. The scan reads only the notes
// file's bytes for its hash, so they need not be a real chart.
std::string keyed_chart(const std::string& root, const std::string& name,
                        const std::string& ini_lines, const std::string& notes = "notes") {
    const std::string dir = root + "\\" + name;
    std::filesystem::create_directories(hydra::os_path(dir));
    testtemp::write_bytes(dir + "\\notes.mid", testtemp::bytes_of(notes));
    testtemp::write_bytes(dir + "\\song.ini",
                          testtemp::bytes_of("[song]\nname = " + name + "\n" + ini_lines));
    return dir + "\\notes.mid";
}

// The scanned item whose notes path holds `part`.
const ScanItem& item_with(const std::vector<ScanItem>& items, const std::string& part) {
    for (const ScanItem& item : items)
        if (item.notespath.find(part) != std::string::npos) return item;
    FAIL("no scanned chart's path holds " << part);
    throw std::logic_error("unreachable");
}

bool keys_are(const std::optional<hydra::ChartDrumKeys>& keys, bool five_lane, bool pro) {
    return keys && keys->five_lane_drums == five_lane && keys->pro_drums == pro;
}

}  // namespace

TEST_CASE("the scan keeps each folder chart's drum keys and song.ini path, a cached chart its stored ones") {
    const std::string root = empty_dir("scan_drum_keys");
    keyed_chart(root, "fivelane", "five_lane_drums = True\n");
    keyed_chart(root, "prodrums", "pro_drums = True\n");
    keyed_chart(root, "nokeys", "");
    testtemp::write_bytes(root + "\\archive.sng",
                          testsng::make_sng({{"five_lane_drums", "True"}},
                                            {{"notes.mid", testtemp::bytes_of("sng notes")}}));

    auto [items, errors] = discover_charts({root});
    CHECK(errors.empty());
    REQUIRE(items.size() == 4);
    CHECK(keys_are(item_with(items, "fivelane").drum_keys, true, false));
    CHECK(keys_are(item_with(items, "prodrums").drum_keys, false, true));
    CHECK(keys_are(item_with(items, "nokeys").drum_keys, false, false));
    // A .sng's keys are in its own metadata, which the loader reads; the scan
    // keeps none for it, and it has no song.ini.
    CHECK_FALSE(item_with(items, "archive.sng").drum_keys);
    CHECK(item_with(items, "archive.sng").ini_path.empty());
    for (const char* name : {"fivelane", "prodrums", "nokeys"}) {
        const ScanItem& item = item_with(items, name);
        CHECK(item.ini_path.find(name) != std::string::npos);
        CHECK(file_exists_utf8(item.ini_path));
    }

    // A rescan whose cache holds each chart with its fingerprint unchanged and
    // its keys the opposite of its song.ini's: the cached keys come back, so
    // the scan did not read the song.ini again.
    hydra::store::ChartLibraryCache cache;
    for (const ScanItem& item : items) {
        ScanItem stored = item;
        if (stored.drum_keys)
            stored.drum_keys =
                hydra::ChartDrumKeys{!stored.drum_keys->five_lane_drums, !stored.drum_keys->pro_drums};
        cache[stored.notespath] = stored;
    }
    auto [again, errors_again] = discover_charts({root}, ScanCallbacks{}, cache);
    CHECK(errors_again.empty());
    REQUIRE(again.size() == 4);
    CHECK(keys_are(item_with(again, "fivelane").drum_keys, false, true));
    CHECK(keys_are(item_with(again, "prodrums").drum_keys, true, false));
    CHECK(keys_are(item_with(again, "nokeys").drum_keys, true, true));
    CHECK(item_with(again, "fivelane").ini_path == item_with(items, "fivelane").ini_path);
}

TEST_CASE("batch_known_keys: a stored row's keys hold only while its files give the stored fingerprint") {
    const std::string root = empty_dir("batch_known_keys");
    keyed_chart(root, "fivelane", "five_lane_drums = True\n");
    auto [items, errors] = discover_charts({root});
    CHECK(errors.empty());
    REQUIRE(items.size() == 1);
    REQUIRE(keys_are(items[0].drum_keys, true, false));
    // The row as the library reads it back, with keys opposite to the
    // song.ini's, so a key given back shows it came from the row.
    ScanItem row = items[0];
    row.drum_keys = hydra::ChartDrumKeys{false, true};

    // The files as the scan saw them: the row's keys, from either source.
    CHECK(keys_are(batch_known_keys(row, BatchItems::StoredLibrary), false, true));
    CHECK(keys_are(batch_known_keys(row, BatchItems::ThisRunsScan), false, true));
    // A row with no keys: none, so the loader reads the song.ini.
    ScanItem no_keys = row;
    no_keys.drum_keys.reset();
    CHECK_FALSE(batch_known_keys(no_keys, BatchItems::StoredLibrary));
    CHECK_FALSE(batch_known_keys(no_keys, BatchItems::ThisRunsScan));
    // A stored row with keys and no song.ini path: none.
    ScanItem no_path = row;
    no_path.ini_path.clear();
    CHECK_FALSE(batch_known_keys(no_path, BatchItems::StoredLibrary));

    // Each change below is one the folder listing's fingerprint
    // (chart_files_sig) would also call a change.
    SUBCASE("the song.ini rewritten to another size") {
        testtemp::write_bytes(row.ini_path,
                              testtemp::bytes_of("[song]\nfive_lane_drums = True\n; edited after the scan\n"));
        CHECK_FALSE(batch_known_keys(row, BatchItems::StoredLibrary));
    }
    SUBCASE("the song.ini deleted") {
        std::filesystem::remove(hydra::os_path(row.ini_path));
        CHECK_FALSE(batch_known_keys(row, BatchItems::StoredLibrary));
    }
    SUBCASE("the song.ini renamed") {
        std::filesystem::rename(hydra::os_path(row.ini_path), hydra::os_path(row.ini_path + ".old"));
        CHECK_FALSE(batch_known_keys(row, BatchItems::StoredLibrary));
    }
    SUBCASE("the notes file rewritten to another size") {
        testtemp::write_bytes(row.notespath, testtemp::bytes_of("other notes, longer than before"));
        CHECK_FALSE(batch_known_keys(row, BatchItems::StoredLibrary));
    }
}

TEST_CASE("run_batch hands each chart batch_known_keys' answer for where its items came from") {
    const std::string root = empty_dir("batch_hands_keys");
    keyed_chart(root, "fivelane", "five_lane_drums = True\n");
    auto [items, errors] = discover_charts({root});
    CHECK(errors.empty());
    REQUIRE(items.size() == 1);
    // The song.ini is gone before the batch, so only keys the scan kept can
    // say five-lane.
    std::filesystem::remove(hydra::os_path(items[0].ini_path));

    const BatchRun run = Settings{}.batch_run();
    hydra::store::RecordStore store =
        hydra::store::RecordStoreTestDoor::open(testtemp::temp_path("batch_hands_keys", ".db"));
    std::vector<std::optional<hydra::ChartDrumKeys>> handed;
    BatchCallbacks callbacks;
    callbacks.analyze = [&handed](const std::string&, const AnalysisSettings&,
                                  const std::function<void(float)>&,
                                  const std::optional<hydra::ChartDrumKeys>& known_keys) -> AnalysisResult {
        handed.push_back(known_keys);
        throw std::runtime_error("this analyzer only records the keys it is given");
    };
    // One worker, so the analyzer runs one chart at a time.
    run_batch(plan_batch(items, {}), run, store, 1, BatchItems::ThisRunsScan, callbacks);
    run_batch(plan_batch(items, {}), run, store, 1, BatchItems::StoredLibrary, callbacks);
    REQUIRE(handed.size() == 2);
    // This run's scan: the scan's keys, though the song.ini is gone.
    CHECK(keys_are(handed[0], true, false));
    // The stored library: the song.ini is gone, so no keys are trusted.
    CHECK_FALSE(handed[1]);
}

TEST_CASE("chart_files_sig_at gives chart_files_sig's fingerprint without listing the folder") {
    const std::string root = empty_dir("sig_at");
    keyed_chart(root, "fivelane", "five_lane_drums = True\n");
    keyed_chart(root, "nokeys", "", "longer notes bytes");
    auto [items, errors] = discover_charts({root});
    CHECK(errors.empty());
    REQUIRE(items.size() == 2);
    // A file the scan never saw, beside one chart.
    testtemp::write_bytes(root + "\\nokeys\\album.png", testtemp::bytes_of("png"));
    for (const ScanItem& item : items) {
        const hydra::store::ChartFingerprint listed = chart_files_sig(item.notespath);
        REQUIRE(hydra::store::sig_can_show_unchanged(listed));
        CHECK(chart_files_sig_at(item.notespath, item.ini_path) == listed);
        CHECK(listed == item.sig);
    }
    // A gone song.ini gives the empty fingerprint, as chart_files_sig does.
    std::filesystem::remove(hydra::os_path(items[0].ini_path));
    CHECK_FALSE(hydra::store::sig_can_show_unchanged(
        chart_files_sig_at(items[0].notespath, items[0].ini_path)));
    CHECK_FALSE(hydra::store::sig_can_show_unchanged(chart_files_sig(items[0].notespath)));
}

// ---- the saved result follows the keys the batch trusts ---------------------
//
// These run a real five-lane chart (testdata/five_lane/probe_c) through
// run_batch and compare the result the library stores, so they fail when the
// keys the batch uses are not the ones the answer says, whatever the analyzer.

namespace {

const char* const kFiveLaneIni = "[song]\nname = probe\nfive_lane_drums = True\n";
const char* const kNoKeysIni = "[song]\nname = probe\n";

// A scan of a new folder under `root` holding the probe chart's notes and a
// song.ini with `ini_text`; the one item it finds.
ScanItem probe_item(const std::string& root, const std::string& ini_text) {
    const std::string dir = root + "\\probe";
    std::filesystem::create_directories(hydra::os_path(dir));
    std::filesystem::copy_file(
        hydra::os_path(corpus::testdata_root() + "/five_lane/probe_c/notes.chart"),
        hydra::os_path(dir + "\\notes.chart"), std::filesystem::copy_options::overwrite_existing);
    testtemp::write_bytes(dir + "\\song.ini", testtemp::bytes_of(ini_text));
    auto [items, errors] = discover_charts({root});
    REQUIRE(errors.empty());
    REQUIRE(items.size() == 1);
    return items[0];
}

// The path rows the library stores for `item` after a batch over it, from a
// fresh store so no other run's result is there.
std::vector<std::pair<std::string, int64_t>> stored_paths(const ScanItem& item,
                                                           BatchItems from) {
    const BatchRun run = Settings{}.batch_run();
    hydra::store::RecordStore store = hydra::store::RecordStoreTestDoor::open(":memory:");
    run_batch(plan_batch({item}, {}), run, store, 1, from);
    const hydra::store::RecordLookup found = store.lookup_one(item.md5, run.profile);
    REQUIRE(found.status == hydra::store::RecordStatus::Ready);
    std::vector<std::pair<std::string, int64_t>> out;
    for (const hydra::store::PathRow& p : found.record.paths) out.emplace_back(p.path, p.score);
    return out;
}

}  // namespace

TEST_CASE("run_batch as this run's scan saves the result the song.ini gave, with the song.ini gone") {
    const ScanItem five = probe_item(empty_dir("real_scan_five"), kFiveLaneIni);
    const ScanItem plain = probe_item(empty_dir("real_scan_plain"), kNoKeysIni);
    const auto five_result = stored_paths(five, BatchItems::ThisRunsScan);
    // The chart is one where the keys matter, or the check below proves nothing.
    REQUIRE(five_result != stored_paths(plain, BatchItems::ThisRunsScan));

    std::filesystem::remove(hydra::os_path(five.ini_path));
    CHECK(stored_paths(five, BatchItems::ThisRunsScan) == five_result);
}

TEST_CASE("run_batch as the stored library saves the result the row or the file gives") {
    const ScanItem five = probe_item(empty_dir("real_lib_five"), kFiveLaneIni);
    const ScanItem plain = probe_item(empty_dir("real_lib_plain"), kNoKeysIni);
    const auto five_result = stored_paths(five, BatchItems::ThisRunsScan);
    const auto plain_result = stored_paths(plain, BatchItems::ThisRunsScan);
    REQUIRE(five_result != plain_result);

    // The row as the library reads it back, its keys the opposite of the
    // file's, its fingerprint still the files'.
    ScanItem row = five;
    row.drum_keys = hydra::ChartDrumKeys{false, false};

    SUBCASE("a row whose fingerprint holds: the result follows the row") {
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == plain_result);
    }
    SUBCASE("the song.ini rewritten to another size: the result follows the file") {
        testtemp::write_bytes(row.ini_path,
                              testtemp::bytes_of(std::string(kFiveLaneIni) + "; edited after the scan\n"));
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == five_result);
    }
    SUBCASE("a row with no keys: the result follows the file") {
        row.drum_keys.reset();
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == five_result);
    }
    SUBCASE("the song.ini deleted: the result is a chart with no keys'") {
        std::filesystem::remove(hydra::os_path(row.ini_path));
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == plain_result);
    }
    SUBCASE("the song.ini renamed: the result is a chart with no keys'") {
        std::filesystem::rename(hydra::os_path(row.ini_path), hydra::os_path(row.ini_path + ".old"));
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == plain_result);
    }
    SUBCASE("the notes file rewritten to another size: the row's keys are not used") {
        std::ifstream in(hydra::os_path(row.notespath), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        // One more space before the first note line's '=': the reader trims the
        // tick there, so the chart reads the same from a file one byte longer.
        const size_t first_note = text.find(" = N ");
        REQUIRE(first_note != std::string::npos);
        text.insert(first_note, 1, ' ');
        testtemp::write_bytes(row.notespath, testtemp::bytes_of(text));
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == five_result);
    }
    SUBCASE("a row with keys and no song.ini path: the result follows the file") {
        row.ini_path.clear();
        CHECK(stored_paths(row, BatchItems::StoredLibrary) == five_result);
    }
}
