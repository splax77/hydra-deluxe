# Stage Tour: the engine, health and results

This page says how Stage Tour's engine is put together: the band, the update loop, the settings each player's engine reads, the run modifiers' hooks, the events and the phrase records. Its second half covers the health bar, crowd desires, the result record, accuracy and letter grades. It builds on [the main Stage Tour page](README.md), which already covers [star power](README.md#1-star-power-stage-power), [scoring](README.md#4-scoring), [the hit window](README.md#5-the-hit-window) and [the health bar basics](README.md#failing-and-no-fail). This page does not repeat them.

Everything here was read from the game's decompiled code in `C:\Users\Patrick\Downloads\StageTour-decomp`. Two waves of scouts read it, and after each scout a fresh checker tried to disprove each one. Their files are `findings\pass5-engine-core-check.md`, `findings\pass6-engine-core-check.md`, `findings\pass5-health-stats-check.md` and `findings\pass6-health-stats-check.md` in that folder. The labels are the main page's: a claim marked **inferred** follows from code that was read but not itself read line by line, **unverified** was not confirmed by a checker, and **unknown** was not settled. Each claim names its class and method and the method's address (its RVA) inside `GameAssembly.dll`.

Most methods were read in their drums copy. Where a claim holds for every instrument, it says so.

## 1. One loop for every instrument

**Every instrument runs the same engine code.** The game has one generic class, `Engine<TNote, TTrack, TEngineEvents>`, built once for drums (`DrumNoteGroup`), guitar and bass (`GuitarNoteGroup`), gamepad (`PadNoteGroup`) and vocals (`VocalEngineNote`). Its loop methods compile to identical code for all four. What differs by instrument is the hit logic the loop calls (the class that matches presses to notes), which is a separate class per instrument.

| Instrument | `RunEngineLoop` | `UpdateInputs` | `UpdateFrame` | `Update` |
|---|---|---|---|---|
| Drums | 0x1C483B0 | 0x1C491F0 | 0x1C490D0 | 0x1C49730 |
| Guitar and bass | 0x1C50580 | 0x1C54540 | 0x1C53BA0 | 0x1C554E0 |
| Gamepad | 0x1C512A0 | 0x1C54280 | 0x1C53840 | 0x1C55280 |
| Vocals | 0x1C50C10 | 0x1C53FC0 | 0x1C53960 | 0x1C55610 |

**One frame, in order.** `Engine.Update(frameTime)` takes the engine's lock and subtracts the player's input offset (`EngineConfig.InputOffset`). Then it runs two steps at the shifted time `t`. First, `UpdateInputs(t)` handles every queued press stamped at or before `t`, oldest first. Second, `UpdateFrame(t)` runs the sub-frame updates (section 2) and then `RunEngineLoop(t)` (`Engine.UpdateFrame`, 0x1C490D0).

### How a press reaches the engine

**The client's controller touches every drum press before the engine queues it** (`FourLaneDrumsController.QueueInput`, 0x4BEA800). It does four things in order:

1. If the player's profile has Lefty Flip on (`Profile.LeftyFlip`, +0x40), it swaps the press's lane: snare and green pad trade places, yellow and blue pad trade places, and yellow and blue cymbal trade places. Kick and green cymbal stay put.
2. If the profile's instrument is four-lane drums (`Instrument.FourLaneDrums`, 20), a cymbal press becomes the pad press of the same colour. So four-lane drums has no cymbal lanes at the engine. Pro drums (21) is left alone.
3. It calls `Engine.ClampInputTime` (0x1C470C0) on the press. If the engine is not rewinding, a press stamped before the engine's current time is moved up to the current time. ("Rewinding" means the engine's current time is earlier than the furthest time it has already run.) Each of the four controllers (drums, guitar, gamepad, vocals) calls it exactly once, and no other code does.
4. It queues the press. The queue code (`Engine.QueueInput`, 0x1C47990, inlined here) ignores a bot player's presses. Any other press stamped before the furthest update time is dropped with the log line "Input during rewind. Ignoring".

Lefty Flip is client code, so no engine code reads it. It still changes which lane the engine is sent. Whether the highway drawing undoes the swap, what the other three controllers do with it, and what Colour Shuffle does are **unknown**.

**One queued press** (`Engine.UpdateInputs`, 0x1C491F0). `UpdateInputs` takes the press at the head of the queue, stopping when the queue is empty or the head is stamped after `t`. For each press:

1. If the press is stamped before the engine's current time, its time is replaced with the current time. This second clamp has no rewind condition.
2. Unless this is a replay (`EngineConfig.IsReplay`), the press is added to the engine's list of recorded presses.
3. The sub-frame updates due at or before the press's time run (section 2).
4. The hit logic registers the press (`UpdateInputState`, slot 15 of `BaseHitLogic`).
5. `RunEngineLoop` runs a full update at the press's time.

So each press is judged in its own update, at its own time, as [section 1](README.md#1-star-power-stage-power) of the main page says.

### What one update does

`RunEngineLoop(time)` first turns the time into chart ticks through the sync track and stores it on the engine and on the hit logic (`BaseHitLogic.UpdateTime`). The engine-side call is reached through an unnamed stub; that it is `Engine.UpdateTime` (0x1C494B0) is **inferred** from the fields it writes. Then it loops. Each pass does this:

1. If `time` is earlier than the furthest update time, it logs "Behind furthest time, not updating" and stops. Time never runs backwards in a normal run.
2. It builds a fresh snapshot of the player's state (`EngineState`: time, hit logic, sync track, Stage Power provider, health bar, score and streak).
3. The Stage Power meter updates, if this engine has a Stage Power provider (`StarPowerProvider.UpdateStarPower`): it drains, and Stage Power can end.
4. The bot plays, if this player is a bot, a remote player with the remote-bot flag set, or has the bot toggle on while Stage Power is active (`UpdateBotState`, slot 14).
5. The hit logic matches presses and misses notes (`UpdateHitLogic`, slot 16). It returns true when there is more to do at this time.
6. The hit logic's post-step runs (`PostHitLogic`, slot 19). This is where the star count is worked out.
7. A new snapshot is built and the health bar updates (`HealthBar.Update`), if this engine has one.
8. An update listener, if the client set one, is told (`OnUpdate`).
9. The pass repeats while step 5 returned true.

When the loop ends, the furthest update time is raised to `time`. So Stage Power drains and ends before a press is matched, on every instrument.

**Time bookkeeping.** `Engine.UpdateTime` (0x1C494B0) keeps a current and a previous value of the time, in microseconds and in chart ticks, and of the measure tick (`SyncTrack.TimeToMeasureTicks`). Each call moves current into previous and writes the new current.

**End of song.** `Engine.EndSong` (0x1C473C0 on drums) calls the hit logic's `EndSong` and then does what `EngineConfig.EndSong` does (section 3). Neither touches the Stage Power meter.

## 2. Sub-frame updates

**A sub-frame update is an extra moment between two frames at which the engine runs a full update, because something happens there.** The engine keeps these moments in a sorted list (`SubFrameList`; `Add` 0x4C71290, `RemoveFirst` 0x4C71360, `Sort` 0x4C713B0).

`Engine.BuildSubFrameUpdates(maxTime)` (0x1C46AC0 on drums) asks each part, in this order, to add its moments between the last update and `maxTime`: the hit logic, the health bar, the Stage Power provider, the whammy provider, the timing window, and then the tour, each Inspiration and each Consumable that offers the method. A moment is added only when it lies strictly between the last update and the next frame (`MicrosecondsExtensions.IsBetween`, 0x4C3E3D0). A moment equal to either end is skipped, because an update already runs there.

`RunSubFrameUpdates(maxTime)` (0x1C48A40) builds the list and then empties it. It takes the first moment, runs `RunEngineLoop` there, removes it and builds the list again, since one update can add new moments. It throws if a moment is later than `maxTime` or earlier than the engine's current time. So an event between two frames is handled at its exact time. That this makes the frame rate irrelevant to the result is the scout's reading, **unverified**.

What each part adds:

- **The hit logic** (`BaseHitLogic.GenerateSubFrameUpdates`, 0x3F52140; drums has no override). It walks the notes still to come. For each note it adds up to three moments: the window opening (note time plus the window's front edge), the note time itself, and one microsecond after the window closes, when the note counts as missed. The walk stops at the first note whose window opens after the next frame. The guitar, gamepad and vocal versions (0x4C7F6C0, 0x4CA3650, 0x4C786A0) were not read.
- **The health bar** (`HealthBar.GenerateSubFrameUpdates`, 0x4C5E530). It adds the next tick of the multiplayer "collateral damage" drain (section 8), only while another player is failing.
- **Stage Power** (`StarPowerProvider.GenerateSubFrameUpdates`, 0x4CAD980). While Stage Power is on, it adds the moment it ends.
- **Whammy** (`WhammyProvider.GenerateSubFrameUpdates`, 0x4C50D70). It adds one microsecond before the whammy start time plus the whammy expiry threshold, when both that moment and the sum lie inside the range.
- **Inspirations.** Two have the method: `InspireAura` (0x4CBB820) and `InspireGenerationRock` (0x4CBDE60).

## 3. The settings one engine reads: `EngineConfig`

**`EngineConfig` holds the settings and parts one player's engine reads.** Its constructor (0x4C678F0) takes the input offset in seconds, three player flags (remote player, bot, replay), the game type and mode, the instrument choice, the timing window, the Stage Power provider, the whammy provider, the health bar, the tour and the chart counts. The game type and mode are described in [section 6](README.md#6-player-options-and-game-modes) of the main page.

| Field | Offset | Value after the constructor |
|---|---|---|
| `ENGINE_VERSION` (const) | n/a | 26102301 |
| `START_TIME` (static) | static | −2 seconds (`.cctor` 0x4C67880) |
| `TimingWindow` | +0x10 | the argument |
| `StarPowerProvider` | +0x18 | the argument; null when drums have no Stage Power |
| `WhammyProvider` | +0x20 | the argument |
| `HealthBar` | +0x28 | the argument; null when there is no health bar |
| `Tour` | +0x30 | the argument; null outside a tour |
| `Stats` | +0x38 | a new `EngineStats`, every counter 0 and the multiplier at its minimum |
| `InputOffset` | +0x40 | the input offset argument, in microseconds |
| `IsBot`, `IsRemotePlayer`, `IsReplay` | +0x48, +0x49, +0x4A | the arguments |
| `GameType`, `GameMode` | +0x4B, +0x4C | the arguments |
| `TrackData` | +0x50 | the chart counts (section 7) |
| `InstrumentSelection` | +0x58 | instrument, difficulty and modifier flags |
| `BaseNoteScore` | +0x68 | 50 |
| `_multiplierInterval` | +0x6C | 10 |
| `MinMultiplier`, `MaxMultiplier` | +0x70, +0x74 | 1, 4 |
| `BonusMultiplierTenths` | +0x78 | 0 |
| `NoteScoringRepeatAmount` | +0x7C | 1 |
| `NoteMissMultiplier` | +0x80 | 1 |

The setter for `MultiplierInterval` (0x4C682A0) never lets the streak step fall below 1.

**What a tour changes.** Outside a tour none of this runs, so the defaults above hold in Quickplay, Practice and Karaoke. With a tour, the constructor copies these values from the tour's running record (`TourStats`, section 7):

- The streak step becomes 10 plus the streak-length debuff (`DebuffStreakLenghtIncrement`, spelled so in the game). A negative value, from Helping Hand, shortens it, never below 1.
- `BonusMultiplierTenths` comes from `BonusMultiplierRangeTenths`.
- The streak starts at `FinalStreak`, the streak the last song ended on. This is how a streak carries from song to song.
- The Stage Power meter, if there is one, gets its bonus multiplier, its extra size (bonus units minus the size debuff) and its extra units per phrase (bonus minus debuff) from the tour.
- The health bar, if there is one, gets its extra size: `BonusCrowdEnergyCapacityUnits` minus `DebuffCrowdEnergyCapacityUnits` (section 8).

**Who reads two of the numbers.** `NoteMissMultiplier` sets how hard a miss hits. The drum miss (`DrumsHitLogic.MissNote`, 0x4CA2310) runs the instrument's miss hook that many times, adds that many to the missed count, and passes it to the health bar as the miss multiplier (section 8). It is 1 unless the Triple Threat Inspiration adds 3 (`InspireTripleThreat.OnSongStart`, 0x4CC2130), which makes it 4. `NoteScoringRepeatAmount` is read by the gamepad's scoring, according to the gamepad scout (`findings\pass5-gamepad.md`); no checker re-read that, so it is **unverified**. No drums reader was found.

**`EngineConfig.SetFromState`** (0x4C67840) copies a changed state back into the config: the score, the streak, the song streak, the streak multiplier and the bonus multiplier. The run-modifier helpers end with it (section 4).

**`EngineConfig.EndSong`** (0x4C675E0) acts only in a tour. It writes `BonusMultiplierTenths` back to the tour, and it removes from the tour every Inspiration whose `IsCloned` flag is set. Stage Power and health are not written back.

### The band: `Band`

**A `Band` holds every player's engine and keeps the totals the screen shows.** It is created with a game mode (`Band..ctor`, 0x4C54E10).

**`Band.Update(time)`** (0x4C54750) updates each engine and adds up what it reads. The band score, judgement score, streak, hits and note total are plain sums, so the band score is the sum of the players' scores, as [section 4](README.md#4-scoring) of the main page says. Accuracy, health and stars are averages over all engines. An engine with no health bar adds nothing to the health sum but still counts in the divisor. `JudgementsAccuracy` is the band's judgement score divided by its maximum, or 1.0 when the maximum is 0. When the band's average health falls to 0.1 or below, `WasNearFailure` is set, and it is never cleared.

**Song speed.** `Band.SetBandSpeed(percent)` (0x4C541B0) stores the percentage and passes max(1, percent ÷ 100) to every engine. That the engine gets the max rather than the raw value is **unverified**: the decompile does not show the argument. The engine only forwards it to the hit logic (`Engine.SetSpeed`, 0x1C490A0), which scales the window as [section 5](README.md#5-the-hit-window) of the main page says.

**Failing, as the band sees it.** When an engine with a health bar is added (`Band.AddEngine`, 0x4C53530), the band listens for that player failing and recovering. It keeps its own count of failing players. When every engine is failing, it marks the run's saves as partly disabled (`StatSaveAllowance` goes from Allowed, 0, to PartiallyDisabled, 1). A player leaving or joining mid-song marks them fully disabled (2), through `Band.DisableSaves` (0x4C53A90), called from `GameplayManager.OnPlayerRemoved` (0x4BBB4D0) and the player-added routine (0x4BDBD80). The value goes into the result record. What reads it afterwards is **unknown**: nothing in the decompile does.

**Failing, as the game decides it.** The game's own fail check is a separate count in `GameplayManager`, not the band's (`OnPlayerFailed`, 0x4BBB350; `CheckBandFailed`, 0x4BB6990). It adds detail to [the main page's Failing paragraph](README.md#failing-and-no-fail):

1. In Practice nothing happens.
2. Offline, the manager counts failed players. Nothing more happens until every local player has failed.
3. In a tour run, a band fail starts the tour's fail-out (`FailOutTourAsync`) instead of the fail page.
4. Otherwise, once only, it marks every health bar as band-failed, stops tracking the run for the server ("Cancelled performance tracking due to band fail"), and pushes the fail page, unless the No Fail setting is on (`SettingsContainer.NoFail`).
5. Online, only the host acts. When every player's health bar has failed, it tells the room and handles the party fail; the No Fail setting travels in that message.

That the band's count and the manager's count can disagree is **inferred**: the band counts engines with a health bar, the manager counts controllers.

**Shared singer health.** When a singer's health changes, `Band.OnSingerCrowdEnergyUpdated` (0x4C53B20) splits the change evenly across every singer, with integer division. A share that rounds to 0 does nothing.
