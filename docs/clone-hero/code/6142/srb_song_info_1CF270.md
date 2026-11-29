# srb_song_info_1CF270.asm (build 6142, RVA `0x1CF270`)

Made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (218 lines). Starts at the method's first instruction. The .srb reader `0x2B84A0` calls it once it has checked the version (`srb_reader_2B84A0.asm`, the call at 0x2B87EF).

Plain words: read the song-info fields of a .srb, in order, from a byte array and a running position, into the song-info object.

- Lines 19 to 82: eight calls to the string reader `0x1CF5B0`, stored at +0x10, +0x18, +0x20, +0x28, +0x30, +0x38, +0x40 and +0x48.
- Lines 85 to 156: twelve single bytes, stored at +0x50 to +0x5B. Each read checks the position against the array length first.
- Lines 157 to 164: one 32-bit value, stored at +0x60.
- Lines 165 to 170: a ninth string, stored at +0x68.
- Lines 171 to 189: three 32-bit values, stored at +0x70, +0x74 and +0x78.
- Lines 190 to 209: a new 16-byte array at +0x80, filled with one 16-byte copy from the position, which then moves on by 16.
- Lines 214 to 217: the null and out-of-range error paths.

Not read here: what each field means. The meanings on page 1 (CR-51) come from Hydra's reader and the earlier session's record, not from this listing.
