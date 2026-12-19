# Building the note list [NL]

This page covers how Clone Hero turns the chart's drum notes into the note list it scores.
It describes build 1.1 (v1.1.0.6142).
Last write-back: 2026-12-19.

## Cymbals and toms

### NL-01 In a .mid, red is a tom and yellow, blue and green are cymbals unless a tom marker covers them

Rule: the .mid drum reader gives red the Tom flag, the kick neither flag, and yellow, blue and green the Cymbal flag; tom markers on pitches 110, 111 and 112 then turn yellow, blue and green into toms.
Label: Proven in the game's code
Evidence: `code/6142/mid_drum_reader_2155050.asm` lines 334 to 340 (red gets 0x10, the kick is skipped, any other pad gets 0x20) and lines 244 to 294 (pitches 110 to 112 build Tom modifier records on yellow, blue and green). How far a marker reaches (Hydra holds it from note-on to note-off) was not read in the game, and the 2026-09-25 play run that settled "a marked gem is a tom" left no result file.
Game code (6142): the .mid drum reader, a method of class #8626, RVA `0x2155050`, the listing above.
Hydra: `kYellowTomMarkerPitch`, `kBlueTomMarkerPitch` and `kGreenTomMarkerPitch` in src/parse/song.cpp lines 708 to 710; `flag_cymbals_` set at lines 1140 to 1145.
Ruling: none needed: same rule.
Found: 2026-09-25, session 8157f2dc; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-02 The .mid marker pitches the drum reader dispatches

Rule: pitch 109 makes a Flam modifier, pitches 110 to 112 a Tom modifier (raising track flag +0xA2), and pitches 113 to 115 fall through and are skipped; 103, 116, 120, 126 and 127 go to four other sinks.
Label: Proven in the game's code
Evidence: `code/6142/mid_drum_reader_2155050.asm` lines 151 to 243 (the compares and the jump table at 0x2155B2C) and 244 to 294 (the flam and tom records). The four sinks' bodies were not read.
Game code (6142): RVA `0x2155050`, lines 151 to 294.
Hydra: `kFlamMarkerPitch` to `kDoubleLaneMarkerPitch` in src/parse/song.cpp lines 707 to 718; the `MidiParser::optype` switch at lines 941 to 965.
Ruling: none needed: same pitches.
Found: 2026-10-30, session b02ab3e6 (the reference build).

### NL-03 What each .chart N number is on drums

Rule: N 0 is the kick; N 1 to 4 are red, yellow, blue and the fourth pad (Hydra's green), each a tom; N 32 is a kick with the 2x flag; any other N value is looked up as a modifier.
Label: Proven in the game's code
Evidence: `code/6142/chart_n_handler_213D620.asm` lines 71 to 109 (the drum table, decoded through the jump table at 0x213DB10) and lines 95 to 107 (N 32); decompile lines 25098 to 25110 agree.
Game code (6142): the .chart N handler of class #8615, RVA `0x213D620`, the listing above.
Hydra: `ChartParser::note_optype` in src/parse/song.cpp lines 1746 to 1773; `chart_pad_color` at line 1731.
Ruling: none needed: same rule for N 0 to 4 and N 32.
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-04 The game reads a fifth drum pad and converts it at load; Hydra drops it

Rule: the game reads .chart N 5 and .mid pitches 65, 77, 89 and 101 as a fifth pad (note type 17, the game's GreenDrum) and raises track flag +0xA1, and reads N 38 and N 44 as that pad's accent and ghost. At load a track step rewrites a five-pad chart into four-lane Pro Drums (NL-74 to NL-77): yellow becomes the yellow cymbal, blue the blue tom, the fourth pad the green cymbal and the fifth pad the green tom, or the blue tom when the fourth pad shares its tick. Hydra makes the same rewrite in `convert_drum_pads` (NL-74 to NL-77).
Label: Proven in the game's code
Evidence: the fifth pad: `code/6142/chart_n_handler_213D620.asm` lines 99 to 105 (type 0x11 raises +0xA1); `code/6142/pitch_difficulty_map_210D9C0.asm` lines 1 to 24 with the type map in docs/audit/note-shuffle/step0/open2/f210d7b0.asm; `code/6142/chart_modifier_decode_213D160.asm` lines 11 to 80 (N 38 and N 44, NL-05). The conversion: `code/6142/five_lane_convert_215D450.asm` lines 26 to 118, explained in its note. Build 1.0: one results screen agrees with the 6142 rule as a sum. The YouTube video `-IX2HcmP1Ts`, at about 53:08, shows a v1.0.0.4080-final run of Tool's Schism (Neversoft chart, md5 9dd6ea4d589ef140b98b17c545a2b6e1) on Expert at 99%, with score 453,690, Notes 106,075, Combo Bonus 311,775, Star Power 35,840, and Solo Bonus, Accent Notes and Ghost Notes all 0. The chart's Expert track holds 561 kicks, 198 red, 519 yellow, 177 blue, 266 fourth-pad and 166 fifth-pad notes (counted with mido, 2026-11-12, session c61c1986). At 50 for a kick, snare or tom and 65 for a cymbal (SC-01, SC-02), the 6142 rule gives (561 + 198 + 177 + 166) x 50 + (519 + 266) x 65 = 106,125, and the screen's 106,075 is 50 less, which reads as one missed tom or kick; the screen shows no miss count, so that is an inference. The screen cannot tell a green tom from a blue tom, and it is not a reading of 1.0's code: the 1.0 dump on this machine (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\4045\`) holds only facts.json, names and types with no method bodies, so whether 1.0 has the same step was not read. Hydra before the rewrite, by `hydra_replay dump` from main in session c61c1986, gave Schism path 14 10, total 436,270, Notes 100,480, Combo Bonus 297,990 and Star Power 37,800, the same with `--legacy-fills`. With the rewrite, `hydra_replay` on the same chart gives Notes 106,125 (the screen's 106,075 plus the one miss), best path 6 29 and total 461,170. How many library charts hold a fifth pad was not counted (the user answered no library scan).
Game code (6142): RVAs `0x213D620`, `0x210D9C0`, `0x210D7B0`, `0x213D160` and `0x215D450`, the listings above. Game code (4045): not found: the 1.0 dump holds no code.
Hydra: `chart_pad_color` and `ChartParser::note_optype` in src/parse/song.cpp take N 5, N 38 and N 44 beside the four pads, and `MidiParser::optype` the pitch five above the kick; each raw fifth-pad note is held apart in `TickPads` until `convert_drum_pads` places it.
Ruling: open split: see questions page Q-13.
Found: 2026-10-30, session b02ab3e6 (the reference build); the conversion and the 1.0 screen 2026-11-12, session c61c1986.

### NL-74 Which branch the five-lane conversion takes

Rule: the conversion takes the five-lane branch when the track's +0xA1 flag is up and +0xA2 is down, or else when the song's settings byte `#8267+0x10` is set, and the four-lane branch otherwise. That settings byte is song.ini's five_lane_drums, copied in when the chart is loaded (CR-18). So five_lane_drums = True sends a chart to the five-lane branch even when it has tom or cymbal marks. The five-lane branch returns when its pass ends. Only the four-lane branch goes on to the all-toms tail, which, when both track flags are down, makes every pad but the kick a tom.
Label: Proven in a live run
Evidence: two bot runs of 2026-11-12 (session c61c1986, Clone Hero v1.1.0.6142-final, ProDrums Expert, all notes hit, no Star Power) on probe charts that differ only in song.ini. Five Lane B (`C:\Clone Hero\songs\Hydra Probe\Five Lane B`) is a .chart with 29 kicks, 2 red, 3 yellow, 4 blue, 5 fourth-pad (N 4) and 6 fifth-pad (N 5) notes, one tick holding N 4 and N 5, and one N 66 on a yellow note; no five_lane_drums key. It scored 7,410 (note_score 2,565, combo_score 4,845, 51 of 51), the four-lane branch (NL-76): `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\scorestats-Five_Lane_B-20261112-104614.json`. Five Lane C is the same chart with five_lane_drums = True added. It scored 7,890 (2,685 and 5,205, 51 of 51), the five-lane branch's score on Five Lane A (NL-75): `scorestats-Five_Lane_C-20261112-104841.json` in the same folder. So the key reaches the branch test from this song's own song.ini, the part the code reading left untraced. Five Lane E (no N 5, no N 66 to 68, five_lane_drums = True) scored 6,490 with yellow and N 4 paid as cymbals (NL-75 has the sum), so the all-toms tail did not run after the five-lane branch, as the listing shows. The code: `code/6142/five_lane_convert_215D450.asm` lines 26 to 37 (the test: +0xA1, +0xA2, then the track's song at +0x50, the song's settings at +0xC8 and that object's +0x10 byte), line 122 (the five-lane pass ends by jumping to the return at line 233), line 137 (the four-lane pass ends by going on to line 187) and lines 187 to 222 (the all-toms tail). The song keeps its settings object at +0xC8: `code/6142/song_ctor_212E990.asm` lines 8 and 209 to 210. The settings object's +0x10 is its constructor's first bool, `code/6142/chart_settings_ctor_20E73E0.asm` line 33, and `code/6142/songentry_load_35C110.asm` lines 128 to 174 pass `GlobalVariables.currentSongMetadata` +0x38 there, which `code/6142/ini_song_reader_1EFC60.asm` lines 77 to 82 fill from five_lane_drums. The all-toms tail's live proof: probe F (`C:\Clone Hero\songs\Hydra Probe\Mid No Pro F`), a .mid with 29 kicks, then 2 red, 3 yellow, 4 blue and 5 green notes, no tom marker, no fifth pad and no song.ini drum key, scored 5,750 in a bot run of 2026-11-12 (note_score 2,150, combo_score 3,600, 43 of 43), every pad paid as a 50-point tom: `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\scorestats-Mid_No_Pro_F-20261112-131107.json`. With its cymbals kept it would score 6,470, the total Hydra gave before the tail was built. The notes the tail's one question (`code/6142/note_is_kick_214C8A0.asm`) leaves alone are the kicks. How many library charts reach the tail: a read-only scan of the loose files on 2026-11-12 found 21 of 15,019 .mid drum charts with no tom marker and no fifth pad; 7 have no `pro_drums` key (probe F and six Guitar Hero: Warriors of Rock charts) and 14 write `pro_drums = 1`, which the game reads as true (CR-18, CR-54): `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\nopro_library_scan.txt`. The full scan of the same day read 19,568 charts (4,429 .chart, 15,028 .mid and 54 .sng drum charts) and found 8 that move under the tail, all loose .mid: probes F and J and the six Warriors of Rock charts (Fortunate Son, Bleed It Out, Rockin' in the Free World, Wish, Fascination Street and Theme from Spiderman). No .sng and no .chart moves. 805 charts write `pro_drums` or five_lane_drums as a number; none of them moves, and none writes five_lane_drums as a number other than 0: `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\ms5_library_scan.txt`.
Game code (6142): a method of the track class #8661, RVA `0x215D450`; the settings constructor RVA `0x20E73E0`; `SongEntry` RVA `0x35C110`; the song.ini reader RVA `0x1EFC60`; the listings above.
Hydra: `convert_drum_pads` in src/parse/song.cpp picks the branch from `DrumChartFlags`: the five-lane branch when a fifth-pad note is present and no Pro mark is, or when `ChartDrumKeys::five_lane_drums` is set. The .mid reader (`midi_drum_chart_flags`) starts both flags from song.ini's two keys, as the game does, each read by the game's getter rule (CR-54). The .chart reader (`ChartParser::parse`) takes only five_lane_drums, as the game's .chart loader starts both flags at zero. `chart_drum_keys_beside`, `chart_drum_keys` and `read_song_ini_keys` (src/parse/song.h) give every loader the keys: the GUI analysis, the Preview, the tools and a .sng's metadata. `hydra_replay score --prodrums 1` on the five probe charts of 2026-11-12 gives A 7,890, B 7,410, C 7,890, D 4,330 and E 6,490, the five bot totals. The four-lane branch of `convert_drum_pads` ends with the all-toms tail, as the game's does: on a chart with neither flag up every pad but the kick is a tom. `hydra_replay score --prodrums 1` on probe F gives 5,750, the game's total. Its tests are the "five-lane all-toms" cases in tests/test_five_lane.cpp.
Ruling: D340 (docs/audit/2026-10-03-fix-decisions.md): the user typed "Yes, plan it" for copying the tail; Q-13 has the rest.
Found: 2026-11-12, session c61c1986; the live runs the same day, same session.

### NL-75 The five-lane branch

Rule: each note is rewritten by type: red stays red; yellow becomes the yellow cymbal; blue becomes the blue tom; the fourth pad becomes the green cymbal; the fifth pad becomes the green tom, or the blue tom when the fourth pad shares its tick. Only the type and the tom and cymbal bits change, so accent, ghost, Star Power, solo and flam marks stay on the note.
Label: Proven in a live run
Evidence: two bot runs of 2026-11-12 (session c61c1986, Clone Hero v1.1.0.6142-final, ProDrums Expert, all notes hit, no Star Power), in `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\`. The sums use 50 for a kick, a red note or a tom and 65 for a cymbal (SC-01, SC-02), and every probe's first 29 notes are kicks, so the multiplier (SC-05) is 4 for every pad note and the combo share of each pad note is three times its points. Five Lane A (`C:\Clone Hero\songs\Hydra Probe\Five Lane A`) is a .chart with 29 kicks, 2 red, 3 yellow, 4 blue, 5 fourth-pad (N 4) and 6 fifth-pad (N 5) notes, then one tick holding N 4 and N 5; no N 66 to 68 and no five_lane_drums key, so +0xA1 is up and +0xA2 down. By this rule its note points are 29 x 50 + 2 x 50 + 3 x 65 + 4 x 50 + 6 x 65 (the fourth pad, green cymbal) + 6 x 50 (green toms) + 50 (the shared tick's blue tom) = 2,685, and the combo share is 1,500 for the kicks plus 3 x 1,235 = 5,205. The run gave 7,890: note_score 2,685, combo_score 5,205, 51 of 51 (`scorestats-Five_Lane_A-20261112-104344.json`). Every pad a tom would pay 2,550. Five Lane E has the same kicks, 2 red, 3 yellow, 4 blue and 6 N 4 notes, no N 5, no N 66 to 68, and five_lane_drums = True. This rule gives 29 x 50 + 2 x 50 + 3 x 65 + 4 x 50 + 6 x 65 = 2,335 and a combo share of 1,500 + 3 x 885 = 4,155; the run gave 6,490, note_score 2,335, combo_score 4,155, 44 of 44 (`scorestats-Five_Lane_E-20261112-105334.json`). Every pad a tom would pay 2,200 and 5,950 in all. The code: `code/6142/five_lane_convert_215D450.asm` lines 60 to 70 (the switch), 71 to 90 (the fourth pad), 91 to 108 (the fifth pad), 109 to 112 (yellow) and 114 to 117 (red and blue), with the chord search `code/6142/chord_find_type_214DB20.asm`; the note beside the listing walks both orders of a tick holding the fourth and fifth pads.
Game code (6142): RVA `0x215D450` and the chord search RVA `0x214DB20`, the listings above.
Hydra: `convert_drum_pads` in src/parse/song.cpp makes this rewrite once for both readers, on raw pads (`TickPads`) before the chord is built, so `NoteColor` keeps its five values. The .mid reader (`MidiParser::optype`) takes the pitch five above the kick as the fifth pad, and the .chart reader (`chart_pad_color`, `ChartParser::note_optype`) takes N 5, N 38 and N 44. `hydra_replay score --prodrums 1` gives Five Lane A 7,890 and E 6,490, as the game does.
Ruling: open split: see questions page Q-13.
Found: 2026-11-12, session c61c1986; the live runs the same day, same session.

### NL-76 The four-lane branch

Rule: the fourth pad is renamed type 17 with its flags kept, which is the ordinary four-pad case. A fifth-pad note on a chart that takes this branch becomes the green tom; when the fourth pad shares its tick it becomes the blue tom instead, and takes the flag word of a blue note already on that tick when there is one.
Label: Proven in a live run
Evidence: a bot run of 2026-11-12 (session c61c1986, Clone Hero v1.1.0.6142-final, ProDrums Expert, all notes hit, no Star Power) on Five Lane B (`C:\Clone Hero\songs\Hydra Probe\Five Lane B`): Five Lane A's chart (NL-75) with one N 66 on the first yellow note, which raises +0xA2, and no five_lane_drums key, so the four-lane branch runs. With the sums of NL-75, this rule pays 29 x 50 for the kicks, 2 x 50 red, 65 + 2 x 50 yellow, 4 x 50 blue, 6 x 50 for the fourth pad (toms, as a .chart writes them, NL-03) and 7 x 50 for the fifth pad (six green toms and the shared tick's blue tom), 2,565 in all, with a combo share of 1,500 + 3 x 1,115 = 4,845. The run gave 7,410: note_score 2,565, combo_score 4,845, 51 of 51 (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\scorestats-Five_Lane_B-20261112-104614.json`). The code: `code/6142/five_lane_convert_215D450.asm` lines 130 to 186: line 158 (the rename), lines 160 to 163 (the green tom), 165 to 170 (the fourth-pad search), 172 to 179 (the blue search and flag copy) and 180 (type 16).
Game code (6142): RVA `0x215D450`, the listing above.
Hydra: the four-lane branch of `convert_drum_pads` in src/parse/song.cpp keeps the first four pads as the reader marked them and makes the fifth pad a green tom, or a blue tom when the fourth pad shares its tick. `hydra_replay score --prodrums 1` gives Five Lane B 7,410, as the game does.
Ruling: open split: see questions page Q-13.
Found: 2026-11-12, session c61c1986; the live run the same day, same session.

### NL-77 The same-type merge runs after the conversion

Rule: the track finalizer calls the marker step, which ends with the conversion, before it calls the merge of two notes of one type on one tick. So a tick holding blue, the fourth pad and the fifth pad ends the conversion with two blue toms, and the merge then makes them one blue note carrying both notes' flag bits (NL-32).
Label: Proven in a live run
Evidence: a bot run of 2026-11-12 (session c61c1986, Clone Hero v1.1.0.6142-final, ProDrums Expert, all notes hit, no Star Power) on Five Lane D (`C:\Clone Hero\songs\Hydra Probe\Five Lane D`): a .chart with 29 kicks, then three ticks each holding N 3, N 4 and N 5 (blue, the fourth pad and the fifth pad), 38 notes as written, no N 66 to 68 and no five_lane_drums key, so the five-lane branch runs. Each tick ends the conversion as a green cymbal and two blue toms. With the merge, each tick is one blue tom and one green cymbal, 35 notes, note points 29 x 50 + 3 x (50 + 65) = 1,795 and a combo share of 1,500 + 3 x 345 = 2,535 (the sums of NL-75). Without it there would be 38 notes. The run gave 4,330: note_score 1,795, combo_score 2,535, 35 of 35 (`C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\scorestats-Five_Lane_D-20261112-105107.json`). The code: docs/audit/note-shuffle/step0/open2-refute/f215C320.asm lines 38 to 50 (for an instrument byte of 6 or 9, the call to `0x215E280`), 56 (the sort `0x215C040`) and 59 (the merge `0x215B8C0`); `code/6142/note_flags_from_markers_215E280.asm` line 90 calls the conversion. A byte scan of the DLL's call instructions, 2026-11-12, finds one direct caller of `0x215B8C0` (0x215C430 in the finalizer) and one of `0x215D450` (0x215E3F2 in the marker step).
Game code (6142): the finalizer RVA `0x215C320`, the marker step RVA `0x215E280`, the merge RVA `0x215B8C0`.
Hydra: `Chord::add_note` in src/core/model.cpp throws on a second note on a lane. `convert_drum_pads` in src/parse/song.cpp keeps the chart's own blue note when the fifth pad would land on it too, and in the five-lane branch gives that note the fifth pad's accent or ghost through the chord's own mark methods, so the one blue note carries both notes' marks as the game's merge leaves it. `hydra_replay score --prodrums 1` gives Five Lane D 4,330, as the game does.
Ruling: open split: see questions page Q-14.
Found: 2026-11-12, session c61c1986; the live run the same day, same session.

### NL-100 In build 1.0, the fifth-pad rewrite has one branch, runs on any fifth-pad note, and merges nothing

Rule: 1.0 rewrites a drum chart's five lanes when song.ini's five_lane_drums is set or when any note sits on the fifth pad. The controller type does not decide it, and a chart's tom and cymbal marks do not either. The rewrite first folds every cymbal onto its tom. Then red stays red, yellow becomes the yellow cymbal, blue stays the blue tom and the fourth pad becomes the green cymbal. The fifth pad becomes the green tom, or the blue tom when a note on its tick sits on the fourth pad or, already rewritten, on the green cymbal. It has no test for a blue note already on the tick, and nothing in the track build merges two notes of one lane. So a tick with blue, the fourth pad and the fifth pad keeps two blue toms. 1.1 has two branches, picked by the track's flags or five_lane_drums (NL-74), and merges the two blue toms into one (NL-77).
Label: Proven in the game's code
Evidence: line numbers of the build 4045 ilspycmd output that `code/4045/disco_flip.md` names (`Assembly-CSharp.decompiled.cs`), not copied into a listing. The rewrite is lines 108973 to 109017. Its third argument is the force flag (line 108975), and any note whose lane is 512, the fifth pad, sets it too (lines 108976 to 108983); with neither it returns (lines 108984 to 108987). The fold is the call at line 108988, lines 108843 to 108852: a lane with a cymbal bit (`& 0x70`) moves down three bits onto its tom. The switch is lines 108991 to 109015: 512 becomes 4 when the note's tick holds 8 or 0x40, else 8 (lines 108993 to 109002); 8 becomes 64, 4 stays 4, 2 becomes 16 and 1 stays 1 (lines 109003 to 109014). The tick's pads are read live from its notes as they stand (lines 90234 to 90247), so a fourth-pad note rewritten earlier in the walk counts as 0x40. The caller is line 57617, inside `if (IsDrumsInstrument)` at line 57615, passing `forceFiveLane`; song.ini's five_lane_drums sets it (line 41031). The play-note builder that runs before it (lines 57390 to 57480) adds one play note per chart note and calls no removal; the lines from there to 57710 were searched for a removal call (`Remove`, `RemoveAt`, `RemoveAll`) and none was found. Not run in the game.
Game code (4045): the five-lane rewrite and the cymbal fold, decompile lines 108843 to 108852 and 108973 to 109017; the track builder's call, line 57617.
Hydra: `convert_drum_pads` in src/parse/song.cpp (line 804) takes no game version: under the `1.0 rules` setting it still picks 1.1's two branches from `DrumChartFlags` (NL-74) and keeps one blue note where 1.0 keeps two (NL-77's Hydra line). This is a known difference that the 1.0 Note Shuffle work does not change.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra does not follow it here yet.
Found: 2026-12-19, session e6604113.

### NL-05 The .chart modifiers: accents, ghosts and cymbals

Rule: N 34 to 38 make an accent and N 40 to 44 a ghost on red, yellow, blue, the fourth and the fifth pad; N 66, 67 and 68 make a cymbal on yellow, blue and the fourth pad and raise track flag +0xA2; N 39, N 45 to 65 and N 69 up give nothing. Each modifier starts and ends at its own tick, and no tag gates it.
Label: Proven in the game's code
Evidence: `code/6142/chart_modifier_decode_213D160.asm` lines 11 to 80. Its jump table at RVA 0x213D29C, decoded from the DLL on 2026-11-12 (session c61c1986), sends N 34 to 38 to lines 22, 25, 28, 31 and 34 (types 14, 15, 16, 18 and 17 with kind 9, Accent) and N 40 to 44 to lines 37, 40, 43, 46 and 49 (the same types with kind 10, Ghost), and N 39 to line 78 (nothing). So N 37 and N 43 are the fourth pad's (type 18) accent and ghost, and N 38 and N 44 the fifth pad's (type 17). `code/6142/chart_n_handler_213D620.asm` lines 212 to 278 (the call, the cymbal kind raising +0xA2, the record written with the tick twice); decompile lines 24747 to 24840.
Game code (6142): RVAs `0x213D160` and `0x213D620`, the listings above.
Hydra: `ChartParser::note_optype` in src/parse/song.cpp reads N 34 to 38 and N 40 to 44 (N 38 and N 44 are the fifth pad's, held apart in `TickPads`), with `kChartCymbalMarkerBase`; `allows_cymbals` in src/core/model.cpp line 18.
Ruling: none needed: same rule for the four pads (the fifth is NL-04 and NL-75).
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-06 A .chart applies its ghost and accent marks with no tag

Rule: the .chart finish step applies the cymbal, tom, flam, ghost and accent modifiers with no condition, so a .chart always has dynamics on.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open2/f215e280.asm lines 23 to 45: five unconditional calls to the apply routine with kinds 7, 6, 8, 10 and 9. That the apply routine itself, docs/audit/note-shuffle/step0/open2/f215dbd0.asm, reads no dynamics flag was read on 2026-10-03 and not re-read since. Three other functions hold the string `ENABLE_CHART_DYNAMICS` (`0x211BAD0`, `0x211C270` and `0x211E4C0`); they take a whole string and look like a writer, not the .chart reader, and nobody has opened them (ch-evidence.md question 320 at commit 5fbe71ae).
Game code (6142): RVA `0x215E280` calling `0x215DBD0`, the listings above.
Hydra: the ghost and accent cases of `ChartParser::note_optype` in src/parse/song.cpp lines 1763 to 1770, and the comment at lines 1952 to 1956.
Ruling: none needed: same rule.
Found: 2026-10-03, session cebf3006; re-read 2026-10-30 in session b02ab3e6 (the reference build).

### NL-07 A .chart marker with no note at its tick is skipped

Rule: a cymbal, ghost or accent marker whose tick holds no note is skipped, and the chart still loads.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open2/f215dbd0.asm lines 104 to 110: the range lookup returns -1 and jumps to the exit.
Game code (6142): RVA `0x215DBD0`, lines 104 to 110.
Hydra: `Chord::apply_cymbal` and the ghost and accent appliers throw `ChartFileError`, which the per-op catch drops (src/core/model.cpp lines 288 to 305; src/parse/song.cpp line 1809).
Ruling: none needed: same rule.
Found: 2026-10-03, session cebf3006; re-read 2026-10-30 in session b02ab3e6 (the reference build).

### NL-08 A .chart marker on a chord with no note of its colour

Rule: a marker on a tick whose notes are all of other colours sets nothing, in the game and in Hydra. The game works in two steps. First it adds the marker to every note in the marker's tick range, whatever the note's colour. Then a second pass keeps the marker's flag on a note only when the marker's +0x14 field equals the note's +0x20 field.
Label: Proven in the game's code
Evidence: a .chart N line makes a one-tick marker: docs/audit/note-shuffle/step0/open2/f213d620_chart_N_line.asm lines 253 and 254 store one register as both ends. The apply routine adds the marker to every note in the range it finds, with no colour test, in docs/audit/note-shuffle/step0/open2/f215dbd0.asm lines 117 to 135. The flag pass is docs/audit/note-shuffle/step0/open2/f214cee0.asm, called from docs/audit/note-shuffle/step0/open2/f215e280.asm line 69. It switches on the marker's kind byte at +0x18 (lines 35 to 45). For kinds 10, 9, 7 and 6 it compares the marker's +0x14 with the note's +0x20 and skips the note when they differ (lines 46 to 48, 53 to 55, 62 to 64 and 69 to 71). Kind 8 sets flag 0x100 with no such test (line 60). Three points stay Unknown. That +0x14 and +0x20 are the colour is inferred, not shown. Which kind number is cymbal, ghost or accent is not shown in this listing. The range bounds come from the helper 0x18213E310 (called at f215dbd0.asm line 86) and the lookup 0x1805FAD90 (line 103), and neither body was read.
Game code (6142): the apply routine, RVA `0x215DBD0`, and the flag pass at 0x214CEE0, the listings above.
Hydra: `Chord::apply_cymbal`, `Chord::apply_ghost` and `Chord::apply_accent` in src/core/model.cpp lines 292 to 305 throw `ChartFileError` when the chord has no note of the marker's colour. The .chart parser's per-op catch at src/parse/song.cpp lines 1807 to 1810 drops the marker.
Ruling: none needed: same rule.
Found: 2026-10-30, session b02ab3e6 (the reference build); the colour test read 2026-11-08, session 77057df2 (docs-gaps search).

### NL-09 A .chart kick has no ghost or accent marker

Rule: the .chart modifier map has no case that targets the kick, so a .chart kick is always a normal kick.
Label: Proven in the game's code
Evidence: decompile lines 24750 to 24825 (only note numbers 34 to 38, 40 to 44 and 66 to 68 have cases; every other value returns lane 0); `code/6142/chart_modifier_decode_213D160.asm` lines 11 to 80.
Game code (6142): RVA `0x213D160`, the listing above.
Hydra: `ChartParser::note_optype` has no kick modifier case (src/parse/song.cpp lines 1758 to 1772); `op_kick` passes a normal kick at line 1468.
Ruling: none needed: same rule.
Found: 2026-10-04, session 9f4f8eb5 (ADR 0012); re-read 2026-10-30 in session b02ab3e6 (the reference build).

## Dynamics

### NL-10 A .mid note gets its ghost or accent mark from velocity 1 or 127, kicks included

Rule: once the dynamics tag is on, the .mid reader sets the ghost bit for velocity 1 and the accent bit for velocity 127 on every pitch it reads, kicks and 2x kicks included; before the tag the note is plain.
Label: Proven in the game's code
Evidence: `code/6142/mid_drum_reader_2155050.asm` lines 325 to 333 (the tag byte test, then velocity 1 sets bit 9 and velocity 127 sets bit 10); docs/audit/drum-lanes/play/f2155200_mid_reader_lane_case.asm lines 245 to 253 show the lane code is tested only after the velocity test.
Game code (6142): RVA `0x2155050`, the listing above.
Hydra: `vel_dyn` in src/parse/song.cpp lines 928 to 932; `op_note` and `op_kick` lines 851 to 869; `mop_kick` line 648.
Ruling: D24 (record text): "The dynamics tag counts only in Clone Hero's two exact spellings".
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-11 The .mid dynamics tag is one of two exact spellings, set per track pass

Rule: dynamics turn on only at a drum-track text event equal to `ENABLE_CHART_DYNAMICS` or `[ENABLE_CHART_DYNAMICS]`, compared exactly with no trim inside the reader; the flag starts at 0 for each pass over a drum track, and notes before the event stay plain.
Label: Proven in the game's code
Evidence: `code/6142/mid_drum_reader_2155050.asm` line 100 (the flag starts 0 at 0x215524D), lines 363 to 368 (the event text loaded straight from the event) and 420 to 433 (two exact-equality compares at 0x21557A5 and 0x21557BB, then the flag set at 0x21557CD). Public Hydra accepted one-bracket forms (3b49012c, hydra/hysong.py line 273).
Game code (6142): RVA `0x2155050`, the listing above.
Hydra: `is_dynamics_marker` in src/parse/song.cpp lines 311 to 313; `dynamics_enabled_` reset at line 1146.
Ruling: D24: chose "Exact spellings (Recommended)" (card 2026-10-04-bbf41dc4, 01:57 UTC).
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-12 Whether the drum track's event text is trimmed before it reaches the reader

Rule: the drum track's text event is not trimmed where it is built, and the reader compares it with no trim (NL-11), so a tag with a trailing space does not count. One gap is recorded, not fixed: Hydra drops a byte-order mark at the start of a text event, and the game keeps it. That matters only for a text that starts with a byte-order mark. The user chose to record it.
Label: Proven in the game's code
Evidence: the drum reader takes the text from field +0x20 of the text event (`code/6142/mid_drum_reader_2155050.asm` lines 356 to 363) and compares it as is (lines 420 to 433). That event's class derives from a text base class whose only field is that string, and whose read method, RVA 0x2121340, the event class does not override (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs lines 543325 to 543337 and 550220 to 550235). That method decodes the event's bytes with System.Text.Encoding's GetString and stores the result straight into +0x20 (`code/6142/mid_text_event_read_2121340.asm` lines 95 and 96); its other branch stores the empty string (lines 99 to 102). No trim or other edit runs between the read and the store. Not searched: every other writer of the +0x20 field in the whole game. The events-track reader does trim (docs/audit/note-shuffle/step0/open1/midi_events_track_21544E0.asm, at 0x21546E3), but that is a different track.
Game code (6142): the text read, RVA 0x2121340, and the drum reader, RVA `0x2155050`, the listings above.
Hydra: `is_dynamics_marker` in src/parse/song.cpp line 311 compares the text exactly. The text comes from `decode_chart_text` (src/parse/midi.cpp lines 131 and 138), which drops a leading byte-order mark (src/parse/text_decode.cpp lines 120 to 135).
Ruling: D24 (record text): "caveat: assumes Clone Hero does not trim the text first". The byte-order mark gap: the user chose to record it (session 428cf079, 2026-11-11: "Approve the moves").
Found: 2026-10-30, session b02ab3e6 (the reference build); the text read listed 2026-11-08, session 77057df2.

### NL-13 At one tick, a note before the dynamics tag stays plain

Rule: the game meets a drum track's events in file order, and so does Hydra, so a note written before the tag on the tag's own tick stays plain in both. The track reader appends each event to the track's list as it reads it, and no direct or metadata route in the game sorts that list or inserts into it.
Label: Proven in the game's code
Evidence: the track reader, docs/audit/note-shuffle/step0/open1/mtrk_read_214F6D0.asm, reads one event at a time (lines 168 to 201) and appends each to the track's +0x18 list with List.Add (lines 405 to 411). It pairs a note-off with its note-on in place, through a stack per channel and pitch (lines 238 to 260 and 300 to 327). When the track ends, `code/6142/mtrk_unpaired_cleanup_213ACB0.asm` sets to null each note-on that never got a note-off and removes the null slots with RemoveAt, walking from the end, which keeps the order (lines 19 to 150). The MIDI reader hands the drum reader that +0x18 list (docs/audit/note-shuffle/step0/open1/midi_reader_2155C00.asm lines 518 to 526), and the drum reader walks it with its enumerator (`code/6142/mid_drum_reader_2155050.asm` lines 102 to 123). The tag sets the dynamics flag when the walk reaches it (line 432), and each note reads the flag when the walk reaches it (lines 325 to 333). Searched: every metadata entry for a method of the event list's type in C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\script.json lists no Sort, Insert or Reverse, and Add is loaded only in the track reader; a byte scan of the DLL's code found no other direct reference (direct callers only). Not ruled out: a sort or insert reached through an interface call (IList), and a write into the list's backing array through a span. A side fact: the game drops a note-on that has no matching note-off before any reader sees it; Hydra's handling of that case was not checked.
Game code (6142): the track reader, RVA `0x214F6D0`, the cleanup, RVA 0x213ACB0, and the drum reader, RVA `0x2155050`, the listings above.
Hydra: `kick_mark_before_tag_` and the note pass in src/parse/song.cpp lines 905 and 1001 to 1004.
Ruling: D24 (record text): "at a shared tick file order decides".
Found: 2026-10-03, session cebf3006; the track reader and its cleanup read 2026-11-08, session 77057df2.

### NL-14 A ghost kick scores double in the game

Rule: a velocity-1 kick under the dynamics tag is a ghost, and a ghost kick hit softly enough is paid double by the same code as a ghost pad. "Softly enough" means the kick's lane value is below the threshold at engine +0x2C0. What lane value a given press produces is a live matter and is not part of this rule.
Label: Proven in the game's code
Evidence: the step that gives the kick its ghost flag is read in the note-list builder, `code/6142/note_build_20D4BE0.asm`. For each chart note it first calls the getter 0x214DC90 (line 143), which reads bit 10 (Accent, 1024) of the chart note's +0x24 flag word (docs/audit/note-shuffle/step0/open2/getters.asm lines 19 to 23). When that is set it sets bit 0x13 (0x80000, DrumsAccentHit) at line 153. Only when it is clear does it call the getter 0x214C8B0 (line 147), which reads bit 9 (Ghost, 512; getters.asm lines 25 to 29), and then set bit 0x12 (0x40000, DrumsGhostHit) at line 151. Nothing between those lines tests the note's type, so a kick gets the flag exactly as a pad does. The flag word is stored at [rsp+0x20] (line 262) and passed to the note constructor 0x214BF10 (line 267), which writes it to the note's +0x7C (`code/6142/note_ctor_214BF10.asm` line 17). The flag names are in C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs lines 548215 and 548216. The .mid reader gives a velocity-1 note bit 9, kicks included, once the tag is on (NL-10). The pay half is read in the drum engine's hit handler, `code/6142/note_hit_dynamics_20DE770.asm`. For lane mask 1, the kick, it loads the lane value from engine +0x30D (lines 38 and 53). It then asks whether the note is a ghost (lines 64 to 66). For a ghost whose lane value is below the threshold at engine +0x2C0 and not negative, it sets the performed mark, mask 4 of note +0x84, through 0x214B740, and counts a ghost (lines 91 to 101). The handler's only kick test (line 8) guards the out-of-lane hit counter at lines 8 to 23 (NL-59), not the mark. The scorer doubles the points when that mark is set, with no kick test (`code/6142/note_score_add_20DEEC0.asm` lines 17 to 24). The hit handler's ghost test is the getter 0x214B6C0, one test of note +0x7C against 0x40000 (docs/audit/note-shuffle/scout-flag/note_getters.txt line 8). A live run gives one total. In run hydra-data/ch-mcp-runs/2026-11-08/ls-m2-run1, outside the repo, the scorestats file for Won't Get Fooled Again (O) gives ghost_notes_total 160. Hydra's score file for that chart, hydra-data/ch-mcp-runs/2026-11-08/kick-prep/who/The Who - Won't Get Fooled Again (O)-score.json, holds 124 pad ghosts and 36 kick ghosts, which sum to 160. The 160 is a total only: it does not show which notes the game flagged, and it does not test the doubling. That run's score does not match Hydra's for other reasons. ADR 0012 lines 14 to 24 call the doubling proven by video (a full combo of 1,142,235), and no video or result file for that run was found.
Game code (6142): the note-list builder, RVA `0x20D4BE0`, the note constructor, RVA `0x214BF10`, the hit handler, RVA `0x20DE770`, and the scorer, RVA `0x20DEEC0`, the listings above.
Hydra: `mop_kick` and `op_kick` in src/parse/song.cpp lines 729 and 994 keep the dynamics on the kick, as `mop_note` does for a pad (line 721); `add_dynamic_mark` in src/core/model.cpp line 267 keeps an accent ahead of a ghost, the builder's order.
Ruling: none needed: same rule.
Found: ADR 0012; the ghost count and the scorer read 2026-11-08, session 77057df2 (docs-gaps search); the hit handler read 2026-11-08, session 77057df2; the builder's ghost step read 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-15 An accent kick scores double in the game

Rule: a velocity-127 kick under the dynamics tag scores double, as an accent pad does.
Label: Proven in a live run
Evidence: run hydra-data/ch-mcp-runs/2026-11-08/ls-m0-run1, outside the repo, 2026-11-08, on I Am Ahab (Mastodon). Its scorestats file gives band_score 525,555, with 166 of 166 accents and 167 of 167 ghosts hit. Its base_score (132,295) less its note_score (115,645) is 16,650, which is 50 for each of the 333 ghost and accent hits. Hydra's score file for that chart, hydra-data/ch-mcp-runs/2026-11-08/kick-prep/ahab/Mastodon - Leviathan - 02 - I Am Ahab-score.json, gives a final total of 525,555 and a final accent bonus of 8,300 (166 times 50), and 33 of its 166 accents are on the kick. The game's score equals Hydra's, so the game paid the 33 accent kicks double. This is one chart. The scorer doubles any note whose +0x84 mark bit is set, with no kick test (`code/6142/note_score_add_20DEEC0.asm` lines 17 to 24); what sets that bit on a kick is unread.
Game code (6142): the scorer, RVA `0x20DEEC0`, the listing above.
Hydra: `mop_kick` in src/parse/song.cpp lines 648, 932 and 940.
Ruling: none found.
Found: ADR 0012; the live result read 2026-11-08, session 77057df2 (docs-gaps search).

### NL-16 A note with both a ghost and an accent mark plays as an accent

Rule: when one note carries both marks (as a merged kick can, NL-29), the game plays it as an accent.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open2/f20d4be0_notelist.asm lines 141 to 153. The builder first calls the getter 0x214DC90; when it returns true, it sets play-note bit 0x13 and skips the second test. Only when it returns false does it call the getter 0x214C8B0, and then it sets bit 0x12. The getters are in docs/audit/note-shuffle/step0/open2/getters.asm: 0x214DC90 reads bit 10 of the note's +0x24 flags (lines 19 to 23), and 0x214C8B0 reads bit 9 (lines 25 to 29). The .mid reader sets bit 10 for velocity 127 and bit 9 for velocity 1 (NL-10), so bit 10 is the accent and wins. The merge itself decides nothing (it ORs both bits, NL-29).
Game code (6142): the note-list builder, RVA `0x20D4BE0`, the listing above.
Hydra: `add_dynamic_mark` in src/core/model.cpp lines 256 to 259.
Ruling: "go with the games rule" (card 2026-10-09-27b9bbc4).
Found: 2026-10-09, session 27b9bbc4; the listing cited 2026-11-08, session 77057df2 (docs-gaps search).

## Disco flip

### NL-17 Disco flip is per difficulty, in both formats

Rule: a mix event goes only to the track of the difficulty it names, in a .mid and in a .chart, so each difficulty reads only its own markers. The November build 1.1.0.6161 does the same. In a .mid, the reader takes only a plain Text event (meta type 1): it compares the event's class with one class, whose type getter returns 1, so a mix text in a Marker, Lyric or other text meta is not read. 1.0 does the same (NL-84).
Label: Proven in the game's code
Evidence: .chart: `code/6142/chart_e_handler_213CAF0.asm` lines 333 to 385 (the difficulty compare with the track's byte at +0x59, then the record). .mid: `code/6142/mid_drum_reader_2155050.asm` lines 363 to 418 (two starts-with tests on the raw text, the mix parser call, the track lookup by the parsed difficulty, the Add). In build 6161 both are the same. .chart: `code/6161/chart_e_handler_20E3DF0.asm` lines 375 to 377 (the difficulty compare with +0x59) and 387 to 416 (the record and the Add). .mid: `code/6161/mid_drum_reader_21383B0.asm` lines 368 to 379 (the two starts-with tests on the raw text), 380 to 411 (the parser call), 412 to 418 (the track lookup by instrument and parsed difficulty, `code/6161/track_lookup_20B6480.asm` and `code/6161/track_index_253FF0.asm`) and 419 to 424 (the Add, `code/6161/mix_event_add_20E2340.asm`). The one change is that 6161 fills the record and works out the track's index in small helpers that 6142 has in line; the notes beside the listings say so.
Game code (6142): RVAs `0x213CAF0` and `0x2155050`, the listings above. Build 6161: RVAs `0x20E3DF0` and `0x21383B0`; each carries the same obfuscated name in the 6161 dump as its 6142 twin.
Hydra: `DiscoSections` in src/parse/song.cpp (lines 471 to 589) keeps an event only for the difficulty's `mix_digit` (`keep`, line 531); `parse_mix_event` (line 386 on) gives the mix number, kept to 0 to 3.
Ruling: D19: chose "Per difficulty (Recommended)" (card 2026-10-04-bbf41dc4, 01:50 UTC).
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build); build 6161 read 2026-12-14, session 2a1bdb5f.

### NL-18 The mix parser accepts spaces or underscores and any integer spelling

Rule: the game's mix parser trims the text, drops one leading [ and a trailing ] if present, turns each underscore into a space, needs the first word to be exactly "mix", reads the next word as an integer (0 Easy to 3 Expert, anything else rejected), then needs the rest to start with "drums". The November build 1.1.0.6161 does the same; 1.0 differs (NL-84). Hydra reads by this rule by default, and by NL-84 under the `1.0 rules` setting.
Label: Proven in the game's code
Evidence: `code/6142/mix_parser_215C750.asm` lines 59 (trim), 64 to 84 (brackets), 98 to 174 (underscore to space at lines 167 to 169), 140 to 184 (first word), 204 to 248 (integer parse and the map) and 263 to 290 (starts with "drums"); `code/6142/mix_digit_map_210D990.asm` lines 1 to 18. In build 6161: `code/6161/mix_parser_21554E0.asm` lines 64 and 70 (brackets), 102 and 164 (underscore to space), 179 (first word `mix`), 232 and 239 (integer parse and the map) and 286 (starts with "drums"); `code/6161/mix_digit_map_20C6840.asm` lines 1 to 18, the same map. Both listings were made with `ch_facts dis` from the 6161 `GameAssembly.dll` named in `code/6161/disco_apply_2155A00.md`. The library helpers they call (Trim, TryParse, StartsWith and the rest) were named from the dump, not read.
Game code (6142): RVAs `0x215C750` and `0x210D990`, the listings above. Build 6161: RVAs `0x21554E0` and `0x20C6840`.
Hydra: `parse_mix_event_ch11` in src/parse/song.cpp (line 522), called by `DiscoSections::add_mid` and `add_chart` (lines 477 to 490), reads by this rule under the default setting.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("the default should match the behavior in the latest version of clone hero"); the questions page's Q-12 was open before it.
Found: 2026-10-30, session b02ab3e6 (the reference build); build 6161 read 2026-12-14, session 2a1bdb5f.

### NL-19 A spaced .chart mix event is a disco marker in the game

Rule: a .chart E text that starts with `[mix` or `mix` goes whole to the mix parser, so `E [mix 3 drums0d]` with ordinary spaces is a marker in the game. The November build 1.1.0.6161 does the same. Hydra reads it the same way by default; under the `1.0 rules` setting it reads a .chart marker by NL-84, which splits at underscores.
Label: Proven in the game's code
Evidence: `code/6142/chart_e_handler_213CAF0.asm` lines 116 to 168 (the two starts-with tests) and 319 to 330 (the parser call); NL-18 for the parser. In build 6161: `code/6161/chart_e_handler_20E3DF0.asm` line 111 (the trim), lines 117 to 168 (the two starts-with tests on the trimmed text) and 361 to 372 (the parser call with the whole trimmed text), the same. A scan of the 6161 DLL for direct calls to its mix parser `0x21554E0` finds only this handler and the .mid drum reader (NL-17). The corpus file testdata/parse_edge/c20_disco.chart holds one spaced form; the library was not searched.
Game code (6142): RVA `0x213CAF0`, the listing above. Build 6161: RVA `0x20E3DF0`, the listing above.
Hydra: under the default setting, `DiscoSections::add_chart` (src/parse/song.cpp line 484) hands the whole trimmed text of an E line (`ChartText::trimmed`, built at line 2192) to `parse_mix_event_ch11`.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("the default should match the behavior in the latest version of clone hero"); the questions page's Q-10 was open before it.
Found: 2026-10-30, session b02ab3e6 (the reference build); build 6161 read 2026-12-14, session 2a1bdb5f.

### NL-20 A disco span runs from a drumsNd event to the next six-letter drumsN event

Rule: a mix event whose text after the difficulty is 7 or more characters with d as its 7th starts a span; the span ends at the next mix event of the same difficulty whose text is exactly 6 characters and starts with "drums" (such as drums0), or two ticks after the last note. The span covers notes from its start tick to its end tick minus 1, both included. Only red and yellow notes in the span get the Disco flag. The November build 1.1.0.6161 does the same.
Label: Proven in the game's code
Evidence: `code/6142/disco_apply_215CD50.asm` lines 98 to 116 (length and 7th character), 152 to 161 (same difficulty, next event), 220 to 223 (starts with drums, length 6), 243 to 255 (the range search) and 272 to 289 (types 14 and 15, the flag edit). Lines 244 to 255 pass the start tick and the end tick minus 1 to the range search `code/6142/tick_range_search_5FAD90.asm`, which returns the notes whose tick lies in that range, both ends included. The November build 1.1.0.6161 does the same: `code/6161/disco_apply_2155A00.asm` lines 184 (last note plus 2), 189 to 192 (the end tick minus 1 and the call), and `code/6161/tick_range_search_607830.asm`, the same search with both ends included; NL-21 cites the rest of that listing.
Game code (6142): RVA `0x215CD50`, the listing above. Build 6161: RVA `0x2155A00` and its range search RVA `0x607830`, the listings above.
Hydra: `DiscoSections::finish_ch11` in src/parse/song.cpp (lines 567 to 583) finds spans by this rule under the default setting, and `finish_ch10` (lines 541 to 559) by NL-83 under the `1.0 rules` setting; `emit_chord_timestamp` (line 815) swaps the notes `DiscoSections::covers` marks.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("the default should match the behavior in the latest version of clone hero"). It replaces D19 (record text) here, which kept Hydra's own on/off reading.
Found: 2026-10-30, session b02ab3e6 (the reference build); build 6161 read 2026-12-14, session 2a1bdb5f.

### NL-21 drums0dnoflip does not turn flip off in the game

Rule: in the game `drums0dnoflip` counts as a span start (its 7th character is d), adds only a no-flip flag to notes that are not already Disco, and is too long to end an open drums0d span, so an earlier drums0d keeps flipping through it. Hydra reads it the same way under the default setting. The November build 1.1.0.6161 does the same as 6142; build 1.0 differs (NL-83). This replaces the older reading "it looks only at the 7th character".
Label: Proven in the game's code
Evidence: `code/6142/disco_apply_215CD50.asm` lines 105 and 107 (the 7th character and the length 13), 137 to 148 (the compare with "dnoflip"), 223 (the end needs length 6) and 282 to 289 (Disco set, or the 0x40 flag only when Disco is clear); decompile lines 48364 to 48476. A video of a human full-combo run backs it: on 2026-09-27 a Pro Drums run of Periphery's Marigold scored 693,780 against Hydra's optimal of 664,700. A copy of the chart with the marker renamed (the copy was not kept), so flip stays on, matched the on-screen score at 101 readings, and its optimal is 693,980, 200 above the run (card 2026-09-28-1b0a7cd8). The run left no result file. In build 6161 the same steps are `code/6161/disco_apply_2155A00.asm` lines 45 and 47 (the 7th character and the length 13), 87 (the compare with "dnoflip"), 157 and 160 (the end needs `drums` and length 6) and 218 to 224 (the flag edit).
Game code (6142): RVA `0x215CD50`, the listing above. Build 6161: RVA `0x2155A00`, `code/6161/disco_apply_2155A00.asm`, and its end search RVA `0x21597B0`, `code/6161/disco_end_search_21597B0.asm`.
Hydra: `DiscoSections::finish_ch11` in src/parse/song.cpp (line 571) skips a start that reads `dnoflip`, under the default setting.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("the default should match the behavior in the latest version of clone hero. i am overturning the previous ruling"). It replaces the earlier deliberate difference on this marker (card 2026-09-28-1b0a7cd8, and D19 in docs/audit/2026-10-03-fix-decisions.md).
Found: 2026-09-27, session 1b0a7cd8; re-read 2026-10-30 in session b02ab3e6 (the reference build); build 6161 read 2026-12-14, session 2a1bdb5f.

### NL-22 Disco flip swaps red and yellow only with Pro Drums on

Rule: the game flips a disco note only on Pro Drums, in the builder's Pro Drums step `0x20F1420`. For each note with the Disco flag, red becomes the yellow cymbal, and the yellow tom or yellow cymbal becomes red. Plain Drums runs the cymbal fold and the dynamics clear instead (NL-61), so it never flips. The November build 1.1.0.6161 does the same. Hydra does the same on that gate: it flips only under Pro Drums. Which notes get the Disco flag is a separate question (NL-20, NL-21, NL-83).
Label: Proven in the game's code
Evidence: the builder `code/6142/note_builder_20D2EA0.asm` lines 245 to 249 call 0x20F1420 only when the instrument byte is 9 (Pro Drums), and call the fold otherwise. In docs/audit/note-shuffle/step0/open2-refute/f20F1420.asm, line 29 calls the getter 0x214B780 for each note and lines 30 and 31 skip the note when it returns false. That getter is `test dword ptr [rcx + 0x7c], 0x1000` (docs/audit/note-shuffle/scout-flag/note_getters.txt line 11), and 0x1000 is DrumsDisco (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 548209). Lines 38 to 61 then rewrite the lane mask at +0x80: 2 (red) becomes 0x20 (line 48), and 4 or 0x20 becomes 2 (line 61). The lane bits are NL-50's. Which notes carry the Disco flag is NL-20. The builder listing docs/audit/note-shuffle/step0/open2/f20d2ea0_build.asm lines 150 to 270 holds no disco test of its own, because the test sits inside this step. A live run checks the flip on a chart that reaches the all-toms tail (NL-74): probe J (`C:\Clone Hero\songs\Hydra Probe\Mid No Pro J`) is probe F's .mid with a disco section over its two red and three yellow notes and no song.ini drum key. Its bot run of 2026-11-12 (Clone Hero v1.1.0.6142-final, ProDrums Expert) scored 5,870 (note_score 2,180, combo_score 3,690, 43 of 43): `C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-mcp-runs\2026-11-12\five-lane\scorestats-Mid_No_Pro_J-20261112-164352.json`, summed up in `probes_G_J.txt` in the same folder. That is probe F's 5,750 plus 60 for each of the two red notes: each became a yellow cymbal, 15 more points and 45 more combo at 4x. So the tail runs first and the flip after it, and the flipped notes keep their cymbals. `hydra_replay score --prodrums 1` on probe J gives 5,870 (notes 2,180, combo 3,690). In build 6161 the step and its gate are the same: `code/6161/note_builder_20B9A80.asm` lines 192 to 196 call the step `0x216E820` only when the instrument byte (line 36) is 9, and the fold otherwise; `code/6161/pro_drums_step_216E820.asm` line 30 calls the getter `0x2188E80` (`code/6161/disco_flag_get_2188E80.asm`, the same `test dword ptr [rcx + 0x7c], 0x1000`) and lines 31 and 32 skip the note when it returns false; lines 39 to 48 turn 2 into 0x20 and lines 50 to 60 turn 4 or 0x20 into 2. The live run was made on 6142 only.
Game code (6142): the Pro Drums step, RVA `0x20F1420`, called from the builder `0x20D2EA0`, the listings above. Build 6161: the step RVA `0x216E820`, called from the builder `0x20B9A80`, the listings above.
Hydra: `emit_chord_timestamp` in src/parse/song.cpp lines 815 to 819 calls the flip only when `pro` is set; `Chord::apply_disco_flip` in src/core/model.cpp lines 264 to 280 swaps red and yellow, red becoming a cymbal and yellow a tom.
Ruling: D19 (record text): "The 'flip only with Pro Drums' gate moves to one place."
Found: 2026-10-30, session b02ab3e6 (the reference build); the Pro Drums step read as the flip 2026-11-08, session 77057df2 (docs-gaps search); the probe J run 2026-11-12, session c61c1986; build 6161 read 2026-12-14, session 2a1bdb5f.

### NL-23 How many charts carry drums0dnoflip

Rule: ADR 0023 said 48 library charts carry the marker; that item was removed on 2026-12-14. A scan in session 1b0a7cd8 found it in 22 of 19,883 chart files, and in 5 of them the game's reading (NL-21) raises the best score over Hydra's: Periphery Marigold by 29,280, Periphery Lune by 11,520, Vadrum Drum Intro Medley by 12,000, Northlane Corruption by 2,280 and Bearstronaut Shadow by 1,320. The best path is the same under both readings in all five.
Label: Unknown
Evidence: the session's card (docs/sessions/2026-09-28-1b0a7cd8.md) names the same five charts in a library of 19,883, and says each has a different best score under the game's reading and the same recommended path. The 22 and the five deltas come from the session's own record, which is not kept. The scan scripts were not kept either, so no repo file holds the result. The two counts (48 and 22) disagree, and settling them needs a whole-library scan, which needs the user's permission. The 48 was in docs/adr/0023-chart-rules-follow-clone-hero-code.md line 74 (removed; `git show b43d36961:docs/adr/0023-chart-rules-follow-clone-hero-code.md`). The game's code cannot settle a count of library files. Looked at again on 2026-11-26: no repo file holds either count's scan, and in Hydra's code the marker appears only in src/parse/song.cpp lines 327 to 335.
Game code (6142): not found: data, not code.
Hydra: none.
Ruling: none found.
Found: 2026-09-27, session 1b0a7cd8; looked at again 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-83 In build 1.0, drums0dnoflip ends a disco span

Rule: in 1.0 a mix event starts a disco span when its text ends in `d`, and the span ends at the next event of the same difficulty whose text does not end in `d`. So `drums0dnoflip` ends an open `drums0d` span, as `drums0` does. Hydra reads by this rule under the `1.0 rules` setting. 1.0 has no no-flip flag. Only TOM_YELLOW, CYM_YELLOW and TOM_RED notes get the Disco flag. The span holds every such note from the start tick through the end tick minus 1: a note on the start tick is inside, and one on the end tick is not. The flag swaps red and yellow only on Pro Drums, as in 1.1 (NL-22): a red tom becomes a yellow cymbal, and a yellow tom or yellow cymbal becomes a red tom. On both Drums and Pro Drums it also changes the note's hit sound, and nothing else reads it.
Label: Proven in the game's code
Evidence: `code/4045/disco_apply.cs` line 10 (the start needs a last character `d`), lines 17 to 31 with the helper at lines 57 to 67 (the end is the next same-difficulty event whose last character is not `d`), lines 32 to 37 (the end tick, or the last note plus 2) and lines 39 to 53 (the flag edit); `code/4045/disco_apply.md` says how the lines were made. The text `noflip` appears nowhere in the 1.0 decompile. The range: `code/4045/disco_range.cs` line 3 (an empty range), lines 13 and 20 (the first note at or after the start), lines 24 and 32 (the last note at or before the end) and line 39 (the end index plus 1, which `disco_apply.cs` lines 40 and 41 stop before). The flag: `code/4045/disco_flip.cs` lines 5 to 8 (Disco becomes the play note's DRUMS_DISCO), lines 21 to 31 (the hit-sound class, read only at line 128), lines 77 to 85 (the swap runs only on Pro Drums), lines 91 to 102 (lane bit 1 becomes 16, and 2 or 16 becomes 1) and lines 110, 111 and 114 (bit 1 TomRed, 2 TomYellow, 16 CymbalYellow); `code/4045/disco_range.md` and `code/4045/disco_flip.md` say how those lines were made.
Game code (4045): the disco method and its next-event helper, `code/4045/disco_apply.cs` lines 1 to 67; the range helper, `code/4045/disco_range.cs` lines 1 to 70; the flag's use, `code/4045/disco_flip.cs` lines 1 to 128.
Hydra: `DiscoSections::finish_ch10` in src/parse/song.cpp (lines 541 to 559), under the `1.0 rules` setting; `emit_chord_timestamp` (line 815) swaps the notes `DiscoSections::covers` marks.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior.").
Found: 2026-12-14, session 2a1bdb5f.

### NL-84 In build 1.0, a .chart mix event splits at underscores and a .mid one at spaces

Rule: in 1.0 a .chart text that starts with `mix` or `[mix` and contains `drums` is a mix event only when it splits at underscores into exactly three parts; the second is read as a whole number, and one trailing `]` is dropped from the third. A .mid event is tested only when it is a `TextEvent`, which 1.0's MIDI library (DryWetMidi, in `Assembly-CSharp-firstpass.dll`) builds for meta type 0x01 alone, so the same text in a marker, lyric, cue or copyright meta is no marker. A .mid text event is kept only when it is longer than 5 characters and starts with `[mix `; its first and last characters are dropped, it must split at single spaces into exactly three parts, the first must be `mix`, the second is read as a whole number, and the third must start with `drums`. So `mix 3 drums0d` in a .chart and `mix_3_drums0d` in a .mid are not markers in 1.0, while 1.1 accepts both (NL-18). A .chart E line's text is everything after exactly five characters (` = E `) past the tick, up to the line's end, with nothing trimmed or unquoted first. The number is read by `int.Parse`, which allows spaces around it and a sign. In both formats a marker counts only on the difficulty it names (Easy 0 to Expert 3); in a .chart it must also sit in that difficulty's section, and a number outside 0 to 3 does nothing. When the number is not a number, or a .mid third part is shorter than 5 characters, the reader throws, no reader catches it, and the whole chart fails to load: a song scan leaves it out of the library.
Label: Proven in the game's code
Evidence: `code/4045/mix_readers.cs` lines 1 to 16 (.chart), 20 (the .mid filter) and 26 to 33 (the .mid split and tests); `code/4045/mix_readers.md` says how the lines were made. The .chart text: `code/4045/chart_mix_text.cs` lines 3, 10, 11, 19 and 20 (tick, five characters, the `E`) and 49 to 61 (to the first `\n` or `\r`). The difficulty: `code/4045/chart_mix_text.cs` line 66 (a .chart marker goes on its section's track), line 81 (the track's difficulty) and lines 88 to 92 (that difficulty's number, which `disco_apply.cs` line 10 compares); `mix_readers.cs` line 8 drops the map's result in a .chart, and line 35 uses it to pick the .mid track (`chart_mix_text.cs` lines 100 to 104: outside 0 to 3 goes to Expert). The number's form is Microsoft's documentation for `Int32.Parse(String)`, "[ws][sign]digits[ws]". The failure: `code/4045/mix_parse_failure.cs` lines 77 to 81 (the .chart reader's one catch clears the loaded flag) and 108 to 113 with 116 to 118 (the scan lists the folder as "corrupt (or broken)" and leaves the chart out); lines 144 to 153 (the .mid loader catches only the file read) and 123 to 138 (the scan's catch records "Encountered exception while attempting to load" and leaves the chart out). `code/4045/chart_mix_text.md` and `code/4045/mix_parse_failure.md` say how those lines were made. Only the song scan's path was read, and none of this was tried in the game.
Game code (4045): the .chart text-event reader and the .mid mix-event reader, `code/4045/mix_readers.cs` lines 1 to 37; the .chart line cut and the difficulty compare, `code/4045/chart_mix_text.cs` lines 1 to 106; the failure path, `code/4045/mix_parse_failure.cs` lines 1 to 154.
Hydra: `parse_mix_event_ch10_chart` (line 425) and `parse_mix_event_ch10_mid` (line 441) in src/parse/song.cpp read spellings by this rule, per format, under the `1.0 rules` setting; `chart_text_ch10` (line 2053) cuts the .chart text.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior.").
Found: 2026-12-14, session 2a1bdb5f.

## 2x kick and the Double Kick setting

### NL-24 In a .mid each difficulty's 2x kick is the pitch below its kick

Rule: the 2x kick is pitch 59 on Easy, 71 Medium, 83 Hard and 95 Expert; it gets the 2x flag and the kick's note type.
Label: Proven in the game's code
Evidence: `code/6142/mid_drum_reader_2155050.asm` lines 316 to 324: the pitch minus 59 is tested against the mask 0x1001001001, whose bits 0, 12, 24 and 36 are those four pitches; docs/audit/drum-lanes/play/f2155200_mid_reader_lane_case.asm lines 236 to 243 agree. The pitch test starts at instruction 0x21555CD (line 316), and the dynamics-tag test of NL-10 is at 0x21555F1 (line 325); Hydra's comments in tests/test_kick2x.cpp line 25, tests/test_dynamics_tag.cpp line 4 and src/parse/song.cpp lines 776 and 1003 name those two addresses.
Game code (6142): RVA `0x2155050`, the listing above.
Hydra: `DifficultyChartCodes::kick2x_pitch` in src/parse/song.h line 61; `kDifficultyChartCodes` in src/parse/song.cpp lines 682 to 687.
Ruling: D20: chose "A: own pitch, box everywhere" (card 2026-10-04-bbf41dc4, 01:53 UTC).
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build); the two instruction addresses named 2026-11-08, session 77057df2 (docs-gaps search).

### NL-25 The .mid pitch-to-difficulty and pitch-to-pad maps

Rule: pitches 58 to 66 are Easy, 70 to 78 Medium, 82 to 90 Hard and 94 to 102 Expert; within a difficulty, counted from its 2x kick, +0 and +1 are kicks, +2 red, +3 yellow, +4 blue, +5 the fourth pad and +6 the fifth; other pitches in range give no note.
Label: Proven in the game's code
Evidence: `code/6142/pitch_difficulty_map_210D9C0.asm` lines 1 to 24; the type map in docs/audit/note-shuffle/step0/open2/f210d7b0.asm.
Game code (6142): RVAs `0x210D9C0` and `0x210D7B0`.
Hydra: `kDifficultyChartCodes` in src/parse/song.cpp lines 682 to 687; `MidiParser::optype` lines 933 to 937.
Ruling: none needed for the four pads; the fifth pad is NL-04.
Found: 2026-10-30, session b02ab3e6 (the reference build).

### NL-26 A .chart N 32 is read on every difficulty with no gate

Rule: every difficulty section that holds an N 32 gets a 2x kick at read time; the Double Kick setting is applied later (NL-27).
Label: Proven in the game's code
Evidence: `code/6142/chart_n_handler_213D620.asm` lines 95 to 109 branch on the lane value only; decompile lines 25098 to 25110.
Game code (6142): RVA `0x213D620`, the listing above.
Hydra: `ChartParser::note_optype` case 32 in src/parse/song.cpp line 1762.
Ruling: D20 (as NL-24).
Found: 2026-10-03, session cebf3006; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-27 With Double Kick off, the game removes every 2x kick

Rule: the builder's only gate on 2x kicks is bit 2 of its modifier byte, at every difficulty; with the bit clear it calls a step that unlinks every note carrying the 2x-kick flag (0x100000) from its chord and removes it.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open2/f20d2ea0_build.asm lines 231 to 236 (the bit test and the call); `code/6142/two_x_kick_drop_20EFF60.asm` lines 37 to 140 (the test call, the unlink at lines 46 to 93, the blanked slot at line 98, the RemoveAll at line 140); `code/6142/double_kick_test_214B850.asm` line 1 tests 0x100000 (DrumsDoubleKick in dump.cs line 548217). That bit 2 is the player's Double Kick setting comes from the live run in NL-28, not a listing.
Game code (6142): builder RVA `0x20D2EA0`; removal step RVA `0x20EFF60` of class #8278; test RVA `0x214B850`.
Hydra: `Chord::apply_2x_bass` in src/core/model.cpp line 281, called with `mode_bass2x_` in src/parse/song.cpp lines 875 and 1815.
Ruling: D20 (as NL-24); D105: chose "Match the game, test first (Recommended)" (card 2026-10-09-30beeb6e).
Found: 2026-10-09, session 30beeb6e; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-28 Live: a 2x kick on a normal kick's tick leaves no kick with Double Kick off

Rule: on songs F1 (.mid) and F2 (.chart), with 2x kick off the game showed a kick on chords 1 and 9 only and counted 11 notes; with it on, one kick on chords 1, 3, 5, 7 and 9 and 14 notes.
Label: Unknown
Evidence: the mechanism is in the game's code. Both kicks get the same note type, 13 (KickDrum), so the merge applies to them: in a .chart, N 0 and N 32 are both type 13, and N 32 adds the DoubleKick flag 8 (`code/6142/chart_n_handler_213D620.asm` lines 76, 106 and 107); in a .mid, the 2x pitch and the kick pitch are both kicks (NL-25), and the 2x pitch gets flag 8 (`code/6142/mid_drum_reader_2155050.asm` lines 316 to 324). The builder turns chart flag 8 into the playable note's 0x100000 (`code/6142/note_build_20D4BE0.asm` lines 115 to 117). The finalizer merges the two kicks into one that carries the 2x flag (NL-29), and the builder removes every note with that flag when its modifier bit is clear (NL-27). The builder tests that bit as `test bl, 2`, the value 2 (docs/audit/note-shuffle/step0/open2/f20d2ea0_build.asm lines 231 to 236). So the code gives the filmed result: with 2x kick off, chords 3 and 5 lose their only kick. That this bit is the Double Kick setting, and the chord and note counts above, are recorded only in prose: docs/audit/note-shuffle/step0/FINDINGS.md line 53, for the run of 2026-10-09. Its recordings, C:\Users\Patrick\Videos\group 1.mp4 and group 2.mp4, are not committed, and no data reading of them is kept, so the live result is not a permanent record. Hydra pins the expected counts in tests/test_kick2x.cpp lines 151 to 171.
Game code (6142): builder RVA `0x20D2EA0` (NL-27), the .chart N handler, RVA `0x213D620`, the .mid reader, RVA `0x2155050`, and the merge, RVA `0x215B8C0` (NL-29).
Hydra: `Chord::add_kick` in src/core/model.cpp lines 275 to 288; `Chord::apply_2x_bass` line 292.
Ruling: D105: chose "Match the game, test first (Recommended)" (card 2026-10-09-30beeb6e).
Found: 2026-10-09, session 30beeb6e; relabelled 2026-11-08, session 77057df2 (docs-gaps search), because the video results live only in prose and uncommitted video; the kick types read 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-29 A 2x kick and a normal kick on one tick merge into one kick with every mark

Rule: both readers keep each kick as its own note; the track finalizer then merges notes of one tick and one type into the longest one (the first on a tie), or-ing every flag bit except the low three, so the merged kick carries the 2x bit and both kicks' ghost and accent bits.
Label: Proven in the game's code
Evidence: the readers: `code/6142/mid_drum_reader_2155050.asm` lines 341 to 354 and `code/6142/chart_n_handler_213D620.asm` lines 119 to 174 (one note per event). The merge: `code/6142/kick_merge_215B8C0.asm` lines 54 and 94 (same tick), 57 and 97 (same type), 68 and 69 (longest kept), 102 to 123 (the flag merge, low three bits at line 110). The finalizer docs/audit/note-shuffle/step0/open2/f215c320.asm lines 59 to 63 calls it.
Game code (6142): a method of the track class #8661, RVA `0x215B8C0`, the listing above.
Hydra: `Chord::add_kick` in src/core/model.cpp line 264.
Ruling: D105: chose "Match the game, test first (Recommended)" (card 2026-10-09-30beeb6e); "go with the games rule" and "that is the source of truth here" (card 2026-10-09-27b9bbc4).
Found: 2026-10-09, session 30beeb6e; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-30 The merged kick does not depend on which kick comes first in the file

Rule: Hydra merges a 2x kick and a normal kick on one tick in either file order; the game's finalizer or-s flags whatever the order. Songs F1 and F2 hold both orders; no kept run has played them.
Label: Unknown
Evidence: the merge is read in full, but no run with both file orders was kept. In `code/6142/kick_merge_215B8C0.asm`, lines 54 to 70 keep the longest note of the tick and type, and a later note replaces it only when strictly longer (the conditional move at line 70), so on a length tie the lower list index is kept. Lines 102 to 123 OR the high flag bits of both notes and keep the highest of the low three, which gives the same flags in either order. Line 128 appends the other note's +0x38 list to the kept one. So the flags do not depend on file order, but which object survives, and the order of its +0x38 list, can. The two objects differ at least in their +0x28 field, which holds the note's place in the track's list when it was added: the note-add routine 0x20CEC60 writes the list's count there right after it makes the note (docs/audit/note-shuffle/step0/open2/f20cec60.asm lines 48 and 49). Not read: whether the builder or the hit code reads anything from the survivor, beyond its flags, that differs between the two kicks. The 2026-10-09 run of songs F1 and F2 (chord 3 with the normal kick first, chord 5 the other way round) is recorded only in prose, docs/audit/note-shuffle/step0/FINDINGS.md line 53, with uncommitted video. The two song files were read on 2026-11-08 (docs/audit/2026-11-08-clone-hero-unknowns/W5.md, section NL-30): C:\Clone Hero\songs\Hydra Note Shuffle tests\NS F2 2x kick shared tick chart\notes.chart and the F1 notes.mid each hold nine chords at 480 ticks per beat. Chord 3 (tick 2880) has the normal kick first (notes.chart lines 25 and 26), and chord 5 (tick 3840) has the 2x kick first (lines 29 and 30); the .mid lists pitches 96 then 95, and 95 then 96, at those ticks. So both orders are in both files, and the live check still has to be run. Hydra's side is src/core/model.cpp lines 275 to 288, which sets the 2x flag and keeps the marks whichever kick comes first.
Game code (6142): RVA `0x215B8C0` (NL-29), the listing above; the note-add routine, RVA 0x20CEC60.
Hydra: `Chord::add_kick` in src/core/model.cpp lines 275 to 288.
Ruling: D105 (as NL-29).
Found: 2026-10-30, session b02ab3e6 (the reference build); the tie rule read 2026-11-08, session 77057df2 (docs-gaps search); the list index read 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-31 The kick key scores a 2x-kick gem, and the Slipping layout

Rule: pressing the kick key scores a 2x-kick gem; in Synovial's Slipping `notes.mid` the 2x kick is its own pitch (302 gems on 95 against 915 on 96, never on one tick).
Label: Unknown
Evidence: the Slipping layout is now recounted from the file, but the kick key part is still not shown. The 2026-11-26 recount read C:\Clone Hero\songs\synchotic\Sync Charts\BirdmanExe Drive\Xane60\Synovial\Synovial - Slipping\notes.mid (format 1, 480 ticks per beat) with mido: PART DRUMS holds 915 note-ons on pitch 96 and 302 on pitch 95, and no tick holds both. That is this machine's copy; it was not shown to be the copy the 2026-10-29 run played. In the game's code a 2x kick is an ordinary kick: in a .chart, N 32 is type 13 (KickDrum) with flag 8 (`code/6142/chart_n_handler_213D620.asm` lines 106 and 107), and in a .mid the 2x pitch gets flag 8 on a kick type (`code/6142/mid_drum_reader_2155050.asm` lines 316 to 324, NL-25). The builder turns flag 8 into 0x100000 (DrumsDoubleKick), and the removal step of NL-27 reads that flag. Not read: the hit-matching code, to show that a kick press matches a kick note whatever its 2x flag. The 2026-10-29 run's `scorestats.json` (tools/ch_probe/experiments/results/overlay-spike/run1_cal0_scorestats.json) shows DoubleKick on and 1,257 of 1,257 notes hit, but the press log has no kick-type column.
Game code (6142): the .chart N handler, RVA `0x213D620`, and the .mid reader, RVA `0x2155050`, the listings above; the hit matching not found: not read (docs/audit/drum-lanes/play/f20de9a0.asm and its neighbours are where to look).
Hydra: `mop_kick` in src/parse/song.cpp line 729, with the .mid kick pitch at line 1065 and the 2x pitch at line 1075.
Ruling: none found.
Found: 2026-09-25, session 8157f2dc; the Slipping recount and the kick types read 2026-11-26, session 246b2b4c (the open-blocks code read).

## Chord order and merged notes

### NL-32 Two pads of one colour on one tick merge in the game; Hydra drops the second

Rule: the merge in NL-29 applies to every note type, so two red notes on one tick become one red note holding both notes' flags; Hydra's second `Chord::add_note` throws "Duplicate note." and the per-op catch drops that note with its marks.
Label: Proven in the game's code
Evidence: `code/6142/kick_merge_215B8C0.asm` lines 54 to 128 compare tick and type only, with no kick test; docs/audit/note-shuffle/step0/open2/f215b8c0.asm lines 38 to 128 agree. Hydra: src/core/model.cpp line 244 throws, and the catches in src/parse/song.cpp lines 1047 and 1809 drop the op (checked 2026-10-30).
Game code (6142): RVA `0x215B8C0`, the listing above.
Hydra: `Chord::add_note` in src/core/model.cpp line 242.
Ruling: open split: see questions page Q-14.
Found: 2026-10-30, session b02ab3e6 (the reference build); Hydra side checked by writer W1.

### NL-33 In a .mid, a tick's notes are ordered kick, red, yellow, blue, green

Rule: before any builder step the game orders each tick's notes by note type, lowest first, and breaks a tie by the flags word, lowest first. The type numbers put the kick first, then red, yellow and blue, then the fourth pad (Hydra's green). A cymbal is a flag, not a slot, so a yellow cymbal sits in the yellow slot, and file order is discarded.
Label: Proven in the game's code
Evidence: the track finalizer docs/audit/note-shuffle/step0/open2/f215c320.asm calls the sort 0x215C040 at line 56. In docs/audit/note-shuffle/step0/open2/f215c040.asm, lines 64 and 65 compare the notes' +0x10 tick, and lines 144 to 155 are the sort's compare: when two notes have the same +0x20 type it swaps them only if the earlier one's +0x24 flags are greater, and otherwise only if the earlier one's type is greater. The other path calls 0x215E020 (line 95), whose listing docs/audit/note-shuffle/step0/open2/f215e020.asm makes the same compare at lines 37 to 48. The type numbers (kick 13, red 14, yellow 15, blue 16, the fourth pad 18, the fifth pad 17) are in `code/6142/chart_n_handler_213D620.md`. A live check is recorded only in prose: docs/audit/note-shuffle/step0/FINDINGS.md line 55 says song B (.mid) matched the colour-order row with Note Shuffle on, 2026-10-09, but its video, C:\Users\Patrick\Videos\group 3.mp4, is not committed and no data reading of it is kept.
Game code (6142): the sort, RVA `0x215C040`, with `0x215E020`, called from the finalizer `0x215C320`, the listings above.
Hydra: `NoteColor` order in src/core/model.h line 56; `Chord::note_list` in src/core/model.cpp lines 156 to 159.
Ruling: none needed: same rule.
Found: 2026-10-09, session 30beeb6e; the sort direction read and the label moved to code 2026-11-08, session 77057df2 (docs-gaps search).

### NL-34 A .chart's tick order is the same as a .mid's

Rule: both parsers end in the same track finalizer, so a .chart's within-tick order equals the .mid's (NL-33). No .chart was played to check it.
Label: Proven in the game's code
Evidence: all three parser listings call the finalizer 0x215C320: docs/audit/note-shuffle/step0/open2/f2161a80.asm line 221 (the .chart parser), f2155050.asm line 557 (the .mid parser) and f2156990.asm line 655, all in docs/audit/note-shuffle/step0/open2/. The finalizer calls the sort (NL-33). Only the live .chart test is missing: docs/audit/note-shuffle/step0/FINDINGS.md lines 61 to 63 say the .chart order is "code reading only".
Game code (6142): the finalizer, RVA `0x215C320`, called from `0x2161A80`, `0x2155050` and `0x2156990`, the listings above.
Hydra: `Chord::note_list` in src/core/model.cpp line 156.
Ruling: none needed.
Found: 2026-10-09, session 30beeb6e; the call sites read 2026-11-08, session 77057df2 (docs-gaps search).

### NL-35 Every chord a chart holds is stored and scored, three-pad chords included

Rule: Hydra never decides a chord is unplayable. In the game's code read so far nothing caps how many pads share a tick, but the hit-matching code was not read, so the game's handling of three pads at once is still not shown.
Label: Hydra assumes it, never checked
Evidence: Hydra's side is `Chord::code` in src/core/model.cpp line 119, which builds a code from the chord's own pads with no size limit, and ADR 0015. On the game's side, both readers add one note per chart event with no chord-size test (`code/6142/mid_drum_reader_2155050.asm` lines 341 to 354 and `code/6142/chart_n_handler_213D620.asm` lines 119 to 174, as NL-29 cites). The one chord-size test found in the builder's steps is the flam step's count of a chord's pads, which only skips the flam for a chord of two or more (docs/audit/note-shuffle/step0/open2/drum_pretransforms_20ef450_20eff60_20f0320_20f1420_20f16e0_20efee0.asm lines 61 to 70, NL-37). Not read: the hit-matching code, for any rule over a whole chord. No kept live run played a three-pad chart.
Game code (6142): the readers, RVAs `0x2155050` and `0x213D620`, and the flam step, RVA `0x20EF450`, the listings above; the hit matching not found: not read.
Hydra: `Chord::code` in src/core/model.cpp line 119.
Ruling: "if it exists hydra should score it" (card 9405caaa, 03:07 UTC).
Found: session 9405caaa (Hot Sexy Girls, 21 three-pad chords); the readers and the flam count checked 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-36 The .chart note record and its length field

Rule: the .chart N handler stores tick, length, type, flags and list index, and keeps the line's length only when it is greater than the song's int at +0x114 (else 0). That int works as a sustain cutoff; "sustain cutoff" is our reading of the compare, not a name in the code. The .chart loader sets it from a settings int when that int is 0 or more, else 0; the .mid loader uses the same settings int when it is 0 or more, else the resolution divided by 3, plus 1.
Label: Proven in the game's code
Evidence: `code/6142/chart_n_handler_213D620.asm` lines 119 to 126 load +0x114 from the object at track +0x50 and keep the length only when it is greater (the conditional move at line 126); lines 119 to 148 store the note. The track is class #8661, whose +0x50 field has the song's type, class #8538 (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 551849). The song's +0x114 is a private int (dump.cs line 543395). The .chart loader writes it in docs/audit/note-shuffle/step0/open1/chart_resolution_2164100.asm lines 310 to 319, and the MIDI loader in docs/audit/note-shuffle/step0/open1/midi_reader_2155C00.asm lines 132 to 141. The song.ini reader keeps sustain_cutoff_threshold at +0x1C of its own settings object (`code/6142/ini_song_reader_1EFC60.md` line 8), and that value is the loaders' +0x24: `code/6142/songentry_load_35C110.asm` line 157 reads +0x1C and line 170 passes it, and `code/6142/chart_settings_ctor_20E73E0.asm` lines 26 and 27 store it at +0x24 (read 2026-12-16, session 7da1a307). So with no such key, whose default is -1, the .chart cutoff is 0 and the .mid cutoff is the resolution divided by 3, plus 1.
Game code (6142): the N handler, RVA `0x213D620`, and the two loaders, RVAs 0x2164100 and `0x2155C00`, the listings above.
Hydra: no owner: Hydra's drum chart keeps no note length this feeds.
Ruling: none found.
Found: 2026-10-30, session b02ab3e6 (the reference build); the song field read 2026-11-08, session 77057df2.

### NL-99 In build 1.0, a drum note keeps its length from a .chart in full, and from a .mid only above int(resolution / 3) ticks

Rule: 1.0's play-note builder gives each note the length its chart note carries. From a .chart it keeps the length in full. From a .mid it keeps it only when the length in ticks is above int(resolution / 3), and otherwise the note has no length. The .mid reader takes a note's length as its note-off tick less its note-on tick; the .chart reader takes the N line's length. Drum notes go through the same builder as every other part, so a drum note can have a length. That length decides whether a chord's last note carries the sustain-extension mark, which the Star Power phrase strip reads (SP-57 on docs/clone-hero/05-star-power.md).
Label: Proven in the game's code
Evidence: `code/4045/missed_note.cs` line 501 (the cutoff, the resolution as an int divided by 3), lines 504 to 506 (a .chart note keeps its length; a .mid note only above the cutoff), line 508 (the play note is built with that length), line 510 (the .mid length, note-off less note-on) and line 512 (the .mid note is stored with it), and line 514 (the .chart length). The same lines in the ilspycmd output `code/4045/disco_flip.md` names: 57397, 57415 to 57417 and 57473 (the builder), 98772 and 98884 (the .mid reader) and 45037 to 45066 (the .chart reader). Not run in the game.
Game code (4045): the play-note builder, decompile lines 57390 to 57480; the .mid and .chart readers, lines 98768 to 98884 and 45037 to 45066.
Hydra: no owner: `ChordNote` (src/core/model.h) holds a colour, a dynamic and a cymbal type and no length, so no drum note in Hydra has one.
Ruling: none needed: Hydra models no note length on drums.
Found: 2026-12-19, session e6604113.

## Flams

### NL-37 A flam copies a single-pad chord's note one pad up

Rule: a .mid flam marker (pitch 109) on a chord with exactly one pad (a kick may be with it) adds a copy one pad up, right after it, and the copy counts toward the shuffle seed; for green, Hydra keeps green and copies blue, while the game moves the source to blue and copies green, which gives the same pair.
Label: Proven in the game's code
Evidence: the flam step is read in full in docs/audit/note-shuffle/step0/open2/drum_pretransforms_20ef450_20eff60_20f0320_20f1420_20f16e0_20efee0.asm. Line 29 loads the mask 0xFFFE, which leaves the kick bit out. Lines 61 to 70 count the chord's other pads and skip the chord when there are two or more. Lines 77 and 78 go on only when the note's flag word at +0x7C holds 0x20000, which is DrumsFlam (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 548214). Lines 104 to 157 pick the pads from the lane mask at +0x80: red gives a yellow copy, yellow a blue copy, blue a green copy, and the cymbals step up the same way. For green the source moves down to blue and the copy gets green: lines 111 to 122 do it for the green cymbal (0x80 becomes 0x40, the copy 0x80), and lines 124 to 133 with 154 to 156 for the green tom (0x10 becomes 8, the copy 0x10). Lines 175 to 180 insert the copy into the note list at the source's index plus 1, so it comes right after the source. The pads match FINDINGS.md line 21. That the copy counts toward the shuffle seed follows from the seed reading the note list (NL-40).
Game code (6142): the flam step, RVA `0x20EF450`, the listing above. The address 0x20F0320 in the same listing is not the flam: it is the type rewrite in NL-73.
Hydra: `Chord::apply_flam_conversion` in src/core/model.cpp lines 282 to 293; `kFlamMarkerPitch` in src/parse/song.cpp line 1136.
Ruling: none found.
Found: 2026-10-09, session 30beeb6e; the flam step read in full 2026-11-08, session 77057df2 (docs-gaps search).

### NL-38 What a flam copy does with a cymbal flag or a ghost or accent mark

Rule: both the game and Hydra copy the source note whole, so the copy keeps the source's cymbal state and its ghost or accent mark. A green cymbal flam gives a blue cymbal and a green cymbal in both.
Label: Proven in the game's code
Evidence: in docs/audit/note-shuffle/step0/open2/drum_pretransforms_20ef450_20eff60_20f0320_20f1420_20f16e0_20efee0.asm, line 85 ORs 3 into the source's flag word at +0x7C, and then line 97 builds the copy by calling 0x214BE70 with the source note. That call's listing, docs/audit/note-shuffle/step0/open1-refute/gamenote_clone_214BE70.asm, copies the lane mask at +0x80 (lines 18 and 19) and the whole flag word at +0x7C (lines 20 and 21). The ghost and accent bits live in that word (DrumsGhostHit 0x40000 and DrumsAccentHit 0x80000, dump.cs lines 548215 and 548216, cleared from +0x7C by NL-62's listing). The flam step then sets only the lane mask (NL-37), and a cymbal is a lane-mask bit (NL-50), so the green cymbal pair is blue cymbal plus green cymbal.
Game code (6142): the flam step, RVA `0x20EF450`, and the note copy, RVA 0x214BE70, the listings above.
Hydra: `Chord::apply_flam_conversion` in src/core/model.cpp lines 282 to 293.
Ruling: none needed: same rule.
Found: 2026-10-30, session b02ab3e6 (the reference build); the copy read 2026-11-08, session 77057df2 (docs-gaps search).

### NL-39 Whether the game can flam a .chart note

Rule: Hydra never flams a .chart, which has no flam marker; the game's flam step runs on the builder's note list for any format, and where its trigger flag comes from in a .chart is unread.
Label: Unknown
Evidence: the step is called for any format (docs/audit/note-shuffle/step0/open34/builder_20d2ea0.asm lines 228 to 230). Half of the .chart side is read. The .chart modifier decoder, `code/6142/chart_modifier_decode_213D160.asm`, handles only N 5 and 6 (lines 68 to 77), N 34 to 44 through a jump table (lines 13 to 51) and N 66 to 68 (lines 52 to 67); every other value gets kind 0 at line 78. None of its kinds is a flam, so no .chart N number sets the flam flag through it. The marker route is now closed in the game's code. `0x215E280` sets the chart flag 256 (Flam) only from a kind-8 marker: it applies the track's markers (`code/6142/note_flags_from_markers_215E280.asm` lines 21 to 45) and then runs the flag pass 0x214CEE0, which sets 256 only for kind 8 (docs/audit/note-shuffle/step0/open2/f214cee0.asm lines 40, 41 and 60). The .chart N handler's own note flags are 0, 16 or 8, never 256 (`code/6142/chart_n_handler_213D620.asm` lines 63, 85, 99 and 106). Every method that makes or adds a marker is .mid code or the .chart N handler, Five marker methods have no direct caller: 0x20E6F00, 0x20E71A0, 0x215BB20, 0x215CC80 and 0x215E420 (`code/6142/marker_make_from_event_20E6F00.asm`, `code/6142/marker_copy_to_difficulties_20E71A0.asm`, `code/6142/marker_add_215BB20.asm`, `code/6142/marker_add_215CC80.asm` and `code/6142/marker_add_215E420.asm`). None has a route in: no vtable slot in dump.cs, no metadata entry in script.json, no string literal with its name, and its one pointer sits in the runtime's method table. Searched: byte scans of the DLL for calls, jumps, RIP-relative loads and 8-byte pointers to those methods, to the marker constructor 0x213E320, to the marker dictionary's add 0x2160210 and to the marker list's Add (direct callers only, byte scan of il2cpp and .text). The NL-39 sections of docs/audit/2026-11-08-clone-hero-unknowns/W3.md keep the caller lists. The copy step is now read. The note-list builder calls the getter 0x214CDB0 (`code/6142/note_build_20D4BE0.asm` line 136), which reads bit 8 (Flam, 256) of the chart note's +0x24 word (docs/audit/note-shuffle/step0/open2/getters.asm lines 49 to 53), and sets bit 0x11 (0x20000, DrumsFlam) of the playable note's flags at line 138. So the flam step fires on chart flag 256 and nothing else, in any format. The .mid reader's note flags start from 0 (`code/6142/mid_drum_reader_2155050.asm` lines 110 and 324) and on the way to the note add take only 8, 0x10, 0x20 and the dynamics bits 9 and 10, never 256 (lines 322 to 349). Still not read, so the block stays Unknown: every other writer of chart flag 256 in the chart note's +0x24 word, such as other callers of the note-add routines that pass a flags argument.
Game code (6142): the decoder, RVA `0x213D160`, the listing above; the flam step `0x20EF450`; the marker step `0x215E280` and its flag pass 0x214CEE0; the builder's copy step in `0x20D4BE0`.
Hydra: `emit_chord_timestamp` in src/parse/song.cpp line 526 flams only on the .mid path: the .mid parser passes `flag_flam_` (line 1213) and the .chart parser passes false (line 2010).
Ruling: none found.
Found: 2026-10-30, session b02ab3e6 (the reference build); the decoder cited 2026-11-08, session 77057df2 (docs-gaps search); the marker route traced 2026-11-08, session 77057df2; the builder's copy step read 2026-11-26, session 246b2b4c (the open-blocks code read).

## Note Shuffle

The algorithm and its tests are written up in docs/audit/note-shuffle/step0/FINDINGS.md; the rows below state each rule once with its listing.

### NL-40 The shuffle's seed is the first four notes' lane masks times their ticks

Rule: the seed is the sum, over the first min(4, count) notes of the track's note list, of lane mask times tick, wrapping at 64 bits; kicks count and no lane is filtered. The generator starts with s0 = seed shifted left 3 and s1 = seed shifted right 3.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 46 to 99: the count cap of 4 at lines 61 to 76 and 87 to 89, the multiply at lines 84 and 85, the two shifts at lines 96 to 99.
Game code (6142): RVA `0x20F0C30`, the listing above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 134 to 137; the `LaneGenerator` constructor line 67.
Ruling: none needed: same rule.
Found: 2026-10-09, session 6c19d0ef.

### NL-41 Each lane is drawn with one xorshift128+ step

Rule: one xorshift128+ step gives s0 + s1; its low 31 bits are scaled by 2^-31 times (N - 1), cut to an integer, plus 1, and that index picks the pad bit. Hydra's integer form (r times (N - 1)) shifted right 31 gives the same index, because the product stays below 2^34 and is exact in a double.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/lanedraw_20f0b30.asm lines 12 to 52 (the shifts 23, 17 and 26, the 31-bit mask at line 31, the constant at line 10, the increment and shift at lines 49 to 51). The integer equivalence is reasoning, not a test.
Game code (6142): RVA `0x20F0B30`, the listing above.
Hydra: `LaneGenerator::next_lane_index` in src/parse/note_shuffle.cpp lines 69 to 78.
Ruling: none needed: same rule.
Found: 2026-10-09, session 6c19d0ef.

### NL-42 Which pads the shuffle draws from

Rule: the shuffle draws from pads 1 to 7 (N = 8) for instrument 9 and from pads 1 to 4 (N = 5) for instrument 6, and never draws the kick. Instrument 9 is Pro Drums and 6 is plain Drums (NL-43).
Label: Proven in the game's code
Evidence: the two jump tables that pick a target by instrument (at 0x20F11CC and 0x20F1208) show only as raw bytes in docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 350 and 351. The committed script `docs/audit/note-shuffle/step0/open34-refute/jumptables.py` (removed; `git show 24e2e2541:docs/audit/note-shuffle/step0/open34-refute/jumptables.py`) reads both tables from the game's DLL; its output is kept as docs/audit/2026-11-08-clone-hero-unknowns/W5-jumptables-output.txt, whose header gives the exact command. Lines 12 and 15 of that output send instrument 6 to 0x20F0E2E and instrument 9 to 0x20F0E48. In the listing, 0x20F0E2E sets 4 and adds 1, so N = 5 (lines 117 to 119), and 0x20F0E48 sets 7 and adds 1, so N = 8 (lines 125 to 127). The draw scales a random fraction by N - 1, truncates and adds 1 (docs/audit/note-shuffle/step0/open34/lanedraw_20f0b30.asm lines 42 to 49), so the drawn index runs from 1 to N - 1 and never gives index 0, the kick. Pro Drums matches the filmed runs; plain Drums was never filmed. Hydra's test "Note Shuffle: with Pro Drums off only red and the three toms are drawn" in tests/test_note_shuffle.cpp checks Hydra's own draw with Pro Drums off, not the game's.
Game code (6142): RVA `0x20F0C30` with the draw `0x20F0B30`; the jump tables at 0x20F11CC and 0x20F1208, decoded by the script above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 131 and 132.
Ruling: none found.
Found: 2026-10-09, session 30beeb6e; the decoder script cited 2026-11-08, session 77057df2 (docs-gaps search); its output kept 2026-11-08, session 77057df2.

### NL-43 The shuffle runs last among the drum steps, only with Note Shuffle on

Rule: the shuffle runs only when modifier bit 0x40 is set, after the flam step, the 2x-kick removal (when bit 2 is clear), the cymbal fold or Pro step, and the dynamics clear; so each drum setting gets its own shuffled chart.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/builder_20d2ea0.asm lines 153 to 162 (instruments 6 and 9 take the drum path) and 228 to 259 (the step calls in order, then the 0x40 test and the call at 0x20D3315). The names of the steps before the shuffle come from docs/audit/note-shuffle/step0/open2/README.md lines 9 and 24 (2026-10-09). The disco flip runs before the shuffle on Pro Drums, because it is the Pro step (NL-22). The shuffle is also called for instruments other than drums: in docs/audit/note-shuffle/scout-flag/build_20d2ea0.asm, lines 153 to 156 send instruments 6 and 9 to the drum path, and for any other instrument lines 157 to 162 call the shuffle at 0x20D31B1 when bit 0x40 is set. docs/audit/note-shuffle/step0/open34/callers.txt lines 5 and 6 list both call sites, 0x20D31B1 and 0x20D3315. What the shuffle does to a non-drum chart was not read.
Game code (6142): builder RVA `0x20D2EA0`, the listing above.
Hydra: `apply_shuffle_switch` in src/parse/song.cpp lines 1994 to 1998 and `finish_loaded_song` lines 2006 to 2011, after `emit_chord_timestamp` and `Chord::apply_2x_bass`.
Ruling: D104 item 3 (record text): "Pro Drums off gets its own row too."
Found: 2026-10-09, session 6c19d0ef; the non-drum call added 2026-11-08, session 77057df2 (docs-gaps search).

### NL-44 Kicks never move and are skipped by the draw

Rule: a note whose mask holds the kick bit loops straight to the next note; the shuffle writes no kick.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 141 to 149 (the excluded bit) and 181 to 185 (the skip).
Game code (6142): RVA `0x20F0C30`, the listing above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 145 and 185.
Ruling: none needed: same rule.
Found: 2026-10-09, session 6c19d0ef.

### NL-45 A drawn pad is blocked when its colour is already used

Rule: a drawn pad is redrawn when its colour, as tom or cymbal, is already used: for the first note of a chord by the previous chord's output, for later notes by the earlier notes of the same chord.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 298 to 311 build the blocked mask from the used colours and test the drawn bit. The reset of that mask at each new chord (lines 270 to 279 and 312 to 316) was read but not traced variable by variable, so the "previous chord's output" half is unchecked.
Game code (6142): RVA `0x20F0C30`, lines 270 to 316.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 161 and 170 to 177.
Ruling: none needed: same rule.
Found: 2026-10-09, session 30beeb6e.

### NL-46 A chord that repeats the pattern two chords back copies its pads

Rule: when a chord's pad pattern equals the pattern two chords back, its first note copies the pad of the same rank in that chord's output; a later note in the chord compares with the chord one back.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 209 to 284 (the same-tick test, the two pattern slots, the rank search through two bit helpers, the slot rotation). The helper bodies are in docs/audit/note-shuffle/scout-flag/helpers.asm. The chord's pattern comes from 0x214BCD0 (called at line 215), which ORs the +0x80 lane mask of every note in the chord (helpers.asm line 73). The rank search calls `0x20FC610` (line 242), which saves the mask and clears its lowest set bit (helpers.asm lines 85 to 94), and then `0x20FC5F0` (line 247), which returns the old mask XOR the new one, that is the bit just cleared (helpers.asm lines 97 to 99). So the set bits are walked lowest first. A probe that drops the rule matches 5 of 22 filmed ticks (card 2026-10-09-cfb6f1fa).
Game code (6142): RVA `0x20F0C30`; helpers `0x20FC610` and `0x20FC5F0`, and the pattern helper 0x214BCD0, the listings above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 154 to 159 and 173 to 176.
Ruling: none needed: same rule.
Found: 2026-10-09, session 30beeb6e; the helper bodies read 2026-11-08, session 77057df2 (docs-gaps search).

### NL-47 The redraw loop has no cap, so two cases freeze the game

Rule: the redraw loop repeats until the drawn pad is free, with no counter, timer or fallback. So a four-colour chord followed by a chord whose first note has no copy loops forever, and so does a zero generator state (the first four notes all on tick 0), which draws red every time.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 285 to 315 (the loop and its only exits) and docs/audit/note-shuffle/step0/open34/lanedraw_20f0b30.asm lines 12 to 52 (a zero state stays zero and gives index 1). The 2026-10-09 runs C1 and D1 hung as the song loaded (FINDINGS.md line 57; video group 4.mp4, not viewed in the reference build).
Game code (6142): RVAs `0x20F0C30` and `0x20F0B30`, the listings above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 162 and 163 return the freeze, shown as `ErrorKind::NoteShuffleFreezes`; `LaneGenerator::state_is_zero` line 81.
Ruling: D104 item 5 (record text): "A chart the game can't shuffle gets no path."
Found: 2026-10-09, session 30beeb6e.

### NL-48 From any non-zero state the redraw loop ends

Rule: the generator reaches every pad from any non-zero state, so the loop ends whenever a pad is free.
Label: Proven in the game's code
Evidence: `docs/audit/note-shuffle/probes/reach/reach_check.py` (removed; `git show 24e2e2541:docs/audit/note-shuffle/probes/reach/reach_check.py`) steps the generator as the game does (its lines 10 to 14). The game's step is docs/audit/note-shuffle/step0/open34/lanedraw_20f0b30.asm lines 17 to 31: lines 21 and 22 make x = s0 ^ (s0 << 23), lines 20 and 23 to 26 make the new state x ^ s1 ^ (x >> 17) ^ (s1 >> 26), and lines 27 to 29 shift the pair. The script's output is kept as docs/audit/2026-11-08-clone-hero-unknowns/W5-reach_check-output.txt. Part 1 there (lines 4 to 14) shows the step's matrix to the power 2^128 - 1 is the identity and no power below it at the nine prime factors is, so every non-zero state lies on one cycle: from any non-zero state the generator walks every non-zero state, and so reaches every pad. Part 2 (lines 15 and 16) is a sample, not a proof: over 700,068 seeds every pad came up within 94 draws with Pro Drums and 49 on plain Drums. The game's draw clears bit 31 of the sum with a 32-bit instruction, which also clears the upper half (line 31), so it uses the low 31 bits, as part 2 and Hydra do.
Game code (6142): RVA `0x20F0B30`, the listing above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 164 to 168 redraw with no counter.
Ruling: none found.
Found: 2026-10-09, session 30beeb6e; the script read 2026-11-08, session 77057df2 (docs-gaps search); its output kept 2026-11-08, session 77057df2.

### NL-49 The shuffle writes only the lane mask, so marks stay with the note

Rule: the only store into a note is its lane mask; the Star Power, solo, accent and ghost flags stay put, so a moved note keeps its mark.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm line 317 is the only store through the note pointer in the whole listing.
Game code (6142): RVA `0x20F0C30`, line 317.
Hydra: `moved_to` in src/parse/note_shuffle.cpp lines 41 to 55.
Ruling: none needed: same rule.
Found: 2026-10-09, session 6c19d0ef.

### NL-50 The drum lane bits of a play note

Rule: the lane mask bits are kick 0x1, red 0x2, yellow tom 0x4, blue tom 0x8, green tom 0x10, yellow cymbal 0x20, blue cymbal 0x40 and green cymbal 0x80.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open2/f20d36a0_lanemap.asm lines 45 to 76 load the eight values in note-type order; the type-to-case mapping at lines 10 and 35 was not traced.
Game code (6142): RVA `0x20D36A0`, the listing above.
Hydra: `lane_bit` in src/parse/note_shuffle.cpp lines 26 to 35.
Ruling: none needed: same rule.
Found: 2026-10-09, session 6c19d0ef.

### NL-51 The star base is taken after the shuffle

Rule: the star cutoffs are computed from the shuffled lane masks, so they count the cymbals the shuffle creates.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/starbase_20f4680.asm line 105 reads the lane mask; engine_ctor_20f79e0.asm line 196 calls it, and baseplayer_208870.asm lines 55 and 103 call the builder before the engine. "Only direct caller" rests on a 2026-10-09 scan not re-run. That scan's output is docs/audit/note-shuffle/step0/open34/callers.txt: lines 1 to 4 list four callers of the builder `0x20D2EA0` (in `0x208870`, in 0x235AD0, and in two generic constructors at 0xFEBB30 and 0xFEBCB0), and line 8 lists one caller of the star base, in the engine constructor `0x20F79E0`. The cymbal bonus inside the star base is page 6's.
Game code (6142): RVAs `0x20F4680`, `0x20F79E0` and `0x208870`, the listings above.
Hydra: `finish_loaded_song` in src/parse/song.cpp line 2007; `Path::chart_base_score` in src/core/model.h line 878.
Ruling: none needed: same rule.
Found: 2026-10-09, session 30beeb6e; the builder's four callers added 2026-11-08, session 77057df2 (docs-gaps search).

### NL-52 The filmed Note Shuffle runs of 2026-10-09

Rule: songs A1 (.chart, 192 ticks per beat) and A2 (.mid, 960) showed their own resolution's row; songs C2 and D2 played and matched; song E scored 19,925 with 5 stars on 106 notes.
Label: Unknown
Evidence: not checked: the videos C:\Users\Patrick\Videos\group 3.mp4 and group 4.mp4 exist but were read only through FINDINGS.md lines 55 to 57. No Hydra test pins these runs' predicted rows: tests/test_note_shuffle.cpp checks the shuffle's rules on every corpus chart and on the game-test songs, and checks the 2026-10-08 video's chords (NL-71). Looked at again on 2026-11-26: the game's code cannot stand in for these filmed results. Hydra's prediction for song E, a full combo of 19,925, is in docs/audit/note-shuffle/game-tests/README.md line 181, and the run's result is still only prose at docs/audit/note-shuffle/step0/FINDINGS.md line 55. A reading of the two videos into a committed result file, or a new run of songs A1, A2, C2, D2 and E with its result file kept, would settle it.
Game code (6142): not found: live runs, not code.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp.
Ruling: none found.
Found: 2026-10-09, session 30beeb6e; looked at again 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-85 In build 1.0, the shuffle's seed is the sum of the chart file's MD5 text

Rule: 1.0 adds up the character codes of the song's checksum, the MD5 of the chart file written as 32 upper-case hex digits, and seeds Unity's random generator with the sum. So the seed is the same for every difficulty and for Drums and Pro Drums, and any change to the file's bytes changes it, even one that moves no note. 1.1 seeds its own generator from the first four notes instead (NL-40), so one chart shuffles differently in the two builds.
Label: Proven in the game's code
Evidence: `code/4045/note_shuffle.cs` lines 118 to 123 (the sum) and line 129 (`UnityEngine.Random.InitState` with it); lines 311 to 321 (the text is `checksum.ToString()`); lines 331 to 349 (a chart read from a file must hash to the stored checksum, or the song needs a rescan). `code/4045/song_hash.cs` lines 31 to 35 (the hash is MD5) and lines 16 to 29 with 37 to 49 (two hex digits per byte, high half first, letters upper case). An encrypted song skips the hash test (`note_shuffle.cs` lines 327 to 330); its checksum is the 16 bytes its metadata stores (NL-93). `code/4045/note_shuffle.md` and `code/4045/song_hash.md` say how the lines were made.
Game code (4045): `ChartModifiers.Shuffle`, `code/4045/note_shuffle.cs` lines 116 to 209; `SongEntry.checksum`, lines 306 to 321; `SongHash.ToString` and `SongHash.ComputeHash`, `code/4045/song_hash.cs` lines 16 to 35.
Hydra: under the `1.0 rules` setting (`FillDeadlineRule::Ch10`), `apply_shuffle_switch` in src/parse/song.cpp (line 2825) runs `apply_ch10_note_shuffle` (line 2729), which calls `apply_note_shuffle_ch10` in src/parse/note_shuffle_ch10.cpp (line 94). That seeds its generator with `ch10_shuffle_seed` (lines 79 to 92), the sum of the checksum's 32 characters in upper case. The checksum is the chart's id from `hash_chart_file` (src/app/analysis.cpp line 285), passed to the loader at analysis.cpp line 680, and `require_chart_id_for_shuffle` (song.cpp line 2846) refuses a shuffled load under the setting without one. With the setting off, `apply_shuffle_switch` runs 1.1's `apply_note_shuffle` (src/parse/note_shuffle.cpp line 107), seeded from the first four notes.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-18, session e6604113.

### NL-86 In build 1.0, each pad is one Unity Random.Range draw over seven or four pads

Rule: a note draws `1 << Random.Range(0, 7)` on Pro Drums and `1 << Random.Range(0, 4)` on Drums, over 1.0's lane bits: red 0x1, the toms 0x2 to 0x8 and the cymbals 0x10 to 0x40. So Pro Drums draws red, a tom or a cymbal, and Drums red or a tom: the same pads as 1.1 (NL-42), from a different generator. A note holding a kick or 2x-kick bit (0x180) is skipped and never moves, as in 1.1 (NL-44).
Label: Proven in the game's code
Evidence: `code/4045/note_shuffle.cs` lines 148 to 153 (the range is 7 on Pro Drums, 4 on Drums), lines 217 to 233 (the draw: as many distinct bits as the note had, counted at line 163, each `1 << Random.Range(0, range)`), line 156 with lines 87 to 108 (the skip mask is 384 for drums) and lines 159 to 162 (the skip). The lane bits are `code/4045/disco_flip.cs` lines 107 to 120. That `Random.Range(int, int)` never returns its upper bound is read in the engine's code: it returns the generator's new number modulo the range (NL-90).
Game code (4045): `ChartModifiers.Shuffle`, `ChartModifiers.DrawPads` and `ChartModifiers.ShuffleSkipMask`, `code/4045/note_shuffle.cs` lines 87 to 108 and 116 to 233.
Hydra: under the `1.0 rules` setting, `draw_pads` in src/parse/note_shuffle_ch10.cpp (line 42) draws each pad with `UnityRandom::range` over seven pads on Pro Drums and four on Drums (`range`, line 98), and the walk skips a kick (line 131). With the setting off, 1.1's generator draws (`LaneGenerator::next_lane_index` in src/parse/note_shuffle.cpp line 55).
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-18, session e6604113.

### NL-87 In build 1.0, the colour block and the two-back copy are 1.1's rules

Rule: on Drums and Pro Drums a drawn pad is drawn again while its colour is used, a tom and a cymbal counting as one colour: for a chord's first note by the previous chord's pads, for a later note by the pads already drawn in its chord. A chord whose pad pattern equals the one two chords back does not draw: its first note takes the pad of the same rank, lowest bit first, from that chord's result, and a later note in the chord compares with the chord one back. These are NL-45 and NL-46, with one difference: 1.0 reads a later note's pattern again from its chord's notes as they stand, where 1.1 keeps the pattern read at the chord's first note (NL-94). The 1.0 code shows plainly the "previous chord's pads" half that NL-45 leaves unchecked for 1.1, but it is not proof of 1.1.
Label: Proven in the game's code
Evidence: `code/4045/note_shuffle.cs` lines 182 to 186 (the redraw test against `num6`), lines 235 to 239 with 110 to 114 and 211 to 215 (the colour mask folds cymbals onto toms, then sets both pads of each colour), lines 188 to 201 (`num6` takes a new chord's pad only after that pad is drawn), line 165 with lines 291 to 304 (the pattern is the chord's lane mask without kicks), lines 166 to 179 with 241 to 258 and 260 to 273 (the copy: the note's rank in the pattern, then the bit of that rank in `num2`) and lines 196 to 199 (on each new tick `num2` and `num4` move to the previous chord).
Game code (4045): `ChartModifiers.Shuffle` and `ChartModifiers.ColourMask`, `code/4045/note_shuffle.cs` lines 116 to 239; `BitMath.NthSetBit`, lines 260 to 273; `Chord.LaneMask`, lines 291 to 304.
Hydra: the same rules in both shuffles. Under the `1.0 rules` setting, `apply_note_shuffle_ch10` in src/parse/note_shuffle_ch10.cpp lines 139 to 166 (the copy at lines 140 to 146, the redraw at lines 151 to 156, the chord-to-chord step at lines 159 to 166), with 1.0's pattern (NL-94). With the setting off, `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 139 to 163, with 1.1's pattern.
Ruling: none needed: same rule, except NL-94's difference, which that block's ruling covers.
Found: 2026-12-18, session e6604113.

### NL-88 In build 1.0, the redraw loop has no cap, and a chord on tick 0 is never a copy source

Rule: the loop draws until the pad is free, with no counter and no other exit, so 1.0 hangs on a chord that uses all four colours followed by a chord whose first note has no copy, as 1.1 does (NL-47). The last-tick slot starts at 0, so a first chord on tick 0 is taken as the rest of a chord already started: its pattern is never stored, and no later chord copies from it. 1.1's other hang, a zero seed when the first four notes sit on tick 0, cannot come from 1.0's seed, a sum of 32 character codes each at least 48. Unity's generator walks every non-zero state before it repeats (NL-92), so from 1.0's seed the redraw loop always ends while some pad is free: the four-colour hang is 1.0's only one.
Label: Proven in the game's code
Evidence: `code/4045/note_shuffle.cs` lines 182 to 186 (the loop and its one exit), line 127 (the last tick starts at 0), lines 188 to 201 (a note on the last tick only adds to `num6`) and line 207 (the last tick moves on). The tick-0 case was read, not run. 1.1 does the same (NL-72), and so does Hydra's loop (its last tick also starts at 0).
Game code (4045): `ChartModifiers.Shuffle`, `code/4045/note_shuffle.cs` lines 116 to 209.
Hydra: under the `1.0 rules` setting, `apply_note_shuffle_ch10` in src/parse/note_shuffle_ch10.cpp returns `NoteShuffleResult::GameFreezes` only for the four-colour hang, when fewer pads are free than the note needs (line 153), and its last tick starts at 0 (line 128). Its seed is the checksum's sum (NL-85), so it has no zero-seed hang. With the setting off, `apply_note_shuffle` in src/parse/note_shuffle.cpp returns `GameFreezes` for 1.1's two hangs (lines 148 and 149). Either way `apply_shuffle_switch` (src/parse/song.cpp line 2825) turns it into the `NoteShuffleFreezes` error.
Ruling: D104 item 5 (record text): "A chart the game can't shuffle gets no path." The 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior.") covers the zero-seed hang under the 1.0 setting, which Hydra follows.
Found: 2026-12-18, session e6604113.

### NL-89 In build 1.0, the shuffle runs at the same point in the drum build

Rule: 1.0 shuffles only with modifier bit 0x40, after the flam step, the 2x-kick removal (when bit 2 is clear), and the cymbal fold and ghost and accent clear on Drums or the disco swap on Pro Drums. Mirror, All HOPOs, All Taps and All Strums run after it. A part that is not drums calls the same shuffle. That is 1.1's order (NL-43, NL-68).
Label: Proven in the game's code
Evidence: `code/4045/note_shuffle.cs` line 20 (the drums branch), line 23 (the flam step), lines 25 to 28 (the 2x-kick removal, which drops every note whose lane is 256), lines 33 to 41 (the fold and clear, or the disco swap, read in `code/4045/disco_flip.md`), lines 42 to 45 (the shuffle), lines 46 to 61 (the steps after it) and lines 73 to 76 (the call for a part that is not drums). Two more steps run before the shuffle, at line 22 (it takes the force-five-lane setting) and lines 29 to 32 (for a five-lane controller); they were not read.
Game code (4045): `TrackBuilder.BuildPlayData`, `code/4045/note_shuffle.cs` lines 1 to 76.
Hydra: `finish_loaded_song` in src/parse/song.cpp line 2862 calls `apply_shuffle_switch` on the finished chord list, after the flam step, which the readers run as they build each chord (`Chord::apply_flam_conversion`, called at song.cpp line 941).
Ruling: none needed: same rule.
Found: 2026-12-18, session e6604113.

### NL-90 In build 1.0, the shuffle's generator is Unity's xorshift128

Rule: `Random.InitState(seed)` sets four 32-bit numbers: x is the seed, and y, z and w each are the one before times 1812433253 plus 1, wrapping at 32 bits. Each `Random.Range(0, n)` steps them once: t = x ^ (x << 11), then x, y and z take y, z and w, and w becomes w ^ (w >> 19) ^ t ^ (t >> 8). It returns the new w modulo n, as unsigned numbers. The four numbers sit in one global place. Given the chart file's MD5 (NL-85), these steps give 1.0's draws exactly, as long as nothing else calls Unity's generator while the shuffle runs.
Label: Proven in the game's code
Evidence: `code/4045/unity_random.cs` lines 1 to 4 and 10 to 17 (`InitState` and `Range(int, int)` reach native code, the second through `RandomRangeInt`); `code/4045/unity_random.asm` lines 3 to 19 (the seeding), 22 to 54 (the step, the modulo at line 49 and the add at line 50) and 57 to 58 (one global state). `code/4045/unity_random.md` says how the native functions were found and how the bytes were decoded. The shuffle draws all its numbers in one loop that calls nothing else that draws (`code/4045/note_shuffle.cs` lines 116 to 233). Which thread runs the builder, and so whether another thread could draw from the same state meanwhile, was not read. One 1.0 run agrees: these steps, with NL-85's seed and NL-86 to NL-88's rules, shuffle "turkish man yelling meow at an egg" (notes.mid MD5 399260dd1470fb58b6286b035f755900, seed 1784, Expert Pro Drums) so that its long run of green toms becomes yellow tom and blue cymbal in turn, and `hydra_replay dump` scores the shuffled chart 2,800 (unshuffled 2,545). On 2026-12-19 the user reported in session e6604113 that their 1.0 run of the song with Note Shuffle on scored 2,800. The run's result file was not kept, and the script that made the shuffled chart was a scratch script, not kept. A second 1.0 run, The Hockey Theme, agrees once NL-94's pattern rule is used (NL-94 gives the run).
Game code (4045): Unity's `UnityEngine.Random.InitState` and `UnityEngine.Random.RandomRangeInt`, at 0xBC490 and 0xBCAD0 in `UnityPlayer.dll`, `code/4045/unity_random.asm`.
Hydra: `UnityRandom` in src/parse/note_shuffle_ch10.cpp: its constructor seeds the four numbers (lines 57 to 63) and `range` takes one step and returns the new w modulo the span (lines 65 to 77). `hash_chart_file` (src/app/analysis.cpp line 285) gives the MD5 of a folder chart's notes file, the bytes 1.0 hashes, as lower-case text, and `ch10_shuffle_seed` (note_shuffle_ch10.cpp line 89) sums each character in upper case, as 1.0 does (NL-85).
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-19, session e6604113.

### NL-91 In build 1.0, a chord's notes reach the shuffle in file order, not sorted

Rule: 1.0 never sorts the notes of one chord. A .mid chart's notes reach the shuffle in the order their note-on events sit in the track, and a .chart's in the order of its `N` lines. A flam's copy of the original pad goes right after the note the flam moved. 1.1 sorts a chord's notes (NL-33, NL-34). The order decides which note of a chord takes which draw, and which notes the colour block checks against, so a chart whose chords are written out of lane order can shuffle differently from a sorted reading.
Label: Proven in the game's code
Evidence: `code/4045/midi_events.cs` lines 35 to 59 (a track's events are added in the order they are read, line 57), lines 20 to 33 (the list appends and is walked in that order) and lines 61 to 97 (reading an event only adds its delta to the tick); nothing in that library sorts. `code/4045/note_order.cs` lines 1 to 5 and 45 (the .mid drum reader walks that list and appends each drum note), lines 47 to 58 (appending adds at the end, line 57), lines 60 to 96 (the .chart reader appends one note per `N` line, lines 93 and 94), lines 98 to 104 and 106 to 114 (the play-note builder keeps that order, line 112) and lines 116 to 167 (the flam step inserts its copy right after, line 165). `code/4045/note_order.md` says how the lines were made. The Turkish Man run (NL-90) does not test this rule: in session e6604113 its shuffle came out the same in each of four within-chord orders tried (file, lane order, reverse, and kick first with the pads reversed), by a scratch script not kept. The Hockey Theme run (NL-94) tests it in part: with NL-94's rule, file order gives that chart the run's 162,525, while reverse lane order and kick first with the pads reversed give 162,465. Lane order gives the same chart as file order there, so the run does not tell those two apart.
Game code (4045): `TrackBuilder.BuildPlayData`, `code/4045/note_order.cs` lines 98 to 114; the .mid and .chart readers and the flam step, lines 1 to 96 and 116 to 167; the MIDI library's event list, `code/4045/midi_events.cs` lines 1 to 97.
Hydra: under the `1.0 rules` setting the .mid and .chart readers keep each chord's notes in the order they were read, the flam's copy right after its note, in `Song::chord_file_order` (src/core/song.h line 250, filled at src/parse/song.cpp lines 935 to 950). `apply_ch10_note_shuffle` (song.cpp line 2729) hands the notes to the shuffle in that order and then empties it. With the setting off, `apply_note_shuffle` walks `Chord::note_list`, lane order, as 1.1 sorts.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-19, session e6604113.

### NL-92 In build 1.0, Unity's generator walks every non-zero state, so a draw can never get stuck

Rule: Unity's step (NL-90) is linear on its 128-bit state, and its matrix has order 2^128 - 1, so from any non-zero state it walks all 2^128 - 1 non-zero states before it repeats. So every new w, and with it every pad's number, comes up from any start, and 1.0's redraw loop ends whenever some pad is free. 1.0's seed puts a non-zero x in the state (NL-88), so it never starts at zero.
Label: Proven in the game's code
Evidence: a scratch script built the step's matrix from the step in `code/4045/unity_random.asm` lines 33 to 47 and checked it against the step on random states. Its output, kept as `code/4045/unity_period_output.txt`, shows the matrix to the power 2^128 - 1 is the identity and no power (2^128 - 1)/p is, for each of the nine prime factors p, whose product is 2^128 - 1; a second script's output in the same file shows by trial division that each is prime. The scripts were not kept, because the repo takes no Python files; `code/4045/unity_random.md` says what they did. This is the test NL-48 used for 1.1's generator.
Game code (4045): Unity's `UnityEngine.Random.RandomRangeInt`, at 0xBCAD0 in `UnityPlayer.dll`, `code/4045/unity_random.asm` lines 22 to 54.
Hydra: `apply_note_shuffle_ch10` in src/parse/note_shuffle_ch10.cpp leans on this: it stops with `GameFreezes` only when fewer pads are free than the note needs (line 153), and otherwise loops until `UnityRandom` (NL-90) gives a free pad (lines 154 to 156), with no cap.
Ruling: none needed: same rule.
Found: 2026-12-19, session e6604113.

### NL-93 In build 1.0, a .sng is the encrypted format, and its shuffle seed comes from the checksum its metadata stores

Rule: in 1.0 a song file ending in `.sng` is the game's encrypted format, opened only when it starts with version 20210228, the bytes `4b4\x01`. Its checksum is the last 16 bytes of its metadata, not a hash, and the shuffle sums that checksum's text as for any song (NL-85). The metadata fields come in the same order as the files Hydra reads as `.srb`. No 1.0 DLL holds the text `SNGPKG`, the start of the community .sng format that Hydra reads as `.sng`.
Label: Proven in the game's code
Evidence: `code/4045/encrypted_song.cs` line 4 (a `.sng` path that is not a folder is encrypted), line 13 (it is opened as the encrypted container), lines 31 to 34 (the version must be 20210228), lines 39 to 65 (eight strings, twelve difficulty bytes, four numbers and a string, then 16 checksum bytes), line 95 and lines 98 to 102 (those 16 bytes become the song's checksum). `srb_parse_metadata` in src/parse/srb.cpp lines 140 to 190 reads the same fields in the same order after the same four-byte prefix. The `SNGPKG` search was a byte search of every DLL in `C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed`. `code/4045/encrypted_song.md` says how the lines were made. Whether a 1.1 `.srb` file is byte for byte a 1.0 `.sng` was not checked.
Game code (4045): the song entry's constructor, the container's constructor and its metadata reader, `code/4045/encrypted_song.cs` lines 1 to 102.
Hydra: `song_id_read` in src/app/analysis.cpp line 252 gives a `.srb`'s stored checksum as lower-case text, and `ch10_shuffle_seed` (src/parse/note_shuffle_ch10.cpp line 89) sums it in upper case, so a `.srb` shuffles from the checksum 1.0 would sum. For a community `.sng` (`ChartKind::Sng`), a format 1.0 cannot read, `song_id_read` hashes the notes file inside it (lines 237 to 246), the MD5 1.0 would sum for that notes file unpacked into a song folder.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting. For the community `.sng` the user chose "Shuffle it as 1.0 would (Recommended)" to "With "1.0 rules" and Note Shuffle both ticked, what should Hydra show for a chart that comes in a community .sng file (70 of them sit in C:\Clone Hero\songs)? Clone Hero 1.0 cannot open that format, so it has no shuffle for it. Unpacked into a song folder, 1.0 would seed its shuffle from the MD5 (a fingerprint) of the notes file, and Hydra already reads that same fingerprint from inside the .sng." (session e6604113-f9f0-471c-9c65-de2529ec794a)
Found: 2026-12-19, session e6604113.

### NL-94 In build 1.0, a chord's pattern is read again at each of its notes, after its earlier notes have moved

Rule: before each note it shuffles, 1.0 reads that note's chord pattern afresh from the chord's notes as they stand. So for a chord's second and later notes, the notes already shuffled count with their new pads: the copy test (NL-87) compares that mixed pattern with the chord one back, and the copy's rank search walks it. 1.1 reads the pattern once, at a chord's first note, before anything in the chord moves, and keeps that value for the chord's later notes.
Label: Proven in the game's code
Evidence: 1.0: `code/4045/note_shuffle.cs` line 165 (every note reads `num10` from its chord's pattern, with nothing kept from an earlier note), lines 291 to 304 (the pattern ORs the lane masks of the chord's notes as they stand) and line 206 (each note's lane mask is rewritten in place before the next note reads the pattern). 1.1: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm lines 207 to 212 (with the flag at line 207 set, a note on the same tick as the last one takes the pattern kept at `[rsp + 0x24]`), lines 213 to 217 (any other note calls the pattern helper 0x214BCD0) and line 279 (a new chord's pattern is kept at `[rsp + 0x24]`). A 1.0 run tells the two readings apart. On 2026-12-19 in session e6604113 the user's 1.0 run of "The Hockey Theme" by Neil Peart (notes.mid MD5 0455f980356e7365130fefe3cc5e6b91, seed 1836, Expert Pro Drums with 2x kick and Note Shuffle, results screen "Clone Hero v1.0.0.4080-final", 608 of 608 notes, average multiplier 4.567x) scored 162,525. `hydra_replay dump` gives the chart shuffled with this rule, NL-90's steps and NL-91's file order a best path of 162,525 (notes 33,265, combo 96,600, solo 10,600, Star Power 22,060). With the pattern read once per chord it gives 162,465 (notes 33,250). By SC-33 the run's base score lies between 33,263 and 33,269 ((162,525 - 10,600) divided by 4.567 with the multiplier's rounding), which fits 33,265 and not 33,250: one more cymbal (SC-02). The same rule leaves Turkish Man's shuffled chart (NL-90) unchanged, byte for byte. The run is a screenshot the user sent; no result file was kept, and the shuffle script was a scratch script, not kept. A second run checks the rule note by note. The user's 1.0 run of "Devaluation" by Hail The Sun (notes.mid MD5 379f16d233f4fb734845d4117b3b623a, seed 1809, Expert Pro Drums with 2x kick and Note Shuffle, 234 of 234 notes, 59,300) is the video `C:\ytdl\2025 11 16 15 53 11 [fdY9IFt6BLs]-00.30.15.672-00.31.35.960.mkv`, which the user sent in the same session. Its score box was read at 18 streak counts. Each agrees with `hydra_replay score` of the chart shuffled with this rule, file order and the best path: equal up to streak 129, and exactly 260 lower from streak 130 on, where the chart's blue cymbal accent paid as a plain cymbal at 4x (the video goes 25,060 to 25,320 on that note; the model goes 25,060 to 25,580). With the pattern read once per chord the model gives 45,020 at streak 174, where the video shows 44,640, which is this rule's 44,900 less the same 260. Lane order gives a different chart that scores the same at every reading, so this run does not tell lane order from file order. How hard that accent was hit does not show in the video.
Game code (4045): `ChartModifiers.Shuffle`, `code/4045/note_shuffle.cs` lines 116 to 209; `Chord.LaneMask`, lines 291 to 304. Game code (6142): RVA `0x20F0C30`, the listing above.
Hydra: under the `1.0 rules` setting, `apply_note_shuffle_ch10` in src/parse/note_shuffle_ch10.cpp reads the pattern again at every note from its chord's notes as they stand (lines 135 to 137), each note's new lane written back before the next note reads it (line 167). With the setting off, `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 133 to 138 reads it only on a new tick, from the unshuffled `note_list`: 1.1's reading.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-19, session e6604113.

### NL-95 In build 1.0, the shuffle's copy has no colour test, so a chord can hold one colour twice, one pad twice, or a note with no pad

Rule: a note that copies (NL-87) takes the pad of its rank from the chord it copies, with no test against the pads its own chord already holds; only a drawn pad is checked for colour. With NL-94's pattern, read again at each note after the chord's earlier notes have moved, a chord's later note can copy a pad or a colour its chord already holds. When the chord it copies came out with fewer pads than the rank asks for, the copy gets lane 0, a note on no pad.
Label: Proven in the game's code
Evidence: `code/4045/note_shuffle.cs` lines 166 to 179 (the copy: the note's rank in the pattern, then the bit of that rank in `num2`, with no test against `num6`, the chord's pads so far), lines 182 to 186 (only the draw tests colour, against `num6`), lines 260 to 273 (the nth set bit returns 0 when the mask has too few bits) and lines 196 to 199 (which chord `num2` and `num4` hold). A scratch model of 1.0's shuffle, the one behind NL-90 and NL-94, which was not kept, gave 16 of the 72 .mid files in testdata/input such a chord on Pro Drums. Three of them: The All-American Rejects - Move Along (testdata/input/common/Summer Blast _25 Setlist/Tier 3) at tick 123960, blue tom and blue cymbal; Mayday Parade - Jamie All Over (testdata/input/common/IB24/T2) at tick 149280, green tom twice; Rush - YYZ (testdata/input/common/Summer Blast _25 Setlist/Tier 4) at tick 23760, yellow cymbal twice, then notes with no pad at ticks 24960 and 25920. These counts and ticks are that scratch model's output. A game run confirms the YYZ case. On 2026-12-19 in session e6604113 the user sent a video of their 1.0 game playing "YYZ" by Rush with the bot, Note Shuffle on (notes.mid MD5 1b1f76ed94d8e4399ae1fa8141ece3d1, seed 1896, Expert Pro Drums with 2x kick): `C:\Users\Patrick\Videos\2026-12-19 11-21-26.mp4`, where video time is about song time plus 0.51 seconds. Its score box was read 24 times between 8.4 and 16.7 seconds into the song, and every reading equals the running score of the scratch model's chart (NL-90's steps, NL-94's reading, file order), once NL-96's timing of the streak's end is taken in. Two cases on their own: the doubled yellow cymbal at tick 23760 (13.467 seconds) took the score from 7,935 to 8,455, two cymbals at 4x (2 × 65 × 4 = 520), and the highway showed the notes with no pad at ticks 24960 and 25920 (14.192 and 14.769 seconds) as uncoloured cymbals left of the red lane, off the highway, where the bot hit only the blue pad. The scan ran only 1.0's reading; whether 1.1's copy, which keeps the pattern once per chord (NL-94), can do the same was not checked, so nothing here shows the 1.1 case either way. What 1.0 does with such a chord in play is NL-96.
Game code (4045): `ChartModifiers.Shuffle`, `code/4045/note_shuffle.cs` lines 116 to 209; `BitMath.NthSetBit`, lines 260 to 273.
Hydra: under the `1.0 rules` setting, `apply_note_shuffle_ch10` in src/parse/note_shuffle_ch10.cpp copies with no colour test and gives lane 0 when the copied chord has too few pads (lines 140 to 146). `apply_ch10_note_shuffle` in src/parse/song.cpp (line 2729) places each note through `Chord::place_shuffled_note` (src/core/model.cpp lines 458 to 494), which keeps a tom and a cymbal of one colour as two pads, a second note on a pad as an odd note, and a note on no pad as an odd note on `NoteColor::NoPad` (`has_pad`, model.cpp line 125). With the setting off, `apply_note_shuffle` in src/parse/note_shuffle.cpp throws on a copy that gives no pad or a colour its chord holds (lines 143 to 145) and on two notes of one colour in a chord (lines 173 and 174), which 1.1's reading of the pattern never makes.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-19, session e6604113.

### NL-96 In build 1.0, every note of such a chord stays a note: each pad press hits one note, and no press hits a note with no pad, which pays nothing

Rule: on drums every note of a chord is its own play note, and the note total counts each one. A newly pressed pad hits one note of the chord that has that pad and is not yet hit or missed, and a press is given to one note only, so one press hits only one of two notes on one pad. A hit adds one to the streak and pays the note's pad count times 50, plus 15 on a cymbal, doubled for an accent or ghost hit at its dynamic; a note on no pad has a pad count of 0, so no press can hit it and it would pay 0. A note whose window passes unhit is missed, and a miss ends the streak. So no press can hit a note on no pad. The drums miss can still hit such a note for the player, in two cases: when it is a fill's activation note (FL-55) and Star Power can start, and when it carries the double-lane flag while a lane is open (NL-98). Then it adds one to the streak and pays 0. Otherwise it is missed and ends the streak. Whether any chart reaches either case was not checked.
Label: Proven in the game's code
Evidence: `code/4045/drum_hits.cs`, which `code/4045/drum_hits.md` maps to the decompile's lines. The chord's notes are linked by tick before the shuffle, and on drums each is DISJOINT and none SLAVE (lines 1 to 13, 15 to 33, with line 23 the drums case, and lines 53 to 57). The hit check, run from the drums Update (lines 404 and 408), gives each newly pressed pad to one note (lines 251 to 321, with the test at line 276 and the pad marked used at line 278; the newly pressed pads at lines 323 and 324). The note total skips only a note that is both DISJOINT and SLAVE, so it counts every drums note (lines 192 to 225, line 213). A hit adds one to the streak (lines 242 and 243). A note's value is set at lines 411 to 422 and paid at lines 115 to 133, the bit count of its lane at line 119, with the doubling flag set at lines 342 to 348 and 354 to 360. A passed window misses every note of its chord not yet done (lines 91 to 102), and a miss ends the streak (lines 169 to 190, then lines 135 to 167, line 154). The two cases where the miss hits the note instead are `code/4045/drum_lanes.cs` lines 93 to 97 (a note with DRUM_ACTIVATION, line 147, while Star Power can start, lines 149 to 159) and lines 104 to 110 (a note with DRUMS_LANE_DOUBLE while the open lane's pads are not 0; a note on no pad shares no bit with them, so it passes that test); `code/4045/drum_lanes.md` explains them. Both call the drums hit (`code/4045/drum_hits.cs` lines 326 to 376), which runs the base hit (line 368, adding one to the streak at lines 242 and 243) and pays the bit count of lane 0, which is 0 (line 119). A session-e6604113 scan of testdata/input for either case was reported, but no scan file was kept, so whether any test chart reaches either is not checked. Not read: how the highway draws a note on no pad or two notes on one spot, and whether a second note on a pad stays hittable in a later frame (that depends on the hit list being rebuilt each frame, lines 104 to 111, which was not traced). The user's 1.0 bot run of YYZ (NL-95) shows the rest in play. A note on no pad is drawn as an uncoloured cymbal left of the red lane, off the highway, and passes unhit. The two notes of a doubled pad are drawn on one spot, so they look like one note: at video 13.85 seconds one yellow cymbal sits on the hit line for the doubled chord at tick 23760. Both notes of a doubled pad paid: that chord paid 520, two cymbals at 4x. That is the bot, so it does not show what one human press does. The streak ends after the chord's other note is paid, not before: at tick 24960 the score went from 8,655 to 9,375, the green cymbal and red before it (460) plus the blue cymbal at 4x (260), and the next chord, a green cymbal and a yellow tom, paid 115, at 1x. That order fits lines 91 to 102, where the miss comes only when the window passes.
Game code (4045): `TrackBuilder.BuildPlayNotes`, `BasePlayer.CheckWindow`, `BasePlayer.AddNoteScore`, `BasePlayer.EndStreak`, `BasePlayer.MissNote`, `BasePlayer.BuildStats`, `BasePlayer.HitNote`, `DrumsPlayer.CheckHits`, `DrumsPlayer.HitNote`, `DrumsPlayer.Update` and `DrumsPlayer.AddNoteScore`, `code/4045/drum_hits.cs` lines 1 to 422; `DrumsPlayer.MissNote`, `Chord.IsActivation` and `BasePlayer.CanStartStarPower`, `code/4045/drum_lanes.cs` lines 91 to 119, 147 and 149 to 159.
Hydra: under the `1.0 rules` setting every note of such a chord stays a note (`Chord::place_shuffled_note`, NL-95). `category_scores` in src/core/scoring.cpp (line 143) pays a note on no pad nothing and leaves it out of the streak's count (`hit_count`, line 62, and lines 165 to 175), and gives the chord a streak of 0 after its other notes are paid (lines 221 to 227). Each hit is judged at its chart time. A solo holding such a note pays 1.0's bonus from its notes hit and its size (`missed_solo_bonus`, lines 101 to 108). A note on no pad shares a pad with no note, so the press-order checks never pair it (`same_pad` in src/core/pad_order.cpp line 13). The two cases where 1.0's miss hits such a note for the player are not modelled: `require_no_pad_notes_modelled` in src/parse/song.cpp (line 2800) stops the load with the `NoPadNoteUnmodelled` error for a fill whose last chord holds only notes on no pad and for a note on no pad inside a double lane. No chart in testdata/input reaches either.
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). Hydra follows it under the `1.0 rules` setting, except for the two cases above. The user chose "Model them as 1.0 does (Recommended)" to the question on these chords in session e6604113-f9f0-471c-9c65-de2529ec794a, and on when a hit is judged said "just count everything at chart time" (session e6604113-f9f0-471c-9c65-de2529ec794a).
Found: 2026-12-19, session e6604113.

### NL-97 In build 1.0, a flammed blue tom becomes a yellow tom plus a green tom

Rule: 1.0's flam step turns a flammed blue tom into a yellow tom and adds a green tom copy. 1.1 keeps the blue tom and adds a green tom (NL-37). Every other flammed pad gives the same pair in both builds: red adds a yellow tom, yellow tom adds a blue tom, green tom moves to blue and adds a green tom, yellow cymbal adds a blue cymbal, blue cymbal adds a green cymbal, and green cymbal moves to blue and adds a green cymbal. The step runs on every .mid drum chart, with or without Note Shuffle or any other modifier, and before the shuffle (NL-89).
Label: Proven in the game's code
Evidence: 1.0: `code/4045/note_order.cs` lines 116 to 167 (the flam step), with its guard at line 122 (a flammed note with no kick bit that is alone on its tick, or one of at most two notes with a kick) and the switch at lines 134 to 162 over 1.0's lane bits (NL-86): red 1 gives a copy 2 (lines 136 to 138), yellow tom 2 a copy 4 (lines 139 to 141), blue tom 4 turns the source into 2 with a copy 8 (lines 142 to 145), green tom 8 turns the source into 4 with a copy 8 (lines 146 to 149), yellow cymbal 16 a copy 32 (lines 150 to 152), blue cymbal 32 a copy 64 (lines 153 to 155), green cymbal 64 turns the source into 32 with a copy 64 (lines 156 to 159). `code/4045/note_order.md` maps the lines. 1.1: docs/audit/note-shuffle/step0/open2/drum_pretransforms_20ef450_20eff60_20f0320_20f1420_20f16e0_20efee0.asm, where 1.1's lane bits are one higher (red 2, yellow 4, blue 8, green 0x10, cymbals 0x20 to 0x80) and r14 is 0x80, r15 0x40 and r12 8 (lines 30 to 32). Red 2 gives a copy 4 (lines 140 to 145), yellow tom 4 a copy 8 (lines 146 to 151), blue tom 8 a copy 0x10 with the source kept (lines 152 to 156), green tom 0x10 moves the source to 8 and copies 0x10 (lines 124 to 133 and 154 to 156), yellow cymbal 0x20 a copy 0x40 (lines 134 to 139), blue cymbal 0x40 a copy 0x80 (lines 109, 110 and 120 to 122), green cymbal 0x80 moves the source to 0x40 and copies 0x80 (lines 111 to 122). Case by case the two builds differ only for the blue tom. When it runs: `code/4045/note_shuffle.cs` line 20 (the drums branch of the play-note builder), line 23 (the flam step, called with no modifier test) and lines 42 to 45 (only the shuffle waits for `Modifier.Shuffle`); `code/4045/disco_flip.cs` lines 9 to 12 give a play note DRUMS_FLAM from its chart note's flam flag, which the .mid reader sets from a note-on of pitch 109 with no modifier test (line 99043 of the ilspycmd output `code/4045/disco_flip.md` names, not copied into a listing; no other line of that output sets it). A live run shows the whole table. On 2026-12-19 in session e6604113 the user's 1.0 game (results screen "Clone Hero v1.0.0.4080-final") played `testdata/input/test_flammarker/flammarker_authored.mid` with the bot, Expert, 2x Kick only, Note Shuffle off; the run is kept in `hydra-data/ch-1.0-runs/2026-12-19-flam-test/` (`run.mp4`, its frames `sec2.png` to `sec4.png`, and a `README.md`). Every flammed single-pad chord, alone and with a kick, came out as the table above: red gave red and yellow tom, yellow tom gave yellow and blue tom, blue tom gave yellow tom and green tom (at 27.5 and 29.5 seconds), green tom gave blue and green tom, and the yellow, blue and green cymbals gave yellow and blue, blue and green, and blue and green cymbals.
Game code (4045): `ChartModifiers.Flam`, `code/4045/note_order.cs` lines 116 to 167. Game code (6142): the flam step, RVA `0x20EF450`, the listing NL-37 cites.
Hydra: `Chord::apply_flam_conversion` in src/core/model.cpp (line 383) takes the rule the chart is read under. Under the `1.0 rules` setting it moves a flammed blue tom to yellow before it adds the green tom (lines 389 to 399); with the setting off it keeps the blue tom and adds green, 1.1's result. The .mid reader calls it with Note Shuffle on or off (src/parse/song.cpp line 941).
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). After the live run, asked in session e6604113 whether "1.0 rules" should turn a flammed blue tom into a yellow tom plus a green tom on every .mid chart, the user answered "yes". Hydra follows it under the `1.0 rules` setting.
Found: 2026-12-19, session e6604113.

## Lanes

### NL-53 A .mid lane is pitch 126 or 127, and its velocity picks the lowest difficulty

Rule: a .mid lane is a note-on of pitch 126 (single) or 127 (double) on the drum track; its velocity names the lowest difficulty that shows it, by compares at 21, 31, 41 and 51.
Label: Proven in the game's code
Evidence: docs/audit/drum-lanes/play/f2155200_mid_reader_lane_case.asm lines 85 and 118 (the two pitches). Lines 93 to 107 map the velocity to a value: 51 and up gives 3, 41 to 50 gives 2, 31 to 40 gives 1, 21 to 30 gives 0, and under 21 gives 3 (the borrow at line 100 masked with 3). Lines 126 to 140 make the same mapping for pitch 127. Where the value goes is read too. The reader passes it as the fifth argument of the lane add 0x20CEEC0 (`code/6142/mid_drum_reader_2155050.asm` line 192), which hands it on to the lane constructor (`code/6142/lane_add_20CEEC0.md`), and the constructor stores it at +0x20 (docs/audit/drum-lanes/lane_ctor_2116390.asm lines 1 and 2). After the track is read, the reader copies the lanes from the Expert track into each other track. The copy loop (`code/6142/mid_drum_reader_2155050.asm` lines 505 to 521, 0x2155979 to 0x2155999) reads each lane's +0x20 byte, compares it with the target track's +0x59 byte and skips the lane when the track's byte is lower. So a track gets the lane only when its +0x59 byte is at least the lane's value. That +0x59 is the track's difficulty (0 Easy to 3 Expert) is inferred from this use; no listing shows it written.
Game code (6142): RVA `0x2155050`, the lane case and the copy loop.
Hydra: `kSingleLaneMarkerPitch` and `kDoubleLaneMarkerPitch` in src/parse/song.cpp lines 812 and 813; `midi_lane_lowest_difficulty` (line 823) and `midi_lane_shows_at` (line 833) decide whether the loaded difficulty shows a lane (line 1092).
Ruling: D112: "go with clone hero" (card 2026-10-11-14ef4882, 00:36 UTC).
Found: 2026-10-10, D112; the velocity mapping read 2026-11-08, session 77057df2 (docs-gaps search); the copy loop read 2026-11-26, session 052a4239.

### NL-54 A .chart lane is S 65 or S 66

Rule: in a .chart, special phrase type 65 gives a single lane and type 66 a double lane. Hydra reads them the same way.
Label: Proven in the game's code
Evidence: docs/audit/drum-lanes/spec_213e0c0.asm tests the type with a subtract chain, not a compare with 0x41 or 0x42. Line 65 subtracts 0x40, and type 64 goes to a different call (line 66). Type 66 leaves 1 in ecx and passes it as the fourth argument (lines 67 to 69 and 74). Type 65 zeroes that argument at line 89 and jumps at line 91 back to line 76, past line 74, so it passes 0. Both then call 0x20CEEC0 at line 79. That method keeps its fourth argument (`code/6142/lane_add_20CEEC0.asm` line 7) and hands it to the lane constructor 0x2116390 as its fourth argument (lines 31 and 37). The constructor stores it at +0x21 (docs/audit/drum-lanes/lane_ctor_2116390.asm line 6), and the lane builder adds the double flag 0x8000 only when that byte is set (docs/audit/drum-lanes/f20d12c0.asm lines 207, 208 and 215). So S 66 gives a lane with +0x21 = 1 and S 65 one with +0x21 = 0. Direct callers of 0x20CEEC0 (byte scan of il2cpp and .text): the S-line handler at 0x213E205, the .mid drum reader at 0x21553DF and the MIDI reader method at 0x2156ED1. Not shown: that the phrase must sit in a difficulty's section. The handler passes 0xFF as the lane's fifth argument on both paths (spec_213e0c0.asm line 75, at 0x213E1F7, and line 90, at 0x213E234), so a .chart lane's +0x20 byte, which a .mid lane fills with its lowest difficulty (NL-53), is 0xFF. Which tracks a .chart lane reaches is Unknown: the .mid copy loop of NL-53 is in the .mid reader, and no listing shows the .chart reader copying lanes or reading that byte.
Game code (6142): the S-line handler, RVA `0x213E0C0`, the lane add 0x20CEEC0 and the lane constructor 0x2116390, the listings above.
Hydra: `kChartSingleLanePhrase` and `kChartDoubleLanePhrase` in src/parse/song.cpp lines 1693 and 1694; the S line case that sets the double flag, lines 1915 to 1918; `op_lane` line 1598 records the lane.
Ruling: D112 (as NL-53).
Found: 2026-10-10, D112; the type test read 2026-11-08, session 77057df2 (docs-gaps search); the lane add read 2026-11-08, session 77057df2; the 0xFF byte read 2026-11-26, session 052a4239.

### NL-55 Which pads a lane lights

Rule: a single lane lights the lowest pad of the first chord with a non-kick note, in the order red, yellow tom, blue tom, green tom, yellow cymbal, blue cymbal, green cymbal. A double lane adds the highest pad of a later chord: the search for the second chord starts from the first chord and always skips it, even when the first chord has two or more pads. Example: first chord red plus yellow cymbal, next chord blue tom; the game lights red and blue tom.
Label: Proven in the game's code
Evidence: docs/audit/drum-lanes/f20d5310.asm lines 29 to 35 AND the chord's lane mask with the wanted pads and keep its lowest set bit. The builder docs/audit/drum-lanes/f20d12c0.asm passes the mask 0xFE, which leaves the kick out, to the second search at lines 157 to 163, starting from the first chord's own tick and index. That search, docs/audit/drum-lanes/f5de790.asm lines 69 to 78, accepts a chord only when its tick is later, or the tick is equal and the index differs, so the first chord is never taken. The second search is given no end: the builder passes it the chord list, a tick, the pad mask and a start index (f20d12c0.asm lines 157 to 162), so the second chord may sit after the lane's end. The builder does not test the search's result for -1 before it reads the chord (lines 163 to 167), and the getter it calls has no listing, so what the game does when no later chord exists is Unknown. The highest-pad pick is docs/audit/drum-lanes/f20d51d0.asm. The flagged range runs to the lane's start tick plus its length plus 1 (f20d12c0.asm lines 183 to 186, calling 0x5DEB40, docs/audit/drum-lanes/f5deb40.asm lines 61 to 73). Two points stay Unknown. First, whether the game's chord list can hold two chords at one tick is not shown; the merge at `code/6142/kick_merge_215B8C0.asm` lines 33 to 98 suggests not. Second, what the game does when no later chord exists, as above. The decision log's D112 item 3 said the second pad comes from the first chord itself when it has two or more pads; its correction of 2026-11-11 (D333 in docs/audit/2026-10-03-fix-decisions.md) withdraws that.
Game code (6142): the lane builder, RVA `0x20D12C0`, with the pad helpers `0x20D5310` and `0x20D51D0` and the search 0x5DE790, the listings above.
Hydra: `light_drum_lanes` in src/parse/song.cpp line 259 and `lights_lane_pad` line 97, with the pick in `game_lane_pads` line 156: a double lane takes the highest pad of the next chord with a pad, anywhere later in the song (lines 166 to 174). When the song has no such chord Hydra lights the first pad alone (line 175).
Ruling: D112: "go with clone hero" (card 2026-10-11-14ef4882, 00:36 UTC); for the second pad the user chose "Match the game (Recommended)" (docs/sessions/2026-11-08-77057df2.md, 20:51 UTC). For the case with no later chord the user answered "go with recommended" (2026-11-11, session 428cf079, D333), which lights the first pad alone.
Found: 2026-10-10, D112; the listings read 2026-11-08, session 77057df2 (docs-gaps search); Hydra matched to the game 2026-11-11, session 428cf079.

### NL-56 Only the lane builder and the drum engine read the lane flags

Rule: the flag bits 0x4000 (in a lane), 0x8000 (double) and 0x10000 (last note) are set by the lane builder, and every reader a direct-constant sweep finds is in the drum engine. Proven in the game's code: the builder sets them only on notes whose lane mask overlaps the lane's lit pads, and 0x10000 only on the last such note. A note in a double lane carries 0xC000, because 0x8000 is added to 0x4000. The reader half rests on a sweep whose script was not kept, so it is not a kept count.
Label: Unknown
Evidence: how they are set is read: in docs/audit/drum-lanes/f20d12c0.asm, line 205 tests the note's +0x80 lane mask against the lit pads and line 206 skips the note when they do not overlap. Lines 207 and 208 test the lane's double byte at +0x21, line 215 ORs in 0x8000 and line 222 ORs in 0x4000. Line 223 remembers the note's index, and line 230 ORs 0x10000 into the note at the last remembered index. The names are DrumsLane, DrumsLaneDouble and DrumsLaneEnd (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs lines 548211 to 548213). Who reads them: a sweep on 2026-11-08 disassembled every method that script.json places in the DLL's il2cpp section (132,238 methods) and kept each instruction that tests, ands, bit-tests, ors or moves a constant touching a lane bit on a memory operand at +0x7C, +0x7D or +0x7E, plus each load from those offsets that the next 12 instructions test, and, shift or bit-test against a lane bit and found 38 hits. docs/audit/2026-11-08-clone-hero-unknowns/W5.md, section NL-56, names about 32 of them and describes six only as float or colour stores in unrelated classes. The tests by name are all in the drum engine #8255: in methods 0x20DCAD0, 0x20DE420 (the lane join), `0x20DE770` and 0x20DEAA0 (the press handler). Seven wide-mask tests in the same class also see a lane flag. The only writers that set a lane bit are the builder's three or lines at 0x20D16BA, 0x20D16DB and 0x20D16F8; every other hit keeps the lane bits or is a float or colour store in an unrelated class. The sweep script was not kept. Routes the sweep cannot see: a mask held in a register, a flag word copied out (to the stack, a struct, a movups copy or another call) and masked later or elsewhere, a read through a shifted base pointer, reflection, code in the native .text section, and patching at run time. A second sweep on 2026-11-26, whose script was not kept either, found the same four named readers but counted eight wide-mask tests, in 0x20DCC90, 0x20DD190, 0x20DD630, 0x20DD700 and 0x20DEFF0; nobody has explained the difference from seven, so neither count is settled. Three writer checks were read on 2026-11-26. The game has no one-line getter for a lane bit: docs/audit/note-shuffle/scout-flag/note_getters.txt lines 1 to 34 test 0x800, 0x2000, 0x40000, 0x80000 and 0xC0000 among others, but never 0x4000, 0x8000 or 0x10000. The plain-Drums clear ands the flag word with 0xFFF3FFFF (`code/6142/plain_drums_20EFEE0.asm` line 25), which keeps the lane bits. The drum engine's clears at 0x20DDC33 (in 0x20DDB70) and 0x20DF47D (in 0x20DF3E0) and the word with 0xFFFFF7FF, which clears only 0x800 (read with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`); no listing is kept).
Game code (6142): RVA `0x20D12C0` sets them; the readers found are in class #8255, the methods above.
Hydra: none: Hydra reads no lane flag in scoring.
Ruling: "lanes only affect how lenient the engine is, it doesnt change the underlying notes." (card 2026-10-11-27bb17bc, 03:52 UTC).
Found: 2026-10-10, docs/audit/drum-lanes; the setting lines read 2026-11-08, session 77057df2 (docs-gaps search); the reader sweep run 2026-11-08, session 77057df2; the getters and clears checked and the sweep rerun 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-57 With Note Shuffle on, how the game draws a lane

Rule: the game draws one strip for each set bit in the pad words of the one or two notes the lane references, lowest bit first, at alpha 0.75. It reads those words when it draws, after Note Shuffle has rewritten them, so it shows only those notes' shuffled pads. That fits what the user saw on Glide with Note Shuffle on: only the blue column. Hydra's Preview lights every pad the lane's notes land on, as D254 chose. Which note of a chord the lane references is NL-80.
Label: Proven in the game's code
Evidence: the user's report, and D112's record says "The routine that draws a lane was not read". The listings show the lane stores references: `docs/audit/drum-lanes/f20d12c0.asm` writes the first chord's reference into the lane at +0x20 (line 268) and, for a double lane, the second chord's at +0x28 (line 272; a single lane stores null there), and the shuffle rewrites each note's 16-bit lane word in place (`docs/audit/note-shuffle/step0/open2/f20f0c30_shuffle.asm` line 317). So the lane's notes are recoloured after the lane is built; that the drawn strip follows them is unread (decision log, D112's correction of 2026-10-17, line 539). The two lane objects are read. The lane as parsed is built by docs/audit/drum-lanes/lane_ctor_2116390.asm lines 1 to 7: two references at +0x10 and +0x18, a byte at +0x20 and the double byte at +0x21. The lane the builder makes (f20d12c0.asm lines 262 to 290) holds a float at +0x18, the two chord references at +0x20 and +0x28, the parsed lane's +0x10 value at +0x30 (its start tick: line 284 subtracts it from a chord's tick), a tick length at +0x38 and the double byte, copied from +0x21, at +0x40. When a lane is added to the list, docs/audit/drum-lanes/f215e4f0.asm lines 41 to 86 put a single lane in front of the double lanes that share its +0x10 value, so a single lane goes before a double at one tick. The draw path was followed on 2026-11-08 (docs/audit/2026-11-08-clone-hero-unknowns/W5.md, section "NL-57 (second pass: the lane renderer)"). The lane's slot-3 interface method returns the +0x80 pad word of the note at +0x20, ORed with the word of the note at +0x28 when the lane's +0x40 byte is set (`code/6142/lane_pad_mask_216A440.asm` lines 2 to 15); it stores no colour of its own. The chart build calls the lane builder before Note Shuffle (`code/6142/chart_build_20D2EA0.asm` line 150, then line 259 on the drum branch). DrumsNoteRenderer.Update calls 0x1166890 (`code/6142/drums_note_renderer_update_1370A0.asm` line 267), which takes the engine's lane list (`code/6142/lane_draw_1166890.asm` line 64) and hands it to the sprite loop 0x41BE70 (line 78). For each lane, the loop calls interface slot 3 to get the pad word (`code/6142/lane_sprite_spawn_41BE70.asm` lines 69 to 74), then puts one sprite per pad with alpha 0.75 (lines 78 to 159). The two links that were once read only from use were listed on 2026-11-26. The call at line 72 goes to the runtime's interface-call helper 0x2C44210, which finds the slot in the lane's method table and jumps to it, so the loop gets the slot-3 method's own return value (`code/6142/interface_call_2C44210.asm` lines 7 to 38). The pad word then goes to `code/6142/pad_bits_start_20FE7E0.asm`, which copies it into both halves of a small struct (lines 1 and 2). `code/6142/pad_bits_next_20FC610.asm` clears the lowest set bit and returns true while a bit was left (lines 1 to 10), and `code/6142/pad_bits_current_20FC5F0.asm` returns the old word XOR the new one, which is that bit (lines 1 and 2). So the loop visits the word's set bits from the lowest up and draws one sprite per bit. Note Shuffle writes each note's pad word in place on the note object (`docs/audit/note-shuffle/step0/open2/f20f0c30_shuffle.asm` line 317, 0x20F1151), and the chart build passes the same note list to the lane builder and to the shuffle (`code/6142/chart_build_20D2EA0.asm` lines 150 and 259, rcx from rdi both times), so the word the draw reads is the shuffled one. Searched: every dump.cs line and script.json entry that names the lane class #8641; byte scans for direct calls to the lane's two pad-mask methods (none), to the lane builder (one, 0x20D317E), to the engine's lane-list getter 0x20F4E20 (eight, all in BaseNoteRenderer methods) and to the sprite loop 0x41BE70 (10 call sites in 5 methods, by the rescan in docs/audit/2026-11-08-clone-hero-unknowns/checker-verdicts.md; only the draw path above was read) (direct callers only, byte scan).
Game code (6142): the lane pad word 0x216A440, DrumsNoteRenderer.Update, RVA `0x1370A0`, the lane draw 0x1166890 and the sprite loop 0x41BE70, the interface-call helper 0x2C44210 and the bit walk 0x20FE7E0, 0x20FC610 and 0x20FC5F0, the listings above. The lane constructor is 0x2116390 and the list insert 0x215E4F0.
Hydra: `light_drum_lanes` in src/parse/song.cpp lines 205 to 223, called at line 2199; with Note Shuffle on it lights `every_lane_pad` (line 215).
Ruling: deliberate difference, D254: "clone hero only draws the blue. this will be an intentional deviation from the game. it looks better with both."; items "Every pad its notes use." and "Only with Note Shuffle on."
Found: 2026-10-17, session 65b16299; the lane layouts and lane order read 2026-11-08, session 77057df2 (docs-gaps search); the draw path read 2026-11-08, session 77057df2; the interface call and the bit walk listed 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-80 Which note of the first chord a lane references

Rule: the lane builder stores, as the lane's first note, the note its search returned for the first chord, but it takes the lit pads from the note the pad picker returns for that chord. The draw reads the stored note's pad word (NL-57), while the lane flags follow the picked note's pads. Whether those two can be different notes of one chord is not known, so for a chord with several pads it is not known which pad the drawn strip shows.
Label: Unknown
Evidence: in docs/audit/drum-lanes/f20d12c0.asm, the search 0x5DE790 returns an index (line 133), the builder fetches that list item into r15 and saves it at [rsp+0x70] (lines 140 to 142), and later stores [rsp+0x70] into the lane at +0x20 (lines 267 and 268). The lit pads come from a different call: the picker 0x20D5310 is called on r15 with the mask 0xFE (lines 148 to 151), and r12w is the +0x80 word of the note it returns (line 154). For a double lane the same holds for the second note: +0x28 gets the list item from the second search (lines 164 to 168 and 271 and 272), while the mask is ORed from the note 0x20D51D0 returns (lines 169 to 175). The picker reads the chord's mask through 0x214BCD0 (docs/audit/drum-lanes/f20d5310.asm line 23) and keeps its lowest pad (NL-55). Not read: which note of a chord the search 0x5DE790 returns first, and which note the picker returns, so whether the stored note and the picked note can differ is open. Reading 0x5DE790's match order within one tick and what 0x20D5310 returns would settle it from code; a live run with Note Shuffle off on a lane whose first chord has two pads, watching which column is drawn, would settle it in the game.
Game code (6142): the lane builder, RVA `0x20D12C0`, the search 0x5DE790 and the pad pickers `0x20D5310` and `0x20D51D0`, the listings above.
Hydra: `light_drum_lanes` in src/parse/song.cpp line 205 lights the pads `game_lane_pads` picks (line 215) with Note Shuffle off, and `every_lane_pad` with it on.
Ruling: none needed until it is known: with Note Shuffle on, D254 already chose every pad; with it off, Hydra follows the picker, as D112 chose ("go with clone hero", card 2026-10-11-14ef4882, 00:36 UTC).
Found: 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-58 The game drops a lane whose first note starts too late

Rule: the game drops a lane whose first chord with a non-kick pad, searched from one tick before the lane's start, lands more than a cut-off after the start. The cut-off is the file's resolution times 12 divided by 192, rounded half to even: 30 ticks at resolution 480, a 64th note. At exactly the start plus the cut-off the lane is kept. The cut-off also widens the lane object the builder makes: it runs from the lane's start minus the cut-off to the last note the builder flagged in the lane plus the cut-off, so its end follows the lane's last lit note, not its first chord. Hydra applies no cut-off and lights any note inside the lane. The user chose to record this difference and keep Hydra as it is. Whether the song's resolution field can ever hold anything but the file's stated resolution is NL-81.
Label: Proven in the game's code
Evidence: the test is in the lane builder, docs/audit/drum-lanes/f20d12c0.asm. Lines 70 to 88 load the song's +0xB8 double, multiply it by 12.0 and divide by the static double at +0x68 of the song class #8538. Lines 98 to 103 round the result through 0x2C49A60 and make it a tick count; `code/6142/lane_cutoff_round_2C49A60.asm` lines 8 to 25 round to the nearest whole number with halves to the even neighbour. The class's static constructor stores 192.0 at +0x68 (`code/6142/lane_divisor_cctor_212E3D0.asm` lines 266 to 269), and dump.cs line 543369 declares that field static readonly. The search at lines 126 to 133 starts from the lane's start minus one, with the mask 0xFE, which leaves the kick out; lines 145 to 147 skip the lane only when that chord's +0x40 tick is strictly greater than the start plus the cut-off. Lines 241 to 247 convert the start minus the cut-off to the lane object's start time. The note those later lines read is the one at the index in esi, which the flag loop sets to each note it flags (line 223), so after the loop it is the last flagged note, the one that gets 0x10000 (lines 226 to 230). Lines 251 to 264 pass that note's tick plus the cut-off and the start minus the cut-off to 0x20CFCE0 and store the float result at +0x18 (line 266). Lines 278 to 288 make the tick length that note's tick minus the start plus twice the cut-off, stored at +0x38. So the object spans the start minus the cut-off to the last flagged note plus the cut-off. +0xB8 is the resolution the file states: the song's setter writes it (`code/6142/song_resolution_set_212C0B0.asm` lines 1 to 13), the .chart reader calls the setter with its Resolution value (`code/6142/chart_resolution_read_2164100.asm` lines 139 and 201 to 272), and the .mid reader calls it with the header's ticks per quarter note (`code/6142/midi_resolution_read_2155C00.asm` lines 82 to 94, `code/6142/midi_header_read_211AF60.asm` lines 82 to 86). The other writers of +0xB8 are NL-81. A read-only search of the user's library on 2026-11-08 found 75 such lanes in 50 charts, for example Job for a Cowboy - Embedded, whose double lane at tick 273,840 has its first pad chord 240 ticks in (docs/audit/2026-11-08-clone-hero-unknowns/user-answers.md line 21).
Game code (6142): the lane builder, RVA `0x20D12C0`, with the rounding 0x2C49A60, the static constructor 0x212E3D0 and the setter `0x212C0B0`, the listings above.
Hydra: `light_drum_lanes` in src/parse/song.cpp lines 205 to 223 applies no cut-off; its comment at lines 202 and 203 still calls the game's cut-off unknown. `lane_span` (line 133) picks from the chords between one tick before the start and the lane's end.
Ruling: D112: chose "Any note inside the lane (Recommended)" (card 2026-10-11-14ef4882, 00:34 UTC). For the cut-off found since, the user chose "Record it only" (docs/audit/2026-11-08-clone-hero-unknowns/user-answers.md line 21); questions page Q-81 records it.
Found: 2026-10-10, D112; the listing lines cited 2026-11-08, session 77057df2 (docs-gaps search); the divisor and the resolution read 2026-11-08, session 77057df2; the object's end corrected 2026-11-26, session 052a4239; relabelled once the open writers moved to NL-81, 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-81 Whether the song's resolution field always holds the file's resolution

Rule: the lane cut-off of NL-58 reads the song's +0xB8 double. Both chart readers set it to the file's stated resolution through the setter 0x212C0B0, and the song's constructor starts it at 192.0. Other writers exist whose source is not read, so whether +0xB8 can hold some other value when a lane is built is not known.
Label: Unknown
Evidence: the setter `code/6142/song_resolution_set_212C0B0.asm` stores the value into +0xB0 and +0xB8 in one 16-byte store (line 13), then overwrites only +0xB0 with the value times a float from the object at +0xC8 (lines 16 to 19), so +0xB8 keeps the value passed in. A second setter, `code/6142/song_resolution_set_212CED0.asm`, does the same (lines 13 and 19) but throws unless the value is above the double 1277.0 (lines 3 to 5). The constructor stores 192.0 into both fields (`code/6142/song_ctor_212E990.asm` lines 205 and 207, 0x212EDAF and 0x212EDB9). A direct-call byte scan of the DLL on 2026-11-26 found the first setter called by the .chart reader (0x2164580, in 0x2164100), the .mid reader (0x2155DED, in 0x2155C00) and three methods of class #8251 (0x20E5061 in 0x20E4E90, 0x20E5303 in 0x20E5130 and 0x20E633B in 0x20E6160), and the second setter called only from 0x20E38CB, in 0x20E36F0 of the same class. The scan's script was not kept. What class #8251 reads, and so where its values come from, was not read. A store to +0xB8 from outside the song class cannot be told apart by its offset, because many unrelated classes have a field there. Tracing the four #8251 methods back to the code that opens a file would settle the first part; a run-time hook on the field would settle the second.
Game code (6142): the setters `0x212C0B0` and 0x212CED0, the song constructor 0x212E990, the class #8251 methods 0x20E36F0, 0x20E4E90, 0x20E5130 and 0x20E6160 (not read).
Hydra: none: Hydra applies no cut-off (NL-58), so it reads no resolution for lanes.
Ruling: as NL-58.
Found: 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-59 A double lane's 0.75-second timer

Rule: for a player who hits every note, lanes change no score, except a double lane's round timer, which Hydra does not model. A round is one press on every pad of the lane. When more than 0.75 s of song clock passes since the current round started, and the lane is double and not finished, the engine breaks the combo and clears the lane. A press on a lane pad crosses that pad off the round; when the last pad is crossed off, the round restarts at that press. A single lane has no such timer. This is a different timer from the 0.075 s grant window of TM-45. The engine keeps the open lane's pad mask at +0x2C4, the pads still owed this round at +0x2C6, a double-lane byte at +0x2C8 and the round's start time at +0x2E0.
Label: Proven in the game's code
Evidence: docs/audit/drum-lanes/play/f20ddec0.asm lines 30 to 50: the song clock at +0x100 minus the round start at +0x2E0 is compared with 0.75 (line 32); the call goes ahead only when the pad mask at +0x2C4 is set (line 34), the double byte at +0x2C8 is set (line 36) and the finished byte at +0x2F1 is clear (line 38); it then makes the virtual call at line 45 and zeroes the lane fields (lines 46 to 50). The twin update `docs/audit/drum-lanes/play/f20de5b0.asm` line 19 makes the same 0.75 compare. The round restart is `docs/audit/drum-lanes/play/f20deaa0.asm` lines 134 to 142: the pressed pad's bit is cleared from +0x2C6, and when nothing is left the clock goes to +0x2E0 and +0x2C6 is refilled from +0x2C4. docs/audit/drum-lanes/FINDINGS-play-time.md lines 25 to 27 name the fields and lines 66 to 73 read the virtual call as the combo breaker (vtable slot 20, `0x20F4B60`). The il2cpp dump confirms slot 20 is that method: C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 530260 reads "RVA: 0x20F4B60 ... Slot: 20". The 0.75 sits in the same .rdata slot the probe calls `RVA_HITCHECK_THRESHOLD`. That the game breaks the combo has not been seen in a run; docs/audit/drum-lanes/FINDINGS-play-time.md line 140 says no Expert double lane in the library trips the timer. How a lane fills and clears is read too. The join, docs/audit/drum-lanes/f20de420.asm, takes a lane note whose pads are not yet in +0x2C4, sets the double byte from the note's 0x8000 flag, ORs its pads into +0x2C4 and +0x2C6 and restarts the round clock at +0x2E0; a finished lane is first cleared. So the timer arms at the first join of a double-flagged note, while +0x2C4 holds that note's one pad: the double byte is set at line 17 (0x20DE46F), the mask is non-zero and the clock is set at line 25. The press handler crosses the hit note's pad off +0x2C6 before it calls the join (docs/audit/drum-lanes/play/f20deaa0.asm lines 131 to 146), so on the lane's first note nothing is owed yet, and after the join the round owes that first pad. A missed note can join too. In the miss handler docs/audit/drum-lanes/f20dcad0.asm lines 28 to 56 (0x20DCB3F to 0x20DCBF1), a missed note with 0x8000 whose pads are not in an open lane's mask joins it the same way, setting the double byte, so a single lane that a double-flagged note joins becomes a double one; the handler then grants the note (lines 57 to 65). The test at line 30 requires +0x2C4 to be non-zero, so a missed note never opens a lane from nothing. A press on lane pads that matches no note crosses them off the round the same way (docs/audit/drum-lanes/play/f20de9a0.asm lines 6 to 9 and 48 to 57). Three hits in a row on notes outside the lane, while it is open, clear it (docs/audit/drum-lanes/f20de770.asm lines 8 to 23: a non-kick note without 0xC000 bumps +0x2EC, and at 3 the lane fields are zeroed). A missed note that is not a kick clears it too (docs/audit/drum-lanes/f20dcad0.asm lines 74 to 80). A finished lane clears once the song clock at +0x100 is more than the constant at 0x3063fb0 past the time at +0x2D8 (docs/audit/drum-lanes/play/f20ddec0.asm lines 17 to 29; the listing's comment on line 19 shows that constant as the double 0.5, so 0.5 s). What +0x2D8 holds comes from FINDINGS-play-time.md line 70, which calls it the last lit note's hit time; the listing alone does not show that.
Game code (6142): the lane update RVA `0x20DDEC0` (`docs/audit/drum-lanes/play/f20ddec0.asm`) and its twin; the press handler RVA `0x20DEAA0`.
Hydra: no owner: lanes are display-only in Hydra.
Ruling: "lanes only affect how lenient the engine is, it doesnt change the underlying notes." and "if not then it doesnt matter" (card 2026-10-11-27bb17bc, 03:52 and 03:55 UTC).
Found: 2026-10-10, docs/audit/drum-lanes; the slot 20 link to dump.cs, the join and the clears added 2026-11-08, session 77057df2 (docs-gaps search); the first-join arming and the missed-note join read 2026-11-26, session 052a4239.

### NL-60 An activated fill lights only its activation note's lane

Rule: Hydra's Preview lights only the lane of a fill's activation note, as the user's screenshot of the game showed; no code read shows the game's lighting.
Label: Hydra assumes it, never checked
Evidence: docs/audit/drum-lanes/FINDINGS-play-time.md line 50 says the activation flag "is not a lane flag"; the screenshot was not saved. A code read on 2026-11-26 found no game code that lights a lane for an activated fill, but it did not read far enough to say what the game shows instead. The lane strip draw takes only the engine's lane list and reads no activation flag (`code/6142/lane_draw_1166890.asm` line 64 and `code/6142/lane_sprite_spawn_41BE70.asm` lines 55 to 160), so the strip is not how an activation shows. The activation flag is 0x800, which the getter 0x214BB50 tests (docs/audit/note-shuffle/scout-flag/note_getters.txt line 23). A direct-call byte scan of the DLL, whose script was not kept, found 11 callers of that getter. Six are in the drum engine #8255: 0x20DCAD0, 0x20DCC90, 0x20DD190, 0x20DD700, 0x20DEAA0 and 0x20DEFF0. Five are in methods of struct #1138, which wraps DrumNoteSprites (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 60286): 0x2B09A0, 0x2B14A0, 0x2B20F0, 0x2B2DE0 and 0x2B3B60. Those five were not read beyond the call, so what they draw for an activation note is not known. Reading those five methods, or a kept screenshot or video of an active fill, would settle what the game shows.
Game code (6142): not found: the getter 0x214BB50 and its callers in struct #1138 were found but not read.
Hydra: the activation lane in src/app/preview_view.cpp lines 442 and 443, from `Chord::activation_note`.
Ruling: "match the clone hero style of highlighting only the lane the activation note is on" (card ee38a528, 20:32 UTC).
Found: session ee38a528; the getter's callers found 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-78 On a tick with a kick and a lit pad, only the pad gem gets the lane flags

Rule: the lane builder flags notes one at a time, by each note's own pad word, and a kick is its own note whose word holds only the kick bit. The lit pads never include the kick. So on a tick with a kick and a pad the lane lights, the pad gem gets the lane flags and the kick gem never does.
Label: Proven in the game's code
Evidence: the flag loop in docs/audit/drum-lanes/f20d12c0.asm lines 197 to 225 (0x20D1681 to 0x20D16DB) fetches each list entry by index and tests that entry's own +0x80 word against the lit pads in r12w (line 205); it never calls the chord-mask helper 0x214BCD0. That helper is the one that ORs the +0x80 words of a note's linked neighbours into one chord mask (docs/audit/note-shuffle/scout-flag/helpers.asm lines 1 to 74, the OR at line 73), and the builder reaches it only through the pad pickers 0x20D5310 and 0x20D51D0 (docs/audit/drum-lanes/f20d5310.asm line 23, f20d51d0.asm line 23). r12w is the +0x80 word of the note the picker 0x20D5310 returns from the 0xFE mask, which leaves the kick out (f20d12c0.asm lines 149 to 154), ORed for a double lane with the word of the note 0x20D51D0 returns from the same mask (lines 170 to 175). Each chart note becomes its own engine note: the note build `code/6142/note_build_20D4BE0.asm` calls the engine note's constructor at line 267, and its explanation file records it as the constructor's only caller. The one path that skips the constructor, lines 197 to 225, ORs a new note's bit into an earlier note of the same chord instead, only when the two fold onto a shared colour; a kick (bit 0x1, NL-50) folds onto no pad colour, so a kick note keeps the word 0x1. What the byte at [rsp+0x118] that gates that merge holds was not read.
Game code (6142): the lane builder, RVA `0x20D12C0`, the pad pickers 0x20D5310 and 0x20D51D0, the chord-mask helper 0x214BCD0 and the note build `0x20D4BE0`, the listings above.
Hydra: `lights_lane_pad` in src/parse/song.cpp line 97 keeps kicks out of a lane, read by `lane_pads` (line 117), `every_lane_pad` (line 182) and `roll_lane_pads` (line 213).
Ruling: none needed: same rule.
Found: 2026-11-26, session 052a4239.

### NL-79 A kick never opens, feeds or clears a lane at play time

Rule: in the drum engine a kick does not touch the lane state. A hit kick is not counted toward the three outside hits that clear a lane. A missed kick does not clear the lane, and is never granted by it. A kick's hit never stamps the lane-press time, because only a note with a lane flag does. A stray kick press in an open double lane is forgiven once instead of clearing the lane. With Double Kick off, 2x kicks are removed after the lane builder has run, which changes no lane, since the builder never flags a kick (NL-78).
Label: Proven in the game's code
Evidence: the hit handler docs/audit/drum-lanes/f20de770.asm line 8 (0x20DE789) tests the note's kick bit and jumps past the +0x2EC count of lines 10 to 23. The miss handler docs/audit/drum-lanes/f20dcad0.asm grants a missed note only when its +0x80 word overlaps the open lane's mask at +0x2C4 (lines 19 to 27 and 66 to 73) or it carries 0x8000 (line 28); the mask is built only from lane-flagged notes (the joins in f20de420.asm lines 18 to 23 and f20dcad0.asm lines 49 to 54), and NL-78 shows no kick carries a lane flag. Its clear at lines 74 to 80 is skipped for a kick by the test at line 74 (0x20DCC46). The press handler docs/audit/drum-lanes/play/f20deaa0.asm writes the lane-press time at +0x2D0 only for a note with 0xC000 (lines 131 to 138 and 179 to 186). The stray-press handler docs/audit/drum-lanes/play/f20de9a0.asm lines 10 to 23 (0x20DE9C9 to 0x20DE9F9): when a press holds pads outside the lane, the lane is open and double, the byte at +0x2F0 is clear and the press includes the kick bit, it sets +0x2F0 to 1 and returns; otherwise lines 34 to 44 clear the lane and call the engine's slot at +0x278. +0x2F0 goes back to 0 when the lane is cleared (f20de9a0.asm line 40, f20de770.asm line 23). The build order is `code/6142/chart_build_20D2EA0.asm`: the lane builder at line 150, the 2x kick removal 0x20EFF60 (NL-27) at line 236. Not read: what slot +0x278 does, and the press handler's test 0x214B6D0 at f20deaa0.asm line 104, so whether a kick and a pad press can claim one note is not settled here.
Game code (6142): the drum engine #8255, the hit handler `0x20DE770`, the miss handler 0x20DCAD0, the press handler RVA `0x20DEAA0` and the stray-press handler 0x20DE9A0; the chart build RVA `0x20D2EA0`.
Hydra: no owner: lanes are display-only in Hydra (NL-59).
Ruling: none filed; Hydra scores no lane, as NL-59 records.
Found: 2026-11-26, session 052a4239.

### NL-98 In build 1.0, lanes are built before Note Shuffle, and a lane's pads follow its two notes after the shuffle

Rule: 1.0 builds a drum track's lanes before Note Shuffle runs. A lane's first pad is the lowest pad of its first chord, never the kick, and a double lane adds the highest pad of a later chord, as in 1.1 (NL-55). Every note inside the lane on those pads gets the lane flags, judged by its pads before the shuffle. The lane object keeps two notes, the ones the builder's two searches found, and reads their pads each time it is asked, so after a shuffle its pads are the pads those two notes were moved to. In play, a missed note with the double-lane flag is hit for the player while a lane is open and the note's pads are not yet in it, and a missed note that is not a kick otherwise resets the lane.
Label: Proven in the game's code
Evidence: `code/4045/drum_lanes.cs`, which `code/4045/drum_lanes.md` maps to the decompile's lines. The order: `code/4045/note_shuffle.cs` line 24 builds the lanes, lines 42 to 45 shuffle, and the shuffle rewrites only a note's lane, in place (line 206). The builder: `code/4045/drum_lanes.cs` line 42 calls the dispatcher (lines 82 to 89) with its first flag true and the kick flag left false, so it reaches the first-pad picker (lines 13 to 27), which keeps the lowest set bit of `mask & 0x7F` (line 16) and so never the kick. Line 48 calls the dispatcher with both flags false, so it reaches `PickActivationNote` (`code/4045/fill_generator.cs` lines 119 to 143), which keeps the highest set bit (line 127; F7, lines 270 to 279). Lines 61 to 73 set DRUMS_LANE, DRUMS_LANE_DOUBLE and DRUMS_LANE_END by each note's lane against those pads. Lines 74 to 80 store the notes lines 41 and 47 took, and line 11 gives the lane's pads from those two notes' lanes when asked. In play: lines 104 to 110 (the double-lane case) and 116 to 119 (the reset, lines 137 to 145). Not read: the two search methods at lines 40 and 46, so which note of a chord a lane keeps, as NL-80 leaves open for 1.1; and 1.0's lane drawing, so that the highway shows line 11's pads is not shown.
Game code (4045): `TrackBuilder.BuildLanes`, `TrackBuilder.LanePadNote`, `TrackBuilder.ActivationNoteFor`, `DrumLane.Pads`, `DrumsPlayer.MissNote`, `DrumsPlayer.JoinLane` and `DrumsPlayer.ResetLane`, `code/4045/drum_lanes.cs` lines 1 to 145; `TrackBuilder.PickActivationNote`, `code/4045/fill_generator.cs` lines 119 to 143.
Hydra: `light_drum_lanes` in src/parse/song.cpp line 264 picks each lane's pads by `game.drum_lane_pick` (lines 273 to 284) and, with Note Shuffle on, lights `every_lane_pad` (lines 276 and 281), D254's choice (NL-57), under both settings. A note on no pad lights no pad (`lights_lane_pad`, line 100). A note on no pad inside a double lane stops the load with the `NoPadNoteUnmodelled` error (`require_no_pad_notes_modelled`, line 2800), because 1.0 hits it for the player while the lane runs. Hydra scores no lane (NL-59).
Ruling: the 2026-12-14 ruling in docs/agents/rulings/clone-hero.md ("yes the 1.0 setting shoud accuartely model 1.0 behvaior."). With Note Shuffle on, D254 chose every pad the lane's notes use (NL-57).
Found: 2026-12-19, session e6604113.

## What plain Drums drops

### NL-61 On plain Drums the builder folds cymbals and clears dynamics

Rule: when the instrument is not 9 (Pro Drums) the builder runs the cymbal fold and then the dynamics clear; Pro Drums runs a different step instead.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open2-refute/f20D2EA0.asm lines 245 to 253 (the compare with 9 and the two calls); a caller scan on 2026-10-30 found no other call site for either step; its output was not kept.
Game code (6142): builder RVA `0x20D2EA0`; fold `0x20F16E0`; clear `0x20EFEE0`; Pro step `0x20F1420`, which is the disco flip (NL-22).
Hydra: `ChartReading::prodrums` in src/parse/chart_reading.h line 24, read in src/parse/song.cpp lines 2018 and 2027.
Ruling: none needed for the trigger; the clear is NL-62.
Found: 2026-10-28, session 6a549de0; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-62 The plain-Drums clear removes every ghost and accent mark

Rule: the clear ands every note's flag word with 0xFFF3FFFF, which clears DrumsGhostHit (0x40000) and DrumsAccentHit (0x80000), and does nothing else; Hydra keeps scoring dynamics on plain Drums.
Label: Proven in the game's code
Evidence: `code/6142/plain_drums_20EFEE0.asm` lines 17 to 28 (the loop) and line 25 (the and); the flag names are dump.cs lines 548215 and 548216. This settles which bit is which.
Game code (6142): a static method of class #8278, RVA `0x20EFEE0`, the listing above.
Hydra: no owner for the drop: nothing in src/parse/song.cpp or src/core/model.cpp clears dynamics by instrument.
Ruling: deliberate difference: "there is no way this is intentional, it must be a bug in clone hero" (01:30 UTC) and "Keep Hydra as is" (01:44 UTC), card 2026-10-29-6a549de0.
Found: 2026-10-28, session 6a549de0; listed 2026-10-30 in session b02ab3e6 (the reference build).

### NL-63 The cleared bits are the ones the hit handler counts

Rule: the drum hit handler tests the ghost bit and then the accent bit and bumps one of two engine counters, so a cleared mark is never counted.
Label: Proven in the game's code
Evidence: docs/audit/drum-lanes/f20de770.asm lines 62 to 102 (the two getter calls at lines 64 to 69, the counter bumps at lines 82 and 101); docs/audit/note-shuffle/scout-flag/note_getters.txt lines 8 and 29 (the getters test 0x40000 and 0x80000).
Game code (6142): RVA `0x20DE770` (`RVA_NOTE_DYNAMICS` in `constants.py`), the listing above.
Hydra: none.
Ruling: none needed.
Found: 2026-10-30, session b02ab3e6 (the reference build).

### NL-64 Live: plain Drums scored no accents or ghosts on Trippin SP Spike

Rule: a bot on plain Drums over Trippin SP Spike (9 accents, 34 ghosts) counted 0 of each and scored 248,550; on Pro Drums it hit 9 and 34 and scored 290,975, Hydra's Pro Drums score.
Label: Proven in a live run
Evidence: the result files hydra-data/ch-mcp-runs/2026-10-28/l1/bot/scorestats-Trippin_SP_Spike-20261028-210052.json (Drums) and -212754.json (ProDrums), both outside the repo, run 2026-10-28.
Game code (6142): RVA `0x20EFEE0` (NL-62).
Hydra: `ChartReading::prodrums` in src/parse/chart_reading.h line 24.
Ruling: as NL-62.
Found: 2026-10-28, session 6a549de0.

### NL-65 The same clear applies to a .mid on plain Drums

Rule: the builder picks the plain-Drums fold and clear by the instrument byte alone, and nothing on that path tests whether the chart came from a .mid or a .chart. So a .mid on plain Drums loses its ghost and accent marks and has its cymbals folded to toms, the same as a .chart. This is read from the code; no .mid run on plain Drums has been made.
Label: Proven in the game's code
Evidence: in the builder, `code/6142/note_builder_20D2EA0.asm` lines 245 to 253, the clear is chosen by the instrument byte alone: anything but 9 runs the fold and then the clear. That byte is the first byte of the struct (TypeDefIndex 8636, NL-73) the builder's argument points at (line 36 loads it from r14), not a field of the song. No call in the builder goes to SongEntry.get_IsMIDIChart (`0x3607D0`), the method that tests whether chartName ends in ".mid" (dump.cs line 11270). The two steps test no format either. Read with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) on 2026-11-26, the fold 0x20F16E0 and the clear 0x20EFEE0 each call only List.get_Item and two runtime helpers (0x2F609B0 and 0x2F60C50), and loop over the note list editing flag bits (`code/6142/plain_drums_20EFEE0.asm` lines 17 to 28). A direct-call byte scan of the DLL on 2026-11-26, whose script was not kept, found four callers of the builder: 0x208986 in the BasePlayer method 0x208870 (dump.cs line 48929), 0x235C9E in a GlobalVariables method 0x235AD0, and 0xFEBBE8 and 0xFEBD65 in two generic constructors (dump.cs lines 531574 to 531578). The same scan found get_IsMIDIChart called only from the SongEntry methods 0x35B5D0 and 0x35C110, and none of the four callers calls it directly. In 0x208870 the struct comes from the GameManager method 0xB83B0; in 0x235AD0 the struct constructor 0x2164780 builds it from the byte at +0x10 of an object the method holds. Both parsers end in the same finalizer (NL-34). Not read: the two generic constructors beyond their call, and where 0x235AD0's byte comes from. The live run is still owed (see the live-checks page).
Game code (6142): the builder `0x20D2EA0`, the fold `0x20F16E0`, the clear `0x20EFEE0`, SongEntry.get_IsMIDIChart `0x3607D0`, and `0x215C320`.
Hydra: as NL-62.
Ruling: as NL-62.
Found: 2026-10-28, session 6a549de0; the builder lines cited 2026-11-08, session 77057df2 (docs-gaps search); the callers and the two steps read 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-66 On plain Drums every cymbal becomes its tom

Rule: the fold shifts the lane mask right by 3 for any note with a cymbal bit, so each cymbal lands on its tom; Hydra counts no cymbal unless Pro Drums is on.
Label: Proven in the game's code
Evidence: `code/6142/fold_20F16E0.asm` lines 25 and 26 (the cymbal-bit test) and 33 to 35 (the shift and store).
Game code (6142): RVA `0x20F16E0`, the listing above.
Hydra: `cymbal_counts` in src/core/song.cpp line 74 returns true only when Pro Drums is on.
Ruling: none needed: same rule.
Found: 2026-10-30, session b02ab3e6 (the reference build); Hydra side checked by writer W1.

### NL-67 Keyboard presses never register accents or ghosts

Rule: a key press scores accents and ghosts as plain notes; the bot's presses register them.
Label: Proven in a live run
Evidence: tools/ch_probe/experiments/results/overlay-spike/run1_cal0_scorestats.json (2026-10-29, Pro Drums, keyboard): accents 0 of 9, ghosts 0 of 34, notes 1,257 of 1,257. One run. The mechanism (a per-lane velocity compared with a threshold) is unchecked: docs/audit/drum-lanes/f20de770.asm was not read for it.
Game code (6142): not found: the press-velocity path was not read.
Hydra: none: Hydra scores a perfect player.
Ruling: none found.
Found: 2026-10-28, session 6a549de0.

## Unmodelled modifiers

### NL-68 The drum build calls three more modifier steps after the shuffle

Rule: after the shuffle the builder calls `0x20F1900` when modifier bit 0x20 is set, `0x20F1250` for bit 4 and `0x20F06A0` for bit 8; Hydra models only Double Kick and Note Shuffle.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/builder_20d2ea0.asm lines 260 to 277; docs/audit/note-shuffle/step0/open2/f20d2ea0_build.asm lines 163 to 168 show a second call to `0x20F1900` on the non-drum path.
Game code (6142): builder RVA `0x20D2EA0`, the listings above.
Hydra: no owner: src/parse and src/core hold only `mode_bass2x_` and the Note Shuffle switch.
Ruling: none found.
Found: 2026-10-08, the Note Shuffle plan (line 51).

### NL-69 What those three modifier steps do

Rule: bit 0x20 mirrors the notes, bit 4 removes every note whose lane word is exactly 1 (the kick, on drums), and bit 8 turns each tick into one lane-1 note (one kick, on drums). On drums the mirror moves red to the green tom, the yellow tom to the blue tom, the blue tom to the yellow tom and the green tom to red, leaves the kick, and skips a note whose lane word is exactly 0xF; it then moves the cymbals by the chord's pattern. Hydra models none of the three. The modifiers' names in the game's menu were not looked up.
Label: Proven in the game's code
Evidence: `code/6142/modifier_step_20F1900.asm` takes the instrument and jumps through a 15-entry table; instruments 6 and 9 take the drum branch (its note beside it gives the table read from the DLL). Lines 182 to 196 move the toms and skip the 0xF word (lines 183 and 184), and lines 231 to 259 move the cymbals: a yellow cymbal becomes green, or blue when the chord has a green tom; a blue cymbal stays, or becomes yellow when the chord has a blue tom; a green cymbal becomes yellow, or blue when the chord has a yellow tom. `code/6142/modifier_step_20F1250.asm` lines 36 to 56 null every note whose lane word is 1, and line 98 calls RemoveAll. `code/6142/modifier_step_20F06A0.asm` lines 41 to 68 set every note's lane word to 1 and keep one note per tick, and line 113 calls RemoveAll. The RemoveAll predicate, 0x6D5CB0, tests that the item is null (read by a fresh check, docs/audit/2026-11-08-clone-hero-unknowns/checker-verdicts.md line 6; its listing is not kept). The tie from each bit to its step is in `code/6142/note_builder_20D2EA0.asm`: line 260 tests the register bl against 0x20 before the call to `0x20F1900` at line 265, line 266 tests 4 before the call to `0x20F1250` at line 271, and line 272 tests 8 before the call to `0x20F06A0` at line 277. That bl holds the modifier word is not shown. Lines 163 to 168 call `0x20F1900` under the same 0x20 test on another branch, which was not examined.
Game code (6142): the three steps, RVAs `0x20F1900`, `0x20F1250` and `0x20F06A0`, the listings above.
Hydra: no owner: src/parse and src/core hold only `mode_bass2x_` and the Note Shuffle switch, so a chart played with any of the three scores differently in the game.
Ruling: none found.
Found: 2026-10-30, session b02ab3e6 (the reference build); the three steps read 2026-11-08, session 77057df2.

### NL-73 A builder step rewrites yellow toms and blue cymbals when one byte is 3

Rule: when a byte the builder reads equals 3, it runs 0x20F0320 after the 2x-kick removal. That step moves a yellow tom to the blue tom, or to red when the chord already holds a blue tom or blue cymbal. It moves a blue cymbal to the green cymbal, or to the yellow cymbal when the chord already holds a green tom or green cymbal. It is not the 2x-kick drop, despite its file name. The byte is the chart kind, and 3 is FiveLaneDrums, so the step runs only when a drum chart is built for the game's five-lane drums mode. Hydra has no five-lane mode, so four-lane play never meets this step.
Label: Proven in the game's code
Evidence: the step's listing, `code/6142/two_x_kick_drop_20F0320.asm`, reads each note's +0x80 lane mask. Line 29 tests for 4 (the yellow tom); lines 39 to 51 read the chord's pattern through 0x214BCD0 (the OR of its notes' lane masks, NL-46) and test bits 8 and 0x40; line 60 writes 8 and line 70 writes 2. Line 73 tests for 0x40 (the blue cymbal); lines 83 to 95 test the pattern for 0x10 and, by a sign test, 0x80; line 104 writes 0x80 and line 113 writes 0x20. The builder `code/6142/note_builder_20D2EA0.asm` loads the byte at offset 2 of the object in r14 at line 50, and lines 237 to 242 call the step only when that byte is 3. The lane bits are NL-50's. The builder is a static method whose first argument, a struct (TypeDefIndex 8636) passed by reference, lands in rdx and then r14 (builder lines 3 and 11). That struct's +0x2 field has the byte enum TypeDefIndex 8309, whose names are not scrambled: Guitar = 0, SixFretGuitar = 1, Drums = 2, FiveLaneDrums = 3 (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 550659 and the enum it names; enum values are not checked).
Game code (6142): the step 0x20F0320 and the builder `0x20D2EA0`, the listings above.
Hydra: no owner: Hydra has no five-lane drum mode and no step like it.
Ruling: none needed: Hydra plays four-lane drums only. Whether Hydra should model five-lane play is a question only if the user raises it.
Found: 2026-11-08, session 77057df2 (docs-gaps search); the byte's enum read 2026-11-08, session 77057df2.

## Side files in a song folder

### NL-70 An expert+.mid beside notes.mid folds the 2x kicks into normal kicks

Rule: some song folders carry an `expert+.mid` next to `notes.mid`. In Synovial's Slipping the `expert+.mid` holds no gem on pitch 95 and 1,217 on pitch 96, which is the 915 normal kicks plus the 302 2x kicks of `notes.mid` (NL-31), with every pad pitch unchanged. So that file puts every 2x kick on the normal kick pitch. When the game is started on a song folder from the command line, it names only `notes.mid` or `notes.chart`, and takes `notes.mid` when both exist, so it plays `notes.mid` there and never opens `expert+.mid`. Whether a song reached from the library can open `expert+.mid` is NL-82.
Label: Proven in the game's code
Evidence: the counts are proven from the game's own files, by the user's answer that a fact counted from them counts as code proof (docs/audit/2026-11-08-clone-hero-unknowns/user-answers.md line 4). The files are C:\Clone Hero\songs\synchotic\Sync Charts\BirdmanExe Drive\Xane60\Synovial\Synovial - Slipping\notes.mid (150,822 bytes, MD5 c0576de352a83439b7fe2657e021a9d0, the same file as the Icebreaker 2023 setlist's copy) and expert+.mid in the same folder (150,822 bytes, MD5 54eaeda21db590fad600e4e63c8f05e7). Both are format 1 with 480 ticks per beat, and track 1 is PART DRUMS. In `notes.mid` it has 302 note-ons on pitch 95, 915 on 96, 712 on 97, 235 on 98, 466 on 99 and 409 on 100, and no tick holds both 95 and 96; in `expert+.mid` it has 0 on 95, 1,217 on 96 and the same pad counts. The counts and how they were made are kept in docs/audit/2026-11-08-clone-hero-unknowns/W3.md, section NL-70; the counting script was not kept, and a fresh check recounted both files and checked the ticks (docs/audit/2026-11-08-clone-hero-unknowns/checker-verdicts.md line 42). The command-line half is read in `code/6142/song_folder_scan_395850.asm`, a CliGameLauncher method whose one direct caller is the launcher's coroutine. Lines 47 to 55 build the folder plus "notes.mid" and the folder plus "notes.chart". Line 81 asks whether notes.mid exists, and if so line 112 stores that path in SongEntry.chartName. Otherwise line 87 asks for notes.chart and line 107 stores it, and with neither the folder is refused (line 90). No other name is built there. No string literal holds "expert+" (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\stringliteral.json, searched for expert+, expert_plus and expertplus), and the Ghidra decompile holds none either. One reader of the ".mid" literal (stringliteral.json line 70855) is read: SongEntry.get_IsMIDIChart (`0x3607D0`, dump.cs line 11270) tests whether chartName ends in ".mid". That the game plays `notes.mid` there is also session 8157f2dc's reading from the 2x kicks it registered (docs/sessions/2026-09-25-8157f2dc.md).
Game code (6142): CliGameLauncher's folder method, RVA `0x395850`, the listing above; SongEntry.chartName and SongEntry.get_IsMIDIChart `0x3607D0`.
Hydra: none: Hydra reads only the notes file.
Ruling: none needed.
Found: 2026-09-25, session 8157f2dc; both files counted 2026-11-08, session 77057df2; the command-line folder method read 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-82 Whether a song reached from the library can open expert+.mid

Rule: the command-line start names only `notes.mid` or `notes.chart` (NL-70). The library scan and the other writers of a song's chart file name are not read, so whether a song picked from the library could ever open `expert+.mid` is not known. Nothing read so far names that file.
Label: Unknown
Evidence: class #1136 (C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142\dump.cs line 60030), whose constructor takes a SongScan, is the likeliest library route; that it is the library scan is inferred from that argument, not read. Its constructor, 0x28B130 (line 60121), fills a two-entry array with "notes.mid" then "notes.chart" (0x28B567 to 0x28B594, read with `tools/ch_mcp/chdis.py` (removed; `git show b205e16ed:tools/ch_mcp/chdis.py`) on 2026-11-26; no listing is kept) and hands it to 0x130BF0, which was not read. A rip-relative byte scan on 2026-11-26, whose script was not kept, found the ".mid" literal loaded by get_IsMIDIChart and by five methods none of which was read: 0x185FD0 (SongSettingsMenu), 0x20CB10 (SubmissionStatsEntry), and 0x27CAE0, 0x282C10 and the static constructor 0x28AEC0 of class #1136. The SongEntry method 0x35C110 (dump.cs line 11291) stores the result of a call to 0x216B0D0 at +0x78 of the object in rdi (0x35C647); whether that object is a SongEntry, so that the store sets chartName, was not read. The .sng container route, where the inner file name comes from the container, was not read either. No string literal holds "expert+" (stringliteral.json, as NL-70 says). Reading 0x130BF0 and the chartName store at 0x35C647 would settle it from code; a run that logs which file the game opens for the Synovial folder after a library start, with the log kept in hydra-data, would settle it live.
Game code (6142): the scan constructor 0x28B130 and 0x130BF0 (not read); SongEntry 0x35C110 (not read).
Hydra: none: Hydra reads only the notes file (NL-70).
Ruling: none needed.
Found: 2026-11-26, session 246b2b4c (the open-blocks code read).

## The first Note Shuffle video

### NL-71 The 2026-10-08 video matched the decoded shuffle on 22 of 22 notes

Rule: a bot run on a 480-resolution .mid with Note Shuffle on scored 180 points more than Hydra's unshuffled number, all from toms that became cymbals. The decoded shuffle (NL-40 to NL-46), fed the file's own ticks, put all 22 of the video chart's notes in their filmed positions. Scaling the ticks to 192 per beat matched 11 of 22, and dropping the rule that a new chord's first note avoids the previous chord's colours matched 5 of 22.
Label: Unknown
Evidence: two scouts in session 6c19d0ef decoded the shuffle separately, and both references put all 22 notes of the video's chart ("turkish man yelling meow at an egg", Expert Pro Drums with 2x Kick and Note Shuffle) where the video shows them; its card (docs/sessions/2026-10-09-6c19d0ef.md) says the run was a bot run and all 22 matched. The same session's own record, which is not kept, gives the score gap: the video scored 2,725 against Hydra's 2,545 for the unshuffled chart, because the shuffle turned seven toms into cymbals, two hit at 1x and five at 2x, which is exactly 180. Session cfb6f1fa (2026-10-08) then ran the three probe checks against the same video: the file's own ticks match 22 of 22, ticks scaled to 192 per beat match 11 of 22, and dropping the previous-colours rule matches 5 of 22. Its card (docs/sessions/2026-10-09-cfb6f1fa.md) records all three results. The video is C:/Users/Patrick/Videos/2026-10-08 21-52-37.mp4 (it exists today; the reference build did not watch it). One probe is committed: `docs/audit/note-shuffle/probes/order_probe.py` (removed; `git show 24e2e2541:docs/audit/note-shuffle/probes/order_probe.py`) runs the reference on the video chart with each chord's notes in lane order and in reverse, and with the ticks rescaled from 480 to 192 per beat (its header, lines 1 to 9). Its header asks whether the 22-tick check can tell chord orders apart. Its output is kept as docs/audit/2026-11-08-clone-hero-unknowns/W5-order_probe-output.txt (2026-11-08): every chord order it tries (lane order, reverse, and kick first with the pads reversed) matches 22 of 22 with the file's own ticks and 11 of 22 with the ticks scaled to 192 per beat. So the check cannot tell chord orders apart. That output confirms the 22 and 11 counts against the filmed positions typed into the probe itself (lines 17 to 23), not against the video. No committed script makes the 5-of-22 check. A local video is not a record (README, "What a block may cite"), so the live half needs a run with kept output. A code read on 2026-11-26 could not settle it either, because what a video showed is not in the game's code. Hydra's test of these 22 chords types its expected rows in from the video's frames, so the 22-of-22 match is only as good as those typed rows. What would settle it: a bot run with Note Shuffle on whose note positions the run tool logs from the game, kept in hydra-data, compared with `apply_note_shuffle`.
Game code (6142): not found: a filmed run, not code; the algorithm is NL-40 to NL-46.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp line 106 is checked against this video's chords by the test "Note Shuffle: the gameplay video's chart shuffles into the chords the game showed" in tests/test_note_shuffle.cpp line 366.
Ruling: none needed.
Found: 2026-10-08, session 6c19d0ef; the order probe cited 2026-11-08, session 77057df2 (docs-gaps search); looked at again 2026-11-26, session 246b2b4c (the open-blocks code read).

### NL-72 The previous chord's tick starts at 0, so a first note on tick 0 joins a chord

Rule: the shuffle's "previous tick" starts at 0 and is set to each shuffled note's tick after it, so the first non-kick note reads as part of the same chord when it sits on tick 0.
Label: Proven in the game's code
Evidence: docs/audit/note-shuffle/step0/open34/shuffle_20f0c30.asm line 40 zeroes r13, and no line between it and line 209 writes r13. Line 209 compares r13 with the note's tick, the same-chord test. Line 211 reuses r13 for the pattern, and lines 318 and 319 load the note's tick into it for the next note. The reference script `docs/audit/note-shuffle/probes/capped/shuffle_ref_capped.py` (removed; `git show 24e2e2541:docs/audit/note-shuffle/probes/capped/shuffle_ref_capped.py`), which an earlier check leaned on, says on line 5 that it was not verified against the game.
Game code (6142): RVA `0x20F0C30`, the listing above.
Hydra: `apply_note_shuffle` in src/parse/note_shuffle.cpp lines 140 (starts at 0), 146 (the test) and 179 (set after each note).
Ruling: none needed: same rule.
Found: 2026-10-31, session b478542c.

## Rows waiting on a live run

NL-12, NL-13, NL-16, NL-19, NL-28, NL-30, NL-31, NL-32, NL-34, NL-35, NL-39, NL-52, NL-57, NL-58, NL-65, NL-69, NL-71. Each is listed on the live-checks page.

## Open splits

NL-04 (Q-13), NL-32 (Q-14). Each is written up on the questions page.
