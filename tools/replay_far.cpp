// hydra_replay far-squeezes (replay_far.h says what it lists and whose
// figures it prints).

#include "replay_far.h"

#include <cstdio>
#include <stdexcept>
#include <utility>

#include "app/analysis.h"       // analyze_chart_file
#include "app/config.h"         // Settings, kLegacyFillsFlag
#include "app/ini_errors.h"     // parse_whole_number
#include "app/path_view.h"      // activation_number
#include "app/rules_file.h"     // load_tool_rules
#include "core/backend_value.h" // after_sp_end
#include "core/note_window.h"   // chord_times, squeeze_presses, transfer_side
#include "core/squeeze_split.h" // SqueezeGeometry, equal_room_lead_ms, anchor_goes_early
#include "core/unknown_option.h"

namespace hydra {

namespace {

using json = nlohmann::json;

template <class T>
json optional_json(const std::optional<T>& v) {
    return v ? json(*v) : json(nullptr);
}

// One phrase squeezed across the end of step `end_step` of act.sp_end_steps.
// Every figure is the engine owner's answer for that end and that phrase.
FarPhrase far_phrase(const Song& song, const ChordTimes& chords, const Activation& act,
                     SqueezeKind kind, int64_t phrase_tick, size_t end_step,
                     std::optional<size_t> step) {
    const SongTiming& timing = song.timing();
    FarPhrase p;
    p.kind = kind;
    p.phrase_tick = phrase_tick;
    p.phrase_ms = timing.timecode(phrase_tick).ms();
    p.end_step = end_step;
    p.end_tick = act.sp_end_steps.at(end_step).end_tick;
    p.end_ms = timing.timecode(p.end_tick).ms();
    p.step = step;
    p.gap_ms = offset_from_sp_end(p.phrase_ms, p.end_ms);
    p.in_window = within_squeeze_window(p.gap_ms);
    p.anchor_tick = act.end_anchor_tick(end_step);

    // Which way the anchor is pressed is squeeze_presses' answer for a
    // squeeze of this kind and this offset, the same record the search stores.
    SPSqueeze q;
    q.kind = kind;
    q.offset_ms = p.gap_ms;
    p.anchor_press = squeeze_presses(q).anchor;

    p.scale = step_transfer_scale(act, end_step, timing);
    if (!p.scale) return p;
    p.ratio = transfer_side(*p.scale, p.anchor_press);
    p.effective_ms = effective_backend_ms(p.gap_ms, *p.ratio);
    p.tier = far_tier(*p.effective_ms);

    const std::optional<int> ca = chords.at(p.anchor_tick);
    const std::optional<int> cs = chords.at(phrase_tick);
    if (!ca || !cs) return p;
    SqueezeGeometry g;
    g.anchor_press = p.anchor_press;
    g.anchor_chord = *ca;
    g.anchor_ms = chords.ms[static_cast<size_t>(*ca)];
    g.anchor_side_ms = chords.sides_ms[static_cast<size_t>(*ca)];
    g.squeeze_chord = *cs;
    g.squeeze_ms = chords.ms[static_cast<size_t>(*cs)];
    g.squeeze_side_ms = chords.sides_ms[static_cast<size_t>(*cs)];
    g.end_ms = p.end_ms;
    g.ratio = *p.scale;
    g.timing = &timing;
    g.anchor_tick = p.anchor_tick;
    g.end_tick = p.end_tick;
    p.even_split_lead_ms = equal_room_lead_ms(g);
    return p;
}

json phrase_json(const FarPhrase& p) {
    SPSqueeze q;
    q.kind = p.kind;
    json j{{"kind", q.type_name()},
           {"phrase_tick", p.phrase_tick},
           {"phrase_ms", p.phrase_ms},
           {"end_step", p.end_step},
           {"end_tick", p.end_tick},
           {"end_ms", p.end_ms},
           {"step", optional_json(p.step)},
           {"gap_ms", p.gap_ms},
           {"in_window", p.in_window},
           {"anchor_tick", p.anchor_tick},
           {"anchor_goes_early", anchor_goes_early(p.anchor_press)},
           {"scale", p.scale ? json{{"early", p.scale->early}, {"late", p.scale->late}} : json(nullptr)},
           {"ratio", optional_json(p.ratio)},
           {"effective_ms", optional_json(p.effective_ms)},
           {"even_split_lead_ms", optional_json(p.even_split_lead_ms)}};
    if (p.tier)
        j["tier"] = json{{"name", p.tier->name}, {"tok", p.tier->tok}, {"beyond", p.tier->beyond}};
    else
        j["tier"] = nullptr;
    return j;
}

}  // namespace

FarTier far_tier(double effective_ms) {
    const std::vector<TimingTier> tiers = timing_tiers();
    std::pair<std::string, std::string> t = tier_for(effective_ms, tiers);
    FarTier out;
    out.beyond = t.second == beyond_tier(tiers).tok;
    out.name = std::move(t.first);
    out.tok = std::move(t.second);
    return out;
}

std::vector<FarActivation> far_squeezes(const Song& song, const Path& path, double reach_ms) {
    const ChordTimes chords = chord_times(song);
    std::vector<FarActivation> out;
    for (const Activation& act : path.walk_activations()) {
        FarActivation fa;
        fa.number = app::activation_number(out.size());
        fa.act_tick = act.timecode.ticks();
        fa.act_ms = act.timecode.ms();
        fa.deact_tick = act.deact_tick();
        fa.squeezed_out_tick = act.sqout_tick;
        const std::vector<SpEndStep>& steps = act.sp_end_steps;
        if (steps.empty() || !fa.deact_tick) {
            out.push_back(std::move(fa));
            continue;
        }
        // Squeeze-outs: every phrase the window collected, each a step after
        // the first, measured from the end its step moved.
        for (size_t k = 1; k < steps.size(); ++k)
            fa.phrases.push_back(far_phrase(song, chords, act, SqueezeKind::SqOut, steps[k].tick, k - 1, k));
        // Squeeze-ins: every phrase chord past the deactivation node, out to
        // the reach. The node is the last step's end, so that step's anchor
        // and scale are the ones that move it.
        const size_t last = steps.size() - 1;
        const int64_t d = *fa.deact_tick;
        const double d_ms = song.timing().timecode(d).ms();
        for (const SongTimestamp& ts : song.sequence) {
            if (!ts.flag_sp || !core::after_sp_end(ts.timecode.ticks(), d)) continue;
            if (offset_from_sp_end(ts.timecode.ms(), d_ms) > reach_ms) continue;
            fa.phrases.push_back(
                far_phrase(song, chords, act, SqueezeKind::SqIn, ts.timecode.ticks(), last, std::nullopt));
        }
        out.push_back(std::move(fa));
    }
    return out;
}

json far_json(const std::vector<FarActivation>& acts) {
    json arr = json::array();
    for (const FarActivation& a : acts) {
        json phrases = json::array();
        for (const FarPhrase& p : a.phrases) phrases.push_back(phrase_json(p));
        arr.push_back(json{{"number", a.number},
                           {"act_tick", a.act_tick},
                           {"act_ms", a.act_ms},
                           {"deact_tick", optional_json(a.deact_tick)},
                           {"sqout_tick", optional_json(a.squeezed_out_tick)},
                           {"phrases", phrases}});
    }
    return arr;
}

const char* far_usage() {
    static const std::string text =
        "  hydra_replay far-squeezes --chart <file> [--index N] [--reach MS]\n"
        "                     [--rules <file>] [--legacy-fills] [--out <json>] [--pretty]\n"
        "far-squeezes analyzes the chart at the app's default settings and lists,\n"
        "for each activation of path N (default 0, the best path), every phrase\n"
        "the window collected as a squeeze-out and every phrase past the SP end,\n"
        "out to --reach ms (default " +
        std::to_string(static_cast<long long>(kDefaultFarReachMs)) +
        "), as a squeeze-in, with the engine's\n"
        "gap, effective size, tier and even split for each (tools/replay_far.h).\n";
    return text.c_str();
}

int run_far(const std::vector<std::string>& args, const EmitJson& emit) {
    std::string chart;
    std::string out;
    std::optional<std::string> rules_path;
    bool pretty = false;
    bool legacy_fills = false;
    int index = 0;
    double reach_ms = kDefaultFarReachMs;
    for (size_t i = 2; i < args.size(); ++i) {
        const std::string& k = args[i];
        if (k == "--pretty") {
            pretty = true;
            continue;
        }
        if (k == app::kLegacyFillsFlag) {
            legacy_fills = true;
            continue;
        }
        if (k != "--chart" && k != "--index" && k != "--reach" && k != "--rules" && k != "--out") {
            std::fprintf(stderr, "%s\n%s", unknown_option_line(k).c_str(), far_usage());
            return 2;
        }
        if (i + 1 >= args.size()) {
            std::fprintf(stderr, "missing value for %s\n", k.c_str());
            return 2;
        }
        const std::string& v = args[++i];
        if (k == "--chart") {
            chart = v;
        } else if (k == "--out") {
            out = v;
        } else if (k == "--rules") {
            rules_path = v;
        } else {
            const std::optional<int> n = app::parse_whole_number(v);
            if (!n || *n < 0) {
                std::fprintf(stderr, "%s takes a whole number, 0 or more, not \"%s\"\n", k.c_str(),
                             v.c_str());
                return 2;
            }
            if (k == "--index") index = *n;
            else reach_ms = static_cast<double>(*n);
        }
    }
    if (chart.empty()) {
        std::fprintf(stderr, "far-squeezes takes --chart\n%s", far_usage());
        return 2;
    }

    app::Settings s;  // the app's defaults
    if (const int code = app::load_tool_rules(rules_path, s.rules)) return code;
    s.legacy_fills = legacy_fills;

    const app::AnalysisResult analysis = app::analyze_chart_file(chart, s.to_analysis_settings());
    const std::vector<const Path*> paths = analysis.record.all_paths();
    if (static_cast<size_t>(index) >= paths.size())
        throw std::runtime_error("--index " + std::to_string(index) + " names no path; the chart has " +
                                 std::to_string(paths.size()));

    emit(json{{"chart", chart},
              {"chartmode", s.chartmode_key()},
              {"path_index", index},
              {"path_count", paths.size()},
              {"pathstring", paths[static_cast<size_t>(index)]->pathstring()},
              {"reach_ms", reach_ms},
              {"squeeze_window_ms", kSqueezeWindowMs},
              {"activations", far_json(far_squeezes(analysis.song, *paths[static_cast<size_t>(index)], reach_ms))}},
         out, pretty);
    return 0;
}

}  // namespace hydra
