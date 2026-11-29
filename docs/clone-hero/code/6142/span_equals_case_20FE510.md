# span_equals_case_20FE510 (build 6142, RVA 0x20FE510)
A static method of class #8305 that tells whether two character spans are equal, with a flag that says whether to ignore letter case. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 21 and 22 return false when the two lengths differ. Lines 24 and 25 test the flag. With the flag clear, lines 26 to 43 compare the characters exactly. With it set, lines 44 to 92 compare them one by one after lower-casing both: an ASCII letter A to Z gets its lower-case bit (lines 78 to 88), and any other character goes through `Char.ToLowerInvariant` (lines 71 and 75). Line 93 returns true when every character matched, and line 95 returns false.
