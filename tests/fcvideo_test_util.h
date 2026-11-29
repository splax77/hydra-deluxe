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

// What a corpus file's name says its picture shows. The naming is set out in
// testdata/fcvideo/README.md; this is the one reader of it for the tests.
struct CropName {
    std::string kind;      // score, disc or other: the name before its first "_"
    std::string number;    // what follows, without the overlap mark
    bool overlap = false;  // the game's art covers part of a digit
};

// The mark at the end of a name whose picture has a digit partly covered.
inline constexpr const char* kOverlapSuffix = "_overlap";

// Reads a file's stem (its name without extensions). A stem with no "_" names
// no crop and gives an empty kind.
inline CropName crop_name(const std::string& stem) {
    CropName n;
    const size_t cut = stem.find('_');
    if (cut == std::string::npos) return n;
    n.kind = stem.substr(0, cut);
    n.number = stem.substr(cut + 1);
    const std::string suffix = kOverlapSuffix;
    if (n.number.size() > suffix.size() &&
        n.number.compare(n.number.size() - suffix.size(), suffix.size(), suffix) == 0) {
        n.number.erase(n.number.size() - suffix.size());
        n.overlap = true;
    }
    return n;
}

// Every digit of `text`, in order, and nothing else.
inline std::string digits_of(const std::string& text) {
    std::string d;
    for (char c : text)
        if (c >= '0' && c <= '9') d += c;
    return d;
}

}  // namespace fcvideo_test
