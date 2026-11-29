# A DrumsPlayer per-note override with an audio call, RVA 0x33A160 (virtual slot 34)

Listing: `drumsplayer_note_audio_33A160.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (cut at 0x230 bytes). `dump.cs` line 10101 gives a scrambled-name override of `DrumsPlayer` at this address, slot 34, that takes one note (class #8597). Only the method's tail was read.

- Line 83: `r15` is zeroed, so the later tests against `r15b` and `r15d` test for zero.
- Lines 95 to 103: load `BasePlayer.engine` (+0x120, `dump.cs` line 48770) and keep it only when its class is #8255, the drum engine (the TypeInfo compared at line 100 is #8255, `dump.cs` line 527421).
- Lines 104 and 105: when the engine's byte at +0xF0 is not zero, jump past the call to line 121.
- Lines 106 to 120: otherwise call the `BassAudioManager` method `0x367F60` with the bool true (line 117) and the float -1.0 (line 116). `dump.cs` lines 12182 and 12183 give its arguments: an int, a bool and a float.

So this override makes its audio call only while +0xF0 is clear. What the call does to the sound was not read, and the lines before line 83 were not read.
