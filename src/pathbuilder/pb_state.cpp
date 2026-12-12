#include "pathbuilder/pb_state.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "app/path_view.h"  // power_name
#include "app/preview_source.h"
#include "app/rules_file.h"
#include "app/stagetour_library.h"  // scan_stage_tour_package
#include "app/stagetour_song.h"
#include "core/winstr.h"  // read_file_bytes
#include "parse/song.h"
#include "stagetour/install.h"  // InstallSearch

namespace hydra::pathbuilder {

std::string nothing_to_build_text(app::GameMode game) {
    if (game != app::GameMode::StageTour) return kNothingToBuildText;
    return "This chart has no " + app::power_name(game) + " phrases, so there is no path to build.";
}

namespace {

// What every open does once the song is read: checks it has notes, builds the
// graph, runs analyze_chart over it and finds the empty path.
void search_open_chart(OpenChart& c, const std::atomic<bool>* cancel) {
    require_notes(c.song, c.settings.difficulty, c.settings.prodrums);
    c.graph = std::make_shared<const ScoreGraph>(search_graph(c.song, c.settings));
    c.record = analyze_chart(c.song, c.settings, app::stop_on_cancel(cancel));
    TargetResult none = search_target(*c.graph, {});
    if (!none.paths.empty()) c.empty_path = std::move(none.paths.front());
}

// The settings file and hydra_rules.ini of the game `mode`, which becomes the
// open game first, so the settings file, its limits and its error sentences
// are that game's (app/config.h).
app::Settings load_game_settings(app::GameMode mode) {
    app::set_game_mode(mode);
    app::Settings settings = app::Settings::load();
    settings.rules = app::load_rules_file(app::default_rules_path());
    return settings;
}

}  // namespace

std::unique_ptr<OpenChart> load_open_chart(const std::string& notespath,
                                           const app::Settings& settings,
                                           const std::atomic<bool>* cancel) {
    const app::AnalysisSettings run = settings.batch_run().settings;
    const app::SharedBytes container = app::read_preview_container(
        [](const std::string& p) { return read_file_bytes(p); }, notespath);
    auto chart = std::make_unique<OpenChart>(
        app::resolve_preview_song(notespath, container, run.reading(), run.rules,
                                  fill_rule_for(run.legacy_fills))
            .song);
    OpenChart& c = *chart;
    c.chart_path = notespath;
    c.settings = run;
    search_open_chart(c, cancel);

    c.entry.notespath = notespath;
    c.entry.md5 = app::hash_chart_file(notespath);
    // One read of the chart's metadata for its names and its timing, as the
    // file states them; chart_title_line decides what the screen shows.
    app::ChartMeta meta = app::read_chart_meta(notespath);
    c.entry.title = std::move(meta.title);
    c.entry.artist = std::move(meta.artist);
    c.entry.timing = meta.timing;
    return chart;
}

namespace {

// set_stage_tour_decrypt_for_test's choice; Dll = the install's own DLL.
stagetour::SongSource::Decrypt g_stage_tour_decrypt = stagetour::SongSource::Decrypt::Dll;

// The user's install under `settings` (app::require_stage_tour_install),
// decrypted as `decrypt` says.
ui::StageTourPlace stage_tour_install_for(const app::Settings& settings, stagetour::SongSource::Decrypt decrypt) {
    const stagetour::InstallSearch found = app::require_stage_tour_install(settings);
    return ui::StageTourPlace{found.folder, decrypt, found.build_id};
}

}  // namespace

void set_stage_tour_decrypt_for_test(stagetour::SongSource::Decrypt decrypt) { g_stage_tour_decrypt = decrypt; }

std::unique_ptr<OpenChart> load_stage_tour_song(const ui::StageTourPlace& install,
                                                const std::string& song_id,
                                                const app::Settings& settings,
                                                const std::atomic<bool>* cancel) {
    const app::AnalysisSettings run = settings.batch_run().settings;
    stagetour::SongSource source(install.folder, install.decrypt);
    // The library's own entry for the song: the scan reads the manifest, not
    // the chart, and lists only the songs the game lists.
    const app::StageTourScan scan = app::scan_stage_tour_package(
        source.package(), source.keys(), source.decryptor(), install.build_id);
    const app::ScanItem* listed = app::find_listed_song(scan.entries, song_id);
    if (!listed) throw std::runtime_error(app::unlisted_song_sentence(song_id));
    auto chart = std::make_unique<OpenChart>(app::read_stage_tour_song(source.song_file(song_id), run));
    OpenChart& c = *chart;
    c.chart_path = song_id;
    c.stage_tour_install = install;
    c.settings = run;
    c.entry = *listed;
    search_open_chart(c, cancel);
    return chart;
}

std::string chart_title_line(const OpenChart& chart) {
    const std::string title = display_title(chart.entry.title);
    if (title == kUnknownTitle) return chart.chart_path;
    return title + " — " + display_artist(chart.entry.artist);
}

OpenJob::OpenJob(Loader load) : load_(std::move(load)) {
    try {
        spawn([this] {
            run_guarded([this] {
                try {
                    chart_ = load_(&cancel_);
                } catch (const app::AnalysisCancelled&) {
                    throw_if_cancelled();  // a newer open replaced this one
                    return false;
                }
                return true;
            });
        });
    } catch (const std::exception& e) {
        fail(e);  // the thread could not start
    }
}

OpenJob::~OpenJob() { shutdown(); }

std::unique_ptr<OpenChart> OpenJob::take() {
    if (!finished() || !ok()) return nullptr;
    return std::move(chart_);
}

PlayerPath player_copy_of(const Path& path) {
    PlayerPath p;
    p.windows = pinned_windows(path);
    p.path = path;
    return p;
}

void PathHistory::reset(PlayerPath start) {
    states_.assign(1, std::move(start));
    current_ = 0;
    ++generation_;
}

void PathHistory::edit(PlayerPath next) {
    states_.resize(current_ + 1);
    states_.push_back(std::move(next));
    current_ = states_.size() - 1;
    ++generation_;
}

bool PathHistory::undo() {
    if (!can_undo()) return false;
    --current_;
    ++generation_;
    return true;
}

bool PathHistory::redo() {
    if (!can_redo()) return false;
    ++current_;
    ++generation_;
    return true;
}

void PbState::open(const std::string& notespath) {
    open_with(notespath, load_game_settings(app::GameMode::CloneHero));
}

void PbState::open_with(const std::string& notespath, const app::Settings& settings) {
    start_open(notespath, settings, [notespath, settings](const std::atomic<bool>* cancel) {
        return load_open_chart(notespath, settings, cancel);
    });
}

void PbState::open_stage_tour(const std::string& song_id) {
    const app::Settings settings = load_game_settings(app::GameMode::StageTour);
    // Read here, so the worker never reads the seam while a test sets it.
    const stagetour::SongSource::Decrypt decrypt = g_stage_tour_decrypt;
    start_open(song_id, settings, [song_id, settings, decrypt](const std::atomic<bool>* cancel) {
        return load_stage_tour_song(stage_tour_install_for(settings, decrypt), song_id, settings, cancel);
    });
}

void PbState::open_stage_tour_with(const ui::StageTourPlace& install, const std::string& song_id,
                                   const app::Settings& settings) {
    start_open(song_id, settings, [install, song_id, settings](const std::atomic<bool>* cancel) {
        return load_stage_tour_song(install, song_id, settings, cancel);
    });
}

ui::StageTourFinder PbState::stage_tour_finder() const {
    if (!chart_ || !chart_->stage_tour_install) return {};
    const ui::StageTourPlace place = *chart_->stage_tour_install;
    return [place] { return place; };
}

void PbState::start_open(std::string requested, const app::Settings& settings, OpenJob::Loader load) {
    requested_ = std::move(requested);
    preview_volume_ = settings.preview_volume;
    if (job_) {
        job_->cancel();
        retired_.push_back(std::move(job_));
    }
    job_ = std::make_unique<OpenJob>(std::move(load));
}

void PbState::poll() {
    ui::drop_finished_jobs(retired_);
    decisions_.poll(*this);
    if (!job_ || !job_->finished()) return;
    if (job_->ok()) {
        // The decision list's searches run on the old chart's graph, which
        // they share; clear them before that chart goes.
        decisions_.clear();
        chart_ = job_->take();
        error_.clear();
        error_detail_.clear();
        history_.reset(PlayerPath{});
    } else {
        // The chart that was open stays open; the error says why the new one
        // did not.
        error_ = job_->message();
        error_detail_ = job_->error();
    }
    job_.reset();
}

}  // namespace hydra::pathbuilder
