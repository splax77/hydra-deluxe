// Reading the score's digits off the picture.
//
// The game draws its score in one font, so the ten digit pictures in
// data/digits/ (with digits.json saying what size they were cut at) are the
// starting shapes. This file loads them, resizes them to the cell size a video
// measured, and says which digit a cell of the picture looks most like. It
// knows nothing about the game's rules; it only compares pixels.
#ifndef HYDRA_FCVIDEO_DIGITS_H
#define HYDRA_FCVIDEO_DIGITS_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "decode.h"  // Rect, Frame
#include "json.hpp"

namespace fcvideo {

// A data file's bytes, and the same parsed as JSON. Both read through
// hydra_platform's file reader; a file that cannot be read or parsed ends the
// run with RunError naming it.
std::vector<uint8_t> read_file(const std::string& path_utf8);
nlohmann::json read_json_file(const std::string& path_utf8);

// A greyscale picture, one float a pixel from 0 to 255, rows top to bottom.
struct Grey {
    int w = 0, h = 0;
    std::vector<float> px;
    float at(int x, int y) const { return px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)]; }
};

// One RGB pixel's grey, by the Rec. 601 luma weights. The one place the tool
// turns colour to grey.
inline float luma(const uint8_t* rgb) { return 0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2]; }

// The part of `frame` inside `box`, turned to grey. `box` is in the frame's own
// picture coordinates (frame.crop's origin), and must lie inside the crop;
// RunError says so when it does not.
Grey grey_from_frame(const Frame& frame, const Rect& box);

// Resizes a picture to w by h by averaging the source area each target pixel
// covers.
Grey resize(const Grey& src, int w, int h);

// The ten digit pictures, all one size.
struct DigitSet {
    int cell_w = 0, cell_h = 0;
    std::array<Grey, 10> digit;
};

// Loads data/digits/: digits.json for the cell size and 0.png to 9.png. A
// missing or unreadable file, or a picture whose size differs from
// digits.json's, ends the run with RunError naming the file.
DigitSet load_digit_set(const std::string& dir_utf8);

// The same set resized to a video's own cell size.
DigitSet resized(const DigitSet& set, int cell_w, int cell_h);

// How one cell read: the digit it looks most like, how alike (the normalised
// correlation, -1 to 1), and its lead over the next best digit. A cell with
// almost no contrast (blank, or a flat colour) reads as nullopt digit.
struct CellRead {
    std::optional<int> digit;
    double match = 0.0;
    double lead = 0.0;
};

// Compares `cell`, already the set's size, with each of the ten digits.
CellRead read_cell(const Grey& cell, const DigitSet& set);

// Where the score's digit cells sit inside the score box. Measured from the
// video, never assumed: the caller fills it in. Cells are counted from the
// right, ones place first. `sep_extra` is the extra gap a thousands separator
// adds between places 2 and 3, 5 and 6, and so on.
struct ScoreGrid {
    double right = 0.0;  // the ones cell's right edge, box pixels
    int top = 0;         // the cells' top edge, box pixels
    double pitch = 0.0;  // from one cell's left edge to the next
    double sep_extra = 0.0;
    int cell_w = 0, cell_h = 0;
    int places = 0;      // how many cells the grid covers
};

// The box-relative rectangle of place `p` (0 = ones).
Rect cell_rect(const ScoreGrid& grid, int p);

// One score reading: each place's cell read, ones first, and the number they
// spell when every place from the highest lit cell down to the ones read as
// a digit. A gap, or no digit at all, gives no number.
struct ScoreRead {
    std::vector<CellRead> places;
    std::optional<int64_t> value;
};

// Reads every place of the grid out of a grey score box.
ScoreRead read_score(const Grey& box, const ScoreGrid& grid, const DigitSet& set);

}  // namespace fcvideo

#endif  // HYDRA_FCVIDEO_DIGITS_H
