# sng_xor_table_265CE0 (build 6142, RVA 0x265CE0)
A method of the .sng class, #1068, that builds the 256-byte table the file bytes are unmasked with. Its argument is the 16-byte mask. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 11 to 15 make a 256-byte array and store it at +0x68. Lines 21 to 46 fill it: for each i from 0 to 255, line 29 takes i and 15, line 37 takes the low byte of i, line 38 xors it with mask byte (i and 15), and line 41 stores the result as table byte i. So table[i] is i xor mask[i mod 16].
