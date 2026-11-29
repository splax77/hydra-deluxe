# add_timesig_212D620.asm (build 6142, RVA `0x212D620`)

Made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (116 lines). Starts at the method's first instruction. The .chart SyncTrack reader 0x2150E60 calls it for a TS line (decompile lines 39343 to 39385), the .mid reader `0x2156720` for a time signature event (decompile lines 43255 to 43272), and the chart class's constructor `0x212E990` once with defaults (decompile line 16223).

Plain words: add a time signature at a tick, or throw if its top or bottom number is 0.

- Lines 23 to 26: if the top number (r8d) or the bottom number (r9d) is 0, jump to the error path.
- Lines 27 to 45: take the last entry in the list at `chart+0xE8`. If its tick `+0x10` equals the new tick, that entry is reused.
- Lines 46 to 57: otherwise a new entry is made and added to the list.
- Lines 58 to 70: the entry's numbers are set by `0x20FBF00`, and its song time is worked out by `0x212B9C0` and stored at `+0x20`.
- Lines 77 to 113: the error path. Both numbers are boxed, formatted into 'Invalid time signature value: {0}/{1}', and thrown as an ArgumentException.

Not read: which code catches the throw.
