# A press method of the drum engine that starts like the overhit method, RVA 0x20DE680 (`#8255`, private, not virtual)

Listing: `overhit_twin_20DE680.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (cut at 0x200 bytes; the method ends at line 55). `dump.cs` line 527514 declares it as a private method of `#8255`, the drum engine, that takes one ushort, a pad word (`dx`). Its name is our own: it opens the same way as the overhit method `0x20DE9A0` (`docs/audit/drum-lanes/play/f20de9a0.asm` lines 1 to 8), and what it is for was not read beyond these lines.

- Lines 2 and 3: when the engine's byte at +0xF0 is not zero, jump to the bare return at lines 54 and 55. So while that byte is set (inside a fill window, page 07 IN-105) the method does nothing.
- Lines 4 to 7: when every pad in the word is in the lane mask at +0x2C4, go to lines 44 to 53, which clear those pads from +0x2C6, stamp +0x2D0 with the song clock at +0x100, refill +0x2C6 and stamp +0x2E0 when +0x2C6 became zero, and zero +0x2E8.
- Lines 8 to 20: when a lane is open (+0x2C4 not zero), +0x2C8 is set, +0x2F0 is clear and the word holds the kick bit 1, set +0x2F0 to 1, zero +0x2E8 and return.
- Lines 21 to 32: a skip tied to +0x308 and the pressed word at +0x152, the same shape as the overhit method's; it returns when it matches.
- Lines 33 to 43: otherwise zero the lane fields (+0x2EC, +0x2C4, +0x2C8, +0x2F0 and +0x2F1) and jump through the engine's class slot at +0x278.

Its callers are not on record: no committed scan lists them.
