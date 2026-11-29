# songfolder_scan_282C10 (build 6142, RVA 0x282C10)
A method of the song cache, class #1136, that scans one song folder and builds its `SongEntry`. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), run as `chdis.py 0x282C10 4000`, because the default byte limit stops part way through this method.

Line 373 calls Directory.EnumerateFiles on the folder, and lines 385 to 393 step through the files it returns, in the order it returns them. For each file, line 426 searches its name for a dot (character 0x2E), and lines 427 to 477 cut the name into a stem and an extension.

Every name test below goes through `0x20FE510` (span_equals_case_20FE510.md) with its third argument set to 1, which makes the test ignore letter case. Lines 478 to 511 test the stem against "notes" (the flag is set at line 506, and the call is line 509). Lines 512 to 576 test the stem against "song" (line 539) and then the extension against ".ini" (line 570); a match sets a found flag at lines 573 to 575. Lines 577 to 720 test the video names, which this note does not follow.

When the stem is "notes", lines 721 to 751 test the extension against ".mid" (the call is line 749), and lines 752 to 782 test it against ".chart" (line 779). A ".mid" match, lines 787 to 790, stores kind 2 and the file's name as the pick. A ".chart" match, lines 783 to 786, stores kind 1 and the name. Neither branch looks at an earlier pick, and both go back for the next file (line 385 reloads the pick). So the last notes.mid or notes.chart in the listing order is the one kept.

For a .sng, lines 880 to 886 make the `SongEntry` and take its `get_Sng`. Lines 888 to 901 call `0x264EA0` (sng_name_with_ext_264EA0.md) with "notes" and the extension list from the class's static field at +0x10 (songfolder_cctor_28AEC0.md), and line 902 keeps the name it returns. The lines after it compare that name's extension with "mid" (line 917) and "chart" (line 959); what they set was not followed.

Line 1167 stores the chosen name into the `SongEntry` at +0x78, the field `SongEntry.get_ChartPath` and `SongEntry.get_IsMIDIChart` read. Lines 1244 to 1266 are the .srb branch. It makes a `SongEntry` and calls two of its methods, `0x35B5D0` (line 1256) and `0x35ACE0` (line 1261), which were not read; it writes nothing at +0x78 itself.
