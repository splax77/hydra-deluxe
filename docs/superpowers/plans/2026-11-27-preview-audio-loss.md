# The Preview's sound never fails silently

Plan for task AUDIO-PLAN, written 2026-11-27 on branch `claude/audio-loss-plan`, cut from main `abe12502d`. Nothing here starts without the user's yes.

## The plain version

On 2026-11-27 the Preview tab was playing with no sound and no warning. The PC had slept twice since Hydra started. Opening another song brought the sound back, because every first load opens a fresh sound device.

Hydra opens its sound device once per song and never looks at it again. The only thing it remembers is a flag that says "start was called" (P1). miniaudio, the sound library, knows whether the device is still running, but Hydra reads that nowhere (owner-map row O4) and hears no notice when the device stops (O6). So when Windows takes the device away, the clock keeps running, Pause stays on the button, and nothing is said.

The fix has two halves.

1. **Hydra learns the device stopped (AL1).** The device wrapper gets one new answer, "is the device running now", filled by miniaudio's own answer to that question (P4, P5). Hydra adds no rule of its own about what counts as stopped.
2. **Hydra acts on it (AL2).** The Preview asks that question once a frame, on the UI thread. When the answer is no, it opens a fresh device the way a first load does, and shows the existing orange line while that fails, trying again on every frame until one opens (AL4). The user's ruling "audio should never fail silently" (P32) settles this; it is not a question.

A third task (AL3) adds the screen test. The plan adds the first tests of the warning line, which has none today (O14).

One thing must be said plainly. Which miniaudio path stopped the stream on 2026-11-27 is not known. This plan does not depend on which of the three suspected paths it was. Every path that was read ends with miniaudio saying "not started": a render error or a 5-second wait that times out leaves miniaudio's data loop and sets the state to stopped (P33), and the only code that stops Windows' stream runs after that same exit (P34). But nobody has yet seen what Windows and miniaudio do after a real sleep on this PC (P30, `unchecked`). The one case the reading cannot rule out is a stream that is dead while miniaudio still says "started". Question 1 asks for the real-machine checks that settle it. Until a real sleep has been checked, the fix is not called proven for the sleep case.

A second thing the plan must get right: while the device is stopped, the clock keeps running but the audio does not move, so the audio falls behind the clock (P35). A new device that simply started pulling would play the old place in the song. AL2 therefore moves the audio to the clock's place when it reopens, through the Transport's own seek.

## Owner map

The scout's map, copied unchanged from the brief. The checks made against the code are in the Premise map.

| Question | Owner | Its own words | Status |
|---|---|---|---|
| O1: Is there audio to play for this chart? | `PreviewTransport::has_audio` (`src/ui/preview_transport.cpp:132`), read in `PreviewController::poll` (`src/ui/preview_controller.cpp:329`) and exposed as `PreviewController::has_audio` (`:467`) | Transport header: "a loaded playhead with > 0 frames". Controller comment: "Open the output device only when there is audio to play; a chart with no locatable stems previews silently (the highway still draws)." | found |
| O2: When does the Preview open its sound device? | `PreviewController::poll` (`src/ui/preview_controller.cpp:329-348`), once, right after the first load finishes. A mode or song-speed change keeps the same device (`open`, `:96-100`). `close()` (`:235`) drops it. `src/ui/app_state.cpp:364` calls `close()`. | `tests/ui/uitest_details.cpp:632`: "Without it, the Preview would keep its audio device and keep playing." `tests/test_preview_controller.cpp:944`: "the audio was opened only by the first load". Header: "so a library browse never spins up a GPU scene or an audio device." | found |
| O3: Which sound output does the Preview use? | `ma_device_init(nullptr, &config, ...)` in `src/audio/device.cpp:58`. A null id means the system default. `src/app/config.*` holds no device choice, only `preview_volume`. | `device.cpp` has no comment on the choice. `third_party/miniaudio/miniaudio.h:24417` (WASAPI): "if we are connecting to the default device we want to do automatic stream routing when the device is disabled or unplugged." | found |
| O4: Is the Preview's sound device running right now? | Nothing reads the live state. `PreviewAudioDevice::started()` (`src/audio/device.h:53`, `device.cpp:82`) returns a flag that `start()` sets once. `PreviewController::has_audio_device()` (`preview_controller.h:186`) only says a pointer is held. miniaudio tracks it: `ma_device_get_state` (`miniaudio.h:9319`). | `device.h`: "Whether start() got the device running (or, headless, was called)." Controller: "Whether an output device is held. False after a device failure." miniaudio: "ma_device_state_started - The device is started and is requesting and/or delivering audio data." | carry out (library knows the state, Hydra reads it nowhere) |
| O5: What happens to a running sound stream when Windows loses the device (sleep, unplug)? | Split. Hydra: nothing; `device.cpp` sets no `notificationCallback` and no `stopCallback`. miniaudio WASAPI: stops the device and restarts it when the device returns (`miniaudio.h:22401-22444`; its restart `ma_device_start` at `:22442` ignores the result). On a render error it logs and breaks the data loop (`:24999-25002`). | miniaudio: "If the device ID matches our device we need to mark our device as detached and stop it. When a device is added in OnDeviceAdded(), we'll restart it." Also `:6836`: "Some backends do not have a good way to detect device stoppages ... which may result in the stopped callback not getting fired." | split (Hydra's `device.cpp` and miniaudio's WASAPI code) |
| O6: Does Hydra hear that the device stopped or moved? | `none`. Searched `src/`, `tools/`, `tests/` for `ma_device_notification`, `notificationCallback`, `stopCallback`, `ma_device_get_state`, `onStop`, `MA_DEVICE_NOTIFICATION`; nothing outside `miniaudio.h`. miniaudio offers `ma_device_notification_proc` (`miniaudio.h:6851`) with stopped, rerouted, started types. | n/a. miniaudio: "the started and stopped events should be reliable for all backends"; "Do not restart or uninitialize the device from the callback." | none |
| O7: What does the Preview do when the device won't open or won't start? | `catch` in `PreviewController::poll` (`preview_controller.cpp:341-347`): drops the device, sets `audio_warning_` from `app::plain_error_line(e)`. Throwers: `device.cpp:61`, `:78`. | "The device would not open or would not start (each throws from PreviewAudioDevice): still previewable, just muted. A warning, not error_, which the panel treats as fatal." | found |
| O8: What does the Preview do when the new speed's audio can't be built? | `catch` in `take_notes_job` (`preview_controller.cpp:176-183`): same drop-device and set-warning. | "The new speed's audio could not be built: still previewable, just muted, as after a device failure in poll()." | found (second set point of the same warning) |
| O9: What does the Preview show when its sound can't play? | `draw_preview_panel` (`src/ui/preview_panel.cpp:302-309`): one line "Hydra couldn't use your audio device; the preview is muted.", device words as hover. Reads `has_audio_warning`/`audio_warning` (`preview_controller.h:182-183`). Set only at `preview_controller.cpp:182` and `:346`; cleared in `close()` `:271`. | Panel: "The audio output device failed (PreviewController::audio_warning): the chart previews muted. One line says so (D109's words)". Header: "Set when the audio output device failed (the catch in poll() decides that)." | found |
| O10: Does the Preview show Pause while it makes no sound? | Pause button and clock follow `PreviewTransport::playing()` (`preview_transport.h:62`) and `PreviewClock`. | Header: "The clock is the master. It is the song time the highway is drawn at, and the audio is seeked to it on play and then just follows." Also "A chart with no audio still plays and scrubs". | found (nothing ties the clock to whether the device runs; see O4) |
| O11: Where is the sound volume set (the 23%)? | `PreviewController::set_volume` (`:472`) then `Playhead::set_gain`; rule `app::Settings::volume_gain` (`src/app/config.cpp:327`). | "Its range and its percent-to-gain rule are the setting's (app::Settings, finding 72)." | found |
| O12: Does any other part of Hydra play sound or open a device? | `none` beyond the Preview. Only `device.cpp` calls `ma_device_*`; only `preview_controller.cpp` constructs a `PreviewAudioDevice`. `CMakeLists.txt:233-240` builds miniaudio with `MA_NO_ENGINE`, `MA_ENABLE_ONLY_SPECIFIC_BACKENDS`, `MA_ENABLE_WASAPI`. | `tests/test_audio_device.cpp:1`: "the one place Hydra opens a real output device." `device.h:11`: "miniaudio's device API lives only here". | found (one sound path only) |
| O13: How do tests fake a failing or absent device? | Split three ways. (a) `set_audio_device_factory` with `no_device_factory` (`tests/test_preview_controller.cpp:101`) and `counting_factory` (`:860`). (b) `set_headless(true)` (`device.cpp:38`), called from `tests/ui/uitest_harness.cpp:198` and `tests/pb_ui/pbtest_harness.cpp:101`. (c) `set_start_fails` (`device.cpp:40`), no caller anywhere. | `device.h:28`: "Test-only switch: when set, every PreviewAudioDevice::start() fails as if miniaudio's start step had". Factory: "An audio device factory that fails as a PC with no device would, so nothing real opens." Headless: "opens nothing and start() only tracks state". | split (factory and the two flags) |
| O14: Is there a test for a device that was running and then stopped, or for the warning line? | `none`. No test checks `audio_warning`, `has_audio_warning` or the warning text. Only real-device test is `tests/test_audio_device.cpp`. `tests/shards.txt:23`: CI has no audio device and skips it. | n/a | none |

How the two `none` rows and the splits are handled, as the main session's brief set out. O6 is the bug itself. It is treated as a carry-out of miniaudio's own device state (O4): AL1 carries that one value out, and no task writes a rule about what "stopped" means. O14 is a test gap, and the tasks add the tests. O5 is a split between Hydra, which does nothing, and miniaudio; this plan does not merge them, it makes Hydra read miniaudio's answer. O13 stays three seams, because each fakes a different thing (no device, no sound card at all, a start that fails); the plan uses all three as they are and gives `set_start_fails` its first caller.

## Why read the state, and not listen for a notice

miniaudio offers two ways to learn a device stopped: a notice it calls on its own thread, and a state anyone can read. The plan reads the state, for three reasons that are all miniaudio's own.

The notice is not sent when the stop step itself fails, and miniaudio says that is what happens when a device is unplugged or disabled (P9). The state is set to stopped either way (P6). miniaudio also forbids restarting or closing the device from inside the notice (P10), so the notice could only raise a flag for the UI thread to read later, which is the state read with an extra step. And the state is an atomic value, safe to read from the UI thread (P11).

So `PreviewController::poll`, which already runs on the UI thread on every frame the Preview tab is drawn (P16), asks once per frame. Sound can only play on those frames, because the details panel pauses the Preview on any frame the tab is not drawn (P17).

## Tasks

Three tasks, each sized for one executor (under 100 tool calls and 20 minutes). AL1 goes first. AL2 and AL3 then run in parallel, because they own different files and both need only AL1's header. No executor builds or runs a test; every test below needs a build and is the main session's to run (agent rule 14).

### AL1: the device says whether it is running now

Uses rows O4, O5, O12, O13. Owns `src/audio/device.h`, `src/audio/device.cpp`, `tests/test_audio_device.cpp`.

1. `PreviewAudioDevice` gains `bool running() const`. On a real device it returns miniaudio's own answer, `ma_device_is_started` (P4), whose meaning is miniaudio's: "started and is requesting and/or delivering audio data" (P5). It adds no condition to that answer and keeps no copy of it. Headless there is no miniaudio device (P18), so it returns the state the wrapper already tracks for headless runs.
2. The class gains one test-only member, `stop_for_test()`, beside the two test switches. On a real device it calls `ma_device_stop`, so miniaudio's own state leaves "started" the way it does when a device is detached (P7). Headless it flips the tracked state. It is the forced mechanism every test below uses; no test waits for a real sleep.
3. `started()` and its comment are left alone if anything still reads it after this task. If nothing does, it is removed, and the real-device test asks `running()` instead (P22).
4. The destructor keeps working on a device that has already stopped. It needs no change: stopping a stopped device returns success at once (P23). The executor confirms this by reading, and writes nothing if so. The Preview drops a device only when `running()` is false, so the destructor never takes the one slow path miniaudio itself warns about, a device that thinks it is started while the backend is dead (the comment at `miniaudio.h:44110-44118`).
   Dropping a stopped device while miniaudio's own detach logic may be about to restart it (P7) is safe in this order, all read: `ma_device_uninit` first marks the device uninitialized, so a restart or stop that arrives afterwards returns "not initialized" without touching it (P39); it then joins the audio thread and only then unregisters miniaudio's Windows notification client (P39). What reading cannot show is whether Windows lets a notification callback that is already running finish before that unregister returns (P40, `unchecked`). The same window exists today on every song change and every close, so the plan adds no new code to it, but the reopen adds a new trigger, because it drops a device in the state where a restart is most likely pending. The real-machine checks in question 1 are the look at it.
5. Header comments say what `running()` answers and point at miniaudio for the meaning. They do not restate it.

Acceptance criteria:
- A1-A. `tests/test_audio_device.cpp`, real device: after `start()`, `running()` is true; after `stop_for_test()`, `running()` is false. It fails if `running()` returns the old start-was-called flag, which is the bug's own shape.
- A1-B. Same file, with `set_headless(true)` under a restore guard: a device opens, starts, reports running, and after `stop_for_test()` reports not running. The source is never pulled. It fails if headless opens a real device, because CI has no sound card and the open would throw there (P21).
- A1-C. The reviewer reads `running()` and confirms it holds no condition beyond miniaudio's answer, and reads the diff for any new number.

The main session runs `hydra_tests -sf=*test_audio_device.cpp` after the build. This file opens the real sound output and CI skips it (P21), so the local run is its only run.

Stop conditions: if `ma_device_is_started` is not reachable from `device.cpp` under the build's miniaudio defines, stop and report the compile-time reason; do not write a second state tracker.

### AL2: the Preview checks its device every frame and acts when it has stopped

Uses rows O1, O2, O4, O7, O8, O9, O10. Uses the unchecked premise P30 by name: this task is correct for every case where miniaudio reports "not started", and P30 is whether the sleep case is one. Blocked by AL1. Owns `src/ui/preview_controller.h`, `src/ui/preview_controller.cpp`, `tests/test_preview_controller.cpp`.

1. The block in `poll()` that opens and starts the device, with its `catch` (O2, O7; P12), moves into one private function. Nothing in it changes: the same "is there audio" test (O1), the same factory seam, the same catch, the same warning words. This is so the device is opened in one place, and step 2 calls that place instead of copying it (agent rule 15).
2. `poll()` asks the held device `running()` once per call. The check sits before the early return that ends `poll()` when no load is finishing (P13), so it runs on every frame. When a device is held and it is not running, the Preview brings the sound back (P32):
   - Drop the device, then call step 1's function, then call the Transport's `seek_ms` with the Transport's own `now_ms()`. That owner (preview_transport.cpp:69-81) moves the audio to the clock's place and, while the clock plays, sets the audio playing again; the clock itself does not move. Without this step the new device would play from where the old one stopped, behind the clock by as long as the device was dead (P35). The play state and the clock are the transport's and are otherwise not touched (P14, O10). If the new device will not open or start, step 1's own catch runs: no device, no seek, and the existing warning line (O7, O9).
3. The reopen runs here, on the UI thread, and never inside a miniaudio callback (P10). AL1 registers no callback at all.
4. The O8 path in `take_notes_job` is not edited (P15). After it drops the device nothing is held, so step 2 does nothing, and the Preview stays muted with its line, as today.
5. No retry count, delay or limit is added. Each frame asks one question of the device held at that frame. A device that fails to reopen is not held; AL4 (`device_failed_` in `PreviewController`) then has every `poll()` try to open one until one opens, so the sound returns when the device does. The O8 failure is the exception: a new device would not fix it, so it is not retried.
6. The header comments on `audio_warning`, `has_audio_device` and `poll` are reworded to point at the new function as the place the device is opened.

Acceptance criteria. Every test runs with `set_headless(true)` under a restore guard and a factory that builds a real headless `PreviewAudioDevice`, counts its calls and keeps a pointer to the newest device. Today's `counting_factory` always throws (P20), so no existing unit test ever holds a device.
- A2-A. Open a chart with audio, play, call `stop_for_test()` on the held device, call `poll()`. The factory's count goes from 1 to 2, a device is held, the new device reports running, there is no warning, the Preview is still playing and its position has not gone back. The audio is at the clock's place: the test waits a capped time with the clock playing (the headless device pulls nothing, so the audio stays at its start while the clock runs on), reopens, then pulls from the source the factory captured, asking for the frames from the clock's place to the end of the audio plus half the time waited. A moved audio returns fewer frames than asked, because it runs out; an audio left behind returns all of them. The executor works the frame counts out from the fixture's length and the sample rate, and names the wait in the test. It fails if the check sits after the early return, if nothing reopens, if the reopen resets the playhead, or if the reopen leaves the audio behind the clock.
- A2-B. The same, but the reopen cannot open: the factory throws on its second call. Then no device is held, the warning is set, and the Preview still plays on the clock. A second case uses `set_start_fails(true)` so the reopen's `start()` throws instead. Together they cover both throwers O7 names. Each fails if a failed reopen leaves no warning.
- A2-C. With a running device, many `poll()` calls leave the factory's count at 1. It fails if the Preview reopens a healthy device.
- A2-D. The device stops while the Preview is paused. The same outcome as A2-A, and the Preview stays paused. It fails if the check is tied to playing, a condition no owner gives.
- A2-E (O7 kept). First load with `no_device_factory`: the warning is set and no device is held. A second case with `set_start_fails(true)` and the default headless device does the same. These are the first tests of the warning (O14). Each fails if step 1's move loses the catch.
- A2-F (O8 kept). The executor first looks for a way the existing tests force `set_timing` to throw. If one exists, a test checks the warning is set, no device is held, and later `poll()` calls open nothing. If none exists, the executor stops and reports that, and the reviewer confirms by reading that the `catch` in `take_notes_job` is unchanged.- A2-H. The reviewer reads the diff for any new number, timer or counter, and confirms the reopen is called only from `poll()`.

The main session runs `hydra_tests -sf=*test_preview_controller.cpp` after the build.

Stop conditions: if the move in step 1 cannot keep the block's behaviour unchanged, stop and say which line. If a test needs a wait, it uses the file's existing capped waits and adds no new cap.

### AL3: the screen test, with nothing real opened

Uses rows O9, O13, O14. Uses the unchecked premise P37 by name. Blocked by AL1; runs beside AL2. Owns `tests/ui/uitest_preview.cpp`, which also holds the list that registers its tests (`preview_tests()`, P36).

1. A new `hydra_uitest` test, `preview-audio-loss`, opens a chart that has audio on the Preview tab. The test corpus has no audio file at all (P31), so the test makes a scratch copy of a corpus chart folder, as `scan_scratch_overrated` in `tests/ui/uitest_details.cpp` does, and copies `testdata/audio/sine220.ogg` into it as `song.ogg`, as `chart_with_audio` in `tests/audio_chart_fixtures.h` does for the unit tests (that header uses doctest, so the GUI test copies the two files itself, reaching the fixture through `corpus::testdata_root()` as `uitest_library.cpp:1816` does for its fixture). The harness is headless (P19), so no sound card is touched. `reset_app` builds a fresh app, and so a fresh controller, for every test (P38), so a factory installed on this test's controller reaches no other test. The test installs on that controller a factory that builds a headless device and keeps a pointer to it, then opens the chart so that load uses the factory.
2. It clicks Play, calls `stop_for_test()`, waits a frame, and reads the screen as text.
3. It checks the warning line is not on screen and the button still reads Pause. Then it sets `set_start_fails(true)`, stops the new device, and checks the line `Hydra couldn't use your audio device; the preview is muted.` is on screen, read from the panel, with the highway still drawn.
4. It puts `set_start_fails` back with a guard, so no later test inherits it.

Acceptance criteria:
- A3-A. The test fails on main once AL1 is in and AL2 is not, because nothing reopens and no line shows. The reviewer says so from reading; the main session runs it red only if its brief asks.
- A3-B. The line's text is read from the screen and compared with what the panel draws when `has_audio_warning()` is true. The test does not type the sentence as a second copy if the panel's text can be reached by name; if it cannot, the executor says so in its report.
- A3-C. Every other `hydra_uitest` test still opens nothing: the reviewer confirms `set_headless(true)` in the harness is untouched and the new factory is installed only inside this test.

The main session runs `hydra_uitest --test preview-audio-loss` after the build.

Stop conditions: if the scratch chart with `song.ogg` beside it does not give `has_audio()` true on the Preview (P37), stop and report what is missing; do not add audio to `testdata/input`.

## Wave order and builds

AL1 first. AL2 and AL3 together after it. One review per task, then one build of `hydra_tests` and `hydra_uitest` when all three are reviewed, and the three test commands named above. That is one build for the wave.

## Which GUI check this needs

Case 1 of `docs/agents/ui-testing.md`, behaviour and text: AL3's `hydra_uitest` test answers it. Case 2, the real-app look, is not owed, because no layout, width or new line is added: the only line involved is the one the panel already draws in the place it already draws it (O9). Question 1's checks are about sound on the real machine, not about layout.

## What changes that someone can see

One thing: after the sound device stops while a song is open in the Preview, the sound comes back without reopening the song. If it cannot come back, the existing orange line shows. Nothing else on any screen changes. The User Guide's sentence about the orange line (P24) stays true and is not edited.

## Questions

The behaviour is not a question. The user's ruling "audio should never fail silently" (P32) settles that a stopped device brings the sound back, with the orange line only when it cannot.

1. **May the main session stop your speakers' sound on purpose, to check the fix on the real machine without a sleep?** Nobody has seen what Windows and miniaudio do after a real sleep on this PC (P30). Reading miniaudio shows exactly two ways a running stream stops without Hydra asking: Windows reports the device gone (P7, `miniaudio.h:22401-22417`), or a write to the stream fails while the device is still listed (P8, P33, `miniaudio.h:24999-25002`). Two checks force each one on the built branch, with a song playing in the Preview:
   - **Restart the Windows Audio service** (`Restart-Service audiosrv`, needs admin). Every program's stream is cut while the device stays listed, which forces the write-failure path. Firefox and every other program lose sound for a second or two.
   - **Disable, then re-enable, the default speakers** (`Disable-PnpDevice` / `Enable-PnpDevice` on that device, needs admin). This forces the device-gone path and its return. If another output device is present, Windows may move the stream to it and miniaudio's own rerouting (`miniaudio.h:22516-22573`) may handle it before Hydra sees a stop. So that run reports which happened.

   Each passes if the Preview's sound comes back, or the orange line shows. It fails if there is silence with no line. A failure means miniaudio still says "started" while delivering nothing, and that is a new question for the user, not something to patch around. These checks change system state, so they wait for the user's yes. They cover both paths the code has. They cannot show that a sleep takes one of them, so the fix is called proven for the sleep case only after one real sleep, which the user runs by hand: play a song in the Preview, sleep the PC, wake it, and look. If the first wake shows the orange line, run it again, because the line may only mean the speakers were not back yet on the frame Hydra reopened (AL2 step 5). The same checks are the only real look at P40. The main session never puts the PC to sleep itself.

## The live steps

None. No step here drives Clone Hero or the real window. Question 1's checks change system state and wait for the user's yes; the sleep check is the user's, by hand.

## Out of scope, for the user to approve

- A choice of sound output inside Hydra. The Preview uses Windows' default (O3) and this plan keeps that.
- A sign on the Pause button or the clock when there is no sound (O10). The orange line is the only sign.
- Getting the sound back after the O8 failure (a new song speed whose audio cannot be built). It keeps today's behaviour: muted, with the line.
- Learning which miniaudio path stopped the stream on 2026-11-27. The plan does not need it.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Hydra learns its device stopped at any time, not only at start | AL1 step 1, AL2 step 2 | AL1, AL2 | A1-A (the real device's state is read live), A2-A and A2-D (playing and paused) |
| "Stopped" is miniaudio's answer, with no Hydra rule added | AL1 step 1 | AL1 | A1-C, the reviewer's read |
| A stopped device is never left with no sound and no sign | AL2 step 2 | AL2, AL3 | A2-A and A2-B; A3 on screen |
| A failed reopen shows the existing line, whichever step failed | AL2 step 2 | AL2 | A2-B, both cases (open throws, start throws) |
| A healthy device is never reopened | AL2 step 5 | AL2 | A2-C |
| The reopen keeps the clock and the play state, and the sound returns at the clock's place, not behind it | AL2 step 2 | AL2 | A2-A (position not gone back, still playing, audio pulled at the clock's place), A2-D (still paused) |
| The reopen happens on the UI thread, never in a miniaudio callback | AL2 step 3 | AL2 | A2-H; AL1 registers no callback (A1-C's read of the diff) |
| The O7 path keeps working | AL2 step 1 | AL2 | A2-E, both cases |
| The O8 path keeps working | AL2 step 4 | AL2 | A2-F |
| No retry count, delay or threshold is invented | AL2 step 5 | AL1, AL2 | A1-C and A2-H, the reviewer's read for a new number |
| The headless harness still opens nothing | AL1 step 1, AL3 step 1 | AL1, AL3 | A1-B, A3-C |
| A mid-play stop is forced every run, not waited for | AL1 step 2 | AL1 | A1-A, A1-B; every A2 and A3 test calls `stop_for_test()` |
| The device is opened in one place | AL2 step 1 | AL2 | A2-H: the reviewer confirms one function builds the device and both callers use it |
| Destroying a stopped device is safe | AL1 step 4 | AL1 | A1-A ends by destroying the stopped real device; A2-A destroys a stopped headless one |
| The warning line has a test | AL2, AL3 | AL2, AL3 | A2-E, A3-B |
| No executor builds or runs a build's test | "Tasks" | AL1, AL2, AL3 | each task names the main session's command; the stall hook's evidence line |
| The fix is not called proven for the sleep case before the sleep check | "The plain version", question 1 | main session | the user's report of one real sleep, quoted in the merge report |
| No new words reach the screen | "Which GUI check" | AL2, AL3 | A3-B reads the panel's existing line |
| The User Guide stays true | "What changes" | none needed | P24: the sentence describes the line the plan keeps |

## Premise map

Read in this plan's worktree at `abe12502d`, each with the Read tool.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: `started()` returns a flag that only `start()` sets; it is not the device's live state. | code | `src/audio/device.cpp:81` `impl_->started = true;` (the only place the flag is set; AL1 removed `started()` and `running()` now asks miniaudio) | checked 2026-11-27 |
| P2: Hydra's device code registers no notification or stop callback; the data callback is the only one. | code | `src/audio/device.cpp:1-84` `config.dataCallback = data_callback;` | checked 2026-11-27, whole file read |
| P3: The device is opened on the system default output. | code | `src/audio/device.cpp:60` `if (ma_device_init(nullptr, &config, &impl_->device) != MA_SUCCESS) {` | checked 2026-11-27 |
| P4: miniaudio answers "is this device started" in one function. | code | `third_party/miniaudio/miniaudio.h:44416-44419` `return ma_device_get_state(pDevice) == ma_device_state_started;` | checked 2026-11-27 |
| P5: miniaudio's meaning of started is that the device is delivering audio. | code | `third_party/miniaudio/miniaudio.h:6704` `The device is started and is requesting and/or delivering audio data.` | checked 2026-11-27 |
| P6: When miniaudio's audio thread leaves its data loop, it sets the state to stopped, whether or not the stop step succeeded. | code | `third_party/miniaudio/miniaudio.h:42836-42858` `ma_device__set_state(pDevice, ma_device_state_stopped);` | checked 2026-11-27 |
| P7: When Windows reports the device inactive, miniaudio's WASAPI code stops a started device; when it returns, miniaudio restarts it and ignores the result, and a failed start puts the state back to stopped. | code | `third_party/miniaudio/miniaudio.h:22408-22417` `ma_device_stop(pThis->pDevice);`, `third_party/miniaudio/miniaudio.h:22440-22444` `ma_device_start(pThis->pDevice);`, `third_party/miniaudio/miniaudio.h:44329-44332` `ma_device__set_state(pDevice, ma_device_state_stopped);` | checked 2026-11-27 |
| P8: On a render error the WASAPI write logs "Stopping device" and breaks out with the error. | code | `third_party/miniaudio/miniaudio.h:24999-25002` `result = ma_result_from_HRESULT(hr);` | checked 2026-11-27; that this break leaves the audio thread's loop is P33 |
| P9: miniaudio does not send the stopped notice when the stop step fails, and says the notice may not fire on an unplug. | code | `third_party/miniaudio/miniaudio.h:42843-42850` `if (stopResult == MA_SUCCESS) {`, `third_party/miniaudio/miniaudio.h:6836-6839` `which may result in the stopped callback not getting` | checked 2026-11-27 |
| P10: miniaudio forbids restarting or closing the device from its notification callback. | code | `third_party/miniaudio/miniaudio.h:6834` `Do not restart or uninitialize the device from the callback.` | checked 2026-11-27 |
| P11: The device state is read atomically. | code | `third_party/miniaudio/miniaudio.h:44421-44428` `return ma_atomic_device_state_get(` | checked 2026-11-27 |
| P12: The Preview opens and starts its device in `poll()`, only when there is audio, and its catch drops the device and sets the warning. | code | `src/ui/preview_controller.cpp:329-348` `audio_warning_ = hydra::app::plain_error_line(e);` | checked 2026-11-27 |
| P13: `poll()` returns early when no first load is finishing, before the device block. | code | `src/ui/preview_controller.cpp:313` `if (!job_ || !job_->finished()) return;` | checked 2026-11-27 |
| P14: The device only pulls frames through the transport; the clock and playhead belong to the transport. | code | `src/ui/preview_controller.cpp:330-332` `return transport_.read_frames(out, frames);`, `src/ui/preview_transport.h:5-9` `The clock is the master.` | checked 2026-11-27 |
| P15: The new-speed failure drops the device and sets the same warning. | code | `src/ui/preview_controller.cpp:176-183` `audio_warning_ = hydra::app::plain_error_line(e);` | checked 2026-11-27 |
| P16: `poll()` is called on each frame the Preview tab is drawn. | code | `src/ui/preview_tab.cpp:113-115` `pc->poll();` | checked 2026-11-27 |
| P17: On a frame the Preview tab is not drawn, the details panel pauses the Preview, and closing the details panel closes it. | code | `src/ui/details_panel.cpp:341` `if (!preview_shown && app.preview) app.preview->pause();`, `src/ui/app_state.cpp:364` `if (preview) preview->close();` | checked 2026-11-27 |
| P18: Headless, the device opens nothing, and `set_start_fails` still makes `start()` throw. | code | `src/audio/device.cpp:53` `if (g_headless.load()) return;  // inited stays false: start only flips state`, `src/audio/device.cpp:78` `const bool ok = !g_start_fails.load() &&` | checked 2026-11-27 |
| P19: Both GUI test harnesses set headless. | code | `tests/ui/uitest_harness.cpp:198` `hydra::audio::set_headless(true);`, `tests/pb_ui/pbtest_harness.cpp:101` `hydra::audio::set_headless(true);` | checked 2026-11-27 |
| P20: The unit tests' counting factory always throws, so no unit test holds a device today. | code | `tests/test_preview_controller.cpp:860-866` `return fail(channels, sample_rate, std::move(source));` | checked 2026-11-27 |
| P21: The real-device test file is its own CTest slice, which CI skips. | code | `tests/shards.txt:23-25` `audio_device *test_audio_device.cpp` | checked 2026-11-27 |
| P22: The real-device test read `started()` before AL1 and now reads `running()`. | code | `tests/test_audio_device.cpp:36` `REQUIRE(device->running());` | checked 2026-11-27 |
| P23: The destructor stops the device if `start()` ran, and miniaudio's stop returns success on a device already stopped. | code | `src/audio/device.cpp:70` `if (impl_->started) ma_device_stop(&impl_->device);`, `third_party/miniaudio/miniaudio.h:44351-44353` `return MA_SUCCESS;  /* Already stopped. */` | checked 2026-11-27 |
| P24: The User Guide describes the orange line and its hover. | code | `docs/UserGuide.md:379` `An orange line says` | checked 2026-11-27 |
| P25: The panel draws the warning line from `has_audio_warning`, with the controller's words as hover. | code | `src/ui/preview_panel.cpp:305-309` `hint(pc->audio_warning().c_str());` | checked 2026-11-27 |
| P26: The factory seam stays set across `close()`, and a first load uses it. | code | `src/ui/preview_controller.h:198-203` `device_factory_ = std::move(factory);`, `src/ui/preview_controller.cpp:233-273` `audio_warning_.clear();` | checked 2026-11-27; `close()` was read whole and does not clear the factory |
| P27: "Is there audio" is a loaded playhead with more than 0 frames. | code | `src/ui/preview_transport.cpp:132-135` `return playhead_ && playhead_->length_frames() > 0;` | checked 2026-11-27 |
| P28: After `ma_device_start` returns with success the state is already started, so a fresh device never reads as stopped on the next frame. | code | `third_party/miniaudio/miniaudio.h:42823-42825` `ma_device__set_state(pDevice, ma_device_state_started);` | checked 2026-11-27 |
| P29: miniaudio is built with the WASAPI backend only. | code | `CMakeLists.txt:233-241` `MA_ENABLE_WASAPI` | checked 2026-11-27 |
| P30: After a real sleep and wake on this PC, miniaudio's state for Hydra's device is no longer started. What reading settled is P33 and P34: every path that stops the stream leaves the state stopped. What is left is the event itself, never observed: whether Windows makes one of those paths run after a sleep, or leaves the stream dead while the state stays started (for example a worker blocked inside a Windows call), and miniaudio warns that some stops go undetected. | unchecked | `third_party/miniaudio/miniaudio.h:6836-6839` `which may result in the stopped callback not getting` only says detection can fail on some backends; the live observation of 2026-11-27 is reported in the brief, which names no miniaudio state | question 1 |
| P31: The GUI test corpus holds no audio file, and a headless GUI test can still get a chart with audio: it writes or copies the chart itself and copies the fixture `testdata/audio/sine220.ogg` beside it. | code | `tests/audio_chart_fixtures.h:40` `The GUI test library has no audio at all`, `tests/ui/uitest_library.cpp:1816` `corpus::testdata_root() + "/store/v2.1.0-schema4.db"`, `tests/ui/uitest_preview.cpp:1001` `const std::string text = testchart::chart_text(`; a folder search of testdata/input found only chart, ini and mid files | checked 2026-11-27; that such a copy gives the Preview audio is P37 |
| P32: The user ruled that audio should never fail silently, and said a stopped device bringing the sound back is not a question ("why is this even a question? the whole reason i started this session is because there was no audio", typed in the question box 2026-11-27). | ruling | `docs/agents/rulings/ui-and-display.md` `"audio should never fail silently" (session 32af3792)` | checked 2026-11-27, filed in main `8e10798b8` |
| P33: When miniaudio's WASAPI write returns an error, or its 5-second wait for the device's event times out, miniaudio's data loop ends and the audio thread sets the state to stopped. WASAPI has no data loop of its own, so the default read-write loop runs. | code | `third_party/miniaudio/miniaudio.h:25205` `pCallbacks->onDeviceDataLoop          = NULL;`, `third_party/miniaudio/miniaudio.h:20767` `while (ma_device_get_state(pDevice) == ma_device_state_started && !exitLoop) {`, `third_party/miniaudio/miniaudio.h:20904-20908` `exitLoop = MA_TRUE;`, `third_party/miniaudio/miniaudio.h:24994-24996` `result = MA_ERROR;`, `third_party/miniaudio/miniaudio.h:42829-42834` `ma_device_audio_thread__default_read_write(pDevice);`, `third_party/miniaudio/miniaudio.h:42858` `ma_device__set_state(pDevice, ma_device_state_stopped);` | checked 2026-11-27 |
| P34: Windows' audio client is stopped only by the audio thread after it leaves its data loop, so a stopped client always comes with the state not started. | code | `third_party/miniaudio/miniaudio.h:24677` `hr = ma_IAudioClient_Stop((ma_IAudioClient*)pDevice->wasapi.pAudioClientPlayback);`, `third_party/miniaudio/miniaudio.h:42837-42838` `stopResult = pDevice->pContext->callbacks.onDeviceStop(pDevice);`; a search of the file for the call ma_IAudioClient_Stop found only the capture and playback calls, both inside the WASAPI stop function at `third_party/miniaudio/miniaudio.h:24589` `static ma_result ma_device_stop__wasapi_nolock(ma_device* pDevice)` | checked 2026-11-27; this covers the stop the 2026-11-27 session list showed (Hydra's session inactive) only if that stop came from miniaudio, which is P30 |
| P35: While the device is stopped, the clock goes on and the audio does not. The audio position advances only by frames the device pulls, and play seeks the audio to the clock once. | code | `src/audio/player.cpp:83` `position_ += n;`, `src/ui/preview_transport.cpp:49` `playhead_->seek_ms(playhead_ms(clock_.now_ms()));` | checked 2026-11-27 |
| P36: The GUI tests are registered in `preview_tests()` in `tests/ui/uitest_preview.cpp`, and `uitest_tests.cpp` collects that list. | code | `tests/ui/uitest_preview.cpp:1447` `const std::vector<TestEntry>& preview_tests() {`, `tests/ui/uitest_tests.cpp:28` `&preview_tests()` | checked 2026-11-27 |
| P37: A scratch copy of a corpus chart with `song.ogg` beside it gives the Preview audio (`has_audio()` true) in the headless GUI harness. | unchecked | `tests/audio_chart_fixtures.h:40` `The GUI test library has no audio at all` reports only the unit-test way | AL3 |
| P38: `reset_app` makes a fresh app, and a fresh preview controller on first use, for each GUI test, so a factory installed in one test reaches no other. | code | `tests/ui/uitest_harness.cpp:196` `h.app.reset();`, `src/ui/app_state.cpp:156` `preview = std::make_unique<PreviewController>(render_device_, render_context_);` | checked 2026-11-27 |
| P39: `ma_device_uninit` marks the device uninitialized before it joins the audio thread, and a start or stop that arrives on an uninitialized device returns at once. The Windows notification client is unregistered after the join. | code | `third_party/miniaudio/miniaudio.h:44129` `ma_device__set_state(pDevice, ma_device_state_uninitialized);`, `third_party/miniaudio/miniaudio.h:44134` `ma_thread_wait(&pDevice->thread);`, `third_party/miniaudio/miniaudio.h:44278-44280` `return MA_INVALID_OPERATION;`, `third_party/miniaudio/miniaudio.h:23546` `&pDevice->wasapi.notificationClient);` | checked 2026-11-27 |
| P40: Windows lets a device-state callback that is already running finish before `UnregisterEndpointNotificationCallback` returns, so miniaudio's restart cannot run on a device being freed. | unchecked | `third_party/miniaudio/miniaudio.h:23546` `&pDevice->wasapi.notificationClient);` shows the call; Windows' own behaviour is not in the repo and was not looked up | question 1 |
