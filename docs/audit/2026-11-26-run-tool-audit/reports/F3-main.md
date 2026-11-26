# F3 main: what each chord pays and how things are numbered

Task RTA-F3-main, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, ref main (f70b623ac). Every line number below is from `git show f70b623ac:<path>`. Every claim is "by reading"; I ran nothing.

Short version. Main has no copy of the engine's pay rule: no tool file adds up Star Power points or prices a backend row. Main has three real findings. First, activation numbers: the tool writes them from 0 in the schedule file and prints them that way, while the screen and the tool's own game-side lines count from 1. Second, the multiplier check in `sp_compare.py` redoes the doubling that the engine already stores as `multiplier_shown`, and the score JSON the tool reads leaves that value out. Third, the side of the Star Power end that a chord is paid on is answered in four places (engine, C++ schedule, Python player, TS picker) plus a game-side line in the compare tool; they agree on the edge today.

## F3-main-01: activation numbers, from 0 in the file and from 1 on the screen (K2)

Ref main. Question: "what number does this activation carry, where it is written or printed?"

Homes:
- The screen. `src/app/preview_view.cpp:803`: `box.header = "Next: activation " + std::to_string(i + 1) + " of " ...`. `src/pathbuilder/pb_text.cpp:84`: `"Activation " + std::to_string(i + 1)`. `src/ui/paths_tab.cpp:309`: `"Activation " + std::to_string(a.number)`. The brief states the screen counts from 1; these three lines are that.
- The schedule file's activation list. `tools/replay_schedule.cpp:488`: `one["index"] = a;`, where `a` is the loop position over `acts` (line 485), so from 0. The comment at :477 is `std::map<int64_t, size_t> act_number;  // act tick -> place in path order`.
- The schedule file's other activation numbers, all from the same 0-based `a`: chord row `paid_by[].activation` (:537, from `act_number`), chord row `reads[].activation` (:754).
- The squeeze numbers inside an activation: `tools/replay_schedule.cpp:422` `{"index", k}`, from 0; refusals at :409, :753, :835 print "the activation at <tick>'s squeeze <k>" (the activation is named by tick, the squeeze by its 0-based k).
- The player reads the file's numbers unchanged: `tools/ch_probe/experiments/play_chart.py:382` (`Activation(act["index"], ...)`), and prints them at :323 (`f"squeeze {k} of activation {act['index']}"`) and :325 (`activation {act['index']}`), so from 0.
- `tools/ch_mcp/sp_tools.py:543` and :551: `f"ready for activation {act.index}: ..."`, where `act` is the schedule's `Activation` (`play_chart.py:242-250`), so from 0.
- `tools/ch_mcp/sp_tools.py:568`: `f"  activation {act.number} at ..."`, where `act` is `sp_compare._Activation`. Its own comment, `sp_compare.py:265`: `number: int          # 1-based, in the order the game made them`. Numbered in `find_activations` at `sp_compare.py:301` (`len(found) + 1`).
- `tools/ch_probe/experiments/sp_compare.py:616`: `f"path activation {k + 1} (act_tick ...)"`, the path's activation counted from 1; its report lines at :510-:637 print the game's `act.number` from 1.
- `tools/replay.cpp:881` and its help text (:132): `--index N` "picks the entry of that file's "paths" array (default 0)", a path number from 0. `tools/ch_probe/experiments/play_chart.py:6` hands the user `--index N` too. A third meaning of "index", on the same command line.
- Chord numbers: `tools/replay.cpp:479` writes the engine's `ReplayChord::index` as the chord's `index` (the position in `song.sequence`, from 0); every tool prints "chord N" from that (`replay_schedule.cpp:542`, `sp_compare.py:280`, `play_chart.py:508` and others). I found no screen text that numbers a chord, so I have no screen number to set beside it. I searched `src/app`, `src/ui`, `src/pathbuilder` for `ctivation` and `chord` with `to_string`.

Table (one chart, two activations):

| Where it is printed | First activation | Second activation | Base |
|---|---|---|---|
| Screen, Preview "Next: activation" | 1 | 2 | 1 |
| Schedule file `activations[].index`, `paid_by[].activation`, `reads[].activation` | 0 | 1 | 0 |
| `play_chart.py:323,325` messages | 0 | 1 | 0 |
| `sp_tools.py:543,551` "ready for activation" | 0 | 1 | 0 |
| `sp_tools.py:568` "activation N at" | 1 | 2 | 1 |
| `sp_compare.py` "Activation N at clock" / "path activation k+1" | 1 | 2 | 1 |
| `hydra_replay --index` (path number, not activation) | 0 | n/a | 0 |
| Edge: a chart with no activation | no line | no line | n/a |
| Edge: game made more activations than the path | the game's `number` runs past the path's count (`sp_compare.py:610`, `range(max(len(game), len(path)))`) | | 1 |

Splits, each its own line:
- Split A: `sp_tools.py:543/551` prints activation 0 where `sp_tools.py:568` prints activation 1 for the same first activation, in the one tool file. Each says its own base only by the field name (`index` vs `number`); `ready_lines` (:530) and `_activation_line` (:556) are two sections of one tool's reply (`sp_tools.py:289-292` and :332).
- Split B: the schedule file and the player's messages (from 0) against the screen (from 1) for the same activation.
- Split C: `sp_compare.py:616` ("path activation {k + 1}") against `play_chart.py:325` ("activation {act['index']}"): the same path activation, 1 against 0.

Kind: K2 (two homes, two answers). Whether a chart exists where it matters: any chart with an activation shows it in the first line of the tool's output.

## F3-main-02: the multiplier check redoes the doubling the engine stores (K1, with K5-like edge)

Ref main. Question: "what multiplier does the game's disc show after this chord is hit?"

Homes:
- Engine owner. `src/core/replay.h:200-203`: `// multiplier_after, doubled when in_sp (shown_multiplier): doubled only when Star Power paid this chord something. It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends.` The field is `ReplayChord::multiplier_shown`, set at `src/core/replay.cpp:189` (`shown_multiplier(row.multiplier_after, row.in_sp)`), with `shown_multiplier` at `src/core/timing.cpp:29` and `kStarPowerMultiplier` in `src/core/timing.h`. The Preview screen reads it (`src/app/preview_view.cpp:250`, comment `src/app/preview_view.h:231`: "the game's disc once the chord is hit (ReplayChord::multiplier_shown)").
- The score JSON the tool reads. `tools/replay.cpp:479-492` writes `multiplier`, `multiplier_after` and `in_sp` per chord and does not write `multiplier_shown`. So this is a value the engine works out and keeps, and no tool reads it: carry out. Searched: `git grep multiplier_shown f70b623ac -- src tools` finds only src files.
- The compare tool. `tools/ch_probe/experiments/sp_compare.py:647-649`: `_expected_multipliers(chord)` returns `{chord["multiplier"] * factor, chord["multiplier_after"] * factor}` with `factor = sp_multiplier() if chord["in_sp"] else 1`. `sp_multiplier()` (:170-175) reads `kStarPowerMultiplier` out of `src/core/timing.h` with a regex (`header_int`, :152-163). Used at :520, :528, :561 (the flip and halving checks, `base * sp_multiplier()`) and :707 (`want = chord["multiplier"] * (sp_multiplier() if chord["in_sp"] else 1)`).
- Its own words for the tolerance: `sp_compare.py:664-673`: "One chord of lag either way is allowed, because a 4 ms poll can land on either side of a credit." The loop at :697 builds `accepted` from chords `i-1`, `i`, `i+1`.

Table (chord with combo multiplier m before and m' after, doubling factor 2):

| Case | Engine `multiplier_shown` | `_expected_multipliers` accepts |
|---|---|---|
| Chord not in SP | m' | {m, m'} (same chord) |
| Chord in SP | 2m' | {2m, 2m'} |
| Chord just after SP ends (not `in_sp`) | m' | {m, m'}, plus the neighbours' sets |
| Neighbour chord is in SP and this one is not | m' | also accepts the neighbour's 2m or 2m' (the "lag") |
| First chord of the song (no chord before) | m' | {m, m'} only (`0 <= n` test at :698) |
| Last chord | m' | read on the row `_points_landed_row` finds (:681-687) |

Splits, each its own line:
- Split A: the engine's answer is one number per chord (`multiplier_after` doubled); the tool accepts up to six values per chord (two per chord for three chords). The extra values (`multiplier` before the hit, and the neighbours') exist only in the tool.
- Split B: the doubling is done twice: `shown_multiplier` in the engine and `* sp_multiplier()` in `sp_compare.py` (:520, :528, :561, :649, :707). One reads `kStarPowerMultiplier` as C++; the other reads the same header by regex.
- The "lag" is the tool's own tolerance. I found no ruling in the files I read that names it; D319 is F4's. Not graded here.

Kind: K1/K2 (copy of an engine answer, the tool's edges wider than the engine's).

## F3-main-03: which side of the Star Power end a chord is paid on (K1, shared with F1 and F2)

Ref main. Question: "is this chord paid by Star Power, given where the end is?"

Homes:
- Engine. `src/core/backend_value.h:26-28`: `// The SP walk pays every chord at or before the SP end (the window is inclusive at the deactivation node), before any backend pricing happens.` `inline bool paid_by_sp_walk(double offset_ms) { return offset_ms <= 0.0; }`. By tick (:34): `after_sp_end(chord_tick, end_tick)` is `chord_tick > end_tick`. The row's answer is `paid_by_sp(...)` (:63), "The one yes/no for 'inside SP'". The replay stores each window's payment in `ReplayChord::paid_by` (`src/core/replay.cpp:~180`, `row.paid_by.push_back(ReplayPayment{...})`) and `in_sp`. How much a row pays is `backend_row_value` (:45), which also holds the 3 ms leeway for counted or uncounted backends (the ruling quoted in `briefs/common.md`; not a second end).
- C++ schedule, `tools/replay_schedule.cpp:1002-1022`: a chord paid inside (reads engine `c.paid_by`) before an end moved earlier is judged by that end when `c.ms <= moved_end` is false (:1015). Its comment: "SP-29 would pay a hit at its own time without Star Power." The tool's `moved_end` is its own number (`ms_of(*d) + final_shift[a]`); only "paid inside" comes from the engine list.
- C++ band edges, `replay_schedule.cpp:131-139`: `end_band` ends at the end inclusive (`from_strict = false`), `late_gem_band` starts at the end and is strict (`true`), so a hit on the end's own frame is inside. The `sqout_late_notes` late gems come from `core/scoring.h` (:918).
- Python player, `tools/ch_probe/experiments/play_chart.py:590-604` (`moved_band`): "a strict lower edge is one (a hit on the end's own frame is paid inside, SP-29)". Copies the C++ band edges.
- TS picker, `tools/ch_mcp/agent/press_schedule.ts:56-57, 299`: `b.from_strict ? ms <= b.from_ms : ms < b.from_ms`; "to_ms is inside, from_ms is inside unless from_strict".
- Compare tool. `sp_compare.py:571-596` (`_check_end_chord`): Hydra's last chord is the last with `c["in_sp"]` between `act_tick` and `deact_tick` (engine `in_sp`, tick-bounded by the tool); the game's is the last whose first press `earliest_ms <= end_ms` (:590). Its own words (:573-576): "The last chord the game paid inside this Star Power against Hydra's deactivation chord (D319 item 2)."
- `ends_sp` on each chord row (`replay_schedule.cpp:547`, from `sp_ends`, filled from `Activation::window_end_tick()` at :493) is read into the player's `Chord` (`play_chart.py:237,381`) and read nowhere else under `tools/ch_mcp` or `tools/ch_probe` that I searched (grep `ends_sp` over play_chart, kit_tools, game_tools, bot_run, press_schedule.ts, sp_compare, sp_tools).

Table (chord at offset d ms from the SP end, d = chord ms minus end ms):

| Input | Engine `paid_by_sp_walk` | C++ `end_band` / `late_gem_band` | `press_schedule.ts` | `_check_end_chord` game side |
|---|---|---|---|---|
| d = -1 | paid | inside | inside | counted (`<=`) |
| d = 0 exactly | paid | inside (`to_ms` inclusive; late band is strict, so not late) | inside | counted |
| d = +1 | not paid | outside | outside | not counted |
| d = +3 (backend leeway) | uncounted-backend question only, not the end | outside | outside | not counted |
| Missing deactivation tick | no window end | `final_link` null, chord plain (:995, :1016) | n/a | "Hydra pays no chord inside" fails (:581) |

No split found at the edge. The splits to report are about homes: the rule "at or before the end is paid" has the engine, C++ bands, Python `moved_band` and TS `inBand`, each stating the edge for itself (F1/F2 own the bands; named here because pay is the question). The game-side line in `_check_end_chord` uses `earliest_ms`, the first press, not the judge time, so it answers "was a press made by the end", not "was it judged by the end". I did not check which the game uses; that is a Clone Hero fact for F2/F4.

## F3-main-04: pay a squeezed-out chord's late gem gets (K1-ish, the schedule reads engine multipliers)

Ref main. Question: "which gems of a squeeze-out chord are paid outside Star Power, and at what multiplier?"

Homes:
- Engine: `sqout_late_notes(chord, rules.sqout_rule)` (`src/core/scoring.h`, named in the schedule's own comment `replay_schedule.cpp:290,911-918`) and each `ReplayNote::multiplier` (`replay_note_json`, :369).
- Schedule, `replay_schedule.cpp:284-312` (`squeeze_out_inside_groups`): refuses the chord when the lowest late-gem multiplier is below an inside gem's (`highest > lowest_late`, :304). The refusal text is its own words: "Hydra assumes an order no press gives, since the late gem goes last; this is a question about Hydra's path for the user, not a player bug". The comment (:284-291) quotes `_squeeze_out_inside_groups` in `play_chart.py`, "moved", and names design point 5 of `docs/superpowers/plans/2026-11-07-player-limits.md`.
- `press_groups` (:264-282), moved from `_order_groups` in `play_chart.py`: orders gems low multiplier first. The same pay order appears again in the player (`play_chart.py` `_order_groups`, as the comment says it was moved; whether the Python copy still exists I did not check, outside F3's question), and in the TS picker as the order the schedule gives.

Table:

| Input | Answer |
|---|---|
| Late gem x2, inside gems x2 | one inside group, late gem separate (:311) |
| Late gem x1, inside gem x2 | refusal (`highest > lowest_late`) |
| Late gem multiplier equals inside highest | no refusal (`>` not `>=`) |
| Empty `late` list | `press_groups` over all gems (:299) |
| Empty `inside` | `{}` returned (:298), so only the late press |

This reads the engine's multipliers rather than computing them; I list it because it is the one place on main where a tool decision depends on the pay of a gem. Only the comparison and the refusal are the tool's.

## Scout lines

- C18 (`pay_changes`): branch only (`git grep -w pay_changes f70b623ac -- tools src` finds nothing; it exists at `a1f07c97:tools/replay_schedule.cpp:506`). Main has no function that answers "does moving this press change what Star Power pays". Nearest main homes searched: `replay_schedule.cpp:1002-1022` and `:284-312` (F3-main-03, -04).
- C19 (`overage`): branch only (`a1f07c97:tools/replay_schedule.cpp:1531,1553`). Searched main in `tools/` for `overage`, `pay_change`, `pay change`: nothing. The branch's header claim (:435) about it being read by nothing under `tools/ch_mcp` or `tools/ch_probe` I did not re-check, since it is branch only.
- C20 (activation index): found, F3-main-01. Verified: `replay_schedule.cpp:488` (0-based), `sp_tools.py:543,551` (0-based), `sp_tools.py:568` (1-based), screen `preview_view.cpp:803` (`i + 1`). The scout's line numbers hold.
- C21 (`sp_compare.py` multiplier check vs engine `multiplier_shown`): found, F3-main-02. The scout's `replay.h:203` and `timing.cpp:29` are right.

## Side notes

- `tools/ch_mcp/compare_scorestats.py:73-74`: `notes_accent_ghost = final["notes"] + final["accent"] + final["ghost"]`, a sum of three engine fields the tool adds itself, compared with the game's "earned" figure (:175 area). Pay-related; F4 owns the pass line. I did not check whether the engine has a function for that total.
- `tools/ch_mcp/compare_scorestats.py:80`: `activations=len(score["activations"])`, counts the engine list; fine as a count.
- `sp_compare.py:152-175` `header_int`/`sp_multiplier()`: a Python regex reads a C++ constant (`kStarPowerMultiplier`) out of `src/core/timing.h`. If the line is reworded, the tool stops with a ValueError; no hidden copy. Noted because another tool constant could be read the same way.
- `play_chart.py:237,381`: `ends_sp` read into the player's chord and used nowhere I searched. Possibly dead on main.
- The scratch file `rs.cpp` in the shared scratchpad folder was overwritten by another agent while I was working (my line numbers changed from one read to the next). I re-extracted every file into my own folder, `.../scratchpad/f3main/`, and every line number above is from that copy, checked with `grep -n` against `git show f70b623ac:<path>`. Another agent writing the shared scratchpad names is a risk for any report that cites lines from it.

## Homes not reached

- `tools/ch_mcp/kit_tools.py`, `bot_run.py`, `game_tools.py`: I grepped them for activation, multiplier, paid, in_sp, index+1 and found no pay or numbering home beyond `game_tools.py:249` (flattens `activations[].squeezes`, no number written) and the frame-multiplier setting (a settings.ini value, unrelated to score). I did not read them whole.
- `tools/ch_mcp/agent/press_schedule.ts`: grepped only for pay, activation and multiplier words (none found) and read lines 56-57, 299 for the band edge. Not read whole.
- `src/core/scoring.h` `sqout_late_notes` body: named in the schedule's comments; not opened.
- The ADRs 0011, 0013, 0014, 0021, 0023, the decision log D318 to D339, and the session cards: not read, for budget. The ruling file line quoted in `briefs/common.md` was taken from there, not re-opened. So I cannot say whether any filed ruling covers how activations are numbered in the tool's text; I found none by reading only the code.
- `git log` history for the numbering lines: I ran `git log -S` for a few lines (`one["index"] = a` added in 3b23d8f1a; `len(found) + 1` in 90aad8088) but did not open those commits' messages for the session or approval.
