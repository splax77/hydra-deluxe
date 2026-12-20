# start_button_press_3adf5c (launcher 1.0.12, closure at 0x8d8b1c in _NavRailState._buildStartButton)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

The start button's press handler. _buildStartButton makes it only when its install argument is not null, and captures that install. Plain version: a press calls GameProcessManager.playGameInstall with the GameProcessManager (_NavRailState field +0x47) and the captured install (0x8d8b45). The install reaches _buildStartButton from start_or_stop_3ad878 through _buildStartButtonOrLb.
