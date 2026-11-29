# note_child_test_214BCC0.asm (build 6142, RVA `0x214BCC0`)

Made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (4 lines). Starts at the method's first instruction. The solo builder `0x20D1ED0` calls it for each note it counts (`solo_records_20D1ED0.asm`).

Plain words: true when the note's flags at +0x7C have the value 4 set.

- Line 1: test the byte at +0x7C against 4.
- Line 2: return true when that bit is set.

The note flag enum in `dump.cs` (line 548199) names the value 4 Child, and SoloBegin 512 and SoloEnd 1024 (lines 548206 and 548207). The enum's class is obfuscated and was not checked against the facts table.
