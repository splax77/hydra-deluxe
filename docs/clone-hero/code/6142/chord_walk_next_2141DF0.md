# chord_walk_next_2141DF0.asm (build 6142, RVA 0x2141DF0)

Made 2026-11-27 with `py -m tools.ch_mcp.chdis 2141DF0 0xBF` (the tool is removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (59 lines). Starts at the method's first instruction. The method is the step of the chord walk that `chord_walk_get_214B9C0.asm` starts; the listings that call it annotate it as a method of a class nested in the note class #8597. It takes the walk's record in rcx: +0x0 the start note, +0x8 the current note, +0x10 the state.

Plain words: each call moves the current note one step and returns true, or returns false when the walk is over. It first follows the notes after the start along their +0x18 field, then goes back to the start and follows the notes before it along their +0x10 field, then gives the start note itself last. So the start note is the walk's last member, not its first.

- Lines 4 to 8: read the state. State 0 jumps to line 13, state 1 to line 33. Any other state returns false (lines 9 to 12).
- Lines 13 to 27, state 0: when the current note's +0x18 is not null (lines 16 and 17), that note becomes the current note (lines 20 to 22) and the step returns true (line 24).
- Lines 28 to 32: when +0x18 is null, the current note goes back to the start note, the state becomes 1 (line 31), and the code runs on into the state 1 part.
- Lines 33 to 47, state 1: the same along +0x10. When the current note's +0x10 is not null (lines 36 and 37), that note becomes the current note (lines 40 to 42) and the step returns true (line 44).
- Lines 48 to 57: when +0x10 is null, the current note goes back to the start note, the state becomes 2 (line 51), and the step returns true when the start note is not null (lines 53 and 54). That call yields the start note.
- The next call finds state 2 and returns false at lines 9 to 12.
- Line 58: the null-reference exit. Lines 23, 32, 43 and 52 call the garbage collector's write barrier after each store.
