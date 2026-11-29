#include "glyphs.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace fcvideo {

namespace {

// A grey value's bin in the box's histogram, one bin per whole grey level of
// an 8-bit picture sample (Grey's range, digits.h).
constexpr int kBins = std::numeric_limits<uint8_t>::max() + 1;

int bin_of(float v) {
    if (!(v > 0.0f)) return 0;  // also catches NaN
    if (v >= static_cast<float>(kBins - 1)) return kBins - 1;
    return static_cast<int>(v);
}

// The split of the box's grey levels into a dark class and a bright class
// that best separates them (Otsu's method: the cut that makes the two
// classes' averages furthest apart, weighted by how many pixels each holds).
// A pixel is in the bright class when its bin is above `cut`.
struct Split {
    bool found = false;
    int cut = 0;
    double dark_mean = 0.0, bright_mean = 0.0;
    double dark_count = 0.0, bright_count = 0.0;
};

Split best_split(const std::vector<int>& bins) {
    std::array<double, kBins> hist{};
    for (int b : bins) hist[static_cast<size_t>(b)] += 1.0;
    const double n = static_cast<double>(bins.size());
    double total = 0.0;
    for (int i = 0; i < kBins; ++i) total += i * hist[static_cast<size_t>(i)];

    Split best;
    double best_between = -1.0;
    double dark_n = 0.0, dark_sum = 0.0;
    for (int i = 0; i < kBins - 1; ++i) {
        dark_n += hist[static_cast<size_t>(i)];
        dark_sum += i * hist[static_cast<size_t>(i)];
        if (dark_n == 0.0) continue;
        const double bright_n = n - dark_n;
        if (bright_n == 0.0) break;
        const double dark_mean = dark_sum / dark_n;
        const double bright_mean = (total - dark_sum) / bright_n;
        const double gap = bright_mean - dark_mean;
        const double between = dark_n * bright_n * gap * gap;
        if (between > best_between) {
            best_between = between;
            best.found = true;
            best.cut = i;
            best.dark_mean = dark_mean;
            best.bright_mean = bright_mean;
            best.dark_count = dark_n;
            best.bright_count = bright_n;
        }
    }
    return best;
}

// One 8-connected patch of ink pixels: its bounding box, inclusive.
struct InkPatch {
    int x0, x1, y0, y1;
};

}  // namespace

Grey crop_grey(const Grey& box, const Rect& r) {
    Grey out;
    if (r.w <= 0 || r.h <= 0 || r.x < 0 || r.y < 0 || r.x + r.w > box.w || r.y + r.h > box.h) return out;
    out.w = r.w;
    out.h = r.h;
    out.px.resize(static_cast<size_t>(r.w) * static_cast<size_t>(r.h));
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x)
            out.px[static_cast<size_t>(y) * static_cast<size_t>(r.w) + static_cast<size_t>(x)] = box.at(r.x + x, r.y + y);
    return out;
}

std::vector<Rect> cut_glyphs(const Grey& box) { return cut_glyphs(box, GlyphOptions{}); }

std::vector<Rect> cut_glyphs(const Grey& box, const GlyphOptions& options) {
    std::vector<Rect> out;
    if (box.w <= 0 || box.h <= 0) return out;
    const size_t w = static_cast<size_t>(box.w), h = static_cast<size_t>(box.h);
    if (box.px.size() != w * h) return out;

    std::vector<int> bins(w * h);
    for (size_t i = 0; i < bins.size(); ++i) bins[i] = bin_of(box.px[i]);

    // Ink is the class of the split with fewer pixels: drawn strokes cover
    // less of a box than the panel behind them, whichever of the two is
    // lighter. A box whose two classes sit too close together holds only
    // shading, not ink.
    const Split split = best_split(bins);
    if (!split.found) return out;
    if (split.bright_mean - split.dark_mean < options.min_ink_contrast) return out;
    const bool ink_is_bright = split.bright_count <= split.dark_count;

    // A pixel is ink when it falls in the ink class. A patch of ink counts
    // only when it holds at least one pixel as strong as the ink class's
    // average: a drawn stroke has a solid core, while a glow, a faint border
    // line or the soft edge of a shadow crosses the cut without reaching it.
    auto is_ink = [&](size_t i) { return ink_is_bright ? bins[i] > split.cut : bins[i] <= split.cut; };
    auto is_core = [&](size_t i) {
        return ink_is_bright ? bins[i] >= split.bright_mean : bins[i] <= split.dark_mean;
    };

    std::vector<char> seen(w * h, 0);
    std::vector<size_t> stack;
    std::vector<InkPatch> pieces;
    for (size_t start = 0; start < w * h; ++start) {
        if (seen[start] || !is_ink(start)) continue;
        seen[start] = 1;
        stack.assign(1, start);
        const int sx = static_cast<int>(start % w), sy = static_cast<int>(start / w);
        InkPatch p{sx, sx, sy, sy};
        bool has_core = false;
        while (!stack.empty()) {
            const size_t at = stack.back();
            stack.pop_back();
            const int x = static_cast<int>(at % w), y = static_cast<int>(at / w);
            p.x0 = std::min(p.x0, x);
            p.x1 = std::max(p.x1, x);
            p.y0 = std::min(p.y0, y);
            p.y1 = std::max(p.y1, y);
            if (is_core(at)) has_core = true;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= box.w || ny >= box.h) continue;
                    const size_t next = static_cast<size_t>(ny) * w + static_cast<size_t>(nx);
                    if (seen[next] || !is_ink(next)) continue;
                    seen[next] = 1;
                    stack.push_back(next);
                }
        }
        if (has_core) pieces.push_back(p);
    }

    // Patches that share a column are one glyph: a stroke the cut broke in
    // two, or a character drawn in parts. So glyphs never overlap, and they
    // come out left to right.
    std::sort(pieces.begin(), pieces.end(), [](const InkPatch& a, const InkPatch& b) { return a.x0 < b.x0; });
    std::vector<InkPatch> glyphs;
    for (const InkPatch& p : pieces) {
        if (!glyphs.empty() && p.x0 <= glyphs.back().x1) {
            InkPatch& g = glyphs.back();
            g.x1 = std::max(g.x1, p.x1);
            g.y0 = std::min(g.y0, p.y0);
            g.y1 = std::max(g.y1, p.y1);
        } else {
            glyphs.push_back(p);
        }
    }
    out.reserve(glyphs.size());
    for (const InkPatch& g : glyphs) out.push_back(Rect{g.x0, g.y0, g.x1 - g.x0 + 1, g.y1 - g.y0 + 1});
    return out;
}

}  // namespace fcvideo
