# songfolder_cctor_28AEC0 (build 6142, RVA 0x28AEC0)
The static constructor of the song cache, class #1136. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Lines 73 to 90 make a string array of two entries and fill it with ".mid" (lines 81 to 84) and then ".chart" (lines 87 to 90). Line 94 stores the array in the class's static field at +0x10. The folder scan (songfolder_scan_282C10.md, lines 888 to 901) passes that field to `0x264EA0` as the list of extensions to try, in this order.
