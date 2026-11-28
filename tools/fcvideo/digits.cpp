#include "digits.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>

#include "core/winstr.h"
#include "json.hpp"

// stb_image's functions are made static here so this file's copy never meets
// another one in a program that links Hydra's own image reader as well (the
// test program does). stb_image is third-party, so its own code is kept out of
// the /W4 /WX sweep the way hydra_image keeps it out; 4505 ("unreferenced
// function removed") stays off for the file, because the static functions this
// file never calls are reported at its end, outside the push.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#ifdef _MSC_VER
#pragma warning(disable : 4505)
#pragma warning(push, 0)
#endif
#include "stb_image.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace fcvideo {

namespace {

// Below this spread of grey (standard deviation, 0 to 255) a cell holds no
// drawn digit worth matching: it is blank or one flat colour. A tool setting
// for telling ink from no ink, not a fact about the game.
constexpr double kMinCellSpread = 6.0;

std::vector<uint8_t> read_file(const std::string& path) {
    try {
        return hydra::read_file_bytes(path);
    } catch (const std::runtime_error&) {
        throw RunError("cannot read " + path);
    }
}

Grey load_png_grey(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    int w = 0, h = 0, n = 0;
    unsigned char* data = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &n, 1);
    if (!data) throw RunError("cannot decode " + path + " as a PNG");
    Grey g;
    g.w = w;
    g.h = h;
    g.px.assign(data, data + static_cast<size_t>(w) * static_cast<size_t>(h));
    stbi_image_free(data);
    return g;
}

}  // namespace

Grey grey_from_frame(const Frame& frame, const Rect& box) {
    const Rect& c = frame.crop;
    if (box.w <= 0 || box.h <= 0 || box.x < c.x || box.y < c.y || box.x + box.w > c.x + c.w ||
        box.y + box.h > c.y + c.h)
        throw RunError("a HUD box lies outside the decoded part of the frame");
    Grey g;
    g.w = box.w;
    g.h = box.h;
    g.px.resize(static_cast<size_t>(box.w) * static_cast<size_t>(box.h));
    for (int y = 0; y < box.h; ++y) {
        const uint8_t* row = frame.rgb + (static_cast<size_t>(box.y - c.y + y) * static_cast<size_t>(c.w) +
                                          static_cast<size_t>(box.x - c.x)) * 3;
        for (int x = 0; x < box.w; ++x) {
            const uint8_t* p = row + static_cast<size_t>(x) * 3;
            // Rec. 601 luma, the usual weights for turning RGB to grey.
            g.px[static_cast<size_t>(y) * static_cast<size_t>(box.w) + static_cast<size_t>(x)] =
                0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2];
        }
    }
    return g;
}

Grey resize(const Grey& src, int w, int h) {
    Grey out;
    out.w = w;
    out.h = h;
    out.px.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0.0f);
    if (src.w <= 0 || src.h <= 0 || w <= 0 || h <= 0) return out;
    const double sx = static_cast<double>(src.w) / w;
    const double sy = static_cast<double>(src.h) / h;
    for (int y = 0; y < h; ++y) {
        const double y0 = y * sy, y1 = (y + 1) * sy;
        for (int x = 0; x < w; ++x) {
            const double x0 = x * sx, x1 = (x + 1) * sx;
            double sum = 0.0, area = 0.0;
            for (int yy = static_cast<int>(std::floor(y0)); yy < static_cast<int>(std::ceil(y1)) && yy < src.h; ++yy) {
                const double fy = std::min<double>(yy + 1, y1) - std::max<double>(yy, y0);
                if (fy <= 0) continue;
                for (int xx = static_cast<int>(std::floor(x0)); xx < static_cast<int>(std::ceil(x1)) && xx < src.w; ++xx) {
                    const double fx = std::min<double>(xx + 1, x1) - std::max<double>(xx, x0);
                    if (fx <= 0) continue;
                    sum += src.at(xx, yy) * fx * fy;
                    area += fx * fy;
                }
            }
            out.px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] =
                area > 0 ? static_cast<float>(sum / area) : 0.0f;
        }
    }
    return out;
}

DigitSet load_digit_set(const std::string& dir) {
    const std::string meta_path = hydra::join_folder(dir, "digits.json");
    nlohmann::json meta;
    try {
        const std::vector<uint8_t> text = read_file(meta_path);
        meta = nlohmann::json::parse(text.begin(), text.end());
    } catch (const nlohmann::json::exception& e) {
        throw RunError(meta_path + " is not valid JSON: " + e.what());
    }
    if (!meta.contains("cell_w") || !meta.contains("cell_h"))
        throw RunError(meta_path + " has no cell_w or cell_h");
    DigitSet set;
    set.cell_w = meta.at("cell_w").get<int>();
    set.cell_h = meta.at("cell_h").get<int>();
    for (int d = 0; d < 10; ++d) {
        const std::string p = hydra::join_folder(dir, std::to_string(d) + ".png");
        set.digit[static_cast<size_t>(d)] = load_png_grey(p);
        const Grey& g = set.digit[static_cast<size_t>(d)];
        if (g.w != set.cell_w || g.h != set.cell_h) {
            std::ostringstream msg;
            msg << p << " is " << g.w << "x" << g.h << ", but digits.json says " << set.cell_w
                << "x" << set.cell_h;
            throw RunError(msg.str());
        }
    }
    return set;
}

DigitSet resized(const DigitSet& set, int cell_w, int cell_h) {
    DigitSet out;
    out.cell_w = cell_w;
    out.cell_h = cell_h;
    for (size_t d = 0; d < 10; ++d) out.digit[d] = resize(set.digit[d], cell_w, cell_h);
    return out;
}

CellRead read_cell(const Grey& cell, const DigitSet& set) {
    CellRead r;
    if (cell.w != set.cell_w || cell.h != set.cell_h || cell.px.empty()) return r;
    const size_t n = cell.px.size();
    double mean = 0.0;
    for (float v : cell.px) mean += v;
    mean /= static_cast<double>(n);
    double var = 0.0;
    for (float v : cell.px) var += (v - mean) * (v - mean);
    const double spread = std::sqrt(var / static_cast<double>(n));
    if (spread < kMinCellSpread) return r;

    double best = -2.0, second = -2.0;
    int best_d = -1;
    for (int d = 0; d < 10; ++d) {
        const Grey& t = set.digit[static_cast<size_t>(d)];
        double tmean = 0.0;
        for (float v : t.px) tmean += v;
        tmean /= static_cast<double>(n);
        double num = 0.0, tv = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double a = cell.px[i] - mean, b = t.px[i] - tmean;
            num += a * b;
            tv += b * b;
        }
        const double corr = tv > 0 ? num / std::sqrt(var * tv) : -1.0;
        if (corr > best) {
            second = best;
            best = corr;
            best_d = d;
        } else if (corr > second) {
            second = corr;
        }
    }
    r.digit = best_d;
    r.match = best;
    r.lead = best - second;
    return r;
}

Rect cell_rect(const ScoreGrid& grid, int p) {
    // Every three places to the left of the ones add one separator's gap.
    const double left = grid.right - grid.cell_w - p * grid.pitch - (p / 3) * grid.sep_extra;
    Rect r;
    r.x = static_cast<int>(std::lround(left));
    r.y = grid.top;
    r.w = grid.cell_w;
    r.h = grid.cell_h;
    return r;
}

ScoreRead read_score(const Grey& box, const ScoreGrid& grid, const DigitSet& set) {
    ScoreRead out;
    for (int p = 0; p < grid.places; ++p) {
        const Rect r = cell_rect(grid, p);
        if (r.x < 0 || r.y < 0 || r.x + r.w > box.w || r.y + r.h > box.h) {
            out.places.push_back(CellRead{});
            continue;
        }
        Grey cell;
        cell.w = r.w;
        cell.h = r.h;
        cell.px.resize(static_cast<size_t>(r.w) * static_cast<size_t>(r.h));
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x)
                cell.px[static_cast<size_t>(y) * static_cast<size_t>(r.w) + static_cast<size_t>(x)] =
                    box.at(r.x + x, r.y + y);
        out.places.push_back(read_cell(cell, set));
    }
    // The number runs from the highest place that read as a digit down to the
    // ones; a blank place inside that run means the reading is broken.
    int top = -1;
    for (int p = static_cast<int>(out.places.size()) - 1; p >= 0; --p)
        if (out.places[static_cast<size_t>(p)].digit) {
            top = p;
            break;
        }
    if (top < 0) return out;
    int64_t value = 0;
    for (int p = top; p >= 0; --p) {
        const auto& d = out.places[static_cast<size_t>(p)].digit;
        if (!d) return out;
        value = value * 10 + *d;
    }
    out.value = value;
    return out;
}

}  // namespace fcvideo
