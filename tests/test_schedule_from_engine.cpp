// The press schedule takes every band from one engine owner and stops where no
// engine owner answers (tools/replay_schedule.h, schedule_json). Each corpus
// case builds a schedule and checks each press's band against the engine call
// that owns it (window_band, end_band, late_gem_band or the squeeze split's
// band) and its aim against its chord's time and the squeeze margin every
// schedule here is made with (kMargin). The stop cases write a chart and
// check that schedule_json throws naming the chord.

#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <functional>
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
#include "core/model.h"
#include "core/note_window.h"
#include "core/pad_order.h"       // pad_press_order_failure, PlacedHit
#include "core/replay.h"
#include "core/rules.h"
#include "core/scoring.h"         // sqout_late_notes
#include "core/squeeze_rating.h"  // step_transfer_scale
#include "core/squeeze_split.h"   // squeeze_geometry, squeeze_judge_times, split_at_lead, end_shift_ms, the bands
#include "corpus_util.h"
#include "parse/song.h"
#include "replay_schedule.h"
#include "schedule_charts.h"  // plain_song, rules_with, corpus_path_schedule, margin_past_limits

using namespace hydra;
using json = nlohmann::json;
using hydra::test::plain_song;
using hydra::test::rules_with;

namespace {

// The margin every schedule in this file is made with: the default, read by
// name. The checks below read this same name, so each states the margin its
// schedule was given; test_replay_schedule.cpp checks other margins.
constexpr double kMargin = schedule::kDefaultMarginMs;

// ---- every stored corpus path, scheduled once ----------------------------

// One stored path of a corpus chart: its song, its activations in walk order,
// its replay and its schedule.
struct CorpusSchedule {
    std::string chart;
    const Song* song = nullptr;
    std::vector<const Activation*> acts;
    PathReplay replay;
    json schedule;
};

// Every stored path of every corpus chart at the app's default settings,
// scheduled once per run. A chart that loads empty, fails to analyze, or
// whose schedule stops is a line in `failures`, which every case reports, so
// a stop on a corpus path fails the cases rather than being passed over. The
// stops passed over are the ones test::corpus_path_schedule leaves with no
// schedule to check. The case "a squeeze Hydra marks not feasible stops the
// schedule" checks the first kind, and each no-fit stop is kept in
// `no_fit_stops` with its chart for the case "no corpus path stops with a
// press that has no fit".
struct ChartNoFitStop {
    std::string chart;
    schedule::NoFitStop stop;
};

struct CorpusSchedules {
    std::vector<CorpusSchedule> paths;
    std::vector<std::string> failures;
    std::vector<ChartNoFitStop> no_fit_stops;
    app::AnalysisSettings cfg;
};

// Every stored path of every corpus chart, scheduled at `margin_ms`.
CorpusSchedules build_corpus_schedules(double margin_ms) {
    {
        CorpusSchedules out;
        out.cfg = app::Settings().to_analysis_settings();
        for (const std::string& path : corpus::chart_paths()) {
            try {
                const Song& song = corpus::song(path, out.cfg.reading());
                if (song.is_empty()) {
                    out.failures.push_back(path + " loads with no notes");
                    continue;
                }
                const HydraRecord& rec = corpus::analyzed(path, out.cfg);
                std::vector<schedule::NoFitStop> stops;
                for (const Path* p : rec.all_paths()) {
                    CorpusSchedule s;
                    s.chart = path;
                    s.song = &song;
                    for (const Activation& a : p->walk_activations()) s.acts.push_back(&a);
                    s.replay = replay_stored_path(song, *p, out.cfg.rules);
                    std::optional<json> sch =
                        test::corpus_path_schedule(song, s.acts, s.replay.result, out.cfg.rules,
                                                   fill_rule_for(out.cfg.legacy_fills), margin_ms, stops);
                    if (!sch) continue;
                    s.schedule = std::move(*sch);
                    out.paths.push_back(std::move(s));
                }
                for (const schedule::NoFitStop& stop : stops) out.no_fit_stops.push_back({path, stop});
            } catch (const std::exception& e) {
                out.failures.push_back(path + ": " + e.what());
            }
        }
        return out;
    }
}

const CorpusSchedules& corpus_schedules() {
    static const CorpusSchedules all = build_corpus_schedules(kMargin);
    return all;
}

// The same paths scheduled at margin 0: no extra room past any real limit.
const CorpusSchedules& corpus_schedules_at_zero() {
    static const CorpusSchedules all = build_corpus_schedules(0.0);
    return all;
}

// Fails the running case once per corpus chart that could not be scheduled.
void report_corpus_failures(const CorpusSchedules& all) {
    for (const std::string& f : all.failures) FAIL_CHECK(f);
    CHECK_FALSE(all.paths.empty());
}

// The band a press row writes (band_json) equals `want`.
void check_band(const json& press, const Band& want) {
    const json& b = press.at("band");
    CHECK(b.at("from_ms").get<double>() == want.from_ms);
    CHECK(b.at("to_ms").get<double>() == want.to_ms);
    CHECK(b.at("from_strict").get<bool>() == want.from_strict);
}

// The band a press row writes.
Band band_of(const json& press) {
    const json& b = press.at("band");
    return Band{b.at("from_ms").get<double>(), b.at("to_ms").get<double>(), b.at("from_strict").get<bool>()};
}

// Whether end_judged's rules hold for `press` (declared below).
bool end_judged(const json& press);

// The band a press row writes is its solved range, cut from its owner's band
// `owner`: for every press but a skip_fill's (which the solver does not
// place, so it keeps its owner's band) and an anchor's (judged at one point of
// its window, taking no margin), it starts no earlier than `margin` after the
// later of its owner's front and `reach`, where it can first reach its note,
// and ends no later than its owner's back; when an end or deadline judges it
// and that end comes before its window's back edge, it ends the margin before
// that end. The schedule's margin rule, read against the owners.
void check_in_owner(const json& press, const Band& owner, double reach, double margin) {
    const std::string rule = press.at("rule").get<std::string>();
    if (rule == "skip_fill") {
        check_band(press, owner);
        return;
    }
    const Band b = band_of(press);
    CHECK(b.to_ms <= owner.to_ms);
    if (rule == "anchor") {
        CHECK(b.from_ms >= owner.from_ms);
        return;
    }
    CHECK(b.from_ms >= std::max(owner.from_ms, reach) + margin);
    if (end_judged(press) && owner.to_ms < press.at("window_to_ms").get<double>())
        CHECK(b.to_ms <= owner.to_ms - margin);
}

// Whether `t`, a press of chord place `i`'s judge time or band front, keeps
// the margin `margin` past its real limits (test::margin_past_limits), with
// each chord's time from the replay `r` and its side from `chords`. The
// caller reads `margin` from its schedule file's "margin_ms".
bool replay_keeps_margin(const ReplayResult& r, const ChordTimes& chords, size_t i, double t, double margin,
                  std::optional<double> extra = std::nullopt) {
    return test::margin_past_limits([&](size_t k) { return r.chords[k].ms; },
                                    [&](size_t k) { return chords.sides_ms[k]; }, i, t, margin, extra);
}

// Whether the press row `press` is judged by a point behind it: an end
// (end_band's rules) or a fill's deadline (an early_fill press). A squeeze
// that needs no timing is judged by an end when its row names the activation
// it is timed from ("timed_from_end"), as a squeeze-in's does.
bool end_judged(const json& press) {
    const std::string rule = press.at("rule").get<std::string>();
    if (rule == "needs_no_timing") return !press.at("timed_from_end").is_null();
    return rule == "sp_end" || rule == "squeeze_out_inside" || rule == "squeeze_in" || rule == "early_fill";
}

// Whether the press row `press`'s solved latest carries steps
// ("latest_steps" below 0): another press must go down after it before the
// same edge.
bool held_by_step(const json& press) {
    return !press.at("latest_steps").is_null() && press.at("latest_steps").get<int>() < 0;
}

// Where the press row `press` of a chord at `chord_ms` is placed: at its aim,
// or at the first point of its solved range when it has none.
double placed_at(const json& press, double chord_ms) {
    return press.at("aim_ms").is_null() ? press.at("earliest_ms").get<double>()
                                        : chord_ms + press.at("aim_ms").get<double>();
}

// Whether the press row `press` is a squeeze-out's late gem, timed or not.
bool late_gem(const json& press) {
    const std::string rule = press.at("rule").get<std::string>();
    return rule == "squeeze_out_late" || rule == "needs_no_timing_late";
}

// Each aimed press of the file `s` by the pad each of its gems is on
// (lane_bit), as the guard takes them: chord place and judge time, in chart
// order. A hit is marked just after when the file's "presses_at_one_point"
// names its press after the press of the hit before it on that pad. `rows`
// gets the press row behind each hit.
std::map<uint32_t, std::vector<PlacedHit>> aimed_by_pad(const json& s, const ChordTimes& chords,
                                                        std::map<uint32_t, std::vector<const json*>>* rows = nullptr) {
    std::map<int, size_t> place_of;  // chord index -> place
    for (size_t k = 0; k < s.at("chords").size(); ++k) place_of[s.at("chords")[k].at("index").get<int>()] = k;
    // (chord, group, after_chord, after_group) for each entry of the list.
    std::set<std::tuple<int, size_t, int, size_t>> at_one_point;
    for (const json& e : s.at("presses_at_one_point"))
        at_one_point.insert({e.at("chord").get<int>(), e.at("group").get<size_t>(), e.at("after_chord").get<int>(),
                             e.at("after_group").get<size_t>()});
    std::map<uint32_t, std::vector<PlacedHit>> out;
    std::map<uint32_t, const json*> last_on;  // pad -> the press row of its last hit so far
    for (const json& p : s.at("presses")) {
        if (p.at("aim_ms").is_null()) continue;
        const size_t i = place_of.at(p.at("chord").get<int>());
        const Chord::NoteList notes = chords.chords[i].note_list(true);
        const double judged = s.at("chords")[i].at("ms").get<double>() + p.at("aim_ms").get<double>();
        for (size_t g : p.at("gems").get<std::vector<size_t>>()) {
            const uint32_t pad = lane_bit(notes[g]);
            PlacedHit hit{static_cast<int>(i), judged, {}};
            if (const auto before = last_on.find(pad); before != last_on.end())
                hit.just_after = at_one_point.count({p.at("chord").get<int>(), p.at("group").get<size_t>(),
                                                     before->second->at("chord").get<int>(),
                                                     before->second->at("group").get<size_t>()}) > 0;
            out[pad].push_back(hit);
            last_on[pad] = &p;
            if (rows) (*rows)[pad].push_back(&p);
        }
    }
    return out;
}

// The guard's answer (pad_press_order_failure) over every pad of the file
// `s`: the first failing chord place, or unset.
std::optional<int> pad_order_failure(const json& s, const ChordTimes& chords) {
    for (const auto& [pad, hits] : aimed_by_pad(s, chords))
        if (const std::optional<int> f = pad_press_order_failure(chords, hits)) return f;
    return std::nullopt;
}

// A judge time equal to `want` up to the rounding of a chord's time taken off
// and added back (the press row holds its aim off the chord's time).
doctest::Approx judge_at(double want) { return doctest::Approx(want).epsilon(1e-12); }

// One timed squeeze of a path, as the engine places its two hits and splits
// its room.
struct TimedSqueeze {
    size_t act = 0;
    size_t k = 0;
    SqueezeGeometry g;
    SqueezeJudgeTimes t;
    SqueezeSplit split;
};

// What the engine says about one scheduled path, read once for the cases
// below: the chord list, each timed squeeze, each activation's final end
// shift, the squeeze chords, and the schedule's presses by chord place.
struct PathFacts {
    ChordTimes chords;
    std::vector<TimedSqueeze> timed;
    std::map<size_t, size_t> anchor_of;    // anchor chord place -> its timed squeeze
    std::map<size_t, size_t> squeezed_of;  // squeezed chord place -> its timed squeeze
    std::set<size_t> squeeze_chords;       // every squeeze's chord, timed or not
    // Squeezed chord place -> its squeeze's own end with its anchor judged at
    // its aim (end_at_anchor), for each squeeze that needs no timing.
    std::map<size_t, double> untimed_end;
    std::set<size_t> untimed_out;          // each squeeze-out's chord that needs no timing
    // Squeezed chord place -> that end with the anchor the file's margin
    // late: the end a squeeze-out's late gem must clear, timed or not.
    std::map<size_t, double> late_end;
    std::vector<double> final_shift;       // by activation place
    std::map<int64_t, size_t> act_at;      // activation tick -> place
    std::map<size_t, std::vector<const json*>> presses;  // chord place -> its presses
    // By chord place, where a press can first reach its note: the latest
    // reach_from_ms (core/pad_order.h, TM-50).
    std::vector<double> reach;
    // By ready chord place, the tightest deadline of the fills an activation
    // needs, for each activation that is an early fill. The corpus runs the
    // default fill rule, where that is Activation::e_offset and the test is
    // Activation::is_e_critical: the chord's time plus that figure.
    std::map<size_t, double> early_deadline;
};

// Squeeze `k` of activation place `a`'s own end once its anchor is judged at
// its aim and `late_ms` later: the end moves the engine's way (end_shift_ms),
// and the anchor's aim is its timed squeeze's split when one leads it, else
// its own time. With the song's timing end_shift_ms reads no ratio.
double end_at_anchor(const CorpusSchedule& cs, const PathFacts& f, size_t a, size_t k, double late_ms) {
    const Activation& act = *cs.acts[a];
    const size_t step = *act.squeeze_end_step(k);
    const int64_t anchor_tick = act.end_anchor_tick(step);
    const int64_t end_tick = act.sp_end_steps[step].end_tick;
    double aim = 0.0;
    if (const std::optional<int> ca = f.chords.at(anchor_tick))
        if (const auto led = f.anchor_of.find(static_cast<size_t>(*ca)); led != f.anchor_of.end())
            aim = f.timed[led->second].split.anchor_aim_ms;
    const SongTiming& timing = cs.song->timing();
    return timing.timecode(end_tick).ms() + end_shift_ms(Press::Late, 0.0, &timing, anchor_tick, end_tick, aim + late_ms);
}

PathFacts facts_of(const CorpusSchedule& cs) {
    PathFacts f;
    const Song& song = *cs.song;
    const SongTiming& timing = song.timing();
    f.chords = chord_times(song);
    const ReplayResult& r = cs.replay.result;

    std::map<int, size_t> place_of;  // replay chord index -> place
    for (size_t i = 0; i < r.chords.size(); ++i) place_of[r.chords[i].index] = i;
    for (const json& p : cs.schedule.at("presses")) f.presses[place_of.at(p.at("chord").get<int>())].push_back(&p);
    f.reach = reach_from_ms(f.chords);

    struct Named {
        size_t act, k, place;
    };
    std::vector<Named> untimed, timed_out;
    for (size_t a = 0; a < cs.acts.size(); ++a) {
        const Activation& act = *cs.acts[a];
        f.act_at[act.timecode.ticks()] = a;
        if (act.is_e_critical()) {
            const std::optional<int> ready = f.chords.at(*act.sp_ready_tick());
            REQUIRE(ready.has_value());
            f.early_deadline[static_cast<size_t>(*ready)] =
                r.chords[static_cast<size_t>(*ready)].ms + act.e_offset;
        }
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            const std::optional<int64_t> tick = act.squeeze_chord_tick(k);
            REQUIRE(tick.has_value());
            const std::optional<int> place = f.chords.at(*tick);
            REQUIRE(place.has_value());
            f.squeeze_chords.insert(static_cast<size_t>(*place));
            if (act.sqinouts[k].needs_no_timing()) {
                untimed.push_back({a, k, static_cast<size_t>(*place)});
                continue;
            }
            if (act.sqinouts[k].kind == SqueezeKind::SqOut) timed_out.push_back({a, k, static_cast<size_t>(*place)});
            const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, f.chords, timing);
            REQUIRE(g.has_value());
            const SqueezeJudgeTimes t = squeeze_judge_times(*g);
            f.anchor_of[static_cast<size_t>(t.anchor_chord)] = f.timed.size();
            f.squeezed_of[static_cast<size_t>(t.squeeze_chord)] = f.timed.size();
            f.timed.push_back({a, k, *g, t, split_at_lead(*g, t.lead_ms)});
        }
    }
    // Once every timed squeeze is known, each anchor's aim is.
    const double margin = cs.schedule.at("margin_ms").get<double>();
    for (const Named& u : untimed) {
        f.untimed_end[u.place] = end_at_anchor(cs, f, u.act, u.k, 0.0);
        if (cs.acts[u.act]->sqinouts[u.k].kind == SqueezeKind::SqOut) {
            f.untimed_out.insert(u.place);
            f.late_end[u.place] = end_at_anchor(cs, f, u.act, u.k, margin);
        }
    }
    for (const Named& o : timed_out) f.late_end[o.place] = end_at_anchor(cs, f, o.act, o.k, margin);

    // Each activation's final end moves with its anchor's lead, at its last
    // step's own scale (end_shift_ms); an anchor no timed squeeze leads
    // leaves it where it is.
    f.final_shift.assign(cs.acts.size(), 0.0);
    for (size_t a = 0; a < cs.acts.size(); ++a) {
        const Activation& act = *cs.acts[a];
        const std::optional<int64_t> anchor_tick = act.deact_anchor_tick();
        if (!anchor_tick || act.sp_end_steps.empty()) continue;
        const std::optional<int> anchor = f.chords.at(*anchor_tick);
        if (!anchor) continue;
        const auto led = f.anchor_of.find(static_cast<size_t>(*anchor));
        if (led == f.anchor_of.end()) continue;
        const TimedSqueeze& q = f.timed[led->second];
        const size_t last = act.sp_end_steps.size() - 1;
        const std::optional<TransferScale> own = step_transfer_scale(act, last, timing);
        if (!own) {
            CHECK(q.t.lead_ms == 0.0);
            continue;
        }
        const Press way = q.g.anchor_press;
        f.final_shift[a] = end_shift_ms(way, moving_side(way, *own), &timing, act.end_anchor_tick(last),
                                        act.sp_end_steps[last].end_tick, q.t.lead_ms);
    }
    return f;
}

// The ends of the windows that pay chord place `i` inside, each its
// payment's deactivation node as its anchor's lead moves it.
std::vector<double> paid_ends(const CorpusSchedule& cs, const PathFacts& f, size_t i) {
    std::vector<double> out;
    for (const ReplayPayment& pay : cs.replay.result.chords[i].paid_by)
        out.push_back(cs.song->timing().timecode(pay.deact_tick).ms() + f.final_shift[f.act_at.at(pay.act_tick)]);
    return out;
}

// The one band the engine's owner gives the press `press` of chord place `i`.
Band owner_band(const CorpusSchedule& cs, const PathFacts& f, size_t i, const json& press) {
    const double ms = cs.replay.result.chords[i].ms;
    const double side = f.chords.sides_ms[i];
    // A skip_fill press goes in its fill chord's whole window, whatever bands
    // the chord's own presses.
    if (press.at("rule").get<std::string>() == "skip_fill") return window_band(ms, side);
    // The ready chord of an early fill: end_band at that fill's deadline.
    if (const auto d = f.early_deadline.find(i); d != f.early_deadline.end()) return end_band(ms, side, d->second);
    // An anchor's pinned press sits inside its window; the anchor chord's
    // other presses are banded below like any other chord's.
    if (f.anchor_of.count(i) > 0 && press.at("rule").get<std::string>() == "anchor") return window_band(ms, side);
    if (const auto sq = f.squeezed_of.find(i); sq != f.squeezed_of.end()) {
        const SqueezeSplit& s = f.timed[sq->second].split;
        if (press.at("rule").get<std::string>() == "squeeze_out_inside") {
            // The one end every payment names: the deactivation node as its
            // anchor's lead moves it. The split's end must equal it.
            const size_t a = f.timed[sq->second].act;
            const double end = cs.song->timing().timecode(*cs.acts[a]->deact_tick()).ms() + f.final_shift[a];
            CHECK(end == s.aim_end_ms);
            return end_band(ms, side, end);
        }
        return s.squeeze_band;
    }
    // A squeeze that needs no timing: a squeeze-out's late gems after its end
    // at its anchor's aim, inside their window (the whole window when that end
    // comes before it opens), its inside gems in their whole window, and a
    // squeeze-in judged by that end.
    if (const auto u = f.untimed_end.find(i); u != f.untimed_end.end()) {
        const Band window = window_band(ms, side);
        if (press.at("rule").get<std::string>() == "needs_no_timing_late")
            return u->second < window.from_ms ? window : late_gem_band(ms, side, u->second);
        if (f.untimed_out.count(i) > 0) return window;
        return end_band(ms, side, u->second);
    }
    if (f.squeeze_chords.count(i) > 0) return window_band(ms, side);
    const double last = last_judge_ms(ms, side);
    for (double end : paid_ends(cs, f, i))
        if (last > end) return end_band(ms, side, end);
    return window_band(ms, side);
}

// ---- charts the stop cases write --------------------------------------------

// An activation at `act_tick` on `song` whose meter was ready (two bars
// stored), with `steps` as its SP-end steps and a 1:1 ratio after its end.
// Its own fill has time to spare (kSpareFigureMs), so its ready chord is
// pressed plain.
constexpr double kSpareFigureMs = 100.0;  // test input: a fill figure with time to spare
Activation activation_at(const Song& song, int64_t act_tick, std::vector<SpEndStep> steps) {
    Activation act;
    act.timecode = song.timecode(act_tick);
    act.bank_rise_ticks = {0, act_tick};
    act.own_fill_e_offset = kSpareFigureMs;
    act.e_offset = kSpareFigureMs;  // with no fill passed over, e_offset is the own fill's figure
    act.sp_end_steps = std::move(steps);
    act.transfer_post = TransferScale{1.0, 1.0};
    return act;
}

// A squeeze-out of the chord at `chord_tick` against the end at `end_tick`.
SPSqueeze squeeze_out(const Song& song, int64_t chord_tick, int64_t end_tick) {
    SPSqueeze out{};
    out.kind = SqueezeKind::SqOut;
    out.offset_ms = offset_from_sp_end(song.timecode(chord_tick).ms(), song.timecode(end_tick).ms());
    return out;
}

// A squeeze-in of the chord at `chord_tick` against the end at `end_tick`.
SPSqueeze squeeze_in(const Song& song, int64_t chord_tick, int64_t end_tick) {
    SPSqueeze in{};
    in.kind = SqueezeKind::SqIn;
    in.offset_ms = offset_from_sp_end(song.timecode(chord_tick).ms(), song.timecode(end_tick).ms());
    in.transfer = TransferScale{1.0, 1.0};
    return in;
}

// The line schedule_json stops with on `song` under the fill rule
// `fill_rule` at the margin `margin_ms`, or empty when it writes a file.
std::string stop_line(const Song& song, const std::vector<const Activation*>& acts, const ReplayResult& replay,
                      const core::Rules& rules, FillDeadlineRule fill_rule, double margin_ms) {
    try {
        (void)schedule::schedule_json(song, acts, replay, rules, fill_rule, margin_ms);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return "";
}

bool says(const std::string& line, const std::string& part) { return line.find(part) != std::string::npos; }

// A written chart where the solver must hold a press behind a late gem on its
// pad, with the rules it is priced under. Chord 4 (a Kick alone, tick 3072) is squeezed out against
// the end at tick 3090, so its late gem aims the margin past that end as the
// anchor's lead moves it, which is after chord 5's time. Chord 5 (a Kick
// alone, tick 3076) is a plain press on the same pad.
struct WrittenPath {
    Song song;
    Activation act;
    core::Rules rules;
};

WrittenPath late_gem_before_a_kick() {
    WrittenPath w{plain_song({0, 768, 1536, 2304, 3072, 3076, 3840}), Activation{},
                  rules_with(core::SqOutRule::FirstNote)};
    for (size_t k : {size_t{4}, size_t{5}}) {
        w.song.sequence[k].chord = Chord{};
        w.song.sequence[k].chord.add_note(NoteColor::Kick);
    }
    w.act = activation_at(w.song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3090, SpEndKind::Clamped}});
    w.act.sqout_tick = 3072;
    w.act.sqinouts.push_back(squeeze_out(w.song, 3072, 3090));
    return w;
}

// The first stored path of the corpus chart `chart`, at settings `cfg`: its
// song, its activations in walk order, its replay and the song's chords.
struct FirstPath {
    const Song* song = nullptr;
    std::vector<const Activation*> acts;
    PathReplay pr;
    ChordTimes chords;
};

FirstPath first_stored_path(const std::string& chart, const app::AnalysisSettings& cfg) {
    REQUIRE_FALSE(chart.empty());
    const Song& song = corpus::song(chart, cfg.reading());
    const HydraRecord& rec = corpus::analyzed(chart, cfg);
    REQUIRE_FALSE(rec.all_paths().empty());
    const Path& path = *rec.all_paths().front();
    FirstPath out;
    out.song = &song;
    for (const Activation& a : path.walk_activations()) out.acts.push_back(&a);
    out.pr = replay_stored_path(song, path, cfg.rules);
    out.chords = chord_times(song);
    return out;
}

}  // namespace

// ---- corpus cases ---------------------------------------------------------

TEST_CASE("schedule from engine: every press's band is its one owner's") {
    // On every corpus path: an anchor's press is banded by window_band; a
    // timed squeeze-in's and a squeeze-out's late press by the engine split's
    // squeeze_band (split_at_lead at squeeze_judge_times' lead); a
    // squeeze-out's inside press by end_band at the split's end; a squeeze
    // that needs no timing by its own end at its anchor's aim (end_at_anchor),
    // late_gem_band for a squeeze-out's late gems and end_band for a
    // squeeze-in; a chord paid inside whose window reaches past its payment's
    // end by end_band at that end; every other chord, a squeeze-out's inside
    // gems that need no timing too, by window_band. A press with no aim starts the user's margin
    // after where it can first reach its note (held_band). The test asks each
    // owner and compares.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int presses = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            for (const json* press : list) {
                INFO("chord " << i << " " << press->at("rule").get<std::string>());
                ++presses;
                check_in_owner(*press, owner_band(cs, f, i, *press), f.reach[i], kMargin);
            }
        }
    }
    CHECK(presses > 0);
}

TEST_CASE("schedule from engine: a paid chord whose window reaches past its end is banded to that end") {
    // On every corpus path, for each chord that is no squeeze's and no
    // anchor's: when a window pays it inside and the chord's last judged
    // point (last_judge_ms) is later than that window's end, every press of
    // the chord is end_band at that end, so no band runs past the end. When
    // every paying window's end is at or after the chord's last judged point,
    // the chord's presses are window_band. Fails if a paid gem within one
    // window side before an end has a band that runs past the end.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int reaching = 0;
    int inside_window = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            // An early-fill ready chord is banded to its fill's deadline
            // (owner_band, the case "every press's band is its one owner's").
            if (f.squeeze_chords.count(i) > 0 || f.anchor_of.count(i) > 0 || f.early_deadline.count(i) > 0) continue;
            const std::vector<double> ends = paid_ends(cs, f, i);
            if (ends.empty()) continue;
            const double ms = cs.replay.result.chords[i].ms;
            const double side = f.chords.sides_ms[i];
            const double last = last_judge_ms(ms, side);
            INFO("chord " << i);
            bool reaches = false;
            for (double end : ends) {
                if (!(last > end)) continue;
                reaches = true;
                for (const json* press : list) {
                    // A skip_fill press is banded by its window (the case
                    // "a skip_fill press aims at its chord's time").
                    if (press->at("rule").get<std::string>() == "skip_fill") continue;
                    CHECK(band_of(*press).to_ms <= end);
                    check_in_owner(*press, end_band(ms, side, end), f.reach[i], kMargin);
                    CHECK(press->at("rule").get<std::string>() == "sp_end");
                }
            }
            if (reaches) {
                ++reaching;
                continue;
            }
            ++inside_window;
            for (const json* press : list)  // skip_fill's too
                check_in_owner(*press, window_band(ms, side), f.reach[i], kMargin);
        }
    }
    CHECK(reaching > 0);
    CHECK(inside_window > 0);
}

TEST_CASE("schedule from engine: each press aims by the user's margin past its real limits") {
    // On every corpus path. An anchor aims at squeeze_judge_times' anchor
    // time. A squeeze-out's late gem aims the margin after the latest of the
    // end its anchor gives landing the margin late (end_at_anchor), its
    // band's front (late_gem_band's end) and where it can first reach its
    // note (first_judge_ms of its own chord and every earlier one); one that
    // needs no timing stays on its chord's time when that already keeps the
    // margin past all three. A press
    // judged by an end or a fill's deadline aims at its chord's time when that
    // is inside its solved range, which ends the margin before that end, and
    // has no aim when its time is on the range's back or later, an early-fill
    // press as well. Any other press aims on its chord's time when its range
    // holds it. A press that is not an anchor and whose solved latest carries
    // steps has no aim. Fails by name when the corpus holds no press of a
    // kind.
    const double m = kMargin;
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int at_chart_time = 0, late_gems = 0, end_far = 0, end_past = 0;
    int untimed_on_time = 0, untimed_moved = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            const double ms = cs.replay.result.chords[i].ms;
            for (const json* press : list) {
                const std::string rule = press->at("rule").get<std::string>();
                INFO("chord " << i << " " << rule);
                const json& aim = press->at("aim_ms");
                // The anchor press is the group whose hit moves the end; the
                // anchor chord's other groups are checked below like any
                // other press, by their own rule.
                if (const auto an = f.anchor_of.find(i); an != f.anchor_of.end() && rule == "anchor") {
                    REQUIRE_FALSE(aim.is_null());
                    CHECK(ms + aim.get<double>() == judge_at(f.timed[an->second].t.anchor_judge_ms));
                    continue;
                }
                const Band b = band_of(*press);
                if (held_by_step(*press)) {
                    CHECK(aim.is_null());
                    continue;
                }
                if (late_gem(*press)) {
                    REQUIRE_FALSE(aim.is_null());
                    const double judged = ms + aim.get<double>();
                    // The latest limit it must clear: the end with its anchor
                    // the margin late, its owner's band front (the file's
                    // band is its solved range, which already holds the
                    // margin), and where it can first reach its note.
                    const double earliest =
                        std::max({f.late_end.at(i), owner_band(cs, f, i, *press).from_ms, f.reach[i]});
                    // Its solved range starts the margin past that limit.
                    CHECK(press->at("earliest_ms").get<double>() == doctest::Approx(earliest + m));
                    if (rule != "squeeze_out_late" && ms - earliest >= m) {
                        // On time is already the margin or more past every
                        // limit, so it sits on no limit plus the margin.
                        ++untimed_on_time;
                        CHECK(aim.get<double>() == 0.0);
                        continue;
                    }
                    ++(rule == "squeeze_out_late" ? late_gems : untimed_moved);
                    CHECK(judged == judge_at(earliest + m));
                    CHECK(replay_keeps_margin(cs.replay.result, f.chords, i, judged,
                                              cs.schedule.at("margin_ms").get<double>(), f.late_end.at(i)));
                } else if (end_judged(*press)) {
                    // Its band is its solved range, which already ends the
                    // margin before the end or deadline that judges it
                    // (check_in_owner). It aims on its chord's time when that
                    // is inside the range, and has no aim when its time is
                    // on the range's back or later.
                    if (aim.is_null()) {
                        ++end_past;
                        CHECK(ms >= b.to_ms);
                    } else if (ms >= b.from_ms) {
                        CHECK(ms < b.to_ms);
                        ++end_far;
                        CHECK(aim.get<double>() == 0.0);
                    }
                } else {
                    REQUIRE_FALSE(aim.is_null());
                    if (ms >= b.from_ms && ms <= b.to_ms) {
                        ++at_chart_time;
                        CHECK(aim.get<double>() == 0.0);
                    }
                }
            }
        }
    }
    CHECK_MESSAGE(at_chart_time > 0, "no corpus press aims at its chord's time");
    CHECK_MESSAGE(late_gems > 0, "no corpus path has a squeeze-out's late gem");
    CHECK_MESSAGE(untimed_on_time + untimed_moved > 0, "no corpus path has a squeeze-out that needs no timing");
    CHECK_MESSAGE(end_far > 0, "no corpus press judged by an end is the margin or more before it");
    CHECK_MESSAGE(end_past > 0, "no corpus press judged by an end is on it or past it");
}

TEST_CASE("schedule from engine: at margin 0 every press keeps every limit it depends on") {
    // The same corpus paths scheduled at margin 0. Margin 0 is no extra room
    // past each real limit, not dropping a limit: a press keeps every limit it
    // depends on. So each press's solved range lies inside its owner's band
    // (owner_band: window_band, end_band, late_gem_band or the split's band)
    // from no earlier than where it can first reach its note (reach, the
    // opening of its own chord's and every earlier chord's window, TM-50)
    // (check_in_owner at margin 0); a squeeze-out's late gem starts no
    // earlier than the end it clears; an aimed press aims inside its solved
    // range; and a press with no aim has its chord's time at or past its
    // range's back, or a solved latest that carries steps. Fails if a limit is dropped (a late gem before its end or
    // its reach, a range past its owner's band), or if a file records another
    // margin.
    const CorpusSchedules& all = corpus_schedules_at_zero();
    report_corpus_failures(all);
    int late = 0, aimed = 0, held = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        REQUIRE(cs.schedule.at("margin_ms").get<double>() == 0.0);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            const double ms = cs.replay.result.chords[i].ms;
            for (const json* press : list) {
                const std::string rule = press->at("rule").get<std::string>();
                INFO("chord " << i << " " << rule);
                const Band owner = owner_band(cs, f, i, *press);
                const json& aim = press->at("aim_ms");
                check_in_owner(*press, owner, f.reach[i], 0.0);
                if (rule == "anchor") continue;
                if (late_gem(*press)) {
                    ++late;
                    if (held_by_step(*press)) {
                        CHECK(aim.is_null());
                        continue;
                    }
                    REQUIRE_FALSE(aim.is_null());
                    // At margin 0 the end it clears is its end at its
                    // anchor's aim, so its earliest point is the latest of
                    // that end, its owner's front and its reach, and no later.
                    const double earliest = std::max({f.late_end.at(i), owner.from_ms, f.reach[i]});
                    CHECK(press->at("earliest_ms").get<double>() >= earliest);
                    CHECK(ms + aim.get<double>() >= press->at("earliest_ms").get<double>());
                    continue;
                }
                if (!aim.is_null()) {
                    ++aimed;
                    const double judged = ms + aim.get<double>();
                    CHECK(judged >= press->at("earliest_ms").get<double>());
                    CHECK(judged <= press->at("latest_ms").get<double>());
                    continue;
                }
                // No aim: its chord's time is at or past the last point it
                // can be judged, or another press must follow it before
                // that point.
                ++held;
                CHECK((ms >= press->at("latest_ms").get<double>() || held_by_step(*press)));
            }
        }
    }
    CHECK_MESSAGE(late > 0, "no corpus path has a squeeze-out's late gem");
    CHECK_MESSAGE(aimed > 0, "no corpus press has an aim");
    CHECK_MESSAGE(held > 0, "no corpus press is without an aim");
}

TEST_CASE("schedule from engine: every aim and band lies inside its chord's window") {
    // On every corpus path, each press's band, and its judge time when it has
    // an aim, lie inside its chord's window_band. Fails if the margin pushes
    // a press out of its own window.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int presses = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            const double ms = cs.replay.result.chords[i].ms;
            const Band w = window_band(ms, f.chords.sides_ms[i]);
            for (const json* press : list) {
                INFO("chord " << i << " " << press->at("rule").get<std::string>());
                ++presses;
                const Band b = band_of(*press);
                CHECK(b.from_ms >= w.from_ms);
                CHECK(b.to_ms <= w.to_ms);
                if (press->at("aim_ms").is_null()) continue;
                const double judged = ms + press->at("aim_ms").get<double>();
                CHECK(judged >= w.from_ms);
                CHECK(judged <= w.to_ms);
            }
        }
    }
    CHECK(presses > 0);
}

TEST_CASE("schedule from engine: on one pad no two aimed presses are out of chart order") {
    // On every corpus path, each pad's written presses, with the file's
    // "presses_at_one_point" read as just after (aimed_by_pad), pass the
    // engine's guard (pad_press_order_failure). A press has no aim only when
    // its chord's time is at or past the last point it can be judged (its
    // solved range's back, "latest_ms"), or when that point carries steps
    // ("latest_steps" below 0). The same checks run on a written chart whose late gem is
    // aimed after the next chord's time on its pad (late_gem_before_a_kick),
    // where the solver must hold that chord behind it. Fails if a pad's
    // presses are out of order, if a press with time left before its chord's
    // time drops its aim, or if the list is not read as just after.
    const auto check_path = [](const CorpusSchedule& cs) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [pad, hits] : aimed_by_pad(cs.schedule, f.chords)) {
            INFO("pad " << pad);
            CHECK_FALSE(pad_press_order_failure(f.chords, hits).has_value());
        }
        for (const auto& [i, list] : f.presses) {
            for (const json* press : list) {
                if (!press->at("aim_ms").is_null()) continue;
                INFO("chord " << i << " " << press->at("rule").get<std::string>());
                CHECK((cs.replay.result.chords[i].ms >= press->at("latest_ms").get<double>() || held_by_step(*press)));
            }
        }
    };
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    for (const CorpusSchedule& cs : all.paths) check_path(cs);

    const WrittenPath w = late_gem_before_a_kick();
    CorpusSchedule written;
    written.chart = "the written chart late_gem_before_a_kick";
    written.song = &w.song;
    written.acts = {&w.act};
    written.replay.result = replay_path(w.song, {});
    written.schedule = schedule::schedule_json(w.song, written.acts, written.replay.result, w.rules, kTestFillRule, kMargin);
    check_path(written);
}

TEST_CASE("schedule from engine: every press whose solved range holds its chord's time is aimed on it") {
    // On every corpus path at the default margin: a press with an aim whose
    // solved range (earliest_ms to latest_ms) holds its chord's time aims on
    // that time (aim 0), whatever its rule. Plain presses are the bulk of it:
    // the margin rule keeps the margin past a window's front, a whole window
    // side before the chord's time, so it moves none of them. Fails if the
    // margin rule or the solver moves a press that had room on time, and by
    // name when the corpus holds no plain press checked.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int plain = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        std::map<int, double> ms_of;  // chord index -> its time
        for (const json& row : cs.schedule.at("chords")) ms_of[row.at("index").get<int>()] = row.at("ms").get<double>();
        for (const json& p : cs.schedule.at("presses")) {
            if (p.at("aim_ms").is_null()) continue;
            const int chord = p.at("chord").get<int>();
            const double ms = ms_of.at(chord);
            if (ms < p.at("earliest_ms").get<double>() || ms > p.at("latest_ms").get<double>()) continue;
            const std::string rule = p.at("rule").get<std::string>();
            INFO("chord " << chord << " " << rule);
            if (rule == "plain") ++plain;
            CHECK(p.at("aim_ms").get<double>() == 0.0);
        }
    }
    CHECK_MESSAGE(plain > 0, "no corpus plain press has its chord's time in its solved range");
}

TEST_CASE("schedule from engine: no corpus path the old schedule wrote stops with a press that has no fit") {
    // No path is lost: the corpus walk passes over every path whose schedule
    // stops with a press that has no fit (test::corpus_path_schedule, by the
    // stop's type schedule::NoFitStop). The schedule before the solver wrote
    // every corpus path at the default settings but one, Green Day -
    // Burnout's, which it stopped on chord 299's late gem. So every no-fit
    // stop must be that path's, naming chord 299 in both its chord list and
    // its line. A path that newly stops fails here and is reported to the
    // user, never added to this case.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    const std::string burnout = corpus::chart_named("Green Day - Burnout");
    REQUIRE_FALSE(burnout.empty());
    for (const ChartNoFitStop& m : all.no_fit_stops) {
        const std::string line = m.stop.what();
        INFO(m.chart << ": " << line);
        CHECK(m.chart == burnout);
        CHECK(std::find(m.stop.chord_indices.begin(), m.stop.chord_indices.end(), 299) != m.stop.chord_indices.end());
        for (const int chord : m.stop.chord_indices) CHECK(says(line, "chord " + std::to_string(chord) + "'s"));
    }
}

TEST_CASE("schedule from engine: plain, anchor and needs_no_timing presses keep their band and aim") {
    // On every corpus path. An anchor's press is judged at one point inside
    // its chord's window_band: its aim is on it, and its written band starts
    // there (the anchor cases below say where the point is and where the band
    // ends). A plain
    // press, and a squeeze-out's inside gems that need no timing, keep their
    // chord's whole window as their engine band: each keeps an aim unless its
    // solved latest carries steps (its chord's time is inside that window),
    // its written band is its solved range inside that window, from no
    // earlier than the margin after where it can first reach its note, and
    // its aim lies in that range. A squeeze-in that needs no timing is judged by its end
    // (end_judged), so the end cases cover it, and a squeeze-out's late gems
    // that need no timing are the late-gem cases'. Fails if a plain press
    // drops its aim, leaves its window, or is aimed outside its solved range,
    // and by name when the corpus holds no press of a kind.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int anchors = 0, no_timing = 0, plain = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            const double ms = cs.replay.result.chords[i].ms;
            const Band window = window_band(ms, f.chords.sides_ms[i]);
            for (const json* press : list) {
                const std::string rule = press->at("rule").get<std::string>();
                if (rule != "anchor" && rule != "needs_no_timing" && rule != "plain") continue;
                if (end_judged(*press)) continue;
                INFO("chord " << i << " " << rule);
                const json& aim = press->at("aim_ms");
                if (rule != "anchor" && held_by_step(*press)) {
                    CHECK(aim.is_null());
                    CHECK(band_of(*press).from_ms >= window.from_ms);
                    CHECK(band_of(*press).to_ms <= window.to_ms);
                    continue;
                }
                REQUIRE_FALSE(aim.is_null());
                const double judged = ms + aim.get<double>();
                const Band b = band_of(*press);
                CHECK(b.from_ms >= window.from_ms);
                CHECK(b.to_ms <= window.to_ms);
                if (rule == "anchor") {
                    ++anchors;
                    REQUIRE(f.anchor_of.count(i) > 0);
                    CHECK(b.from_ms == press->at("earliest_ms").get<double>());
                    CHECK(judged == judge_at(b.from_ms));
                    continue;
                }
                (rule == "plain" ? plain : no_timing) += 1;
                CHECK(b.from_ms >= f.reach[i] + kMargin);
                CHECK(judged >= b.from_ms);
                CHECK(judged <= b.to_ms);
            }
        }
    }
    CHECK_MESSAGE(anchors > 0, "no corpus path has an anchor press");
    CHECK_MESSAGE(no_timing > 0, "no corpus path has a squeeze-out's inside gem that needs no timing");
    CHECK_MESSAGE(plain > 0, "no corpus path has a plain press");
}

TEST_CASE("schedule from engine: each activation carries clamp_tick from its own accessor") {
    // On every corpus path: each activation's "clamp_tick" key is
    // Activation::clamp_tick, or null when it gives none.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int clamped = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const json& rows = cs.schedule.at("activations");
        REQUIRE(rows.size() == cs.acts.size());
        for (size_t a = 0; a < cs.acts.size(); ++a) {
            INFO("activation " << a);
            const std::optional<int64_t> want = cs.acts[a]->clamp_tick();
            const json& got = rows[a].at("clamp_tick");
            if (!want) {
                CHECK(got.is_null());
                continue;
            }
            ++clamped;
            REQUIRE_FALSE(got.is_null());
            CHECK(got.get<int64_t>() == *want);
        }
    }
    CHECK(clamped > 0);
}

// ---- the wrong-pad press for a fill whose gem is left out -------------------

namespace {

// One skip_fill press of a scheduled path: its fill chord's place and its row.
struct SkipPress {
    size_t chord = 0;
    const json* row = nullptr;
};

// Every skip_fill press of a path's facts `f`, with its chord's place.
std::vector<SkipPress> skip_presses(const PathFacts& f) {
    std::vector<SkipPress> out;
    for (const auto& [i, list] : f.presses)
        for (const json* p : list)
            if (p->at("rule").get<std::string>() == "skip_fill") out.push_back({i, p});
    return out;
}

// The pads of chord place `i`'s gems, each its lane_bit.
std::set<uint32_t> pads_of(const Song& song, size_t i) {
    std::set<uint32_t> out;
    for (const ChordNote& note : song.sequence.at(i).chord.note_list(true)) out.insert(lane_bit(note));
    return out;
}

// The widest window side of any chord: no chord's window reaches farther
// than this from its own time.
double widest_side(const ChordTimes& chords) {
    double out = 0.0;
    for (double s : chords.sides_ms) out = std::max(out, s);
    return out;
}

// Calls `check` once for each skip_fill press of every corpus path, with the
// path and its facts, and fails by name when the corpus holds none, so a case
// built on it never passes on nothing.
void for_each_corpus_skip_press(
    const std::function<void(const CorpusSchedule&, const PathFacts&, const SkipPress&)>& check) {
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int checked = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const SkipPress& sp : skip_presses(f)) {
            ++checked;
            check(cs, f, sp);
        }
    }
    CHECK_MESSAGE(checked > 0, "no corpus path holds a skip_fill press");
}

// Every press row of `s` for chord index `chord` under rule `rule`.
std::vector<const json*> chord_presses_under(const json& s, int chord, const std::string& rule) {
    std::vector<const json*> out;
    for (const json& p : s.at("presses"))
        if (p.at("chord").get<int>() == chord && p.at("rule").get<std::string>() == rule) out.push_back(&p);
    return out;
}

}  // namespace

TEST_CASE("schedule from engine: every chord with a gem left out has exactly one skip_fill press") {
    // On every corpus path: each chord row marked declined (the fill's gem is
    // left out, as every passed-over fill's is) has exactly one skip_fill press, and no
    // other chord has one. The press has no gems and names one pad. Fails by
    // name when no corpus path leaves a fill's gem out, so it never passes on
    // nothing.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int declined = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        std::map<int, int> skips;  // chord index -> its skip_fill presses
        for (const json& p : cs.schedule.at("presses")) {
            if (p.at("rule").get<std::string>() != "skip_fill") continue;
            ++skips[p.at("chord").get<int>()];
            CHECK(p.at("gems").empty());
            CHECK(p.contains("pad"));
        }
        for (const json& row : cs.schedule.at("chords")) {
            const int idx = row.at("index").get<int>();
            INFO("chord " << idx);
            const bool is_declined = row.at("declined").get<bool>();
            if (is_declined) ++declined;
            CHECK(skips[idx] == (is_declined ? 1 : 0));
        }
    }
    CHECK_MESSAGE(declined > 0, "no corpus path leaves a fill's gem out, so no skip_fill press was checked");
}

TEST_CASE("schedule from engine: a skip_fill pad is on no later chord whose window has opened") {
    // On every corpus path: for each skip_fill press, every later chord whose
    // window opens at or before the fill chord's time (first_judge_ms; equal
    // is inside, TM-27) has no gem on the press's pad (lane_bit). The test
    // asks the owners itself, and fails naming the chord and pad. The corpus
    // holds no skipped fill with such a later chord, so this sweep may check
    // no neighbour at all; the next case writes a chart that has one, and that
    // case is what guarantees the rule is checked.
    for_each_corpus_skip_press([](const CorpusSchedule& cs, const PathFacts& f, const SkipPress& sp) {
        const std::vector<ReplayChord>& rc = cs.replay.result.chords;
        const double widest = widest_side(f.chords);
        const uint32_t pad = sp.row->at("pad").get<uint32_t>();
        const double t = rc[sp.chord].ms;
        for (size_t j = sp.chord + 1; j < rc.size() && rc[j].ms - widest <= t; ++j) {
            if (first_judge_ms(rc[j].ms, f.chords.sides_ms[j]) > t) continue;
            INFO("fill chord " << rc[sp.chord].index << ", pad " << pad << ", later chord " << rc[j].index);
            CHECK(pads_of(*cs.song, j).count(pad) == 0);
        }
    });
}

TEST_CASE("schedule from engine: a skip_fill pad avoids a later chord whose window has opened, on a written chart") {
    // Chord 4 (Red, tick 3000) is a fill the activation passes over with time
    // to spare, so its gem is left out and it gets a skip_fill press at its
    // own time. Chord 5 (a Kick alone, tick 3010) is later, and its window has
    // opened by chord 4's time. The same chart with chord 5 moved to tick
    // 3300, where its window is still shut at chord 4's time, has its
    // skip_fill press on the Kick: so the Kick is the pad the schedule picks
    // when no open window holds it. With chord 5 at tick 3010 the press must
    // not be on the Kick. Fails if it is.
    auto fill_with_kick_at = [](int64_t kick_tick) {
        Song song = plain_song({0, 768, 1536, 2304, 3000, kick_tick, 3840});
        song.sequence[5].chord = Chord{};
        song.sequence[5].chord.add_note(NoteColor::Kick);
        return song;
    };
    constexpr double figure_ms = 100.0;  // test input: a fill figure with time to spare
    REQUIRE_FALSE(early_fill_needs_timing(figure_ms));
    // The one skip_fill press's pad on `song`, whose fill is chord 4.
    auto skip_pad = [&](const Song& song) {
        Activation act = activation_at(song, 768, {{768, 1500, SpEndKind::Activation}});
        act.skipped_fill_ticks = {3000};
        act.skipped_fill_e_offsets = {figure_ms};
        const ReplayResult replay = replay_path(song, {});
        const std::string line = stop_line(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
        INFO(line);
        REQUIRE(line.empty());
        const json s = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
        const std::vector<const json*> skip = chord_presses_under(s, 4, "skip_fill");
        REQUIRE(skip.size() == 1);
        return skip[0]->at("pad").get<uint32_t>();
    };

    // The control: chord 5's window is shut at chord 4's time, and the pick
    // is the Kick.
    const Song shut = fill_with_kick_at(3300);
    const ChordTimes shut_chords = chord_times(shut);
    REQUIRE(first_judge_ms(shut_chords.ms[5], shut_chords.sides_ms[5]) > shut_chords.ms[4]);
    const uint32_t kick = lane_bit(shut.sequence[5].chord.note_list(true)[0]);
    REQUIRE(skip_pad(shut) == kick);

    // The case: chord 5's window has opened by chord 4's time (equal is
    // inside, TM-27), so its Kick is taken.
    const Song open = fill_with_kick_at(3010);
    const ChordTimes open_chords = chord_times(open);
    REQUIRE(first_judge_ms(open_chords.ms[5], open_chords.sides_ms[5]) <= open_chords.ms[4]);
    const uint32_t pad = skip_pad(open);
    CHECK(pad != kick);
    CHECK(pad != lane_bit(open.sequence[4].chord.activation_note()));
}

TEST_CASE("schedule from engine: a skip_fill pad is never its chord's activation gem's or a kept gem's") {
    // On every corpus path: a skip_fill press's pad is not the pad of the gem
    // Chord::activation_note names on its chord, and not the pad of any other
    // gem of that chord, kept or not (lane_bit).
    for_each_corpus_skip_press([](const CorpusSchedule& cs, const PathFacts&, const SkipPress& sp) {
        const uint32_t pad = sp.row->at("pad").get<uint32_t>();
        const Chord& chord = cs.song->sequence.at(sp.chord).chord;
        INFO("chord " << cs.replay.result.chords[sp.chord].index << ", pad " << pad);
        CHECK(pad != lane_bit(chord.activation_note()));
        CHECK(pads_of(*cs.song, sp.chord).count(pad) == 0);
    });
}

TEST_CASE("schedule from engine: a skip_fill press aims at its chord's time inside the chord's whole window") {
    // On every corpus path: a skip_fill press's aim is 0 off its chord's time,
    // and its band is the chord's window_band.
    for_each_corpus_skip_press([](const CorpusSchedule& cs, const PathFacts& f, const SkipPress& sp) {
        INFO("chord " << cs.replay.result.chords[sp.chord].index);
        const json& aim = sp.row->at("aim_ms");
        REQUIRE_FALSE(aim.is_null());
        CHECK(aim.get<double>() == 0.0);
        check_band(*sp.row, window_band(cs.replay.result.chords[sp.chord].ms, f.chords.sides_ms[sp.chord]));
    });
}

TEST_CASE("schedule from engine: a skip_fill pad avoids an earlier chord whose press is still due") {
    // Chord 4 (a Kick alone, tick 3072) is squeezed out against the end at
    // tick 3090, so its late press is due at the end as the anchor's early
    // press moves it, which is still after chord 5's time. Chord 5 (a Yellow
    // tom alone, tick 3076) is a fill the activation passes over with time to
    // spare, so its gem is left out and it gets a skip_fill press at its own
    // time. Chord 4's window is still open then and its press is not yet due,
    // so its Kick is taken: the first free pad in lane-bit order is past it.
    // Fails if the skip_fill press is on the Kick.
    Song song = plain_song({0, 768, 1536, 2304, 3072, 3076, 3840});
    song.sequence[4].chord = Chord{};
    const ChordNote kick = song.sequence[4].chord.add_note(NoteColor::Kick);
    song.sequence[5].chord = Chord{};
    song.sequence[5].chord.add_note(NoteColor::Yellow);
    Activation act =
        activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3090, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3090));
    act.sqout_tick = 3072;
    constexpr double figure_ms = 100.0;  // test input: a fill figure with time to spare
    REQUIRE_FALSE(early_fill_needs_timing(figure_ms));
    act.skipped_fill_ticks = {3076};
    act.skipped_fill_e_offsets = {figure_ms};
    const core::Rules rules = rules_with(core::SqOutRule::FirstNote);
    const ReplayResult replay = replay_path(song, {});
    const std::string line = stop_line(song, {&act}, replay, rules, kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(song, {&act}, replay, rules, kTestFillRule, kMargin);
    const ChordTimes chords = chord_times(song);
    const double fill_ms = replay.chords[5].ms;

    // The case's premises, from the file and the window's owner: chord 4's
    // late press is due at or after chord 5's time, and chord 4's window is
    // still open then.
    const std::vector<const json*> late = chord_presses_under(s, 4, "squeeze_out_late");
    REQUIRE(late.size() == 1);
    REQUIRE_FALSE(late[0]->at("aim_ms").is_null());
    REQUIRE(replay.chords[4].ms + late[0]->at("aim_ms").get<double>() >= fill_ms);
    REQUIRE(last_judge_ms(replay.chords[4].ms, chords.sides_ms[4]) >= fill_ms);

    const std::vector<const json*> skip = chord_presses_under(s, 5, "skip_fill");
    REQUIRE(skip.size() == 1);
    const uint32_t pad = skip[0]->at("pad").get<uint32_t>();
    CHECK(pad != lane_bit(kick));
    CHECK(pad != lane_bit(song.sequence[5].chord.activation_note()));
}

TEST_CASE("schedule from engine: a skipped fill with no free pad stops naming the chord") {
    // Chord 4 (Red, tick 3000) is a fill passed over with time to spare.
    // Chords 5 (tick 3004: Kick and the Yellow, Blue and Green toms) and 6
    // (tick 3008: the Yellow, Blue and Green cymbals) have their windows open
    // at chord 4's time, so every pad is on a gem of an open window and no
    // wrong-pad press is free. The schedule stops and names chord 4.
    Song song = plain_song({0, 768, 1536, 2304, 3000, 3004, 3008, 3840});
    Chord toms;
    for (NoteColor c : {NoteColor::Kick, NoteColor::Yellow, NoteColor::Blue, NoteColor::Green}) toms.add_note(c);
    Chord cymbals;
    for (NoteColor c : {NoteColor::Yellow, NoteColor::Blue, NoteColor::Green}) set_lane_flag(cymbals.add_note(c));
    song.sequence[5].chord = toms;
    song.sequence[6].chord = cymbals;
    Activation act = activation_at(song, 768, {{768, 1500, SpEndKind::Activation}});
    constexpr double figure_ms = 100.0;  // test input: a fill figure with time to spare
    REQUIRE_FALSE(early_fill_needs_timing(figure_ms));
    act.skipped_fill_ticks = {3000};
    act.skipped_fill_e_offsets = {figure_ms};
    // The case's premise, from the window's owner: both chords' windows have
    // opened by chord 4's time.
    const ReplayResult replay = replay_path(song, {});
    const ChordTimes chords = chord_times(song);
    REQUIRE(first_judge_ms(replay.chords[5].ms, chords.sides_ms[5]) <= replay.chords[4].ms);
    REQUIRE(first_judge_ms(replay.chords[6].ms, chords.sides_ms[6]) <= replay.chords[4].ms);
    const std::string line = stop_line(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 4 is a skipped fill"));
    CHECK(says(line, "no wrong-pad press is free"));
}

TEST_CASE("schedule from engine: a skipped fill whose window overlaps another activation gem's stops naming both") {
    // Chords 4 (tick 3000) and 5 (tick 3010) are both fills passed over with
    // time to spare, so both gems are left out and their windows overlap. The
    // game gives a leftover press to the later activation gem (TM-50), so the
    // schedule stops and names both chords.
    const Song song = plain_song({0, 768, 1536, 2304, 3000, 3010, 3840});
    Activation act = activation_at(song, 768, {{768, 1500, SpEndKind::Activation}});
    constexpr double figure_ms = 100.0;  // test input: a fill figure with time to spare
    REQUIRE_FALSE(early_fill_needs_timing(figure_ms));
    act.skipped_fill_ticks = {3000, 3010};
    act.skipped_fill_e_offsets = {figure_ms, figure_ms};
    const ReplayResult replay = replay_path(song, {});
    const ChordTimes chords = chord_times(song);
    REQUIRE(first_judge_ms(replay.chords[5].ms, chords.sides_ms[5]) <= last_judge_ms(replay.chords[4].ms, chords.sides_ms[4]));
    const std::string line = stop_line(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 4 is a skipped fill"));
    CHECK(says(line, "overlaps the window of chord 5"));
}

// ---- nothing is walked, on a chart the test writes -------------------------

TEST_CASE("schedule from engine: a same-pad stream before an end note aims on its chart times or goes at its front") {
    // A Red stream (ticks 2960 to 2992, 8 ticks apart) runs up to a Red chord
    // on the activation's end at tick 3000, all on one pad. The end chord is
    // paid inside on its end, so its owner's band is end_band at that end and
    // its chart time is that band's last point: it has no aim, and its
    // written range ends the margin before the end. A stream press that must
    // go down before a later one by the same edge ("latest_steps" below 0)
    // has no aim and goes at its front; every other press aims at its own
    // chart time. Fails if a stream press keeps an aim with steps on its
    // latest, if any other aim is not its chart time, if no stream press is
    // held that way, or if the end chord's range reaches the end itself.
    const Song song = plain_song({0, 768, 1536, 2304, 2960, 2968, 2976, 2984, 2992, 3000, 3840});
    const Activation act = activation_at(song, 768, {{768, 3000, SpEndKind::Activation}});
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = 3000;
    const ReplayResult replay = replay_path(song, {w});
    REQUIRE(replay.chords.size() == 11);
    REQUIRE_FALSE(replay.chords[9].paid_by.empty());
    const std::string line = stop_line(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json out = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    const double end_ms = song.timecode(3000).ms();
    int stream = 0, held = 0;
    bool end_pressed = false;
    for (const json& p : out.at("presses")) {
        const size_t i = p.at("chord").get<size_t>();
        INFO("chord " << i);
        if (i == 9) {
            end_pressed = true;
            CHECK(p.at("aim_ms").is_null());
            CHECK(p.at("band").at("to_ms").get<double>() == end_ms - out.at("margin_ms").get<double>());
            continue;
        }
        if (i >= 4) ++stream;
        if (held_by_step(p)) {
            ++held;
            CHECK(p.at("aim_ms").is_null());
            continue;
        }
        REQUIRE_FALSE(p.at("aim_ms").is_null());
        CHECK(p.at("aim_ms").get<double>() == 0.0);
    }
    CHECK(end_pressed);
    CHECK(stream == 6);  // chords 4 to 8 and the one after the end, chord 10
    CHECK(held > 0);     // the stream's line behind the end chord
}

// ---- the margin on one pad, on charts the test writes ----------------------

TEST_CASE("schedule from engine: two same-pad presses within the margin of one end go from their fronts, neither on the margin point") {
    // The shape of a real pair (two Red chords both judged by one end, both
    // closer to it than the margin), at 480 ticks a beat so the two fit
    // inside the margin: Red at ticks 7196 and 7198, the activation's end at
    // tick 7200 (a Yellow chord). Both ranges end the margin before the end.
    // The later's chord time is past its range, so it has no aim; the earlier
    // must go down before the later by that same edge, so its latest carries
    // a step and it has no aim either. Each goes on the first read inside its
    // range, the earlier placed no later than the later. Fails if either is
    // aimed (onto the margin point, where a pair stacks), if a range reaches
    // past the margin before the end, or if the earlier is placed after the
    // later.
    const double m = kMargin;
    Song song(480);  // 120 BPM, 1.042 ms a tick
    song.bpm_changes[0] = 120.0;
    song.build_timing();
    const std::vector<std::pair<int64_t, NoteColor>> notes{
        {0, NoteColor::Red},    {1920, NoteColor::Red},    {3840, NoteColor::Red}, {5760, NoteColor::Red},
        {7196, NoteColor::Red}, {7198, NoteColor::Red}, {7200, NoteColor::Yellow}, {9600, NoteColor::Red}};
    song.sequence.resize(notes.size());
    for (size_t k = 0; k < notes.size(); ++k) {
        song.sequence[k].timecode = song.timecode(notes[k].first);
        song.sequence[k].chord.add_note(notes[k].second);
    }
    const Activation act = activation_at(song, 1920, {{1920, 7200, SpEndKind::Activation}});
    ReplayWindow w;
    w.act_tick = 1920;
    w.deact_tick = 7200;
    const ReplayResult replay = replay_path(song, {w});
    const std::string line = stop_line(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    const double end_ms = song.timecode(7200).ms();
    const std::vector<const json*> earlier = chord_presses_under(s, 4, "sp_end");
    const std::vector<const json*> later = chord_presses_under(s, 5, "sp_end");
    // The case's premises: both are end-judged presses whose written range
    // ends the margin before the end (the earlier one's just before the
    // later's, which is the same song time), and both chords are closer to
    // the end than the margin.
    REQUIRE(earlier.size() == 1);
    REQUIRE(later.size() == 1);
    REQUIRE(band_of(*earlier[0]).to_ms == end_ms - m);
    REQUIRE(band_of(*later[0]).to_ms == end_ms - m);
    REQUIRE(end_ms - replay.chords[4].ms < m);
    REQUIRE(end_ms - replay.chords[5].ms < m);

    CHECK(later[0]->at("aim_ms").is_null());
    CHECK(earlier[0]->at("aim_ms").is_null());
    CHECK(earlier[0]->at("latest_steps").get<int>() < 0);
    CHECK(earlier[0]->at("latest_ms").get<double>() <= end_ms - m);
    CHECK(later[0]->at("latest_ms").get<double>() <= end_ms - m);
    CHECK(placed_at(*earlier[0], replay.chords[4].ms) <= placed_at(*later[0], replay.chords[5].ms));
}

TEST_CASE("schedule from engine: a press after a late gem on its pad is held behind it") {
    // The shape of a real pair (late_gem_before_a_kick): chord 4's late gem's
    // range starts after chord 5's time, on the same pad. On one pad presses
    // go in chart order, so the solver holds chord 5 behind the late gem: its
    // earliest point is no earlier than the late gem's, it is placed (at its
    // aim, or its range's first point with none) no earlier than the late
    // gem, and when the two share one time the file's
    // "presses_at_one_point" names chord 5 after chord 4. Fails if chord 5 is
    // placed before the late gem, if the list leaves out a pair placed at one
    // time, or if the guard, reading that list as just after, finds the pad
    // out of order.
    const WrittenPath w = late_gem_before_a_kick();
    const Song& song = w.song;
    const Activation& act = w.act;
    const core::Rules& rules = w.rules;
    const ReplayResult replay = replay_path(song, {});
    const std::string line = stop_line(song, {&act}, replay, rules, kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(song, {&act}, replay, rules, kTestFillRule, kMargin);
    const ChordTimes chords = chord_times(song);
    const std::vector<const json*> late = chord_presses_under(s, 4, "squeeze_out_late");
    const std::vector<const json*> plain = chord_presses_under(s, 5, "plain");
    REQUIRE(late.size() == 1);
    REQUIRE(plain.size() == 1);
    // The case's premise: the late gem's range starts at or after chord 5's
    // time.
    REQUIRE(late[0]->at("earliest_ms").get<double>() >= replay.chords[5].ms);

    const double late_judged = placed_at(*late[0], replay.chords[4].ms);
    const double plain_judged = placed_at(*plain[0], replay.chords[5].ms);
    CHECK(plain[0]->at("earliest_ms").get<double>() >= late[0]->at("earliest_ms").get<double>());
    CHECK(plain_judged >= late_judged);
    CHECK(band_of(*plain[0]).to_ms <= last_judge_ms(replay.chords[5].ms, chords.sides_ms[5]));
    if (plain_judged == late_judged) {
        bool listed = false;
        for (const json& e : s.at("presses_at_one_point"))
            listed = listed || (e.at("chord").get<int>() == 5 && e.at("after_chord").get<int>() == 4);
        CHECK(listed);
    }
    CHECK_FALSE(pad_order_failure(s, chords).has_value());
}

TEST_CASE("schedule from engine: an end-judged press on its end goes from the margin after the later of its own and an earlier chord's opening") {
    // The shape of chords 32382 and 32383 on LS1: a squeeze-out (Red and a
    // Kick) whose end is its own tick 3072, so its inside Red is judged by an
    // end on or before its time and has no aim. In the first chart a Blue
    // chord sits 8 ticks before it, with a Yellow chord 8 ticks before that,
    // so the Blue chord's window is narrower than the squeeze's and opens
    // after the squeeze's own window does: the Red may go from the margin
    // after the Blue chord's opening. In the second chart the two are gone,
    // and the Red's own front edge is the latest limit. Fails if the earlier
    // chord's opening is dropped (the first chart), and fails if the own
    // front edge is dropped (the second, where the band would keep
    // end_band's front with no margin).
    const double m = kMargin;
    const core::Rules rules = rules_with(core::SqOutRule::FirstNote);
    for (const bool neighbours : {true, false}) {
        INFO((neighbours ? "with the narrower chord before it" : "with no chord near it"));
        Song song = plain_song(neighbours ? std::vector<int64_t>{0, 768, 1536, 2304, 3056, 3064, 3072, 3840}
                                          : std::vector<int64_t>{0, 768, 1536, 2304, 3072, 3840});
        const size_t sq = neighbours ? 6 : 4;
        if (neighbours) {
            song.sequence[4].chord = Chord{};
            song.sequence[4].chord.add_note(NoteColor::Yellow);
            song.sequence[5].chord = Chord{};
            song.sequence[5].chord.add_note(NoteColor::Blue);
        }
        song.sequence[sq].chord.add_note(NoteColor::Kick);
        Activation act =
            activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3072, SpEndKind::Clamped}});
        act.sqinouts.push_back(squeeze_out(song, 3072, 3072));
        act.sqout_tick = 3072;
        REQUIRE_FALSE(act.sqinouts[0].needs_no_timing());
        const ReplayResult replay = replay_path(song, {});
        const std::string line = stop_line(song, {&act}, replay, rules, kTestFillRule, kMargin);
        INFO(line);
        REQUIRE(line.empty());
        const json s = schedule::schedule_json(song, {&act}, replay, rules, kTestFillRule, kMargin);
        const ChordTimes chords = chord_times(song);
        const std::vector<const json*> inside = chord_presses_under(s, static_cast<int>(sq), "squeeze_out_inside");
        REQUIRE(inside.size() == 1);
        const double ms = replay.chords[sq].ms;
        const double side = chords.sides_ms[sq];
        const Band b = band_of(*inside[0]);
        // The case's premises, from the owners: the Red is on or past the end
        // it is judged by, so it has no aim; and which opening is latest.
        REQUIRE(ms >= b.to_ms);
        REQUIRE(inside[0]->at("aim_ms").is_null());
        const double own = first_judge_ms(ms, side);
        const double before = first_judge_ms(replay.chords[sq - 1].ms, chords.sides_ms[sq - 1]);
        if (neighbours) REQUIRE(before > own);
        else REQUIRE(own > before);

        CHECK(b.from_ms == judge_at((neighbours ? before : own) + m));
        CHECK_FALSE(b.from_strict);
        CHECK(replay_keeps_margin(replay, chords, sq, b.from_ms, s.at("margin_ms").get<double>()));
        CHECK(b.to_ms <= last_judge_ms(ms, side));
    }
}

// ---- the stop cases, on charts the test writes ---------------------------

namespace {
// Defined with the anchor cases below.
double step_end(const Activation& act, size_t step, double off_ms, const Song& song);
}  // namespace

TEST_CASE("schedule from engine: a Red press just before an anchor judged before its time is held before the anchor") {
    // Chord 2 (Red, tick 1535) sits one tick before chord 3 (Red, tick 1536),
    // the clamp that leads chord 4's squeeze-out early, so the engine's anchor
    // judge time for chord 3 falls before chord 2's time. On the Red pad the
    // two go in chart order, so the solver holds chord 2 a step before the
    // anchor's point: its latest carries a step, so it has no aim and goes at
    // its range's first point, no later than the anchor, and the Red pad
    // passes the guard read with "presses_at_one_point" as just after. Fails
    // if the schedule stops, if the anchor has no aim, if chord 2 keeps an aim
    // or is placed after the anchor, or if any pad fails the guard.
    Song song = plain_song({0, 768, 1535, 1536, 3072, 3840});
    song.sequence[4].chord.add_note(NoteColor::Kick);
    Activation act =
        activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3082, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3082));
    act.sqout_tick = 3072;
    REQUIRE(act.squeeze_anchor_tick(0) == std::optional<int64_t>(1536));
    const ReplayResult replay = replay_path(song, {});
    REQUIRE(replay.chords.size() == 6);
    const ChordTimes chords = chord_times(song);
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, 0, chords, song.timing());
    REQUIRE(g.has_value());
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    REQUIRE(t.anchor_chord == 3);
    REQUIRE(t.anchor_judge_ms <= replay.chords[2].ms);  // the engine's own anchor time, before chord 2
    json s;
    try {
        s = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    } catch (const schedule::NoFitStop& e) {
        FAIL(e.what());
    }
    const std::vector<const json*> red = chord_presses_under(s, 2, "plain");
    const std::vector<const json*> anchor = chord_presses_under(s, 3, "anchor");
    REQUIRE(red.size() == 1);
    REQUIRE(anchor.size() == 1);
    REQUIRE_FALSE(anchor[0]->at("aim_ms").is_null());
    CHECK(red[0]->at("latest_steps").get<int>() < 0);
    CHECK(red[0]->at("aim_ms").is_null());
    CHECK(red[0]->at("latest_ms").get<double>() <= replay.chords[3].ms + anchor[0]->at("aim_ms").get<double>());
    CHECK(placed_at(*red[0], replay.chords[2].ms) <= replay.chords[3].ms + anchor[0]->at("aim_ms").get<double>());
    CHECK_FALSE(pad_order_failure(s, chords).has_value());
}

TEST_CASE("schedule from engine: an end-judged press whose end the anchor's span moves out stays the margin from its earliest point and from the end") {
    // A timed squeeze-in: chord 5 (Red, tick 3046) against the end at tick
    // 3000, led late by the activation's chord 1. Chord 1 has no near
    // neighbour, so its window is wide; chord 5 has a near chord on each side
    // (a Yellow at tick 3036 and a Blue at 3056), so its window is narrow.
    // The equal-room split moves the end late until it sits only a few ms
    // after chord 5's window opens: more than the margin, less than twice it,
    // so at the split's anchor time no judge time is the margin clear of
    // both. The anchor's span lets it be judged later than the split puts
    // it, which moves the end later, so the squeeze-in fits the margin after
    // its opening and the margin before the end that the written anchor time
    // gives. Fails if the schedule stops, if the file keeps the anchor at or
    // before the split's anchor time, or if it puts the squeeze-in less than
    // the margin from either limit.
    const double m = kMargin;
    Song song = plain_song({0, 768, 1536, 2304, 3036, 3046, 3056, 3840});
    song.sequence[4].chord = Chord{};
    song.sequence[4].chord.add_note(NoteColor::Yellow);
    song.sequence[6].chord = Chord{};
    song.sequence[6].chord.add_note(NoteColor::Blue);
    Activation act = activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {3046, 3320, SpEndKind::SqIn}});
    act.sqinouts.push_back(squeeze_in(song, 3046, 3000));
    REQUIRE_FALSE(act.sqinouts[0].needs_no_timing());
    const ReplayResult replay = replay_path(song, {});
    const ChordTimes chords = chord_times(song);
    // The case's premises, from the owners: the squeeze press's band from
    // the engine's split, its own window's opening the latest it can first
    // reach its note, and its end between one and two margins after that.
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, 0, chords, song.timing());
    REQUIRE(g.has_value());
    REQUIRE(g->squeeze_chord == 5);
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    const Band band = split_at_lead(*g, t.lead_ms).squeeze_band;
    const double own = first_judge_ms(replay.chords[5].ms, chords.sides_ms[5]);
    for (size_t k = 0; k < 5; ++k) REQUIRE(first_judge_ms(replay.chords[k].ms, chords.sides_ms[k]) < own);
    REQUIRE(band.to_ms - own < 2 * m);
    REQUIRE(band.to_ms - own >= m);

    json s;
    try {
        s = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    } catch (const schedule::NoFitStop& e) {
        FAIL(e.what());
    }
    const json& sq = s.at("activations")[0].at("squeezes")[0];
    REQUIRE_FALSE(sq.at("anchor_judge_ms").is_null());
    const double judge = sq.at("anchor_judge_ms").get<double>();
    CHECK(judge > t.anchor_judge_ms);
    const double end = step_end(act, *act.squeeze_end_step(0), judge - replay.chords[1].ms, song);
    const std::vector<const json*> in = chord_presses_under(s, 5, "squeeze_in");
    REQUIRE_FALSE(in.empty());
    for (const json* p : in) {
        CHECK(p->at("earliest_ms").get<double>() >= own + m);
        CHECK(p->at("latest_ms").get<double>() <= end - m);
    }
}

TEST_CASE("schedule from engine: a late gem less than the margin before its window's back edge stops") {
    // A squeeze-out: chord 5 (a Kick alone, tick 3072) against the end at
    // tick 3121, led early by the clamp's chord 2. Chord 2 has no near
    // neighbour, so its window is wide; chord 5 has a near chord on each side
    // (a Yellow at tick 3062 and a Blue at 3082), so its window is narrow.
    // The equal-room split then moves the end early until it sits less than
    // the margin before chord 5's window closes, so the late gem cannot be
    // judged the margin past its end and still inside its window. The stop
    // names the chord and both limits. Fails if the schedule writes a file,
    // or if the stop leaves out the chord or either limit.
    const double m = kMargin;
    Song song = plain_song({0, 768, 1536, 2304, 3062, 3072, 3082, 3840});
    song.sequence[4].chord = Chord{};
    song.sequence[4].chord.add_note(NoteColor::Yellow);
    song.sequence[5].chord = Chord{};
    song.sequence[5].chord.add_note(NoteColor::Kick);
    song.sequence[6].chord = Chord{};
    song.sequence[6].chord.add_note(NoteColor::Blue);
    Activation act = activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3121, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3121));
    act.sqout_tick = 3072;
    REQUIRE_FALSE(act.sqinouts[0].needs_no_timing());
    const core::Rules rules = rules_with(core::SqOutRule::FirstNote);
    const ReplayResult replay = replay_path(song, {});
    const ChordTimes chords = chord_times(song);
    // The case's premises, from the owners: the late gem's band from the
    // engine's split, its end later than every window opening up to its
    // own, and less than the margin before its window's back edge.
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, 0, chords, song.timing());
    REQUIRE(g.has_value());
    REQUIRE(g->squeeze_chord == 5);
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    const SqueezeSplit split = split_at_lead(*g, t.lead_ms);
    const Band late = split.squeeze_band;
    for (size_t k = 0; k <= 5; ++k) REQUIRE(first_judge_ms(replay.chords[k].ms, chords.sides_ms[k]) < late.from_ms);
    REQUIRE(late.to_ms == last_judge_ms(replay.chords[5].ms, chords.sides_ms[5]));
    REQUIRE(late.to_ms - late.from_ms < m);
    // The first limit is the end the late gem must clear: its end with the
    // anchor the margin late (end_at_lead_ms), later than its band's front.
    const double late_end = end_at_lead_ms(*act.squeeze_anchor_tick(0), *act.squeeze_end_tick(0), Press::Late,
                                           split.anchor_aim_ms + m, song.timing());
    REQUIRE(late_end > late.from_ms);

    // The one margin rule keeps the late gem the margin past that end and its
    // window's back edge takes none, so less than the margin between them
    // leaves the press no fit, and the one stop names chord 5 with its
    // window's back edge as its latest.
    std::optional<schedule::NoFitStop> stop;
    try {
        (void)schedule::schedule_json(song, {&act}, replay, rules, kTestFillRule, kMargin);
    } catch (const schedule::NoFitStop& e) {
        stop = e;
    }
    REQUIRE(stop.has_value());
    const std::string line = stop->what();
    INFO(line);
    // Chord 5 is named. Chord 2, the squeeze's anchor, may be named too: the
    // equal split leaves its span empty, and the stop names such an anchor.
    CHECK(std::find(stop->chord_indices.begin(), stop->chord_indices.end(), 5) != stop->chord_indices.end());
    for (const int named : stop->chord_indices) CHECK((named == 5 || named == 2));
    CHECK(says(line, "chord 5's squeeze_out_late press can be judged no earlier than"));
    CHECK(says(line, "no later than " + std::to_string(late.to_ms)));
    CHECK(says(line, "its own band's back edge"));
}

TEST_CASE("schedule from engine: two squeezes on one anchor stop the schedule naming the chords") {
    // Two timed squeeze-ins, chord 4 (tick 3010) against the end at tick 3000
    // and chord 5 (tick 3330) against the end at tick 3320. No clamp, so the
    // activation's chord 1 is the anchor of both.
    const Song song = plain_song({0, 768, 1536, 2304, 3010, 3330, 3840});
    Activation act = activation_at(
        song, 768,
        {{768, 3000, SpEndKind::Activation}, {3010, 3320, SpEndKind::SqIn}, {3330, 3600, SpEndKind::SqIn}});
    act.sqinouts.push_back(squeeze_in(song, 3010, 3000));
    act.sqinouts.push_back(squeeze_in(song, 3330, 3320));
    REQUIRE_FALSE(act.sqinouts[0].needs_no_timing());
    REQUIRE_FALSE(act.sqinouts[1].needs_no_timing());
    REQUIRE(act.squeeze_anchor_tick(0) == std::optional<int64_t>(768));
    REQUIRE(act.squeeze_anchor_tick(1) == std::optional<int64_t>(768));
    const std::string line = stop_line(song, {&act}, replay_path(song, {}), core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "anchor chord 1 leads two squeezes"));
    CHECK(says(line, "chord 4"));
    CHECK(says(line, "chord 5"));
}

TEST_CASE("schedule from engine: a squeeze-out whose late gem a skipped fill leaves out stops naming the chord") {
    // Chord 4 (Red alone, tick 3072) is squeezed out and is also a fill the
    // activation passes over with time to spare, so the fill leaves out its
    // activation note. Under first_note that note is its late gem: no press
    // both skips the fill and pays the gem outside Star Power.
    Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    Activation act =
        activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3082, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3082));
    act.sqout_tick = 3072;
    constexpr double figure_ms = 100.0;  // test input: a fill figure with time to spare
    REQUIRE_FALSE(early_fill_needs_timing(figure_ms));
    act.skipped_fill_ticks = {3072};
    act.skipped_fill_e_offsets = {figure_ms};
    const Chord& chord4 = song.sequence[4].chord;
    const std::vector<size_t> late = sqout_late_notes(chord4, core::SqOutRule::FirstNote);
    REQUIRE(late.size() == 1);
    REQUIRE(chord4.note_list(true)[late[0]].colortype == chord4.activation_note().colortype);
    const std::string line =
        stop_line(song, {&act}, replay_path(song, {}), rules_with(core::SqOutRule::FirstNote), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 4 is a squeeze-out and a skipped fill"));
}

TEST_CASE("schedule from engine: an anchor that is also an end stops naming the chord") {
    // Chord 2 (tick 1536) is the clamp that leads chord 4's squeeze-out, and
    // a second, earlier activation ends on it.
    const Song song = plain_song({0, 768, 1536, 2304, 3072, 3840});
    Activation early = activation_at(song, 0, {{0, 1536, SpEndKind::Activation}});
    Activation act =
        activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3082, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3082));
    act.sqout_tick = 3072;
    REQUIRE(act.squeeze_anchor_tick(0) == std::optional<int64_t>(1536));
    REQUIRE(early.deact_tick() == std::optional<int64_t>(1536));
    const std::string line = stop_line(song, {&early, &act}, replay_path(song, {}), core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 2 leads a squeeze and is also a squeeze or an end"));
}

TEST_CASE("schedule from engine: a chord paid inside after an end a lead moved earlier takes end_band with no aim") {
    // The squeeze-out's end is one tick after chord 5 (tick 3073), so the
    // clamp's early lead moves the final end before chord 5's own time.
    // Chord 4 (Yellow, tick 3068) is paid inside by the window and sits after
    // that moved end. Its window reaches past that end, so its press takes
    // end_band at it, and with its chart time past the band's last point it
    // carries no aim. A Blue chord at tick 3080 gives chord 5 a near
    // neighbour on each side.
    Song song = plain_song({0, 768, 1536, 2304, 3068, 3072, 3080});
    song.sequence[4].chord = Chord{};
    song.sequence[4].chord.add_note(NoteColor::Yellow);
    song.sequence[5].chord.add_note(NoteColor::Kick);
    song.sequence[6].chord = Chord{};
    song.sequence[6].chord.add_note(NoteColor::Blue);
    const int64_t end_tick = 3073;
    Activation act =
        activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, end_tick, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, end_tick));
    act.sqout_tick = 3072;
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = end_tick;
    w.sqout_tick = 3072;
    const ReplayResult replay = replay_path(song, {w});
    REQUIRE(replay.chords.size() == 7);
    REQUIRE_FALSE(replay.chords[4].paid_by.empty());
    // The moved end, from the engine's own lead for the squeeze
    // (squeeze_judge_times, squeeze_end_at_lead_ms).
    const ChordTimes chords = chord_times(song);
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, 0, chords, song.timing());
    REQUIRE(g.has_value());
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    REQUIRE(t.lead_ms > 0.0);
    const double moved_end = squeeze_end_at_lead_ms(*g, t.lead_ms);
    REQUIRE(replay.chords[4].ms > moved_end);
    REQUIRE(last_judge_ms(replay.chords[4].ms, chords.sides_ms[4]) > moved_end);

    const json s = schedule::schedule_json(song, {&act}, replay, core::default_rules(), kTestFillRule, kMargin);
    std::vector<json> chord4;
    for (const json& p : s["presses"])
        if (p["chord"].get<int>() == 4) chord4.push_back(p);
    REQUIRE(chord4.size() == 1);
    CHECK(chord4[0]["rule"] == "sp_end");
    CHECK(chord4[0]["gems"].get<std::vector<size_t>>() == std::vector<size_t>{0});
    // Past its end, it has no aim. Its band is its solved range: it starts
    // the user's margin after where it can first reach its note, and, since
    // the moved end comes before its window's back edge, it ends no later
    // than the margin before end_band's end.
    const Band want = end_band(replay.chords[4].ms, chords.sides_ms[4], moved_end);
    const json& band = chord4[0]["band"];
    const double margin = s.at("margin_ms").get<double>();
    REQUIRE(want.to_ms < last_judge_ms(replay.chords[4].ms, chords.sides_ms[4]));
    CHECK(replay_keeps_margin(replay, chords, 4, band["from_ms"].get<double>(), margin));
    CHECK(band["to_ms"].get<double>() <= judge_at(want.to_ms - margin));
    CHECK(band["from_ms"].get<double>() <= band["to_ms"].get<double>());
    REQUIRE(replay.chords[4].ms >= want.to_ms);
    CHECK(chord4[0]["aim_ms"].is_null());
}

TEST_CASE("schedule from engine: feasible is the engine row's is_short for every squeeze, timed or not") {
    // On the first stored path of three corpus charts that each hold a
    // squeeze Hydra's row reads short: each squeeze's "feasible" is
    // !is_short() of its row (squeeze_window_ends), or true where the engine
    // gives no row, for a squeeze that needs no timing as for a timed one. A
    // squeeze that is not feasible stops the schedule, so the file is not
    // written: the stop must name the first squeeze in path order whose
    // feasible is false, and no earlier squeeze. Fails if a squeeze with a
    // short row reads feasible, because then the stop names a later squeeze
    // or none.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    for (const char* name : {"Mike Orlando - Tapped Out", "The Faceless - The Spiraling Void",
                             "Venetian Snares - Epidermis"}) {
        INFO(name);
        const FirstPath fp = first_stored_path(corpus::chart_named(name), cfg);
        const Song& song = *fp.song;
        const std::vector<const Activation*>& acts = fp.acts;
        const PathReplay& pr = fp.pr;
        const ChordTimes& chords = fp.chords;

        // The first squeeze in path order the engine's row marks short, by
        // the words the stop names it with.
        std::optional<std::string> first_short;
        for (const Activation* a : acts) {
            for (size_t k = 0; k < a->sqinouts.size() && !first_short; ++k) {
                const std::optional<WindowEnds> row =
                    squeeze_window_ends(*a, k, chords, &song.timing(), cfg.rules.sqout_rule);
                const bool feasible = row ? !row->is_short() : true;
                if (feasible) continue;
                const std::optional<int> cs = chords.at(*a->squeeze_chord_tick(k));
                REQUIRE(cs.has_value());
                first_short = "chord " + std::to_string(pr.result.chords.at(static_cast<size_t>(*cs)).index) +
                              " is the activation at tick " + std::to_string(a->timecode.ticks()) + "'s squeeze " +
                              std::to_string(k) + " (";
            }
            if (first_short) break;
        }
        REQUIRE(first_short.has_value());

        const std::string line = stop_line(song, acts, pr.result, cfg.rules, fill_rule_for(cfg.legacy_fills), kMargin);
        INFO(line);
        REQUIRE_FALSE(line.empty());
        CHECK(says(line, "Hydra marks it not feasible"));
        CHECK(says(line, *first_short));
    }
}

TEST_CASE("schedule from engine: a squeeze Hydra marks not feasible stops the schedule naming the chord") {
    // Mike Orlando - Tapped Out's first stored path at the app's default
    // settings holds a squeeze whose Dynamic Hit Window row reads short
    // (squeeze_window_ends). The path cannot be played as Hydra plans it, so
    // the schedule writes no file: it stops naming that squeeze's chord, its
    // anchor chord and the row's safe sum. Fails if the schedule times it.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    const FirstPath fp = first_stored_path(corpus::chart_named("Mike Orlando - Tapped Out"), cfg);
    const Song& song = *fp.song;
    const std::vector<const Activation*>& acts = fp.acts;
    const PathReplay& pr = fp.pr;
    const ChordTimes& chords = fp.chords;

    // The engine's answer: each squeeze whose row reads short, by the words
    // the stop names it with.
    std::vector<std::vector<std::string>> short_squeezes;
    for (const Activation* a : acts) {
        for (size_t k = 0; k < a->sqinouts.size(); ++k) {
            const std::optional<WindowEnds> row = squeeze_window_ends(*a, k, chords, &song.timing(), cfg.rules.sqout_rule);
            if (!row || !row->is_short()) continue;
            const std::optional<int> cs = chords.at(*a->squeeze_chord_tick(k));
            const std::optional<int> ca = chords.at(*a->squeeze_anchor_tick(k));
            REQUIRE(cs.has_value());
            REQUIRE(ca.has_value());
            short_squeezes.push_back(
                {"chord " + std::to_string(pr.result.chords.at(static_cast<size_t>(*cs)).index) +
                     " is the activation at tick " + std::to_string(a->timecode.ticks()) + "'s squeeze " +
                     std::to_string(k),
                 "anchor chord " + std::to_string(pr.result.chords.at(static_cast<size_t>(*ca)).index),
                 "its safe sum is " + std::to_string(row->safe_ms) + " ms"});
        }
    }
    REQUIRE_FALSE(short_squeezes.empty());

    const std::string line = stop_line(song, acts, pr.result, cfg.rules, fill_rule_for(cfg.legacy_fills), kMargin);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "Hydra marks it not feasible"));
    CHECK(std::any_of(short_squeezes.begin(), short_squeezes.end(), [&](const std::vector<std::string>& parts) {
        return std::all_of(parts.begin(), parts.end(), [&](const std::string& part) { return says(line, part); });
    }));
}

// ---- the anchor's span and the chords paid outside -------------------------

namespace {

// The chart a late squeeze-in is written on, its activation and its replay.
struct SqueezeInChart {
    Song song;
    Activation act;
    ReplayResult replay;
};

// A timed squeeze-in of the chord at `sqin_tick` against the end at tick
// 3000, led late by the activation's chord 1 (tick 768; no step is a clamp,
// so it is every step's anchor, Activation::end_anchor_tick). Collecting its
// phrase gives the final end at `final_tick`, where the replay's window ends,
// with `sqin_tick` squeezed in. The chords after tick 2304 are at
// `late_ticks`, one note each of `colours`.
SqueezeInChart squeeze_in_chart(const std::vector<int64_t>& late_ticks, const std::vector<NoteColor>& colours,
                                int64_t sqin_tick, int64_t final_tick) {
    std::vector<int64_t> ticks{0, 768, 1536, 2304};
    ticks.insert(ticks.end(), late_ticks.begin(), late_ticks.end());
    ticks.push_back(3840);
    SqueezeInChart c{plain_song(ticks), Activation{}, ReplayResult{}};
    for (size_t k = 0; k < late_ticks.size(); ++k) {
        c.song.sequence[4 + k].chord = Chord{};
        c.song.sequence[4 + k].chord.add_note(colours[k]);
    }
    c.act = activation_at(c.song, 768, {{768, 3000, SpEndKind::Activation}, {sqin_tick, final_tick, SpEndKind::SqIn}});
    c.act.sqinouts.push_back(squeeze_in(c.song, sqin_tick, 3000));
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = final_tick;
    w.sqin_ticks = {sqin_tick};
    c.replay = replay_path(c.song, {w});
    return c;
}

// The press rows of chord `chord` in schedule `s`.
std::vector<json> every_press_of(const json& s, int chord) {
    std::vector<json> out;
    for (const json& p : s.at("presses"))
        if (p.at("chord").get<int>() == chord) out.push_back(p);
    return out;
}

// Where step `step` of `act` lands with its anchor judged `off_ms` off its
// chord's time: the engine's step_end_at_lead_ms, the press Late taking the
// signed offset as it is.
double step_end(const Activation& act, size_t step, double off_ms, const Song& song) {
    const std::optional<double> end = step_end_at_lead_ms(act, step, hydra::Press::Late, off_ms, song.timing());
    REQUIRE(end.has_value());
    return *end;
}

}  // namespace

TEST_CASE("schedule from engine: a kick forced inside before a late squeeze-in is held before it, and a chord paid outside goes after the moved end") {
    // Chord 4 (a Kick, tick 3020) sits after the final end (tick 3010), and
    // the squeeze-in on chord 5 (a Kick, tick 3040) forces it inside by the
    // same-pad order (hit_before). Its own deadline is the final end, but the
    // game hits it before chord 5, so its latest must be no later than chord
    // 5's, which is the margin before chord 5's own end: the step
    // Activation::squeeze_end_step names, at the anchor's written judge time.
    // Chord 6 (a Blue, tick 3056) is paid outside, and its window reaches the
    // final end as the anchor moves it, so its earliest is after that end.
    // Fails if chord 4 keeps the final end as its limit, if chord 6 can be
    // judged before the moved end, or if the schedule stops.
    const SqueezeInChart c =
        squeeze_in_chart({3020, 3040, 3056}, {NoteColor::Kick, NoteColor::Kick, NoteColor::Blue}, 3040, 3010);
    REQUIRE_FALSE(c.act.sqinouts[0].needs_no_timing());
    REQUIRE(c.act.squeeze_end_step(0) == std::optional<size_t>(0));
    const ChordTimes chords = chord_times(c.song);
    // The premises: chord 4 is one of the notes hit_before lists for chord 5,
    // and the replay pays it inside and chord 6 outside.
    const std::vector<PadOrderNote> before = hit_before(chords, 5, 3010);
    REQUIRE(std::any_of(before.begin(), before.end(), [](const PadOrderNote& n) { return n.chord_place == 4; }));
    REQUIRE_FALSE(c.replay.chords[4].paid_by.empty());
    REQUIRE(c.replay.chords[6].paid_by.empty());

    const std::string line = stop_line(c.song, {&c.act}, c.replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(c.song, {&c.act}, c.replay, core::default_rules(), kTestFillRule, kMargin);
    const json& row = s.at("activations").at(0).at("squeezes").at(0);
    REQUIRE(row.at("anchor_judge_ms").is_number());
    const double off = row.at("anchor_judge_ms").get<double>() - c.replay.chords[1].ms;
    const double own_end = step_end(c.act, 0, off, c.song);
    const double final_end = step_end(c.act, 1, off, c.song);
    // The final end lands inside chord 4's window, so it is a limit chord 4
    // could keep; it is later than chord 5's own end; chord 6's window
    // reaches it.
    REQUIRE(last_judge_ms(c.replay.chords[4].ms, chords.sides_ms[4]) > final_end);
    REQUIRE(own_end < final_end);
    REQUIRE(first_judge_ms(c.replay.chords[6].ms, chords.sides_ms[6]) <= final_end);

    const std::vector<json> four = every_press_of(s, 4);
    const std::vector<json> five = every_press_of(s, 5);
    const std::vector<json> six = every_press_of(s, 6);
    REQUIRE(four.size() == 1);
    REQUIRE(five.size() == 1);
    REQUIRE(six.size() == 1);
    CHECK(five[0].at("rule") == "squeeze_in");
    CHECK(five[0].at("latest_ms").get<double>() == judge_at(own_end - kMargin));
    CHECK(four[0].at("latest_ms").get<double>() <= five[0].at("latest_ms").get<double>());
    CHECK(four[0].at("latest_ms").get<double>() < final_end - kMargin);
    CHECK(six[0].at("earliest_ms").get<double>() > final_end);
}

namespace {

// The chart of the case above, with chord 4 (tick 3020) a Kick and a Blue:
// the late squeeze-in on chord 5 (a Kick, tick 3040) forces only chord 4's
// Kick inside (hit_before), so the window pays chord 4 for that gem alone.
// `extra` adds chords after tick 3840, and `windows` more replay windows.
SqueezeInChart partly_forced_chart(const std::vector<int64_t>& extra = {},
                                   const std::vector<ReplayWindow>& windows = {}) {
    std::vector<int64_t> ticks{0, 768, 1536, 2304, 3020, 3040, 3056, 3840};
    ticks.insert(ticks.end(), extra.begin(), extra.end());
    SqueezeInChart c{plain_song(ticks), Activation{}, ReplayResult{}};
    const NoteColor colours[] = {NoteColor::Kick, NoteColor::Kick, NoteColor::Blue};
    for (size_t k = 0; k < 3; ++k) {
        c.song.sequence[4 + k].chord = Chord{};
        c.song.sequence[4 + k].chord.add_note(colours[k]);
    }
    c.song.sequence[4].chord.add_note(NoteColor::Blue);
    c.act = activation_at(c.song, 768, {{768, 3000, SpEndKind::Activation}, {3040, 3010, SpEndKind::SqIn}});
    c.act.sqinouts.push_back(squeeze_in(c.song, 3040, 3000));
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = 3010;
    w.sqin_ticks = {3040};
    std::vector<ReplayWindow> all{w};
    all.insert(all.end(), windows.begin(), windows.end());
    c.replay = replay_path(c.song, all);
    return c;
}

// The place, in ReplayChord::notes, of chord `i`'s gem on `colour`.
size_t gem_on(const ReplayResult& replay, size_t i, NoteColor colour) {
    const std::vector<ReplayNote>& notes = replay.chords.at(i).notes;
    for (size_t k = 0; k < notes.size(); ++k)
        if (notes[k].color == colour) return k;
    FAIL("chord " << i << " has no gem on that pad");
    return 0;
}

}  // namespace

TEST_CASE("schedule from engine: a chord Star Power pays only for its forced gem holds that gem by the end and times its other gem after it") {
    // Chord 4's Kick is forced inside by the late squeeze-in on chord 5, and
    // its Blue is not: the replay's payment names the Kick alone
    // (ReplayPayment::forced_notes). The schedule holds the Kick by the end
    // (sp_end) and times the Blue the way a chord paid outside is timed, after
    // the final end. Fails if the payment does not name the Kick alone, if the
    // Blue is held by the end with the Kick (as when the whole chord was banded
    // by its payment's end), or if the schedule stops.
    const SqueezeInChart c = partly_forced_chart();
    REQUIRE_FALSE(c.act.sqinouts[0].needs_no_timing());
    const size_t kick = gem_on(c.replay, 4, NoteColor::Kick);
    const size_t blue = gem_on(c.replay, 4, NoteColor::Blue);
    REQUIRE(c.replay.chords[4].paid_by.size() == 1);
    REQUIRE_FALSE(core::counted_without_squeeze(c.replay.chords[4].paid_by[0].offset_ms,
                                                core::default_rules().backend_leeway_ms));
    CHECK(c.replay.chords[4].paid_by[0].forced_notes == std::vector<size_t>{kick});

    const std::string line = stop_line(c.song, {&c.act}, c.replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(c.song, {&c.act}, c.replay, core::default_rules(), kTestFillRule, kMargin);
    const json& row = s.at("activations").at(0).at("squeezes").at(0);
    REQUIRE(row.at("anchor_judge_ms").is_number());
    const double off = row.at("anchor_judge_ms").get<double>() - c.replay.chords[1].ms;
    const double final_end = step_end(c.act, 1, off, c.song);

    int kick_presses = 0;
    int blue_presses = 0;
    for (const json& p : every_press_of(s, 4)) {
        INFO(p.dump());
        const std::vector<size_t> gems = p.at("gems").get<std::vector<size_t>>();
        const bool has_kick = std::find(gems.begin(), gems.end(), kick) != gems.end();
        const bool has_blue = std::find(gems.begin(), gems.end(), blue) != gems.end();
        CHECK_FALSE((has_kick && has_blue));
        if (has_kick) {
            ++kick_presses;
            CHECK(p.at("rule") == "sp_end");
            CHECK(p.at("latest_ms").get<double>() < final_end);
        }
        if (has_blue) {
            ++blue_presses;
            CHECK(p.at("rule") == "plain");
            CHECK(p.at("earliest_ms").get<double>() > final_end);
        }
    }
    CHECK(kick_presses == 1);
    CHECK(blue_presses == 1);
}

TEST_CASE("schedule from engine: an anchor whose own presses fit gets a span while a press elsewhere has no time, and the stop names that press") {
    // The chart above, with a second activation at tick 7680 whose window
    // ends at tick 9000 and whose replay window squeezes in chord 9 (a Red,
    // tick 9200) far past that end. The forcing pays chord 9 inside, so it is
    // judged by an end before its whole window opens: it has no time. That
    // stretch is nowhere near the first activation's anchor, so the anchor's
    // span search still finds a span, and the schedule's final stop names
    // chord 9 and none of the anchor's chords. Fails if the anchor gets no
    // span (the span search failing every time because of a press it does not
    // move), or if the stop does not name chord 9.
    ReplayWindow second;
    second.act_tick = 7680;
    second.deact_tick = 9000;
    second.sqin_ticks = {9200};
    const SqueezeInChart c = partly_forced_chart({7680, 9200}, {second});
    REQUIRE(c.replay.chords.size() == 10);
    REQUIRE_FALSE(c.act.sqinouts[0].needs_no_timing());
    const Activation act2 = activation_at(c.song, 7680, {{7680, 9000, SpEndKind::Activation}});
    const ChordTimes chords = chord_times(c.song);
    // The premises: chord 9 is paid inside the second window, and its whole
    // window is after that window's end.
    REQUIRE_FALSE(c.replay.chords[9].paid_by.empty());
    REQUIRE(first_judge_ms(c.replay.chords[9].ms, chords.sides_ms[9]) > c.song.timecode(9000).ms());

    std::ostringstream progress;
    bool stopped = false;
    std::vector<int> named;
    std::string what;
    try {
        (void)schedule::schedule_json(c.song, {&c.act, &act2}, c.replay, core::default_rules(), kTestFillRule, kMargin, {},
                                      &progress);
    } catch (const schedule::NoFitStop& e) {
        stopped = true;
        named = e.chord_indices;
        what = e.what();
    }
    INFO(what);
    INFO(progress.str());
    REQUIRE(stopped);
    CHECK(std::find(named.begin(), named.end(), c.replay.chords[9].index) != named.end());
    for (size_t i : {size_t{1}, size_t{4}, size_t{5}, size_t{6}})
        CHECK(std::find(named.begin(), named.end(), c.replay.chords[i].index) == named.end());
    CHECK(progress.str().find("no span") == std::string::npos);
    CHECK(progress.str().find(": span ") != std::string::npos);
}

TEST_CASE("schedule from engine: an anchor gives way to a chord paid outside whose window is wholly before the split's end") {
    // The squeeze-in on chord 6 (a Kick, tick 3027) against the end at tick
    // 3000; the final end is tick 3005. Chord 5 (a Blue, tick 3007, two ticks
    // past the end so it sits past the backend leeway, Rules::backend_leeway_ms)
    // is paid outside, and with the anchor on the equal split the final end lands
    // past chord 5's whole window. So the anchor is judged earlier than the
    // split, at a time that leaves chord 5 time after the end. Chords 4 (a
    // Yellow, tick 2990) and 7 (a Green, tick 3040) give chords 5 and 6 near
    // neighbours. Fails if the anchor stays on the split, or if the schedule
    // stops.
    const SqueezeInChart c = squeeze_in_chart(
        {2990, 3007, 3027, 3040}, {NoteColor::Yellow, NoteColor::Blue, NoteColor::Kick, NoteColor::Green}, 3027, 3005);
    REQUIRE_FALSE(c.act.sqinouts[0].needs_no_timing());
    REQUIRE(c.replay.chords[5].paid_by.empty());
    const ChordTimes chords = chord_times(c.song);
    const std::optional<SqueezeGeometry> g = squeeze_geometry(c.act, 0, chords, c.song.timing());
    REQUIRE(g.has_value());
    REQUIRE(g->anchor_chord == 1);
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    // The premise: on the split, the final end is past chord 5's window.
    const double split_off = t.anchor_judge_ms - c.replay.chords[1].ms;
    REQUIRE(step_end(c.act, 1, split_off, c.song) > last_judge_ms(c.replay.chords[5].ms, chords.sides_ms[5]));

    const std::string line = stop_line(c.song, {&c.act}, c.replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(c.song, {&c.act}, c.replay, core::default_rules(), kTestFillRule, kMargin);
    const json& row = s.at("activations").at(0).at("squeezes").at(0);
    REQUIRE(row.at("anchor_judge_ms").is_number());
    CHECK(row.at("anchor_judge_ms").get<double>() < t.anchor_judge_ms);
    const std::vector<json> anchor = every_press_of(s, 1);
    REQUIRE_FALSE(anchor.empty());
    for (const json& p : anchor) {
        REQUIRE(p.at("aim_ms").is_number());
        CHECK(c.replay.chords[1].ms + p.at("aim_ms").get<double>() < t.anchor_judge_ms);
    }
    // Chord 5 is judged after the end the anchor's written time gives.
    const double off = row.at("anchor_judge_ms").get<double>() - c.replay.chords[1].ms;
    const std::vector<json> five = every_press_of(s, 5);
    REQUIRE(five.size() == 1);
    CHECK(five[0].at("earliest_ms").get<double>() > step_end(c.act, 1, off, c.song));
}

TEST_CASE("schedule from engine: an anchor whose span holds the equal split's time is aimed on it") {
    // Every corpus anchor of a timed squeeze: its written judge time against
    // the engine's split (squeeze_judge_times) and its span ("anchor_span").
    // An anchor whose span holds the split's time is judged there, and its
    // press aims there; one whose span does not is judged at the span's
    // nearest edge. Fails if an anchor that had no need to move is moved.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int anchors = 0;
    for (const CorpusSchedule& cs : all.paths) {
        const ChordTimes chords = chord_times(*cs.song);
        for (size_t a = 0; a < cs.acts.size(); ++a) {
            const Activation& act = *cs.acts[a];
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                if (act.sqinouts[k].needs_no_timing()) continue;
                const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, chords, cs.song->timing());
                REQUIRE(g.has_value());
                const SqueezeJudgeTimes t = squeeze_judge_times(*g);
                const json& row = cs.schedule.at("activations").at(a).at("squeezes").at(k);
                INFO(cs.chart << " activation " << a << " squeeze " << k);
                REQUIRE(row.at("anchor_span").is_object());
                const double from = row.at("anchor_span").at("from_ms").get<double>();
                const double to = row.at("anchor_span").at("to_ms").get<double>();
                const double judged = row.at("anchor_judge_ms").get<double>();
                CHECK(judged == std::clamp(t.anchor_judge_ms, from, to));
                const ReplayChord& ac = cs.replay.result.chords.at(static_cast<size_t>(g->anchor_chord));
                for (const json& p : every_press_of(cs.schedule, ac.index)) {
                    if (p.at("rule") != "anchor") continue;
                    REQUIRE(p.at("aim_ms").is_number());
                    CHECK(ac.ms + p.at("aim_ms").get<double>() == judge_at(judged));
                }
                ++anchors;
            }
        }
    }
    MESSAGE(anchors << " corpus anchors checked");
}

TEST_CASE("schedule from engine: the times an anchor can be judged at form one run, the span the schedule found") {
    // Every corpus anchor of a timed squeeze is judged at each of kSteps + 1
    // evenly spaced times across its whole window (schedule_json's `fixed`),
    // so every range is built at that time and the solver runs. The times at
    // which a file is written must be one unbroken run (P30 in the
    // range-and-order plan) and exactly the times inside the span the
    // schedule found by halving ("anchor_span"). Fails if the span search
    // misses a time that fits or accepts one that does not. A broken run is
    // reported by its chart and anchor, never written into the case.
    constexpr int kSteps = 16;  // test input: how many steps across each window are tried
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    for (const CorpusSchedule& cs : all.paths) {
        const ChordTimes chords = chord_times(*cs.song);
        for (size_t a = 0; a < cs.acts.size(); ++a) {
            const Activation& act = *cs.acts[a];
            for (size_t k = 0; k < act.sqinouts.size(); ++k) {
                if (act.sqinouts[k].needs_no_timing()) continue;
                const json& row = cs.schedule.at("activations").at(a).at("squeezes").at(k);
                const int anchor = row.at("anchor_chord").get<int>();
                const size_t ai = static_cast<size_t>(anchor);
                const Band own = window_band(cs.replay.result.chords.at(ai).ms, chords.sides_ms.at(ai));
                const double from = row.at("anchor_span").at("from_ms").get<double>();
                const double to = row.at("anchor_span").at("to_ms").get<double>();
                INFO(cs.chart << " activation " << a << " squeeze " << k << " anchor chord " << anchor);
                int runs = 0;
                bool last_fit = false;
                for (int step = 0; step <= kSteps; ++step) {
                    const double at = own.from_ms + (own.to_ms - own.from_ms) * step / kSteps;
                    bool fit = true;
                    try {
                        (void)schedule::schedule_json(*cs.song, cs.acts, cs.replay.result, all.cfg.rules, fill_rule_for(all.cfg.legacy_fills), kMargin,
                                                      schedule::AnchorTimes{{anchor, at}});
                    } catch (const schedule::NoFitStop&) {
                        fit = false;
                    }
                    INFO("judged at " << at << " ms");
                    CHECK(fit == (at >= from && at <= to));
                    if (fit && !last_fit) ++runs;
                    last_fit = fit;
                }
                CHECK(runs <= 1);
            }
        }
    }
}

TEST_CASE("schedule from engine: the span search rebuilding only what an anchor moves writes the file a full rebuild writes") {
    // Every stored path of every corpus chart, scheduled twice: as the
    // command schedules it, where each time the span search tries rebuilds
    // only the chords whose build read the anchor and runs the solver on the
    // stretch between the cuts around them, and with `full_rebuild`, where
    // every time builds every press, works every end out afresh, visits
    // every activation for a chord paid outside and solves every press. The
    // two must write the same file, or stop with the same type and the same
    // line. Fails when a chord's presses read an anchor the tracking misses,
    // when a kept end is read back at an offset it was not worked out at,
    // when a skipped activation could have banded a chord paid outside, when
    // a cut lets a link through, or when the stretch or the other presses
    // are solved wrongly: any of those changes a span, a judge time, a range
    // or a row.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    struct Outcome {
        std::optional<json> file;
        bool no_fit = false;
        std::string stop;
    };
    auto run = [&](const Song& song, const std::vector<const Activation*>& acts, const ReplayResult& replay,
                   bool full) {
        Outcome out;
        try {
            out.file = schedule::schedule_json(song, acts, replay, cfg.rules, fill_rule_for(cfg.legacy_fills), kMargin, {}, nullptr, full);
        } catch (const schedule::NoFitStop& e) {
            out.no_fit = true;
            out.stop = e.what();
        } catch (const std::exception& e) {
            out.stop = e.what();
        }
        return out;
    };
    int compared = 0;
    int with_span = 0;  // paths whose file holds an anchor span the search found
    for (const std::string& path : corpus::chart_paths()) {
        const Song& song = corpus::song(path, cfg.reading());
        if (song.is_empty()) continue;
        const HydraRecord& rec = corpus::analyzed(path, cfg);
        for (const Path* p : rec.all_paths()) {
            std::vector<const Activation*> acts;
            for (const Activation& a : p->walk_activations()) acts.push_back(&a);
            const PathReplay replay = replay_stored_path(song, *p, cfg.rules);
            const Outcome part = run(song, acts, replay.result, false);
            const Outcome full = run(song, acts, replay.result, true);
            INFO(path);
            CHECK(part.no_fit == full.no_fit);
            CHECK(part.stop == full.stop);
            REQUIRE(part.file.has_value() == full.file.has_value());
            if (part.file) {
                CHECK(*part.file == *full.file);
                for (const json& act : part.file->at("activations"))
                    for (const json& sq : act.at("squeezes"))
                        if (sq.contains("anchor_span") && !sq.at("anchor_span").is_null()) {
                            ++with_span;
                            break;
                        }
            }
            ++compared;
        }
    }
    CHECK_MESSAGE(compared > 0, "no corpus path was scheduled");
    CHECK_MESSAGE(with_span > 0, "no corpus path holds an anchor span, so no span search was compared");
}

TEST_CASE("schedule from engine: an activation chord that anchors a squeeze-out and reaches past its own end is pinned in its span, its other gem judged by the end") {
    // Chord 1 (Red and Yellow, tick 768) is the activation, and with no clamp
    // it anchors the squeeze-out of chord 2 (a Kick alone, tick 784) against
    // the activation's one end at tick 798 (Activation::end_anchor_tick). The
    // replay pays chord 1 inside its own window. Judged early, the anchor pulls
    // the end inside chord 1's own window, so chord 1's window reaches past
    // its own end at some judge times. Chord 1's gem whose hit moves the end
    // is pinned at the anchor's judge time; its other gem is a press like any
    // other paid chord: judged by that end (sp_end) when its window reaches
    // past it, else on its window. Fails if the schedule stops (as it did
    // when an anchor whose window reaches past an end stopped at any judge
    // time the span search tried), if the pinned press is not at the written
    // judge time or that time is outside the span, if the other gem is not
    // banded by the end the written judge time gives, or if any press has no
    // range.
    Song song = plain_song({0, 768, 784, 1536, 2304});
    song.sequence[1].chord.add_note(NoteColor::Yellow);
    song.sequence[2].chord = Chord{};
    song.sequence[2].chord.add_note(NoteColor::Kick);
    const int64_t end_tick = 798;
    Activation act = activation_at(song, 768, {{768, end_tick, SpEndKind::Activation}});
    act.sqout_tick = 784;
    act.sqinouts.push_back(squeeze_out(song, 784, end_tick));
    REQUIRE_FALSE(act.sqinouts[0].needs_no_timing());
    REQUIRE(act.squeeze_anchor_tick(0) == std::optional<int64_t>(768));
    REQUIRE(act.deact_anchor_tick() == std::optional<int64_t>(768));
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = end_tick;
    w.sqout_tick = 784;
    const ReplayResult replay = replay_path(song, {w});
    REQUIRE(replay.chords.size() == 5);
    REQUIRE_FALSE(replay.chords[1].paid_by.empty());
    REQUIRE(replay.chords[1].notes.size() == 2);
    const ChordTimes chords = chord_times(song);
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, 0, chords, song.timing());
    REQUIRE(g.has_value());
    REQUIRE(g->anchor_chord == 1);
    // The premise: with the anchor judged at its window's front, the end
    // lands before chord 1's window's back edge, so the span search tries a
    // time at which chord 1 reaches past its own end.
    const double ms1 = replay.chords[1].ms;
    const double back1 = last_judge_ms(ms1, chords.sides_ms[1]);
    REQUIRE(step_end(act, 0, first_judge_ms(ms1, chords.sides_ms[1]) - ms1, song) < back1);

    const core::Rules rules = rules_with(core::SqOutRule::FirstNote);
    const std::string line = stop_line(song, {&act}, replay, rules, kTestFillRule, kMargin);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(song, {&act}, replay, rules, kTestFillRule, kMargin);
    const json& row = s.at("activations").at(0).at("squeezes").at(0);
    REQUIRE(row.at("anchor_span").is_object());
    REQUIRE(row.at("anchor_judge_ms").is_number());
    const double judged = row.at("anchor_judge_ms").get<double>();
    CHECK(judged >= row.at("anchor_span").at("from_ms").get<double>());
    CHECK(judged <= row.at("anchor_span").at("to_ms").get<double>());
    const double end = step_end(act, 0, judged - ms1, song);

    const std::vector<json> one = every_press_of(s, 1);
    REQUIRE(one.size() == 2);
    int pinned = 0;
    for (const json& p : one) {
        INFO(p.dump());
        if (p.at("rule") == "anchor") {
            ++pinned;
            REQUIRE(p.at("aim_ms").is_number());
            CHECK(ms1 + p.at("aim_ms").get<double>() == judge_at(judged));
            CHECK(p.at("timed_from_end").is_null());
            continue;
        }
        // The other gem: judged by the end when chord 1's window reaches
        // past it, the margin before it, else a plain press on its window.
        if (back1 > end) {
            CHECK(p.at("rule") == "sp_end");
            CHECK(p.at("timed_from_end") == 0);
            const double latest = p.at("latest_ms").get<double>();
            CHECK((latest < end - kMargin || latest == judge_at(end - kMargin)));
        } else {
            CHECK(p.at("rule") == "plain");
        }
    }
    CHECK(pinned == 1);
    // Every press keeps a range of its own.
    for (const json& p : s.at("presses")) {
        INFO(p.dump());
        REQUIRE(p.at("earliest_ms").is_number());
        REQUIRE(p.at("latest_ms").is_number());
        CHECK(p.at("earliest_ms").get<double>() <= p.at("latest_ms").get<double>());
    }
}

// ---- the aim read against the solved range ---------------------------------

TEST_CASE("schedule from engine: no press but an anchor is aimed anywhere but its chord's time or its range's front") {
    // On every corpus path. For each solved press that is not an anchor: it
    // has no aim, or its aim is its chord's time, or the first point of its
    // solved range; where the range is wider than a point, the aim is never
    // its last point; every aim lies inside "earliest_ms" to "latest_ms"; a
    // press whose "latest_steps" is below 0 has no aim; and a press whose
    // "latest_steps" is 0 and whose chord's time is inside its range (before
    // its last point) aims on that time. Fails if a press is moved down to its
    // latest, if a gap in ms is added to an aim (a spaced aim is none of the
    // three), if an aim leaves its range, if a press with steps on its latest
    // keeps an aim, or if a press nothing must follow drops an aim on time.
    // Fails by name when the corpus holds none of the counted kinds.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int on_time = 0, at_front = 0, held = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        std::map<int, double> ms_of;  // chord index -> its time
        for (const json& row : cs.schedule.at("chords")) ms_of[row.at("index").get<int>()] = row.at("ms").get<double>();
        for (const json& p : cs.schedule.at("presses")) {
            if (p.at("rule") == "anchor" || p.at("latest_steps").is_null()) continue;
            const double ms = ms_of.at(p.at("chord").get<int>());
            const double from = p.at("earliest_ms").get<double>();
            const double to = p.at("latest_ms").get<double>();
            INFO("chord " << p.at("chord").get<int>() << " " << p.at("rule").get<std::string>());
            if (held_by_step(p)) {
                ++held;
                CHECK(p.at("aim_ms").is_null());
                continue;
            }
            if (ms >= from && ms < to) {
                REQUIRE_FALSE(p.at("aim_ms").is_null());
                CHECK(p.at("aim_ms").get<double>() == 0.0);
            }
            if (p.at("aim_ms").is_null()) continue;
            const double judged = ms + p.at("aim_ms").get<double>();
            CHECK(judged >= from);
            CHECK(judged <= to);
            const bool time = p.at("aim_ms").get<double>() == 0.0;
            const bool front = judged == judge_at(from);
            CHECK((time || front));
            (time ? on_time : at_front) += 1;
            if (to > from) CHECK(judged != to);
        }
    }
    CHECK_MESSAGE(on_time > 0, "no corpus press aims on its chord's time");
    CHECK_MESSAGE(at_front > 0, "no corpus press aims at its range's front");
    CHECK_MESSAGE(held > 0, "no corpus press has steps on its latest");
}

namespace {

// The written chart "dense Red line": at 480 ticks a beat (1.042 ms a tick),
// Red at ticks 0, 1920, 3840 and 5760, a Red stream two ticks apart from
// tick 7184 to tick 7198, a Red chord on the activation's end at tick 7200,
// and Red at tick 9600. The activation runs from tick 1920 to that end. Every
// stream chord's window reaches past the end, so each is judged by it, and
// on the one pad each must go down before the next: the presses share one
// edge, and all but the last must be followed before it.
struct DenseLine {
    Song song;
    Activation act;
};

DenseLine dense_red_line() {
    DenseLine d{Song(480), Activation{}};
    d.song.bpm_changes[0] = 120.0;
    d.song.build_timing();
    for (int64_t tick : {int64_t{0}, int64_t{1920}, int64_t{3840}, int64_t{5760}, int64_t{7184}, int64_t{7186},
                         int64_t{7188}, int64_t{7190}, int64_t{7192}, int64_t{7194}, int64_t{7196}, int64_t{7198},
                         int64_t{7200}, int64_t{9600}}) {
        SongTimestamp ts;
        ts.timecode = d.song.timecode(tick);
        ts.chord.add_note(NoteColor::Red);
        d.song.sequence.push_back(ts);
    }
    d.act = activation_at(d.song, 1920, {{1920, 7200, SpEndKind::Activation}});
    return d;
}

// The pads (lane_bit) of the press row `p`'s gems, read from chord place `i`.
std::vector<uint32_t> pads_of(const json& p, const ChordTimes& chords, size_t i) {
    const Chord::NoteList notes = chords.chords[i].note_list(true);
    std::vector<uint32_t> out;
    for (size_t g : p.at("gems").get<std::vector<size_t>>()) out.push_back(lane_bit(notes[g]));
    return out;
}

// The read-grid model of the kit over the file `s`: each press the solver
// placed, in file order, wants its aim, or its earliest when it has none
// (placed_at); `on_time`, when set, wants its chord's time instead. It goes
// on the first point of the grid `anchor` + k * `step` at or after what it
// wants, and on a point after the last press on any of its pads. The answer
// is each press row's grid time.
std::map<const json*, double> read_grid(const json& s, const ChordTimes& chords, double anchor, double step,
                                        const json* on_time = nullptr) {
    std::map<int, size_t> place_of;  // chord index -> place
    for (size_t k = 0; k < s.at("chords").size(); ++k) place_of[s.at("chords")[k].at("index").get<int>()] = k;
    std::map<uint32_t, int64_t> last_point;  // pad -> the grid point of its last press
    std::map<const json*, double> out;
    for (const json& p : s.at("presses")) {
        if (p.at("latest_steps").is_null()) continue;
        const size_t i = place_of.at(p.at("chord").get<int>());
        const double chord_ms = s.at("chords")[i].at("ms").get<double>();
        const double want = &p == on_time ? chord_ms : placed_at(p, chord_ms);
        auto at = [&](int64_t k) { return anchor + static_cast<double>(k) * step; };
        int64_t k = static_cast<int64_t>(std::ceil((want - anchor) / step));
        while (at(k - 1) >= want) --k;
        while (at(k) < want) ++k;
        const std::vector<uint32_t> pads = pads_of(p, chords, i);
        for (uint32_t pad : pads)
            if (const auto l = last_point.find(pad); l != last_point.end()) k = std::max(k, l->second + 1);
        for (uint32_t pad : pads) last_point[pad] = k;
        out[&p] = at(k);
    }
    return out;
}

}  // namespace

TEST_CASE("schedule from engine: a line of presses judged by one edge goes from the front, and every press lands by its latest") {
    // On the written chart "dense Red line" (dense_red_line). The line is
    // found in the file: the presses on one pad whose solved ranges end at
    // one "latest_ms", the longest such set that holds a press with
    // "latest_steps" below 0. Every press that is not an anchor and has
    // steps on its latest has no aim. Then the read-grid model (read_grid)
    // runs with a grid step just wider than the narrowest range of the line
    // divided by the line's length, so the line needs several reads, and the
    // grid starts at the line head's earliest: no press of the line lands
    // past its "latest_ms". The same model with the head aimed at its chord's
    // time lands some press of the line late, which is what the file must
    // not do. Fails if no line is found, if a press with steps on its latest
    // keeps an aim, if a press of the line lands past its latest, or if the
    // head keeping its chord's time would not land the line late (the chart
    // would then not tell the two rules apart).
    const DenseLine d = dense_red_line();
    ReplayWindow w;
    w.act_tick = 1920;
    w.deact_tick = 7200;
    const ReplayResult replay = replay_path(d.song, {w});
    const std::string stop = stop_line(d.song, {&d.act}, replay, core::default_rules(), kTestFillRule, kMargin);
    INFO(stop);
    REQUIRE(stop.empty());
    const json s = schedule::schedule_json(d.song, {&d.act}, replay, core::default_rules(), kTestFillRule, kMargin);
    const ChordTimes chords = chord_times(d.song);
    std::map<int, size_t> place_of;
    for (size_t k = 0; k < s.at("chords").size(); ++k) place_of[s.at("chords")[k].at("index").get<int>()] = k;

    std::map<std::pair<uint32_t, double>, std::vector<const json*>> lines;  // (pad, latest_ms) -> presses
    for (const json& p : s.at("presses")) {
        if (p.at("latest_steps").is_null()) continue;
        if (p.at("rule") != "anchor" && held_by_step(p)) {
            INFO("chord " << p.at("chord").get<int>());
            CHECK(p.at("aim_ms").is_null());
        }
        for (uint32_t pad : pads_of(p, chords, place_of.at(p.at("chord").get<int>())))
            lines[{pad, p.at("latest_ms").get<double>()}].push_back(&p);
    }
    const std::vector<const json*>* line = nullptr;
    for (const auto& [key, presses] : lines) {
        const bool held = std::any_of(presses.begin(), presses.end(), [](const json* p) { return held_by_step(*p); });
        if (held && (!line || presses.size() > line->size())) line = &presses;
    }
    REQUIRE_MESSAGE(line != nullptr, "the dense Red line chart has no line of presses judged by one edge");
    REQUIRE(line->size() >= 3);
    const json& head = *line->front();
    INFO("the line's head is chord " << head.at("chord").get<int>() << ", " << line->size() << " presses long");

    double narrowest = std::numeric_limits<double>::infinity();
    for (const json* p : *line)
        narrowest = std::min(narrowest, p->at("latest_ms").get<double>() - p->at("earliest_ms").get<double>());
    REQUIRE(narrowest > 0.0);
    const double step = std::nextafter(narrowest / static_cast<double>(line->size()),
                                       std::numeric_limits<double>::infinity());
    const double anchor = head.at("earliest_ms").get<double>();

    const std::map<const json*, double> placed = read_grid(s, chords, anchor, step);
    for (const json* p : *line) {
        INFO("chord " << p->at("chord").get<int>() << " group " << p->at("group").get<size_t>());
        CHECK(placed.at(p) <= p->at("latest_ms").get<double>());
    }

    // The head's chord time is inside its range, so the rule that gives no
    // aim to a press with steps on its latest is what keeps it off that time.
    const double head_ms = s.at("chords")[place_of.at(head.at("chord").get<int>())].at("ms").get<double>();
    REQUIRE(head_ms >= head.at("earliest_ms").get<double>());
    REQUIRE(head_ms < head.at("latest_ms").get<double>());
    const std::map<const json*, double> on_time = read_grid(s, chords, anchor, step, &head);
    const bool late = std::any_of(line->begin(), line->end(), [&](const json* p) {
        return on_time.at(p) > p->at("latest_ms").get<double>();
    });
    CHECK_MESSAGE(late, "the head aimed at its chord's time lands no press of the line late");
}

TEST_CASE("schedule from engine: every press row's steps are the solver's own for the input the schedule solved") {
    // On the written chart "dense Red line" (dense_red_line), on
    // late_gem_before_a_kick, and on every stored path of every testdata/input
    // chart (corpus_schedules). schedule_json hands out the input of its one
    // solve (schedule::SolveInput); solve_press_ranges called again on it
    // gives each press's earliest and latest, and the press row it names
    // ("chord", "group") writes those ms and those steps. Every row the solver
    // placed is named once. Fails if a row's "earliest_steps" or
    // "latest_steps" is not the solver's, if its ms differ, or if a row with
    // steps has no press in the input.
    auto check = [](const json& s, const schedule::SolveInput& in) {
        REQUIRE(in.presses.size() == in.rows.size());
        const PressSolution again = solve_press_ranges(in.chords, in.presses);
        REQUIRE(again.presses.size() == in.presses.size());
        std::map<std::pair<int, size_t>, const json*> row_of;
        size_t with_steps = 0;
        for (const json& p : s.at("presses")) {
            if (p.at("latest_steps").is_null()) continue;
            ++with_steps;
            row_of[{p.at("chord").get<int>(), p.at("group").get<size_t>()}] = &p;
        }
        CHECK(with_steps == in.presses.size());
        for (size_t r = 0; r < in.rows.size(); ++r) {
            INFO("chord " << in.rows[r].first << " group " << in.rows[r].second);
            const auto row = row_of.find(in.rows[r]);
            REQUIRE(row != row_of.end());
            const json& p = *row->second;
            CHECK(p.at("earliest_steps").get<int>() == again.presses[r].earliest.steps);
            CHECK(p.at("latest_steps").get<int>() == again.presses[r].latest.steps);
            CHECK(p.at("earliest_ms").get<double>() == again.presses[r].earliest.ms);
            CHECK(p.at("latest_ms").get<double>() == again.presses[r].latest.ms);
        }
    };
    {
        INFO("dense Red line");
        const DenseLine d = dense_red_line();
        ReplayWindow w;
        w.act_tick = 1920;
        w.deact_tick = 7200;
        const ReplayResult replay = replay_path(d.song, {w});
        schedule::SolveInput in;
        const json s = schedule::schedule_json(d.song, {&d.act}, replay, core::default_rules(), kTestFillRule, kMargin, {}, nullptr,
                                               false, &in);
        check(s, in);
        // The file is the same with or without the input handed out.
        CHECK(s.at("presses") == schedule::schedule_json(d.song, {&d.act}, replay, core::default_rules(), kTestFillRule, kMargin)
                                     .at("presses"));
    }
    {
        INFO("late_gem_before_a_kick");
        const WrittenPath w = late_gem_before_a_kick();
        const ReplayResult replay = replay_path(w.song, {});  // as the case "a press after a late gem" replays it
        const std::string stop = stop_line(w.song, {&w.act}, replay, w.rules, kTestFillRule, kMargin);
        INFO(stop);
        REQUIRE(stop.empty());
        schedule::SolveInput in;
        const json s = schedule::schedule_json(w.song, {&w.act}, replay, w.rules, kTestFillRule, kMargin, {}, nullptr, false, &in);
        check(s, in);
    }
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        schedule::SolveInput in;
        const json s = schedule::schedule_json(*cs.song, cs.acts, cs.replay.result, all.cfg.rules, fill_rule_for(all.cfg.legacy_fills), kMargin, {},
                                               nullptr, false, &in);
        CHECK(s.at("presses") == cs.schedule.at("presses"));
        check(s, in);
    }
}

TEST_CASE("schedule from engine: a press with no aim placed at the time of the press ahead of it is in presses_at_one_point") {
    // On every stored path of every testdata/input chart (corpus_schedules).
    // A press with no aim is placed at the first point of its solved range
    // (placed_at). Where that is the time the press ahead of it is placed at,
    // on one of its pads or as the group of its chord it follows, the kit
    // plays it a read after that press, so the file's "presses_at_one_point"
    // must name it after that press. Fails if such a press is left out, which
    // is what a list built from aimed presses only does, or if the corpus holds
    // no such press.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int found = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        std::map<int, size_t> place_of;  // chord index -> place
        for (size_t k = 0; k < cs.replay.result.chords.size(); ++k) place_of[cs.replay.result.chords[k].index] = k;
        std::set<std::tuple<int, size_t, int, size_t>> listed;
        for (const json& e : cs.schedule.at("presses_at_one_point"))
            listed.insert({e.at("chord").get<int>(), e.at("group").get<size_t>(), e.at("after_chord").get<int>(),
                           e.at("after_group").get<size_t>()});
        auto placed = [&](const json& p) {
            return placed_at(p, cs.replay.result.chords[place_of.at(p.at("chord").get<int>())].ms);
        };
        std::map<uint32_t, const json*> last_on;  // pad -> the last solver-placed press on it
        std::map<std::pair<int, size_t>, const json*> row_of;  // (chord, group) -> its row
        for (const json& p : cs.schedule.at("presses")) {
            if (p.at("latest_steps").is_null()) continue;
            const int chord = p.at("chord").get<int>();
            const size_t group = p.at("group").get<size_t>();
            const std::vector<uint32_t> pads = pads_of(p, f.chords, place_of.at(chord));
            std::vector<const json*> ahead;
            for (uint32_t pad : pads)
                if (const auto l = last_on.find(pad); l != last_on.end()) ahead.push_back(l->second);
            if (!p.at("follows").is_null())
                if (const auto g = row_of.find({chord, p.at("follows").get<size_t>()}); g != row_of.end())
                    ahead.push_back(g->second);
            if (p.at("aim_ms").is_null())
                for (const json* b : ahead) {
                    if (placed(*b) != placed(p)) continue;
                    ++found;
                    INFO("chord " << chord << " group " << group << " after chord " << b->at("chord").get<int>());
                    CHECK(listed.count({chord, group, b->at("chord").get<int>(), b->at("group").get<size_t>()}) > 0);
                }
            for (uint32_t pad : pads) last_on[pad] = &p;
            row_of[{chord, group}] = &p;
        }
    }
    CHECK_MESSAGE(found > 0, "no corpus press with no aim is placed at the time of the press ahead of it");
}

TEST_CASE("schedule from engine: every early-fill press's range ends the margin before its fill's deadline") {
    // On every stored path of every testdata/input chart (corpus_schedules).
    // For each activation whose binding fill must be hit early
    // (Activation::tightest_fill_is_early), the deadline is its ready chord's
    // time (Activation::sp_ready_tick) plus Activation::tightest_fill_e_offset,
    // the owners the schedule reads. Every "early_fill" press of that chord
    // whose deadline comes before its window's back edge ends no later than
    // the file's margin before the deadline, aimed or not. Fails if an
    // early-fill range reaches past that point, if an "early_fill" press sits
    // on a chord no such activation readies, or if the corpus holds no
    // early-fill press.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int checked = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const ChordTimes chords = chord_times(*cs.song);
        const double m = cs.schedule.at("margin_ms").get<double>();
        std::map<int, double> deadline_of;  // ready chord index -> its fill's deadline
        for (const Activation* a : cs.acts) {
            if (!a->tightest_fill_is_early()) continue;
            const std::optional<int> ready = chords.at(*a->sp_ready_tick());
            REQUIRE(ready.has_value());
            const ReplayChord& c = cs.replay.result.chords[static_cast<size_t>(*ready)];
            deadline_of[c.index] = c.ms + a->tightest_fill_e_offset();
        }
        for (const json& p : cs.schedule.at("presses")) {
            if (p.at("rule") != "early_fill") continue;
            const int chord = p.at("chord").get<int>();
            INFO("chord " << chord);
            const auto d = deadline_of.find(chord);
            REQUIRE(d != deadline_of.end());
            if (!(d->second < p.at("window_to_ms").get<double>())) continue;
            ++checked;
            CHECK(p.at("latest_ms").get<double>() <= d->second - m);
        }
    }
    CHECK_MESSAGE(checked > 0, "no corpus early-fill press has a deadline before its window's back edge");
}

TEST_CASE("schedule from engine: every chord an activation pays goes down after its activating gem, on every pad") {
    // On every stored path of every testdata/input chart (corpus_schedules).
    // schedule_json hands out the input of its one solve (schedule::SolveInput),
    // and solve_press_ranges called again on it gives each press's earliest.
    // An activation's activating press is the press of its chord ("chord" on
    // the activation row) that sends the gem on the pad of
    // Chord::activation_note, the engine's answer to which gem activates.
    //
    // First, whether an activation's own chord is in its own "paid_by": every
    // activation's chord must list it (P24 of the chain-order plan), and the
    // link skips that chord either way.
    //
    // Then, for every chord and every activation its "paid_by" names other
    // than the activation whose chord it is: every press of the chord the
    // solver places has an earliest point after the activating press's
    // earliest, by RangePoint's own order; each press that heads the chord
    // (no "follows", some gems) follows the activating press in the solver's
    // input and lists those activations, in "paid_by" order, as its
    // "after_activations"; every other press lists none. Every press of a
    // chord no activation pays lists none.
    //
    // Fails if the link is missing or reaches only presses that share a pad
    // with the activation's chord: the corpus must hold a paid chord with no
    // pad in common with its activation's chord, and the case names the first
    // it finds. Fails if no such chord is paid by an activation with a timed
    // squeeze whose span was searched ("anchor_span" set), since that span
    // search is the second builder of the solver's input; a span search that
    // read other links than the final solve would leave a corpus path with a
    // no-fit stop, which report_corpus_failures fails on. Fails if the corpus
    // has no chord that no activation pays.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int linked = 0;
    int off_pad = 0;
    int timed_off_pad = 0;
    int unpaid = 0;
    std::string first_off_pad;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        schedule::SolveInput in;
        const json s = schedule::schedule_json(*cs.song, cs.acts, cs.replay.result, all.cfg.rules, fill_rule_for(all.cfg.legacy_fills), kMargin, {},
                                               nullptr, false, &in);
        CHECK(s.at("presses") == cs.schedule.at("presses"));
        REQUIRE(in.presses.size() == in.rows.size());
        const PressSolution again = solve_press_ranges(in.chords, in.presses);
        REQUIRE(again.presses.size() == in.presses.size());
        std::map<std::pair<int, size_t>, size_t> input_of;  // (chord, group) -> place in the solver's input
        for (size_t r = 0; r < in.rows.size(); ++r) input_of[in.rows[r]] = r;
        const json& chords = s.at("chords");
        std::map<int, std::vector<const json*>> rows_of;  // chord index -> its press rows
        for (const json& p : s.at("presses")) rows_of[p.at("chord").get<int>()].push_back(&p);
        auto press_pads = [](const json& chord_row, const json& p) {
            std::set<uint32_t> out;
            for (size_t g : p.at("gems").get<std::vector<size_t>>())
                out.insert(chord_row.at("gems").at(g).at("pad").get<uint32_t>());
            return out;
        };
        auto chord_pads = [](const json& chord_row) {
            std::set<uint32_t> out;
            for (const json& g : chord_row.at("gems")) out.insert(g.at("pad").get<uint32_t>());
            return out;
        };

        const json& acts = s.at("activations");
        std::vector<size_t> act_place(acts.size());   // activation -> its chord's place
        std::vector<size_t> activating(acts.size());  // activation -> its activating press, in the input
        std::set<size_t> timed_acts;                  // activations with a timed squeeze whose span was searched
        for (size_t a = 0; a < acts.size(); ++a) {
            const json& act = acts[a];
            INFO("activation " << a);
            REQUIRE(act.at("index").get<size_t>() == a);
            REQUIRE_FALSE(act.at("chord").is_null());
            const size_t ap = act.at("chord").get<size_t>();
            act_place[a] = ap;
            const json& row = chords.at(ap);
            const uint32_t pad = lane_bit(cs.song->sequence[ap].chord.activation_note());
            std::optional<size_t> found;
            for (const json* p : rows_of[row.at("index").get<int>()])
                if (!p->at("latest_steps").is_null() && press_pads(row, *p).count(pad) > 0)
                    found = input_of.at({p->at("chord").get<int>(), p->at("group").get<size_t>()});
            REQUIRE(found.has_value());
            activating[a] = *found;
            bool own_listed = false;
            for (const json& e : row.at("paid_by"))
                if (!e.at("activation").is_null() && e.at("activation").get<size_t>() == a) own_listed = true;
            CHECK_MESSAGE(own_listed, "an activation's own chord is not in its own paid_by");
            for (const json& q : act.at("squeezes"))
                if (!q.at("needs_no_timing").get<bool>() && q.contains("anchor_span") && q.at("anchor_span").is_object())
                    timed_acts.insert(a);
        }

        for (size_t i = 0; i < chords.size(); ++i) {
            const json& row = chords[i];
            const int index = row.at("index").get<int>();
            INFO("chord " << index);
            if (row.at("paid_by").empty()) {
                for (const json* p : rows_of[index]) {
                    ++unpaid;
                    CHECK(p->at("after_activations").empty());
                }
                continue;
            }
            std::vector<size_t> expect;  // the activations other than its own that pay it, in paid_by order
            for (const json& e : row.at("paid_by")) {
                REQUIRE_FALSE(e.at("activation").is_null());
                const size_t a = e.at("activation").get<size_t>();
                if (act_place.at(a) != i) expect.push_back(a);
            }
            for (const json* p : rows_of[index]) {
                INFO("group " << p->at("group").get<size_t>());
                const bool head = p->at("follows").is_null() && !p->at("gems").empty();
                CHECK(p->at("after_activations") == (head ? json(expect) : json::array()));
                if (p->at("latest_steps").is_null()) continue;
                const size_t r = input_of.at({index, p->at("group").get<size_t>()});
                for (size_t a : expect) {
                    INFO("after activation " << a);
                    ++linked;
                    CHECK(again.presses[activating[a]].earliest < again.presses[r].earliest);
                    if (head)
                        CHECK(std::count(in.presses[r].follows.begin(), in.presses[r].follows.end(), activating[a]) ==
                              1);
                    const std::set<uint32_t> mine = chord_pads(row);
                    const std::set<uint32_t> theirs = chord_pads(chords.at(act_place[a]));
                    const bool shares = std::any_of(mine.begin(), mine.end(),
                                                    [&](uint32_t pad) { return theirs.count(pad) > 0; });
                    if (shares) continue;
                    ++off_pad;
                    if (timed_acts.count(a) > 0) ++timed_off_pad;
                    if (first_off_pad.empty())
                        first_off_pad = cs.chart + ": chord " + std::to_string(index) + ", paid by activation " +
                                        std::to_string(a) + " on chord " +
                                        std::to_string(chords.at(act_place[a]).at("index").get<int>());
                }
            }
        }
    }
    MESSAGE("first paid chord with no pad in common with its activation's chord: " << first_off_pad);
    CHECK(linked > 0);
    CHECK_MESSAGE(off_pad > 0, "no corpus chord is paid by an activation whose chord shares none of its pads");
    CHECK_MESSAGE(timed_off_pad > 0, "no corpus activation with a timed squeeze pays a chord on other pads");
    CHECK_MESSAGE(unpaid > 0, "every corpus chord is paid by some activation");
}

// ---- an anchor's band holds the read it is judged on -------------------------

namespace {

// One anchor press of a schedule file: its row, its place in "presses", its
// chord's place, and its judge time, the one point the solver gave it (its
// "earliest_ms").
struct AnchorPress {
    const json* row = nullptr;
    size_t at = 0;
    size_t place = 0;
    double judge = 0.0;
};

// Each schedule chord's place by its "index".
std::map<int, size_t> places_of(const json& s) {
    std::map<int, size_t> out;
    for (size_t k = 0; k < s.at("chords").size(); ++k) out[s.at("chords")[k].at("index").get<int>()] = k;
    return out;
}

std::vector<AnchorPress> anchor_presses(const json& s) {
    const std::map<int, size_t> place_of = places_of(s);
    std::vector<AnchorPress> out;
    for (size_t x = 0; x < s.at("presses").size(); ++x) {
        const json& p = s.at("presses")[x];
        if (p.at("rule") != "anchor") continue;
        out.push_back({&p, x, place_of.at(p.at("chord").get<int>()), p.at("earliest_ms").get<double>()});
    }
    return out;
}

// The pads (the chord row's gem "pad", lane_bit) of the press row `p`.
std::set<uint32_t> pads_of(const json& s, const std::map<int, size_t>& place_of, const json& p) {
    const json& chord = s.at("chords").at(place_of.at(p.at("chord").get<int>()));
    std::set<uint32_t> out;
    for (size_t g : p.at("gems").get<std::vector<size_t>>()) out.insert(chord.at("gems").at(g).at("pad").get<uint32_t>());
    return out;
}

// The press rows that the press at place `x` of "presses" follows: the group
// of its chord its row names ("follows"), and on each of its pads the press
// before it there in file order, which is chart order (the solver's pad
// order, solve_press_ranges). A press with no gems (skip_fill) is on no pad.
std::vector<size_t> followed_presses(const json& s, size_t x) {
    const std::map<int, size_t> place_of = places_of(s);
    const json& presses = s.at("presses");
    const json& me = presses.at(x);
    std::set<size_t> out;
    if (!me.at("follows").is_null())
        for (size_t y = 0; y < x; ++y)
            if (presses[y].at("chord") == me.at("chord") && presses[y].at("group") == me.at("follows")) out.insert(y);
    for (uint32_t pad : pads_of(s, place_of, me))
        for (size_t y = x; y-- > 0;)
            if (pads_of(s, place_of, presses[y]).count(pad) > 0) {
                out.insert(y);
                break;
            }
    return {out.begin(), out.end()};
}

}  // namespace

TEST_CASE("schedule from engine: an anchor's band runs from its judge time to the margin after it") {
    // On every stored path of every testdata/input chart. An anchor is judged
    // on the first read at or after its judge time, so its band starts on its
    // one solved point ("earliest_ms" equal to "latest_ms") and ends the
    // file's margin after it, or at its window's back edge
    // ("window_to_ms") when that comes first, since no press is judged
    // outside its own window. At margin 0 (corpus_schedules_at_zero) the band
    // is that one point. Fails on a one-point band at a margin above 0, on a
    // band wider than the margin, and when no corpus anchor has its whole
    // margin inside its window.
    int whole_margin = 0, at_zero = 0;
    for (const CorpusSchedules* all : {&corpus_schedules(), &corpus_schedules_at_zero()}) {
        report_corpus_failures(*all);
        for (const CorpusSchedule& cs : all->paths) {
            INFO(cs.chart);
            const double m = cs.schedule.at("margin_ms").get<double>();
            for (const AnchorPress& a : anchor_presses(cs.schedule)) {
                const json& p = *a.row;
                INFO("chord " << p.at("chord").get<int>() << " at margin " << m);
                CHECK(p.at("latest_ms").get<double>() == a.judge);
                const Band b = band_of(p);
                CHECK(b.from_ms == a.judge);
                const double window_to = p.at("window_to_ms").get<double>();
                CHECK(b.to_ms == std::min(a.judge + m, window_to));
                if (m == 0.0) {
                    ++at_zero;
                    CHECK(b.to_ms == b.from_ms);
                    continue;
                }
                if (a.judge < window_to) CHECK(b.to_ms > b.from_ms);
                if (a.judge + m <= window_to) ++whole_margin;
            }
        }
    }
    CHECK_MESSAGE(whole_margin > 0, "no corpus anchor has its whole margin inside its window");
    CHECK_MESSAGE(at_zero > 0, "no corpus anchor at margin 0");
}

TEST_CASE("schedule from engine: every press an anchor's end moves holds with the anchor at either end of its band") {
    // On every stored path of every testdata/input chart. For each anchor and
    // each SP-end step its chord moves (Activation::end_anchor_tick), the end
    // lands where step_end_at_lead_ms puts it with the anchor judged at its
    // band's front and at its band's back. A press judged by that end (its row
    // names the activation in "timed_from_end", and end_judged) has its
    // "latest_ms" at or before the end; a press judged after it (a
    // squeeze-out's late gem, or a chord after the activation's stored end
    // that Hydra pays outside, as outside_band takes it) has its
    // "earliest_ms" after the end. An sp_end, early_fill or
    // squeeze_out_inside press is judged by the activation's last step; a
    // squeeze's own press by that squeeze's step (Activation::squeeze_end_step).
    // Fails when the band is widened and a kind of press around the end is
    // left built for the anchor on its one point, and when the corpus holds
    // no press on either side.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int by_end = 0, after_end = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const json& s = cs.schedule;
        const ChordTimes chords = chord_times(*cs.song);
        const SongTiming& timing = cs.song->timing();
        const ReplayResult& r = cs.replay.result;
        for (const AnchorPress& anchor : anchor_presses(s)) {
            const double anchor_ms = r.chords[anchor.place].ms;
            const Band band = band_of(*anchor.row);
            INFO("anchor chord " << anchor.row->at("chord").get<int>());
            for (size_t a = 0; a < cs.acts.size(); ++a) {
                const Activation& act = *cs.acts[a];
                if (act.sp_end_steps.empty()) continue;
                const size_t last = act.sp_end_steps.size() - 1;
                // The step that bands a press row of this activation, or unset.
                auto step_of = [&](const json& p, size_t place) -> std::optional<size_t> {
                    const std::string rule = p.at("rule").get<std::string>();
                    if (rule == "sp_end" || rule == "early_fill" || rule == "squeeze_out_inside" || rule == "plain")
                        return last;
                    for (size_t k = 0; k < act.sqinouts.size(); ++k)
                        if (act.squeeze_chord_tick(k) == std::optional<int64_t>(r.chords[place].tick))
                            return act.squeeze_end_step(k);
                    return std::nullopt;
                };
                for (size_t place = 0; place < r.chords.size(); ++place) {
                    const ReplayChord& c = r.chords[place];
                    // Whether a "plain" press of this chord with gems `gems`
                    // is paid outside, after this activation's stored end.
                    auto outside_after = [&](const std::vector<size_t>& gems) {
                        const std::optional<int64_t> deact = act.deact_tick();
                        if (!deact || c.tick <= *deact) return false;
                        for (const ReplayPayment& pay : c.paid_by) {
                            if (pay.forced_notes.empty()) return false;
                            for (size_t g : gems)
                                if (std::find(pay.forced_notes.begin(), pay.forced_notes.end(), g) !=
                                    pay.forced_notes.end())
                                    return false;
                        }
                        return true;
                    };
                    for (const json& p : s.at("presses")) {
                        if (p.at("chord").get<int>() != c.index || p.at("latest_steps").is_null()) continue;
                        const std::string rule = p.at("rule").get<std::string>();
                        const bool named = !p.at("timed_from_end").is_null() && p.at("timed_from_end").get<size_t>() == a;
                        const bool judged_by = named && end_judged(p);
                        const bool judged_after =
                            (named && late_gem(p)) ||
                            (rule == "plain" && outside_after(p.at("gems").get<std::vector<size_t>>()));
                        if (!judged_by && !judged_after) continue;
                        const std::optional<size_t> step = step_of(p, place);
                        REQUIRE(step.has_value());
                        const std::optional<int> mover = chords.at(act.end_anchor_tick(*step));
                        if (mover != std::optional<int>(static_cast<int>(anchor.place))) continue;
                        INFO("chord " << c.index << " " << rule << ", activation " << a << " step " << *step);
                        for (const double judged : {band.from_ms, band.to_ms}) {
                            const std::optional<double> end =
                                step_end_at_lead_ms(act, *step, Press::Late, judged - anchor_ms, timing);
                            REQUIRE(end.has_value());
                            INFO("anchor judged at " << judged << " ms puts the end at " << *end << " ms");
                            if (judged_by)
                                CHECK(p.at("latest_ms").get<double>() <= *end);
                            else
                                CHECK(p.at("earliest_ms").get<double>() > *end);
                        }
                        ++(judged_by ? by_end : after_end);
                    }
                }
            }
        }
    }
    CHECK_MESSAGE(by_end > 0, "no corpus press is judged by an end an anchor moves");
    CHECK_MESSAGE(after_end > 0, "no corpus press is judged after an end an anchor moves");
}

TEST_CASE("schedule from engine: the solver is given an anchor's one point, so every press it follows ends before it") {
    // On every stored path of every testdata/input chart. The solver's input
    // (schedule::SolveInput) bands each anchor at its one judge point, and
    // every press the anchor follows, as its chord's group or on one of its
    // pads, has a solved latest ("latest_ms", "latest_steps") before the
    // anchor's judge time by RangePoint's own order. Fails when the solver is
    // handed the widened band, since those latest points then move to the
    // judge time plus the margin.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int followed = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        schedule::SolveInput in;
        const json s = schedule::schedule_json(*cs.song, cs.acts, cs.replay.result, all.cfg.rules, fill_rule_for(all.cfg.legacy_fills), kMargin, {},
                                               nullptr, false, &in);
        REQUIRE(s.at("presses") == cs.schedule.at("presses"));
        std::map<std::pair<int, size_t>, size_t> input_of;  // (chord, group) -> place in the solver's input
        for (size_t r = 0; r < in.rows.size(); ++r) input_of[in.rows[r]] = r;
        for (const AnchorPress& a : anchor_presses(s)) {
            INFO("anchor chord " << a.row->at("chord").get<int>());
            const RangedPress& given = in.presses.at(input_of.at({a.row->at("chord").get<int>(), a.row->at("group").get<size_t>()}));
            CHECK(given.band.from_ms == a.judge);
            CHECK(given.band.to_ms == a.judge);
            for (size_t y : followed_presses(s, a.at)) {
                const json& p = s.at("presses")[y];
                if (p.at("latest_steps").is_null()) continue;
                INFO("it follows chord " << p.at("chord").get<int>() << " group " << p.at("group").get<size_t>());
                ++followed;
                const RangePoint latest{p.at("latest_ms").get<double>(), p.at("latest_steps").get<int>()};
                const RangePoint judge{a.judge, 0};
                CHECK(latest < judge);
            }
        }
    }
    CHECK_MESSAGE(followed > 0, "no corpus anchor follows another press");
}

TEST_CASE("schedule from engine: every press an anchor follows is placed before its judge time") {
    // On every stored path of every testdata/input chart. Each press an
    // anchor follows, as its chord's group or on one of its pads, is placed
    // (placed_at: its aim, or its range's front with no aim) before the
    // anchor's judge time, unless that press's whole solved range is the
    // judge time. The file's "presses_at_one_point" lists, with the anchor as
    // its later press, exactly those exceptions. Fails when a press is moved
    // onto the anchor's judge time, as a clamp of its aim to its latest point
    // does.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int checked = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const json& s = cs.schedule;
        const std::map<int, size_t> place_of = places_of(s);
        for (const AnchorPress& a : anchor_presses(s)) {
            const int chord = a.row->at("chord").get<int>();
            const size_t group = a.row->at("group").get<size_t>();
            INFO("anchor chord " << chord);
            std::set<std::pair<int, size_t>> exceptions;
            for (size_t y : followed_presses(s, a.at)) {
                const json& p = s.at("presses")[y];
                if (p.at("latest_steps").is_null()) continue;
                const std::pair<int, size_t> name{p.at("chord").get<int>(), p.at("group").get<size_t>()};
                INFO("it follows chord " << name.first << " group " << name.second);
                ++checked;
                if (p.at("earliest_ms").get<double>() == a.judge && p.at("latest_ms").get<double>() == a.judge) {
                    exceptions.insert(name);
                    continue;
                }
                const double ms = s.at("chords").at(place_of.at(name.first)).at("ms").get<double>();
                CHECK(placed_at(p, ms) < a.judge);
            }
            std::set<std::pair<int, size_t>> listed;
            for (const json& e : s.at("presses_at_one_point"))
                if (e.at("chord").get<int>() == chord && e.at("group").get<size_t>() == group)
                    listed.insert({e.at("after_chord").get<int>(), e.at("after_group").get<size_t>()});
            CHECK(listed == exceptions);
        }
    }
    CHECK_MESSAGE(checked > 0, "no corpus anchor follows another press");
}

TEST_CASE("schedule from engine: no ready press goes before a refused fill's deadline, and no listed fill is refused") {
    // For every activation of every corpus path and every fill of the song,
    // each fill's deadline read from its owner (activation_fill_deadline_ms,
    // under the fill rule the search ran under) and the ready time from the
    // activation (Activation::sp_ready_tick). When the search's test refuses
    // the fill for that ready time (fill_refuses, at the activation's own
    // e_window_ms), no press of the ready chord has a solved earliest before
    // the deadline. And no fill the path lists (a skipped fill, or the
    // activation's own chord when it is a fill) is refused: the schedule
    // leaves out a listed fill's gem, so a refused one would cut a press the
    // path needs early. Fails when the ready press's front is not set, or
    // when the search lists a fill it refused.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    const FillDeadlineRule rule = fill_rule_for(all.cfg.legacy_fills);
    for (const CorpusSchedule& cs : all.paths) {
        const Song& song = *cs.song;
        const ChordTimes chords = chord_times(song);
        std::map<int64_t, double> deadline_at;  // fill tick -> its deadline
        for (const SongTimestamp& ts : song.sequence)
            if (ts.has_activation())
                deadline_at[ts.timecode.ticks()] =
                    activation_fill_deadline_ms(song.timing(), ts.timecode.ticks(), *ts.activation_length, rule);
        for (size_t a = 0; a < cs.acts.size(); ++a) {
            const Activation& act = *cs.acts[a];
            const std::optional<int64_t> ready = act.sp_ready_tick();
            REQUIRE(ready.has_value());
            const double ready_ms = song.timecode(*ready).ms();
            std::vector<int64_t> listed = act.skipped_fill_ticks;
            if (deadline_at.count(act.timecode.ticks()) > 0) listed.push_back(act.timecode.ticks());
            for (int64_t t : listed) {
                INFO(cs.chart << " activation " << a << ": the listed fill at tick " << t);
                REQUIRE(deadline_at.count(t) == 1);
                CHECK_FALSE(fill_refuses(fill_e_offset(deadline_at.at(t), ready_ms), act.e_window_ms));
            }
            const std::optional<int> rc = chords.at(*ready);
            if (!rc) continue;  // no chord on the ready tick: no press makes Star Power ready
            const int index = cs.schedule.at("chords").at(static_cast<size_t>(*rc)).at("index").get<int>();
            for (const auto& [t, deadline] : deadline_at) {
                if (!fill_refuses(fill_e_offset(deadline, ready_ms), act.e_window_ms)) continue;
                for (const json& p : cs.schedule.at("presses")) {
                    if (p.at("chord").get<int>() != index || !p.contains("earliest_ms") || p.at("earliest_ms").is_null())
                        continue;
                    INFO(cs.chart << " activation " << a << ": chord " << index << "'s " << p.at("rule").get<std::string>()
                                  << " press against the refused fill at tick " << t);
                    CHECK(p.at("earliest_ms").get<double>() >= deadline);
                }
            }
        }
    }
}
