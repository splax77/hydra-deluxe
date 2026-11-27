# Live checks

This page lists the rows only a run of the real game can settle.
It describes build 1.1 (v1.1.0.6142) unless a check names build 1.0.
Last write-back: 2026-11-26.

Each check gives its row id, the question in one line, what a pass and a fail look like, and whether a bot run is enough or the run needs Star Power activation and a menu start. The Star Power plan, `docs/superpowers/plans/2026-10-30-ch-mcp-star-power-and-song-start.md` (removed; `git show 6804353f:docs/superpowers/plans/2026-10-30-ch-mcp-star-power-and-song-start.md`), took its live steps from this list. Where one entry covers two or three rows, they share one run.

A "bot run" is a song the game's own bot plays from a command-line start; the bot never gains or spends Star Power. A "menu start" is a song started from the game's menus. The entries below say when they need one, which is mostly for a modifier or for key-press play.

## First: the Ladies Talk fill check (FL-27)

**FL-27.** Question: does Clone Hero offer a fill inside the second drum solo of "Ladies Talk", where no fill is written? The check is still open. The Star Power plan planned the run as its step LS3, and that plan has left the repo, so read the step with `git show 6804353f:docs/superpowers/plans/2026-10-30-ch-mcp-star-power-and-song-start.md`.

The chart is `testdata/input/common/IB24/T6/Senri Kawaguchi - Ladies Talk [Kiyo Sen] (Drumeo Performance)/notes.mid`, at 480 ticks a beat. Both sources agree on the ticks. In the chart, the last written fill before the gap runs from tick 131,520 to 132,960, the next from 191,760 to 193,200, and the solo from 140,400 to 186,480. LS3 reads them from Hydra's score file: the fill before the solo ends on chord 1019 at tick 132,960 (114,628.9 ms, measure m76), and the fill after ends on chord 1514 at tick 193,200 (166,546.0 ms, m108). LS3's window is those two times moved inward, 114,778.9 to 166,544.0 ms.

Pass: no Star Power flip inside the window, although Star Power is ready there with the flag clear. Fail: a flip inside it. Needs Star Power and a menu start: the bot never activates, and the flip comes from the game's press handler at a flagged note.

## Page 1: reading a chart

**CR-01.** The game keeps the last notes file in the folder's listing order, so which file wins on this machine's disk? Make a folder holding a different notes.mid and notes.chart. Pass (agrees with Hydra): the game loads notes.mid (ch_notes shows its chart). Fail (Q-87 matters on this disk): it loads notes.chart. A bot run is enough.

**CR-02.** Does the game find a .sng's chart stored as "Notes.Mid"? The code says no. Pass (as the code says): the song is missing or has no chart. Fail: it loads. Needs a crafted .sng; a bot run is enough.

**CR-16.** Does the game find drums when a track's only drum name comes after tick 0, or when "PART DRUMS" is followed by "Drums" at tick 0? The code says no to both. Pass (as the code says): no drum track for either chart. Fail: the drum highway has notes. Use crafted copies of one chart; a bot run is enough.

**CR-55.** Does the game read a .srb whose notes name has been changed to something other than notes.mid? Pass: it loads as MIDI. Fail: it refuses, or reads it as a text chart. Needs a crafted copy of a shipped .srb started in the game; no Star Power.

**CR-58.** Two .chart notes written in reverse tick order. Pass: the game hits them in tick order (ch_notes). Fail: file order. A bot run is enough.

**CR-56.** A .chart with "B 0" in its SyncTrack, and another with a time signature of 0. Pass: the run shows what the game does with each: the song missing from the list, a load error, or the song playing. A bot start is enough.

**CR-24.** Does [coda] or a text holding _ENDOFSONG change the song length or score? Pass: no change. Fail: a change. A bot start is enough.

**CR-34.** Nested .chart solos (solo 0, solo 100, soloend 200, soloend 300, notes at 150 and 250). Pass: both notes earn the solo bonus (solo_bonus_total in scorestats.json). Fail: only the 150 note. A bot run is enough.

**CR-44.** Vocals running past the last drum note, no end event, short audio. Pass: songLength follows the drums (the game's code). Fail: it follows the vocals. A bot start is enough.

## Page 2: building the note list

**NL-12.** The code proves the text read does not trim; left open is whether any other writer of the text field edits it. The dynamics tag with a trailing space. Pass: ghost_notes_total is 0. Fail: it counts. A bot run on Pro Drums is enough.

**NL-13.** The code proves the track reader keeps file order; left open is a sort or insert through an interface call, or a write through a span. A note and the dynamics tag on one tick, tag second. Pass: the note scores plain. Fail: it scores its mark. A bot run is enough.

**NL-16.** A merged kick carrying both a ghost and an accent. Pass: it counts as an accent only. Fail: a ghost, or both. A bot run is enough only with the per-note hook on; the score does not show it.

**NL-19.** `E [mix 3 drums0d]` with spaces in a .chart. Pass: the pads flip in the game (compare lanes in ch_notes). Fail: no flip. A bot run is enough.

**NL-28.** The code gives the filmed result, but no kept run records it. Songs F1 (.mid) and F2 (.chart), 2x kick off and on. Pass: total_notes is 11 with it off and 14 with it on. Fail: any other count. Needs a menu start (2x kick is a modifier); it can share the NL-30 run.

**NL-30.** A 2x kick and a normal kick on one tick in both file orders, 2x off and on. Pass: total_notes and score equal Hydra's for both orders. A bot run is enough.

**NL-31.** Does the kick key score a 2x-kick gem? Synovial's Slipping with 2x kick on, the kicks played with the virtual kit's kick and the per-note hook on. Pass: every 2x-kick gem is hit by a kick press. Fail: a 2x gem is missed or needs another key. A bot run is not enough, because it does not show which key hit the note.

**NL-32.** Two red note-ons on one tick, velocity 127 then 1, under the tag. Pass: one red note with both marks counted (accent and ghost totals). Fail: only the first mark. A bot run is enough.

**NL-34.** A .chart chord written against colour order, Note Shuffle on. Pass: the shuffled pads match the colour-order row. Fail: the file-order row. Needs a menu start (Note Shuffle is a modifier).

**NL-35.** Does the game store and score a three-pad chord? A chart with three-pad chords, such as Hot Sexy Girls. Pass: total_notes equals the chart's note count and a full combo is possible. Fail: total_notes is lower, or the chord cannot be hit whole. A bot run is enough.

**NL-39.** Can the game flam a .chart note? The .mid flam cases of NL-37 and NL-38 are now read in the game's code, and so is the builder step that copies chart flag 256 into the flam flag, so only a .chart writer of flag 256 is left. Pass: a .chart with single-pad chords gives the same total_notes as its note count, so no chord gets a copy. Fail: total_notes is higher. A bot run is enough.

**NL-52.** The filmed Note Shuffle runs of 2026-10-09 left no result file. Songs A1, A2, C2, D2 and E with Note Shuffle and Pro Drums on. Pass: A1 and A2 show their own resolution's row, C2 and D2 match their predicted chords, and E scores 19,925 with 5 stars on 106 notes. Fail: any other row or score. Needs a menu start (Note Shuffle is a modifier), with the result files kept.

**NL-57.** How the game draws a lane under Note Shuffle (Glide at 1:51.110). Pass or fail is what a human sees: only blue, or both columns. Needs a menu start with the user's song (search to reach it).

**NL-58.** A .mid lane whose first note starts late. Needs a human looking at the highway; a bot cannot show it.

**NL-65.** A .mid with the tag, velocity-1 and -127 notes, plain Drums then Pro Drums. Pass: the plain-Drums totals are 0 and the score gap equals the dynamics notes' points. Fail: no gap. A bot run is enough.

**NL-69.** What modifier bits 0x20, 4 and 8 do to the notes. Compare the note list with the modifier on and off. Needs a menu start (modifier selection).

**NL-71.** Does the game's Note Shuffle put each note where `apply_note_shuffle` puts it? Play a chart with Note Shuffle on and log each note's pads from the game with the run tool (ch_notes), not from a video, and keep the log in hydra-data. Pass: every logged chord matches Hydra's shuffled chord at its tick. Fail: any chord differs. Needs a menu start (Note Shuffle is a modifier).

## Page 3: timing

**TM-02.** Question: does `delay = 0.5` read as 500 ms? Pass: `+0x24` of the song metadata reads 500. Bot run, menu start only.

**TM-03.** Question: does `Offset = 0.2504` read as 251 ms? Pass: 251 at `+0x24`. Bot run.

**TM-22, TM-27 and TM-70.** Question: where is the hit/miss boundary on notes with gaps of 75 and 120 ms? LS-E run 1 of 2026-11-07 answered the 170 ms case: on notes with an 85.72 ms side, the check holds a press to that side, judged about one frame after the player's clock read (TM-26, TM-27, SP-47). Pass: at half the stored window (48.1 and about 71.0 ms) once that frame is allowed for. Fail: 85 ms for all. A bot run does not measure the two sides: a bot's window opens at the note's own time and runs a whole window late (TM-72). So the run needs a human player on the virtual kit (human=True); no Star Power.

**TM-16.** Question: how long after a press does the frame that judges it run? The code shows the on-screen accuracy is the note's time minus that frame's songTime, with no press time stamp in it. Pass: for each press at a known kit time, the stored `+0xC4` and that frame's songTime are logged, and the gap is measured. A human player on the virtual kit (human=True) is needed, because a bot presses from the game's own clock; no Star Power.

**TM-32.** Question: does the menu's Precision Mode set bit 0x1000, and does the window poll read 50.44 to 84.89 ms? The code now shows the leaderboard filter keeps the entry and 4096 is named "Precision Mode"; left open is that the menu's profile is the one the engine is built from, and the live window. Pass: `#8288+0x198` holds 0x1000 and the half-window is 25.22 to 42.44 ms. Fail: the bit is clear. Needs a menu start; bot run; no Star Power.

**TM-36.** Question: does video calibration move anything that judges a hit? Needs a human or an audio and video capture; a bot cannot tell.

**TM-40 and TM-43.** Question: at song_speed 50 and 200, do the window values and clock+0x38 against the audio position match the 100% run? Bot run with a menu start; no Star Power.

**TM-73.** Question: with cymbals not folded onto toms (TM-46), does pressing the tom key and the cymbal key of one colour for a single cymbal gem count the gem as hit? Read the gem's hit or miss and the overhit count after each such press. Pass for "the gem is hit": the hit count rises with the gem and the combo breaks once from the overhit. Pass for "the gem is missed": the gem counts as missed. Needs key presses on a song the tools start, on a chart with single cymbal gems and no tom note near them; a bot run cannot press two keys for one gem. TM-46's own rule is proven in code and needs no run.

## Page 4: fills

FL-27, the Ladies Talk check, is the first entry on this page.

**FL-18.** Question: does the game skip a fill on the song's last chord a few ticks before the final measure line? Pass: no 0x800 flag on that chord. Fail: flagged. Chart load and a snapshot.

**FL-24.** Question: how far early can a fill-end hit be and still summon the fill when Star Power comes ready just after the deadline? Pass: the fill is offered up to 85 ms. Fail: it stops earlier. Needs Star Power activation and a menu start, key-played.

**FL-25.** Question: did the plain deadline clear Trippin path 3's E0 fill at tick 34944? The three saved watch logs show the meter's first reading at half 4.0 to 6.5 ms after that fill's deadline (in run 2b the rise falls between 0.5 ms before and 5.5 ms after), which fits the deadline (FL-25 on page 4), but no run read the fill's own flag or the game's fill start. Pass: a repeat with the fill watched shows its flag cleared at the hit of the tick-34176 note. Fail: the flag stays set after that hit, or clears at some other moment. Bot run is enough to watch the flag; activation not needed.

**FL-28.** Question: does a chart whose only written fill lands on no chord get generated fills? Pass: none appear (the listing). Fail: generated fills appear. A probe chart, a chart load and a snapshot of the 0x800 flags are enough; no Star Power activation.

**FL-54.** Question: what does the game draw for a fill while Star Power can be activated, besides the fill-end note's colour change (FL-32), and how does that note look? Pass: a capture shows the fill-end note's look, with its frame time against the note's tick, and shows whether any lane or span effect appears. Bot run with a capture, Star Power at half or more and off.

## Page 5: Star Power

**SP-18.** Question: can a button activate drums Star Power? Eight runs of 2026-11-06 to 2026-11-08 showed that pad hits off a fill never activate, so only the buttons are left. Pass: with Star Power banked, pressing Select, pressing Start, or an empty pad press never activates; fail: Star Power turns on. Needs Star Power banked and a menu start (key-press run).

**SP-24.** Question: when a phrase overfills the meter during Star Power, does the end move to one full bar after the collecting moment? Pass: meter stops at +0x1B0 and the end equals collecting time plus a full bar; fail: the end keeps extending or does not move. Needs Star Power activation with four phrases banked and a fifth collected, and a menu start.

**SP-26 and SP-37.** Question: on an early squeeze-out, is the game's meter already empty when Star Power ends, as its code reads? Pass: the sp_watch rows show the meter at or within one tick's drain of 0 in the last row before the flag clears; fail: the meter still holds a remainder, such as Hydra's 0.125 bars, when the flag clears. Needs Star Power activation on a chart with an early squeeze-out, the sp_watch meter rows around the end, and a menu start.

**SP-32.** Question: how far is Hydra's whole-tick end from the game's stored end on a chart whose measure length does not divide evenly? Pass: the game's stored end (+0x120) minus Hydra's end is at least 0 and under one tick; fail: a negative gap or one of a tick or more. Needs Star Power activation and a menu start; the stored end is read live, as in SP-31.

**SP-30.** Question: does a real press ever go through slot 18, the route that can judge a hit at a queued clock between frames? The frame's own press route (slot 21) is read in the game's code and judges at the frame clock. Pass: a hit trace shows every real press judged through slot 21 at a frame clock; fail: a press is judged through slot 18. A bot run with the hit trace is enough.

**SP-31.** Question: does Hydra's end match the game's on more activations and other charts? Pass: game end minus Hydra's end under 5 ms on at least two more activations, one not in 4/4; fail: a larger gap. Needs Star Power activation and a menu start.

**SP-33.** Question: is a note exactly on an SP end, hit exactly on time, doubled? Pass: doubled (Hydra's reading); fail: single. Needs Star Power activation and a menu start.

**SP-37.** Question: do game and Hydra agree on which early or late hits collect a phrase at the SP end? Pass: the meter rises only on the side Hydra's SqIn or SqOut rule says; fail: otherwise. Needs Star Power activation and a menu start.

**SP-46.** Question: does the 1.1 drums screen show the SPBar sprite, the Star Power meter every player holds in the game's code? Pass or fail is what a screenshot shows: a bar whose fill follows the meter amount, or none. Look at a drums screen before and after a phrase is collected. Needs Star Power gained and a menu start.

## Page 6: scoring

**SC-07 and SC-08.** Question: on a run that activates Star Power, do sp_score and combo_score equal Hydra's for the same activation path? Pass: equal; fail: they differ. Needs Star Power activation and a menu start (the bot never gains Star Power).

**SC-41.** Question: when the gems of a chord that crosses a multiplier step are pressed in separate frames, are they scored in press order, so the order changes the score by Hydra's hit-order gain? The per-gem multiplier is read in the game's code (SC-10); the press order is not. Pass: the score gap equals the gain; fail: no gap. A key-press run with a chosen order; no Star Power.

**SC-11.** Question: does the combo carry into the next song of a setlist? Pass: the streak carries; fail: it resets. Needs a menu start and two songs; no Star Power.

**SC-12 and SC-14.** Question: what do the lane bytes (+0x309 to +0x310) and the threshold (+0x2C0) hold for a pad hit hard, a pad hit soft and a key press? Pass: keys give a value that never marks a dynamic, and the marks follow SC-13; fail: otherwise. The key side needs a key-press run; the pad side needs a kit; no Star Power.

**SC-20.** Question: what does the solo bonus pay at its edge cases? Live runs have now shown a full solo, a partly hit solo and one under half, and SC-21's gem count. Three cases are left: a solo hit at exactly half its notes, a hit count whose formula value ends in .5, and a solo whose solo-end note is missed. Pass: solo_bonus_total equals the SC-20 formula in each case. Fail: any other number. Each needs a key-press run that skips chosen notes; no Star Power.

**SC-29.** Question: is the clean-play bonus (engine +0xA4) ever non-zero? The star count is read in the game's code: it leaves out the solo bonus and that bonus, so the two agree with Hydra while it is 0. Pass: +0xA4 reads 0 at the end of a run (a full combo and a run with misses). Fail: it holds a value. A bot run read at the results screen, plus a key-press run with misses; no Star Power.

**SC-30.** Question: which HUD star-bar copy runs (slot 0 at 0.1 times base, or slot 1 at 0.5)? Pass: the StarProgress cutoff array's slot 0 is ceil(0.1 x base); fail: slot 0 is 0. A bot run read after the first frame.

## Page 7: internals

**IN-108.** Question: does `0x20DEEC0` fire only for hit notes? The code shows one route to it, the drum hit's tail after the Hit bit is set (IN-19); other callers through slot 6 were not ruled out. Pass: on a run with misses its calls equal the game's hit-note count in every section. Fail: calls exceed it. A bot never misses, so it needs a key-press run with misses and a menu start; no Star Power.

**IN-21.** Question: do key presses carry a lane value that fails the dynamics threshold? Pass: the lane byte (+0x309 to +0x310) on a key press stays on the failing side of the threshold, and a bot hit passes it. Fail: key presses register accents or ghosts. Needs one bot run and one key-press run with a menu start; no Star Power.

**IN-27.** Question: with Star Power off, does anything clear the flag at +0x130 after a gain sets it? The per-update method clears it only while Star Power is on (GD line 53572); read the other writers and clearers first (xrefs to +0x130). Pass: the flag turns on at every gain and at a clamp, and off where the clearing code says. Fail: it follows some other pattern. A bot never gains meter, so it needs Star Power gains: a key-press run with a phrase that overfills the meter and an activation, from a menu start.

**IN-29.** Question: does `GlobalVariables.currentSongEntry` hold the playing song for the whole song? The song-load method sets it to the song it loads, in the game's code; of fifteen other stores, a pause-menu one sets it to an entry of a song list and a song-select one clears it, and the other thirteen were not read. Pass: read at the start, during a pause and at the end of a song, its checksum equals the song's checksum in `scorestats.json` each time. Fail: null or another song at any read. Needs a menu start, so the pause menu can be opened; no Star Power.

**IN-36.** Question: does the results screen ignore keys after every command-line bot run, and take them after a menu-started run? Pass: keys work after a menu start and not after a bot run. Fail: keys fail after both, or work after both. Needs one bot run and one menu-started run; no Star Power.

**IN-41.** Question: do keys sent with SendInput reach the game's Rewired keyboard map for all eight drum keys, and how long does a pad flash last? The game reads the pads only as Rewired actions, so its code cannot say. Pass: one SendInput key per lane, sent to the game, shows that lane's Rewired action pressed (ch_kit_watch or a trace of the drums input method), and a capture counts the flash's frames. Fail: a lane's key shows no press. Needs the user's typed allow key run; no Star Power.

**IN-44.** Question: do the HitDetection logs stay empty in a real run? The game's code makes both files at start-up with no setting, and writes only entries tagged "GuitarEngine" or "GuitarEngineValidator"; no direct caller of the writers was found. Pass: after a drums song and a guitar song, `HitDetection-Standard.log` and `HitDetection-Validation.log` are still empty. Fail: a song writes lines into either. A bot run is enough; no Star Power.

**IN-112.** Question: does the kick key score a real 2x kick gem? The game gives a 2x kick the kick's pad mask (IN-42). Pass: a run with Double Kick on, on a chart that holds N 32 gems, hits every 2x kick with the kick key, and `scorestats.json` counts them as hit. Fail: a 2x kick is missed. A bot run does not press keys, so it needs a key-press or kit run with the kick; no Star Power.

**IN-110.** Question: does a key sequence through the menus reach a song, with Green and Blue on A and K? Pass: a key-press run from the title screen reaches a loaded song, and its steps are written down. Fail: a step does something else. Needs a menu start with the game in front and the user's typed allow key run; no Star Power. No run presses Space, because the server never opens the control mapper (D272); the game's code reads Space on its release (IN-80).

**IN-111.** Question: with the pause menu open, do the virtual kit's Blue and Yellow move the menu's cursor? The code says Start does nothing there and Red resumes when no confirmation is up (IN-99); the pads move the cursor only when the drums test passes. Pass: a Blue press moves the highlighted item down and a Yellow press moves it up, without resuming. Fail: neither moves it. Needs one human=True run on the virtual kit with a pause before the first note; no Star Power.

**IN-107.** Question: what does build 6142 show on the highway during a big rock ending, a chart with a coda and a written fill after it? Pass: a screen capture of that stretch, which names what is drawn for the ending window. Fail: none; the row records what is seen. Needs a run that can be watched or captured (ch_snapshot); a bot run is enough; no Star Power.

**IN-117.** Question: does a press written into the kit from Rewired's input event (IN-94) reach GetButtonDown in the same frame? The game's code leaves it open, because what Rewired's manager update does after the event was not read (IN-116, IN-117). Pass: a press written in the event delegate shows in the drum engine's read-back in that frame's first engine update. Fail: it shows only at the next frame's first engine update. A bot run does not press, so it needs a kit run that writes the kit in the event delegate and reads the engine's read-back in the same frame; no Star Power.
