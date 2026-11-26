# Probe miss fixes, and getting ready for the pathed run

Plan for task RTA-PF-PLAN, written 2026-11-26 on branch `claude/rt-probe-plan`, cut from main `fe2d40e35`. Nothing here starts without the user's yes, and no live step runs without its own yes.

## The plain version

The activation 11 probe of 2026-11-26 missed 25 notes. The probe session traced them to three causes. This plan fixes the two that can be fixed from what the code and the user's words already settle, parks the third on one question, and lists the steps that get a fresh path and schedule ready.

1. **The retime stall (PF1).** After each Star Power end read, Python sends the kit agent every press it has not yet reported, and the agent rebuilds all of them. The fix sends only the presses that read changed. The agent already holds the rest.
2. **The wrong instrument (PF2).** `ch_start` prints a note when song.ini says the chart is Pro Drums and the player is not, then launches anyway. The fix refuses the launch instead, the way the menu route already refuses a wrong instrument.
3. **The press with no room (PF3).** The schedule wrote chord 1770 at its window's back edge. How much room a press needs is a game question no code answers, so PF3 waits on Stop ST1.
4. **The reference pages (PF4).** The facts the probe session found go on their Clone Hero pages, each read again from its listing first.

Then "Preparing the pathed run" builds the path and schedule fresh, checks them, and names four live steps. One thing must be said plainly: main's schedule for this path holds 243 refusals, and the player refuses to start a schedule that holds one (P21, P17). No task in this plan or the three run-tool plans removes those refusals. So the full pathed run stays blocked after every fix here lands. That is Stop ST5.

## What the handoff checker said

`py -I tools/check_handoff.py` ran on both handoffs the user named. The probe handoff: 45 rows, 26 ok, 0 missing, 2 not on main (the throwaway probe commit and the draft probe plan, both meant to stay off main), 7 not pushed, 10 manual. The run-tool handoff reported no missing row in the part of its output that was read; its tail matched. Neither handoff is cited as a source below. Every fact this plan stands on is in the Premise map with the file it was read from, or is marked `unchecked`.

## Owner map

The scout's map (task RTA-PF-OWNERS, main at `fe2d40e`), copied unchanged in substance; the cells are trimmed to the owner and its words. The checks made against the code are in the Premise map.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: How far does a chord's hit window reach on each side of its time? | `ChordTimes::sides_ms` (`src/core/note_window.h:65-73`) | "Built once from the song by chord_times, so every reader sees the same list." | `split` (the tool's second list; S1 step 2 of the schedule plan merges it) |
| O2: Is a judge time exactly on a window edge inside the window? | `first_judge_ms` and `last_judge_ms` (`tools/replay_schedule.cpp:324-325`); the agent's `inWindow` (`tools/ch_mcp/agent/press_schedule.ts:305`) | "TM-27: a judge time equal to either edge is inside." | `split` (C++ and TS, no engine owner) |
| O3: When a press is written on a frame, at what song time does the game judge it? | `JUDGE_FRAMES` (`tools/ch_mcp/agent/press_schedule.ts:227`) | "A press written on a frame is judged this many frame steps after the clock read on that frame" | `found` |
| O4: Which frame does an entry go down on? | `PressSchedule.step` (`tools/ch_mcp/agent/press_schedule.ts:841-868`) | "An entry goes down on the frame whose prediction is nearest its at_ms among the frames inside its band and its window" | `found` |
| O5: How much room must a press have for the game to judge it inside? | none; `press_room_ms` (`tools/replay_schedule.cpp:177`) only measures it | no comment | `none` (searched `src`, `tools`, `docs/clone-hero`, `docs/agents` for `min_room`, `minimum room`, `least room`, `room_floor`, `kMinRoom`) |
| O6: Where does the late-press chain pick a moved press's aim? | `chain_judge_times` (`tools/replay_schedule.cpp:477-500`), `span_judge_times` (`:502-529`) | "the largest room that fits is found by halving" | `found` |
| O7: Which presses may be moved, and why does a Star Power end on a chord refuse the move? | `early_move_refusal` (`tools/replay_schedule.cpp:531-548`); the engine's `paid_by_sp_walk` (`src/core/backend_value.h:28`) | "a Star Power end is on its chord" (no reason given) | `split` |
| O8: After a Star Power end read, which entries change? | `retime_from_end` (`tools/ch_probe/experiments/play_chart.py:488-570`) | "every press the schedule times from the end read after chord `read_after` ... moved by how far its own end moved" | `found` |
| O9: What does Python send, and what does the agent do with it? | `retime_message` (`tools/ch_mcp/kit_tools.py:877`), `retimePlay` (`tools/ch_mcp/agent/kit.ts:1327-1337`), `PressSchedule.retime` (`tools/ch_mcp/agent/press_schedule.ts:923-964`) | "every entry not yet reported" | `found` |
| O10: What does the agent already hold that a retime need not resend? | the agent's `slots` map and `retimedReads` set (`tools/ch_mcp/agent/press_schedule.ts`) | "The reads whose retime has arrived, by read_after chord." | `found` |
| O11: How long may the retime take before the game's frame suffers? | none | the nearest text covers the frame-clock send only: "so the game's frame never waits on a send of the whole log" | `none` |
| O12: How does ch_start learn the chart is Pro Drums? | `game_files.song_ini_pro_drums` (`tools/ch_mcp/game_files.py:390`); the parser's `midi_drum_chart_flags` (`src/parse/song.cpp:902`) | "Whether song.ini says `pro_drums = True`." | `split` |
| O13: What does ch_start do when the player's instrument differs from the chart? | `bot_run.start_run` (`tools/ch_mcp/bot_run.py:889-892`); on the menu route `player_screen_refusal` (`tools/ch_mcp/menu_tools.py:155-178`) refuses | "note: song.ini says pro_drums = True but the player is {player}" | `found` |
| O14: What does plain Drums do to the notes? | game facts NL-61 to NL-66 | NL-61: "when the instrument is not 9 (Pro Drums) the builder runs the cymbal fold and then the dynamics clear." | `found` as game fact; no tool code |

## Tasks

Each task says which run-tool task must merge first because it owns the same file. The full order is under "Wave order".

### PF1: a retime carries only the presses the end read changed

Uses rows O8, O9, O10. Uses the unchecked premises P9 and P10 by name.

Owns `tools/ch_probe/experiments/play_chart.py`, `tools/ch_mcp/kit_tools.py`, `tools/ch_mcp/agent/kit.ts`, `tools/ch_mcp/agent/press_schedule.ts`, `tools/ch_mcp/tests/test_press_schedule.py`, `tools/ch_probe/tests/test_play_chart.py`, `tools/ch_mcp/tests/test_kit_tools.py`.

Blocked by PL1 (`kit_tools.py`, `play_chart.py`), PL5 and PB1 (`play_chart.py`), PL4 (`press_schedule.ts`) and PL3 (`test_press_schedule.py`). No other task owns `kit.ts`.

Today Python posts, after every end read, every entry it has not reported (P1, P2). The agent validates all of them, rebuilds every slot, rebuilds its queues, and then walks every slot again to add pads (P3, P4). `retime_from_end` changes only the presses timed from that read and passes the rest through (O8). The agent already holds every entry from the play message (O10). So the message can shrink to the changed presses without the agent losing anything.

1. Step 0, a read. The executor reads `retime_from_end` whole and writes down whether a read can remove a pending press or add a new one (P9). The message's new shape follows from that answer, in step 2. If a read can do something the three lists in step 2 cannot say, stop and report it.
2. `retime_message` carries three things: `read_after`; the entries the read changed or added; and the sequence numbers the read removed, if step 0 found any can be. Python builds the lists from `retime_from_end`'s result compared with what it held, and keeps posting one message after every end read, even an empty one, because the message's arrival is what clears `retime_missed` (P2, P5).
3. `PressSchedule.retime` applies that shape: a listed entry replaces its pending slot, a listed removal deletes its pending slot, and every pending slot not named stays exactly as it is, with its order. A listed entry that already fired, dropped or was skipped is ignored, as now. The head check and `retimedReads.add` stay.
4. `retimePlay` adds pads for the listed entries only.
5. The header comments in `press_schedule.ts`, `kit_tools.py` and `play_chart.py` that say "every entry not yet reported" are reworded to point at `retime_message` as the owner of the shape.

Acceptance criteria:
- F1-A. A `test_play_chart.py` test drives the real end-read path on a schedule with two reads and presses timed from each. The posted message for the first read holds exactly the presses whose `end_read_after` is that read's chord. It fails today, because the message holds every unreported press.
- F1-B. A `test_press_schedule.py` test gives the scheduler a schedule, then a retime naming one entry. Every other pending entry still fires at its own time, in its own order, and the named one fires at its new time. It fails if unnamed entries are removed (today's rule) or reordered.
- F1-C. The same test file: a retime with no entries still clears `retime_missed` for its read. It fails if an empty message is skipped.
- F1-D. If step 0 finds removals exist: a test where the read removes one press shows that press never fires and every unnamed press does.
- F1-E. A retime whose head check fails leaves every slot as it was. The existing test of that stays green; the reviewer names it.
- F1-F. The reviewer reads `retimePlay` and confirms no loop over all slots is left in it.
- F1-G. Live: LS-P1 below. The fix is not called proven until LS-P1 has run.

Stop conditions: step 0's stop above. If an existing test in the three test files depends on "a pending entry missing from the list is removed", stop and report the test; do not rewrite its meaning.

PF1 builds no time limit for a retime. No rule gives one (O11, Stop ST2).

### PF2: `ch_start` refuses a Pro Drums chart with a player that is not Pro Drums

Uses rows O12 (its song.ini owner only) and O13.

Owns `tools/ch_mcp/bot_run.py`, `tools/ch_mcp/tests/test_bot_run.py`. Blocked by nothing: no task in the three run-tool plans owns either file.

`start_run` already asks the question and prints a note (P6). The menu route already refuses a wrong instrument (O13). PF2 turns the note into a refusal, in the place `start_run` already makes its other refusals, before anything is backed up (P7).

1. Move the test at `bot_run.py:889-892` into a refusal function beside `human_refusal` and `song_speed_refusal`. It asks `game_files.song_ini_pro_drums` and compares the player's instrument with `PRO_DRUMS_INSTRUMENT`, exactly as the note does now. Its text names the song.ini key, the player given, and the player to pass.
2. `start_run` raises `LaunchFailed` with it, with the other two refusals.
3. The note's `env.out` line goes.

Acceptance criteria:
- F2-A. A `test_bot_run.py` test writes a song folder whose song.ini says `pro_drums = True` and calls `start_run` with `B.DEFAULT_PLAYER`. It raises `LaunchFailed`, the message holds `B.PRO_DRUMS_INSTRUMENT`, and the test's backup and launch stand-ins were never called. It fails today, because the run launches.
- F2-B. The same folder with the player `ProDrums,Expert` does not raise that refusal.
- F2-C. A folder with no `pro_drums` key and the default player does not raise it.

What the user sees: `ch_start` on a Pro Drums chart with the default player now replies with a refusal and starts no game. Before, it launched plain Drums and printed "note: song.ini says pro_drums = True but the player is Drums,Expert; pass --player ProDrums,<difficulty> to play pro drums". The user's request names this fix.

PF2 does not merge O12's split. A chart whose Pro marks are only in the track, with no song.ini key, is still not refused. That is Stop ST3.

### PF3: no press is written with less room than the game needs

Waits for: Stop ST1 (the user's answer to how much room a press needs). Uses rows O5, O6.

Owns `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp`. Blocked by S1 and SB1, which own the same three files.

Nothing is built until ST1 is answered, because the value is the user's (O5). What is fixed already is where the value goes. `chain_judge_times` accepts a time equal to a slot's back edge (P11), and the row's `room_ms` is `press_room_ms` (P12). Once the user gives the room, the executor applies it in the chain's own fit test, with the value in one named place and the user's words beside it, and a chain that cannot give every press that room is refused in the words the user chooses.

Acceptance criteria (written now, so the task has its checks when it starts):
- F3-A. On every corpus path's schedule, every press row's `room_ms` is at least the user's value, or its chord is refused. The test reads the value by name.
- F3-B. A schedule test builds, from a real chart, a late chain whose last chord's window closes right after the earlier press's latest judge time. Today that press has `room_ms` 0; after, it has the user's room or the chord is refused.
- F3-C. PR2 below counts the presses under the value on the fresh Hail The Sun schedule and reports them.

Stop condition: if ST1's answer is a rule in frame steps and not in ms, stop: the schedule holds no frame step (P13), and that needs its own row.

### PF4: the probe's Clone Hero facts go on their pages

Owns `docs/clone-hero/07-internals.md`, `docs/clone-hero/02-note-list.md` and `docs/agents/clone-hero-mcp.md`. Blocked by CF10 (`clone-hero-mcp.md`), PF1 and PF2 (so the page describes the code that is there).

1. The poll fold and the Pro Drums byte. The executor opens the three listings the probe session named (P14) and writes the block only from what the lines show: whether the input poll folds cymbal bits onto tom bits when the engine's byte at `+0x2F6` is 0, and whether that byte is set from instrument 9. IN-90 gets the result. A listing that does not show it leaves the block Unknown, with where it looked.
2. `clone-hero-mcp.md`, step 1 of "The shape of a live run": the sentence about the default player says `ch_start` refuses a Pro Drums chart with another player (PF2). The paragraph on the kit route says what a retime carries, pointing at `retime_message` (PF1).
3. After LS-P1 has run: its leaps after end reads go on `clone-hero-mcp.md` as a live result, with the run folder. Before LS-P1, nothing about the lock is written as fact (P10).

Acceptance criteria:
- F4-A. `py -I tools/ch_mcp/dump_facts.py --check` passes on the changed pages (the main session runs it; it reads the game's dumps).
- F4-B. The reviewer opens every listing line a new block cites and finds the instruction there.
- F4-C. No block states the Frida lock as a rule unless LS-P1's folder is cited beside it.

## Wave order

This is a copy of the order in `docs/superpowers/plans/2026-11-26-run-tool-schedule-fixes.md`, section "Other plans", with this plan's tasks added. The other plans are not edited. B1 is already on main, so SB1 and PB1 wait only on their task blockers (P15).

| Task | Files it owns | Blocked by |
|---|---|---|
| PF2 | `tools/ch_mcp/bot_run.py`, `tools/ch_mcp/tests/test_bot_run.py` | nothing |
| PF1 | `play_chart.py`, `kit_tools.py`, `kit.ts`, `press_schedule.ts`, `test_press_schedule.py`, `test_play_chart.py`, `test_kit_tools.py` | PL1, PL3, PL4, PL5, PB1 |
| PF3 | `tools/replay_schedule.cpp`, `tools/replay_schedule.h`, `tests/test_replay_schedule.cpp` | S1, SB1, and Stop ST1 |
| PF4 | `docs/clone-hero/07-internals.md`, `docs/clone-hero/02-note-list.md`, `docs/agents/clone-hero-mcp.md` | CF10, PF1, PF2; step 3 also waits for LS-P1 |

- Wave 1: E1, DOC1, PL1, PL3, PL4, CF1, CF2, CF7, CF9, CF11, **PF2**.
- Wave 2: R1, S1, PL5, CF3.
- Wave 3: CF0, PL2, SB1, PB1.
- Wave 4: CF4, CF5, **PF1**, **PF3** (only if ST1 is answered).
- Wave 5: CF6.
- Wave 6: CF8.
- Wave 7: CF10.
- Wave 8: **PF4**.

PL2 and CF6 own `tools/ch_mcp/game_tools.py`; no task here touches it. PF4 does not touch pages 03 or 05, which are DOC1's.

## Preparing the pathed run

These start when waves 1 to 4 are merged on main and the main session has built `hydra_replay` from that tip. The main session runs them; `hydra_replay` is not an agent's to run.

### PR1: build the path and the schedule fresh

The chart is `C:/Clone Hero/songs/synchotic/Sync Charts/Misc/HopH2O Discography Charts/Hail The Sun - Discography (2025)/notes.mid` (P21). The new files go in a new folder, `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\<date>\pathed-run-2`; the old folder is left as it is.

1. Step 0, a read: `usage()` in `tools/replay.cpp`, for which flags `dump` and `schedule` take (P16). The commands in steps 2 and 3 are written from the flag parser; if the usage text disagrees, the usage text wins and the difference is reported.
2. `hydra_replay dump --chart <notes.mid> --difficulty expert --prodrums 1 --bass2x 1 --speed 5000 --safe-paths --cap 4 --out <folder>\dump.json`. Check: the file's top level reads `chartmode` "Expert Pro Drums, 2x Bass", `speed_percent` 5000, `safe_paths` true and `sp_cap` 4, the values the old dump holds (P21). If any differs, stop and report both values; do not go on with a different path.
3. `hydra_replay schedule --chart <notes.mid> --path <folder>\dump.json --index 0` with the same setting flags and `--out <folder>\schedule.json`. Check: its `path_source` names the new dump and index 0.
4. `hydra_replay score` on the same path, to `<folder>\score.json`, for `ch_run_chart`.

### PR2: check the new schedule

One throwaway script in the session's scratch folder loads `schedule.json` and prints four counts. It decides nothing.

- Refusals: `len(refusals)` and the chords with `refused` true. The old file has 243 (P21). Any refusal means the full run cannot start (P17, ST5). Report the count and the first refused chord's time.
- Empty presses: press rows with an empty `gems` list. The old file has 12 (P21). After S1 this must be 0; S1's C2 is the test, this is the check on the real chart. Not 0 stops the preparation.
- Zero-room presses: press rows whose `room_ms` is 0. The old file has none; it has 230 under 1 ms (P21). Report both counts. If PF3 is built, every row must meet its value.
- `overage_points` and the length of `overage`, beside the old -23540 and 88 (P21), as SB1's D4 asks.

## The live steps

Every step needs the user's yes to its own go message, which shows the step's `Calls:` line as written here and names its unchecked rows (P18). No step needs the game window in front, and none walks the menus or the song list: each starts the song from its folder. Each step runs at most twice; a second failure stops the step and goes to the user with both run folders. Each ends with `ch_stop`, and its restore lines are checked.

The chart, speed and frame settings are the probe's: song speed 5000, frame multiplier 16 (P19, P20). The player is `ProDrums,Expert`.

### LS-P0: the game starts this chart on a Pro Drums player

Calls: `ch_start` (never tried), `ch_status` (seen: act11-probe live-1), `ch_state` (seen: act11-probe live-1), `ch_stop` (seen: act11-probe live-1)

`ch_start(song_folder, human=True, player="ProDrums,Expert", song_speed=5000, frame_multiplier=16)`. Uses P22: this plan's author did not open a run that started this chart on a Pro Drums player, so the call is marked never tried. Pass line: `ch_start` returns patched with the speed line reading 5000, and `ch_status` shows the hold as held. Fail line: any refusal or passed cap. The run also proves PF2 lets the right player through.

### LS-P1: a short Pro Drums kit run that measures the clock after each end read

Waits for: LS-P0's result folder, PF1, PF2, PR1, PR2.

Calls: `ch_start` (seen: LS-P0's passing run), `ch_run_chart` (never tried), `ch_play_status` (seen: act11-probe live-1), `ch_sp_watch_status` (seen: act11-probe live-1), `ch_stop` (seen: act11-probe live-1)

The schedule is PR1's, cut to the chords before its first refusal by a copy of the probe's cut script, which keeps the schedule's own presses and refuses if a refusal falls before the cut (P23). `ch_run_chart(song_folder, score_json, schedule_json, kit_player="System")`.

Pass line: `misses-<n>.csv` holds no `missed` row for a note before the cut, other than a skipped fill the path declines. Fail line: any other missed row; each is then traced to its cause before another run, as the user asked of the last probe.

Reported, not judged: for each end read in the press log, the largest clock step in `frame_clock-<n>.csv` in the frames after it, beside the run's median step; and every other step that large with no end read before it. This settles P10 (does the leap follow the retime, and does it shrink with PF1), and it is where the two unread items are looked at: the 62 ms step after chord 974 and the six smaller leaps that follow no end read. No size is called acceptable here (ST2).

### LS-P2: the activation 11 probe on Pro Drums

Waits for: LS-P1's result folder.

Calls: `ch_start` (seen: LS-P0's passing run), `ch_run_chart` (seen: LS-P1's passing run), `ch_play_status` (seen: act11-probe live-1), `ch_sp_watch_status` (seen: act11-probe live-1), `ch_sp_compare` (never tried), `ch_stop` (seen: act11-probe live-1)

The question is the user's: is the schedule's "a Star Power end is on its chord" refusal right, or the engine (O7, P24). The schedule under test comes from a throwaway build: main's tip after the fixes with that one refusal line taken out, on a scratch branch that is never merged, built by the main session. It is cut before its first remaining refusal, as in LS-P1. This step converts nothing and moves no engine value: it plays the engine's path and reads what the game did.

Pass line (the run is usable): no missed row before the cut other than a declined fill, so the activation in question started. Fail line: a miss before that activation, which makes the run say nothing about the question, as live-1 did.

Reported to the user, not decided: `ch_sp_compare`'s line for that activation and the one before it. Either the game paid the squeeze-in with the earlier kicks moved, as the engine's path says, or it did not. The refusal line on main is not touched by this plan either way (ST4).

## What changes that someone can see

1. `ch_start` refuses a Pro Drums chart launched with another player (PF2). Text before and after is under PF2.
2. A kit run's presses are the same; the `retime` message is smaller (PF1). The press log's columns do not change.
3. PF3, once unblocked, changes `room_ms` on some press rows or adds refusals. Its numbers come with ST1's answer.
4. Three reference pages gain facts (PF4).

## Stops

For the main session to put to the user. None is a rule this plan made up.

- **ST1 (row O5, blocks PF3).** How much room, in ms inside its hit window, must a press have for the game to judge it inside? No code or page answers it. What is known: chord 1770 was written at its back edge with `room_ms` 0 and was judged just past it; main's schedule for this path has 230 presses with under 1 ms of room (P21); TM-27 says the edge on notes with close neighbours is not proven (P25).
- **ST2 (row O11).** No rule says how long a retime may hold the game's frame. PF1 builds no limit. LS-P1 measures and reports. If the user wants a limit, it is theirs to set after seeing LS-P1's numbers.
- **ST3 (row O12, `split`).** `ch_start` reads only song.ini's key; Hydra's parser also raises the flag from tom markers in the track (P8). Merging them needs the parser's answer somewhere a Python tool can read it, and the map has no row for that. The plan needs that row before it can add the task. Until then PF2 refuses only on the song.ini key.
- **ST4 (row O7, `split`).** The refusal "a Star Power end is on its chord" has no reason in the code and no engine rule behind it that the scout found (P24). Whether it stays is the user's call after LS-P2. No task removes it.
- **ST5 (the full run).** The fresh schedule on main holds 243 refusals, and the player will not start a schedule with one (P21, P17). Nothing planned removes them. The full pathed run cannot start until the user decides what to do about them; PR2 reports the new count.
- **ST6 (row O2, `split`).** The window-edge rule lives in the C++ tool and the TS agent, with no engine owner to merge into. The schedule plan left the same rows for the same reason ("Rows this plan leaves", L-F2-002). Not merged here.

## Questions for the main session

1. The user's words about the probe ("i don't accept guesses. no more runs until you tell me the source of every miss." and "why is the schedule making up its own rules instead of calling the engine? is the engine correct currently?") reached this plan only through the brief. Session 3f8a839c has no card on this branch (P26). Write the card so the words have a home.

## Out of scope, for the user to approve

- The full pathed run itself. This plan only prepares it (ST5).
- Why the stall after chord 974 was twice its neighbours', and the six leaps after no end read. LS-P1 reports what it sees; a cause it does not show gets its own plan.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| A retime carries only the presses its read changed | PF1 step 2 | PF1 | F1-A |
| Presses a retime does not name stay, in order | PF1 step 3 | PF1 | F1-B |
| One message is posted after every end read, even an empty one, and it clears `retime_missed` | PF1 step 2 | PF1 | F1-C |
| A removed press never fires | PF1 step 2 | PF1 | F1-D (only if step 0 finds removals) |
| A bad retime changes nothing | PF1 step 3 | PF1 | F1-E |
| `retimePlay` no longer walks every slot | PF1 step 4 | PF1 | F1-F |
| PF1 is not called proven before a live run | PF1, F1-G | PF1 | LS-P1's result folder |
| PF1 builds no time limit | PF1, last line | PF1 | the reviewer reads the diff for a new number; ST2 |
| `ch_start` refuses a Pro Drums chart with another player, before any backup or launch | PF2 steps 1, 2 | PF2 | F2-A |
| The right player is not refused | PF2 | PF2 | F2-B, and LS-P0 |
| A chart with no key is not refused | PF2 | PF2 | F2-C |
| PF3 builds nothing before ST1 is answered | PF3 | PF3 | its `Waits for:` line |
| No press has less room than the user's value, or its chord is refused | PF3 | PF3 | F3-A, F3-B, F3-C |
| No page states the lock as fact before LS-P1 | PF4 step 3 | PF4 | F4-C |
| Each new block is written from its listing | PF4 step 1 | PF4 | F4-B |
| One task owns a file at a time | "Wave order" | every task | each row's "Blocked by" cell; the reviewer checks any two tasks naming one file are ordered |
| The fresh dump is the same path settings as the old one | PR1 step 2 | PR1 | its check line and its stop |
| The new schedule has no empty press | PR2 | PR2 | the count, which stops the preparation if not 0 |
| Refusals, zero-room presses and overage are reported, not judged | PR2 | PR2 | the four printed counts in the main session's report |
| No live step runs without its own yes, shown its call list | "The live steps" | LS-P0, LS-P1, LS-P2 | the go message; P18 |
| No step needs focus or walks the library | "The live steps" | LS-P0, LS-P1, LS-P2 | each `Calls:` line holds no key-route or menu-walk call |
| Each live step runs at most twice | "The live steps" | LS-P0, LS-P1, LS-P2 | the run folders; a third run is a breach |
| A miss in LS-P1 is traced before another run | LS-P1 fail line | LS-P1 | the main session's report names each row's cause |
| The on-end refusal is not changed on main | LS-P2, ST4 | LS-P2 | the scratch branch is never merged; `git branch --contains` on its tip |
| The full pathed run does not start while the schedule holds a refusal | ST5 | PR2 | PR2's refusal count; the player's own refusal (P17) |

## Premise map

Read in this plan's worktree at `fe2d40e35` unless a row says otherwise.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: `retime_message` holds every entry not yet reported. | code | `tools/ch_mcp/kit_tools.py:877-881` `every entry not yet reported, as retime_from_end left them` | checked 2026-11-26 |
| P2: Python posts a retime after every end read, even one that moves nothing, and its arrival clears `retime_missed`. | code | `tools/ch_probe/experiments/play_chart.py:1422-1442` `Every end read posts a retime of every entry not yet reported,` | checked 2026-11-26 |
| P3: `PressSchedule.retime` copies the slot map, removes every pending slot the list leaves out, and rebuilds each listed one. | code | `tools/ch_mcp/agent/press_schedule.ts:923-964` `if (s.state === "pending" && !listed.has(seq)) {` | checked 2026-11-26 |
| P4: `retimePlay` runs the retime and then adds pads for every slot, and the agent runs it through `settled`. | code | `tools/ch_mcp/agent/kit.ts:1327-1337` `for (const s of p.schedule.slots.values()) {`, `tools/ch_mcp/agent/kit.ts:1640` `return settled(() => retimePlay(m));` | checked 2026-11-26 |
| P5: The scheduler records which reads' retimes have arrived. | code | `tools/ch_mcp/agent/press_schedule.ts:962` `this.retimedReads.add(readAfter);` | checked 2026-11-26 |
| P6: `start_run` prints a note and goes on when song.ini says Pro Drums and the player is not. | code | `tools/ch_mcp/bot_run.py:889-892` `env.out(f"note: song.ini says pro_drums = True but the player is {player}; "` | checked 2026-11-26 |
| P7: `start_run` makes its refusals before anything is backed up, by raising `LaunchFailed`. | code | `tools/ch_mcp/bot_run.py:878-881` `raise LaunchFailed(refusal)` | checked 2026-11-26 |
| P8: `song_ini_pro_drums` reads only the song.ini key, and the parser also raises the flag from tom markers. | code | `tools/ch_mcp/game_files.py:390-392` `return read_song_ini(folder).get("pro_drums", "").lower() in ("true", "1")`, `src/parse/song.cpp:902-912` `flags.pro_marks = keys.pro_drums;` | checked 2026-11-26 |
| P9: An end read can change which presses exist, not only their times. | unchecked | `tools/ch_probe/experiments/play_chart.py:1435` `moved = retime_from_end(rest, part.index, row["end_read_ms"], chord_lanes)` is the call; the function's body (from line 488) was not read | PF1 (step 0) |
| P10: The retime runs on Frida's JS thread under the lock the game's per-frame hook also takes, so the frame waits. The code shows only that the retime runs through `Il2Cpp.perform` and the frame hook is an `Interceptor` `onLeave`; the lock is in Frida's own source, which is not in the repo. | unchecked | `tools/ch_mcp/agent/kit.ts:925-933` `return Il2Cpp.perform((): Outcome<T> => {`, `tools/ch_mcp/agent/kit.ts:1110-1112` `each(this.self as NativePointer);` | LS-P1; blocks nothing (PF1 is the approved fix and LS-P1 is its check) |
| P11: `chain_judge_times` accepts a time equal to a slot's back edge. | code | `tools/replay_schedule.cpp:487` `if (t > slots[m].to_ms) return false;` | checked 2026-11-26 |
| P12: `room_ms` is the window side less the aim's size, with no minimum. | code | `tools/replay_schedule.cpp:177` `double press_room_ms(double aim_ms, double side_ms) { return side_ms - std::abs(aim_ms); }` | checked 2026-11-26 |
| P13: The frame step is measured by the agent; the one count kept is `JUDGE_FRAMES`. | code | `tools/ch_mcp/agent/press_schedule.ts:227` `export const JUDGE_FRAMES = 2;` | checked 2026-11-26 |
| P14: The input poll folds cymbal bits onto tom bits on plain Drums, and the engine byte that decides it is the Pro Drums flag. The three listings were not opened. | unchecked | reported only by the probe session; `docs/clone-hero/README.md:19-26` `A claim nobody checked is Unknown, never a fact.` is the rule PF4 writes under | PF4 (step 1) |
| P15: The wave order and file owners of the three run-tool plans, and that B1 is on main. | code | `docs/superpowers/plans/2026-11-26-run-tool-schedule-fixes.md:246` `After B1: SB1 and PB1.`, `docs/superpowers/plans/2026-11-26-run-tool-schedule-fixes.md:18` `So the blocker "B1" below has happened` | checked 2026-11-26 |
| P16: `hydra_replay` takes `--chart`, `--out`, `--cap`, `--speed`, `--safe-paths`, `--path`, `--index`, `--prodrums`, `--bass2x` and `--difficulty`. Which of them `dump` and `schedule` each need, and the difficulty's spelling, were not read. | code | `tools/replay.cpp:867-888` `else if (k == "--safe-paths") a.safe_paths = true;` | checked 2026-11-26 for the flag names |
| P16b: The exact `dump` and `schedule` command lines that made the old files. | unchecked | `tools/replay.cpp:849` `if (argc < 2) { usage(); return 2; }` names the usage text, which was not read; the old run's log files hold only "wrote" lines | PR1 (step 0) |
| P17: The player refuses to start a schedule that holds a refusal. | code | `docs/agents/clone-hero-mcp.md:65` `It refuses to start when the file holds a refusal` | checked 2026-11-26 (the page; the Python check itself was not opened) |
| P18: Before a live run the go message shows the step's `Calls:` line and names its never-tried calls and unchecked rows. | code | `docs/agents/clone-hero-mcp.md:75` `Before the main session asks the user for a run` | checked 2026-11-26 |
| P19: The probe's launch armed song speed 5000. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\act11-probe\live-1\launch-20261126-151523.jsonl` `"speed": {"value": 5000, "state": "armed"` | checked 2026-11-26 |
| P20: The probe ran at frame rate 330, vsync off, frame multiplier 16. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\act11-probe\live-1\frame-settings.json` `"simulated_frame_multiplier_after": "16"` | checked 2026-11-26 |
| P21: The old pathed-run dump reads Expert Pro Drums, 2x Bass, speed 5000, safe paths, cap 4, and the old schedule holds 243 refusals, 12 presses with no gems, no press with `room_ms` 0, 230 under 1 ms, 88 overage rows and -23540 overage points, from path index 0 of that dump, for the chart path PR1 names. These were counted with a script over dump.json and schedule.json in the pathed-run folder, which is not a Read. | unchecked | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\act11-probe\cut_schedule.py` reads the same schedule keys (`refusals`, `presses`, `overage`) | PR2 (it recounts on the new file and prints the old counts beside them) |
| P22: A run has started this chart on a `ProDrums,Expert` player by the direct route. | unchecked | `docs/agents/clone-hero-mcp.md:53` `The default player is` names the argument; no run folder showing it was opened | LS-P0; blocks nothing (LS-P1 waits for LS-P0 by its own line) |
| P23: The probe's cut script keeps the schedule's own presses before a cut time and refuses if a refusal falls before it. | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\act11-probe\cut_schedule.py` `CUT_MS = 12000.0` | checked 2026-11-26 |
| P24: The schedule refuses to move a press whose chord holds a Star Power end, with no reason beside it; the engine's edge says a chord on the end is paid. | code | `tools/replay_schedule.cpp:542` `if (f.on_end) return who + "a Star Power end is on its chord";`, `src/core/backend_value.h:28` `inline bool paid_by_sp_walk(double offset_ms) { return offset_ms <= 0.0; }` | checked 2026-11-26 |
| P25: The window edge on notes with closer neighbours is not proven. | data | `TM-27` `Not proven: the lag itself` | checked 2026-11-26 |
| P26: The probe's miss trace holds 26 rows, 25 missed and 1 granted, none with the cymbal flag set; and session 3f8a839c has no card on this branch (a listing of `docs/sessions` for its id found none). | run | `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\act11-probe\live-1\misses-1.csv` `5043.805807124998,green,0x10,0,granted` | checked 2026-11-26 for the trace; the missing card is question 1 |
| P27: The song clock follows wall time when frames run long. | data | `TM-54` `each frame's clock step grows instead` | checked 2026-11-26 |
| P28: An entry with no frame inside its window is dropped, not sent. | code | `tools/ch_mcp/agent/press_schedule.ts:49` `left with no frame inside its window is not sent: it is dropped` | checked 2026-11-26 |
| P29: The probe's leaps were 33 and 62 ms, each end read was followed by one, and six smaller leaps follow no end read. The frame clock file was not opened. | unchecked | reported only by the probe session; `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-26\pathed-run\act11-probe\live-1\misses-1.csv` shows the misses at frames 13623 and 24524 only | LS-P1; blocks nothing |
