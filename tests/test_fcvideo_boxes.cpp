// Tests for hydra_fcvideo's box chain: which HUD boxes are offered to the fit
// check, and in what order. The presets are the tool's real layouts.json, and
// the order they must come in is layout_candidates's, called here.

#include "doctest.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "../tools/fcvideo/boxes.h"
#include "../tools/fcvideo/hud.h"
#include "source_tree.h"

using namespace fcvideo;

namespace {

const std::string kLayouts = (sourcetree::root() / "tools" / "fcvideo" / "data" / "layouts.json").u8string();

bool same(const Rect& a, const Rect& b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }

// A fit check that records every box it is given and accepts only the one at
// position `accept_at` (none when it is past the end). Each refusal gives a
// reason naming its position, so the test can see the reasons are carried.
struct RecordingCheck {
    size_t accept_at = static_cast<size_t>(-1);
    std::vector<Rect> seen;

    static std::string reason_at(size_t i) { return "refused offer " + std::to_string(i); }

    BoxCheck fn() {
        return [this](const Rect& r) {
            const size_t i = seen.size();
            seen.push_back(r);
            if (i == accept_at) return BoxVerdict{true, ""};
            return BoxVerdict{false, reason_at(i)};
        };
    }
};

// Each different video size layouts.json names, and twice each, so the exact
// presets and the scaled ones are both exercised.
std::vector<std::pair<int, int>> sizes_to_try(const std::vector<Layout>& layouts) {
    std::vector<std::pair<int, int>> out;
    for (const Layout& l : layouts)
        for (const std::pair<int, int> s : {std::pair<int, int>{l.width, l.height},
                                            std::pair<int, int>{2 * l.width, 2 * l.height}}) {
            bool have = false;
            for (const auto& o : out) have = have || o == s;
            if (!have) out.push_back(s);
        }
    return out;
}

}  // namespace

TEST_CASE("fcvideo boxes: a typed score box is the only one offered") {
    const std::vector<Layout> layouts = load_layouts(kLayouts);
    REQUIRE_FALSE(layouts.empty());
    const Layout& l = layouts.front();
    TypedBoxes typed;
    typed.score = Rect{1, 2, 3, 4};

    SUBCASE("accepted") {
        RecordingCheck check;
        check.accept_at = 0;
        const BoxPick pick = pick_boxes(typed, layouts, l.width, l.height, false, check.fn());
        REQUIRE(check.seen.size() == 1);
        CHECK(same(check.seen[0], *typed.score));
        REQUIRE(pick.score);
        CHECK(pick.score->source == BoxSource::typed);
        CHECK(same(pick.score->score, *typed.score));
        CHECK(pick.tried.size() == 1);
        // No preset is offered, so no preset's disc comes with it.
        CHECK_FALSE(pick.disc);
        CHECK_FALSE(pick.run_search);
    }
    SUBCASE("refused") {
        RecordingCheck check;
        const BoxPick pick = pick_boxes(typed, layouts, l.width, l.height, false, check.fn());
        REQUIRE(check.seen.size() == 1);
        CHECK_FALSE(pick.score);
        CHECK_FALSE(pick.disc);
        // A typed box is used alone: no search after it.
        CHECK_FALSE(pick.run_search);
        REQUIRE(pick.tried.size() == 1);
        CHECK(pick.tried[0].verdict.reason == RecordingCheck::reason_at(0));
        CHECK(pick.why_none.find("--roi score=") != std::string::npos);
        CHECK(pick.why_none.find(RecordingCheck::reason_at(0)) != std::string::npos);
    }
}

TEST_CASE("fcvideo boxes: without a typed box, presets come in layout_candidates's order") {
    const std::vector<Layout> layouts = load_layouts(kLayouts);
    REQUIRE_FALSE(layouts.empty());

    for (const std::pair<int, int>& size : sizes_to_try(layouts)) {
        const int w = size.first, h = size.second;
        const std::vector<LayoutCandidate> want = layout_candidates(layouts, w, h);
        REQUIRE_FALSE(want.empty());
        for (size_t k = 0; k < want.size(); ++k) {
            CAPTURE(w);
            CAPTURE(h);
            CAPTURE(k);
            RecordingCheck check;
            check.accept_at = k;
            const BoxPick pick = pick_boxes(TypedBoxes{}, layouts, w, h, false, check.fn());

            // Offered in exactly that order, and nothing after the accepted one.
            REQUIRE(check.seen.size() == k + 1);
            for (size_t i = 0; i <= k; ++i) CHECK(same(check.seen[i], want[i].score));

            REQUIRE(pick.score);
            CHECK(pick.score->name == want[k].name);
            CHECK(pick.score->source == (want[k].scaled ? BoxSource::scaled_preset : BoxSource::preset));
            CHECK(same(pick.score->score, want[k].score));
            REQUIRE(pick.disc);
            CHECK(same(*pick.disc, want[k].disc));
            CHECK(pick.disc_from == want[k].name);
            CHECK_FALSE(pick.run_search);

            // The ones before it are listed, each with the check's reason.
            REQUIRE(pick.tried.size() == k + 1);
            for (size_t i = 0; i < k; ++i) {
                CHECK(pick.tried[i].offer.name == want[i].name);
                CHECK_FALSE(pick.tried[i].verdict.fits);
                CHECK(pick.tried[i].verdict.reason == RecordingCheck::reason_at(i));
            }
            CHECK(pick.tried[k].verdict.fits);
        }
    }
}

TEST_CASE("fcvideo boxes: --no-presets offers no preset") {
    const std::vector<Layout> layouts = load_layouts(kLayouts);
    REQUIRE_FALSE(layouts.empty());
    const Layout& l = layouts.front();
    REQUIRE_FALSE(layout_candidates(layouts, l.width, l.height).empty());

    RecordingCheck check;
    check.accept_at = 0;
    const BoxPick pick = pick_boxes(TypedBoxes{}, layouts, l.width, l.height, true, check.fn());
    CHECK(check.seen.empty());
    CHECK(pick.tried.empty());
    CHECK_FALSE(pick.score);
    CHECK_FALSE(pick.disc);
    CHECK(pick.run_search);
    CHECK(pick.why_none.find("--no-presets") != std::string::npos);
}

TEST_CASE("fcvideo boxes: a size no preset matches offers none and says so") {
    const std::vector<Layout> layouts = load_layouts(kLayouts);
    REQUIRE_FALSE(layouts.empty());
    // A square video: the test first confirms no entry matches it, exactly
    // or by shape, by asking layout_candidates.
    const int w = layouts.front().height, h = layouts.front().height;
    REQUIRE(layout_candidates(layouts, w, h).empty());

    RecordingCheck check;
    check.accept_at = 0;
    BoxPick pick;
    CHECK_NOTHROW(pick = pick_boxes(TypedBoxes{}, layouts, w, h, false, check.fn()));
    CHECK(check.seen.empty());
    CHECK(pick.tried.empty());
    CHECK_FALSE(pick.score);
    CHECK(pick.run_search);
    CHECK(pick.why_none.find("no preset") != std::string::npos);
    CHECK(pick.why_none.find("--roi score=") != std::string::npos);
}

TEST_CASE("fcvideo boxes: when the check accepts none, none is returned and every box tried is listed") {
    const std::vector<Layout> layouts = load_layouts(kLayouts);
    REQUIRE_FALSE(layouts.empty());

    for (const std::pair<int, int>& size : sizes_to_try(layouts)) {
        const int w = size.first, h = size.second;
        CAPTURE(w);
        CAPTURE(h);
        const std::vector<LayoutCandidate> want = layout_candidates(layouts, w, h);
        RecordingCheck check;  // accepts nothing
        const BoxPick pick = pick_boxes(TypedBoxes{}, layouts, w, h, false, check.fn());
        CHECK(check.seen.size() == want.size());
        REQUIRE(pick.tried.size() == want.size());
        for (size_t i = 0; i < want.size(); ++i) {
            CHECK(pick.tried[i].offer.name == want[i].name);
            CHECK(same(pick.tried[i].offer.score, want[i].score));
            CHECK(pick.tried[i].verdict.reason == RecordingCheck::reason_at(i));
        }
        CHECK_FALSE(pick.score);
        CHECK_FALSE(pick.disc);
        CHECK(pick.run_search);
        CHECK(pick.why_none.find("--roi score=") != std::string::npos);
    }
}

TEST_CASE("fcvideo boxes: a typed disc box is used alone, whatever score box is taken") {
    const std::vector<Layout> layouts = load_layouts(kLayouts);
    REQUIRE_FALSE(layouts.empty());
    const Layout& l = layouts.front();
    TypedBoxes typed;
    typed.disc = Rect{5, 6, 7, 8};

    RecordingCheck check;
    check.accept_at = 0;
    const BoxPick pick = pick_boxes(typed, layouts, l.width, l.height, false, check.fn());
    REQUIRE(pick.score);
    CHECK(pick.score->source != BoxSource::typed);
    REQUIRE(pick.disc);
    CHECK(same(*pick.disc, *typed.disc));
    CHECK(pick.disc_from == "--roi disc=");
}
