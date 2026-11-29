# setting_bool_ctor_210C430: the on/off setting's constructor (build 6142)

Listing: `setting_bool_ctor_210C430.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 210c430 100` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: an on/off setting is a whole-number setting that can only be 0 or 1. Its default is the true-or-false value the caller passes, stored as 1 or 0.

The method is the constructor of class #8308 that takes an ini key, a name and a bool (`dump.cs` line 532178). Line 4 widens the bool in `r9b` to 0 or 1; that becomes the default. Lines 7 to 9 put the last three arguments on the stack: 1 at +0x30 (the base constructor stores it at its +0x30; what it means was not read), 1 at +0x28 (the maximum) and 0 at +0x20 (the minimum; the base constructor reads them at its +0x78 and +0x70, `setting_base_ctor_2116210.md`). Line 11 calls the base whole-number constructor `0x2116210`, which clamps the default between minimum and maximum and stores it at the setting's +0x1C and +0x10 (`setting_base_ctor_2116210.md`, lines 31 to 60 of that listing).

So the settings loader's `xor r9d, r9d` before this call (`settings_load_374D50.asm` line 2133, for `auto_screenshot`) makes that setting's default 0, off.
