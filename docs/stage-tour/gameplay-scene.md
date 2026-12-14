# Stage Tour: the gameplay scene, settings and what the player sees

This page says how Stage Tour runs a song once it starts. It covers the clock the song runs on, loading, pause and the end of a song, what the game sends to its server during a run, and calibration. Then it covers the settings and profile files, the quickplay modifiers, and how a pad press becomes a game input. Last come the highway, the HUD (the numbers drawn over the highway), the venue and the cosmetics.

It is read from the game's own decompiled code, like the [main page](README.md). Its sources are the wave 5 and wave 6 scout reports for three areas (gameplay client, settings and input, visuals and venue), each checked by a fresh checker against the code. The reports are in `findings\` in the work folder that [Where this comes from](README.md#where-this-comes-from) names. Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`). A claim marked **inferred** follows from code that was read but not itself read line by line. A claim marked **unverified** was not confirmed by a checker. A claim marked **unknown** was not settled.

None of the highway, venue or cosmetic code feeds back into scoring. Where a setting does change play, the page says so.

## 1. The song player and its clock

### Which clock the song runs on

**The song's clock is the Unity Input System's clock, not the audio.** Unity's Input System is the engine package that reads keyboards, pads and drum kits; it has its own clock, read in seconds. The game keeps its latest reading in `InputManager.InputUpdateTime`. `InputManager.OnBeforeInputUpdate` (0x497F300) and `OnAfterInputUpdate` (0x497F120) each set it to `InputState.currentTime`. No other writer was found, but the setter's body is shared with other methods, so a writer under another name was not ruled out.

**The song position is worked out from one anchor on that clock.** `SongPlayer` keeps `_inputTimeBase`, the clock reading at which the song position was zero. `SongPlayer.SetRelativeInputTime` (0x48FC610) sets it to the clock reading minus the position ÷ (song speed % ÷ 100). Each frame, `SongPlayer.UpdateTimes` (0x48FCB80) turns the last stored clock reading into three times (`SongPlayer.AbsoluteToRelativeInputTime`, 0x48F95F0, is (clock − anchor) × speed % ÷ 100, in whole microseconds):

| Time | What it is |
|---|---|
| `InputTime` | the song position on the input clock |
| `SongTime` | `InputTime` plus the audio calibration |
| `VisualTime` | `InputTime` plus the video calibration × speed % ÷ 100 |

`UpdateTimes` reads the audio's position too, but only stores it. No time is worked out from it.

**The engine is fed `InputTime`.** `GameplayManager.UpdateGameplayLogic` (0x4BC0CC0) calls `Band.Update` with `InputTime`. So the engine never sees the audio or video calibration.

**A press is stamped with the same formula.** `SongPlayer.TranslateInputTimestamp` (0x48FCB20), `GameplayManager.TranslateInputTimestamp` (0x4BC0460) and `PlayerController.TranslateTimestamp` (0x4BF1340) all return (press time − anchor) × speed % ÷ 100. While the song is paused they return the frozen `InputTime` instead. [Section 5 of the main page](README.md#5-the-hit-window) says the stamp is what a hit is judged at; this is the clock behind it. The raw press time is the Input System event's own time (`Microseconds.FromSeconds(context.time)` in `PlayerInputs.HandleGameplayDrum`, 0x49A6600). `InputManager.OnInputEvent` (0x497F550) compares event times with the same clock, so the two are on one clock.

How Unity itself defines that clock's zero is outside the game's code (**unknown**).

**Song speed is clamped to 75 to 125 percent.** `SongPlayer.SetSpeedPercentage` (0x48FC730) and `AdjustSpeedPercentage` (0x48F9680) clamp the percent to 75–125, set the audio's speed, and move the anchor so the song position does not jump.

### How the audio is kept in step

**The audio follows the clock.** A background thread (`SongPlayer.AudioSyncThread`, 0x48FADC0) runs `AudioSyncRoutine` (0x48F9690) every 10 ms. It reads the live input clock, works out the song time with the audio calibration added, and compares it with the audio's position. It keeps a running average of the gap. When the gap is big enough it nudges the audio's speed a little, or seeks the audio. The six thresholds are fields of the `SongPlayerConfig` asset, so their values are **unknown**.

**A seek parks the audio until the song catches up.** `SetAudioPosition` stops the audio and flags a seek. `SongPlayer.AudioSyncWaitRoutine` (0x48FAFB0) then loops on a worker thread. It reads the audio position minus the measured resume latency, and the live song time (`GetSyncSongTime`, 0x48FBC70). It sleeps 10 ms while the song time is more than 35 ms behind the audio position (the double 0.035 at RVA 0x62D2E80). Inside the last 35 ms it loops with no sleep. When the song time reaches the audio position it starts the audio. It gives up if the song time passes the audio's length.

**The calibration settings and the measured latency enter here.** `SongPlayer.SetCalibration` (0x48FC340) takes the audio and video calibration as whole milliseconds. The stored audio calibration is the setting plus the measured playback latency of the player's machine. `SongPlayer.DoSeek` (0x48FB900) and `DoResume` (0x48FB810) place the audio ahead by the measured seek and resume latencies × speed % ÷ 100. (An extra audio-calibration term in `DoSeek` has a factor the decompile does not show: **unverified**.)

**The latency is measured once, silently, before the song starts.** `SongAudio.MeasureLatency` (its work is in `<MeasureLatency>b__0`, 0x4A40360) sets the volume to 0 and plays. It seeks 10 times (to 2.0 s, 1.8 s, down to 0.2 s), each time timing how long the audio takes to be ready. It then stops and restarts the audio 10 times, timing each restart. Last it asks the audio system for its buffer latency. The result holds three times: `Playback`, `Seek` and `Resume`. Which measured figure goes into which field the decompile does not show (**unverified**).

## 2. Starting a song

### Loading

**Every start and restart of a song loads the whole scene again.** `LoadingRoutineHelpers.EnqueueGameplayScene` (0x49829D0) queues six routines in this order: check the request, load the chart, load the audio, load the lip sync, load the venue, then switch to the gameplay scene. Every start goes through it: restart, the pause menu's restart and switch buttons, the fail menu's restart, the difficulty screen, the tour timeline and online rejoin. So a restart never seeks back; the chart and audio load again.

`LoadingManager.RunLoading` (`<RunLoading>d__34.MoveNext`, 0x4973FB0) runs them one after another behind the loading screen. When one fails, the rest do not run, the load is marked failed, and the game shows a "Dialog.SaveDataError" dialog (`GameplayNetworkErrorHandler.HandleLoadFailed`, 0x4BC4200).

- The first routine only checks the request (`LoadGameplayParametersRoutine.Begin`, 0x4982370). A tour song needs an active tour, a non-tour song needs no active tour, and the song must not be null.
- The audio is always loaded at normal speed with every stem (`LoadSongAudioRoutine`, 0x498D460). Song speed is applied later by the song player.
- Missing lip sync is not an error. The game logs a warning and uses empty lip sync data (`LoadSongLipSyncRoutine`, 0x498DDD0).

**Which venue loads.** `EnqueueGameplayScene` picks it, in this order:

1. If the setting **Disable venues** is on, the empty venue.
2. Else in Practice, the practice venue.
3. Else if the song's request names the empty venue, one of seven venues at random (`UnityEngine.Random.Range`): Steel and Sound, Dive Bar, Cathedral, Arena, Arena Ext, Skatepark and Gibson Garage (`LoadingRoutineHelpers._randomFallbackVenues`, bytes read from `global-metadata.dat`).
4. Otherwise the venue in the request.

This venue is the stage the player sees. It is not the chart's venue track ([section 2 of the main page](README.md#the-chart)), which is a list of timed cues covered in [section 6](#6-the-venue) below.

### The lead-in

**The song starts 2 seconds before its zero.** `EngineConfig.START_TIME` is −2 seconds (`EngineConfig..cctor`, 0x4C67880; the double at RVA 0x62D3860). The load routine (`GameplayManager.InitializeGameplayRoutine.<Begin>d__8.MoveNext`, 0x4BD57B0) starts the song player there. `SongPlayer.Initialize` (`<Initialize>d__93.MoveNext`, 0x491E850) first measures the latency, then sets the calibration, the position, the speed, and starts the sync thread. The audio waits at position 0 while the song position runs from −2 s up to 0. In an online room the game then waits for the host to start the song, and gives up with "Timed out waiting for the host to respond".

No code draws or times a count-in. The count-in is an audio stem: `SongAudio` maps the stem name `CountIn` to stem number 8. Whether it can be heard during the lead-in is **unknown**.

### Start and end times

`GameplayManager.Awake` (0x4BB4A60) sets the start time to the song player's `InputTime` and the end time to the song length plus `END_DELAY` (2 seconds; [section 2 of the main page](README.md#the-chart) gives this under "What ends the song"). The song length is `SongAudio.Length` in microseconds (`SongPlayer.get_SongLength`, 0x48FD7F0).

**`SongAudio.Length` is the manifest's song length.** `SongAudio..ctor` (0x4A1DE00) stores it as a whole-millisecond length ÷ 1000. Its only caller, `BankSongAudio.Load` (0x4A0F1A0), passes `SongInfo.SongLength` from the song's manifest entry (the field at 0x20 + 0x68 in the dump). So the length is not read from the audio stream or the chart. That `SongInfo.SongLength` is the manifest's length in milliseconds is **inferred** from its type and the main page's example.

**The end test uses `SongTime`, not `InputTime`.** `GameplayManager.Update` (0x4BC1A10) calls `FinishSong` once the song player's `SongTime` is at or past the end time (read again for this page: the compare reads the song player's +0xE8 and the manager's +0x280). `SongTime` has the audio calibration and the measured playback latency added. So a positive audio calibration ends the run that much sooner.

## 3. Pause, resume and the end of a run

### When the game pauses

`GameplayManager.Update` (0x4BC1A10) works out each frame whether the game should be paused (`ShouldBePaused`, 0x4BBD960). It should when a menu page is open over the HUD, any player panel is open, any dialog is open, or there are no player controllers.

**Online, the song is never paused.** Both `PausePlayback` and the rewind are skipped while the player is in an online room (`SocialManager.IsInRoom`).

**Pausing.** `PausePlayback` (0x4BBB870) saves the real time, calls each player controller's pause hook, stops the audio and sets Unity's time scale to 0. The song position freezes because the stamp returns the frozen `InputTime`.

**A press made while paused is dropped, not queued.** `PlayerController.OnGameplayInput` (0x4BF1240) passes a press on only when the manager's `Paused` flag (+0x298) is off (read again for this page). A press made while a loading screen is up is dropped too (`PlayerInputs.SendGameplayInput`, 0x49A82F0, returns early while `LoadingManager.IsLoading` is set).

**Resuming.** `ResumePlayback` (0x4BBCE30) records the pause (its song time and how long it lasted), sends it to the server if a run is being streamed, and restarts the audio. `SongPlayer.DoResume` moves the anchor so the song carries on from where it stopped, however long the pause was. It then tells each controller the current time (`RefreshPlayerInputs`).

**Offline, a resume rewinds a little.** `StartRewind` (0x4BBFD40) moves the song back to the later of the start time and the furthest point reached minus a rewind amount, then plays forward over a rewind duration. In Practice the start time is the practice section's start minus its preparation time. The rewind amount, duration and maximum distance are scene values (**unknown**).

### The pause menu

`PausePanelMenu` has one method per entry: Restart (0x4BCE5F0), Switch to Quickplay (0x4BCE710), Switch to Practice (0x4BCE680), Exit to Music Library (0x4BCE200), Quit Tour (0x4BCE520), Leave Party (0x4BCE290) and Reset Practice Section (0x4BCE5B0). Which entries a pause menu shows is set in the scene (**unknown**). Restart, the two switches, Exit to Music Library and Leave Party each have a confirm text key (for example `PlayerPanels.Menu.Pause.Restart.Confirm`), and Quit Tour has two (`...QuitTour.Confirm` and `...QuitTour.FailOut`). The scout reports that Quit Tour, once confirmed, calls `GameplayManager.FailOut` (0x4BB7E50) (**unverified**).

### Finishing

`GameplayManager.FinishSong` (0x4BB7F00) runs once. It builds the result stats from the band, hands them to the analytics reporter, and in a tour makes a tour song result. The steps after that, up to the results screen, were not traced.

**The analytics record.** `GameplayAnalyticsReporter.TrySubmit` (0x4BB4260) sends one record per run to the game's own server, at most once. It sends nothing in offline mode, when the time in the song is under a millisecond, or when no local, non-bot player is left. The record holds the end time, the play time in milliseconds, the game type ("quickplay", "practice", "campaign" or "karaoke"; `ToGameType`, 0x4BB4010), the venue (`ToStageId`, 0x4BB4150) and one entry per local, non-bot player. Each entry holds the instrument, the difficulty, whether this is the first time on that instrument, the input device ("keyboard", "gamepad" or none; `ToInputDevice`, 0x4BB40B0), and two ids from the player's look. None of it reaches the score.

The first-time flag has a side effect. `InstrumentPlayHistory.ConsumeFirstTime` (0x4B03E60) adds the instrument to a list kept in the settings file (`SettingsContainer.Analytics`). What it does after the add, a save call and its return value, is **unverified**.
