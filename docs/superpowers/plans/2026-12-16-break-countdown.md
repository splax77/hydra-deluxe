# Break countdown in the Preview

The Preview gets Clone Hero's break countdown. When more than 10 seconds pass between one note and the next, a ring with a number appears over the highway and counts the seconds down to the next note.

The rules are Clone Hero's, read from build 1.1's code and asset files. They are blocks IN-123 to IN-126 of `docs/clone-hero/07-internals.md`, with NL-36 of `docs/clone-hero/02-note-list.md` for where a note ends. This plan copies no rule out of those blocks. Each task names the block it builds from, and the executor reads the block.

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

First, Hydra has to know where each drum note ends. Clone Hero starts a break at the latest note end so far, and a note's end is its start plus its written length when that length is above a small cutoff (IN-123, NL-36). Hydra reads the lengths today but keeps only the latest end of a whole section. Task T1 keeps an end for every drum chord.

Second, Hydra has to know where a big rock ending sits, because one inside a gap cuts the gap in two (IN-123). The chart reader already finds these fills and throws their start and end away. Task T1 keeps them.

Third, Hydra needs the list of breaks. Task T2 builds it from the notes, the note ends and the endings, by IN-123.

Then task T3 works out what the countdown shows at one moment: the number, how full the ring is, how solid it is, and how far through the beat the pulse is (IN-125). Task T4 draws it (IN-126).

One thing in IN-124 is not built, because no screen can show it. The game takes the countdown down a fraction of a second before the next note. By then the countdown has been fully faded for almost two seconds (premise P9). So this plan builds no take-down time, and row O8 of the owner map is not used.

## Rules this plan obeys and does not restate

A screen decides nothing; every value it shows is the engine's. That is rule 15 and the paragraph under it, `docs/agents/agent-rules.md` line 23. So the break list lives in `src/core`, the countdown's values in `src/app`, and the drawing code only draws.

A Clone Hero fact goes on its page in the same commit as the work that found it (`docs/clone-hero/README.md` line 80). T0 owns the two Clone Hero pages for its facts. T1 to T4 report the new Hydra owners, and the main session writes them into the blocks' "Hydra:" lines.

Which GUI check a screen change needs is the first section of `docs/agents/ui-testing.md` (line 5). The main session runs it on the reviewed join.

Tests follow `docs/agents/test-rubric.md`. Every chart a test uses is a real file or a file the test writes for the real reader. No test works an expected value out a second time.

Agents do not build or run built tests (agent rule 14). Every test below is written by the task's executor and run by the main session after review.

## Tasks

T0 and T1 can run at the same time. T2 follows T1. T3 follows T2 and T0. T4 follows T3. T6 exists only if question 1's answer asks for it.

### T0: Read the five game facts that are still unread

Uses premises P16 to P20. This task reads the game. It changes no Hydra code.

Read each of these from build 6142's DLL, its `resources.assets`, or the 1.0 listing under `docs/clone-hero/code/4045`, the way the listings beside `docs/clone-hero/code/6142/countdown_update_196610.md` were made. Write each result into IN-125 or IN-126 with its evidence, labelled as `docs/clone-hero/README.md` says.

1. What "the current beat" is for the pulse: what `0x20DC130` returns, and which lines of the game's beat timeline count as a beat (P16).
2. The colour of the rim and of the disc, as numbers, from the sprites IN-126 names (P17).
3. The name of the font the countdown's number uses (P18).
4. Which way the number rounds when the time left is exactly half a second past a whole one (P19).
5. Whether build 1.0 makes its breaks and draws its countdown the same way as 1.1 (P20).

Acceptance criteria:

- IN-125 and IN-126 each hold the new fact with a listing or asset citation, or say in plain words what was searched and not found.
- The hand-back says, for fact 1, whether the game's beats are the same lines as Hydra's measure and beat lines in `PreviewScene::beats` (owner row O9). If they are not, the hand-back says so and stops; T3's pulse then waits for the main session.
- The hand-back says, for fact 5, whether 1.0 differs. If it does, the hand-back says how and stops; T2 then waits for the main session.

Cap: if a fact is not found within the task's budget, the block says "not read" and the hand-back names it. Nothing is guessed.

### T1: Keep each drum chord's end, and each big rock ending

Uses owner rows O2, O3 and O4, and premises P3 to P8.

For O2, both chart readers keep, for every drum chord, the latest end among its notes. A note's end is its start plus its written length, and the length counts only when it is above the cutoff. The cutoff comes from song.ini's `sustain_cutoff_threshold` through `read_song_ini_keys`, and from NL-36's two defaults when the key is absent. All of this is NL-36 and IN-123; the executor builds from those blocks and makes no rule of its own. The end is kept as a tick on the chord's record in `Song::sequence`.

For O3 and O4, `place_authored_fills` keeps each fill it skips for the coda, as a start tick and an end tick, in a list on `Song` beside `coda_skipped_fill`. It adds no test of its own: the fills in the list are exactly the fills the existing skip test skips, under each Clone Hero version setting.

Acceptance criteria, each a test in `tests/` on a chart the test writes for the real reader:

- A `.chart` drum note with a length above the cutoff gives its chord an end later than its start by that length. A note with length 0 gives an end equal to its start. (`test_note_ends`: fails if the length is dropped or always kept.)
- A `.mid` drum note shorter than NL-36's `.mid` default cutoff gives an end equal to its start, and a longer one keeps its length. The test reads the cutoff's two sides from the resolution the test wrote, not from a typed number. (Fails if the `.chart` default is used for `.mid`.)
- With `sustain_cutoff_threshold` set in the test's song.ini, both readers use that value instead of their default. (Fails if the key is not read.)
- A chord of several notes takes the latest of their ends.
- For a chart with a coda and fills before, on and after it, the kept list holds exactly the fills the reader did not place, under `FillDeadlineRule::Ch11` and under `FillDeadlineRule::Ch10`. The test compares the list with the fills missing from the placed ones; it does not restate the skip rule. (Fails if the list and the skip disagree for either rule.)
- A chart with no coda keeps an empty list, and `coda_skipped_fill` still reads as it did.

### T2: Build the list of breaks

Uses owner rows O1 and O5, T1's two results, and premises P1, P2, P10 and P11.

A new file in `src/core` holds the one owner of "where are this song's breaks". It takes the song and returns the breaks in order, each a start and an end in milliseconds of played time. It follows IN-123 and `docs/clone-hero/code/6142/break_list_build_20D4440.md` and adds nothing to them. Times come from each chord's `Timecode` (O1), so they are already at the song's speed (P10).

Which songs get a break list is question 1. Until its answer changes this, the list is built for songs under Clone Hero's rules.

Acceptance criteria, each a test in `tests/test_break_list.cpp` on a chart the test writes, unless it names Lunaris:

- A gap of exactly 10 seconds makes no break. A gap one tick longer makes one, from the earlier note's end to the later note's start. The test takes the 10 seconds from the owner's named constant.
- A long intro makes a break that starts at 0. Nothing after the last note makes a break.
- A long note before a gap moves the break's start to that note's end. A long note whose end leaves 10 seconds or less makes no break. (Fails if the start is the note's onset.)
- The start is the latest end so far: a long note followed by a short one, both before the gap, starts the break at the long note's end.
- A big rock ending inside a gap makes two parts. Each part is a break only when it alone is longer than 10 seconds; the test has one chart where both parts pass, one where only one passes, and one where neither does. An ordinary Star Power fill inside a gap changes nothing.
- At half speed, a gap that is too short at full speed becomes a break, and the break's times are played seconds. (Fails if the gap is measured in the file's seconds.)
- Lunaris (`testdata/input`, P13) has one break between tick 40704 and tick 45024, and its start and end equal those two chords' own times.
- Per question 1: a Stage Tour chart has no break list (or, if the answer says to show it, T6's tests replace this one).

### T3: Work out what the countdown shows at one moment

Uses owner rows O6, O9, O10, O11 and O12, T2's list, T0's facts 1 and 4, and premises P9, P12, P16 and P19.

`PreviewScene` gets the song's breaks, filled where the scene is built from the song. A new function beside `build_time_box` in `src/app/preview_view.cpp` answers "what does the countdown show now". It reads the moment from `shown_ms` (O6), like the other boxes, and returns nothing outside a break. Inside one it returns four values, each by IN-125: the whole seconds left, the share of the break still to go, the opacity, and how far the moment is through the current beat. The beat comes from `PreviewScene::beats` (O9), using the lines T0's fact 1 names.

Acceptance criteria, tests in `tests/test_preview_boxes.cpp` on Lunaris and on charts the test writes:

- Before the break's start and from the break's end on, there is no countdown. At the break's start there is one.
- The number is the seconds left rounded to the nearest whole second: checked just above and just below a half second, and at the half second itself in the direction T0's fact 4 found.
- The ring's share is 1 at the break's start, falls evenly, and at any moment equals the time left over the break's length as the break list gives them.
- The opacity is 1 while more than 3 seconds are left, equals the seconds left minus 2 between 3 and 2, and is 0 from 2 seconds left to the break's end. (Three moments in the middle band, so a constant does not pass.)
- The beat share is 0 on a beat line of the scene, rises through the beat, and is back to 0 on the next line.
- The countdown and the time box describe the same moment: for a playhead before 0 and past the song's length, the countdown is the one for the moment the time box shows.

### T4: Draw the ring and the number

Uses owner rows O13 and O14, T3's values, T0's facts 2 and 3, question 2, and premises P14, P15, P17 and P18.

The sizes live in one pure function in `src/render`, beside the overlay layout: given the highway picture's width and height, it returns the ring's centre, its outer size, its visible size and the number's largest height. The picture is the image the Preview draws the highway into (P14). It stands in for the game's player view, so the ring is centred on it and sized as IN-126's share of its height. The drawing in `src/ui/preview_panel.cpp` follows IN-126 and IN-125: the black disc, the grey rim, the white ring that empties clockwise from the top by T3's share, the rim's tint by T3's beat share, T3's opacity on everything, and the white number. The font is question 2's answer.

Acceptance criteria:

- A test of the layout function in `tests/`: at a 1080-high picture the outer size equals IN-126's named constant, at half that height it is half, the visible size keeps IN-126's ratio, and the centre is the picture's centre at two different shapes of picture.
- A test in `tests/ui/uitest_preview.cpp`, reading through the Preview's controller as the other tests in that file do: with Lunaris open and the playhead inside its break, the Preview reports a countdown whose number equals T3's value for that moment; with the playhead before the break, and in the last 2 seconds of it, nothing is drawn.
- The main session's window check on the join, by `docs/agents/ui-testing.md`, compares the ring at the break's start, at 5 seconds left and mid-fade with IN-126 and IN-125, and lists every visible difference from the mockup for the user.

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

1. **Stage Tour charts.** The Preview also opens Stage Tour charts. Clone Hero's countdown rule was read from Clone Hero, and nothing on file says whether Stage Tour's game shows one. Should a Stage Tour chart's Preview show the same countdown, or none? What you would see: with "show it", the same ring over a Stage Tour chart's long gaps; with "none", no ring on Stage Tour charts and the ring on Clone Hero charts only. The words "the clone hero side already does this perfectly, you just need to match what it does" (session b1bd4715) were typed about a settings paragraph on fills (P22), so this plan does not read them as an answer here. "Show it" also needs one more fact first: where a Stage Tour drum note ends (task T6).

2. **The number's font.** Clone Hero's countdown number uses its own font, which is not identified yet (task T0 reads its name). The mockup used Hydra's font. Should the number use Hydra's overlay font, as the mockup did, or Clone Hero's font if Hydra can ship it? What you would see: the same ring either way, with the digits in one typeface or the other.

## Out of scope

| Item | Chosen by |
|---|---|
| The measures count, and a switch between measures and seconds (Clone Hero's `measure_countdown` setting): out of scope | "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) |

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A break is every gap longer than 10 played seconds from the latest note end so far (or from 0) to the next note; exactly 10 makes none, and nothing after the last note does | T2, "Build the list of breaks" | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T2 | `tests/test_break_list.cpp`: the exactly-10 and one-tick-longer cases, the intro case, the after-last-note case, the latest-end case and the half-speed case |
| A drum note's end is its start plus its written length, kept only above the cutoff, with the cutoff from song.ini or the reader's default | T1, the O2 paragraph | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T1 | `test_note_ends`: the `.chart` length cases, the `.mid` cases on both sides of its default, and the song.ini key case |
| A big rock ending cuts a gap in two and each part must pass 10 seconds alone; an ordinary fill cuts nothing | T2, fifth criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T2 | `tests/test_break_list.cpp`: the three ending charts (both parts, one part, neither) and the ordinary-fill chart |
| The kept endings are exactly the fills the reader skips, under each Clone Hero version setting, with no second skip rule | T1, the O3 and O4 paragraph | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T1 | T1's coda test under `Ch11` and `Ch10`, comparing the list with the fills not placed |
| The number is the whole seconds left, rounded to the nearest | T3, second criterion | "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the cases either side of a half second and on it |
| The ring's fill is the share of the break still to go | T3, third criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the share at the start and against the break list's own times |
| The countdown is solid above 3 seconds left, fades as seconds left minus 2, and is gone from 2 seconds left | T3, fourth criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the three bands, with three moments in the middle one |
| The rim's tint follows each beat and snaps back on the next | T3, fifth criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T3 | `tests/test_preview_boxes.cpp`: the beat share on a line, between lines and on the next line |
| The ring is centred on the highway picture and sized as Clone Hero's share of its height | T4, first paragraph | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T4 | The layout test at two heights and two shapes, and the main session's window check |
| The Preview draws the countdown inside a break and nothing before it or in its last 2 seconds | T4, second criterion | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | T4 | `tests/ui/uitest_preview.cpp`: Lunaris inside the break, before it and in its last 2 seconds |
| Stage Tour charts show the countdown or do not, as the user answers | T2, last criterion, and T6 | question 1 | T2 or T6 | T2's Stage Tour test, or T6's repeated tests |
| The number's font is the one the user picks | T4, first paragraph | question 2 | T4 | The main session's window check, which names the font drawn |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: Clone Hero makes a break only for a gap longer than 10 seconds, and none after the last note. | data | `IN-123` `Exactly 10 seconds makes no break, and nothing after the last note does.` | checked 2026-12-16 |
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
| P16: The game's "current beat" for the pulse falls on the same lines as Hydra's measure and beat lines. The page names the function and does not describe it. | unchecked | `docs/clone-hero/code/6142/countdown_update_196610.md` | T0 |
| P17: The rim's grey and the disc's black, as numbers. IN-126 gives them as words only. | unchecked | `IN-126` | T0 |
| P18: Which font Clone Hero's countdown number uses. | unchecked | `IN-126` | T0 |
| P19: Which way the game rounds a time left exactly on a half second. IN-125 names the format, not the tie. | unchecked | `IN-125` | T0 |
| P20: Build 1.0 makes breaks and draws the countdown as 1.1 does. IN-123 to IN-126 are from build 6142; a search of `docs/clone-hero/code/4045` for "countdown" found nothing. | unchecked | `IN-123` | T0 |
| P21: Where a Stage Tour drum note ends. The Stage Tour reader places fills through the same `place_authored_fills`, but the owner map has no row for its note end. | unchecked | `src/parse/stagetour_chart.h` | question 1 |
| P22: The user's Stage Tour words were typed about the fills paragraph of a settings dropdown. | ruling | `docs/sessions/2026-12-13-b1bd4715.md:30` `the clone hero side already does this perfectly, you just need to match what it does` | checked 2026-12-16 |
