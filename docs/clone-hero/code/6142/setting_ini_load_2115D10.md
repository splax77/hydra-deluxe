# setting_ini_load_2115D10: a whole-number setting reads its ini line (build 6142)

Listing: `setting_ini_load_2115D10.asm` beside this file, made 2026-11-26 (session 80607634) with `py -m tools.ch_mcp.chdis 2115d10 200` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), the whole method.

Plain version: when the game loads an ini file, each whole-number setting (on/off settings among them) looks up its own name. If the line is there and holds a whole number, that number becomes the value. If the line is missing or is not a number, the setting keeps its default.

The method is the override at slot 26 of the base whole-number setting class #8354 (`dump.cs` line 534655), taking an ini object and a section string. Line 24 starts from the default kept at the setting's +0x1C. Lines 22 to 32 ask the ini for the text under the setting's name (+0x28) in the given section, through the ini text lookup at 0x1BD150 (`ini_text_lookup_1BD150.md`). When the lookup finds the line (line 34), lines 35 to 41 parse it with Int32.TryParse and take the parsed number only when the parse succeeds. Line 45 hands the value to the setter `0xFE5F50`, and line 51 copies the result at +0x10 to +0x20. Line 21 calls 0x1BD500 first and lines 25 and 47 return the opposite of its answer; what that answer means was not read.
