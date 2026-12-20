# enabled_installs_39827c (launcher 1.0.12, GameInstallManager.get:enabledInstalls, 0x8c2e3c)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

Plain version: it returns GameInstallNotifiers.f15's value (0x8c2e3c to 0x8c2e44), so that notifier is the enabled installs list. The getter installList (0x822894) returns 7's value instead, the full list.
