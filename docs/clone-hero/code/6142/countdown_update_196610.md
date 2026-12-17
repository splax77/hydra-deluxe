# countdown_update_196610: what the countdown draws each frame (build 6142)

Listings: `countdown_update_196610.asm`, `countdown_show_195100.asm`, `measure_lines_up_to_20DA350.asm` and `measure_lines_passed_20DC060.asm` beside this file, made 2026-12-16 (session 7da1a307) with Visual Studio's `dumpbin /DISASM:NOBYTES`.

Plain version: each frame it writes a number, sets how much of the ring is filled, pulses the ring's backing with the beat, and fades the whole thing out near the end.

**Gate.** Lines 13 to 17 do nothing unless the byte at +0xA8 is set. `0x195100` sets it (`countdown_show_195100.asm` line 55), turns the four graphics on, and stores the break at +0xA0.

**The number.** The time left is the break's end (`0x2175A00`) minus the engine clock (`0x20F6230`), lines 25 to 38. The byte at +0x94 picks the kind of number. `Countdown.Start` (RVA `0x1936B0`) fills that byte from the setting at static +0x128, which `settings_load_374D50.asm` line 2113 builds as "measure_countdown".

- Byte clear: the time left as text with the format literal at `0x3CBDFD0`, "F0" in `script.json`: whole seconds, rounded to the nearest (lines 40 to 44).
- Byte set: the break's +0x34 minus the timeline's +0x34 (lines 46 to 58). The first is the count of measure lines at or before the break's end (`measure_lines_up_to_20DA350.asm`, where line 23 stops on a line later than the time). The second goes up by one when the tick is past a measure line (`measure_lines_passed_20DC060.asm` lines 26 to 30). So the number is the measure lines still to cross, one on the break's end included.

**The ring.** Lines 72 to 80 set the fill image to 1 minus the share of the break that has passed.

**The pulse.** When `pulseOnBeat` (+0x60) is set, lines 81 to 137 tint the fill's backing image between its starting colour and `pulseColor` (+0x64) by how far the clock is through the current beat (`0x20DC130`, `beat_share_20DC130.asm`). Line 95 passes kind 1, so only measure lines (0) and strong beats (1) bound a beat; weak beats (2) are skipped by `line_at_or_before_20DA860.asm` and `line_from_20DB6F0.asm`.

**The fade.** Lines 138 to 141 skip the fade while more than 3.0 seconds are left (`0x30649F8`, a double). At 3.0 or less, lines 159 to 173 take the larger of 0 and the time left minus 2.0 (`0x3063F30`, a float; `0x1B51E20` is a plain maximum) as the opacity, and the rest of the method gives it to all four graphics. So it is solid at 3 seconds and gone at 2. Lines 174 to 192 also write the backing's colour (+0x40, the one the pulse tinted) as the colour at +0x74 times that opacity, and `countdown_ctor_196A90.asm` lines 3 to 6 set +0x74 to plain white. So once the fade starts the pulse's tint is overwritten each frame, and the pulse stops.
