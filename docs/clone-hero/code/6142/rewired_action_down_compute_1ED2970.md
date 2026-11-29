# rewired_action_down_compute_1ED2970: GetButtonDown's fallback, from stored flag bits (build 6142)

Listing: `rewired_action_down_compute_1ED2970.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1ED2970 0x200` (58 lines). `rewired_action_down_state_1ECFF20.asm` line 53 jumps here when the state object's pointer at +0xA0 is null.

Plain version: even in this fallback no controller is asked. The answer comes from flag bits already stored in the action's state object: bit 1 of the byte at +0x30 means "just pressed", bit 0 means "held".

- Lines 17 to 25: load `ReInput`'s instance and the action's state object (at +0x30 then +0x28 of the record).
- Lines 26 and 41 to 49: when the instance's byte at +0xFC is 0, return whether bit 1 of the byte at +0x30 is set.
- Lines 27 to 40: when it is set, combine bits 0 and 1 of the bytes at +0x30 and +0x38 and return true or false from them; the combination was read but not given a plain meaning here.

What it does not show: what writes those bits.
