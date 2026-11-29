# rewired_update_1F6E430: Rewired's own update, and where its input event is raised (build 6142)

Listing: `rewired_update_1F6E430.asm` beside this file, made 2026-11-26 (session 9da321d5) with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0x1F6E430 0x1000` (278 lines). The method is a scrambled internal static on `Rewired.ReInput` that takes the update loop type (`dump.cs` line 311268 gives this RVA). It is the one place that raises `ReInput`'s input source event: `ReInput.add_InputSourceUpdateEvent` (RVA `0x1F704D0`, IN-94) adds to the static event list at the statics' +0x110, and the only call of that list's `SafeAction.Invoke` (RVA `0x1E57B40`) with the +0x110 list is in this method.

Plain version: one Rewired update runs these steps in this order. The input event sits between the platform input read and the call that updates Rewired's own controllers and players.

- Lines 21 to 26: skip the whole update when the statics' byte at +0x38 is 0.
- Lines 39 to 52: count the update (+0xF0) and store the loop type (+0x48).
- Lines 133 to 139: raise the update-started event (the statics' +0x158 callback), when there is one.
- Lines 141 to 153: call the platform input manager (the statics' +0x8 object) through its virtual slot at +0x1C8 with the loop type; this is the step that reads the physical devices.
- Lines 154 to 167: when the statics' event list at +0x110 is not empty, call `SafeAction.Invoke` on it. This is `InputSourceUpdateEvent`.
- Lines 168 to 179: call `0x1EEB1F0` on the statics' +0x18 object with the loop type (`rewired_manager_update_1EEB1F0.md`).
- Lines 180 to 194: raise the update-ended event (+0x160), when there is one.

What it does not show: what `0x1EEB1F0` and its callees write into the stored button flags, so whether a press set in the event is turned into a stored flag in the same update was not read.
