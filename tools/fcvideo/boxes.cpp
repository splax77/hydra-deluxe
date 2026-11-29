#include "boxes.h"

namespace fcvideo {

namespace {

const char* const kTypedScore = "--roi score=";
const char* const kTypedDisc = "--roi disc=";
const char* const kFix = "give --roi score=x,y,w,h";

// Gives one offer to the check, records what it said, and takes it when it
// fits. Returns whether it was taken.
bool offer(BoxPick& pick, const BoxOffer& o, const BoxCheck& fits) {
    BoxTried t{o, fits(o.score)};
    pick.tried.push_back(t);
    if (!t.verdict.fits) return false;
    pick.score = o;
    return true;
}

}  // namespace

BoxPick pick_boxes(const TypedBoxes& typed, const std::vector<Layout>& presets, int width, int height,
                   bool no_presets, const BoxCheck& fits) {
    BoxPick pick;

    if (typed.score) {
        // A typed box is used alone: no preset and no search.
        BoxOffer o;
        o.source = BoxSource::typed;
        o.name = kTypedScore;
        o.score = *typed.score;
        if (!offer(pick, o, fits))
            pick.why_none = std::string("score box: the ") + kTypedScore + " box was refused (" +
                            pick.tried.back().verdict.reason + "); give a different " + kTypedScore + "x,y,w,h";
    } else if (no_presets) {
        pick.run_search = true;
        pick.why_none = "score box: --no-presets was given, so no preset was tried; the search runs, or " +
                        std::string(kFix);
    } else {
        const std::vector<LayoutCandidate> cands = layout_candidates(presets, width, height);
        for (const LayoutCandidate& c : cands) {
            BoxOffer o;
            o.source = c.scaled ? BoxSource::scaled_preset : BoxSource::preset;
            o.name = c.name;
            o.score = c.score;
            o.disc = c.disc;
            if (offer(pick, o, fits)) break;
        }
        if (!pick.score) {
            pick.run_search = true;
            if (cands.empty())
                pick.why_none = "score box: no preset in layouts.json matches a " + std::to_string(width) + "x" +
                                std::to_string(height) + " video, exactly or by shape; the search runs, or " + kFix;
            else
                pick.why_none = "score box: every preset tried was refused (" + std::to_string(pick.tried.size()) +
                                " tried); the search runs, or " + kFix;
        }
    }

    if (typed.disc) {
        pick.disc = *typed.disc;
        pick.disc_from = kTypedDisc;
    } else if (pick.score && pick.score->disc) {
        pick.disc = *pick.score->disc;
        pick.disc_from = pick.score->name;
    }
    return pick;
}

}  // namespace fcvideo
