// Tests for hydra_fcvideo's learner and reader (tools/fcvideo/learn.h) on the
// real HUD crops in testdata/fcvideo/. Every layout folder there is tested, found
// by listing the folder, so a new layout is tested by adding its folder.
//
// A crop's number is the one in its file name. A lesson's text is that number,
// spelled as the text reader spelled it in the crop's saved .ocr.txt when the
// saved text's digits are the file name's: the file name holds no separator,
// and a box that shows one cuts into one glyph more than the bare digits. When
// the saved text's digits differ, the lesson's text is the bare file-name
// number.

#include "doctest.h"

#include <cstdint>
#include <algorithm>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../tools/fcvideo/learn.h"
#include "fcvideo_test_util.h"
#include "source_tree.h"

using namespace fcvideo;
using fcvideo_test::digits_of;
using fcvideo_test::load_grey;

namespace {

struct Crop {
    std::string stem;    // the file name without its extension
    std::string kind;    // "score", "disc" or "other", by crop_name
    std::string number;  // the number the name gives, by crop_name
    bool overlap = false;  // the game's art covers part of a digit, by crop_name
    Grey pic;
    std::string saved;   // what the text reader printed as the crop's full text
    std::string name() const { return stem; }
};

struct Layout {
    std::string name;
    std::vector<Crop> crops;
};

// The lines between winocr.ps1's "FullText:" line and its "---LINES---" line.
std::string saved_full_text(const std::filesystem::path& p) {
    const std::vector<uint8_t> bytes = read_file(p.u8string());
    std::istringstream in(std::string(bytes.begin(), bytes.end()));
    std::string line, text;
    bool inside = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "FullText:") {
            inside = true;
            continue;
        }
        if (line == "---LINES---") break;
        if (inside) text += (text.empty() ? "" : "\n") + line;
    }
    return text;
}

std::vector<Layout> layouts() {
    std::vector<Layout> out;
    const std::filesystem::path root = sourcetree::root() / "testdata" / "fcvideo";
    for (const auto& dir : std::filesystem::directory_iterator(root)) {
        if (!dir.is_directory()) continue;
        Layout layout;
        layout.name = dir.path().filename().u8string();
        for (const auto& f : std::filesystem::directory_iterator(dir.path())) {
            if (f.path().extension() != ".png") continue;
            const std::string stem = f.path().stem().u8string();
            const fcvideo_test::CropName n = fcvideo_test::crop_name(stem);
            if (n.kind.empty()) continue;
            Crop c;
            c.stem = stem;
            c.kind = n.kind;
            c.number = n.number;
            c.overlap = n.overlap;
            c.pic = load_grey(f.path());
            std::filesystem::path txt = f.path();
            txt.replace_extension(".ocr.txt");
            c.saved = saved_full_text(txt);
            layout.crops.push_back(std::move(c));
        }
        // Sorted by name, so the lessons reach the learner in the same order on
        // every file system.
        std::sort(layout.crops.begin(), layout.crops.end(),
                  [](const Crop& a, const Crop& b) { return a.name() < b.name(); });
        out.push_back(std::move(layout));
    }
    std::sort(out.begin(), out.end(), [](const Layout& a, const Layout& b) { return a.name < b.name; });
    return out;
}

std::string lesson_text(const Crop& c) { return digits_of(c.saved) == c.number ? c.saved : c.number; }

std::vector<const Crop*> of_kind(const Layout& l, const std::string& kind) {
    std::vector<const Crop*> out;
    for (const Crop& c : l.crops)
        if (c.kind == kind) out.push_back(&c);
    return out;
}

std::vector<Lesson> lessons_of(const std::vector<const Crop*>& crops) {
    std::vector<Lesson> out;
    for (const Crop* c : crops) out.push_back(Lesson{c->pic, lesson_text(*c)});
    return out;
}

// Every glyph's match, for the log: the measurement the match settings are
// checked against.
std::string describe(const std::string& who, const NumberRead& r) {
    std::ostringstream s;
    s << who << ": " << (r.value ? std::to_string(*r.value) : "unread (" + r.reason + ")") << ";";
    for (const GlyphMatch& m : r.glyphs)
        s << " [" << (m.ch.empty() ? "?" : m.ch) << " " << m.likeness << " / " << m.runner_up << " "
          << m.runner_up_likeness << "]";
    return s.str();
}

int64_t as_number(const std::string& s) { return std::stoll(s); }

// Leave one out over one kind of crop in one layout: each crop is read with
// shapes taught by every other crop of that kind. A crop with a covered digit
// teaches nothing here, because its covered glyph is not the digit's shape. It
// is still read: it gives its own number or nothing, never a different number
// (F3).
void leave_one_out(const Layout& layout, const std::string& kind) {
    const MatchSettings settings = default_match_settings();
    const std::vector<const Crop*> crops = of_kind(layout, kind);
    for (size_t i = 0; i < crops.size(); ++i) {
        std::vector<const Crop*> others;
        for (size_t j = 0; j < crops.size(); ++j)
            if (j != i && !crops[j]->overlap) others.push_back(crops[j]);
        const ShapeSet set = learn_shapes(lessons_of(others), settings);
        std::set<char> learned;
        for (size_t t : set.taught)
            for (char ch : others[t]->number) learned.insert(ch);
        bool all_learned = true;
        for (char ch : crops[i]->number) all_learned = all_learned && learned.count(ch) > 0;

        const NumberRead r = read_number(crops[i]->pic, set, settings);
        const std::string who = layout.name + "/" + crops[i]->name();
        MESSAGE(describe(who, r));
        if (crops[i]->overlap) {
            if (r.value) CHECK_MESSAGE(*r.value == as_number(crops[i]->number), who);
        } else if (all_learned) {
            CHECK_MESSAGE(r.value == as_number(crops[i]->number), who);
        } else {
            CHECK_MESSAGE(!r.value, who);
            CHECK_MESSAGE(r.reason.find("matches no learned shape") != std::string::npos, who << ": " << r.reason);
        }
    }
}

}  // namespace

TEST_CASE("fcvideo learn: the corpus has a layout, and each layout's score crops teach") {
    const std::vector<Layout> all = layouts();
    REQUIRE(!all.empty());
    for (const Layout& l : all) {
        const ShapeSet set = learn_shapes(lessons_of(of_kind(l, "score")), default_match_settings());
        for (const std::string& why : set.refusals) MESSAGE(l.name << ": " << why);
        CHECK_MESSAGE(!set.taught.empty(), l.name);
    }
}

TEST_CASE("fcvideo learn: leave one out, a score crop reads as its number, or unread when a digit was never taught") {
    for (const Layout& l : layouts()) leave_one_out(l, "score");
}

TEST_CASE("fcvideo learn: leave one out, a disc crop reads as its number, or unread when its digit was never taught") {
    for (const Layout& l : layouts()) leave_one_out(l, "disc");
}

TEST_CASE("fcvideo learn: shapes taught on one layout read another layout's crop as its own number or as nothing") {
    const MatchSettings settings = default_match_settings();
    const std::vector<Layout> all = layouts();
    for (const std::string kind : {"score", "disc"}) {
        for (const Layout& teacher : all) {
            const ShapeSet set = learn_shapes(lessons_of(of_kind(teacher, kind)), settings);
            for (const Layout& reader : all) {
                if (&reader == &teacher) continue;
                for (const Crop* c : of_kind(reader, kind)) {
                    const NumberRead r = read_number(c->pic, set, settings);
                    const std::string who = teacher.name + " -> " + reader.name + "/" + c->name();
                    MESSAGE(describe(who, r));
                    if (r.value) CHECK_MESSAGE(*r.value == as_number(c->number), who);
                }
            }
        }
    }
}

TEST_CASE("fcvideo learn: a crop that shows no number reads as nothing") {
    const MatchSettings settings = default_match_settings();
    for (const Layout& l : layouts()) {
        const ShapeSet set = learn_shapes(lessons_of(of_kind(l, "score")), settings);
        for (const Crop* c : of_kind(l, "other")) {
            const NumberRead r = read_number(c->pic, set, settings);
            const std::string who = l.name + "/" + c->name();
            MESSAGE(describe(who, r));
            CHECK_MESSAGE(!r.value, who);
            CHECK_MESSAGE(!r.reason.empty(), who);
        }
    }
}

TEST_CASE("fcvideo learn: a lesson whose text has a character more than its glyphs does not teach") {
    const MatchSettings settings = default_match_settings();
    for (const Layout& l : layouts()) {
        for (const Crop* c : of_kind(l, "score")) {
            // Only crops whose saved text is their number: there the glyph cutter's
            // own tests hold the glyph count to the saved text's character count.
            if (digits_of(c->saved) != c->number) continue;
            const ShapeSet set = learn_shapes({Lesson{c->pic, c->saved + "0"}}, settings);
            CHECK_MESSAGE(set.taught.empty(), l.name << "/" << c->name());
            CHECK_MESSAGE(set.shapes.empty(), l.name << "/" << c->name());
            REQUIRE(set.refusals.size() == 1);
            CHECK(set.refusals[0].find("glyphs but") != std::string::npos);
        }
    }
}

TEST_CASE("fcvideo learn: a lesson with a character that is not a digit still teaches, and the number is spelled without it") {
    // The corpus holds no crop the text reader read with a letter beside the
    // number, so the real crops are relabelled: each separator mark in a saved
    // text becomes "S", the way the reader saw a star icon as a trailing "S".
    // The glyph count still equals the character count, so every glyph teaches.
    const MatchSettings settings = default_match_settings();
    for (const Layout& l : layouts()) {
        std::vector<Lesson> lessons;
        for (const Crop* c : of_kind(l, "score")) {
            if (c->overlap || digits_of(c->saved) != c->number) continue;
            std::string text = c->saved;
            for (char& ch : text)
                if (ch == ',' || ch == '.') ch = 'S';
            lessons.push_back(Lesson{c->pic, text});
        }
        const ShapeSet set = learn_shapes(lessons, settings);
        bool has_mark = false;
        for (const LearnedShape& s : set.shapes) has_mark = has_mark || s.ch == "S";
        CHECK_MESSAGE(has_mark, l.name);
        for (const Crop* c : of_kind(l, "score")) {
            if (c->overlap || digits_of(c->saved) != c->number) continue;
            const NumberRead r = read_number(c->pic, set, settings);
            MESSAGE(describe(l.name + "/" + c->name(), r));
            CHECK_MESSAGE(r.value == as_number(c->number), l.name << "/" << c->name());
        }
    }
}
