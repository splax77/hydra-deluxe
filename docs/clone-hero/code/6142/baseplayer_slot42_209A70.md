# BasePlayer slot 42, RVA 0x209A70

Listing: `baseplayer_slot42_209A70.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) on the June `GameAssembly.dll`. The first instruction is the function start. dump.cs line 48881 gives `RVA: 0x209A70` and `Slot: 42` for this virtual method of `BasePlayer` (TypeDefIndex 901, class header at dump.cs line 48717). Its one argument is a record of class #13534 (dump.cs line 810946). The player object is in `rcx` and the record in `rdx`, kept in `rsi`. The player's engine is at player +0x120.

This method turns Star Power on or off outside any hit. It copies values from the record onto the engine, and before that it starts or ends Star Power so the engine's state matches the record's meter. What calls it, and when, was not found.

- Lines 7 to 11: return at once (through the null-check error at line 114) when the record or the engine is missing.
- Lines 12 to 24: when the record's field +0x20 is below the engine's +0x88, call a virtual method of the engine (offset 0x278) with the inverse of `isActiveAndEnabled`. Not read further.
- Lines 28 to 36: when Star Power is off (engine +0x42 is 0) and the record's value at +0x18 is below the engine's meter at +0x68, call the engine's virtual slot at offset 0x218. That is slot 14, the activation `0x20F5640` (SP-19 on page 5).
- Lines 40 to 47: when Star Power is on and the record's value at +0x18 is 0 or less, call the engine's virtual slot at offset 0x2A8. That is slot 23, the deactivation `0x20F5490` (SP-25 on page 5).
- Lines 51 to 72: copy the record's fields onto the engine: +0x20 to +0x88, +0x14 to +0x94, +0x28 to +0xA4, the byte +0x2C to +0xA8, and +0x18 to the meter at +0x68.
- Lines 76 to 103: set a player byte at +0x111 from engine +0x88 above 0, update the combo colour, and set the Star Power bar's fill (the `SPBar` call at line 103, the same setter as `spbar_set_fill_14D0D0.asm`).
- Lines 104 to 113: tail call through the engine's virtual offset 0x1D8.

Who runs it. dump.cs line 37523 shows `BaseGuitarPlayer` overriding slot 42. `DrumsPlayer` (dump.cs line 10041) has no override, and no other class in dump.cs names the method, so a drums player runs this base version.
