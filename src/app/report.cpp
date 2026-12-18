#include "app/report.h"

#include <algorithm>
#include <filesystem>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <unordered_map>

#include "app/analysis.h"
#include "app/config.h"    // Settings::profile
#include "app/display_format.h"
#include "app/path_view.h"      // power_name
#include "app/user_messages.h"  // plain_error
#include "core/error_kind.h"
#include "core/model.h"
#include "core/squeeze_rating.h"
#include "core/strutil.h"
#include "parse/song.h"  // display_title, display_artist, no_notes_part

namespace hydra::app::report {

namespace {

// The song ids of the rows at `shown`, for store::count_charts.
std::vector<store::ChartHash> ids_of(const std::vector<ReportRow>& rows,
                                     const std::vector<size_t>& shown) {
    std::vector<store::ChartHash> ids;
    ids.reserve(shown.size());
    for (size_t i : shown) ids.push_back(rows[i].hyhash);
    return ids;
}

// How many rows one stored record gives the page under max_paths. place_record
// places that many, and collect_rows sizes the row list by it.
size_t rows_of(const store::RecordRow& record, int64_t max_paths) {
    return static_cast<size_t>(
        std::min<int64_t>(max_paths, static_cast<int64_t>(record.paths.size())));
}

// Puts one stored record on the page: its first rows_of paths in their
// stored rank order, named from the library row that names the chart,
// counted as the chart's library copies and labeled with their tier. The
// page's one turn of a record into rows.
void place_record(std::vector<ReportRow>& out, const store::RecordRow& record,
                  int64_t max_paths, const store::ChartLibraryEntry& naming, int copies,
                  const std::vector<TimingTier>& tiers) {
    const size_t shown = rows_of(record, max_paths);
    for (size_t i = 0; i < shown; ++i) {
        const store::PathRow& p = record.paths[i];
        ReportRow row;
        // The one cleaned title, artist and charter every screen shows.
        row.song = display_title(naming.title);
        row.artist = display_artist(naming.artist);
        row.charter = display_charter(naming.charter);
        row.rank = p.rank;
        row.optimal = p.optimal;
        row.path = p.path;
        row.score = p.score;
        row.acts = p.actcount;
        row.skip = p.maxskip;
        row.ms = shown_timing(p.hardest_ms);
        row.efill = p.hardest_efill;
        row.mult = p.avgmult;
        row.sqin = p.sqin_count;
        row.sqout = p.sqout_count;
        row.notes = record.notecount;
        row.copies = copies;
        std::tie(row.tier, row.tok) = hydra::tier_for(row.ms, tiers);
        row.hyhash = record.song_id;
        out.push_back(std::move(row));
    }
}

}  // namespace

namespace {

// A window edge as the reports print it: whole ms, the fraction dropped.
std::string whole_ms_text(double ms) { return std::to_string(static_cast<int64_t>(ms)); }

}  // namespace

std::string beyond_edge_text() { return whole_ms_text(beyond_edge_ms()); }

std::string timing_step_text() { return whole_ms_text(kTimingStepMs); }

LibraryLookup library_lookup(store::StoreReads& store, const store::Profile& profile,
                             const store::ChartIndex& library) {
    LibraryLookup out;
    const std::vector<store::ChartHash>& ids = library.song_ids();
    std::vector<store::RecordLookup> found = store.lookup(ids, profile);
    for (size_t i = 0; i < ids.size(); ++i) {
        store::RecordLookup& l = found[i];
        switch (l.status) {
            case store::RecordStatus::Ready:
                out.ready.emplace(ids[i], std::move(l.record));
                break;
            case store::RecordStatus::CantAnalyze: {
                // The library lists the chart, so it has a naming copy.
                const store::ChartLibraryEntry& naming = *library.naming(ids[i]);
                out.cant_analyze.push_back(CantAnalyzeChart{
                    ids[i], display_title(naming.title), display_artist(naming.artist),
                    *l.failure_kind, std::move(l.failure_text)});
                break;
            }
            case store::RecordStatus::NotAnalyzed:
            case store::RecordStatus::Stale:
                out.no_result.push_back(ids[i]);
                break;
        }
    }
    return out;
}

namespace {

// How many library rows the charts `ids` count as. Every chart count on the
// page asks store::count_charts (D76, D77): through ChartIndex::count here and
// in generate_report, and over the rows' own copies in path_tiles.
int64_t charts_counted(const store::ChartIndex& index,
                       const std::vector<store::ChartHash>& ids) {
    return index.count(ids);
}

std::vector<store::ChartHash> ids_of(const std::vector<CantAnalyzeChart>& charts) {
    std::vector<store::ChartHash> ids;
    ids.reserve(charts.size());
    for (const CantAnalyzeChart& c : charts) ids.push_back(c.song_id);
    return ids;
}

// The reason a stored failure gives, worded by app::plain_error, the one
// owner of failure sentences, from the stored kind and text.
std::string failure_sentence(const CantAnalyzeChart& chart) {
    return plain_error(KindedError(chart.kind, chart.text));
}

// The can't-analyze charts grouped by their sentence, each group in the
// order its reason first appears in the library, its charts in library
// order.
std::vector<CantAnalyzeGroup> group_by_reason(const std::vector<CantAnalyzeChart>& charts,
                                              const store::ChartIndex& library) {
    std::vector<CantAnalyzeGroup> groups;
    for (const CantAnalyzeChart& c : charts) {
        std::string sentence = failure_sentence(c);
        auto it = std::find_if(groups.begin(), groups.end(), [&](const CantAnalyzeGroup& g) {
            return g.sentence == sentence;
        });
        if (it == groups.end()) {
            groups.push_back(CantAnalyzeGroup{std::move(sentence), 0, {}});
            it = groups.end() - 1;
        }
        it->charts.push_back(c);
    }
    for (CantAnalyzeGroup& g : groups) g.count = charts_counted(library, ids_of(g.charts));
    return groups;
}

// The words after the count when every can't-analyze chart shares one
// reason; empty when its kind has no short form, and the line falls back to
// the generic words. A NoNotes sentence is NoNotesError's own text, and
// no_notes_part reads what it says is missing.
std::string shared_reason_words(ErrorKind kind, const std::string& sentence) {
    if (kind != ErrorKind::NoNotes) return std::string();
    const std::optional<std::string> part = no_notes_part(sentence);
    return part ? "no " + *part : std::string();
}

// The coverage line for the can't-analyze charts (the user's answer 5,
// 2026-10-15): the shared reason when there is one with a short form, else
// the generic words, each counted in `game`'s words for a song
// (GameRules::song_word, songs_word). Empty when there are none.
std::string cant_analyze_line(const std::vector<CantAnalyzeGroup>& groups, int64_t count,
                              const GameRules& game) {
    if (count == 0) return std::string();
    const std::string one = game.song_word;
    const std::string many = game.songs_word;
    if (groups.size() == 1) {
        const std::string words =
            shared_reason_words(groups.front().charts.front().kind, groups.front().sentence);
        if (!words.empty())
            return hydra::counted(count, one, many) + " " + hydra::has_have(count) + " " + words;
    }
    return hydra::counted(count, one, many) + " can't be analyzed";
}

// The coverage line for the charts with no result, in `game`'s words for a
// song. Empty when there are none.
std::string no_result_line(int64_t count, const GameRules& game) {
    if (count == 0) return std::string();
    return hydra::counted(count, game.song_word, game.songs_word) + " " + hydra::has_have(count) +
           " no result under these settings";
}

// Whether the store holds a record under any profile. The one place report.cpp
// reads StoreReads::record_count().
bool holds_results(store::StoreReads& store) { return store.record_count() > 0; }

// lacks_chart_library's rule, for generate_report, which has already asked
// holds_results and passes its answer on.
bool lacks_chart_library(store::StoreReads& store, bool any_results) {
    return any_results && store.chart_library_count() == 0;
}

}  // namespace

bool lacks_chart_library(store::StoreReads& store) {
    return lacks_chart_library(store, holds_results(store));
}

CollectedRows collect_rows(store::StoreReads& store, const ReportOptions& options) {
    // Fail loudly rather than list paths found under other settings.
    if (!options.run)
        throw std::invalid_argument("collect_rows: the report has no analysis settings");
    CollectedRows out;
    out.library = store.chart_index();
    LibraryLookup found = library_lookup(store, options.run->profile, out.library);
    // Built once for the whole report, not once per row.
    const std::vector<TimingTier> tiers = timing_tiers();
    // The Ready records the page lists, in the library's scan order, so the
    // page's rows come out the same way every time.
    std::vector<const std::pair<const store::ChartHash, store::RecordRow>*> listed;
    for (const store::ChartHash& id : out.library.song_ids()) {
        const auto it = found.ready.find(id);
        if (it != found.ready.end()) listed.push_back(&*it);
    }
    // The list is sized to its rows before any is placed, so it keeps no
    // spare room for as long as the report lives (D282).
    size_t row_count = 0;
    for (const auto* ready : listed) row_count += rows_of(ready->second, options.max_paths);
    out.rows.reserve(row_count);
    for (const auto* ready : listed)
        place_record(out.rows, ready->second, options.max_paths,
                     *out.library.naming(ready->first), out.library.copies(ready->first),
                     tiers);
    out.cant_analyze = std::move(found.cant_analyze);
    out.no_result = std::move(found.no_result);
    return out;
}

std::vector<Tile> path_tiles(const std::vector<ReportRow>& rows,
                             const std::vector<size_t>& shown, int64_t library_charts) {
    // Each shown chart's copies, read off its rows for store::count_charts.
    std::unordered_map<store::ChartHash, int> copies;
    for (size_t i : shown) copies[rows[i].hyhash] = rows[i].copies;
    const int64_t charts_shown = store::count_charts(
        ids_of(rows, shown), [&copies](const store::ChartHash& id) { return copies.at(id); });
    const std::string beyond = beyond_tier(timing_tiers()).name;
    // The row with the largest Hardest ms, the first of a tie; the tile shows
    // that row's text.
    const ReportRow* hardest = nullptr;
    int64_t past_edge = 0;
    int highest_skip = shown.empty() ? 0 : rows[shown.front()].skip;
    for (size_t i : shown) {
        const ReportRow& r = rows[i];
        if (r.ms && (!hardest || *r.ms > *hardest->ms)) hardest = &r;
        // The rows tier_for labeled Beyond.
        if (r.tier == beyond) ++past_edge;
        highest_skip = std::max(highest_skip, r.skip);
    }
    return {
        {"Charts shown", group_thousands(charts_shown) + " of " + group_thousands(library_charts)},
        {"Paths shown", group_thousands(static_cast<int64_t>(shown.size()))},
        // The Hardest ms column's own text (format_ms).
        {"Hardest ms", hardest ? format_ms(*hardest->ms) : std::string(kDash)},
        {"Past " + beyond_edge_text() + " ms", group_thousands(past_edge)},
        // Written without thousands separators, unlike the counts above.
        {"Highest skip", std::to_string(highest_skip)},
    };
}

std::string nothing_under_settings(const std::string& chartmode, int cap,
                                   const std::string& fills, GameMode game) {
    return std::string(kNothingUnderSettings) + " (" + chartmode + ", " + cap_name(game) + " " +
           group_thousands(cap) + (fills.empty() ? "" : ", " + fills) +
           "). Analyze with these settings, or change them.";
}

GeneratedReport generate_report(store::StoreReads& store, const ReportOptions& options) {
    GeneratedReport out;
    CollectedRows collected = collect_rows(store, options);
    // Cancelled: nothing is built, and the caller that set the flag already
    // knows why.
    if (options.cancel && options.cancel->load()) {
        out.empty_reason = EmptyReason::Cancelled;
        return out;
    }
    // Counted here and dropped with `collected`: the report keeps no chart
    // index, only each row's copies (D282).
    const store::ChartIndex& library = collected.library;
    const std::vector<ReportRow>& rows = collected.rows;
    // collect_rows refused a report with no run, so it is set here.
    const store::Profile& profile = options.run->profile;
    const FillDeadlineRule rule = profile.lens_part().fill_deadline_rule();
    const GameRules& game = game_rules(options.game);
    const bool early_fills = has_early_fill(game);
    out.rows = static_cast<int64_t>(rows.size());
    // The page's coverage: every library chart is shown, can't be analyzed,
    // or has no result (the user's answer 5, 2026-10-15).
    out.library_charts = charts_counted(library, library.song_ids());
    out.cant_analyze_charts = charts_counted(library, ids_of(collected.cant_analyze));
    out.cant_analyze = group_by_reason(collected.cant_analyze, library);
    out.no_result_charts = charts_counted(library, collected.no_result);
    out.cant_analyze_line = cant_analyze_line(out.cant_analyze, out.cant_analyze_charts, game);
    out.no_result_line = no_result_line(out.no_result_charts, game);
    if (rows.empty()) {
        // Nothing listed. A stored failure is a result, so the coverage lines
        // say why; otherwise the database is empty, or it holds results
        // under other settings (or only stale ones), and the user needs to
        // hear which (finding 105).
        const bool any_results = holds_results(store);
        if (!collected.cant_analyze.empty()) {
            out.empty_reason = EmptyReason::NothingToShow;
            out.why_empty = kNothingToShow;
        } else if (!any_results) {
            out.empty_reason = EmptyReason::NothingStored;
        } else if (lacks_chart_library(store, any_results)) {
            // The report covers library charts only (D87 item 4).
            out.empty_reason = EmptyReason::NoLibrary;
            out.why_empty = kNoChartLibrary;
        } else {
            out.empty_reason = EmptyReason::NothingUnderSettings;
            // A game with no early fill has no fill rule to name.
            out.why_empty = nothing_under_settings(
                profile.chart_mode(), profile.cap_query().exact,
                early_fills ? std::string(fill_rule_name(rule, FillRuleNameStyle::Long)) + " fills"
                            : std::string(),
                options.game);
        }
        return out;
    }
    std::vector<size_t> every_row(rows.size());
    std::iota(every_row.begin(), every_row.end(), size_t{0});
    out.songs = library.count(ids_of(rows, every_row));

    // Counts read the house rule (hydra::counted, D48 Q12). The cut is per
    // song, in the game's word for one (GameRules::song_word).
    std::string shown = options.max_paths >= kEveryPathSentinel
                            ? "every path"
                            : "top " + hydra::counted(options.max_paths, "path", "paths") +
                                  " per " + game.song_word;
    std::string cap_label = cap_name(options.game) + " " + bars_text(profile.cap_query().exact);
    // The normal rule goes unsaid, so a 1.1 page reads as it always has.
    // A game with no early fill has no fill rule, so names none.
    if (early_fills && rule != FillDeadlineRule::Ch11)
        cap_label += std::string(" — ") + fill_rule_name(rule, FillRuleNameStyle::Long) + " fills";
    std::string subtitle =
        hydra::counted(out.songs, game.song_word, game.songs_word) + " — " + shown + " — " +
        cap_label;
    std::string dbname =
        std::filesystem::u8path(options.db_path).filename().u8string();
    // D50 item 1. The window named is the Beyond edge, printed whole the way
    // the page's Beyond chip and "Past N ms" tile print it.
    std::string footer = "Generated from " + dbname +
                         ". Timing tiers measure how big each squeeze is, in steps "
                         "of " + timing_step_text() + " ms. The Paths "
                         "tab's row labels measure how far a hit lands from the " +
                         power_name(options.game) +
                         " end, so the two can differ. 'Beyond' means past the " +
                         beyond_edge_text() + " ms window.";
    out.subtitle = std::move(subtitle);
    out.footer = std::move(footer);
    out.paths = std::move(collected.rows);
    return out;
}

PageSettings PageSettings::of(const Settings& settings) {
    // generate_report lists one profile (chart mode, SP cap and lens).
    return PageSettings{settings.profile()};
}

bool settings_change_touches(const Settings& before, const Settings& after) {
    return PageSettings::of(before) != PageSettings::of(after);
}

}  // namespace hydra::app::report
