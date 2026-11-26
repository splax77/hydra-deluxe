# F5-branch: what the player decides while the game runs, branch's own change

Task RTA-F5-branch, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, agent a6389414af32e776b. Ref: branch a1f07c97, its own change only (`git diff f70b623ac...a1f07c97 -- tools/ch_probe`: `play_chart.py` +134 and `test_play_chart.py` +137). The branch does not touch `press_schedule.ts` or the kit tools, so I read those at a1f07c97 only as the receiving side. Every claim is "by reading" unless it says otherwise; I ran nothing. Line numbers are in a1f07c97's files.

What the branch changes in the player, in one paragraph. It reads two new keys from each press entry. `judge_after_ms` is a floor: the press must be judged strictly after it, so the player cuts every band it rebuilds from the read (`_floored`, `_after_floor`, `_plain_at`, and edits to `_ending_at`, `moved_band` and the fallback branches of `retime_from_end`). `conversion_from: "plan"` says the file's conversion is taken around the planned ends, so `own_end_now_ms` picks its base (`_conversion_base`) by that word. A file without the key keeps the old stored-ends base.

## Candidates

### F5-branch-01 (branch, K2): the floor rule has a file home and a player home, and they answer differently when the read moves the band

Homes.
- File home: `tools/replay_schedule.cpp` `floored_band` (449-452), the chord-wide floor loop (1380-1460, comment 1380: "One floor for the whole chord, the latest any of its timed presses must wait for"), and the refusal at 1442-1447 ("must be judged after ... ms, ... but one of its groups' band ends at ..."). The floor is `same_pad_floor` (424-447), the latest time an earlier chord's press on one of its pads "may be judged" (the earlier press's `to_ms`, read from the planned sends).
- Player home: `play_chart.py` `_floored` (605-614, "its start moves up to the floor, strict there, when the floor is at or past it (floored_band in tools/replay_schedule.cpp). None when that leaves no judge time"), `_after_floor` (617-627), `_plain_at` (630-641), `_ending_at` (645-664), `moved_band` (667-690) and `retime_from_end` (564-582).
- The player does not recompute the floor. It reads the plan's `judge_after_ms` (load 375) and reapplies that one number to a band it rebuilds from the live read.

Table (inputs: the floor F and a band the player rebuilds; the file's own rows are in the first block).

| Input | File (C++) | Player | Same? |
|---|---|---|---|
| F < band start | band unchanged (451) | `_floored` returns band (609-610) | yes |
| F == band start, or inside the band | start moves to F, strict (451) | `end_band(F, to, True)` (614) | yes |
| F == band end, band not strict (edge) | strict start F is not below the end, so empty (454), chord refused (1442-1447), no press written | `floor >= band["to_ms"]` gives None (612), then `_after_floor`: plays strictly after F to the window's back edge, aimed at F, `no_frame_in_band` True | SPLIT: file refuses, player plays |
| F > band end | empty, refused | same as above | SPLIT, same line |
| F at or past the window's back edge, reached by `_after_floor` | cannot be written: a floored band that empty is refused first (1442) | raises ValueError "must be judged after ..." (623-625), called mid-run from retime_from_end at 1066 and 1435, neither wrapped | no file row; a hand-edited file or a hole gives a run-time raise |
| F at or past the window's back edge, reached by the strict-band branch of `moved_band` (own end now at or past the back edge) | n/a | builds `end_band(F, window_to, True)`, which is empty when F >= window_to, with no raise (679-685) | SPLIT inside the player: same input, `_after_floor` raises, this branch does not |
| `judge_after_ms` None (older file, or a press with no link or band: C++ sets it only where `banded && link`, 1456) | no floor | no floor everywhere (609, 637, 659, 683) | yes |

Two edges where the file's own floor and the player's rebuilt band can disagree, from how the floor is worked out:
- The floor is chosen against the planned band (`same_pad_floor(pad_chords, i, band, pads)` at 1392 and 1407, which skips an earlier press that ends before the planned band's start, 442). A late gem's planned band starts at its planned own end. The player's rebuilt band starts at the own end the read gives (`moved_band` 687). When the read puts that end earlier than planned, the rebuilt band can start before an earlier chord's press that the plan left out of the floor. The file carries no floor for that case and the player does not look for one.
- The earlier chord's "may be judged until" time (`s.to_ms`, 441) is read from the earlier chord's planned band. If that earlier press is itself timed from an end read, its band moves with the read in the player. The file's floor is a plan-time number. I did not establish whether an earlier chord can be timed from the same read as the later one. Not reached: the same-read case.

Scout relation: F2-branch found the C++ refusal; this is the player side of it, the split rows being "file refuses, player plays" and "one player path raises, another does not".

### F5-branch-02 (branch, K1 and K2): the conversion sum is worked out in both places, and the player now keeps two live rules chosen by the file

Homes.
- File home: `tools/replay_schedule.cpp` `own_at_read_ms` (295-298: the own end plus the late or early slope times the read's distance from `aim_end_ms`, late side when `read_ms >= link.aim_end_ms`), `read_at_own_ms` (302-305, the same line solved the other way, used for the fallback thresholds at 1130 and 1150), and the file keys at 1511-1521: `conversion_from` is `"plan"` whenever the press has a link, null otherwise.
- Player home: `play_chart.py` `own_end_now_ms` (458-467) with `_conversion_base` (448-455). Its own docstring says "Every number in the sum is the file's; the schedule (tools/replay_schedule.cpp, own_at_read_ms) worked out the conversion", so the player re-does the sum around the file's numbers and does not call a function.
- The player's second live rule: `conversion_from` missing means the sum is taken around `read_stored_end_ms` and `own_stored_end_ms` ("as an older file's conversion was worked out", 452). The C++ at a1f07c97 writes only the plan form, so the stored-ends rule is live only for a file written before the branch.

Table.

| Input | Answer |
|---|---|
| File says `conversion_from: "plan"` | player sums around `aim_end_ms` and `own_end_ms` (454), the same base and the same `>=` late side as `own_at_read_ms` |
| File has no key | player sums around the stored pair (455); the file's `aim_end_ms` and `own_end_ms` are not read by this sum |
| Key is another word | load refuses, ValueError at 438-440 |
| Key is "plan" and `aim_end_ms` null | load refuses (441-443); C++ never writes this (`conversion_from` and `aim_end_ms` both come from `p.link`) |
| Read exactly equal to the base read | late side in both (`>=` at C++ 296 and player 466) |
| Press retimed once | player writes the read into `aim_end_ms` and the new own end into `own_end_ms` (552-553). For a plan file those two are the base, so the base moves to the read after the first retime; for an older file the base (stored pair) does not move. A second retime of the same press is not on a path I found (a press is moved when `end_read_after == read_after`, once per chord's read); I did not prove it cannot happen |
| Plan file, `read_stored_end_ms` or `own_stored_end_ms` null | the check at 536-540 still names them as missing and raises (`END_FIELDS` 120-121 lists them), though a plan file's sum does not read them |

The fallback thresholds (`if_end_after_ms`, `if_end_before_ms`) are written in read terms by `read_at_own_ms` and the player compares the read to them as they are (572, 580): no second derivation there.

### F5-branch-03 (branch, K2): the fallback blocks are written unfloored and the player floors them itself

Homes.
- File home: the fallback blocks (`tools/replay_schedule.cpp` 1129-1153) are built when the presses are made: the end-band block holds `band_json(inside_band)` and `middle_aim(inside_band, c.ms)`, the plain block holds `aim_ms` 0.0. The floor is applied afterwards (1457-1459) to `p.band`, `p.aim_ms` and `p.judge_after_ms` only. `p.fallback` is not touched, so the file's fallback blocks never carry the floor. The C++ comment on the plain block: "the chord is pressed plain at its own time, so it scores and the combo holds" (1145-1147).
- Player home: `retime_from_end` cuts the block's band at the floor (565-568) and for `plain` runs `_plain_at`, which moves "An aim at or before the floor ... to the floor" (630-641). So a plain fallback press is no longer "at its own time" when it has a floor; and an end-band fallback's `aim_ms` is replaced by the floored band's middle when the floor cut the band (567-568).

Table.

| Input | File's fallback block | Player |
|---|---|---|
| Plain block, floor None | plain at `aim_ms` 0.0, window as band | same (`_plain_at` keeps the aim, 637-641) |
| Plain block, floor at or past the chord time (aim 0 is at or before it) | plain at 0.0 | aim moves to the floor, band is the window cut at the floor (640-641) |
| Plain block, floor leaves the window empty | plain at 0.0 | `_after_floor`, no_frame_in_band True (638-639) |
| End-band block, floor cuts the block's band | the block's own band and aim | floored band and its middle (566-568) |
| End-band block, band not cut (floor before it) | block's band and aim | block's band and `block["aim_ms"]` (567) |
| join_group block | late gem joins the inside group, which carries the chord-wide floor (1380-1382) | joins the group the player already floored; the player's per-press floor equals the chord's because the file writes one value to every banded press of the chord |

The same split reaches the picker. The player sends `no_frame_aim_ms` to the agent, from `Press.no_frame_aim_ms` (226-233): `chart_ms + fallback["aim_ms"]` for a press with a plain fallback, the unfloored block aim. It goes into the entry at `tools/ch_mcp/kit_tools.py` 854-855. `judge_after_ms` is not sent: no `judge_after` appears in `press_schedule.ts` or `kit_tools.py` at a1f07c97 (grepped both). The picker uses `no_frame_aim_ms` as the aim only when no frame lands in the band (`press_schedule.ts` 316-325, 839-845) and then allows any frame in the window (`allowed`, 328-334). So for a plain-fallback press whose floored band is narrower than a frame step, the picker aims at the chord time, which can be at or before the floor, and may pick a frame at or before it. The floor is then held only by the band's strict lower edge and not in the fallback pick. This is by reading; not run.

### F5-branch-04 (branch, K2, scout C26): `no_frame_in_band` now also marks a press that has a band

Homes.
- Player: `Press.no_frame_in_band` set by `_after_floor` (626-627) and the strict branch of `moved_band` (685-686). Before the branch the player set it only on a press it sent with no band (`_ending_at` and the old `moved_band` returned `band=None` with it). Now `_after_floor` sets it True with a real band `(floor, window_to]`, aimed at the floor (comment: "aimed at the floor so the agent puts it on the first frame after it, and says no_frame_in_band", 619-622).
- Picker: `s.noFrameInBand` is set by the picker itself (`press_schedule.ts` 839-845) only when no frame can land in the entry's band. The player's flag is not a field of the entry the agent receives (the entry fields are in `kit_tools.py` 844-856; the TS reads `no_frame_aim_ms` and `band`, not a flag).
- Report: `play_chart.py` 1383, `no_frame = bool(event["no_frame_in_band"]) or part.no_frame_in_band`, makes the note True if either side says so.

Table.

| Player flag | Picker finds a frame in the floored band | Row's note says |
|---|---|---|
| True (from `_after_floor`) | yes, normal pick, nearest the floor | no_frame_in_band, though the press landed in its band |
| True | no | no_frame_in_band, and the agent is in its fallback pick |
| False | no | no_frame_in_band (agent's flag) |
| False | yes | nothing |

So for a press the branch floors, the row's note can say "no frame" for a press the agent placed inside its band. The branch's test asserts the flag on the returned press (`_after_floor` in `SamePadFloorTest`, `no_frame_in_band` True at test lines ~1869-1873), not the row.

## Scout lines

- C24 (`JUDGE_FRAMES = 2`, `press_schedule.ts:224`): not on the branch's change. The branch's floors reach the picker only as a strict lower band edge.
- C25 (frame pick nearest `at_ms`): not on the branch's change. The branch changes what it is handed (a floored band, an aim moved to the floor), which F5-branch-01 and F5-branch-03 describe.
- C26 (`no_frame_in_band`, one name, two meanings): found, F5-branch-04. The branch adds a case where the player's flag is True with a band present.
- C27 (window-past drop in two homes, `press_schedule.ts:846` vs `play_chart.py:1023`): not on the branch's change. The only new link: the `_after_floor` ValueError at 623-625 is the case "floor at or past the window's back edge", which the plain drop rule would otherwise silently drop; see F5-branch-01 row 5.
- C28 (group order re-derived in TS and Python): not on the branch's change. The floor moves several presses of one chord to the same time and `retime_from_end` ends with `sorted(out, key=at_ms)` (602); I did not test whether later groups keep their order when their aims all move to the floor.
- C29 (same-pad busy rule from `KIT_HOLD_FRAMES = 2`): not on the branch's change. The branch's floor is the TM-50 same-pad rule in judge time, a different question from the frames a pad is held; I did not compare them.
- C30 (`START_LEAD_MS`, `STALL_S`, `JUMP_BACK_S`): not on the branch's change.
- C31 (`RUN_CAP_S`, `SCORE_READ_DELAY_S`, keys-route waits): not on the branch's change.
- C32 (pad maps in three tables, pad strengths): not on the branch's change. The floor uses the C++ pad list, not the player's map.
- C33 (`load_schedule` refuses a chord reading more than one activation's end): the refusal itself is not on the change. The branch adds two other refusals in the same loader (unknown `conversion_from` word, `plan` with a null `aim_end_ms`, 437-443); they are in F5-branch-02's table.
- N3 (`play_chart.py:937` `sends = not (chord.declined and not chord.lanes)`): not on the branch's change. The line is now at 1021, unchanged; the diff does not touch it.

## Side notes

- `play_chart.py` 536-540 and 120-121: a plan file still has to carry `read_stored_end_ms` and `own_stored_end_ms` for `retime_from_end` to run, though its conversion sum does not read them.
- `play_chart.py` 488-530: the `retime_from_end` docstring says nothing about the floor or the plan base; it still describes the move as "own_end_now_ms of the game's stored end ... minus the press's own_end_ms". Points at no wrong owner, but is out of step with what the function now does.
- `tools/replay_schedule.cpp` 1513-1516: the file still writes the stored pair for every press with a link, with `conversion_from` "plan"; I did not check whether anything but an older player reads them.

## Homes not reached

- Whether two chords can be timed from one end read, so a later chord's plan-time floor rests on an earlier chord's band that moves with the same read (F5-branch-01, second edge). I did not open `press_groups`/`end_read_after` handling for it.
- `tools/ch_mcp/tests`, `kit_tools.py` entries_for (834-860) past the lines named above, and the kit agent's `retime` path (`K.retime_message`): read only as far as the `no_frame_aim_ms` field.
- The branch's C++ tests in `tests/test_replay_schedule.cpp` and the branch's other C++ changes (F1 and F2 families).
