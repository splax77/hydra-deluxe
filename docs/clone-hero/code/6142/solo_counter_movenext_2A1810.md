Listing: `solo_counter_movenext_2A1810.asm`, build 6142, made 2026-11-26 with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`), session 246b2b4c. Function: the MoveNext of the coroutine class #122 nested in `SoloCounter` (`dump.cs` lines 7961 to 7983), RVA `0x2A1810`, the whole method. rdi = the coroutine (its state at `+0x10`, the value it yields at `+0x18`); rbx = its `SoloCounter` (`+0x20`). The decompile does not hold this method.

Lines 18 to 29: pick a branch by the state. States 0 and 1 go to line 120, state 2 to line 100, state 3 to line 51 and state 4 to line 30.

Lines 120 to 140 (states 0 and 1, the wait for the end): when the done byte `+0x50` is set and the double at `+0x70` of the object at `+0x20` is at or past the double at `+0x48`, yield nothing and go to state 2. `0x2960B0` sets `+0x50` and stores its double at `+0x48` (`solo_counter_result_2960B0.md` line 4). What the object at `+0x20` is was not traced; it is read here as a clock.

Lines 141 to 175 (states 0 and 1, otherwise): while the byte `+0x51` is set, shrink the two floats at `+0x54` and `+0x58` by 0.03 each, stop at 1.0 and clear `+0x51`, and set the scale of the transform at `+0x30` from them. Then yield the wait at `+0x68`, the 0.032 s wait the constructor makes (`solo_counter_ctor_2962C0.md` line 3), and stay in state 1. So the box checks for the end about every 0.032 s.

Lines 100 to 119 (state 2, the message): set the text component at `+0x28` to the string at `+0x78`, the end message `0x2960B0` chose (`solo_counter_result_2960B0.md` lines 7 and 8). Yield the wait at `+0x70`, the 1.5 s wait (`solo_counter_ctor_2962C0.md` line 4), and go to state 3.

Lines 51 to 99 (state 3, the bonus): format the int at `+0x80`, the bonus `0x2960B0` stored (its line 101, zero on the Messy branch), with "{0}", and put it in place of "%points%" in slot 8 of the static text array (array offset 0x60; slot 8 is soloPointsText, `solo_counter_message_293CF0.md`). Set the text component at `+0x28` to it. Yield the 1.5 s wait at `+0x70` again and go to state 4.

Lines 30 to 50 (state 4, the end): switch off the component at `+0x38`, set the text at `+0x28` to the empty string and return false, which ends the coroutine.

Not read: which method starts this coroutine, and what the object at `+0x20` is.
