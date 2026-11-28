// The press schedule takes every band from one engine owner and stops where no
// engine owner answers (tools/replay_schedule.h, schedule_json). Each corpus
// case builds a schedule and checks each press's band against the engine call
// that owns it (window_band, end_band, late_gem_band or the squeeze split's
// band) and its aim against its chord's time. The stop cases write a chart and
// check that schedule_json throws naming the chord.

#include "doctest.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "json.hpp"

#include "app/analysis.h"
#include "app/config.h"
#include "core/model.h"
#include "core/note_window.h"
#include "core/replay.h"
#include "core/rules.h"
#include "core/scoring.h"         // sqout_late_notes
#include "core/squeeze_rating.h"  // step_transfer_scale
#include "core/squeeze_split.h"   // squeeze_geometry, squeeze_judge_times, split_at_lead, end_shift_ms, the bands
#include "corpus_util.h"
#include "parse/song.h"
#include "replay_schedule.h"
#include "schedule_charts.h"  // plain_song, rules_with, stopped_on_short_squeeze

using namespace hydra;
using json = nlohmann::json;
using hydra::test::plain_song;
using hydra::test::rules_with;

namespace {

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
// one stop passed over is on a squeeze Hydra marks not feasible
// (stopped_on_short_squeeze): that path has no schedule to check, and the
// case "a squeeze Hydra marks not feasible stops the schedule" checks it.
struct CorpusSchedules {
    std::vector<CorpusSchedule> paths;
    std::vector<std::string> failures;
    app::AnalysisSettings cfg;
};

const CorpusSchedules& corpus_schedules() {
    static const CorpusSchedules all = [] {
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
                for (const Path* p : rec.all_paths()) {
                    CorpusSchedule s;
                    s.chart = path;
                    s.song = &song;
                    for (const Activation& a : p->walk_activations()) s.acts.push_back(&a);
                    s.replay = replay_stored_path(song, *p, out.cfg.rules);
                    try {
                        s.schedule = schedule::schedule_json(song, s.acts, s.replay.result, out.cfg.rules);
                    } catch (const std::runtime_error& e) {
                        // A path with a squeeze Hydra marks not feasible has
                        // no schedule (stopped_on_short_squeeze); any other
                        // stop is a failure.
                        if (!test::stopped_on_short_squeeze(e.what(), song, s.acts, out.cfg.rules)) throw;
                        continue;
                    }
                    out.paths.push_back(std::move(s));
                }
            } catch (const std::exception& e) {
                out.failures.push_back(path + ": " + e.what());
            }
        }
        return out;
    }();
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
    std::vector<double> final_shift;       // by activation place
    std::map<int64_t, size_t> act_at;      // activation tick -> place
    std::map<size_t, std::vector<const json*>> presses;  // chord place -> its presses
};

PathFacts facts_of(const CorpusSchedule& cs) {
    PathFacts f;
    const Song& song = *cs.song;
    const SongTiming& timing = song.timing();
    f.chords = chord_times(song);
    const ReplayResult& r = cs.replay.result;

    std::map<int, size_t> place_of;  // replay chord index -> place
    for (size_t i = 0; i < r.chords.size(); ++i) place_of[r.chords[i].index] = i;
    for (const json& p : cs.schedule.at("presses")) f.presses[place_of.at(p.at("chord").get<int>())].push_back(&p);

    for (size_t a = 0; a < cs.acts.size(); ++a) {
        const Activation& act = *cs.acts[a];
        f.act_at[act.timecode.ticks()] = a;
        for (size_t k = 0; k < act.sqinouts.size(); ++k) {
            const std::optional<int64_t> tick = act.squeeze_chord_tick(k);
            REQUIRE(tick.has_value());
            const std::optional<int> place = f.chords.at(*tick);
            REQUIRE(place.has_value());
            f.squeeze_chords.insert(static_cast<size_t>(*place));
            if (act.sqinouts[k].needs_no_timing()) continue;
            const std::optional<SqueezeGeometry> g = squeeze_geometry(act, k, f.chords, timing);
            REQUIRE(g.has_value());
            const SqueezeJudgeTimes t = squeeze_judge_times(*g);
            f.anchor_of[static_cast<size_t>(t.anchor_chord)] = f.timed.size();
            f.squeezed_of[static_cast<size_t>(t.squeeze_chord)] = f.timed.size();
            f.timed.push_back({a, k, *g, t, split_at_lead(*g, t.lead_ms)});
        }
    }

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
    if (f.anchor_of.count(i) > 0) return window_band(ms, side);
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
    if (f.squeeze_chords.count(i) > 0) return window_band(ms, side);
    const double last = last_judge_ms(ms, side);
    for (double end : paid_ends(cs, f, i))
        if (last > end) return end_band(ms, side, end);
    return window_band(ms, side);
}

// ---- charts the stop cases write --------------------------------------------

// An activation at `act_tick` on `song` whose meter was ready (two bars
// stored), with `steps` as its SP-end steps and a 1:1 ratio after its end.
Activation activation_at(const Song& song, int64_t act_tick, std::vector<SpEndStep> steps) {
    Activation act;
    act.timecode = song.timecode(act_tick);
    act.bank_rise_ticks = {0, act_tick};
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

// The line schedule_json stops with on `song`, or empty when it writes a file.
std::string stop_line(const Song& song, const std::vector<const Activation*>& acts, const ReplayResult& replay,
                      const core::Rules& rules) {
    try {
        (void)schedule::schedule_json(song, acts, replay, rules);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return "";
}

bool says(const std::string& line, const std::string& part) { return line.find(part) != std::string::npos; }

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
    // that needs no timing by window_band; a chord paid inside whose window
    // reaches past its payment's end by end_band at that end; every other
    // chord by window_band. The test asks each owner and compares.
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
                check_band(*press, owner_band(cs, f, i, *press));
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
            if (f.squeeze_chords.count(i) > 0 || f.anchor_of.count(i) > 0) continue;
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
                    check_band(*press, end_band(ms, side, end));
                    CHECK(press->at("rule").get<std::string>() == "sp_end");
                }
            }
            if (reaches) {
                ++reaching;
                continue;
            }
            ++inside_window;
            for (const json* press : list) check_band(*press, window_band(ms, side));  // skip_fill's too
        }
    }
    CHECK(reaching > 0);
    CHECK(inside_window > 0);
}

TEST_CASE("schedule from engine: each press aims at its chord's time, its band's front or nowhere") {
    // On every corpus path, for every press but an anchor's: a chord time
    // inside its band and before the band's last point is the aim (aim_ms
    // 0); a chord time on the band's last point or after it gives no aim
    // (null); a chord time before the band's front, or on a strict front,
    // aims at the front (a squeeze-out's late gem). An anchor aims at
    // squeeze_judge_times' anchor time. Fails if any such gem's aim differs.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int at_chart_time = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs);
        for (const auto& [i, list] : f.presses) {
            const double ms = cs.replay.result.chords[i].ms;
            for (const json* press : list) {
                const std::string rule = press->at("rule").get<std::string>();
                INFO("chord " << i << " " << rule);
                const json& aim = press->at("aim_ms");
                if (const auto an = f.anchor_of.find(i); an != f.anchor_of.end()) {
                    REQUIRE_FALSE(aim.is_null());
                    CHECK(ms + aim.get<double>() == judge_at(f.timed[an->second].t.anchor_judge_ms));
                    continue;
                }
                const Band b = band_of(*press);
                if (ms < b.from_ms || (ms == b.from_ms && b.from_strict)) {
                    REQUIRE_FALSE(aim.is_null());
                    CHECK(ms + aim.get<double>() == judge_at(b.from_ms));
                } else if (ms >= b.to_ms) {
                    CHECK(aim.is_null());
                } else {
                    REQUIRE_FALSE(aim.is_null());
                    CHECK(aim.get<double>() == 0.0);
                    ++at_chart_time;
                }
            }
        }
    }
    CHECK(at_chart_time > 0);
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
    // left out, fill_gem_left_out) has exactly one skip_fill press, and no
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
        const std::string line = stop_line(song, {&act}, replay, core::default_rules());
        INFO(line);
        REQUIRE(line.empty());
        const json s = schedule::schedule_json(song, {&act}, replay, core::default_rules());
        const std::vector<const json*> skip = chord_presses_under(s, 4, "skip_fill");
        REQUIRE(skip.size() == 1);
        return skip[0]->at("pad").get<uint32_t>();
    };

    // The control: chord 5's window is shut at chord 4's time, and the pick
    // is the Kick.
    const Song shut = fill_with_kick_at(3300);
    const ChordTimes shut_chords = chord_times(shut);
    REQUIRE(first_judge_ms(shut_chords.ms[5], shut_chords.sides_ms[5]) > shut_chords.ms[4]);
    const uint32_t kick = lane_bit(shut.sequence[5].chord.note_list(true).front());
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

TEST_CASE("schedule from engine: a passed-over fill that needs an early hit gets no skip_fill press") {
    // On every corpus path: a fill an activation passed over whose own figure
    // needs an early hit (early_fill_needs_timing true) has its gem pressed,
    // so its chord gets no skip_fill press, unless another activation left
    // the same fill's gem out. Fails by name when the corpus holds no such
    // fill.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int checked = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        std::set<int64_t> left_out;
        std::set<int64_t> pressed_fills;
        for (const Activation* a : cs.acts) {
            REQUIRE(a->skipped_fill_e_offsets.size() == a->skipped_fill_ticks.size());
            for (size_t k = 0; k < a->skipped_fill_ticks.size(); ++k)
                (early_fill_needs_timing(a->skipped_fill_e_offsets[k]) ? pressed_fills : left_out)
                    .insert(a->skipped_fill_ticks[k]);
        }
        for (const json& row : cs.schedule.at("chords")) {
            const int64_t tick = row.at("tick").get<int64_t>();
            if (pressed_fills.count(tick) == 0 || left_out.count(tick) > 0) continue;
            ++checked;
            const int idx = row.at("index").get<int>();
            INFO("chord " << idx);
            CHECK(chord_presses_under(cs.schedule, idx, "skip_fill").empty());
        }
    }
    CHECK_MESSAGE(checked > 0, "no corpus path passes over a fill that needs an early hit");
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
    const std::string line = stop_line(song, {&act}, replay, rules);
    INFO(line);
    REQUIRE(line.empty());
    const json s = schedule::schedule_json(song, {&act}, replay, rules);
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
    const std::string line = stop_line(song, {&act}, replay, core::default_rules());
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
    const std::string line = stop_line(song, {&act}, replay, core::default_rules());
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 4 is a skipped fill"));
    CHECK(says(line, "overlaps the window of chord 5"));
}

// ---- nothing is walked, on a chart the test writes -------------------------

TEST_CASE("schedule from engine: a same-pad stream before an end note keeps its chart times") {
    // A Red stream (ticks 2960 to 2992, 8 ticks apart) runs up to a Red chord
    // on the activation's end at tick 3000, all on one pad. The end chord is
    // paid inside on its end, so its band is end_band at that end and its
    // chart time is the band's last point: it has no aim. Nothing moves the
    // stream for it: every other chord's press aims at its own chart time.
    // Fails if any stream chord's aim is not its chart time.
    const Song song = plain_song({0, 768, 1536, 2304, 2960, 2968, 2976, 2984, 2992, 3000, 3840});
    const Activation act = activation_at(song, 768, {{768, 3000, SpEndKind::Activation}});
    ReplayWindow w;
    w.act_tick = 768;
    w.deact_tick = 3000;
    const ReplayResult replay = replay_path(song, {w});
    REQUIRE(replay.chords.size() == 11);
    REQUIRE_FALSE(replay.chords[9].paid_by.empty());
    const std::string line = stop_line(song, {&act}, replay, core::default_rules());
    INFO(line);
    REQUIRE(line.empty());
    const json out = schedule::schedule_json(song, {&act}, replay, core::default_rules());
    const double end_ms = song.timecode(3000).ms();
    int stream = 0;
    bool end_pressed = false;
    for (const json& p : out.at("presses")) {
        const size_t i = p.at("chord").get<size_t>();
        INFO("chord " << i);
        if (i == 9) {
            end_pressed = true;
            CHECK(p.at("aim_ms").is_null());
            CHECK(p.at("band").at("to_ms").get<double>() == end_ms);
            continue;
        }
        REQUIRE_FALSE(p.at("aim_ms").is_null());
        CHECK(p.at("aim_ms").get<double>() == 0.0);
        if (i >= 4) ++stream;
    }
    CHECK(end_pressed);
    CHECK(stream == 6);  // chords 4 to 8 and the one after the end, chord 10
}

// ---- the stop cases, on charts the test writes ---------------------------

TEST_CASE("schedule from engine: the pad-order guard stops an anchor judged before the Red press behind it") {
    // Chord 2 (Red, tick 1535) sits one tick before chord 3 (Red, tick 1536),
    // the clamp that leads chord 4's squeeze-out early. The schedule gives
    // chord 2 its chart time and places nothing for it, so the engine's anchor
    // judge time for chord 3 falls before it: on the Red pad chord 3's press is
    // not strictly after the press before it, and pad_press_order_failure
    // names chord 3. Fails if the guard lets that order through or its stop
    // names no condition or no press before.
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
    const std::string line = stop_line(song, {&act}, replay, core::default_rules());
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 3's press on pad"));
    CHECK(says(line, "pad_press_order_failure"));
    CHECK(says(line, "anchor press"));
    CHECK(says(line, "is not strictly after the press before it"));
    CHECK(says(line, "the press before it on that pad is chord 2's plain press"));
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
    const std::string line = stop_line(song, {&act}, replay_path(song, {}), core::default_rules());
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
        stop_line(song, {&act}, replay_path(song, {}), rules_with(core::SqOutRule::FirstNote));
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
    const std::string line = stop_line(song, {&early, &act}, replay_path(song, {}), core::default_rules());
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

    const json s = schedule::schedule_json(song, {&act}, replay, core::default_rules());
    std::vector<json> chord4;
    for (const json& p : s["presses"])
        if (p["chord"].get<int>() == 4) chord4.push_back(p);
    REQUIRE(chord4.size() == 1);
    CHECK(chord4[0]["rule"] == "sp_end");
    CHECK(chord4[0]["gems"].get<std::vector<size_t>>() == std::vector<size_t>{0});
    const Band want = end_band(replay.chords[4].ms, chords.sides_ms[4], moved_end);
    const json& band = chord4[0]["band"];
    CHECK(band["from_ms"].get<double>() == doctest::Approx(want.from_ms));
    CHECK(band["to_ms"].get<double>() == doctest::Approx(want.to_ms));
    CHECK(band["from_strict"].get<bool>() == want.from_strict);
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

        const std::string line = stop_line(song, acts, pr.result, cfg.rules);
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

    const std::string line = stop_line(song, acts, pr.result, cfg.rules);
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "Hydra marks it not feasible"));
    CHECK(std::any_of(short_squeezes.begin(), short_squeezes.end(), [&](const std::vector<std::string>& parts) {
        return std::all_of(parts.begin(), parts.end(), [&](const std::string& part) { return says(line, part); });
    }));
}
