# sng_name_with_ext_264EA0 (build 6142, RVA 0x264EA0)
A method of the .sng class, #1068, that finds a file in the .sng by its stem. It takes the stem and an array of extensions. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 19 to 39 loop over the extensions in array order. For each one, line 27 joins the stem and the extension with String.Concat, and line 34 asks the .sng's file dictionary (the field at +0x38) whether it holds that exact name, with `ContainsKey`. Line 40 returns the first joined name the dictionary holds, and line 48 returns null when none is there. No step changes the letter case.
