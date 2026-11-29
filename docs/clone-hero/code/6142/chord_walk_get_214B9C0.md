# chord_walk_get_214B9C0.asm (build 6142, RVA `0x214B9C0`)

Made 2026-11-27 with `py -m tools.ch_mcp.chdis 214B9C0 0x42` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (17 lines). Starts at the method's first instruction. The method belongs to the note class #8597 (dump.cs line 548368, the class `tools/ch_mcp/miss_trace.json` names as `note_class`), and the code that calls it passes the note in rdx and a small record on the stack in rcx.

Plain words: start a walk over the notes of one chord. The method fills a three-field record and hands it back. The record is what the walk step `chord_walk_next_2141DF0.asm` moves along.

- Lines 3 and 5: the record's +0x8 and +0x10 are zeroed.
- Line 6: its +0x0 takes the note (rdx). So +0x0 is the start note.
- Lines 8 to 10: +0x8 is set to the start note too. So +0x8 is the current note. Lines 7 and 11 call the garbage collector's write barrier after each store.
- Line 13: the dword at +0x10 is set to 0. It is the walk's state, which the step reads first.
- Line 12: the record is returned in rax.

The note class's +0x10 and +0x18 fields, which the step follows, are fields of the same class (dump.cs line 548368 onward, outside the repo, at C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs). The note builder fills them (`note_build_20D4BE0.asm` lines 270 to 287, page 5's SP-54).

Readers: the base hit (`docs/audit/drum-lanes/play/f20f63f0_base_hit.asm` line 40), the base update's chord walk (`docs/audit/drum-lanes/play/f20f5810_base_update.asm` line 165) and the phrase strip (`sp_phrase_strip_20F5D90.asm` lines 79 to 99).
