# load_installs_2e4d04 (launcher 1.0.12, GameInstallManager._loadInstalls, 0x80f8c4)

Listing: copied on 2026-12-20 (session 3be0cc46) from the asm output of AOTopsy v2.0.0, run on the Clone Hero Launcher 1.0.12+28 `data\app.so` (Dart 3.11, x64); `code/README.md`, "The launcher", says how. The listing does not name object pool strings; each string named below is the pool entry AOTopsy's string_refs.jsonl gives for that address.

Plain version: it reads game_installs.json, builds the install list, and fills the notifiers. For the default install (0x8101d2 to 0x8102ad): it reads the file's defaultInstallId (pool string at 0x8101e7). When that is present and not null, it takes the installs whose id equals it (default_id_match_2f22d4), and when there is one, sets the default install slot to the first (0x810297, 0x8102ad). No match leaves the slot as it was. Then (from 0x8102b2) it sets the enabled installs list to the installs nabled_filter_2f22c0 keeps, in the list's order.
