#include "png_shrink.h"

#include <climits>
#include <cstring>
#include <memory>
#include <utility>

// This tool's own stb_image build, PNG only and from memory only. It is
// static so its symbols never clash with hydra_image's build when one binary
// holds both. stb_image is third-party code, so its warnings stay off;
// C4505 (an unused static function was dropped) is reported at the end of
// the file, after the pop, so it is switched off for the file.
#pragma warning(disable : 4505)
#pragma warning(push, 0)
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"
#pragma warning(pop)

#include "miniz.h"

namespace doc_shots {

namespace {

struct StbiFree {
    void operator()(stbi_uc* p) const { stbi_image_free(p); }
};
using StbiPixels = std::unique_ptr<stbi_uc, StbiFree>;

struct MzFree {
    void operator()(void* p) const { mz_free(p); }
};
using MzBlock = std::unique_ptr<void, MzFree>;

ShrinkResult fail(ShrinkError error, std::string detail = {}) {
    ShrinkResult r;
    r.error = error;
    r.detail = std::move(detail);
    return r;
}

std::string stbi_reason() {
    const char* reason = stbi_failure_reason();
    return reason != nullptr ? std::string(reason) : std::string();
}

}  // namespace

ShrinkResult shrink_png(const unsigned char* data, std::size_t size,
                        std::optional<int> keep_from_row) {
    // stb_image takes the length as an int.
    if (data == nullptr || size == 0) return fail(ShrinkError::not_a_png);
    if (size > static_cast<std::size_t>(INT_MAX)) return fail(ShrinkError::too_large);
    const int len = static_cast<int>(size);

    if (stbi_is_16_bit_from_memory(data, len) != 0) return fail(ShrinkError::sixteen_bit);

    int width = 0, height = 0, channels = 0;
    StbiPixels pixels(stbi_load_from_memory(data, len, &width, &height, &channels, 0));
    if (!pixels) return fail(ShrinkError::not_a_png, stbi_reason());

    const int top = keep_from_row.value_or(0);
    if (top < 0 || top >= height) {
        ShrinkResult r = fail(ShrinkError::crop_outside);
        r.source_height = height;
        return r;
    }
    const int kept_rows = height - top;

    // The miniz writer puts the width and height in two bytes each, and sizes
    // its buffer as an int of (1 + bytes per row) * rows.
    const long long row_bytes = static_cast<long long>(width) * channels;
    if (width > 0xFFFF || kept_rows > 0xFFFF ||
        (1 + row_bytes) * kept_rows > static_cast<long long>(INT_MAX)) {
        return fail(ShrinkError::too_large);
    }

    // Rows are stored top to bottom with no padding, so the kept rows start
    // top rows in.
    const unsigned char* kept = pixels.get() + static_cast<std::size_t>(row_bytes) * top;
    const std::size_t kept_bytes = static_cast<std::size_t>(row_bytes) * kept_rows;

    std::size_t out_len = 0;
    MzBlock out(tdefl_write_image_to_png_file_in_memory_ex(
        kept, width, kept_rows, channels, &out_len, MZ_UBER_COMPRESSION, MZ_FALSE));
    if (!out || out_len == 0) return fail(ShrinkError::encode_failed);
    if (out_len > static_cast<std::size_t>(INT_MAX)) return fail(ShrinkError::too_large);
    const auto* out_bytes = static_cast<const unsigned char*>(out.get());

    // The new file must decode to the very pixels it was made from.
    int check_w = 0, check_h = 0, check_c = 0;
    StbiPixels check(stbi_load_from_memory(out_bytes, static_cast<int>(out_len), &check_w,
                                           &check_h, &check_c, channels));
    if (!check || check_w != width || check_h != kept_rows || check_c != channels ||
        std::memcmp(check.get(), kept, kept_bytes) != 0) {
        return fail(ShrinkError::pixels_changed, check ? std::string() : stbi_reason());
    }

    ShrinkResult r;
    r.png.assign(out_bytes, out_bytes + out_len);
    r.width = width;
    r.height = kept_rows;
    r.source_height = height;
    return r;
}

}  // namespace doc_shots
