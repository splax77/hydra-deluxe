// Tests for hydra_fcvideo's HUD readers: the digit pictures, the score grid,
// which places of a shown total changed, the score box search, the layout
// presets and the disc colour. The digit pictures and layouts.json are the
// tool's real data files.

#include "doctest.h"

#include <cstdint>
#include <algorithm>
#include <string>
#include <vector>

#include "../tools/fcvideo/digits.h"
#include "../tools/fcvideo/disc.h"
#include "../tools/fcvideo/hud.h"

#ifndef HYDRA_TESTDATA_DIR
#error "HYDRA_TESTDATA_DIR must be defined (see CMakeLists.txt)"
#endif

using namespace fcvideo;

namespace {

const std::string kDataDir = std::string(HYDRA_TESTDATA_DIR) + "/../tools/fcvideo/data";

// Draws digit pictures into a blank box at the grid's cells, ones first.
Grey draw_number(const std::string& digits_right_to_left_skip, const ScoreGrid& grid, const DigitSet& set,
                 int box_w, int box_h) {
    Grey box;
    box.w = box_w;
    box.h = box_h;
    box.px.assign(static_cast<size_t>(box_w) * static_cast<size_t>(box_h), 0.0f);
    for (size_t p = 0; p < digits_right_to_left_skip.size(); ++p) {
        const char ch = digits_right_to_left_skip[digits_right_to_left_skip.size() - 1 - p];
        if (ch == ' ') continue;
        const Grey& d = set.digit[static_cast<size_t>(ch - '0')];
        const Rect r = cell_rect(grid, static_cast<int>(p));
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x)
                box.px[static_cast<size_t>(r.y + y) * static_cast<size_t>(box_w) + static_cast<size_t>(r.x + x)] =
                    d.at(x, y);
    }
    return box;
}

// Which places of two totals differ, worked out from their decimal text,
// right-aligned, a missing place counted as blank.
uint32_t changed_by_text(int64_t a, int64_t b) {
    const std::string sa = std::to_string(a), sb = std::to_string(b);
    uint32_t mask = 0;
    for (size_t p = 0; p < std::max(sa.size(), sb.size()); ++p) {
        const char ca = p < sa.size() ? sa[sa.size() - 1 - p] : ' ';
        const char cb = p < sb.size() ? sb[sb.size() - 1 - p] : ' ';
        if (ca != cb) mask |= 1u << p;
    }
    return mask;
}

}  // namespace

TEST_CASE("fcvideo digits: each shipped picture reads as its own digit, at its size and resized") {
    const DigitSet set = load_digit_set(kDataDir + "/digits");
    for (int d = 0; d < 10; ++d) {
        const CellRead r = read_cell(set.digit[static_cast<size_t>(d)], set);
        REQUIRE(r.digit.has_value());
        CHECK(*r.digit == d);
        CHECK(r.lead > 0.0);
    }
    // A video whose cells measure larger: the set and a cell scaled alike.
    const int w = set.cell_w * 3 / 2, h = set.cell_h * 3 / 2;
    const DigitSet big = resized(set, w, h);
    for (int d = 0; d < 10; ++d) {
        const CellRead r = read_cell(resize(set.digit[static_cast<size_t>(d)], w, h), big);
        REQUIRE(r.digit.has_value());
        CHECK(*r.digit == d);
    }
}

TEST_CASE("fcvideo digits: a blank cell reads as no digit") {
    const DigitSet set = load_digit_set(kDataDir + "/digits");
    Grey flat;
    flat.w = set.cell_w;
    flat.h = set.cell_h;
    flat.px.assign(static_cast<size_t>(flat.w) * static_cast<size_t>(flat.h), 128.0f);
    CHECK_FALSE(read_cell(flat, set).digit.has_value());
}

TEST_CASE("fcvideo digits: a score drawn on the grid reads back, separators included; a gap gives no number") {
    const DigitSet set = load_digit_set(kDataDir + "/digits");
    ScoreGrid grid;
    grid.cell_w = set.cell_w;
    grid.cell_h = set.cell_h;
    grid.pitch = set.cell_w + 2;
    grid.sep_extra = 5;
    grid.top = 4;
    grid.places = 8;
    const int box_w = 8 * (set.cell_w + 2) + 3 * 5 + 10, box_h = set.cell_h + 8;
    grid.right = box_w - 4;

    for (const std::string number : {"0", "7", "1469815", "8409815", "12345678"}) {
        const ScoreRead r = read_score(draw_number(number, grid, set, box_w, box_h), grid, set);
        REQUIRE(r.value.has_value());
        CHECK(*r.value == std::stoll(number));
    }
    const ScoreRead gap = read_score(draw_number("84 9815", grid, set, box_w, box_h), grid, set);
    CHECK_FALSE(gap.value.has_value());
}

TEST_CASE("fcvideo hud: changed_places agrees with the totals' decimal text") {
    const std::vector<int64_t> totals = {0, 5, 9, 10, 99, 100, 1050, 9999, 10000, 123456, 8409815, 1469815};
    for (int64_t a : totals)
        for (int64_t b : totals) {
            INFO("a=" << a << " b=" << b);
            CHECK(changed_places(a, b) == changed_by_text(a, b));
        }
}

TEST_CASE("fcvideo hud: quiet stretches hold no chord and carry the total shown before them") {
    const std::vector<ShownTotal> chords = {{1000, 50}, {1200, 100}, {2500, 150}, {2600, 200}, {4000, 300}};
    QuietOptions opt;
    opt.min_gap_ms = 400;
    opt.edge_ms = 100;
    const std::vector<QuietStretch> q = quiet_stretches(chords, 1e9, opt);
    REQUIRE_FALSE(q.empty());
    for (const QuietStretch& s : q) {
        CHECK(s.end_ms > s.start_ms);
        int64_t before = 0;
        for (const ShownTotal& c : chords) {
            CHECK_FALSE((c.ms > s.start_ms - opt.edge_ms && c.ms < s.end_ms + opt.edge_ms));
            if (c.ms <= s.start_ms) before = c.total;
        }
        CHECK(s.shown == before);
    }
    // The 100 ms gap at 2500-2600 is too short; the other three gaps count.
    CHECK(q.size() == 3);
    // A cut-off before the second gap leaves only the first.
    CHECK(quiet_stretches(chords, 1100, opt).size() == 1);
}

TEST_CASE("fcvideo hud: the score search finds the pixels that change with a digit, not ones that flicker") {
    // Totals whose tens place changes on some steps and not others.
    const std::vector<int64_t> shown = {100, 105, 110, 115, 120, 125, 130};
    std::vector<QuietStretch> stretches;
    for (size_t i = 0; i < shown.size(); ++i)
        stretches.push_back(QuietStretch{i * 1000.0, i * 1000.0 + 500.0, shown[i]});
    const int w = 40, h = 20;
    std::vector<Grey> means;
    for (size_t i = 0; i < shown.size(); ++i) {
        Grey g;
        g.w = w;
        g.h = h;
        g.px.assign(static_cast<size_t>(w) * h, 50.0f);
        // The "tens digit": a block at x 10-14, y 5-9 whose brightness follows the tens digit.
        const float tens = static_cast<float>((shown[i] / 10) % 10) * 20.0f;
        for (int y = 5; y < 10; ++y)
            for (int x = 10; x < 15; ++x) g.px[static_cast<size_t>(y) * w + x] = 50.0f + tens;
        // A flashing pad: a block at x 30-35 that flips every step, digit or not.
        const float flash = (i % 2) ? 200.0f : 20.0f;
        for (int y = 2; y < 18; ++y)
            for (int x = 30; x < 36; ++x) g.px[static_cast<size_t>(y) * w + x] = flash;
        means.push_back(g);
    }
    const ScoreActivity act = score_activity(means, stretches);
    const auto box = box_from_activity(act, 0.5);
    REQUIRE(box.has_value());
    CHECK(box->x == 10);
    CHECK(box->y == 5);
    CHECK(box->w == 5);
    CHECK(box->h == 5);
    CHECK(act.place[static_cast<size_t>(7) * w + 12] == 1);
}

TEST_CASE("fcvideo hud: layout presets: exact sizes first, then the same shape scaled") {
    const std::vector<Layout> layouts = load_layouts(kDataDir + "/layouts.json");
    REQUIRE_FALSE(layouts.empty());

    for (const Layout& l : layouts) {
        const std::vector<LayoutCandidate> exact = layout_candidates(layouts, l.width, l.height);
        REQUIRE_FALSE(exact.empty());
        // The exact entries come first, as written.
        bool found = false;
        for (const LayoutCandidate& c : exact) {
            if (c.scaled) break;
            if (c.name == l.name && c.score.x == l.score.x && c.score.w == l.score.w && c.disc.y == l.disc.y)
                found = true;
        }
        CHECK(found);

        // Twice the size, same shape: every entry of that shape offered scaled.
        const std::vector<LayoutCandidate> big = layout_candidates(layouts, l.width * 2, l.height * 2);
        bool scaled_found = false;
        for (const LayoutCandidate& c : big)
            if (c.name == l.name) {
                CHECK(c.scaled);
                CHECK(c.score.x == 2 * l.score.x);
                CHECK(c.score.h == 2 * l.score.h);
                CHECK(c.disc.w == 2 * l.disc.w);
                scaled_found = true;
            }
        CHECK(scaled_found);
    }
    // A shape no entry has gets nothing.
    CHECK(layout_candidates(layouts, 1000, 1000).empty());
}

TEST_CASE("fcvideo disc: the colour is the brightest pixels' colour, not the background's") {
    const int cw = 20, ch = 20;
    std::vector<uint8_t> rgb(static_cast<size_t>(cw) * ch * 3);
    for (int i = 0; i < cw * ch; ++i) {
        // Dark blue background; the top two rows, a tenth of the box, bright orange.
        const bool ink = i < 2 * cw;
        rgb[static_cast<size_t>(i) * 3 + 0] = ink ? 250 : 10;
        rgb[static_cast<size_t>(i) * 3 + 1] = ink ? 160 : 20;
        rgb[static_cast<size_t>(i) * 3 + 2] = ink ? 30 : 90;
    }
    Frame f;
    f.rgb = rgb.data();
    f.crop = Rect{100, 50, cw, ch};
    const auto c = read_disc_colour(f, Rect{100, 50, cw, ch});
    REQUIRE(c.has_value());
    CHECK((*c)[0] == doctest::Approx(250));
    CHECK((*c)[1] == doctest::Approx(160));
    CHECK((*c)[2] == doctest::Approx(30));
    CHECK_THROWS_AS(read_disc_colour(f, Rect{0, 0, 5, 5}), RunError);
}
