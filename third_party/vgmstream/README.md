# vgmstream: one Vorbis setup header

This folder holds one Vorbis setup header and vgmstream's licence. A setup header is the third of the three header packets every Vorbis stream starts with, and it holds the codebooks the decoder needs. FMOD leaves it out of the Vorbis streams in its sound banks, so Hydra carries one for Stage Tour's songs: the header with the id 0x69EF6302.

## Where it came from

The array `vcb_69ef6302` in `vorbis_setup_69ef6302.h` is copied from vgmstream's `src/coding/libs/vorbis_codebooks_fsb.h`, on vgmstream's master branch as fetched on 2026-12-12 (https://raw.githubusercontent.com/vgmstream/vgmstream/master/src/coding/libs/vorbis_codebooks_fsb.h, 3,206,541 bytes). No commit hash was taken when it was fetched. In that file the array is at line 199.

The source file's own header says:

> Vorbis setup packets (type 0x05) binaries converted to c-arrays. ID is the CRC32.
> Extracted from FMOD by python-fsb5 (https://github.com/HearthSim/python-fsb5).

The id is the common CRC-32, the one zlib computes. `tests/test_fsb5_setup_header.cpp` checks that the array's bytes give the id they are filed under.

## What changed around it

The array's declaration line and its bytes are as vgmstream wrote them. Around them, `vorbis_setup_69ef6302.h` adds vgmstream's copyright and permission notice at the top, `#pragma once`, the include of `<stdint.h>`, and the constant `vcb_69ef6302_id`, which holds the id from the array's entry in vgmstream's table, `{0x69ef6302,0x0f15,vcb_69ef6302}`. No other array from the table is copied.

## Licence

`COPYING` is vgmstream's licence, copied whole. Its notice must appear in all copies, so it heads `vorbis_setup_69ef6302.h` too, and Hydra's `THIRD_PARTY_NOTICES.txt` repeats it.
