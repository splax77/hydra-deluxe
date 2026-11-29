# gm_player_slots_B5220.asm (build 6142, RVA `0xB5220`)

Made 2026-11-26, session 80607634, with `py `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) --dll "C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll" 0xB5220 0xA40` (581 lines). It is `GameManager`'s private void ʳʷʺʼʺʲˁʳʻʼʾ() (`dump.cs` lines 25565 and 25566). Our name: the player-slot builder. The listing is the same, line for line, as `docs/audit/note-shuffle/step0/open34/gamemanager_b5220.asm`, which the Note Shuffle work made on 2026-10-09; this copy lives here so the reference can cite it.

It makes three arrays of four slots each, then fills a slot only for a slot of `GlobalVariables.playerList` that holds a player. A slot it does not fill stays null.

- Lines 127 to 133: `GameManager.playerObjects` (+0x58) becomes a new `BasePlayer[4]`.
- Lines 134 to 140: the field at +0x168 becomes a new array of four of class #8288 (`dump.cs` line 25351 types the field; line 529952 is the class). That class is the type of `BasePlayer.engine` (+0x120, `dump.cs` line 48770), so it is the array of the players' engines.
- Lines 154 to 160: the field at +0x60 becomes a new `GameObject[4]` (`dump.cs` line 25301).
- Line 161 sets edi, the slot number, to 0. Lines 467 to 469 add one and loop back to line 163 while it is below 4.

The slot test, lines 163 to 205. Lines 163 to 177 read slot edi of `GlobalVariables.playerList` (`GlobalVariables.instance`, statics +0x8, then its +0x38; `dump.cs` lines 55807 and 55829). That array's elements are class #1435, the player-slot object (`dump.cs` line 73337). Two tests can skip the slot by jumping to line 467:

- Lines 180 to 184 call #1435's test `0x337540`. Read with chdis for this note (no listing kept): it returns true when the slot's Rewired `Player` (+0x18) is not null, and otherwise returns the byte at +0xB1 of the slot's profile (+0x10, class #451), or false when there is no profile. IN-64 reads that byte as the remote-player test. So a slot with no Rewired player and no remote profile is skipped.
- Lines 185 to 205: when the game is connected online (`CHNetManager`'s test `0x145FE0`, IN-98) and the setting at statics +0x270 of class #193 reads true, call #1435's `0x337720`, which returns that same +0xB1 byte (IN-64). When it is true the slot is skipped. The setting at +0x270 is the one the settings loader names "only_show_local_players" (`settings_load_374D50.asm` lines 2245 to 2255). So online, with that setting on, a remote player gets no slot.

Filling a slot, lines 206 to 302:

- Lines 206 to 226: `GameManager` `0xBA790` gives a resource name for the slot's player; Unity's Resources.Load loads it as a GameObject, it is switched off, and Unity's Instantiate copies it into r15.
- Lines 228 to 237: store that copy in +0x60[edi] (line 233 is the store, line 237 the runtime's write barrier).
- Lines 240 to 262: take its `BasePlayer` component into r14, store the slot object in its +0x88 and in the `TrackFadeManager` component's +0x20, and switch the copy on.
- Lines 263 to 267: a virtual call on the `BasePlayer` with the slot number; what it does was not read.
- Lines 268 to 286: read `BasePlayer.engine` (+0x120, line 271), check its type against the array's (lines 272 to 279; a null engine skips the check) and store it in +0x168[edi] (line 283).
- Lines 287 to 302: store the `BasePlayer` in `playerObjects[edi]` (line 299), after the same type check.

The rest of the loop body, from line 303, sets up the player further and was not read for this note.
