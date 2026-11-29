# A second DrumsPlayer per-note override with an audio call, RVA 0x33B040 (virtual slot 23)

Listing: `drumsplayer_note_audio_33B040.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (cut at 0x180 bytes; the method ends at line 87). `dump.cs` line 10119 gives a scrambled-name override of `DrumsPlayer` at this address, slot 23, that takes one note (class #8597). Only the method's tail was read.

- Line 44: `r15` is zeroed, so the later tests against `r15b` and `r15d` test for zero.
- Lines 57 to 65: load `BasePlayer.engine` (+0x120) and keep it only when its class is #8255, the drum engine (line 62).
- Lines 66 and 67: when the engine's byte at +0xF0 is not zero, jump past the call to line 83.
- Lines 68 to 82: otherwise call the `BassAudioManager` method `0x367F60` with the bool false (line 79) and the float -1.0 (line 78).

So this override, like slot 34 (`drumsplayer_note_audio_33A160.md`), makes its audio call only while +0xF0 is clear. Slot 34 passes true and slot 23 passes false. What the call does to the sound was not read, and the lines before line 44 were not read.
