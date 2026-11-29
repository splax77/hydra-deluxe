# sng_open_2636C0 (build 6142, RVA 0x2636C0)
A static method of the .sng class, #1068, that opens a .sng and reads its header. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 63 to 67 set the version field at +0x10 to 1 and make a 16-byte array for the mask at +0x18. Lines 81 to 87 make the file dictionary at +0x38 with the `Dictionary<string, ...>` constructor that takes no comparer, which in .NET compares keys exactly, letter case included.

Lines 162 to 173 read as many bytes as the class's static tag array holds (sng_cctor_266340.md makes it from "SNGPKG"). Lines 184 to 252 compare them with the tag through `SequenceEqual`. Lines 273 to 278 read 4 more bytes, and lines 287 to 289 store them as the version and leave unless it is 1. Lines 294 to 298 read the 16 mask bytes into +0x18, and line 302 calls `0x265CE0` (sng_xor_table_265CE0.md) with the mask. Line 360 calls `0x265DA0` (sng_file_table_265DA0.md), which reads the file table.
