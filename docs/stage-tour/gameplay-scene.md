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

This venue is the stage the player sees. It is not the chart's venue track ([section 2 of the main page](README.md#the-chart)), which is a list of timed cues covered in [section 10](#10-the-venue) below.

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

## 4. What the game sends to its server during a run

The main page says no replay is saved on the PC and the run is streamed to the server instead ([What Hydra's numbers can be checked against](README.md#what-hydras-numbers-can-be-checked-against)). This is what that stream holds.

**It is the players' inputs, sent about once a second.** The manager holds one input list per player (`_trackerInputs`). Each entry is a `GameInput` of 16 bytes: the stamped time in microseconds, the action number and a value. In `UpdateGameplayLogic` (0x4BC0CC0), once a second of song time has passed since the last send (`PERFORMANCE_FREQUENCY`, set to 1 second in the static constructor 0x4BC34C0), the manager calls `PerformanceServerJson.SendInputs` without waiting. `SendInputs` (state machine 0x4BDD340) skips the send if one is still running. Otherwise it copies each player's unsent inputs out, sends them, and removes the sent ones from the list.

**Who fills the list.** `GameplayManager.SpawnPlayer` hands each player's list to the controller and on to the engine, which holds it beside a separate list of recorded inputs. That the engine adds each press to it is **inferred**; who calls the add is **unverified**.

**The start.** `<StartPerformanceServer>d__253.MoveNext` (0x4BDE470) opens the stream with a header naming the host and the players. Each player's entry holds the account id, profile id, name, instrument, difficulty and note count. The stream's time-out is (chart end time × 2) ÷ song speed.

**Pauses and the end.** Each resume sends the pause: its song time and its length in seconds (`PerformanceServerJson.AddPause`, 0x4BCF410). At the end, `<EndPerformanceServer>d__254.MoveNext` (0x4BD7870) calls `EndReplay` (state machine 0x4BD88D0) with the song id, the chart hash, the engine version 26102301 (`EngineConfig.ENGINE_VERSION`), the speed, the game mode, the end time and each player's stats. `EndReplay` also writes a metadata record with the performance id, party id, song id, song hash, engine version, song speed, replay length, game type, game mode and player count. The scout reports the server's reply is only logged (**unverified**).

**The wire format is not in the decompile.** The bytes are written by `TrackingStreamSession` in `RebirthApiClient.Core.Track`, which is outside the game's own namespaces. It writes text through a `StreamWriter`, but the exact format is **unknown**. A binary variant, `PerformanceServerBinary`, exists but no caller of it was found, so it looks unused in this build (**inferred** from a search, not a proof).

### Online play: when a player is dropped

**A remote player who goes silent for 10 seconds of ping time is removed from the song.** `GameplayManager.DisconnectHandler` keeps, for each remote player, a `LastPing` time and a `Disconnected` flag. Its threshold is 10.0 seconds (the bits 0x41200000, set in its constructor 0x4BCDB60).

- Every packet from a player sets their `LastPing` back to 0 (`Refresh`, 0x4BCD770, called by `GameplayManager.OnPacketReceived`, 0x4BBA740).
- `TickAll` (0x4BCD930) adds one frame's time to every `LastPing`. It runs only in an online room, and at most once per 0.04 s of song time (`ONLINE_UPDATE_THRESHOLD`, the double at RVA 0x62D3760).
- When a remote player's `LastPing` passes 10, `HandlePotentialDisconnect` (0x4BB8C20) removes them from the song and shows a "disconnected" notice.
- If packets from that player start again, `OnPacketReceived` puts them back with their saved input list and shows a "reconnected" notice.

**Inferred:** a tick adds only one frame's time but comes at most every 0.04 s, so above about 25 frames per second the real wait is longer than 10 s. At 60 frames per second it is about 30 s. This follows from the two rules above; it was not run.

The gameplay scene's `GameplayNetworkErrorHandler` shows the dialogs for a new party leader, a lost host, a party that is gone, and a failed load (`OnHostChanged` 0x4BC46B0, `HandleServerError` 0x4BC41F0, `HandleLoadFailed` 0x4BC4200). None of them changes a score or a time.

## 5. Calibration

[Section 6 of the main page](README.md#calibration) says the player's input calibration is stored per device in whole milliseconds and that the audio and video calibration do not move the press stamp. Section 1 above shows where the audio and video calibration go instead: into `SongTime`, `VisualTime`, the audio sync and the song's end test.

### Where the input calibration is kept

**The number is stored under the device's layout name, not per physical device.** `PlayerExtensions.GetInputCalibrationMilliseconds` (0x4B0CAE0) takes the player's main device, reads its Unity layout name (the name of the kind of device, such as a gamepad or keyboard layout), and looks that up in the profile's `InputCalibration` dictionary. A missing name gives 0. `SetInputCalibrationMilliseconds` (0x4B0D350) writes under the same name. `GetInputCalibration` (0x4B0CB60) divides by 1000.0 (the double at RVA 0x62D2E88) to give seconds. So two kits that show up under the same layout name share one number (**inferred** from the key).

**With a MIDI kit paired, play comes from the kit but the calibration comes from the main device.** Each player has a main input set and an optional paired MIDI set. `InputManager.GetPreferredInputs` (0x497D960) returns the MIDI set when there is one, else the main set (read again for this page). `PlayerInputs.SendGameplayInput` (0x49A82F0) drops any press that does not come from that preferred set. So with a MIDI kit paired, presses from the keyboard or gamepad are dropped. But the calibration getter reads only the main device (`PlayerExtensions.GetDevice`, 0x4B0C990). So the kit is calibrated with the number stored under the main device's layout name. That the second item of the pair is the MIDI set rests on the method names; the tuple has no item names in the dump.

The microphone has its own latency setting, `MicrophoneInputLatency`, in the profile's microphone settings. It is a separate field from the input calibration.

### The calibration minigame

**It measures the offset with the same stamping code the game judges with.** `CalibrationMinigame` loads the song `calibration_track` into its own song player (`LoadCalibrationChart`, 0x4B7AFA0). `HandleInput` (0x4B7A800) stamps each press with `SongPlayer.TranslateInputTimestamp` (0x48FCB20), as gameplay does.

**Which note a press counts for.** It steps through the calibration chart's notes one by one. The scout reads them as the guitar Expert track (**unverified**). A press counts for the current note when it falls between halfway back to the previous note and halfway on to the next. The sample is the press time minus the note time. The screen shows it in milliseconds under `Menu.Calibration.Minigame.Hit`.

**Turning samples into an offset.** `CalibrationUtils.CrunchSamples` (0x4A59870):

1. It takes the median of the samples.
2. It takes the median distance of the samples from that median and multiplies it by a scene value. A second scene value sets a floor. The larger of the two is the cut-off.
3. It throws away every sample at or beyond the cut-off from the median.
4. If fewer than 16 samples are left (`MINIMUM_SAMPLE_COUNT`), there is no result. Otherwise the offset is the mean of the kept samples.

The two scene values are **unknown**. When the spread of the kept samples is above another scene value, the screen shows `Menu.Calibration.Minigame.ResultHighVariance` instead. `AcceptResults` (0x4B7A5E0) writes the result to a setting picked in the scene, so whether a given minigame sets the input, audio or video number is **unknown**.

**The calibration screens hide the score.** `AdjustTab.ResetInputTestState` (0x4B78EF0), `AdjustTab.StartTestingInputs` (0x4B79290), `InputDeviceCalibrationAdjust.ResetState` (0x4BA17E0) and its `ResetInputTestState` (0x4BA15A0) set the highway's HUD to show only the judgements, the hit window, the accuracy meter and the accuracy stats (the value 3840, `HUD_VISIBILITY` in the dump).

## 6. Settings and profiles

### The files

**The game keeps one file per kind of data in one save folder.** `GlobalVariables.SingletonAwake` joins the save folder (`FileHelper.SaveDataPath`) with each file name: `controls.json` for the input bindings, `profiles.json` for the player profiles, `settings.json` for the settings, `cosmetics.bin` and `achievements.bin`, and a `leveling` folder. The save folder and the other save files are on [data-and-saves.md](data-and-saves.md).

**Every save writes a temp file first and keeps the old file as a backup.** `FileHelper.SaveFile` (0x49AF4A0) writes `<name>.tmp`, then `FileHelper.ReplaceWithBackup` (0x49AF100) swaps it in and keeps the previous file as `<name>.bak`. When a file will not load, `FileHelper.TryLoadFile` (0x49AFA70) tries the `.tmp` and `.bak` files and logs `Recovered "<path>" from "<recoveryPath>"` if one loads.

### settings.json

**A missing or unreadable settings file gives the defaults.** `SettingsManager.LoadRoutine.<Begin>b__6_0` (0x4AD0A20) uses a fresh `SettingsContainer` when the load fails. Saving before the file was loaded writes nothing (`SettingsManager.Save`, 0x4ADB0A0).

**The defaults that matter for play** come from `SettingsContainer..ctor` (0x4ADAAB0); a field it does not write starts at 0 or off:

| Setting | Default | What it does |
|---|---|---|
| `AudioCalibration`, `VideoCalibration` | 0 ms | move `SongTime` and `VisualTime` (section 1) |
| `NoFail` | off | see [Failing and No Fail](README.md#failing-and-no-fail) |
| `EnableModifiers` | **off** | shows the modifier button (below) |
| `DisableVenues` | off | loads the empty venue (section 2) |

The rest are frame rate, volume, graphics, language, crossplay and bookkeeping. The ranges and steps of the menu's sliders are in Unity assets, not code (**unknown**).

**After loading, two checks adjust the settings** (`LoadRoutine.<Begin>d__6.MoveNext`, 0x4ADE9F0). First, when the saved graphics version differs from the game's, `ValidateGraphicsSettings` (0x4ADA360) picks a graphics preset by the machine's video memory and overwrites the eleven graphics fields. Second, crossplay stays on only while the platform allows it (`ValidateCrossplaySetting`, 0x4ADA290). Neither touches the calibration, No Fail or Enable modifiers.

### profiles.json and the player profile

**`profiles.json` is a JSON list of player profiles** (`PlayerContainer.Load`, 0x4B0A980). There are 4 player slots (`PLAYER_SLOTS`). One profile is the main one; if none is marked main, the game makes a new one (`CreateMainProfile`, 0x4B0A480).

**A profile holds a player's instrument, difficulty, modifiers and display choices** (`Profile..ctor`, 0x48C48A0). The ones that matter for play, with their defaults:

| Field | Default |
|---|---|
| `Instrument` | 0, five-fret guitar |
| `Difficulty` | **1, Easy** |
| `Modifiers` | none |
| `LeftyFlip`, `ColorShuffle` | off |
| `TrackSpeed` | 0, which means automatic speed |
| `ShowHitWindow`, `ShowAccuracyMeter`, `ShowAccuracyStats` | off |
| `PairedMidiDevice` | none |
| `ControlSchemes` | the chosen control scheme per device |
| `InputCalibration` | the input calibration per device layout name (section 5) |

**Old profiles with a track speed of 8 are moved to automatic.** `Profile.MigrateSaveData` (0x48C40E0) runs on profiles saved before version 26111600. When `TrackSpeed` is about 8.0 (the constant at RVA 0x6106FCC), it sets it to 0. That the compare is an "about equal" test like Unity's `Mathf.Approximately` is **inferred** from its machine code.

### Instruments and difficulties

**Pro Drums and four-lane drums are the same game mode.** `InstrumentEnumExtensions.ToGameMode` (0x4C61290) maps both drum instruments (20 and 21) to game mode 5. So they share one modifier list.

**Expert+ exists only on drums.** `SupportsExpertPlus` (0x4C611C0) is true only for the two drum instruments. `Profile.GetInstrumentSelection` (0x48C3FA0) caps a stored difficulty above Expert to Expert on any other instrument.

**The difficulty menu never offers Beginner.** `BaseDifficultySelectPanelMenu` holds two lists, read from `global-metadata.dat`: Easy to Expert, and Easy to Expert+. `SelectDifficulty` (0x4944010) shows the Expert+ list only for the two drum instruments. A profile can still hold Beginner in its file; nothing read here removes it.

**The instrument menu offers seven instruments at most**, in the order the player's controller ranks them. The allowed set is guitar, rhythm, four-lane drums, Pro Drums, the two pads and vocals (`BaseDifficultySelectPanelMenu` static constructor, 0x4944CA0). `InputManager.PlayerInputs.RefreshSupportedInstruments` (0x49A8070) builds the player's list from what the control scheme maps, sorted by the scheme's ordering numbers. Vocals is added when the profile has a paired microphone. Outside Karaoke, when the profile's instrument is not in that list, the menu switches it to the list's first instrument (`OnRefresh`, 0x4943320). In Karaoke it is always vocals.

### Quickplay modifiers

**Each game mode has one fixed list of modifiers** (`NoteModifierSets.GetModifiers`, 0x4C6A9C0). The arrays are built in the static constructor (0x4C6AD00); the decompile drops their contents, so they were read from the machine code and the data blobs in `global-metadata.dat`.

| Game mode | Allowed modifiers |
|---|---|
| guitar and bass | All Strums, All HOPOs, All Taps, HOPOs to Taps, Taps to HOPOs, GY Flips, RB Flips, To The Left, To The Right, Double Notes, Mirror Notes, Note Shuffle |
| drums (four-lane and Pro) | No Kicks |
| gamepads | Mirror Notes |
| vocals | Unpitched Only, Auto Stage Power, Octave Enforcement |
| vocals in Karaoke | Unmute Vocal Track, Performance Mode, No Score |
| vocals in Judgements | Unpitched Only, Octave Enforcement |

The names are the code's enum names (`NoteModifier` in the dump), split into words. [No Kicks](README.md#no-kicks) on the main page says what the drum one does.

**Some modifiers exclude each other.** Choosing one modifier in a group turns the others off (`NoteModifierSets._conflictGroups`; `GetConflicts`, 0x4C6A6B0). The groups that touch the lists above are To The Left with To The Right; the five note-style rewrites (All Strums, All HOPOs, All Taps, HOPOs to Taps and Taps to HOPOs); and Unpitched Only with Octave Enforcement. Three more groups hold only run modifiers. The flips, Mirror Notes, Note Shuffle and Double Notes combine freely.

**Four modifiers are global, not the player's.** Unpitched Only, No Score, Performance Mode and Unmute Vocal Track (the bits in 0x710000, `NoteModifierSets.IsGlobal`, 0x4C6ABC0) are passed in by the code that asks for a player's modifiers, not taken from the profile (`Profile.GetModifiers`, 0x48C4060). They are never kept in the profile.

**When the modifier button shows.** `BaseDifficultySelectPanelMenu.OnRefresh` (0x4943320) reads **Enable modifiers**. When it is off, the game clears the profile's modifiers and resets the song speed and the global modifiers. When it is on, the game keeps only the modifiers the instrument allows. The button shows only when the setting is on and the screen either allows shared modifiers or the instrument has a non-global modifier. This adds to the sentence in [No Kicks](README.md#no-kicks): the button can stay hidden even with the setting on. Switching instrument drops any modifier the new instrument does not offer (`EnsureCorrectModifiers`, 0x4942B30).

## 7. How a press becomes a game input

**Every pad press is its own timed event.** The game uses Unity's Input System. The drum map (`FourLaneDrumsMap`) has one action per pad: Kick, Red Pad, Yellow Pad, Blue Pad, Green Pad, and the Yellow, Blue and Green Cymbals, plus three practice controls. Each pad's handler (for example `OnRedPad`, 0x49A75A0) calls `PlayerInputs.HandleGameplayDrum` (0x49A6600) with the pad's number: Kick 0, Red 1, Yellow 2, Blue 3, Green 4, the cymbals 5, 6 and 7. `OnRedPad` and `OnYellowPad` were read; the other six follow the same one-line shape (**inferred**).

**A held pad sends one press.** `HandleGameplayDrum` first checks that the device has been added to the Input System (`InputDevice.get_added`) and that the control is pressed. If either fails, it forgets the control and sends nothing. Otherwise it remembers the control in a set (`_pressedDrums`), and sends a press only when the control was not already in the set. So a pad that reports "pressed" twice without a release sends one press. A release is never sent for drums. The press carries the pad's value, its number and the event's time.

**On to the engine.** `PlayerInputs.SendGameplayInput` (0x49A82F0) drops the press while a loading screen is up, or when it does not come from the player's preferred input set (section 5). Otherwise it stamps the time (section 1) and passes a `GameInput` to the player controller. `DrumsHitLogic.UpdateInputState` (0x4CA3330) then turns the pad number into a one-lane mask (`1 << number`) for note matching. That is the one-lane press [section 5 of the main page](README.md#5-the-hit-window) describes.

**No cymbal, hi-hat or debounce processing was found.** Debounce means ignoring a second press that comes too soon after the first. The three cymbals are three separate actions with their own lanes. A search of the dump for "hihat", "debounce" and "chatter" found only the drummer model's animation list. That holds for the press path and the input processors; other namespaces were not searched (**unverified**). The only guards found are the "already pressed" set above, which is not a time delay, and the input calibration.

**Buttons and axes.** `HandleGameplayButton` (0x49A6400) sends 1.0 when a button is pressed and 0 when it is released (the float at RVA 0x6104C08). The guitar actions are Green 0, Red 1, Yellow 2, Blue 3, Orange 4, Strum Up 8, Strum Down 9, Star Power 10, Tilt 11 and Whammy 12. Gamepads have the five frets, Star Power 5 and Whammy 6. Vocals have Pitch 0, Volume 1, Percussion 2 and Star Power 3.

**Input processors.** A processor is a small filter Unity applies to a binding's value. The game registers four: an absolute-value one (`AbsoluteValueProcessor`, 0x4993C40); a dead-band one that keeps the last value until the new one moves far enough (`NullValueProcessor`, 0x49A4870); a constant integer; and one that only carries a control scheme's settings and changes no value (`ControlSchemeSettingsProcessor`). Their numbers come from the bindings, not code.

**Control schemes.** A control scheme is a named set of bindings for one device layout. The player's own schemes are in `controls.json`; the built-in ones, including which MIDI note is which pad, are game assets (**unknown**). A scheme also carries the instrument ordering numbers used above and `LeftySwapsHatDirections`. Whether anything in the engine reads that last setting was not traced (**unverified**).
