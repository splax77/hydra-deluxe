// hydra_replay schedule (tools/replay_schedule.h): the geometry it reads off
// the engine, the game's per-note window and the constants, and the rule that
// nothing under src/ reads any of it.

#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "json.hpp"

#include "app/analysis.h"
#include "app/config.h"
#include "app/path_view.h"  // activation_number
#include "app/song_length.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"  // reach_from_ms, pad_press_order_failure
#include "core/replay.h"
#include "core/rules.h"
#include "core/scoring.h"
#include "core/squeeze_rating.h"  // step_end_at_lead_ms
#include "corpus_util.h"
#include "parse/song.h"
#include "record_fixtures.h"  // test::make_ch10_fill_song, the two-fill chart's builder
#include "replay_schedule.h"
#include "schedule_charts.h"  // plain_song, rules_with, corpus_path_schedule, margin_past_limits
#include "search/graph.h"
#include "search/pather.h"
#include "source_tree.h"  // for_each_source_file, the shared walk of the repo

using namespace hydra;
using json = nlohmann::json;
namespace fs = std::filesystem;

using hydra::test::plain_song;
using hydra::test::rules_with;

namespace {

// The early-fill figure a hand-built activation gets, so it is no early fill
// and its ready chord is pressed plain (Activation::e_offset).
constexpr double kSpareFigureMs = 100.0;  // test input: a fill figure with time to spare

// The colours a declined chord of `colours` sends: the chord is built for
// real, so its notes come in Chord::note_list(true) order and its activation
// note is the engine's.
std::set<NoteColor> kept_colours(const std::set<NoteColor>& colours) {
    Chord chord;
    for (NoteColor c : colours) chord.add_note(c);
    std::vector<ReplayNote> notes;
    const Chord::NoteList ordering = chord.note_list(true);
    for (size_t k = 0; k < ordering.size(); ++k) {
        ReplayNote r;
        r.color = ordering[k].colortype;
        notes.push_back(r);
    }
    std::set<NoteColor> out;
    for (size_t k : schedule::kept_gems(chord, notes).places) out.insert(notes[k].color);
    return out;
}

// The line `run` stops with (the std::runtime_error the schedule throws on a
// case with no engine owner), or empty when it returns. A test that expects a
// stop checks the line is not empty and names its chord.
std::string thrown_by(const std::function<void()>& run) {
    try {
        run();
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return {};
}

// Every stored path of every corpus chart under `cfg`: replayed, and its
// schedule built by schedule::schedule_json. Every chart the corpus scan
// lists has Expert drum notes, so a chart that loads empty fails here by name
// rather than being passed over.
// `check` gets the chart's path, its song, the path's activations in walk
// order, the replay and the schedule.
using ScheduleCheck = std::function<void(const std::string& path, const Song& song,
                                         const std::vector<const Activation*>& acts,
                                         const PathReplay& pr, const json& sch)>;

// One stored path of a corpus chart: its activations in walk order, its
// replay and its schedule. The activation pointers point into the record
// corpus::analyzed caches for the run; the rest are plain values.
struct StoredPathSchedule {
    std::vector<const Activation*> acts;
    PathReplay replay;
    json schedule;
};

// Every stored path of corpus chart `path` under `cfg`, in all_paths()
// order, replayed and scheduled at the margin `margin_ms` once per run and
// shared by every case. A path with no schedule to check is left out
// (test::corpus_path_schedule says which stops those are).
// Keyed the way corpus::analyzed keys its records, plus the margin, so other
// settings get their own entry. A throw is kept and rethrown to every caller,
// as corpus::analyzed does.
const std::vector<StoredPathSchedule>& stored_path_schedules(const std::string& path,
                                                             const app::AnalysisSettings& cfg,
                                                             double margin_ms = schedule::kDefaultMarginMs) {
    static std::map<std::string, corpus::detail::Outcome<std::vector<StoredPathSchedule>>> cache;
    std::ostringstream key;
    key << path << '|' << app::chartmode_key(cfg.reading()) << '|' << corpus::settings_key(cfg) << '|'
        << margin_ms;
    auto [it, fresh] = cache.try_emplace(key.str());
    corpus::detail::Outcome<std::vector<StoredPathSchedule>>& o = it->second;
    if (fresh) {
        try {
            const Song& song = corpus::song(path, cfg.reading());
            const HydraRecord& rec = corpus::analyzed(path, cfg);
            std::vector<StoredPathSchedule> out;
            // The no-fit stops test_schedule_from_engine.cpp's walk names
            // over these same paths at the same default settings.
            std::vector<schedule::NoFitStop> no_fit_stops;
            for (const Path* p : rec.all_paths()) {
                StoredPathSchedule s;
                for (const Activation& a : p->walk_activations()) s.acts.push_back(&a);
                s.replay = replay_stored_path(song, *p, cfg.rules);
                std::optional<json> sch =
                    test::corpus_path_schedule(song, s.acts, s.replay.result, cfg.rules,
                                               fill_rule_for(cfg.legacy_fills), margin_ms, no_fit_stops);
                if (!sch) continue;
                s.schedule = std::move(*sch);
                out.push_back(std::move(s));
            }
            o.value.emplace(std::move(out));
        } catch (...) {
            o.error = std::current_exception();
        }
    }
    if (o.error) std::rethrow_exception(o.error);
    return *o.value;
}

void for_each_corpus_schedule(const app::AnalysisSettings& cfg, const ScheduleCheck& check,
                              double margin_ms = schedule::kDefaultMarginMs) {
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, cfg.reading());
        const std::string empty_msg = path + " loads with no notes";
        CHECK_MESSAGE(!song.is_empty(), empty_msg);
        if (song.is_empty()) continue;
        for (const StoredPathSchedule& s : stored_path_schedules(path, cfg, margin_ms))
            check(path, song, s.acts, s.replay, s.schedule);
    }
}

// Every activation of every stored corpus path (for_each_corpus_schedule),
// with the activation_json it writes over its chart's whole chord list.
using ActivationCheck = std::function<void(const std::string& path, const Activation& act, const json& j)>;

void for_each_corpus_activation_json(const app::AnalysisSettings& cfg, const ActivationCheck& check) {
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>& acts, const PathReplay&,
                                      const json&) {
        const ChordTimes chords = chord_times(song);
        for (const Activation* a : acts) {
            const json j = schedule::activation_json(*a, chords, song.timing());
            check(path, *a, j);
        }
    });
}

}  // namespace

TEST_CASE("schedule: every end step names its anchor") {
    // On the corpus: an end is measured from the latest clamped step at or
    // before it, else from the activation's own chord. Each step the file
    // writes names that anchor, and Activation::end_anchor_tick agrees.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for_each_corpus_activation_json(cfg, [&](const std::string& path, const Activation& act, const json& j) {
        INFO(path << ": the activation at tick " << act.timecode.ticks());
        const json& steps = j["sp_end_steps"];
        REQUIRE(steps.size() == act.sp_end_steps.size());
        int64_t anchor = act.timecode.ticks();
        for (size_t s = 0; s < act.sp_end_steps.size(); ++s) {
            const SpEndStep& st = act.sp_end_steps[s];
            if (st.kind == SpEndKind::Clamped) anchor = st.tick;
            INFO("step " << s);
            CHECK(steps[s]["tick"].get<int64_t>() == st.tick);
            CHECK(steps[s]["end_tick"].get<int64_t>() == st.end_tick);
            CHECK(steps[s]["anchor_tick"].get<int64_t>() == anchor);
            CHECK(act.end_anchor_tick(s) == anchor);
        }
    });
}

TEST_CASE("schedule: a squeeze carries its own end, anchor and stored ratio") {
    // On the corpus: each squeeze in the file names the end, anchor and chord
    // the record gives it, and the ratio the record stored (a SqIn's own,
    // a SqOut's on transfer_post). activation_json throws on a squeeze with
    // no stored ratio, so every squeeze the sweep reaches has one.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int squeezes = 0;
    for_each_corpus_activation_json(cfg, [&](const std::string& path, const Activation& act, const json& j) {
        INFO(path << ": the activation at tick " << act.timecode.ticks());
        const json& q = j["squeezes"];
        REQUIRE(q.size() == act.sqinouts.size());
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            ++squeezes;
            INFO("squeeze " << k);
            const std::optional<int64_t> end = act.squeeze_end_tick(k);
            const std::optional<int64_t> anchor = act.squeeze_anchor_tick(k);
            const std::optional<int64_t> chord = act.squeeze_chord_tick(k);
            CHECK(q[k]["end_tick"] == (end ? json(*end) : json(nullptr)));
            CHECK(q[k]["anchor_tick"] == (anchor ? json(*anchor) : json(nullptr)));
            CHECK(q[k]["chord_tick"] == (chord ? json(*chord) : json(nullptr)));
            const std::optional<TransferScale>& stored = stored_scale(act, k);
            REQUIRE(stored.has_value());
            CHECK(q[k]["ratio"]["early"].get<double>() == stored->early);
            CHECK(q[k]["ratio"]["late"].get<double>() == stored->late);
        }
    });
    // The ends_sp test below meets early squeeze-outs on this same corpus, so
    // the sweep holds squeezes; none read means the walk lost them.
    CHECK(squeezes > 0);
}

TEST_CASE("schedule: a squeeze's ratio and anchor press are the owner's") {
    // On every corpus path: each squeeze's written ratio is stored_scale's, and
    // each timed squeeze's anchor is pressed on squeeze_multiplier's side, the
    // side the badge's safe sum is priced on (core/squeeze_rating).
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int ratios = 0;
    int presses = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>& acts,
                                      const PathReplay&, const json& sch) {
        const json& list = sch["activations"];
        REQUIRE(list.size() == acts.size());
        for (size_t a = 0; a < acts.size(); ++a) {
            const Activation& act = *acts[a];
            INFO(path << ": the activation at tick " << act.timecode.ticks());
            REQUIRE(list[a]["squeezes"].size() == act.sqinouts.size());
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                INFO("squeeze " << k);
                const json& q = list[a]["squeezes"][k];
                const std::optional<TransferScale>& stored = stored_scale(act, k);
                const std::optional<PricedScale> priced = squeeze_multiplier(act, k);
                CHECK(priced.has_value() == stored.has_value());
                if (stored) {
                    ++ratios;
                    CHECK(q["ratio"]["early"].get<double>() == stored->early);
                    CHECK(q["ratio"]["late"].get<double>() == stored->late);
                } else {
                    CHECK(q["ratio"]["early"].is_null());
                    CHECK(q["ratio"]["late"].is_null());
                }
                if (!q.contains("anchor_aim_ms")) continue;  // not timed: no anchor press
                REQUIRE(priced.has_value());
                ++presses;
                // split_at_lead writes the anchor's aim as its lead, negative
                // when the anchor is pressed early. A lead is never below zero
                // (squeeze_judge_times plays floored_lead_ms), so the sign bit
                // carries the press even at a lead of zero.
                const Press written = std::signbit(q["anchor_aim_ms"].get<double>()) ? Press::Early : Press::Late;
                CHECK(written == priced->press);
            }
        }
    });
    // A corpus with no stored scale or no timed squeeze would pass every
    // check above whatever the tool read.
    CHECK(ratios > 0);
    CHECK(presses > 0);
}

TEST_CASE("schedule: paid_by matches in_sp on every corpus path") {
    // On the corpus: each payment a chord carries names one of the path's
    // windows, the chord sits at or after that window's activation, and the
    // payment's offset is the chord's distance from that window's SP end on
    // the chart's own clock.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, cfg.reading());
        if (song.is_empty()) continue;  // no notes to read under cfg, so no path to replay
        INFO(path);
        for (const StoredPathSchedule& s : stored_path_schedules(path, cfg)) {
            const PathReplay& pr = s.replay;
            for (const ReplayChord& c : pr.result.chords) {
                INFO("chord " << c.index);
                for (const ReplayPayment& pay : c.paid_by) {
                    const auto w = std::find_if(pr.windows.begin(), pr.windows.end(), [&](const ReplayWindow& x) {
                        return x.act_tick == pay.act_tick && x.deact_tick == pay.deact_tick;
                    });
                    REQUIRE(w != pr.windows.end());
                    CHECK(c.tick >= w->act_tick);
                    CHECK(pay.offset_ms == offset_from_sp_end(c.ms, song.timing().timecode(w->deact_tick).ms()));
                }
            }
        }
    }
}

TEST_CASE("schedule: every passed-over fill is declined") {
    // On the corpus: the declined rows are exactly the fills some activation
    // passed over (Activation::skipped_fill_ticks). The search records a fill
    // as passed over only when it appeared, so the schedule leaves out the
    // gem of every one, whatever its figure; a row that is not declined
    // carries no kept_gems. Each declined row sends every gem of its chord
    // but the chord's activation note (Chord::activation_note).
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    size_t declined_rows = 0;
    size_t left_out_ticks = 0;
    size_t needing_an_early_hit = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>& acts, const PathReplay& pr,
                                      const json& s) {
        INFO(path);
        std::set<int64_t> left_out;
        for (const Activation* a : acts) {
            left_out.insert(a->skipped_fill_ticks.begin(), a->skipped_fill_ticks.end());
            for (double figure : a->skipped_fill_e_offsets)
                if (early_fill_needs_timing(figure)) ++needing_an_early_hit;
        }
        left_out_ticks += left_out.size();
        std::set<int64_t> marked;
        for (const json& row : s["chords"]) {
            if (!row["declined"].get<bool>()) {
                INFO("chord " << row["index"].get<int>());
                CHECK_FALSE(row.contains("kept_gems"));
                continue;
            }
            ++declined_rows;
            marked.insert(row["tick"].get<int64_t>());
            const ReplayChord& c = pr.result.chords[row["index"].get<size_t>()];
            const Chord& chord = song.sequence[static_cast<size_t>(c.index)].chord;
            std::multiset<NoteColor> want;
            for (const ChordNote& n : chord.note_list(true))
                if (n.colortype != chord.activation_note().colortype) want.insert(n.colortype);
            std::multiset<NoteColor> sent;
            for (size_t k : row["kept_gems"].get<std::vector<size_t>>()) sent.insert(c.notes.at(k).color);
            INFO("chord " << c.index);
            CHECK(sent == want);
        }
        CHECK(marked == left_out);
    });
    CHECK(declined_rows == left_out_ticks);
    CHECK(left_out_ticks > 0);
    // A fill that needs an early hit is the one a per-figure rule would keep;
    // with none on the corpus the check above could not tell the two apart.
    CHECK_MESSAGE(needing_an_early_hit > 0, "no corpus path passes over a fill that needs an early hit");
}

TEST_CASE("schedule: each activation's entry lists every fill it passed over") {
    // On the corpus: each activation's "skipped_fills" has one entry per
    // Activation::skipped_fill_ticks, in that order, with the fill's own
    // figure (Activation::skipped_fill_e_offsets). Its "left_out" is true for
    // every fill, and the fill's chord row says "declined" too.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    size_t entries = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&,
                                      const std::vector<const Activation*>& acts, const PathReplay&,
                                      const json& s) {
        INFO(path);
        REQUIRE(s["activations"].size() == acts.size());
        std::map<int64_t, bool> declined_at;
        for (const json& row : s["chords"]) declined_at[row["tick"].get<int64_t>()] = row["declined"].get<bool>();
        for (size_t a = 0; a < acts.size(); ++a) {
            const Activation& act = *acts[a];
            INFO("the activation at tick " << act.timecode.ticks());
            const json& fills = s["activations"][a]["skipped_fills"];
            REQUIRE(fills.size() == act.skipped_fill_ticks.size());
            REQUIRE(act.skipped_fill_e_offsets.size() == act.skipped_fill_ticks.size());
            for (size_t k = 0; k < fills.size(); ++k) {
                ++entries;
                INFO("fill " << k);
                CHECK(fills[k]["tick"].get<int64_t>() == act.skipped_fill_ticks[k]);
                CHECK(fills[k]["e_offset_ms"].get<double>() == act.skipped_fill_e_offsets[k]);
                CHECK(fills[k]["left_out"].get<bool>());
                const auto row = declined_at.find(act.skipped_fill_ticks[k]);
                REQUIRE(row != declined_at.end());
                CHECK(row->second);
            }
        }
    });
    // With no passed-over fill on any stored path every check above is empty.
    CHECK(entries > 0);
}

namespace {

// ---- the early-fill press -------------------------------------------------
// The written chart is make_ch10_fill_song (record_fixtures.h) with Star Power
// ready at `ready_tick`, searched with its path pinned to activate on fill B
// (the chart's second fill), under the 1.0 fill rule (legacy_fills). Under
// that rule B's deadline is before A's, so a path that activates on B passes
// over A with time to spare.
struct FillBPath {
    Song song;
    int64_t fill_b_tick = 0;
    double deadline_ms = 0.0;  // B's, from the rule's owner
    SearchSettings settings;
};

FillBPath fill_b_path(int64_t ready_tick) {
    FillBPath out{test::make_ch10_fill_song(ready_tick), 0, 0.0, SearchSettings{}};
    out.settings.legacy_fills = true;
    std::vector<const SongTimestamp*> fills;
    for (const SongTimestamp& ts : out.song.sequence)
        if (ts.has_activation()) fills.push_back(&ts);
    REQUIRE(fills.size() == 3);
    out.fill_b_tick = fills[1]->timecode.ticks();
    out.deadline_ms = activation_fill_deadline_ms(out.song.timing(), out.fill_b_tick, *fills[1]->activation_length,
                                                  FillDeadlineRule::Ch10);
    return out;
}

// The schedule of `w`'s path through the real search and schedule_for_windows
// at `margin_ms`.
json fill_b_schedule(const FillBPath& w, double margin_ms) {
    const TargetResult pinned = search_target(w.song, w.settings, activation_pins({w.fill_b_tick}));
    REQUIRE_FALSE(pinned.paths.empty());
    return schedule::schedule_for_windows(w.song, w.settings, windows_for_path(pinned.paths.front()), margin_ms);
}

// B's deadline as a tick: 120 BPM at 480 ticks a beat, so tick t is t*500/480
// ms. The first written chart puts the ready phrase on it (FL-25's shape).
int64_t fill_b_deadline_tick() {
    const FillBPath probe = fill_b_path(18144);  // any ready tick: the deadline reads only the tempo map
    const int64_t tick = std::llround(probe.deadline_ms * 480.0 / 500.0);
    REQUIRE(probe.song.timecode(tick).ms() == doctest::Approx(probe.deadline_ms).epsilon(1e-12));
    return tick;
}

// ---- the ready press's front ------------------------------------------------
// The written chart is make_ch10_fill_song with the ready phrase 19 ticks
// (about 20 ms) after fill B's deadline, searched under the 1.0 fill rule with
// an Early fill window of 10 ms and the path pinned to activate on fill C.
// The search refuses B for that ready time, so the path does not list it.
// Each premise is read from its owner and required, so a chart that stops
// holding the case fails at once rather than passing.
struct RefusedFillCase {
    FillBPath w;
    Path path;
    double ready_ms = 0.0;
    int ready_index = 0;  // the ready chord's ReplayChord::index
    Band window;          // the ready chord's window
};

RefusedFillCase refused_fill_case() {
    RefusedFillCase c{fill_b_path(fill_b_deadline_tick() + 19), Path{}, 0.0, 0, Band{}};
    c.w.settings.early_fill_window_ms = 10.0;
    std::vector<const SongTimestamp*> fills;
    for (const SongTimestamp& ts : c.w.song.sequence)
        if (ts.has_activation()) fills.push_back(&ts);
    const TargetResult pinned = search_target(c.w.song, c.w.settings, activation_pins({fills[2]->timecode.ticks()}));
    REQUIRE_FALSE(pinned.paths.empty());
    c.path = pinned.paths.front();
    const auto acts = c.path.walk_activations();
    REQUIRE(acts.size() == 1);
    const Activation& act = acts.front();
    const std::optional<int64_t> ready = act.sp_ready_tick();
    REQUIRE(ready.has_value());
    c.ready_ms = c.w.song.timecode(*ready).ms();
    const ChordTimes chords = chord_times(c.w.song);
    const std::optional<int> rc = chords.at(*ready);
    REQUIRE(rc.has_value());
    c.window = window_band(c.ready_ms, chords.sides_ms.at(static_cast<size_t>(*rc)));
    const PathReplay pr = replay_stored_path(c.w.song, c.path);
    c.ready_index = pr.result.chords.at(static_cast<size_t>(*rc)).index;
    // B is refused for this ready time and its deadline is inside the ready
    // chord's window, after its front; no other fill is both.
    REQUIRE(fill_refuses(fill_e_offset(c.w.deadline_ms, c.ready_ms), act.e_window_ms));
    REQUIRE(inside_band(c.window, c.w.deadline_ms));
    REQUIRE(c.window.from_ms < c.w.deadline_ms);
    for (const SongTimestamp* f : fills) {
        if (f == fills[1]) continue;
        const double d =
            activation_fill_deadline_ms(c.w.song.timing(), f->timecode.ticks(), *f->activation_length, FillDeadlineRule::Ch10);
        CHECK_FALSE((fill_refuses(fill_e_offset(d, c.ready_ms), act.e_window_ms) && inside_band(c.window, d)));
    }
    return c;
}

TEST_CASE("schedule: a ready press goes no earlier than the deadline of a fill the search refused") {
    // Every press of the ready chord has a solved earliest at or after B's
    // deadline plus the run's margin, and the activation row's
    // ready_not_before_ms is B's deadline. Fails without the front: the
    // press's range then starts at its window's front plus the margin, which
    // is before B's deadline plus the margin (the case requires the front
    // before the deadline).
    const RefusedFillCase c = refused_fill_case();
    const double margin = schedule::kDefaultMarginMs;
    const json s = schedule::schedule_for_windows(c.w.song, c.w.settings, windows_for_path(c.path), margin);
    REQUIRE(s["activations"].size() == 1);
    CHECK(s["activations"][0]["ready_not_before_ms"].get<double>() ==
          doctest::Approx(c.w.deadline_ms).epsilon(1e-12));
    std::vector<json> ready;
    for (const json& p : s["presses"])
        if (p["chord"].get<int>() == c.ready_index) ready.push_back(p);
    REQUIRE_FALSE(ready.empty());
    for (const json& p : ready) {
        INFO("chord " << c.ready_index << " rule " << p["rule"].get<std::string>());
        CHECK(p["earliest_ms"].get<double>() >= c.w.deadline_ms + margin);
    }
}

TEST_CASE("schedule: a ready press the refused fill's deadline leaves no time stops with the no-fit report") {
    // The same case at a margin that puts B's deadline plus the margin past
    // the ready chord's window: the ready press has no time left, and the
    // stop names its chord. Fails when the front is not set, because the
    // press's range then starts at its window's front plus the margin, still
    // inside the window.
    const RefusedFillCase c = refused_fill_case();
    const double margin = c.window.to_ms - c.w.deadline_ms + 1.0;
    REQUIRE(c.window.from_ms + margin < c.window.to_ms);
    std::optional<std::vector<int>> named;
    try {
        (void)schedule::schedule_for_windows(c.w.song, c.w.settings, windows_for_path(c.path), margin);
    } catch (const schedule::NoFitStop& e) {
        named = e.chord_indices;
    }
    REQUIRE(named.has_value());
    CHECK(std::find(named->begin(), named->end(), c.ready_index) != named->end());
}

// The chord row of the file `s` with ReplayChord::index `index`.
const json& chord_row(const json& s, int index) {
    for (const json& row : s["chords"])
        if (row["index"].get<int>() == index) return row;
    throw std::runtime_error("no chord row " + std::to_string(index));
}

// Every press row of the file `s` on the chord with index `index`.
std::vector<json> presses_on(const json& s, int index) {
    std::vector<json> out;
    for (const json& p : s["presses"])
        if (p["chord"].get<int>() == index) out.push_back(p);
    return out;
}

// Whether `t`, a press of chord place `i`'s judge time or band front in the
// file `s`, keeps the file's own margin ("margin_ms") past its real limits
// (test::margin_past_limits), with each chord's time and side read from the
// file's chord rows.
bool file_keeps_margin(const json& s, size_t i, double t, std::optional<double> extra = std::nullopt) {
    return test::margin_past_limits([&](size_t k) { return s["chords"][k]["ms"].get<double>(); },
                                    [&](size_t k) { return s["chords"][k]["side_ms"].get<double>(); }, i, t,
                                    s["margin_ms"].get<double>(), extra);
}

// Checks the written range of press row `p`, of chord place `i` in the file
// `s`, judged by the end or deadline `judged_by_ms` that comes before its
// window's back edge, against the schedule's one margin rule: its front is the
// file's margin past its real limits, and its back is that margin before
// `judged_by_ms`. No other press binds it in the charts that call this, so
// the solver leaves both edges where the rule puts them.
void check_end_judged_range(const json& s, size_t i, const json& p, double judged_by_ms) {
    const double margin = s["margin_ms"].get<double>();
    REQUIRE(judged_by_ms < p["window_to_ms"].get<double>());
    CHECK(file_keeps_margin(s, i, p["band"]["from_ms"].get<double>()));
    CHECK(p["band"]["to_ms"].get<double>() == doctest::Approx(judged_by_ms - margin).epsilon(1e-12));
    CHECK(p["earliest_ms"].get<double>() == p["band"]["from_ms"].get<double>());
    CHECK(p["latest_ms"].get<double>() == p["band"]["to_ms"].get<double>());
}

// The ReplayChord::index of activation `a`'s ready chord in the file `s`
// ("ready_chord" is the chord's place, as every chord an activation names).
int ready_index(const json& s, size_t a) {
    const size_t place = s["activations"][a]["early_fill"]["ready_chord"].get<size_t>();
    return s["chords"][place]["index"].get<int>();
}

// The checks both written early-fill charts share: the one activation needs
// the early hit, every gem of its ready chord is in an early_fill press, and
// each such press's range keeps the file's own margin past its real limits
// and before `deadline_ms` (check_end_judged_range). The deadline is before
// the chord's time, so the press has no aim and goes on the first read inside
// that range: no press is moved onto its range's back edge. Returns the ready
// chord's time.
double check_early_fill_presses(const json& s, const FillBPath& w) {
    REQUIRE(s["activations"].size() == 1);
    const json& act = s["activations"][0];
    REQUIRE(act["act_tick"].get<int64_t>() == w.fill_b_tick);
    const json& ef = act["early_fill"];
    // The figure is the deadline less the ready time (fill_e_offset).
    REQUIRE(ef["e_offset_ms"].get<double>() ==
            doctest::Approx(fill_e_offset(w.deadline_ms, act["sp_ready_ms"].get<double>())).epsilon(1e-12));
    REQUIRE(ef["needs_early_hit"].get<bool>() == early_fill_needs_timing(ef["e_offset_ms"].get<double>()));
    REQUIRE(ef["needs_early_hit"].get<bool>());
    CHECK(ef["e_critical"].get<bool>());
    REQUIRE_FALSE(ef["ready_chord"].is_null());
    const int ready = ready_index(s, 0);
    const json& row = chord_row(s, ready);
    REQUIRE(row["tick"].get<int64_t>() == act["sp_ready_tick"].get<int64_t>());
    const double margin = s["margin_ms"].get<double>();
    const double chord_ms = row["ms"].get<double>();
    const size_t place = ef["ready_chord"].get<size_t>();
    std::set<size_t> pressed;
    const std::vector<json> on = presses_on(s, ready);
    REQUIRE_FALSE(on.empty());
    for (const json& p : on) {
        CHECK(p["rule"].get<std::string>() == "early_fill");
        check_end_judged_range(s, place, p, w.deadline_ms);
        REQUIRE(chord_ms >= w.deadline_ms - margin);
        CHECK(p["aim_ms"].is_null());
        CHECK(p["room_ms"].is_null());
        for (size_t g : p["gems"].get<std::vector<size_t>>()) pressed.insert(g);
    }
    std::set<size_t> every;
    for (size_t g = 0; g < row["gems"].size(); ++g) every.insert(g);
    CHECK(pressed == every);
    return chord_ms;
}

// A hand-built activation at tick 3072 of plain_song's chart whose meter was
// ready at `ready_tick`, ending at tick 3800, with its own fill's figure
// `own_ms`. With no fill passed over, e_offset is that same figure.
Activation ready_at(const Song& song, int64_t ready_tick, double own_ms) {
    Activation act;
    act.timecode = song.timecode(3072);
    act.bank_rise_ticks = {0, ready_tick};
    act.e_offset = own_ms;
    act.own_fill_e_offset = own_ms;
    act.sp_end_steps = {{3072, 3800, SpEndKind::Activation}};
    act.transfer_post = TransferScale{1.0, 1.0};
    return act;
}

// A figure that needs the early hit with room for the default margin on a
// plain_song chord: 10 ms early.
constexpr double kEarlyFigureMs = -10.0;  // test input

}  // namespace

TEST_CASE("schedule: a ready chord on its fill's deadline is pressed the margin before it, every gem") {
    // The first written chart: the ready phrase sits on fill B's deadline
    // tick, so the figure is 0 and the fill needs the early hit, the shape of
    // Trippin SP Spike's fill at tick 34944 (FL-25). Fails if any gem of the
    // ready chord is left on a plain press, if the aim is on the deadline
    // itself rather than the file's margin before it, or if the written range
    // runs past that margin point or starts less than the margin past where
    // the press can first be judged.
    const FillBPath w = fill_b_path(fill_b_deadline_tick());
    const json s = fill_b_schedule(w, schedule::kDefaultMarginMs);
    REQUIRE(s["margin_ms"].get<double>() == schedule::kDefaultMarginMs);
    REQUIRE(s["activations"][0]["early_fill"]["e_offset_ms"].get<double>() == doctest::Approx(0.0));
    (void)check_early_fill_presses(s, w);
}

TEST_CASE("schedule: an early-fill press passed over a fill ends on the deadline of the fill it activates on") {
    // The second written chart: SP ready 31.25 ms after B's deadline (a
    // ready tick of 18048, 18800 ms), so B needs the early hit and A, whose
    // deadline is later, is passed over with time to spare. Activation::e_offset
    // holds A's figure; the press must use B's. Fails if the band ends on
    // the chord's time, or on the ready chord's time plus the passed fill's
    // figure (reading Activation::e_offset).
    const FillBPath w = fill_b_path(18048);
    const json s = fill_b_schedule(w, schedule::kDefaultMarginMs);
    const double chord_ms = check_early_fill_presses(s, w);
    const json& passed = s["activations"][0]["skipped_fills"];
    REQUIRE(passed.size() == 1);
    const int ready = ready_index(s, 0);
    for (const json& p : presses_on(s, ready)) {
        CHECK(p["band"]["to_ms"].get<double>() < chord_ms);
        CHECK(p["band"]["to_ms"].get<double>() != doctest::Approx(chord_ms + passed[0]["e_offset_ms"].get<double>()));
    }
}

TEST_CASE("schedule: an early fill whose ready tick has no chord stops naming the tick") {
    // The meter was ready at tick 1000, where no chord sits (a bar that
    // arrived at an earlier Star Power end). Fails if a file is written.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    const Activation act = ready_at(song, 1000, kEarlyFigureMs);
    REQUIRE(early_fill_needs_timing(kEarlyFigureMs));
    const ReplayResult r = replay_path(song, {});
    const std::string line = thrown_by(
        [&] { (void)schedule::schedule_json(song, {&act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs); });
    INFO(line);
    CHECK(line.find("tick 1000") != std::string::npos);
    CHECK(line.find("no chord sits on its ready") != std::string::npos);
}

TEST_CASE("schedule: an early-fill ready chord judged by an earlier Star Power end meets both deadlines") {
    // A first activation at tick 768 ends at `deact`, inside the window of
    // chord 2 (tick 1536), which that window pays. A second activation at
    // tick 3072 was ready at tick 1536 and its fill is an early fill, so
    // chord 2 is both its ready chord and judged by the first activation's
    // end. Its press has two deadlines, each from its own owner: the fill's
    // (the ready chord's time plus Activation::tightest_fill_e_offset) and the
    // Star Power end's (step_end_at_lead_ms, its anchor on time). One case has
    // the fill's deadline first, the other the end first. Fails if the
    // schedule stops, if the press is not an early_fill press timed from the
    // first activation's end, or if its latest point or its aim misses
    // either deadline by less than the margin.
    struct Case {
        int64_t deact;  // test input: the first activation's end tick
        double figure;  // test input: the second activation's fill figure
    };
    // Ticks 1550 and 1545 are 14 and 9 ticks past chord 2 at 192 ticks a
    // beat and 120 BPM: about 36 and 23 ms, so a 10 ms early figure comes
    // first in the one case and a 30 ms spare figure comes second in the
    // other.
    for (const Case k : {Case{1550, kEarlyFigureMs}, Case{1545, 30.0}}) {
        CAPTURE(k.deact);
        const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
        Activation first;
        first.timecode = song.timecode(768);
        first.bank_rise_ticks = {0, 384};
        first.e_offset = kSpareFigureMs;
        first.sp_end_steps = {{768, k.deact, SpEndKind::Activation}};
        first.transfer_post = TransferScale{1.0, 1.0};
        const Activation second = ready_at(song, 1536, k.figure);
        REQUIRE(second.tightest_fill_is_early());
        ReplayWindow win;
        win.act_tick = 768;
        win.deact_tick = k.deact;
        const ReplayResult r = replay_path(song, {win});
        // The case's premise, from the window's owner: chord 2's last judged
        // point is past the first window's end.
        const ChordTimes chords = chord_times(song);
        const std::optional<double> sp_end =
            step_end_at_lead_ms(first, 0, hydra::Press::Late, 0.0, song.timing());
        REQUIRE(sp_end.has_value());
        REQUIRE(last_judge_ms(r.chords[2].ms, chords.sides_ms[2]) > *sp_end);
        const double fill_deadline = r.chords[2].ms + second.tightest_fill_e_offset();
        json s;
        try {
            s = schedule::schedule_json(song, {&first, &second}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
        } catch (const std::exception& e) {
            FAIL("the schedule stopped: " << e.what());
        }
        const double margin = s["margin_ms"].get<double>();
        const double chord_ms = r.chords[2].ms;
        const std::vector<json> on = presses_on(s, r.chords[2].index);
        REQUIRE_FALSE(on.empty());
        for (const json& p : on) {
            CHECK(p["rule"].get<std::string>() == "early_fill");
            CHECK(p["timed_from_end"] == json(0));
            for (const double deadline : {fill_deadline, *sp_end}) {
                CHECK(p["latest_ms"].get<double>() <= deadline - margin);
                // No aim when the chord's time is past the range; else on
                // the chord's time, inside the range.
                if (p["aim_ms"].is_null()) CHECK(chord_ms >= p["latest_ms"].get<double>());
                else CHECK(chord_ms + p["aim_ms"].get<double>() <= deadline - margin);
            }
        }
    }
}

TEST_CASE("schedule: an early-fill press with no room for the margin on both sides has no fit") {
    // Chord 2's deadline is the margin after its window's front edge, where
    // its press can first reach its note (no earlier chord's window opens
    // later). The one margin rule keeps the press the margin after that front
    // and the margin before that deadline, which leaves no point, so the
    // solver gives it no fit and the stop names chord 2. Fails if a file is
    // written, or if the stop is another kind or names another chord.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    const ChordTimes chords = chord_times(song);
    REQUIRE(reach_from_ms(chords).at(2) == first_judge_ms(chords.ms[2], chords.sides_ms[2]));
    const double own = -(chords.sides_ms[2] - schedule::kDefaultMarginMs);  // deadline = front + margin
    REQUIRE(early_fill_needs_timing(own));
    const Activation act = ready_at(song, 1536, own);
    const ReplayResult r = replay_path(song, {});
    bool stopped = false;
    try {
        (void)schedule::schedule_json(song, {&act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    } catch (const schedule::NoFitStop& e) {
        stopped = true;
        CHECK(e.chord_indices == std::vector<int>{2});
        CHECK(std::string(e.what()).find("chord 2's early_fill press") != std::string::npos);
    }
    CHECK(stopped);
}

namespace {

// The schedule, at the default margin, of one hand-built activation on
// plain_song's chart whose meter was ready at chord 2 (tick 1536) with its own
// fill's figure `own_ms`, and chord 2's time and window side.
struct ReadyChordSchedule {
    json s;
    Activation act;
    double chord_ms = 0.0;
    double side_ms = 0.0;
};

// With `passed_ms` set, the activation also passed over the fill on chord 3
// (tick 2304), whose figure that is; as the engine records it, e_offset is
// then the passed fill's figure.
ReadyChordSchedule ready_chord_schedule(double own_ms, std::optional<double> passed_ms = std::nullopt) {
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    ReadyChordSchedule out;
    out.act = ready_at(song, 1536, own_ms);
    if (passed_ms) {
        out.act.skipped_fill_ticks = {2304};
        out.act.skipped_fill_e_offsets = {*passed_ms};
        out.act.e_offset = *passed_ms;
    }
    const ReplayResult r = replay_path(song, {});
    out.s = schedule::schedule_json(song, {&out.act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    out.chord_ms = r.chords[2].ms;
    out.side_ms = chord_times(song).sides_ms[2];
    return out;
}

// Checks that the schedule `w` calls its activation's fill an early fill
// (e_critical, with needs_early_hit early_fill_needs_timing of the file's
// figure), and that every press on its ready chord is an early_fill press
// whose range keeps the margin past its real limits and before `deadline_ms`
// (check_end_judged_range). Returns those presses, so each case checks its
// own aim.
std::vector<json> early_fill_presses(const ReadyChordSchedule& w, double deadline_ms) {
    const json& ef = w.s["activations"][0]["early_fill"];
    CHECK(ef["e_critical"].get<bool>());
    CHECK(ef["needs_early_hit"].get<bool>() == early_fill_needs_timing(ef["e_offset_ms"].get<double>()));
    std::vector<json> on = presses_on(w.s, ready_index(w.s, 0));
    REQUIRE_FALSE(on.empty());
    for (const json& p : on) {
        CHECK(p["rule"].get<std::string>() == "early_fill");
        check_end_judged_range(w.s, ef["ready_chord"].get<size_t>(), p, deadline_ms);
    }
    return on;
}

// Checks that each early-fill press of `w` judged by `deadline_ms`, whose
// chord's time is on or past the margin before that deadline, has no aim: it
// goes on the first read inside its range, which ends the margin before the
// deadline, and is never moved onto that range's back edge.
void check_early_fill_unaimed(const ReadyChordSchedule& w, double deadline_ms) {
    REQUIRE(w.chord_ms >= deadline_ms - schedule::kDefaultMarginMs);
    for (const json& p : early_fill_presses(w, deadline_ms)) {
        CHECK(p["aim_ms"].is_null());
        CHECK(p["latest_ms"].get<double>() == doctest::Approx(deadline_ms - schedule::kDefaultMarginMs).epsilon(1e-12));
    }
}

// The chord row at `tick` in schedule `s`.
const json& row_at_tick(const json& s, int64_t tick) {
    for (const json& row : s["chords"])
        if (row["tick"].get<int64_t>() == tick) return row;
    FAIL("no chord row at tick " << tick);
    throw std::logic_error("unreachable");
}

// Checks that the one fill `w` passed over, on chord 3 (tick 2304), has its
// gem left out: its skipped_fills entry says so and its chord row is declined.
void check_passed_fill_left_out(const ReadyChordSchedule& w) {
    const json& fills = w.s["activations"][0]["skipped_fills"];
    REQUIRE(fills.size() == 1);
    CHECK(fills[0]["left_out"].get<bool>());
    CHECK(row_at_tick(w.s, 2304)["declined"].get<bool>());
}

}  // namespace

TEST_CASE("schedule: a passed-over fill with less spare than the margin times the ready note") {
    // The activation's own fill has time to spare outside the early-fill
    // window, and the fill it passed over has 2 ms to spare, under the margin.
    // The ready note must make both appear, so the passed fill's deadline
    // times it: early_fill on every gem, its range kept the margin before
    // that deadline with no aim (its chord's time is past the range), and the
    // passed fill's gem is left out. Fails if
    // the schedule reads only the own fill's figure (a plain press), or keeps
    // the passed fill's gem.
    constexpr double passed = 2.0;  // test input: spare, under the default margin
    const ReadyChordSchedule w = ready_chord_schedule(kSpareFigureMs, passed);
    REQUIRE_FALSE(is_e0(kSpareFigureMs, 0, w.act.e_window_ms));
    REQUIRE(is_e0(passed, 0, w.act.e_window_ms));
    REQUIRE_FALSE(early_fill_needs_timing(passed));
    REQUIRE(passed < schedule::kDefaultMarginMs);
    CHECK(w.s["activations"][0]["early_fill"]["e_offset_ms"].get<double>() == passed);
    const double deadline = w.chord_ms + passed;
    check_early_fill_unaimed(w, deadline);
    check_passed_fill_left_out(w);
}

TEST_CASE("schedule: a passed-over fill that needs an early hit has its gem left out and the ready note judged early") {
    // The fill passed over needs the ready note hit 10 ms early
    // (kEarlyFigureMs), and the activation's own fill has time to spare. The
    // engine records the passed fill as shown, so its gem is left out, and
    // the ready note's range ends the margin before that fill's deadline,
    // which is before the chord's time, so it has no aim. Fails if the passed
    // fill's gem is kept, or the ready note is pressed plain, on time or on
    // its range's back edge.
    const ReadyChordSchedule w = ready_chord_schedule(kSpareFigureMs, kEarlyFigureMs);
    REQUIRE(early_fill_needs_timing(kEarlyFigureMs));
    CHECK(w.s["activations"][0]["early_fill"]["needs_early_hit"].get<bool>());
    const double deadline = w.chord_ms + kEarlyFigureMs;
    check_early_fill_unaimed(w, deadline);
    check_passed_fill_left_out(w);
}

TEST_CASE("schedule: with no fill passed over the own fill's figure times the ready note") {
    // Nothing passed over, and the own fill needs the ready note hit 10 ms
    // early: the file's figure is the own fill's, no chord is declined, and
    // the ready note's range ends the margin before that fill's deadline,
    // with no aim. Fails if a chord is declined or the press is timed by
    // anything but that figure.
    const ReadyChordSchedule w = ready_chord_schedule(kEarlyFigureMs);
    const json& act = w.s["activations"][0];
    CHECK(act["skipped_fills"].empty());
    CHECK(act["early_fill"]["e_offset_ms"].get<double>() == kEarlyFigureMs);
    for (const json& row : w.s["chords"]) CHECK_FALSE(row["declined"].get<bool>());
    const double deadline = w.chord_ms + kEarlyFigureMs;
    check_early_fill_unaimed(w, deadline);
}

TEST_CASE("schedule: an early fill with less spare than the margin is pressed by the margin before its deadline") {
    // SP ready 2 ms before the fill's deadline: inside the early-fill window,
    // so the fill is an early fill, with time to spare but less than the
    // margin. Its ready chord is pressed early_fill on every gem, its range
    // kept the margin before the deadline, with no aim because the chord's
    // time is past that range. Fails if the chord gets a plain press, or the
    // press keeps an aim on the chord's time or on the range's back edge.
    constexpr double own = 2.0;  // test input: spare, under the default margin
    const ReadyChordSchedule w = ready_chord_schedule(own);
    REQUIRE(is_e0(own, 0, w.act.e_window_ms));
    REQUIRE_FALSE(early_fill_needs_timing(own));
    REQUIRE(own < schedule::kDefaultMarginMs);
    const double deadline = w.chord_ms + own;
    REQUIRE(deadline < last_judge_ms(w.chord_ms, w.side_ms));  // the deadline ends the band, not the window
    check_early_fill_unaimed(w, deadline);
}

TEST_CASE("schedule: an early fill with more spare than the margin is pressed on time, banded to its deadline") {
    // SP ready 30 ms before the fill's deadline: inside the early-fill
    // window, with more spare than the margin. Its ready chord is pressed
    // early_fill, aimed on the chord's time, which its range holds, and its
    // range still ends the margin before the deadline. Fails if the aim
    // moves, or the range runs to the window's back edge or to the deadline.
    constexpr double own = 30.0;  // test input: spare, over the default margin, under the window
    const ReadyChordSchedule w = ready_chord_schedule(own);
    REQUIRE(is_e0(own, 0, w.act.e_window_ms));
    REQUIRE(own > schedule::kDefaultMarginMs);
    const double deadline = w.chord_ms + own;
    REQUIRE(deadline < last_judge_ms(w.chord_ms, w.side_ms));
    for (const json& p : early_fill_presses(w, deadline)) CHECK(p["aim_ms"].get<double>() == 0.0);
}

TEST_CASE("schedule: a fill outside the early-fill window gets no early_fill press") {
    // SP ready more than the early-fill window before the deadline: not an
    // early fill, so its ready chord is pressed plain. Fails if it gets an
    // early_fill press or the file calls it e_critical.
    const ReadyChordSchedule w = ready_chord_schedule(kSpareFigureMs);
    REQUIRE_FALSE(is_e0(kSpareFigureMs, 0, w.act.e_window_ms));
    const json& ef = w.s["activations"][0]["early_fill"];
    CHECK_FALSE(ef["e_critical"].get<bool>());
    const std::vector<json> on = presses_on(w.s, ready_index(w.s, 0));
    REQUIRE_FALSE(on.empty());
    for (const json& p : on) CHECK(p["rule"].get<std::string>() == "plain");
}

TEST_CASE("schedule: on the corpus a ready chord gets early_fill presses exactly when its fill is an early fill") {
    // For every activation of every corpus path whose schedule builds: its
    // "early_fill" entry is Activation::e_offset (the corpus runs the default
    // fill rule, where the first passed-over fill's figure is the tightest),
    // no figure of a fill it needs is below it, its needs_early_hit is
    // early_fill_needs_timing of it, its e_critical is Activation::
    // is_e_critical, and its ready chord is the chord on its ready tick; and
    // its ready chord's presses are all early_fill when the fill is an early
    // fill and none are when it is not. Fails on an early_fill press on a
    // fill outside the window, or a missed one.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int activations = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>& acts, const PathReplay&,
                                      const json& s) {
        INFO(path);
        const ChordTimes chords = chord_times(song);
        REQUIRE(s["activations"].size() == acts.size());
        for (size_t a = 0; a < acts.size(); ++a) {
            ++activations;
            const Activation& act = *acts[a];
            REQUIRE(act.own_fill_e_offset.has_value());
            const json& ef = s["activations"][a]["early_fill"];
            CHECK(ef["e_offset_ms"].get<double>() == act.e_offset);
            CHECK(*act.own_fill_e_offset >= act.e_offset);
            for (double figure : act.skipped_fill_e_offsets) CHECK(figure >= act.e_offset);
            CHECK(ef["needs_early_hit"].get<bool>() == early_fill_needs_timing(act.e_offset));
            const bool e_fill = act.is_e_critical();
            CHECK(ef["e_critical"].get<bool>() == e_fill);
            const std::optional<int> ready = chords.at(*act.sp_ready_tick());
            if (!ready) {
                CHECK(ef["ready_chord"].is_null());
                continue;
            }
            REQUIRE(ef["ready_chord"].get<int>() == *ready);
            const int index = s["chords"][static_cast<size_t>(*ready)]["index"].get<int>();
            for (const json& p : presses_on(s, index)) {
                if (p["rule"] == "skip_fill") continue;
                CHECK((p["rule"] == "early_fill") == e_fill);
            }
        }
    });
    CHECK(activations > 0);
}

TEST_CASE("schedule: under the 1.0 rule two fills passed over are both left out and the tighter one times the ready note") {
    // The chart "each passed-over fill keeps its own e_offset" in
    // test_fills_and_skips.cpp uses, from the same helper: 120 BPM at 480
    // ticks a beat, a note every 960 ticks, phrases ending at 960 and at
    // kReadyTick, fills ending at 19200 (A), 24960 (B, 3456 ticks long) and
    // 28800 (C), under the 1.0 fill rule, with the path pinned to activate on
    // C. A is passed over with time to spare and B with SP late. The engine
    // records both as shown, so the schedule leaves out both gems, and the
    // ready note must make A, B and C appear: its figure is the smallest of
    // the three engine figures, which is B's or tighter, so it needs the
    // early hit and gets the early_fill press. Every chord is one Red, its
    // own activation note, so each passed fill sends nothing. Fails if B's gem
    // is kept, or the ready note is timed by A's figure (e_offset).
    constexpr int64_t kReadyTick = 18048;
    const Song song = test::make_ch10_fill_song(kReadyTick);
    ScoreGraph graph(song, 4, FillDeadlineRule::Ch10);

    std::vector<int64_t> fill_ticks;
    for (const SongTimestamp& ts : song.sequence)
        if (ts.has_activation()) fill_ticks.push_back(ts.timecode.ticks());
    REQUIRE(fill_ticks.size() == 3);

    const TargetResult pinned = search_target(graph, activation_pins({fill_ticks[2]}));
    REQUIRE(!pinned.paths.empty());
    const Path& path = pinned.paths.front();
    std::vector<const Activation*> acts;
    for (const Activation& a : path.walk_activations()) acts.push_back(&a);
    REQUIRE(acts.size() == 1);
    const Activation& act = *acts.front();
    REQUIRE(act.skipped_fill_ticks == std::vector<int64_t>{fill_ticks[0], fill_ticks[1]});
    REQUIRE(act.skipped_fill_e_offsets.size() == 2);
    // The case's premise, read from the rule's owner: A has time to spare and
    // B needs an early hit.
    REQUIRE_FALSE(early_fill_needs_timing(act.skipped_fill_e_offsets[0]));
    REQUIRE(early_fill_needs_timing(act.skipped_fill_e_offsets[1]));

    const PathReplay pr = replay_stored_path(song, path);
    const json s = schedule::schedule_json(song, acts, pr.result, core::default_rules(), FillDeadlineRule::Ch10,
                                           schedule::kDefaultMarginMs);
    // A and B: declined, with nothing left to send.
    for (size_t k = 0; k < 2; ++k) {
        const json& row = row_at_tick(s, fill_ticks[k]);
        INFO("fill " << k);
        CHECK(row["declined"].get<bool>());
        CHECK(row["kept_gems"].empty());
    }

    // The activation's entry says the same.
    const json& entry = s["activations"][0];
    const json& fills = entry["skipped_fills"];
    REQUIRE(fills.size() == 2);
    CHECK(fills[0]["left_out"].get<bool>());
    CHECK(fills[1]["left_out"].get<bool>());

    // The ready note is timed by the smallest engine figure, at or below B's.
    REQUIRE(act.own_fill_e_offset.has_value());
    const double smallest =
        std::min({act.skipped_fill_e_offsets[0], act.skipped_fill_e_offsets[1], *act.own_fill_e_offset});
    const json& ef = entry["early_fill"];
    CHECK(ef["e_offset_ms"].get<double>() == smallest);
    CHECK(ef["needs_early_hit"].get<bool>());
    CHECK(ef["e_critical"].get<bool>());
    REQUIRE_FALSE(ef["ready_chord"].is_null());
    const int ready = ready_index(s, 0);
    const double deadline = chord_row(s, ready)["ms"].get<double>() + smallest;
    const std::vector<json> on = presses_on(s, ready);
    REQUIRE_FALSE(on.empty());
    for (const json& p : on) {
        CHECK(p["rule"].get<std::string>() == "early_fill");
        check_end_judged_range(s, ef["ready_chord"].get<size_t>(), p, deadline);
    }
}

TEST_CASE("schedule: ends_sp marks the chord where each window's Star Power is over") {
    // On the corpus: the rows marked ends_sp are exactly the chords whose tick
    // is some activation's Activation::window_end_tick(), read from the record.
    // An early squeeze-out is the case where that chord is not the
    // deactivation node, so the sweep must meet at least one.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int early_sqouts = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&,
                                      const std::vector<const Activation*>& acts, const PathReplay& pr,
                                      const json& s) {
        std::set<int64_t> chord_ticks;
        for (const ReplayChord& c : pr.result.chords) chord_ticks.insert(c.tick);
        std::set<int64_t> want;
        for (const Activation* a : acts) {
            const std::optional<int64_t> end = a->window_end_tick();
            if (end && chord_ticks.count(*end) > 0) want.insert(*end);
            if (a->sqout_tick && end == a->sqout_tick && a->deact_tick() != a->sqout_tick)
                ++early_sqouts;
        }
        std::set<int64_t> marked;
        for (const json& row : s["chords"])
            if (row["ends_sp"].get<bool>()) marked.insert(row["tick"].get<int64_t>());
        INFO(path);
        CHECK(marked == want);
    });
    CHECK(early_sqouts > 0);
}

TEST_CASE("schedule: every gem's pad is lane_bit of that gem") {
    // On every corpus path: each chord row's gem at place k is the song
    // chord's Chord::notes(true)[k], and its "pad" is lane_bit of that note,
    // the engine's one answer to which pad a gem is. Fails if the schedule
    // works a pad out of colour and cymbal, or drops the field.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int gems = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>&, const PathReplay&, const json& s) {
        INFO(path);
        for (size_t i = 0; i < s["chords"].size(); ++i) {
            const std::vector<ChordNote> notes = song.sequence[i].chord.notes(true);
            const json& row = s["chords"][i]["gems"];
            REQUIRE(row.size() == notes.size());
            for (size_t k = 0; k < notes.size(); ++k) {
                INFO("chord " << i << " gem " << k);
                REQUIRE(row[k].contains("pad"));
                CHECK(row[k]["pad"].get<uint32_t>() == lane_bit(notes[k]));
                ++gems;
            }
        }
    });
    CHECK(gems > 0);
}

TEST_CASE("schedule: gem order is the activating gem first and a squeeze-out's late gems last") {
    // On every corpus path. An activation chord pressed by a plain-kind rule
    // sends the gem Chord::activation_note names alone in its first press,
    // and its other gems that share that press's band in one press after it.
    // A squeeze-out's late press holds exactly sqout_late_notes under the
    // path's rules, and comes after its inside press. Every other chord's
    // presses after the activating gem share one band and go lower
    // multiplier first, one multiplier each, as the replay paid them
    // (ReplayNote::multiplier, the user's "Only where it matters").
    const std::set<std::string> squeeze_rules{"squeeze_out_inside", "squeeze_out_late", "squeeze_in"};
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int act_chords = 0;
    int late_presses = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>& acts, const PathReplay& pr,
                                      const json& s) {
        INFO(path);
        std::set<int64_t> act_ticks;
        for (const Activation* a : acts) act_ticks.insert(a->timecode.ticks());
        std::map<int, std::vector<const json*>> presses;  // chord -> its presses, in firing order
        // A skip_fill press holds no gem of its chord, so it has no place in
        // the gem order; test_schedule_from_engine.cpp checks it.
        for (const json& p : s["presses"])
            if (p["rule"] != "skip_fill") presses[p["chord"].get<int>()].push_back(&p);
        const std::vector<double> sides = chord_times(song).sides_ms;
        for (const auto& [ci, list] : presses) {
            const size_t i = static_cast<size_t>(ci);
            const Chord& chord = song.sequence[i].chord;
            const std::string first_rule = list.front()->at("rule").get<std::string>();
            INFO("chord " << ci << " " << first_rule);
            // A squeeze-out's late press, timed or needing no timing.
            auto is_late = [](const json* p) {
                return p->at("rule") == "squeeze_out_late" || p->at("rule") == "needs_no_timing_late";
            };
            if (squeeze_rules.count(first_rule) > 0 || std::any_of(list.begin(), list.end(), is_late)) {
                for (size_t k = 0; k < list.size(); ++k) {
                    if (!is_late(list[k])) continue;
                    ++late_presses;
                    CHECK(list[k]->at("gems").get<std::vector<size_t>>() ==
                          sqout_late_notes(chord, cfg.rules.sqout_rule));
                    for (size_t m = k + 1; m < list.size(); ++m) {
                        CHECK(list[m]->at("rule") != "squeeze_out_inside");
                        CHECK(list[m]->at("rule") != "needs_no_timing");
                    }
                }
                continue;
            }
            (void)sides;
            const std::vector<ReplayNote>& gems = pr.result.chords[i].notes;
            size_t start = 0;
            if (act_ticks.count(pr.result.chords[i].tick) > 0) {
                ++act_chords;
                const std::vector<ChordNote> notes = chord.notes(true);
                const ChordNote& top = chord.activation_note();
                const std::vector<size_t> head = list.front()->at("gems").get<std::vector<size_t>>();
                REQUIRE(head.size() == 1);
                CHECK(notes.at(head[0]).colortype == top.colortype);
                start = 1;
            }
            // On an anchor chord only the group whose hit moves the end is
            // pinned: its band starts at the one point the schedule judges
            // the anchor at (its squeeze row's anchor_judge_ms), and its
            // solved range is that point. Each other group
            // is a plain press on its own window, kept after the group it
            // follows, so its range lies inside its window and starts no
            // earlier than that group's; where the two aim at one time, the
            // later goes just after and is listed in presses_at_one_point.
            // Any other chord's groups share one band.
            const auto pinned = std::find_if(list.begin(), list.end(),
                                             [](const json* p) { return p->at("rule") == "anchor"; });
            if (pinned != list.end()) {
                const json& pb = (*pinned)->at("band");
                std::optional<double> judged;
                for (const json& a : s.at("activations"))
                    for (const json& q : a.at("squeezes"))
                        if (q.contains("anchor_judge_ms") && q.at("anchor_chord") == ci && q.at("anchor_judge_ms").is_number())
                            judged = q.at("anchor_judge_ms").get<double>();
                REQUIRE(judged.has_value());
                CHECK(pb.at("from_ms").get<double>() == doctest::Approx(*judged).epsilon(1e-12));
                CHECK((*pinned)->at("earliest_ms") == (*pinned)->at("latest_ms"));
                CHECK(pb.at("from_ms") == (*pinned)->at("earliest_ms"));
            }
            auto by_group = [&](int g) -> const json* {
                for (const json* q : list)
                    if (q->at("group").get<int>() == g) return q;
                return nullptr;
            };
            std::optional<int> last_mult;
            for (size_t k = start; k < list.size(); ++k) {
                const json& p = *list[k];
                INFO("press " << k << " " << p.at("rule").get<std::string>());
                if (pinned == list.end()) {
                    CHECK(p.at("band") == list.front()->at("band"));
                } else if (&p != *pinned) {
                    const json& b = p.at("band");
                    CHECK(b.at("from_ms").get<double>() >= p.at("window_from_ms").get<double>());
                    CHECK(b.at("to_ms").get<double>() <= p.at("window_to_ms").get<double>());
                    CHECK(b.at("from_ms").get<double>() <= b.at("to_ms").get<double>());
                    if (!p.at("follows").is_null()) {
                        const json* before = by_group(p.at("follows").get<int>());
                        REQUIRE(before != nullptr);
                        CHECK(b.at("from_ms").get<double>() >= before->at("band").at("from_ms").get<double>());
                        if (p.at("aim_ms").is_number() && before->at("aim_ms").is_number() &&
                            p.at("aim_ms").get<double>() == before->at("aim_ms").get<double>()) {
                            bool listed = false;
                            for (const json& e : s.at("presses_at_one_point"))
                                listed = listed || (e.at("chord").get<int>() == ci && e.at("group") == p.at("group") &&
                                                    e.at("after_chord").get<int>() == ci &&
                                                    e.at("after_group") == before->at("group"));
                            CHECK(listed);
                        }
                    }
                }
                const std::vector<size_t> held = p.at("gems").get<std::vector<size_t>>();
                REQUIRE_FALSE(held.empty());
                const int m = gems.at(held.front()).multiplier;
                for (size_t g : held) CHECK(gems.at(g).multiplier == m);
                if (last_mult) CHECK(m > *last_mult);
                last_mult = m;
            }
        }
    });
    CHECK(act_chords > 0);
    CHECK(late_presses > 0);
}

TEST_CASE("schedule: no chord is pressed as inside Star Power unless its paid_by says so") {
    // On every corpus path: the presses that judge a chord by a Star Power
    // end so that window pays it ("sp_end") are only on chords whose paid_by,
    // the replay's own answer (paid_by_sp), names a window. Fails if a time
    // test of the schedule's own picks such a chord.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int inside = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>&,
                                      const PathReplay& pr, const json& s) {
        INFO(path);
        for (const json& p : s["presses"]) {
            const std::string rule = p["rule"].get<std::string>();
            if (rule != "sp_end") continue;
            ++inside;
            const size_t i = p["chord"].get<size_t>();
            INFO("chord " << i << " " << rule);
            CHECK_FALSE(pr.result.chords.at(i).paid_by.empty());
        }
    });
    CHECK(inside > 0);
}

TEST_CASE("schedule: each activation carries its two ends from their own accessors and no third") {
    // On every corpus activation: "deact_tick" is Activation::deact_tick(),
    // the node the offsets and press timing measure from, and
    // "window_end_tick" is Activation::window_end_tick(), where Star Power is
    // over as played. No other end value sits on the activation: every other
    // key naming an end is a list or an object (its steps, its ratio). Fails
    // if one question is answered from the other accessor, or a third end
    // comes back.
    const std::set<std::string> ends{"deact_tick", "deact_ms", "window_end_tick", "window_end_ms"};
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int seen = 0;
    int differ = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>& acts, const PathReplay&,
                                      const json& s) {
        INFO(path);
        REQUIRE(s["activations"].size() == acts.size());
        for (size_t a = 0; a < acts.size(); ++a) {
            const json& j = s["activations"][a];
            const Activation& act = *acts[a];
            INFO("activation " << a);
            ++seen;
            const std::optional<int64_t> deact = act.deact_tick();
            const std::optional<int64_t> window_end = act.window_end_tick();
            if (deact) {
                CHECK(j["deact_tick"].get<int64_t>() == *deact);
                CHECK(j["deact_ms"].get<double>() == song.timing().timecode(*deact).ms());
            } else {
                CHECK(j["deact_tick"].is_null());
            }
            if (window_end) {
                CHECK(j["window_end_tick"].get<int64_t>() == *window_end);
                CHECK(j["window_end_ms"].get<double>() == song.timing().timecode(*window_end).ms());
            } else {
                CHECK(j["window_end_tick"].is_null());
            }
            if (deact != window_end) ++differ;
            for (auto it = j.begin(); it != j.end(); ++it) {
                const std::string key = it.key();
                if (key.find("end") == std::string::npos || ends.count(key) > 0) continue;
                INFO(key);
                CHECK((it->is_array() || it->is_object()));
            }
        }
    });
    CHECK(seen > 0);
    // An early squeeze-out is where the two accessors give different ticks,
    // so a key filled from the wrong one shows.
    CHECK(differ > 0);
}

TEST_CASE("schedule: each activation's number is the one a screen shows for its place") {
    // On every corpus activation, "number" is app::activation_number of the
    // activation's place in path order ("index"), so a tool that prints the
    // file's number names the same activation the Paths tab does. Fails if the
    // file writes the place itself, or counts from its own start.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int seen = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>& acts,
                                      const PathReplay&, const json& s) {
        INFO(path);
        REQUIRE(s["activations"].size() == acts.size());
        for (size_t a = 0; a < acts.size(); ++a) {
            const json& j = s["activations"][a];
            INFO("activation " << a);
            ++seen;
            REQUIRE(j["index"].get<size_t>() == a);
            CHECK(j["number"].get<int>() == app::activation_number(a));
        }
    });
    CHECK(seen > 0);
}

TEST_CASE("schedule: each squeeze carries the word its badge says, and the file the squeeze-in's kind") {
    // On every corpus squeeze, "words" is the badge's word for its kind: a
    // squeeze-in reads as the SqueezeIn badge, a squeeze-out as the
    // SqueezeOut badge. The file's squeeze_in_kind is the kind a squeeze-in
    // carries, so a reader tells the two apart by it. Fails if the file
    // writes its own word, or the in and out words swapped.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    const std::string in_kind = SPSqueeze{SqueezeKind::SqIn, 0.0}.type_name();
    int seen = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>& acts,
                                      const PathReplay&, const json& s) {
        INFO(path);
        CHECK(s["squeeze_in_kind"].get<std::string>() == in_kind);
        REQUIRE(s["activations"].size() == acts.size());
        for (size_t a = 0; a < acts.size(); ++a) {
            const json& squeezes = s["activations"][a]["squeezes"];
            REQUIRE(squeezes.size() == acts[a]->sqinouts.size());
            for (size_t k = 0; k < squeezes.size(); ++k) {
                INFO("activation " << a << ", squeeze " << k);
                ++seen;
                const bool is_in = acts[a]->sqinouts[k].kind == SqueezeKind::SqIn;
                CHECK((squeezes[k]["kind"] == s["squeeze_in_kind"]) == is_in);
                CHECK(squeezes[k]["words"].get<std::string>() ==
                      app::badge_word(is_in ? TimingPart::SqueezeIn : TimingPart::SqueezeOut));
            }
        }
    });
    CHECK(seen > 0);
}

TEST_CASE("schedule: no press carries a live re-aim key") {
    // The player plays each press at its aim and re-aims nothing during the
    // run, so no press row carries a read of the end, a read range, a
    // fallback or a same-pad floor time, no chord row lists end reads, and no
    // activation names a chord to read its end after. Checked on every corpus
    // path, Pitch Dark's timed squeezes among them. Fails if any of them
    // comes back.
    const std::vector<std::string> press_keys{"fallback",           "read_range_ms",     "end_read_after",
                                              "judge_after_ms",     "aim_end_ms",        "own_end_ms",
                                              "read_stored_end_ms", "own_stored_end_ms", "conversion",
                                              "conversion_from"};
    int presses = 0;
    auto check = [&](const json& s) {
        for (const json& p : s["presses"]) {
            ++presses;
            for (const std::string& key : press_keys) {
                INFO("chord " << p["chord"].get<int>() << " " << p["rule"].get<std::string>() << " " << key);
                CHECK_FALSE(p.contains(key));
            }
        }
        for (const json& row : s["chords"]) CHECK_FALSE(row.contains("reads"));
        for (const json& a : s["activations"])
            for (const char* key : {"read_end_after", "read_end_after_tick"}) CHECK_FALSE(a.contains(key));
    };
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>&,
                                      const PathReplay&, const json& s) {
        INFO(path);
        check(s);
    });
    CHECK(presses > 0);
}

TEST_CASE("schedule: the window constants are written") {
    // The constants the file writes are the game's window edges and formula
    // constants, core/note_window.h's, and nothing of the schedule's own.
    const Song song = plain_song({0, 768});
    const ReplayResult r = replay_path(song, {});
    const json s = schedule::schedule_json(song, {}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    const json& c = s["constants"];
    CHECK(c["window_front_ms"].get<double>() == kWindowFrontMs);
    CHECK(c["window_back_ms"].get<double>() == kWindowBackMs);
    CHECK(c["formula_linear"].get<double>() == kFormulaLinear);
    CHECK(c["formula_square"].get<double>() == kFormulaSquare);
    CHECK(c["formula_scale"].get<double>() == kFormulaScale);
    CHECK(c["formula_offset_ms"].get<double>() == kFormulaOffsetMs);
    CHECK(c.size() == 6);
}

TEST_CASE("schedule: the constants hold no frame, judge delay, lead, lag, gap or margin") {
    // Past the squeeze margin, the caller's argument written as "margin_ms"
    // outside "constants", the schedule keeps no millisecond value of its
    // own: the frame length and the judge delay are the player's, from the
    // frame step it measures, and every press time is worked out from a
    // chord's time, its window or a Star Power end. Fails if any of these
    // keys comes back.
    const Song song = plain_song({0, 768});
    const ReplayResult r = replay_path(song, {});
    const json c = schedule::schedule_json(song, {}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs)["constants"];
    for (const char* key : {"frame_ms", "judge_early_ms", "sp_out_lag_ms", "room_margin_ms", "press_lead_ms",
                            "sp_end_lead_ms", "chord_order_gap_ms", "judge_late_ms"}) {
        INFO(key);
        CHECK_FALSE(c.contains(key));
    }
}

TEST_CASE("schedule: a plain press is judged at its chord's own time, banded by its window") {
    // A plain press's judge target is its chord's time (aim 0), and its band
    // is its solved range inside the chord's whole window: from the file's
    // margin past its real limits (the window's front edge, or a later
    // front of an earlier chord) to last_judge_ms, since a window's own back
    // edge takes no margin. Both edges are inside. No row holds a send time.
    // Fails if the front is not the margin past its latest limit, if the back
    // is cut short of the window's back edge, or if the aim leaves the
    // chord's time, which the range holds.
    const Song song = plain_song({0, 768, 960});
    const ReplayResult r = replay_path(song, {});
    const json s = schedule::schedule_json(song, {}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    REQUIRE(s["presses"].size() == song.sequence.size());
    for (const json& p : s["presses"]) {
        const size_t place = p["chord"].get<size_t>();
        const json& row = s["chords"][place];
        const double ms = row["ms"].get<double>();
        const double side = row["side_ms"].get<double>();
        CHECK(p["rule"].get<std::string>() == "plain");
        CHECK(p["aim_ms"].get<double>() == 0.0);
        CHECK(file_keeps_margin(s, place, p["band"]["from_ms"].get<double>()));
        CHECK(p["band"]["to_ms"].get<double>() == doctest::Approx(ms + side));
        CHECK_FALSE(p["band"]["from_strict"].get<bool>());
        CHECK(p["window_from_ms"].get<double>() == doctest::Approx(ms - side));
        CHECK(p["window_to_ms"].get<double>() == doctest::Approx(ms + side));
        CHECK(p["room_ms"].get<double>() == doctest::Approx(side));
        CHECK_FALSE(p.contains("last_send_ms"));
        CHECK_FALSE(p.contains("after_ms"));
    }
}

TEST_CASE("schedule: sides come from the whole chart") {
    // Each chord's side is core::chord_sides_ms over the whole chord list the
    // file writes, never a pruned one. The floor is the side between two
    // neighbours whose half-gaps both sit on the window's front edge, the cap
    // the side between two on its back edge.
    const double floor_side = window_side_ms(2 * kWindowFrontMs, 2 * kWindowFrontMs);
    const double cap_side = window_side_ms(2 * kWindowBackMs, 2 * kWindowBackMs);
    const auto middle_side = [](const Song& song) {
        const ReplayResult r = replay_path(song, {});
        const json s = schedule::schedule_json(song, {}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
        REQUIRE(s["chords"].size() == 3);
        std::vector<double> ms;
        for (const json& row : s["chords"]) ms.push_back(row["ms"].get<double>());
        const double side = s["chords"][1]["side_ms"].get<double>();
        CHECK(side == doctest::Approx(chord_sides_ms(ms)[1]));
        return side;
    };
    // Chords 20 ticks (52.08 ms) apart: both half-gaps clamp to the front.
    CHECK(middle_side(plain_song({0, 20, 40})) == doctest::Approx(floor_side));
    // Chords 917 ticks (2,388 ms) and 2,999 ticks (7,810 ms) either side:
    // both half-gaps clamp to the back.
    CHECK(middle_side(plain_song({0, 917, 917 + 2999})) == doctest::Approx(cap_side));
    // A chord's own gems are not each other's neighbours (TM-51): a
    // two-gem chord between far neighbours still gets the cap.
    Song two_gems = plain_song({0, 917, 917 + 2999});
    two_gems.sequence[1].chord.add_note(NoteColor::Kick);
    CHECK(middle_side(two_gems) == doctest::Approx(cap_side));
}

TEST_CASE("schedule: a missing --path refuses by name") {
    // hydra_replay schedule reads its path from the file its --path flag
    // names (cmd_schedule, tools/replay.cpp): no file named is refused with
    // one line naming that flag, and a real dump file named is not.
    const std::optional<std::string> r = schedule::path_flag_refusal("");
    REQUIRE(r.has_value());
    CHECK(r->find("--path") != std::string::npos);
    CHECK(r->find('\n') == std::string::npos);  // main prints it as one "error:" line
    CHECK_FALSE(schedule::path_flag_refusal(corpus::testdata_root() + "/replay/window_map-dump.json").has_value());
}

TEST_CASE("schedule: a chart with no path refuses by name") {
    // A real dump (hydra_replay dump of the Window Map chart) holds a
    // path, so it plans. The same dump with its paths taken out is refused
    // in one line that names the file it was read from.
    const std::string file = corpus::testdata_root() + "/replay/window_map-dump.json";
    json doc = corpus::load_json(file);
    REQUIRE(!doc["paths"].empty());
    CHECK_FALSE(schedule::no_path_refusal(doc, file).has_value());
    doc["paths"] = json::array();
    const std::optional<std::string> r = schedule::no_path_refusal(doc, file);
    REQUIRE(r.has_value());
    CHECK(r->find(file) != std::string::npos);
    CHECK(r->find('\n') == std::string::npos);
    doc.erase("paths");
    CHECK(schedule::no_path_refusal(doc, file).has_value());
}

TEST_CASE("schedule: nothing under src/ reads the schedule") {
    // No file under src/ includes the tool's header or names its constants,
    // so no Hydra screen reads the player's numbers.
    bool saw_model_h = false;
    std::string first_hit;
    sourcetree::for_each_source_file([&](const fs::path& path, const std::string& rel) {
        if (rel.rfind("src/", 0) != 0) return;
        if (rel == "src/core/model.h") saw_model_h = true;
        std::ifstream in(path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        for (const char* name : {"replay_schedule.h", "schedule_for_windows", "band_json"})
            if (text.find(name) != std::string::npos && first_hit.empty())
                first_hit = rel + " names " + name;
    });
    // The walk reached src/core, where the screens' own window constants live;
    // a walk that never got there would find no hit and prove nothing.
    CHECK(saw_model_h);
    CHECK_MESSAGE(first_hit.empty(), first_hit);
}

// ---- TC2: the aims and rooms -------------------------------------------------

namespace {

// A squeeze-out's geometry from the plan's table (design point 6): the two
// sides, the gap from the squeeze chord to the end, and the early ratio. The
// late ratio is one no squeeze-out reads, so reading the wrong side shows.
schedule::SqueezeGeometry sqout(double anchor_side, double squeeze_ms, double squeeze_side, double end_ms,
                                double early_ratio) {
    schedule::SqueezeGeometry g;
    g.anchor_press = Press::Early;  // a timed squeeze-out's anchor
    g.anchor_chord = 1;
    g.anchor_side_ms = anchor_side;
    g.squeeze_chord = 2;
    g.squeeze_ms = squeeze_ms;
    g.squeeze_side_ms = squeeze_side;
    g.end_ms = end_ms;
    g.ratio = TransferScale{early_ratio, 2.0};
    return g;
}

// The presses of chord `chord` the schedule `s` writes under `rule`.
std::vector<json> presses_of(const json& s, int chord, const std::string& rule) {
    std::vector<json> out;
    for (const json& p : s["presses"])
        if (p["chord"].get<int>() == chord && p["rule"] == rule) out.push_back(p);
    return out;
}

// The places of chord row `row`'s gems whose colour is not `chord`'s
// activation note (Chord::activation_note): the gems a skipped fill keeps,
// read by colour from the row the schedule writes.
std::vector<size_t> places_but_activation_note(const json& row, const Chord& chord) {
    const std::string top = color_str(chord.activation_note().colortype);
    std::vector<size_t> out;
    for (size_t k = 0; k < row["gems"].size(); ++k)
        if (row["gems"][k]["color"].get<std::string>() != top) out.push_back(k);
    return out;
}

// The equal-room split's rule on one squeeze's two presses `s`, worked from
// geometry `g`: the anchor goes the way its press says by the equal-room
// lead, its room is press_room_ms of its aim, the squeeze press's room is
// press_room_ms at the end it must clear, the two rooms are equal, the
// squeeze press's band runs from that end (a squeeze-out's late gem, strict,
// up to the window's back edge) or to it (a squeeze-in, from the window's
// front edge), its aim is the band's middle, and that end moves the way the
// anchor goes.
void check_equal_room_split(const schedule::SqueezeGeometry& g, const schedule::SqueezeSplit& s) {
    const bool early = g.anchor_press == Press::Early;
    const double lead = schedule::equal_room_lead_ms(g);
    CHECK(s.anchor_aim_ms == doctest::Approx(early ? -lead : lead));
    CHECK(s.anchor_room_ms == doctest::Approx(schedule::press_room_ms(s.anchor_aim_ms, g.anchor_side_ms)));
    CHECK(s.squeeze_room_ms ==
          doctest::Approx(schedule::press_room_ms(s.aim_end_ms - g.squeeze_ms, g.squeeze_side_ms)));
    CHECK(s.anchor_room_ms == doctest::Approx(s.squeeze_room_ms));
    CHECK(s.aim_end_ms == s.planned_end_ms);
    if (early) {
        CHECK(s.squeeze_band.from_ms == s.aim_end_ms);
        CHECK(s.squeeze_band.from_strict);
        CHECK(s.squeeze_band.to_ms == schedule::last_judge_ms(g.squeeze_ms, g.squeeze_side_ms));
        CHECK(s.planned_end_ms < g.end_ms);
    } else {
        CHECK(s.squeeze_band.from_ms == schedule::first_judge_ms(g.squeeze_ms, g.squeeze_side_ms));
        CHECK_FALSE(s.squeeze_band.from_strict);
        CHECK(s.squeeze_band.to_ms == s.aim_end_ms);
        CHECK(s.planned_end_ms > g.end_ms);
    }
    CHECK(g.squeeze_ms + s.squeeze_aim_ms == doctest::Approx(band_middle_ms(s.squeeze_band)));
    CHECK(g.squeeze_ms + s.squeeze_aim_ms - s.squeeze_band.from_ms ==
          doctest::Approx(s.squeeze_band.to_ms - (g.squeeze_ms + s.squeeze_aim_ms)));
}

// Freak's overfill shape on a hand-built chart (120 BPM, 2.604 ms a tick):
// Red chords at ticks 0, 768, 1536, 2304, 3072 and 3840; the activation on
// chord 1, the cap clamping on chord 2's phrase, and chord 4 (Red and Kick)
// squeezed out of the final end at tick 3082, 26.04 ms after it. Every chord
// is 2,000 ms from its neighbours, so every side is the cap.
struct Overfill {
    Song song;
    Activation act;
};
Overfill overfill() {
    Overfill o{plain_song({0, 768, 1536, 2304, 3072, 3840}), Activation{}};
    o.song.sequence[4].chord.add_note(NoteColor::Kick);
    o.act.timecode = o.song.timecode(768);
    o.act.bank_rise_ticks = {0, 768};  // two bars, so the ready point is known
    o.act.e_offset = kSpareFigureMs;
    o.act.sp_end_steps = {{768, 3000, SpEndKind::Activation}, {1536, 3082, SpEndKind::Clamped}};
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = -26.04;
    o.act.sqinouts.push_back(out);
    o.act.sqout_tick = 3072;
    o.act.transfer_post = TransferScale{1.0, 1.0};
    return o;
}

}  // namespace

TEST_CASE("schedule: the equal-room split on Freak's clamped squeeze") {
    // A squeeze-out whose anchor side is narrower than the squeeze chord's
    // side: the split keeps the rule (check_equal_room_split), the anchor
    // goes early, and both presses keep room inside their windows.
    const schedule::SqueezeGeometry g = sqout(48.15, 60545.26, 53.59, 60573.35, 1.0);
    const schedule::SqueezeSplit s = schedule::split_squeeze(g);
    check_equal_room_split(g, s);
    CHECK(s.anchor_aim_ms < 0.0);
    CHECK(s.squeeze_room_ms > 0.0);
    // The lead reads the anchor's side: a wider anchor side takes a longer
    // lead, so the anchor keeps the extra room and gives part of it over.
    const schedule::SqueezeSplit wider = schedule::split_squeeze(sqout(85.72, 60545.26, 53.59, 60573.35, 1.0));
    CHECK(wider.anchor_aim_ms < s.anchor_aim_ms);

    // The whole file on the overfill shape: the lead goes on chord 2, the
    // chord the clamp anchors the end on, never on the activation's chord 1.
    const Overfill o = overfill();
    const ReplayResult r = replay_path(o.song, {});
    const json sch = schedule::schedule_json(o.song, {&o.act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    const std::vector<json> anchor = presses_of(sch, 2, "anchor");
    REQUIRE(anchor.size() == 1);
    CHECK(anchor[0]["aim_ms"].get<double>() < 0.0);
    CHECK(presses_of(sch, 1, "anchor").empty());
    REQUIRE(presses_of(sch, 1, "plain").size() == 1);
    CHECK(presses_of(sch, 1, "plain")[0]["aim_ms"].get<double>() == 0.0);
    // The clamped end (tick 3082) moves earlier with chord 2's early lead,
    // where the squeeze's split plans it.
    const json& q = sch["activations"][0]["squeezes"][0];
    CHECK(q["planned_end_ms"].get<double>() < o.song.timecode(o.act.sp_end_steps.back().end_tick).ms());
    // The squeeze-out chord: the late gem (place 0) is banded after the end
    // the split plans, timed from activation 0's end.
    const std::vector<json> late = presses_of(sch, 4, "squeeze_out_late");
    REQUIRE(late.size() == 1);
    CHECK(late[0]["gems"].get<std::vector<size_t>>() == std::vector<size_t>{0});
    // Its band is its solved range: after the planned end, the margin past
    // the end its anchor gives landing the margin late (end_at_lead_ms).
    const double m = sch["margin_ms"].get<double>();
    const double late_end = end_at_lead_ms(*o.act.squeeze_anchor_tick(0), *o.act.squeeze_end_tick(0), Press::Late,
                                           anchor[0]["aim_ms"].get<double>() + m, o.song.timing());
    CHECK(late[0]["band"]["from_ms"].get<double>() > q["aim_end_ms"].get<double>());
    CHECK(file_keeps_margin(sch, 4, late[0]["band"]["from_ms"].get<double>(), late_end));
    CHECK(late[0]["timed_from_end"].get<size_t>() == 0);
    CHECK(q["anchor_room_ms"].get<double>() == doctest::Approx(q["squeeze_room_ms"].get<double>()));
    // Feasible is Hydra's safe sum for this squeeze.
    const std::optional<WindowEnds> ends = squeeze_window_ends(o.act, 0, chord_times(o.song), &o.song.timing(), core::default_rules().sqout_rule);
    REQUIRE(ends.has_value());
    CHECK(q["safe_ms"].get<double>() == ends->safe_ms);
    CHECK(q["feasible"].get<bool>() == !ends->is_short());
}

TEST_CASE("schedule: feasible is Hydra's safe sum, short below zero") {
    // Squeeze-outs on the overfill shape whose safe sums run from positive to
    // below zero. The test moves the squeezed chord against its end and reads
    // each sum from squeeze_window_ends; it works out no sum of its own. A
    // feasible squeeze never stops as not feasible, and when the schedule
    // writes a file its "feasible" is true and its "safe_ms" is the row's. A
    // small feasible sum may instead stop on the margin (the margin stop
    // tests in test_schedule_from_engine.cpp cover that stop). The first
    // short one stops the schedule, and the stop names its chord, its anchor
    // and the row's sum.
    //
    // The overfill chart itself (overfill) is a feasible squeeze the
    // schedule writes, so the feasible case is checked there whatever the
    // walk meets.
    {
        const Overfill o = overfill();
        const std::optional<WindowEnds> ends =
            squeeze_window_ends(o.act, 0, chord_times(o.song), &o.song.timing(), core::default_rules().sqout_rule);
        REQUIRE(ends.has_value());
        REQUIRE_FALSE(ends->is_short());
        const json sch = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), core::default_rules(),
                                                 kTestFillRule, schedule::kDefaultMarginMs);
        const json& q = sch["activations"][0]["squeezes"][0];
        CHECK(q["feasible"].get<bool>());
        CHECK(q["safe_ms"].get<double>() == ends->safe_ms);
        CHECK(q.contains("anchor_room_ms"));
    }
    bool saw_short = false;
    // The walk starts one tick before the end (tick 3082), where the sum is
    // widest, and moves the chord away from the end, so the sum falls through
    // every value down past zero.
    const int64_t end_tick = 3082;
    for (int64_t chord_tick = end_tick - 1; chord_tick >= 2310; --chord_tick) {
        Overfill o{plain_song({0, 768, 1536, 2304, chord_tick, 3840}), Activation{}};
        o.song.sequence[4].chord.add_note(NoteColor::Kick);
        o.act.timecode = o.song.timecode(768);
        o.act.bank_rise_ticks = {0, 768};
        o.act.e_offset = kSpareFigureMs;
        o.act.sp_end_steps = {{768, 3000, SpEndKind::Activation}, {1536, end_tick, SpEndKind::Clamped}};
        SPSqueeze out{};
        out.kind = SqueezeKind::SqOut;
        out.offset_ms = offset_from_sp_end(o.song.timecode(chord_tick).ms(), o.song.timecode(end_tick).ms());
        o.act.sqinouts.push_back(out);
        o.act.sqout_tick = chord_tick;
        o.act.transfer_post = TransferScale{1.0, 1.0};
        // A squeeze that needs no timing has no split to time, so it is no
        // case for this check.
        if (o.act.sqinouts[0].needs_no_timing()) continue;
        const std::optional<WindowEnds> ends = squeeze_window_ends(o.act, 0, chord_times(o.song), &o.song.timing(), core::default_rules().sqout_rule);
        if (!ends) continue;
        INFO("chord tick " << chord_tick << " safe " << ends->safe_ms);
        json sch;
        const std::string stop = thrown_by([&] {
            sch = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
        });
        INFO(stop);
        if (!ends->is_short()) {
            // A shape the schedule stops on for another reason writes no
            // file, so it is no case for this check; the stop tests further
            // down cover those stops. It is never the not-feasible stop.
            CHECK(stop.find("not feasible") == std::string::npos);
            if (!stop.empty()) continue;
            const json& q = sch["activations"][0]["squeezes"][0];
            CHECK(q["feasible"].get<bool>());
            CHECK(q["safe_ms"].get<double>() == ends->safe_ms);
            CHECK(q.contains("anchor_room_ms"));
            continue;
        }
        REQUIRE_FALSE(stop.empty());
        CHECK(stop.find("chord 4 is the activation at tick 768's squeeze 0") != std::string::npos);
        CHECK(stop.find("anchor chord 2") != std::string::npos);
        CHECK(stop.find("Hydra marks it not feasible") != std::string::npos);
        CHECK(stop.find("its safe sum is " + std::to_string(ends->safe_ms) + " ms") != std::string::npos);
        saw_short = true;
        break;
    }
    CHECK(saw_short);
}

TEST_CASE("schedule: the equal-room split holds on far squeeze-outs with uneven sides and ratios") {
    // Four squeeze-outs 84 to 110 ms inside their end, each with a wider
    // anchor side than squeeze side and an early ratio at or above 1: the
    // split keeps its rule on each (check_equal_room_split), and the rooms
    // it leaves are inside both windows.
    struct Shape {
        double anchor_side, squeeze_side, gap, ratio;
    };
    const Shape shapes[] = {
        {73.76, 53.59, 84.27, 1.0},
        {75.93, 61.47, 99.04, 1.0284},
        {76.49, 61.94, 100.00, 1.0045},
        {78.75, 66.34, 109.25, 1.0133},
    };
    for (const Shape& shape : shapes) {
        INFO("gap " << shape.gap << " ratio " << shape.ratio);
        const double end = 100000.0;
        const schedule::SqueezeGeometry g =
            sqout(shape.anchor_side, end - shape.gap, shape.squeeze_side, end, shape.ratio);
        const schedule::SqueezeSplit s = schedule::split_squeeze(g);
        check_equal_room_split(g, s);
        CHECK(s.anchor_aim_ms < 0.0);
        CHECK(s.anchor_room_ms > 0.0);
    }
}

namespace {

// A squeeze-in whose chord 4 (tick 3072) already sits inside the end it
// squeezes in against, the activation's first end at `end_tick`: its offset
// is the chord's distance from that end, so it needs no timing. `schedule`
// is the file at the default margin, and `end_ms` that end's time.
struct UntimedSqueezeIn {
    Song song;
    json schedule;
    double end_ms = 0.0;
    double chord_ms = 0.0;
};
UntimedSqueezeIn untimed_squeeze_in(int64_t end_tick) {
    UntimedSqueezeIn u{plain_song({0, 768, 1536, 2304, 3072, 3840}), json{}, 0.0, 0.0};
    Activation act;
    act.timecode = u.song.timecode(768);
    act.bank_rise_ticks = {0, 768};  // two bars stored, so its meter was ready (Activation::sp_ready_tick)
    act.e_offset = kSpareFigureMs;
    act.sp_end_steps = {{768, end_tick, SpEndKind::Activation}, {3072, 3900, SpEndKind::SqIn}};
    SPSqueeze in{};
    in.kind = SqueezeKind::SqIn;
    in.offset_ms = offset_from_sp_end(u.song.timecode(3072).ms(), u.song.timecode(end_tick).ms());
    REQUIRE(in.needs_no_timing());
    in.transfer = TransferScale{1.0, 1.0};
    act.sqinouts.push_back(in);
    act.transfer_post = TransferScale{1.0, 1.0};
    u.schedule = schedule::schedule_json(u.song, {&act}, replay_path(u.song, {}), core::default_rules(),
                                         kTestFillRule, schedule::kDefaultMarginMs);
    const json& q = u.schedule["activations"][0]["squeezes"][0];
    CHECK(q["needs_no_timing"].get<bool>());
    CHECK(q["feasible"].get<bool>());
    u.end_ms = q["end_ms"].get<double>();
    u.chord_ms = u.schedule["chords"][4]["ms"].get<double>();
    CHECK(presses_of(u.schedule, 1, "anchor").empty());  // no lead on the activation
    return u;
}

}  // namespace

TEST_CASE("schedule: a squeeze-in that needs no timing is judged by its own end") {
    // Its press's range runs from the margin past its real limits to the
    // margin before the end it squeezes in against (check_end_judged_range),
    // and it is aimed at its chord's time when that is the margin or more
    // before the end. Fails if the range reaches the end itself or the
    // window's front edge, or if the aim leaves a chord time the range holds.
    {
        // Tick 3080, 8 ticks after the chord: inside its window, and more
        // than the margin after its time.
        const UntimedSqueezeIn u = untimed_squeeze_in(3080);
        const std::vector<json> p = presses_of(u.schedule, 4, "needs_no_timing");
        REQUIRE(p.size() == 1);
        REQUIRE(u.end_ms - u.chord_ms >= u.schedule["margin_ms"].get<double>());
        check_end_judged_range(u.schedule, 4, p[0], u.end_ms);
        CHECK(p[0]["aim_ms"].get<double>() == 0.0);
        CHECK(p[0]["timed_from_end"].get<size_t>() == 0);
    }
    {
        // Tick 3073, one tick after the chord: less than the margin after
        // its time, so the chord's time is past its range and the press has
        // no aim; it goes on the first read inside that range.
        const UntimedSqueezeIn u = untimed_squeeze_in(3073);
        const double margin = u.schedule["margin_ms"].get<double>();
        const std::vector<json> p = presses_of(u.schedule, 4, "needs_no_timing");
        REQUIRE(p.size() == 1);
        REQUIRE(u.end_ms - u.chord_ms < margin);
        check_end_judged_range(u.schedule, 4, p[0], u.end_ms);
        CHECK(p[0]["aim_ms"].is_null());
    }
    {
        // Tick 3104, 32 ticks after the chord: the band is the solved range
        // inside end_band at that end, kept the margin before the end when
        // the end comes before the window's back edge, and the press stays on
        // its chord's time.
        const UntimedSqueezeIn u = untimed_squeeze_in(3104);
        const std::vector<json> p = presses_of(u.schedule, 4, "needs_no_timing");
        REQUIRE(p.size() == 1);
        const double side = u.schedule["chords"][4]["side_ms"].get<double>();
        const schedule::Band owner = schedule::end_band(u.chord_ms, side, u.end_ms);
        const double margin = u.schedule["margin_ms"].get<double>();
        CHECK(p[0]["band"]["to_ms"].get<double>() ==
              (owner.to_ms < p[0]["window_to_ms"].get<double>() ? owner.to_ms - margin : owner.to_ms));
        CHECK(p[0]["aim_ms"].get<double>() == 0.0);
        CHECK_FALSE(p[0].contains("fallback"));
    }
}

namespace {

// A squeeze-out whose chord 4 (tick 3072) is already past the end it
// squeezes out against, the activation's one end at `end_tick`, so it needs
// no timing. Its anchor is the activation, chord 1 at tick 768, pressed on
// time. `schedule` is the file at the default margin.
json untimed_squeeze_out(const Song& song, int64_t end_tick) {
    Activation act;
    act.timecode = song.timecode(768);
    act.bank_rise_ticks = {0, 768};  // two bars stored, so its meter was ready (Activation::sp_ready_tick)
    act.e_offset = kSpareFigureMs;
    act.sp_end_steps = {{768, end_tick, SpEndKind::Activation}};
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = offset_from_sp_end(song.timecode(3072).ms(), song.timecode(end_tick).ms());
    REQUIRE(out.needs_no_timing());
    act.sqinouts.push_back(out);
    act.sqout_tick = 3072;
    act.transfer_post = TransferScale{1.0, 1.0};
    const json s = schedule::schedule_json(song, {&act}, replay_path(song, {}), core::default_rules(),
                                           kTestFillRule, schedule::kDefaultMarginMs);
    CHECK(s["activations"][0]["squeezes"][0]["needs_no_timing"].get<bool>());
    CHECK(presses_of(s, 1, "anchor").empty());  // no lead on the activation
    return s;
}

}  // namespace

TEST_CASE("schedule: a squeeze-out that needs no timing keeps the margin past the end its anchor gives late") {
    // Its late gem (sqout_late_notes, the chord's one gem) is banded after
    // its end (late_gem_band). An anchor lands at or after its aim, so the
    // gem must be judged the margin past the end the anchor gives landing the
    // margin late (end_at_lead_ms from the activation's tick). On time stays
    // when it already does that; otherwise the press moves to it.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    const double margin = schedule::kDefaultMarginMs;
    const double chord_ms = song.timecode(3072).ms();
    {
        // Tick 3071, one tick before the chord: on time is not the margin
        // past the late end, so the press moves there.
        const json s = untimed_squeeze_out(song, 3071);
        const double late_end = end_at_lead_ms(768, 3071, Press::Late, margin, song.timing());
        REQUIRE(chord_ms - late_end < margin);
        const std::vector<json> p = presses_of(s, 4, "needs_no_timing_late");
        REQUIRE(p.size() == 1);
        // Its written range starts the margin past that end, its first
        // point, and that front is itself a point it may be judged at, so it
        // is not strict. Its back is its window's back edge, which takes no
        // margin. Fails if the range starts on the end itself, or at the end
        // with the anchor on time, or is cut short of its window's back edge.
        CHECK(p[0]["band"]["from_ms"].get<double>() == doctest::Approx(late_end + margin));
        CHECK_FALSE(p[0]["band"]["from_strict"].get<bool>());
        CHECK(p[0]["earliest_ms"].get<double>() == p[0]["band"]["from_ms"].get<double>());
        CHECK(p[0]["band"]["to_ms"].get<double>() == p[0]["window_to_ms"].get<double>());
        REQUIRE_FALSE(p[0]["aim_ms"].is_null());
        CHECK(chord_ms + p[0]["aim_ms"].get<double>() == doctest::Approx(late_end + margin));
    }
    {
        // Tick 3060, 12 ticks before the chord: on time is already the margin
        // past the late end, so the press stays on time.
        const json s = untimed_squeeze_out(song, 3060);
        const double late_end = end_at_lead_ms(768, 3060, Press::Late, margin, song.timing());
        REQUIRE(chord_ms - late_end >= margin);
        const std::vector<json> p = presses_of(s, 4, "needs_no_timing_late");
        REQUIRE(p.size() == 1);
        CHECK(p[0]["aim_ms"].get<double>() == 0.0);
    }
}

TEST_CASE("schedule: a squeeze-out that needs no timing presses its inside gems on time over their whole window") {
    // Chord 4 is Red and Yellow, so the default rule pays one gem outside
    // (sqout_late_notes) and the other inside. The squeeze-out sits past its
    // end, so its inside gem is not judged by that end: it keeps its whole
    // window (window_band) less only the margin past its real limits at the
    // front, runs to the window's back edge, is aimed on time and names no
    // activation it is timed from. Fails if the inside gem is banded by the
    // end before its chord, which puts its band's back edge before the chord
    // and moves its aim early, or if its back edge takes a margin.
    Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    song.sequence[4].chord.add_note(NoteColor::Yellow);
    const json s = untimed_squeeze_out(song, 3071);
    const std::vector<size_t> late_gems = sqout_late_notes(song.sequence[4].chord, core::default_rules().sqout_rule);
    REQUIRE(late_gems.size() == 1);
    const std::vector<json> inside = presses_of(s, 4, "needs_no_timing");
    REQUIRE(inside.size() == 1);
    const std::vector<size_t> gems = inside[0]["gems"].get<std::vector<size_t>>();
    REQUIRE(gems.size() == 1);
    CHECK(gems[0] != late_gems[0]);
    const double chord_ms = song.timecode(3072).ms();
    REQUIRE(song.timecode(3071).ms() < chord_ms);  // the end comes before the chord
    CHECK(file_keeps_margin(s, 4, inside[0]["band"]["from_ms"].get<double>()));
    CHECK(inside[0]["band"]["to_ms"].get<double>() == inside[0]["window_to_ms"].get<double>());
    CHECK(inside[0]["band"]["to_ms"].get<double>() > chord_ms);
    CHECK(inside[0]["aim_ms"].get<double>() == 0.0);
    CHECK(inside[0]["timed_from_end"].is_null());
    // The late gem keeps its own press after the end.
    CHECK(presses_of(s, 4, "needs_no_timing_late").size() == 1);
}

TEST_CASE("schedule: a squeeze-in that needs no timing is banded by its end at its led anchor's aim") {
    // One activation at tick 768 with two squeezes on one anchor, the
    // activation's chord 1: a squeeze-in on chord 4 (tick 3072) inside its
    // first end at tick 3080, so it needs no timing, and a timed squeeze-out
    // on chord 5 (tick 3840) just before its final end at tick 3850. The
    // squeeze-out leads the anchor early, which moves the first end earlier
    // too, so the squeeze-in's press is judged by the end at that aim
    // (end_at_lead_ms), not by the end with the anchor on time, and keeps
    // the margin before it.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    Activation act;
    act.timecode = song.timecode(768);
    act.bank_rise_ticks = {0, 768};
    act.e_offset = kSpareFigureMs;
    act.sp_end_steps = {{768, 3080, SpEndKind::Activation}, {3072, 3850, SpEndKind::SqIn}};
    SPSqueeze in{};
    in.kind = SqueezeKind::SqIn;
    in.offset_ms = offset_from_sp_end(song.timecode(3072).ms(), song.timecode(3080).ms());
    REQUIRE(in.needs_no_timing());
    in.transfer = TransferScale{1.0, 1.0};
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = offset_from_sp_end(song.timecode(3840).ms(), song.timecode(3850).ms());
    REQUIRE_FALSE(out.needs_no_timing());
    act.sqinouts = {in, out};
    act.sqout_tick = 3840;
    act.transfer_post = TransferScale{1.0, 1.0};
    const json s = schedule::schedule_json(song, {&act}, replay_path(song, {}), core::default_rules(),
                                           kTestFillRule, schedule::kDefaultMarginMs);
    const json& led = s["activations"][0]["squeezes"][1];
    REQUIRE(led.contains("anchor_aim_ms"));
    const double anchor_aim = led["anchor_aim_ms"].get<double>();
    REQUIRE(anchor_aim < 0.0);  // the anchor is led early
    const std::vector<json> anchor = presses_of(s, 1, "anchor");
    REQUIRE(anchor.size() == 1);
    // The press row's aim is its judge time less its chord's time, so it
    // matches the split's aim to rounding only.
    CHECK(anchor[0]["aim_ms"].get<double>() == doctest::Approx(anchor_aim));
    const double end_at_aim = end_at_lead_ms(768, 3080, Press::Late, anchor_aim, song.timing());
    const double stored_end = s["activations"][0]["squeezes"][0]["end_ms"].get<double>();
    REQUIRE(end_at_aim < stored_end);
    const std::vector<json> p = presses_of(s, 4, "needs_no_timing");
    REQUIRE(p.size() == 1);
    // Its range keeps the margin before that end and past its real limits.
    // Fails if its back is the end with the anchor on time, or the end itself.
    // The end at the aim matches the schedule's to rounding only, as the aim
    // does above.
    REQUIRE(end_at_aim < p[0]["window_to_ms"].get<double>());
    CHECK(file_keeps_margin(s, 4, p[0]["band"]["from_ms"].get<double>()));
    CHECK(p[0]["band"]["to_ms"].get<double>() == doctest::Approx(end_at_aim - s["margin_ms"].get<double>()));
}

TEST_CASE("schedule: a squeeze the game cannot make is not feasible") {
    // A 200 ms gap against two 53.59 ms sides: both rooms negative, and that
    // is a feasibility, not a stop. Whether the file calls it feasible is
    // the safe-sum test's ("feasible is Hydra's safe sum").
    const schedule::SqueezeGeometry too_wide = sqout(53.59, 1000.0, 53.59, 1200.0, 1.0);
    const schedule::SqueezeSplit s = schedule::split_squeeze(too_wide);
    CHECK(s.anchor_room_ms < 0.0);
    CHECK(s.squeeze_room_ms < 0.0);
    // With equal sides the lead does not read the sides, so both rooms move
    // one for one with them, and no margin of the schedule's own sits between.
    const schedule::SqueezeSplit base = schedule::split_squeeze(sqout(40.0, 1000.0, 40.0, 1025.0, 1.0));
    const schedule::SqueezeSplit wider = schedule::split_squeeze(sqout(41.0, 1000.0, 41.0, 1025.0, 1.0));
    CHECK(wider.anchor_room_ms == doctest::Approx(base.anchor_room_ms + 1.0));
    CHECK(wider.squeeze_room_ms == doctest::Approx(base.squeeze_room_ms + 1.0));
}

TEST_CASE("schedule: a split that would press the anchor the other way takes lead zero") {
    // A lead below zero would judge the anchor past its own time the other
    // way. A squeeze-out whose squeeze side outreaches the anchor side by
    // more than the gap gives a lead below zero. The closest lead that is
    // not the other way is zero, the plain press, and both presses have room
    // there, so that is the lead.
    const schedule::SqueezeGeometry g = sqout(20.0, 1000.0, 60.0, 1010.0, 1.0);
    REQUIRE(schedule::equal_room_lead_ms(g) < 0.0);
    const schedule::SqueezeJudgeTimes t = schedule::squeeze_judge_times(g);
    CHECK(t.lead_ms == 0.0);
    CHECK(t.anchor_judge_ms == g.anchor_ms);  // judged on its own time, the plain press
    const schedule::SqueezeSplit s = schedule::split_at_lead(g, t.lead_ms);
    CHECK(s.anchor_aim_ms == 0.0);
    CHECK(s.planned_end_ms == g.end_ms);  // the plain press moves no end
    CHECK(s.anchor_room_ms >= 0.0);
    CHECK(s.squeeze_room_ms >= 0.0);
}

TEST_CASE("schedule: a timed squeeze-in is banded from its window's front edge to its own end") {
    // A hand-built timed squeeze-in: chord 4 at tick 3010 sits 10 ticks past
    // the activation's end at tick 3000.
    {
        const Song song = plain_song({0, 768, 1536, 2304, 3010, 3840});
        Activation act;
        act.timecode = song.timecode(768);
        act.bank_rise_ticks = {0, 768};  // two bars stored, so its meter was ready (Activation::sp_ready_tick)
        act.e_offset = kSpareFigureMs;
        act.sp_end_steps = {{768, 3000, SpEndKind::Activation}, {3010, 3600, SpEndKind::SqIn}};
        SPSqueeze in{};
        in.kind = SqueezeKind::SqIn;
        in.offset_ms = offset_from_sp_end(song.timecode(3010).ms(), song.timecode(3000).ms());
        in.transfer = TransferScale{1.0, 1.0};
        act.sqinouts.push_back(in);
        act.transfer_post = TransferScale{1.0, 1.0};
        const ReplayResult r = replay_path(song, {});
        const json s = schedule::schedule_json(song, {&act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
        const std::vector<json> p = presses_of(s, 4, "squeeze_in");
        REQUIRE(p.size() == 1);
        const json& row = s["chords"][4];
        // Its range runs from the margin past its real limits to the margin
        // before its own end as the split plans it. When its time is before
        // that range's back edge it aims there. When its time is on that
        // edge or after it, it has no aim. Fails if the range reaches the end
        // itself or the window's front edge, or if the aim leaves a chord
        // time the range holds or sits on the range's back edge.
        const double m = s["margin_ms"].get<double>();
        const json& q = s["activations"][0]["squeezes"][0];
        const json& band = p[0]["band"];
        const double end = q["aim_end_ms"].get<double>();
        const double ms = row["ms"].get<double>();
        CHECK(band["to_ms"].get<double>() == doctest::Approx(end - m));
        CHECK(file_keeps_margin(s, 4, band["from_ms"].get<double>()));
        if (ms < band["to_ms"].get<double>()) {
            REQUIRE_FALSE(p[0]["aim_ms"].is_null());
            CHECK(ms + p[0]["aim_ms"].get<double>() == doctest::Approx(std::max(ms, band["from_ms"].get<double>())));
        } else {
            CHECK(p[0]["aim_ms"].is_null());
        }
        // The activation leads it late.
        REQUIRE(presses_of(s, 1, "anchor").size() == 1);
        CHECK(presses_of(s, 1, "anchor")[0]["aim_ms"].get<double>() > 0.0);
    }
}

TEST_CASE("schedule: every press row carries its chord's window edges") {
    // The first judge time is the window's front edge and the last its back
    // edge, the same side either way of the chord's time.
    const double last = schedule::last_judge_ms(1000.0, 50.0);
    const double first = schedule::first_judge_ms(1000.0, 50.0);
    CHECK(1000.0 - first == doctest::Approx(last - 1000.0));
    // Every press in the file carries its chord's two edges and a band inside
    // them, and every chord of the overfill shape is pressed.
    const Overfill o = overfill();
    const ReplayResult r = replay_path(o.song, {});
    const json s = schedule::schedule_json(o.song, {&o.act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    std::set<size_t> pressed;
    for (const json& p : s["presses"]) pressed.insert(p["chord"].get<size_t>());
    CHECK(pressed.size() == o.song.sequence.size());
    for (const json& p : s["presses"]) {
        const json& row = s["chords"][p["chord"].get<size_t>()];
        const double ms = row["ms"].get<double>();
        const double side = row["side_ms"].get<double>();
        CHECK(p["window_from_ms"].get<double>() == doctest::Approx(schedule::first_judge_ms(ms, side)));
        CHECK(p["window_to_ms"].get<double>() == doctest::Approx(schedule::last_judge_ms(ms, side)));
        CHECK(p["band"]["from_ms"].get<double>() >= p["window_from_ms"].get<double>() - 1e-9);
        CHECK(p["band"]["to_ms"].get<double>() <= p["window_to_ms"].get<double>() + 1e-9);
        CHECK_FALSE(p.contains("last_send_ms"));
    }
}

TEST_CASE("schedule: a squeeze-out that needs a 40 ms lead plans at equal room") {
    // A squeeze-out 80 ms past its end's chord with 50 ms sides needs the
    // anchor 40 ms early (ratio 1), and each press keeps 10 ms. The lead's
    // move across tempo changes is pinned on the two-tempo map near the end
    // of this file.
    schedule::SqueezeGeometry g = sqout(50.0, 1000.0, 50.0, 1080.0, 1.0);
    const schedule::SqueezeJudgeTimes t = schedule::squeeze_judge_times(g);
    CHECK(t.lead_ms == doctest::Approx(40.0));
    const schedule::SqueezeSplit s = schedule::split_at_lead(g, t.lead_ms);
    CHECK(s.anchor_room_ms == doctest::Approx(10.0));
    CHECK(s.squeeze_room_ms == doctest::Approx(10.0));
}

TEST_CASE("schedule: press groups in the file") {
    // press_groups itself is core's, tested in tests/test_scoring.cpp.
    // In the file: an activation chord of Red, Green and Kick at one
    // multiplier presses Green (its activation note) first, then the rest the
    // frame after. The later group's row names the group it follows and
    // carries no gap in ms: the same band as its head. The head must go down
    // before the later group by the same edge, so its latest carries a step
    // and it has no aim (it goes on the first read inside its range); the
    // later group, which nothing follows, aims on its chord's time.
    Overfill o = overfill();
    o.song.sequence[1].chord.add_note(NoteColor::Green);
    o.song.sequence[1].chord.add_note(NoteColor::Kick);
    const ReplayResult r = replay_path(o.song, {});
    const json s = schedule::schedule_json(o.song, {&o.act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    const std::vector<json> act = presses_of(s, 1, "plain");
    REQUIRE(act.size() == 2);
    const json& gems = s["chords"][1]["gems"];
    CHECK(gems[act[0]["gems"][0].get<size_t>()]["color"] == "Green");
    CHECK(act[0]["group"].get<size_t>() == 0);
    CHECK(act[0]["follows"].is_null());
    CHECK(act[0]["latest_steps"].get<int>() < 0);
    CHECK(act[0]["aim_ms"].is_null());
    CHECK(act[1]["group"].get<size_t>() == 1);
    CHECK(act[1]["follows"].get<size_t>() == 0);
    CHECK(act[1]["latest_steps"].get<int>() == 0);
    CHECK(act[1]["aim_ms"].get<double>() == 0.0);
    CHECK(act[1]["band"]["from_ms"] == act[0]["band"]["from_ms"]);
    CHECK(act[1]["band"]["to_ms"] == act[0]["band"]["to_ms"]);
    CHECK_FALSE(act[1].contains("after_ms"));
    // The two-gem squeeze-out: the inside gem judged by the split's end,
    // aimed at its own time, or with no aim when its time is past its range;
    // the late gem last, aimed the margin
    // after the latest of the end it must clear ("clears_ms", its end with
    // its anchor the margin late, no earlier than its band's front) and where
    // it can first reach its note.
    const double m = s["margin_ms"].get<double>();
    const double ms4 = s["chords"][4]["ms"].get<double>();
    const std::vector<json> inside = presses_of(s, 4, "squeeze_out_inside");
    const std::vector<json> late = presses_of(s, 4, "squeeze_out_late");
    REQUIRE(inside.size() == 1);
    REQUIRE(late.size() == 1);
    // Each band is its solved range: the inside gem's ends the margin before
    // the split's end, and the late gem's starts after it.
    const double end = s["activations"][0]["squeezes"][0]["aim_end_ms"].get<double>();
    const json& in_band = inside[0]["band"];
    CHECK(in_band["to_ms"].get<double>() <= end - m);
    CHECK(late[0]["band"]["from_ms"].get<double>() > end);
    CHECK(file_keeps_margin(s, 4, in_band["from_ms"].get<double>()));
    REQUIRE(ms4 < end);
    if (ms4 >= in_band["to_ms"].get<double>() || inside[0]["latest_steps"].get<int>() < 0) {
        CHECK(inside[0]["aim_ms"].is_null());
    } else {
        REQUIRE_FALSE(inside[0]["aim_ms"].is_null());
        CHECK(ms4 + inside[0]["aim_ms"].get<double>() ==
              doctest::Approx(std::max(ms4, in_band["from_ms"].get<double>())));
    }
    // Its solved range starts no earlier than its aim, and the aim keeps the
    // margin past its own limits: the end its anchor (chord 2) gives landing
    // the margin late (end_at_lead_ms) among them.
    const std::vector<json> anchor = presses_of(s, 2, "anchor");
    REQUIRE(anchor.size() == 1);
    const double late_end = end_at_lead_ms(*o.act.squeeze_anchor_tick(0), *o.act.squeeze_end_tick(0), Press::Late,
                                           anchor[0]["aim_ms"].get<double>() + m, o.song.timing());
    CHECK(late[0]["earliest_ms"].get<double>() <= ms4 + late[0]["aim_ms"].get<double>());
    CHECK(file_keeps_margin(s, 4, ms4 + late[0]["aim_ms"].get<double>(), late_end));
    size_t inside_at = 0, late_at = 0;
    for (size_t k = 0; k < s["presses"].size(); ++k) {
        const json& p = s["presses"][k];
        if (p["chord"].get<int>() != 4) continue;
        (p["rule"] == "squeeze_out_inside" ? inside_at : late_at) = k;
    }
    CHECK(inside_at < late_at);
}

namespace {

// The hand-built squeeze-in the next test works by hand: an anchor (side 60)
// late for a chord (side 50) 40 ms past the end at 1,000 ms, ratio 1.0 on the
// late side. The narrow-side test further down reuses it.
schedule::SqueezeGeometry hand_built_squeeze_in() {
    schedule::SqueezeGeometry g;
    g.anchor_press = Press::Late;  // a timed squeeze-in's anchor
    g.anchor_chord = 1;
    g.anchor_side_ms = 60.0;
    g.squeeze_chord = 2;
    g.squeeze_ms = 1040.0;
    g.squeeze_side_ms = 50.0;
    g.end_ms = 1000.0;
    g.ratio = TransferScale{2.0, 1.0};
    return g;
}

}  // namespace

TEST_CASE("schedule: the equal-room split of a squeeze-in is the mirror of a squeeze-out's") {
    // The hand-built squeeze-in (an anchor late for a chord 40 ms past the
    // end, its early ratio one a squeeze-in never reads): the split keeps the
    // rule (check_equal_room_split) with the anchor going late and the end
    // moving later. Its squeeze-out mirror, the same sides and gap on the
    // other side of the end, goes early. Pitch Dark's own squeeze-ins are
    // checked the same way in its test further down.
    const schedule::SqueezeGeometry g = hand_built_squeeze_in();
    const schedule::SqueezeSplit s = schedule::split_squeeze(g);
    check_equal_room_split(g, s);
    CHECK(s.anchor_aim_ms > 0.0);
    CHECK(s.anchor_room_ms > 0.0);
    schedule::SqueezeGeometry mirror = g;
    mirror.anchor_press = Press::Early;
    mirror.squeeze_ms = g.end_ms - (g.squeeze_ms - g.end_ms);
    const schedule::SqueezeSplit m = schedule::split_squeeze(mirror);
    check_equal_room_split(mirror, m);
    CHECK(m.anchor_aim_ms < 0.0);
}

TEST_CASE("schedule: a squeeze whose end lies on its own chord is split with the anchor on its own time") {
    // The Fall of Troy - Mouths Like Sidewinder Missiles [highfine] has two
    // such squeezes: chord 740, a squeeze-out whose end tick is its own tick
    // 48480, led by chord 704; and chord 1240, a squeeze-in whose end tick is
    // its own tick 83328, led by chord 1208. All four chords have the same
    // side. With no gap and equal sides the equal-room lead is exactly zero:
    // the anchor is judged on its own time, which moves no end, and the
    // squeeze press alone sits on the far side of the end. That is a press,
    // not one the other way, so it is planned.
    //
    // The overfill shape with its clamped end moved onto chord 4's own tick
    // is the squeeze-out: every side there is the cap, so the sides are equal.
    Overfill o{plain_song({0, 768, 1536, 2304, 3072, 3840}), Activation{}};
    o.song.sequence[4].chord.add_note(NoteColor::Kick);
    o.act.timecode = o.song.timecode(768);
    o.act.bank_rise_ticks = {0, 768};
    o.act.e_offset = kSpareFigureMs;
    o.act.sp_end_steps = {{768, 3000, SpEndKind::Activation}, {1536, 3072, SpEndKind::Clamped}};
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = offset_from_sp_end(o.song.timecode(3072).ms(), o.song.timecode(3072).ms());
    REQUIRE_FALSE(out.needs_no_timing());
    o.act.sqinouts.push_back(out);
    o.act.sqout_tick = 3072;
    o.act.transfer_post = TransferScale{1.0, 1.0};
    const json sch = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    const json& q = sch["activations"][0]["squeezes"][0];
    REQUIRE(q.contains("anchor_aim_ms"));
    const double end_ms = q["end_ms"].get<double>();
    CHECK(end_ms == sch["chords"][4]["ms"].get<double>());  // the end is on chord 4's own time
    CHECK(q["anchor_aim_ms"].get<double>() == 0.0);
    CHECK(q["planned_end_ms"].get<double>() == end_ms);  // the anchor moves no end
    CHECK(q["anchor_room_ms"].get<double>() == doctest::Approx(q["squeeze_room_ms"].get<double>()));
    const std::vector<json> anchor = presses_of(sch, 2, "anchor");
    REQUIRE(anchor.size() == 1);
    CHECK(anchor[0]["aim_ms"].get<double>() == 0.0);
    // The late gem is judged after the end, which is its own chord's time:
    // its band is its solved range, which starts the margin past the later
    // of the end it must clear and where it can first reach its note, so
    // after the end and inside its window.
    const std::vector<json> late = presses_of(sch, 4, "squeeze_out_late");
    REQUIRE(late.size() == 1);
    CHECK(late[0]["band"]["from_ms"].get<double>() > end_ms);
    CHECK(late[0]["band"]["to_ms"].get<double>() <= late[0]["window_to_ms"].get<double>());
    // An anchor lands at or after its aim, so the late gem is judged the
    // margin past the end its anchor (chord 2, tick 1536) gives landing the
    // margin late (end_at_lead_ms), which is later than the planned end.
    const double margin = sch["margin_ms"].get<double>();
    const double late_end = end_at_lead_ms(1536, 3072, Press::Late, margin, o.song.timing());
    CHECK(file_keeps_margin(sch, 4, end_ms + late[0]["aim_ms"].get<double>(), late_end));
    REQUIRE(late_end > q["planned_end_ms"].get<double>());
    CHECK(end_ms + late[0]["aim_ms"].get<double>() == doctest::Approx(late_end + margin));
    CHECK(late[0]["earliest_ms"].get<double>() == doctest::Approx(late_end + margin));

    // The squeeze-in, chord 1240's shape: the hand-built squeeze-in with its
    // chord moved onto its end and the anchor's side set to the chord's.
    schedule::SqueezeGeometry in = hand_built_squeeze_in();
    in.squeeze_ms = in.end_ms;
    in.anchor_side_ms = in.squeeze_side_ms;
    REQUIRE(schedule::equal_room_lead_ms(in) == 0.0);
    const schedule::SqueezeJudgeTimes t = schedule::squeeze_judge_times(in);
    CHECK(t.lead_ms == 0.0);
    const schedule::SqueezeSplit s = schedule::split_at_lead(in, t.lead_ms);
    CHECK(s.anchor_aim_ms == 0.0);
    CHECK(s.planned_end_ms == in.end_ms);
    CHECK(s.squeeze_band.to_ms == in.end_ms);  // judged by the end, its own time
    CHECK(s.squeeze_aim_ms < 0.0);
    CHECK(s.anchor_room_ms == doctest::Approx(s.squeeze_room_ms));
}

TEST_CASE("schedule: moving_side reads the anchor's press, not the squeeze's kind") {
    // On every scale the corpus stores (Activation::transfer_post): the side
    // an anchor moves the end by is the one core::transfer_side gives its
    // press, and a geometry's ratio follows its anchor's press the same way.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int unequal = 0;
    for_each_corpus_activation_json(cfg, [&](const std::string& path, const Activation& act, const json&) {
        if (!act.transfer_post) return;
        const TransferScale& scale = *act.transfer_post;
        if (scale.early != scale.late) ++unequal;
        INFO(path << ": the activation at tick " << act.timecode.ticks());
        schedule::SqueezeGeometry g = hand_built_squeeze_in();
        g.ratio = scale;
        for (const Press press : {Press::Early, Press::Late}) {
            CHECK(schedule::moving_side(press, scale) == transfer_side(scale, press));
            g.anchor_press = press;
            CHECK(schedule::moving_ratio(g) == transfer_side(scale, press));
        }
    });
    // A wrong pick shows only on a scale whose two sides differ; a corpus
    // with none would make every check above pass whichever side was read.
    CHECK(unequal > 0);
}

// ---- F1: the song end, the ready point, the late gems and the build -------
// docs/superpowers/plans/2026-11-08-player-audit-fixes.md, task F1.

TEST_CASE("schedule: song_length_ms is app::song_length_ms") {
    // On the corpus, the field is the owner's answer for the chart's own
    // metadata, the call `hydra_replay schedule` and `dump` make.
    // Every corpus chart is asked, none skipped: a chart with no notes under
    // cfg still has metadata and an end event the owner may answer from.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, cfg.reading());
        INFO(path);
        const store::ChartTimingMeta meta = app::chart_timing_meta(std::nullopt, path);
        const std::optional<double> want = app::song_length_ms(meta, song);
        const json got = schedule::song_length_json(meta, song);
        if (!want) {
            CHECK(got.is_null());
            continue;
        }
        REQUIRE(got.is_number());
        CHECK(got.get<double>() == *want);
    }
    // The number half is met on a chart known to have a length: Pitch Dark's
    // schedule (testdata/replay/test_pitch_dark_ratio-schedule.json, written
    // by hydra_replay schedule) carries one.
    const std::string pitch = corpus::chart_named("test_pitch_dark_ratio");
    REQUIRE_FALSE(pitch.empty());
    const Song& pitch_song = corpus::song(pitch, cfg.reading());
    const store::ChartTimingMeta pitch_meta = app::chart_timing_meta(std::nullopt, pitch);
    REQUIRE(corpus::load_json(corpus::testdata_root() + "/replay/test_pitch_dark_ratio-schedule.json")["song_length_ms"]
                .is_number());
    CHECK(schedule::song_length_json(pitch_meta, pitch_song).is_number());

    // A hand-built song with no notes' end, no end event and no stated
    // length has no length: null, never a guess.
    const Song bare = plain_song({0, 768});
    REQUIRE_FALSE(app::song_length_ms(store::ChartTimingMeta{}, bare).has_value());
    CHECK(schedule::song_length_json(store::ChartTimingMeta{}, bare).is_null());
}

TEST_CASE("schedule: sp_ready_tick is the second bank arrival") {
    // Hand-built: three arrivals that are neither the activation's tick nor
    // any SP-end step's tick, so a value read from sp_end_steps or the
    // phrases shows. kSpActivationBars is 2 (core/timing.h), so the second
    // arrival, tick 384, is the ready point.
    const Song song = plain_song({0, 192, 384, 768, 1536});
    const ChordTimes chords = chord_times(song);
    Activation act;
    act.timecode = song.timecode(768);
    act.bank_rise_ticks = {192, 384, 576};
    act.e_offset = kSpareFigureMs;
    act.sp_end_steps = {{768, 3840, SpEndKind::Activation}, {1536, 4608, SpEndKind::Collected}};
    act.transfer_post = TransferScale{1.0, 1.0};
    REQUIRE(act.sp_ready_tick() == std::optional<int64_t>(384));
    const json j = schedule::activation_json(act, chords, song.timing());
    CHECK(j["sp_ready_tick"].get<int64_t>() == 384);
    // 384 ticks at 120 BPM and 192 ticks a beat: two beats, 1,000 ms.
    CHECK(j["sp_ready_ms"].get<double>() == doctest::Approx(1000.0));

    // One arrival: the ready point is not known, so activation_json stops
    // with a line naming the activation.
    act.bank_rise_ticks = {384};
    CHECK_FALSE(act.sp_ready_tick().has_value());
    const std::string stop = thrown_by([&] { (void)schedule::activation_json(act, chords, song.timing()); });
    CHECK(stop.find("the activation at") != std::string::npos);
    CHECK(stop.find(std::to_string(act.timecode.ticks())) != std::string::npos);
    CHECK(stop.find("ready") != std::string::npos);

    // On every corpus path: each activation's field is the engine's own
    // ready point (Activation::sp_ready_tick), in ticks and through the
    // tempo map, and that point is no later than the activation.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int acts_seen = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& s,
                                      const std::vector<const Activation*>& acts, const PathReplay&,
                                      const json& sch) {
        REQUIRE(sch["activations"].size() == acts.size());
        for (size_t k = 0; k < acts.size(); ++k) {
            INFO(path << " activation " << k);
            const Activation& a = *acts[k];
            ++acts_seen;
            // A real activation spends at least kSpActivationBars bars.
            REQUIRE(a.bank_rise_ticks.size() >= static_cast<size_t>(kSpActivationBars));
            const std::optional<int64_t> want = a.sp_ready_tick();
            REQUIRE(want.has_value());
            const json& row = sch["activations"][k];
            CHECK(row["sp_ready_tick"].get<int64_t>() == *want);
            CHECK(row["sp_ready_ms"].get<double>() == s.timing().timecode(*want).ms());
            CHECK(*want <= a.timecode.ticks());
        }
    });
    CHECK(acts_seen > 0);
}

TEST_CASE("schedule: the late press holds sqout_late_notes") {
    // The overfill shape (Freak 387's): chord 4, Red and Kick, squeezed out.
    const Overfill o = overfill();
    const ReplayResult r = replay_path(o.song, {});
    const Chord& chord4 = o.song.sequence[4].chord;

    // first_note: the late press holds place 0, the inside press place 1.
    const json first = schedule::schedule_json(o.song, {&o.act}, r, rules_with(core::SqOutRule::FirstNote), kTestFillRule, schedule::kDefaultMarginMs);
    const std::vector<json> late_first = presses_of(first, 4, "squeeze_out_late");
    const std::vector<json> inside_first = presses_of(first, 4, "squeeze_out_inside");
    REQUIRE(late_first.size() == 1);
    REQUIRE(inside_first.size() == 1);
    CHECK(late_first[0]["gems"].get<std::vector<size_t>>() == std::vector<size_t>{0});
    CHECK(inside_first[0]["gems"].get<std::vector<size_t>>() == std::vector<size_t>{1});
    CHECK(late_first[0]["gems"].get<std::vector<size_t>>() ==
          sqout_late_notes(chord4, core::SqOutRule::FirstNote));

    // whole_chord: the late press holds every place, and no gem is pressed
    // inside.
    const json whole = schedule::schedule_json(o.song, {&o.act}, r, rules_with(core::SqOutRule::WholeChord), kTestFillRule, schedule::kDefaultMarginMs);
    const std::vector<json> late_whole = presses_of(whole, 4, "squeeze_out_late");
    REQUIRE(late_whole.size() == 1);
    CHECK(late_whole[0]["gems"].get<std::vector<size_t>>() == std::vector<size_t>{0, 1});
    CHECK(late_whole[0]["gems"].get<std::vector<size_t>>() ==
          sqout_late_notes(chord4, core::SqOutRule::WholeChord));
    CHECK(presses_of(whole, 4, "squeeze_out_inside").empty());
    // The late press's aim is the squeeze's, under either rule.
    CHECK(late_whole[0]["aim_ms"] == late_first[0]["aim_ms"]);
}

TEST_CASE("schedule: a squeeze-out with no inside gem is one late press") {
    // Under whole_chord, the overfill's two-gem chord 4 ...
    const Overfill o = overfill();
    const json whole = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}),
                                               rules_with(core::SqOutRule::WholeChord), kTestFillRule, schedule::kDefaultMarginMs);
    // ... and, under first_note, the same shape with a one-gem chord 4.
    Overfill single = overfill();
    single.song.sequence[4].chord = Chord{};
    single.song.sequence[4].chord.add_note(NoteColor::Red);
    const json one_gem = schedule::schedule_json(single.song, {&single.act}, replay_path(single.song, {}),
                                                 rules_with(core::SqOutRule::FirstNote), kTestFillRule, schedule::kDefaultMarginMs);
    for (const json* s : {&whole, &one_gem}) {
        CHECK(presses_of(*s, 4, "squeeze_out_inside").empty());
        const std::vector<json> late = presses_of(*s, 4, "squeeze_out_late");
        REQUIRE(late.size() == 1);
        // It carries no live fallback: the player plays it as written.
        CHECK_FALSE(late[0].contains("fallback"));
    }
    CHECK(presses_of(one_gem, 4, "squeeze_out_late")[0]["gems"].get<std::vector<size_t>>() ==
          std::vector<size_t>{0});
}

TEST_CASE("schedule: under first_note the late press is the first gem and the rest go inside") {
    // The overfill shape: chord 4, Red and Kick, squeezed out. The late
    // press holds the late gems and the inside press every other gem.
    const Overfill o = overfill();
    const ReplayResult r = replay_path(o.song, {});
    const json s = schedule::schedule_json(o.song, {&o.act}, r, rules_with(core::SqOutRule::FirstNote), kTestFillRule, schedule::kDefaultMarginMs);
    const std::vector<json> late = presses_of(s, 4, "squeeze_out_late");
    const std::vector<json> inside = presses_of(s, 4, "squeeze_out_inside");
    REQUIRE(late.size() == 1);
    REQUIRE(inside.size() == 1);
    const std::vector<size_t> late_gems =
        sqout_late_notes(o.song.sequence[4].chord, core::SqOutRule::FirstNote);
    CHECK(late[0]["gems"].get<std::vector<size_t>>() == late_gems);
    for (const json& g : inside[0]["gems"])
        CHECK(std::find(late_gems.begin(), late_gems.end(), g.get<size_t>()) == late_gems.end());

    // On the corpus under the app's default rules (first_note): every late
    // press holds the gems sqout_late_notes names for its chord, and no
    // inside press holds any of them. Beg's best path squeezes chord 422
    // out (testdata/input/common/IB24/T1/Evans Blue - Beg [highfine]), so
    // the corpus holds at least one late press.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    REQUIRE(cfg.rules.sqout_rule == core::SqOutRule::FirstNote);
    int late_rows = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>&, const PathReplay&, const json& sch) {
        for (const json& press : sch["presses"]) {
            if (press["rule"] != "squeeze_out_late" && press["rule"] != "squeeze_out_inside") continue;
            INFO(path << " chord " << press["chord"].get<int>());
            const Chord& chord = song.sequence.at(press["chord"].get<size_t>()).chord;
            const std::vector<size_t> late_gems = sqout_late_notes(chord, cfg.rules.sqout_rule);
            const std::vector<size_t> gems = press["gems"].get<std::vector<size_t>>();
            if (press["rule"] == "squeeze_out_late") {
                ++late_rows;
                CHECK(gems == late_gems);
            } else {
                for (size_t g : late_gems) CHECK(std::find(gems.begin(), gems.end(), g) == gems.end());
            }
        }
    });
    REQUIRE(late_rows > 0);
}

TEST_CASE("schedule: hydra_replay_build is written") {
    const Song song = plain_song({0, 768});
    const json s = schedule::schedule_json(song, {}, replay_path(song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    REQUIRE(s.contains("hydra_replay_build"));
    const std::string build = s["hydra_replay_build"].get<std::string>();
    CHECK(build == std::string(schedule::replay_build()));
    // The stamp has the compiler's own date-and-time form: this file's
    // compiler stamp is the same length.
    const std::string compiler_stamp = __DATE__ " " __TIME__;
    CHECK(build.size() == compiler_stamp.size());
}

// ---- F2: one frame, TM-50, flagged skips, one decline rule -----------------
// docs/superpowers/plans/2026-11-08-player-audit-fixes.md, task F2.

namespace {

// How many presses `s` writes for chord `chord` under rule `rule`, or under
// any rule but skip_fill when `rule` is empty: the chord's own presses.
int press_count(const json& s, int chord, const std::string& rule) {
    int out = 0;
    for (const json& p : s["presses"]) {
        if (p["chord"].get<int>() != chord) continue;
        if (rule.empty() ? p["rule"] != "skip_fill" : p["rule"] == rule) ++out;
    }
    return out;
}

// The line schedule_json stops with on `song`, `acts` and `replay` under the
// default rules (thrown_by), or empty when it writes a file.
std::string schedule_stop(const Song& song, const std::vector<const Activation*>& acts, const ReplayResult& replay) {
    return thrown_by([&] { (void)schedule::schedule_json(song, acts, replay, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs); });
}

}  // namespace

TEST_CASE("schedule: every rule reads judge times, with no frame in them") {
    // One chord at chord_ms with a side of side_ms.
    const double chord_ms = 1000.0;
    const double side_ms = 50.0;
    // A press aimed on the back edge is judged on it: no room left; one ms
    // inside leaves one ms. The same on the front edge.
    CHECK(schedule::press_room_ms(side_ms, side_ms) == doctest::Approx(0.0));
    CHECK(schedule::press_room_ms(side_ms - 1.0, side_ms) == doctest::Approx(1.0));
    CHECK(schedule::press_room_ms(-side_ms, side_ms) == doctest::Approx(0.0));
    // The three bands: a window band is the whole window, an end-band runs
    // from the front edge to the end with the end inside, and the late gem's
    // runs from its end, strict, to the back edge.
    const schedule::Band w = schedule::window_band(chord_ms, side_ms);
    CHECK(w.from_ms == chord_ms - side_ms);
    CHECK(w.to_ms == chord_ms + side_ms);
    CHECK_FALSE(w.from_strict);
    const schedule::Band e = schedule::end_band(chord_ms, side_ms, 1010.0);
    CHECK(e.from_ms == chord_ms - side_ms);
    CHECK(e.to_ms == 1010.0);
    CHECK_FALSE(e.from_strict);
    // A chord time inside the band and before its last point is the aim.
    CHECK(hydra::aim_in_band_ms(e, chord_ms) == std::optional<double>(0.0));
    // A chord time on an end band's last point, or after it, has no aim.
    const schedule::Band on_end = schedule::end_band(chord_ms, side_ms, chord_ms);
    CHECK_FALSE(hydra::aim_in_band_ms(on_end, chord_ms).has_value());
    CHECK_FALSE(hydra::aim_in_band_ms(schedule::end_band(chord_ms, side_ms, 990.0), chord_ms).has_value());
    // An end past the back edge gives the whole window, not a band that
    // leaves it.
    CHECK(schedule::end_band(chord_ms, side_ms, chord_ms + side_ms + 20.0).to_ms == chord_ms + side_ms);
    const schedule::Band l = schedule::late_gem_band(chord_ms, side_ms, 1010.0);
    CHECK(l.from_ms == 1010.0);
    CHECK(l.to_ms == chord_ms + side_ms);
    CHECK(l.from_strict);
    // A chord time before the band's front aims at the front.
    REQUIRE(hydra::aim_in_band_ms(l, chord_ms).has_value());
    CHECK(chord_ms + *hydra::aim_in_band_ms(l, chord_ms) == l.from_ms);
}

// Each stop the schedule can make has its own test case below, so a failure
// names its reason.

TEST_CASE("schedule: an activation with no end in the record stops the schedule") {
    // A squeeze-out on an activation with no SP-end steps: its end is not
    // known, so the schedule stops with a line naming the activation rather
    // than pressing the chord as if it were no squeeze.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    Activation act;
    act.timecode = song.timecode(768);
    act.bank_rise_ticks = {0, 768};
    act.e_offset = kSpareFigureMs;
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = -10.0;
    act.sqinouts.push_back(out);
    act.sqout_tick = 3072;
    act.transfer_post = TransferScale{1.0, 1.0};
    const std::string stop = schedule_stop(song, {&act}, replay_path(song, {}));
    REQUIRE_FALSE(stop.empty());
    CHECK(stop.find("the activation at") != std::string::npos);
    CHECK(stop.find(std::to_string(act.timecode.ticks())) != std::string::npos);
    CHECK(stop.find("no SP-end steps") != std::string::npos);
}

TEST_CASE("schedule: a squeeze led by a chord the replay lacks stops the schedule") {
    // A squeeze led by a chord the replay does not have (the replay is of a
    // shorter chart): the two inputs are not of one chart, so the schedule
    // stops with a line naming the squeeze and the replay's chord count.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    const Song shorter = plain_song({0, 768, 1536, 2304, 3072});
    Activation act;
    act.timecode = song.timecode(768);
    act.bank_rise_ticks = {0, 768};
    act.e_offset = kSpareFigureMs;
    act.sp_end_steps = {{768, 3000, SpEndKind::Activation}, {3840, 4000, SpEndKind::Clamped}};
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = -10.0;
    act.sqinouts.push_back(out);
    act.sqout_tick = 0;  // chord 0, led by the clamp on chord 5
    act.transfer_post = TransferScale{1.0, 1.0};
    const std::string stop = schedule_stop(song, {&act}, replay_path(shorter, {}));
    REQUIRE_FALSE(stop.empty());
    CHECK(stop.find("squeeze 0") != std::string::npos);
    CHECK(stop.find("the replay's 5 chords") != std::string::npos);
    CHECK(stop.find("not of one chart") != std::string::npos);
}

TEST_CASE("schedule: an anchor that is also an end stops the schedule") {
    // A chord that leads a squeeze and is also an end: the overfill's anchor,
    // chord 2, is also where a second activation ends. No rule times both,
    // so the schedule stops naming chord 2.
    const Overfill o = overfill();
    Activation early;
    early.timecode = o.song.timecode(0);
    early.bank_rise_ticks = {0, 0};
    early.e_offset = kSpareFigureMs;
    early.sp_end_steps = {{0, 1536, SpEndKind::Activation}};
    early.transfer_post = TransferScale{1.0, 1.0};
    const std::string stop = schedule_stop(o.song, {&early, &o.act}, replay_path(o.song, {}));
    REQUIRE_FALSE(stop.empty());
    CHECK(stop.find("chord 2 leads a squeeze and is also a squeeze or an end") != std::string::npos);
}

TEST_CASE("schedule: a squeeze with no stored ratio stops the schedule") {
    // A squeeze with no stored ratio cannot be split: the schedule stops with
    // a line naming the squeeze's activation and the unset field.
    Overfill o = overfill();
    o.act.transfer_post.reset();
    const std::string stop = schedule_stop(o.song, {&o.act}, replay_path(o.song, {}));
    REQUIRE_FALSE(stop.empty());
    CHECK(stop.find("the activation at") != std::string::npos);
    CHECK(stop.find(std::to_string(o.act.timecode.ticks())) != std::string::npos);
    CHECK(stop.find("no stored ratio") != std::string::npos);
    CHECK(stop.find("Activation::transfer_post") != std::string::npos);
}

namespace {
// `act` passes over the one fill at `tick` with time to spare, so the
// schedule leaves its gem out. The figure is test input; the helper checks
// that early_fill_needs_timing calls it time to spare.
void pass_over_with_time_to_spare(Activation& act, int64_t tick) {
    constexpr double figure_ms = 100.0;
    REQUIRE_FALSE(early_fill_needs_timing(figure_ms));
    act.skipped_fill_ticks = {tick};
    act.skipped_fill_e_offsets = {figure_ms};
}
}  // namespace

TEST_CASE("schedule: an activation with no figure for a passed-over fill is not scheduled") {
    // A hand-built activation that names a passed-over fill but holds no
    // figure for it is not one record: whether that fill appears cannot be
    // read, so the schedule throws rather than pick an answer.
    Overfill o = overfill();
    o.act.skipped_fill_ticks = {3072};
    o.act.skipped_fill_e_offsets.clear();
    CHECK_THROWS_AS(schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs),
                    std::runtime_error);
}

TEST_CASE("schedule: a skipped fill with no chord under it stops the schedule") {
    // A skipped fill with no chord under it: the two inputs are not of one
    // chart, so the schedule stops with a line naming the fill's tick. There
    // is no chord to name.
    {
        Overfill o = overfill();
        pass_over_with_time_to_spare(o.act, 3000);
        const std::string stop = schedule_stop(o.song, {&o.act}, replay_path(o.song, {}));
        CHECK(stop.find("no chord at skipped fill tick 3000") != std::string::npos);
    }
    // The same for a fill that needs an early hit: a fill with no chord under
    // it is a chart mismatch whatever its figure.
    {
        Overfill o = overfill();
        constexpr double figure_ms = -10.0;
        REQUIRE(early_fill_needs_timing(figure_ms));
        o.act.skipped_fill_ticks = {3000};
        o.act.skipped_fill_e_offsets = {figure_ms};
        const std::string stop = schedule_stop(o.song, {&o.act}, replay_path(o.song, {}));
        CHECK(stop.find("no chord at skipped fill tick 3000") != std::string::npos);
    }
}

// Whether chord row `row` is a skipped fill with no gem left to send: declined,
// with an empty "kept_gems". Only a declined row carries "kept_gems".
namespace {
bool nothing_to_send(const json& row) {
    return row["declined"].get<bool>() && row["kept_gems"].empty();
}
}  // namespace

TEST_CASE("schedule: on every corpus path a chord has no press of its own exactly when it has nothing to send") {
    // On every corpus path: a declined row with no kept gem has no press of
    // its own (D354 item 1), and every other row has at least one. Its one
    // row is its skip_fill press. No press row but a skip_fill one sends an
    // empty list of gems, and every skip_fill row sends none.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int rows = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>&,
                                      const PathReplay&, const json& s) {
        std::set<int> pressed;
        for (const json& press : s["presses"]) {
            INFO(path << " press of chord " << press["chord"].get<int>());
            const bool skip = press["rule"] == "skip_fill";
            CHECK(press["gems"].empty() == skip);
            if (!skip) pressed.insert(press["chord"].get<int>());
        }
        for (const json& row : s["chords"]) {
            ++rows;
            const int idx = row["index"].get<int>();
            INFO(path << " chord " << idx);
            CHECK(nothing_to_send(row) == (pressed.count(idx) == 0));
        }
    });
    CHECK(rows > 0);
}

TEST_CASE("schedule: a skipped fill with no gem left gets only its skip_fill press and stays declined") {
    // test_path_reduction declines a fill on a chord whose only gem is its
    // activation note, so the fill keeps nothing (kept_gems). That chord gets
    // no press row of its own, only its skip_fill press, and its row still
    // says declined. The
    // fixture's file is not named notes.chart, so the corpus scan
    // (chart_paths) does not list it; the test opens it by its path.
    const std::string chart = corpus::root() + "/test_path_reduction/test0.chart";
    REQUIRE(std::filesystem::exists(std::filesystem::u8path(chart)));
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int found = 0;
    for (const StoredPathSchedule& sp : stored_path_schedules(chart, cfg)) {
        const json& s = sp.schedule;
        for (const json& row : s["chords"]) {
            if (!nothing_to_send(row)) continue;
            ++found;
            const int idx = row["index"].get<int>();
            INFO("chord " << idx);
            CHECK(row["declined"].get<bool>());
            CHECK(press_count(s, idx, "") == 0);
            CHECK(press_count(s, idx, "skip_fill") == 1);
        }
    }
    // The case's premise: some stored path of the chart declines such a fill.
    REQUIRE(found > 0);
}

TEST_CASE("schedule: each chord's side is the song's one list") {
    // On every corpus path: each chord row's side_ms is chord_times(song)'s
    // side at that chord's place.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int rows = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>&, const PathReplay&, const json& s) {
        const ChordTimes chords = chord_times(song);
        REQUIRE(s["chords"].size() == chords.sides_ms.size());
        for (size_t i = 0; i < s["chords"].size(); ++i) {
            ++rows;
            INFO(path << " chord " << i);
            CHECK(s["chords"][i]["side_ms"].get<double>() == chords.sides_ms[i]);
        }
    });
    CHECK(rows > 0);
}

TEST_CASE("schedule: a squeeze-out that is also a skipped fill") {
    // The overfill shape, with the squeezed-out chord 4 a skipped fill. The
    // fill keeps every gem but the chord's activation note
    // (places_but_activation_note); the late gems are the ones the rule pays
    // outside (sqout_late_notes); the fill's kept gems that are not late are
    // the inside group.

    // Red and Kick under first_note: the late gem is one the fill keeps, so
    // it goes late, and the activation note is pressed nowhere.
    {
        Overfill o = overfill();
        pass_over_with_time_to_spare(o.act, 3072);
        const Chord& chord4 = o.song.sequence[4].chord;
        const json s = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}),
                                               rules_with(core::SqOutRule::FirstNote), kTestFillRule, schedule::kDefaultMarginMs);
        const json& row = s["chords"][4];
        CHECK(row["declined"].get<bool>());
        const std::vector<size_t> kept = places_but_activation_note(row, chord4);
        CHECK(row["kept_gems"].get<std::vector<size_t>>() == kept);
        const std::vector<json> late = presses_of(s, 4, "squeeze_out_late");
        REQUIRE(late.size() == 1);
        const std::vector<size_t> late_gems = sqout_late_notes(chord4, core::SqOutRule::FirstNote);
        CHECK(late[0]["gems"].get<std::vector<size_t>>() == late_gems);
        // Every kept gem is late here, so there is no inside group.
        CHECK(late_gems == kept);
        CHECK(presses_of(s, 4, "squeeze_out_inside").empty());
    }

    // Red, Yellow and Kick under first_note: the fill keeps two gems; the
    // late one goes late and the other is the inside group.
    {
        Overfill o = overfill();
        o.song.sequence[4].chord.add_note(NoteColor::Yellow);
        pass_over_with_time_to_spare(o.act, 3072);
        const Chord& chord4 = o.song.sequence[4].chord;
        const json s = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}),
                                               rules_with(core::SqOutRule::FirstNote), kTestFillRule, schedule::kDefaultMarginMs);
        const json& row = s["chords"][4];
        const std::vector<size_t> kept = places_but_activation_note(row, chord4);
        CHECK(row["kept_gems"].get<std::vector<size_t>>() == kept);
        const std::vector<size_t> late_gems = sqout_late_notes(chord4, core::SqOutRule::FirstNote);
        std::vector<size_t> inside_gems;
        for (size_t g : kept)
            if (std::find(late_gems.begin(), late_gems.end(), g) == late_gems.end()) inside_gems.push_back(g);
        REQUIRE_FALSE(inside_gems.empty());
        const std::vector<json> late = presses_of(s, 4, "squeeze_out_late");
        const std::vector<json> inside = presses_of(s, 4, "squeeze_out_inside");
        REQUIRE(late.size() == 1);
        REQUIRE(inside.size() == 1);
        CHECK(late[0]["gems"].get<std::vector<size_t>>() == late_gems);
        CHECK(inside[0]["gems"].get<std::vector<size_t>>() == inside_gems);
    }

    // A chord whose late gem is the activation note the fill leaves out: no
    // press both skips the fill and pays that gem outside, so the schedule
    // stops naming the chord. Red alone under first_note, and Red and Kick
    // under whole_chord (every gem is late, Red among them).
    struct LeftOut {
        bool red_alone;
        core::SqOutRule rule;
    };
    for (const LeftOut& c : {LeftOut{true, core::SqOutRule::FirstNote}, LeftOut{false, core::SqOutRule::WholeChord}}) {
        Overfill o = overfill();
        if (c.red_alone) {
            o.song.sequence[4].chord = Chord{};
            o.song.sequence[4].chord.add_note(NoteColor::Red);
        }
        pass_over_with_time_to_spare(o.act, 3072);
        const Chord& chord4 = o.song.sequence[4].chord;
        // The case's premise: some late gem is not kept (kept_gems, the one
        // decline rule).
        std::vector<ReplayNote> notes;
        for (const ChordNote& n : chord4.note_list(true)) {
            ReplayNote r;
            r.color = n.colortype;
            notes.push_back(r);
        }
        const std::vector<size_t> kept = schedule::kept_gems(chord4, notes).places;
        const std::vector<size_t> late_gems = sqout_late_notes(chord4, c.rule);
        REQUIRE(std::any_of(late_gems.begin(), late_gems.end(), [&](size_t g) {
            return std::find(kept.begin(), kept.end(), g) == kept.end();
        }));
        const std::string stop = thrown_by(
            [&] { (void)schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), rules_with(c.rule), kTestFillRule, schedule::kDefaultMarginMs); });
        REQUIRE_FALSE(stop.empty());
        CHECK(stop.find("chord 4 is a squeeze-out and a skipped fill") != std::string::npos);
        CHECK(stop.find("activation note") != std::string::npos);
    }
}

TEST_CASE("schedule: one decline rule") {
    // kept_gems is every gem but Chord::activation_note, on Freak's two
    // shapes: chord 162 (kick, blue cymbal, green cymbal) and chord 51
    // (kick, blue tom).
    using Colours = std::set<NoteColor>;
    CHECK(kept_colours(Colours{NoteColor::Kick, NoteColor::Blue, NoteColor::Green}) ==
          Colours{NoteColor::Kick, NoteColor::Blue});
    CHECK(kept_colours(Colours{NoteColor::Kick, NoteColor::Blue}) == Colours{NoteColor::Kick});
    // A kick alone is its own activation note: nothing is sent.
    CHECK(kept_colours(Colours{NoteColor::Kick}).empty());
    // Every colour of a five-gem chord but Green, the first in the order.
    CHECK(kept_colours(Colours{NoteColor::Kick, NoteColor::Red, NoteColor::Yellow, NoteColor::Blue, NoteColor::Green}) ==
          Colours{NoteColor::Kick, NoteColor::Red, NoteColor::Yellow, NoteColor::Blue});

    // The schedule writes no decline mode.
    const Song song = plain_song({0, 768});
    CHECK_FALSE(schedule::schedule_json(song, {}, replay_path(song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs).contains("decline"));

    // On every corpus path: each declined chord keeps every gem but its
    // activation note, and nothing else. Several corpus charts skip fills on
    // their best path (Beg, Believer, Pitch Dark among them), so the corpus
    // holds declined chords.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int declined_rows = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& s, const std::vector<const Activation*>&,
                                      const PathReplay&, const json& sch) {
        for (size_t idx = 0; idx < sch["chords"].size(); ++idx) {
            const json& row = sch["chords"][idx];
            if (!row["declined"].get<bool>()) continue;
            ++declined_rows;
            INFO(path << " chord " << idx);
            CHECK(row["kept_gems"].get<std::vector<size_t>>() ==
                  places_but_activation_note(row, s.sequence.at(idx).chord));
        }
    });
    REQUIRE(declined_rows > 0);
}

TEST_CASE("schedule: the first press group is the activation note") {
    // The overfill's activation chord 1, standing in for Freak's activation
    // chord 232 (that chart is not in the repo): Kick, Yellow and a Blue
    // cymbal. Its activation note is the Blue cymbal, pressed alone first.
    {
        Overfill o = overfill();
        o.song.sequence[1].chord.add_note(NoteColor::Kick);
        o.song.sequence[1].chord.add_note(NoteColor::Yellow);
        o.song.sequence[1].chord.add_note(NoteColor::Blue).cymbaltype = NoteCymbalType::Cymbal;
        const json s = schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
        const std::vector<json> act = presses_of(s, 1, "plain");
        REQUIRE(!act.empty());
        REQUIRE(act[0]["gems"].size() == 1);
        const json& gem = s["chords"][1]["gems"][act[0]["gems"][0].get<size_t>()];
        CHECK(gem["color"] == "Blue");
        CHECK(gem["cymbal"].get<bool>());
        CHECK(act[0]["follows"].is_null());
    }

    // On every corpus path: each activation chord's first press holds its
    // activation note alone. Every activation sits on a chord, and every
    // activation chord is pressed. One kind of activation chord is passed
    // over, by count: one pressed first by a squeeze rule, whose gems come
    // from the squeeze (sqout_late_notes, or the whole chord for a
    // squeeze-in), not from the activation-first groups.
    const std::set<std::string> squeeze_rules{"squeeze_out_inside", "squeeze_out_late", "squeeze_in"};
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int seen = 0;
    int squeeze_first = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song& song,
                                      const std::vector<const Activation*>&, const PathReplay& pr,
                                      const json& s) {
        for (size_t k = 0; k < s["activations"].size(); ++k) {
            const json& a = s["activations"][k];
            const std::string where = path + " activation " + std::to_string(k);
            INFO(where);
            REQUIRE_FALSE(a["chord"].is_null());
            const int ci = a["chord"].get<int>();
            const json* first = nullptr;
            for (const json& press : s["presses"])
                if (press["chord"].get<int>() == ci) {
                    first = &press;
                    break;
                }
            REQUIRE(first != nullptr);
            if (squeeze_rules.count(first->at("rule").get<std::string>()) > 0) {
                ++squeeze_first;
                continue;
            }
            INFO(path << " chord " << ci << " " << first->at("rule").get<std::string>());
            ++seen;
            const ReplayChord& c = pr.result.chords[static_cast<size_t>(ci)];
            const NoteColor top = song.sequence[static_cast<size_t>(ci)].chord.activation_note().colortype;
            const std::vector<size_t> gems = first->at("gems").get<std::vector<size_t>>();
            REQUIRE(gems.size() == 1);
            CHECK(c.notes[gems[0]].color == top);
        }
    });
    // The passed-over chords, by kind, for a failure's reader.
    INFO("activation chords pressed first by a squeeze " << squeeze_first);
    // Pitch Dark's best path presses its activation chord 144
    // (testdata/input/test_pitch_dark_ratio) plain, Yellow first, so the
    // corpus holds a checked activation chord.
    REQUIRE(seen > 0);
}

// ---- presses timed from an end ---------------------------------------------

namespace {

// Pitch Dark (testdata/input/test_pitch_dark_ratio, a copy of the library
// chart) under the app's default settings: the activations and schedule of
// its first stored path with a timed squeeze-in, built as the corpus sweeps
// build theirs. Its schedule from hydra_replay
// (testdata/replay/test_pitch_dark_ratio-schedule.json) holds two such
// presses; a path with none fails here at once.
struct PitchDark {
    const Song* song = nullptr;
    std::vector<const Activation*> acts;
    json sch;
    core::Rules rules;  // the rules the path and its schedule were made under
};
PitchDark pitch_dark() {
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    const std::string path = corpus::chart_named("test_pitch_dark_ratio");
    if (path.empty()) throw std::runtime_error("the corpus has no test_pitch_dark_ratio chart");
    PitchDark pd;
    pd.rules = cfg.rules;
    pd.song = &corpus::song(path, cfg.reading(), cfg.rules);
    const HydraRecord& rec = corpus::analyzed(path, cfg);
    for (const Path* p : rec.all_paths()) {
        std::vector<const Activation*> acts;
        for (const Activation& a : p->walk_activations()) acts.push_back(&a);
        const PathReplay pr = replay_stored_path(*pd.song, *p, cfg.rules);
        json sch = schedule::schedule_json(*pd.song, acts, pr.result, cfg.rules, fill_rule_for(cfg.legacy_fills),
                                           schedule::kDefaultMarginMs);
        const bool timed_in = std::any_of(sch["presses"].begin(), sch["presses"].end(),
                                          [](const json& press) { return press["rule"] == "squeeze_in"; });
        if (!timed_in) continue;
        pd.acts = std::move(acts);
        pd.sch = std::move(sch);
        return pd;
    }
    throw std::runtime_error("no stored Pitch Dark path has a timed squeeze-in");
}

}  // namespace

TEST_CASE("schedule: every end-band press runs from its window's front edge to its own end") {
    // A chord paid on a final end, each inside group of a squeeze-out and a
    // squeeze-in: each press's engine band is end_band's, from its window's
    // front edge to the end it must beat, and the file writes its solved range
    // (the margin rule in tools/replay_schedule.cpp). Every such press starts
    // the margin after where it can first reach its note. An aimed press's
    // chord time is before the end, and it aims at its chord's time or the
    // nearest point of its solved range.
    std::set<std::string> seen;
    auto check = [&](const json& sch) {
        const double m = sch["margin_ms"].get<double>();
        for (const json& p : sch["presses"]) {
            const std::string rule = p["rule"].get<std::string>();
            if (rule != "sp_end" && rule != "squeeze_out_inside" && rule != "squeeze_in") continue;
            seen.insert(rule);
            INFO("chord " << p["chord"].get<int>() << " " << rule);
            const size_t i = p["chord"].get<size_t>();
            const double ms = sch["chords"][i]["ms"].get<double>();
            const json& band = p["band"];
            // The file's band is the press's solved range: it holds the
            // margin after the first point it can be judged and, when the end
            // comes before its window's back edge, the margin before the end.
            const double back = band["to_ms"].get<double>();
            CHECK_FALSE(band["from_strict"].get<bool>());
            CHECK(back <= p["window_to_ms"].get<double>());
            CHECK(file_keeps_margin(sch, i, band["from_ms"].get<double>()));
            if (!p["aim_ms"].is_null()) {
                CHECK(ms < back + m);
                CHECK(ms + p["aim_ms"].get<double>() ==
                      doctest::Approx(std::clamp(ms, band["from_ms"].get<double>(), back)));
            }
        }
    };
    check(pitch_dark().sch);
    const Overfill o = overfill();
    check(schedule::schedule_json(o.song, {&o.act}, replay_path(o.song, {}), core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs));
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>&,
                                      const PathReplay&, const json& sch) {
        INFO(path);
        check(sch);
    });
    INFO("rules seen: " << seen.size());
    CHECK(seen.count("squeeze_out_inside") == 1);
    CHECK(seen.count("squeeze_in") == 1);
    CHECK(seen.count("sp_end") == 1);
}

TEST_CASE("schedule: a chord paid inside that falls after an end moved earlier takes end_band at that end") {
    // The overfill shape with the squeeze-out's end one tick after chord 5
    // (tick 3073), so the anchor's early lead moves the final end before
    // chord 5's own time. Chord 4 (Yellow, tick 3068) sits between that moved
    // end and chord 5; chord 3 (Red, tick 2304) sits well before it. A Blue
    // chord at tick 3080, past the end, gives chord 5 a near neighbour on
    // each side, so its side is narrow and the lead long. Both chords 3 and 4
    // are paid inside by the window. SP-29 pays chord 4 inside only if it is
    // judged by the moved end, and its window reaches past that end, so its
    // one press is banded by end_band at it.
    Overfill o{plain_song({0, 768, 1536, 2304, 3068, 3072, 3080}), Activation{}};
    o.song.sequence[4].chord = Chord{};
    o.song.sequence[4].chord.add_note(NoteColor::Yellow);
    o.song.sequence[5].chord.add_note(NoteColor::Kick);
    o.song.sequence[6].chord = Chord{};
    o.song.sequence[6].chord.add_note(NoteColor::Blue);
    const int64_t end_tick = 3073;
    o.act.timecode = o.song.timecode(768);
    o.act.bank_rise_ticks = {0, 768};
    o.act.e_offset = kSpareFigureMs;
    o.act.sp_end_steps = {{768, 3000, SpEndKind::Activation}, {1536, end_tick, SpEndKind::Clamped}};
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = offset_from_sp_end(o.song.timecode(3072).ms(), o.song.timecode(end_tick).ms());
    o.act.sqinouts.push_back(out);
    o.act.sqout_tick = 3072;
    o.act.transfer_post = TransferScale{1.0, 1.0};
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = end_tick;
    w.sqout_tick = 3072;
    const ReplayResult r = replay_path(o.song, {w});
    // The case's premises, read from their owners: both chords are paid
    // inside by the window, and the anchor's lead moves the end (the
    // squeeze-out's own end, the final one) earlier than chord 4's own time
    // (squeeze_judge_times, squeeze_end_at_lead_ms).
    REQUIRE_FALSE(r.chords.at(3).paid_by.empty());
    REQUIRE_FALSE(r.chords.at(4).paid_by.empty());
    const std::optional<schedule::SqueezeGeometry> g = squeeze_geometry(o.act, 0, chord_times(o.song), o.song.timing());
    REQUIRE(g.has_value());
    const schedule::SqueezeJudgeTimes t = schedule::squeeze_judge_times(*g);
    REQUIRE(t.lead_ms > 0.0);
    const double moved_end = schedule::squeeze_end_at_lead_ms(*g, t.lead_ms);
    REQUIRE(r.chords.at(3).ms < moved_end);
    REQUIRE(r.chords.at(4).ms > moved_end);
    const json s = schedule::schedule_json(o.song, {&o.act}, r, core::default_rules(), kTestFillRule, schedule::kDefaultMarginMs);
    // Chord 4's one press is an sp_end press timed from activation 0's end.
    std::vector<json> chord4;
    for (const json& p : s["presses"])
        if (p["chord"].get<int>() == 4) chord4.push_back(p);
    REQUIRE(chord4.size() == 1);
    CHECK(chord4[0]["rule"] == "sp_end");
    CHECK(chord4[0]["timed_from_end"].get<size_t>() == 0);
    // Its own time is past the last point of end_band at the moved end, so
    // it has no aim. Its band is its solved range: it starts the schedule's
    // margin after where it can first reach its note, and ends no later than
    // the margin before that end when the end comes before its window's back
    // edge, else no later than that back edge.
    const schedule::Band want = schedule::end_band(r.chords.at(4).ms, chord_times(o.song).sides_ms.at(4), moved_end);
    const json& band = chord4[0]["band"];
    const double margin = s["margin_ms"].get<double>();
    CHECK(file_keeps_margin(s, 4, band["from_ms"].get<double>()));
    if (want.to_ms < chord4[0]["window_to_ms"].get<double>())
        CHECK(band["to_ms"].get<double>() <= doctest::Approx(want.to_ms - margin));
    else
        CHECK(band["to_ms"].get<double>() <= want.to_ms);
    CHECK(band["from_ms"].get<double>() <= band["to_ms"].get<double>());
    REQUIRE(r.chords.at(4).ms >= want.to_ms);
    CHECK(chord4[0]["aim_ms"].is_null());
}

TEST_CASE("schedule: Pitch Dark's timed squeezes keep the equal-room split") {
    const PitchDark pd = pitch_dark();
    const json& sch = pd.sch;

    // Pitch Dark's timed squeezes keep the equal-room split: where an anchor
    // leads one squeeze alone, both rooms are equal, each is press_room_ms of
    // its aim (the squeeze press's at the end it must clear) and chord side,
    // a squeeze-in's anchor goes late and a squeeze-out's early, and the
    // squeeze is feasible exactly when Hydra's safe sum for it is not short.
    std::map<int, int> squeezes_on;
    for (const json& a : sch["activations"])
        for (const json& q : a["squeezes"])
            if (q.contains("anchor_room_ms")) ++squeezes_on[q["anchor_chord"].get<int>()];
    const ChordTimes pd_chords = chord_times(*pd.song);
    int squeeze_ins = 0;
    for (size_t ai = 0; ai < sch["activations"].size(); ++ai) {
        const json& a = sch["activations"][ai];
        for (size_t k = 0; k < a["squeezes"].size(); ++k) {
            const json& q = a["squeezes"][k];
            if (!q.contains("anchor_room_ms") || squeezes_on[q["anchor_chord"].get<int>()] != 1) continue;
            INFO("the squeeze on chord " << q["chord"].dump());
            const bool is_in = q["kind"] == "SqIn";
            if (is_in) ++squeeze_ins;
            const double squeeze_anchor_aim = q["anchor_aim_ms"].get<double>();
            const double anchor_side = sch["chords"][q["anchor_chord"].get<size_t>()]["side_ms"].get<double>();
            const double squeeze_side = sch["chords"][q["chord"].get<size_t>()]["side_ms"].get<double>();
            const double anchor_room = q["anchor_room_ms"].get<double>();
            const double squeeze_room = q["squeeze_room_ms"].get<double>();
            CHECK((is_in ? squeeze_anchor_aim > 0.0 : squeeze_anchor_aim < 0.0));
            CHECK(anchor_room == doctest::Approx(schedule::press_room_ms(squeeze_anchor_aim, anchor_side)));
            const double squeeze_ms = sch["chords"][q["chord"].get<size_t>()]["ms"].get<double>();
            CHECK(squeeze_room == doctest::Approx(schedule::press_room_ms(q["aim_end_ms"].get<double>() - squeeze_ms,
                                                                         squeeze_side)));
            CHECK(anchor_room == doctest::Approx(squeeze_room));
            const std::optional<WindowEnds> ends = squeeze_window_ends(*pd.acts.at(ai), k, pd_chords, &pd.song->timing(), pd.rules.sqout_rule);
            REQUIRE(ends.has_value());
            CHECK(q["feasible"].get<bool>() == !ends->is_short());
        }
    }
    CHECK(squeeze_ins > 0);
}

TEST_CASE("schedule: a narrow squeeze-in plans at its equal-room lead") {
    // The hand-built squeeze-in of the mirror case above, with its squeeze
    // side narrowed to 30 ms. The lead squeeze_judge_times plays is the
    // equal-room lead, and the two rooms stay equal there.
    schedule::SqueezeGeometry g = hand_built_squeeze_in();
    g.squeeze_side_ms = 30.0;
    const double lead = schedule::equal_room_lead_ms(g);
    REQUIRE(lead > 0.0);
    const schedule::SqueezeJudgeTimes t = schedule::squeeze_judge_times(g);
    CHECK(t.lead_ms == lead);
    const schedule::SqueezeSplit s = schedule::split_at_lead(g, t.lead_ms);
    CHECK(s.anchor_room_ms >= 0.0);
    CHECK(s.squeeze_room_ms >= 0.0);
    CHECK(s.anchor_room_ms == doctest::Approx(s.squeeze_room_ms));
}

// ---- the end at a lead, across tempo changes --------------------------------

namespace {

// A hand-built tempo map, 192 ticks a beat in 4/4 (768 a measure): 120 BPM
// (2,000 ms a measure) up to tick 769, 240 BPM (1,000 ms) from there, and
// back to 120 BPM at `slow_again`, when given.
SongTiming two_tempo_timing(std::optional<int64_t> slow_again) {
    std::map<int64_t, double> bpm{{0, 120.0}, {769, 240.0}};
    if (slow_again) bpm[*slow_again] = 120.0;
    return SongTiming(192, {{0, 768}}, bpm, {{0, {4, 4}}});
}

// A squeeze-in on `timing`: the anchor on tick 768, one tick before the
// tempo change, pressed late, its end on tick 3072 in the 240 BPM section,
// and the squeeze chord `gap_ms` past that end; both sides 50 ms. Every
// number the lead reads comes off the engine: the ratio is
// transfer_scale_between's, the end's moves end_at_lead_ms'.
schedule::SqueezeGeometry squeeze_in_across_change(const SongTiming& timing, double gap_ms) {
    schedule::SqueezeGeometry g;
    g.anchor_press = Press::Late;
    g.anchor_chord = 1;
    g.anchor_tick = 768;
    g.anchor_ms = timing.timecode(768).ms();
    g.anchor_side_ms = 50.0;
    g.squeeze_chord = 2;
    g.end_tick = 3072;
    g.end_ms = timing.timecode(3072).ms();
    g.squeeze_ms = g.end_ms + gap_ms;
    g.squeeze_side_ms = 50.0;
    g.ratio = *transfer_scale_between(768, 3072, timing);
    g.timing = &timing;
    return g;
}

// The lead squeeze_judge_times plays for `g`, checked to be the equal-room
// lead `lead_needed`, and the split at that lead, checked to give both
// presses the same room, at or above zero.
struct PlannedSplit {
    double lead_ms = 0.0;
    schedule::SqueezeSplit split;
};
PlannedSplit plan_equal_split(const schedule::SqueezeGeometry& g, double lead_needed) {
    const schedule::SqueezeJudgeTimes t = schedule::squeeze_judge_times(g);
    CHECK(t.lead_ms == lead_needed);
    const schedule::SqueezeSplit s = schedule::split_at_lead(g, t.lead_ms);
    CHECK(s.anchor_room_ms >= 0.0);
    CHECK(s.squeeze_room_ms >= 0.0);
    CHECK(s.anchor_room_ms == doctest::Approx(s.squeeze_room_ms));
    return PlannedSplit{t.lead_ms, s};
}

}  // namespace

TEST_CASE("schedule: inside a steady span the engine's end at a lead is the ratio times the lead") {
    // The anchor on tick 384, in the 120 BPM section, the end on tick 3072,
    // in the 240 BPM one: both sides of the ratio are 1,000 / 2,000 ms a
    // measure, and a 20 ms lead either way stays inside every span.
    const SongTiming timing = two_tempo_timing(std::nullopt);
    const std::optional<TransferScale> ratio = transfer_scale_between(384, 3072, timing);
    REQUIRE(ratio.has_value());
    REQUIRE(ratio->late != 1.0);
    const SteadySpans spans = steady_spans(384, 3072, timing);
    const double lead = 20.0;
    // An unset side has no change on it, so it bounds no lead: before tick
    // 384 there is no change, and after tick 3072 none either. The tempo
    // change at tick 769 bounds the anchor's late side and the end's early
    // side.
    const auto fits = [&](const std::optional<double>& span) { return !span || *span > lead; };
    REQUIRE(spans.after_anchor_ms.has_value());
    REQUIRE(spans.before_end_ms.has_value());
    CHECK_FALSE(spans.before_anchor_ms.has_value());
    CHECK_FALSE(spans.after_end_ms.has_value());
    REQUIRE(fits(spans.before_anchor_ms));
    REQUIRE(fits(spans.after_anchor_ms));
    REQUIRE(fits(spans.before_end_ms));
    REQUIRE(fits(spans.after_end_ms));
    const double end_ms = timing.timecode(3072).ms();
    CHECK(end_at_lead_ms(384, 3072, Press::Late, lead, timing) - end_ms == doctest::Approx(ratio->late * lead));
    CHECK(end_at_lead_ms(384, 3072, Press::Early, lead, timing) - end_ms == doctest::Approx(-ratio->early * lead));
    CHECK(end_at_lead_ms(384, 3072, Press::Late, 0.0, timing) == end_ms);
    // The schedule's geometry reads the same end, and so does one built on
    // plain numbers, which stands for one steady tempo.
    schedule::SqueezeGeometry g = squeeze_in_across_change(timing, 40.0);
    g.anchor_tick = 384;
    g.anchor_ms = timing.timecode(384).ms();
    g.ratio = *ratio;
    schedule::SqueezeGeometry plain = g;
    plain.timing = nullptr;
    CHECK(schedule::squeeze_end_at_lead_ms(g, lead) == doctest::Approx(schedule::squeeze_end_at_lead_ms(plain, lead)));
}

TEST_CASE("schedule: a lead that crosses a tempo change after the anchor fits at the engine's end") {
    // The anchor sits 2.6 ms before the tempo change, so its late side's
    // steady span is shorter than the lead the squeeze needs. With a 70 ms
    // gap, the end moved by the ratio and cut to that span leaves the
    // squeeze press outside its side; at the engine's end the lead goes past
    // the change, where the end moves one ms per ms instead of half, and
    // both presses keep equal room.
    const SongTiming timing = two_tempo_timing(std::nullopt);
    const schedule::SqueezeGeometry g = squeeze_in_across_change(timing, 70.0);
    const SteadySpans spans = steady_spans(768, 3072, timing);
    REQUIRE(spans.after_anchor_ms.has_value());
    const double lead_needed = schedule::equal_room_lead_ms(g);
    REQUIRE(lead_needed > *spans.after_anchor_ms);
    schedule::SqueezeGeometry ratio_only = g;
    ratio_only.timing = nullptr;
    REQUIRE(schedule::split_at_lead(ratio_only, *spans.after_anchor_ms).squeeze_room_ms < 0.0);

    const PlannedSplit planned = plan_equal_split(g, lead_needed);
    const schedule::SqueezeSplit& s = planned.split;
    // The planned end is the engine's, which moves farther than the ratio
    // says once the press is past the change.
    CHECK(s.planned_end_ms == doctest::Approx(end_at_lead_ms(768, 3072, Press::Late, planned.lead_ms, timing)));
    CHECK(s.planned_end_ms - g.end_ms > g.ratio.late * planned.lead_ms);
}

TEST_CASE("schedule: on every corpus path every written press has room inside its window") {
    // F3-A of PF3: a press row with an aim has room_ms above zero, and every
    // press's band but an anchor's holds more than one judge time.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int rows = 0;
    for_each_corpus_schedule(cfg, [&](const std::string& path, const Song&, const std::vector<const Activation*>&,
                                      const PathReplay&, const json& s) {
        for (const json& p : s["presses"]) {
            ++rows;
            const std::string rule = p["rule"].get<std::string>();
            INFO(path << " press of chord " << p["chord"].get<int>() << " " << rule);
            const json& row = s["chords"][p["chord"].get<size_t>()];
            const double ms = row["ms"].get<double>();
            const double side = row["side_ms"].get<double>();
            (void)ms;
            // A press with no aim has no room figure; its band holds time.
            const schedule::Band band{p["band"]["from_ms"].get<double>(), p["band"]["to_ms"].get<double>(),
                                      p["band"]["from_strict"].get<bool>()};
            // The file's band is the solved range, and an anchor's starts at
            // the one point it is judged at, its solved range; the anchor
            // cases of test_schedule_from_engine.cpp say where it ends.
            if (rule == "anchor")
                CHECK(p["earliest_ms"] == p["latest_ms"]);
            else
                CHECK(band.to_ms > band.from_ms);
            if (p["aim_ms"].is_null()) {
                CHECK(p["room_ms"].is_null());
                continue;
            }
            CHECK(p["room_ms"].get<double>() ==
                  doctest::Approx(schedule::press_room_ms(p["aim_ms"].get<double>(), side)));
            CHECK(p["room_ms"].get<double>() > 0.0);
        }
    });
    CHECK(rows > 0);
}

namespace {

// Whether the press row `p` is judged by a point behind it: an end
// (end_band's rules) or a fill's deadline (an early_fill press).
bool judged_by_end(const json& p) {
    const std::string rule = p["rule"].get<std::string>();
    return rule == "sp_end" || rule == "squeeze_out_inside" || rule == "squeeze_in" || rule == "early_fill";
}

// The place in the file `s`'s "chords" of the chord a press row names.
size_t chord_place(const json& s, const json& p) {
    const int index = p["chord"].get<int>();
    for (size_t k = 0; k < s["chords"].size(); ++k)
        if (s["chords"][k]["index"].get<int>() == index) return k;
    throw std::runtime_error("press names chord " + std::to_string(index) + ", which the file has no row for");
}

}  // namespace

TEST_CASE("schedule: every press but an anchor stays the margin after the first point it can be judged") {
    // The same corpus paths scheduled at two margins: the default and a wider
    // one this test names. Each file's "margin_ms" is the margin it was given.
    // For every press of every kind but an anchor (which sits on its judge
    // time) and a skip_fill press (which hits no gem), the point it goes down
    // at (its aim, or its band's front when it has no aim) is at least the
    // margin after the later of its window's front (first_judge_ms) and the
    // point its note can first be reached (reach_from_ms), both read from the
    // engine, not the file, and no later than its band's back edge. Fails if a
    // kind of press is left out of the margin rule, if a constant is used in
    // place of the argument, or if an aim leaves its solved range.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    const double wider = 2 * schedule::kDefaultMarginMs;  // any margin other than the default
    for (const double margin : {schedule::kDefaultMarginMs, wider}) {
        INFO("margin " << margin);
        std::set<std::string> rules_seen;
        for_each_corpus_schedule(
            cfg,
            [&](const std::string& path, const Song& song, const std::vector<const Activation*>&, const PathReplay&,
                const json& s) {
                INFO(path);
                REQUIRE(s["margin_ms"].get<double>() == margin);
                const ChordTimes chords = chord_times(song);
                const std::vector<double> reach = reach_from_ms(chords);
                for (const json& p : s["presses"]) {
                    const std::string rule = p["rule"].get<std::string>();
                    if (rule == "anchor" || rule == "skip_fill") continue;
                    const size_t i = chord_place(s, p);
                    const double ms = s["chords"][i]["ms"].get<double>();
                    const json& band = p["band"];
                    INFO("chord " << p["chord"].get<int>() << " " << rule);
                    rules_seen.insert(rule);
                    const double at = p["aim_ms"].is_null() ? band["from_ms"].get<double>()
                                                            : ms + p["aim_ms"].get<double>();
                    const double first = std::max(first_judge_ms(chords.ms[i], chords.sides_ms[i]), reach.at(i));
                    CHECK(at >= first + margin);
                    CHECK(at <= band["to_ms"].get<double>());
                }
            },
            margin);
        for (const char* rule : {"plain", "sp_end", "squeeze_in", "squeeze_out_late"})
            CHECK_MESSAGE(rules_seen.count(rule) > 0, "no corpus " << rule << " press at this margin");
    }
}

TEST_CASE("schedule: at margin 0 an aimed end-judged press keeps the aim and band its owners give") {
    // At margin 0 an end-judged press with an aim is aimed at its chord's time
    // when its solved range holds that time, and otherwise at a point of the
    // range; the range starts on a real limit (file_keeps_margin at margin 0)
    // with no margin added. Fails if a margin is applied when the setting is
    // 0 (the aim would move off a chord time its range holds, or the front
    // would sit past every limit), or if the aim leaves the range.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int aimed = 0;
    for_each_corpus_schedule(
        cfg,
        [&](const std::string& path, const Song&, const std::vector<const Activation*>&, const PathReplay&,
            const json& s) {
            INFO(path);
            REQUIRE(s["margin_ms"].get<double>() == 0.0);
            for (const json& p : s["presses"]) {
                if (!judged_by_end(p) || p["aim_ms"].is_null()) continue;
                INFO("chord " << p["chord"].get<int>() << " " << p["rule"].get<std::string>());
                ++aimed;
                const size_t place = chord_place(s, p);
                const double ms = s["chords"][place]["ms"].get<double>();
                const double from = p["band"]["from_ms"].get<double>();
                const double to = p["band"]["to_ms"].get<double>();
                const double at = ms + p["aim_ms"].get<double>();
                CHECK(at >= from - 1e-9);
                CHECK(at <= to + 1e-9);
                if (ms > from && ms < to) CHECK(p["aim_ms"].get<double>() == 0.0);
                CHECK(file_keeps_margin(s, place, from));
            }
        },
        0.0);
    CHECK(aimed > 0);
}

TEST_CASE("schedule: --margin's text becomes the margin, or a line naming the flag") {
    // No flag gives the default by name; a number of 0 or more, a fraction
    // such as 0.35 included, gives that number; a negative number and text
    // that is not a number each throw a line naming --margin. Fails if the
    // default is typed as a second number, a fraction is cut to a whole
    // number or refused, or a bad value is passed through.
    CHECK(schedule::margin_from_flag(std::nullopt) == schedule::kDefaultMarginMs);
    CHECK(schedule::margin_from_flag(std::string("0")) == 0.0);
    CHECK(schedule::margin_from_flag(std::string("12")) == 12.0);
    CHECK(schedule::margin_from_flag(std::string("0.35")) == 0.35);
    for (const char* bad : {"-1", "-0.35", "abc", "0.35ms", "nan"}) {
        INFO(bad);
        const std::string line = thrown_by([&] { (void)schedule::margin_from_flag(std::string(bad)); });
        CHECK(line.find("--margin") != std::string::npos);
    }
}

TEST_CASE("schedule: --rooms beside --margin is refused, and alone or without it is not") {
    // Fails if --rooms is taken with a margin (the report is the schedule at
    // margin 0), or if either flag alone is refused.
    const std::optional<std::string> both = schedule::rooms_margin_refusal(true, std::string("0.35"));
    REQUIRE(both.has_value());
    CHECK(both->find("--rooms") != std::string::npos);
    CHECK(both->find("--margin") != std::string::npos);
    CHECK_FALSE(schedule::rooms_margin_refusal(true, std::nullopt).has_value());
    CHECK_FALSE(schedule::rooms_margin_refusal(false, std::string("0.35")).has_value());
}

TEST_CASE("schedule: --margin 0.35 is recorded as 0.35 ms and keeps an early fill 0.35 ms before its deadline") {
    // End to end: the flag's text goes through margin_from_flag into
    // schedule_json. The ready chord's fill needs it hit 10 ms early
    // (kEarlyFigureMs), so its deadline is before its chord's time: its
    // solved range ends the margin before that deadline, and its press has no
    // aim, so it goes on the first read inside that range. Fails if the file
    // records another margin, if the range ends any other distance before the
    // deadline (the default margin, or the flag read as a whole number), or if
    // the press is aimed onto the range's last point.
    const double margin = schedule::margin_from_flag(std::string("0.35"));
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    const Activation act = ready_at(song, 1536, kEarlyFigureMs);
    REQUIRE(early_fill_needs_timing(kEarlyFigureMs));
    const ReplayResult r = replay_path(song, {});
    const json s = schedule::schedule_json(song, {&act}, r, core::default_rules(), kTestFillRule, margin);
    CHECK(s["margin_ms"].get<double>() == 0.35);
    const double deadline = r.chords[2].ms + act.tightest_fill_e_offset();
    const std::vector<json> on = presses_on(s, r.chords[2].index);
    REQUIRE_FALSE(on.empty());
    for (const json& p : on) {
        CHECK(p["rule"].get<std::string>() == "early_fill");
        CHECK(p["aim_ms"].is_null());
        CHECK(p["latest_ms"].get<double>() == doctest::Approx(deadline - 0.35).epsilon(1e-12));
    }
}

TEST_CASE("schedule: two presses with no fit in two activations stop once, naming both chords") {
    // Two activations, each an early fill whose deadline is the margin after
    // its ready chord's window front (chord 2 for the first, chord 5 for the
    // second), where each press can first reach its note. The one margin rule
    // leaves neither press a point, so the schedule writes no file and its one
    // NoFitStop names both chords, in its chord list and its line. Fails if a
    // file is written, if the stop is another kind, or if it names only one.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840, 4608, 5376});
    const ChordTimes chords = chord_times(song);
    const double m = schedule::kDefaultMarginMs;
    for (const size_t k : {size_t{2}, size_t{5}})
        REQUIRE(reach_from_ms(chords).at(k) == first_judge_ms(chords.ms[k], chords.sides_ms[k]));
    // Each figure puts its deadline the margin after its chord's window front.
    Activation first = ready_at(song, 1536, -(chords.sides_ms[2] - m));
    first.timecode = song.timecode(2304);
    first.sp_end_steps = {{2304, 3000, SpEndKind::Activation}};
    Activation second = ready_at(song, 3840, -(chords.sides_ms[5] - m));
    second.timecode = song.timecode(4608);
    second.sp_end_steps = {{4608, 5000, SpEndKind::Activation}};
    REQUIRE(first.tightest_fill_is_early());
    REQUIRE(second.tightest_fill_is_early());
    const ReplayResult r = replay_path(song, {});
    bool stopped = false;
    try {
        (void)schedule::schedule_json(song, {&first, &second}, r, core::default_rules(), kTestFillRule, m);
    } catch (const schedule::NoFitStop& e) {
        stopped = true;
        const std::string line = e.what();
        INFO(line);
        for (const int chord : {r.chords[2].index, r.chords[5].index}) {
            CHECK(std::find(e.chord_indices.begin(), e.chord_indices.end(), chord) != e.chord_indices.end());
            CHECK(line.find("chord " + std::to_string(chord) + "'s early_fill press") != std::string::npos);
        }
    }
    CHECK(stopped);
}

TEST_CASE("schedule: the rooms report lists every press of a margin-0 schedule, least time first") {
    // Over every corpus path at margin 0, the report holds one row per press
    // with that press's solver earliest and latest, and no row has less time
    // between them than the row before it. Fails if a press is dropped, if a
    // row's range is not its press's, or if the order is not tightest first.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    int paths = 0;
    for_each_corpus_schedule(
        cfg,
        [&](const std::string& path, const Song&, const std::vector<const Activation*>&, const PathReplay&,
            const json& s) {
            INFO(path);
            ++paths;
            const json rooms = schedule::rooms_json(s);
            REQUIRE(rooms["rooms"].size() == s["presses"].size());
            CHECK(rooms["margin_ms"].get<double>() == 0.0);
            std::multiset<std::tuple<int, size_t, double, double>> want, got;
            for (const json& p : s["presses"])
                want.insert({p["chord"].get<int>(), p["group"].get<size_t>(), p["earliest_ms"].get<double>(),
                             p["latest_ms"].get<double>()});
            double before = -std::numeric_limits<double>::infinity();
            for (const json& r : rooms["rooms"]) {
                got.insert({r["chord"].get<int>(), r["group"].get<size_t>(), r["earliest_ms"].get<double>(),
                            r["latest_ms"].get<double>()});
                const double span = r["latest_ms"].get<double>() - r["earliest_ms"].get<double>();
                CHECK(span >= before);
                before = span;
            }
            CHECK(got == want);
        },
        0.0);
    CHECK(paths > 0);
}
