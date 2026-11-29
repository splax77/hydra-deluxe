# file_read_all_3A2E30 (build 6142, RVA 0x3A2E30)
A static method of class #284 that reads a whole file into a rented array and returns the count. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Line 43 opens the file through MonoIO.Open. Line 64 takes the file's length through the call `0x3A3790` (not listed), and lines 66 and 67 leave when it is above 2^31 - 1. Lines 73 to 80 rent an array of that length from `ArrayPool<byte>.Shared`. Line 89 reads that many bytes into it, and lines 93 to 96 check that the count read equals the length before the array is handed back.
