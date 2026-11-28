// Saves one doc picture again with no loss of pixels, and can cut off its top.
//
// The doc-picture step (docs/agents/doc-screenshots.md) re-saves every PNG in
// docs/images smaller, and for the full-frame shot keeps only the rows below
// the version bar. This file does that for one picture held in memory: it
// decodes the PNG, keeps the rows from a given row down when asked, encodes
// the pixels again with the vendored miniz PNG writer at its strongest
// setting, and checks the new file decodes to exactly the pixels it was given.
// Reading and writing files, the size limits and the printed lines belong to
// the program that calls it. It links nothing of Hydra's and knows nothing of
// the game.

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace doc_shots {

// Why a picture could not be saved again. The caller turns each into its own
// message.
enum class ShrinkError {
    none,
    not_a_png,         // stb_image could not read the bytes as a PNG
    sixteen_bit,       // 16 bits per channel; the 8-bit writer would lose them
    crop_outside,      // the first kept row is not inside the picture
    too_large,         // past what the miniz writer's header and sizes can hold
    encode_failed,     // the miniz writer returned nothing
    pixels_changed,    // the new file does not decode to the same pixels
};

struct ShrinkResult {
    ShrinkError error = ShrinkError::none;
    std::string detail;            // stb_image's reason, when it gave one
    std::vector<unsigned char> png;  // the new file, empty on an error
    int width = 0;                 // the new picture's size, after any crop
    int height = 0;
    int source_height = 0;         // the input's row count, for a crop message

    bool ok() const { return error == ShrinkError::none; }
};

// Decodes `size` PNG bytes at `data`, keeps rows keep_from_row .. last when
// keep_from_row is set (row 0 is the top), and encodes the result again.
// Every pixel is kept. The new file has the channels stb_image decodes the
// old one to, so a palette picture comes back as plain colour, pixel for pixel.
ShrinkResult shrink_png(const unsigned char* data, std::size_t size,
                        std::optional<int> keep_from_row);

}  // namespace doc_shots
