# Fills [FL]

This page covers written fills, the fills the game generates, their deadlines, and when a fill shows up.
It describes build 1.1 (v1.1.0.6142), and build 1.0 (v1.0.0.4045) under its own heading.
"The decompile" on this page means Ghidra's full decompile of build 6142, which `code/README.md` describes; it is not in the repo.
Last write-back: 2026-12-19.

## Written fills

### FL-01 Written fills come from MIDI note 120 and .chart S 64

Rule: The game adds a written fill at four places: the `.chart` reader (event type 0x40, written `S 64`), the `.mid` reader (MIDI note 120, through the helper 0x20CEDC0), and two cache paths.
Label: Proven in the game's code
Evidence: the callers of the fill initialiser `0x20FB9A0`, found by a call scan: in 0x20CEDC0, `0x20E5E70`, `0x213E0C0`, `0x215B7C0` and `0x215BD50`. The `.mid` reader tests the event byte against 0x78 (note 120) before it calls 0x20CEDC0; the `.chart` reader's test is in the decompile lines 25570 to 25594. That two of the paths read a cache is the game survey's reading, not checked.
Game code (6142): the `.mid` fill helper 0x20CEDC0, listed at `code/6142/mid_fill_reader_20CEDC0.asm`; the `.chart` reader `0x213E0C0`; the cache reader `0x20E49D0`, listed at `code/6142/fill_cache_caller_20E49D0.asm`.
Hydra: `kFillMarkerPitch` in src/parse/song.cpp line 808; both parsers end in `place_authored_fills`.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-02 The add-fill method appends a fill and decides nothing

Rule: `0x215BD50` takes a fill object from the track's pool, fills in its start tick, length and flag, and appends it to the track's fill list at `#8661+0x88`. It decides nothing, and it has no direct caller.
Label: Proven in the game's code
Evidence: `code/6142/add_fill_215BD50.asm` lines 17 to 30 (the pool at `+0x30` and the constructor call) and 31 to 66 (the append). A scan of every direct call and jump, the `.data` pointers and the metadata slots found no caller; a delegate call would not show in such a scan, so who calls it stays open. Its body is the same as `0x215B7C0`, listed at `code/6142/add_fill_twin_215B7C0.asm`.
Game code (6142): the add-fill method of class #8661 (scrambled name), RVA `0x215BD50`, `code/6142/add_fill_215BD50.asm` lines 17 to 66.
Hydra: no owner: Hydra has no add-fill step; `place_authored_fills` (src/parse/song.cpp line 383) places each fill.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-03 A written fill lands on a chord up to trunc(resolution / 32) + 1 ticks after its end

Rule: A written fill may land on a chord up to trunc(resolution x 0.03125) + 1 ticks after the fill's end. The 1/32 and the +1 are fixed in the game.
Label: Proven in the game's code
Evidence: `code/6142/fill_to_activation_20CFF60.asm` lines 55 and 56 (the resolution at `[chart+0xb8]` times 0.03125), 61 (the truncating convert) and 62 (`inc rdi`); `code/6142/engine_ctor_20DF680.asm` line 57 shows `[chart+0xb8]` is the resolution.
Game code (6142): the fill-to-activation step of class #8265 (scrambled name), RVA `0x20CFF60`, `code/6142/fill_to_activation_20CFF60.asm` lines 55 to 63.
Hydra: `place_authored_fills` in src/parse/song.cpp lines 390 and 391, with the default `Rules::fill_land_slop_beats` of 1/32 in src/core/rules.h line 52; a user's `hydra_rules.ini` may change the 1/32, never the +1.
Ruling: none needed: same rule. D22 records it: "The fill landing window is floor(resolution x slop) + 1 ticks, as Clone Hero computes it (0x20D0088-0x20D008D). The +1 applies on top of a user's `hydra_rules.ini` slop too." (the decision log's words)
Found: 2026-10-03, session cebf3006; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-04 Each written fill is searched on its own, from the first chord

Rule: The game searches for each written fill's chord on its own, always from chord index 0, so it carries no search position from one fill to the next. A fill whose skip byte at `+0x20` is nonzero is passed over.
Label: Proven in the game's code
Evidence: `code/6142/fill_to_activation_20CFF60.asm` lines 83 to 87 (the skip test), 92 to 96 (the arguments: a constant 0 stored to the stack at line 93, then the call to `0x5DE030`) and 147 (the loop back). This answers D30's open sentence.
Game code (6142): RVA `0x20CFF60`, `code/6142/fill_to_activation_20CFF60.asm` lines 78 to 98 and 147.
Hydra: `place_authored_fills` in src/parse/song.cpp lines 393 to 406 (a fresh search over the whole chord list per fill).
Ruling: none needed: same rule. D30 had left it open: "Open: the search takes a start index, so Clone Hero may carry position between fills; not traced."
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-05 Which chord a written fill takes when chords sit on both sides

Rule: The game takes the first chord strictly after the fill's end and the last chord at or before it. The one at or before is dropped if it is earlier than the fill's start, and the one after is dropped if it is later than end + slop; a chord exactly at the start or at end + slop stays. When both stay, the closer wins, and a tie goes to the later chord.
Label: Proven in the game's code
Evidence: `code/6142/nearest_chord_5DE030.asm` lines 28 (the forward search), 39 (the backward search), 90 to 99 (the strict "outside" tests) and 100 to 113 (`tick(after) - target <= target - tick(before)` returns the after chord); the helpers' meanings are in `code/6142/first_after_search_2C7CF70.asm` lines 65 and 66 and `code/6142/back_search_2C7CE00.asm` lines 69 to 79. The addresses 0x2C7CF70 and 0x2C7CE00 are compiler-generated helpers with no dump entry.
Game code (6142): the nearest-chord helper, RVA `0x5DE030`, `code/6142/nearest_chord_5DE030.asm` lines 28 to 117.
Hydra: `place_authored_fills` in src/parse/song.cpp lines 404 and 405.
Ruling: none needed: same rule. D30: "Each fill takes the last chord at or before its end, but not before its start, or the first chord after its end within the slop. A tie goes to the later chord, and a fill with no chord in bounds is dropped." (the decision log's words)
Found: 2026-10-03, session cebf3006; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-06 With no chord at or before the end, the game takes the next chord however far

Rule: When no chord sits at or before a written fill's end, the game takes the first chord after the end with no check against end + slop, however far away. Hydra drops the fill instead.
Label: Proven in the game's code
Evidence: `code/6142/nearest_chord_5DE030.asm` lines 40 to 60: the before side is -1, so the after chord is returned with no bound test.
Game code (6142): RVA `0x5DE030`, `code/6142/nearest_chord_5DE030.asm` lines 40 to 60.
Hydra: `place_authored_fills` in src/parse/song.cpp line 404 passes the bounds (the fill's start, and its end plus the window) to `chords_around`, which applies them on every side.
Ruling: D30: "Clone Hero's unbounded one-side fallback (B2) is not adopted." ADR 0023 lists it under deliberate differences.
Found: 2026-10-03, session cebf3006; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-07 With no chord after the end, the game falls back to chord 0

Rule: When no chord sits after a written fill's end, the game's backward search restarts at its start index, which is 0 for written fills. So it returns chord 0 of the song, if that chord is before the end tick, with no bound test. Hydra drops the fill.
Label: Proven in the game's code
Evidence: `code/6142/nearest_chord_5DE030.asm` lines 28 to 32 (the start index swapped in when the after side is -1) and 61 to 69 (the before chord returned with no bound test); `code/6142/back_search_2C7CE00.asm` lines 20 to 34; the start index is the constant 0 at `code/6142/fill_to_activation_20CFF60.asm` line 93. The address 0x2C7CE00 is a compiler-generated helper with no dump entry. This is a reading of a loop nobody ran.
Game code (6142): RVA `0x5DE030` lines 28 to 69; the backward helper 0x2C7CE00 lines 20 to 34.
Hydra: `place_authored_fills` in src/parse/song.cpp lines 404 and 405 drop the fill: with no chord after, only the bounded chord before can be picked.
Ruling: D30: "Clone Hero's unbounded one-side fallback (B2) is not adopted." It does not say which chord the game takes on this side, but Hydra drops the fill on both sides, so the ruling covers it.
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-08 A written fill that starts on or after the coda never lands

Rule: A written fill's one own field, the byte at `+0x20`, says the fill is skipped. The track finish sets it to "fill start >= the tick of the chart's first coda event", and the landing step passes over a fill whose byte is set. So a fill that starts exactly on the coda tick is skipped, a fill that starts one tick earlier lands, and a chart with no coda event skips nothing. In both formats the coda is read before any track finish runs. A skipped fill stays in the track's fill list, and the skipped fills are the ones the engine turns into its ending windows: the window builder makes one window for each fill whose byte is set and none for the rest (page 07, IN-88). A mirror method that sets the byte for fills starting before the coda also exists; nothing was found that calls it, so whether it ever runs is not known.
Label: Proven in the game's code
Evidence: The skip: `code/6142/fill_skip_from_coda_215DA70.asm` lines 20 to 24 (no coda, no change) and 46 to 55 (line 54 is `setge`, line 55 stores the byte). The landing step's test: `code/6142/fill_to_activation_20CFF60.asm` lines 86 and 87. The byte is the fill's only own field: `code/6142/fill_init_20FB9A0.asm` line 4, and its `.md`. The `.mid` coda: `code/6142/mid_events_coda_21544E0.asm` line 98 trims the event text, lines 245 to 297 compare the trimmed text whole with `[coda]` and then `coda` (an ordinal, case-sensitive SequenceEqual, so `[CODA]` does not count), line 300 skips a second coda, and lines 310 and 312 build and store the first. The `.mid` reader `0x2155C00` reads the events track before the drum tracks (`docs/audit/note-shuffle/step0/open1/midi_reader_2155C00.asm` line 190 calls `0x21544E0`, line 526 calls the drum reader), so the coda is set before the skip runs. The `.chart` coda: the `[Events]` reader 0x2151830 (`code/6142/events_section_2151830.asm`; the dump lists no method at that address) trims the quoted text of an `E` line, takes off one `[ ]` pair, compares it exactly with `coda`, and stores only the first (the null test at line 668, the constructor at line 677, the store at line 679). The `.chart` loader `0x2161A80` parses every section first (`code/6142/chart_loader_2161a80.asm` line 148 calls the section loop, which sends `Events` to 0x2151830 at `code/6142/section_loop_2150c00.asm` line 131), then runs each track's finish (line 221 calls `0x215C320`), so the coda is set wherever `[Events]` sits in the file. The finish's call to the skip is `docs/audit/note-shuffle/step0/open2/f215c320.asm` line 37. Three `.chart` cases are not read: an unquoted `E coda` line in `[Events]`, the byte `[ctx+0x2c]` that gates both the coda store and the finish (a normal full load takes both), and a twin reader `0x2163170` with no direct caller. A track-local `E coda` inside a drum section sets no coda, because the track event handler `0x213CAF0` loads no coda string (`code/6142/chart_e_handler_213CAF0.asm` holds none). Skipped fills stay in the list: the skip's loop writes only the byte (line 55, `mov byte ptr [rcx + 0x20], al` at 0x215DB70) and goes on to the next fill (line 56). So a skipped fill still counts in FL-27's test (`code/6142/note_builder_20D2EA0.asm` line 285, 0x20D3375), and a chart whose every written fill is skipped gets no generated fills. The mirror method `0x215F610` (`code/6142/fill_skip_before_215F610.asm` line 54, `setl`, then the store at line 55) sets the byte to "fill start < the coda tick", and has no direct caller. Caller lists are direct calls only (byte scan). The windows: `code/6142/fill_windows_build_20D26A0.asm` walks the track's fill list (lines 43 to 58), passes over each fill whose `+0x20` byte is zero (lines 68 and 69, `cmp byte ptr [rdi + 0x20], 0` then `je`), and makes one #8323 for each of the others (lines 70 to 97), holding the fill's start time at +0x10, its length in seconds at +0x18, its start tick at +0x20 and its length in ticks at +0x28. The byte is also the fill initialiser's last argument (`code/6142/fill_init_20FB9A0.asm` line 4). Both chart readers pass 0 there: the `.mid` reader zeroes `r9d` at `code/6142/mid_drum_reader_2155050.asm` line 159 before it calls the helper 0x20CEDC0 (line 163), which hands its own fourth argument on to the initialiser (`code/6142/mid_fill_reader_20CEDC0.asm` lines 7, 25 and 30), and the `.chart` reader zeroes it at `docs/audit/drum-lanes/spec_213e0c0.asm` line 108 before its call at line 114. The two cache paths of FL-01 were not read for this. So on a chart file the game reads, the windows are the coda-skipped fills.
Game code (6142): the skip method of class #8661 (scrambled name), RVA `0x215DA70`, `code/6142/fill_skip_from_coda_215DA70.asm` lines 20 to 55; the `.mid` events reader `0x21544E0`, `code/6142/mid_events_coda_21544E0.asm` lines 98 and 245 to 312; the fill initialiser `0x20FB9A0`; the `.chart` loader `0x2161A80` and `[Events]` reader 0x2151830, `code/6142/events_section_2151830.asm` lines 668 to 679; the landing step `0x20CFF60`, `code/6142/fill_to_activation_20CFF60.asm` lines 86 to 87.
Hydra: `place_authored_fills` in src/parse/song.cpp, which both readers call with the coda tick they find. A skipped fill sets `Song::coda_skipped_fill` (src/parse/song.cpp line 399), and `Song::check_activations` then generates nothing (src/core/song.cpp line 137), so Hydra counts a coda-skipped fill toward the generation test as the game does. Hydra keeps nothing else of a skipped fill: `place_authored_fills` (src/parse/song.cpp lines 383 to 407) moves on to the next fill (line 400), and Hydra has no ending window, no in-window flag and no overhit model.
Ruling: none filed. The two 2026-11-08 "Match the game" answers for FL-08 and for coda-skipped fills sit under `## Unconfirmed` in `docs/agents/rulings/clone-hero.md`, so they are not the user's filed ruling. The `## Confirmed` line of 2026-11-08 covers only which skip rule Hydra's 1.0 mode uses (page 4's 1.0 section). No ruling covers the ending windows. The skip itself is the same rule on both sides, so none is needed for it.
Found: 2026-10-30, session b02ab3e6 (the reference build); 2026-11-08, session 7b39835b; the windows and the mirror method, 2026-11-26, session 052a4239.

### FL-09 A landed fill flags one note of its chord

Rule: A landed written fill sets the activation flag 0x800 on one note of its chord and makes a record: the fill start tick at `+0x28`, the chord at `+0x20`, the chord tick minus the fill start at `+0x30`, and an "active" byte at `+0x38` set to 1. The flagged note is picked by `0x20D51D0`: it keeps the highest set bit of the chord's lane pattern and returns the first note whose type word holds that bit, which is the note on the highest pad. The 1.1 lane bits are KickOrange 1, TomRed 2, TomYellow 4, TomBlue 8, TomGreen 16, CymbalYellow 32, CymbalBlue 64 and CymbalGreen 128 (NL-50), so the order is Green cymbal, Blue cymbal, Yellow cymbal, Green tom, Blue tom, Yellow tom, Red, then the kick, which wins only a chord with no pad: the same order as 1.0 (FL-37).
Label: Proven in the game's code
Evidence: `code/6142/fill_to_activation_20CFF60.asm` line 106 (`or dword ptr [rax + 0x7c], 0x800`) and lines 129 to 139 (the record fields). Lines 99 to 102 call `0x20D51D0` with an all-ones mask (0xffffffff in edx). In `docs/audit/drum-lanes/f20d51d0.asm`, lines 29 to 31 AND that mask with the chord's pattern, lines 33 to 47 smear the bits down and keep only the highest one, and lines 71 to 74 return the first note whose `+0x80` word holds it.
Game code (6142): RVA `0x20CFF60`, `code/6142/fill_to_activation_20CFF60.asm` lines 99 to 147; the pad pick RVA `0x20D51D0`, `docs/audit/drum-lanes/f20d51d0.asm` lines 29 to 74.
Hydra: `SongTimestamp::activation_length` (src/core/song.h line 35) on the chord, and `Chord::activation_note` for the note, which follows this order (task T9 of the 1.0 fills plan); Hydra keeps no per-note flag.
Ruling: the user, 2026-11-21, answering whether Hydra's activation note ranks pads as the game does: "Match the game".
Found: 2026-10-30, session b02ab3e6 (the reference build); 2026-11-08, session 77057df2 (docs-gaps search).

### FL-10 Two written fills that pick the same chord

Rule: When two written fills pick one chord, the game keeps a record for each fill, and both records point at the same note. If activation reads the note's activation flag (0x800), which is not settled, that flag is cleared at the earlier-starting fill's deadline, at the next Star Power gain that reaches half. The clear runs only inside such a gain: one that takes the meter from below half to half or more while Star Power is off (`code/6142/fill_deadline_20DDB70.asm` lines 6 to 16). Hydra keeps only the later fill's length, so Hydra's deadline is later than the game's by the gap between the two fill starts. Example at resolution 480: fills from 9600 and from 10080 both end on a chord at 10560. The game's deadline is where the current tick plus four beats (1920 ticks, FL-20) reaches 9600, at current tick 7680. Hydra prices the deadline at 10080, at current tick 8160. When the two fills start on the same tick, both sides agree.
Label: Proven in the game's code
Evidence: `code/6142/fill_to_activation_20CFF60.asm` makes one record per fill and never looks for an earlier record on the same note: it ORs 0x800 into the note's flags (line 106), stores the note at +0x20 (line 129), the fill start at +0x28 (line 134), the length at +0x30 (lines 135 to 138) and active = 1 at +0x38 (line 139), then appends the record (line 145). The deadline loop in `code/6142/fill_deadline_20DDB70.asm` adds the lead at +0x300 to the current tick at +0x108 (lines 24 to 26; +0x108 is FL-22), takes records in list order and stops at the first whose start is past that sum (line 46), and clears the record's active byte and the note's 0x800 (lines 48 to 51). The lead is four times the resolution, set in the drum engine's constructor (`code/6142/engine_ctor_20DF680.asm` lines 57 and 68 to 69). Two things are not settled: which of the two flags the activation reads (the note's 0x800 or the record's active byte), and the reading assumes the fill list is in start order. Hydra side: `place_authored_fills` calls `apply_fill_end` for each fill (src/parse/song.cpp line 405), and `apply_fill_end` overwrites `activation_length` with the chord tick minus that fill's start (line 355), so the later fill's start wins. A scan of the library with Hydra's landing rule found 2 charts with two fills on one chord (Pangaea - A Gateway to Nothing and RAT KING - Open Hands to the Void). Keeping only the earlier fill on each shared chord changed neither best score, 722,900 and 260,970. That scan is recorded only in `docs/audit/2026-11-08-clone-hero-unknowns/user-answers.md`, the FL-10 lines; no script for it was kept.
Game code (6142): RVA `0x20CFF60`, `code/6142/fill_to_activation_20CFF60.asm` lines 106 to 145; RVA `0x20DDB70`, `code/6142/fill_deadline_20DDB70.asm` lines 24 to 51.
Hydra: `place_authored_fills` in src/parse/song.cpp line 405 and `apply_fill_end` at line 354.
Ruling: the user, 2026-11-08: "Record it only". Hydra keeps the later fill's deadline, and this block records the difference; questions page Q-82 records it too.
Found: 2026-10-30, session b02ab3e6 (the reference build); the landing step and the library scan 2026-11-08, sessions 7b39835b and 428cf079.

## Build 1.1 generated fills and the deadline

### FL-11 The note builder is the generator's one caller, on drum tracks only

Rule: The generator `0x20D2B30` has one direct caller, the note builder `0x20D2EA0`. The builder reaches the fill step only for the Drums (6) and ProDrums (9) instruments; every other instrument gets an empty fill list. The builder has four call sites, so every route that builds notes gets the same fill decision.
Label: Proven in the game's code
Evidence: a scan of every direct call in the DLL finds one reference to `0x20D2B30`, at 0x20D33A4; `code/6142/note_builder_20D2EA0.asm` line 296 is the call, lines 153 to 156 the instrument tests, line 228 the only path to line 278. The enum values are in `dump.cs` lines 533184 to 533197. The four builder call sites match the committed `docs/audit/note-shuffle/step0/open34/callers.txt` lines 1 to 4.
Game code (6142): the note builder of class #8265 (scrambled name), RVA `0x20D2EA0`, `code/6142/note_builder_20D2EA0.asm` lines 153 to 296; the generator, RVA `0x20D2B30`.
Hydra: `Song::check_activations` in src/core/song.cpp line 136 is the one place that picks the generator; Hydra loads drums only.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-12 Written and generated fills reach the engine the same way

Rule: Written fills and generated fills reach the engine as the same record type, in the same slot of the builder's result. With no chords the generator returns an empty list at once, and it never writes to the track's fill list.
Label: Proven in the game's code
Evidence: `dump.cs` lines 528351 and 528413 (both steps return a list of #8322); `code/6142/note_builder_20D2EA0.asm` lines 289 to 299, 358 to 365, 393 and 424. `code/6142/fill_generator_20D2B30.asm` lines 49 to 63 (the empty return) and 153 to 179 (its only stores).
Game code (6142): RVA `0x20D2EA0` and RVA `0x20D2B30`, lines as above.
Hydra: `SongTimestamp::activation_length` (src/core/song.h line 36) holds written and generated fills alike; `Song::check_activations` returns on an empty chord list (src/core/song.cpp line 143).
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-13 The generator starts at the second measure line

Rule: The generator's first candidate is the second measure line (index 1); index 0 is never tried.
Label: Proven in the game's code
Evidence: `code/6142/fill_generator_20D2B30.asm` lines 71 (`mov ebx, 1`), 77 (the loop test) and 79 to 97.
Game code (6142): the generator of class #8265 (scrambled name), RVA `0x20D2B30`, `code/6142/fill_generator_20D2B30.asm` lines 71 to 97.
Hydra: `Song::place_fills_ch11` in src/core/song.cpp line 266 (`line = 1`).
Ruling: D229: chose "Adopt CH's rule (Recommended)" to "Clone Hero starts a generated fill on the measure line ...".
Found: 2026-10-12, session 28fad19c.

### FL-14 A generated fill's chord must sit within trunc(resolution / 2) + 1 ticks of its line

Rule: A generated fill's chord must be within trunc(resolution x 0.5) + 1 ticks of its measure line, on either side, edge included.
Label: Proven in the game's code
Evidence: `code/6142/fill_generator_20D2B30.asm` lines 66 and 67 (the resolution times 0.5, decoded in the listing's comment), 70 to 72 (the truncating convert and `inc rax`) and 116 to 126 (a distance over the limit skips, so equal stays). The 0.5 has no meter term, so the limit is half a quarter note in every meter; no 6/8 or 7/8 run exists for it either.
Game code (6142): RVA `0x20D2B30`, `code/6142/fill_generator_20D2B30.asm` lines 64 to 126.
Hydra: `Song::place_fills_ch11` in src/core/song.cpp lines 257, 258 and 278, with the default `fill_max_distance_beats` of 0.5 in src/core/rules.h line 46.
Ruling: D234: chose "Copy Clone Hero (Recommended)" to "Clone Hero can place a generated fill on a chord just before its measure line ...".
Found: 2026-10-12, session 08261223; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-15 The nearest chord wins, a tie goes to the later one, and the search start moves only on a placement

Rule: The generator takes the chord nearest the line, and a tie goes to the later chord. Its search starts at the last chord that took a fill (0 before the first), and a skipped line does not move that start.
Label: Proven in the game's code
Evidence: `code/6142/nearest_chord_loop_5DDB50.asm` lines 79 to 84 (the `jg` at line 83 returns the before chord only when the after chord is strictly farther, so an equal distance returns the later chord); `code/6142/fill_generator_20D2B30.asm` lines 73 (start 0), 98 to 104 (the call), 128 (the start stored only for an accepted chord) and 180, 184 and 189 (restored on every skip).
Game code (6142): the nearest-chord wrapper, RVA `0x5DDB50`, `code/6142/nearest_chord_loop_5DDB50.asm` lines 79 to 84; RVA `0x20D2B30` lines 73 to 192.
Hydra: `Song::place_fills_ch11` in src/core/song.cpp lines 270 to 276: the tie goes to the later chord, but its pointer moves on every line. That picks the same chord except at the tail of a song (FL-18).
Ruling: none needed: same rule, except FL-18. D74 records the tie as "unverified against Clone Hero" (the decision log's words).
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-16 A generated fill runs from its line to its chord

Rule: A generated fill starts on its measure line and ends at its chord, so its length is the chord tick minus the line tick, which is zero or negative for a chord on or before the line.
Label: Proven in the game's code
Evidence: `code/6142/fill_generator_20D2B30.asm` lines 145 to 148, 168 (the record's `+0x28` = the line tick) and 169 to 173 (`+0x30` = chord tick minus line tick).
Game code (6142): RVA `0x20D2B30`, `code/6142/fill_generator_20D2B30.asm` lines 145 to 173.
Hydra: `Song::place_fills_ch11` in src/core/song.cpp line 288.
Ruling: D229: chose "Adopt CH's rule (Recommended)" to "Clone Hero starts a generated fill on the measure line ...".
Found: 2026-10-12, session 28fad19c; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-17 The next candidate is four lines on after a fill, one line on after a miss

Rule: After a generated fill the next candidate is four measure lines later; after a line with no chord close enough it is the next line. The four is a literal in the code.
Label: Proven in the game's code
Evidence: `code/6142/fill_generator_20D2B30.asm` line 182 (`add ebx, 4` after a placement) and lines 184 to 192 (`sub ebx, 3` then `add ebx, 4`, a step of one, on the two skip paths).
Game code (6142): RVA `0x20D2B30`, `code/6142/fill_generator_20D2B30.asm` lines 181 to 192.
Hydra: `kLinesAfterFill` (src/core/song.cpp line 159), a fixed 4 that both generators step by: `Song::place_fills_ch11` at line 289 and `Song::place_fills_ch10` at line 237. No setting changes it.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-18 At the tail of a song the generator compares the line with an older chord

Rule: When no chord sits after a measure line, the game's "chord before the line" is searched downward from the carried start index, so it finds the last chord that took a fill, not the song's last chord. That chord is far from the line, so the line is skipped. Hydra takes the song's true last chord, which can be a few ticks before the line and take a fill.
Label: Proven in the game's code
Evidence: `code/6142/nearest_chord_loop_5DDB50.asm` lines 25 to 29 (the start index swapped in when the after side is -1) and 51, 52 and 93 (the before chord returned); `code/6142/back_search_2C7CE00.asm` lines 20 to 34; `code/6142/fill_generator_20D2B30.asm` lines 116 to 126 (the distance test then fails). The backward search's range comes from the enumerator constructor `0x5FB640` and its `MoveNext` `0xFEC570`, which `code/6142/back_search_2C7CE00.md` line 8 describes, so the code label holds. The address 0x2C7CE00 is a compiler-generated helper with no dump entry. No run has shown it.
Game code (6142): RVA `0x5DDB50` lines 25 to 29 and 51 to 93; RVA 0x2C7CE00 lines 20 to 34; RVA `0x20D2B30` lines 98 to 126.
Hydra: `Song::place_fills_ch11` in src/core/song.cpp lines 270 to 276 (the last chord when nothing follows the line).
Ruling: open split: see questions page Q-36
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-19 The 1.1 fill deadline

Rule: Just before the engine adds Star Power, if the meter is below half, the addition would reach half, and Star Power is not active, every recorded fill whose start tick is at or before (current tick + 4 quarter notes) loses its record's active byte and its chord's 0x800 flag. A fill whose start is one tick past that stays. Fills are tested in list order from a carried index, and the first fill past the deadline ends the loop.
Label: Proven in the game's code
Evidence: `code/6142/fill_deadline_20DDB70.asm` lines 6 to 16 (the three guards, which include the "meter reaches half" trigger), 24 to 26 (the deadline = `+0x300` + `+0x108`), 45 (the compare that stops at the first fill past the deadline), 47 to 51 (the clears) and 69 (the tail jump to `0x20F4FA0`). The decompile lines 668 to 710 agree.
Game code (6142): the deadline method of class #8255 (scrambled name), RVA `0x20DDB70`, `code/6142/fill_deadline_20DDB70.asm` lines 6 to 69.
Hydra: `activation_fill_deadline_ms` in src/search/graph.cpp lines 66 to 71 (fill start minus `kCh11FillLeadBeats` times the resolution; `kCh11FillLeadBeats = 4` in src/search/graph.h line 74).
Ruling: none needed: same rule (ADR 0010: "Hydra's rule already said this").
Found: 2026-10-12, the fill evidence read; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-20 The four-beat lead is the resolution times 4, in every meter

Rule: The lead at `#8255+0x300` is the chart resolution, truncated to a whole number and multiplied by 4, written once in the drum engine's constructor. It has no meter term, so it is 4 quarter notes in every time signature.
Label: Proven in the game's code
Evidence: `code/6142/engine_ctor_20DF680.asm` lines 57 (the truncating convert of `[chart+0xb8]`) and 68 and 69 (`shl rax, 2` at 0x20DF7B7, then the store to `+0x300`). No 6/8 or 7/8 run exists.
Game code (6142): the drums engine constructor, RVA `0x20DF680`, `code/6142/engine_ctor_20DF680.asm` lines 57 to 69.
Hydra: `kCh11FillLeadBeats` times `tick_resolution` in src/search/graph.cpp lines 68 and 69.
Ruling: none needed: same rule
Found: 2026-10-12, the fill evidence read; listed 2026-10-30, session b02ab3e6 (the reference build).

### FL-47 The 1.1 fill lead does not change with the speed

Rule: The four-beat lead is built from the file's own resolution, not the speed-scaled one, and the deadline compares it with the clock's chart tick, so the lead is four beats of the chart at every speed. In real time it lasts longer at a slower speed.
Label: Proven in the game's code
Evidence: FL-20's listing reads chart +0xB8 (`code/6142/engine_ctor_20DF680.asm` line 57), which `code/6142/song_resolution_set_212C0B0.asm` stores as the file's value; the speed-scaled resolution is +0xB0 (page 3, TM-56). The clock's tick at engine+0x108 (FL-22) is made by the chart's time-to-tick method (`code/6142/engine_clock_update_20F4950.asm` lines 42 and 74 call `0x212BCC0`), which reads +0xB0, so a time in game seconds gives the file's own tick. The 1.0 build has no four-beat lead: its deadline counts real seconds at every speed (FL-48), and its measure lines and Star Power sizes stay on the file's ticks (FL-49, FL-50).
Game code (6142): the drum engine constructor, RVA `0x20DF680`; the engine clock update, RVA `0x20F4950`; time to tick, RVA `0x212BCC0`.
Hydra: `activation_fill_deadline_ms` in src/search/graph.cpp lines 66 to 71 counts `kCh11FillLeadBeats` (src/search/graph.h line 74) in `SongTiming::tick_resolution`, the file's own resolution, at every speed, and turns the deadline tick into time through the song's timing, which divides by the speed (page 3, TM-56 and TM-44).
Ruling: none needed: same rule
Found: 2026-11-23, session 46353d99.

### FL-21 The deadline's "half" is twice a base of resolution times 7.5

Rule: The half meter the deadline tests is `#8288+0x1B8`, twice a base derived from the resolution times 7.5; the full meter at `+0x1B0` is four times that base, so a full bar is 30 times the resolution when that product is whole.
Label: Proven in the game's code
Evidence: `code/6142/engine_ctor_20F79E0.asm` lines 162 to 170 (the multiply by 7.5 at line 162 and the store to `+0x1b8` at line 168). A scorestats file of Trippin SP Spike has `sp_bar_ticks` 5760, which is 4 x (192 x 7.5). What the call to 0x2C49A60 in between does was not read.
Game code (6142): the base engine constructor, RVA `0x20F79E0`, `code/6142/engine_ctor_20F79E0.asm` lines 162 to 170.
Hydra: none here; the meter size is page 5's row.
Ruling: none needed: page 5 owns the meter size
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-22 What the long at engine+0x108 holds

Rule: The deadline adds `+0x300` (four beats of ticks) to the engine field at #8288+0x108, and that field is the chart tick of the engine's current time, rounded toward zero. It is not the song clock in whole milliseconds. The field is the second half of a 16-byte pair at +0x100: the current time in seconds, then its tick. The engine starts with the pair (-2.0 s, tick 0).
Label: Proven in the game's code
Evidence: the il2cpp dump C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs (outside the repo) puts a 16-byte struct of class 8496 at +0x100, a `double` then a `long` (lines 540411 and 540412), so +0x108 is the struct's `long`. A scan of every method of the base engine class 8288 and the classes under it for stores to +0x100 or +0x108 found only whole-pair stores, in four methods. The constructor stores a pair whose tick is 0 (`code/6142/engine_ctor_20F79E0.asm` lines 36, 42 and 44). Each other store builds the pair from a time and that time's tick, or puts back a saved pair (`code/6142/engine_set_clock_20F4310.asm` lines 6 to 22; `code/6142/engine_clock_update_20F4950.asm` lines 22, 42 to 55, 61 and 74 to 85). The fourth writer is `code/6142/three_step_loop_20F5330.asm`: line 19 saves the pair, line 52 stores a new one and line 62 puts the saved pair back. The pair is built by the struct's constructor 0x2117120, which stores the double first and the long 8 bytes after it (`movsd [rcx], xmm1` then `mov [rcx+8], r8`), and dump.cs gives its signature as (double, long). The scan's script (W6's w6b_fieldwrites.py) was not kept. The tick comes from the chart method in `code/6142/time_to_tick_212BCC0.asm`, which turns seconds into a tick: tempo entry tick + truncate((time - entry time) x resolution x tempo / 60) (lines 74 to 92). The clock update then passes +0x108 to the tempo-segment lookup (`code/6142/engine_clock_update_20F4950.asm` lines 92 to 97), which takes a tick. The deadline compares fill start ticks with it (`code/6142/fill_deadline_20DDB70.asm` lines 24 to 46), so the units agree. The scan covers stores in those classes' own code only; a store from another class, or through a pointer to the field, was not searched. Result file: `docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section FL-22.
Game code (6142): field #8288+0x108, the tick half of the pair at +0x100; writers in `code/6142/engine_set_clock_20F4310.asm` and `code/6142/engine_clock_update_20F4950.asm`; the tick formula `code/6142/time_to_tick_212BCC0.asm` lines 74 to 92.
Hydra: no owner: Hydra's deadline rule is FL-23 and does not read this field
Ruling: none needed: no Hydra rule depends on it
Found: 2026-10-30, session b02ab3e6 (the reference build); the field's writers 2026-11-11, session 428cf079.

### FL-23 Hydra's exact boundary at the deadline

Rule: The game clears a fill when the current tick plus four beats reaches the fill's start tick; a fill that starts exactly on that sum is cleared. Hydra does not clear at that tick. It keeps the fill until Star Power's ready time passes the deadline by more than 85 ms (the timing step), and at exactly 85 ms past the deadline it still keeps it. So at the edge the two differ: Hydra offers a fill the game has already cleared, whenever Star Power becomes ready after the deadline and no more than 85 ms after it. How often this changes a real chart was not measured.
Label: Proven in the game's code
Evidence: game side: `code/6142/fill_deadline_20DDB70.asm` adds the lead to the current tick (lines 24 to 26) and jumps past the clear with `jg` when the fill's start is greater than the sum (line 46), so a start equal to it is cleared (lines 48 to 51). Hydra side: `fill_refuses` refuses only when `fill_e_offset` is below minus the early-fill window it is given (src/core/model.h; the window is FL-24's). tests/test_model.cpp pins that exactly the window late still spawns and a hair later refuses, and tests/test_fills_and_skips.cpp tests the same edge on a chart. The fill-comparison ruling "85 ms both sides" (`docs/agents/rulings/clone-hero.md` line 24) is about the fill-comparison tool and does not name this edge.
Game code (6142): RVA `0x20DDB70`, `code/6142/fill_deadline_20DDB70.asm` lines 24 to 51.
Hydra: `activation_fill_deadline_ms` in src/search/graph.cpp line 62; `fill_e_offset` and `fill_refuses` in src/core/model.h.
Ruling: the user chose to record this difference, 2026-11-11 (session 428cf079: "Approve the moves"); Hydra keeps its own reach, the `Early fill window` setting (FL-24).
Found: 2026-10-30, session b02ab3e6 (the reference build); the edge 2026-11-11, session 428cf079.

### FL-24 The game's deadline is an exact tick compare; Hydra's early fill is its own model

Rule: The game's deadline is an exact tick compare with no millisecond allowance. The clear runs only when a Star Power gain carries the meter from under half to half or more while Star Power is off, and it compares each fill's start tick with the engine's clock tick at that moment plus four beats; a start equal to that sum is cleared. So in the game the ready moment is the engine's clock when the credited hit is processed, not the note's chart time. Hydra's early-fill window, one number on both sides of the deadline (Star Power ready after it on the orange side, before it on the white side), is Hydra's own model of an early hit moving the Star Power ready moment. The number is the `Early fill window` setting, 60 ms<!-- default: kDefaultEarlyFillWindowMs --> by default, from 0 to the 85 ms timing step.
Label: Hydra assumes it, never checked
Evidence: the game side has no millisecond term (`code/6142/fill_deadline_20DDB70.asm` lines 24 to 51). In that listing, lines 9 to 16 test the meter at +0x68 against half at +0x1B8 and Star Power active at +0x42. Lines 24 to 26 add the four-beat lead at +0x300 to the clock tick at +0x108. Lines 45 and 46 compare the fill's start at +0x28 with that sum and skip only when it is greater, and line 51 clears the 0x800 flag. Line 69 then jumps on to the base Star Power gain. How far from its chart time a hit can be processed (the hit window and the lag of the frame that judges the press) is not in this listing. The 2026-11-26 code read did not find that lag, so whether Hydra's window matches the game's real hit timing still needs the live check. Hydra: `fill_refuses` refuses when the offset is below minus the window and `is_e0` marks the E when it is below the window (src/core/model.h). Both take the window as an argument, so the two sides read one number. The window comes from `Settings::early_fill_window_ms`, whose default is `kDefaultEarlyFillWindowMs` and whose top edge is `kTimingStepMs`. Whether the game's own hit timing reaches that far is TM-27's question.
Game code (6142): RVA `0x20DDB70`; the fill-end grant in FL-31.
Hydra: `fill_refuses` and `is_e0` in src/core/model.h, given the window from `Settings::early_fill_window_ms`. The Paths tab's early fill row (Dynamic Hit Window) rests on the same model: `early_fill_window_end` in src/core/note_window.h takes the game's per-note side of the note that made Star Power ready (`Activation::sp_ready_tick`, TM-22) less the early fill figure (`early_fill_safe_ms`). The row prints that note's window and chord with no frontend or backend word (`role_word`). It is display only and shows on every early fill badge, required or optional, with time to spare or not.
Ruling: D250: the user asked to "change the early fill search to allow orange timing up to 85ms", and on the charts that gained an E fill said "Keep them. The extra E fills in the notation are fine." D270 item 8 then made the reach the one hit window number. D344: on 2026-11-15 the user ruled "so we should use the hit window. and stop inventing our own numbers.", so the white side reads the hit window too. Later that day the user ruled "make the early fill threshold an adjustable setting pinned to one number in both directions" and "analysis settings panel, default 60ms, supports 0ms to 85ms" (docs/agents/rulings/code-and-engine.md), so the window is now that setting.
Found: 2026-10-15, session c35a4b7d; 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-25 The game did not offer an early fill on Trippin path 3

Rule: On Trippin SP Spike, the game did not offer path 3's E0 fill at tick 34944 in three bot runs; it activated at the next fill, tick 38016, each time. The saved watch logs fit the plain deadline (FL-19): the note that fills the meter to half sits on the deadline tick itself, the bot hits notes about on time (a median 0.42 ms early), and the meter's first reading at half came after the deadline in every run, 4.0 and 6.5 ms after in runs 1 and 2 and 5.5 ms after in run 2b, where the rise itself falls between 0.5 ms before and 5.5 ms after; Hydra's path counted on an early hit. The fill's own flag, the engine's tick at the hit and the game's own fill start were not read, so the deadline is the reading that fits the logs, not a proven cause.
Label: Proven in a live run
Evidence: `tools/ch_probe/experiments/results/overlay-spike/run1_cal0_sp_compare.txt` line 34, `run2_cal30_sp_compare.txt` line 34 and `run2b_vid30_sp_compare.txt` line 32 each say "FAIL activation 3 not on the path's chord: game tick 38016, path act_tick 34944". The bot hit notes a median 0.42 ms early, not 85 ms early. The deadline: Hydra's score file of the chart, C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\efl-prep\trippin-score.json (outside the repo, written with hydra_replay score and no path, 2026-11-12), has the chord at tick 34944 with is_fill true and fill_start 34944. The chart (C:\Clone Hero\songs\Hydra Probe\Trippin SP Spike\notes.chart) has Resolution 192 and Offset 0, so the deadline tick is 34944 - 4 x 192 = 34176, which is 100,484.870 ms by its 194 tempo entries; the compare files' line 8 gives the same chord, "chord 497 (tick 34176, 100484.9 ms)", as the phrase-end chord whose rise took the meter from 1440 to 2880, half of sp_max 5760. The game's start of that fill: the chart writes no fill (no S 64 line), so the fill is generated; FL-16 starts a generated fill on its measure line, and FL-26's grid puts this chart's lines at 0, 768, 1152 and every 768 ticks after (TS 4 at 0, TS 2 at 768, TS 4 at 1152, no other change), so 34944 = 1152 + 44 x 768 is a line and the page gives the game the same start as Hydra; no game read of that fill exists. The clocks: each watch row's clock_s times 1000 is compared directly with chart ms, as sp_compare.py does (its lines 12 to 14), because TM-15 shows a 30 ms audio or video calibration does not move the engine clock against the chart; the three activation rows read 111,796.734, 111,794.260 and 111,796.234 ms, 1.5 to 4.0 ms after tick 38016's 111,792.710 ms. The rows, each the last change from below half to half with sp_active_byte 0 before activation 3 (file line numbers, header is line 1): `run1_cal0_sp_watch.csv` line 22505 reads 2880 at 100,488.899 ms, +4.029 ms after the deadline, and line 22504 reads 1440 at 100,485.869 ms (+0.999 ms); `run2_cal30_sp_watch.csv` line 22637 reads 2880 at 100,491.381 ms, +6.511 ms, and line 22636 reads 1440 at 100,485.321 ms (+0.450 ms); `run2b_vid30_sp_watch.csv` line 22673 reads 1440 at 100,484.342 ms (-0.528 ms), and line 22674 reads 2880 at 100,490.402 ms, +5.532 ms. So runs 1 and 2 show the rise after the deadline, and run 2b places it between 0.528 ms before and 5.532 ms after. By FL-23 a fill whose start equals the current tick plus 768 is cleared, so an on-time hit of the tick-34176 note clears it; which tick the engine held at that hit was not read. A scratch script outside the repo read these numbers, on 2026-11-12.
Game code (6142): the deadline method, RVA `0x20DDB70` (FL-19); no function decides this one alone, and the fill's flag was not read in these runs.
Hydra: `is_e0` and `fill_refuses` in src/core/model.h lines 322 and 318; `activation_fill_deadline_ms` in src/search/graph.cpp line 62.
Ruling: none found
Found: 2026-10-28, session f756d547; the deadline read from the saved logs 2026-11-12, session f7baa4ed.

## The grid restart at a meter change

### FL-26 The measure grid restarts on the first beat at or after a meter change

Rule: The grid is built beat by beat from tick 0 to the song's end, each step trunc(resolution x 4.0 / denominator) ticks. A new measure begins on the first beat at or after a time-signature change, where a change means the numerator or the denominator differs from the previous beat's signature; the beat and measure counters go back to zero there. Only measure lines go into the list the generator reads. The end is the song-end call `0x212E130`, so measure lines past the last chord exist.
Label: Proven in the game's code
Evidence: `code/6142/grid_restart_20DACA0.asm` lines 24 to 33 (the song-end call), 66 to 106 (the signature in force), 107 to 126 (the change test and the reset), 127 to 136 (the wrap), 185 to 192 (the step) and 193 and 194 (the stop); `code/6142/grid_add_line_20CF2B0.asm` lines 107 to 119 (only kind 0 adds a measure line). The 4.0 is a `.rdata` value with no name in `constants.py`, and the kinds 1 and 2 as "beat" and "sub-beat" are a reading of how the code uses them, not checked. The address 0x20CF2B0 is a compiler-generated helper with no dump entry.
Game code (6142): the grid builder of class #8257 (scrambled name), RVA `0x20DACA0`, `code/6142/grid_restart_20DACA0.asm` lines 24 to 198; RVA 0x20CF2B0 lines 107 to 119.
Hydra: `MeasureIndex` in src/core/timing.h line 125 and `MeasureIndex::first_measure_line_at_or_after` in src/core/timing.cpp line 196; `Song::place_fills_ch11` stops at the last reachable chord.
Ruling: D230: chose "CH's grid, everywhere (Recommended)" to "Hydra has one measure grid ...".
Found: 2026-10-12, session 28fad19c; listed 2026-10-30, session b02ab3e6 (the reference build).

## Whether written fills stop generated ones

### FL-27 A track gets generated fills only when its written-fill list is empty

Rule: The note builder runs the generator only when the track's fill list has a count of 0. With one or more written fills in the list it places them and skips the generator, so any written fill on a track stops generated fills for that whole track.
Label: Proven in the game's code
Evidence: `code/6142/note_builder_20D2EA0.asm` lines 278 to 299: the list at `[rbp+0x88]` (line 280), its count compared with `r13d` (line 285), which is zeroed at line 134 and not written before; equal jumps to the generator call, else line 289 calls `0x20CFF60`. The committed `docs/audit/note-shuffle/step0/open2-refute/f20D2EA0.asm` lines 134 and 281 to 297 show the same test. This settles the reserved question Q-70 on the game's side.
Game code (6142): RVA `0x20D2EA0`, the test at 0x20D3375, `code/6142/note_builder_20D2EA0.asm` lines 278 to 299.
Hydra: `Song::check_activations` in src/core/song.cpp lines 138 and 139 (`if (ts.has_activation()) return;`), and line 137 for a written fill the coda skipped (FL-08): such a fill lands on no chord, yet Hydra counts it toward the generation test as the game does, through `Song::coda_skipped_fill`.
Ruling: none needed for charts whose written fills land: same rule. For coda-skipped fills, the user, 2026-11-08: "Match the game" (`docs/agents/rulings/clone-hero.md`, the 2026-11-08 line for coda-skipped fills). The one case that still differs is FL-28. D271 item 2 asked for a live check ("Yes, check it"), which would only confirm this.
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-28 A written fill that lands nowhere still stops generation in the game

Rule: The game counts the written fills before any of them lands on a chord, so a written fill that finds no chord still stops generation. Hydra tests whether any chord ended up holding a fill, after the landing step has dropped some. On a chart whose only written fills reach no chord, Hydra generates fills across the chart and the game generates none.
Label: Proven in the game's code
Evidence: `code/6142/note_builder_20D2EA0.asm` lines 285 to 299: the count test comes before the landing call to `0x20CFF60`. Hydra side: `place_authored_fills` drops a fill with no chord (src/parse/song.cpp line 383 on), then `Song::check_activations` tests the landed chords (src/core/song.cpp lines 138 and 139).
Game code (6142): RVA `0x20D2EA0`, `code/6142/note_builder_20D2EA0.asm` lines 280 to 299.
Hydra: `place_authored_fills` in src/parse/song.cpp line 383; `Song::check_activations` in src/core/song.cpp line 136. A fill the coda skipped is not this case: it stops generation as in the game (FL-27, FL-08); only a fill that reaches no chord still lets Hydra generate.
Ruling: open split: see questions page Q-37
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-29 The fill list belongs to one instrument and difficulty

Rule: The list the builder tests belongs to one (instrument, difficulty) track. The `.chart` reader adds a fill to its own section's track, so a `.chart` fill written for Expert only does not stop generation on Hard. The `.mid` drum reader adds a note-120 fill to the Expert track and then copies Expert's fill list into every other difficulty of the same instrument, so a `.mid` fill counts on all four difficulties.
Label: Proven in the game's code
Evidence: `code/6142/note_builder_20D2EA0.asm` lines 36 to 62 and `code/6142/track_lookup_20CFD40.asm` lines 31 to 44 (index = instrument x a static + difficulty); the `.chart` side is the decompile lines 25570 to 25594. The `.mid` side is `code/6142/mid_drum_reader_2155050.asm`. Lines 91 to 95 ask the track lookup for difficulty 3, Expert, and keep the track in `r13`. Lines 152 to 163 send event byte 0x78 (120) to the add-fill helper with that track; the helper writes the fill list at the track's +0x88 (`code/6142/mid_fill_reader_20CEDC0.md`). After the event loop, line 453 calls the track slice (`code/6142/track_slice_2152B20.asm`), and lines 462 to 490 walk the tracks it returns. Lines 469 and 470 skip only the Expert track itself. For every other track, lines 473 to 490 `AddRange` Expert's lists at +0x78, +0x70 and +0x88 into it, with no test of whether Expert's lists are empty. The 2026-11-11 audit read the same lines first (`docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section FL-29), and the 2026-11-26 code read re-read them and found them as stated. No live load of a `.mid` with an Expert-only fill was run.
Game code (6142): the track lookup 0x20CFD40; the `.chart` reader `0x213E0C0`; the `.mid` drum reader `0x2155050`, `code/6142/mid_drum_reader_2155050.asm` lines 91 to 95, 152 to 163 and 453 to 490.
Hydra: `Song::check_activations` in src/core/song.cpp line 136 runs once per loaded difficulty. In src/parse/song.cpp, `kFillMarkerPitch` (line 808) is handled at note-on (line 1077) and note-off (line 1105) with no difficulty test, while the lane markers at line 1092 test the difficulty through `midi_lane_shows_at`. So every difficulty Hydra loads from a `.mid` gets the same fills, as in the game.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build); 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-30 A stitched chart loses its generated fills unless every song's fills are written

Rule: A stitched chart (several songs joined) gets no generated fills once any part of it holds a written fill, because the test is track-wide (FL-27).
Label: Proven in the game's code
Evidence: follows from FL-27's listing; the stitched chart itself was never loaded in Clone Hero (card for session 436770bd, line 25). In that session, 24 of the source songs had no fill markers, so the stitched chart would have lost all their activation fills (card line 11). One more source, Metropolis Pt. 1, got no fills written at first; the card says the cause was not found. One possible cause is that its one written fill landed on no chord, which FL-28 would count as stopping generation; no session record shows that was the cause. The way round it is to write every song's fills out: take each source's fill chords from `hydra_replay score` (the `is_fill` chords) and write an explicit fill span ending on each one.
Game code (6142): RVA `0x20D2EA0`, `code/6142/note_builder_20D2EA0.asm` lines 278 to 299.
Hydra: `Song::check_activations` in src/core/song.cpp lines 138 and 139.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

## The search position

The search position of the written-fill search is FL-04, and the generator's is FL-15 and FL-18.

## The fill-end miss grant

### FL-31 A missed fill-end note is hit for you when Star Power can activate

Rule: When Star Power can be activated, a missed fill-end note is granted as a hit (the first branch of the miss handler). A correct press on a fill-end note while Star Power can activate first calls the engine's slot 14, ActivateStarPower, then hits the note. Both cases, and the wrong-pad hit of page 5's SP-20, key on the note's activation flag 0x800. A written fill the coda skips never lands on a chord (FL-08), so no note gets that flag from it, and none of the three can happen for it in the ending.
Label: Proven in the game's code
Evidence: The coda case: the landing step passes over a skipped fill (`code/6142/fill_to_activation_20CFF60.asm` lines 86 and 87) before the one place it sets 0x800 (line 106). The miss handler's test is the flag getter `0x214BB50` (lines 14 to 16 below), and the press handler remembers a window note only when its +0x7C holds 0x800 (`docs/audit/drum-lanes/play/f20deaa0.asm` lines 107 and 108). Committed listing `docs/audit/drum-lanes/f20dcad0.asm` lines 6 to 16 (the call to `0x20F57F0`, the Star Power ready test, then the flag getter `0x214BB50` on the note, then the branch). The press side is `docs/audit/drum-lanes/play/f20deaa0.asm` lines 120 to 130: the same ready test and flag getter, then a call through the class at +0x218. At 16 bytes a slot from slot 6 at +0x198, that is slot 14, and the il2cpp dump C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs (outside the repo) line 530185 puts `0x20F5640` at slot 14; page 5 reads that method as the activation. Live runs back the grant: in ls-r1-run2 of 2026-11-07 (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\ls-r1-run2), chords 221 and 845 are single-gem fill ends (Hydra's C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\refine-prep\mouths-top-score.json marks both as fills, at 200 points a gem). The player sent nothing for either (replies.txt line 6). In `press-1.csv` the score did not move at the press, and the next row rose by 400, its own 200 plus the gem's. In `sp_watch-1.csv` the gem's 200 lands 64 ms (chord 221) and 84 ms (chord 845) after the gem's chart time, with the meter at 2,880 and 4,320 of 5,760 and no Star Power active after. Chord 801, a three-gem fill end with two gems pressed, shows the same: its third gem's 200 lands 87 ms after its chart time with the meter at 2,880. Bomber's chord 854 in ls-r2ab-run1 of 2026-11-07 (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\ls-r2ab-run1) shows it again. Hydra's C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-07\refine-prep\bomber-top-score.json marks that chord as a fill end with one kick gem worth 200 points. The player sent nothing for it (replies.txt line 5). In `press-2.csv` (file line 860) the score stayed at 383,755 at the press, and the next row, chord 855, rose from 383,755 to 384,155: 400, its own 200 plus the kick's. In `sp_watch-2.csv` the 200 lands at clock 160.754 s, about 87 ms after the chord's chart time of 160.667 s, with the meter at 2,880 of 5,760 and Star Power not active; replies.txt line 8 finds no activation between 160.2 and 161.2 s. LS-M2 run 1 of 2026-11-08 on Won't Get Fooled Again shows the grant nine more times. Its schedule declined nine fill chords (`press-2.csv` in C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-08\ls-m2-run1, chords 239, 800, 827, 1004, 1029, 1328, 1617, 1662 and 1989; `hit` reads `declined`), so the player's press on each sends only the chord's other gems (`play_chart.py`, header comment). After each of the nine rows the score rises between that row's `score_after` and the next row's `score_before`: by 200 at chords 1004 and 1029 and by 260 at the other seven. That rise is the left-out gem scoring with no press, and 200 is what a fill-end gem scored in ls-r1-run2 above; the extra 60 in the seven 260 rises is not explained. No other row of the file is followed by a rise. Twelve rows are followed by a fall instead (the next row's `score_before` is 50, 100 or 520 below `score_after`, in rows 3, 7, 10, 292, 609, 866, 1064, 1218, 1363, 1497, 1710 and 2017); none is a declined row, and this page does not explain them. In `sp_watch-2.csv` the meter at each of the nine chords reads 7,200 (chords 800 and 1328), 10,800 (239, 827, 1004, 1617 and 1989) or 14,400 (1029 and 1662) of 14,400, and `sp_active_byte` is 0 both at the chord and 0.2 s after it, so none of the nine activated. `replies.txt` there counts 9 activations for the game and 9 for Hydra, the path's own. The grant jumps through the class slot at +0x1E8. `code/6142/note_hit_dynamics_20DE770.md` puts slot 6 at +0x198 and calls RVA `0x20DE770` slot 11, so at 16 bytes a slot the grant reaches that plain hit handler, not the press handler. So a missed fill-end note should score as a hit without activating, read from the slot spacing. LS-O3 run 1 of 2026-11-07 tried it on Senri's chord 405: the kick was pressed and the cymbal left alone, the cymbal scored 260 points just after the press, no activation came between 46.0 and 48.0 s, and the run's `notes_hit` read 2996 of 2996 (result files in hydra-data, ch-mcp-runs/2026-11-07/ls-o3-run1).
Game code (6142): RVA `0x20DCAD0`, `docs/audit/drum-lanes/f20dcad0.asm` lines 6 to 16; the press handler RVA `0x20DEAA0`.
Hydra: Hydra's paths hit every note, so no code grants the note. A fill a path passes over is recorded in `Engine::branch_activate` (src/search/engine.cpp line 1378), only when the path had enough Star Power (line 1325) and the fill's deadline was open (line 1331), and kept as `Activation::skipped_fill_ticks` and `Path::trailing_skipped_fill_ticks` (src/core/model.h lines 713 and 929). The one score the grant changes, that fill's activation note paying plain under 1.1, is charged there (`charge_passed_fill`, src/search/engine.cpp line 1202; SC-43 on page 6). Whether that list is exactly the fills where the game's Star Power can activate was not checked.
Ruling: none needed for the grant: Hydra's paths hit every note. What the granted note pays is SC-43's.
Found: drum-lanes FINDINGS-play-time.md.; the grant's slot, 2026-11-06, session 70bfa33d; 2026-11-08, session 77057df2 (docs-gaps search); the coda case, 2026-11-26, session 052a4239

### FL-46 On Petal, a fill-end gem left unhit was not a missed note while Star Power could activate, and was one when it could not

Rule: A fill-end gem the player leaves unhit, while Star Power can be activated, is not counted as a missed note: it scores with no press, as FL-31's grant says. When Star Power cannot be activated at that gem (it is already on, or the meter is under half), the same unhit gem is a missed note. On Petal the player declined eight fills this way. With every press inside its band all eight were granted and the run hit every note; in a run that had left Hydra's path, three of them came while Star Power could not activate and are read as the run's three missed notes.
Label: Proven in a live run
Evidence: The schedule `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-p2-prep\schedule.json` marks chords 80, 326, 370, 405, 668, 775, 800 and 829 `declined`, and each press log has `send` = declined on exactly those eight rows. In LS-P2 run 2 (`press-2.csv` in `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-p2-run2\`) the score rises by 260 between each declined row's `score_after` and the next row's `score_before`, and `scorestats-after-run.json` there reads `notes_hit` 1,390 of 1,390. LS-L1 run 1 (`press-1.csv` in `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-l1-run1\`, played as plain Drums, SP-50) shows a rise of 200 after each of the eight, and `scorestats-after-ls-l1.json` reads 1,390 of 1,390. The 260 and 200 fit a 65-point and a 50-point gem at 4x. In LS-P2 run 1 (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-22\ls-p2-run1\`) the activation at chord 692 did not happen (SC-39), and the score rises by 260 after the declined rows of chords 80 to 668 but by 0 after those of 775, 800 and 829. In `sp_watch-1.csv` there, 100 ms before each of those three chords, `sp_active_byte` reads 1 at 775 (Star Power on), and the meter `sp_amount_u32` reads 0 at 800 and 3,600 at 829, under the half mark of 7,200 (`sp_half_u64`). Run 2's watch at the same three moments reads Star Power off with the meter at 7,200, 7,200 and 10,800. The run's `scorestats-CHON_-_Petal_B-20261122-110230.json` reads `notes_hit` 1,387 of 1,390 and `end_streak` 332, and 332 is the number of gems after chord 829 in the schedule. No file lists which notes were missed; the three are read from these rows.
Game code (6142): the miss handler, RVA `0x20DCAD0`, `docs/audit/drum-lanes/f20dcad0.asm` lines 6 to 16 (FL-31).
Hydra: no owner in `src/`: Hydra's paths hit every note (FL-31).
Ruling: none needed: Hydra's paths hit every note, so the grant changes nothing they score
Found: 2026-11-22, session 1390758e (LS-P2 runs 1 and 2, LS-L1 run 1).

## When a fill shows up

### FL-32 When a fill appears on screen in the game

Rule: While Star Power can be activated (it is off and the meter is at half or more), the game's drum note drawing doubles the colours of a note whose 0x800 activation flag is set. It re-decides this each time it draws the note, so a fill whose flag the deadline cleared stops being marked at once. The game marks the one fill-end note, not a span. What else the game draws for a fill, and how the marked note looks on screen, is FL-54.
Label: Proven in the game's code
Evidence: `code/6142/drums_note_renderer_update_1370A0.asm`: line 88 calls `0x20F57F0` (Star Power not active and meter at or above half, page 5) and line 91 stores the answer in byte +0x22 of the object at renderer+0xD0 (line 86). Line 257 calls the note sprite builder 0x2B0850 once per drawn note, with that object as its second argument (line 249). The builder passes it on and calls 0x2B2DE0. `code/6142/drum_note_sprite_fill_2B2DE0.asm` line 25 loads the byte. Lines 549 to 555 go on only when the byte is set and `0x214BB50` (`code/6142/note_is_activation_214BB50.asm`, the 0x800 flag) is true for the note. Lines 556 to 622 then double each channel of the note's two colours; `code/6142/drum_note_sprite_fill_2B2DE0.md` walks through it. Made and read in the 2026-11-26 code read. Before that, earlier reads had looked in the builder, the generator's record fields, the decompile, `docs/audit/ch-evidence.md` and `docs/audit/drum-lanes/FINDINGS-play-time.md`; no fill-draw function is named. The list's consumer is the drum engine, not read for drawing. The 2026-11-11 audit searched further (`docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section FL-32). In the il2cpp dump (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs, outside the repo) it read the renderer classes by name (DrumsNoteRenderer at line 33333, HighwayScroll at line 14587, TrackFadeManager at line 36754). It scanned the 25 methods of DrumsNoteRenderer for loads of its field activationModel (+0x158, line 33341), the 0x800 flag, the note flags at +0x7C and calls to GameObject.SetActive, and read one of the seven methods that toggle that model in full; that one is set-up only. None of the 25 tests 0x800 or reads +0x7C. Its checker added a lead: the 0x800 flag is read by the note accessor `0x214BB50`, which is called from a helper struct of class 1138 (DrumNoteSprites, from 0x2B09A0, five methods) and from six methods of class 8255. The 2026-11-26 read followed that lead to the drawing above.
Game code (6142): DrumsNoteRenderer.Update, RVA `0x1370A0`; the Star Power ready test `0x20F57F0`; the note sprite step `0x2B2DE0` of the struct with TypeDefIndex 1138, `code/6142/drum_note_sprite_fill_2B2DE0.asm` lines 25 and 549 to 622; the flag getter `0x214BB50`.
Hydra: no owner for the game's draw rule. The Preview's own fill drawing is FL-33.
Ruling: none needed: the Preview's look is the user's choice in card 7bd3ac91 (FL-33).
Found: 2026-10-30, session b02ab3e6 (the reference build); 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-54 What else the game draws for a fill, and how the marked note looks

Rule: Whether the game draws anything for a fill besides the colour change on the fill-end note (FL-32), such as a lane or span effect, is not known. How the doubled colours look on screen is not known either.
Label: Unknown
Evidence: where we looked. The 2026-11-26 code read followed the 0x800 flag through DrumsNoteRenderer.Update to the note sprite step (`code/6142/drum_note_sprite_fill_2B2DE0.asm`). It did not read what shows the renderer's pooled activationModel objects (DrumsNoteRenderer +0x158, `dump.cs` line 33341, outside the repo), nor the struct's other methods that test the flag besides 0x2B09A0. A screen capture of a fill coming up while Star Power can be activated would settle the look; `docs/audit/2026-11-08-clone-hero-unknowns/W6.md`, section FL-32, lists what such a run must measure.
Game code (6142): not found: looked in DrumsNoteRenderer.Update RVA `0x1370A0` and the note sprite step `0x2B2DE0`.
Hydra: no owner: the Preview's own fill drawing is FL-33.
Ruling: none needed: no game rule known
Found: 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-33 The Preview lights a generated fill for the half measure before its chord

Rule: Hydra's Preview lights a generated 1.1 fill for the half measure before its chord, as a display-only choice; engine timing is unchanged. The game marks only the fill-end note, by doubling its colours while Star Power can be activated (FL-32), so the two drawings differ in shape.
Label: Hydra assumes it, never checked
Evidence: `kGeneratedFillDrawnMeasures` (line 67) and `drawn_fill_start_tick` (lines 75 to 82) in src/app/preview_view.cpp, used at lines 321 to 327 to build each fill's span. Each fill's shown state (hidden, offered or taken) comes from the path, not from this rule. The game side is FL-32; whether the game also draws a span is FL-54.
Game code (6142): the note sprite step `0x2B2DE0` (FL-32); no span drawing found (FL-54).
Hydra: `drawn_fill_start_tick` in src/app/preview_view.cpp line 75.
Ruling: card 7bd3ac91, the user: "Bring back the old look: light the lanes for the half measure before the chord, display only, engine timing unchanged."
Found: card 7bd3ac91; 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-34 An E1 counts as no skip for the best all-0 path

Rule: An activation that passed over only its own early fill still fits the best all-0 path. This is a Hydra rule, not a game fact.
Label: Hydra assumes it, never checked
Evidence: `allzero_activation` in src/core/model.h line 420 counts an activation as all-0 when it skipped no fill, or exactly one that `is_e0` marks as its own early fill. The game fact under it holds: when Star Power comes ready after a fill's deadline, the game clears that fill's 0x800 flag (`code/6142/fill_deadline_20DDB70.asm` lines 45 to 51, FL-24), so the player has no fill to pass over and activates on the next one. The game has no code for a skip count. Whether real hit timing makes the E1 case at the edges is FL-24's open question.
Game code (6142): none: not a game rule. The deadline clear under it is RVA `0x20DDB70` (FL-24).
Hydra: `allzero_activation` in src/core/model.h line 420.
Ruling: D102, the user's words: "allow E1 paths. if you dont get the early fill you arent skipping anything, you still activate immediately"
Found: 2026-10-07, D102; 2026-11-26, session 246b2b4c (the open-blocks code read).

## Build 1.0.0.4045

### FL-35 In 1.0 any written fill on a track stops generated fills

Rule: In Clone Hero 1.0 a drum track with even one written fill gets no generated fills; the choice is made once per track by the fill list's count.
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` lines 21 to 29; line 22 tests `Count == 0` to choose the generator, else the written fills are placed. The same count-before-landing question as FL-28 applies.
Game code (4045): the 1.0 note builder (scrambled class and method names), `code/4045/fill_generator.cs` lines 21 to 29.
Hydra: `Song::check_activations` in src/core/song.cpp lines 138 and 139, before the 1.0 or 1.1 choice at line 144.
Ruling: none needed: same rule, except FL-28's case (Q-37)
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-36 The 1.0 generator, which Hydra's 1.0 generator follows

Rule: The 1.0 generator tries the second measure line first and then every fourth line, and after a line with no chord close enough it tries the very next line. A chord counts as close enough within 0.25 seconds of real time of the line. The fill starts half way, in real time, between the previous measure line and the chosen line, and ends one 64th note (resolution x 12 / 192 ticks) after the chord's activation note. Hydra's 1.0 generator takes the same steps. Only the 0.25 s test ever rejects a line: the nearest-chord search never comes back empty on a chord list that has chords, and a line after the last chord takes chord 0, which the 0.25 s test then rejects. The search for the chord at or before the line is not bounded by the last chord used. The line's second becomes a tick by rounding a half to even, and the 64th note is `RoundToInt(12 * resolution / 192)`, also half to even (2 ticks at resolution 24).
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` lines 32 to 79: line 42 (`i = 1`), 46 to 51 and 55 to 58 (`i += 4`; `i -= 3` on a miss), line 55 (`num5 > 0.25f`), lines 41, 44, 45 and 60 to 76 (the fill's start and end). The search and its two facts are F4 with F12, explained in `code/4045/fill_generator.md` under F4; the converters are F9 and the rounding F13. Hydra's side, in src/core/song.cpp: `Song::place_fills_ch10` (lines 211 to 239) walks the lines of FL-40 from index 1, takes the chord `chords_around` picks for each line's tick, searching on from the last chord used, and takes chord 0 for a line no chord follows. It rejects a chord more than `kCh10FillReachSeconds` (0.25, line 165) from the line, compared in float seconds, and tries the next line; after a fill it moves on `kLinesAfterFill` (4, line 159). The start is the tick of the midpoint second, so the fill's length is the chord tick minus that tick. The game's two converters are copied as `ch10_second_at_tick` and `ch10_tick_at_second` (lines 171 to 192), the second rounding a half to even. The 64th note past the chord is the deadline's (FL-42). Not checked: that the game builds the same chord list Hydra walks.
Game code (4045): the 1.0 generator (scrambled name), `code/4045/fill_generator.cs` lines 32 to 79.
Hydra: `Song::place_fills_ch10` in src/core/song.cpp line 211.
Ruling: the user, 2026-11-21, answering whether Hydra's 1.0 mode should match old Clone Hero 1.0 or stay as it is: "Match the old game" (session 63088e3d). The open split this row used to name has left the questions page and its id, Q-38, stays retired. The earlier D115 item 6 ("Clone Hero 1.0 mode keeps its old fill generator exactly.", the decision log's words) and card c0e1259d's "Keep 1.0 exactly as before (Recommended)" were both decided before the 1.0 code was read.
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-37 The 1.0 fill's activation note is the highest pad

Rule: The 1.0 fill's activation note is the highest drum pad in the chord (the highest set bit of the pad lanes); a chord with only kicks uses the lowest kick bit. Every cymbal bit is above every tom bit, so the order is Green cymbal, Blue cymbal, Yellow cymbal, Green tom, Blue tom, Yellow tom, Red, then kick before 2x kick. A chord with a cymbal and a tom in a higher lane, such as Yellow cymbal with Green tom, takes the cymbal.
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` lines 119 to 143, with the bit helpers (F7), the lane bits (F8) and the wrapper F1 calls (F6), explained in `code/4045/fill_generator.md` under F3, F6, F7 and F8.
Game code (4045): a scrambled method of the 1.0 note builder, `code/4045/fill_generator.cs` lines 119 to 143.
Hydra: `Chord::activation_note` in src/core/model.cpp follows this order under both rules (task T9 of the 1.0 fills plan, same merge).
Ruling: the user, 2026-11-21, answering whether Hydra's activation note ranks pads as the game does: "Match the game".
Found: 2026-10-30, session b02ab3e6 (the reference build); the pad order 2026-11-21, session 63088e3d.

### FL-38 A 1.0 written fill lands within a 128th note, with no +1

Rule: A 1.0 written fill is attached to the chord nearest its end tick, no earlier than the fill start and no later than the end plus a 128th note (resolution x 6 / 192 ticks). A tie goes to the later chord, a fill with no chord is dropped, and its length is rebuilt to end one 64th note after the activation note. Hydra places written fills the same way under 1.0 and 1.1, with 1.1's +1 tick.
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` lines 82 to 115 and the helper at lines 146 to 195. Hydra's side: `place_authored_fills` uses one landing window under both rules (src/parse/song.cpp, called by both parsers); its rule argument decides only the coda skip (FL-39).
Game code (4045): a scrambled method of the 1.0 note builder, `code/4045/fill_generator.cs` lines 82 to 115.
Hydra: `place_authored_fills` in src/parse/song.cpp line 672.
Ruling: open split: see questions page Q-39
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-39 A 1.0 written fill on the coda tick is skipped

Rule: A 1.0 written fill that starts on the same tick as the chart's "coda" event is skipped, because that is the big rock ending.
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` lines 90 to 93. The coda tick it compares with is the last coda the chart's events reader met, from an exact `[coda]` text in a .mid or an exact `coda` in a .chart (page 1, CR-59; `code/4045/coda_ending.cs` lines 87 to 89 and 165 to 167). The fill it skips becomes the big rock ending instead (FL-51).
Game code (4045): a scrambled method of the 1.0 note builder, `code/4045/fill_generator.cs` lines 90 to 93.
Hydra: `place_authored_fills` in src/parse/song.cpp. In 1.0 mode (`FillDeadlineRule::Ch10`) it skips a written fill only when it starts exactly on the first coda tick, as here; in 1.1 mode it skips one that starts at or after it (FL-08).
Ruling: the user, 2026-11-08, answering whether 1.0 mode keeps 1.0's own coda rule: "1.0's own rule (Recommended)". That settled the open split this row used to name; its heading has left the questions page and its id stays retired. The 1.1 rule follows FL-08's ruling, "Match the game".
Found: 2026-10-30, session b02ab3e6 (the reference build); 2026-11-08, session 7b39835b.

### FL-40 The 1.0 measure lines restart at every meter change

Rule: In 1.0 the measure lines come from a beat walk that restarts its counters at every time-signature change. A numerator of 1 makes every beat after the first a beat, not a measure. Only beats stored as measures reach the list the generator walks. The walk runs from tick 0 up to and including the chart's last tick: the latest note end (tick plus sustain) over every track and difficulty, plus one beat.
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` lines 199 to 257 (211 to 216, 217 to 220 and 223 to 233), with `AddLine` (F11) and the last tick (F10) explained in `code/4045/fill_generator.md`. That the two fields are the numerator and denominator is a reading from how the step uses them, not checked.
Game code (4045): a scrambled grid method, `code/4045/fill_generator.cs` lines 199 to 257.
Hydra: `ch10_measure_lines` in src/core/song.cpp line 307, which `Song::place_fills_ch10` reads. It walks Clone Hero's grid (`MeasureIndex`) up to `ch10_last_line_tick` (line 298: the last note end plus one beat) and keeps each measure line, except that in a meter with 1 on top it keeps only the meter's first beat, as 1.0 does. The 1.1 generator reads `MeasureIndex` itself, which makes every beat of such a meter a measure line; the 1.1 game has the same exception as 1.0 (`code/6142/grid_restart_20DACA0.md` line 16), so 1.1 still differs there.
Ruling: the user, 2026-11-21: "Match the old game" (see FL-36).
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-41 The 1.0 game vets fills once, when the meter crosses half

Rule: The 1.0 game vets fills only at the moment the Star Power meter rises across one half while Star Power is not active; it does not look again while the meter stays above half.
Label: Proven in the game's code
Evidence: `code/4045/fill_deadline.cs` lines 7 to 14: line 9 holds the test, line 11 the call.
Game code (4045): a scrambled method of `DrumsPlayer`, `code/4045/fill_deadline.cs` lines 7 to 14.
Hydra: `activation_fill_deadline_ms` in src/search/graph.cpp line 62; whether the graph models "the meter crosses half at that moment" was not checked.
Ruling: none found
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-42 The 1.0 deadline is the fill's own length, held between 0.25 s and 10 s

Rule: A 1.0 fill loses its activation flag when it starts earlier than now plus the larger of its own length and 0.25 s; fills starting more than 10 s ahead are never examined. So the lead is the fill's length (to the activation note plus a 64th note), held between 0.25 s and 10 s of real time. That length is the float difference of two tick-to-second conversions, with no rounding; the 64th note itself is a whole number of ticks, rounded half to even.
Label: Proven in the game's code
Evidence: `code/4045/fill_deadline.cs` lines 17 to 31 (21 to 24 the 10 s stop, 25 to 29 the 0.25 s and length test); the length's converters are F9 and the rounding F13 in `code/4045/fill_generator.cs`, explained in `code/4045/fill_generator.md`. Hydra's Ch10 branch follows the game: the lead is the real time from the fill's start tick to a 64th note past its chord, held between `kCh10FillLeadFloorMs` (250) and `kCh10FillLeadCeilingMs` (10,000) and taken off the start (src/search/graph.cpp lines 81 to 87). The 64th note is `ch10_sixty_fourth_ticks` (line 90), the game's `RoundToInt(12 * resolution / 192)` with its half-to-even rounding. Over the library's 18,494 drum charts on 2026-08-30, Hydra scored 17,815 the same under the 1.0 and 1.1 deadlines, 600 higher under 1.0 and 79 higher under 1.1, the largest gain Night Verses at +28,900 (card d69fdea1 line 23; the report build-cpp/fillcompare/fill_compare.html is not committed). A chart can score higher under 1.1 because a fill longer than 4 beats needs more lead under 1.0 (FL-19). These are Hydra's numbers from before Hydra followed the game's 1.0 generator and deadline (FL-36), not game runs, so they are not the game's 1.0 scores.
Game code (4045): a scrambled method of `DrumsPlayer`, `code/4045/fill_deadline.cs` lines 17 to 31.
Hydra: `activation_fill_deadline_ms` (the `FillDeadlineRule::Ch10` branch) in src/search/graph.cpp lines 62 to 88.
Ruling: none needed: same rule
Found: 2026-10-30, session b02ab3e6 (the reference build).

### FL-43 A 1.0 run started a fill that the 1.1 rule rejects

Rule: In Splax's Desecration Day full combo on Clone Hero v1.0.0.4080 (video uploaded 2026-03-17), the player activated at tick 25680, a fill the 1.1 rule rejects, and scored 955,660, above Hydra's 1.1 optimal 955,500. Hydra's 1.0 rule lets that fill through: the player's activations equal Hydra's 1.0 optimal path.
Label: Proven in a live run
Evidence: the full-combo report on the video "Desecration Day Pro Drums FC" (YouTube id 68yrLU78FLo), line 23 (activation 1 at tick 25680) and lines 36 to 38 (optimal 959,340 with Hydra path 0 `0 3- 4- 4 1 0`, actual 955,660); the results screenshot shows "Clone Hero v1.0.0.4080-final". The build is 4080, not 4045, and it is a third-party video, not a controlled run. It shows Hydra's rule agrees with one fill, not the formula. Hydra's own timing of that fill: under the 1.1 rule the meter reaches half 363 ms too late for the fill to appear, and under the 1.0 rule it appears with 212 ms to spare (Hydra's numbers, not read from the game; session d46444c2 worked them out, and its card, docs/sessions/2026-09-03-d46444c2.md, records the 1.0 pricing but not these two timings, whose record is not kept). The report's lines 37 and 38 put the played path's ceiling at 957,320 and the run 1,660 below it.
Game code (4045): see FL-42.
Hydra: `kLegacyFillsFlag` in src/app/config.h; `fill_rule_for` in src/core/fill_rule.h line 39.
Ruling: none needed: same rule
Found: card d46444c2.

### FL-44 Hydra picks the 1.0 rule only from a flag or setting

Rule: Hydra uses the 1.0 rule only when told to, by `--legacy-fills` or the app's 1.0 fills setting; it never detects a chart's or a run's game version.
Label: Hydra assumes it, never checked
Evidence: `fill_rule_for` in src/core/fill_rule.h line 39 turns one boolean into the 1.0 or 1.1 rule, and `legacy_fills_for` (line 45) reads it backwards; the comment there calls them the only crossings. The boolean comes from `kLegacyFillsFlag` in src/app/config.h (read by src/cli/batch.cpp line 81 and tools/replay.cpp line 909) or from the saved setting through `Settings::load_for_command_line` in src/app/config.cpp. The 2026-11-26 code read grepped src and tools for `fill_rule_for`, legacy_fills and Ch10, and every call takes the boolean from the flag or the setting. Two places use a fixed rule on purpose and detect nothing: the leaderboard report requires 1.1 (src/app/dm_report.cpp line 63), and the fill-comparison report reads both rules (src/app/fill_report.cpp lines 203 to 225). Nothing detects a chart's or a run's game version.
Game code (4045): none: not a game rule.
Hydra: `fill_rule_for` in src/core/fill_rule.h line 39.
Ruling: D115 item 6: "`hydra_batch` may write `--legacy-fills` results into the app's own hydra.db" (the decision log's words).
Found: 2026-10-30, session b02ab3e6 (the reference build); 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-45 Hydra's 1.0 generator counts measures on Clone Hero's grid

Rule: Hydra's 1.0 generator counts measures on Clone Hero's grid, with 1.0's own exception for a meter with 1 on top (FL-40). Colors (BTBAM), played on 1.0.0.4080, used 57 activations under both rules, so it carries no fill-rule evidence.
Label: Unknown
Evidence: the card's corpus count holds. `docs/audit/2026-11-08-clone-hero-unknowns/main/fl45_recount.py` (removed; `git show 24e2e2541:docs/audit/2026-11-08-clone-hero-unknowns/main/fl45_recount.py`) built `hydra_replay` at the grid change's merge 18a2c64f and at its first parent 5f357402. It ran both builds with `--legacy-fills` on all 97 charts in `testdata/input`: `score` with no activations for the chords marked as fills, and `dump` for the best path. Its output, `docs/audit/2026-11-08-clone-hero-unknowns/main/fl45_recount_output.txt`, reads "charts read 97; 1.0 fills moved on 11; best score or path moved on 0". On all 11 charts the number of fills and every fill's last chord stay the same; only some fills' start ticks move (on TEXTURES - Laments Of An Icarus, all 40). The code side was read at that merge: src/core/song.cpp line 140 took `measure_index`, and lines 150 and 152 read each chord's measure and line from it. Today the generator reads `ch10_measure_lines` (FL-40), which walks the same grid and adds the numerator-1 exception. The 2026-11-26 code read compared the 1.0 beat walk (`code/4045/fill_generator.cs` lines 200 to 257) with Hydra's grid (the `MeasureIndex` constructor in src/core/timing.cpp from line 115, `beat_step_ticks` in src/core/timing.h line 132, and `ch10_measure_lines` and `ch10_last_line_tick` in src/core/song.cpp from line 300). Both step by the truncated resolution x 4 / bottom number (line 253), restart at the first step at or after a meter change, ignore a meter equal to the last one, wrap the beat count at the top number, and include the last tick. It found no difference in the walk. One refusal differs: Hydra refuses a meter whose beat is under one tick (src/core/timing.h line 140), where the 1.0 loop would step by 0; that case was not followed further. `Song::place_fills_ch10` was not re-read. Still not checked: that the walk gives 1.0's own measure lines on a real 1.0 run, since no test compares it with a run of the 1.0 game, so the block stays Unknown. The Colors numbers (8,409,815 played; 8,729,975 under 1.0 and 8,727,795 under 1.1, card f520253b lines 20 and 21) cannot be checked from a kept file: the `colors_album_ch10` case in `docs/audit/2026-11-28-video-tools-record/refs.json` holds only the video check's 104 losses of 33,900, the report beside the video is gone with the video, and the chart is not in `testdata/input`.
Game code (4045): see FL-40.
Hydra: `Song::place_fills_ch10` in src/core/song.cpp line 211, through `ch10_measure_lines` at line 307.
Ruling: card a124ccd9, the user: "Yes. Move the 1.0 generator onto MeasureIndex/MeasureCount, keep only its own fill rule, and show me which test-corpus charts' 1.0 fills and scores move before merging."
Found: cards a124ccd9 and f520253b; 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-48 The 1.0 deadline counts real seconds at every song speed

Rule: The 1.0 fill deadline is handed the song clock, which follows the audio position divided by the song speed. The fill start times it compares with that clock are counted with the timing resolution, the file's resolution times the speed, so they are divided by the speed too. Both sides are real seconds, so the 0.25 s floor, the 10 s look-ahead and the fill's own length of FL-42 are real seconds at every song speed.
Label: Proven in the game's code
Evidence: The deadline's only caller passes the game manager's song time (`code/4045/song_clock.cs` line 9, the same call as `code/4045/fill_deadline.cs` line 11). Song time is read from the clock at song load and every frame (`code/4045/song_clock.cs` lines 22 and 39). The clock's divisor is set to the song speed (line 21), its target is the audio position over that divisor (line 74), and it moves on by the frame's real time times a rate (line 75) that starts at 1 (line 51) and that only two buttons change, which the game never reads unless the speed is 100% (lines 122 to 150). The song end is the audio length over the same speed (line 119). The fill start and length are tick-to-second conversions with the timing resolution (`code/4045/fill_generator.cs` lines 497 to 506 and 534 to 545), which is why they are divided by the speed. All of this is explained in `code/4045/song_clock.md` under C1 to C9. Not read: the unit of the audio position itself, which comes from an audio wrapper outside the decompiled assembly (lines 112 and 113).
Game code (4045): `DrumsPlayer.CheckFillDeadlines`, `code/4045/fill_deadline.cs` lines 17 to 31; its caller, `code/4045/song_clock.cs` lines 6 to 10; `GameManager.songTime` and the clock, `code/4045/song_clock.cs` lines 12 to 105.
Hydra: `activation_fill_deadline_ms` (the `FillDeadlineRule::Ch10` branch) in src/search/graph.cpp line 62 takes the fill's start and end from `MsIndex::at` (lines 81 to 84), which gives played time at the song speed (page 3, TM-56), and clamps the lead with `kCh10FillLeadFloorMs` and `kCh10FillLeadCeilingMs`, so its 250 ms and 10,000 ms are real time at every speed, as in the game.
Ruling: none needed: same rule
Found: 2026-11-23, session 46353d99.

### FL-49 The 1.0 measure lines sit on the file's ticks at every song speed

Rule: The 1.0 generator steps its beat walk by the file's own resolution, so the measure lines fall on the same ticks at every song speed. Each line's second is counted with the timing resolution, so it is the line's real second at that speed. The walk ends one beat of the timing resolution after the chart's last note end: that is the file's resolution times the speed in ticks, so 1.5 beats at 150% and half a beat at 50%.
Label: Proven in the game's code
Evidence: `code/4045/fill_generator.cs` line 253 steps the walk by the file's resolution (F9's second field, line 495) times 4 over the meter's bottom number. Line 202 takes the walk's end from the chart's last tick, which adds the timing resolution (line 638; F9's first field, set to the file's resolution times the speed at lines 497 to 506). Line 663 stores each line's second through tick to seconds, which uses the timing resolution (lines 534 to 545). Explained in `code/4045/fill_generator.md` under F5, F9, F10 and F11.
Game code (4045): a scrambled grid method, `code/4045/fill_generator.cs` lines 199 to 257; the chart's last tick, lines 625 to 639.
Hydra: `ch10_measure_lines` in src/core/song.cpp, on Clone Hero's grid (`MeasureIndex`) in file ticks; `ch10_last_line_tick` (src/core/song.cpp line 300) adds `SongTiming::working_resolution`, the file's resolution times the speed, cut to a whole tick as the game's cast does; each line's time comes from the song's timing, which divides by the speed (page 3, TM-56).
Ruling: none needed: same rule
Found: 2026-11-23, session 46353d99.

### FL-50 The 1.0 Star Power sizes do not change with the song speed

Rule: In 1.0 a finished phrase adds a quarter of the meter at any song speed. The drain empties a full meter over eight measures, and the sustain gain fills one over 30 beats, both counted in the file's own ticks, so Star Power lasts the same number of beats at every song speed. Only how long that takes in real time changes. Drums use the phrase gain and the drain; the sustain gain's only caller is guitar code.
Label: Proven in the game's code
Evidence: `code/4045/song_clock.cs` line 197 adds 0.25 per phrase. Line 158 sets the drain's base to the file's resolution times 4 over the meter's bottom number, times its top number, times 8, every frame (called at line 42); line 203 sets the sustain base to 30 times the file's resolution. Both per-frame amounts are this frame's chart tick minus last frame's over that base (lines 163 to 170 and 206 to 213, with the two ticks at lines 26 and 46). Line 46 makes the chart tick from song time with the seconds-to-tick method, which counts with the timing resolution (`code/4045/fill_generator.cs` lines 600 to 623); every tempo's start second is counted with the timing resolution too (`code/4045/song_clock.cs` line 232). So at speed s both the seconds and the resolution carry the factor s, which cancels, and the tick is the file's own. The only caller of the sustain gain is line 216, in the guitar player. Explained in `code/4045/song_clock.md` under S1 to S8 and T1.
Game code (4045): `BasePlayer.AddStarPower`, `code/4045/fill_deadline.cs` lines 34 to 57; the drain, the phrase gain and the sustain gain, `code/4045/song_clock.cs` lines 152 to 216.
Hydra: Star Power is sized and drained in measures of the file's ticks, through `SongTiming::plusmeasure` and `sp_bars_to_measures` in src/core/timing.h, which count the file's ticks and read no speed, so a bar lasts the same beats at every speed (`MeasureCount` is built from the file's ticks per measure, src/core/timing.cpp line 323); the 1.1 sizes are on page 5, SP-51.
Ruling: none needed: same rule
Found: 2026-11-23, session 46353d99.

### FL-51 A 1.0 written fill on the coda tick becomes the big rock ending

Rule: The big rock ending is the free-play stretch at the end of a song. In 1.0, when a track is built, the game looks through its written fills for the first one whose start tick equals the coda tick, and makes it the track's one ending object. The object holds a lane word of 32768, the fill's start second, its length in seconds, its start tick and its length in ticks, all taken from the fill as the chart wrote it, so it needs no chord. A track with no written fill on the coda tick has no ending, and a generated fill never becomes one. The player takes the object when the song loads. The drums renderer adds it to its draw list once and maps lane word 32768 to column 4, the column of lane word 128, a kick.
Label: Proven in the game's code
Evidence: `code/4045/coda_ending.cs`, explained in `code/4045/coda_ending.md` under K6, K7, K8 and K10. The object's fields are lines 190 to 203. The builder returns nothing with no coda (lines 234 and 251), walks the track's written fills (line 236), takes the first whose start tick equals the coda tick (line 238) and fills the object from it (lines 240 to 246). Its result is stored on the play data (line 227), whose field is line 216, and the player copies it at load (line 288). The renderer adds it when its list is empty (lines 539 to 542) and hands the list to a draw method (lines 545 to 548); both lane-word maps send 32768 to column 4 with 128 (lines 501 to 503 and 524 to 526). The build call sits after the drum branch, so it runs for every instrument; whether a guitar track ever holds written fills was not read, and neither was what the draw method draws.
Game code (4045): the ending builder and the play-data store in the 1.0 note builder (scrambled names), `code/4045/coda_ending.cs` lines 206 to 252; the ending class, lines 190 to 203; the drums renderer's Update and column maps, lines 479 to 548.
Hydra: no owner: Hydra builds no ending object. A search of src/ and tools/ for coda, "big rock" and "rock ending" finds the coda tick only in the fill skip (`place_authored_fills` and `Song::coda_skipped_fill`), and the ending only as a section name ("Big Rock Ending!" in src/parse/section_names_table.cpp lines 157 and 183).
Ruling: none filed.
Found: 2026-11-26, session 052a4239.

### FL-52 Inside the 1.0 ending the drums player skips its leftover-pad methods and changes its drum audio

Rule: Each frame the 1.0 player keeps last frame's value of an in-window flag, then sets the flag while the chart tick is at or past the ending's start tick and before its start tick plus its length. Only the drums player reads it. While it is set, the two methods handed the pads no note took do nothing, the miss and hit handlers skip their second audio call for the note, and the drums player's Update calls the audio manager's stem method for the Drums stem with false and 0.15. On the first frame after the flag clears it makes that call once with true. The second of the two pad methods carries the scrambled name 1.1 gives its overhit method; that in 1.0 it breaks the combo was not read, and neither was what the audio calls do. Build 1.1 keeps its own in-window flag for a flagged fill's window (page 7, IN-88).
Label: Proven in the game's code
Evidence: `code/4045/coda_ending.cs`, explained in `code/4045/coda_ending.md` under K8 and K9. The fields are lines 255 to 259; the flag is set at lines 266 to 278, inside `BasePlayer.Update` (head at line 262), which the drums player's Update calls first (line 422). A text search of every per-class file finds the flag's name only in the base player and the drums player. The press handler passes its leftover pad bits at lines 334 and 337 (and line 393); both pad methods wrap their whole body in a test of the clear flag (lines 398 and 457). The miss handler's second audio call is at lines 323 to 326, the hit handler's at lines 386 to 389. The stem calls are lines 431 to 438. The method names match 1.1's in `code/facts-6142.tsv` (the drums miss override, the note-hit handler, the overhit method and the press handler, all on #8255).
Game code (4045): `BasePlayer.Update`, `code/4045/coda_ending.cs` lines 262 to 278; the drums player's miss handler, hit handler, two pad methods and Update, lines 292 to 476.
Hydra: no owner: Hydra models neither the ending nor the audio, and a search of src/ for overhit finds nothing, so it models no overhit penalty either.
Ruling: none filed.
Found: 2026-11-26, session 052a4239.

### FL-53 Whether 1.0's press route outside the ending differs from 1.1's in play

Rule: The 1.0 drums player's Update ends in a three-way route. When either of two flags is set, or a count is 0 and a third flag is clear, only the input dispatch runs. Otherwise, while the in-window flag is set, the dispatch runs and then the press handler. Otherwise the press handler runs alone. In 1.1 the matching method, 0x20DDC80, reaches the same dispatch and press handler at 0x20DDCF3 only while its in-window flag at +0xF0 is set, and returns without either when it is clear. So on that path a press outside the ending reaches the press handler in 1.0 and not in 1.1. Which 1.1 paths reach 0x20DDCF3 rather than the plain dispatch at 0x20DDCE7 has not been matched against 1.0's three branches, and 1.1 also reaches its press handler from its input poll, so whether this changes play is not known.
Label: Unknown
Evidence: where we looked. The 1.0 route is `code/4045/coda_ending.cs` lines 439 to 451 (`code/4045/coda_ending.md`, K9); the meaning of its two flags and its count was not read. The 1.1 method is docs/audit/drum-lanes/play/f20ddc80.asm: the branch to 0x20DDCF3 at lines 17 to 24, the dispatch alone at lines 25 to 28, and at 0x20DDCF3 the +0xF0 test (lines 29 and 30), the dispatch and press handler (lines 32 and 37) and the bare return (lines 38 to 40). The dispatch and the press handler carry the same scrambled names in both builds (the call comments at lines 28 and 37). The 1.1 input poll 0x20DE070 reaches the press handler by its own jump (`code/6142/drums_input_update_100DE20.md` line 11). The 2026-11-26 code read matched the fields by name, since the scrambled field names are the same in both builds. The 1.0 route's second flag, its count and its third flag (`code/4045/coda_ending.cs` line 439) carry the names of 1.1's +0x2F3, +0x8C and +0x40, and its in-window flag (line 443) the name of 1.1's +0xF0 (6142 `dump.cs` lines 527443, 529981, 529961 and 530005, outside the repo). The route's first flag is a field of another object, and 1.1's +0x154 matches it only by its place in the same test, so that match is not proven. In 1.1, 0x20DDC80 sends a nonzero count straight to 0x20DDCF3 (f20ddc80.asm lines 17 and 18), where a clear +0xF0 returns with neither call. So with the in-window flag clear and a nonzero count, 1.0 runs the press handler from here and 1.1 does not. Still not read: what sets 1.1's +0x154, and when 1.1's input poll runs the press handler, so whether this changes play is still not known.
Game code (4045): the drums player's Update, `code/4045/coda_ending.cs` lines 420 to 452; 1.1's counterpart is 0x20DDC80 (docs/audit/drum-lanes/play/f20ddc80.asm).
Hydra: no owner: Hydra has no frame-by-frame input route. It models presses per note (for a squeeze, the press direction in src/core/note_window.h), and a search of src/ for coda finds it only in the parser and the fill skip, so nothing in Hydra asks whether a press falls inside the ending.
Ruling: none filed.
Found: 2026-11-26, session 052a4239; 2026-11-26, session 246b2b4c (the open-blocks code read).

### FL-55 In build 1.0, fills are built after Note Shuffle, so the activation note is picked from the shuffled chord

Rule: 1.0 builds a drum track's fills, generated or written, after Note Shuffle has run, so FL-37's pick reads each chord's pads as the shuffle left them. The pick takes the highest pad of the chord, else its lowest kick bit, and flags the first note in the chord's order whose lane is exactly that bit. A chord whose notes are all on no pad (NL-95) has a pad mask of 0, so the pick looks for lane 0 and flags the first note with no pad as the activation note. A written fill's chord is the one nearest the fill's end, within the fill's start and a 128th note past its end (FL-38's search, now copied).
Label: Proven in the game's code
Evidence: the order: `code/4045/note_shuffle.cs` lines 42 to 45 (the shuffle), then lines 62 to 69 (the generator F1 when the track has no written fills, else the written-fill placement F2). The pick: `code/4045/fill_generator.cs` line 61 (F1) and line 98 (F2) call F6 with its first flag false and the kick flag true, which reaches F3, lines 119 to 143: the mask at line 121, the highest pad bit at lines 125 to 128, else the lowest kick bit at lines 129 to 132, and the first note whose lane equals that target at lines 133 to 141. With a mask of 0 both branches are skipped, the target stays 0 (line 124), and line 137 matches a note whose lane is 0. The chord's mask is read when F3 runs, from the notes' lanes as they stand (NL-94's `Chord.LaneMask`, `code/4045/note_shuffle.cs` lines 291 to 304), and the shuffle rewrites those lanes in place (line 206). The written fill's search: `code/4045/fill_generator.cs` line 95 calls F14, lines 755 to 793, with the window of line 86, `RoundToInt(6 * resolution / 192)` ticks; `code/4045/fill_generator.md` explains it under F14. What the game does in play with an activation note on no pad is NL-96. Whether any chart in testdata/input gets such a fill was not checked.
Game code (4045): `TrackBuilder.BuildPlayData`, `code/4045/note_shuffle.cs` lines 1 to 76; `TrackBuilder.ActivationNoteFor` and `TrackBuilder.PickActivationNote`, `code/4045/fill_generator.cs` lines 260 to 267 and 119 to 143; `ChordListSearch.NearestChordInRange`, lines 755 to 793.
Hydra: `Chord::activation_note` in src/core/model.cpp line 412 ranks the pads as FL-37 says. Hydra's shuffle cannot make a chord with a note on no pad (NL-95), so it has no case for one.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra does not follow it here yet.
Found: 2026-12-19, session e6604113.

## Rows waiting on a live run

FL-18, FL-24, FL-25, FL-27, FL-28, FL-54. See `live-checks.md`.

## Open splits

FL-18 (Q-36), FL-28 (Q-37), FL-38 (Q-39). See `questions.md`.
