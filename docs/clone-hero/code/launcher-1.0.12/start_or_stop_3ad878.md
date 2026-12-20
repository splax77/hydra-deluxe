# start_or_stop_3ad878 (launcher 1.0.12, closure at 0x8d8438)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

The builder of the ValueListenableBuilder that play_button_install_3ad75c sets on GameProcessManager.f15, the map of running game processes. Its context's first variable (0x8d8456) is the install play_button_install_3ad75c chose.

Plain version: when that install's id (+0x7, 0x8d8477) is not a running process, it builds the start button for that install (_buildStartButtonOrLb, 0x8d84c5); otherwise the stop button (0x8d84ab).
