# rewired_action_held_state_1ED12B0: the stored byte GetButton returns (build 6142)

Listing: `rewired_action_held_state_1ED12B0.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1ED12B0 0x200` (56 lines). `rewired_getbutton_1F3B730.asm` line 36 jumps here with the action's stored record in `rcx`. It is the held-button twin of `rewired_action_down_state_1ECFF20.md`, on the same scrambled Rewired class.

Plain version: GetButton is a stored flag bit, bit 0 of a byte in the action's state object. No controller is asked.

- Lines 9 and 10: when the record's byte at +0x99 is 0, return false (line 50).
- Lines 11 to 23: load `ReInput`'s instance (a null one goes to the stop at line 54), the record's state holder at +0x30 and the state object at +0x28.
- Lines 24 and 25: when the instance's byte at +0xFC is 0, jump to lines 42 to 49: return bit 0 of the state object's byte at +0x30.
- Lines 26 to 38: when that byte is set, return true if bit 0 of +0x30 is set, else return whether bit 0 of the byte at +0x38 is set.

What it does not show: what writes those bytes, or when.
