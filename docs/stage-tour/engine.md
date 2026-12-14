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

## 4. Actors: how run modifiers hook in

**An actor is anything in a tour that can change a score, streak, health or Stage Power rule.** The base class is `Actor`. Its four kinds are the run modifiers: `Inspiration` and `Consumable` (both bought items), `BossMod` and `CrowdDesire`. The modifiers themselves are on [the tour and modifiers page](tour-and-modifiers.md); this section is only how the engine calls them. An actor has an id, an `IsActive` flag, the tour it belongs to, and two events the screen listens to: one shows an alert, one plays a sound. An Inspiration also has `IsStartingInspiration` and `IsCloned`; a Consumable has `Consumed`; a Crowd Desire has `HasDebuff` and `DebuffId`.

**Every rule hook is a virtual method whose default changes nothing.** A modifier overrides only the hooks it needs. The defaults, as read in `Actor`:

| Hooks | Default (RVA) |
|---|---|
| The 22 `On...` hooks that take a state and a changed copy | return the changed copy untouched (0x4C52DE0) |
| `OnSongSelected`, `OnSongStart`, `OnSongStartTrack` | do nothing (0x98A8D0) |
| `OnHitLogicComplete` | returns the state it was given (0x4C52E20) |
| The seven `GetScoreFor...` and `GetStreakFor...` hooks | return the value passed in (0x4C52DD0) |
| `GetMultiplier`, `GetPhraseBonusUnits`, `GetNoteHealthGain` | return the value passed in (0x45114A0) |
| `GetNoteHealthLoss`, `GetOtherHealthGain`, `GetOtherHealthLoss` | return the value passed in (0xBE7E50) |
| `GetTourStarsMultiplier` | returns the value passed in (0x21B6D20; **inferred**, because the float return shows only as a register) |
| `GetGoalPercentageModificationAmount` | returns 0 (0xA2FA40) |
| `CanBreakStreak`, `CanStarPowerBeActivated`, `CanGainHealth`, `CanGainHealthFromNotes`, `CanLoseHealth` | return true (0x9B81D0) |
| `CanStarPowerManuallyDeactivate` | returns false (0xAF94D0) |

The hooks fall into groups by what they change. Song life: `OnSongSelected`, `OnSongStart`, `OnSongStartTrack`, `OnSongEnd`, `OnTimeUpdate`, `OnHitLogicComplete`. Score and streak: `GetMultiplier`, the three `GetScoreFor...NoteHit` and four `GetStreakFor...` hooks, `CanBreakStreak`, `OnStreakBreak`. Notes: the hit and miss hooks for each instrument, `OnOverhit`, `OnSustainStart`, `OnSustainEnd`, `OnHopoTapStrummed`, `OnVocalPhraseHit` and `OnVocalPhraseMiss`. Stage Power: `OnStarPowerActivated`, `OnStarPowerDeactivated`, `OnStarPowerAvailable`, `OnStarPowerPhraseHit`, `OnStarPowerPhraseMiss`, `GetPhraseBonusUnits`, `CanStarPowerBeActivated`, `CanStarPowerManuallyDeactivate`. Health: the five health checks and amounts above, plus `OnHealthGain` and `OnHealthLoss`. Tour: `GetTourStarsMultiplier`, `GetGoalPercentageModificationAmount`. Two more virtuals belong to subclasses, not `Actor`: `BossMod.GetModifiers` returns no modifier by default, and the two description-template getters of `CrowdDesire` return null (both 0xA2FA40).

### How the engine calls them

The hit logic reaches actors through five helpers. Four were read, in their drums copies: `RunActorEvent` (0x3F577C0), `RunActorNoteEvent` (0x3F58270), `RunActorNoteStatFunction<int>` (0x15F8780) and `RunActorCheck` (0x3F56FE0). The fifth, `RunActorStatFunction<T>` (shared bodies 0x15F9FD0 and 0x15F95B0), was not read. All four read share these rules:

- **Outside a tour no actor ever runs.** Each helper returns at once, or leaves the value alone, when the config has no tour.
- **Actors are asked in a fixed order:** the tour's current boss mod, then every Inspiration in list order, then every Consumable, then every Crowd Desire.
- **Inactive items are skipped.** An Inspiration or Consumable whose `IsActive` flag is off is skipped. The boss mod and Crowd Desires are never tested for it.
- **A Crowd Desire never changes the result.** Its hook is called, but what it returns is thrown away. It can only act on the side, by counting something or raising an alert.

**Changes stack.** In the three helpers that change a value or a state, each actor gets the result of the one before it, so the second actor sees what the first did. `RunActorEvent` and `RunActorNoteEvent` build a snapshot and a changed copy, pass the copy through the actors, call the tour's `RemoveConsumed` (`ITour` slot 11), and write the final copy back with `EngineConfig.SetFromState`. `RunActorNoteEvent` also hands each hook the note. `RunActorNoteStatFunction<int>` passes one number through the actors and calls `RemoveConsumed`; it has no `SetFromState`, because only the number changes. What `RemoveConsumed` removes is **unverified**: the call shows no arguments.

**A yes-or-no question stops at the first "no".** `RunActorCheck(expected, ...)` asks the boss mod first and stores its answer without comparing it. Then it asks each active Inspiration: the first one whose answer differs from `expected` wins at once. Then each active Consumable: the first one that differs is consumed on the spot (`RemoveConsumed`), and its answer wins. Crowd Desires are asked last and ignored. If nothing differs, the last stored answer is returned. So a boss mod's "no" is lost whenever at least one active Inspiration or Consumable answers the expected way. `BaseHitLogic.ResetStreak` (0x3F56A50) asks this question before it breaks a streak; that the hook it asks is `CanBreakStreak` is **unverified**, because the decompile does not show the call inside the question.

**One more counter.** After a streak break is allowed, `ResetStreak` adds 1 to `EngineStats.StreaksOf500Broken` if the streak was 500 or more. The tour's `TotalStreaksOf500Broken` carries the same stat across songs; how the two are joined was not traced.

## 5. The events

**The engine tells the screen what happened through events.** The base class is `EngineEvents<TNote>`, and each instrument adds its own. Every event is an output: the client's controllers draw and play sounds from them, and nothing on the screen decides a score. The listeners below were found by listing every file in the decompiled code that subscribes to the event.

| Event (every instrument) | What the listener gets | Who listens |
|---|---|---|
| `OnNoteHit` | the note, the lanes hit, the grade, the note index | no listener found |
| `OnNoteMiss` | the note, the note index | the highway note controllers and the drums, guitar and gamepad controllers |
| `OnStreakBreak` | last streak, whether it was significant, whether a note caused it, whether it was soft | the same, plus `EngineStemMuter` |
| `OnSoloStart` | solo index | the highway, the HUD stats and the three controllers |
| `OnSoloEnd` | solo index, the solo's points | the same |
| `OnSoloNoteHit` | solo index | no listener found |
| `OnKaboom` | a maximum time | `HighwayEngineNoteController` |
| `OnNumberOfTheBeast` | nothing | the three controllers |
| `OnPerfectlyJudged` | nothing | `FiveFretController` |

Guitar and gamepad add sustain events (`OnSustainStart`, `OnSustainEnd` and an overhit event) and `OnFretChange`; guitar adds `OnStrum`. Drums (`DrumsEngineEvents`) add `OnPadHit`, `OnOverhit` and `OnFlamHit`, heard by `FourLaneDrumsEngineNoteController` and `FourLaneDrumsController`. Vocals (`VocalsEngineEvents`) have their own 15 events, from `OnSingingAccuracyChanged` to `OnStarPowerRequested`; `VocalsController` listens to all of them but `OnOversingingWithinPhrase`, which nothing hears.

## 6. The phrase records

There are two phrase records, both in `RebirthCommon.Engine.Phrases`. Vocals have their own (`PhraseScoreInformation`), outside this page.

**`PowerPhrase`** is a Stage Power phrase: a start time, an end time, a note total and a hit count. A hit count of −1 means the phrase is switched off (`IsActive`, 0x4C839A0, is true at 0 or more).

- `AddHit` (0x4C83910) adds 1 unless the phrase is off, and returns true when the count reaches the total. Adding past the total throws "Adding hits surpasses total note count".
- `Disable` (0x4C83990) sets the count to −1. `Reset` (0x4C839B0) sets it to 0 and switches the phrase on again.

So a phrase pays when its last note is hit with no miss before it, and a miss that switches it off holds until a reset. How Stage Power is earned and spent is in [section 1](README.md#1-star-power-stage-power) of the main page.

**`SoloPhrase`** keeps hits, misses, an overhit count, a score and its start and end times. The bonus per note is 100.

- `AddHit` (0x4C99510) adds a hit and sets the score to hits × 100. `AddMiss` (0x4C99590) adds misses. Either throws if hits plus misses would pass the total.
- `AddOverhit` (0x4C99600) adds to the overhit count but leaves the score at hits × 100.
- `GetPercentage` (0x4C99610) gives (hits − overhits) × 100 ÷ total, or 0 when that is negative. The main page says nothing in the game calls it; that was not re-checked here.
- `Reset` (0x4C99640) zeroes the counts and the score.

How solos pay is in [section 4](README.md#4-scoring) of the main page.

## 7. Chart counts and the tour's record

### `CampaignTrackData`: counts about the chart

**`CampaignTrackData` is a record of counts about the chart being played.** It is the config's `TrackData`, and crowd desires set their goals from it (section 9). Its fields are `BaseScore`, `TotalNotes`, `TotalChords`, five lane counts (green, red, yellow, blue, orange), `StrumNoteCount`, `HopoNoteCount`, `TapNoteCount`, `SustainCount`, `TotalStagePowerPhrases`, `StagePowerNoteCount`, `TotalSoloPhrases` and `SoloNoteCount`. It is built by `CreateFromGuitarTrack`, `CreateFromPadTrack`, `CreateFromDrumTrack`, or the client's `TourHelper.CreateCampaignTrackData` (0x4A2F270).

**For drums** (`CampaignTrackData.CreateFromDrumTrack`, 0x4C56860):

- `TotalNotes` counts lanes, not chords: each note adds the number of lanes it holds, kick included (`DrumTrack.CountForNote`, 0x4C9F000). A three-lane chord counts 3.
- Each note adds 1 to each colour it holds: snare to red, and yellow, blue and green whether pad or cymbal. A pad and a cymbal of the same colour in one note count 1. Kick is in no lane count.
- The Stage Power and solo counts, and `BaseScore`, are filled only when the track has both a phrase list and a solo list. Otherwise they stay 0. `BaseScore` is 50 per lane over the whole chart (`TrackExtensions.CalculateBaseScore`, 0x4C4C930), the same base score [section 4](README.md#4-scoring) of the main page uses for stars.
- `TotalChords`, the strum, HOPO and tap counts, `SustainCount` and the orange lane stay 0.

For guitar, `AddToGuitarLaneCounts` (0x4C566E0) counts the five fret bits into the five lane counts, and `AddToGuitarNoteTypeCounts` (0x4C56730) adds each note to the strum, HOPO or tap count. The rest of the guitar and gamepad builders were not read, so their other fields are **unverified**.

### `TourStats`: the tour's running record

**`TourStats` is what carries from one song of a tour to the next.** Its fields cover the shop (sizes, restock costs, purchases), the tour's place (venue, round, song index, size), running totals (score, notes missed, Stage Power activations, streaks of 500 broken, final and highest streak), currency, and the bonuses and debuffs that feed the engine. Its constructor (0x4C65A10) sets the crowd desire reward to 5 and the goal modifier to 100. The tour itself, its shop and its economy are on [the tour and modifiers page](tour-and-modifiers.md).

The engine reads only these: the streak step's debuff, the bonus multiplier, the final streak, and the Stage Power and health bar bonuses and debuffs (section 3), plus the health debuffs in section 8 and the crowd desire fields in section 9. At song end it writes back only the bonus multiplier.
