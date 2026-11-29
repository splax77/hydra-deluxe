# rewired_manager_update_1EEB1F0: the call that follows Rewired's input event (build 6142)

Listing: `rewired_manager_update_1EEB1F0.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1EEB1F0 0x200` (70 lines). `rewired_update_1F6E430.asm` line 179 calls it with the update loop type, right after the input event (line 167). The class is the scrambled `klsJZEbePNFHOElxoemRqoRxlknQ` in the dump, which is also the type of `Rewired.ReInput`'s static at +0x18.

Plain version: a short method that calls four scrambled methods in turn. It was read only as far as its call list.

- Lines 13 to 19: call `0x1ED5B00` with the loop type.
- Lines 20 to 32: when the object's controller at +0x38 is enabled (`Rewired.Controller.get_enabled`), call `0x1EC4B70`.
- Lines 33 to 41: call `0x1EE7BD0` and `0x1EE90F0` on the object.
- Lines 42 to 57: call `0x1ED5C00` with a value from the statics at +0x1B8.
- Lines 58 to 63: when the object's byte at +0xBE is set, call `0x1EEAB60`.

What it does not show: what any of those five methods does. Whether one of them turns controller values into the stored button flags that GetButton and GetButtonDown return was not read.
