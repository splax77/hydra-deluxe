# song_mask_set_1F1250.asm (build 6142, RVA `0x1F1250`)

Made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (12 lines). Starts at the method's first instruction. The song cache method `0x2847C0` calls it on the song's mask at +0x20 (`songcache_drum_flags_2847C0.asm`).

Plain words: set one bit in a 64-bit mask. The bit number is the third argument's byte.

- Line 1: the mask's address moves from rcx to rdx.
- Line 2: the bit number comes from the third argument (r8b), sign-extended.
- Line 3: it is ANDed with 0xFFFFFFB3. A 64-bit shift uses only the low six bits of the count, so this clears bits 2 and 3 of the number.
- Lines 4 and 5: 1 shifted left by that count.
- Lines 6 to 10: if the bit is not yet set, OR it into the mask.

The second argument (dl) is never read. What each bit of the mask stands for was not read.
