# player_inputs_pick_1167F90: which of the drums player's three input methods fills the inputs record (build 6142)

Listing: `player_inputs_pick_1167F90.asm` beside this file, made 2026-11-26 (session 7903d0ec) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1167F90 0xE0` (58 lines). The method is `BasePlayer<TInputs>`'s public method of interface slot 0, instantiated for the drums inputs record (`dump.cs` lines 53229 to 53241 give this RVA for the instance over the drums inputs record, #8663). `BasePlayer<TInputs>` (TypeDefIndex 996, `dump.cs` line 53175) implements the interface #8352 (`dump.cs` line 534595), whose one method takes a song time and a `ref` to the inputs record. The drums input update `0x100DE20` calls that interface method on the object at engine +0x2B0 with the engine clock (`drums_input_update_100DE20.asm` lines 14, 20 and 46 to 49).

Plain version: this method looks at the player's slot and its profile, and from three tests picks one of the drums player's three input methods. Only one of the three asks Rewired which pads are down. It then keeps a copy of the record it filled.

Lines of the listing (the player is in `rbx`, the record pointer in `rdi`, the time in `xmm6`):

- Lines 6 to 18: load the slot (+0x88) and its profile (+0x10), and call `0x210BF30` on the profile's +0x48. That method returns whether the object's count at +0x10 is above 0. When it is, jump to line 41.
- Lines 19 to 25: call `0x337720` on the slot, which returns the profile's byte at +0xB1 (the remote test, IN-64). When it is set, jump to line 41.
- Lines 26 to 28: call `0x13F8E0` on the slot, which returns whether the profile's +0xE0 is not null.
- Lines 29 to 37: when that is false, call the virtual method at +0x488 with the time and the record: slot 53, which `DrumsPlayer` overrides with `0x33A880` (`dump.cs` line 10158).
- Lines 38 to 40: when it is true, call +0x478: slot 52, `DrumsPlayer`'s `0x33B7F0` (`dump.cs` line 10146).
- Lines 41 to 46: the two jumps above land here and call +0x468: slot 51, `DrumsPlayer`'s `0x33B520` (`dump.cs` line 10074).
- Lines 47 to 51: copy the filled record's 12 bytes (a qword and a dword) to the player's +0x208 and +0x210.

The slot offsets follow the convention the other listings use: a class's virtual slot n sits at 0x138 + 16 x n (`base_frame_update_20F4550.md` reads slot 9 at 0x1C8 the same way).

What the three methods read, from their calls. `0x33A880` calls Rewired's Player GetButtonDown and GetButton on the slot's Rewired player (`drums_input_source.asm`). `0x33B520` calls the note class's getters, among them the ghost getter `0x214B6C0` and the accent getter `0x214BE10`, and no Rewired method. `0x33B7F0` reads items of a generic List and no Rewired method. Both were read only as far as their call lists (`tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) over 0x2D0 bytes from each start); what each one is for was not traced.

The other implementer of the interface. Class #8300, generic over an engine type and an inputs type (`dump.cs` line 531517), implements the same interface; its drums instance is `0xFEBAA0` (`cached_inputs_FEBAA0.md`). Which of the two objects sits at engine +0x2B0 in a run was not read from the code.
