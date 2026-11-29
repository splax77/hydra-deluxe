// Helpers the hydra_fcvideo tests share, so each is written once.
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

#include "doctest.h"

#include "../tools/fcvideo/digits.h"
#include "image/decode.h"

namespace fcvideo_test {

// A picture as the tool sees a box: decoded by Hydra's image reader and turned
// to grey by the tool's own luma.
inline fcvideo::Grey load_grey(const std::filesystem::path& png) {
    const hydra::image::DecodedImage img = hydra::image::decode_image(fcvideo::read_file(png.u8string()));
    REQUIRE_MESSAGE(!img.empty(), "cannot decode " << png.u8string());
    fcvideo::Grey g;
    g.w = img.width;
    g.h = img.height;
    g.px.resize(static_cast<size_t>(g.w) * static_cast<size_t>(g.h));
    for (size_t i = 0; i < g.px.size(); ++i) g.px[i] = fcvideo::luma(&img.rgba[i * 4]);
    return g;
}

// Every digit of `text`, in order, and nothing else.
inline std::string digits_of(const std::string& text) {
    std::string d;
    for (char c : text)
        if (c >= '0' && c <= '9') d += c;
    return d;
}

}  // namespace fcvideo_test
