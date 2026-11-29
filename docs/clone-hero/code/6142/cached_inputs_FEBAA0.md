# cached_inputs_FEBAA0: class #8300's interface method hands back a stored record (build 6142)

Listing: `cached_inputs_FEBAA0.asm` beside this file, made 2026-11-26 (session 7903d0ec) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xFEBAA0 0x20` (10 lines). The method is the interface #8352 method of class #8300, in its instance over the drums inputs record #8663 (`dump.cs` lines 531556 to 531567).

Plain version: given a time, it copies a record it holds into the caller's record only when the time it holds is exactly the time given. It reads no input device.

- Lines 1 to 4: compare the double at +0x38 with the given time (`xmm1`); when they differ, or either is NaN, return (line 9) with the caller's record untouched.
- Lines 5 to 8: copy the qword at +0x28 and the dword at +0x30 into the caller's record.
