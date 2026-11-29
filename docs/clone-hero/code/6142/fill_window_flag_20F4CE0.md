# The fill-window flag walk, RVA 0x20F4CE0 (`#8288`, private, not virtual)

Listing: `fill_window_flag_20F4CE0.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) (cut at 0x120 bytes; the method ends at line 55). `dump.cs` lines 530200 and 530201 give a private method of the base engine #8288 at this address, with no arguments. Its body is the same walk that the base engine's slot 9, `0x20F5540`, runs inline (`docs/audit/drum-lanes/play/f20f5540_slot9_base_and_activate_sp.asm` lines 14 to 57). No caller of this method was looked for, so whether it runs in play is not known.

- Lines 12 to 19: load the window list at +0x1F8 (a `List` of #8323, built by `0x20D26A0`) and the saved index at +0x294; stop when the index reaches the list's count.
- Lines 20 to 22: at the top of each pass, copy +0xF0 into +0xF1.
- Lines 24 to 34: fetch the item at the index. When the tick at +0x108 is at or after the item's start tick (+0x20) and before its start plus its length in ticks (+0x28), set +0xF0 to 1 and return (lines 50 to 54).
- Lines 35, 36 and 46 to 48: otherwise, when +0xF0 is set, clear it, step the index and go round again.
- Lines 37 to 40 and 47 and 48: otherwise, when the tick is at or past the item's start, step the index and go round again; when it is before the start, save the index at +0x294 and return.

The window is the item's start tick up to, not including, its start plus its length. The index is saved only when the walk stops before an item, so the next call starts again at the first item not yet passed. Because +0xF1 is copied at the top of every pass, it holds the flag as it stood before the pass that ended the call. When a window ends and another item follows it in the list, the walk clears +0xF0 on one pass and copies the cleared value into +0xF1 on the next.
