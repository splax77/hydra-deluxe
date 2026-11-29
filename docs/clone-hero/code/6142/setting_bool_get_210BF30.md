# setting_bool_get_210BF30: is an on/off setting on (build 6142)

Listing: `setting_bool_get_210BF30.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 210bf30 100` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: a setting reads as on when its stored number is above 0.

The method is a static method of class #8308 that takes the setting and returns a bool (`dump.cs` line 532184). Lines 3 to 8 are first-call setup. Line 10 throws when the setting is null (the jump to line 16). Lines 11 and 12 compare the setting's +0x10 with 0 and return true when it is above 0 (`seta`). The base constructor stores the default at +0x10 (`setting_base_ctor_2116210.asm` line 60), and the ini load writes the loaded value through the setter (`setting_ini_load_2115D10.md`).
