# Tip recheck: main f70b623ac to 59ad0c38b

One line per row: `<row id> | <file> | <verdict> | <one sentence>`. Moved line numbers are old to new. Rows with ref `branch` are included only when they name a main home on the list.

## Rows

L-F1-003 | src/core/model.h | moved | Same code, new line numbers: model.h:439 is now 443.
L-F1-004 | src/core/model.h | moved | Same code, new line numbers: model.h:439 is now 443.
L-F1-007 | src/core/squeeze_rating.cpp | moved | Same code, new line numbers: squeeze_rating.cpp:148 is now 150.
L-F1-010 | src/core/model.cpp | moved | Same code, new line numbers: model.cpp:797-801 is now 798-802; model.cpp:733-749 is now 734-750.
L-F1-011 | src/core/model.cpp | moved | Same code, new line numbers: model.cpp:733-749 is now 734-750.
L-F1-017 | src/core/backend_value.h, src/core/replay.cpp | changed, row changes | The engine now also pays a chord strictly after the end when the same-pad order forces it (forced_sp_points, scoring.cpp:192-232, fed into paid_by_sp at replay.cpp:203-209), so the row's case "chord after the end with an early press: engine says after the end, compare says paid" now has an engine in_sp of true for a squeezed-in chord; after_sp_end and paid_by_sp_walk themselves (backend_value.h:28,34) are unchanged.
L-F1-019 | src/core/model.cpp, src/core/squeeze_rating.cpp, src/core/squeeze_rating.h, src/search/graph.cpp | moved | Branch row; its main homes only moved: model.cpp meter_bars_at 735-749 is now 736-750 and graph.cpp:53-57 is the same.
L-F1-032 | src/core/model.cpp, src/core/model.h | moved | Same code, new line numbers: model.cpp:797-801 is now 798-802; model.cpp:735-750 is now 736-751; model.h:713-723 is now 723-733.
L-F1-033 | src/core/model.cpp | moved | Same code, new line numbers: model.cpp:735-750 is now 736-751.
L-F1-037 | src/core/model.cpp, src/core/model.h | moved | Same code, new line numbers: model.h:706-712 is now 716-722.
L-F1-038 | src/core/model.cpp | unchanged | The named lines and their functions are the same at tip.
L-F1-044 | src/core/model.cpp, src/core/squeeze_rating.cpp, src/search/engine.cpp, src/search/graph.cpp | moved | Same code, new line numbers: model.cpp:746-747 is now 747-748; engine.cpp:1092-1093 is now 1130-1131.
L-F1-045 | src/core/backend_value.h | changed, row changes | "A chord above the moved end: the engine does not pay it at the moved end" no longer holds for a squeezed-in chord or an earlier same-pad note, which counted_without_squeeze now counts through forced_sp_points (backend_value.h:43-46) and the engine's create_deactivated_path pays (engine.cpp:1335-1366); paid_by_sp moved to backend_value.h:72-76 with a new argument; the tool lines 1005-1022 are unchanged.
L-F1-048 | src/core/squeeze_rating.h | unchanged | The named lines and their functions are the same at tip.
L-F1-050 | tools/ch_mcp/bot_run.py, tools/ch_mcp/game_tools.py, tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: game_tools.py:272-310 is now 309-347.
L-F1-052 | src/search/graph.h | moved | Same code, new line numbers: graph.h:179 is now 188.
L-F1-059 | src/core/model.h | unchanged | The named lines and their functions are the same at tip.
L-F2-004 | src/core/model.cpp, src/core/model.h | unchanged | The named lines and their functions are the same at tip.
L-F2-005 | src/core/model.cpp | unchanged | The named lines and their functions are the same at tip.
L-F2-008 | src/core/model.cpp, src/core/model.h, src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:132 is now 159.
L-F2-011 | src/core/model.cpp | unchanged | The named lines and their functions are the same at tip.
L-F2-015 | src/core/backend_value.h, src/core/replay.cpp | changed, row still holds | The reasons and the case (a) 0 < offset < leeway still hold, but replay.cpp:177 (window opens) is the same code moved and the paid_by the tool reads (now replay.cpp:198-210) can also name a window for a forced chord past the leeway, a new case beside (a).
L-F2-016 | src/core/backend_value.h, src/core/replay.h | changed, row changes | The engine now has a price for a chord after the end that is not the chord's own whole sp: forced_sp_points sums only the forced notes' sp (scoring.cpp:192-232, backend_row_value backend_value.h:53-59), so pay_changes' sum of full sp_points differs from the engine for a forced chord as well as for the squeezed-out one and after.
L-F2-018 | src/core/model.h | unchanged | The named lines and their functions are the same at tip.
L-F2-019 | src/core/model.h | unchanged | The named lines and their functions are the same at tip.
L-F2-020 | src/core/model.cpp, src/core/replay.cpp, tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: replay.cpp:140-141 is now 167-168; game_tools.py:205-211 is now 242-248.
L-F2-021 | src/core/model.cpp | unchanged | The named lines and their functions are the same at tip.
L-F2-022 | src/core/model.cpp | unchanged | The named lines and their functions are the same at tip.
L-F2-029 | src/core/backend_value.h, src/core/model.cpp, src/core/model.h | moved | Same code, new line numbers: model.cpp:727 is now 728; model.h:705-711 is now 715-721; model.h:694-698 is now 704-708.
L-F2-030 | src/core/model.cpp, src/core/model.h | moved | Same code, new line numbers: model.cpp:727-731 is now 728-732; model.h:705 is now 715.
L-F2-031 | src/core/backend_value.h | changed, row still holds | No engine function takes a judge time in ms and answers "paid inside an activation" now either; paid_by_sp_walk and after_sp_end are unchanged, paid_by_sp (moved to backend_value.h:72-76) gained a forced_sp_points argument, and forced_sp_points answers by tick.
L-F2-032 | src/core/model.cpp, src/core/model.h | moved | Same code, new line numbers: model.cpp:727 is now 728; model.h:694-698 is now 704-708; model.h:705 is now 715.
L-F2-033 | src/core/model.cpp | unchanged | The named lines and their functions are the same at tip.
L-F2-037 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F2-042 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:205-211 is now 242-248.
L-F2-043 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:327-349 is now 364-386.
L-F2-044 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:398 is now 435.
L-F2-045 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:278-281 is now 315-318; game_tools.py:1452-1453 is now 1532-1533.
L-F3-006 | src/core/replay.cpp, src/core/replay.h | moved | Same code, new line numbers: replay.cpp:189 is now 219; replay.h:200-203 is now 202-205.
L-F3-008 | src/core/replay.h | moved | Same code, new line numbers: replay.h:200-203 is now 202-205.
L-F3-009 | src/core/backend_value.h, src/core/replay.cpp | changed, row changes | "At +3 ms exactly every home says not paid" no longer holds in the engine: a chord after the end by any ms is paid when the same-pad order forces it (counted_without_squeeze, backend_value.h:43-46; replay.cpp:202-209), and the Homes quote of counted_without_squeeze is stale (it now has a third term); the C++, Python, TypeScript and compare homes are unchanged.
L-F3-010 | src/core/backend_value.h | unchanged | paid_by_sp_walk and after_sp_end (backend_value.h:26-34) are the same at tip and the schedule files are unchanged, so "the schedule never calls them" and the edge claims hold.
L-F3-014 | src/core/scoring.cpp, src/core/scoring.h | moved | Same code, new line numbers: scoring.cpp:34 is now 41; scoring.h:71 is now 75.
L-F3-015 | src/core/backend_value.h, src/core/model.h, src/core/replay.cpp | changed, row still holds | The 0-to-3 ms leeway case still holds (paid_by_sp_walk false, stored paid_by true); the stored paid_by code moved to replay.cpp:198-210 and can now also be true past the leeway for a forced chord, and the window opens at replay.cpp:177.
L-F3-016 | src/core/backend_value.h | unchanged | paid_by_sp_walk (backend_value.h:26-30) is the same at tip and the branch's judged_inside is not on the list.
L-F3-018 | src/core/backend_value.h, src/core/replay.cpp, src/core/scoring.cpp, src/core/scoring.h | changed, row changes | "They agree for an ordinary chord" holds only while forced_sp_points is 0: backend_row_value now returns forced_sp_points for a chord the offset does not count (backend_value.h:53-59), a sum of only the forced notes' sp, which pay_changes' full sum of note.sp_points (replay.cpp:169, moved) does not model.
L-F3-019 | src/core/backend_value.h | changed, row changes | The engine's price now has a forced term (backend_row_value gained forced_sp_points, backend_value.h:53-59), so ordinary-chord agreement holds only where nothing is forced; the branch's sum at replay_schedule.cpp:506-520 is unchanged.
L-F3-021 | src/core/replay.cpp | changed, row still holds | The start edge claim holds (window opens by tick, now replay.cpp:177-178); the paid_by code at old 171-181 is now replay.cpp:198-210 with the forced argument and a window kept open until its last forced chord (replay.cpp:214).
L-F3-022 | src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:150 is now 177.
L-F3-023 | src/core/replay.cpp | changed, row still holds | paid_by is still ReplayPayment{act_tick, deact_tick, offset} from the stored deactivation tick (replay.cpp:209); the code moved to 198-210, and a forced chord past the end is now also paid by that window.
L-F3-025 | src/app/path_view.cpp | unchanged | The named lines and their functions are the same at tip.
L-F3-030 | src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:189 is now 219.
L-F3-031 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:455-471 is now 492-508.
L-F3-032 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:455-471 is now 492-508.
L-F3-033 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:469 is now 506.
L-F3-037 | src/core/model.cpp, src/core/replay.cpp, src/core/scoring.cpp | moved | Same code, new line numbers: model.cpp:386-388 is now 387-389; replay.cpp:143 is now 170; scoring.cpp:27-41 is now 34-48.
L-F3-038 | src/core/model.cpp, src/core/scoring.cpp | moved | Same code, new line numbers: model.cpp:386-388 is now 387-389; scoring.cpp:27-41 is now 34-48.
L-F3-039 | src/core/backend_value.h, src/core/replay.cpp | changed, row still holds | A chord after the squeezed-out chord still pays 0, because backend_row_value returns 0 for SqOutPosition::After before it reads forced_sp_points (backend_value.h:55); the plain chord past the end may now be paid when forced.
L-F3-040 | src/core/backend_value.h | changed, row still holds | For the squeezed-out chord the engine's loss is still sqout_sp_points when the offset counts it; forced_sp_points throws for a forced squeezed-out chord (scoring.cpp:222-226), so no forced pay reaches it; backend_row_value is now backend_value.h:53-59.
L-F3-046 | src/core/replay.h, src/core/scoring.h | changed, row still holds | ReplayChord still has no chord-level full sp and ChordScoreRow::sp is scoring.h:108 (moved); the engine now also sums chosen notes' sp (notes_sp_points, scoring.cpp:173-177), a third place that adds notes' sp, for a forced subset only.
L-F3-047 | src/core/backend_value.h | changed, row still holds | The tool files still never call backend_row_value, and the header still names it; its signature gained forced_sp_points (backend_value.h:53-54).
L-F3-050 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:455-471 is now 492-508.
L-F3-051 | src/core/replay.cpp, src/core/scoring.cpp, src/core/scoring.h | changed, row still holds | ReplayChord still has no chord-level sp; ChordScoreRow::sp is scoring.h:108-112 (moved) and replay.cpp:169 is note.sp_points = own.sp (moved); the engine's notes_sp_points (scoring.cpp:173-177) sums a subset of notes' sp.
L-F3-052 | src/core/scoring.cpp, src/core/scoring.h | moved | Same code, new line numbers: scoring.cpp:73 is now 80; scoring.h:57-58 is now 61-62.
L-F4-001 | src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:124 is now 151.
L-F4-004 | src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:217 is now 247; replay.cpp:222 is now 252.
L-F4-005 | src/core/backend_value.h, src/core/model.h, src/core/replay.cpp, src/core/replay.h | changed, row changes | The engine's last paid chord can now be after deact_tick by more than the leeway (forced same-pad chords, in_sp and paid_by true: replay.cpp:198-210, backend_value.h:43-46), so "a chord after deact_tick less than the leeway later" is no longer the only such case; the row's tool lines are unchanged.
L-F4-006 | src/core/backend_value.h, src/core/replay.cpp | changed, row changes | counted_without_squeeze (now backend_value.h:36-46) gained a forced_sp_points term, so the engine's last paid chord can be later than the leeway after deact_tick when the same-pad order forces it; the quoted comment "at or before the SP end, or less than the leeway after it" is no longer the whole rule.
L-F4-007 | src/core/replay.cpp | changed, row still holds | The tool's any-window in_sp reading and the engine's paid_by naming the paying window still differ as stated; the paid_by push is now replay.cpp:205-209 and a window can stay open for a forced chord (replay.cpp:214).
L-F4-011 | src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:189 is now 219.
L-F4-012 | src/core/replay.cpp | moved | Same code, new line numbers: replay.cpp:189 is now 219.
L-F4-013 | src/core/model.cpp, src/core/model.h, src/core/replay.h | moved | Same code, new line numbers: model.cpp:733 is now 734; model.cpp:589 is now 590; model.h:723 is now 733; model.h:914 is now 924; model.h:673-675 is now 683-685; replay.h:322-328 is now 324-330.
L-F4-016 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:1096 is now 1137.
L-F4-017 | src/core/replay.cpp, src/core/replay.h, src/core/scoring.cpp | moved | Same code, new line numbers: replay.cpp:203-217 is now 233-247; replay.cpp:195 is now 225; replay.h:208-210 is now 210-212; scoring.cpp:152 is now 159.
L-F4-021 | src/core/model.cpp | moved | Same code, new line numbers: model.cpp:708-714 is now 709-715.
L-F4-024 | src/core/squeeze_rating.h, tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:279-280 is now 316-317.
L-F4-025 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:279-280 is now 316-317.
L-F4-027 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:1108-1111 is now 1149-1152.
L-F4-028 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:1096-1123 is now 1137-1164.
L-F5-006 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-011 | tools/ch_mcp/agent/kit.ts | moved | Same code, new line numbers: kit.ts:545-643 is now 548-646.
L-F5-013 | tools/ch_mcp/agent/kit.ts | moved | Same code, new line numbers: kit.ts:545-643 is now 548-646.
L-F5-014 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-015 | tools/ch_mcp/agent/kit.ts | moved | Same code, new line numbers: kit.ts:1294-1312 is now 1297-1315.
L-F5-017 | tools/ch_mcp/agent/kit.ts | moved | Same code, new line numbers: kit.ts:1303 is now 1306.
L-F5-019 | tools/ch_mcp/bot_run.py, tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:167-171 is now 169-173.
L-F5-020 | src/core/model.cpp, src/core/model.h, tools/ch_mcp/game_tools.py, tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: game_tools.py:205-210 is now 242-247.
L-F5-021 | src/core/model.h, tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-022 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-023 | src/core/model.h, tools/ch_mcp/game_tools.py, tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: game_tools.py:418-439 is now 455-476.
L-F5-025 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:497 is now 534.
L-F5-026 | src/core/model.h, tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:482 is now 519.
L-F5-027 | tools/ch_mcp/agent/kit.ts, tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: kit.ts:1185 is now 1188.
L-F5-028 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-034 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-036 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-037 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-039 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:233-238 is now 270-275.
L-F5-041 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:1915-1922 is now 2083-2090.
L-F5-042 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:327-349 is now 364-386.
L-F5-043 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:1943 is now 2111.
L-F5-045 | tools/ch_mcp/game_tools.py, tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: game_tools.py:1847-1852 is now 2015-2020.
L-F5-048 | tools/ch_mcp/game_tools.py, tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: game_tools.py:1814-1829 is now 1982-1997.
L-F5-049 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-050 | tools/ch_mcp/agent/kit.ts | moved | Same code, new line numbers: kit.ts:1294-1312 is now 1297-1315.
L-F5-051 | tools/ch_mcp/agent/kit.ts | moved | Same code, new line numbers: kit.ts:1303 is now 1306.
L-F5-054 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:226 is now 263.
L-F5-055 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:477-497 is now 514-534; game_tools.py:463 is now 500.
L-F5-063 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:1927-1935 is now 2095-2103.
L-F5-064 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:382-402 is now 419-439.
L-F5-065 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:323 is now 360.
L-F5-066 | tools/ch_mcp/kit_tools.py | unchanged | The named lines and their functions are the same at tip.
L-F5-067 | tools/ch_mcp/kit_tools.py | moved | Same code, new line numbers: kit_tools.py:1298-1308 is now 1339-1349.
L-F5-069 | tools/ch_mcp/game_tools.py | moved | Same code, new line numbers: game_tools.py:226 is now 263.

## Branch rows left out

These name only branch code on the list (the branch's end_at_lead_ms and step_end_at_lead_ms, which main does not have), so the move does not touch them:

L-F1-020 | its only on-list homes are the branch's end_at_lead_ms lines (squeeze_rating.cpp:33-42), which main does not have
L-F1-021 | its on-list homes are the branch's span functions at branch line numbers; main's own steady_spans is squeeze_rating.cpp:148 at the pin and :150 at tip, same code
L-F1-023 | its only on-list home is the branch's end_at_lead_ms (squeeze_rating.cpp:33)
L-F1-031 | its only on-list homes are branch squeeze_rating lines
L-F1-034 | its only on-list homes are the branch's step_end_at_lead_ms (squeeze_rating.cpp:44-49, .h:180)
L-F1-041 | its only on-list homes are the branch's step_end_at_lead_ms (squeeze_rating.cpp:44, .h:180)
L-F1-042 | its only on-list home is branch squeeze_rating.h
L-F1-043 | its only on-list home is the branch's end_at_lead_ms (squeeze_rating.cpp:33-42)
L-F2-017 | its only on-list home is the branch's end_at_lead_ms (squeeze_rating.cpp:33)

## New at tip in src/core and src/search that answers a question a row asks

The question "which chords does a Star Power window pay after its end, and how many points" is answered at tip by the items below, all added by merge b4dccadcc. Rows they bear on: L-F1-017, L-F1-045, L-F2-015, L-F2-016, L-F2-031, L-F3-009, L-F3-015, L-F3-018, L-F3-019, L-F3-021, L-F3-023, L-F3-039, L-F3-040, L-F3-046, L-F3-047, L-F3-051, L-F4-005, L-F4-006, L-F4-007.

- `forced_sp_points` (src/core/scoring.cpp:192-232, declared scoring.h:167): for one window, every squeezed-in chord after the final end is paid whole, plus every earlier same-pad note after the end that `hit_before` (src/core/pad_order.h) says the game hits first. It returns one row per chord with the sum of those notes' sp. It throws if a forced chord is the squeezed-out chord.
- `notes_sp_points` (scoring.cpp:173-177) and `forced_on` (scoring.cpp:234-238), with the struct `ForcedSpRow` (scoring.h): the per-note sum and the per-tick lookup the pay reads.
- `window_forced_sp` (src/search/engine.cpp:373-388): the one function the search's pay (`create_deactivated_path`, engine.cpp:1335-1366) and the record's rows (`build_activation`, engine.cpp:489-501) both ask. It throws when a squeezed-in chord sits after the end but the graph built no inputs.
- `BackendSqueeze::forced_sp_points` (src/core/model.h:486): the value carried out to the record, so the Points cell, the Rating word and the press side read it. Read by `counted_without_squeeze` in `BackendSqueeze::summarystr` (model.cpp:365-376), by `row_multiplier` and `is_frontend_decided` (squeeze_rating.cpp:105-108, 205-209), and by src/app/path_view.cpp:444-450.
- New last argument `forced_sp_points = 0` on `counted_without_squeeze`, `backend_row_value`, `paid_by_sp` (src/core/backend_value.h:43-76) and `backend_row_timing` (model.h:321-331). `counted_without_squeeze` is now `paid_by_sp_walk || offset < leeway || forced > 0`. `backend_row_value` returns the forced points for a row the offset does not count; after the squeezed-out chord it still returns 0.
- `ScoreGraph::same_pad_inputs` and `SamePadInputs` (src/search/graph.h:262 and :28-32), set from `sqin_end_by_phrase_seen_` (graph.cpp, add_deact_edge and build): the pay runs only when some late squeeze choice's moved end lands at or before its chord.
- `replay_path` (src/core/replay.cpp:84-98 and 202-215): `Window::forced` and `last_forced_tick` keep a window open past its end until its last forced chord, so stored `in_sp` and `paid_by` can be true for a chord strictly after the end by more than the leeway.
- `kResultsStamp` is now "3.5.0+samepad" (src/store/stored_versions.h:56).

Nothing else new in src/core or src/search answers a row's question. A new test file, tests/test_squeeze_pad_order.cpp, was added. The tools changes since the pin are launch-side (the song hold, `engine_by_path`, `check_held_engine`, `HumanLaunch`); a grep of their added lines for an end, pad, lead or pay rule found none, so no tool row changes meaning.

## Counts per verdict

Rows checked: 114. 123 rows named an on-list file; 9 branch rows are left out above.

- unchanged: 25
- moved: 70
- changed, row still holds: 11
- changed, row changes: 8 (L-F1-017, L-F1-045, L-F2-016, L-F3-009, L-F3-018, L-F3-019, L-F4-005, L-F4-006)

All eight "row changes" rows are pay rows whose engine home is in backend_value.h or replay.cpp. Verdicts "moved" and "unchanged" come from mapping each named line range through the diff hunks of its file, and I read the argument of each pay row; I did not reread the argument of every moved or unchanged row. Tool-file rows are unchanged or moved because no hunk touches their named lines.
