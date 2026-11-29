# slot_mode_test_337920: the test that picks the drums player's pad-read mode (build 6142)

Listing: `slot_mode_test_337920.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x337920 0x600` (123 lines). The method is a public bool method on the player slot class #1435 (`dump.cs` lines 73337 to 73432 give this RVA; the name in the dump is scrambled, ours is the slot mode test). `code/names-6142.tsv` names the class PlayerSlot.

Plain version: the method answers "does this slot's Rewired player have joystick-type button maps for the four extra drum actions 0x28 to 0x2B, and is the slot not handled by the MIDI input manager?". The drums player stores the answer in its byte at +0x218 when it is built (`drums_player_init_33C380.md`), and the pad read `drums_input_source.asm` (0x33A880) takes a different path for true than for false.

Lines of the listing (the slot is in `rbx`):

- Lines 11 to 19: load the slot's profile at +0x10; when the profile's byte at +0xB1 (the remote byte, IN-64) is set, jump to line 119 and return false.
- Lines 20 to 28: load the slot's Rewired player at +0x18, then +0x50, then +0x60 (the player's map helper); a missing one goes to the null-reference stop at line 121.
- Lines 29 to 34, 45 to 49, 60 to 64 and 75 to 79: four calls of `0x1F4C8B0` (Rewired's map helper `GetFirstButtonMapWithAction` taking a controller type, an action id and a skip-disabled-maps bool; `dump.cs` line 304429 gives the signature), each with controller type 2 (`Joystick`, `dump.cs` line 290888), skip disabled maps true, and the action ids 0x28, 0x29, 0x2A and 0x2B.
- Lines 80 to 87: when any of the four results is null, jump to line 119 and return false.
- Lines 88 to 101: load the MIDI input manager's static instance; when `UnityEngine.Object.op_Equality` says the instance is null (line 98), return true.
- Lines 109 to 118: otherwise call the MIDI manager's method `0x21F790` with the slot and return the opposite of its answer.
- Lines 119 to 123: the false return and the null-reference stop.

What it does not show: what the MIDI manager's method `0x21F790` tests, and whether the System Player holds joystick-type maps for actions 0x28 to 0x2B in a given run; the maps are Rewired data, not code.
