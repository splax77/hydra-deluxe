# songentry_is_midi_chart_3607D0 (build 6142, RVA 0x3607D0)
`SongEntry.get_IsMIDIChart`, the getter that says whether a song's chart is a MIDI file. Listing made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`).

Line 11 returns the cached answer when the flag at +0x59 is set. Otherwise, line 15 takes the chart name at +0x78 and line 21 calls `Path.GetExtension` on it. Lines 25 to 29 compare the extension with ".mid" through String.Equals with comparison type 5, which is .NET's OrdinalIgnoreCase. Lines 30 and 31 cache the answer at +0x58 and set +0x59, and line 32 returns it. Nothing here reads the chart's bytes.
