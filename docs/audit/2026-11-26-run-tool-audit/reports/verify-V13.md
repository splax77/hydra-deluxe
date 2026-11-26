# Verify V13: F5-wave2-04 to -08

Task RTA-V13, agent a07acf890159684ad, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6. Refs: main f70b623ac, branch a1f07c97. I read code only with `git show <ref>:<path>` (copies in my scratch folder). I ran nothing. Every claim is "by reading" unless it says "open". None of the five touches a launch tool or a red or kick pad with a cymbal flag, so none is out of scope. The brief gives V13 no side notes.

One slip of mine, for the record: my first two status lines carried times I typed (10:00, 10:08) instead of reading the clock; the coordinator caught it, and the later lines use `Get-Date`.

## F5-wave2-04 (main, K1): probe row says "pressed N ms early" from the write frame

Verdict: **holds**.

Homes found, all at f70b623ac:
- `tools/ch_probe/experiments/edge_probe.py:182-198` `probe_row_lines`: `read = float(row["chart_ms"]) - float(row["clock_ms_at_press"])`, printed as "asked X, pressed Y". `judged_ms` is never read. Called from `tools/ch_mcp/game_tools.py:1943`.
- `tools/ch_mcp/agent/press_schedule.ts:88` says `clock_ms_at_press` is "the clock of its down frame"; `:96-98` says `judged_ms` is "the clock read JUDGE_FRAMES frames after its down frame, the song time the game judged it at (IN-93)". `:30-36` says a press written on a frame is judged JUDGE_FRAMES frame steps after that frame's clock; `:224` `JUDGE_FRAMES = 2`.
- `tools/ch_probe/experiments/play_chart.py:1313` copies `judged_ms` onto the row only when the event has it (`if event[key] is not None`), so a stopped-before-judge row has no `judged_ms` key at all, not a null cell. The finder's "judged_ms null" is the event's null; on the row it is absent.
- `edge_probe.py:1-4` and `:14-20`: "find where the game's hit window really ends"; the move makes "the schedule's own first press for it ... judged at the probe's lead". `probe_chords` checks the moved press time to `_SAME_MS = 1e-6` (`:41`, `:139-144`).

Where the homes differ: the same row holds two times for one press. `clock_ms_at_press` is the write frame's clock. `judged_ms` is the clock JUDGE_FRAMES (2) steps after it. The line's "pressed" is `chart_ms - clock_ms_at_press`, so it is the write-frame lead, while the move was sized for the judge time (`predicted_judge_ms`). The two differ by about 2 steps; the 3 ms and 0.75 ms steps are in `tools/ch_mcp/tests/test_press_schedule.py:216,220` (steps 3.0 and 0.75), which supports the finder's "about 3 ms / about 0.76 ms" in kind. I did not check card 7ff4eef0.

Table recomputed:

| Input | Answer from the code |
|---|---|
| Row with `judged_ms` | line uses `clock_ms_at_press`; `judged_ms` unused. Holds |
| Row whose play stopped first | row still exists (play_chart.py:1302-1310 gives a `score_after` fallback), line prints from the write frame; the `judged_ms` key is missing, not null. Holds, wording corrected |
| Lead exactly 0 | `_lead_words`: `lead_ms >= 0` gives "0.00 ms early". Holds |

Splits (own lines): one. The probe line's "pressed" (write-frame clock) against `judged_ms` on the same row (judge time). The question each answers differs in the code's own words (write frame vs "the song time the game judged it at"). Not the Star Power end, so the one-end ruling does not apply; it is not a K2 or K5.

Quote checks: the finder quotes `press_schedule.ts:96-98` and `edge_probe.py:1-4`; both are in those files, near word for word (the finder joined a three-line comment into one quote). No user quote.

Open: how big the gap is on a real probe row (open: needs a probe run). Also, an earlier audit (`docs/audit/2026-11-08-player-audit/reports/player-audit-S3-V5.md:23`) wrote "That is the point of the line". That is a claim, not evidence; the code's own docstring (`edge_probe.py:182-188`) does not say the line is meant to show the write frame.

## F5-wave2-05 (main, K3): a wait cap with no decision

Verdict: **holds**.

Home found: `tools/ch_mcp/kit_tools.py:757-764`, `FRAME_CLOCK_WAIT_S = 10.0`. The finder's quote "No user decision names this value; the agent that wrote it picked it." is at line 763, word for word. The comment also says the biggest log measured took about 5.5 s to pack. The only user of the value is `play_chart.py:1389-1409` `collect_frame_clock` (`cap_s = K.FRAME_CLOCK_WAIT_S` when none is given). Search: `git grep FRAME_CLOCK_WAIT_S f70b623ac -- tools` finds only these and one test line.

What it decides, by reading: when the cap passes, `frame_clock` stays None and `frame_clock_error` says "did not come within the cap of 10 s"; `game_tools.py:1847-1852` reports that and writes no frame clock file. So the cap decides whether a log counts as missing. It never decides a press. The finder's "only stops an endless wait" is the comment's wording; the code also turns a slow log into a recorded "missing" result.

Table: cap 0 gives `timeout=max(0.0, ...)`, so it takes only logs already queued; a log arriving exactly at the deadline is a race (not settled by reading). No split: one home.

Splits: none.

## F5-wave2-06 (branch, K2): two chords timed from one end read, and the floor is a plan-time number

Verdict: **holds with changes**. The mechanism is right at a1f07c97. Small changes: the candidate never says the floor and `judge_after_ms` exist on the branch only (main's `replay_schedule.cpp` has no `same_pad_floor` and no `judge_after_ms`; it has `anchor_lead_ms` at line 162). The branch diff (`git diff f70b623ac...a1f07c97`) adds them. The case table is a reading, not a run; it stays "open".

Homes found at a1f07c97:
- `tools/replay_schedule.cpp:198-253` `anchor_lead_ms`, with the comment at 221-223 quoted correctly ("Equal room is a choice, not a requirement ... So the lead is the one closest to equal room.").
- `:876-877`: `for (const Timed& t : timed) if (t.act == a) read_chords.insert(t.g.anchor_chord);` so each timed squeeze's anchor is a read chord.
- `:1070` `end_link(a, anchor, ...)` and `:1121` `late.read_after = anchor`; `:1143-1144` `add_groups(..., a, anchor, link)` for a squeeze-in. So every squeeze chord on one anchor carries the same `read_after`.
- `tools/ch_probe/experiments/play_chart.py:488-553` `retime_from_end`: one loop moves every press with `p.end_read_after == read_after`, each by `own_end_now_ms(p, read_end_ms)`.
- Floor at plan time: `replay_schedule.cpp:424-447` `same_pad_floor` reads `before.sends` (`s.to_ms`); `:1209-1218` `fill_sends` writes each send as `{pad, judged_from_ms, judged_to_ms}` of the planned band; `:1386-1409` and `:1454-1460` set `p.band = floored_band(...)`, `p.aim_ms`, `p.judge_after_ms = *floor`. The finder's "1409" is the floor line (1407-1408); fine.
- Player side: `play_chart.py:605-614` `_floored` reads `p.judge_after_ms` only; `_after_floor` (617-627), `_plain_at` (630-639), `_ending_at` (647-664), `moved_band` (667-691) all use that stored floor. Nothing in the player recomputes a floor from a moved band. I also grepped `same.pad|TM-50|judge_after|floor` over the branch `play_chart.py`, main `kit_tools.py`, `kit.ts` and `press_schedule.ts`: the TS and kit files have no floor logic at all.
- The comment at `replay_schedule.cpp:1404` and the TM-50 text at `:373-376` are as quoted ("the game gives a press inside both windows to the earlier note").

Where the homes differ (the input): a read that is not the planned end, with two squeeze chords on one anchor that share a pad and sit in each other's windows. The plan's floor for the later chord is the earlier chord's planned band end. The player moves the earlier chord's band to the real own end and keeps the later chord's floor.

| Case | Reading |
|---|---|
| Read equals the plan's end | consistent. Holds |
| Read later than planned, shared pad, windows overlap | earlier chord's band end moves later; later chord's floor stays at the planned end. The floor guards the earlier press's planned latest judge time, so the later press can be aimed at or before the earlier press's moved latest time. Holds by reading. One nuance: the earlier press is aimed at the middle of its band, not at its end, so "may be judged before" is possible, not certain |
| Read earlier than planned | the earlier chord's band end moves earlier, the later floor stays later than needed, band cut earlier than it must be. Holds (this is the safe direction) |
| Chords on different pads | `same_pad_floor` walks per pad (`:429`), so no floor. Holds |
| Read outside `read_range_ms` or past a fallback threshold | the press takes its fallback; `_plain_at` moves aim up to the floor but never recomputes it. Not in the finder's table, same result |

Splits (own lines):
1. The floor ("when may the later press be judged") is answered at plan time from the earlier press's planned band; the earlier press's judge range is answered again at play time from the moved band. Two answers to "when may the earlier press be judged" in two places (`replay_schedule.cpp:441` and `play_chart.py:552`). This is a candidate split of the shape "plan-time number reused after the input moved". Not the Star Power end: both sides answer the same-pad order question (TM-50), not where Star Power ends.

Quote checks: the C++ comment quotes are exact. No user quote.

Open: whether a real chart gives two such squeeze chords on one anchor on one shared pad in each other's windows (open: needs a real chart and a `hydra_replay schedule` run). The finder says it built no chart; I agree it did not, and I did not either. The effect on F5-branch-01 is outside this batch and I did not check it.

## F5-wave2-07 (main, K2, changes F5-main-11): the kit route has no filter for a press with no gems

Verdict: **holds**.

Homes found at f70b623ac:
- The empty press is produced in C++: `tools/replay_schedule.cpp:80-87` `kept_gems` keeps every note except the colour `Chord::activation_note()` names (the comment at 77-79 names it the pad order owner), so a one-note declined chord keeps nothing; `:517-518` uses it for `sent[i]`; `:268` `press_groups` returns `std::vector<std::vector<size_t>>(1)` (one group with no gems) for empty `places`; `:1062-1063` writes the press row with `"gems": p.gems`, so `gems: []`. The loader accepts it: `play_chart.py:350` only rejects out-of-range gems, so an empty list passes and `lanes=[]` (`:356`).
- Keys route: `play_chart.py:937` `sends = not (chord.declined and not chord.lanes)`. In `play_chords` the "chord" is a Press (`presses[cursor]` from `press_messages`), so `chord.lanes` is the press's lanes; the filter does what the finder says. The loader's "no gems" refusal at `:336-338` is about the chord's gem list, a different list.
- Kit route: `play_chart.py:1150-1156` `entries_for` calls `K.play_entry` on every press with no such test; `kit_tools.py:841-859` builds `elements` from `press.lanes`, empty here; `tools/ch_mcp/agent/press_schedule.ts:376-378` throws "needs a list of elements" for `elements.length === 0`.
- What the refusal does: `kit_tools.py:950-955` `GamePlayer.post` returns `self._agent.request(...)`; `frida_attach.py:473` raises `ReadFailed(END_AGENT_ERROR, ...)` for an error reply. `play_in_game` calls `start()` at `play_chart.py:1166` with no try, so the exception leaves `play_in_game`; `game_tools.py:1814-1829` catches it into `play.error = "ReadFailed: ..."`, and `ch_play_status` reports it. So the whole play fails before the first press; the finder's "I did not trace what player.post does" is now traced. I did not read `frida_attach.py` lines 440-480 line by line beyond the raise at 473, nor the TS parse of `play` entries to confirm one bad entry refuses the whole message (`startPlay` was not opened).

Where the two routes differ: input = a declined chord whose only note is the activation note. Keys route: no press, row counted declined. Kit route: refusal that stops the play before any press (by reading, the second half open as above).

Table: declined chord with one note: keys skips, kit refuses. Declined chord with two notes of different colours: both routes press the one kept gem. Non-declined chord: never empty (`:520`). Declined chord whose note list is empty: `kept_gems` returns empty; the loader refuses it earlier (`:336`).

Splits (own lines): 1. "does a press with no gems get sent" is answered in the keys route (`play_chart.py:937`) and not answered in the kit route (`:1150-1156`, `kit_tools.py:841-859`, `press_schedule.ts:376-378`). Same question, two answers.

Quote checks: Q12's answer text and the L15/L50 quotes are in the 2026-11-08 player audit; I did not open those files (outside what V13 needs), so I leave them unchecked here. The "first wave found LS-G4 had 9 declined chords" claim is unchecked.

Open: whether a real chart at default settings gives such a chord (open: needs a `hydra_replay schedule` run on a real chart).

## F5-wave2-08 (main, K3): the jump-back and stall checks are written three times

Verdict: **holds with changes**. Homes and edges are right. The change: "written three times" counts Python's `StoppedCheck` once, but it is one shared owner used by more than the play route. The "three homes" for the play route are right; across `tools` the Python check is used at `play_chart.py:874,912`, `live.py:174` (`wait_until`), `sp_watch.py:123` and `watch_window.py:281`, which the candidate does not mention.

Homes found at f70b623ac:
- `tools/ch_probe/experiments/live.py:76-99` `StoppedCheck.check`: jump back when `raw_s < last_raw_s - JUMP_BACK_S`; a changed clock resets the timer; frozen when `now_s - last_move_s > STALL_S` (strict `>`). Constants at `:61` (5.0) and `:65` (1.0).
- `tools/ch_mcp/agent/press_schedule.ts:953-969` `stopFor`: cap, then `clockMs < lastClock - jumpBackMs`, then a changed clock resets, then `wallMs - lastMove > stallMs` ("frozen"). Its comment at 950-952 says "the jump back and the stall follow in live.StoppedCheck's order".
- `tools/ch_mcp/agent/kit.ts:1294-1312` `armStallTimer`: `quiet = now - p.lastFrameWall`, `if (quiet >= p.stallMs)` stop with reason "frozen". `lastFrameWall` is set per frame at `kit.ts:1207`. Comment at 1290-1293: a game that stops calling Update would never stop the play, so this timer stops it.
- `stall_ms` and `jump_back_ms` come from the same Python constants: `play_chart.py:1162-1163` sends `live.STALL_S` and `live.JUMP_BACK_S`.

Where they differ, the input: (a) no frame arrives for exactly `stall_ms` of wall time: kit.ts stops (`>=`). (b) the clock holds the same value for exactly `stall_ms` while frames keep coming: `stopFor` and `StoppedCheck` do not stop (`>`); they stop one tick later. (c) frames arrive, clock stuck: only `stopFor`/`StoppedCheck` (second question). (d) no frames: only the timer, since `stopFor` runs per frame (and Python's check runs only per read).

| Input | live.py StoppedCheck | press_schedule.ts stopFor | kit.ts timer |
|---|---|---|---|
| clock held exactly 5000 ms | no stop | no stop | n/a (frames still come) |
| clock held 5000.01 ms | stop | stop | n/a |
| no frame for exactly 5000 ms | not asked | not asked | stop |
| jump back exactly 1000 ms | no stop (`<`) | no stop (`<`) | n/a |

Splits (own lines): 1. Edge `>` against `>=` at `stall_ms` between the clock-held check (live.py:95, press_schedule.ts:965) and the no-frame timer (kit.ts:1303). Each answers a different question by the code's own comments (song clock stuck, per live.py's docstring "The song clock has not moved for more than STALL_S seconds"; no frame at all, per kit.ts:1290-1293), so by the brief's second check it is "two questions with the same stop word", not yet "one question with two answers". Not the Star Power end.
2. The stall number 5 s and jump 1.0 s have one home (`live.py:61,65`); the TS side reads them from the message, so no second number.

Quote checks: no user quote. The finder's history claim (ae03930c1, D51, "go with recommended answers to everything") belongs to the report's history section and was not part of this candidate's claim; not checked here.

Open: none for the reading.

## Count

5 verdicts: F5-wave2-04 holds; -05 holds; -06 holds with changes; -07 holds; -08 holds with changes. Side notes: none in this batch. Total 5.
