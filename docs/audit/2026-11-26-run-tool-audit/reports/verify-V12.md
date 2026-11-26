# Verify V12: F5-main-11, F5-branch-01 to -04, F5-wave2-01 to -03, and the side notes of F5-branch and F5-wave2

Task RTA-V12, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, agent acf32e301a128ce52. Main is f70b623ac, branch is a1f07c97. I read both only through `git show <ref>:<path>` (copies in my scratch folder) and `git grep <ref>`. I ran nothing. Every claim below is "by reading" unless it says "open: needs <run>". Line numbers are the ref's own.

Scope marks. Launch tools are out of scope. Red or kick pads carrying a cymbal flag are out of scope. None of the eight candidates turns on a cymbal-flag pad. F5-main-11's "top pad" is the chord's activation note (`Chord::activation_note`), not a red or kick cymbal.

One-end ruling check (`docs/agents/rulings/code-and-engine.md` line 12). None of the eight candidates compares two Star Power ends, and none uses the 3 ms backend leeway. The conversion in F5-branch-02 moves a planned end to a read end; both ends come from the same engine rule (`end_at_lead_ms`), and the 3 ms rule is not in any home I read. I name this once and do not repeat it per block.

## F5-main-11 (main f70b623ac): a declined chord that keeps no gem is filtered on the keys route and not on the kit route

Verdict: **holds with changes.**

Homes found, all at f70b623ac.
- `tools/replay_schedule.cpp` `kept_gems` (76-87): keeps every note except the one `Chord::activation_note().colortype` names. Its comment: "Chord::activation_note owns the pad order (the one FL-09 on docs/clone-hero/04-fills.md reads). A Chord holds one note per colour, so the gem it names is never ambiguous." A one-note chord keeps nothing.
- `press_groups` (264-268): `if (places.empty()) return std::vector<std::vector<size_t>>(1);` so one empty group. The press row is written with `{"gems", p.gems}` (1063).
- `tools/ch_probe/experiments/play_chart.py` `load_schedule` (340-362): checks only that each gem index exists, so `gems: []` loads and `Press.lanes` is `[]`. Keys route line 937: `sends = not (chord.declined and not chord.lanes)`, with the comment at 946, "A declined chord in a mode that keeps no gem sends no press."
- Kit route: `play_in_game` builds `plan = press_plan(chords)` (1148) with no such filter. `entries_for` (1150-1156) calls `K.play_entry` (`kit_tools.py` 841-859), which builds `elements` from `press.lanes` and so gives `[]`. `press_schedule.ts` 376-378: `if (!Array.isArray(elements) || elements.length === 0) { fail(...needs a list of elements) }`. The agent's `play` handler builds `new PressSchedule(...)` (`kit.ts` 1185) and rejects, which comes back as a fault reply. `GamePlayer.post` returns `self._agent.request(...)`, documented "Raises frida_attach.ReadFailed", and `by_seq = start()` (1166) is not wrapped.

Input where the homes differ.

| Input | Keys route | Kit route |
|---|---|---|
| Declined chord whose only note is the activation note (`lanes == []`) | `sends` False, nothing pressed, row says declined | one entry with `elements: []`; the agent refuses the play message |
| Declined chord that keeps at least one gem | pressed | pressed |
| Chord not declined, empty lanes | `sends` True (the filter needs `declined`); not reachable, since a non-declined chord keeps every gem | same |

Split (own line): **keys route filters a no-gem declined chord, kit route does not; the kit route's answer is a refused play (by reading).**

What is overstated or changed.
- The finder says "top pad's"; the code says activation note. Same chord in practice, but the home is `activation_note`.
- "Refuses the whole play on the kit route" is by reading only: `start()` raising to the caller is read from `request` and the missing wrapper. I did not trace what the caller of `play_in_game` does with the exception. Open: needs a kit play of a schedule with a declined chord that keeps no gem (a real chart that has one: `test_play_chart.py` 868-871 names chord 134 of the Freak schedule; the Freak schedule is the finder's, I did not open the chart).
- Test citations hold, with line drift: `test_game_tools.py` 1199-1206 (`test_a_declined_chord_that_keeps_no_gem_says_nothing_sent`, `lanes == []` and "(nothing sent)"), `test_play_chart.py` around 868-871 (the comment says chord 134 "is declined and keeps no gem"). `game_tools.declined_line` prints `'nothing sent'` (228).
- No test of a kit play with an empty-lane press: I grepped `nothing sent`, `keeps no gem`, `needs a list of elements` at f70b623ac under `tools`; the only test hits are the keys-route and `declined_line` ones above. `test_play_in_game.py` has a `press()` helper that builds presses from given lanes; I saw no empty-lane use.
- LS-G4: "9 declined and none dropped" is in D339's paragraph (`fix-decisions.md` 1956); D342 (1983) is the entry about the Python loop leaving the kit route. The finder's "(D342)" cite is the wrong entry for that figure. The figure says nothing on whether any of the 9 kept no gem.
- The module header lines 15-16 say the press sends "the gems the schedule's `kept_gems` names" while `load_schedule` reads `entry["gems"]`; `kept_gems` is read only by `game_tools.py` 226. Holds (also at a1f07c97, unchanged).

Quotes: no user words quoted in this candidate.

## F5-branch-01 (branch a1f07c97): the floor rule is in the file and in the player

Verdict: **holds with changes.**

Homes found, all at a1f07c97, all read.
- File: `floored_band` (449-452), `band_empty` (454: strict band empty when `from >= to`, plain band when `from > to`), `same_pad_floor` (424-447, skips an earlier press that ends before the planned band's start at 442, takes the latest first-press end), the chord-wide floor loop (1380-1460; comment 1380 "One floor for the whole chord, the latest any of its timed presses must wait for"), the refusal (1442-1447, "must be judged after ... ms, ... but one of its groups' band ends at ..."), and the floor written as `judge_after_ms` only where `banded && link` (1456-1459, JSON at 1523). The rule's own comment is at 1197-1207: "the press is judged strictly after it (judge_after_ms) and aims at the floored band's middle. When it has none ... every earlier chord on its pads that would still be unhit moves early ... (move_in_order) ... a run that does not fit refuses the later chord with that reason."
- Player: `_floored` (605-614), `_after_floor` (617-627), `_plain_at` (630-639), `_ending_at` (647-664), `moved_band` (667-691), and the fallback branches of `retime_from_end` (564-582). `judge_after_ms` is read at load (`entry.get("judge_after_ms")`, 375). The player does not recompute a floor.

Table, recomputed. Same input (a floor F and a band) in both homes.

| Input | File | Player | Same? |
|---|---|---|---|
| F below band start | band unchanged | `_floored` returns band | yes |
| F equal to band start or inside | `Band{F, to, strict}` | `end_band(F, to, True)` | yes |
| F equal to band end, band not strict | strict `from >= to`: empty, chord refused (1442) | `floor >= to` gives None, then `_after_floor`: band `(F, window_to]` strict, aimed at F, `no_frame_in_band` True | split |
| F above band end | empty, refused | same as the row above | split (same line) |
| F at or past the window's back edge, via `_after_floor` | cannot be written (refused first) | raises ValueError (623-625); `retime_from_end` is called at 1066 and 1435 with no try around it that I found | no file row; only a hand-edited file reaches it |
| Same F via the strict branch of `moved_band` with own end at or past the back edge | n/a | `end_band(F, window_to, True)` with no raise (683-686) | split inside the player |
| `judge_after_ms` None | no floor | no floor in all four places | yes |

Splits, each its own line.
1. File refuses a chord whose floor is at or past its band's end; the player plays the same band, strictly after the floor (rows 3 and 4).
2. Inside the player, F at or past the back edge raises in `_after_floor` and does not raise in the strict branch of `moved_band` (row 6).

What is changed. The file refuses on the planned band; the player's band is rebuilt from the read, so rows 3 and 4 are reached when the read moves the band, not by a planned band. The branch's own test says so: `test_play_chart.py` 1889-1897, "The read puts the own end at 970 ms: inside the window, before the floor, so the floored band is empty", and expects `at_ms == FLOOR`, `no_frame_in_band` True. Each home's question, from its own words: file, "can this chord be timed at all given the earlier press" (refusal text 1443-1445); player, `_after_floor`'s docstring, "it still may not go at or before its floor, so it goes in the rest of its window after the floor". The two answer different moments (plan time and run time), so the split is where the answer to "what happens when the floor meets an empty band" lives, not a different floor value.

Second edge (two chords from one read): open in the finder's text, answered by F5-wave2-06 below (yes, they can). I confirm that answer. The table's third bullet in the finder's second edge ("not reached") is therefore closed by wave2.

Open: needs a chart with two squeeze chords on one anchor sharing a pad (see F5-wave2-06).

Quotes: none from the user.

## F5-branch-02 (branch a1f07c97): the conversion sum is worked out in both places; the player keeps two rules, chosen by the file

Verdict: **holds with changes.**

Homes found, a1f07c97.
- File: `own_at_read_ms` (295-298, late side when `read_ms >= link.aim_end_ms`), `read_at_own_ms` (302-305), `conversion_from` written as `"plan"` whenever `p.link` is set (1518), `aim_end_ms` and `own_end_ms` written from the same `p.link` (1511-1512).
- Player: `own_end_now_ms` (458-467) and `_conversion_base` (448-455). Its own docstring: "Every number in the sum is the file's; the schedule (tools/replay_schedule.cpp, own_at_read_ms) worked out the conversion." The header (`replay_schedule.h` 182-184, 225-228): "The player does the one sum with these numbers (own_end_now_ms in tools/ch_probe/experiments/play_chart.py); the schedule writes it as own_at_read_ms and runs it backwards in read_at_own_ms", and "The player's own_end_now_ms ... works the same sum from the file's numbers."

Table, recomputed. Rows hold as written: `conversion_from` "plan" sums around `aim_end_ms` and `own_end_ms`; no key sums around `read_stored_end_ms` and `own_stored_end_ms`; another word raises (438-440); "plan" with null `aim_end_ms` raises (441-443); read exactly equal to the base read takes the late side in both (`>=` at C++ 296 and Python 466).

What is changed.
- `own_at_read_ms` has no production caller. `git grep` at a1f07c97 over `src`, `tools` and `tests` finds it called only from `tests/test_replay_schedule.cpp` (2749, 2756). The production sum is the player's. `read_at_own_ms` is called by the file (1130, 1150). So "file home" for the sum is a function the file writes but its own run does not call.
- The finder says a file with no key means an "older file". Two things hold: no-key files are played on the stored pair (453-455), and the C++ at a1f07c97 writes only `"plan"` for a press with a link and null for one without; a press without a link has no end fields at all, so the stored-pair rule is reachable only for a file written by an earlier build.
- Different inputs give different answers between the two player rules. Example from the code: stored read 1000, aim 990, stored own 2000, own end 1985, slope c; at read 1000 the stored base gives 2000 and the plan base gives 1985 + 10c. A given file picks one rule by its key, so within one file there is no input where both apply.
- Plan file with null `read_stored_end_ms` or `own_stored_end_ms`: the loader already refuses any file whose press has `end_read_after` and a null END_FIELDS entry other than `read_range_ms` (428-431, header comment at 116-119 "load_schedule refuses a file whose press lacks one"). The check at 536-540 in `retime_from_end` is a second check, reachable only by a hand-built Press.
- Second retime of one press: open. I found `retime_from_end` moves a press when `end_read_after == read_after` (533) and writes the read into `aim_end_ms` (552). I did not prove a press cannot be retimed twice.

Split (own line): **the player holds two conversion bases (plan and stored) selected by a file key; the file writes only the plan base.** Whether that is a split or only an old-file fallback is not mine to judge. K1 holds: for a plan file the player's sum and `own_at_read_ms` are the same expression.

Quotes: none from the user.

## F5-branch-03 (branch a1f07c97): the fallback blocks are written unfloored and the player floors them itself

Verdict: **holds.**

Homes found, a1f07c97.
- File: fallback blocks built when the presses are made (1129-1153): end-band block `band_json(inside_band)` and `middle_aim(inside_band, c.ms)`, plain block `{"if_end_before_ms", "action": "plain", "aim_ms": 0.0, "retimed": "plain"}` under the comment "the chord is pressed plain at its own time, so it scores and the combo holds" (1145-1147). The floor is applied after, to `p.band`, `p.aim_ms` and `p.judge_after_ms` only (1457-1459); `p.fallback` is not touched. The refusal at 1442 reads `p.band` only.
- Player: `retime_from_end` (565-570, 581): `_floored(p, block["band"])`; end-band keeps `block["aim_ms"]` only when the band is not cut (567-568); plain goes through `_plain_at`, which moves an aim at or before the floor to the floor (637-639).
- Picker side (unchanged by the branch; `press_schedule.ts` and `kit_tools.py` are not in the branch's diff (`git diff f70b623ac...a1f07c97 --stat` lists neither)): `Press.no_frame_aim_ms` (226-233) is `chart_ms + fallback["aim_ms"]` for a plain fallback, the block's unfloored aim, and `play_entry` sends it with the band (`kit_tools.py` 854-855). `grep judge_after` finds nothing in `press_schedule.ts` or `kit_tools.py`. In the picker, once `noFrameInBand` is set, `allowed(e, fb, ms)` is `fallback || b === null || inBand(b, ms)` (329-334): any frame in the window is allowed, so the band's strict lower edge is not enforced, and `distance` uses `no_frame_aim_ms` (316-321).

Table, recomputed from the code.

| Input | File's fallback block | Player |
|---|---|---|
| Plain block, no floor | plain at 0.0, window as band | same (`_plain_at`, floor None) |
| Plain block, floor at or past chord time | plain at 0.0 | aim moves to `floor - chart_ms`, band is window cut at the floor |
| Plain block, floor leaves the window empty | plain at 0.0 | `_after_floor`, `no_frame_in_band` True |
| End-band block, floor cuts its band | block's band and aim | floored band, aim at its middle |
| End-band block, floor before the band | block's band and aim | block's band and `block["aim_ms"]` |

Splits, each its own line.
1. A plain fallback: the file says "at its own time" (aim 0.0); the player says after the floor when the floor is at or past chord time (row 2).
2. The picker's no-frame pick for a plain-fallback press aims at `chart_ms + 0.0` (the unfloored aim) and allows any window frame, while the entry's band carries the floor. By reading the pick can land at or before the floor when no frame lands in the floored band. Open: needs a kit run on a floored plain-fallback press whose floored band is narrower than a frame step; I did not construct one.

Question each side answers (their own words): file, "the chord is pressed plain at its own time, so it scores and the combo holds" (1145-1147); player, `_plain_at`'s docstring, "An aim at or before the floor moves to the floor, so the agent takes the first frame after it." `join_group` row: the finder's remark that the late gem joins the group the player already floored is by reading (the file writes one floor to every banded press of the chord, 1454-1459); I did not test the join end to end.

Quotes: none from the user.

## F5-branch-04 (branch a1f07c97): `no_frame_in_band` now also marks a press that has a band

Verdict: **holds with changes.**

Homes found.
- Player: set True with a real band by `_after_floor` (626-627) and by the strict branch of `moved_band` with a floor (683-686). On main the same flag sits only with `band=None` (main `play_chart.py` 582-585 and 602-604). Report: `play_chart.py` 1383, `no_frame = bool(event["no_frame_in_band"]) or part.no_frame_in_band`; the note text is `NOTE_NO_FRAME_IN_BAND` (`kit_tools.py` 813).
- Picker: `s.noFrameInBand` is set by the picker (`press_schedule.ts` 839-843) when no frame can land in the band; the event field is `no_frame_in_band: s.noFrameInBand` (1061). The player's own flag is not an entry field (`play_entry` 844-856).

Table rows hold: player True with a floored band and a frame inside it gives a row note "no_frame_in_band" for a press the agent put inside its band; the `or` at 1383 is the only place the two flags meet.

Changes.
- The Press docstring still says (branch 175-178) "`no_frame_in_band` is True on a press retime_from_end found no band for: its own end now lies before its window's front edge." That no longer describes `_after_floor`, which sets the flag with a band. A stale comment on the branch.
- The "two meanings" already exist on main: a main press with `band=None` and flag True has the window as its band (`bandOf`), where the picker usually finds a frame and leaves its own flag False, so "player True, picker False" is not new; what is new is the same combination with a band present.
- Test cite: the finder says "~1869-1873"; the assertions are at `test_play_chart.py` 1889-1897 (`test_an_end_before_the_floor_goes_after_the_floor_...`, `assertTrue(moved.no_frame_in_band)` at 1897). Right claim, wrong lines. The test checks the returned press, not the row (confirmed).

Split (own line): **the player's flag says "no frame" for a press it sent with a band the picker may fill normally; the picker's flag says it from the frames.** Each answers its own question by its own words (player docstring, picker comment at `press_schedule.ts` 46-48 and 103), and the report ORs them.

Quotes: none from the user.

## F5-wave2-01 (main f70b623ac): how many presses were dropped, two answers

Verdict: **holds.**

Homes found, all at f70b623ac.
- Count: `play_chart.py` 1324-1333 (kit route), `result.dropped += 1` only under `if part.follows is None:` with the comment "The first row of a message, as play_chords counts it." Keys route 995-998 and the message-level count at 996-1003. `RunResult` docstring (689-692): `sent` "counts the messages play_chords sends (press_messages: a chord's order groups are one) and leaves declined chords and dropped messages out; `declined` and `dropped` count those."
- List: `game_tools.py` 233-238 `dropped_line`, "Which chords play_chart dropped (a row saying DROPPED in the send column), each once", reads every row including later groups.
- Shown: `game_tools.py` 1935-1936 prints `sent ...` and `dropped_line(rows)`; `result.dropped` is not printed there. `play_chart.py` 1653-1654 (the command line) prints `Dropped: {result.dropped}`.
- A later group dropped alone on the kit route: `press_schedule.ts` where `e.after_seq !== null` and `now > e.window.to_ms` calls `drop()` (comment "unless its window is gone"), and `play_in_game` stamps that row `DROPPED` (1295) without counting it.
- Restart: `RunResult()` fresh at 1242 and 918.

Table rows recomputed and hold. Split (own line): **a chord whose head was sent and whose later group was dropped is "sent" in the `sent N` line and "dropped" in `dropped: chords ...`, and `Dropped:` on the command line is 0 for it.** The count and the list answer different units (messages and chords); the "same shape" cited, audit row L29 ("the CLI and the MCP text differ"), exists in the 2026-11-08 player audit's ledger. Open: whether a later-only drop has happened in any run (the finder says not known; I found no record either).

Quotes: none from the user.

## F5-wave2-02 (main f70b623ac): "did the song clock jump back" is worked out from row counts

Verdict: **holds.**

Homes found.
- Where it happens: kit route `play_chart.py` 1238-1243 (`K.STOP_REASON_JUMPED_BACK`: prints "Song clock jumped back. Re-syncing.", `start()`, `RunResult()` fresh); keys route 907-918. Both print to `out`; `game_tools.py` 1820 and 1827 pass `out=io.StringIO()`, so the words go nowhere.
- Where it is asked: `game_tools.py` 1915-1922, `logged = len(result.rows) if result.rows else result.sent + result.declined + result.dropped`, `jumped = logged != len(rows)`, under the comment "the rows it logged this run, not the counts, say whether the song clock jumped back and the earlier rows are not in the counts."
- `RunResult` (719-729) has the fields `sent, declined, dropped, skipped, rows, stop, message, dyn_threshold, frame_plays, frame_clock, frame_clock_error`: no jump field. `frame_plays` counts every agent play that ended in a stop, jumped-back ones included (docstring 705), and nothing reads it for this.

Table rows recomputed and hold (no jump equal; jump before any row both 0; jump after rows with nothing logged after, `logged` 0 against `len(rows) > 0`). The last row (a count mismatch from another cause) I also did not find.

This is a "carry out" shape: the player knows the moment it restarts and the status text infers it from a count difference. No split today (both agree on ordinary cases), as the finder says.

Quotes: none from the user.

## F5-wave2-03 (main f70b623ac): who the points scored between two presses belong to

Verdict: **holds with changes.**

Homes found, f70b623ac.
- `game_tools.py` 327-349 `scored_between_lines`: docstring "each amount to the latest declined chord before it not yet credited, as 'chord 854 granted 200 before chord 855', or 'unexplained' when no declined chord waits"; code `pending.pop()` (342), `declined` set so a split chord waits once, and the chord is added after its own amount is handled (344-347), so it cannot credit itself.
- Amount: kit route `play_chart.py` 1326-1327, `event["score_before"] - last_score` where `last_score = row["score_after"]` of the previous row (1334); keys route 1026, `score_before - last_score`. This is every point between the previous row's score read and this one's, from any chord, including a sent chord's points that arrive after its own score read.

Table rows recomputed and hold.

Search for another home that answers "which chord earned these points". I looked at `git grep -i "granted|scored_between|declin"` over `src` and `tools` at f70b623ac, `docs/clone-hero/06-scoring.md` and `04-fills.md`, and `tools/replay_schedule.cpp` (no field for points granted to a declined chord). `src` hits for "declin" are about the path declining a fill and unrelated UI states; none is a score for a declined fill chord. The earlier audit ledger row L59 ("Declining works because a missed fill-end note is granted without activating") exists; no code states how many points that is. I found no other answer.

What is changed. The finder labels this K3 (no owner found). The plan's K3 is "a number nobody chose"; this is a text rule that names a chord as the cause of points with no engine value behind it, which the plan's list would call K4 or K1 depending on whether Clone Hero grants points for a skipped fill-end note. I record the mismatch and do not pick. Whether Clone Hero grants points at all for the declined chord's unpressed note is a game fact: open: needs a live run (or `docs/clone-hero/06-scoring.md` page evidence); I did not find it stated there.

Quotes: none from the user.

## Side notes

### F5-branch side notes (3)

1. `play_chart.py` 536-540 and 120-121 (a plan file must still carry the stored ends for `retime_from_end` to run): **holds.** `END_FIELDS` lists `read_stored_end_ms` and `own_stored_end_ms` (120-121); the loader (428-431) and the retime (536-540) both refuse a null. The plan-base sum does not read them (454).
2. `retime_from_end` docstring (488-530) says nothing about the floor or the plan base: **holds.** It still says the move is "own_end_now_ms of the game's stored end ... minus the press's own_end_ms". Also stale in the same way: the `Press` docstring for `no_frame_in_band` (branch 175-178), see F5-branch-04.
3. `replay_schedule.cpp` 1513-1516 still writes the stored pair: **holds.** Reader: the player's loader requires both non-null for any press with `end_read_after` (428-431), and an older (no-key) file's conversion sums around them (455). So they are read for every file, by the loader.

### F5-wave2 side notes (7)

4. `game_tools.py` 1935 `sent N` in three bases: **holds.** Lines 1927-1934: `sent N` (all equal or jumped), `sent N presses for C chords`, or `sent M messages (P presses) for C chords`. Each names its base. No disagreement.
5. `order_lines` (line ~396) "the frame after" copies the picker's rule in prose, printed for every split chord on either route: **holds with changes.** `order_lines` has no route check (382-401) and is called from `chords_to_play` (436); the picker's rule is at `press_schedule.ts` 829-831. Which route's call reaches it for `ch_play_chart` with `route` keys is open: I did not trace the callers of `chords_to_play`.
6. `activation_end_lines` (323) prints "0.0 later" and `squeeze_lines` (374) "0 ms before" for an exact 0: **holds** (`gap >= 0`, `gap_ms >= 0`), cosmetic.
7. `kit_tools.py` 816-818 `FRAME_PROBE_SECONDS = 5.0` "the 5 s the user accepted for LS-G1 (D339 item 3)": **holds.** D339 item 3 (`fix-decisions.md` 1960) is "Accept all four (Recommended)" with "the frame probe runs 5 s". It is a user answer to a bundled question, quoted in the log.
8. `kit_tools.py` 1298-1308 frame probe PASS line with the frame rate never deciding pass or fail (D341): **holds.** The PASS line (1303-1307) lists steps, order, write mark, fault and hooks; D341 (1981) states the rate is printed and never decides. It holds no press-timing rule.
9. `game_files.py` 76-78 `FRAME_MULTIPLIER_MAX = 25` cited to TM-54 and TM-55: **out of scope** (launch tool: the frame multiplier is set at game start). Not verified.
10. `play_chart.py` 15-16 header names `kept_gems` for the press while `load_schedule` reads `entry["gems"]`: **holds.** Header lines 15-16 at both refs; `load_schedule` uses `entry["gems"]` (340-350); the only reader of `kept_gems` in the player and its tools is `game_tools.py` 226. Unchanged by the branch.

## Count

Verdicts: 18. That is the 8 candidates (F5-main-11, F5-branch-01 to -04, F5-wave2-01 to -03) plus 10 side notes (3 from F5-branch, 7 from F5-wave2).

Tally: holds 11 (F5-branch-03, F5-wave2-01, F5-wave2-02, side notes 1, 2, 3, 4, 6, 7, 8, 10 counted as holds; F5-branch-03, -wave2-01, -wave2-02 are the candidates); holds with changes 6 (F5-main-11, F5-branch-01, -02, -04, F5-wave2-03, side note 5); does not hold 0; out of scope 1 (side note 9).
