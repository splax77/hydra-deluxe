# sng_read_file_262100 (build 6142, RVA 0x262100)
A method of the .sng class, #1068, that returns one file's bytes from the .sng, unmasked. Its argument is the file's name. `SongEntry`'s chart hash calls it with the song's chart name (songentry_hash_chart_35F6E0.md, line 53). Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 56 to 62 look the name up in the file dictionary at +0x38 with `TryGetValue`, which needs the exact name. Lines 194 to 199 make a byte array as long as the entry's field at +0x18, its size. Lines 226 to 228 move to the entry's field at +0x10, its offset, and lines 236 to 244 read the whole size into the array.

Lines 314 to 357 build the 256-byte table at +0x68 the same way sng_xor_table_265CE0.md does, if it is not built yet. Line 308 and lines 360 to 375 then xor every byte j of the array, from j = 0, with table byte (j and 255). So byte j of a file is stored xored with mask[j mod 16] xor (j and 255). Line 385 returns the whole array.
