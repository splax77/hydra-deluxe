# Break countdown in the Preview

When more than 10 seconds pass between one note and the next, a ring with a number appears over the highway and counts the seconds down to the next note. There is one countdown, with one rule, wherever the Preview is drawn: Clone Hero charts, Stage Tour charts, the Path Builder, and with `1.0 rules` on or off.

Nothing here is built yet.

## What the user asked for

- "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)
- "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)
- "yeah you're really overcomplicating this. just one countdown used everywhere, we dont need lots of rules for this. lato heavy is fine" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff)

The last one answered a longer plan, which had a second countdown for build 1.0, a question about Stage Tour, and rules for long notes and big rock endings. Those are gone.

## The rule

- A break is a gap of more than 10 played seconds from one note's start to the next note's start. The first gap runs from 0 to the first note. Nothing after the last note counts.
- The number is the seconds left, rounded to the nearest.
- The ring shows the share of the break still to go.
- The countdown is solid until 3 seconds are left and gone at 2.
- The rim pulses on each measure line and strong beat.

This is Clone Hero 1.1's countdown (IN-123 to IN-126) with one simplification: the game measures from where a note ends and splits a gap at a big rock ending, and Hydra does neither. A chart sees a difference only when a drum note before a long gap has a written length, or when a big rock ending sits inside one.

## The work

One task, one branch.

### T1: Find the breaks, work out the countdown and draw it

1. One function in `src/core` takes the song's chords and returns the breaks, each a start and an end in played milliseconds.
2. `PreviewScene` carries the list. One function beside `build_time_box` in `src/app/preview_view.cpp` gives the number, the ring's share, the opacity and the beat share for the moment `shown_ms` gives. The beat lines come from `MeasureIndex::walk`, keeping `Line::Measure` and `Line::Beat` and leaving out `Line::WeakBeat`. `PreviewScene::beats` cannot serve here: `build_beat_events` records a weak beat as `PreviewBeatKind::Beat`, so the two look the same there.
3. `src/ui/preview_panel.cpp` draws it by IN-126: centred on the highway picture, sized by its height, with the colours and shape that block gives. It is drawn before the text boxes, so a box that overlaps it covers it. The number uses Lato Heavy, shipped unmodified with its licence text in `resource/`. The main session adds the two files, `resource/Lato-Heavy.ttf` and `resource/Lato-OFL.txt`; the executor writes the code that loads and packages them by those names. The size sum is a pure function in `src/render`.

Tests:

- `tests/test_break_list.cpp`: a gap of exactly 10 seconds makes no break and one a tick longer does; a long intro makes one from 0; nothing after the last note does; a gap too short at full speed counts at half speed; a Stage Tour chart follows the same rule; Lunaris has one break, from tick 40704 to tick 45024.
- `tests/test_preview_boxes.cpp`: the number either side of a half second; the share at the start and partway; the opacity above 3, between 3 and 2, and below 2; the beat share on a strong beat and across a weak one.
- `tests/ui/uitest_preview.cpp`: on Lunaris the countdown's number is there inside the break, and absent before it and in its last 2 seconds.
- The main session's window check on the song's Preview and the Path Builder, by `docs/agents/ui-testing.md`.

## Owner map

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: When in the song (in seconds) does each note of the drum chart sit? | `SongTimestamp::timecode` (`core/song.h` line 35, a `Timecode` from `core/timing.h` line 247) and `Timecode::ms()` (`core/timing.h` line 268). The Preview's copy is `PreviewNote::ms` (`app/preview_view.h` line 50). | `PreviewNote::ms`: "onset, from the song's ms index". `Timecode`: "A point in time in a song, in multiple representations." | found |
| O5: Where are the song's breaks? | none | IN-123 gives the game's rule. | none. Searched `src`, `tools`, `docs/agents` and `CONTEXT.md` for countdown, break, gap, silence, idle and rest. Step 1 writes the one owner. |
| O6: Which moment is the Preview showing right now? | `shown_ms(now_ms, length_ms)` (`app/preview_view.cpp` line 631), fed by `PreviewTransport` (`ui/preview_transport.h`). The clock is `PreviewClock::now_ms` (`app/preview_clock.h`). | `shown_ms`: "The moment the time box shows: the playhead held inside [0, length]... the score, drain and next-activation boxes read it too, so every overlay box describes the same moment." | found. `shown_ms` is in an unnamed namespace of `preview_view.cpp`, so it is not exposed to other files. |
| O9: Where do the beats fall? | `MeasureIndex::walk` (`core/timing.h`) | "What a grid line is, as Clone Hero's walk decides it." | found |
| O14: Does the Preview have a place that draws a box over the highway, and who sizes and places it? | `render::overlay_tops`, `render::overlay_scale`, `overlay_box_sizes` (`ui/preview_panel.cpp` line 233, `render/overlay_layout.h`). The time, score and drain boxes use them. | `shown_ms` in `app/preview_view.cpp` line 627 says the overlay boxes all describe the same moment. | found. It places text boxes only. |

## Out of scope

| Item | Chosen by |
|---|---|
| A measures count: out of scope | "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) |
| A separate countdown for `1.0 rules`: out of scope | "yeah you're really overcomplicating this. just one countdown used everywhere, we dont need lots of rules for this. lato heavy is fine" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) |
| Rules for a note's written length and for big rock endings: out of scope | "yeah you're really overcomplicating this. just one countdown used everywhere, we dont need lots of rules for this. lato heavy is fine" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) |

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| A countdown over every gap longer than 10 seconds | "The rule" | "i want to add a break countdown to the preview. how does clone hero do it? thats what we should replicate" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | step 1 | `tests/test_break_list.cpp` |
| Whole seconds | "The rule" | "make it seconds instead of measures" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | step 2 | `tests/test_preview_boxes.cpp` |
| The same countdown everywhere | first paragraph | "yeah you're really overcomplicating this. just one countdown used everywhere, we dont need lots of rules for this. lato heavy is fine" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | steps 1 to 3 | the Stage Tour case in `tests/test_break_list.cpp`, and the window check in both programs |
| The number is in Lato Heavy | step 3 | "yeah you're really overcomplicating this. just one countdown used everywhere, we dont need lots of rules for this. lato heavy is fine" (session 7da1a307-34f6-40cf-b34b-3270a1a4e8ff) | step 3 | the window check |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: Clone Hero makes a break only for a gap longer than 10 seconds, and none after the last note. | data | `IN-123` `Exactly 10 seconds makes no break, and nothing after the last note does.` | checked 2026-12-16 |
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
| P18: Clone Hero's countdown number uses Lato Heavy, and Lato's licence lets Hydra ship it unmodified with the licence text. | data | `IN-126` `The number's font is Lato Heavy.` and the licence copy at https://www.fontsquirrel.com/license/lato | checked 2026-12-16; the licence from a web search's summary of it, and the main session reads the licence file when it adds it |
| P24: The Path Builder draws the same Preview panel. | code | `src/pathbuilder/pb_window.cpp:754` `ui::draw_preview_panel(*preview_, panel, {});` | checked 2026-12-16 |
