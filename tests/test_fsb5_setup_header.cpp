// Tests for the Vorbis setup header Hydra carries for Stage Tour's songs,
// third_party/vgmstream/vorbis_setup_69ef6302.h. Its README says where the
// bytes came from and what their id is.

#include "doctest.h"

#include <cstdint>

#include "miniz.h"
#include "vorbis_setup_69ef6302.h"

TEST_CASE("fsb5 setup header: the bytes' CRC-32 is the id they are filed under") {
    // A change to any byte, or a different id, makes the two disagree.
    const mz_ulong crc = mz_crc32(MZ_CRC32_INIT, vcb_69ef6302, sizeof(vcb_69ef6302));
    CHECK(static_cast<uint32_t>(crc) == vcb_69ef6302_id);
}
