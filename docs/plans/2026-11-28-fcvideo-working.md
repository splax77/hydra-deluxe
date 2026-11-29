# Plan: get the C++ video tool working end to end, on layouts it has not seen (FV2)

Written 2026-11-28 by a planning agent, task FV2-plan, session 98915e19-c174-42c3-ab3c-b2b2b5441b0b. Nothing here has started. Every task waits for the user's yes.

Two requests drive it, as the brief and the coordinator quote them. The first: "the whole point of this is to get rid of the python. if it doesnt even work currently, even more reason. delete all the python and get the new tool into a working state". The second, sent while this plan was being written: "how can we make the tool more reliable? it shouldn't break the instant it encounters a format it doesn't expect". The Python is already deleted from both side repos. This plan is the rest.

It is a child of `docs/plans/2026-11-28-side-repos-in-cpp.md`, called "the parent plan" below. The parent plan's wall stands: `hydra_fcvideo` links only `hydra_platform` and decides no game question (its S1).

## Read this first

**"Working state" means one run goes from a video to a report.** Five commands run in order: `hydra_replay find`, `hydra_replay score`, `hydra_fcvideo read`, `hydra_replay video-check`, `hydra_fcvideo report`. The brief names four. `score` is the fifth, because `read` takes its file to know when to look (row P9).

**Today the chain stops at the third command.** `read` lines the audio up and reads the end screen, and nothing else (row P1). The pieces that read the score and the disc exist as functions, but nothing calls them (row P2). `video-check` is not written (row P8).

**The reader stops trusting one font.** The tool ships ten pictures of the score's digits, cut from one layout. The coordinator measured that a reader seeded from them failed on a stream layout with digits about 15 pixels tall, and that Windows' own text reader, which the tool already uses for the end screen, read the same score crops correctly (row U8). So this plan has the tool learn the digits' shapes from the video it is reading, with Windows' text reader as the teacher, and fall back to that reader frame by frame where the learned shapes fail.

**No stage is a single point of failure.** Each stage has a chain of ways to get its answer. When the whole chain fails, the stage writes what it has, marks the rest unread with the reason, and names the option that fixes it. The run goes on with the stages that still can. Nothing crashes, and a readings file is always written.

**The report will run end to end before it can judge the run.** Eight things the old report said are game or Hydra questions with no owner in the engine. Nobody may invent those rules (the parent plan's S3). So the first working report prints what was read and what the engine says about the chart, and "not available" for each of the eight, naming its row. Each is filled in after you answer its question.

**Two things the parent plan says no longer hold.** Its comparison with the Python, CMP-V, cannot run, because the Python is gone (row P13). Its rule S4, that the Python is deleted only after that comparison, was overtaken by your instruction to delete it. This plan replaces CMP-V with real runs of the C++ chain, task RD1.

**Reliability on a new layout needs real pictures in the repo.** No test may open a video. So the tests run on small crops of real frames, from several layouts. Question 1 asks for your yes to check those in. The parent plan left that as your call.

## What I checked

I read the parent plan whole, the video-tools `README.md` whole, and these files of the tool whole: `main.cpp`, `hud.h`, `hud.cpp`, `digits.h`, `disc.h`, `disc.cpp`, `decode.h`, `report.h` and `winocr.ps1`. I read the first 130 lines of `tests/test_fcvideo_hud.cpp`, the header of `tools/replay_find.h`, and the function list of `align.h`. I ran `git grep` for each of the brief's four missing pieces and confirmed each one (row P2). I confirmed the Python is deleted in both side repos (row P13). I did not read `digits.cpp`, `align.cpp`, `decode.cpp`, `endscreen.cpp`, `album.*` or `report.cpp`. I ran no video, no text reader and no test, and changed no code. The text reader's results are the coordinator's measurement, not mine (row U8).

## The design

### The disc's number stays

`disc_number` stays in the readings file, and gets a reader. The README line that decides it is lines 341 to 342: "The multiplier disc's number and its color together say whether Star Power is active on each frame". The disc carries two things, and the colour alone does not answer what the README says they answer together. The README also uses the number by itself at line 401: "the multiplier must never drop back below x4 once it gets there".

The tool still does not say what the number means. It writes the number as read and the colour as read. Whether Star Power was on is row M1, on Hydra's side. The tool holds no list of which numbers the disc can show.

The brief offered reference pictures of the disc's numbers, cut by the main session. I dropped that, because a shipped picture is the same one-font assumption that broke the score reader. The disc's number is learned from the video the same way the score's digits are.

### The fallback chains

Each chain is tried in order. Each ends in a message, never a crash.

**The score box.** A typed `--roi score=` is used alone. Otherwise: each preset that matches the video's size, then each preset of the same shape scaled, then the behaviour search. If all fail, the stage fails with "no score box found; give `--roi score=x,y,w,h`", and lists what was tried and why each failed.

**The disc box.** A typed `--roi disc=` is used alone. Otherwise: the disc box of the preset whose score box was taken, then the disc search once task FS1 exists. If all fail, the disc is unread on every frame with that reason, and the score is still read.

**Reading a number.** First the shapes learned from this video. Where they fail on a frame, Windows' text reader reads that frame. Where that fails too, the frame's value is unread with the reason.

**The song times the setup needs.** Where a time has an owner whose value is in `score`'s file, it is read from there. Where it has none yet, the step that needs it is skipped with a reason naming the option, and the chain moves on.

### How the digits are read: learn from this video, then fall back

The choice was between two uses of Windows' text reader. One is to have it teach: read a spread of frames with it, cut each glyph out of those frames, and read every other frame by matching against those cut-outs. The other is to use it as the only reader, at each frame where the box's pixels changed.

**The plan takes the first, and keeps the second as the fallback.** The costs on a 9-minute video at 60 frames per second, which is 32,400 frames:

- The text reader on every frame: 32,400 times 65 ms is 2,106 seconds, about 35 minutes. The 65 ms is the coordinator's figure for one crop (row U8). Not taken.
- The text reader only where the score changed: 65 ms per change. The score changes about once per chord, so the cost follows the chart. A chart with 3,000 chords would cost about 195 seconds; that chord count is an example, not a measurement.
- Teaching: 120 frames times 65 ms is about 8 seconds, once. After that each frame is a pixel match, which costs far less than decoding the frame. The 120 is the tool's own cost setting, with a typed override; it buys ten digits many sightings for 8 seconds.

Two costs are not in those figures, and RD1 measures both. `winocr.ps1` takes one picture per start today (row P27), so each read also pays for starting PowerShell. Task FO1 makes it take many pictures in one start. And the README has the text reader believed only "when two of the sizes it tries agree" (line 327), which doubles each read.

The fallback has a cost cap, so a video that defeats the learned shapes cannot run for half an hour unasked. The text reader may spend at most the video's own length in the fallback, so a run never costs more than watching the video. When the cap is spent, the frames left are unread with the reason "text reader budget spent; raise `--ocr-budget`".

### No font, size or count is assumed

The tool no longer measures one grid for the whole video. A score grows from one digit to seven or more, and nothing says the game keeps it right-aligned on every layout. So each frame's score box is cut into glyphs by its own pixels: where the ink is and where the gaps are. No digit count, separator count, cell size or pitch is fixed.

During teaching, a frame teaches only when its glyph count equals the character count of the text the text reader returned for it. Then glyph k is character k. Every character is learned, not only digits: a thousands separator is a glyph, and so is a mark the text reader sees as a letter. The coordinator saw the star icon beside the score read as a trailing "S" (row U8); under this rule the star is learned as "not a digit" and skipped when the number is spelled, instead of breaking the read.

This replaces the README's "Fit the grid to the whole number" (lines 275 to 285), which measures one grid early and stretches it to the places the score will grow into. The README's requirement is kept: the layout is measured from the video, never assumed. Its method is not, because it assumes the number grows leftward on a fixed pitch.

**Is that swap yours to decide?** No. It is a choice about how pixels are read, and it states no game or Hydra fact, so under "Tools own them" it belongs to the tool. It is not a question, and no engine value is involved. You still see it here, because the README is the written spec and would say the opposite of what the tool does. Task RM1 rewrites that README paragraph to match, so the two never disagree. Rule R8 (a box is judged by R2 alone until the engine-side gates are answered) is the same kind of choice and is listed under "Out of scope" for your approval.

### A cheap check first

`read` starts with a calibrate pass on the teaching frames only: find the boxes, cut the glyphs, run the text reader, learn the shapes, read the disc. It takes seconds. Only when it ends does the full decode start. `hydra_fcvideo calibrate` runs that pass alone and stops (the README's `--calibrate`, line 87). It saves a crop of each box it chose beside its output, by asking `ffmpeg` for them, so the boxes can be checked by eye.

### Partial results

The readings file is always written. It gains a `stages` list: one entry per stage, with its status (`ok`, `partial`, `failed` or `skipped`), each thing the chain tried and why it was refused, how many frames were read and unread, and the option that fixes a failure. A frame's value that could not be read is written as unread with a short reason. `read` exits 0 when every stage is `ok`, and with one fixed non-zero code when a file was written but a stage was not `ok`. A run that cannot write the file at all, such as a missing video, keeps today's failure.

`video-check` accepts a partial file. It copies the stages into its output, and the report shows them first.

## Owner map

The brief gave no new scout map. These rows are the parent plan's, copied for the rows this plan uses, and the tool-owned rows the brief and the coordinator name. I added no owner of my own. Two questions my steps need have no row, and a planner may not fill a row. They are M9 and M10 at the end, and task SM1 gets them.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| V-O2: Which Clone Hero version's fill rule (1.1 or 1.0) is a run priced under? | `FillDeadlineRule` (`src/core/song.h:29`), `kLegacyFillsFlag` (`src/app/config.h:69`) | "Which Clone Hero version's fill rule a run follows." | found (parent plan's row) |
| V-O11: What does the game's score counter show after each chord? | `ReplayChord::cum_onscreen_total` (`src/core/replay.h:223`) | "The running total as the game's counter shows it" | found (parent plan's row) |
| V-O12: What would the run score with no Star Power, and what is the best path worth? | `hydra_replay score` with no `--acts`, and `hydra_replay dump` path 0 | "analyze the chart and give the paths the engine finds, best one first." | found (parent plan's row) |
| V-O14, V-O15, V-O16, S-O23: Which chart does a typed name mean, and which files are its notes, stems and song.ini facts? | `hydra_replay find` (`tools/replay_find.h`) | "Every answer here comes from the owner that already gives it to the app" | found; built and merged (row P7) |
| V-O17: Which song speeds does the game allow, and how is a song timed at one? | `kMinSpeedPercent`, `kMaxSpeedPercent`, `Song::set_speed_percent` (`src/core/model.h:127-135`) | "Clone Hero's song speed setting, a whole percent: its default and its two limits" | found (parent plan's row) |
| V-O18: Is the played path one of the paths Hydra found for the chart? | None | None | none. Question 9. |
| V-O20: What colour is the multiplier disc's number? | None in the engine | None | none; tool-owned under answer 2, read raw. `read_disc_colour` (`tools/fcvideo/disc.h:26`) reads it. |
| V-O22: What does the game's end-of-song screen say? | None in the engine | None | none; tool-owned under answer 2, read raw. Built (row P1). |
| M1: Which chords did the player activate Star Power on, judged from what the disc showed? | None | None | none. Question 2. |
| M2: Where did each Star Power window end in the played run, judged from the score? | None | None | none. Question 3. |
| M3: Which chord lost points, how many, and is the loss frontend, backend, dynamics or declared? | None | None | none. Question 4. |
| M4: Is the run a full combo? | None | None | none. Question 5. |
| M5: Do the squeeze points on the game's end screen agree with Hydra's losses? | None | None | none. Question 6. |
| M6: Does the score read off the screen follow the score the engine says the chords total at that time? | The comparison has no owner. | `tools/fcvideo/hud.h:10-12` "Whether a box's readings follow Hydra's curve is Hydra's question, asked by `hydra_replay video-check`, not here." | none for the comparison. Question 7. |
| M7: Does the multiplier disc ramp where the engine says it should? | Where each step lands: `ReplayChord::multiplier_after` and `multiplier_shown` (`src/core/replay.h:201`, `:209`). The comparison has no owner. | `src/core/replay.h:206-208` "It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends." | found for the engine side; none for the comparison. Question 8. |
| M8: Which digits of the on-screen score must have changed between two quiet stretches, so the score box can be found? | `changed_places` (`tools/fcvideo/hud.h:95`) | "The decimal places (bit 0 = ones) whose cell looks different between two shown totals" | found, inside the walled tool |
| T1: Where does each glyph of the number sit inside the box, on this frame? | None yet. Tool-owned under answer 2: a pixel measurement. | The README's requirement, line 275: the layout "is measured" from the video | none; task FG1 builds it |
| T2: Does a box read as a line of digits? | None yet. Tool-owned under answer 2: a pixel check that states no game fact. | README lines 282 to 284: "reads as a full row of cells" | none; tasks FG1 and FL1 build it |
| T3: What number does a box show on this frame? | `read_cell` (`tools/fcvideo/digits.h:72`) compares a cell with a set of pictures. Learning the set from the video, and the text reader as fallback, have no code yet. Tool-owned under answer 2, read raw. | "It knows nothing about the game's rules; it only compares pixels." | found for the comparison; none for the rest, tasks FL1 and FO1 build it |
| T4: Which boxes are tried, and in what order? | `layout_candidates` (`tools/fcvideo/hud.h:51`) for the presets. The order across `--roi`, presets and the search has no code yet. Tool-owned under answer 2. | "every entry whose size matches exactly, as written; then every entry of the same shape" | found for the presets; none for the order, task FB1 builds it |
| T5: Which part of the picture is searched for the score box, and how strong must a pixel be to count? | `score_activity`, `box_from_activity` (`tools/fcvideo/hud.h:113`, `:118`). The region and the cutoff have no value. Tool-owned under answer 2. | "The smallest rectangle holding every pixel whose strength is at least `fraction` of the map's strongest" | found for the functions; rules R6 and R7 say how the two settings are handled |
| T6: Which song time does a video frame show? | None yet. `Alignment::offset_ms` (`tools/fcvideo/align.h:35`) holds the offset. Tool-owned under answer 2: a fact about the file. | README lines 679 to 681 | none; task FW1 builds it |
| M9: At which song times does the multiplier disc's number change, so the disc box can be found? | `ReplayChord::multiplier_shown` (`src/core/replay.h:209`), set by `shown_multiplier` (`src/core/timing.h:63`); `hydra_replay score` writes it and each chord's `ms` (`tools/replay.cpp:502`, `:516`). The number changes at the `ms` of each chord whose `multiplier_shown` differs from the chord before. | `src/core/timing.h:61-62` "The multiplier the game's disc shows for a chord: its combo multiplier, times kStarPowerMultiplier when Star Power pays the chord."; `src/core/replay.h:206-208` "It is Hydra's figure, not a claim about what the game's disc reads on a chord hit just after SP ends." | found (SM1). The second quote is why FS1 uses only changes before the first chord Star Power pays (row M10), where no Star Power end is near. |
| M10: Until what song time is the on-screen score certain to hold no Star Power points, so the score-box search knows where to stop? | `ReplayChord::in_sp` (`src/core/replay.h:205`), written per chord by `hydra_replay score` (`tools/replay.cpp:512`). The time is the `ms` of the first chord with `in_sp` true, in a score file made with a path. | `src/core/replay.h:202-204` "Star Power paid this chord something: at least one window's core::paid_by_sp is true for it" | found (SM1), for a score file made with `--path`. A score file made with no path has no such chord. |

SM1's two rows came from one read-only scout, each re-read by a second scout that tried to refute it; both were confirmed. M9 and M10 are the same kind of question as M8: a number Hydra wrote, used inside the walled tool to find pixels.

Which path's score file `read` takes is the README's rule, line 86: "By default the pass stops where Hydra's optimal path makes its first activation". So the chain makes the score file with `hydra_replay dump` and then `hydra_replay score --path <that dump> --index 0` (`--path` names a dump file and `--index` picks its entry, default 0, `tools/replay.cpp:992`, `:995`), the best path (row V-O12: best one first). A run whose player activated earlier than that path gives a stretch with doubled scores in it; the stage's message names `--probe-until`, which overrides the time.

## The rules

Each rule is a pixel-reading rule. Under the label "Tools own them" (the parent plan's answer 2, row U1) the tool owns it. Each names the README line or the user's words it comes from. None comes from the deleted Python.

- R1. A box is cut into glyphs from its own pixels on each frame. No digit count, separator count, cell size or pitch is fixed in the code. (The second request; README line 275 for "measured".)
- R2. A box "reads as a line of digits" when it cuts into glyphs and the text reader returns one run of digits and separators for it. A preset or typed box whose score box fails this on the teaching frames does not fit. (README lines 282 to 284; the coordinator's "structural check".)
- R3. The glyph shapes are learned from two kinds of lesson. One is this video's own frames, with the text reader's text as the label. The other is the labelled crops in `testdata/fcvideo/`, each named by the number read off it by eye, which ship beside the tool. A lesson teaches only when its glyph count equals its text's character count. The ten old digit pictures in `tools/fcvideo/data/digits` are not used to read. Build 1 measured why both kinds are needed: the text reader read no disc crop of either layout, so a disc can be taught only from labelled crops; score shapes taught on one layout match the other layout's digits at 0.82 to 0.98 but not its thousands separator (best match 0.51 to 0.79, under the 0.8 cutoff), while disc shapes taught on one layout match the other layout's disc at only 0.55 to 0.71, and for x8 the best match is a wrong digit or none. So a layout needs its own score crops and its own disc crops. The learn test prints these likenesses. (The second request; the user: "so you just saved like 30 screenshots and now you're pretending those don't exist?")
- R4. The text reader's answer is believed only when two of the sizes it tries agree (README line 327). Characters that are not digits or separators are kept in the raw text and left out of the number. Text with two separate runs of digits is unread.
- R5. Without `--roi`, every preset whose width and height match the video is tried first, as written, then every preset of the same shape scaled, then the behaviour search. `--no-presets` skips the presets. `--roi` places a box by hand instead of searching. (README lines 80, 112 to 117 and 124 to 129.)
- R6. The score-box search covers the whole picture. The README gives no region: the boxes "are not given as fixed pixel coordinates" (line 236).
- R7. The README gives no cutoff for how strong a pixel must be, and one typed value would be a guess. So the search tries a list of cutoffs from strict to loose and keeps the first whose box passes rule R2. No single cutoff is trusted; the check decides. `--activity-cutoff` tries one value only.
- R8. The README has a preset "win" when it passes the gates (line 115). The gates are the score-curve and disc-ramp comparisons (lines 247 to 250). Those are rows M6 and M7 and belong to Hydra's side. Inside the wall a box is judged by rule R2 alone. The two gates print in `video-check`, and say "not available" until questions 7 and 8 are answered.
- R9. The disc's number is read on every frame and written as read, beside its colour (README lines 341 to 342).
- R10. A frame's song time comes from frames per second of song, which is the video's frame rate divided by the speed (README lines 679 to 681).
- R11. The disc box search is by behaviour: the disc changes at the moments its number steps and sits still otherwise (README lines 243 to 246). Which moments those are is row M9.
- R12. Every setting the tool owns (the 120 teaching frames, the cutoff list, the fallback's budget, how sure a match must be) is a named constant with its reason beside it and a typed option that overrides it. None is a fact about the game.

## Global Constraints

- S1. `hydra_fcvideo` links no Hydra library but `hydra_platform`.
- S3. No rule is copied from the Python. A step that needs a rule with no owner row stops and goes to the user.
- S5. No code, test or data file names a video path or a video id. No test opens a video file.
- F1. No test draws its own frame for a new reader. A test of a new reader uses a real picture that lives in the repo.
- F2. A row with no answer is never built. `video-check` prints "not available" and names the row.
- F3. A value the tool cannot read is written as unread with its reason. It is never filled in, and a wrong number is never written in its place.
- F4. No stage failure ends `read` without a readings file, once the video and the song's audio have opened.
- F5. Every failure message names the stage that failed and the option that fixes it.

## Builds

The main session builds. Agents build nothing.

The new test files are picked up by a glob, but a new `.cpp` of the tool must be listed in `hydra_fcvideo_lib` in `CMakeLists.txt`. Four wave 1 tasks add files to that one list, so none of them edits it. The main session adds the four new lines (`glyphs.cpp`, `learn.cpp`, `ocr.cpp`, `boxes.cpp`) when it joins wave 1 and before build 1. FW1 adds only its own two (`pass.cpp`, `stages.cpp`). VC1a's one `CMakeLists.txt` line is in a different list and is its own.

Two builds get to the working state. Build 1 joins wave 1: FG1, FL1, FO1, FB1 and VC1a. It builds `hydra_tests` and `hydra_replay`. Build 2 is FW1. It builds `hydra_tests` and `hydra_fcvideo`. RD1 runs on build 2.

A third build is needed only if SM1 finds an owner for M9 after wave 1 has been built, because FS1 then lands on its own. After that, each batch of answered questions is one more build, for the VC2 tasks it unlocks. No task changes `src/ui`, so no real-app GUI check is needed.

## The tasks

Executors are Opus agents, each in its own worktree cut from main. Scouts are read-only Sonnet agents. Every brief carries the status rule. The order is: PRE1, SM1 and DP0 first, side by side. Then wave 1, five executors side by side. Then FW1. Then RD1. Then RM1.

### PRE1: put the user's words where a plan can cite them

The main session. Depends on nothing.

Acceptance: a fixed-string grep finds "Tools own them", "get the new tool into a working state" and "it shouldn't break the instant it encounters a format it doesn't expect" in a session card under `docs/sessions/`. Settles rows U1 and U2.

### SM1: the two rows this plan's map lacks

One read-only scout. Depends on nothing. Owns no file. Cap: 30 minutes. If the cap is hit, it reports the rows it finished and the ones it did not.

It is briefed with questions M9 and M10 in the words of the Owner map, and nothing about how to build them. A second scout re-reads each row and tries to refute it, as SM0's rows were.

Acceptance: each has a row with an owner and its own words quoted, or Status `none` with the search that found nothing. A `none` row that is a game or Hydra question goes to the user. Until it is answered, the step that needs it is skipped with a reason (see FW1).

### DP0: the corpus of real crops

The main session. Waits for: question 1's yes. Uses `ffmpeg` to cut crops from frames of the videos in `C:\ytdl\videos` that day (row U4). Cap: 60 minutes. If the cap is hit, it reports which layouts are done and which are not.

It writes `testdata/fcvideo/<layout>/`, one folder per layout, for every different layout among those videos, and at least the layout the coordinator's test ran on. The folder name is a plain word for the layout and names no video. Each folder holds:

- At least eight crops of the whole score box at different scores, named `score_<number>.png`. Between them they show all ten digits, a score with no separator and a score with two.
- One crop of the whole disc box per number the disc shows in that video, named `disc_<number>.png`.
- Beside each crop, `<same name>.ocr.txt`: exactly what `winocr.ps1` printed for that crop, saved as it came. This is data from the real reader, so tests need not start it.
- One crop of something that is not a number, named `other_1.png`, with its `.ocr.txt`.

The main session reads each number off its picture by eye, with the Read tool, and that number is the file's name.

Acceptance:

- Every file name gives the number its picture shows. The main session opens each picture and confirms it.
- No file or folder names a video, a video id or a video's hash (S5). The reviewer of wave 1 greps the folder for `ytdl`, `source_video`, `source_md5`, `.mkv`, `.webm` and `.mp4`.
- The report to the user says, per layout, how many crops the text reader read as the number in the name, and quotes each one it did not. This settles row U8 for the score and row U5 for the disc. If the text reader cannot read the disc crops of any layout, the main session says so before wave 1, and FL1's disc acceptance line becomes "the disc number is unread with a reason".

### FG1: cut a box into glyphs

One executor. Waits for: DP0. Owns `tools/fcvideo/glyphs.h`, `tools/fcvideo/glyphs.cpp` (new) and `tests/test_fcvideo_glyphs.cpp` (new). Uses row T1. Builds rule R1.

One function other tasks call is fixed here, so wave 1 can run side by side:

```
std::vector<Rect> cut_glyphs(const Grey& box);
```

It returns the glyphs' rectangles, left to right, from the box's own pixels. A box with no ink gives an empty list.

Acceptance, over every layout folder in `testdata/fcvideo/`, found by listing the folder so a new layout is tested by adding its folder:

- For each `score_<number>.png` whose saved text is that number with or without separators, the glyph count equals the character count of the saved text. This fails if two digits merge, one splits, or a separator is lost.
- The rectangles are in left-to-right order and do not overlap.
- A crop with nothing drawn in it gives no glyph. The test uses a real corpus crop's own blank margin, cut by rectangle, not a picture made in code (F1).
- The reviewer greps `glyphs.cpp` for number literals and reads each hit. None is a digit count, a separator count, a cell size or a pitch (R1).

### FL1: learn the shapes from the video, and read with them

One executor. Waits for: DP0. Owns `tools/fcvideo/learn.h`, `tools/fcvideo/learn.cpp` (new) and `tests/test_fcvideo_learn.cpp` (new). Uses rows T2 and T3. Builds rule R3 and the first link of the reading chain. It calls `cut_glyphs` (FG1) and `read_cell` as they are.

It writes two things. A learner takes a list of box pictures, each with the text read for it, and builds a set of shapes, one per character seen. A reader takes a box picture and the set and gives the number, or nothing with a reason: a glyph that matches no learned shape, or matches two about equally.

Acceptance, over every layout folder in `testdata/fcvideo/`:

- Leave one out: for each score crop, the learner is taught every other score crop of that layout, with the numbers in their file names as the text. The reader then reads the crop left out. When every digit of that crop appears in the others, which the test works out from the file names, it must read the number in its name. This fails if a shape is learned from the wrong glyph or the reader confuses two digits.
- When a digit of the crop left out appears in no other crop, the reader gives nothing, with a reason that names an unlearned shape. It must not give a number (F3).
- A set taught on one layout's crops, given another layout's crop, gives that crop's own number or nothing. It never gives a different number. This is the test of "a format it doesn't expect".
- The same two tests hold for the disc crops.
- A crop whose saved text holds a character that is not a digit or separator still teaches, and its number is spelled without that character. If no corpus crop has one, the reviewer says so in its report and the case rests on RD1.
- `other_1.png` reads as nothing.
- The reviewer reads both files for any shipped picture, any fixed size and any list of numbers, and finds none.

### FO1: the text reader as a second reader

One executor. Depends on nothing; its tests wait for DP0. Owns `tools/fcvideo/ocr.h`, `tools/fcvideo/ocr.cpp` (new), `tools/fcvideo/winocr.ps1`, `tools/fcvideo/endscreen.cpp` only where it starts the script, and `tests/test_fcvideo_ocr.cpp` (new). Uses row T3. Builds rule R4.

`winocr.ps1` gains a way to read many pictures in one start, and keeps reading one picture exactly as today for the end screen. `ocr.*` holds the one function that turns the script's printed text into a number or "unread, because".

Acceptance:

- For every `.ocr.txt` in the corpus, the number the parser gives is exactly the text's own digits: it never makes up, drops or turns a mark into a digit. Where the text reader saw every digit right, that is the number in the crop's file name. One saved text cannot show a digit the reader got wrong: `plain/score_157430.ocr.txt` reads "1571430", the separator read as a 1, and nothing in that text tells it from a real 1,571,430. Rule R4's two-size agreement is the guard for that, and RD1 is the first place it is measured.
- For each `.ocr.txt` that holds the number plus other characters, the parser gives the number and keeps the raw text.
- `other_1.ocr.txt` parses as unread.
- A script that fails to start, exits non-zero or prints its own error line gives unread with that line as the reason. The test hands the parser the error lines `winocr.ps1` itself prints, read from the script file by the test.
- The end screen still reads as before: the existing end-screen tests in `tests/test_fcvideo.cpp` are unchanged and pass in build 1.

### FB1: which boxes are tried, and in what order

One executor. Depends on nothing. Owns `tools/fcvideo/boxes.h`, `tools/fcvideo/boxes.cpp` (new) and `tests/test_fcvideo_boxes.cpp` (new). Uses row T4. Builds rule R5 and the box chains.

It writes one function that takes the typed boxes if any, the presets, the video's size, the `--no-presets` switch and a "does this box fit" check handed in by the caller. It returns the first that fits and where it came from, plus every one it tried with the reason the check gave. When none fits, it says so, and the caller runs the search. The presets' own order comes from `layout_candidates`, called as it is.

Acceptance, using the real `tools/fcvideo/data/layouts.json`:

- With a typed box, it is the only one tried, and no preset is offered.
- With none typed, the boxes are offered in exactly the order `layout_candidates` returns for that size, called in the test. The first one the check accepts is returned, and the ones before it are listed with their reasons.
- With `--no-presets`, no preset is offered.
- A video size no preset matches, exactly or by shape, offers no preset and reports that none matched. Nothing throws.
- When the check accepts none, the result says none fit and lists every box tried. Nothing is returned as a fallback.
- The reviewer reads `boxes.cpp` and confirms it compares no pixel and no number itself.

### FS1: find the disc box by behaviour

One executor. Waits for: SM1's row M9 with an owner (found), and FG1 for `cut_glyphs`. Owns `tools/fcvideo/discsearch.h`, `tools/fcvideo/discsearch.cpp` (new) and `tests/test_fcvideo_discsearch.cpp` (new). Builds rule R11.

Until this task lands, the disc box comes from a preset or from `--roi disc=`. A run with neither marks the disc stage failed, naming `--roi disc=` and row M9, and reads the score anyway.

It reads the change times from the score file (row M9), keeping only those before the first chord Star Power pays (row M10). Then, over the teaching stretch, it finds the part of the picture whose pixels change at those times and sit still between them, the way `score_activity` does for the score box. A disc box it finds must also read as one glyph or two (rule R2, with FG1's `cut_glyphs`).

Acceptance:

- The change-time list, on the score file the test makes with `hydra_replay`'s own writer from a chart in `testdata/input` with `--path <its dump> --index 0`, equals the `ms` of every chord whose `multiplier_shown` differs from the chord before, up to the first chord whose `in_sp` is true. The test works that list out from the engine's replay rows, called in the test. It fails if a change is missed, a Star Power change is let in, or the list runs past the first paid chord.
- A score file with no paid chord gives every change and says so; a score file with no change gives an empty list, and the search then marks the disc stage failed naming `--roi disc=`. Nothing throws.
- Finding the box in real frames has no test, because it needs a video. Its check is RD1, on the stream layout no preset covers.
- The reviewer greps the task's files for number literals and reads each hit (R12), and for `refs.json`, `ytdl`, `source_video`, `.mkv`, `.webm` and `.mp4` (S5).

### VC1a: `hydra_replay video-check`, the part that needs no answer

One executor. Depends on nothing. Owns `tools/replay_video.h`, `tools/replay_video.cpp` (new), `tests/test_replay_video.cpp` (new), the one `video-check` line in `tools/replay.cpp`, and the `hydra_replay_json` source line of `CMakeLists.txt`. Uses rows V-O2, V-O11, V-O12 and V-O17.

The command takes the readings file and the chart. It writes one JSON file with these parts, in this order.

- The stages, copied from the readings file as given.
- The chart, and the fill rule the run was priced under (V-O2).
- What the engine says about the chart: the best path's score and the score with no Star Power (V-O12), each from its owner called as it is.
- What was read, copied as given: the alignment, the end screen, which boxes were used, and how many frames had a score read and a disc number read.
- One line for each of rows M1 to M7 and V-O18: "not available: row M1 has no owner yet", and so on.

It compares nothing. The end screen's score and the engine's best score sit side by side as two values; the command does not say which is bigger. The playback speed the readings file states is handed to the engine's own speed setting (V-O17).

Acceptance, on a chart in `testdata/input`:

- The best score and the no-Star-Power score in the output equal what the owners return for that chart, called in the test.
- The output holds a "not available" line for each of the eight rows, and each names its row. The test reads the row ids from the one list the command prints from, by name, and checks every one appears.
- A readings file the test writes with no frames and one stage marked `failed` is accepted: the command exits 0, copies the stage with its reason, and reports zero frames read. That file is input for the real code and states no reading.
- A readings file that does not exist ends the run with a message naming the path.
- The reviewer reads `replay_video.cpp` for any comparison, sum or difference of a reading with an engine value, and finds none (F2).
- The reviewer greps this task's files for `refs.json`, `ytdl`, `source_video`, `.mkv`, `.webm` and `.mp4` (S5).

### FW1: connect the readers to `read`, with the chains and the stages

One executor. Waits for: FG1, FL1, FO1 and FB1 merged, and SM1's report on row M10 (an owner, or `none`; with `none` the search skips as stage 2 says). Owns `tools/fcvideo/main.cpp`, `tools/fcvideo/pass.h` and `tools/fcvideo/pass.cpp` (new), `tools/fcvideo/stages.h` and `tools/fcvideo/stages.cpp` (new), `tools/fcvideo/hud.h` and `tools/fcvideo/hud.cpp` for the reading's new fields, `tools/fcvideo/align.*`, `tools/fcvideo/decode.*`, the `hydra_fcvideo_lib` lines of `CMakeLists.txt` for its own two new files only (the main session added wave 1's, see "Builds"), and `tests/test_fcvideo_pass.cpp` (new). Uses rows T5, T6, M8 and SM1's rows.

`read` gains these stages, in this order. `calibrate` runs the first four and stops.

1. **Teaching frames.** It decodes the teaching frames, spread evenly over the video (R12).
2. **Boxes.** It runs FB1's function for the score box. The check it hands in is rule R2 on the teaching frames. If none fits, it runs the search over the whole picture (R6), trying the cutoff list (R7). The search needs row M10's time; if that row has no owner and `--probe-until` was not typed, the search is skipped with that reason. Then the disc box chain.
3. **Learning.** It teaches FL1's learner from the teaching frames the text reader read and from the labelled crops of `testdata/fcvideo/` (R3, R4), for the score and for the disc. The crops and the `.ocr.txt` beside each are found beside the exe, copied there at build time the way `winocr.ps1` is. A crop's lesson text is its saved text when that text's digits are the number in the crop's name (so a separator the box shows is a character of the text), else the number in its name; a crop whose name ends `_overlap` teaches nothing, because a digit of it is covered (`tests/test_fcvideo_learn.cpp` does the same). A disc number left unread says which layouts' disc crops were tried and that adding crops of this layout fixes it.
4. **Calibrate result.** It saves a crop of each box and writes the stages so far.
5. **The pass.** It decodes the video once, cropped to the rectangle that holds both boxes. For each frame it writes the video time, the song time (R10), the score, the disc's number and the disc's colour. A value the learned shapes cannot read goes to the text reader when the box's pixels differ from the last frame that was read, until the budget is spent.
6. **The file.** It writes everything `read` writes today, the stages, the boxes used, the counts and the frames.

`decode.*` gains a way to decode chosen frames and a stretch, so the first four stages do not decode the whole video. `align.*` gains the one function that turns a frame's index into a song time (R10). Each frame's reading gains two fields: which reader gave the score (learned shapes or text reader), and the reason when a value is unread.

Acceptance:

- `stages.*` is tested by itself, with no video: a stage marked failed makes the exit code the fixed non-zero one; every failed or skipped stage must carry a reason and a fixing option, and the writer refuses to write one that lacks either (F5). The test tries to record a failure with no option and requires the refusal.
- Each chain's end is a test on `stages.*` and FB1's function with a check that refuses everything: the score-box stage ends `failed` naming `--roi score=`; the disc stage ends `failed` naming `--roi disc=`; the later stages are still attempted, and the file is still written (F4). It needs no video and names none.
- The frame-to-song-time function is tested on the README's own numbers: at speed 0.5, a 60 frames per second video is 120 frames per second of song (lines 686 to 687). Two frames one frame apart are half as far apart in song time at speed 0.5 as at speed 1, and the frame at the offset's own video time is song time 0.
- The reviewer reads every `throw` and every call that can throw between "the video opened" and "the file is written" in `main.cpp` and `pass.cpp`, and confirms each is caught and becomes a stage entry (F4). The reviewer names any that is not.
- The readings file's field list holds no game answer: no "Star Power on" field, no "full combo" field, and no comparison with a total from `score`'s file (S1, F2). The reviewer reads the writer.
- Every tool setting is a named constant with a reason beside it and a typed option (R12). The reviewer greps the task's files for number literals and reads each hit.
- The main session runs `tests/test_layering.cpp`'s wall case in build 2 and it passes with `hydra_fcvideo` linking only `hydra_platform` (S1, row U3).
- The reviewer greps this task's files for `refs.json`, `ytdl`, `source_video`, `.mkv`, `.webm` and `.mp4` (S5).
- Reading a real video through the whole pass has no test, because that needs a video. Its check is RD1. That gap is under "Out of scope".

### RD1: the real runs

The main session, after build 2. It is not a test, and nothing in the repo records which videos it used.

It lists the videos in `C:\ytdl\videos` that day. It runs the chain on two: one whose size matches a shipped preset, and the stream layout no preset covers, which the coordinator's test used. On each it runs `calibrate` first, then the five commands. Cap: three runs of `read` per video, and 30 minutes of tracing per failure. A failure not traced by then is reported as untraced. If the folder holds no video, or no chart in the library matches, it tells the user and stops.

Acceptance:

- On both videos, `read` writes a readings file, and `video-check` and `report` produce the report. The report to the user leads with every stage that was not `ok` and its traced cause, by file and line.
- On the unseen layout, no option names a font, a digit size or a digit count. The main session gives only what a stage's own message asked for, and its report lists each option it had to give.
- The report gives, per video: which boxes were used and where they came from; how long `calibrate` took; how many teaching frames taught; the share of frames read by the learned shapes, by the text reader, and unread, for the score and for the disc; the seconds the text reader cost in all and per read; and the whole run's time beside the video's length.
- It reports the share of disc frames read while the disc's colour is furthest from the opening's (row U5).
- It reports which cutoff in the list found the box, if the search ran (R7).
- No path, name or id of a video is written into any tracked file. `git status --short` shows no changed tracked file when it ends (S5).
- A layout that failed becomes a corpus folder: the main session cuts its crops as DP0 does and reports the new folder, so the failure is a test case from then on.

### RM1: make the README say what the tool does

One executor, in the `video-tools` repo (its own branch and review). Waits for: RD1. Owns `README.md` there and nothing else.

It rewrites the paragraph "Fit the grid to the whole number" (lines 275 to 285) to the method of "How the digits are read" and rules R1 to R3, and the lines that say the digits are read from shipped pictures, so the README matches the tool as RD1 ran it. It adds `calibrate`'s crops and the `stages` list where the README describes outputs. It touches no other method.

Acceptance: the reviewer reads the README against `tools/fcvideo/main.cpp` and the readings file as RD1 produced it, and finds no sentence that describes a grid fitted to the whole number or a shipped digit picture used to read.

### VC2: one answer of `video-check` per answered question

One executor per answered row, side by side where they own different files. Each waits for its own question: VC2-M1 for question 2, VC2-M2 for 3, VC2-M3 for 4, VC2-M4 for 5, VC2-M5 for 6, VC2-M6 for 7, VC2-M7 for 8, VC2-Q3 for 9. Each owns one new file, `tools/replay_video_<row>.cpp`, and one new test file.

Each is planned when its answer exists, because its acceptance test states the behaviour the answer gives. Nothing of it is written before then. Until then its "not available" line stays (F2).

Acceptance, for every one: the owner the answer names is called as it is, the reviewer names the call and finds no second copy of the rule, and the "not available" line for that row is gone while the other rows' lines are unchanged.

## The live steps

None. No step of this plan touches the running game. DP0 and RD1 read video files and chart files.

## Questions for the user

Question 1 is a permission. Questions 2 to 9 are game or Hydra questions with no owner. I give no answer to any of them. The main session asks them one at a time, and adds a real example to each from RD1's runs before it asks, because I ran nothing and will not make an example up. Until one is answered, its line in the report reads "not available" and names its row.

1. **May real crops of the game's screen be checked into the repo as test pictures?** They are small PNG crops of the score box and the disc box, about a dozen per layout, from several layouts, cut from your videos. Nothing in them or beside them names a video. They are what lets a new layout become a test case. Without them the glyph cutter, the learner and the text-reader parser have no test, and the only check of the whole reader is RD1's runs.
2. **(Row M1.) Which chords did the player switch Star Power on at, going by the disc?** You would see it as the report's list of activations played. The tool gives the disc's number and colour on every frame. What combination means "Star Power is on", and how a lit stretch is matched to an activation point, has no owner.
3. **(Row M2.) Where did each Star Power window end in the run, going by the score?** You would see it as each activation's end in the report. The engine says where a window ends for a path as planned. Where it ended in a recorded run has no owner.
4. **(Row M3.) Which chord lost points, how many, and is each loss frontend, backend, dynamics or declared?** You would see it as the report's loss table, which is the reason the report exists. The engine prices each note and each window. Turning a gap between the screen and the engine into a loss at a chord, and naming its kind, has no owner.
5. **(Row M4.) Is the run a full combo?** You would see it as the line that says the run is a full combo, or as a refusal to print a loss table. No engine code says what in the readings makes a run a full combo.
6. **(Row M5.) Should the squeeze points on the game's end screen be compared with Hydra's losses, and what if they differ?** You would see it as a warning line under the end screen's figures. Reading the end screen's number is the tool's. What "Hydra's losses" are for this, and whether the two must agree, has no owner.
7. **(Row M6.) When does the score read off the screen "follow" the engine's score?** You would see it as the score-reader check: passed, or the run refused. The engine gives the total after each chord. How close a reading must be, at which moments, and over which stretch of the song, has no owner.
8. **(Row M7.) When does the disc "ramp where the engine says"?** You would see it as the disc-reader check: passed, or the run refused. The engine gives the multiplier after each chord. How close in time a disc step must be has no owner.
9. **(Row V-O18, the parent plan's Question 3.) Should the report say whether the played path is one Hydra found?** You would see it as the line that names the played path as Hydra's best, another found path, or neither. No engine code answers "is this path one of the found paths", and what counts as the same path has no owner. This waits for question 2, because there is no played path until then.

## Out of scope

For the user to approve.

- A test that reads a real video through the whole pass, or that decodes or aligns one. Each needs a video. Their only check is RD1.
- Moving on to the next preset by itself when a gate fails (README lines 115 to 117). The gates are rows M6 and M7. Until they are answered, a box is picked by rule R2.
- The pooled vote over the frames that show one held number (README lines 289 to 293), and the second digit lesson from the engine's totals (lines 295 to 320), which needs the played path. RD1 reports the share of frames unread; if that share blocks the report, these are the next plan.
- The display-lag measurement, `--teach`, `--known-loss`, `--roi-shift` and the cross-fade band.
- `<video>.activity.png`. The repo has a PNG reader and no PNG writer (row P12). `calibrate`'s crops come from `ffmpeg`.
- A cache of the readings. Every run of `read` decodes the video.
- Removing the ten shipped digit pictures and `digits.json`. `read` stops using them; deleting them is a separate yes.
- Reliability of the audio alignment and of the end-screen read on an unseen video. This plan changes neither; RD1 reports their stages like any other.
- One command that runs all five. The main session runs them in order.
- Per-frame glyph cutting in place of the README's fitted grid (R1 to R3), and judging a box by rule R2 alone (R8). Both are tool-owned reading choices, listed so you can say no.
- Rewriting the skill and the memory notes that still name the Python scripts. That is the parent plan's SR3.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| One run goes from a video to a report through five commands | "Read this first" | RD1 | RD1: on both videos a readings file and a report are produced; every stage not `ok` leads the report with its traced cause |
| The tool links only `hydra_platform` | S1 | FW1 | The wall case of `tests/test_layering.cpp` in build 2 |
| The readings file states no game answer | S1 | FW1 | The reviewer's read of the writer: no Star Power field, no full-combo field, no comparison with `score`'s totals |
| No rule comes from the Python; each tool rule names its README line or the user's words | S3; "The rules" | FG1, FL1, FO1, FB1, FW1 | Each task names the R-rules it builds; the reviewer checks each against its source |
| A row with no answer is not built and prints "not available" naming the row | F2 | VC1a, VC2 | VC1a's test that all eight lines appear, each with its row id; VC2 removes only its own line |
| `video-check` compares nothing until a question is answered | VC1a | VC1a | The reviewer's read of `replay_video.cpp` for any comparison, sum or difference |
| The engine values in the report come from their owners | VC1a | VC1a | VC1a's test calls the owners on a `testdata/input` chart and compares |
| No file names a video, and no test opens one | S5 | DP0, VC1a, FW1, RD1 | The grep in DP0, VC1a and FW1; RD1's clean `git status --short` |
| No test of a new reader draws its own frame | F1 | FG1, FL1, FO1 | Their tests read only `testdata/fcvideo/`; the reviewer reads each for a picture built in code |
| No digit count, separator count, cell size or pitch is fixed | R1 | FG1, FL1 | FG1's glyph-count test over every layout folder; the reviewer's grep of `glyphs.cpp` and read of `learn.cpp` |
| The shapes are learned from this video, not shipped | R3 | FL1 | FL1's leave-one-out test per layout; the reviewer finds no shipped picture in `learn.*` |
| An unseen format gives the right number or unread, never a wrong number | F3 | FL1, FO1 | FL1's cross-layout test and unlearned-digit test; FO1's "never a different number" test over every saved text |
| A mark beside the number does not break the read | "No font, size or count is assumed"; R4 | FL1, FO1 | FL1's extra-character case; FO1's test on saved texts that hold other characters |
| The text reader is believed only when two sizes agree | R4 | FO1, FW1 | FW1's reviewer names the line that asks for two sizes; RD1 reports the cost per read |
| Each stage has a chain that ends in a message naming the fixing option, never a crash | "The fallback chains"; F5 | FB1, FW1 | FB1's "none fit" and "no preset matches" tests; FW1's chain-end tests; `stages.*` refuses a failure with no option |
| A readings file is always written once the inputs opened | F4 | FW1 | FW1's chain-end test that the file is still written; the reviewer's read of every `throw` on that path |
| A failed stage marks the rest unread with the reason, and later stages still run | "Partial results" | FW1, VC1a | FW1's chain-end tests; VC1a accepts a file with a failed stage and copies it |
| Presets are tried exact size first, then scaled; `--roi` replaces them; `--no-presets` skips them | R5 | FB1 | FB1's order tests against `layout_candidates`, called in the test |
| The search covers the whole picture and trusts no single cutoff | R6, R7 | FW1, RD1 | The reviewer confirms no region constant and that each cutoff's box is put to rule R2; RD1 reports which cutoff found the box |
| Inside the wall a box is judged only by rule R2; the gates print on Hydra's side | R8 | FB1, FW1, VC1a | FB1's reviewer confirms `boxes.cpp` compares nothing; FW1 stage 2; VC1a's lines for M6 and M7 |
| `disc_number` stays, is read on every frame, and the tool gives it no meaning | "The disc's number stays"; R9 | FL1, FW1 | FL1's disc tests; FW1 stage 5; the reviewer's read for a list of numbers |
| A cheap calibrate pass runs before the full decode | "A cheap check first" | FW1, RD1 | FW1's stage order; RD1 runs `calibrate` first and reports its time |
| The text reader fallback is capped at the video's length | "How the digits are read" | FW1, RD1 | The named constant and its option (R12); RD1 reports the seconds spent |
| Every tool setting is a named constant with a reason and an option | R12 | FW1 | The reviewer's grep for number literals |
| A frame's song time uses frames per second of song | R10 | FW1 | FW1's speed test on the README's own numbers |
| The disc search is not built until M9 has a row, and a run that needs it says so | FS1 | FS1, FW1 | FS1's `Waits for`; FW1's disc chain-end test names `--roi disc=` and M9 |
| A setup time with no owner skips its step with a reason; nothing falls back to a time of its own | FW1 stage 2 | FW1, SM1 | The reviewer names the skip line; SM1's rows |
| A new layout becomes a test case | DP0; RD1 | DP0, FG1, FL1, RD1 | The tests list `testdata/fcvideo/` instead of naming layouts; RD1 turns a failed layout into a folder |
| The rows the map lacks get a scout, not a planner's guess | Owner map | SM1 | SM1's two rows, each re-read by a second scout |
| The README states the method the tool uses | "Is that swap yours to decide?" | RM1 | The reviewer's read of the README against `main.cpp` and RD1's readings file |
| Wave 1's new library files are listed once, by the main session | "Builds" | main session | Build 1 links; no wave 1 task edits that list |
| The user's words are citable | U1, U2 | PRE1 | PRE1's fixed-string grep |
| The corpus names no video and each crop shows the number in its name | DP0 | DP0 | The main session opens each; the wave 1 reviewer's grep |
| The end screen reads as before after `winocr.ps1` changes | FO1 | FO1 | The unchanged end-screen tests pass in build 1 |
| Every repeating step has a cap | SM1, DP0, RD1 | SM1, DP0, RD1 | 30 minutes; 60 minutes; three `read` runs per video and 30 minutes per failure |
| Two builds to the working state, a third only if FS1 lands late | "Builds" | FG1 to FW1 | The main session's build log |
| No answer to a game question is invented | "Questions for the user" | VC2 | Each VC2 task waits for its question and is planned from the answer |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: `read` lines the audio up, reads the end screen, and writes the file; it reads no frame. | code | `tools/fcvideo/main.cpp:158` `const Alignment al = align(programs, video, info, stems, speed);` and `tools/fcvideo/main.cpp:177` `doc["end_screen"] = end_screen_block(end_screen);` and `tools/fcvideo/main.cpp:180` `write_json(out, doc);` | checked 2026-11-28; `run_read`, lines 126 to 186, read whole |
| P2: Nothing in the tool calls the HUD readers: the grid is filled only by a test, and no file outside their own headers and sources names `disc_number`, `box_from_activity`, `read_disc_colour`, `decode_frames`, `score_activity`, `layout_candidates` or `read_score`. | code | `tests/test_fcvideo_hud.cpp:88` `ScoreGrid grid;` and `tools/fcvideo/digits.h:75` `never assumed: the caller fills it in` | checked 2026-11-28; `git grep` over `tools`, `src` and `tests` for each name hit only `hud.*`, `digits.*`, `disc.*`, `decode.*` and that test (Python files under `tools/ch_probe` hold an unrelated `read_score`) |
| P3: The per-frame reading has a field for the disc's number, and nothing sets it. | code | `tools/fcvideo/hud.h:129` `std::optional<int> disc_number;` | checked 2026-11-28; the same `git grep` as P2 |
| P4: The disc file reads only the colour and disowns its meaning. | code | `tools/fcvideo/disc.h:4` `a colour means (which multiplier, Star Power or not) is not this file's` and `tools/fcvideo/disc.h:26` `std::optional<std::array<double, 3>> read_disc_colour(const Frame& frame, const Rect& box);` | checked 2026-11-28 |
| P5: The tool's data folder holds the ten score digits at one cell size, two bar pictures and the presets, and no disc pictures. | code | `tools/fcvideo/data/layouts.json:2` `{"name": "splax-2026", "width": 1920, "height": 1080,` and `tools/fcvideo/data/digits/digits.json:20` `"cell_w": 21,` | checked 2026-11-28; the folder listing shows `bar_classic.png`, `bar_current.png`, `digits` and `layouts.json` only |
| P6: The score-box search functions exist and take the cutoff as an argument with no value of their own. | code | `tools/fcvideo/hud.h:118` `std::optional<Rect> box_from_activity(const ScoreActivity& act, double fraction);` | checked 2026-11-28 |
| P7: `hydra_replay find` is built and wired in. | code | `tools/replay.cpp:875` `if (args[1] == "find") {` and `CMakeLists.txt:1116` `tools/replay_find.cpp tools/replay_far.cpp)` | checked 2026-11-28 |
| P8: `hydra_replay video-check` is not written. | code | `tools/fcvideo/report.h:5` `video-check's by name, because that command's output is not written yet.` | checked 2026-11-28; `git grep` for `video-check` and `replay_video` over `tools`, `src`, `tests` and `CMakeLists.txt` hit only the tool's comments and usage text |
| P9: `score`'s file holds each chord's time, its on-screen total and both multipliers. | code | `tools/replay.cpp:493` `{"ms", c.ms},` and `tools/replay.cpp:506` `{"cum_onscreen_total", c.cum_onscreen_total},` and `tools/replay.cpp:502` `{"multiplier_after", c.multiplier_after},` and `tools/replay.cpp:507` `{"multiplier_shown", c.multiplier_shown},` | checked 2026-11-28 |
| P10: The tool's library links only `hydra_platform`, is built with `hydra_tests`, and the exe is left out of the default build. | code | `CMakeLists.txt:1034` `target_link_libraries(hydra_fcvideo_lib PUBLIC hydra_platform PRIVATE hydra_warnings)` and `CMakeLists.txt:1035` `target_link_libraries(hydra_tests PRIVATE hydra_fcvideo_lib)` and `CMakeLists.txt:1036` `add_executable(hydra_fcvideo EXCLUDE_FROM_ALL tools/fcvideo/main.cpp)` | checked 2026-11-28 |
| P11: The frame decoder decodes every frame of a video for one crop, with no way to decode a stretch or chosen frames. | code | `tools/fcvideo/decode.h:103` `DecoderChoice decode_frames(const Programs& p, const std::string& video, const VideoInfo& info,` | checked 2026-11-28 |
| P12: The repo's stb folder holds a picture reader and no picture writer. | code | `CMakeLists.txt:1017` `# third_party/json reads and writes its JSON, and stb_image (built static` | checked 2026-11-28; the folder lists `stb_image.h` and `stb_vorbis.c` only |
| P13: The Python is deleted from both side repos; the README, the pictures, `layouts.json` and `winocr.ps1` remain in video-tools. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:1` `# fcvideo` | checked 2026-11-28; `git log -1` there gives e16f7a76c38c4b85689d449e83d5e87f2c14ae1f, and `git ls-files` in each repo lists no `.py` file |
| P14: The README measures one grid in the setup stretch and stretches it to the places the score grows into. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:275` `The grid of digit cells is measured` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:277` `cells for the two places it will grow into have to be extrapolated -- carried` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:283` `reads as a full row of cells with every separator sitting in the gap the grid` | checked 2026-11-28 |
| P15: The README says the disc carries a number and a colour, and uses the number by itself. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:341` `The multiplier disc's number and its color` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:342` `together say whether Star Power is active on each frame` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:401` `the multiplier must never drop back below x4 once it gets` | checked 2026-11-28 |
| P16: The README's preset order, and its rule that the gates decide which boxes win. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:112` `every entry whose width and height match the video` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:114` `boxes as written, through the same gates. The first one that passes every gate` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:116` `behaviour search runs as it always did, so a preset that does not fit costs a` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:80` `place a HUD box by hand instead of searching for it` | checked 2026-11-28 |
| P17: The README's two gates compare the readers with the engine. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:247` `both readers have to pass a gate before the tool moves on: the score reader` | checked 2026-11-28; lines 246 to 253 read |
| P18: The tool's own header sends the curve comparison to Hydra's side, and its reading states no game answer. | code | `tools/fcvideo/hud.h:11` `box's readings follow Hydra's curve is Hydra's question, asked by` and `tools/fcvideo/hud.h:123` `whether Star Power was on, or whether the score is right, is decided on` | checked 2026-11-28 |
| P19: The README gives the boxes no fixed place and no search region, and no cutoff value. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:236` `the multiplier disc are not given as fixed pixel coordinates, because every` | checked 2026-11-28; the README was read whole, all 730 lines, and holds no region and no cutoff |
| P20: The README turns a frame into a song time by frames per second of song, and the tool holds the offset but no such function. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:679` `So a frame index is turned into a song time using frames per second of` and `tools/fcvideo/align.h:35` `double offset_ms = 0;` | checked 2026-11-28; `align.h`'s function list was grepped and holds no frame-to-song-time function |
| P21: The README's answer to M9: the disc changes when the combo crosses 10, 20 and 30. It is the README's, not an owner. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:244` `only part of the screen that changes at exactly the three moments the combo` | checked 2026-11-28 |
| P22: The README's answer to M10: the setup pass stops at the first activation, or at a typed `--probe-until`. It is the README's, not an owner. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:86` `how far into the video the setup pass may search for quiet moments to learn from` | checked 2026-11-28 |
| P23: The README has the text reader believed when two sizes agree, and offers a calibrate option. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:327` `what Colors did. When two of the sizes it tries agree, the number it gives is` and `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:87` `find the two HUD boxes, draw them on a frame, and stop` | checked 2026-11-28 |
| P24: The engine's on-screen total and shown multiplier are the fields the parent map names. | code | `src/core/replay.h:223` `int64_t cum_onscreen_total = 0;` and `src/core/replay.h:209` `int multiplier_shown = 1;` | checked 2026-11-28 |
| P25: The parent plan's wall, its no-copy rule, its no-video rule, and its open rows. | code | `docs/plans/2026-11-28-side-repos-in-cpp.md:188` `- S1.` and `docs/plans/2026-11-28-side-repos-in-cpp.md:190` `- S3. No rule is copied from the Python.` and `docs/plans/2026-11-28-side-repos-in-cpp.md:192` `- S5. No code, test or data file in Hydra names a video path or a video id` and `docs/plans/2026-11-28-side-repos-in-cpp.md:42` `have no owner and go to the user one at a time` | checked 2026-11-28; the plan was read whole |
| P26: An existing test draws digit pictures into a box it builds; this plan's new tests do not follow it. | code | `tests/test_fcvideo_hud.cpp:25` `Grey draw_number(const std::string& digits_right_to_left_skip, const ScoreGrid& grid, const DigitSet& set,` | checked 2026-11-28 |
| P27: `winocr.ps1` takes one picture per start, times the read itself, and prints its own error lines. | code | `tools/fcvideo/winocr.ps1:2` `[Parameter(Mandatory=$true)][string]$Path` and `tools/fcvideo/winocr.ps1:74` `Write-Host "ElapsedMs: $($sw.ElapsedMilliseconds)"` and `tools/fcvideo/winocr.ps1:64` `Write-Host "NO_OCR_ENGINE_AVAILABLE"` | checked 2026-11-28; the script was read whole |
| P28: 9 minutes at 60 frames per second is 32,400 frames, and 32,400 reads at 65 ms is 2,106 seconds. | code | `C:\Users\Patrick\Downloads\Hydra\video-tools\README.md:416` `On the reference machine, a cold run on an 18-minute 1080p60 video takes about` | checked 2026-11-28; the two products are worked out here (9 x 60 x 60, and 32,400 x 0.065); the 65 ms is row U8's, and the README line is cited only for what the old tool's pass cost |
| U1: "Tools own them" and "Allow hydra_platform" are the user's labels. | unchecked | Quoted in the brief and in `docs/plans/2026-11-28-side-repos-in-cpp.md` only; a grep of `docs/sessions` and `docs/agents/rulings` for "Tools own them" found nothing. | PRE1 |
| U2: The two requests quoted at the top are the user's. | unchecked | Quoted in the brief and the coordinator's message only; `docs/sessions/index.md` holds no card for session 98915e19. | PRE1 |
| U3: The wall case of `tests/test_layering.cpp` covers `hydra_fcvideo` and passes on it. | unchecked | `tests/test_layering.cpp` was grepped, not read; it holds a wall case built on a made-up `walled` target, and no line names `hydra_fcvideo`. | FW1 |
| U4: `ffmpeg` on this machine can cut one frame's crop to a PNG, and `C:\ytdl\videos` holds videos of more than one layout. | unchecked | `tools/fcvideo/decode.h` says the tool starts `ffmpeg`; nothing was run, and the folder was not listed. | DP0 |
| U5: Windows' text reader reads the disc's number off a crop of the disc box, Star Power or not. | unchecked | Never tried; `tools/fcvideo/winocr.ps1` has only been reported on score crops. | DP0 |
| U6: Shapes learned from 120 frames of a video read that video's other frames. | unchecked | No code exists; `tools/fcvideo/digits.h` holds the cell comparison it would use. | RD1 |
| U7: A score box cuts into one glyph per character from its pixels alone, on the layouts on this machine. | unchecked | No code exists; `tools/fcvideo/digits.h` assumes a grid instead. | FG1 |
| U8: On a stream layout no preset covers, with digits about 15 pixels tall, the reader seeded from the shipped digits failed, and `winocr.ps1` read a 130 by 34 score crop scaled 4 times correctly on four frames (640; 145,345; 429,525; 844,205) at about 65 ms each, with a trailing "S" from the star icon as the only error. | unchecked | The coordinator's measurement, reported in its message to this agent; I ran nothing. `tools/fcvideo/winocr.ps1` is the script it names. | DP0 |
| U9: Starting PowerShell once per picture costs more than the 65 ms read, and one start can read many pictures. | unchecked | `tools/fcvideo/winocr.ps1` takes one path today (row P27); the start cost was not measured. | RD1 |
