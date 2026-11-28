#include "disc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace fcvideo {

std::optional<std::array<double, 3>> read_disc_colour(const Frame& frame, const Rect& box) {
    const Rect& c = frame.crop;
    if (box.w <= 0 || box.h <= 0) return std::nullopt;
    if (box.x < c.x || box.y < c.y || box.x + box.w > c.x + c.w || box.y + box.h > c.y + c.h)
        throw RunError("the disc box lies outside the decoded part of the frame");

    struct Px {
        float luma;
        const uint8_t* rgb;
    };
    std::vector<Px> px;
    px.reserve(static_cast<size_t>(box.w) * static_cast<size_t>(box.h));
    for (int y = 0; y < box.h; ++y) {
        const uint8_t* row = frame.rgb + (static_cast<size_t>(box.y - c.y + y) * static_cast<size_t>(c.w) +
                                          static_cast<size_t>(box.x - c.x)) * 3;
        for (int x = 0; x < box.w; ++x) {
            const uint8_t* p = row + static_cast<size_t>(x) * 3;
            // Rec. 601 luma, as digits.cpp's grey uses.
            px.push_back(Px{0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2], p});
        }
    }
    const size_t keep = std::max<size_t>(1, static_cast<size_t>(std::ceil(kDiscInkShare * static_cast<double>(px.size()))));
    std::nth_element(px.begin(), px.begin() + static_cast<std::ptrdiff_t>(keep - 1), px.end(),
                     [](const Px& a, const Px& b) { return a.luma > b.luma; });
    std::array<double, 3> sum{0.0, 0.0, 0.0};
    for (size_t i = 0; i < keep; ++i)
        for (size_t k = 0; k < 3; ++k) sum[k] += px[i].rgb[k];
    for (double& s : sum) s /= static_cast<double>(keep);
    return sum;
}

}  // namespace fcvideo
