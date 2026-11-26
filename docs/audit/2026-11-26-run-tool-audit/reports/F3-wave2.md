# F3 second wave: pay and numbering

Task RTA-F3-wave2, session 75aa6e2a-9bbd-496d-9cef-5c37805af1e6, agent ad51b14ee592e41c1. Family F3. Main is f70b623ac, branch is a1f07c97. Every claim is "by reading"; I ran nothing. Main files were read from `git show f70b623ac:<path>` copies in my scratch folder; branch files from `git show a1f07c97:<path>`.

I read the first-wave reports `F3-main.md` and `F3-branch.md` first. Short version of what is new:

- The four main files (`kit_tools.py`, `bot_run.py`, `game_tools.py`, `press_schedule.ts`, plus `agent/kit.ts`) print no activation number at all. They number chords (from the file's own `index`, from 0) and name a path by its file number (from 0). So F3-main-01's list of activation numbers is complete for these homes.
- One filed ruling touches the numbered line: the 2026-11-11 "Keep it" on the `ready for activation` line. It does not say which base the number uses.
- No filed ruling, decision-log item (D318 to D339) or ADR says how an activation, chord or path is numbered. One plan (not a ruling) states a convention.
- F3-main-04's refusal is, under the default rule, the same test as "this chord straddles a multiplier step". Under the other rule it never fires.
- F3-branch-02's squeezed-out rows cannot be reached by reading: every chord that reaches `pay_changes` passed `early_move_refusal` twice in the same call, and a squeezed-out chord is refused there by every route I traced. A different chord class (a chord after the squeezed-out one) is reachable and the first wave did not say so.

## F3-wave2-01 (K2): a path is numbered from 0 in the run tool's text and from 1 in the store; no screen text numbers a path

Ref main (the branch's diff holds none of these lines).

Question each home answers: "what number names this path?"

Homes:
- `tools/ch_mcp/game_tools.py:455-471` `path_index_refusal`. Its docstring: "Why a run asked for path `path_index` may not play the schedule `doc`... The schedule's `path_source` is the one record of its path (tools/replay.cpp, cmd_schedule writes it); a schedule without one is refused, because its path is unknown (D318 item 4)." It prints "was made from path {index} of {file}, but path_index is {path_index}". The number is the file's `path_source.index`, written at `tools/replay.cpp:522` and `:690` from `--index`; the help text at `tools/replay.cpp:132` says `--index` "picks the entry of that file's "paths" array", default 0.
- The store. `docs/adr/0031-the-store-keeps-one-record-per-chart-and-profile.md:52`: "`record_paths` holds the record's kept paths, ranked from 1". `prepare_record` "ranks from 1" (same ADR).
- The screen. `docs/agents/ui-testing.md:125` says the Paths tab's path buttons are `##path<i>` "(0-based)" and activation rows `##act<i>` "(1-based)". That is a widget id, not text a person reads. `src/ui/paths_tab.cpp:207-229`: a path button's visible text is its notation title, timing and detail; I found no "Path N" label. I searched `src/ui` and `src/app` for `"Path `, `Path #` and the path button text; the hits were the Path Builder window name, the "Path report" window and the "Path Index" heading, none of which number one path.

Table (a chart with three kept paths):

| Where it is written | First path | Second path | Base |
|---|---|---|---|
| `hydra_replay --index`, the file's `path_source.index`, `path_index` and the refusal text | 0 | 1 | 0 |
| Store `record_paths` rank (ADR 0031) | 1 | 2 | 1 |
| Paths tab button id `##path<i>` | 0 | 1 | 0, not shown as text |
| Edge: `path_index` of 0 where the schedule has no `path_source` | refused ("no path_source index") | | n/a |
| Edge: `path_index` not a whole number or a bool | refused (:461-462) | | n/a |

Split A: the refusal text "path 0" for the first path of a dump file, against the store's "rank 1" for the best kept path. I did not check whether a dump file's `paths` array is in rank order, so I do not say they name the same path. Only the base differs, by reading.

No user word on this base. D318 item 4 (decision log line 1835) holds only that `ch_run_chart` gets a `path_index` and refuses a wrong path ("All of it (Recommended)").

## F3-wave2-02 (K2, changes F3-main-01): the numbered "ready for activation" line has a filed ruling on it that does not name its base

Ref main. First-wave id: F3-main-01 (its Split A).

Homes and their words:
- `tools/ch_mcp/sp_tools.py:543` and `:551`: `f"ready for activation {act.index}: ..."`. `act` is the schedule's activation; its `index` is the file's 0-based place. Commit `92647d321` (2026-11-11, "F6: the Star Power watch's ready test reads the game's own half (+0x1B8) ...") added the line.
- `tools/ch_mcp/sp_tools.py:568`: `f"  activation {act.number} at ..."`, `sp_compare.py:265` comment "1-based, in the order the game made them".
- The ruling. `docs/agents/rulings/clone-hero.md` line 59, under `## Confirmed` (2026-11-11, session a828b0ca): the user chose "Keep it (Recommended)" to a question whose text gave the line as "ready for activation 2: Hydra ready at 120,450 ms (the schedule's sp_ready_ms); the game first ready at 120,463 ms (...)", and the search window "from the previous activation's chord (or the song start) up to this activation's own chord". The example shows "activation 2" and does not say whether that is the second activation or file index 2. The card keeps the choice label and the start of the question, as the preamble says.
- The only written convention is a plan, not a ruling: `docs/plans/2026-11-25-squeeze-same-pad-order.md` lines 21-23, "Hydra's screen counts activations from 1 (row P39). The `hydra_replay` files count from 0... In this plan "activation N" always means the screen's number. A file's number is always written "file index N"." Its table line 400 says the plan's reviewer reads each number against this rule.
- The session card `docs/sessions/2026-11-26-75aa6e2a.md` lists "activation numbering" as a topic and holds no user words on it.

Table (a path with two activations):

| Line | First | Second |
|---|---|---|
| `ready for activation` (sp_tools.py:543, :551) | 0 | 1 |
| `activation N at` (sp_tools.py:568) | 1 | 2 |
| The user's example in the ruling | the text says "activation 2", no base | |
| Edge: activation whose chord is not in the schedule | `ready for activation 0: ...; its chord ... is not in the schedule` (:543) | |
| Edge: no activation in the path | no line | |

Not found: any ruling, D-item (D318 to D339 read by heading and by search for "number", "index", "activation N") or ADR (searched `docs/adr` and `CONTEXT.md` for activation near number, index, label) on the base of an activation number. Cards searched: the `docs/sessions/index.md` lines and the card files by grep for "from 1", "0-based", "1-based", "activation number", "activation index"; hits were about other things (the Paths tab timeline numbers in `docs/audit/2026-10-03-fix-decisions.md:1092`, D257's row numbering) and none set a base for the tool's text. `docs/agents/ui-testing.md:125` and `:156` state the screen rows as 1-based and "an activation's band... by its index from 0" for the test ids.

## F3-wave2-03 (K1, changes F3-main-04): the squeeze-out refusal is one engine question asked through a tool-side comparison

Ref main. First-wave id: F3-main-04.

Question: "does this squeezed-out chord pay its late gem at a lower multiplier than a gem pressed inside Star Power?"

Homes:
- Engine, which gems are late: `src/core/scoring.cpp:27-40`. Its comment: "The squeeze-out rule's one body: which notes the game pays outside Star Power when a chord is squeezed out. FirstNote takes note 0 only; WholeChord takes every note." `sqout_pays_outside(place, rule)` is `place == 0 || rule == WholeChord`; `sqout_late_notes` collects those places from `chord.note_list(true)`. `src/core/rules.h:19-22`: "Which notes of a squeezed-out chord lose their SP doubling. FirstNote -- only the first note in base-sorted order (the default). WholeChord -- every note in the chord." The tool calls it (`tools/replay_schedule.cpp:918`).
- Engine, each note's multiplier: `category_scores` (`src/core/scoring.cpp:55-58`): `combo += 1; combo_multiplier = to_multiplier(combo)` per note in `note_list(true)` order, so the multiplier never falls from place 0 up. `ReplayNote::multiplier = own.multiplier` (replay.cpp, the loop over `ordering`). The chord total row holds `multiplier` and `multiplier_after`, and `MultiplierStep` / `multsqueeze_gain` own "the chord straddles a multiplier step" (`src/core/scoring.h:139-144`, `src/core/model.cpp:385` "Every chord of any size whose notes straddle a multiplier step").
- Tool: `tools/replay_schedule.cpp:292-312` `squeeze_out_inside_groups`: `lowest_late` is the minimum multiplier over the late places, `highest` the maximum over the gems it sends (inside); the refusal fires when `highest > lowest_late`. The gem multipliers are `mults[i]`, filled at :513-514 from `ReplayChord::notes[].multiplier`, so the engine's own values.

Table (the two rules; gems in place order have non-decreasing multipliers):

| Case | Engine late set | Tool result |
|---|---|---|
| FirstNote, all sent gems share one multiplier (no step crossed among them) | {place 0} | no refusal; inside groups from `press_groups` (:311) |
| FirstNote, a sent gem at a place above 0 has a higher multiplier than place 0 | {place 0} | refusal (:304-309) |
| WholeChord | every place | `inside` is empty, returns `{}` at :298; no refusal can fire |
| FirstNote, one-note chord | {place 0} | `inside` empty, returns at :298 |
| Declined chord whose kept gems leave out place 0 | {place 0} | refused earlier at :926-931 (`late_left_out`), before the multiplier test |
| Declined chord whose kept gems stop before the step that the full chord crosses | {place 0} | no refusal (the tool tests only the sent gems) |
| Late gem multiplier equal to inside highest | | no refusal (`>`, not `>=`) |

Under the default rule the refusal is the same as "the sent gems of this chord straddle a multiplier step", a question the engine answers for the whole chord (`multiplier` vs `multiplier_after`, `MultSqueeze`). The tool does not read those; it recomputes from per-note values over the sent gems only, so a declined chord's answer can differ from the whole chord's (row 6). The refusal text carries its own claim, "Hydra assumes an order no press gives, since the late gem goes last"; the code that produces it is `highest > lowest_late` and nothing in the engine states that order. I did not check whether the game orders by press; that is a Clone Hero fact for the main session.

## F3-wave2-04 (K2, changes F3-branch-02): the squeezed-out chord is kept out of `pay_changes`; the chord after it is not

Ref branch (a1f07c97). First-wave id: F3-branch-02 (its note "probably never in `moved_to`").

I traced every path to `pay_changes`. It has one caller in `tools/`, `tools/replay_schedule.cpp:1536`, which loops over `moved_to`. Tests call it directly (`tests/test_replay_schedule.cpp:2919-2956`). `git grep -w "pay_changes\|PayChange\|moved_to" a1f07c97 -- tools src tests` finds nothing else (the `moved_to` in `src/parse/note_shuffle.cpp:26` is an unrelated function).

`moved_to` is written in one place, `:1369` (`for (size_t m : members) moved_to[m] = judged_ms(m);`), at the end of `move_in_order`, and `members` only grows after the member passes `early_move_refusal(facts_of(j))` at :1331. After each placement every member is checked again at :1350-1353 with `phrase_changes_side` filled. A refusal runs `undo()` and returns without writing `moved_to` for that run.

`early_move_refusal` (:486-502) refuses: no press (`!f.pressed`, also when the chord is in `refused`), rule `anchor`, rule `needs_no_timing` or any rule starting `squeeze`, rule `sp_end` or `inside_moved_end`, any other non-plain rule, an activation on the chord, an end read after it, an end on its chord, an end that moves with it, and an SP-phrase-end chord whose move crosses an activation's start or end.

The squeezed-out chord is in `squeeze_at` (keyed by `Activation::squeeze_chord_tick`, `src/core/model.cpp:819-821`, which returns `sqout_tick` for a SqOut). In the press builder (`:1034-1131`) each chord in `squeeze_at` gets one of: refused (:1043-1046, :1063-1065, :1072-1075, :1093-1099 and the `squeeze_out_inside_groups` refusal), rule `needs_no_timing` (:1057), rule `squeeze_out_inside` (:1110) or rule `squeeze_out_late` (:1119). A chord that is both a lead and a squeeze is refused at :1043. So every route gives the chord a rule or a refusal that line 488-490 turns away. Result by reading: a squeezed-out chord (position `Exact`, `src/core/backend_value.h:16-24`) never reaches `pay_changes`. F3-branch-02's rows 3 and 4 for the squeezed-out chord itself are rows for a chord the file never asks about. Row 3's engine-vs-branch split (`-value` against the engine's own loss of `sqout_sp_points`) is therefore not reached.

What does reach it, and the first wave did not separate: a plain chord whose position is `After` (past the squeezed-out chord). Engine side: `src/core/replay.cpp:171-181` calls `paid_by_sp` with the row's position; `backend_row_value` returns 0 for `After`, so the chord's `paid_by` is empty and its path pays it 0, while each `ReplayNote::sp_points` still holds the note's full share (replay.cpp:142 `note.sp_points = own.sp`). Branch side: `pay_changes` sums those full shares (:509) and, when the move puts the chord inside a span, `paid` is false and `now` is true, so it writes `into_sp` with the full sum (:516-517). Whether a plain After chord can be judged at or before `ms_of(deact) + final_shift`: it follows the squeezed-out chord, which is itself a backend row past the end (`Activation::display_backends`, model.cpp:869-876, "Nothing past a squeezed-out note can be a backend: the sqout note is hit after SP has ended"). A same-pad move places a chord anywhere in `[first_judge_ms, min(last_judge_ms, judged now)]` (:1339-1340) and nothing there compares it with the squeezed-out chord's own late press. I found no input that proves it reachable and none that rules it out, by reading.

Table (a moved plain chord and an activation span (start, end]):

| Chord position (engine) | Moved from outside to inside | Moved from inside to outside |
|---|---|---|
| Before the squeezed-out chord, paid by the window | not the case (already inside) | `out_of_sp`, `-value`, `value` = full notes' sum = the engine's own `sp_points` |
| Ordinary, outside every window | `into_sp`, `+value` | not the case |
| After the squeezed-out chord | `into_sp`, `+ full sum`; the path pays 0; row reachable only if its judge time can reach `<= end_ms` | not the case (never paid) |
| The squeezed-out chord (Exact) | never asked (refused earlier) | never asked |

## Scout lines

- C18 (`pay_changes`): the squeezed-out part is settled: not reached (F3-wave2-04). The start-edge part is unchanged from F3-branch-03; I added nothing to it.
- C20 (activation index): found again, now with every home in the four main files listed. Candidates F3-wave2-01 (path number) and F3-wave2-02 (the ruling and the plan convention).
- C21 (`sp_compare.py` multiplier check): not in my homes this wave; first-wave F3-main-02 stands.
- Brief line: `sqout_late_notes` against F3-main-04: found, F3-wave2-03.
- Brief line: `early_move_refusal` and `pay_changes` paths: found, F3-wave2-04.
- Brief line: numbering in `kit_tools.py`, `bot_run.py`, `game_tools.py`, `press_schedule.ts`: no activation number printed in any of them (details under "Where I looked"); the one numbered thing is the path number (F3-wave2-01).
- Brief line: ruling on numbering: not found as a ruling on a base; the one ruling that shows a numbered line is under F3-wave2-02.

## Where I looked (the four main files)

I grepped `kit_tools.py`, `bot_run.py`, `game_tools.py`, `press_schedule.ts` and `agent/kit.ts` for `activation`, `squeeze {`, `path`, `index`, `i + 1`, `+ 1`, `chord` in f-strings, template strings, `raise` and `fail(` lines. What a person reads and names a thing:

- `game_tools.py:226-238`: "declined: chords 854 (...)" and "dropped: chords ...": chord `index` from the file (0-based position in `song.sequence`, `tools/replay.cpp:479`).
- `game_tools.py:279-281`: "chord {anchor_chord} pressed ... for the squeeze-in at chord {chord}": chord indexes; no squeeze number and no activation number.
- `game_tools.py:313`: "end read after chord {index}". Its docstring (:297-304) names the schedule's `reads`; no activation number.
- `game_tools.py:342-345`: "chord {n} granted {amount} before chord {m}".
- `game_tools.py:369-399`: "chord {n} in/out (...)", "order: chords ...". Chord indexes.
- `game_tools.py:469`: "made from path {index}" (F3-wave2-01).
- `game_tools.py:1925`: "chords_sent = len({r["index"] ...})", a count.
- `kit_tools.py:745, 850` and `press_schedule.ts:372-374`: a press's `index` is the chord index; the ts message `needs a whole "seq" and "index"` has no number.
- `bot_run.py`: no chord, activation or path numbering in text a person reads. The matches were file names and error text.

So F3-main-01's list of "where an activation is numbered" has no more homes in these files. The chord number (0-based position in the chart's sequence) is printed everywhere; I found no screen text that numbers a chord (first wave searched `src/app`, `src/ui`, `src/pathbuilder`; I did not repeat it).

## Side notes

- `docs/agents/rulings/clone-hero.md:59` is the only ruling on a numbered line the tool prints, and its example text does not fix a base. Whatever number the line prints is a count of the user's example text, not a quote of the user's words.
- `game_tools.py:455-471`'s message "path_index is {path_index}" and "path {index}" use the same 0-based number as the user would type for `--index`; the user-facing word "path" with a 0 base has no other use in the repo text I read.
- `ReplayChord` still carries no chord-level Star Power value (F3-branch side note): `pay_changes` sums notes' `sp_points` and `ChordScoreRow::sp` is the engine's number (`src/core/scoring.h:104-108`). The sum is the same number by `scoring.cpp:78`/:70 (`sp = (kStarPowerMultiplier - 1) * value.paid` per note).
- `src/core/scoring.cpp:73` and `scoring.h:57-58` say `sqout_rule` decides which notes' doubling `sqout_reduction` takes; the schedule's late set (`sqout_late_notes`) and the engine's price (`sqout_reduction`) both go through `sqout_pays_outside`, so the two cannot differ on the set.

## Homes not reached

- `docs/audit/2026-10-03-fix-decisions.md` D318 to D339 were read by heading plus a full read of D318 to D322; D323 to D339 were searched for numbering and pay words only, not read whole.
- ADRs 0011, 0013, 0014, 0021, 0023 were not opened (F1's); I searched all of `docs/adr` for numbering words and found only ADR 0031's "ranked from 1".
- Session cards: searched by keyword over the index and the card files; I opened only `2026-11-26-75aa6e2a.md`. I did not open the other hits.
- `press_schedule.ts` and `agent/kit.ts` were grepped for text and numbering only, not read whole; `kit_tools.py` and `bot_run.py` likewise.
- Not checked: whether a dump file's `paths` array is in the store's rank order (F3-wave2-01).
- Not checked: any real chart where an After-position chord is moved across an end (F3-wave2-04); that needs a run.
