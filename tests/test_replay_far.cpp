// hydra_replay far-squeezes (tools/replay_far.h): the far list for every
// path the engine finds on the corpus charts, checked against the engine
// owners the list reads, and the command's refusals of bad arguments.

#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "app/analysis.h"
#include "app/config.h"
#include "core/backend_value.h"  // after_sp_end
#include "core/model.h"          // offset_from_sp_end, within_squeeze_window, kSqueezeWindowMs
#include "core/sqout_chord.h"    // squeeze_window_phrases
#include "core/squeeze_rating.h" // timing_tiers, tier_for, beyond_tier
#include "corpus_util.h"
#include "replay_far.h"

using namespace hydra;

namespace {

// One corpus chart analyzed the way far-squeezes analyzes it: the app's
// default settings, through analyze_chart_file.
struct FarChart {
    std::string path;
    app::AnalysisResult analysis;
};

const std::vector<FarChart>& far_charts() {
    static const std::vector<FarChart> charts = [] {
        std::vector<FarChart> out;
        const app::AnalysisSettings cfg = app::Settings{}.to_analysis_settings();
        for (const std::string& path : corpus::chart_paths()) {
            try {
                out.push_back(FarChart{path, app::analyze_chart_file(path, cfg)});
            } catch (const NoNotesError&) {
                continue;
            }
        }
        return out;
    }();
    return charts;
}

// Every activation of every path of every far chart, with the far list at
// `reach_ms`. `check` gets the chart, the activation and its far entry.
template <class Check>
void each_far_activation(double reach_ms, Check check) {
    for (const FarChart& c : far_charts()) {
        for (const Path* p : c.analysis.record.all_paths()) {
            const std::vector<FarActivation> far_acts = far_squeezes(c.analysis.song, *p, reach_ms);
            size_t i = 0;
            for (const Activation& act : p->walk_activations()) {
                CHECK(i < far_acts.size());
                if (i >= far_acts.size()) continue;
                check(c, act, far_acts[i]);
                ++i;
            }
            CHECK(i == far_acts.size());
        }
    }
}

}  // namespace

TEST_CASE("far-squeezes: corpus charts analyze, and some phrase sits past the squeeze window") {
    REQUIRE_FALSE(far_charts().empty());
    // The list is built for phrases the search never sees; a corpus with none
    // would leave every check below with nothing far to read.
    bool far_seen = false, near_seen = false;
    each_far_activation(kDefaultFarReachMs, [&](const FarChart&, const Activation&, const FarActivation& fa) {
        for (const FarPhrase& p : fa.phrases) (p.in_window ? near_seen : far_seen) = true;
    });
    CHECK(far_seen);
    CHECK(near_seen);
}

TEST_CASE("far-squeezes: a squeeze-out for every phrase the window collected, measured from the end its step moved") {
    each_far_activation(kDefaultFarReachMs, [](const FarChart& c, const Activation& act, const FarActivation& fa) {
        const size_t step_count = act.sp_end_step_count();
        std::vector<const FarPhrase*> outs;
        for (const FarPhrase& p : fa.phrases)
            if (p.kind == SqueezeKind::SqOut) outs.push_back(&p);
        CHECK(outs.size() == (step_count == 0 ? 0 : step_count - 1));
        for (size_t k = 0; k < outs.size(); ++k) {
            const FarPhrase& p = *outs[k];
            INFO(c.path << " activation " << fa.number << " step " << k + 1);
            CHECK(p.step.has_value());
            if (!p.step.has_value()) continue;
            CHECK(*p.step == k + 1);
            CHECK(p.phrase_tick == act.sp_end_step(k + 1).tick);
            CHECK(p.end_step == k);
            CHECK(p.end_tick == act.sp_end_step(k).end_tick);
            CHECK(p.anchor_tick == act.end_anchor_tick(k));
        }
    });
}

TEST_CASE("far-squeezes: a squeeze-in for every phrase past the deactivation node, out to the reach and no farther") {
    for (const double reach : {kDefaultFarReachMs, kSqueezeWindowMs}) {
        each_far_activation(reach, [reach](const FarChart& c, const Activation& act, const FarActivation& fa) {
            INFO(c.path << " activation " << fa.number << " reach " << reach);
            const std::optional<int64_t> d = act.deact_tick();
            std::vector<int64_t> listed;
            for (const FarPhrase& p : fa.phrases) {
                if (p.kind != SqueezeKind::SqIn) continue;
                CHECK(d.has_value());
                if (!d.has_value()) continue;
                CHECK(p.end_tick == *d);
                CHECK_FALSE(p.step.has_value());
                CHECK(core::after_sp_end(p.phrase_tick, *d));
                CHECK(p.gap_ms <= reach);
                listed.push_back(p.phrase_tick);
            }
            if (!d) return;
            // None left out: every phrase chord the rule takes is listed.
            const Song& song = c.analysis.song;
            const double d_ms = song.timing().timecode(*d).ms();
            for (const SongTimestamp& ts : song.sequence) {
                if (!ts.ends_sp_phrase() || !core::after_sp_end(ts.timecode.ticks(), *d)) continue;
                if (offset_from_sp_end(ts.timecode.ms(), d_ms) > reach) continue;
                CHECK(std::find(listed.begin(), listed.end(), ts.timecode.ticks()) != listed.end());
            }
        });
    }
}

TEST_CASE("far-squeezes: every in-window phrase is one squeeze_window_phrases gives for that end") {
    each_far_activation(kDefaultFarReachMs, [](const FarChart& c, const Activation&, const FarActivation& fa) {
        const Song& song = c.analysis.song;
        for (const FarPhrase& p : fa.phrases) {
            INFO(c.path << " activation " << fa.number << " phrase " << p.phrase_tick);
            CHECK(p.in_window == within_squeeze_window(p.gap_ms));
            CHECK(p.gap_ms == offset_from_sp_end(p.phrase_ms, p.end_ms));
            if (!p.in_window) continue;
            const std::vector<const SongTimestamp*> window =
                core::squeeze_window_phrases(song, song.timing().timecode(p.end_tick));
            CHECK(std::any_of(window.begin(), window.end(), [&](const SongTimestamp* ts) {
                return ts->timecode.ticks() == p.phrase_tick;
            }));
        }
    });
}

TEST_CASE("far-squeezes: each tier is tier_for on the listed effective ms, and Beyond is the engine's") {
    const std::vector<TimingTier> tiers = timing_tiers();
    bool rated = false;
    each_far_activation(kDefaultFarReachMs, [&](const FarChart& c, const Activation&, const FarActivation& fa) {
        for (const FarPhrase& p : fa.phrases) {
            INFO(c.path << " activation " << fa.number << " phrase " << p.phrase_tick);
            // A stored scale gives every figure; with none the phrase has none.
            CHECK(p.effective_ms.has_value() == p.scale.has_value());
            CHECK(p.tier.has_value() == p.effective_ms.has_value());
            if (!p.tier) continue;
            rated = true;
            const std::pair<std::string, std::string> want = tier_for(*p.effective_ms, tiers);
            CHECK(p.tier->name == want.first);
            CHECK(p.tier->tok == want.second);
            CHECK(p.tier->beyond == (want.second == beyond_tier(tiers).tok));
        }
    });
    CHECK(rated);
}

TEST_CASE("far_tier: a squeeze exactly on a tier's edge gets the band below the edge") {
    const std::vector<TimingTier> tiers = timing_tiers();
    int edges = 0;
    for (const TimingTier& t : tiers) {
        if (!t.cutoff) continue;
        ++edges;
        const FarTier on = far_tier(*t.cutoff);
        CHECK(on.name == t.name);
        CHECK(on.tok == t.tok);
        CHECK_FALSE(on.beyond);
    }
    CHECK(edges > 0);
    // Past the last edge is the open Beyond band.
    const FarTier past = far_tier(std::nextafter(beyond_edge_ms(), beyond_edge_ms() + 1.0));
    CHECK(past.beyond);
    CHECK(past.tok == beyond_tier(tiers).tok);
}

TEST_CASE("far-squeezes command: a bad argument exits 2 before any chart is read") {
    int emitted = 0;
    const EmitJson emit = [&](const nlohmann::json&, const std::string&, bool) { ++emitted; };
    CHECK(run_far({"hydra_replay", "far-squeezes"}, emit) == 2);
    CHECK(run_far({"hydra_replay", "far-squeezes", "--chart"}, emit) == 2);
    CHECK(run_far({"hydra_replay", "far-squeezes", "--chart", "x.chart", "--bogus"}, emit) == 2);
    CHECK(run_far({"hydra_replay", "far-squeezes", "--chart", "x.chart", "--reach", "-1"}, emit) == 2);
    CHECK(run_far({"hydra_replay", "far-squeezes", "--chart", "x.chart", "--index", "one"}, emit) == 2);
    CHECK(emitted == 0);
}
