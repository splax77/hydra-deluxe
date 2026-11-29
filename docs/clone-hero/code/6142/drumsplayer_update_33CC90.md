# DrumsPlayer.Update, RVA 0x33CC90 (virtual slot 40)

Listing: `drumsplayer_update_33CC90.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (cut at 0x300 bytes; the method ends at line 59). `dump.cs` line 10059 gives `DrumsPlayer.Update` at this address, slot 40, in class `DrumsPlayer` (line 10041).

- Lines 9 to 11: call `BasePlayer.Update` first.
- Lines 12 to 14: load `BasePlayer.engine`, the field at +0x120 (`dump.cs` line 48770); a null engine goes to the stop at line 59.
- Lines 15 and 16: when the engine's byte at +0xF0 is set, go to line 39.
- Lines 39 to 55: while +0xF0 is set, every frame, call the `BassAudioManager` method `0x36E7A0` with the instrument 6 (`dl`, line 52), the bool false (`r8d` zeroed, line 50), the player's +0xA0 as the int (line 51) and the float 0.15 (lines 49 and 54). `dump.cs` lines 12250 and 12251 give the method's arguments: the instrument enum #8326, a bool, an int and a float. In enum #8326, Drums is 6 (`dump.cs` line 533194; enum values are not checked).
- Lines 17 and 18: when +0xF0 is clear and +0xF1 is clear too, return (line 36).
- Lines 19 to 35: when +0xF0 is clear and +0xF1 is set, call the same method with instrument 6, the bool true (line 30), the player's +0xA0 and the float -1.0 (lines 29 and 34).

So the call with false and 0.15 runs on every frame the byte is set, and the call with true and -1.0 runs on a frame where the byte is clear and +0xF1 is set. What `0x36E7A0` does to the sound (mute, fade or something else), and what the 0.15 means, was not read.
