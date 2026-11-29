// Tests for hydra_fcvideo's glyph cutter (cut_glyphs), on the real HUD crops in
// testdata/fcvideo/. Every layout folder there is tested, found by listing the
// folder, so a new layout is tested by adding its folder. Each crop's saved
// text is what the real text reader printed for it (testdata/fcvideo/README.md
// says how it was made), so no test starts the reader.

#include "doctest.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "../tools/fcvideo/digits.h"
#include "../tools/fcvideo/endscreen.h"
#include "../tools/fcvideo/glyphs.h"
#include "image/decode.h"
#include "source_tree.h"

using namespace fcvideo;
namespace fs = std::filesystem;

namespace {

// The layout folders under testdata/fcvideo/, in name order.
std::vector<fs::path> layout_folders() {
    std::vector<fs::path> out;
    for (const fs::directory_entry& e : fs::directory_iterator(sourcetree::root() / "testdata" / "fcvideo"))
        if (e.is_directory()) out.push_back(e.path());
    std::sort(out.begin(), out.end());
    return out;
}

// The pictures in one layout folder, in name order.
std::vector<fs::path> pictures(const fs::path& folder) {
    std::vector<fs::path> out;
    for (const fs::directory_entry& e : fs::directory_iterator(folder))
        if (e.is_regular_file() && e.path().extension() == ".png") out.push_back(e.path());
    std::sort(out.begin(), out.end());
    return out;
}

// The number a score crop's file name gives (score_<number>.png), as its
// digits; empty for any other picture.
std::string number_in_name(const fs::path& png) {
    const std::string stem = png.stem().u8string();
    const std::string prefix = "score_";
    if (stem.compare(0, prefix.size(), prefix) != 0 || stem.size() == prefix.size()) return "";
    const std::string digits = stem.substr(prefix.size());
    for (char c : digits)
        if (c < '0' || c > '9') return "";
    return digits;
}

// A picture as the tool sees a box: decoded by Hydra's image reader and turned
// to grey by the tool's own luma.
Grey load_grey(const fs::path& png) {
    const hydra::image::DecodedImage img = hydra::image::decode_image(read_file(png.u8string()));
    REQUIRE_MESSAGE(!img.empty(), "cannot decode " << png.u8string());
    Grey g;
    g.w = img.width;
    g.h = img.height;
    g.px.resize(static_cast<size_t>(g.w) * static_cast<size_t>(g.h));
    for (size_t i = 0; i < g.px.size(); ++i) g.px[i] = luma(&img.rgba[i * 4]);
    return g;
}

// The part of a picture inside `r`.
Grey cut(const Grey& g, const Rect& r) {
    Grey out;
    out.w = r.w;
    out.h = r.h;
    out.px.reserve(static_cast<size_t>(r.w) * static_cast<size_t>(r.h));
    for (int y = r.y; y < r.y + r.h; ++y)
        for (int x = r.x; x < r.x + r.w; ++x) out.px.push_back(g.at(x, y));
    return out;
}

// What the text reader printed for a picture, from the .ocr.txt beside it,
// parsed by the tool's own parser of the reader's output.
std::string saved_text(const fs::path& png) {
    fs::path txt = png;
    txt.replace_extension(".ocr.txt");
    const std::vector<uint8_t> bytes = read_file(txt.u8string());
    const EndScreen e = parse_winocr_output(png.u8string(), std::string(bytes.begin(), bytes.end()), 0);
    REQUIRE_MESSAGE(e.read, txt.u8string() << ": " << e.unread_reason);
    return e.text;
}

// Whether the saved text is the number with or without separators: dropping
// every comma and full stop from it leaves exactly the number's digits.
bool is_the_number(const std::string& text, const std::string& number) {
    std::string bare;
    for (char c : text)
        if (c != ',' && c != '.') bare += c;
    return !number.empty() && bare == number;
}

}  // namespace

TEST_CASE("fcvideo glyphs: a score crop whose saved text is its number cuts into one glyph per character") {
    const std::vector<fs::path> layouts = layout_folders();
    REQUIRE_FALSE(layouts.empty());
    for (const fs::path& layout : layouts) {
        int tested = 0;
        for (const fs::path& png : pictures(layout)) {
            const std::string number = number_in_name(png);
            if (number.empty()) continue;
            const std::string text = saved_text(png);
            if (!is_the_number(text, number)) continue;
            INFO(png.u8string() << " saved text \"" << text << "\"");
            CHECK(cut_glyphs(load_grey(png)).size() == text.size());
            ++tested;
        }
        // A layout with no crop the reader read as its number tests nothing here.
        INFO(layout.u8string());
        CHECK(tested > 0);
    }
}

TEST_CASE("fcvideo glyphs: every crop's glyphs lie inside it, left to right, none sharing a column") {
    for (const fs::path& layout : layout_folders())
        for (const fs::path& png : pictures(layout)) {
            INFO(png.u8string());
            const Grey g = load_grey(png);
            const std::vector<Rect> rects = cut_glyphs(g);
            for (size_t i = 0; i < rects.size(); ++i) {
                const Rect& r = rects[i];
                CHECK(r.w > 0);
                CHECK(r.h > 0);
                CHECK(r.x >= 0);
                CHECK(r.y >= 0);
                CHECK(r.x + r.w <= g.w);
                CHECK(r.y + r.h <= g.h);
                if (i > 0) {
                    CHECK(rects[i - 1].x + rects[i - 1].w <= r.x);
                }
            }
        }
}

TEST_CASE("fcvideo glyphs: a score crop's blank margin, cut out of it, gives no glyph") {
    // The margin is every column left of the crop's first glyph, at the crop's
    // full height: the panel's own background, its bands and border line
    // included, with nothing drawn on it.
    int margins = 0;
    for (const fs::path& layout : layout_folders())
        for (const fs::path& png : pictures(layout)) {
            if (number_in_name(png).empty()) continue;
            const Grey g = load_grey(png);
            const std::vector<Rect> rects = cut_glyphs(g);
            if (rects.empty() || rects.front().x == 0) continue;
            INFO(png.u8string() << " margin width " << rects.front().x);
            CHECK(cut_glyphs(cut(g, Rect{0, 0, rects.front().x, g.h})).empty());
            ++margins;
        }
    CHECK(margins > 0);
}

TEST_CASE("fcvideo glyphs: an empty box gives no glyph") {
    CHECK(cut_glyphs(Grey{}).empty());
}
