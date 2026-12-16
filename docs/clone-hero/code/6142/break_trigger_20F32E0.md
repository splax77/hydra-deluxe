# break_trigger_20F32E0: when the engine starts and ends a break (build 6142)

Listing: `break_trigger_20F32E0.asm` beside this file, made 2026-12-16 (session 7da1a307) with Visual Studio's `dumpbin /DISASM:NOBYTES`.

Plain version: the engine walks the break list in order. It shows the countdown once the song clock reaches the break's start, and moves to the next break just before the next note's window opens.

The method belongs to the engine class #8288. Lines 15 to 17 leave at once while the clock at +0x100 is below 0. Lines 18 to 29 take the break at the saved index +0x178 from the list at +0x210, and store it at +0x158. Lines 35 to 37 leave while the break's start (+0x10) is after the clock.

Lines 40 to 53 work out the hide time: the break's end (`0x2175A00`, the start plus the length) minus the double at +0x30, the back half of the hit window, then the next lower double (`0xF96990`).

The byte at +0x154 says a break is showing. When it is set and the clock has reached the hide time, lines 58 to 68 clear it, call the player's interface slot 8 and step the index. When it is clear, lines 75 to 103 set it and call the player's interface slot 6 with the break. For a local player that slot is `BasePlayer` `0x2084D0` (`dump.cs` line 48800), which tail-calls `0x195100` (explained in `countdown_update_196610.md`) on `BasePlayer.countdown`.

The one call found in a whole-DLL disassembly is at 0x20F55FB, in slot 9 of #8288.
