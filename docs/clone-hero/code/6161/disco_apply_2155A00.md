# disco_apply_2155A00 (build 6161, RVA `0x2155A00`, the twin of 6142's `0x215CD50`)

Build 6161 is the November 1.1 install, `C:\Clone Hero\1.1 november\Clone Hero`: its `Clone Hero_Data\version.json` says `v1.1.0.6161-final`, and its `GameAssembly.dll` MD5 is `c047ccda507f2cd007536560822adbcc`. Made 2026-12-14 in session 2a1bdb5f with a capstone script. The function starts at `0x2155A00`; the Windows unwind table splits it into a short setup piece and the body `0x2155AFA` to `0x2155EFD`, which is the listing beside this file. It was found by matching the flag-edit instructions of `../6142/disco_apply_215CD50.asm`, then read line by line against that listing.

Line 43: text of 6 characters or fewer is not a start. Line 45: the 7th character (offset 0xC bytes) equals `d` (0x64) gives "start". Line 47: text shorter than 13 characters is not noflip. Lines 48 to 87: otherwise the 7 characters from position 6 are compared with `dnoflip` (the SequenceEqual call at line 87) to get the "noflip" answer. Lines 93 and 94: the event's difficulty (+0x18) must equal the track's (+0x59).

Line 104: the end search calls `0x21597B0` (`disco_end_search_21597B0.asm`) for the next mix event of the same difficulty. Line 157: the found text must start with `drums`, and line 160: its length must be exactly 6, or the search goes on. So a longer text such as `drums0dnoflip` does not end a span. Line 184: with no end event, the end tick is the last note's tick plus 2.

Lines 211 and 213: only note types 0xE (red) and 0xF (yellow) are touched. Lines 218 to 220: when the start was not noflip, set 0x80 (Disco) and clear 0x40. Lines 222 to 224: when it was noflip, set 0x40 (DiscoNoFlip) only if 0x80 is not already set. Line 246: return.

Plain consequence: the same as 6142. A `drums0dnoflip` inside an open `drums0d` span changes nothing, and flip goes on through it.

Not read: which string-literal slots hold `dnoflip` and `drums` (the slice length 7 and the compare shape imply them; the literal `dnoflip` is in `global-metadata.dat`). The range search it calls at line 192 is read in `tick_range_search_607830.md`.

An uncalled copy: build 6161 also holds a near copy of this function at `0x2159060` (body `0x215915A` to `0x2159563`). Its only caller, `0x2157940`, has no caller of its own (a scan of the code for direct calls and `lea` references found none), and the per-track step `0x21550B0` calls the real path `0x2156C90` for Drums (6) and Pro Drums (9). The copy compares a 6th-character `d`, a 5-character slice against the literal `drums_striker_cover_blue`, and edits only note types 0x60 and 0x2E, which the note-type enum (0 to 18) does not hold. So it changes no disco play. Build 6142 has no such copy that a scan for the same instructions found; the code at `0x214D1E0` there is a 40-byte unrelated function. Read 2026-12-14, session 2a1bdb5f.
