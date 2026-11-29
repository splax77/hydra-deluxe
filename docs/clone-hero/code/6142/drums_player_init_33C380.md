# drums_player_init_33C380: where the drums player sets its pad-read mode byte (build 6142)

Listing: `drums_player_init_33C380.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x33C380 0x80` (17 lines). The method is `DrumsPlayer`'s override of `BasePlayer` slot 45 (`dump.cs` line 10149, RVA `0x33C380`; the base method is `0x209C70`, `dump.cs` line 48927).

Plain version: it runs the base player's version of the method, then asks the player slot (`slot_mode_test_337920.md`) and stores the answer in the byte at +0x218 (`dump.cs` line 10044 declares that field). That byte is the only store to +0x218 in the whole of DrumsPlayer's code (0x33A000 to 0x33D400, a scan for `+ 0x218` writes found this one).

- Lines 4 and 5: call the base method with the player.
- Lines 6 to 9: load the slot at +0x88 (a null slot goes to the null-reference stop at line 14) and call the slot test `0x337920`.
- Line 10: store the answer at +0x218.

What it does not show: when `BasePlayer` slot 45 runs (it is a per-player setup method; its caller was not read), so whether the byte can change during a song is not shown by this listing, only that this is the one writer.
