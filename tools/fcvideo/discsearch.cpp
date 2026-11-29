#include "discsearch.h"

#include <algorithm>
#include <cstddef>

#include "glyphs.h"  // cut_glyphs

namespace fcvideo {

namespace {

// What every failure of the search tells the user to do instead.
const char* const kGiveDiscBox = "give --roi disc=x,y,w,h";

// The part of `pic` inside `r`, which must lie inside it.
Grey disc_crop(const Grey& pic, const Rect& r) {
    Grey out;
    out.w = r.w;
    out.h = r.h;
    out.px.resize(static_cast<size_t>(r.w) * static_cast<size_t>(r.h));
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x)
            out.px[static_cast<size_t>(y) * static_cast<size_t>(r.w) + static_cast<size_t>(x)] =
                pic.at(r.x + x, r.y + y);
    return out;
}

bool box_in_picture(const Rect& r, const Grey& pic) {
    return r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0 && r.x + r.w <= pic.w && r.y + r.h <= pic.h;
}

}  // namespace

std::vector<DiscChord> load_disc_chords(const std::string& path) {
    const nlohmann::json doc = read_json_file(path);
    if (!doc.contains("chords") || !doc.at("chords").is_array())
        throw RunError(path + " has no \"chords\" list; is it hydra_replay score's file?");
    std::vector<DiscChord> out;
    for (const nlohmann::json& c : doc.at("chords")) {
        for (const char* key : {"ms", "multiplier_shown", "in_sp"})
            if (!c.contains(key)) throw RunError(path + ": a chord has no \"" + key + "\"");
        out.push_back(DiscChord{c.at("ms").get<double>(), c.at("multiplier_shown").get<int>(),
                                c.at("in_sp").get<bool>()});
    }
    return out;
}

std::vector<double> DiscChanges::times() const {
    std::vector<double> out;
    for (const DiscMark& m : changes) out.push_back(m.ms);
    return out;
}

DiscChanges disc_changes(const std::vector<DiscChord>& chords) {
    DiscChanges out;
    if (chords.empty()) {
        out.note = "the score file has no chords, so the disc has no change to follow";
        return out;
    }
    out.start = DiscMark{chords.front().ms, chords.front().shown};
    // Row M10: past the first paid chord the disc's number is Hydra's figure
    // near a Star Power end, which replay.h says is no claim about the disc.
    size_t stop = chords.size();
    for (size_t i = 0; i < chords.size(); ++i)
        if (chords[i].in_sp) {
            stop = i;
            out.sp_ms = chords[i].ms;
            break;
        }
    out.end_ms = out.sp_ms ? *out.sp_ms : chords.back().ms;
    // Row M9: the number changes at a chord whose shown multiplier differs
    // from the chord before it.
    for (size_t i = 1; i < stop; ++i)
        if (chords[i].shown != chords[i - 1].shown) out.changes.push_back(DiscMark{chords[i].ms, chords[i].shown});
    if (!out.sp_ms)
        out.note = "no chord in the score file is paid by Star Power, so every change of the disc's number "
                   "is kept; a file made with --path stops them where Star Power starts";
    return out;
}

std::vector<DiscWindow> disc_windows(const DiscChanges& changes, double until_ms, const QuietOptions& opt) {
    std::vector<DiscWindow> out;
    if (!changes.start) return out;
    const double end = std::min(until_ms, changes.end_ms);
    // Run k runs from its opening mark (the first chord, then each change) to
    // the next change, or to the end of the kept stretch.
    std::vector<DiscMark> marks{*changes.start};
    marks.insert(marks.end(), changes.changes.begin(), changes.changes.end());
    for (size_t k = 0; k < marks.size(); ++k) {
        const double from = marks[k].ms;
        if (from >= end) break;
        const double to = k + 1 < marks.size() ? std::min(marks[k + 1].ms, end) : end;
        if (to - from < opt.min_gap_ms) continue;
        const double s = from + opt.edge_ms, e = to - opt.edge_ms;
        if (e <= s) continue;
        const double mid = (s + e) / 2;
        const int run = static_cast<int>(k);
        out.push_back(DiscWindow{s, mid, marks[k].shown, run});
        out.push_back(DiscWindow{mid, e, marks[k].shown, run});
    }
    return out;
}

DiscSearch find_disc_box(const std::vector<DiscWindow>& windows, const std::vector<Grey>& means,
                         const std::vector<double>& cutoffs) {
    DiscSearch out;
    // The search needs the disc both across a change and across still time.
    bool across_change = false, across_still = false;
    for (size_t i = 1; i < windows.size(); ++i) {
        if (windows[i].shown != windows[i - 1].shown) across_change = true;
        else across_still = true;
    }
    if (!across_change || !across_still) {
        out.reason = std::string("the score file shows no change of the disc's number with still time on both "
                                 "sides before Star Power starts (row M9), so the disc cannot be found by its "
                                 "changes; ") +
                     kGiveDiscBox;
        return out;
    }
    if (means.size() != windows.size()) {
        out.reason = "the disc search got " + std::to_string(means.size()) + " pictures for " +
                     std::to_string(windows.size()) + " windows; " + kGiveDiscBox;
        return out;
    }
    for (const Grey& g : means)
        if (g.w != means.front().w || g.h != means.front().h || g.w <= 0 || g.h <= 0) {
            out.reason = std::string("the disc search's pictures are not all one size; ") + kGiveDiscBox;
            return out;
        }
    if (cutoffs.empty()) {
        out.reason = std::string("the disc search was given no cutoff to try; ") + kGiveDiscBox;
        return out;
    }

    // The disc's number is a drawn decimal number, so the score search's own
    // measure says which of its pixels follow it.
    std::vector<QuietStretch> stretches;
    for (const DiscWindow& w : windows) stretches.push_back(QuietStretch{w.start_ms, w.end_ms, w.shown});
    const ScoreActivity act = score_activity(means, stretches);

    for (double cutoff : cutoffs) {
        DiscTry t;
        t.cutoff = cutoff;
        t.box = box_from_activity(act, cutoff);
        if (!t.box || !box_in_picture(*t.box, means.front())) {
            t.box.reset();
            t.reason = "no pixel changes with the disc's number";
            out.tried.push_back(t);
            continue;
        }
        // Rule R2 on every window after the first change: each of those
        // follows a change of the number, so the number is drawn there.
        for (size_t i = 0; i < windows.size() && t.reason.empty(); ++i) {
            if (windows[i].run == 0) continue;
            const size_t n = cut_glyphs(disc_crop(means[i], *t.box)).size();
            if (n < kDiscMinGlyphs || n > kDiscMaxGlyphs)
                t.reason = "the box cuts into " + std::to_string(n) + " glyphs at song time " +
                           std::to_string(static_cast<long long>(windows[i].start_ms)) + " ms, not one or two";
        }
        out.tried.push_back(t);
        if (t.reason.empty()) {
            out.box = t.box;
            out.cutoff = cutoff;
            return out;
        }
    }
    out.reason = std::string("no cutoff gave a disc box that cuts into one glyph or two; ") + kGiveDiscBox;
    return out;
}

}  // namespace fcvideo
