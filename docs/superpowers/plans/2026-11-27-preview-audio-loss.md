# The Preview's sound never fails silently

Plan for task AUDIO-PLAN, written 2026-11-27 on branch `claude/audio-loss-plan`, cut from main `abe12502d`. Nothing here starts without the user's yes.

## The plain version

On 2026-11-27 the Preview tab was playing with no sound and no warning. The PC had slept twice since Hydra started. Opening another song brought the sound back, because every first load opens a fresh sound device.

Hydra opens its sound device once per song and never looks at it again. The only thing it remembers is a flag that says "start was called" (P1). miniaudio, the sound library, knows whether the device is still running, but Hydra reads that nowhere (owner-map row O4) and hears no notice when the device stops (O6). So when Windows takes the device away, the clock keeps running, Pause stays on the button, and nothing is said.

The fix has two halves.

1. **Hydra learns the device stopped (AL1).** The device wrapper gets one new answer, "is the device running now", filled by miniaudio's own answer to that question (P4, P5). Hydra adds no rule of its own about what counts as stopped.
2. **Hydra acts on it (AL2).** The Preview asks that question once a frame, on the UI thread. When the answer is no, it does what the user picks in question 1. The recommended choice is to open a fresh device the way a first load does, and to show the existing orange line only if that fails.

A third task (AL3) adds the screen test. The plan adds the first tests of the warning line, which has none today (O14).

One thing must be said plainly. Which miniaudio path stopped the stream on 2026-11-27 is not known. This plan does not depend on which of the three suspected paths it was, because all the paths that were read end with miniaudio saying "not started" (P6, P7, P8). But nobody has yet seen what miniaudio reports after a real sleep on this PC (P30, `unchecked`). Question 3 asks for the one check that settles it. Until that check passes, the fix is not called proven for the sleep case.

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
4. The destructor keeps working on a device that has already stopped. It needs no change: stopping a stopped device returns success (P23). The executor confirms this by reading, and writes nothing if so.
5. Header comments say what `running()` answers and point at miniaudio for the meaning. They do not restate it.

Acceptance criteria:
- A1-A. `tests/test_audio_device.cpp`, real device: after `start()`, `running()` is true; after `stop_for_test()`, `running()` is false. It fails if `running()` returns the old start-was-called flag, which is the bug's own shape.
- A1-B. Same file, with `set_headless(true)` under a restore guard: a device opens, starts, reports running, and after `stop_for_test()` reports not running. The source is never pulled. It fails if headless opens a real device, because CI has no sound card and the open would throw there (P21).
- A1-C. The reviewer reads `running()` and confirms it holds no condition beyond miniaudio's answer, and reads the diff for any new number.

The main session runs `hydra_tests -sf=*test_audio_device.cpp` after the build. This file opens the real sound output and CI skips it (P21), so the local run is its only run.

Stop conditions: if `ma_device_is_started` is not reachable from `device.cpp` under the build's miniaudio defines, stop and report the compile-time reason; do not write a second state tracker.

### AL2: the Preview checks its device every frame and acts when it has stopped

Uses rows O1, O2, O4, O7, O8, O9, O10. Uses the unchecked premise P30 by name: this task is correct for every case where miniaudio reports "not started", and P30 is whether the sleep case is one. Blocked by AL1 and by the user's answer to question 1. Owns `src/ui/preview_controller.h`, `src/ui/preview_controller.cpp`, `tests/test_preview_controller.cpp`.

1. The block in `poll()` that opens and starts the device, with its `catch` (O2, O7; P12), moves into one private function. Nothing in it changes: the same "is there audio" test (O1), the same factory seam, the same catch, the same warning words. This is so the device is opened in one place, and step 2 calls that place instead of copying it (agent rule 15).
2. `poll()` asks the held device `running()` once per call. The check sits before the early return that ends `poll()` when no load is finishing (P13), so it runs on every frame. When a device is held and it is not running, the Preview does what question 1 chose:
   - **Answer A (recommended):** drop the device, then call step 1's function. The clock, the playhead and the play state are the transport's and are not touched (P14, O10), so a new device picks up the sound where the clock is. If the new device will not open or start, step 1's own catch runs: no device, and the existing warning line (O7, O9).
   - **Answer B:** drop the device and set the warning, with the hover words question 2 chose.
3. The reopen runs here, on the UI thread, and never inside a miniaudio callback (P10). AL1 registers no callback at all.
4. The O8 path in `take_notes_job` is not edited (P15). After it drops the device nothing is held, so step 2 does nothing, and the Preview stays muted with its line, as today.
5. No retry count, delay or limit is added. Each frame asks one question of the device held at that frame. A device that fails to reopen is not held, so nothing asks again until the next first load, exactly as after a failed open today.
6. The header comments on `audio_warning`, `has_audio_device` and `poll` are reworded to point at the new function as the place the device is opened.

Acceptance criteria. Every test runs with `set_headless(true)` under a restore guard and a factory that builds a real headless `PreviewAudioDevice`, counts its calls and keeps a pointer to the newest device. Today's `counting_factory` always throws (P20), so no existing unit test ever holds a device.
- A2-A (answer A). Open a chart with audio, play, call `stop_for_test()` on the held device, call `poll()`. The factory's count goes from 1 to 2, a device is held, the new device reports running, there is no warning, the Preview is still playing and its position has not gone back. It fails if the check sits after the early return, if nothing reopens, or if the reopen resets the playhead.
- A2-B (answer A). The same, but the reopen cannot open: the factory throws on its second call. Then no device is held, the warning is set, and the Preview still plays on the clock. A second case uses `set_start_fails(true)` so the reopen's `start()` throws instead. Together they cover both throwers O7 names. Each fails if a failed reopen leaves no warning.
- A2-C. With a running device, many `poll()` calls leave the factory's count at 1. It fails if the Preview reopens a healthy device.
- A2-D. The device stops while the Preview is paused. The same outcome as A2-A, and the Preview stays paused. It fails if the check is tied to playing, a condition no owner gives.
- A2-E (O7 kept). First load with `no_device_factory`: the warning is set and no device is held. A second case with `set_start_fails(true)` and the default headless device does the same. These are the first tests of the warning (O14). Each fails if step 1's move loses the catch.
- A2-F (O8 kept). The executor first looks for a way the existing tests force `set_timing` to throw. If one exists, a test checks the warning is set, no device is held, and later `poll()` calls open nothing. If none exists, the executor stops and reports that, and the reviewer confirms by reading that the `catch` in `take_notes_job` is unchanged.
- A2-G (answer B instead of A). `stop_for_test()` then `poll()`: no device held, the warning set with question 2's words, the factory's count still 1, still playing on the clock.
- A2-H. The reviewer reads the diff for any new number, timer or counter, and confirms the reopen is called only from `poll()`.

The main session runs `hydra_tests -sf=*test_preview_controller.cpp` after the build.

Stop conditions: if the move in step 1 cannot keep the block's behaviour unchanged, stop and say which line. If a test needs a wait, it uses the file's existing capped waits and adds no new cap.

### AL3: the screen test, with nothing real opened

Uses rows O9, O13, O14. Uses the unchecked premise P31 by name. Blocked by AL1 and by question 1's answer; runs beside AL2. Owns `tests/ui/uitest_preview.cpp`, plus the one line that registers the new test if that line lives in another file under `tests/ui/`. Where tests are registered was not read for this plan, so the executor finds the line and names the file in its report.

1. A new `hydra_uitest` test, `preview-audio-loss`, opens a chart that has audio on the Preview tab. The harness is headless (P19), so no sound card is touched. The test installs a factory on the app's controller that builds a headless device and keeps a pointer to it, then opens the chart so that load uses the factory.
2. It clicks Play, calls `stop_for_test()`, waits a frame, and reads the screen as text.
3. Under answer A it checks the warning line is not on screen and the button still reads Pause. Then it sets `set_start_fails(true)`, stops the new device, and checks the line `Hydra couldn't use your audio device; the preview is muted.` is on screen, read from the panel, with the highway still drawn. Under answer B it checks the line after the first stop.
4. It puts `set_start_fails` back with a guard, so no later test inherits it.

Acceptance criteria:
- A3-A. The test fails on main once AL1 is in and AL2 is not, because nothing reopens and no line shows. The reviewer says so from reading; the main session runs it red only if its brief asks.
- A3-B. The line's text is read from the screen and compared with what the panel draws when `has_audio_warning()` is true. The test does not type the sentence as a second copy if the panel's text can be reached by name; if it cannot, the executor says so in its report.
- A3-C. Every other `hydra_uitest` test still opens nothing: the reviewer confirms `set_headless(true)` in the harness is untouched and the new factory is installed only inside this test.

The main session runs `hydra_uitest --test preview-audio-loss` after the build.

Stop conditions: if no chart with audio can be given to a headless GUI test (P31), stop and report what is missing; do not add audio to `testdata/input`.

## Wave order and builds

AL1 first. AL2 and AL3 together after it. One review per task, then one build of `hydra_tests` and `hydra_uitest` when all three are reviewed, and the three test commands named above. That is one build for the wave.

## Which GUI check this needs

Case 1 of `docs/agents/ui-testing.md`, behaviour and text: AL3's `hydra_uitest` test answers it. Case 2, the real-app look, is not owed, because no layout, width or new line is added: the only line involved is the one the panel already draws in the place it already draws it (O9). If question 1 or 2 ends with new words on screen, that changes, and the main session shows the user the real app before merge. Question 3's sleep check is about sound on the real machine, not about layout.

## What changes that someone can see

Under answer A, one thing: after the sound device stops while a song is open in the Preview, the sound comes back without reopening the song. If it cannot come back, the existing orange line shows. Under answer B, the orange line shows as soon as the device stops. Nothing else on any screen changes. The User Guide's sentence about the orange line (P24) stays true under both answers and is not edited.

## Questions

1. **What should the Preview do when its sound device stops while a song is open?**
   - **A (recommended): bring the sound back.** Hydra opens a fresh device on Windows' current default output, the same way opening a song does today, and playback carries on from where the clock is. You will see: on the Preview tab, nothing changes on screen when it works; the sound returns. The clock, the Pause button and the volume read as before. When a fresh device will not open or start, the Preview tab shows the line it shows today for a failed device, `Hydra couldn't use your audio device; the preview is muted.`, with the device's own message on hover, and the song plays on muted until you reopen it. Before: no line and no sound. The line is the same for every chart, so no chart from `testdata/input` changes its wording. One side effect to say out loud: if Windows' default output changed while the device was gone, the sound returns on the new default, as it does when you open a song.
   - **B: only say so.** Hydra does not reopen anything. You will see: the same orange line appears on the Preview tab as soon as the device stops, and the song plays on muted until you reopen it. Before: no line. This needs question 2.
   - The reason for recommending A: your words were "audio should never fail silently", and A is the only answer that also gets the sound back without you doing anything; it still never leaves silence without the line.
2. **Only if you pick B: what does the orange line's hover say?** Today the hover is the device's own failure message, and a device that stops mid-play gives Hydra no message. Hydra has no words for this case, so they would be yours to choose. Under answer A this question does not arise, because a failed reopen has its own message.
3. **Will you run one sleep check on the dev build before the fix is called proven?** Nobody has seen what miniaudio reports after a real sleep on this PC (P30). The check: open a song with audio in the Preview on the built branch, press Play, put the PC to sleep, wake it, and look at the Preview tab. It passes if the sound is back or the orange line is showing. It fails if there is silence and no line; that would mean miniaudio still says "started" while delivering nothing, and the plan would need another way to learn the device is dead, which is a new question and not something to patch around. The main session does not put your PC to sleep itself.
4. **For the main session:** the user's words "audio should never fail silently" reached this plan only through the brief (P32). They are in no rulings file. Put them to the user as a line to file, or write the session card, so they have a home.

## The live steps

None. No step here drives Clone Hero or the real window. Question 3 is a check the user makes by hand.

## Out of scope, for the user to approve

- A choice of sound output inside Hydra. The Preview uses Windows' default (O3) and this plan keeps that.
- A sign on the Pause button or the clock when there is no sound (O10). Under both answers the orange line is the only sign.
- Getting the sound back after the O8 failure (a new song speed whose audio cannot be built). It keeps today's behaviour: muted, with the line.
- Learning which miniaudio path stopped the stream on 2026-11-27. The plan does not need it.

## Promise map

| Promise | Plan line | Task | The check that proves it |
|---|---|---|---|
| Hydra learns its device stopped at any time, not only at start | AL1 step 1, AL2 step 2 | AL1, AL2 | A1-A (the real device's state is read live), A2-A and A2-D (playing and paused) |
| "Stopped" is miniaudio's answer, with no Hydra rule added | AL1 step 1 | AL1 | A1-C, the reviewer's read |
| A stopped device is never left with no sound and no sign | AL2 step 2 | AL2, AL3 | A2-A and A2-B under answer A, A2-G under answer B; A3 on screen |
| A failed reopen shows the existing line, whichever step failed | AL2 step 2 | AL2 | A2-B, both cases (open throws, start throws) |
| A healthy device is never reopened | AL2 step 5 | AL2 | A2-C |
| The reopen keeps the clock, the place and the play state | AL2 step 2 | AL2 | A2-A (position not gone back, still playing), A2-D (still paused) |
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
| The fix is not called proven for the sleep case before the sleep check | "The plain version", question 3 | main session | the user's answer to question 3, quoted in the merge report |
| No new words reach the screen without the user's choice | question 2, "Which GUI check" | AL2, AL3 | A3-B reads the panel's existing line; A2-G waits on question 2 |
| The User Guide stays true | "What changes" | none needed | P24: the sentence describes the line both answers keep |

## Premise map

Read in this plan's worktree at `abe12502d`, each with the Read tool.

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: `started()` returns a flag that only `start()` sets; it is not the device's live state. | code | `src/audio/device.cpp:82` `bool PreviewAudioDevice::started() const { return impl_ && impl_->started; }` | checked 2026-11-27 |
| P2: Hydra's device code registers no notification or stop callback; the data callback is the only one. | code | `src/audio/device.cpp:1-84` `config.dataCallback = data_callback;` | checked 2026-11-27, whole file read |
| P3: The device is opened on the system default output. | code | `src/audio/device.cpp:58` `if (ma_device_init(nullptr, &config, &impl_->device) != MA_SUCCESS) {` | checked 2026-11-27 |
| P4: miniaudio answers "is this device started" in one function. | code | `third_party/miniaudio/miniaudio.h:44416-44419` `return ma_device_get_state(pDevice) == ma_device_state_started;` | checked 2026-11-27 |
| P5: miniaudio's meaning of started is that the device is delivering audio. | code | `third_party/miniaudio/miniaudio.h:6704` `The device is started and is requesting and/or delivering audio data.` | checked 2026-11-27 |
| P6: When miniaudio's audio thread leaves its data loop, it sets the state to stopped, whether or not the stop step succeeded. | code | `third_party/miniaudio/miniaudio.h:42836-42858` `ma_device__set_state(pDevice, ma_device_state_stopped);` | checked 2026-11-27 |
| P7: When Windows reports the device inactive, miniaudio's WASAPI code stops a started device; when it returns, miniaudio restarts it and ignores the result, and a failed start puts the state back to stopped. | code | `third_party/miniaudio/miniaudio.h:22408-22417` `ma_device_stop(pThis->pDevice);`, `third_party/miniaudio/miniaudio.h:22440-22444` `ma_device_start(pThis->pDevice);`, `third_party/miniaudio/miniaudio.h:44329-44332` `ma_device__set_state(pDevice, ma_device_state_stopped);` | checked 2026-11-27 |
| P8: On a render error the WASAPI write logs "Stopping device" and breaks out with the error. | code | `third_party/miniaudio/miniaudio.h:24999-25002` `result = ma_result_from_HRESULT(hr);` | checked 2026-11-27; whether that break leaves the audio thread's loop was not read, and is part of P30 |
| P9: miniaudio does not send the stopped notice when the stop step fails, and says the notice may not fire on an unplug. | code | `third_party/miniaudio/miniaudio.h:42843-42850` `if (stopResult == MA_SUCCESS) {`, `third_party/miniaudio/miniaudio.h:6836-6839` `which may result in the stopped callback not getting` | checked 2026-11-27 |
| P10: miniaudio forbids restarting or closing the device from its notification callback. | code | `third_party/miniaudio/miniaudio.h:6834` `Do not restart or uninitialize the device from the callback.` | checked 2026-11-27 |
| P11: The device state is read atomically. | code | `third_party/miniaudio/miniaudio.h:44421-44428` `return ma_atomic_device_state_get(` | checked 2026-11-27 |
| P12: The Preview opens and starts its device in `poll()`, only when there is audio, and its catch drops the device and sets the warning. | code | `src/ui/preview_controller.cpp:329-348` `audio_warning_ = hydra::app::plain_error_line(e);` | checked 2026-11-27 |
| P13: `poll()` returns early when no first load is finishing, before the device block. | code | `src/ui/preview_controller.cpp:313` `if (!job_ || !job_->finished()) return;` | checked 2026-11-27 |
| P14: The device only pulls frames through the transport; the clock and playhead belong to the transport. | code | `src/ui/preview_controller.cpp:330-332` `return transport_.read_frames(out, frames);`, `src/ui/preview_transport.h:5-9` `The clock is the master.` | checked 2026-11-27 |
| P15: The new-speed failure drops the device and sets the same warning. | code | `src/ui/preview_controller.cpp:176-183` `audio_warning_ = hydra::app::plain_error_line(e);` | checked 2026-11-27 |
| P16: `poll()` is called on each frame the Preview tab is drawn. | code | `src/ui/preview_tab.cpp:113-115` `pc->poll();` | checked 2026-11-27 |
| P17: On a frame the Preview tab is not drawn, the details panel pauses the Preview, and closing the details panel closes it. | code | `src/ui/details_panel.cpp:341` `if (!preview_shown && app.preview) app.preview->pause();`, `src/ui/app_state.cpp:364` `if (preview) preview->close();` | checked 2026-11-27 |
| P18: Headless, the device opens nothing, and `set_start_fails` still makes `start()` throw. | code | `src/audio/device.cpp:51` `if (g_headless.load()) return;`, `src/audio/device.cpp:76-78` `const bool ok = !g_start_fails.load() &&` | checked 2026-11-27 |
| P19: Both GUI test harnesses set headless. | code | `tests/ui/uitest_harness.cpp:198` `hydra::audio::set_headless(true);`, `tests/pb_ui/pbtest_harness.cpp:101` `hydra::audio::set_headless(true);` | checked 2026-11-27 |
| P20: The unit tests' counting factory always throws, so no unit test holds a device today. | code | `tests/test_preview_controller.cpp:860-866` `return fail(channels, sample_rate, std::move(source));` | checked 2026-11-27 |
| P21: The real-device test file is its own CTest slice, which CI skips. | code | `tests/shards.txt:23-25` `audio_device *test_audio_device.cpp` | checked 2026-11-27 |
| P22: The real-device test reads `started()` today. | code | `tests/test_audio_device.cpp:36` `REQUIRE(device->started());` | checked 2026-11-27 |
| P23: The destructor stops the device if `start()` ran, and miniaudio's stop returns success on a device already stopped. | code | `src/audio/device.cpp:68` `if (impl_->started) ma_device_stop(&impl_->device);`, `third_party/miniaudio/miniaudio.h:44351-44353` `return MA_SUCCESS;  /* Already stopped. */` | checked 2026-11-27 |
| P24: The User Guide describes the orange line and its hover. | code | `docs/UserGuide.md:379` `An orange line says` | checked 2026-11-27 |
| P25: The panel draws the warning line from `has_audio_warning`, with the controller's words as hover. | code | `src/ui/preview_panel.cpp:305-309` `hint(pc->audio_warning().c_str());` | checked 2026-11-27 |
| P26: The factory seam stays set across `close()`, and a first load uses it. | code | `src/ui/preview_controller.h:198-203` `device_factory_ = std::move(factory);`, `src/ui/preview_controller.cpp:233-273` `audio_warning_.clear();` | checked 2026-11-27; `close()` was read whole and does not clear the factory |
| P27: "Is there audio" is a loaded playhead with more than 0 frames. | code | `src/ui/preview_transport.cpp:132-135` `return playhead_ && playhead_->length_frames() > 0;` | checked 2026-11-27 |
| P28: After `ma_device_start` returns with success the state is already started, so a fresh device never reads as stopped on the next frame. | code | `third_party/miniaudio/miniaudio.h:42823-42825` `ma_device__set_state(pDevice, ma_device_state_started);` | checked 2026-11-27 |
| P29: miniaudio is built with the WASAPI backend only. | code | `CMakeLists.txt:233-241` `MA_ENABLE_WASAPI` | checked 2026-11-27 |
| P30: After a real sleep and wake on this PC, miniaudio's state for Hydra's device is no longer started. The three suspected paths were read (P6, P7, P8) but the event itself was never observed, and miniaudio warns that some stops go undetected. | unchecked | `third_party/miniaudio/miniaudio.h:6836-6839` only says detection can fail on some backends; the live observation of 2026-11-27 is reported in the brief, which names no miniaudio state | question 3 |
| P31: A headless GUI test can be given a chart with audio. The unit tests build one from a fixture; whether `hydra_uitest` can reach that fixture was not read. | unchecked | `tests/test_preview_controller.cpp:870-880` shows the unit tests' way; `tests/ui/uitest_details.cpp:615-628` shows the GUI tests copying a corpus chart without audio | AL3 |
| P32: The user wrote "audio should never fail silently". The words are in the brief only; a search of the rulings folder for "fail silently" found nothing. | unchecked | `docs/agents/rulings/README.md` was opened while looking; it lists the topic files and holds no such line | question 4 |
