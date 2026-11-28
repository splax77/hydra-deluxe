// The press schedule takes every press time from the engine and stops where no
// engine owner answers (tools/replay_schedule.h, schedule_json). Each case
// builds a schedule and checks a press against the engine call that owns it:
// a plain press against window_band, a squeeze press against
// squeeze_judge_times, a waiting gem against the span same_pad_walk returns,
// a chord paid on a Star Power end against end_band. The stop cases write a
// chart and check that schedule_json throws naming the chord.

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
#include "core/pad_order.h"       // same_pad_walk, notes_on_pad
#include "core/replay.h"
#include "core/rules.h"
#include "core/scoring.h"         // sqout_late_notes
#include "core/squeeze_rating.h"  // step_transfer_scale
#include "core/squeeze_split.h"   // squeeze_geometry, squeeze_judge_times, end_shift_ms, the bands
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

// A band as the engine gives it, with the end's strictness the walk reports
// for a waiting gem (false for every other band).
struct WantBand {
    Band band;
    bool to_strict = false;
};

// The band a press row writes (band_json plus "to_strict") equals `want`.
void check_band(const json& press, const WantBand& want) {
    const json& b = press.at("band");
    CHECK(b.at("from_ms").get<double>() == want.band.from_ms);
    CHECK(b.at("to_ms").get<double>() == want.band.to_ms);
    CHECK(b.at("from_strict").get<bool>() == want.band.from_strict);
    CHECK(b.at("to_strict").get<bool>() == want.to_strict);
}

// A judge time equal to `want` up to the rounding of a chord's time taken off
// and added back (the press row holds its aim off the chord's time).
doctest::Approx judge_at(double want) { return doctest::Approx(want).epsilon(1e-12); }

// One timed squeeze of a path, as the engine places its two hits.
struct TimedSqueeze {
    size_t act = 0;
    size_t k = 0;
    SqueezeGeometry g;
    SqueezeJudgeTimes t;
};

// What the engine says about one scheduled path, read once for the cases
// below: the chord list, each timed squeeze's two judge times, the span the
// same-pad walk gives each waiting gem, each activation's final end shift,
// the squeeze chords, and the schedule's presses by chord place.
struct PathFacts {
    ChordTimes chords;
    std::vector<TimedSqueeze> timed;
    std::map<std::pair<size_t, size_t>, WantBand> spans;  // (chord place, gem place) -> its span
    std::vector<std::vector<size_t>> sent;                // the gems the schedule sends, by chord place
    std::vector<double> final_shift;                      // by activation place
    std::map<int64_t, size_t> act_at;                     // activation tick -> place
    std::set<size_t> squeeze_chords;
    std::map<size_t, std::vector<const json*>> presses;   // chord place -> its presses
};

PathFacts facts_of(const CorpusSchedule& cs, const core::Rules& rules) {
    PathFacts f;
    const Song& song = *cs.song;
    const SongTiming& timing = song.timing();
    f.chords = chord_times(song);
    const ReplayResult& r = cs.replay.result;

    std::map<int, size_t> place_of;  // replay chord index -> place
    for (size_t i = 0; i < r.chords.size(); ++i) place_of[r.chords[i].index] = i;
    for (const json& p : cs.schedule.at("presses")) f.presses[place_of.at(p.at("chord").get<int>())].push_back(&p);

    // The gems the player sends: a declined chord's kept gems, else every gem.
    const json& rows = cs.schedule.at("chords");
    f.sent.resize(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].at("declined").get<bool>()) {
            f.sent[i] = rows[i].at("kept_gems").get<std::vector<size_t>>();
        } else {
            for (size_t k = 0; k < rows[i].at("gems").size(); ++k) f.sent[i].push_back(k);
        }
    }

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
            f.timed.push_back({a, k, *g, squeeze_judge_times(*g)});
        }
    }

    // Each timed squeeze's two hits, walked as the engine's overlap check
    // walks them: a squeeze-out's squeezed hit names its late gems.
    for (const TimedSqueeze& q : f.timed) {
        const PlacedHit anchor{q.t.anchor_chord, q.t.anchor_judge_ms, {}};
        PlacedHit squeezed{q.t.squeeze_chord, q.t.squeeze_judge_ms, {}};
        if (!is_sqin_squeeze(cs.acts[q.act]->sqinouts[q.k]))
            squeezed.notes =
                sqout_late_notes(f.chords.chords[static_cast<size_t>(q.t.squeeze_chord)], rules.sqout_rule);
        const std::vector<std::pair<PlacedHit, PlacedHit>> walks{{anchor, squeezed}, {squeezed, anchor}};
        for (const std::pair<PlacedHit, PlacedHit>& w : walks) {
            std::vector<WalkSpan> spans;
            CHECK_FALSE(same_pad_walk(f.chords, w.first, w.second, &spans).has_value());
            const Chord::NoteList moved_notes = f.chords.chords[static_cast<size_t>(w.first.chord_place)].note_list(true);
            for (const WalkSpan& s : spans) {
                if (s.is_other) continue;
                const size_t p = static_cast<size_t>(s.chord_place);
                for (size_t gem : notes_on_pad(f.chords, p, moved_notes[s.pad_note])) {
                    if (std::find(f.sent[p].begin(), f.sent[p].end(), gem) == f.sent[p].end()) continue;
                    f.spans.emplace(std::pair<size_t, size_t>{p, gem},
                                    WantBand{Band{s.start_ms, s.end_ms, s.start_strict}, s.end_strict});
                }
            }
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
        const auto led = std::find_if(f.timed.begin(), f.timed.end(),
                                      [&](const TimedSqueeze& q) { return q.g.anchor_chord == *anchor; });
        if (led == f.timed.end()) continue;
        const size_t last = act.sp_end_steps.size() - 1;
        const std::optional<TransferScale> own = step_transfer_scale(act, last, timing);
        if (!own) {
            CHECK(led->t.lead_ms == 0.0);
            continue;
        }
        const Press way = led->g.anchor_press;
        f.final_shift[a] = end_shift_ms(way, moving_side(way, *own), &timing, act.end_anchor_tick(last),
                                        act.sp_end_steps[last].end_tick, led->t.lead_ms);
    }
    return f;
}

// The press of chord place `p` that holds gem `gem`, or null.
const json* press_holding(const PathFacts& f, size_t p, size_t gem) {
    const auto it = f.presses.find(p);
    if (it == f.presses.end()) return nullptr;
    for (const json* press : it->second) {
        const std::vector<size_t> gems = press->at("gems").get<std::vector<size_t>>();
        if (std::find(gems.begin(), gems.end(), gem) != gems.end()) return press;
    }
    return nullptr;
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

}  // namespace

// ---- corpus cases ---------------------------------------------------------

TEST_CASE("schedule from engine: every waiting gem aims at the middle of its same_pad_walk span") {
    // On every corpus path: each gem the same-pad walk gives a span (asked
    // about each timed squeeze's two hits, as overlap_failure asks) is sent
    // in a "same_pad_wait" press whose band is that span and whose aim is
    // band_middle_ms of it. Fails if a waiting gem is timed by anything else.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int waiting = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs, all.cfg.rules);
        for (const auto& entry : f.spans) {
            const size_t p = entry.first.first;
            const size_t gem = entry.first.second;
            INFO("chord " << p << " gem " << gem);
            const json* press = press_holding(f, p, gem);
            REQUIRE(press != nullptr);
            CHECK(press->at("rule").get<std::string>() == "same_pad_wait");
            check_band(*press, entry.second);
            const double ms = cs.replay.result.chords[p].ms;
            CHECK(ms + press->at("aim_ms").get<double>() == judge_at(band_middle_ms(entry.second.band)));
            ++waiting;
        }
    }
    CHECK(waiting > 0);
}

TEST_CASE("schedule from engine: every plain press is banded by window_band and aims at its middle") {
    // On every corpus path: each "plain" press's band is window_band of its
    // chord's time and side (chord_times), and its aim is that band's middle
    // off the chord's time.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int plain = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs, all.cfg.rules);
        for (const auto& entry : f.presses) {
            const size_t i = entry.first;
            const double ms = cs.replay.result.chords[i].ms;
            const Band want = window_band(ms, f.chords.sides_ms[i]);
            for (const json* press : entry.second) {
                if (press->at("rule").get<std::string>() != "plain") continue;
                INFO("chord " << i);
                ++plain;
                check_band(*press, WantBand{want, false});
                CHECK(ms + press->at("aim_ms").get<double>() == judge_at(band_middle_ms(want)));
            }
        }
    }
    CHECK(plain > 0);
}

TEST_CASE("schedule from engine: each squeeze press is judged where squeeze_judge_times puts it") {
    // On every corpus path, for each timed squeeze: every press of its anchor
    // is an "anchor" press judged at squeeze_judge_times' anchor time; a
    // squeeze-in's presses are judged at its squeeze time; a squeeze-out's
    // one late press is judged at its squeeze time, so the squeezed-out note
    // keeps the engine's split.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int squeezes = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs, all.cfg.rules);
        for (const TimedSqueeze& q : f.timed) {
            INFO("anchor chord " << q.t.anchor_chord << ", squeeze chord " << q.t.squeeze_chord);
            ++squeezes;
            const size_t anchor = static_cast<size_t>(q.t.anchor_chord);
            const size_t squeezed = static_cast<size_t>(q.t.squeeze_chord);
            REQUIRE(f.presses.count(anchor) > 0);
            for (const json* press : f.presses.at(anchor)) {
                CHECK(press->at("rule").get<std::string>() == "anchor");
                CHECK(cs.replay.result.chords[anchor].ms + press->at("aim_ms").get<double>() ==
                      judge_at(q.t.anchor_judge_ms));
            }
            REQUIRE(f.presses.count(squeezed) > 0);
            const bool sqin = is_sqin_squeeze(cs.acts[q.act]->sqinouts[q.k]);
            const std::string squeeze_rule = sqin ? "squeeze_in" : "squeeze_out_late";
            int judged = 0;
            for (const json* press : f.presses.at(squeezed)) {
                if (press->at("rule").get<std::string>() != squeeze_rule) continue;
                ++judged;
                CHECK(cs.replay.result.chords[squeezed].ms + press->at("aim_ms").get<double>() ==
                      judge_at(q.t.squeeze_judge_ms));
            }
            if (sqin) CHECK(judged > 0);
            else CHECK(judged == 1);
        }
    }
    CHECK(squeezes > 0);
}

TEST_CASE("schedule from engine: in a waiting chord on two pads only the walked pad's gems wait") {
    // On every corpus path: in a chord where some sent gems have a same-pad
    // walk span and others have none, and the chord's gems sit on more than
    // one pad, each gem with no span is in no "same_pad_wait" press and keeps
    // the chord's own plain press: window_band, aimed at its middle. The gems
    // with a span are the ones notes_on_pad names (facts_of), and the first
    // case checks their aim. The count fails the case if the corpus has no
    // such chord.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int chords_on_two_pads = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs, all.cfg.rules);
        std::set<size_t> waiting_chords;
        for (const auto& entry : f.spans) waiting_chords.insert(entry.first.first);
        for (size_t p : waiting_chords) {
            const Chord::NoteList notes = f.chords.chords[p].note_list(true);
            std::set<uint32_t> pads;
            std::vector<size_t> free_gems;
            for (size_t gem : f.sent[p]) {
                pads.insert(lane_bit(notes[gem]));
                if (f.spans.count({p, gem}) == 0) free_gems.push_back(gem);
            }
            if (pads.size() < 2 || free_gems.empty()) continue;
            ++chords_on_two_pads;
            INFO("chord " << p);
            const double ms = cs.replay.result.chords[p].ms;
            const Band own = window_band(ms, f.chords.sides_ms[p]);
            for (size_t gem : free_gems) {
                INFO("gem " << gem);
                const json* press = press_holding(f, p, gem);
                REQUIRE(press != nullptr);
                CHECK(press->at("rule").get<std::string>() == "plain");
                check_band(*press, WantBand{own, false});
                CHECK(ms + press->at("aim_ms").get<double>() == judge_at(band_middle_ms(own)));
            }
        }
    }
    CHECK(chords_on_two_pads > 0);
}

TEST_CASE("schedule from engine: rule 8, a chord paid on a Star Power end is judged by that end") {
    // On every corpus path: a chord the replay's paid_by pays at an offset of
    // zero or more (on the end, or after it under the leeway), that is not a
    // squeeze's chord, is pressed only in "sp_end" presses. Each one's band is
    // end_band at that end as its anchor's lead moves it (end_shift_ms), and
    // its aim is the band's middle. Every "sp_end" press is on such a chord.
    // Fails if such a chord is pressed at its own time, including one paid up
    // to 3 ms after its end.
    const CorpusSchedules& all = corpus_schedules();
    report_corpus_failures(all);
    int on_end = 0;
    for (const CorpusSchedule& cs : all.paths) {
        INFO(cs.chart);
        const PathFacts f = facts_of(cs, all.cfg.rules);
        const SongTiming& timing = cs.song->timing();
        const json& rows = cs.schedule.at("chords");
        std::set<size_t> paid_on_end;
        for (size_t i = 0; i < cs.replay.result.chords.size(); ++i) {
            const ReplayChord& c = cs.replay.result.chords[i];
            std::optional<double> end;
            for (const ReplayPayment& pay : c.paid_by) {
                if (pay.offset_ms < 0.0) continue;
                const size_t a = f.act_at.at(pay.act_tick);
                end = timing.timecode(pay.deact_tick).ms() + f.final_shift[a];
                break;
            }
            if (!end || f.squeeze_chords.count(i) > 0) continue;
            paid_on_end.insert(i);
            INFO("chord " << i);
            const auto it = f.presses.find(i);
            if (it == f.presses.end()) {
                // A skipped fill with nothing left to send gets no press.
                CHECK(rows[i].at("declined").get<bool>());
                CHECK(rows[i].at("kept_gems").empty());
                continue;
            }
            ++on_end;
            const Band want = end_band(c.ms, f.chords.sides_ms[i], *end);
            for (const json* press : it->second) {
                CHECK(press->at("rule").get<std::string>() == "sp_end");
                check_band(*press, WantBand{want, false});
                CHECK(c.ms + press->at("aim_ms").get<double>() == judge_at(band_middle_ms(want)));
            }
        }
        for (const auto& entry : f.presses)
            for (const json* press : entry.second)
                if (press->at("rule").get<std::string>() == "sp_end") {
                    INFO("sp_end press on chord " << entry.first);
                    CHECK(paid_on_end.count(entry.first) > 0);
                }
    }
    CHECK(on_end > 0);
}

// ---- the guard and the stop cases, on charts the test writes -------------

TEST_CASE("schedule from engine: the pad-order guard stops the schedule and names the chord") {
    // Chord 5 (tick 3072, Red and Kick) is squeezed out of the end at tick
    // 3082, led early by the clamp on chord 2. Under first_note one gem is
    // late; the other is pressed inside, aimed at the middle of the band from
    // its window's front edge to the moved end, so before chord 5's own time.
    // Chord 4 sits 8 ticks before chord 5 on the inside gem's pad and is
    // pressed plain at its own time. The walk steps only the late gem's pad
    // (rule 9), so the two presses on the inside gem's pad reach the guard out
    // of chart order, and pad_press_order_failure names chord 5.
    Chord squeezed;
    squeezed.add_note(NoteColor::Red);
    squeezed.add_note(NoteColor::Kick);
    const std::vector<size_t> late = sqout_late_notes(squeezed, core::SqOutRule::FirstNote);
    const Chord::NoteList gems = squeezed.note_list(true);
    REQUIRE(late.size() == 1);
    REQUIRE(gems.size() == 2);
    const NoteColor inside_colour = gems[late[0] == 0 ? 1 : 0].colortype;

    Song song = plain_song({0, 768, 1536, 2304, 3064, 3072, 3840});
    song.sequence[4].chord = Chord{};
    song.sequence[4].chord.add_note(inside_colour);
    song.sequence[5].chord = squeezed;
    Activation act =
        activation_at(song, 768, {{768, 3000, SpEndKind::Activation}, {1536, 3082, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3082));
    act.sqout_tick = 3072;
    const std::string line =
        stop_line(song, {&act}, replay_path(song, {}), rules_with(core::SqOutRule::FirstNote));
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 5's press on pad"));
    CHECK(says(line, "pad_press_order_failure"));
    // The line names the condition that failed and the press before it.
    CHECK(says(line, "squeeze_out_inside press"));
    CHECK(says(line, "is not strictly after the press before it"));
    CHECK(says(line, "the press before it on that pad is chord 4's plain press"));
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

TEST_CASE("schedule from engine: a chord paid inside after an end a lead moved earlier stops naming the chord") {
    // The squeeze-out's end is one tick after chord 5 (tick 3073), so the
    // clamp's early lead moves the final end before chord 5's own time.
    // Chord 4 (Yellow, tick 3068) is paid inside by the window and sits after
    // that moved end without sitting on it (inside_moved_end): no engine owner
    // times it. A Blue chord at tick 3080 gives chord 5 a near neighbour on
    // each side.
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
    const std::string line = stop_line(song, {&act}, replay, core::default_rules());
    INFO(line);
    REQUIRE_FALSE(line.empty());
    CHECK(says(line, "chord 4 is paid inside the activation"));
    CHECK(says(line, "without sitting on that end"));
}

TEST_CASE("schedule from engine: an activating gem a walk meets keeps its chart time and the later press follows it") {
    // Chord 2 (Red, tick 1528) is the activation's chord, 8 ticks before the
    // clamp on chord 3 (Red, tick 1536) that leads chord 4's squeeze-out
    // early. Chord 2's window is still open when chord 3 is judged, so the
    // same-pad walk meets its Red gem, the one Chord::activation_note names.
    // The schedule holds that gem at its chart time, the way the walk holds a
    // squeeze's other hit: it keeps its plain press, waits in no span, and
    // chord 3's anchor press on the Red pad is judged strictly after it.
    // Fails if the activating gem is moved or waits, or if the schedule stops.
    Song song = plain_song({0, 768, 1528, 1536, 3072, 3840});
    song.sequence[4].chord.add_note(NoteColor::Kick);
    Activation act =
        activation_at(song, 1528, {{1528, 3000, SpEndKind::Activation}, {1536, 3082, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_out(song, 3072, 3082));
    act.sqout_tick = 3072;
    REQUIRE(act.squeeze_anchor_tick(0) == std::optional<int64_t>(1536));
    const ReplayResult replay = replay_path(song, {});
    REQUIRE(replay.chords.size() == 6);

    // The engine's answers: where chord 3's anchor hit is judged, and that the
    // walk from it finds every Red chord can be hit with chord 2 held at its
    // chart time.
    const ChordTimes chords = chord_times(song);
    const std::optional<SqueezeGeometry> g = squeeze_geometry(act, 0, chords, song.timing());
    REQUIRE(g.has_value());
    const SqueezeJudgeTimes t = squeeze_judge_times(*g);
    REQUIRE(t.anchor_chord == 3);
    const double chord2_ms = replay.chords[2].ms;
    REQUIRE(t.anchor_judge_ms < replay.chords[3].ms);  // led early, so the walk reaches back to chord 2
    REQUIRE_FALSE(same_pad_walk(chords, PlacedHit{3, t.anchor_judge_ms, {}}, PlacedHit{2, chord2_ms, {}}).has_value());

    const std::string line = stop_line(song, {&act}, replay, core::default_rules());
    INFO(line);
    REQUIRE(line.empty());
    const json out = schedule::schedule_json(song, {&act}, replay, core::default_rules());
    const json* chord2_press = nullptr;
    const json* chord3_press = nullptr;
    for (const json& p : out.at("presses")) {
        const int chord = p.at("chord").get<int>();
        if (chord == replay.chords[2].index) {
            CHECK(p.at("rule").get<std::string>() != "same_pad_wait");
            const std::vector<size_t> gems = p.at("gems").get<std::vector<size_t>>();
            if (std::find(gems.begin(), gems.end(), size_t{0}) != gems.end()) chord2_press = &p;
        }
        if (chord == replay.chords[3].index) chord3_press = &p;
    }
    REQUIRE(chord2_press != nullptr);
    REQUIRE(chord3_press != nullptr);
    CHECK(chord2_press->at("rule").get<std::string>() == "plain");
    CHECK(chord2_press->at("aim_ms").get<double>() == 0.0);
    CHECK(chord3_press->at("rule").get<std::string>() == "anchor");
    const double chord3_judge = replay.chords[3].ms + chord3_press->at("aim_ms").get<double>();
    CHECK(chord3_judge == judge_at(t.anchor_judge_ms));
    CHECK(chord3_judge > chord2_ms);
}

TEST_CASE("schedule from engine: a squeeze press a walk meets keeps its squeeze_judge_times time") {
    // One activation on chord 1 (tick 768) with two timed squeezes. Chord 4
    // (Red, tick 3010) is squeezed in against the end at tick 3000, anchored
    // on chord 1. Chord 5 (Red, tick 3018) is the clamp that leads chord 6's
    // squeeze-out (Red and Kick, tick 3590, end at tick 3600) early. Chord
    // 5's anchor hit is judged before its own time, so the same-pad walk from
    // it reaches back on the Red pad to chord 4, whose press is the
    // squeeze-in's. That press keeps the time the engine's split gives it
    // (squeeze_judge_times), waits in no span, and chord 5's anchor press on
    // the Red pad is judged strictly after it. Fails if chord 4's press is
    // moved or waits, or if the schedule stops.
    Song song = plain_song({0, 768, 1536, 2304, 3010, 3018, 3590, 3840});
    song.sequence[6].chord.add_note(NoteColor::Kick);
    Activation act = activation_at(
        song, 768,
        {{768, 3000, SpEndKind::Activation}, {3010, 3320, SpEndKind::SqIn}, {3018, 3600, SpEndKind::Clamped}});
    act.sqinouts.push_back(squeeze_in(song, 3010, 3000));
    act.sqinouts.push_back(squeeze_out(song, 3590, 3600));
    act.sqout_tick = 3590;
    REQUIRE_FALSE(act.sqinouts[0].needs_no_timing());
    REQUIRE_FALSE(act.sqinouts[1].needs_no_timing());
    REQUIRE(act.squeeze_chord_tick(0) == std::optional<int64_t>(3010));
    REQUIRE(act.squeeze_anchor_tick(0) == std::optional<int64_t>(768));
    REQUIRE(act.squeeze_anchor_tick(1) == std::optional<int64_t>(3018));
    const ReplayResult replay = replay_path(song, {});
    REQUIRE(replay.chords.size() == 8);

    // The engine's answers: both squeezes fit (Hydra's row reads neither
    // short), where each squeeze's hits are judged, that the walk from chord
    // 5's anchor hit meets chord 4 on the Red pad, and that it passes with
    // chord 4 held at its squeeze-in time.
    const core::Rules rules = core::default_rules();
    const ChordTimes chords = chord_times(song);
    for (size_t k = 0; k < act.sqinouts.size(); ++k) {
        const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, &song.timing(), rules.sqout_rule);
        REQUIRE(row.has_value());
        REQUIRE_FALSE(row->is_short());
    }
    const std::optional<SqueezeGeometry> g_in = squeeze_geometry(act, 0, chords, song.timing());
    const std::optional<SqueezeGeometry> g_out = squeeze_geometry(act, 1, chords, song.timing());
    REQUIRE(g_in.has_value());
    REQUIRE(g_out.has_value());
    const SqueezeJudgeTimes t_in = squeeze_judge_times(*g_in);
    const SqueezeJudgeTimes t_out = squeeze_judge_times(*g_out);
    REQUIRE(t_in.squeeze_chord == 4);
    REQUIRE(t_out.anchor_chord == 5);
    REQUIRE(t_out.anchor_judge_ms < replay.chords[5].ms);  // led early, so the walk reaches back
    const PlacedHit anchor5{5, t_out.anchor_judge_ms, {}};
    const PlacedHit squeezed6{6, t_out.squeeze_judge_ms, sqout_late_notes(chords.chords[6], rules.sqout_rule)};
    std::vector<WalkSpan> met;
    REQUIRE_FALSE(same_pad_walk(chords, anchor5, squeezed6, &met).has_value());
    REQUIRE(std::any_of(met.begin(), met.end(), [](const WalkSpan& s) { return s.chord_place == 4 && !s.is_other; }));
    REQUIRE_FALSE(same_pad_walk(chords, anchor5, PlacedHit{4, t_in.squeeze_judge_ms, {}}).has_value());

    const std::string line = stop_line(song, {&act}, replay, rules);
    INFO(line);
    REQUIRE(line.empty());
    const json out = schedule::schedule_json(song, {&act}, replay, rules);
    int chord4_presses = 0;
    std::optional<double> chord5_judge;
    for (const json& p : out.at("presses")) {
        const int chord = p.at("chord").get<int>();
        const double judge = replay.chords[static_cast<size_t>(p.at("chord").get<int>())].ms + p.at("aim_ms").get<double>();
        if (chord == replay.chords[4].index) {
            ++chord4_presses;
            CHECK(p.at("rule").get<std::string>() == "squeeze_in");
            CHECK(judge == judge_at(t_in.squeeze_judge_ms));
        }
        if (chord == replay.chords[5].index) {
            CHECK(p.at("rule").get<std::string>() == "anchor");
            CHECK(judge == judge_at(t_out.anchor_judge_ms));
            chord5_judge = judge;
        }
    }
    CHECK(chord4_presses > 0);
    REQUIRE(chord5_judge.has_value());
    CHECK(*chord5_judge > t_in.squeeze_judge_ms);
}

TEST_CASE("schedule from engine: a squeeze Hydra marks not feasible stops the schedule naming the chord") {
    // Mike Orlando - Tapped Out's first stored path at the app's default
    // settings holds a squeeze whose Dynamic Hit Window row reads short
    // (squeeze_window_ends). The path cannot be played as Hydra plans it, so
    // the schedule writes no file: it stops naming that squeeze's chord, its
    // anchor chord and the row's safe sum. Fails if the schedule times it.
    const app::AnalysisSettings cfg = app::Settings().to_analysis_settings();
    const std::string chart = corpus::chart_named("Mike Orlando - Tapped Out");
    REQUIRE_FALSE(chart.empty());
    const Song& song = corpus::song(chart, cfg.reading());
    const HydraRecord& rec = corpus::analyzed(chart, cfg);
    REQUIRE_FALSE(rec.all_paths().empty());
    const Path& path = *rec.all_paths().front();
    std::vector<const Activation*> acts;
    for (const Activation& a : path.walk_activations()) acts.push_back(&a);
    const PathReplay pr = replay_stored_path(song, path, cfg.rules);
    const ChordTimes chords = chord_times(song);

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
