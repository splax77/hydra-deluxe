# Star Power [SP]

This page covers Star Power phrases, the meter, activation, drain, the Star Power end and squeezes.
It describes build 1.1 (v1.1.0.6142).
Last write-back: 2026-11-26.

The live-run files named below are the `run1_cal0_*` files under tools/ch_probe/experiments/results/overlay-spike/. "Run 1" is the key-press auto-player run on the probe chart Trippin SP Spike (resolution 192), stamped 2026-10-29 00:39 UTC. The engine fields are those of the base engine class #8288, which the drum engine #8255 inherits. `ghidra_decompile_all.txt` and "the decompile" mean Ghidra's full decompile of build 6142, which `code/README.md` describes; it is not in the repo.

## Phrase membership

### SP-01 A note is inside a phrase when start <= tick < start + length

Rule: A note belongs to a Star Power phrase when the phrase start is at or before the note's tick and the note's tick is before start plus length. A note exactly on the end tick is outside the phrase.
Label: Proven in the game's code
Evidence: The start test is at lines 72 to 74 and the end test at lines 93 to 97 of the listing; the end is start plus length at lines 54 to 57. The 2026-10-03 reading of the same function (ch-evidence.md question 21, lines 41 to 66 at commit 5fbe71ae) said the same; its listing was lost.
Game code (6142): RVA `0x20D2440` (class #8265, scrambled name), `code/6142/sp_phrase_assign_20D2440.asm` lines 54 to 57, 72 to 74 and 93 to 97
Hydra: `close_sp_phrase` in src/parse/song.cpp line 429 (both parsers call it, lines 833 and 1463)
Ruling: D21. The user chose "Yes, one helper (Recommended)" to "SP phrase edges: should .chart use Clone Hero's rule ..." (card 2026-10-04-bbf41dc4, 01:53 UTC). Hydra and the game agree.
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-02 A zero-length phrase pays nothing

Rule: A phrase of length 0 marks no note, so it awards nothing, even with a chord on its tick.
Label: Proven in the game's code
Evidence: With length 0 the start test (lines 72 to 74) and the end test (lines 93 to 97) can never both pass.
Game code (6142): RVA `0x20D2440`, `code/6142/sp_phrase_assign_20D2440.asm` lines 72 to 74 and 93 to 97
Hydra: `close_sp_phrase` in src/parse/song.cpp line 429 (its test is never true at length 0)
Ruling: none needed: same rule (D21, as in SP-01)
Found: 2026-10-03, session cebf3006 (first reading); 2026-10-30, session b02ab3e6 (the reference build)

### SP-03 A phrase that runs past the last note pays on the last note

Rule: When a note inside a phrase has no next note, it counts as the phrase's last note, so a phrase that runs past the end of the chart still awards on the chart's last chord.
Label: Proven in the game's code
Evidence: Lines 75 to 84 leave the next note empty on the last note; lines 99 to 100 skip the "next note is still inside" exit when it is empty; lines 104 to 133 mark the last chord.
Game code (6142): RVA `0x20D2440`, `code/6142/sp_phrase_assign_20D2440.asm` lines 75 to 84 and 99 to 103
Hydra: `close_sp_phrase` in src/parse/song.cpp line 429, called once more after the last tick
Ruling: none needed: same rule (D21, as in SP-01)
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-04 The phrase's last chord carries the award flag

Rule: Every note inside a phrase gets flag 0x80. Every note of the phrase's last chord also gets flag 0x100, which is the award. The last chord is the last note whose next note starts at or after the phrase end.
Label: Proven in the game's code
Evidence: Line 98 sets 0x80; lines 99 to 103 are the "not last" exit; lines 104 to 133 walk the chord and set 0x100 on each member at line 128.
Game code (6142): RVA `0x20D2440`, `code/6142/sp_phrase_assign_20D2440.asm` lines 98 to 133
Hydra: `close_sp_phrase` in src/parse/song.cpp line 429 marks the last chord's timestamp
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-05 The phrase cursor steps forward one phrase per note

Rule: The game walks the notes and the phrases together. When a note sits at or past the current phrase's end, the cursor moves forward by exactly one phrase (an if, not a loop). Past the last phrase it keeps the last phrase's start and end.
Label: Proven in the game's code
Evidence: One increment and one call to the advance helper, then one re-test, at lines 85 to 97; the helper leaves the cursor alone past the last phrase at its lines 14 to 17 and 24 to 27.
Game code (6142): RVA `0x20D2440` lines 85 to 97; helper RVA `0x20D0330`, `code/6142/sp_phrase_advance_20D0330.asm` lines 14 to 27
Hydra: no owner: `close_sp_phrase` (src/parse/song.cpp line 429) closes each phrase on its own and keeps no cursor
Ruling: none needed: no chart is shown to differ (see SP-06)
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-06 Overlapping phrases are reshaped at load; Hydra keeps one open phrase

Rule: No sort of the phrase list was found; both readers append phrases in the order they read them. At load it reshapes the list. Two phrases on one start tick become one, the longer (an equal length keeps the earlier). A phrase that starts inside an earlier one cuts the earlier one at its own start and runs to the later of the two ends. So nested and overlapping phrases both award; none is skipped. Hydra keeps one open phrase, and a new phrase start replaces it, so the replaced phrase never awards. Example on a `.chart` with notes at 10, 30 and 50: `S 2 0 100` then `S 2 20 20` awards on 10 and on 50 in the game, and on 30 only in Hydra. `S 2 0 100` then `S 2 0 40` awards on 50 in the game and on 30 in Hydra. Phrases that neither overlap nor share a start award the same on both sides. The 115 test charts hold 1,664 drum phrases and none overlap, so this changes no test chart.
Label: Proven in the game's code
Evidence: the track finish (`docs/audit/note-shuffle/step0/open2/f215c320.asm`) calls the dedupe, then the trim, then the drop on the phrase list. The dedupe keeps the longest phrase on one start tick (`code/6142/track_dedupe_5DB0C0.asm` lines 73 and 74, the removal at lines 98 to 149). The trim cuts the earlier phrase and stretches the later one (`code/6142/track_trim_overlaps_5DB4C0.asm` lines 91 to 114, the `Max` at line 109). The `.chart` reader appends in line order (`docs/audit/drum-lanes/spec_213e0c0.asm` lines 31 to 63) and the `.mid` reader in event order (`code/6142/sp_phrase_add_20CF0B0.asm` lines 15 to 58). A search of the dump's metadata for every method of the phrase list type found no sort, insert or comparer among its seven method slots (`docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section SP-06). One edge: a zero-length phrase with a note at its start survives the drop (SP-08) and still holds no note, because the assignment tests start <= tick < end (`code/6142/sp_phrase_assign_20D2440.md`). Two things stay open: how the `.mid` readers pair two overlapping note-116 notes, and a `.chart` that writes a later phrase's line before an earlier one's (the trim assumes start order, line 100). The count of 1,664 drum phrases with no overlap in the 115 test charts was made by the main session on 2026-11-11 (session 428cf079). The script is `docs/audit/2026-11-08-clone-hero-unknowns/main/count_overlaps.py` and its output is `count_overlaps_output.txt` beside it: 115 files read, 116 drum tracks with phrases, 1,664 phrases and no drum track with an overlap.
Game code (6142): the track finish `docs/audit/note-shuffle/step0/open2/f215c320.asm`; the dedupe `code/6142/track_dedupe_5DB0C0.asm`; the trim `code/6142/track_trim_overlaps_5DB4C0.asm` lines 91 to 114; the step RVA `0x20D2440` (SP-05)
Hydra: `op_sp_start` in src/parse/song.cpp line 1458 (`.chart`) and line 830 (`.mid`) replaces the open phrase; `close_sp_phrase` at line 429
Ruling: the user chose to record this difference, 2026-11-11 (session 428cf079: "Approve the moves"); Hydra keeps one open phrase
Found: 2026-10-30, session b02ab3e6 (the reference build); the reshaping 2026-11-11, session 428cf079

### SP-07 .chart and .mid read a phrase the same way

Rule: A .chart phrase (`S 2 <len>`) and a .mid drum phrase (note 116 on and off, length = off minus on) are the same record in the same list, and go through the same finish and the same membership rule. The `.mid` reader adds a phrase to Expert only, then copies Expert's phrase list into the other three difficulties, so all four share the same records; a `.chart` reads each difficulty's own section.
Label: Proven in the game's code
Evidence: the `.chart` type-2 branch rents a record from the track's pool, stores the tick at +0x10 and the length at +0x18 through the method at 0x20D5E60, and appends it to the track's +0x70 list (`docs/audit/drum-lanes/spec_213e0c0.asm` lines 31 to 63). In the `.mid` drum reader, pitch 116 calls the phrase add with the Expert track, the note-on tick and note-off minus note-on (`code/6142/mid_drum_reader_2155050.asm` lines 148 to 150 and 295 to 301). The add rents the same record type from the same pool, stores the same two fields and appends to the same +0x70 list (`code/6142/sp_phrase_add_20CF0B0.asm` lines 15 to 58). The reader then copies Expert's lists into the other difficulties with `AddRange` (`code/6142/mid_drum_reader_2155050.asm` lines 479 to 484). Both formats then go through the track finish (SP-06, SP-08) and the assignment `0x20D2440` (SP-05), which reads +0x70. Live, LS-D2d of `docs/superpowers/plans/2026-10-31-ch-mcp-direct-start.md (removed; git show 6804353f:docs/superpowers/plans/2026-10-31-ch-mcp-direct-start.md)`, 2026-11-06, earned all 25 note-116 phrases of a .mid chart (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-06\ls-d2d-run1\`). Which instruments the other `.mid` reader serves was not read. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section SP-07.
Game code (6142): the `.chart` type-2 branch, RVA `0x213E0C0`, `docs/audit/drum-lanes/spec_213e0c0.asm` lines 31 to 63; the `.mid` drum reader RVA `0x2155050`, `code/6142/mid_drum_reader_2155050.asm` lines 148 to 150, 295 to 301 and 479 to 484; the phrase add `code/6142/sp_phrase_add_20CF0B0.asm` lines 15 to 58
Hydra: `close_sp_phrase` in src/parse/song.cpp line 429, called by the .mid reader (line 833) and the .chart reader (line 1463)
Ruling: none needed: D21 put both parsers on one helper (SP-01)
Found: 2026-10-03, session cebf3006; the .mid run, 2026-11-06, session 70bfa33d (LS-D2d); the type-2 listing 2026-11-08, session 77057df2 (docs-gaps search); the phrase add 2026-11-11, session 428cf079

### SP-08 A clean-up step drops phrases that hold no note

Rule: At load, after the overlap trim (SP-06), the track finish removes every phrase with no note starting in [start, start + length - 1], or in [start, start] at length 0. For phrases that do not overlap, this changes no score: a zero-length phrase on a note survives it but still awards nothing (SP-02). For overlapping phrases it can: the trim can stretch a phrase that held no note over a note, and then the drop keeps it. Example: phrase A from 0 to 100 holds notes 10 and 80, and phrase B from 30 to 40 holds none. The trim makes A 0 to 30 and B 30 to 100, B now holds 80, and the game awards on 10 and on 80. Hydra's result for such a pair is SP-06's.
Label: Proven in the game's code
Evidence: `code/6142/track_drop_empty_5DB320.asm` searches each phrase's range, from the last phrase to the first (lines 41 to 53), and removes it when the range search returns (-1, -1) (lines 68 to 77); the search is `code/6142/tick_range_search_5FAD90.asm` (lines 55 to 64 and 93 to 102). That range search is a binary search, so it assumes the notes are in tick order. For phrases the two lists are the phrase list +0x70 and the chart notes +0x60 (`docs/audit/note-shuffle/step0/open2/f215c320.asm` lines 102 to 106; Vocals use +0x68, lines 117 to 123), and the finish calls the drop after the dedupe and the trim. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section SP-08.
Game code (6142): `0x5DB320`, `code/6142/track_drop_empty_5DB320.asm` lines 41 to 77, called from `0x215C320`, `docs/audit/note-shuffle/step0/open2/f215c320.asm` lines 101 to 123
Hydra: no owner for the drop: Hydra keeps no phrase list (`close_sp_phrase` in src/parse/song.cpp line 429 marks at most one chord); the overlap case differs through SP-06
Ruling: none needed for phrases that do not overlap; the overlap case is SP-06's recorded difference
Found: 2026-10-03, session cebf3006; the caller's listing 2026-11-08, session 77057df2 (docs-gaps search); the body 2026-11-11, session 428cf079

## The meter and the full bar

### SP-09 The meter is a whole-number count with a fixed full bar

Rule: The Star Power meter is a signed 8-byte whole number in the engine. The full bar is a read-only 8-byte number beside it. Both belong to the base engine class.
Label: Proven in the game's code
Evidence: dump.cs lines 529974 and 530037 declare both fields of class #8288 (TypeDefIndex 8288, line 529952); the update reads both at lines 9 to 15 of its listing. The probe names them `OFF_SP_AMOUNT` and `OFF_SP_MAX` in tools/ch_probe/constants.py.
Game code (6142): `#8288+0x68` (meter), `#8288+0x1B0` (full bar); RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 9 to 15
Hydra: Hydra counts bars, not units: `kCloneHeroSpCap` (4 bars) in src/core/model.h line 37
Ruling: none needed: same rule in different units (SP-11)
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-10 A quarter bar is 7.5 times the chart's tick base

Rule: The engine constructor sets a quarter bar to the chart record's tick base times 7.5, rounded to a whole number. Half a bar is two quarters and the full bar is four.
Label: Proven in the game's code
Evidence: Line 158 loads the chart double, line 162 multiplies by the constant 7.5, line 164 rounds, line 166 stores the quarter at +0x1C0, line 168 stores the half at +0x1B8 and line 170 stores the full bar at +0x1B0. The rounding routine's tie rule was not read. The same lines are in the older committed docs/audit/note-shuffle/step0/open34/engine_ctor_20f79e0.asm lines 162 to 170.
Game code (6142): RVA `0x20F79E0` (the base engine constructor), `code/6142/engine_ctor_20F79E0.asm` lines 157 to 170
Hydra: no owner for a unit meter: looked in src/ for 7.5, bar_ticks and sp_bar; Hydra's bar is `kMeasuresPerSpBar` (2 measures) in src/core/timing.h line 254
Ruling: none needed: no score depends on the unit (SP-11)
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-11 The full bar is 30 times the resolution; Hydra's is 32 in 4/4

Rule: The game's full bar read 5,760 on a resolution-192 chart and 14,400 on a resolution-480 chart, which is 30 times the resolution. Hydra's full meter is 4 bars of 2 measures, which is 32 times the resolution in 4/4. The two are different units for the same length of Star Power (SP-31).
Label: Proven in a live run
Evidence: Run 1: `run1_cal0_sp_compare.txt` ("PASS sp_max constant: 5760; Hydra full meter 6144 (resolution 192 x 32)"), `run1_cal0_scorestats.json` (sp_bar_ticks 5760) and `run1_cal0_sp_watch.csv` (5760 in all 40,922 rows). Bot run on Window Map (resolution 480, read from its notes.chart): sp_bar_ticks 14400 in C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-10-28\l1\bot\scorestats-Window_Map-20261028-205656.json.
Game code (6142): `#8288+0x1B0`, set at RVA `0x20F79E0` (SP-10)
Hydra: `kCloneHeroSpCap` in src/core/model.h line 37 and `kMeasuresPerSpBar` in src/core/timing.h line 254
Ruling: none needed: the units differ but the end times agree on the run (SP-31); the case where they could differ is SP-15
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-12 A phrase adds a quarter bar to the meter

Rule: Collecting a phrase adds one quarter of the full bar to the meter (1,440 at resolution 192), so four phrases fill it. The gain method adds the amount to the meter and to a running total, and sets a "meter changed" byte.
Label: Proven in the game's code
Evidence: The gain method adds the amount to +0x68 and +0x80 at lines 19 to 22 and sets +0x130 at lines 44 to 57. Live: run 1's `run1_cal0_sp_compare.txt` shows 11 of 11 phrase rises of 1,440 (1,438 or 1,439 for the three collected during Star Power, where drain overlaps the poll). Which call passes the quarter on a phrase hit was not traced (see SP-35).
Game code (6142): RVA `0x20F4FA0`, `code/6142/sp_gain_20F4FA0.asm` lines 19 to 22 and 44 to 57
Hydra: `kMeasuresPerSpBar` in src/core/timing.h line 254 (one phrase is one bar of two measures)
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-13 The "meter changed" byte stays set until Star Power uses it

Rule: The byte at +0x130 means "the meter changed, work the end time out again". Every gain sets it. Only the update that runs while Star Power is on clears it, after it has worked the end out again. So it stays set while Star Power is off and the meter holds phrases.
Label: Proven in the game's code
Evidence: Set at `code/6142/sp_gain_20F4FA0.asm` lines 44 to 57; read at `code/6142/sp_update_20F6800.asm` lines 77 and 78 and cleared at line 105, on the active path only. Live: in `run1_cal0_sp_watch.csv` the byte is 1 in 22,890 rows, every one with Star Power off and 1,440 or 2,880 in the meter, and 0 whenever Star Power is on or the meter is empty. This explains why the byte is set with no overfill. tools/ch_probe/constants.py names it `OFF_SP_OVERFLOW`, but it is not an overflow flag.
Game code (6142): RVA `0x20F4FA0` lines 44 to 57; RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 69 to 106
Hydra: no owner: Hydra works out each end directly, not per frame
Ruling: none needed: an internal flag
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-14 The meter is whole at activation; a short first row is drain

Rule: The meter holds a whole number of quarter bars when Star Power turns on. A watcher row read a few milliseconds after the activation can show it 1 to 4 units short, which fits the drain that has run since: 20 of 62 activations in the runs of 2026-10-29 to 2026-11-08 show this. Run 1's first activation, read at 2,879, is one of them.
Label: Proven in a live run
Evidence: the script `docs/audit/2026-11-08-clone-hero-unknowns/W11a/sp14_first_active_rows.py` read every Star Power watch CSV of the dated run folders 2026-11-06 to 2026-11-08 and the four in `tools/ch_probe/experiments/results/overlay-spike/`, from the runs of 2026-10-29 (W11a.md). Its output is `W11a/sp14_first_active_rows.tsv` and `W11a/sp14_overlay_spike_rows.tsv` beside it. The last row before every activation holds a whole number of quarters. Each short first row fits the drain inside the gap to the row before (column `drain_ms` against `gap_ms`). In run 1, `run1_cal0_sp_watch.csv` reads 2,880 at clock 30.3412 s and 2,879 at 30.3472 s with the active byte set, and `run1_cal0_sp_compare.txt` line 20 puts the activation chord at 30,341.1 ms. Not settled: run 1's game end sat 2.9 ms after Hydra's (39,488.3 ms against 39,485.4 ms in `run1_cal0_sp_compare.txt`). That gap fits inside the 6 ms gap between watcher rows, but the files hold no note time to settle it, so its cause stays Unknown. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W11a.md`, section SP-14.
Game code (6142): RVA `0x20F5640` (SP-19) uses the meter as it is, not whole bars
Hydra: `activation_initial_end_times` in src/search/graph.h line 188 (whole bars from `kSpActivationBars` to the cap); it agrees with the meter before activation in every run read
Ruling: none needed: no rule is shown to differ
Found: 2026-10-30, session b02ab3e6 (the reference build); the watcher rows 2026-11-11, session 428cf079

### SP-15 Star Power length follows the time signature

Rule: The game builds one timing segment per tempo or time-signature change, and a measure of any time signature counts 3.75 x scale units, so the full bar of 30 x scale is 8 measures in any signature. So the drain follows the time signature, as Hydra's two measures per bar do. The count runs without a break across a change, and a part measure before a change counts as its share of the old measure, as in Hydra. One edge differs. The game works a measure's length out as a fraction, with no rounding. Hydra holds each measure as a whole number of ticks, resolution x top x 4 / bottom rounded down, so when that does not divide evenly Hydra's measure is up to one tick short and its Star Power ends slightly earlier than the game's.
Label: Proven in the game's code
Evidence: the segment builder stores the tempo at segment +0x30 and the signature's top and bottom numbers at +0x24 and +0x28 (`code/6142/sp_segments_build_20D3F30.asm` lines 243, 245 and 246). The rate step sets +0x40 to (4 / bottom) x top x 8 / 30 (`code/6142/sp_segment_rates_20D2930.asm` lines 57 to 68) and keeps a running sum of units at +0x38 (lines 69 to 79). The unit formula returns time x scale x tempo / (60 x +0x40) (`code/6142/sp_units_from_time_20D1D20.asm` lines 4 to 8), and the end-time function walks the segments by +0x38 and turns units back into time (`code/6142/sp_end_time_20F37E0.asm` lines 66 to 83, with `code/6142/sp_time_from_units_20D4A70.asm`). "Scale" is the chart's +0xB0, which was not read; only +0xB8 = 192 was seen live. The 4.0, 8.0 and 30.0 the 2026-10-12 session saw are on lines 45 to 47 of the rate listing. +0x38 is a count of Star Power units, not a chart tick. Hydra's whole-tick measure is `apply_timesig` in src/core/song.cpp line 69. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W7.md`, section SP-15.
Game code (6142): RVA `0x20F37E0`, `code/6142/sp_end_time_20F37E0.asm` lines 22 to 83; `code/6142/sp_segments_build_20D3F30.asm` lines 51 to 262; `code/6142/sp_segment_rates_20D2930.asm` lines 45 to 82; `code/6142/sp_units_from_time_20D1D20.asm` lines 1 to 10
Hydra: `MeasureCount` in src/core/timing.h line 213; `SongTiming::plusmeasure` in src/core/timing.cpp line 333; `sp_bars_to_measures` in src/core/timing.h line 287; `apply_timesig` in src/core/song.cpp line 59
Ruling: D231: the user chose "Adopt CH's rule (Recommended)" to "Clone Hero measures Star Power's length continuously ..." (card 2026-10-12-28fad19c, 03:14 UTC). The whole-tick rounding: the user chose to record it, 2026-11-11 (session 428cf079: "Approve the moves").
Found: 2026-10-30, session b02ab3e6 (the reference build); the segment rates 2026-11-11, session 428cf079

## Activation on drums

### SP-16 Activation needs Star Power off and at least half the meter

Rule: The player can activate only when Star Power is off and the meter holds at least half the full bar (two quarters). Hydra's 2 bars out of 4 is the same ratio.
Label: Proven in the game's code
Evidence: The can-activate test returns false when +0x42 is set and otherwise tests that +0x1B8 is not above the meter (ghidra_decompile_all.txt lines 52809 to 52819, Ghidra's 2026-09-17 decompile, not in the repo); +0x1B8 is half the bar at `code/6142/engine_ctor_20F79E0.asm` line 168. No listing of the test was made.
Game code (6142): RVA `0x20F57F0` (decompile lines 52809 to 52819); constructor RVA `0x20F79E0` line 168
Hydra: `kSpActivationBars` in src/core/timing.h line 51
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-17 Drums activate only by hitting a fill's activation note

Rule: On drums, Star Power activates only inside a hit. Five hit handlers each test that the player kind is not a remote player, that Star Power can activate, and that the hit note carries flag 0x800; then they call the activation. Flag 0x800 is the one the fill code puts on a fill's activation note.
Label: Proven in the game's code
Evidence: The flag test is lines 1 to 3 of the listing (test of note +0x7C against 0x800). The five call sites were found by a search for the activation's virtual slot and read in the decompile at lines 149 to 154, 347 to 352, 568 to 573, 1343 to 1348 and 1566 to 1571. The committed press handler docs/audit/drum-lanes/play/f20deaa0.asm lines 112 to 130 shows the same order. The dynamics hit handler `0x20DE770` does not test the flag itself: its ten calls in `code/6142/note_hit_dynamics_20DE770.asm` (lines 64 to 136) include none to `0x214BB50`.
Game code (6142): handlers RVA `0x20DCC90`, `0x20DD190`, `0x20DD700`, `0x20DEAA0` and `0x20DEFF0`; flag test RVA `0x214BB50`, `code/6142/note_is_activation_214BB50.asm` lines 1 to 3; the dynamics handler RVA `0x20DE770`, `code/6142/note_hit_dynamics_20DE770.asm`
Hydra: `Song::check_activations` in src/core/song.cpp line 108 places the fills; the search picks the activation chord
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build); the dynamics handler 2026-11-08, session 77057df2 (docs-gaps search)

### SP-18 No other way to activate on drums

Rule: A drummer has no activation button or tilt, and a fill's activation note is the only way a player's press turns Star Power on. The game's code has one more route, SP-52, which turns Star Power on from a record outside any hit; whether it ever runs for a local drummer is not known.
Label: Unknown
Evidence: the hit half is shown live: in 8 runs of 2026-11-06 to 2026-11-08, 4,207 hits landed with at least half the bar banked and Star Power off, and none turned it on. Four declined fill chords that sent every gem but the flagged one did not turn it on either. The script is `docs/audit/2026-11-08-clone-hero-unknowns/W11a/sp18_banked_hits.py` and its output `W11a/sp18_banked_hits.tsv` beside it; the result file is `docs/audit/2026-11-08-clone-hero-unknowns/W11a.md`, section SP-18. The button half stays Unknown: no run read pressed Select, Start or an empty pad with Star Power banked. The drum input poll `0x20DE070` makes eight getter calls, seven pads and the kick, and none of them reads Start or Select (docs/audit/drum-lanes/play/f20de070_poll_input.asm lines 13 to 54 and 102). The guitar's `0xFBC950` and `0xFBC9C0` are two private methods of the generic class #8544 (dump.cs lines 545119 to 545129), whose bodies dump.cs leaves empty, so their role as button activators was never read. Only two classes derive from #8544 (dump.cs lines 530334 and 551732); the drum engine #8255 comes from the same generic template with a different type argument, so it does not have them. Earlier code reads found only the five sites of SP-17 inside the drum engine's address range and three direct calls to the activation in the guitar family; about 100 other call sites of the same virtual slot in other classes were not triaged. A 2026-11-26 read added the player-level route of SP-52 (`code/6142/baseplayer_slot42_209A70.asm` lines 28 to 36). What would settle it: a scan of the whole binary for callers of the engine's slot 14 and the player's slot 42, and the live check on the live-checks page.
Game code (6142): RVA `0x20F5640` (slot 14); drum poll RVA `0x20DE070`; guitar methods `0xFBC950` and `0xFBC9C0`; player route RVA `0x209A70` (SP-52)
Hydra: no owner: Hydra places activation on a fill's note and has no button model
Ruling: none yet: the game's rule is not settled
Found: 2026-10-30, session b02ab3e6 (the reference build); the poll's inputs and the player route 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-52 A player method can turn Star Power on or off from a record, outside any hit

Rule: A virtual method of every player takes a record and makes the engine's Star Power match it. If Star Power is off and the record's value at +0x18 is below the meter, it calls the activation. If Star Power is on and that value is 0 or less, it calls the deactivation. It then copies the record's value at +0x18 onto the meter, along with four other fields. A guitar player has its own version; a drums player runs this one. What calls it, and when, was not found.
Label: Proven in the game's code
Evidence: `code/6142/baseplayer_slot42_209A70.asm` lines 28 to 36 (the activation through engine offset 0x218, slot 14), lines 40 to 47 (the deactivation through offset 0x2A8, slot 23) and lines 51 to 72 (the copy, ending with the meter at +0x68), read with tools/ch_mcp/chdis.py on the June DLL. dump.cs line 48881 gives `RVA: 0x209A70` and `Slot: 42` in `BasePlayer` (class header line 48717); line 37523 is the `BaseGuitarPlayer` override, and `DrumsPlayer` (line 10041) has none. The record's class #13534 is at dump.cs line 810946. Callers were looked for in the methods of the drum engine, the base engine, `DrumsPlayer`, `BasePlayer` and `BasePlayer<T>`, and none was found there.
Game code (6142): BasePlayer slot 42, RVA `0x209A70`, `code/6142/baseplayer_slot42_209A70.asm` lines 28 to 72
Hydra: no owner: Hydra has no record copy; it places activation on a fill's note (SP-17) and ends Star Power at one end (SP-28)
Ruling: none yet: no difference is shown, because what calls it is not known (SP-18)
Found: 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-19 What activation does

Rule: Activation sets the active flag, stores the clock as the start time and the start tick, works out the end time from the meter as it is, adds one to an activation counter and doubles the multiplier.
Label: Proven in the game's code
Evidence: Lines 10 and 12 (flag +0x42, start time +0x110), 15 to 33 (start tick +0x118), 34 (end time from the meter at +0x68), 35 to 40 (counter +0xB4, multiplier +0x48 doubled, end time +0x120). Live: run 1 shows "multiplier doubles: 4 -> 8" and an end time ahead of the clock on all four activations.
Game code (6142): RVA `0x20F5640`, `code/6142/sp_activate_20F5640.asm` lines 9 to 40
Hydra: `kStarPowerMultiplier` in src/core/timing.h line 56; `activation_initial_end_times` in src/search/graph.h line 188
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-20 A missed activation note is hit for the player

Rule: When Star Power can activate, a missed fill-end note is hit automatically (the first branch of the miss handler). A press on the wrong pad while a fill-end note is in the window also hits that note, without activating.
Label: Proven in the game's code
Evidence: The committed listing calls the can-activate test at line 7, the flag test `0x214BB50` at line 14 and branches at line 16. docs/audit/drum-lanes/FINDINGS-play-time.md line 181 says whether Hydra matches was not checked. The wrong-pad case is the press handler `docs/audit/drum-lanes/play/f20deaa0.asm`: lines 107 and 108 remember a window note with flag 0x800 whatever pad was pressed, and after the loop lines 163 to 200 hit it through slot 11 (line 199) when bit 0 of its flag byte at `+0x84` is clear (the getter at 0x214B610, line 167; that this bit means "already hit" was not read), Star Power can activate and a pressed pad was left over (lines 175 and 176), without the slot-14 activation call of line 130. The byte at +0x40 tested at line 177 also gates it; its meaning was not read.
Game code (6142): RVA `0x20DCAD0`, docs/audit/drum-lanes/f20dcad0.asm lines 7 to 16; the press handler RVA `0x20DEAA0`, docs/audit/drum-lanes/play/f20deaa0.asm lines 107 to 108 and 163 to 200
Hydra: no owner found: looked in src/ for fill_end and lenient; page 4 owns the fill rows
Ruling: none needed: no difference is shown
Found: 2026-10-30, session b02ab3e6 (the reference build); the wrong-pad case 2026-11-08, session 77057df2 (docs-gaps search)

### SP-21 Whether the activating note scores doubled

Rule: The note that activates Star Power is itself scored with the doubled multiplier. In the press handler the activation runs first and doubles the multiplier, then the hit handler runs for the same note, and the hit handler ends in the score add, which multiplies the points by the multiplier as it stands then.
Label: Proven in the game's code
Evidence: `docs/audit/drum-lanes/play/f20deaa0.asm` line 130 calls virtual slot 14 (vtable offset 0x218) and line 152 calls slot 11 (offset 0x1E8) on the same note. On the drum engine slot 14 is `0x20F5640`, inherited from class #8288 (`dump.cs` line 530185), and slot 11 is the drum override `0x20DE770` (`dump.cs` line 527547); the drum class #8255 and its parent #8253 override neither slot 14 nor slot 20 (`dump.cs` lines 527281 to 527560). The activation doubles the multiplier at `+0x48` (`code/6142/sp_activate_20F5640.asm` lines 35 to 40). The hit handler ends by jumping to slot 6 with base points 50 (`code/6142/note_hit_dynamics_20DE770.asm` lines 126 to 135), which on the drum engine is `0x20DEEC0` (`dump.cs` line 527454); that jumps to `0x20F6EB0` (`code/6142/note_score_add_20DEEC0.asm` line 31), which multiplies by `+0x48` at `code/6142/add_note_score_20F6EB0.asm` line 40. The slot-to-offset step (slot n at vtable offset 0x138 plus 16 n) is the same one TM-20 and SP-29 use. `dump.cs` is at C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs, outside the repo; the user ruled it may be cited (2026-11-08, "Yes, cite them (Recommended)"). Not watched in a run.
Game code (6142): the press handler, RVA `0x20DEAA0`, `docs/audit/drum-lanes/play/f20deaa0.asm` lines 130 and 152; activation RVA `0x20F5640`; hit handler RVA `0x20DE770`; score add RVAs `0x20DEEC0` and `0x20F6EB0`
Hydra: no owner searched
Ruling: none yet: the game's rule is now read, and Hydra's side was not searched
Found: 2026-10-30, session b02ab3e6 (the reference build); the order 2026-11-08, session 77057df2 (docs-gaps search)

## Drain

### SP-22 The meter drains by the ticks that passed since the last update

Rule: While Star Power is on, each update takes the ticks that passed since the activation tick, subtracts the previous total, and takes that difference off the meter, never going below zero. The drain is whole units of the game's tick scale; tempo only turns ticks into seconds.
Label: Proven in the game's code
Evidence: Lines 24 to 30 save the previous total and work out the new one (current tick minus the start tick), lines 39 to 56 subtract the difference, clamped to the meter. The current tick comes from the clock through the tempo segment at lines 5 to 30 of the tick helper. ch-evidence.md lines 76 to 81 at commit 5fbe71ae said the same from a lost listing.
Game code (6142): RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 24 to 56; tick helper RVA `0x20F3750`, `code/6142/sp_current_tick_20F3750.asm` lines 5 to 30
Hydra: no per-frame owner: `ScoreGraph::extend_deacts` in src/search/graph.cpp and `ScoreGraph::add_deact_edge` work out one end per activation
Ruling: none needed: same end, computed differently
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-23 A remote player's engine does not drain

Rule: The drain is skipped when the engine's player kind is RemotePlayer (value 1). Player, Bot and Replay engines drain.
Label: Proven in the game's code
Evidence: Lines 37 and 38 compare the 4-byte field at +0x190 with 1 and skip the drain. The field's enum is Player 0, RemotePlayer 1, Bot 2, Replay 3 (dump.cs lines 546294 to 546302).
Game code (6142): `#8288+0x190`; RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 37 and 38
Hydra: no owner: Hydra has no network player
Ruling: none needed: outside Hydra's scope
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-24 A phrase that overfills the meter is cut to a full bar

Rule: When a phrase pushes the meter above the full bar, the meter is cut to the full bar and the overflow is thrown away. During Star Power the end time is then worked out again from the ticks already drained plus the full bar, which puts the end one full bar after the collecting moment. The same cut runs when Star Power is off.
Label: Proven in the game's code
Evidence: Lines 9 to 15 cut the meter while off; lines 69 to 76 cut it while on and set +0x130; lines 77 to 86 work out the new end time from drained plus meter. ch-evidence.md question 37 (lines 70 to 88 at commit 5fbe71ae) said the same from a lost listing, and added that CHOpt (another tool that copies the game's rules) agrees: its `add_phrase` keeps the meter at the smaller of the sum and a full bar. Live: no run has overfilled during Star Power (run 1's in-SP rises reached 2,158, 3,600 and 2,161, all under 5,760).
Game code (6142): RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 9 to 15 and 69 to 86
Hydra: `ScoreGraph::extend_deacts` in src/search/graph.cpp (the ceiling is the collecting note plus the cap, from `sp_meter_cap_`). The game's cap is always one full bar; a Hydra cap other than 4 bars is a what-if setting with no game equivalent
Ruling: none needed: same rule (D29 records that `extend_deacts` stops at a full meter as the game does)
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-25 What deactivation does

Rule: At the end, the game clears the active flag, halves the multiplier, sets the meter to zero (unspent Star Power is dropped), adds the time spent to a total, stores the clock as the last end and zeroes the end time and the drain counters.
Label: Proven in the game's code
Evidence: Lines 9 to 26 of the listing (flag +0x42, multiplier +0x48 halved, meter +0x68 zero, time total +0xB8, last end +0x128, end +0x120 zero). The committed docs/audit/drum-lanes/play/f20f5490_deactivate_sp.asm holds the same function. Live: run 1 shows the flag clearing and the multiplier halving 8 to 4 at each of four ends.
Game code (6142): RVA `0x20F5490` (slot 23), `code/6142/sp_deactivate_20F5490.asm` lines 9 to 26
Hydra: `ScoreGraph::add_deact_edge` in src/search/graph.cpp
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-26 The Preview gauge drains at the meter's rate until Star Power ends

Rule: Hydra's Preview gauge fills one bar at each bar arrival the record stamps, and uses the record's cap as full scale. While Star Power runs, the gauge drains at the meter's own rate: at each moment it shows the bars left before the meter would run out, under the end in force at that moment. It drains that way until Star Power ends, and then drops whatever is left to empty, as the game does (SP-25). With no squeeze-out, or with a late one, the meter runs out at the moment Star Power ends, so nothing is left to drop. On an early squeeze-out Star Power ends on the squeezed-out chord while the meter still holds a little, and the gauge drops that remainder on the chord. SP-37 works one case of each kind. This is Hydra's display, not a game rule. The game's own meter drains the same way and is set to zero at the end, but its end is worked out as the point where its meter runs out. Read that way, the game's meter is already empty when its end check fires, so it has no remainder to drop on a chord.
Label: Hydra assumes it, never checked
Evidence: `build_sp_meter_curve` in src/app/preview_view.cpp reads every level inside a window from `Activation::meter_bars_at`, and draws the window only up to `Activation::window_end_tick`, where Star Power ends. The game's meter was read in code on 2026-11-26. While Star Power is on, each update takes the ticks since the activation's start tick (+0x118), less the ticks already counted (+0x138), off the meter at +0x68, never taking more than the meter holds (`code/6142/sp_update_20F6800.asm` lines 24 to 56). It then raises event 0xF with the meter divided by the full bar at +0x1B0 and the active flag (lines 59 to 68). After a gain it works the end out again from the ticks drained plus the meter left (lines 77 to 85, the call to `0x20F37E0` and the store at +0x120). The activation stores the start tick and the end the same way (`code/6142/sp_activate_20F5640.asm` lines 30 to 39). The deactivation zeroes the meter and raises event 0xE (`code/6142/sp_deactivate_20F5490.asm` lines 14 to 30). So the end is where the drain empties the meter, and the meter reads empty, to within the tick the start was cut to, when the end check fires. That last step is a reading of the code; no run has watched the meter at an early squeeze-out's end. The deactivation is also reached from SP-52, which zeroes the meter too. What the game's bar shows on drums is SP-46.
Game code (6142): none for the gauge (a display); the game's meter: RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 24 to 85; RVA `0x20F5490`, `code/6142/sp_deactivate_20F5490.asm` lines 14 to 30
Hydra: `Activation::meter_bars_at` in src/core/model.h gives the bars left at a tick, from the record's stored SP-end steps; `Activation::window_end_tick` in src/core/model.h gives where Star Power ends; `build_sp_meter_curve` in src/app/preview_view.cpp draws the gauge from the two
Ruling: open split: see questions page Q-107 (the remainder on an early squeeze-out). The gauge reading the engine's level and end needs none: cards 13441c5f and a28ef5f2 hold the user's derive-from-the-engine rule, and the filed ruling in docs/agents/rulings/code-and-engine.md says "there should never be two different answers for where star power ends. ever."
Found: 2026-10-30, session b02ab3e6 (the reference build); the drain until Star Power ends and the dropped remainder 2026-11-19, session d85370f4 (the one SP end owner plan); the game's meter at the end 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-51 The meter and the drain do not change with the speed

Rule: The full bar and its quarters come from the file's own resolution, and the drain counts the clock's chart ticks, so at any song speed a phrase adds the same quarter bar and Star Power lasts the same number of beats. Only how long that takes in real time changes.
Label: Proven in the game's code
Evidence: `code/6142/engine_ctor_20F79E0.asm` lines 157 to 170 build the bars from chart +0xB8, which `code/6142/song_resolution_set_212C0B0.asm` stores as the file's value; the speed-scaled resolution is +0xB0 (page 3, TM-56). The drain reads the clock's tick at engine+0x108 (SP-22), which `code/6142/engine_clock_update_20F4950.asm` lines 42 and 74 make with the chart's time-to-tick method `0x212BCC0`; that method reads +0xB0 (`code/6142/time_to_tick_212BCC0.asm` lines 74 to 92), so a time in game seconds gives the file's own tick. The one +0xB0 value the engine constructor keeps, at +0x1C8, is read only by guitar code (page 7, IN-97).
Game code (6142): the base engine constructor, RVA `0x20F79E0`; the engine clock update, RVA `0x20F4950`; time to tick, RVA `0x212BCC0`.
Hydra: `SongTiming::plusmeasure` (src/core/timing.cpp line 333) with `sp_bars_to_measures` (src/core/timing.h line 287) counts a bar in measures of the file's ticks and reads no speed, so a bar lasts the same beats at every speed; only its time, through the song's timing, divides by the speed (page 3, TM-56 and TM-44)
Ruling: none needed: same rule
Found: 2026-11-23, session 46353d99.

## The Star Power end

### SP-27 The end is one stored time, worked out through the tempo map

Rule: At activation the game works out the song time at (activation tick plus meter) by walking the tempo segments, and stores it as one decimal time. It works it out again only when the meter changes during Star Power (SP-13, SP-24).
Label: Proven in the game's code
Evidence: Lines 15 to 45 find the start segment and add the meter in ticks; lines 46 to 77 walk whole segments; lines 78 to 83 add the last part segment. Its callers are the activation (`code/6142/sp_activate_20F5640.asm` line 34) and the update (`code/6142/sp_update_20F6800.asm` line 84). It reads no time-signature list; see SP-15 for what that leaves open.
Game code (6142): RVA `0x20F37E0`, `code/6142/sp_end_time_20F37E0.asm` lines 15 to 93
Hydra: `SongTiming::plusmeasure` in src/core/timing.cpp line 333 adds the meter to the activation's Timecode; `activation_initial_end_times` in src/search/graph.h line 188 holds that end for each meter (filled in src/search/graph.cpp lines 404 and 405); `Activation::window_end_tick` in src/core/model.h line 723 is where Star Power ends as played, and the Preview turns it to ms at src/app/preview_view.cpp line 439
Ruling: none needed: one end in both
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-28 Star Power ends at the first end check whose clock reaches the end

Rule: Each frame, the end check runs: if Star Power is on and the clock is at or past the stored end time, it calls the deactivation. A clock exactly equal to the end already ends it. The end is a time, not "the meter reached zero". The engine's event step also calls a handler with the end time when the end falls inside its step. That handler only queues the time, but the step then runs a nested frame update at the queued time, with the press route (slot 21) skipped and slot 18 still run (SP-30). That update's end check ends Star Power there, before the real frame's hits (SP-29). Questions page Q-50 records it.
Label: Proven in the game's code
Evidence: The end check compares clock with end at lines 1 to 3, tests the flag at lines 4 and 5 and jumps to slot 23, the deactivation (SP-25), at line 8. The drum engine's own slot 15 at `0x20DE5A0` is two instructions that jump there (dump.cs line 527475). The event step calls a virtual handler (vtable offset 0x238, slot 16) with the end time when the end lies after the old clock and before the new time (`code/6142/advance_events_20F6A50.asm` lines 219 to 230). The reviewer of this page disassembled slot 16 (tools/ch_mcp/chdis.py on the 6142 DLL, 2026-10-30): dump.cs gives it `Slot: 16` at RVA `0x20F43A0` in the base class and none of the drum engine's classes overrides it. It adds the time to a list of doubles at +0x180 when the list does not hold it yet, and it never touches the flag at +0x42: the committed listing `docs/audit/drum-lanes/play/f20f43a0_add_event.asm` lines 31 to 73 shows the duplicate test and the add. The end check also runs at those queued times between frames: `docs/audit/drum-lanes/play/f20f6ff0_next_event.asm` line 103 calls the frame update `0x20F4550` at each queued time it takes out, and that update calls the end check at `code/6142/base_frame_update_20F4550.asm` line 37 (page 3, TM-52). ch-evidence.md line 197 said "checked once per frame" from a lost listing.
Game code (6142): RVA `0x20F63B0` (slot 15), `code/6142/sp_end_check_20F63B0.asm` lines 1 to 8; drum override RVA `0x20DE5A0`; event step RVA `0x20F6A50` lines 219 to 230; its handler RVA `0x20F43A0` (slot 16), `docs/audit/drum-lanes/play/f20f43a0_add_event.asm` lines 31 to 73; RVA `0x20F6FF0`, `docs/audit/drum-lanes/play/f20f6ff0_next_event.asm` line 103
Hydra: one end point: `offset_from_sp_end` in src/core/model.h line 115; `paid_by_sp_walk` in src/core/backend_value.h line 28
Ruling: D269 call 4: "there should never be two different answers for where star power ends. ever." (card 2026-10-30-61cee421)
Found: 2026-10-30, session b02ab3e6 (the reference build); the queued checks 2026-11-08, session 77057df2 (docs-gaps search)

### SP-29 A queued end turns Star Power off before the frame's hits

Rule: When Star Power's end falls between the last frame's clock and this frame's clock, the event step queues the end time. The step then runs a nested frame update at that time with the press route (slot 21) skipped; slot 18 still runs (SP-30). That update's end check turns Star Power off. Only then does the real frame run its press route and judge its hits, at the frame clock. So a hit judged in a frame past the end is paid without Star Power. A hit is judged before the end check with Star Power on only when the frame clock equals the end exactly, because the end is then not queued and the press route runs before the frame's own end check. Hydra has no frames: it pays a note by its chart time against the one end. Where the two differ depends on the frame rate, which the player sets in the game's settings, so the gap cannot be put as one number. Example: an end at 10,000 ms and a hit judged at the frame clock 10,011.7 ms pays single in the game, not doubled.
Label: Proven in the game's code
Evidence: the frame update calls the step `0x20F4950` at line 17, slot 9 at line 21, slot 21 (the press route) at line 33, slot 15 (the end check) at line 37, slot 18 at line 41 and slot 12 (the drain) at line 45 (`code/6142/base_frame_update_20F4550.asm`). Slot 8 is the event step: it calls slot 16 with the end time when the end lies after the old clock and before the new one (`code/6142/advance_events_20F6A50.asm` lines 219 to 230), and slot 16 adds the time to the queue (`docs/audit/drum-lanes/play/f20f43a0_add_event.asm` lines 31 to 73). The catch-up walks the queue and calls the frame update at each queued time with a third argument of 0 (`code/6142/event_catch_up_20F6FF0.asm` lines 95 to 104, the call at line 103); it is the one direct caller found that passes false (byte scan of il2cpp and .text). The frame update stores that third argument at +0x290 (line 14), and when it is 0, lines 22 to 33 skip a debug delegate and slot 21; slot 18 at line 41 runs either way. That nested update runs the end check at line 37 of the frame update. The press route through slot 21 reads the clock at +0x100, the frame time (`code/6142/drums_input_update_100DE20.asm` line 20), and the press handler judges its hits at that clock: it reads +0x100 at `docs/audit/drum-lanes/play/f20deaa0.asm` lines 135 and 183. Result files: `docs/audit/2026-11-08-clone-hero-unknowns/W7.md`, sections SP-29 and its second pass, and the W7 verdict in `checker-verdicts.md`.
Game code (6142): RVA `0x20F4550`, `code/6142/base_frame_update_20F4550.asm` lines 17 to 45; RVA `0x20F6A50`, `code/6142/advance_events_20F6A50.asm` lines 219 to 230; RVA `0x20F6FF0`, `code/6142/event_catch_up_20F6FF0.asm` lines 95 to 104
Hydra: no frame model: Hydra pays a note by its chart time against one end (`paid_by_sp_walk` in src/core/backend_value.h line 28). A late squeeze-in's chord, and each earlier note on one of its pads that sits after the activation's final end, are paid inside Star Power (`forced_sp_points` in src/core/scoring.h), because the game must hit them before the squeeze press (TM-50 on page 03). When the activation's squeezed-out chord is one of those notes, `sqin_forces_sqout` in src/core/scoring.h says so. `forced_sp_points` then leaves that chord to the squeeze-out rule's pay, and `squeeze_window_ends` in src/core/note_window.h keeps the answer on `WindowEnds` as `forces_sqout`, which makes the squeeze's row read short.
Ruling: the user chose to record this, 2026-11-11 (session 428cf079): "#3 isnt even possible to quantify because framerate is not permanently set, it can be changed in the settings". Questions page Q-50 records it.
Found: 2026-10-30, session b02ab3e6 (the reference build); reviewed 2026-10-30; the step listing 2026-11-08, session 77057df2 (docs-gaps search); the queued end 2026-11-11, session 428cf079

### SP-30 Whether a hit is judged at a clock between frames

Rule: A press through the frame's press route (slot 21) is judged at the frame clock. A press through slot 18, when slot 18 runs inside a nested frame update, is judged at that update's queued time, a clock between frames. Whether a real press ever takes the slot 18 route is not known.
Label: Unknown
Evidence: both functions are committed. `docs/audit/drum-lanes/play/f20f4950_step_loop.asm` lines 18 to 60 set the clock up to three times, when +0x290 is set, from the result of `0x20F6FF0`, and line 61 puts the clock back. `docs/audit/drum-lanes/play/f20f6ff0_next_event.asm` lines 44 to 106 sort the queued times, take out those inside the step and return the latest one taken (page 3, TM-52). The slot 21 route for drums reads the input at the clock +0x100 after the step has put the frame time back (`code/6142/drums_input_update_100DE20.asm` line 20), and the press handler reads +0x100 again (`docs/audit/drum-lanes/play/f20deaa0.asm` lines 135 and 183). Slot 18 (`docs/audit/drum-lanes/play/f20ddc80.asm` line 37) reaches the press handler only when at least one note is in the hit window this frame and the clock is inside a flagged fill's window, or in a case whose fields (+0x154, +0x2F3 and +0x40) were not read. A nested frame update at a queued time (SP-29) runs slot 18 at that time. A 2026-11-26 read traced the slot 21 route to the end. The drum input update ends in a jump through vtable offset 0x2D8 (`code/6142/drums_input_update_100DE20.asm` line 70), which is slot 26, the poll `0x20DE070` (dump.cs line 527511). The poll is what refreshes the pressed-pad mask at +0x152 (docs/audit/drum-lanes/play/f20de070_poll_input.asm lines 60 to 105), and it then jumps to the press handler (line 114). The press handler tests the notes against that mask (docs/audit/drum-lanes/play/f20deaa0.asm lines 108 to 112). Slot 18 reaches the press handler without the poll (docs/audit/drum-lanes/play/f20ddc80.asm lines 29 to 37, only when the fill-window flag +0xF0 is set, `code/6142/fill_window_flag_20F4CE0.md`). So a nested update's slot 18 run would test the mask the last poll left, at the queued time. Whether that ever changes a hit inside a fill window was not shown. Not read: which object feeds the input source a human press reaches, and whether a human press ever goes through slot 18. Result files: `docs/audit/2026-11-08-clone-hero-unknowns/W7.md`, section SP-30 and the SP-29 second pass, and the W7 verdict in `checker-verdicts.md`.
Game code (6142): RVA `0x20F4950` and `0x20F6FF0`, the listings above; `code/6142/drums_input_update_100DE20.asm` line 70; the poll RVA `0x20DE070` (slot 26)
Hydra: no owner
Ruling: the user chose to record the frame order, 2026-11-11 (session 428cf079): "#3 isnt even possible to quantify because framerate is not permanently set, it can be changed in the settings"
Found: 2026-10-30, session b02ab3e6 (the reference build); the listings 2026-11-08, session 77057df2 (docs-gaps search); the two routes 2026-11-11, session 428cf079; the poll on the slot 21 route 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-31 Hydra's end lands within 3 ms of the game's

Rule: On the compared activations, the game's stored end and Hydra's deactivation chord agree within 3 ms, and the flag clears within one poll of the stored end.
Label: Proven in a live run
Evidence: Run 1, `run1_cal0_sp_compare.txt`: activation 1 game end 39,488.3 ms against Hydra 39,485.4 ms (+2.9 ms), activation 2 80,099.2 against 80,098.0 ms (+1.2 ms). Activations 3 and 4 were not on Hydra's path. The flag cleared 2.8, 4.8, 0.9 and 2.3 ms after the four stored ends (at 39,491.1, 80,104.0, 125,203.8 and 170,916.6 ms; the stored ends are 39,488.3, 80,099.2, 125,202.9 and 170,914.3 ms), with the poller about 3 to 4 ms apart; the multiplier halved in the same row. Summary: 31 PASS, 3 FAIL, the FAILs being which chord the game activated on. One chart, 4/4.
Game code (6142): `#8288+0x120`, `#8288+0x42` and `#8288+0x48` read live
Hydra: `Activation::deact_tick` in src/core/model.h; `kMeasuresPerSpBar` in src/core/timing.h line 254
Ruling: none needed: same end
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-32 Hydra puts the end on a whole tick

Rule: Hydra adds whole measures as an exact fraction and rounds down once, so its SP end sits on a whole tick. The game works its end out as a decimal time and stores it that way, with no rounding to a tick. So Hydra's end can sit up to one tick before the game's. A chord sits on a whole tick, so by chart time the rounding alone never moves a chord across the end. What it moves is the end's time in milliseconds, by less than one tick, and so every offset Hydra measures from the end.
Label: Proven in the game's code
Evidence: The game's end function returns its running total in xmm0, a double (`code/6142/sp_end_time_20F37E0.asm` lines 82 to 85 and 93). The activation stores that double at +0x120 with `movsd` (`code/6142/sp_activate_20F5640.asm` lines 34 and 39), and the end check compares the double clock with it (`code/6142/sp_end_check_20F63B0.asm` lines 1 to 3). Hydra: `MeasureCount::tick_after` in src/core/timing.cpp lines 242 to 282 walks the measures as a reduced fraction across tempo spans and returns a whole tick after one `floor_div` (line 267 forward, line 280 backward); `SongTiming::plusmeasure` at line 333 calls it. ADR 0014 line 162 says "plusmeasure rounds down". One tick is about 1.7 ms at resolution 192 and 186 BPM. On Shop Theme, public Hydra's rounding shows -2.7 ms where Hydra Deluxe shows 0 ms; that reading is in card 2026-10-29-07074f3d, and the copy of the public source it read was not kept. No run has compared the two ends on a chart where the gap shows.
Game code (6142): RVA `0x20F37E0`, `code/6142/sp_end_time_20F37E0.asm` lines 82 to 93; RVA `0x20F5640`, `code/6142/sp_activate_20F5640.asm` lines 34 to 39; RVA `0x20F63B0`, `code/6142/sp_end_check_20F63B0.asm` lines 1 to 3
Hydra: `MeasureCount::tick_after` in src/core/timing.cpp line 242; `SongTiming::plusmeasure` in src/core/timing.cpp line 333
Ruling: open split: see questions page Q-108 (the end's time in milliseconds). c0e1259d's choice "Exact count in both modes (Recommended)" covers Hydra counting whole ticks, not the gap to the game's decimal end.
Found: 2026-10-30, session b02ab3e6 (the reference build); the game's decimal end 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-33 A chord exactly on the end counts inside Star Power

Rule: Hydra pays a chord whose time equals the SP end as inside Star Power. The game pays a hit whose judged clock equals the end inside Star Power too. A frame clock exactly on the end is not queued as an end, the frame's press route judges its hits before the frame's end check, and only then does the end check turn Star Power off. The game decides by the hit's judged clock, not the chord's chart time, so the equal case needs the clock to match the end exactly.
Label: Proven in the game's code
Evidence: Game, read 2026-11-26: the event step queues the end only when it lies strictly after the old clock +0x100 and strictly before the new time, both tests skipping with `jbe` (`code/6142/advance_events_20F6A50.asm` lines 219 to 230). The frame update calls the press route, slot 21, at line 33 and the end check, slot 15, at line 37 (`code/6142/base_frame_update_20F4550.asm`). The press handler judges at +0x100 (docs/audit/drum-lanes/play/f20deaa0.asm lines 135 and 183). The end check skips only when the clock is below the end (`code/6142/sp_end_check_20F63B0.asm` lines 1 to 3), so it ends Star Power after those hits. Whether float rounding ever makes a real press clock equal the end was not read. Hydra: `paid_by_sp_walk` (offset at or below 0) and `after_sp_end` (tick strictly after the end) in src/core/backend_value.h lines 28 and 34. D13 (decision log line 31) states the rule as a decision, not in the user's words. No run has placed a hit exactly on an end. LS-O3 run 1 of 2026-11-07 pressed Senri's 8 end chords 12.23 to 14.94 ms before their time and all 8 paid inside, where LS-D2d's on-time presses paid chords 2044 and 2320 outside. So a press early enough is paid inside, and the exact case stays unread (result files in hydra-data, ch-mcp-runs/2026-11-07/ls-o3-run1). The late side is shown at one offset: in LS-R1 run 2 of 2026-11-07, chord 740's second press came at clock 118,442.16 ms, 15.27 ms after the stored end of 118.42689 s, and paid 200, not doubled (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\ls-r1-run2\press-1.csv`, the second row of chord 740, score 301,670 to 301,870). In `sp_watch-1.csv` there the multiplier reads 4 from 118.4270 s on, and the meter steps from 0 to 1,440 at 118.4452 s, so the phrase was credited after the end.
Game code (6142): RVA `0x20F6A50`, `code/6142/advance_events_20F6A50.asm` lines 219 to 230; RVA `0x20F4550`, `code/6142/base_frame_update_20F4550.asm` lines 33 to 37; RVA `0x20F63B0`, `code/6142/sp_end_check_20F63B0.asm` lines 1 to 3
Hydra: `paid_by_sp_walk` in src/core/backend_value.h line 28; `after_sp_end` line 34
Ruling: none needed: same rule at an equal time (Hydra by chart time, the game by judged clock; SP-29 and Q-50 record the frame side)
Found: 2026-10-30, session b02ab3e6 (the reference build); the LS-R1 late press 2026-11-08, session 77057df2 (docs-gaps search); the equal-clock rule 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-47 The end is stamped from the frame that reads the press

Rule: When an activation is pressed, the game stores the Star Power end as if the press came one frame after the song clock the player read just before it sent the press. On four live activations the stored end sat 2.98 to 3.03 ms later than that clock read gives, which is one frame at the game's about 330 frames a second (TM-49). So the game judges a press in the frame after the one whose clock the player read.
Label: Proven in a live run
Evidence: Two runs of 2026-11-07. Bomber, chord 147: `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\ls-r2ab-run1\replies.txt` says "the end moved 50.8 ms for a 53.78 ms early press", 2.98 ms short of the lead the clock read gives (the reply rounds the move to 0.1 ms). Get Ur Freak On, chords 232, 633 and 1062: `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\ls-f1-run1\press-2.csv`. The time the game judged each press is its `end_read_ms`, less the stored end the path's dump gives (57,932.89, 98,444.63 and 141,656.25 ms, the time of `nominal_deact_tick` in the `ls-l0` dump), plus its `chart_ms`. That time is 3.03 ms after `clock_ms_at_press` on all three (3.030, 3.029 and 3.032). The end is read straight after the activation's own press, before a later phrase can extend it, so the chord the dump anchors the final end on (`end_anchor_tick`, chord 263 for chord 232) does not enter the sum. The arithmetic takes the end to move by the press's error times r, and r is 1.0 at all four activations (`end_scale_early` and `end_scale_late` in the `ls-l0` dump and in tools/ch_probe/tests/bomber_refine_dump.json), so these runs check nothing about r and SP-39 keeps its label. Not proven: other frame rates, and which code takes the press in that frame (SP-30).
Game code (6142): the stored end `#8288+0x120` (`OFF_SP_END_TIME` in tools/ch_probe/constants.py) read live; the frame step itself was not found in the code (SP-30)
Hydra: no frame model in `src/` (SP-29); the press schedule keeps no millisecond value of its own and plans each press at a judge time (its comment at tools/replay_schedule.cpp lines 22 to 27); the one frame count is `JUDGE_FRAMES` in the kit agent (tools/ch_mcp/agent/press_schedule.ts line 227, the game's count from IN-93), which sends each press on the frame whose predicted judge time is nearest the press's time (D354 item 2); and the player's `retime_from_end` in tools/ch_probe/experiments/play_chart.py moves each press timed from an end read (after the activation, or after the chord the schedule names) by that read minus the end the press was aimed at
Ruling: none needed: no Hydra rule depends on it
Found: 2026-11-08, session 6341c618, from the runs of session d0a3868c

### SP-49 On a kit run, the press log's judged time is the clock at which the game credits the press

Rule: On a run played on the virtual kit from inside the game's frame, the time the press log gives as a press's judge time is the song clock at which the game credits that press: the Star Power watch row where the score and the meter move for it reads the same clock, to the last digit. So a press's judge time can be read from the press log, without matching it to the watch by hand.
Label: Proven in a live run
Evidence: LS-L1 run 1, 2026-11-22, on CHON - Petal (B), `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-l1-run1\press-1.csv` against `sp_watch-1.csv` there. Chord 473: `judged_ms` 84,811.20594037566, and watch row 19,003 (counting data rows from 0) has `clock_s` 84.81120594037566; at that row the score moves from 151,950 to 152,350 and `sp_amount_u32` from 10,918 to 14,400, and the press row's `score_before` and `score_after` are the same two scores. Chord 815: `judged_ms` 140,005.21182442026, and watch row 31,465 has `clock_s` 140.00521182442026; there the score moves from 281,750 to 281,950 and the meter from 7,200 to 10,800, again the press row's two scores. No other watch row has either clock. The press log's `judged_ms` is the judge time the kit agent records for the press (tools/ch_mcp/kit_tools.py, the press event's fields).
Game code (6142): field `#8288+0x100`, the engine clock the watch reads (TM-13); the order that makes the credit land at that clock is IN-95.
Hydra: no owner: Hydra never reads the running game.
Ruling: none needed: no Hydra rule depends on it
Found: 2026-11-22, session 1390758e (LS-L1 run 1).

## Phrases collected during Star Power

### SP-34 A phrase collected during Star Power moves the end later

Rule: A phrase collected while Star Power is on adds a quarter bar to the meter and sets the "meter changed" byte. The next update works the end out again from the ticks drained so far plus the meter, which pushes the end one quarter bar later (two measures in Hydra's units).
Label: Proven in the game's code
Evidence: The gain at `code/6142/sp_gain_20F4FA0.asm` lines 19 to 22 and 44 to 57; the recompute at `code/6142/sp_update_20F6800.asm` lines 77 to 86. Live: run 1's end moved while active on activations 2, 3 and 4 (75,539.7 to 80,099.2 ms, 120,710.6 to 125,202.9 ms, 166,291.0 to 170,914.3 ms), and activation 2's end is 1.2 ms from Hydra's. An open exception, LS-M2 run 1 of 2026-11-08 on Won't Get Fooled Again: the phrase-end chord 618 (157,925 ms) was hit during Star Power for +400 and the end did not move. In `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-08\ls-m2-run1\sp_watch-2.csv`, `sp_end_s` holds 163.4769 on every row from the activation to past chord 618, and the meter keeps draining by a few units a row through 157.92 s with no quarter-bar rise. `replies.txt` there gives 30 of 31 phrases earned and the game's end 163,483 ms against Hydra's 167,027 ms. Two causes are possible, and neither is settled. First, in `press-2.csv` there chord 609, the activation chord, has a second row with no `down_frame`, so one part of it was never pressed; if 609 lies in that phrase, the phrase was not earned. Second, from chord 610 the game's score rises are small (130, 230, 230, then 200 for 613 to 615) against 400 for 616 to 618, so the multiplier after chord 609 is not what a plain reading gives. Settling it needs per-note data.
Game code (6142): RVA `0x20F4FA0` lines 19 to 57; RVA `0x20F6800` lines 77 to 86
Hydra: `ScoreGraph::extend_deacts` in src/search/graph.cpp; `kMeasuresPerSpBar` in src/core/timing.h line 254
Ruling: none needed: same rule. The LS-M2 exception is recorded open, as the user chose (2026-11-08, "Record as open exception (Recommended)").
Found: 2026-10-30, session b02ab3e6 (the reference build); the LS-M2 exception 2026-11-08, session 77057df2 (docs-gaps search)

### SP-35 Which call credits a phrase on a hit

Rule: A phrase is credited when its last chord is hit, using that hit's own Star Power state. The base hit credits it only when four things hold (lines 201 to 209). The hit note carries the award flag 0x100. The engine's byte +0x46 is set; when it is clear, each hit copies the hit note's in-phrase flag 0x80 into it (lines 193 to 198). Every note in the list the getter 0x214B9C0 returns for the hit note has bit 1 of its byte +0x84 set (the register r14b, set at line 39 and cleared at line 65 by the loop at lines 53 to 64 over the getter 0x214B610). And the engine's byte +0x196 is set; the engine constructor copies it from byte +0xD of its setup argument (`code/6142/engine_ctor_20F79E0.asm` line 89). What the list holds, what bit 1 of +0x84 records, and what the setup byte stands for were not read. The flag 0x400 tested at line 185 is SoloEnd (page 01), so lines 185 to 192 belong to the solo, not to Star Power. The base hit handler clears the note's phrase flag (0x100) and calls the gain method through the engine's slot 7 with the quarter bar. The drum engine's slot 7 is the fill deadline method, which clears fills when the gain carries the meter to half and then jumps to the base gain method. The gain is skipped for the Bot and RemotePlayer player kinds.
Label: Proven in the game's code
Evidence: in `docs/audit/drum-lanes/play/f20f63f0_base_hit.asm`, line 210 clears flag 0x100 on the note's +0x7C, line 214 passes the engine's +0x1C0 (the quarter bar, stored at `code/6142/engine_ctor_20F79E0.asm` line 166, SP-10) and line 211 sets `r8b = 1`, and line 216 calls `[vtable+0x1a8]`, which is slot 7 ((0x1a8 - 0x138) / 16). The call runs only when the conditions at lines 201 to 208 hold; what those fields stand for was not read. The il2cpp dump C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs (outside the repo) puts `0x20F4FA0` at slot 7 of the base engine (lines 530116 and 530117) and the drum engine's override `0x20DDB70` there (lines 527499 and 527500). That override jumps to `0x20F4FA0` at the end (`code/6142/fill_deadline_20DDB70.asm` line 69), which adds the amount to the meter at +0x68. 0x20D2440 sets flag 0x100 on every note of a phrase's last chord (`code/6142/sp_phrase_assign_20D2440.md` line 27). So the decompile's one caller, the fill deadline, is the drum engine's own copy of the gain method (ghidra_decompile_all.txt line 681). The gain method skips the add when the player kind at +0x190 is 2 or 1 (`code/6142/sp_gain_20F4FA0.asm` lines 13 to 16); dump.cs lines 546299 and 546300 name 1 RemotePlayer and 2 Bot. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W7.md`, section SP-35. Before this audit: The label "Star Power phrase: 0x20F6719 to 0x20F6738" in docs/audit/drum-lanes/FINDINGS-play-time.md line 87 is unproven: the callee there, `0x20F7610`, writes +0xA0 from a hit ratio and never writes the meter in the 67 lines read.
Game code (6142): gain RVA `0x20F4FA0`; the crediting call in the base hit RVA `0x20F63F0`, `docs/audit/drum-lanes/play/f20f63f0_base_hit.asm` lines 201 to 217; the drum override RVA `0x20DDB70`
Hydra: `close_sp_phrase` in src/parse/song.cpp line 429 marks the crediting chord, the phrase's last chord, as the game's flag 0x100 does
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build); the four crediting conditions read 2026-11-27, session 39b8f4a1, from the base hit listing and `docs/audit/note-shuffle/scout-flag/note_getters.txt` lines 2, 13, 30 and 34

### SP-48 One missed gem inside a phrase strips the phrase's award

Rule: When the player misses a note that belongs to a Star Power phrase, the game takes the phrase marks off the notes ahead, up to and including the phrase's last chord. That chord loses its award flag 0x100 (SP-04), so hitting it later credits nothing. One missed gem is enough, even when the rest of its chord is hit.
Label: Proven in the game's code
Evidence: The chain runs through five listings. The drum engine's miss method, slot 4, hands a plain note's miss to the base miss method at `docs/audit/drum-lanes/f20dcad0.asm` line 87. Lane notes and notes with flag 0x800 can leave by other routes (lines 7 to 16 and 28 to 73), which were not followed. The base miss, `docs/audit/drum-lanes/play/f20f3610_base_miss.asm`, stores the missed note's 0x80 test (the getter at line 30 of `docs/audit/note-shuffle/scout-flag/note_getters.txt`) in the engine's byte +0x46 at lines 22 to 25, then calls slot 20 through `[vtable+0x278]` at lines 26 to 31. Slot 20 is the combo break. When +0x46 is set it calls slot 22 through `[vtable+0x298]`, then clears +0x46 (`docs/audit/drum-lanes/play/f20f4b60_combo_break.asm` lines 17 to 23). Slot 22 walks the notes forward from the engine's cursor at +0x50, clears 0x80 on each note, and on the first note with 0x100 clears 0x80 and 0x100 on every note of its chord (`code/6142/sp_phrase_strip_20F5D90.asm` lines 17 to 112). On the hit side, the base hit credits a phrase only when the hit note still has 0x100 (the getter at line 2 of `docs/audit/note-shuffle/scout-flag/note_getters.txt`) and +0x46 is set (`docs/audit/drum-lanes/play/f20f63f0_base_hit.asm` lines 199 to 216, SP-35). A slot number is the vtable offset less 0x138, over 16. The il2cpp dump C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs (outside the repo) puts `0x20F3610` at slot 4, `0x20F4B60` at slot 20 and `0x20F5D90` at slot 22 of the base engine (lines 530080, 530260 and 530287). The drum classes #8253 and #8255 (lines 527281 to 527585) override slot 4 with `0x20DCAD0` (line 527508) and override neither slot 20 nor slot 22. Live, LS-M2 run 1 of 2026-11-08 on Won't Get Fooled Again agrees. Its chart's notes.mid holds a drum phrase from tick 168,960 to 170,759, so chord 609 (tick 168,960, the activation chord) is its first chord and chord 618 (tick 170,640) its last. In `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-08\ls-m2-run1\press-2.csv`, chord 609's second row has no `down_frame`, so its kick was never pressed, and the chord scored +520. Chord 618 was hit for +400. In `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-08\ls-m2-run1\sp_watch-2.csv` the full bar is 14,400, so a phrase adds 3,600 (SP-10), and the meter only drains, from 5,652 at clock 157.900 s to 5,604 at 157.949 s, with no rise. That is the open exception in SP-34. Not read: where the cursor at +0x50 sits when slot 22 runs; the base miss's early exit when the note has flag 0x4 at +0x7C (the getter 0x214BCC0, lines 17 to 21); what the hit side's r14b and the byte +0x196 stand for (lines 206 to 209); and the two callees the strip's chord walk uses. That the walk runs forward and covers one chord rests on the code's shape.
Game code (6142): the strip, slot 22 of #8288 (scrambled name), RVA `0x20F5D90`, `code/6142/sp_phrase_strip_20F5D90.asm` lines 17 to 112; the base miss RVA `0x20F3610`, lines 17 to 31; the combo break RVA `0x20F4B60`, lines 17 to 23; the drum miss override RVA `0x20DCAD0`, line 87; the base hit RVA `0x20F63F0`, lines 193 to 218
Hydra: no owner: Hydra's paths assume every note is hit and never model a miss. `close_sp_phrase` in src/parse/song.cpp line 429 marks the award chord as `flag_sp`, and the replay reports it as `is_sp_phrase_end` (src/core/replay.cpp line 141) whatever the player missed.
Ruling: none needed: no Hydra rule depends on it
Found: 2026-11-12, session a828b0ca (live step LS-A4, a code read; docs/sessions/2026-11-12-a828b0ca.md); the strip's listing 2026-11-12, session 07d9b035; the LS-M2 run 2026-11-08, session 6341c618

## Squeezes

### SP-36 The game's own squeeze tests compare note time with the stored ends

Rule: In the base hit routine the game bumps one counter when a note scheduled at or before the activation is hit at or after it, and the same counter when a note scheduled after the end is hit before the end, both while Star Power is on. It bumps a second counter when Star Power is off and the note lies within the field +0x10 of the last end. The first test is not strict (it includes a note exactly on the activation and a clock exactly at it). The second is strict on both sides. The third is strict on its upper edge and includes its lower edge, and it is the only one that adds the field +0x10 to the note time.
Label: Proven in the game's code
Evidence: docs/audit/drum-lanes/play/f20f63f0_base_hit.asm lines 78 to 90 (activation at +0x110 not below the note time and clock not below the activation, `jb` skips; counter +0xE8), 91 to 103 (note time above +0x120 and end above the clock, `jbe` skips; counter +0xE8) and 104 to 119 (note time plus +0x10 above +0x128 by `jbe`, and +0x128 not below note time minus +0x10 by `jb`, with Star Power off; counter +0xEC); ghidra_decompile_all.txt lines 53403 to 53424 read the same. The field +0x10 is the early-side half-window of the note last stored by the per-frame update, and 0 when the byte at +0x195 is set (docs/audit/drum-lanes/play/f20f5810_base_update.asm lines 74 to 84; page 3, TM-24). The stats file writes `+0xE8` as squeezed_notes and `+0xEC` as squeeze_note_losses (page 6, SC-37). Two live runs of CHON - Petal (B) on Pro Drums Expert, 2026-11-22, match these tests note for note. The runs are LS-P2 run 2 (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-p2-run2\`, its `scorestats-after-run.json`, `press-2.csv` and `sp_watch-2.csv`) and run 3 (`...\ls-p2-run3\`, its `scorestats-CHON_-_Petal_B-20261122-132657.json`, `press-1.csv` and `sp_watch-1.csv`). The chart times and window sides come from `...\ls-p2-prep\schedule.json`. Run 2 wrote squeezed_notes 6. Those are chord 139's yellow (charted 28,295.01 ms, judged 28,295.12 ms), the kick and blue cymbal of chord 445 (charted 82,198.94 ms, the cymbal judged 82,199.28 ms) and of chord 855 (charted 148,306.82 ms, the cymbal judged 148,307.03 ms), all hit as Star Power came on, and chord 602's red, charted 98,325.72 ms, 0.04 ms after the end the watch read (98,325.7 ms), and judged 98,298.66 ms, before it. Run 3 wrote squeezed_notes 2. Those are chord 139 again and chord 1033's red, charted 164,494.26 ms, 0.14 ms after that run's end (164,494.1 ms), and judged 164,467.71 ms. In run 3 the cymbals of chords 445 and 855 were judged 0.005 ms and 0.14 ms before their charted times, and chord 602 lay 1.1 ms before that run's end (98,326.8 ms), so none of them counted. Both runs wrote squeeze_note_losses 2: chord 730's kick (charted 84.0 ms before the end of Star Power 3, window side 84.9 ms) and chord 731's yellow cymbal (charted 81.7 ms after it, window side 84.9 ms). The notes just after the other three ends lie 78 to 84 ms past them with window sides of 50.0 to 53.6 ms, so they did not count. A note counts in the first test only if the activation time is the activating press's judged time, not its charted time: with charted times, run 3's chords 445 and 855 would have counted too. The counters do not follow Hydra's squeezes: the path's squeezes are chords 216 and 1002 in and chord 730 out, and only chord 730 is counted. The counted notes are the ones that land on a Star Power edge by a fraction of a millisecond, so the counts change from run to run while the score stays the same (both runs 442,735).
Game code (6142): RVA `0x20F63F0` (the base hit routine), docs/audit/drum-lanes/play/f20f63f0_base_hit.asm lines 78 to 119; the +0x10 store, RVA `0x20F5810`, docs/audit/drum-lanes/play/f20f5810_base_update.asm lines 74 to 84
Hydra: `within_squeeze_window` in src/core/model.h line 123; `sqout_chords` in src/core/sqout_chord.h
Ruling: none needed: these are counters; the SP end itself is SP-28
Found: 2026-10-30, session b02ab3e6 (the reference build); the +0x10 field 2026-11-08, session 77057df2 (docs-gaps search); the live counts 2026-11-22, session 6ad668f7 (LS-P2 runs 2 and 3)

### SP-37 Squeeze-in and squeeze-out, and their timing budget

Rule: A squeeze-in hits a phrase's last note early so it is collected inside Star Power. A squeeze-out hits it late so Star Power has ended and the phrase stays for a later activation. Hydra's timing budget is the 85 ms timing step (`kTimingStepMs`) times (1 + r), with r from SP-39. Hydra reads both kinds of squeeze-out with one rule: Star Power ends, then the squeezed-out chord is hit, and its bar is saved on that hit (SP-35). An early squeeze-out has its chord before the point where the meter would run out; a late one has it after. Hydra reads two charts this way. Early, on Hail The Sun - Blight, activation 1: Star Power starts at tick 57600 and the meter would run out at tick 65280, but the squeezed-out chord is at tick 64800, 444.444 ms before that. So Star Power ends on the chord at tick 64800, with 0.125 bars still in the meter (480 ticks left, at 3840 ticks a bar). That remainder is dropped (SP-25), and the saved bar arrives on the same chord. Late, on Mutemath - Allies, activation 1: Star Power starts at tick 9984 and the meter runs out at tick 13056, and the squeezed-out chord is at tick 13104, 157.9 ms after that. So Star Power ends at tick 13056 with the meter empty (SP-28), and the saved bar arrives on the chord at tick 13104, hit with Star Power off.
Label: Hydra assumes it, never checked
Evidence: `squeeze_budget_ms` in src/core/squeeze_rating.cpp line 132 and `kTimingStepMs` (85 ms) in src/core/model.h line 114. Which kind a squeeze-out is comes from `after_sp_end` in src/core/backend_value.h (a chord exactly on the end is not after it), and where Star Power ends from `Activation::window_end_tick` in src/core/model.h. The two worked cases are Hydra's record of each chart's first path, read 2026-11-19 from a `hydra_replay dump` that was not kept: Blight's first path, from its notes.mid in the user's Clone Hero song folder (Sync Charts, Hail The Sun - cut. turn. fade. back), and Allies's path 0- 1- 1 0, from testdata/input/common/Summer Blast _25 Setlist/Tier 3/Mutemath - Allies/notes.chart. Neither was checked in the game. The meaning of squeeze-in and squeeze-out was checked only against Hydra's code and full-combo videos, never against the game's code; one such video case is session 93d37c20 (2026-08-29, Enigma Machine, card only). Hydra shows a row's "effective" timing as the offset times 2 / (1 + r), which puts the real budget of 85 x (1 + r) ms onto the plain two-window scale (`effective_backend_ms` in src/core/squeeze_rating.cpp line 123). Card 700792ed (docs/sessions/2026-08-29-700792ed.md) gives a case: a free squeeze-out 331.3 ms past the end with late r = 4.45, about 122 ms effective. That the chart was Thick as a Brick comes from that session's own record, which is not kept. The game side is the frame rule of SP-29. A 2026-11-26 code read found two places where the game differs from this block. First, the game works its end out as the point where its meter runs out (SP-26), so by that reading its meter is empty at its end; it never ends Star Power on a chord with 0.125 bars left, as Hydra's Blight case reads it. In the game an early squeeze-out means the real end fell before the chord. Second, the game's hit window is per note, 48.15 to 85.72 ms a side, and 85 is only its back clamp (TM-22 on page 03). The meaning of the two words does match the game's code: a phrase is credited on its last chord's hit with that hit's Star Power state (SP-35), a credit while Star Power is on moves the end later (SP-34), and one after the end check lands in a zeroed meter (SP-25). r is Hydra's own arithmetic (SP-39), not read from the game.
Game code (6142): RVA `0x20F63F0` (SP-36), `0x20F4550` (SP-29); the end from the meter, RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 77 to 85
Hydra: `squeeze_budget_ms` in src/core/squeeze_rating.cpp line 132; `kTimingStepMs` in src/core/model.h line 114
Ruling: open split: see questions page Q-107 (the remainder on an early squeeze-out) and Q-32 (the per-note window). Card c73697df holds the user's words on Hydra's own number: "the hit window is +/- 85ms, the 70ms is an outdated figure. we can change that." (02:08 UTC; the window's value only)
Found: 2026-10-30, session b02ab3e6 (the reference build); the two worked squeeze-out cases 2026-11-19, session d85370f4 (the one SP end owner plan); the game's end from the meter 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-38 Hydra looks for squeezes only within 500 ms of the end

Rule: Hydra's search and its stored backends reach strictly less than 500 ms either side of the SP end, so a note exactly 500 ms away is out. Public Hydra stopped at 140 ms. The game's end check has no such horizon: it compares only the song clock with the stored end, however far a note lies from it. Whether 500 ms reaches every squeeze the game allows is SP-53.
Label: Hydra assumes it, never checked
Evidence: `kSqueezeWindowMs = 500.0` in src/core/model.h line 141 and `within_squeeze_window` (strict) at line 153. Its comment names its users: the search graph, the engine's tail rows, the stored rows (`Activation::display_backends`) and hydra_replay; src/search/engine.cpp line 429 and src/core/model.cpp line 874 call it. Public `3b49012c:hydra/hypath.py` lines 87 and 177 (`< 140`). docs/differences-from-public-hydra.md lines 29 and 83 describe the widening. The game's end check, `code/6142/sp_end_check_20F63B0.asm` lines 1 to 5, compares the clock at +0x100 with the end at +0x120 and tests the active flag at +0x42, with no distance test. The 2026-11-26 read also found no horizon constant in `code/6142/sp_update_20F6800.asm`, `code/6142/sp_activate_20F5640.asm` or `code/6142/sp_end_time_20F37E0.asm`. Ghidra's decompile was not searched for a 0.5 s or 500 ms constant.
Game code (6142): none (a search horizon, not a game rule); the end check, RVA `0x20F63B0`, `code/6142/sp_end_check_20F63B0.asm` lines 1 to 5, holds no horizon
Hydra: `kSqueezeWindowMs` in src/core/model.h line 141; `within_squeeze_window` line 153
Ruling: card 6e7764db: "timing and backend limit should not be limited to 200ms. they should reach the full 500 ms hydra supports" (2026-08-29 02:45 UTC)
Found: 2026-10-30, session b02ab3e6 (the reference build); the end check's lack of a horizon 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-53 Whether 500 ms reaches every squeeze the game allows

Rule: Not known. The game limits a squeeze only through what decides whether a note is hit before or after the stored end: the note's hit window (TM-18 to TM-22) and the end's shift by r times the activation error (SP-39). Hydra looks only strictly within 500 ms (SP-38). Whether a chart can give an r large enough that a squeeze the game allows lies 500 ms or more from the end has not been worked out.
Label: Unknown
Evidence: Where we looked on 2026-11-26: the end check (`code/6142/sp_end_check_20F63B0.asm` lines 1 to 5) and the end-time listings named in SP-38 and SP-39. They show the end check and how the end moves, not how a hit note is paid, so "the hit window is the only limit" is an inference. Card 700792ed (docs/sessions/2026-08-29-700792ed.md) records a free squeeze-out 331.3 ms past the end with late r = 4.45, so large r values occur. What would settle it: the largest r Hydra's `transfer_scale_between` gives on real charts, put through Hydra's budget `squeeze_budget_ms` and compared with 500 ms, plus a read of the hit routine for any other limit.
Game code (6142): not found: looked in the end check `0x20F63B0`, the update `0x20F6800`, the activation `0x20F5640` and the end time `0x20F37E0`
Hydra: `kSqueezeWindowMs` in src/core/model.h line 141; `squeeze_budget_ms` in src/core/squeeze_rating.cpp
Ruling: card 6e7764db: "timing and backend limit should not be limited to 200ms. they should reach the full 500 ms hydra supports" (2026-08-29 02:45 UTC) chose the 500 ms reach
Found: 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-39 An early or late activation moves the end by r times the error

Rule: Because Star Power length is counted in measures, a timing error at activation moves the SP end by r times the error, where r is the end measure's length over the activation measure's. Early and late can differ at a tempo or time signature change. Which side of the scale Hydra applies to a squeeze is `squeeze_multiplier`'s answer, the side its safe badge uses; a backend row's side is `row_multiplier`'s. The game works this way. At activation it stores the clock as the start time and the start as a count of Star Power units, and the end is the time at which those units plus the meter are reached. Each tempo segment turns time into units at a rate proportional to its tempo over its measure length in quarter notes, so every measure holds the same number of units (SP-15). A clock error at activation therefore moves the end by the rate at the activation over the rate at the end, which is the end measure's length in time over the activation measure's. The stored start units are cut to a whole number, an error of under one unit. The error is a clock error, so which clock judges the press matters (SP-30, SP-47).
Label: Proven in the game's code
Evidence: The game side, read 2026-11-26: the activation copies the clock at +0x100 to the start time at +0x110 (`code/6142/sp_activate_20F5640.asm` lines 11 and 12), turns the clock into units and stores them, cut to a whole number by `cvttsd2si`, at +0x118 (lines 18 to 33), and calls the end-time function with the meter and the start time (line 34). The unit formula is time x scale x tempo (+0x30) / (60 x +0x40) (`code/6142/sp_units_from_time_20D1D20.asm` lines 4 to 8), and `code/6142/sp_time_from_units_20D4A70.asm` lines 4 to 8 is its inverse. The rate step sets +0x40 to (4 / bottom) x top x 8 / 30 (`code/6142/sp_segment_rates_20D2930.asm` lines 57 to 68). The end-time function adds the meter to the start's units and walks the segments until they are used up (`code/6142/sp_end_time_20F37E0.asm` lines 34 to 45 and 66 to 83). The Hydra side: `frontend_transfer_scales` in src/core/squeeze_rating.cpp and `transfer_scale_between` in src/core/squeeze_rating.h; tests/test_squeeze_rating.cpp holds the Tom Sawyer shape and the Dumpweed fixture. The scale was checked against five figures by DragonDelgar (public Hydra's developer). The user pasted his Discord messages into session f1784fd5 (2026-08-16). His original messages were not kept, and no repo file holds them. The session's card (docs/sessions/2026-08-16-f1784fd5.md) names the five charts and says the computed scale matched his numbers on all five; the figures below were copied onto this page from the session's own record, which is not kept. Hydra reproduced each one: Tom Sawyer at measure 105.2.360, r = 0.5132, so +50.5 ms at the front is +25.9 ms at the end; Beast and the Harlot at measure 196.0, late r = 0.65376, so +22.0 ms becomes +14.38 ms; Bloom at measure 107.0, late r = 0.4444, giving 81.06 ms against his "81.05"; As I Am at measure 81.0, early r = 0.57888, giving 97.51 ms against his "~97.5" and a 72.53 ms budget against his 72.6; Dumpweed at measure 19.0, a 73.95 ms budget against his "±74". These are Hydra's numbers matching another tool's numbers, so they check Hydra's arithmetic, not the game. Hydra's Dumpweed scale is 0.935114 early and 0.965344 late (tests/test_squeeze_rating.cpp), because a phrase collected during Star Power moves the real end (SP-34). The on-screen timings of the video Dumpweed Pro Drums FC (YouTube id eny2KPSHFNg), front -74.1 ms and squeeze-out +75.1 ms on a squeeze that succeeded, fit that scale (card docs/sessions/2026-08-20-9f5a3914.md). `transfer_scale_between` in src/core/squeeze_rating.h line 55 is commented "mspm(end)/mspm(anchor), probed at the tick (late direction) and tick-1 (early direction)", the same ratio the game's code gives.
Game code (6142): the activation, RVA `0x20F5640`, `code/6142/sp_activate_20F5640.asm` lines 11 to 34; the end time, RVA `0x20F37E0`, `code/6142/sp_end_time_20F37E0.asm` lines 34 to 83; the unit formula, RVA `0x20D1D20`, `code/6142/sp_units_from_time_20D1D20.asm` lines 4 to 8; the rate step, RVA `0x20D2930`, `code/6142/sp_segment_rates_20D2930.asm` lines 57 to 68
Hydra: `frontend_transfer_scales` in src/core/squeeze_rating.cpp; `transfer_scale_between` in src/core/squeeze_rating.h; `stored_scale`, `squeeze_multiplier` and `row_multiplier` in src/core/squeeze_rating.h, which pick each squeeze's and each backend row's stored scale and side; `rate_activation` in src/core/squeeze_rating.cpp
Ruling: none needed: same rule. Hydra's whole-tick measure is SP-15's recorded edge.
Found: 2026-10-30, session b02ab3e6 (the reference build); the game's code 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-40 When the cap clamps, the scale is measured from the collecting note

Rule: When the full-bar cap clamps a window, Hydra measures the transfer scale from the collecting note. The game's clamp anchors the end one full bar after the collecting moment (SP-24), which is the same anchor. In the game, each update stores the units drained so far, the current clock's units less the activation's. A clamp cuts the meter to the full bar, so the new end is the current clock's units plus one full bar. A clock error there moves the end by the rate at that moment over the rate at the end, the scale Hydra takes from the collecting note. A later phrase that does not clamp leaves that anchor in place, because the drain taken off the meter and the drain added to the drained count cancel, so the clamp stays the anchor until the next clamp, as Hydra's last clamp does. The game's anchor is the engine clock at the update that follows the hit, not the note's chart tick. The two differ by the press error and by which clock the frame reads (SP-30, SP-47), and they give a different slope only if a segment boundary lies between the press and the note.
Label: Proven in the game's code
Evidence: The game's anchor, read 2026-11-26: the update sets +0x140 to the current tick minus the activation's units at +0x118 (`code/6142/sp_update_20F6800.asm` lines 24 to 32, the tick from the clock at +0x100 by `code/6142/sp_current_tick_20F3750.asm` lines 17 to 27), takes the new drain off the meter at +0x68 (lines 39 to 56), cuts the meter to the full bar at +0x1B0 and sets +0x130 (lines 69 to 76), and then works the end out again from +0x140 plus the meter and the start time at +0x110 (lines 77 to 86). The end-time function adds those units to the start's units (`code/6142/sp_end_time_20F37E0.asm` lines 34 to 45). A gain sets +0x130 too (`code/6142/sp_gain_20F4FA0.asm` line 45), so every gain works the end out again; that a non-clamping gain keeps the clamp's anchor follows from the arithmetic of these lines, not from one line. Hydra's side: `last_clamp_tick` in src/core/model.cpp line 757 and `Activation::end_anchor_tick` at line 800, "an end is measured from the note whose timing moves it, the latest clamp at or before the step that set it, else the activation", which `step_transfer_scale` in src/core/squeeze_rating.cpp line 29 measures from. A Rolling in the Deep video case (card 23b23b12: collecting note 63.1 ms early, squeezed note 67.3 ms late) is unchecked: the video is not named and the diagnosis note is uncommitted. The Pitch Dark kit run of 2026-11-13 fits the anchor but does not prove it. Its files are press-1.csv and sp_watch-1.csv in C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-13\pitch-dark-ratios-run1, and its schedule is schedule.json in C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-13\pitch-dark-ratios-prep. Chord 466 collects the phrase that clamps activation 2's end. The schedule priced the end read after chord 466 with that step's own ratio, 1.3926 (the ratio the schedule wrote on that read), and planned it at 158,262.53 ms. The game read 158,268.4 ms, 5.8 ms later. Every end read of that run came 4 to 8 ms later than planned: after chords 144, 166, 437, 466 and 817 the gaps were 5.6, 4.2, 8.1, 5.8 and 4.1 ms (from ch_play_status). So the gap is not specific to the clamp, and the run does not prove the anchor. Chord 644's squeeze-in, timed from that end, went down 14.8 ms before the game's end (161,391.1 ms) and counted: the game's end then moved to 164,374.2 ms.
Game code (6142): RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 24 to 32 and 69 to 86; the current tick, RVA `0x20F3750`, `code/6142/sp_current_tick_20F3750.asm` lines 17 to 27
Hydra: `SpExtension` in src/search/graph.h line 124 (the stored clamp tick); `Activation::end_anchor_tick` in src/core/model.cpp line 800
Ruling: D1: card cebf3006 holds the user's pick "Yes, collecting note (Recommended)" (decision log line 7)
Found: 2026-10-30, session b02ab3e6 (the reference build); the game's anchor 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-41 No backends after a squeezed-out note

Rule: After a squeezed-out note, Star Power has ended, so the engine keeps no backend rows past it and the display agrees. In the game, once the end check fires, deactivation clears the active flag, and only a fresh activation sets it again. The squeezed-out note is judged after the end, and every later note after it, so none of them can be paid with Star Power. Dropping those rows rather than showing them as uncounted is Hydra's own choice, which the ruling below asks for.
Label: Proven in the game's code
Evidence: The game side, read 2026-11-26: the end check calls the deactivate slot when the clock at +0x100 is at or past the end at +0x120 and the active flag at +0x42 is set (`code/6142/sp_end_check_20F63B0.asm` lines 1 to 8). Deactivation clears +0x42, halves the multiplier at +0x48, zeroes the meter at +0x68 and zeroes the end at +0x120 (`code/6142/sp_deactivate_20F5490.asm` lines 9 to 26). The activation sets +0x42 again (`code/6142/sp_activate_20F5640.asm` line 10), and only an activation does (SP-16 to SP-18). SP-29 covers the order of the end check and the frame's hits. The Hydra side: src/search/engine.cpp lines 451 to 462 call `Activation::set_sqout`, with the comment "nothing beyond the sqout note can be a backend squeeze -- there is no way to still be in SP for it". `Activation::set_sqout` (src/core/model.cpp line 842) erases every row after the squeezed-out tick, and `Activation::display_backends` (line 864) skips any such row as a second guard. `backend_row_value` in src/core/backend_value.h line 53 pays such a row 0. Cards 99e42ceb and 135630ac name the engine rebuild.
Game code (6142): the end check, RVA `0x20F63B0`, `code/6142/sp_end_check_20F63B0.asm` lines 1 to 8; the deactivation, RVA `0x20F5490`, `code/6142/sp_deactivate_20F5490.asm` lines 9 to 26
Hydra: `Activation::set_sqout` in src/core/model.cpp line 842, called from src/search/engine.cpp line 462; `Activation::display_backends` in src/core/model.cpp line 864
Ruling: card 99e42ceb: "hydra should not display any backends beyond a squeeze out, that doesnt make any sense. do not just change the display, find where the engine calculates these records and fix it there" (03:55 UTC)
Found: 2026-10-30, session b02ab3e6 (the reference build); the game's code and Hydra's owners 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-50 Petal's 1.6 ms squeeze landed on the kit, and the run scored Hydra's total

Rule: On CHON - Petal (B), Expert Pro Drums with 2x kick, at frame multiplier 4, the kit run played the first path of Hydra's dump and scored 442,735, exactly Hydra's total for it, with every note hit and no excess hit. Every one of its 1,107 presses was judged inside its band, including the path's squeeze: the activation on chord 692 inside the first 0.79 ms of its window and the squeeze-out kick on chord 730 inside the last 0.79 ms of its own, about 1.6 ms of room in all. An earlier run on the same schedule, played as plain Drums by mistake, scored 397,750 with every note hit: plain Drums scores the first chord, a kick and a green cymbal, at 100, where Pro Drums gives 115 (SC-01, SC-02).
Label: Proven in a live run
Evidence: LS-P2 run 2, 2026-11-22, `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-p2-run2\`. `scorestats-after-run.json` reads ProDrums, Expert, modifier DoubleKick, score 442,735, `notes_hit` 1,390 of 1,390, `excess_hits` 0 and `max_streak` 1,390. Hydra's total is the `total` of path 0, 442,735, in `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-p2-prep\dump.json`, the path `schedule.json` there names in its `path_source`. Each of the 1,107 rows of `press-2.csv` has its `judged_ms` inside the band the schedule's press of the same position gives (from `from_ms`, open when `from_strict` is true, to `to_ms`), and each row's `index` is that press's chord. The schedule's squeeze, under activation 2 (`squeezes`, kind SqOut), gives `anchor_room_ms` and `squeeze_room_ms` of 0.79 ms each. Chord 692's blue gem, the activating press, was judged at 114,490.96 ms; its window opens at 114,490.50 ms and the anchor's room ends at 114,491.29 ms (`anchor_aim_ms` -84.93 ms from the chord's 114,576.22 ms). Chord 730's kick, rule `squeeze_out_late`, was judged at 122,577.77 ms, inside its band from 122,577.33 ms (open) to 122,578.13 ms. `sp_watch-2.csv` there shows four activations, the path's four, the third at clock 114,493.99 ms. `frame-settings.json` there records framerate 330, vsync 0 and multiplier 4. The plain Drums run is LS-L1 run 1, 2026-11-22, `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-l1-run1\`: `scorestats-after-ls-l1.json` reads Drums, Expert, score 397,750 and 1,390 of 1,390, and the first row of `press-1.csv` moves the score from 0 to 100, where the first rows of LS-P2 runs 1 and 2 move it from 0 to 115.
Game code (6142): not read for this run; the windows the bands are cut from are TM-19 to TM-22.
Hydra: the path and its total come from Hydra's search, as `hydra_replay` dumps it; the bands come from the press schedule in tools/replay_schedule.cpp.
Ruling: none needed: the game matched Hydra
Found: 2026-11-22, session 1390758e (LS-P2 run 2, LS-L1 run 1).

## The 3 ms leeway

### SP-42 The 3 ms backend leeway is DragonDelgar's scoring rule

Rule: A backend note less than 3 ms after the SP end still counts in the optimal score; exactly 3.0 ms does not. This rule decides only whether a backend row is counted. It does not move where Star Power ends, which is one point (SP-28). The game has no such rule: its end check pays by clock at or past the end only, so a note judged within 3 ms after the end is not paid with Star Power in the game.
Label: Hydra assumes it, never checked
Evidence: Public Hydra at 3b49012c, `git show 3b49012c:hydra/hypath.py` line 678: `is_leeway = be.offset_ms > 0 and be.offset_ms < 3`. Hydra: `counted_without_squeeze` in src/core/backend_value.h line 43 (true when `paid_by_sp_walk` is, or when `offset_ms < leeway_ms`, strict, or when the row has forced points), read by `backend_row_value` at line 53. The game's end check (`code/6142/sp_end_check_20F63B0.asm` lines 1 to 5, read 2026-11-26) compares only the clock with the end, with no leeway. The game holds no 3 ms constant (SP-43).
Game code (6142): none (a scoring rule, not a game rule); the end check, RVA `0x20F63B0`, `code/6142/sp_end_check_20F63B0.asm` lines 1 to 5, has no leeway
Hydra: `Rules::backend_leeway_ms` in src/core/rules.h line 32; `counted_without_squeeze` in src/core/backend_value.h line 43
Ruling: D269 call 4, the user's words (session 61cee421): "there should never be two different answers for where star power ends. ever. the 3ms rule is for whether a backend is included in the optimal score or uncounted. it's an arbitrary number chosen by dragondelgar and i am fine with keeping it so our scores use the same methodology as delgar's hydra". The strict edge at exactly 3.0 ms is D29's record.
Found: 2026-10-30, session 61cee421; the end check's lack of a leeway 2026-11-26, session 246b2b4c (the open-blocks code read)

### SP-43 The game's engine holds no 3 ms constant

Rule: No 3 ms (0.003 s) constant is used by the drum engine or its base classes. A scan of every method of the four engine classes found no 0.003, no 3.0 used as a time, no 3000.0 and no 3000, as an immediate or as a constant loaded from memory. The 13 integer 3s in them are counts, caps, bit tests, interface numbers and one argument to a helper that was not read.
Label: Proven in the game's code
Evidence: A byte search of `GameAssembly.dll` found the double and the float 0.003 once each in .rdata; a scan of every instruction for references to them found six, in static methods of class #182 (`0x3738B0`, `0x373A40`, `0x373F30`, `0x374310`) and two compares in class #707 at `0x16C650`, none in #8288, #8253, #8255 or #8544. The two compares (`code/6142/clock_tick_16C650.asm` lines 105 and 116) test the gap between the audio clock and the raw clock, and line 107 stores the correction when it is over 0.003 s (page 3, TM-12 and TM-47), so they are the clock's drift threshold, not a scoring leeway. A scan of 18,340 operands in the engine address ranges for values near 0.003, or exactly 3.0 or 3000.0, found only scale factors. The immediate scan then read every method start of classes #8253, #8255, #8288 and #8544 in the dump (19, 37, 80 and 159 starts; 28,823 instructions, 8,740 immediates and 1,792 RIP-relative reads). It found no float or double 0.003, 3.0 or 3000.0 as an immediate, no integer 3000, and only eight loads of 3.0, each a multiplier or divisor. The script is `docs/audit/2026-11-08-clone-hero-unknowns/sp43_immscan.py` and its output `docs/audit/2026-11-08-clone-hero-unknowns/sp43_immscan_output.txt`. Each of the 13 integer 3s was read: one counts hits in `code/6142/note_hit_dynamics_20DE770.asm` (lines 14 to 23), and the `mov r9d, 3` at `code/6142/lane_flag_calls_20DF4C0.asm` line 53 is an argument to a helper that was not read. Nested types of the four classes have their own index and were not scanned. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W7.md`, the SP-43 sections. The 2026-10-03 claim over 126 engine methods rests on a lost listing.
Game code (6142): not found, by the complete scan described in the Evidence line
Hydra: `Rules::backend_leeway_ms` in src/core/rules.h line 32 (Hydra's own rule, SP-42)
Ruling: none needed: SP-42's ruling covers the leeway
Found: 2026-10-30, session b02ab3e6 (the reference build); the two compares 2026-11-08, session 77057df2 (docs-gaps search)

## The bot

### SP-44 The bot never gains Star Power

Rule: The game's bot never gains Star Power meter, so it never collects a phrase and never activates. The engine's gain method returns before adding anything when the player kind is Bot (or RemotePlayer).
Label: Proven in the game's code
Evidence: Lines 13 and 14 compare the player kind at +0x190 with 2 (Bot), lines 15 and 16 with 1 (RemotePlayer), each jumping to the return. The kind is set to 2 for a profile whose "is_bot" setting is on by the drums player's kind method (page 7, IN-64), and the command-line loader switches that setting on (page 7, IN-61). Live: both Trippin SP Spike bot runs (Drums and ProDrums, 2026-10-28) have is_bot true, sp_phrases_earned 0 of 11, sp_activations 0 and time_in_sp 0 (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-10-28\l1\bot\); docs/research/2026-10-28-clone-hero-mcp-feasibility.md (Test 1) says bot runs tell nothing about Star Power paths. Run 1, which does use Star Power, was the key-press auto-player (is_bot false in `run1_cal0_scorestats.json`), so it says nothing about the bot (SP-45).
Game code (6142): RVA `0x20F4FA0`, `code/6142/sp_gain_20F4FA0.asm` lines 13 to 16; `#8288+0x190`
Hydra: no owner: Hydra has no bot model
Ruling: none needed: a fact about the game's bot
Found: 2026-10-30, session b02ab3e6 (the reference build)

### SP-45 The key-press auto-player does activate Star Power

Rule: A tool that presses keys for the player (the project's auto-player) collects phrases and activates Star Power, so Star Power checks need it, not the bot.
Label: Proven in a live run
Evidence: Run 1, `run1_cal0_scorestats.json`: is_bot false, sp_phrases_earned 11 of 11, sp_activations 4; `run1_cal0_sp_compare.txt` shows four activations, with "FAIL path activation 5 ...: the game made no activation".
Game code (6142): `#8288+0x42` read live
Hydra: no owner: the player is a tool in tools/ch_probe
Ruling: none needed: a tool fact
Found: 2026-10-30, session b02ab3e6 (the reference build)

## On screen

### SP-46 Whether the 1.1 drums screen shows a Star Power meter

Rule: The 1.1 game has a Star Power meter class, SPBar. Every player, drums included, holds one and sets its fill to the meter amount. Whether the drums screen shows it where a player can see it is not known. A 2026-08-17 video session read the multiplier disc (x8 instead of x4 at a full combo) as the one Star Power sign, and the purple bar under the score as song progress; the meter class reopens that reading.
Label: Unknown
Evidence: session e61236dc (2026-08-17, the Swim to the Moon full-combo video). Its card (docs/sessions/2026-08-17-e61236dc.md, the first roadblock) records that the session took the purple progress bar for the Star Power meter and then found the 16 Star Power runs from the multiplier disc showing x8 at 60 fps. The session's own record, which is not kept, adds that it searched the frames for a real meter first (it correlated every pixel with the Star Power signal and diffed frames before and after an activation). Neither record states that no meter exists. The 2026-11-11 audit read the code (`docs/audit/2026-11-08-clone-hero-unknowns/W10b.md`, section SP-46): the bar's fill method sets the sprite's fill to the amount (`code/6142/spbar_set_fill_14D0D0.asm` lines 21 to 33), the base player holds the bar at +0x90 and forwards to that method (`code/6142/baseplayer_spbar_update_208EA0.asm` lines 2 to 7), and its reset calls it with 0 (`code/6142/baseplayer_spbar_reset_2093D0.asm` lines 21 to 27). Five direct callers reach the fill method (byte scan of il2cpp and .text, `W10b/spbar_callers.txt`). The 2026-11-26 code read adds one fact: `BasePlayer.spBar` is marked SerializeField (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs lines 48741 and 48742), so the bar each player holds is wired in the player's prefab, a game asset the code does not hold. DrumsPlayer inherits that field (dump.cs line 10041). Neither the drums player's prefab nor the callers of the base player's update were read, so whether anything skips the bar for drums is not known. Whether the drums scene draws the bar is a scene asset, not code; no 1.1 drums video with a known game version was found to check by eye. C:\Users\Patrick\Downloads\Hydra\video-tools\README.md lines 235 to 246 (outside the repo) find the disc by its changes at the combo steps, which fits but does not show the claim.
Game code (6142): the bar's fill method `code/6142/spbar_set_fill_14D0D0.asm`; the base player's update `code/6142/baseplayer_spbar_update_208EA0.asm`
Hydra: no owner: Hydra does not read the game's screen; video-tools is a separate tool
Ruling: none needed: a fact about the game's screen
Found: 2026-08-17, session e61236dc; the serialized field 2026-11-26, session 246b2b4c (the open-blocks code read)

## Rows waiting on a live run

SP-18, SP-24, SP-26, SP-30, SP-31, SP-32, SP-33, SP-37, SP-46. Each is on the live-checks page.

## Open splits

SP-26 and SP-37 (Q-107), SP-32 (Q-108), SP-37 (Q-32). SP-28 and SP-29 are recorded on the questions page as Q-50, closed.
