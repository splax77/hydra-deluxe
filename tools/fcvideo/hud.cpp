#include "hud.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/winstr.h"

namespace fcvideo {

namespace {

nlohmann::json read_json_file(const std::string& path) {
    std::vector<uint8_t> bytes;
    try {
        bytes = hydra::read_file_bytes(path);
    } catch (const std::runtime_error&) {
        throw RunError("cannot read " + path);
    }
    try {
        return nlohmann::json::parse(bytes.begin(), bytes.end());
    } catch (const nlohmann::json::exception& e) {
        throw RunError(path + " is not valid JSON: " + e.what());
    }
}

Rect rect_from(const nlohmann::json& a, const std::string& path, const std::string& what) {
    if (!a.is_array() || a.size() != 4) throw RunError(path + ": " + what + " is not [x, y, w, h]");
    return Rect{a[0].get<int>(), a[1].get<int>(), a[2].get<int>(), a[3].get<int>()};
}

Rect scale_rect(const Rect& r, double s) {
    return Rect{static_cast<int>(std::lround(r.x * s)), static_cast<int>(std::lround(r.y * s)),
                static_cast<int>(std::lround(r.w * s)), static_cast<int>(std::lround(r.h * s))};
}

}  // namespace

std::vector<Layout> load_layouts(const std::string& path) {
    const nlohmann::json doc = read_json_file(path);
    if (!doc.is_array()) throw RunError(path + " is not a list of layouts");
    std::vector<Layout> out;
    for (const nlohmann::json& e : doc) {
        for (const char* key : {"name", "width", "height", "score", "disc"})
            if (!e.contains(key)) throw RunError(path + ": a layout has no \"" + key + "\"");
        Layout l;
        l.name = e.at("name").get<std::string>();
        l.width = e.at("width").get<int>();
        l.height = e.at("height").get<int>();
        l.score = rect_from(e.at("score"), path, l.name + "'s score");
        l.disc = rect_from(e.at("disc"), path, l.name + "'s disc");
        out.push_back(l);
    }
    return out;
}

std::vector<LayoutCandidate> layout_candidates(const std::vector<Layout>& layouts, int width, int height) {
    std::vector<LayoutCandidate> out;
    for (const Layout& l : layouts)
        if (l.width == width && l.height == height) out.push_back(LayoutCandidate{l.name, false, l.score, l.disc});
    for (const Layout& l : layouts) {
        if (l.width <= 0 || l.height <= 0) continue;
        if (l.width == width && l.height == height) continue;
        // Same shape: width / height equal, compared without division.
        if (static_cast<int64_t>(l.width) * height != static_cast<int64_t>(l.height) * width) continue;
        const double s = static_cast<double>(width) / l.width;
        out.push_back(LayoutCandidate{l.name, true, scale_rect(l.score, s), scale_rect(l.disc, s)});
    }
    return out;
}

std::vector<ShownTotal> load_shown_totals(const std::string& path) {
    const nlohmann::json doc = read_json_file(path);
    if (!doc.contains("chords") || !doc.at("chords").is_array())
        throw RunError(path + " has no \"chords\" list; is it hydra_replay score's file?");
    std::vector<ShownTotal> out;
    for (const nlohmann::json& c : doc.at("chords")) {
        if (!c.contains("ms") || !c.contains("cum_onscreen_total"))
            throw RunError(path + ": a chord has no \"ms\" or \"cum_onscreen_total\"");
        out.push_back(ShownTotal{c.at("ms").get<double>(), c.at("cum_onscreen_total").get<int64_t>()});
    }
    return out;
}

std::vector<QuietStretch> quiet_stretches(const std::vector<ShownTotal>& chords, double until_ms,
                                          const QuietOptions& opt) {
    std::vector<QuietStretch> out;
    double prev_ms = 0.0;
    int64_t shown = 0;
    auto add = [&](double from, double to) {
        if (to - from < opt.min_gap_ms) return;
        const double s = from + opt.edge_ms, e = std::min(to - opt.edge_ms, until_ms);
        if (e > s) out.push_back(QuietStretch{s, e, shown});
    };
    for (const ShownTotal& c : chords) {
        if (prev_ms >= until_ms) break;
        add(prev_ms, c.ms);
        prev_ms = c.ms;
        shown = c.total;
    }
    return out;
}

uint32_t changed_places(int64_t a, int64_t b) {
    uint32_t mask = 0;
    for (int p = 0; p < 19 && (a > 0 || b > 0 || p == 0); ++p) {
        // Place p is drawn when it is the ones place or the total reaches it.
        const bool drawn_a = p == 0 || a > 0, drawn_b = p == 0 || b > 0;
        if (drawn_a != drawn_b || (a % 10) != (b % 10)) mask |= 1u << p;
        a /= 10;
        b /= 10;
    }
    return mask;
}

ScoreActivity score_activity(const std::vector<Grey>& means, const std::vector<QuietStretch>& stretches) {
    ScoreActivity act;
    if (means.empty()) return act;
    act.w = means[0].w;
    act.h = means[0].h;
    const size_t n = static_cast<size_t>(act.w) * static_cast<size_t>(act.h);
    act.strength.assign(n, 0.0f);
    act.place.assign(n, static_cast<int8_t>(-1));
    const size_t steps = std::min(means.size(), stretches.size());
    if (steps < 2) return act;
    for (size_t i = 0; i < steps; ++i)
        if (means[i].w != act.w || means[i].h != act.h)
            throw RunError("the quiet-stretch pictures are not all one size");

    std::vector<uint32_t> masks;
    for (size_t i = 1; i < steps; ++i) masks.push_back(changed_places(stretches[i - 1].shown, stretches[i].shown));

    for (int p = 0; p < 19; ++p) {
        size_t on = 0, off = 0;
        for (uint32_t m : masks) {
            if ((m >> p) & 1u)
                ++on;
            else
                ++off;
        }
        if (on == 0 || off == 0) continue;
        for (size_t px = 0; px < n; ++px) {
            double sum_on = 0.0, sum_off = 0.0;
            for (size_t k = 0; k < masks.size(); ++k) {
                const double d = std::fabs(static_cast<double>(means[k + 1].px[px]) - means[k].px[px]);
                if ((masks[k] >> p) & 1u)
                    sum_on += d;
                else
                    sum_off += d;
            }
            const double s = sum_on / static_cast<double>(on) - sum_off / static_cast<double>(off);
            if (s > act.strength[px]) {
                act.strength[px] = static_cast<float>(s);
                act.place[px] = static_cast<int8_t>(p);
            }
        }
    }
    return act;
}

std::optional<Rect> box_from_activity(const ScoreActivity& act, double fraction) {
    float top = 0.0f;
    for (float s : act.strength) top = std::max(top, s);
    if (top <= 0.0f) return std::nullopt;
    const float cut = static_cast<float>(fraction) * top;
    int x0 = act.w, y0 = act.h, x1 = -1, y1 = -1;
    for (int y = 0; y < act.h; ++y)
        for (int x = 0; x < act.w; ++x)
            if (act.strength[static_cast<size_t>(y) * static_cast<size_t>(act.w) + static_cast<size_t>(x)] >= cut) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x);
                y1 = std::max(y1, y);
            }
    return Rect{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
}

nlohmann::json reading_json(const FrameReading& r) {
    nlohmann::json j{{"video_s", r.video_s}, {"song_ms", r.song_ms}};
    j["score"] = r.score ? nlohmann::json(*r.score) : nlohmann::json(nullptr);
    j["disc_number"] = r.disc_number ? nlohmann::json(*r.disc_number) : nlohmann::json(nullptr);
    j["disc_rgb"] = r.disc_rgb ? nlohmann::json{(*r.disc_rgb)[0], (*r.disc_rgb)[1], (*r.disc_rgb)[2]}
                               : nlohmann::json(nullptr);
    return j;
}

}  // namespace fcvideo
