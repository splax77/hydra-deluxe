# rewired_action_down_state_1ECFF20: the stored byte GetButtonDown returns (build 6142)

Listing: `rewired_action_down_state_1ECFF20.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1ECFF20 0x200` (60 lines). `rewired_getbuttondown_1F39540.asm` line 36 jumps here with the action's stored record in `rcx`. The class is one of Rewired's scrambled ones (`VoheiydCIUDtmaKfEQYRZBpvhuPMb` in the dump); the record's fields are named here by offset only.

Plain version: the answer is a byte that is already stored in the record's state object. No controller is asked.

- Lines 9 and 10: when the record's byte at +0x99 is 0 (the action is not active), jump to line 54 and return false.
- Lines 11 to 16: load the record's state holder at +0x30 and its state object at +0x28.
- Lines 17 to 21: when the state object's pointer at +0xA0 is not null and the byte at its +0x10 is not 0, jump to lines 45 to 48 and return true.
- Lines 22 to 44: otherwise, when `ReInput`'s instance has its byte at +0xFC set (line 33 jumps to the false return when it is 0), read the state object's pointer at +0xA8 and return true when the byte at its +0x10 is not 0.
- Lines 17, 18 and 49 to 53: when the pointer at +0xA0 is null, jump to `0x1ED2970` (`rewired_action_down_compute_1ED2970.md`), which reads flag bits stored in the state object.

What it does not show: what writes the state object's bytes, or when.
