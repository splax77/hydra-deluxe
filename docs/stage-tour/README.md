# Stage Tour: how the game works

This page is the first step toward Stage Tour pathing in Hydra. It says how Stage Tour handles star power, its song files, drum activations, scoring and the hit window, as read from the game's own code. Nothing here comes from a manual, a forum or a guess.

Six more pages hold the detail behind this one:
- [engine.md](engine.md) covers the band, the update loop, health, the crowd and the result stats.
- [instruments.md](instruments.md) covers guitar, gamepad, vocals and drums in detail.
- [tour-and-modifiers.md](tour-and-modifiers.md) covers how a tour runs and every run modifier.
- [data-and-saves.md](data-and-saves.md) covers song data beyond section 2, the save file, XP, rewards and leaderboards.
- [gameplay-scene.md](gameplay-scene.md) covers the song player, input, calibration, settings, the highway and the venue.
- [online-and-menus.md](online-and-menus.md) covers the integrity check, logins, online bands, the menus and the command line.

## Where this comes from

The game build is the Steam install of 2026-12-11: Unity 6000.3.19f1, build guid `3057d8c1ee2945b4babebf224ec54b4d` (from `StageTour_Data/boot.config`), song package version 26101901.

Stage Tour is a Unity game compiled to native code (IL2CPP). Its code index is format version 39, which the released Il2CppDumper (v6.7.46) refuses. A fork with version 39 support (roytu/Il2CppDumper, commit 540425f, the open pull request Perfare/Il2CppDumper#903) recovered every class, field and method address. A Ghidra headless script then named every method and decompiled all 18,884 methods of the game's own namespaces (`RebirthCommon.*`, `RebirthClient.*`) to pseudo-C.

That work lives outside the repo, in `C:\Users\Patrick\Downloads\StageTour-decomp`. The dump is in `il2cppdumper\`, the pseudo-C in `decomp\`, and the Ghidra script in `ghidra\scripts\DecompTargets.java`. The scouts' full reports, with every citation, are in `findings\`.

Nine scouts read the code on 2026-12-11. Five each answered one question, and a fresh checker then tried to disprove each answer against the code. Four more settled the points the checkers disputed. The main session then confirmed the headline numbers and the rounding rule by reading the code and the machine-code bytes itself.

A second pass on 2026-12-11 sent three more scouts, each followed by a fresh checker. They covered exactly when Stage Power starts and ends on drums (the squeeze timing), drum rolls, and what Hydra's numbers can be checked against. The main session re-read the engine loop, the drain and release, the activation order and the high-score store itself. Their reports are in `findings\pass2.txt` in the work folder.

A fourth pass on 2026-12-11 looked for anything else that changes a drum score. Four scouts each took one angle: every writer of the score, what chart loading does to the notes, player options and game modes, and note matching. A fifth pass then read the solo bonus and Judgements mode in full. A fresh checker tried to disprove every finding against the code, and the main session re-read the meter cap, the kick rule, the disco-flip test, the Judgements formula and the drum Stage Power factory itself.

A further pass on 2026-12-13 read the decompile in 15 areas: the engine core, guitar, gamepad, vocals, drums, health and stats, run modifiers, the chart format, the gameplay client, progression, the campaign, settings and input, visuals and venues, network and platform, and menus. It ran in two waves. In each, a scout read one area and a second agent then tried to disprove every claim against the code. Their reports are the `pass5-*` and `pass6-*` files in `findings\`. The corrections they found are folded into this page, and their detail is on the six pages listed at the top.

Each claim below names its method and its RVA (the method's address inside `GameAssembly.dll`), so it can be found in the dump. A claim marked **inferred** follows from code that was read but was not itself read line by line. A claim marked **unknown** was not settled.

The game calls star power "Stage Power". Its code also calls the meter "Octane".

## 1. Star power (Stage Power)

**The meter counts in measures, not beats or seconds.** The code calls its unit a "measure tick", and one measure is always 4 × the chart's resolution, whatever the time signature (`TimeSig.GetMeasureResolution`, 0x4C4C550). Every Stage Tour chart has a resolution of 480, so one measure is 1,920 measure ticks. A full bar is 8 measures. It is shown as 100 units, so one unit is 0.08 of a measure (`StarPowerProvider..ctor`, 0x4CAFCD0; `BaseMeter.get_MaxTicks`, 0x4C9DF90).

Because the meter counts measures, odd time signatures change how many beats a bar lasts:

| Time signature | Quarter notes per measure | Full bar (8 measures) | One phrase (2 measures) |
|---|---|---|---|
| 4/4 | 4 | 32 quarter notes | 8 quarter notes |
| 3/4 | 3 | 24 | 6 |
| 6/8 | 3 | 24 | 6 |
| 7/8 | 3.5 | 28 | 7 |

The conversion is `TimeSig.GetQuarterTicksPerMeasure` (0x4C4C5F0): (4.0 / 2^denominatorExponent) × numerator × resolution. A time-signature change that lands mid-measure is rounded up to the next whole measure in this counting (`Chart.LoadSyncTrack_Compiled`, 0x4C39530). No chart has one: 21 of the 128 songs change time signature, 117 times in all, and every change lands on a measure boundary (a scan of the chart data on 2026-12-12). So in practice the meter counts the same measures as Clone Hero's.

**Earning meter.** A phrase is a chart span from a start time to an end time. A note belongs to it when start ≤ note time < end (`CommonTrackOps.IsInPhrase`, 0x17857D0). A phrase pays out only when every one of its notes is hit. One miss switches the phrase off for good (`PowerPhrase.AddHit` 0x4C83910, `Disable` 0x4C83990). A completed phrase adds 2 measures (25 units) to the meter, plus any bonus units from run modifiers (`StarPowerProvider.CompletePhraseHit`, 0x4CAC9D0).

What counts as "every note" differs by instrument:
- **Guitar and bass** count one per chord or single note (`GuitarTrack.Create`, 0x4CA5E50).
- **Drums** count one per lane, so a two-lane chord is two hits (`DrumTrack.Create`, 0x4C9F020). Each pad press credits one lane (`BaseHitLogic<DrumNoteGroup>.HitNote`, 0x3F53170).
- **Gamepad** counts one per lane, like drums. Loading adds each note's lane count to its phrase's total (`PadTrack.Create`, 0x4CAA740), and each lane press credits one lane (`BaseHitLogic<PadNoteGroup>.HitNote`, 0x3F88120).

A phrase also dies in two other ways:
- **Guitar overstrum.** It kills the active phrase of the next note (`BaseSustainHitLogic.Overstrum`, 0x3FD1E80).
- **Drum overhit.** A pad press that hits nothing kills the active phrase of the next unhit note (`DrumsHitLogic.Overhit`, 0x4CA2440). A press on a lane of an active drum roll is the exception (section 5).

**Whammy.** Whammying the sustain of a note in a still-live phrase fills the meter at 1 measure tick per measure tick held, which is 12.5 units per measure. Whammy counts as active for 250 ms after the bar last moved by at least 0.02 (`WhammyProvider.GetWhammyGain` 0x4C50F20, `IsWhammyActive` 0x4C51450). Whammy on any other sustain gives nothing. Whammy keeps filling the meter while Stage Power is deployed.

**Deploying.** The meter must hold at least half a bar (4 measures, 50 units), and Stage Power must not already be on (`StarPowerProvider.get_CanActivate`, 0x4CB04C0). The trigger depends on the instrument:
- **Guitar and bass:** the Stage Power button, or a tilt (`GuitarHitLogic.UpdateInputState`, 0x4C826E0). A tilt turns on at 0.8 and off below 0.6. A tilt change less than 750 ms after the last accepted one is ignored (`StarPowerProvider.SetTiltInputHeld`, 0x4CAE730). A press made before the meter reaches half a bar is kept, so holding the button deploys the moment the meter gets there (`StarPowerProvider.UpdateStarPower`, 0x4CAEE30).
- **Gamepad:** a Stage Power button that works like the guitar button (`GamepadHitLogic.UpdateInputState`, 0x4CA4A00). The pad has no tilt. While the toggle-bot switch is on, lane presses are ignored during Stage Power.
- **Drums:** no button. Hitting the activation note of a fill deploys (section 3).
- **Vocals:** the chart marks power windows. Inside one, singing for an unbroken 550 ms, or holding the button, makes a request. Any voiced pitch counts as singing. A request needs the meter at half a bar and Stage Power off. Stage Power then starts when the window ends (`VocalsHitLogic.UpdateHitLogic`, 0x4C7D530). The AutoStagePower modifier makes the request at once, and this vocal code is its only reader. Vocal Stage Power phrases exist only when the No Score modifier is off (`VocalsEngineTrack.Create`, 0x4C74EB0).

By default, pressing the button while Stage Power is on does nothing. Only a run modifier can allow an early stop (`BaseMeter.RunActorCheck`, 0x4C9D220; `Actor.CanStarPowerManuallyDeactivate` returns false).

**Draining.** While Stage Power is on, the meter loses one measure tick per measure tick played, so a full bar lasts 8 measures and half a bar lasts 4 (`StarPowerProvider.UpdateStarPower`, 0x4CAEE30). Completing a phrase while deployed still pays its 2 measures and pushes the end later (`UpdateStarPowerEnds`, 0x4CAE950). Stage Power ends when the meter drops below one tick. The meter is capped at its maximum, 100 units plus bonus units.

**The cap throws the excess away, during Stage Power too.** `StarPowerProvider.AddTicks` (0x4CAC5E0) adds the ticks, then cuts the meter back to full bar + full bar ÷ 100 × bonus units. With no modifiers that is 15,360 measure ticks (8 measures). The divisor is the double 100.0, read from the game's binary. The cut comes before `UpdateStarPowerEnds`, so during Stage Power the end moves later only by what fits: no more than 8 measures of Stage Power are ever left. A phrase finished with more than 6 measures left wastes part of its 2 measures, and outside Stage Power a 5th banked phrase adds nothing. Waste needs 4 or more phrases between two fills taken. No chart has more than 4 phrases between two fills, so only a path that skips fills can waste meter.

**What it does.** While deployed, the score multiplier is 2 × (streak multiplier + bonus tenths ÷ 10) + Stage Power bonus tenths ÷ 10 (`BaseHitLogic.UpdateMultiplier`, 0x3F5B050). With no run modifiers, the 1x to 4x streak multiplier becomes 2x to 8x. Notes hit during Stage Power also give three times as much crowd energy (health) (`HealthBar.GetHealthOnNoteHit`, 0x4C5E8F0).

### Exactly when Stage Power starts and ends on drums

This is what decides squeezes: whether one more note lands inside Stage Power when it is hit early or late inside the 70 ms drum window.

**Every press is judged at its own time.** The engine does not work frame by frame. Each pad press carries a microsecond time stamp, and the engine runs a full update at that exact time (`Engine<DrumNoteGroup>.UpdateInputs`, 0x1C491F0). Note misses and the end of Stage Power also get their own updates at their exact times (`BuildSubFrameUpdates`; `StarPowerProvider.GenerateSubFrameUpdates`, 0x4CAD980). So the frame rate changes nothing. One exception: a press stamped earlier than the engine's current time is moved up to the current time. That move is made inside `Engine<DrumNoteGroup>.UpdateInputs` (0x1C491F0) itself; `ClampInputTime` (0x1C470C0) is a separate method that makes the same move only in one case. A press stamped before the furthest time the engine has already updated to is dropped when it is queued, with the log "Input during rewind. Ignoring" (`Engine.QueueInput`, 0x1C47990).

**The order inside one update** is fixed (`Engine<DrumNoteGroup>.RunEngineLoop`, 0x1C483B0). The same order holds on guitar, gamepad and vocals, because all four `RunEngineLoop` bodies are identical:
1. The meter drains by the measure ticks played since the last update.
2. If Stage Power is on and the meter is below 1 tick, Stage Power ends (`StarPowerProvider.UpdateStarPower`, 0x4CAEE30).
3. Only then is the press matched to a note and scored.

So a press at the exact end time is already outside.

**The activation note itself is doubled.** When the press lands on the activation lane and the meter holds half a bar, the engine turns Stage Power on first. The multiplier doubles at once, and only then is that press scored (`DrumsHitLogic.HitNote` 0x4CA1CB0 calls `ActivateStarPower` before `BaseHitLogic.HitNote` 0x3F53170). Clone Hero does the same.

**Stage Power starts at the press, not at the note's charted time.** A late activation press moves the whole Stage Power window later by the same amount, and an early one moves it earlier.

**Chords are split by press order.** A drum chord is several presses, one per lane, each scored at the multiplier of its own moment. On an activation chord, only the lanes hit after the activation lane are doubled. On a chord at the end of Stage Power, lanes hit before the end are doubled and lanes hit after are not.

**The end is a whole measure tick.** The end tick is the activation press's measure tick plus the meter at that moment. A press is inside while its own measure tick is below the end tick. The press time is turned into a measure tick by rounding to the nearest tick, halves to even (`Tempo.MicrosecondsToQuarterTickOffset`, 0x4C4C090). So the cut-off falls half a tick before the end's exact time. That is about 0.43 ms at 146 BPM.

**What is never used is the note's charted time.** A note charted before the end but hit after it is not doubled. A note charted after the end but hit before it is doubled.

**Worked example** (12 Stones, "Golden Child", Expert drums, 410,959 µs per quarter note, about 146 BPM):
- Two Stage Power phrases come before the fill, so a player who hit them all has 2 × 3,840 = 7,680 ticks, exactly half a bar.
- The fill's activation note is the chord at 34,520,556 µs, which is measure tick 40,320.
- Hit on time, Stage Power ends at tick 40,320 + 7,680 = 48,000, which is 41,095,900 µs. That is also the charted time of the next chord.
- A press on that chord at 41,095,471 µs or earlier (up to 70 ms early) is doubled.
- A press from 41,095,472 µs on is not doubled, and that includes a press exactly on time.
- If the activation chord is hit 40 ms late instead, the end moves 40 ms later, and the on-time press is doubled.

The checker recomputed these numbers with the game's rounding.

**Meter gained during Stage Power.** A phrase completes on the press that hits its last lane, at that press's time. Its 2 measures (3,840 ticks) are added at once and the end moves later at once (`StarPowerProvider.CompletePhraseHit` 0x4CAC9D0, `UpdateStarPowerEnds` 0x4CAE950). This happens after that press is scored. So a note never gets the Stage Power its own phrase just paid for. Drums get nothing else: they have no whammy and no sustains (`DrumFactory.CreateStarPowerProvider`, 0x4C9EA10).

**Flams.** A flam is a single-pad note (a kick may sit beside it) with the Expert flam flag. The first press on its pad is an ordinary hit. A second press on the same pad is a flam hit: it scores nothing, changes no streak, phrase or solo count, does not activate and is not an overhit (`DrumsHitLogic.HitNote`, the flam branch). Leaving out the second press costs nothing: when the window passes with only the flam left, `MissNote` clears it with no miss and no streak break. One catch: until the flam is pressed or its window closes, the next press on that pad goes to the flam. 64 flam notes in 4 charts have another note on the same pad less than 140 ms later, where an early press for that note can be taken by the flam.

**Tempo changes.** The end is fixed in measure ticks. A tempo change during Stage Power moves the end's time, not its tick (**inferred**: `UpdateStarPowerEnds` holds the end as a measure tick and reads no tempo; the per-frame code that compares that tick with the song position was not traced). Time signatures other than 4/4 can shift the end by a tick or two when it is rounded through quarter ticks (`UpdateStarPowerEnds`). No worked example was done.

**End of song.** No end-of-song code touches Stage Power, and no Stage Power value is written to a tour field (`EngineConfig.EndSong` writes the bonus multiplier into `TourStats.BonusMultiplierRangeTenths` and removes the Inspirations whose `IsCloned` flag is set; `Engine.EndSong`, 0x1C473C0, calls only these two; `BaseHitLogic.EndSong` touches only tour stats, Inspirations, consumables and crowd desires; reread 2026-12-12). So the meter does not carry over to the next song, and an active deployment just stops with the song (**inferred**: `EngineConfig.EndSong` 0x4C675E0, `BaseHitLogic.EndSong` 0x3F51AC0).

## 2. Song data, charts and audio

### Where everything is

All 128 songs, including the tutorials and the calibration track, live in one 3 GB file, `StageTour_Data/StreamingAssets/songs.pac`. The `.bank` files beside it hold sound effects, not songs.

The package holds three things:
- an encrypted manifest (song metadata as JSON);
- a plain index of every song;
- two encrypted blobs per song, one for the chart and one for the audio.

The layout comes from `SongManager.LoadRoutine.LoadBuiltInPackageStream` (0x4AB84B0) and its lambda (0x4AE4C90). Every integer is little-endian:

| Offset | Size | Holds |
|---|---|---|
| 0 | 4 | magic `STpc` (0x63705453) |
| 4 | 4 | version 26101901 |
| 8 | 16 | MD5 of the key asset that decrypts the manifest |
| 24 | 16 | manifest salt |
| 40 | 4 | manifest length N |
| 44 | N | encrypted manifest |
| 44+N | 4 | song count (128; the game refuses 201 or more) |
| then | per song | id (7-bit length, then UTF-8), 16-byte key-asset MD5, chart (16-byte salt, int64 position, int32 length), audio (same three fields) |

Every chart and audio blob starts on a 4,096-byte boundary, and every encrypted length is a multiple of 16.

### Decryption

The cipher sits in the native plugin `StageTour_Data/Plugins/x86_64/AssetLoading.dll`. That DLL is protected by Themida, a commercial code protector, so the cipher itself was not recovered. It does not need to be. The DLL's 8 exported functions can be called from outside the game, with the same arguments the game passes (`RebirthClient.Common.Song.AssetLoading`, 0x4AB4AC0 to 0x4AB4F40). This was done on 2026-12-11 for the manifest, all 128 charts, and the start of two songs' audio.

Each blob also needs a key file. The game ships 64 small "text assets" under `Resources/TestFolder`, which are really PNG images with scrambled names. It hashes each one with MD5. Then it picks the asset whose MD5 matches the hash stored for the blob (`SongManager.LoadRoutine.<Begin>d__9.MoveNext`, 0x4ADEDE0).

The assets sit in `StageTour_Data/resources.assets` as name length, name, padding to 4 bytes, data length, data. Their names are listed in `globalgamemanagers` as `testfolder/<name>`. Some names contain a space, a hyphen or a bracket. All 64 extract, and their MD5s cover the manifest and all 128 songs. The 128 songs use 48 distinct assets.

The call for each part:

| Part | Call | Arguments that matter |
|---|---|---|
| Manifest | `Decrypt` (in place) | salt at offset 24; iv = MD5(ASCII "songs_manifest26101901"); xor mask = null; the key asset; magic 0x63705453; version 26101901 |
| Chart | `DecryptFresh` on the handle from `OpenPackageFile(path)` | the chart's position, length and salt; iv = xor mask = MD5(ASCII id + "26101901"); the song's key asset |
| Audio | `InitReencryptionStream`, then `ReadReencryption` | the audio's position, length and salt; iv = the same id hash; the song's key asset; the song id as the string key |

The game carries SHA-256 values for 26 plugin DLLs, `AssetLoading.dll` among them (`FileIntegrityHashes`). In this build the check is never run: the start-up routine only reports success (`FileIntegrityCheckRoutine.<Begin>d__4.MoveNext`, 0x498E6F0), and nothing in the decompile calls `VerifyAll` (0x4979780). A byte scan of the game for another caller was not done. A tool should still load the user's own unmodified copy and never patch it.

### The chart

A decrypted chart blob is a song file, magic `STSG`, version 26071401 (`SongFile.ReadHeader`, 0x4C48CA0). After the 8-byte header come three (int64 position, int64 length) sections: album art (a PNG), chart data, and lip sync.

The chart data is a compiled chart, magic `STct`, version 26110701 (`Chart.LoadCompiled`, 0x4C385A0). Its header is an int32 resolution (480 in every song) and an int64 song end in microseconds. Then come ten tracks in a fixed order. Each track is magic `STtk`, an int32 byte length, then its bytes. A length of 0 means the track is empty:

1. Sync: tempos and time signatures (must not be empty).
2. Beat lines.
3. Sections.
4. Venue.
5. Guitar.
6. Bass/rhythm.
7. Drums.
8. Vocals.
9. Four-lane gamepad.
10. Five-lane gamepad.

Note and phrase times are microseconds, stored as differences from the previous event in unsigned LEB128, the common 7-bits-per-byte variable-length integer (`CompiledReader.Read7BitEncodedInt`, 0x4C575E0). The sync track is the exception: its tempo and time-signature positions are ticks at the chart's resolution, and each tempo's value is microseconds per quarter note. "Gaslighter" has tempo entries at ticks 0, 1,920, 5,760 and 7,680, and signature changes at 92,160 (48 measures of 4/4) and 93,120 (one 2/4 measure later). This was read from the chart data on 2026-12-12; the loader's code was not reread for it. Note ticks are worked out at load time from the tempo map. Tick to time truncates toward zero (`Tempo.QuarterTickOffsetToMicroseconds`, 0x4C4C190). Time to tick rounds half to even (`Tempo.MicrosecondsToQuarterTickOffset`, 0x4C4C090). Its rounding routine (RVA 0x2D60, not in the decompile) was read from the machine code on 2026-12-12: it splits off the fraction, compares it with 0.5 (the double at RVA 0x6104D18), and on an exact half keeps the whole part when it is even and adds 1.0 when it is odd; negative values mirror this. Any other fraction goes to the nearest whole number. This is the reverse of Clone Hero, whose charts store ticks.

Every instrument track stores four difficulties in the order Easy, Medium, Hard, Expert. Beginner plays the Easy notes and Expert+ plays the Expert notes; Expert+ differs only in which kicks are kept (`InstrumentTrack.get_Item`, 0x24B8940).

**Sections** (`Chart.LoadSectionsTrack_Compiled`, 0x4C393C0) are an int32 count, then for each section a start (measured from the previous section's start) and a name. A name is its length in bytes, in the same 7-bits-per-byte form, then that many bytes of UTF-8 (`CompiledReader.ReadString`). Every chart has them: 1,611 sections in the 128 charts, with names like `Intro`, `Verse 1A` and `Chorus 2B` (a count on 2026-12-16 from the decrypted charts, with no bytes left over in that track). Hydra reads them into the same list as Clone Hero's practice sections, which the Preview shows.

**Guitar and bass** (`FiveFretTrack.LoadFromDat`, 0x4C3B130) start with four phrase lists: Stage Power phrases, solos, and two face-off lists. Each list is an int32 count, then for each phrase a start (measured from the previous phrase's end) and a length. Two small event lists follow: the fret-position list (a time gap and a byte per entry, 0 to 11 in the real charts) and the active-instrument list (a time gap and a `SongStem` per entry). Then come the four difficulties. Both face-off lists are empty in every chart.

Each note event is a time difference, one flags byte, and a sustain length. The flags byte packs two fields:
- **Low 6 bits:** the lanes. Open is 1, then green 2, red 4, yellow 8, blue 16 and orange 32.
- **Top 2 bits:** the style. 0 is strum, 1 is HOPO, 2 is tap.

So HOPOs and taps are written in the chart, not worked out from note spacing as in Clone Hero. Events at the same time merge into one chord, and the last event's style wins. In the file, a sustain entry belongs to an event and covers all that event's lanes. In play, each lane of it becomes its own sustain (`BaseSustainHitLogic.StartSustain`, 0x3FD7B30).

**Drums** (`FourLaneDrumTrack.LoadFromDat`, 0x4C5AE10) start with eight phrase lists, in order:
1. Stage Power phrases.
2. Solos.
3. Single-lane rolls.
4. Double-lane rolls.
5. Activations (fills).
6. Disco flips.
7. Face-off, first list.
8. Face-off, second list.

Three animation lists follow, then four difficulties. Each note is a time difference, a lanes byte and a dynamics byte. The lanes byte holds kick 1, snare 2, the yellow, blue and green pads 4, 8 and 16, and the yellow, blue and green cymbals 32, 64 and 128. The dynamics byte holds an accent bit and a ghost bit per colour. A last list sets flags on Expert notes: kick only on Expert+, kick only off Expert+, and flam.

**What loading does to the drum notes** (`DrumTrack.Create`, 0x4C9F020), in this order:
1. **Kicks.** Expert and Expert+ read the same Expert notes. A kick flagged "Expert+ only" is removed on Expert. A kick flagged "not on Expert+" would be removed on Expert+, but no chart uses that flag. A note left with no lanes is dropped. Easy to Hard have no flags and keep every kick. 35 of the 128 charts have Expert+ kicks: Expert loses 3,413 kicks in them, and 2,770 notes disappear because the kick was their only lane. The most is 776, in `shadowstrike_thefieryseasandicywinds`. So Expert and Expert+ have different base scores, star thresholds and phrase hit totals.
2. **Disco flips** (section 3).
3. **Four-lane folding.** In four-lane drums each cymbal is folded onto its pad: lanes = (lanes & 0x1F) | ((lanes >> 3) & 0xFC). A pad and the same colour's cymbal at the same time become one lane, worth one press less. Phrase and solo hit totals are counted before the fold, so a phrase holding such a chord could never pay out in four-lane drums. In the whole library this happens once: `zztop_sharpdressedman`, Hard, at 225,926,685 µs, outside any phrase or solo. Expert and Expert+ have none.
4. **Flams and the activation lane** are then worked out from the final lanes.

The flags list reaches only the Expert notes, so flams exist only on Expert and Expert+: 1,186 flam notes in 77 charts. Beginner is exactly the Easy notes, with no other filter (`InstrumentTrack.get_Item`, 0x24B8940). No chart has two drum notes at the same time, a note with no lanes, or a note before time 0, so loading never merges or drops notes for those reasons.

**What ends the song.** The game ends a run when the song player's time reaches the audio's length plus a fixed offset (`GameplayManager` 0x4BB4A60 sets the end time; `GameplayManager.Update` 0x4BC1A10 calls `FinishSong`). The time it compares is `SongPlayer.SongTime`, which is the input time plus the audio calibration (including the measured audio latency). It is not the input time the engine is fed. The offset is 2 seconds: the static field `END_DELAY` is set to `Microseconds.FromSeconds` of the double 2.0 at RVA 0x6105E80 (`GameplayManager` static constructor). The audio's length is the `SongAudio.Length` field in seconds times 1,000,000 (`SongPlayer.get_SongLength`), and `SetSongSpeed` works the end time out again when the song speed changes. `SongAudio.Length` is the manifest's `Song.SongLength` (milliseconds) divided by 1,000.0 (`BankSongAudio.Load` 0x4A0F1A0, `SongAudio..ctor` 0x4A1DE00). So the end of a run does not use the chart header's end time. Other code still reads that header time (`Chart.GetEndTime`, 0x4C37F90): the performance server's start-up and the vocal and drummer visuals. That matters for one chart: `sylosis_thenewflesh` has 261 Expert notes after its header end of 175,480,857 µs. They are all playable, because its manifest song length is 246,153 ms and its last note is at 242,500,021 µs.

**Gamepad** tracks (`GamePadTrack.LoadFromDat`, 0x4C5C400) hold two phrase lists, then four difficulties of time difference, lanes byte and sustain length.

**Vocals** (`VocalsTrack.LoadLeadFromDat`, 0x4C4FDE0, read on 2026-12-13). The file holds the lead part only. Every list's running time starts again at 0. The reads, in order:
1. **Phrases.** An int32 count, then for each phrase a start (measured from the previous phrase's end), a length and a type byte (`LoadVocalPhraseList`, 0x4C50440). The type is `VocalPhraseType`: 0 is a plain phrase, 1 a Stage Power phrase, 2 percussion. The engine does not use this type to decide which phrase pays Stage Power. It marks a phrase from its last note's overdrive index, set in `VocalsEngineTrack.Create` (0x4C74EB0). Which chart list feeds that index was not traced.
2. **A second phrase list,** in the same layout. A track with one part reads it here; a track with more parts reads harmony lines instead. It is empty in every chart.
3. **Range shifts:** a list of (start, length) pairs. Empty in every chart.
4. **Lyric shifts:** a list of single times. Empty in every chart.
5. **Power windows:** (start, length) pairs. These are the windows section 1 says a singer deploys Stage Power in.
6. **Power phrases:** (start, length) pairs.
7. **Tuning:** an int32 in cents (`TuningInMidiCents`). It is 0 except in 2 songs, which are −50.
8. **Lyrics:** an int32 count, then for each lyric a time and a string (a 7-bit length, then UTF-8).
9. **The note line:** an int32 count, then for each point a time and one byte. The low 7 bits are the pitch, and bit 7 set means the voice is on (`VocalSplinePoint.get_Pitch` masks 0x7F; `get_State` returns `Off`, value 1, when bit 7 is clear).
10. **Two percussion lists** (playable, then sound only): single times. Empty in every chart.
11. **Key signatures:** an int32 count, then for each entry two int64s and a byte (`KeySignatureChange`). Every chart has one entry. The two int64s are a start and an end time in microseconds (`KeySignatureChange..ctor`, 0x4C3D360).

The pitch is a MIDI note number. `SpecialPitches` (static constructor, 0x4C49E00) sets 0 as `Talkie` (spoken, unpitched), 1 as `Clappie`, and the sung range as 36 to 84.

The game never pairs a lyric with a note for scoring. It puts each lyric into the phrase whose end is not before the lyric's time (`VocalsEngineTrack.AssemblePhrases`, 0x4C76410), and it builds notes from consecutive points of the note line (`VocalsEngineTrack.Create`, 0x4C74EB0). The pairing below comes from the data. Each lyric owns exactly two points of the note line, in order. The first sits at the lyric's time with the voice on. The second is on when the next lyric is the empty string, and off otherwise. An empty lyric is a slide: the voice glides from the held point to the empty lyric's own pitch. So a sung note is one lyric plus the empty lyrics after it, and it ends at the next off point. A lyric ending in `-` or `=` joins the next syllable (`AddLyric`, 0x4C71AE0, sets a flag when the last character is one of the two). An `_` stands where an apostrophe would (`don_t`). The game's text clean-up (`VocalsEngineTrack.ReinterpretSpecialCharacters`, 0x4C759C0) deletes `^` and turns `§` into the Undertie sprite tag. That `_` becomes an apostrophe and `=` a hyphen there is **unverified**: the pseudo-C does not name the characters at those two call sites.

The Unpitched Only modifier turns every vocal note that is not percussion into a talkie, a spoken note with no pitch (`VocalsEngineTrack.Create`, 0x4C74EB0, reads `NoteModifier.UnPitchedOnly`, 65,536).

This layout reads all 128 charts to their last byte: the 95 listed songs all have vocals, and the 33 hidden entries have an empty vocals track. The hidden entries are the 32 tutorial songs and the calibration track. The parser is `tools\vocals_check.py` in the work folder. The rule that pairs lyrics with the note line held in all 95 songs when they were converted to Clone Hero charts.

The **venue** and **lip sync** loaders have been read (`VenueTrack.LoadFromDat` 0x4C4E250, `LipSyncData.LoadCompiled` 0x4C3D7A0). Their layouts are on [data-and-saves.md](data-and-saves.md). They are the layouts the loaders expect and were not checked against chart bytes.

This layout was checked on real data on 2026-12-11. All 128 decrypted charts parse with it, with no errors and no bytes left over in any track. The parser is `tools\stdecrypt\ChartCheck.cs` in the work folder. Drums are charted in all 128 songs, guitar in 115, bass/rhythm in 116, vocals in 95 and the four-lane gamepad in 98. 96 songs have drum fills and 50 have guitar solos.

### The audio

A song's decrypted audio stream is one FSB5 file, FMOD's sound bank format, with no further encryption. The game hands it to FMOD through its own file callbacks (`BankSongAudio.LoadBankStemCallback`, 0x4A0DCF0). Its header gives format 15, which is Ogg Vorbis. It holds one named stream per stem; the full song checked has bass, count-in, drums, guitar, song and vocals. The game maps those names to stems, including keys, rhythm and crowd where a song has them (`SongStemExtensions.FileNameToStem`, 0x4C63990). Ordinary FSB5 tools such as vgmstream can decode the streams.

### Metadata

The decrypted manifest is JSON (`SongContainer.LoadManifest`, 0x4C40BA0). Its `Songs` object is keyed by song id. Each song has `Song` (name, artist, album, year, length in milliseconds and more), `Chart`, `Difficulty` and `Credits` sections. `Credits` is optional to the loader, though every shipped song has one. Beside `Songs`, the manifest has two more top-level keys: `Source` and `Genres`.

### Reading the files: the tools

These tools sit in the work folder, `C:\Users\Patrick\Downloads\StageTour-decomp\tools\`:
- **`extract_keys.ps1`** pulls the 64 key assets out of `resources.assets` and prints each MD5.
- **`stdecrypt`** (.NET 8, x64) calls `AssetLoading.dll`. Its `list` command reads the index; `manifest` writes the JSON; `chart <id|all>` writes each song file; `audio <id> [bytes]` writes the start of the FSB5 stream; and `parse` checks every chart. Its `export <folder> <setup header> [id]` command writes each listed song as a Clone Hero song folder: a `notes.mid` with drums, guitar, bass and vocals, a `song.ini` from the manifest, the album art, and one `.ogg` per stem. The `.ogg` files are the bank's own Vorbis packets, rebuilt the way Hydra's `fsb5_stream_ogg_vorbis` does it, with the setup header from `third_party\vgmstream`.
- **`flipcount.ps1`** (PowerShell, no build) reads the decrypted charts and counts, for Expert, the snare, yellow-pad and yellow-cymbal notes inside and outside each chart's disco-flip spans.
- **`vocals_check.py`** (Python, standard library only) reads the vocals track of every decrypted chart to its last byte.

`AssetLoading.dll` must sit beside `stdecrypt.exe`, and it only runs on Windows x64. Decrypted files go to `decrypted\`. They are licensed music and charts: they stay out of the repo and are never shared.

## 3. Activations (drum fills)

**Fills come only from the chart.** The engine never makes them up. Each drum track holds a list of (start, end) times, one per fill (`FourLaneDrumTrack.LoadFromDat`, 0x4C5AE10). Stage Tour has no fill generator, unlike Clone Hero 1.1.

**The activation note.** When a song loads, the engine walks the notes of the chosen difficulty (`DrumTrack.Create`, 0x4C9F020). It looks for notes inside each fill, from the start up to and including the end (`DrumTrack.IsInActivation`, 0x4CA0C20). The last note in the fill that has any non-kick lane becomes the activation note. A kick-only note never carries it. The activation sits on that note's highest lane, in the order green cymbal, blue cymbal, yellow cymbal, green pad, blue pad, yellow pad, snare. In four-lane (non-pro) drums, cymbals are folded onto pads first, so the activation lane is a pad. The fill's end time is then moved to that note's time.

Each difficulty finds its own activation note, so a lower difficulty can land a fill on a different note. If no usable note falls inside a fill, that difficulty has no activation for it.

**What it takes to activate.** Hitting the activation lane deploys Stage Power when the meter holds at least half a bar and Stage Power is not already on. There is no rule about time since the meter filled or since the last activation. The window is the normal drum window, and no run modifier can veto it (`DrumsHitLogic.HitNote`, 0x4CA1CB0). The meter check runs before that same note's own phrase credit. So if the activation note also completes a phrase, that phrase's 25 units do not count toward this activation. A phrase completed one note earlier does count. No chart reaches this case: on every difficulty no activation note is the last note of a Stage Power phrase (a scan of the chart data on 2026-12-12; on Expert only 8 of the 1,330 activation notes sit inside a phrase at all).

**No fill deadline.** Stage Tour has nothing like Clone Hero's fill spawn deadline. No code compares a fill with the time the meter reached half a bar, the fill's start or the last activation. The only test is the live one above, made at the press. A third pass on 2026-12-11 searched every reader and writer of the note's activation mark: the load step, `DrumsHitLogic.HitNote`, `DrumsHitLogic.MissNote` and two highway drawing functions.

**What the player sees.** The highway draws a fill's lane bar and the special activation gem only while Stage Power is off and the meter holds half a bar (`StarPowerProvider.get_CanActivate` 0x4CB04C0, read by `ActivationEngineVisualController.HighwayUpdate` 0x4A9B630 and `FourLaneDrumsEngineNoteController.UpdateRenderedNotes` 0x4A9EDE0). The HUD's drum controller calls the same test (`HudEngineStatsController<DrumNoteGroup>`) for its "ready" message. So a fill appears the moment the meter gets there, even partway through the fill. Both drawing functions call `get_CanActivate` every frame, so the bar and the gem also vanish the moment Stage Power starts (reread 2026-12-12).

**Skipping a fill.** If the activation note passes unhit while Stage Power could deploy, the engine hits the activation lane for the player without deploying (`DrumsHitLogic.MissNote`, 0x4CA2310). The free hit happens at the moment the note counts as missed (70 ms + 1 µs after its time), and only while Stage Power is off. When the meter is not ready, the activation note is an ordinary note.

How the free hit works, read this pass and traced to the machine code on 2026-12-12 (the call site at 0x184CA23A0 loads the note's activation byte, clears it, and passes it as the lane mask): `MissNote` copies the note's activation lane, clears the note's activation mark, then calls `DrumsHitLogic.HitNote` (vtable slot 27, through the thunk at 0x5690) with that one lane, at the engine's current time. So it is an ordinary one-lane press: the streak rises by 1, it scores 50 × the multiplier, and it counts toward the phrase and the solo. It is graded Okay, or Perfect inside a drum roll. It cannot deploy, because the mark was cleared first. It covers only the activation lane: if other lanes of the activation chord are still unhit, the same `MissNote` call then misses them and breaks the streak. On Expert, 342 of the 1,330 activation notes are chords with two or more non-kick lanes, so a player skipping one of those still hits the other lanes.

It happens only in the normal game mode (`EngineConfig.GameMode` 0) and outside Practice. In Judgements mode and in Practice, drums have no Stage Power at all (`DrumFactory.CreateStarPowerProvider` 0x4C9EA10 returns null when the game type is Practice or the mode is Judgements), so there is no fill and no free hit.

**Disco flips.** A disco flip is a span of the chart where snare and yellow swap. Loading rewrites every note inside one (start ≤ time < end): a snare with no yellow becomes a yellow cymbal; a yellow with no snare becomes a snare; a note with both turns its yellow pad into a yellow cymbal and keeps the snare. The flip runs only when the track's `Legacy` flag equals "the instrument is Pro Drums". No code writes `Legacy`, so it is always false and flips apply only in four-lane drums (no writer was found in the code; see "Still open"). That is the reverse of Clone Hero, where a flip runs only in Pro Drums, and the chart data shows why. Rock Band charts write a disco section already swapped for four-pad players, so Pro Drums must flip it back. Stage Tour charts write it as the real kit is played: inside the flip spans of the 16 charts that have them, Expert holds 6,808 notes on the yellow cymbal (the hi-hat stream), 1,296 on the snare and 14 on the yellow pad (a count on 2026-12-12 with `tools\flipcount.ps1` in the work folder). So Pro Drums needs no flip, and four-lane drums flip to give the four-pad player the swapped layout. A flip in Pro Drums would put the hi-hat stream on the snare. The flip runs before the activation lane is chosen. It never changes a lane count in any chart, but in four-lane drums it moves the activation lane of the same note on 16 Expert fills in 4 charts (`blackeyedpeas_pumpit` 8, `duranduran_rio` 6, `culturewars_bittersweet` 1, `kardi_notbutdisco` 1). 16 of the 128 charts have flips.

**Other instruments** have no chart fills. Guitar, bass and gamepad deploy by button or tilt, and vocals use their power windows (section 1).

**Run modifiers that change this:**
- **Instant Gratification** and **Driving Automatic** deploy for the player the moment the meter allows it.
- **Plan Ahead** allows only three deploy checks on the button, tilt and vocal routes (see the actor check below).
- **Killswitch** allows a button stop of Stage Power three times.
- **Brain Drain** and **Xtra Xtra** switch off every Stage Power phrase of the player, on any instrument. Their shared `OnSongStart` (0x4CB35D0) disables every phrase of the player's `StarPowerProvider` and does not test the instrument, and on guitar and bass `GuitarTrack.Create` (0x4CA5E50) installs an empty phrase list for the same two flags. Xtra Xtra also pays 1 meter unit for every note hit (0x4CB47A0).
- **Kaboom** and **Forward Thinking** can empty the meter and end Stage Power (`StarPowerProvider.MarkAsReadyToEmpty` 0x4CADA80, `EmptyMeter` 0x4CAD6C0).
- The actor check in `UpdateStarPower` (0x4CAEE30) runs only when the activation input is new and the button or tilt is held. Only Killswitch answers its stop question (`InspireKillswitch.CanStarPowerManuallyDeactivate`, 0x4CBF600), and only Plan Ahead answers its deploy question (`BossPlanAhead.CanStarPowerBeActivated`, 0x4CB3BA0). Plan Ahead's count starts again each song (0x4CB3BB0). Instant Gratification's deploy (0x4CBF010) also runs the check, so with both held it uses up Plan Ahead's count too. Driving Automatic deploys without the check. That the drum activation note bypasses Plan Ahead is **unverified**.
- **AutoStagePower** does nothing on drums: the vocal hit logic is its only reader (`VocalsHitLogic.UpdateHitLogic`, 0x4C7D530), and the drum menu does not offer it (section 6, "No Kicks").

## 4. Scoring

**Notes.** Defaults come from `EngineConfig..ctor` (0x4C678F0). Each gem is worth 50 points, and the score of a hit is truncate(points × multiplier). How the points are counted depends on the instrument:
- **Guitar and bass:** an open note is one gem, and a three-note chord is 150 points (`GuitarHitLogic.GetScoreForNote`, 0x4C7FA60).
- **Drums:** score per pad press, 50 each (`DrumsHitLogic.GetScoreForNote`, 0x4CA1780).
- **Gamepad:** score per lane press, 50 each, like drums. `GamepadHitLogic.GetScoreForNote` (0x4CA37E0) has no lane-count factor, but each press carries one lane: `GamepadHitLogic.UpdateHitLogic` (0x4CA4640) calls `HitNote` with a one-lane mask built from the pressed lane. So a chord pays 50 per lane.

HOPO, tap, cymbal, accent and ghost notes are worth no extra. On drums, accent and ghost change nothing else either: no `DrumsHitLogic` method reads the dynamics, so they change no health, grade, streak or phrase credit. The timing grade (Perfect to Okay) does not change the points either, except under the Noteworthy run modifier (see the table below).

**Nothing else adds to the score.** A player's score is `EngineStats.CommittedScore` (+0x10) plus `PendingScore` (+0x14), both int32 (`EngineStats.get_Score`, 0x4C69130). On drums only two methods add to it: the per-press hit through `BaseHitLogic<DrumNoteGroup>.AddPremultipliedScore` (0x3F51000), and the solo payout `FinishSolo` (0x3F51CA0). The others that write it only restore a saved copy or reset Practice. There is no end-of-song, full-combo, accuracy or star bonus, and nothing scales the score by song speed or difficulty. In a band, the band score is the plain sum of the players' scores (`Band.Update`, 0x4C54750), with no unison bonus, band multiplier or shared Stage Power. Band health and stars are averages over the players.

**Streak and multiplier.** The multiplier is 1 + streak ÷ 10 (integer division), capped at 4 (`BaseHitLogic.UpdateMultiplier`, 0x3F5B050). So it is 1x for streaks 0–9, 2x for 10–19, 3x for 20–29 and 4x from 30. The streak rises before the note is scored, so the 10th note already pays 2x. On guitar and bass each note or chord adds 1 to the streak. On drums and gamepad each lane press adds 1, so a two-lane chord adds 2 (`BaseHitLogic.IncreaseStreak`, 0x3F53F60; for the pad, `GamepadHitLogic.GetStreakForNoteHit`, 0x4CA3AE0, returns 1 per press). Bass uses the same numbers as guitar; there is no 6x bass multiplier.

The streak breaks on a miss, a guitar overstrum, a drum overhit or a gamepad overhit. On the gamepad, a lane press that hits nothing goes to the shared overstrum code (`BaseSustainHitLogic<PadNoteGroup>.Overstrum`, 0x3FD2760, called from `GamepadHitLogic.UpdateHitLogic`, 0x4CA4640). Overstrums and overhits before the first note or after the last are ignored. So is a drum press on a lane of an active drum roll (section 5). In a tour the streak carries over from one song to the next (`TourStats.FinalStreak`).

**Sustains.** A sustain pays 25 points per quarter note held, for each lane. So a three-note chord sustain pays 75 per quarter note at 1x (`BaseSustainHitLogic.StartSustain`, 0x3FD7B30). Each stretch is paid at the multiplier in force while it was held, so turning Stage Power on mid-sustain raises the rate from then on (`RebaseSustains`, 0x3FD4350). The points are banked when the sustain ends or is dropped, and the total is rounded up (`CalculateSustainTotalScore`, 0x3FC98A0).

Three timing rules apply to sustains (`UpdateSustains` 0x3FDC520, `IsPastBurstPoint` 0x3FCFDE0):
- **Burst.** Once the player holds within a sixteenth note (resolution ÷ 4 ticks) of the end, the rest of the sustain is paid at once and letting go costs nothing.
- **Drop leniency.** A released sustain gets 20 ms of grace before it counts as dropped.
- **Early drop.** Dropping early keeps the points held so far.

Whammy does not change sustain points.

**Solos.** Each hit in a solo adds 100 points, paid once at the end, with no multiplier (`SoloPhrase.AddHit` 0x4C99510; `BaseHitLogic.FinishSolo`, 0x3F51CA0 for drums and 0x3F82E30 for guitar). Solo points are left out of the star count. The gamepad uses the same solo code (`SoloPhrase.AddHit`, and `FinishSolo` at 0x3F83110), so a pad solo also pays flat, once per lane press that hits a solo note. On drums, read in full this pass:
- **Which notes.** The solo spans come from the chart (the drum track's second phrase list). A note is in a solo when start ≤ note time < end (`CommonTrackOps.IsInPhrase<SoloPhrase>`, 0x17858E0).
- **What pays.** Every lane press that hits a note in the solo adds 100, kicks included, so a chord pays once per lane. A flam's second press adds nothing. The free hit on a skipped fill would count as a press, but no fill overlaps a solo in any chart.
- **What does not cost.** A miss only adds to the solo's miss count (`SoloPhrase.AddMiss`, 0x4C99590), so a missed lane just doesn't earn its 100. Overhits never touch the solo: `SoloPhrase.AddOverhit` and `GetPercentage` have no caller in the game. There is no percentage threshold or rating. The timing grade and Stage Power don't matter either.
- **When it pays.** At the moment the solo's last note is hit or missed, not at the solo's end time (`TryFinishSolo`, 0x3F5A550, pays when the next note is not in the same solo or the note is the chart's last). The bonus is added straight to the score and to `SoloBonuses`. A solo left open when the song stops early, by quitting or failing, is never paid; song end does not flush it.
- **Where it shows.** The results score includes it. "Score while Stage Power was off" leaves it out, because only the per-hit path adds to that figure. No on-screen text was found that names the bonus.

Drum solos are rare. Only 2 of the 128 charts have one, each a single solo: `andosan_identify` holds 169 Expert lane presses, so at most 16,900 points, and `knower_overtimelive` holds 25, so at most 2,500. Expert+ gives the same numbers. In `andosan_identify` two Stage Power phrases sit inside the solo; their notes earn the doubled note points, but the 100 per press stays flat.

Worked example (`knower_overtimelive`, Expert): the solo has 25 single-lane notes. A player hits 23, misses 2 and overhits twice inside it. The solo pays 23 × 100 = 2,300, added when the 25th note is resolved, whatever the multiplier was. The misses and overhits take nothing off it. Stars ignore the 2,300.

**Stars.** The star count is a number from 0 to 6 with fractions (`BaseHitLogic.PostHitLogic`, 0x3F8E7D0). It compares the score minus solo points against six thresholds. Each threshold is the chart's base score × 0.5, 1, 1.75, 2.5, 3.4 or 4.2, rounded up (`SetStarThresholds`, 0x3F99BE0). The base score is worked out the same way for each instrument (`TrackExtensions.CalculateBaseScore`, guitar 0x1265480, drums 0x4C4C930):
- **Guitar and bass:** 50 per gem, plus each sustain's length in quarter notes × 25, rounded up.
- **Drums:** 50 per lane, with no sustains.
- **Gamepad:** 50 per lane, which matches what it pays, plus 25 per quarter note of each sustain. A pad sustain is counted once in the base score (`CalculateBaseScore<PadNoteGroup,PadSustain>`, 0x1265F20), but play pays it once per pressed lane (`StartSustain` 0x3FD6F80, `UpdateSustains` 0x3FDABB0). So a multi-lane pad sustain makes the base score, and the star thresholds, too small.

**How the game shows the star count.** A count of 6 is drawn as the same stars turned gold, not as a sixth star.
- **During a song** (`RebirthClient.Gameplay.HUD.StarDisplay.GameplayUpdate`, 0x4BD3010). Icon i is marked earned when the band's star count is at least i. Once every icon has been looked at, the method returns while the count is below 6. At 6 it waits until no icon is animating, plays a sound, and puts every icon in its five-star state (`PerformanceStar.SetFiveStarState`, with the sprite `_starFiveStarSprite`). The 6 is the float at RVA 0x6104C4C, read on 2026-12-16 from the saved game file of 2026-12-11, `C:\Users\Patrick\Downloads\StageTour-decomp\bin\GameAssembly.dll`. The class also declares `GOLD_THRESHOLD = 6` (`dump.cs` line 890974). The installed game was updated on 2026-12-14, so that address holds something else there.
- **In menus and on the results screen** (`RebirthClient.Common.Menu.StarsContainer.Initialize`, 0x491C500 for a float and 0x491C620 for an int). It holds an array of stars, each with an earned group and a gold group. When the whole-number count is above the array's length, every star shows its gold group. The Results, ResultsPanelMenu and SongListItem classes each hold one.
- **How many stars are drawn.** The leaderboard rows and the music library have exactly five, as named fields `_starOne` to `_starFive` (`LeaderboardItem`, `TopTenLeaderboardItem` and `MusicLibrary`). The HUD's icons and the `StarsContainer` arrays are set in the game's assets, which were not read, so their number is unknown.
- **Not read:** which sound plays at 6, and the colour of an earned star before gold. Hydra's white is the user's choice, not a fact about the game.

**Vocals** score sung time instead of notes: 400 points per second sung, times the multiplier at that moment. Each phrase hit adds 1 to the streak, so the vocal multiplier steps up every phrase (`TrackExtensions.CalculatePendingScore` 0x4C4CA40, `VocalsFactory.CreateEngineConfig` 0x4C75AE0). The time counted is the time sung correctly (`TrackExtensions.CalculateScore`, 0x4C4CB90). A phrase counts as hit only at or above the Okay percentage (`GetPhraseJudgementFor`, 0x4C74710). A missed phrase still keeps the points sung in it, because they are banked before the miss (`EndPhrase`, 0x4C779B0). Each percussion hit adds 200 (`CalculateClappieScore`, 0x4C6BAA0). A percussion-only phrase is never a miss, but it adds nothing to the streak (`HitPhrase`, 0x4C79590).

**Judgement score.** A separate score out of 1,000,000 weights each hit by its grade. In the normal game mode it does not change the main score (`BaseHitLogic.GetJudgementsScore`, 0x3F52C80). In Judgements mode it replaces it (section 6).

**A worked example** (defaults, guitar, no modifiers). Nine single notes at 1x score 450. The 10th note reaches streak 10 and pays 50 × 2 = 100, for 550 in all. A two-note chord at 2x scores 200. If both its lanes are held for one quarter note, the sustain adds 2 lanes × 25 × 2 = 100. Deploy Stage Power at 2x and the multiplier becomes 4, so the next single note pays 200.

**Run modifiers that change scoring**:

| Modifier | What it does |
|---|---|
| Charms (green, red, yellow, blue, orange) | +15 points on every gem of one colour |
| Two Tone Charm | +20 points on every gem of each of two colours (0x4CC3E80) |
| Fate's Choice | +40 points on one colour, and +10 to another colour's debuff (0x4CBA980) |
| Colour debuff | −5 points per gem of one colour, per stack; one entry per colour |
| Boss: All Your Base Score | 50 points per gem becomes 38: 50 × 0.75 = 37.5, rounded up (`BossAllYourBaseScore.OnSongStart` 0x4CB3550 calls the `Math.Ceiling` helper at 0x9522A0) |
| Glass Cannon | +100 points per note |
| Self Indulgence | Note points × 1.1 (`InspireSelfIndulgence.GetBonusScore`, 0x4CC04A0). **Unverified**: the scout read it, but no checker re-read the constant. |
| Enhanced Security | Note points × 0.75 (`InspireEnhancedSecurity.GetScore`, 0x4CBD750). **Unverified**: the scout read it, but no checker re-read the constant. |
| Whiplash | Doubles the base points per gem: its `OnSongStart` (0x4CC22F0) doubles `EngineConfig.BaseNoteScore` (50 becomes 100) |
| On the Brink | Note points × 5 while health is below 34 units and the health bar has not failed; it does not test Stage Power (`InspireOnTheBrink.GetScore`, 0x4CBFD80) |
| Noteworthy | Note points by timing grade: Okay × 0.25, Good × 0.5, Great × 2, Perfect × 3 (`InspireNoteworthy.GetScoreForJudgement`, 0x4CBFC40) |
| Risky Business | +4 to the minimum and maximum multiplier |
| Triple Threat | +3 to the minimum and maximum multiplier |
| Helping Hand | 5 fewer notes per multiplier step |
| Streak debuff | 2 more notes per multiplier step, per stack |
| Minimum streak debuff | Notes score nothing until the streak reaches a minimum (+5 per stack) |
| Double Time | Streak gains 2 per note |
| Hyperdrive | Streak gains 2 per note while Stage Power is on |
| Strike Bowler | Every 10th hit adds 5 more to the streak (`InspireStrikeBowler.GetStreakForDrumNoteHit`, 0x4CC1450, shared with guitar and gamepad) |
| Streak Guard | A streak break is forgiven; the guard starts each song charged and recharges after 40 more note hits (0x4CC11E0, 0x4CC1350, 0x4CC1360) |
| Unbreakable | The streak can't break while Stage Power is on |

Most other Inspiration, Boss and Consumable bodies have now been read. Their effects are on [tour-and-modifiers.md](tour-and-modifiers.md).

## 5. The hit window

The window is a fixed number of milliseconds per instrument (`BaseTimingWindow`, 0x4C9E030 to 0x4C9E410). It does not change with difficulty or run modifiers; only song speed scales it (see below). It opens at note time − early size, inclusive, and the note is missed once the time passes note time + late size. Each hit is graded by its distance from the note, early or late alike:

| Instrument | Early | Late | Perfect | Great | Good | Source |
|---|---|---|---|---|---|---|
| Guitar and bass | 100 ms | 50–100 ms, see below | ≤ 35 ms | ≤ 50 ms | ≤ 65 ms | `GuitarFactory..cctor` 0x4C7F060 |
| Drums | 70 ms | 70 ms | ≤ 30 ms | ≤ 45 ms | ≤ 60 ms | `DrumFactory..cctor` 0x4C9EBA0 |
| Gamepad | 90 ms | 70 ms | ≤ 35 ms | ≤ 45 ms | ≤ 60 ms | `PadFactory..cctor` 0x4CAA250 |

A hit past the Good limit is graded Okay. Vocals use one window size per difficulty, the same on both sides. Beginner is 0.6 s (`QuickplaySettings..cctor`, 0x4C70930). The others come only from the constants' names in the dump, so they are **unverified**: Easy 0.5 s, Medium 0.45 s, Hard 0.4 s, Expert 0.35 s and Expert+ 0.3 s.

**The guitar late window shrinks for close notes.** The window is worked out for the next unhit note from the gaps around it (`ShrinkingBackEndTimingWindow.GetBackEndSize` 0x4CABD90, `BaseHitLogic.UpdateTimingWindowSize`):
- **Notes on both sides:** (gap before + gap after) ÷ 3.
- **One neighbour:** that gap ÷ 2.
- **No neighbours:** the full 100 ms.

The result is kept between 50 and 100 ms. Notes later in the window are tested against this same window.

**Guitar matching** (`GuitarHitLogic.UpdateHitLogic` 0x4C81430, `IsNoteHittable` 0x4C81180, `CanNoteBeHit` 0x4C7F460):
- **Single note.** It needs its fret held and no higher fret, so anchoring lower frets is allowed.
- **Strum chord.** It needs exactly its frets.
- **HOPO or tap chord.** It needs all its frets, plus extra frets only below its lowest one.
- **Extended sustains.** Frets held for a sustain that is still ringing are ignored when matching the next note. This covers every ringing sustain, whatever the chart says, and only while the sustain's end is not before the note's time. Only the sustain's lanes that the next note does not use are ignored.
- **Skipping ahead.** During a streak only the next note can be hit. With no streak, a later note in the window can be hit, and the ones before it are missed.
- **Strumming.** Strum notes always need a strum. A HOPO needs no strum while a streak is running, or on the chart's first note. A tap never needs one. A note that needs no strum is hit by a fret change only if a fret changed since the last hit. After a strum is absorbed (below), a fret change can hit even a strum note.

There are two leniency windows after a strum or fret change:
- **HOPO/tap strum (85 ms).** It opens when a HOPO or tap is hit with no strum. A strum within the next 85 ms is absorbed and does not count as an overstrum.
- **Pending overstrum (65 ms).** A strum that hits nothing, or an absorbed strum, waits 65 ms for a fret change to land the next note, but only if that note is already inside its window. If no note is that close, the overstrum counts at once.

An overstrum breaks every running sustain and the streak. It also kills the active Stage Power phrase of the next note, costs health (`HealthBar.LoseHealthOverhit`), and the next hit is graded Okay (`BaseSustainHitLogic.Overstrum`, 0x3FD1E80).

**Drum matching.** Each press carries one lane. It hits the earliest note in the window that still has that lane, so the lanes of a chord can be hit in any order (`DrumsHitLogic.UpdateHitLogic` 0x4CA3080, `CanNoteBeHit` 0x4CA15C0). In pro drums pads and cymbals are separate lanes. In four-lane drums the chart's cymbals are folded onto the pads when the song loads (`DrumTrack.Create`, 0x4C9F020). A press that matches nothing is an overhit: it breaks the streak, kills the active phrase of the next note, costs health, and grades the next hit Okay (`DrumsHitLogic.Overhit`, 0x4CA2440).

**Gamepad matching.** Each press carries one lane, as on drums, so the lanes of a chord are separate presses and can be hit in any order (`GamepadHitLogic.UpdateHitLogic`, 0x4CA4640). A press that matches nothing is an overhit and breaks the streak (section 4).

**Drum rolls.** A roll is a span of time marked in the chart, single-lane or double-lane. It changes no notes. Every note inside it is an ordinary note: it needs its own hit in the normal window and scores, counts toward the streak, phrases, solos and stars, and breaks them if missed. There is no hit-rate or alternation rule. A roll changes only two things, and only for its own lanes:
- **Extra presses are free.** A press on a roll lane that matches no note is not an overhit, so it costs nothing (`DrumsHitLogic.Overhit`, 0x4CA2440). The roll counts as active from its start to its end, both included (`TryGetTremoloLaneAtTime`, 0x4CA2DD0).
- **Hits are graded Perfect.** The engine swaps the press time for the note's time before grading (`DrumsHitLogic.HitNote`, 0x4CA1CB0). Grades do not change points. They do feed the accuracy stats and, in the Judgements mode, health.

The chart does not say which lanes a roll covers. When the song loads, the engine walks the notes inside each roll in time order. A single roll takes the first non-kick lane it meets, and a double roll takes the first two different ones (`DrumTrack.Create` 0x4C9F020, `InitLanePhrases` 0x4CA0890). Kick is never a roll lane. So the lanes can differ by difficulty. In Jeff Buckley's "Grace", the first double roll covers yellow and green on Expert but only green on Easy to Hard.

Rolls are rare. 9 of the 128 songs have one: 8 real songs and a tutorial, with 18 rolls in all. On Expert, 416 of about 110,900 non-kick presses fall inside a roll. No roll overlaps a Stage Power phrase or a solo.

**Song speed.** The menu offers 75% to 125% (`MIN_SONG_SPEED` 75, `MAX_SONG_SPEED` 125 in dump.cs). Both window edges are multiplied by max(1, speed ÷ 100%). So playing faster than 100% widens the window, and slower leaves it unchanged (`Band.SetBandSpeed`, 0x4C541B0). For guitar the two strum leniencies scale the same way (`GuitarHitLogic.SetSpeed`, 0x4C81040).

**Calibration.** A hit is judged at the time stamped on the input. The player's input offset only delays when inputs are processed and when notes count as missed (`Engine.Update`, drums 0x1C49730). The stamp itself is not shifted by the calibration. It is the input system's time, measured from the song's input clock and scaled by song speed (`PlayerController.TranslateTimestamp`, 0x4BF1340). That clock is the Unity Input System's clock, `InputState.currentTime`. The input manager stores it before and after each input update (`InputManager.OnBeforeInputUpdate` 0x497F300, `OnAfterInputUpdate` 0x497F120), and `SongPlayer.SetRelativeInputTime` (0x48FC610) makes it the song's zero point. Each press is stamped with its own Input System event time (`HandleGameplayDrum` 0x49A6600, `HandleGameplayButton` 0x49A6400). How Unity sets that clock's zero was not read (unknown).

## 6. Player options and game modes

Everything above is the normal game mode with no options changed. These are the choices a player can make outside a tour, and what each does to a drum score. The enums are `GameplayType` (Quickplay 0, Practice 1, Campaign 2, Karaoke 3, at `EngineConfig` +0x4B) and `GameplayMode` (Standard 0, Judgements 1, at +0x4C).

### Judgements mode

The main menu's Judgements entry starts Quickplay with the mode set to Judgements (`MainMenu.SetGameplayTypeToJudgements`, 0x4B69540, writes type 0 and mode 1). The button's English text is in the game's asset bundles, which were not unpacked; the code holds only the key `Enum.Mode.Judgements`.

**The score.** Each drum lane is graded by how far the press was from the note: Perfect within 30 ms, Great within 45 ms, Good within 60 ms, Okay for the rest of the 70 ms window. A hit lane earns 5 for Perfect, 4 for Great, 3 for Good and 2 for Okay. A missed lane earns 0. The score is

score = (int)(1,000,000 × earned ÷ (5 × lanes in the chart))

worked in 32-bit floats (`BaseHitLogic<DrumNoteGroup>.GetJudgementsScore` 0x3F52C80, `HitNote` 0x3F53170 adds (grade + 1) × lanes, `DrumsHitLogic.GetNoteCounts` 0x4CA1650 counts the lanes). The lane count is the chart after the kick rule for the chosen difficulty and the four-lane fold, kicks included. So a perfect run is exactly 1,000,000, and the score climbs from 0 as the song plays. Streak, multiplier, solos and sustains play no part.

**What changes the grade.** A press on a drum roll lane is graded Perfect. An overhit takes no points, but the next hit is forced to Okay whatever its timing, which costs up to 3 of that lane's 5. A flam's second press is not counted at all.

**No Stage Power.** Drums get no Stage Power provider in this mode (`DrumFactory.CreateStarPowerProvider` 0x4C9EA10 returns null), so there are no phrases to earn, no fills and no free hit. The engine still adds up the normal 50-per-press score in the background, but the results screen, the highway HUD (`HighwayHudData.get_ActiveScore`) and the best-score store use the judgement score. The game keeps separate Judgements bests and leaderboards.

**Accuracy and letter.** Accuracy is the score ÷ the best score possible on the lanes played so far, so at the end of a full song it is score ÷ 1,000,000. The letter grade (`LetterGradeHelper.FromJudgementsAccuracy`) is D below 0.75, then C 0.75, B 0.82, B+ 0.86, A 0.90, A+ 0.94, S 0.97, S+ 0.99 and Perfect at 1.0. The results panel and its letter read the accuracy stored in the player's result record. In Judgements mode that is the judgement score's earned part over its maximum part (`PlayerResultStats..ctor`, 0x4C6EC50). In the normal mode it is notes hit over the chart's notes.

**Health** is graded too: each hit gains by its grade and each miss loses a fixed amount, from a table per difficulty (`HealthBar..cctor` 0x4C5FC60; `GainHealthNoteHit` 0x4C5E3B0 and `LoseHealthMiss` 0x4C5EF50 pick the row). The rows give the miss loss, then the gains for Okay to Perfect:

| Difficulty | Miss | Okay | Good | Great | Perfect |
|---|---|---|---|---|---|
| Beginner and Easy | 10 | 11 | 14 | 17 | 20 |
| Medium | 12 | 6 | 9 | 12 | 15 |
| Hard | 14 | 4 | 6 | 8 | 10 |
| Expert and Expert+ | 15 | 2 | 3 | 4 | 5 |

An overhit in Judgements mode loses 4 on Beginner and Easy, 6 on Medium, 8 on Hard and 10 on Expert and Expert+, and the miss multiplier is not applied (`LoseHealthOverhit` 0x4C5F040, `LoseHealthMiss` 0x4C5EF50).

Worked example: a chart with 10 lanes has a maximum of 50. A run with 7 Perfect, 1 Great, 1 Okay and 1 miss earns 35 + 4 + 2 + 0 = 41, so the score is 1,000,000 × 41 ÷ 50 = 820,000 and the letter is B.

### Practice

Drums get no Stage Power and no health bar in Practice (`CreateStarPowerProvider` 0x4C9EA10, `CreateHealthBar` 0x4C9E8A0), so a Practice run can't fail and has no fills.

### No Kicks

The only quickplay modifier offered to drums is No Kicks (`NoteModifierSets.GetModifiers` maps both drum instruments to one list holding only `NoKicks`, 16384). The modifier button shows only when the setting "Enable modifiers" is on; otherwise the game clears the profile's modifiers. With No Kicks on, loading drops kick-only notes and strips the kick from chords, so the score and the base score both fall.

### Song speed

Song speed changes no points. It only widens the window above 100% (section 5). The local best-score file ignores speed (see "What Hydra's numbers can be checked against"). Which leaderboard a run at another speed is sent to is not in the game's code.

### Failing and No Fail

In the normal mode the health bar holds 300 ticks and starts at 150 (`HealthBar..ctor` 0x4C5FE70). In a tour the size is 300 + 3 × (bonus units − debuff units), and the starting-energy debuff lowers the start by 3 ticks per unit (`EngineConfig..ctor` 0x4C678F0, `BaseMeter.get_MaxTicks` 0x4C9DF90). On Expert and Expert+ a hit gains 5 ticks, or 15 during Stage Power. A miss loses 12, and an overhit loses 10 (`GetHealthOnNoteHit` 0x4C5E8F0, `GetHealthOnNoteMiss` 0x4C5EA00, `GetHealthOnOverhit` 0x4C5EAE0). The miss loss is multiplied by the config's miss multiplier, which is 1 unless a run modifier raises it (`LoseHealthMiss` 0x4C5EF50). Easier difficulties gain more per hit, but they lose more on a miss and less on an overhit:

| Difficulty | Hit | Hit in Stage Power | Miss | Overhit |
|---|---|---|---|---|
| Beginner and Easy | 8 | 24 | 15 | 8 |
| Medium | 7 | 21 | 14 | 8 |
| Hard | 6 | 18 | 12 | 10 |
| Expert and Expert+ | 5 | 15 | 12 | 10 |

When every player in the party reaches 0, the band fails (`GameplayManager.CheckBandFailed`, 0x4BB6990). The count it checks is the manager's own fail count. Practice never fails (`GameplayManager.OnPlayerFailed`, 0x4BBB350). Outside a tour, the game stops tracking the run for the server, then shows the fail page, which ends the song early. A Campaign run goes to `FailOutTourAsync` instead of the fail page. No Fail is the setting `SettingsContainer.NoFail`, read in `OnPlayerFailed` and `CheckBandFailed`. With it on, the song plays on after the fail, but the run is still not sent to the server.

A failed run never reaches the best scores. When all players fail, the band marks the run's results as not for saving (`Band.OnPlayerFail`, 0x4C53AA0), and the mark stays even if a player recovers (`Band.OnPlayerRecovered`, 0x4C53B10). `BestSongStats.Update` (0x4B00100) also skips any player marked failed. A failed run still adds XP and practice stats. A path that hits every note never fails, so this changes no path.

<a id="display-only-options"></a>

### Lefty Flip and Colour Shuffle

No engine code under `RebirthCommon` reads either setting. On drums, though, Lefty Flip is not display-only. When the profile's `LeftyFlip` is on, the drum controller rewrites the lane of every press before it is queued for the engine (`FourLaneDrumsController.QueueInput`, 0x4BEA800, reads `Profile` +0x40). So it maps the physical pad to a different lane. It changes no chart and no path. Lefty Flip also mirrors the highway (`ApplyPlayerSettings` 0x4AA82B0 calls `FretArray.SetLeftyFlip`). What it does on the other three controllers was not read (unknown).

The highway can draw a colour shuffle, but no code that was read applies the player's Colour Shuffle setting to it: `ApplyPlayerSettings` clears the highway's colour-shuffle flag, and nothing reads `Profile.ColorShuffle`. A reader in prefab data or in a method that was not decompiled is not ruled out.

### Calibration

The engine's input offset (section 5, "Calibration") is the player's input calibration, stored in whole milliseconds (`PlayerExtensions.GetInputCalibrationMilliseconds`, 0x4B0CAE0). It is stored under the device's layout name, not per device, and it is looked up for the player's main device only. So with a paired MIDI kit, presses come from the kit (`GetPreferredInputs` 0x497D960, `SendGameplayInput` 0x49A82F0), but the calibration used is the main device's. The separate audio and video calibration settings move the audio start and the picture. They also move the song time and the picture time, and so the song's end test (`SongPlayer.UpdateTimes`, 0x48FCB80). Neither enters the time stamp a press is judged at (`SongPlayer.TranslateInputTimestamp`, 0x48FCB20).

## How Hydra will get the songs

The user decided on 2026-12-11, in session 279f1780: "the way we would implement this is to detect the user's install and use their files". Hydra ships no Stage Tour data, no key assets and no copy of `AssetLoading.dll`. It finds the user's own install and reads from it.

Finding the install takes three steps. Stage Tour's Steam app id is 4452700 (`steamapps/appmanifest_4452700.acf`, install folder `STAGE TOUR`, build id 27266962 on 2026-12-11). A Steam install lists its library folders in `steamapps/libraryfolders.vdf`, and each library's `steamapps` folder holds the app manifests. So Hydra reads the library list, finds the manifest for 4452700, and joins its library path with `steamapps/common/<installdir>`.

From that folder Hydra reads three files: `StageTour_Data/StreamingAssets/songs.pac`, `StageTour_Data/resources.assets` with `globalgamemanagers` for the key assets, and `StageTour_Data/Plugins/x86_64/AssetLoading.dll` for decryption. The package carries its own version (26101901 today) and the game refuses other versions. So Hydra should check the magic and version and stop with a plain message when a game update changes them.

## The charts Hydra stores

Hydra keeps its own decrypted copy of every Stage Tour chart, so a read does not have to load `AssetLoading.dll`. The copies sit in a folder named `hydra_stagetour_charts`, beside Hydra's Stage Tour database `hydra_stagetour.db`. For the user that is the folder that holds Hydra's exe. If the database is moved, the folder moves with it.

Each copy is one `.sng` file. A `.sng` is Clone Hero's one-file song container (CR-09 on `docs/clone-hero/01-reading-a-chart.md`). Each stored one holds a single file: the game's own decrypted song file (section 2, "The chart"), byte for byte as the DLL returned it. It is not converted to a `notes.chart`, so Hydra reads it under Stage Tour's rules, and Clone Hero itself cannot play it. The `.sng`'s name and value pairs hold the song's id, so a person or a tool can tell which song a file is.

A file is named by its chart's fingerprint. The fingerprint is one MD5 over what the chart's decrypt call is given (section 2, "Decryption"): the song's id, the package version, the key asset's MD5, the chart's salt and its encrypted bytes. It also covers which decryptor did the work: the game's DLL, or the pass-through one Hydra's tests use. A stored chart is current when a file with its fingerprint's name exists and Hydra can read the song file out of it. A new song, or a chart whose data the game changed, has no current copy, so Hydra decrypts it. The fingerprint leaves out the chart's position in the package and the DLL's own file. So a game update that only moves a chart, or only replaces `AssetLoading.dll`, makes Hydra decrypt nothing again.

The first library scan decrypts every chart in the package in one load of the DLL, including the songs the game hides from its list. A later scan decrypts only the charts with no current copy. It still loads the DLL once, to read the song list. A chart that fails to decrypt, or whose copy cannot be written, does not stop the scan. It is skipped with no message and stays unstored, and the next read of it decrypts it again. Each scan ends by deleting every file of Hydra's own in the folder whose fingerprint no chart in the package has now. That removes the copy of a song the game removed, the old copy of a chart that changed, and any half-written file a crash left. A file that is not one of Hydra's own, and any sub-folder, is left alone. A file another program holds open is skipped and tried again at the next scan. A read that finds no current copy, such as a tool run before any scan, decrypts the chart then and stores it.

Audio is not stored. The Preview still reads a song's sound from the game's files, so opening a song there still loads the DLL.

The stored charts are the user's own licensed game data. Like the decrypted files in "Reading the files: the tools", they stay on the user's machine, out of the repo, and are never shared. Hydra's installer ships none of them. The copies do not replace the install: Hydra works out each fingerprint from the package, so with no install it reads no chart.

Deleting the folder, or any file in it, is safe. A missing or unreadable copy is the same as no copy. The next read or scan decrypts the chart again and stores it, with no error shown. A read does stop with an error when Hydra cannot make the folder or write the file.

## What Hydra's numbers can be checked against

Hydra checks its Clone Hero numbers against real runs. For Stage Tour, these are the sources, best first:

1. **The results screen after a real run.** The game's result record holds the score, and also the score earned while Stage Power was off, stars, accuracy, full combo, activations, overhits, time in Stage Power and per-colour note counts (`PlayerResultStats`). The results panel never reads the "score while Stage Power was off" figure: no code in `ResultsPanelMenu` reads its offset. For the player at this PC the score is the engine's own: `PlayerResultStats..ctor` (0x4C6EC50) copies it from the engine. Final stats from the network are applied only to other players in an online band (`Results.<ApplyFinalResultStats>d__25.MoveNext` 0x4B3CD40 checks for a `NetworkPlayer` first). Those are the numbers the other players' own clients send: each client builds its own final stats (`SocialManager.SendFinalResultStats`, 0x48D1FA0) and sends them to the room, and the receiver stores them (`StoreFinalResultStats`, 0x48D4F30). The server only relays them. The server's end-of-run reply is only logged (`GameplayManager.<EndPerformanceServer>d__254.MoveNext`, 0x4BD7870).
2. **The local high-score file.** After a run the results screen updates `leveling/progression.bin` in the save folder, `AppData/LocalLow/RedOctane Games/Stage Tour/release/save` (`ProgressionTracker.UpdateSongStats`, 0x4B12D80). It writes nothing when the run is marked not for saving at all. It updates the song bests only when the run is fully saveable and the game type is not Karaoke; practice bests, XP and quests are updated for a failed run too. For each song, instrument, difficulty and modifier set it keeps the best score, its accuracy, the best accuracy, stars and full combo (`BestQuickplayStats`). The fields can come from different runs: score, its accuracy and stars come from the highest-score run, the best accuracy from the most accurate run, and full combo is set if any run was one. Song speed is not part of that key, so a faster or slower run can replace a 100% best (`BestSongStats.Update`, 0x4B00100). The file's byte layout is on [data-and-saves.md](data-and-saves.md).
3. **Leaderboards.** Each row holds the score, accuracy, Perfect/Great/Good/Okay/Missed counts, stars and modifiers. There are four boards: Score, ModifiedScore, Judgement and ModifiedJudgement (`RebirthApiManager.ELeaderboardMode`). `MusicLibrary.Leaderboard.GetLeaderboardMode` (0x4B46E30) only picks which board the screen shows. The screen starts on a Modified board when the song speed is not 100%, and the player can toggle it (`Leaderboard.Initialize`, 0x4B470E0). Which board a run is sent to, whether run modifiers count as Modified, and whether the server re-scores the inputs it was sent, are not in the game's code.

**A run without Stage Power is easy on drums.** Let each fill's activation note pass. The engine then hits it for you without deploying (section 3).

**What does not work:**
- **Replays.** None are saved on the PC. During a run the game streams the time-stamped inputs to its server, about once a second of song time, and the server answers with its own score. The stream also carries the players, pause messages, and at the end each player's stats and a metadata record (`EndReplay`, 0x4BD88D0). The decompiled code never downloads a replay or plays one back. A replay address, `/api/player/replay/`, is in the string table, but its callers sit in a library that was not decompiled. In an online band the room also carries a live per-player packet with score, streak, note index, Stage Power ticks, health and a failed flag (`SocialManager.SendGameplayStatPacket` 0x49033B0, `OnPlayDataSync` 0x48CF2E0).
- **The bot.** The engine has one, and it hits every note at the first update at or after its charted time (`DrumsHitLogic.UpdateBotState`, 0x4CA2F40). But nothing in the game turns it on. Its profile flag is never saved to the profile file and never set by any code. The only reachable bot is the "Toogle Bot" tour reward, which plays only during Stage Power and changes the score.
- **Command-line options.** The game reads only a party join code. `SteamworksManager.TryHandleLaunchInvite` (0x498A630) reads Steam's launch command line, or the process's own, and acts on a `+joincode` token, only once Steam is ready. It reads no gameplay option. A developer console library (Ninjadini) is in the build, but no game commands were found for it, and whether it works in the release build is unknown. Its key, said to be F1, sits in an asset that was not unpacked, so that key is **unverified**.

## Differences from Clone Hero that matter for pathing

- **Units of the bar.** The Stage Power bar, phrase reward and drain are measured in measures, so a bar is 32 quarter notes in 4/4 but 24 in 3/4.
- **Multiplier under Stage Power.** It doubles the streak multiplier, up to 8x, and bass has no 6x.
- **Drum and gamepad counting.** Drum chords count per lane for streak, score, phrase completion and solo bonus. Gamepad chords count per lane for streak, score and phrase completion.
- **Fills.** They come only from the chart, and the activation note is the last non-kick note of the fill, on its highest lane.
- **Missed fills.** A missed activation note is scored as a free hit when Stage Power could have deployed.
- **Chord sustains.** They pay per lane.
- **Rounding.** Sustain totals and star thresholds round up.
- **Guitar window.** Its late side shrinks with note spacing.
- **Overstrums and overhits.** They also kill a live Stage Power phrase, except a drum press on a roll lane.
- **Squeezes.** Stage Power ends on a whole measure tick, half a tick before the end's exact time. Each lane of a drum chord is its own press, so a chord can be part inside and part outside Stage Power, depending on which pad is hit first.
- **Run modifiers.** In tour mode they change many of these numbers. A pathing tool should start with no modifiers.
- **Expert and Expert+.** They are different charts in 35 songs, because Expert drops the Expert+ kicks.
- **Four-lane and Pro Drums.** Disco flips apply only in four-lane drums, so the activation pad can differ between the two.
- **Meter cap.** Meter past 8 measures is thrown away, during Stage Power too.
- **Song end.** The song ends on the audio's length, not the chart's end time.
- **Solos.** Drum solos pay 100 per lane press at the solo's last note, never multiplied, and only 2 charts have one.

## Still open

- **Vocal windows.** The window sizes for Easy to Expert+ rest on the constants' names only (section 5).
- **Input clock.** How Unity sets the zero of the Input System clock the song's input clock is built on (section 5, "Calibration").
- **Server leaderboards.** Which board a run is sent to, whether the server re-scores the inputs it is sent, and whether run modifiers also count as "Modified".
- **Disco flips in Pro Drums.** That flips never apply in Pro Drums rests on no code writing the track's `Legacy` flag. A scan on 2026-12-12 found no call or jump anywhere in the code section to its setter (RVA 0xD87E40) or getter, and the track's constructor and `LoadFromDat` never write its byte (+0x28); the chart layout has no such field. An inlined write elsewhere is not ruled out: that needs a type-aware search in Ghidra. The chart data (section 3, "Disco flips") shows the charts are written for no flip in Pro Drums, so a writer is not expected.
- **Judgements details.** The menu and HUD wording, and what the mode shows on the highway.
- **Vocals details.** Whether `_` becomes an apostrophe and `=` a hyphen in the game's text clean-up (section 2, "Vocals"), and which chart list feeds the vocal Stage Power phrases.
- **Modifier bodies.** A few run modifier bodies are still unread; [tour-and-modifiers.md](tour-and-modifiers.md) lists them. That the drum activation note bypasses Plan Ahead is unverified.
- **End of song.** What happens to Stage Power at song end is inferred, not read.
- **Gamepad sustains.** A multi-lane pad sustain is paid per lane but counted once in the base score (section 4, "Stars"). How many pad charts have one was not counted.
- **Lefty Flip and Colour Shuffle.** What Lefty Flip does on guitar, bass and gamepad input, and whether anything applies the player's Colour Shuffle setting (section 6).
- **Running the DLL.** Whether `AssetLoading.dll` keeps working outside the game if a later update adds checks; today it does.
