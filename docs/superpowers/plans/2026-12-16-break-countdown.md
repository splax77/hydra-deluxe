# Break countdown in the Preview

The Preview gets Clone Hero's break countdown. When more than 10 seconds pass between one note and the next, a ring with a number appears over the highway and counts the seconds down to the next note.

The rules are Clone Hero's, read from build 1.1's code and asset files, and from build 1.0's for Hydra's `1.0 rules` setting. They are blocks IN-123 to IN-127 of `docs/clone-hero/07-internals.md`, with NL-36 of `docs/clone-hero/02-note-list.md` for where a note ends. This plan copies no rule out of those blocks. Each task names the block it builds from, and the executor reads the block.

Nothing here is built yet. This plan changes no code.

## What the user asked for

The request, typed in session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff:

"i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)

The session then described Clone Hero's countdown and asked whether to plan measures only or a switch to seconds too. The user answered:

"create a mock design before planning anything" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)

The session showed a mockup that counted measures. The user answered:

"make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)

The proposal the user then answered, copied whole from the session's transcript:

> The mockup now counts seconds, and it's reloaded in your Browser pane. It follows the rule Clone Hero uses when its measure countdown is turned off: whole seconds, rounded to the nearest.
>
> In Lunaris it starts at 16 and counts down to 3. It switches to 2 partway through the fade and is gone with 2 seconds left, so you never see 1 or 0.
>
> I also replaced the **Last measure** button with **5 seconds left**. The ring, size, position, beat pulse and fade haven't changed.
>
> Should I write the plan from this version?

The user's answer:

"Write the plan" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)

The mockup is `docs/mockups/break-countdown/preview-countdown.html`. It is a picture of the idea, not a spec. Where it and Clone Hero's blocks differ, this plan follows the blocks, because the request says to replicate Clone Hero.

## How it works, in plain words

Three things have to exist before anything can be drawn.

First, Hydra has to know where each drum note ends. Clone Hero measures a gap from the latest note end so far, and a note's end is its start plus its written length when that length is above a small cutoff (IN-123, NL-36). It stores the break from the end of the note just before the gap, which is the same moment unless an earlier, longer note is still ringing (IN-123). Hydra reads the lengths today but keeps only the latest end of a whole section. Task T1 keeps two ends for every drum chord: its latest end, and the end of its last note in the file (P26).

Second, Hydra has to know where a big rock ending sits, because one inside a gap cuts the gap in two (IN-123). The chart reader already finds these fills and throws their start and end away. Task T1 keeps them.

Third, Hydra needs the list of breaks. Task T2 builds it from the notes, the note ends and the endings, by IN-123.

Then task T3 works out what the countdown shows at one moment: the number, how full the ring is, how solid it is, and how far through the beat the pulse is (IN-125). Task T4 draws it (IN-126).

One thing in IN-124 is not built, because no screen can show it. The game takes the countdown down a fraction of a second before the next note. By then the countdown has been fully faded for almost two seconds (premise P9). So this plan builds no take-down time, and row O8 of the owner map is not used.

### Under the `1.0 rules` setting

Build 1.0's countdown follows different rules (IN-127), and the 2026-12-14 ruling says the 1.0 setting models 1.0: "yes the 1.0 setting shoud accuartely model 1.0 behvaior. the default should match the behavior in the latest version of clone hero. i am overturning the previous ruling" (session 2a1bdb5f). So with `1.0 rules` on, the Preview follows IN-127 for when the countdown shows, what number it shows, how it fades, the missing beat pulse, and how the ring looks (a plain disc, T4). With it off, which is the default, it follows 1.1. What a user sees change on Lunaris: the countdown appears 0.2 seconds later, and the number is rounded down, so the first number is 15 instead of 16 and 2 stays up for the whole fade.

## Rules this plan obeys and does not restate

A screen decides nothing; every value it shows is the engine's. That is rule 15 and the paragraph under it, `docs/agents/agent-rules.md` line 23. So the break list lives in `src/core`, the countdown's values in `src/app`, and the drawing code only draws.

A Clone Hero fact goes on its page in the same commit as the work that found it (`docs/clone-hero/README.md` line 80). T1 to T4 report the new Hydra owners, and the main session writes them into the "Hydra:" lines of IN-123 to IN-127.

Which GUI check a screen change needs is the first section of `docs/agents/ui-testing.md` (line 5). The main session runs it on the reviewed join.

Tests follow `docs/agents/test-rubric.md`. Every chart a test uses is a real file or a file the test writes for the real reader. No test works an expected value out a second time.

Agents do not build or run built tests (agent rule 14). Every test below is written by the task's executor and run by the main session after review.

## Tasks

T2 follows T1. T3 follows T2. T4 follows T3. T6 exists only if question 1's answer asks for it.

### T1: Keep each drum chord's end, and each big rock ending

Uses owner rows O2, O3 and O4, and premises P3 to P8, P1b and P26 (unchecked; this task settles it).

For O2, both chart readers keep, for every drum chord, the latest end among its notes. A note's end is its start plus its written length, and the length counts only when it is above the cutoff. The cutoff comes from song.ini's `sustain_cutoff_threshold` through `read_song_ini_keys`, and from NL-36's two defaults when the key is absent. All of this is NL-36 and IN-123; the executor builds from those blocks and makes no rule of its own. The end is kept as a tick on the chord's record in `Song::sequence`. The record also keeps the end of the chord's last note in the file's order, because the game stores each break's start from the end of the last note before the gap (IN-123), and that is the chord's latest end only when its notes end together. Whether the game's note list keeps the file's order inside a chord is premise P26. The executor reads it first, from the chart reader's listings in `docs/clone-hero/code/6142/`, and stops and reports if the order is not the file's.

Under `FillDeadlineRule::Ch10` the end follows IN-127 instead: no song.ini cutoff, every `.chart` length counts, a `.mid` length counts only above a third of the resolution, and the chord's end is that of its note written first in the file. The readers already take the version setting for their fills, and the same value picks the case here.

For O3 and O4, `place_authored_fills` keeps each fill it skips for the coda, as a start tick and an end tick, in a list on `Song` beside `coda_skipped_fill`. It adds no test of its own: the fills in the list are exactly the fills the existing skip test skips, under each Clone Hero version setting.

Acceptance criteria, each a test in `tests/` on a chart the test writes for the real reader:

- A `.chart` drum note with a length above the cutoff gives its chord an end later than its start by that length. A note with length 0 gives an end equal to its start. (`test_note_ends`: fails if the length is dropped or always kept.)
- A `.mid` drum note shorter than NL-36's `.mid` default cutoff gives an end equal to its start, and a longer one keeps its length. The test reads the cutoff's two sides from the resolution the test wrote, not from a typed number. (Fails if the `.chart` default is used for `.mid`.)
- With `sustain_cutoff_threshold` set in the test's song.ini, both readers use that value instead of their default. (Fails if the key is not read.)
- A chord of several notes takes the latest of their ends as its latest end, and the end of its last-written note as its last-note end. A chord whose first note is long and whose last note is short has the two ends apart. (Fails if one value is kept for both.)
- Under `Ch10`, a chord whose first written note is short and whose second is long ends at the short one, and the same chart under `Ch11` ends at the long one. A song.ini cutoff changes nothing under `Ch10`. A `.mid` length exactly one tick above a third of the resolution counts under `Ch10` and does not under `Ch11`. (Fails if one rule is used for both.)
- For a chart with a coda and fills before, on and after it, the kept list holds exactly the fills the reader did not place, under `FillDeadlineRule::Ch11` and under `FillDeadlineRule::Ch10`. The test compares the list with the fills missing from the placed ones; it does not restate the skip rule. (Fails if the list and the skip disagree for either rule.)
- A chart with no coda keeps an empty list, and `coda_skipped_fill` still reads as it did.

### T2: Build the list of breaks

Uses owner rows O1 and O5, T1's two results, and premises P1, P1b, P1c, P2, P10 and P11.

A new file in `src/core` holds the one owner of "where are this song's breaks". It takes the song and returns the breaks in order, each a start and an end in milliseconds of played time. It follows IN-123 and `docs/clone-hero/code/6142/break_list_build_20D4440.md` and adds nothing to them. Times come from each chord's `Timecode` (O1), so they are already at the song's speed (P10).

Under Clone Hero's rules a gap is measured from the latest end so far to the next note's start, but the break starts at the last-note end of the chord just before the gap, and its end is that start plus the measured length (IN-123, premises P1b and P1c). The two agree unless an earlier chord is still ringing, and then the break ends before the next note. The list keeps exactly that start and end, and T3 reads them as they are.

Under `1.0 rules` the list follows IN-127 instead. The gap runs from the last chord's own end, an ending splits nothing, and a gap counts only when the next note is at least 10 seconds after the moment 0.2 seconds past that end. The game tests this once a frame, so the exact edge moves with the frame; Hydra uses the first possible moment. Each break carries when it starts showing beside its start and end: under 1.1 that is its start, and under 1.0 it is 0.2 seconds later. The list takes the version setting as a `FillDeadlineRule`, the way `build_preview_scene` already does (P23).

The list is built from the chords the Preview draws, so it follows the chosen difficulty, 2x kick and Note Shuffle as they do. That matches the game only if its break builder runs after those changes (premise P28, unchecked). The executor's first step in this task reads the order in `docs/clone-hero/code/6142/note_builder_20D2EA0.asm` (the break builder's call at 0x20D3512 against the drum path's transforms) and stops and reports if the break builder runs before them.

Which songs get a break list is question 1. Until its answer changes this, the list is built for songs under Clone Hero's rules.

Acceptance criteria, each a test in `tests/test_break_list.cpp` on a chart the test writes, unless it names Lunaris:

- A gap of exactly 10 seconds makes no break. A gap one tick longer makes one, from the earlier note's end to the later note's start. The test takes the 10 seconds from the owner's named constant.
- A long intro makes a break that starts at 0. Nothing after the last note makes a break.
- A long note just before a gap moves the break's start to that note's end. A long note whose end leaves 10 seconds or less makes no break. (Fails if the start is the note's onset.)
- The gap is measured from the latest end, the break is stored from the last note's end: a long note followed by a short one, both before the gap, gives a break that starts at the short note's end, is as long as the gap from the long note's end, and so ends before the next note by the difference. The same chart with the short note's end equal to the long note's gives a break that ends at the next note. A gap that is longer than 10 seconds from the short note's end but not from the long note's end makes no break. (Fails if the start or the length uses the other end.)
- A big rock ending inside a gap makes two parts. Each part is a break only when it alone is longer than 10 seconds; the test has one chart where both parts pass, one where only one passes, and one where neither does. An ordinary Star Power fill inside a gap changes nothing.
- At half speed, a gap that is too short at full speed becomes a break, and the break's times are played seconds. (Fails if the gap is measured in the file's seconds.)
- Lunaris (`testdata/input`, P13) has one break between tick 40704 and tick 45024, and its start and end equal those two chords' own times.
- Under `1.0 rules`: a gap a tick over 10 seconds and under 10.2 makes no break, though it makes one under 1.1. A gap well over 10.2 makes one that starts showing 0.2 seconds after it starts. A long note followed by a short one starts the break at the short note's end. An ending inside a gap splits nothing.
- A chart with no drum notes, and one with no song length, gives an empty list or the same list as with a length, and nothing crashes.
- Per question 1: a Stage Tour chart has no break list (or, if the answer says to show it, T6's tests replace this one).

### T3: Work out what the countdown shows at one moment

Uses owner rows O6, O9, O10, O11 and O12, T2's list, and premises P9, P12, P15b, P16, P19, P20 and P23.

`PreviewScene` gets the song's breaks, filled where the scene is built from the song. A new function beside `build_time_box` in `src/app/preview_view.cpp` answers "what does the countdown show now". It reads the moment from `shown_ms` (O6), like the other boxes, and returns nothing outside a break. Inside one it returns four values, each by IN-125: the whole seconds left, the share of the break still to go, the opacity, and how far the moment is through the current beat. A beat runs between measure lines and strong beats, with weak beats skipped (IN-125). Those lines come from `MeasureIndex::walk`, which tells the three kinds apart (P16). `PreviewScene::beats` (O9) is not used, because it draws a weak beat as a beat. Under `1.0 rules` the number is rounded down and there is no beat value (IN-127).

Acceptance criteria, tests in `tests/test_preview_boxes.cpp` on Lunaris and on charts the test writes:

- Before the break starts showing and from the break's end on, there is no countdown. At the moment it starts showing there is one. The start comes from T2's list under both version settings.
- The number is the seconds left rounded to the nearest whole second: checked just above and just below a half second (P19 says why the exact half is not tested). Under `1.0 rules` the same two moments both give the lower number.
- The ring's share falls evenly from 1 at the break's start, and at any moment equals the time left over the break's length as the break list gives them.
- The opacity is 1 while more than 3 seconds are left, equals the seconds left minus 2 between 3 and 2, and is 0 from 2 seconds left to the break's end. (Three moments in the middle band, so a constant does not pass.)
- The beat share is 0 on a measure line and on a strong beat, rises through the beat, and is back to 0 on the next such line. On a meter that has weak beats, a weak beat does not reset it. Under `1.0 rules` there is none.
- The countdown and the time box describe the same moment: for a playhead before 0 and past the song's length, the countdown is the one for the moment the time box shows.

### T4: Draw the ring and the number

Uses owner rows O13 and O14, T3's values, question 2, and premises P14, P15, P17, P18 and P27.

The sizes live in one pure function in `src/render`, beside the overlay layout: given the highway picture's width and height, it returns the ring's centre, its outer size, its visible size and the number's largest height. The picture is the image the Preview draws the highway into (P14). It stands in for the game's player view, so the ring is centred on it and sized as IN-126's share of its height. The drawing in `src/ui/preview_panel.cpp` follows IN-126 and IN-125: the black disc, the grey rim, the white ring that empties clockwise from the top by T3's share, the rim's tint by T3's beat share, T3's opacity on everything, and the white number. The colours are IN-126's numbers. The font is question 2's answer.

Under `1.0 rules` the look is build 1.0's, by the ruling quoted under "Under the `1.0 rules` setting": a black disc 160 units wide with a thin white edge, 100 units below the centre of its canvas, with no grey rim and no visible emptying (IN-127). IN-127 says how build 1.0 scales that canvas with the window was not read. So T4's first step reads it from the build 1.0 files that IN-127 names, and stops and reports if it cannot be read. It does not pick a size.

The ring is drawn over the highway and under the time, score and drain boxes, so it never hides their text. The countdown gets a label the UI test can read, like the boxes' own.

Acceptance criteria:

- A test of the layout function in `tests/`: at a 1080-high picture the outer size equals IN-126's named constant, at half that height it is half, the visible size keeps IN-126's ratio, and the centre is the picture's centre at two different shapes of picture.
- A test of the `1.0 rules` layout in the same file: at a 1080-high picture the disc's width equals IN-127's 160 units and its centre sits 100 units below the picture's centre, and at half that height both halve. (Fails if the 1.1 ring's size is used, or if the scaling T4 read is not applied.)
- A test in `tests/ui/uitest_preview.cpp`, reading through the Preview's controller as the other tests in that file do: with Lunaris open and the playhead inside its break, the Preview reports a countdown whose number equals T3's value for that moment; with the playhead before the break, and in the last 2 seconds of it, nothing is drawn.
- The main session's window check on the join, by `docs/agents/ui-testing.md`, compares the ring at the break's start, at 5 seconds left and mid-fade with IN-126 and IN-125, checks a narrow window for overlap with the boxes, and lists every visible difference from the mockup for the user.

### T6: The countdown on Stage Tour charts (only if question 1 says to show it)

Waits for: question 1, and an owner-map row for "where does a Stage Tour drum note end", which the map lacks (P21). The main session gets that row from a scout before this task starts. This task then gives a Stage Tour chart its note ends and its break list from that row, with T1's and T2's tests repeated on a Stage Tour chart.

## Owner map

The scout's map, unchanged. Paths in it are under `src/`.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: When in the song (in seconds) does each note of the drum chart sit? | `SongTimestamp::timecode` (`core/song.h` line 35, a `Timecode` from `core/timing.h` line 247) and `Timecode::ms()` (`core/timing.h` line 268). The Preview's copy is `PreviewNote::ms` (`app/preview_view.h` line 50). | `PreviewNote::ms`: "onset, from the song's ms index". `Timecode`: "A point in time in a song, in multiple representations." | found |
| O2: Where does a drum note end, for the "latest note end so far" that IN-123 measures a gap from? | none | IN-123 and `break_list_build_20D4440.md` say the gap starts at the note's end time (+0x30). They do not say what a drum note's end is. | none. I searched `core/model.h` (Chord, ChordNote), `core/song.h`, `app/preview_view.h` and `PreviewNote`, and grepped `src` and `tools` for sustain, length, end and duration. A Hydra drum chord holds no end time. The only spans with an end are drum lanes (`DrumLane::end_tick`, `core/song.h` line 94, which says "Display only"). The docs do not say whether the game's drum note end equals its start. A stop for the user. |
| O3: Where does a big rock ending (the fills from the coda on) start and end? | The chart reader's skip, `place_authored_fills` (`parse/song.cpp` line 672). It knows each skipped fill's start and end ticks (`f.start`, `f.end`) and throws them away. It keeps only `Song::coda_skipped_fill` (`core/song.h` line 213, a true/false flag). The coda tick comes from `is_coda_event` (`parse/song.cpp` line 62). | `place_authored_fills`: "A fill the coda skips is never placed." `coda_skipped_fill`: "Whether the chart wrote a fill that the coda skipped". | carry out |
| O4: Which fills count as the ending under each Clone Hero version? | `place_authored_fills`, `parse/song.cpp` lines 683 to 686: with `FillDeadlineRule::Ch10` only a fill exactly on the coda tick is skipped, otherwise every fill at or after it. | "Clone Hero 1.1's track finish marks the fills from the coda on ... Build 1.0 skips only a fill on the coda tick (FL-08, FL-39, Q-40)." | found. IN-123 and IN-88 describe the 6142 (1.1) list; the 1.0 rule is a second case in the same function. |
| O5: Is a gap longer than 10 seconds, so it makes a break? Where does a break start and end? | none | IN-123 gives the rule. IN-123 to IN-126 each say "Hydra: no owner". | none. I grepped `src`, `tools`, `docs/agents` and `CONTEXT.md` for countdown, break, gap, silence, idle, rest, "between notes" and "longest gap". `gap_ms` and `half_gap_ms` in `core/note_window.cpp` are the hit-window formula (TM-22), not break gaps. `Song::practice_sections` and `SoloSection` are different things. |
| O6: Which moment is the Preview showing right now? | `shown_ms(now_ms, length_ms)` (`app/preview_view.cpp` line 631), fed by `PreviewTransport` (`ui/preview_transport.h`). The clock is `PreviewClock::now_ms` (`app/preview_clock.h`). | `shown_ms`: "The moment the time box shows: the playhead held inside [0, length]... the score, drain and next-activation boxes read it too, so every overlay box describes the same moment." | found. `shown_ms` is in an unnamed namespace of `preview_view.cpp`, so it is not exposed to other files. |
| O7: Where does playback end? | `PreviewScene::song_length_ms` (`app/preview_view.h` line 335), made by `app::song_length_ms` (`app/song_length.h`), and `PreviewTransport::length_ms` | "The Preview's playback, time box, scrubber and gold marks end at the same length (PreviewTransport::length_ms)." | found. IN-123 makes no break after the last note, so this is not needed for breaks unless the plan uses it. |
| O8: How long after a note can a press still hit it (the "back half of the hit window" IN-124 subtracts from the break's end)? | `kWindowBackMs` = 85.0 (`core/note_window.h` line 39), and per note `window_side_ms` / `chord_sides_ms` (`core/note_window.h`, lines 62 and 70). | `kWindowBackMs`: "The game's normal-mode clamps on one half-gap: TM-18". TM-18 (`docs/clone-hero/03-timing.md` line 243) says the engine stores 0.085 s at `+0x30`, the same field IN-124 subtracts. | found. IN-124 uses one engine value (+0x30). With bit 0x1000 of +0x198 set that value is 0.04 s (the precision window), and Hydra has no owner for that case. `kTimingStepMs` (`core/model.h` line 122) is also 85.0 but says it "is not the game's hit window"; it is not the owner. |
| O9: Where do the beats fall, for the ring's backing tint on each beat (IN-125)? | `PreviewScene::beats` (`app/preview_view.h` line 165), a list of `PreviewBeat` with ms, made by `build_beat_events` (`app/preview_view.h` line 366). Under it is `MeasureIndex::walk` in `core/timing.h`. | `build_beat_events`: "The highway's lines from the song's timing alone: every line of the measure grid... each with a Half line halfway back... A weak beat is drawn as a Beat (D115 item 5)." | found. The game's own beat timeline is not described in IN-125, so whether the two agree is unread. |
| O10: How many seconds are left in a break, rounded to the nearest whole second? | none | IN-125 gives the rule. | none. I searched `app/display_format.h`: `format_duration` writes "m:ss", and `clock_str` writes "m:ss.mmm" and rounds ms, not seconds. `time_left_text` and `app/time_left.h` are for job progress. Nothing rounds seconds left to the nearest whole second. |
| O11: How full is the ring, as the share of the break still to go? | none | IN-125 gives the rule. | none. `progress_fraction` (`app/display_format.h` line 82) is for progress bars and is a different question. |
| O12: How does the countdown fade between 3 and 2 seconds left? | none | IN-125 gives the rule. | none. Searched `ui/preview_panel.cpp`, `render/preview_config.h`, `render/overlay_layout.h` and `ui/preview_timeline.cpp`. |
| O13: How big and what colours is the countdown ring, and where does it sit? | none | IN-126 holds the game's numbers (262.5 units wide, 0.726 visible, black disc, grey rim, white fill, pulse colour 0.784 grey). | none. No code or `data` or `assets` file holds these. There is no `PathArcTo` or `AddArc` anywhere in `src`; `AddCircleFilled` is used in the timeline, Paths and Dynamics tabs only. |
| O14: Does the Preview have a place that draws a box over the highway, and who sizes and places it? | `render::overlay_tops`, `render::overlay_scale`, `overlay_box_sizes` (`ui/preview_panel.cpp` line 233, `render/overlay_layout.h`). The time, score and drain boxes use them. | `shown_ms` in `app/preview_view.cpp` line 627 says the overlay boxes all describe the same moment. | found. It places text boxes only. |

How the plan reads the rows with no owner. The map was written before the game's note end was read. Since then IN-123 and NL-36 give O2's rule from the game's code (P3, P4, P5). Rows O5 and O10 to O13 have no owner because Hydra has no countdown; their rules are Clone Hero's, in IN-123, IN-125 and IN-126, and the request asks for exactly those. So each of these rows gets a task that builds Clone Hero's rule from its block and nothing else. O2 is not a pure carry-out: Hydra reads a note's length today (P6) but applies no cutoff and reads no cutoff key (P7), so T1 builds that part from NL-36. One thing in the map is out of date: O9 cites `PreviewScene::beats` at line 165 of `app/preview_view.h`; on this branch the field is at line 314 (P12).

## Questions

1. **Where it shows.** There are two places to decide. First, the Path Builder has the same Preview panel, so unless it is told not to, the countdown appears there too. This plan draws it in both places; say so if you want it in the song's Preview tab only.

   Second, Stage Tour. The Preview also opens Stage Tour charts. Clone Hero's countdown rule was read from Clone Hero, and nothing on file says whether Stage Tour's game shows one. Should a Stage Tour chart's Preview show the same countdown, or none? What you would see: with "show it", the same ring over a Stage Tour chart's long gaps; with "none", no ring on Stage Tour charts and the ring on Clone Hero charts only. The words "the clone hero side already does this perfectly, you just need to match what it does" (session b1bd4715) were typed about a settings paragraph on fills (P22), so this plan does not read them as an answer here. "Show it" also needs one more fact first: where a Stage Tour drum note ends (task T6).

2. **The number's font.** Clone Hero's countdown number uses Lato Heavy (IN-126). Lato is under the Open Font License, which lets a program ship it with its licence text (P18). The mockup used Hydra's own overlay font. Should the number use Clone Hero's Lato Heavy, or Hydra's overlay font? What you would see: the same ring either way, with the digits in one typeface or the other. Lato adds one font file to the download. Recommended: Lato Heavy, because the request is to replicate Clone Hero.

There is no question about the ring's look under `1.0 rules`: the user's ruling says that setting models build 1.0, so it gets 1.0's plainer disc (T4).

## Out of scope

| Item | Chosen by |
|---|---|
| The measures count, and a switch between measures and seconds (Clone Hero's `measure_countdown` setting): out of scope | "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) |

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| With `1.0 rules` on, the countdown follows build 1.0: when it starts, which gaps count, a number rounded down, and no beat pulse | "Under the `1.0 rules` setting" | "yes the 1.0 setting shoud accuartely model 1.0 behvaior. the default should match the behavior in the latest version of clone hero. i am overturning the previous ruling" (session 2a1bdb5f) | T1, T2, T3 | The `Ch10` cases of `test_note_ends`, `tests/test_break_list.cpp` and `tests/test_preview_boxes.cpp` |
| With `1.0 rules` on, the ring's look is build 1.0's: a plain disc with a thin white edge, below the centre, and no visible emptying | T4, the paragraph on the `1.0 rules` look | "yes the 1.0 setting shoud accuartely model 1.0 behvaior. the default should match the behavior in the latest version of clone hero. i am overturning the previous ruling" (session 2a1bdb5f) | T4 | The main session's window check with `1.0 rules` on, against IN-127 |
| A break is every gap longer than 10 played seconds, measured from the latest note end so far (or from 0) to the next note and stored from the last note's end; exactly 10 makes none, and nothing after the last note does | T2, "Build the list of breaks" | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T2 | `tests/test_break_list.cpp`: the exactly-10 and one-tick-longer cases, the intro case, the after-last-note case, the latest-end case and the half-speed case |
| A drum note's end is its start plus its written length, kept only above the cutoff, with the cutoff from song.ini or the reader's default | T1, the O2 paragraph | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T1 | `test_note_ends`: the `.chart` length cases, the `.mid` cases on both sides of its default, and the song.ini key case |
| A big rock ending cuts a gap in two and each part must pass 10 seconds alone; an ordinary fill cuts nothing | T2, fifth criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T2 | `tests/test_break_list.cpp`: the three ending charts (both parts, one part, neither) and the ordinary-fill chart |
| The kept endings are exactly the fills the reader skips, under each Clone Hero version setting, with no second skip rule | T1, the O3 and O4 paragraph | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T1 | T1's coda test under `Ch11` and `Ch10`, comparing the list with the fills not placed |
| The number is the whole seconds left, rounded to the nearest | T3, second criterion | "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the cases either side of a half second |
| The ring's fill is the share of the break still to go | T3, third criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the share at the start and against the break list's own times |
| The countdown is solid above 3 seconds left, fades as seconds left minus 2, and is gone from 2 seconds left | T3, fourth criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the three bands, with three moments in the middle one |
| The rim's tint follows each beat and snaps back on the next | T3, fifth criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the beat share on a line, between lines and on the next line |
| The ring is centred on the highway picture and sized as Clone Hero's share of its height | T4, first paragraph | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T4 | The layout test at two heights and two shapes, and the main session's window check |
| The Preview draws the countdown inside a break and nothing before it or in its last 2 seconds | T4, second criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T4 | `tests/ui/uitest_preview.cpp`: Lunaris inside the break, before it and in its last 2 seconds |
| The Path Builder's Preview and Stage Tour charts show the countdown or do not, as the user answers | T2, last criterion, and T6 | question 1 | T2, T4 or T6 | T2's Stage Tour test, or T6's repeated tests; the main session's window check opens the Path Builder |
| The number's font is the one the user picks | T4, first paragraph | question 2 | T4 | The main session's window check, which names the font drawn |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: Clone Hero makes a break only for a gap longer than 10 seconds, and none after the last note. | data | `IN-123` `Exactly 10 seconds makes no break, and nothing after the last note does.` | checked 2026-12-16 |
| P1b: The game stores a break's start as the end of the note just before the gap, so its end is that start plus a length measured from the latest end so far. | data | `IN-123` `The break is stored with its start at the end of the note just before the gap in the list, and with that length.` | checked 2026-12-16 |
| P1c: In the listing, the break's start is the loop note's own end, and its length is the next start minus the latest end. | code | `docs/clone-hero/code/6142/break_list_build_20D4440.asm:91` `movsd xmm7,mmword [rcx+30h]` and `docs/clone-hero/code/6142/break_list_build_20D4440.asm:238` `subsd xmm6,xmm11` and `docs/clone-hero/code/6142/break_list_build_20D4440.asm:256` `movsd mmword [rdi+10h],xmm7` | checked 2026-12-16 |
| P2: A big rock ending cuts a gap; an ordinary Star Power fill does not. | data | `IN-123` `Ordinary Star Power fills do not cut a gap.` | checked 2026-12-16 |
| P3: A note keeps its written length only above a cutoff; with no song.ini key the cutoff differs between `.chart` and `.mid`. | data | `NL-36` `the .chart cutoff is 0 and the .mid cutoff is the resolution divided by 3, plus 1` | checked 2026-12-16 |
| P4: song.ini's `sustain_cutoff_threshold` reaches both loaders as that cutoff. | data | `NL-36` `The song.ini reader keeps sustain_cutoff_threshold at +0x1C of its own settings object` | checked 2026-12-16 |
| P5: No function the note builder calls directly changes a note's end after it is made. Functions those call in turn were not searched; a change there would move a break's start by a note's length at most. | data | `IN-123` `Functions those call in turn were not searched.` | checked 2026-12-16; the block says what was searched |
| P6: Hydra's `.chart` reader adds a note's length to its tick only to keep the latest end of a section; the `.mid` reader keeps one latest tick per track. Neither keeps an end per note. | code | `src/parse/song.cpp:2129` `const int64_t note_end = l.tick + l.length;` and `src/parse/midi.cpp:359` `if (is_gem_pitch(msg.note)) scan.last_note_tick = pending;` | checked 2026-12-16 |
| P7: Hydra reads no sustain cutoff today. A search of `src` for "sustain" in any case found this comment and one line of `render/track_state.h`, and no song.ini key. Hydra's one song.ini reader is `read_song_ini_keys`. | code | `src/parse/song.cpp:2121` `// Every section's latest note end (an N line's tick plus its sustain,` and `src/parse/song.h:235` `std::map<std::string, std::string> read_song_ini_keys(const std::string& path);` | checked 2026-12-16 |
| P8: The chart reader skips a fill for the coda by one test with a 1.0 case and a 1.1 case, and keeps only a flag. Clone Hero's ending windows are those same skipped fills. | code | `src/parse/song.cpp:684-689` `f.start >= *coda_tick` and `src/core/song.h:213` `bool coda_skipped_fill = false;` | checked 2026-12-16 |
| P8b: In Clone Hero 1.1 the ending windows are the written fills from the coda on. | data | `IN-88` `the windows are the written fills that start at or after the coda: the big rock ending` | checked 2026-12-16 |
| P9: The game's take-down of the countdown comes after it has fully faded, so no screen shows it. | data | `IN-124` `By then the countdown has already faded out (IN-125).` | checked 2026-12-16 |
| P10: At another song speed the game's note times and its clock are both played seconds, and Hydra's timing scales its resolution by the speed the same way. | data | `TM-56` `So at 50% a note written 10 s into the chart sits at 20 s of game time` and `TM-57` `With TM-56 that keeps the clock and the notes in the same seconds.` | checked 2026-12-16 |
| P10b: Hydra's song timing multiplies the resolution by the speed ratio. | code | `src/core/timing.cpp:328` `working_r_(static_cast<double>(tick_r) * speed_ratio_),` | checked 2026-12-16 |
| P11: A Preview note's time comes from the song's ms index. | code | `src/app/preview_view.h:50` `double ms = 0.0; // onset, from the song's ms index` | checked 2026-12-16 |
| P12: The Preview's overlay boxes all read one moment, `shown_ms`, which lives inside `preview_view.cpp`; the scene's beat lines are `PreviewScene::beats`. | code | `src/app/preview_view.cpp:631` `double shown_ms(double now_ms, double length_ms) {` and `src/app/preview_view.h:314` `std::vector<PreviewBeat> beats;` | checked 2026-12-16 |
| P13: Lunaris has drum notes at ticks 40704 and 45024 with none between, at resolution 192 and one tempo of 84 BPM. From those inputs the gap is 4320 ticks, which is 22.5 beats, which is about 16.07 seconds; that figure is this plan's arithmetic and no test pins it. | chart | `testdata/input/common/Summer Blast _25 Setlist/Tier 2/Moonlight Haze - Lunaris/notes.chart:1602-1603` `40704 = N 0 0 45024 = N 1 0` and `testdata/input/common/Summer Blast _25 Setlist/Tier 2/Moonlight Haze - Lunaris/notes.chart:21` `0 = B 84000` and `testdata/input/common/Summer Blast _25 Setlist/Tier 2/Moonlight Haze - Lunaris/notes.chart:9` `Resolution = 192` | checked 2026-12-16 |
| P14: The Preview draws the highway as one image, and the overlay boxes are drawn over it from that image's corner. | code | `src/ui/preview_panel.cpp:470` `ImGui::Image((ImTextureID)(intptr_t)srv,` | checked 2026-12-16 |
| P15: Clone Hero's ring is 262.5 units wide on a view 1080 high, centred, and its white ring empties clockwise from the top. | data | `IN-126` `so 262.5 units` and `IN-126` `The white ring is a radial 360 fill from the top that empties clockwise.` | checked 2026-12-16 |
| P15b: The number is whole seconds rounded to the nearest, and the countdown is solid at 3 seconds left and gone at 2. | data | `IN-125` `At 0 it is the seconds left, rounded to the nearest whole second.` and `IN-125` `so it is solid at 3 and gone at 2` | checked 2026-12-16 |
| P16: The game's beat for the pulse runs between measure lines and strong beats and skips weak ones. Hydra's `MeasureIndex::walk` reports the same three kinds. | data | `IN-125` `A beat here runs from one line to the next, counting measure lines and strong beats; weak beats are skipped.` and `src/core/timing.h:179` `enum class Line { Measure, Beat, WeakBeat };` | checked 2026-12-16 |
| P17: The rim's grey, the white ring's shading and the disc's black, as numbers. | data | `IN-126` `The rim's grey goes from 85 of 255 at its inner edge to 54 at its outer edge` | checked 2026-12-16 |
| P18: Clone Hero's countdown number uses Lato Heavy, and Lato's licence lets Hydra ship it unmodified with the licence text. | data | `IN-126` `The number's font is Lato Heavy.` and the licence copy at https://www.fontsquirrel.com/license/lato | checked 2026-12-16; the licence from a web search's summary of it, and T4 reads the licence file it ships |
| P19: Which way the game rounds a time left exactly on a half second. It lasts one instant, so no test asks for it and no screen shows it. | unchecked | `IN-125` | not needed |
| P20: Build 1.0's countdown starts 0.2 seconds later, rounds down, splits nothing at an ending and does not pulse. | data | `IN-127` `Build 1.0 makes no list of breaks.` and `IN-127` `In seconds mode the number is the seconds left rounded down.` | checked 2026-12-16 |
| P27: Build 1.0's disc is 160 units wide, 100 units below its canvas's centre, black with a thin white edge, and its emptying does not show; how that canvas scales was not read. | data | `IN-127` `The disc is 160 units wide and 100 units below the centre of its canvas.` and `IN-127` `How that canvas scales was not read.` | checked 2026-12-16; the scaling part is read by T4's first step |
| P21: Where a Stage Tour drum note ends. The Stage Tour reader places fills through the same `place_authored_fills`, but the owner map has no row for its note end. | unchecked | `src/parse/stagetour_chart.h` | question 1 |
| P22: The user's Stage Tour words were typed about the fills paragraph of a settings dropdown. | ruling | `docs/sessions/2026-12-13-b1bd4715.md:30` `the clone hero side already does this perfectly, you just need to match what it does` | checked 2026-12-16 |
| P23: The Preview's builders already take the version setting as a `FillDeadlineRule`, and the setting the user sees is `1.0 rules`. | code | `src/app/preview_view.cpp:340` `FillDeadlineRule fill_rule` and `src/app/config.h:537` `kLegacyFillsName = "1.0 rules";` | checked 2026-12-16 |
| P24: The Path Builder draws the same Preview panel. | code | `src/pathbuilder/pb_window.cpp:754` `ui::draw_preview_panel(*preview_, panel, {});` | checked 2026-12-16 |
| P26: Inside a chord, the game's note list keeps the file's order, so the last note before a gap is the chord's last-written note. | unchecked | `docs/clone-hero/code/6142/note_build_20D4BE0.asm`, where I read that the note builder adds every note in the order it takes them, and did not read the chart reader's own order | T1 |
| P28: The note list the game hands its break builder already has the 2x kick drop and Note Shuffle applied, so a break list built from the chords the Preview draws matches it. | unchecked | `docs/clone-hero/code/6142/note_builder_20D2EA0.md`, where I read that the drum path's transforms are listed beside the break builder's call and did not read their order | T2 |
| P25: In build 1.0 a chord's end is that of its note written first in the file. | data | `IN-127` `that chord's end is the end of its note written first in the file` | checked 2026-12-16 |

## Blind list

**The problem.** In long stretches of a song with no notes, Clone Hero shows the player a countdown ring so they know when playing resumes. Hydra's Preview shows nothing there. The user wants the Preview to show the same countdown: "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate". The user asked for a mock design first ("create a mock design before planning anything"). They chose seconds over measures ("make it seconds instead of measures"). The work therefore has four parts:
- Find where the game says a break starts and ends.
- Work that out once in the engine and carry it to the screen.
- Draw the ring and number on the Preview.
- Check it against a real chart that has a break.

| id | What any plan must stand on | Where I read it |
|---|---|---|
| B1 | The Preview is drawn by shared code (`ui::draw_preview_panel`) in two programs: the Hydra song panel's Preview tab and the Path Builder. A countdown in the Preview shows in both unless the plan says otherwise, and the plan must say which. | CONTEXT.md, "Path Builder" (line 1021 on); `src/ui/preview_panel.cpp` |
| B2 | What "replicate Clone Hero" means is written down by the CH reference rows IN-123 to IN-126: a ring that empties, a number, a fade between 3 s and 2 s left, and a ring centred in the view. The user's one change is seconds, not measures. The game's own default is measures (`measure_countdown` defaults to 1, and 0 gives seconds). So the plan departs from the game on purpose here, on the user's words, and must say so. Every other departure from the rows needs the user, not the planner. | `docs/clone-hero/07-internals.md` IN-125 (line 1281); the user's words |
| B3 | A break is a gap of more than 10 seconds. The gap runs from the latest note end so far to the next note's start, not from one note's start to the next. Exactly 10 s is no break. The first gap runs from time 0 to the first note. Nothing after the last note counts. The game's own test is "more than 10 s", and Hydra has no rule of its own for it. | IN-123 (line 1261) |
| B4 | Note ends. The Preview's note record holds only a start (`PreviewNote`: tick, ms, lane and flags). Hydra's drum chart keeps no note length ("Hydra: no owner: Hydra's drum chart keeps no note length this feeds"). The only note-end value the engine keeps is the single latest end, `Song::last_note_end_tick`. The game takes a note's end as its start plus its written length. It keeps that length only when it is above the sustain cutoff (NL-36), and that cutoff differs between .chart and .mid. No existing owner answers "where does each note end", and it has to be settled before a break can be found. Whether the chart parsers read the length at all (`src/parse/song.cpp` near line 2121 mentions the sustain) is not yet checked. | `src/app/preview_view.h:48`; `src/core/song.h:184`; `docs/clone-hero/02-note-list.md` NL-36 (line 427) |
| B5 | Which notes feed the gap. The game builds it from the note list of the track and difficulty being played. The Preview shows a chosen difficulty and Pro Drums setting, and has the 2x-kick and Note Shuffle options. The break list must be built from the same notes the Preview draws, or the countdown disagrees with the notes on screen. Whether the game drops notes (for example 2x kick with the setting off) before the break list is built is not in the rows. Unchecked. | IN-123; `src/app/preview_view.h:283` (`PreviewScene::notes`); CONTEXT.md "2x kick" |
| B6 | Big rock ending (BRE) windows cut a gap in two, and each part must pass 10 s on its own. Hydra has no ending-window model that I found. I searched `src` for "big rock", "coda" and "ending_window". I found only a section-name table, and the coda tick that skips fills. So B3's cut has no owner in Hydra, and it is unknown whether any chart the user cares about has one. | IN-123, IN-88 (`07-internals.md`); `src/parse/section_names_table.cpp:157`; `src/parse/song.cpp:55` |
| B7 | Time. The Preview's clock (`PreviewTransport`) is the one master clock. It is shifted by the audio offset, stretched by the song speed (the 10 s is played time, and the game's note times are already stretched), and it can be seeked, paused and scrubbed. The countdown must be a pure function of that clock, so it is right after a seek into the middle of a break. The first break starts at 0, and the game shows it once the clock is at or past both 0 and the break's start. | IN-123, IN-124; CONTEXT.md "Transport" and "Song length"; `src/ui/preview_transport.h:46` to 91 |
| B8 | What shows, and when. The number is the whole seconds left, rounded to the nearest. The ring is the share of the break still to go. Opacity is 1 until 3 s left, then falls to 0 at 2 s left. The game takes the countdown down at the next note's start less the back half of the hit window, but by then it has faded out. The planner must not use any other numbers. The mockup's `countdown` function follows these rules. | IN-124, IN-125; `docs/mockups/break-countdown/preview-countdown.html` |
| B9 | The ring's look and place: centred on the view, 0.75 of a 350-unit image on a 1080-high canvas (262.5 units), a black disc with a grey rim and a white ring that empties clockwise from the top, white number, rim tint pulsing with each beat. It must be drawn without colliding with the four text boxes, which `overlay_tops` stacks, or with the SP gauge. Those boxes scale to the room beside the highway on a narrow window. How the ring scales in Hydra's image, which is not the game's 1080 canvas, is a design fact the plan has to state. The user's mockup is not a spec to match exactly (memory rule "a mockup approval is not a spec"). Each visible difference from it is a question. | IN-126; `src/render/overlay_layout.h`; `src/ui/preview_panel.cpp:168` to 238 |
| B10 | Owner. The searches I ran found no existing countdown or break answer. I searched `src` for "countdown", "break", "gap", "rest" and the ring terms, and `docs` for "countdown". The CH rows IN-123 to IN-126 say "no owner in Hydra". A display decides nothing (agent rule 15). So the list of breaks, each with its start and end in ms, must be an engine value carried out, and the screen only reads it. The planner must name the one place that works it out. The existing candidates are `app::preview_view` (`PreviewScene` and its build) and the Preview's other derived data (`PreviewBeat`, `PreviewSection`). The Preview's other derived rows are built in `src/app/preview_view.cpp`. | `docs/agents/agent-rules.md` rule 15 (as in the project CLAUDE.md); IN-123 to IN-126; `src/app/preview_view.h:173`, `:282` |
| B11 | The rules are code readings only. IN-123 to IN-125 are each marked "Not watched in a running game". IN-126's sizes come from asset files. The first break from time 0, the end-window cut and the clock-at-or-past-0 start have never been seen in the game. The plan cannot claim a live match, and any live check belongs on the CH pages, not in memory. | Evidence lines of IN-123 to IN-126 |
| B12 | Which songs and games. The 10 s rule is Clone Hero's. The Preview also draws Stage Tour charts, whose drum lane ends differ from Clone Hero's (`DrumLane::end_tick`). A chart with no notes, or one whose length is unknown, must not show a countdown or crash. The plan must say what the countdown does for Stage Tour and for a chart that has a break and no song length. | `src/core/song.h:87`; `src/app/preview_view.h:57`; CONTEXT.md "Song length" |
| B13 | A real chart that has a break must exist in `testdata/input`. The mockup used Lunaris (Summer Blast _25 Setlist, Tier 2), whose break runs from 2:31.429 to 2:47.500. The Preview's GUI test already drives the Preview tab (`open_preview`, `Showing`, the text boxes by label). The test must call the engine's break list and state what it must be (test rubric). It must not recompute the list, or pin a number copied from one run. The new widget needs a label that `hydra_uitest` can read, the way `##time_box` etc. are named. | `docs/agents/ui-testing.md` (Preview tab row, line 127; helpers near 340); `docs/agents/test-rubric.md`; `docs/mockups/break-countdown/README.md` |
| B14 | Visible side effects. Anything the user's words did not ask for (an on/off setting, a new box, a sound, hiding the countdown while paused, a different look in the Path Builder, a change to the Preview layout) is its own question before merge (agent rules 11 and 12). The words ask only for a countdown that follows Clone Hero, in seconds. Rule 11 also needs every screen that reads the changed value listed with its text before and after. Which screens count here is a fact to read, not guess. | the user's words; project CLAUDE.md agent rules 11 and 12; `docs/agents/ui-testing.md` |
| B15 | Docs that must move with it. The four "Hydra: no owner ... Hydra has no countdown yet" lines on IN-123 to IN-126 stop being true once the owner exists. CONTEXT.md has no term for a break or its countdown. A new term needs the user's definition, and only the user changes what a CONTEXT.md term means. CH facts belong on the CH page, not in memory. | IN-123 to IN-126 `Hydra:` and `Ruling:` lines; CONTEXT.md; project CLAUDE.md "Clone Hero reference" |
