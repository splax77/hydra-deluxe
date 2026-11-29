#include "learn.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

#include "glyphs.h"

namespace fcvideo {

namespace {

// How alike a glyph must be to a learned shape, as read_cell's normalised
// correlation (-1 to 1). A glyph left unread costs one frame, while a glyph
// read as the wrong digit writes a wrong number (F3), so this cutoff and
// kDefaultMinLead must together refuse every wrong digit. Measured on the
// corpus by the learn tests' printed matches: the lowest right digits seen
// matched at 0.812 and 0.815, and a digit never taught matched its best wrong
// shape at up to 0.784. This sits between the two. Wrong shapes
// can score higher than that beside a right one (0.821 was seen), which is
// what the lead is for. A tool setting, owned by the tool under the user's
// label "Tools own them" (plan R12); a caller overrides it through MatchSettings.
constexpr double kDefaultMinLikeness = 0.8;

// How far the best shape must lead the best shape that would spell the number
// differently. Below this the glyph "matches two about equally" and is unread.
// Measured on the corpus by the learn tests' printed matches: the smallest
// leads of a right digit were 0.0816 and 0.0828, both the 6 of score 16910
// on the plain layout with a 5 close behind (read with stream's shapes, then
// with plain's own), and the next was 0.1016, a 5 ahead of a 6 in score
// 882645 on the stream layout. No glyph's best shape was a wrong digit, and
// the highest wrong shape beside a right one scored 0.821. This sits well
// below the smallest lead, so a right digit with a near twin still reads,
// while two shapes within it of each other leave the glyph unread. A tool
// setting ("Tools own them"); a caller overrides it through MatchSettings.
constexpr double kDefaultMinLead = 0.05;

// Two sizes of one character agree when they differ by at most this many
// pixels plus this share of the larger. Cutting a glyph at its ink edge can
// move each edge by about a pixel, which the pixel slack covers; the share
// covers the wider soft edge of a larger glyph. Sizes are compared within one
// video, so a glyph of another size is another character or another layout.
// Both are tool settings ("Tools own them"); callers override them through MatchSettings.
constexpr int kDefaultSizeSlackPx = 2;
constexpr double kDefaultSizeSlackFraction = 0.2;

bool is_digit(const std::string& ch) { return ch.size() == 1 && ch[0] >= '0' && ch[0] <= '9'; }

// What a character adds to the spelled number: a digit adds itself, anything
// else adds nothing.
std::string spells(const std::string& ch) { return is_digit(ch) ? ch : std::string(); }

// Splits UTF-8 text into characters, leaving out ASCII whitespace, which draws
// no ink and so is no glyph.
std::vector<std::string> characters(const std::string& text) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        // The UTF-8 lead byte says how many bytes the character takes.
        size_t len = 1;
        if ((lead & 0xE0) == 0xC0) len = 2;
        else if ((lead & 0xF0) == 0xE0) len = 3;
        else if ((lead & 0xF8) == 0xF0) len = 4;
        len = std::min(len, text.size() - i);
        const std::string ch = text.substr(i, len);
        i += len;
        if (ch == " " || ch == "\t" || ch == "\r" || ch == "\n") continue;
        out.push_back(ch);
    }
    return out;
}

Grey crop(const Grey& box, const Rect& r) {
    Grey g;
    g.w = r.w;
    g.h = r.h;
    g.px.resize(static_cast<size_t>(std::max(r.w, 0)) * static_cast<size_t>(std::max(r.h, 0)));
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x)
            g.px[static_cast<size_t>(y) * static_cast<size_t>(r.w) + static_cast<size_t>(x)] = box.at(r.x + x, r.y + y);
    return g;
}

bool size_agrees(int a, int b, const MatchSettings& s) {
    return std::abs(a - b) <= s.size_slack_px + s.size_slack_fraction * std::max(a, b);
}

bool same_size(const Grey& a, const Grey& b, const MatchSettings& s) {
    return size_agrees(a.w, b.w, s) && size_agrees(a.h, b.h, s);
}

// A shape as a set read_cell can compare with: slot 0 holds the shape, and
// every other slot is flat, which read_cell scores below any real picture.
DigitSet one_shape_set(const Grey& shape) {
    DigitSet set;
    set.cell_w = shape.w;
    set.cell_h = shape.h;
    for (size_t d = 0; d < set.digit.size(); ++d) {
        if (d == 0) {
            set.digit[d] = shape;
        } else {
            set.digit[d].w = shape.w;
            set.digit[d].h = shape.h;
            set.digit[d].px.assign(shape.px.size(), 0.0f);
        }
    }
    return set;
}

// How alike `glyph` is to `shape`, by read_cell on the glyph resized to the
// shape's size. No value when read_cell finds no ink in the glyph.
std::optional<double> likeness(const Grey& glyph, const LearnedShape& shape) {
    const CellRead r = read_cell(resize(glyph, shape.w, shape.h), shape.compare);
    if (!r.digit || *r.digit != 0) return std::nullopt;
    return r.match;
}

int median(std::vector<int> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// Not named quoted: argument lookup would find std::quoted for a non-const string.
std::string single_quoted(const std::string& s) { return "'" + s + "'"; }

}  // namespace

MatchSettings default_match_settings() {
    return MatchSettings{kDefaultMinLikeness, kDefaultMinLead, kDefaultSizeSlackPx, kDefaultSizeSlackFraction};
}

ShapeSet learn_shapes(const std::vector<Lesson>& lessons, const MatchSettings& settings) {
    ShapeSet out;
    // Each character's sightings, in the order the characters were first seen.
    std::vector<std::pair<std::string, std::vector<Grey>>> seen;
    for (size_t i = 0; i < lessons.size(); ++i) {
        const Lesson& lesson = lessons[i];
        const std::vector<std::string> chars = characters(lesson.text);
        const std::vector<Rect> glyphs = cut_glyphs(lesson.box);
        if (chars.empty()) {
            out.refusals.push_back("lesson " + std::to_string(i) + ": its text has no character");
            continue;
        }
        if (glyphs.size() != chars.size()) {
            out.refusals.push_back("lesson " + std::to_string(i) + ": " + std::to_string(glyphs.size()) +
                                   " glyphs but " + std::to_string(chars.size()) + " characters in \"" +
                                   lesson.text + "\"");
            continue;
        }
        out.taught.push_back(i);
        for (size_t k = 0; k < chars.size(); ++k) {
            auto it = std::find_if(seen.begin(), seen.end(), [&](const auto& e) { return e.first == chars[k]; });
            if (it == seen.end()) {
                seen.emplace_back(chars[k], std::vector<Grey>{});
                it = seen.end() - 1;
            }
            it->second.push_back(crop(lesson.box, glyphs[k]));
        }
    }

    for (const auto& [ch, pics] : seen) {
        // The largest group of sightings whose sizes agree with one sighting's;
        // the first such group wins a tie.
        std::vector<size_t> group;
        for (size_t a = 0; a < pics.size(); ++a) {
            std::vector<size_t> g;
            for (size_t b = 0; b < pics.size(); ++b)
                if (same_size(pics[a], pics[b], settings)) g.push_back(b);
            if (g.size() > group.size()) group = std::move(g);
        }
        // A strict majority must agree, so a glyph the text reader mislabelled
        // once does not become the character's shape.
        if (group.size() * 2 <= pics.size()) {
            out.refusals.push_back("character " + single_quoted(ch) + ": only " + std::to_string(group.size()) + " of its " +
                                   std::to_string(pics.size()) + " sightings agree in size");
            continue;
        }
        std::vector<int> ws, hs;
        for (size_t b : group) {
            ws.push_back(pics[b].w);
            hs.push_back(pics[b].h);
        }
        LearnedShape shape;
        shape.ch = ch;
        shape.w = median(ws);
        shape.h = median(hs);
        shape.sightings = static_cast<int>(group.size());
        Grey avg;
        avg.w = shape.w;
        avg.h = shape.h;
        avg.px.assign(static_cast<size_t>(shape.w) * static_cast<size_t>(shape.h), 0.0f);
        for (size_t b : group) {
            const Grey r = resize(pics[b], shape.w, shape.h);
            for (size_t p = 0; p < avg.px.size(); ++p) avg.px[p] += r.px[p];
        }
        for (float& v : avg.px) v /= static_cast<float>(group.size());
        shape.compare = one_shape_set(avg);
        out.shapes.push_back(std::move(shape));
    }
    return out;
}

NumberRead read_number(const Grey& box, const ShapeSet& set, const MatchSettings& settings) {
    NumberRead out;
    const std::vector<Rect> glyphs = cut_glyphs(box);
    if (glyphs.empty()) {
        out.reason = "the box cuts into no glyph";
        return out;
    }
    std::string digits;
    for (size_t k = 0; k < glyphs.size(); ++k) {
        const std::string where = "glyph " + std::to_string(k + 1) + " of " + std::to_string(glyphs.size());
        const Grey g = crop(box, glyphs[k]);
        std::vector<std::pair<const LearnedShape*, double>> scored;
        for (const LearnedShape& shape : set.shapes) {
            if (!size_agrees(g.w, shape.w, settings) || !size_agrees(g.h, shape.h, settings)) continue;
            if (const auto l = likeness(g, shape)) scored.emplace_back(&shape, *l);
        }
        GlyphMatch m;
        const auto best = std::max_element(scored.begin(), scored.end(),
                                           [](const auto& a, const auto& b) { return a.second < b.second; });
        if (best == scored.end() || best->second < settings.min_likeness) {
            if (best != scored.end()) {
                m.runner_up = best->first->ch;
                m.runner_up_likeness = best->second;
            }
            out.glyphs.push_back(m);
            out.reason = where + " matches no learned shape";
            return out;
        }
        m.ch = best->first->ch;
        m.likeness = best->second;
        // The closest shape that would spell the number differently. Two
        // shapes that spell the same, such as two marks that are not digits,
        // cannot change the number, so they are never a tie.
        const std::pair<const LearnedShape*, double>* rival = nullptr;
        for (const auto& e : scored)
            if (spells(e.first->ch) != spells(m.ch) && (!rival || e.second > rival->second)) rival = &e;
        if (rival) {
            m.runner_up = rival->first->ch;
            m.runner_up_likeness = rival->second;
        }
        out.glyphs.push_back(m);
        if (rival && m.likeness - rival->second < settings.min_lead) {
            out.reason = where + " matches " + single_quoted(m.ch) + " and " + single_quoted(rival->first->ch) + " about equally";
            return out;
        }
        digits += spells(m.ch);
    }
    if (digits.empty()) {
        out.reason = "no glyph is a digit";
        return out;
    }
    if (digits.size() > static_cast<size_t>(std::numeric_limits<int64_t>::digits10)) {
        out.reason = "the digits spell more than a 64-bit number holds";
        return out;
    }
    out.value = std::stoll(digits);
    return out;
}

}  // namespace fcvideo
