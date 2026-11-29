// Learning a box's glyph shapes from the video itself, and reading a number
// with them.
//
// The tool ships no font. A learner is taught box pictures from this video,
// each with the text the text reader gave for it, and keeps one shape per
// character it saw. A reader then cuts a box into glyphs (glyphs.h) and finds
// the learned shape each glyph looks like. Like digits.h, it knows nothing
// about the game: it neither knows which numbers a box can show nor what a
// number means.
#ifndef HYDRA_FCVIDEO_LEARN_H
#define HYDRA_FCVIDEO_LEARN_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "digits.h"  // Grey, DigitSet

namespace fcvideo {

// How the learner and the reader judge pixels. Each is a tool setting, not a
// fact about the game; the reasons sit beside the default constants in
// learn.cpp. The caller sets them from typed options.
struct MatchSettings {
    double min_likeness;       // a glyph must be at least this alike to a shape (read_cell's match)
    double min_lead;           // the best shape must lead any shape that spells differently by this
    int size_slack_px;         // two sizes agree when they differ by at most this many pixels
    double size_slack_fraction;  // ... plus this share of the larger size
};

// The settings the tool runs with unless a typed option changes one.
MatchSettings default_match_settings();

// One box picture to learn from, with the text the text reader read for it.
struct Lesson {
    Grey box;
    std::string text;  // UTF-8, as read; whitespace is not ink and is left out
};

// One learned character: its text, its size in pixels, the average of its
// sightings, and that picture as a one-shape set for read_cell.
struct LearnedShape {
    std::string ch;  // one UTF-8 character
    int w = 0, h = 0;
    int sightings = 0;
    DigitSet compare;  // slot 0 is the shape; the other slots are flat, so read_cell's match is the likeness to it
};

// What a learner kept, and why it refused what it did not.
struct ShapeSet {
    std::vector<LearnedShape> shapes;
    std::vector<size_t> taught;          // indexes of the lessons that taught
    std::vector<std::string> refusals;   // one line per lesson or character that did not teach, with the reason
};

// Learns from `lessons`. A lesson teaches only when its box cuts into as many
// glyphs as its text has characters; glyph k is then character k. A character
// whose sightings do not mostly agree in size is not learned.
ShapeSet learn_shapes(const std::vector<Lesson>& lessons, const MatchSettings& settings);

// How one glyph matched: the learned character it looks most like (empty when
// none passed), how alike, and the next shape that would spell differently.
struct GlyphMatch {
    std::string ch;
    double likeness = 0.0;
    std::string runner_up;
    double runner_up_likeness = 0.0;
};

// One reading of a box: the number its digit glyphs spell, in order, with every
// other learned character left out; or no number and the reason.
struct NumberRead {
    std::optional<int64_t> value;
    std::string reason;  // empty when value is set
    std::vector<GlyphMatch> glyphs;
};

// Reads `box` with `set`. Gives no number when the box has no glyph, a glyph
// matches no learned shape, a glyph matches two shapes that spell differently
// about equally, or no glyph is a digit.
NumberRead read_number(const Grey& box, const ShapeSet& set, const MatchSettings& settings);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_LEARN_H
