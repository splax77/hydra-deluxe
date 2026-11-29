# chart_bytes_cached_1313F0 (build 6142, RVA 0x1313F0)
A static method of class #562 that returns a file's bytes and their count, for the chart hash of a folder chart (songentry_hash_chart_35F6E0.md, line 32). Its argument is the file's path. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 41 to 46 look the path up in a `ConcurrentDictionary` of (byte array, count) pairs and return the stored pair when it is there. On a miss, line 50 calls `0x3A2E30` (file_read_all_3A2E30.md), which reads the whole file. When the count is above zero, lines 57 to 62 make the pair, and the lines after them store it in the dictionary. What else fills that dictionary was not read.
