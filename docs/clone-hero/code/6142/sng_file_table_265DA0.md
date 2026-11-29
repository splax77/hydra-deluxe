# sng_file_table_265DA0 (build 6142, RVA 0x265DA0)
A method of the .sng class, #1068, that reads the file table into the file dictionary. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

For each entry, line 36 reads a one-byte name length, and lines 41 to 64 read that many bytes and turn them into a string through Encoding.UTF8. Line 70 reads the first 64-bit number after the name and line 77 the second; lines 71 to 82 check each, and their sum, against a length held in r14. Line 94 stores the second number in the entry at +0x10 and line 95 stores the first at +0x18. Line 86 takes the dictionary at +0x38, and line 102 adds the entry under its name with Dictionary.Add. No step changes the name's letter case.

sng_read_file_262100.md reads +0x18 as the file's size and +0x10 as its offset, so each entry is the name, then the size, then the offset.
