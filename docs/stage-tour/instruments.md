# Stage Tour: the instruments in detail

This page holds what the game's code does on each instrument beyond what [the main page](README.md) already says. It has one section per instrument: guitar and bass, gamepad, vocals, then drums. The main page keeps the shared rules: Stage Power in [section 1](README.md#1-star-power-stage-power), the chart layouts in [section 2](README.md#the-chart), scoring in [section 4](README.md#4-scoring) and the hit window in [section 5](README.md#5-the-hit-window). Read those first; this page does not repeat them.

Everything here was read from the game's decompiled code in `C:\Users\Patrick\Downloads\StageTour-decomp`. Two waves of scouts read it, and a fresh checker tried to disprove each claim against the code. Their files are `findings\pass5-<area>-check.md` and `findings\pass6-<area>-check.md` in that folder, for the areas `guitar`, `gamepad`, `vocals` and `drums-extra`.

Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`, in hex), as the main page does. A claim marked **inferred** follows from code that was read, but was not itself read line by line. A claim marked **unverified** is a scout's reading that no checker confirmed. A claim marked **unknown** was not settled. A "lane mask" is a number with one bit per lane; a chord sets several bits.

## Guitar and bass

### One set of code for both

Guitar and bass use the same track class, hit logic and sustain logic. Nothing in them tests which of the two is played. The chosen instrument only picks the chart track: instrument 0 (`FiveFretGuitar`) reads the guitar track, and instrument 2 (`FiveFretRhythm`) reads the next one. Any other instrument stops with the error "Selection does not map a five fret instrument" (`GuitarTrack.Create`, 0x4CA5E50). The code calls the second track Rhythm; that the player sees it labelled "bass" is **unverified**.

The chart stores four difficulty lists. Beginner and Easy use the first, Medium the second, Hard the third, and Expert and Expert+ the fourth (`InstrumentTrack.get_Item(Difficulty)`, 0x24B8790).

### The chart's guitar track, beyond section 2

Section 2 says a guitar track has four phrase lists, then "two small event lists", then four difficulties (`FiveFretTrack.LoadFromDat`, 0x4C3B130). The two small lists are these:

- **Fret positions.** An int32 count, then for each entry a time step and one byte. In the real charts the byte is 0 to 11. The list appears in 92 of the 115 guitar charts (21,304 entries) and 94 of the 116 bass charts (18,528 entries).
- **Active-instrument events.** An int32 count, then for each entry a time step and one `SongStem` byte: 0 backing track, 1 guitar, 2 bass, 3 rhythm, 4 keys, 5 drums, 6 vocals, 7 crowd, 8 count-in. It is empty in every guitar chart. It appears in 11 bass charts, 39 entries in all, and every value is 1 or 2.

What the game does with either list is **unknown**. A search for their getters by name finds no caller, but the getters share their addresses with hundreds of other methods (0x9C7BC0 and 0x9A0160), so a call would print under another name and the search proves nothing.

**The face-off lists are empty** in every guitar and bass chart, so no five-fret face-off exists in this build.

**Style in a merged chord.** Events at the same time merge into one note (section 2). The note's lanes are the OR of the events, and its lane count is the sum of the events' lane counts. Its style is the style of the last event, because each event overwrites it. Style value 3 throws an out-of-range error, so a chart with it does not load.

**Sustains in the file.** Each event with a sustain length above 0 adds its own sustain entry, holding only that event's lanes. So one entry can cover several lanes. The split into one sustain per lane happens in play, not in the file (see "A strum and a ringing sustain" below). A chord can therefore carry several sustain lengths. In the Expert charts, 112 guitar notes and 21 bass notes are built from more than one event, and 91 guitar and 18 bass notes carry more than one sustain entry.

**The first-note HOPO check never fires.** The loader throws "Hopo can not be applied to the first note" only after the first note already exists, so the test can never be true. No chart has a HOPO first note anyway.

**The chart's sustain flag appears to have no effect (inferred).** Each sustain entry has a flag, `HasFretLeniency` (byte +2 of `GuitarSustain`), which the loader sets for overlapping notes. But `StartSustain` (0x3FD7B30) builds every live sustain with the flag set to true, whatever the chart says. No code in the decompile was found to read the chart's own byte by name; a read by raw offset in an unread method is not ruled out.

### What the real charts hold

Counts from the 128 decrypted charts, Expert (no chart content copied):

| | Guitar (115 charts) | Bass (116 charts) |
|---|---|---|
| Notes (same-time events merged) | 93,786 | 81,013 |
| Chords (2 or more lanes) | 29,881 | 6,248 |
| HOPO notes (chords among them) | 13,637 (775) | 4,952 (97) |
| Tap notes (chords among them) | 11,760 (782) | 3,177 (412) |
| Notes with a sustain | 12,228 | 12,215 |
| Notes that start while an earlier sustain still rings | 1,072 | 281 |
| Stage Power phrases | 1,035 | 985 |
| Solo phrases | 67 | 3 |

The note and phrase totals were checked. The chord, HOPO, tap and "starts while a sustain rings" rows come from the scout's script; the checker read the script but did not recount them, so those rows are **unverified**. The same goes for the 91 guitar and 18 bass notes above that carry more than one sustain entry: the checker recounted the 112 and 21 multi-event notes, and the 91 and 18 are the scout's script's own definition.

**No chart uses the open lane.** Every lane value in all four difficulties of both tracks is even, so the open bit is never set. The engine still supports an open note. Easy and Medium charts use blue and orange too: in the guitar track, Easy has 246 single-blue and 133 single-orange events, and Medium has 6,103 single-blue and 133 single-orange events.

### What the engine reads from the guitar

Every input has an action number (`GuitarHitLogic.UpdateInputState`, 0x4C826E0):

- **Actions 0 to 4** are the five frets, green to orange. A press or release sets or clears that fret's bit in the held-fret mask. The open bit is set when no fret is held, so "open" means "no fret held".
- **Actions 8 and 9** are strum up and strum down. Only the press counts.
- **Action 10** is the Stage Power button, 11 the tilt and 12 the whammy bar.

A strum is thrown away in two cases: when the tour's current boss modifier is `BossAllTaps`, and when the player has the Toogle Bot (the code's spelling) and Stage Power is on.

Any fret press or release also sets a flag meaning "a fret changed since the last hit" (`GuitarHitLogic._hasTapped`, +0xF1). Every note hit clears it (`GuitarHitLogic.HitNote`, 0x4C7FF60).

### How a HOPO or tap is hit

Section 5 gives the strum rule and the two leniency windows. The code adds these details (`GuitarHitLogic.UpdateHitLogic`, 0x4C81430):

- **A fret change is needed.** With no strum this update, a note that needs no strum is hit only if a fret changed since the last hit. **inferred:** two taps in a row on the same fret, held the whole time, are not both hit by the held fret. The second needs a fret change or a strum.
- **A swallowed strum frees the next note.** After a strum is swallowed (state `HopoTapSiphoned`), a fret change can hit even a strum-style note without a strum.
- **A strum hits any style.** If a strum arrives in the same update, any note the frets allow is hit, whatever its style. If a window was already open, it is reset to 65 ms from now.

**Which window opens when.** Both values are read from the binary (`GuitarHitLogic..cctor`, 0x4C83740: `STRUM_LENIENCY_DEFAULT` 0.065 s and `HOPO_LENIENCY_DEFAULT` 0.085 s), and `SetSpeed` (0x4C81040) scales both by song speed.

- The **85 ms** window opens when a HOPO or tap is hit with no strum. A strum that hits nothing during it is swallowed: no overstrum counts, and a 65 ms window starts.
- The **65 ms** pending-overstrum wait starts when a strum hits nothing and the next note is already in its window. When it runs out with nothing hit, the overstrum counts then.
- After the last note, a strum counts as an overstrum only while a sustain is still ringing.

### Fret matching: open notes and ringing sustains

Section 5 gives the single-note and chord rules (`GuitarHitLogic.CanNoteBeHit`, 0x4C7F460). The code adds three points:

- **A chord is a note with two or more lanes** (`GuitarNoteGroup.get_IsChord`, 0x4CA5100). An open note has one lane, so it is not a chord.
- **An open note matches only when every fret is up.** This is **inferred**: any held fret clears the open bit, so the masks differ.
- **A ringing sustain hides only its own extra fret.** Before the test, for every live sustain whose end is not before the note's time, the sustain's lanes that the note does not use are removed from the held mask: `held = held & ~((sustainMask ^ noteMask) & sustainMask)`. Because every live sustain has its leniency flag set, this covers every ringing sustain, not only long or overlapping ones.

*Worked example.* The player holds a red sustain, and a single green note comes inside it. The held mask is red (4) plus green (2). Without the rule, red is a higher fret, so the note fails. With the rule, red is removed, the held mask equals green, and the note matches.

**What keeps a sustain alive.** A live sustain stays held while every one of its lanes is held (`GuitarHitLogic.IsSustainHoldable`, 0x4C804B0). Each live sustain has one lane, so it stays alive while its own fret is down. Other frets, higher or lower, do not drop it.

### A strum and a ringing sustain

- **Re-hitting a lane ends its old sustain.** `GuitarHitLogic.HitNote` first ends, with scoring, every live sustain whose lane is in the note being hit. Then the base `HitNote` (0x3FCF900) starts the new note's sustains.
- **Each live sustain is one lane.** `StartSustain` (0x3FD7B30) makes one live sustain per lane of each sustain entry, with that lane's bit as its mask. So a chord with several sustain lengths becomes several one-lane sustains with their own end times, each paid on its own. The checker could not read the decompile's bit counter here; this rests on the game's own log text and the scout's reading of the machine code.
- **What an overstrum does,** beyond section 5. `BaseSustainHitLogic.Overstrum` (0x3FD1E80) also takes health (`HealthBar.LoseHealthOverhit`, the call the drum overhit makes), adds 1 to the `Overstrums` count (`EngineStats` +0x50) and raises the sustain "overhit" event.
- **When an overstrum is ignored.** When the next note is the chart's first note, and when every note is done and no sustain is ringing.

**The overstrum's health cost.** `LoseHealthOverhit` (0x4C5F040) reads `HealthOnOverhit`. In the normal mode it is 8 for Beginner, Easy and Medium, and 10 for Hard, Expert and Expert+ (`GetHealthOnOverhit`, 0x4C5EAE0). In Judgements mode it is 4 for Beginner and Easy, 6 for Medium, 8 for Hard, and 10 for Expert and Expert+.

**How a sustain ends** (`BaseSustainHitLogic.EndSustain`, 0x3FCA540). It raises the sustain-end event and runs the run modifiers' "sustain ended" hook. It gives health (`HealthBar.GainHealthSustainCompleted`) only when the sustain played to its end, or counted as ended by the burst test; a plain early drop gives none. The points are paid by `EndSustainWithScoring` (0x3FCA110); section 4 gives the pay rule. On an overstrum, `BreakAllSustains` (0x3FC91F0) ends every live sustain and banks its points so far. It decides "reached the end" with an unnamed helper (`FUN_18054DB20`, no decompiled body, **unverified**) or with "now is at or after the end".

**A missed note** (`GuitarHitLogic.MissNote`, 0x4C80650). If a streak was running, the strum state and strum window are cleared. **inferred:** this ends any open HOPO or pending-overstrum window. The missed note's sustains are marked as not to be tracked.

### Score, health and modes on guitar

Section 4 gives the score of a note and section 1 the Stage Power rules. On guitar, a note adds one to the streak before the run modifiers change it. The guitar health bar is not made in Practice (`GuitarFactory.CreateHealthBar`, 0x4C7ED40). The guitar Stage Power provider is not made in Practice or in Judgements mode (`GuitarFactory.CreateStarPowerProvider`, 0x4C7EEB0), as for drums.

**Ghosting.** Nothing in the guitar code ignores or forgives an input by a rule like that. The two windows above are the only forgiveness for strums. A fret press that hits nothing never costs anything, because only strums can overstrum.

### Note modifiers that change a guitar chart

`GuitarTrack.Create` (0x4CA5E50) builds the player's copy of the chosen difficulty and changes it in this order. Every step reads the `NoteModifier` value of the player's instrument selection. "Lane index" below means 1 green, 2 red, 3 yellow, 4 blue, 5 orange. The ring size is 4 on Easy, 5 on Medium and 6 on Hard and Expert; it counts the open bit, so 3, 4 or 5 lanes are in play.

1. **Stage Power phrases are dropped** with Brain Drain (1) or Xtra Xtra (bit 45). The test is `HasAny(modifiers, 0x200000000001)`. So these two modifiers empty the guitar's phrase list too, not only the drums'.
2. **Lanes are remapped note by note** through a lane table that starts as the identity. Each note's lanes and each sustain's lanes are rewritten through it.
   - **Green Yellow Flip (2):** green and yellow swap.
   - **Red Blue Flip (4):** red and blue swap on Medium and above. On Easy it does nothing.
   - **Mirror Notes (16):** Easy swaps green and yellow. Medium swaps green with blue and red with yellow. Hard and Expert swap green with orange and red with blue. The flips go into the table first, so they combine with Mirror.
   - **Note Shuffle (128):** for each lane a note uses, the game draws a lane index from 1 up to the ring size minus 1 (the top is not included). It swaps that lane's table entry with the note's own lane entry only if the drawn lane has no sustain still ringing at the note's time, and either the drawn lane is higher, or it is lower and the note does not use it. The table is kept from note to note, so the mapping drifts through the song. The random source is `SquirrelNoise5`, seeded from a hash of the chart difficulty (`ComputeHash`), so one chart difficulty shuffles the same way every play.
   - **Improper Phrasing (8):** the first three notes after a Stage Power phrase that are in no phrase are counted into that phrase, and each adds one to its note total. A note inside a phrase resets the count.
3. **Double Notes (8192)** runs `ApplyDoubleNotes` (0x4CA5160); see below.
4. **Styles change**, first rule that applies: All Strums (256) makes every note a strum, else All Taps (1024) every note a tap, else All Hopos (512) every note a HOPO. Otherwise each note is judged alone: Hopos To Taps (2048) turns a HOPO into a tap, and Taps To Hopos (4096) turns a tap into a HOPO. With Note Shuffle on, a HOPO that is not turned into a tap becomes a strum when the previous note holds all its lanes. **inferred:** this avoids a HOPO on the same fret after a shuffle.
5. **Rotation.** Shift Down (`ToTheLeft`, 32), or else Shift Up (`ToTheRight`, 64), runs `ApplyRotation` (0x4CA5B10) once. Shift Down rotates by -1 and Shift Up by +1; with Mirror Notes on, the directions swap. With both set, only Shift Down applies. The open bit stays. The other lanes rotate in a ring and the top wraps to green, or green to the top. The result is cut to the ring's bits, and only the mask byte is rewritten, not the lane count.

**inferred, from the arithmetic, not run on a chart:** on Easy the ring is green, red and yellow, so a blue or orange bit falls outside it. With +1, blue lands on red and orange on yellow. With -1, blue lands on yellow and orange is cut away, which leaves an orange-only note with no lane at all.

The game's boss list uses other names for some of these. The names above are the code's enum names; the boss names belong on [tour-and-modifiers.md](tour-and-modifiers.md).

### Double Notes

`GuitarTrack.ApplyDoubleNotes` (0x4CA5160) adds one lane to some notes, in one pass over the track. It picks a pair (lane to add, lane to double) from a table indexed by the note's lanes with the open bit removed. A note with no entry is left alone. Hard and Expert double every single note and every two-lane chord. Medium doubles every single note and every two-lane chord of green to blue. Easy doubles only single green, red and yellow. Three-lane chords are never doubled.

Each cell below is "lane to add / lane to double":

| Note's lanes | Hard and Expert | Hard and Expert, Mirror on |
|---|---|---|
| green | red / green | yellow / green |
| red | yellow / red | green / red |
| yellow | blue / yellow | red / yellow |
| blue | orange / blue | yellow / blue |
| orange | yellow / orange | blue / orange |
| green+red | yellow / red | yellow / red |
| green+yellow | blue / yellow | blue / yellow |
| green+blue | orange / blue | orange / blue |
| green+orange | yellow / orange | yellow / green |
| red+yellow | blue / yellow | green / red |
| red+blue | orange / blue | green / red |
| red+orange | green / red | green / red |
| yellow+blue | orange / blue | red / yellow |
| yellow+orange | red / yellow | red / yellow |
| blue+orange | yellow / blue | yellow / blue |

| Note's lanes | Medium | Medium, Mirror on |
|---|---|---|
| green | red / green | yellow / green |
| red | yellow / red | green / red |
| yellow | blue / yellow | red / yellow |
| blue | red / blue | yellow / blue |
| green+red | yellow / red | yellow / red |
| green+yellow | blue / yellow | blue / yellow |
| green+blue | red / blue | yellow / green |
| red+yellow | blue / yellow | green / red |
| red+blue | green / red | green / red |
| yellow+blue | red / yellow | red / yellow |

| Note's lanes | Easy | Easy, Mirror on |
|---|---|---|
| green | red / green | yellow / green |
| red | yellow / red | green / red |
| yellow | green / yellow | red / yellow |

The Medium rows were checked against the order of the static constructor's arguments and a sample of offsets, not retyped one by one.

**The rule for each note:**
1. Look up the pair. If there is no lane to add, stop.
2. If the lane to add is free at the note's time (no sustain on it runs past the note), try to add it. The add is refused when a later note that starts before the doubled lane's sustain ends already uses that lane. When it succeeds, the lane joins the note and the sustain entry, and both lane counts go up by one.
3. If the lane is busy or refused, the game tries the lanes next to the lane to double, one step further each time: up first, then down (with Mirror on, down first). The first lane that is free, not already in the note and accepted ends the search.
4. After each note, every lane of its sustain entries is marked busy until that sustain ends. Only sustains make a lane busy.

The pass ignores style, so HOPOs and taps are doubled too, and the style step after it can still change them. On screen, a single note becomes a two-lane chord and a two-lane chord becomes three. An added lane on a sustained note joins that sustain and ends with it.

### The Toogle Bot

`GuitarHitLogic.UpdateBotState` (0x4C81210) plays for the player. Each update it clears the held mask, adds the lanes of every live sustain that has not ended, and, once the next note's time has come, adds that note's lanes and strums down. The normal hit logic then decides the hit, so the bot hits each note exactly at its time. When the bot's Stage Power ends, the held mask is set back to the player's own frets (`GuitarHitLogic.OnStarPowerReleased`, 0x4C809D0). While Stage Power is on, the fret event shows the bot's mask together with the player's own (`RaiseBotFretChange`, 0x4C80A90).

`GetNoteCounts` (0x4C7F930) returns the number of notes and 5 times the sum of their lane counts. What the second number is used for is **unknown**.

## Gamepad

The gamepad has guitar colours but plays like drums. Every lane of a chord is its own press, and each press is scored, counted in the streak and credited to phrases on its own. It has no strum and no whammy. A press that hits nothing is an overhit (a press that matches no note): it costs the streak, the held sustains, the current Stage Power phrase and health.

### Two pads, five buttons

There are two pads, a four-lane and a five-lane one. They are tracks 9 and 10 in [section 2](README.md#the-chart). Instrument 30 (`FourLanePad`) takes the four-lane track and 31 (`FiveLanePad`) the five-lane one. Anything else throws an error whose text says "Selection does not map a five fret instrument" (`PadTrack.Create`, 0x4CAA740).

**The buttons** (`GamepadAction`, dump.cs) are Green 0, Red 1, Yellow 2, Blue 3 and Orange 4, then Stage Power 5 and Whammy 6. A press on action *n* is chart lane *n*+1, and lane *k* is the mask bit 2^(*k*−1) (`PadLaneMask`). The pad listens like this (`GamepadHitLogic.UpdateInputState`, 0x4CA4A00):

- Actions 0 to 3 are lane buttons on both pads. Action 4 is a lane button only on the five-lane pad; the four-lane pad ignores it.
- Action 5 sets the same two Stage Power flags the guitar button sets. The pad has no tilt.
- Action 6, Whammy, is ignored. The pad gets no whammy gain.
- A button counts as pressed at the value 1.0 (the float at RVA 0x6104C08).
- With the Toogle Bot on and Stage Power active, a lane press is not recorded.

A release never makes a press. The pressed lane is cleared after each update (`GamepadHitLogic.PostHitLogic`, 0x4CA3E50).

**On the four-lane pad, buttons 3 and 4 count as blue and orange.** Where the game needs a guitar colour for a pad lane, as for the colour charms and debuffs, it converts the lane with `PadLaneExtensions.ToGuitarLaneMask` (0x4C63190). The five-lane pad maps lanes 1 to 5 to green, red, yellow, blue, orange. The four-lane pad maps lanes 1 to 4 to green, red, blue, orange, skipping yellow. So a Blue charm touches the four-lane pad's third button and an Orange one its fourth (`GetLaneBonuses`, 0x3F85B80). The arithmetic of that bonus on the pad is **unverified**. Where else the game uses this colour was not read.

### The pad chart, beyond section 2

A pad track holds two phrase lists, Stage Power phrases then solos, and no face-off or other event lists. Then come four difficulties, each an int32 event count followed by events of a time step, one lanes byte and a sustain length (`GamePadTrack.LoadFromDat`, 0x4C5C400). The sustain length is a raw count of microseconds.

**How events become notes.** An event at the same time as the last note is merged into it; the lane bits are OR-ed. The lane count adds up the set bits among the low 4 or 5 bits of each event, so two same-time events that set the same lane count it twice. Each event with a sustain adds one sustain that holds that event's lanes, not the merged chord's.

**Phrase totals count lanes.** For each note inside a Stage Power phrase, `PadTrack.Create` adds the note's lane count to the phrase's total (`PowerPhrase.TotalNotes`). Solos count the same way. So a pad phrase pays out only when every lane of every note in it is hit, as on drums. Section 1 left this open.

### Note modifiers that change a pad track

`PadTrack.Create` (0x4CAA740) applies these while it builds the track.

- **Mirror Notes (16)** reverses a lane table: `[8,4,2,1,16]` on four lanes and `[16,8,4,2,1]` on five. Each note's lanes go through that table even when Note Shuffle is off.
- **To The Left (32) and To The Right (64)** rotate every note mask and sustain mask by one lane (`PadTrack.ApplyRotation`, 0x4CAA410). To The Left gives -1, or +1 with Mirror on. To The Right gives +1, or -1 with Mirror on. With both set, only To The Left applies. A positive rotation moves lane *k* to lane *k*+1 and the last lane wraps to lane 1; a negative one moves the other way.
- **Note Shuffle (128).** For each lane in a note, the game draws a lane with `SquirrelNoise5.Next(0, N)`. It swaps the two table entries only if the drawn lane's last sustain has ended by this note's time, and either the drawn lane is higher, or it is lower and not in the note. The note's new mask is built from the table. The first sustain of the note that holds the lane takes the same new lane, and that lane is then busy until the sustain ends. The table is never reset, so the mapping drifts through the chart. What the seed is made from is **unverified**.
- **Improper Phrasing (8)** adds up to three notes after a phrase, that lie in no phrase, to the phrase before them, and that phrase's total grows by their lane count.
- **Brain Drain (1) and Xtra Xtra** empty the Stage Power phrase list.
- **Green Yellow Flip (2) and Red Blue Flip (4)** change nothing on a pad.

### Matching a press

**A press hits one lane of one note.** The lane must still be unhit in the note (`GamepadHitLogic.CanNoteBeHit`, 0x4CA3600). That is the whole test. A chord is hit lane by lane, in any order, and each lane press is graded on its own time. The note is done when no lane is left (`BaseHitLogic<PadNoteGroup>.HitNote`, 0x3F88120).

**The scan** (`GamepadHitLogic.UpdateHitLogic`, 0x4CA4640) walks from the current note:
1. A note past its window is missed, and the walk ends.
2. With no press, or a note whose window has not opened, the walk ends.
3. If the pressed lane is in the note, it is hit. Every earlier unhit note is missed first (`TryToSkipPreviousNotes`, 0x3F9C8F0).
4. Otherwise, with a streak running or at the chart's first note, the walk ends. With no streak, it moves to the next note.

This is the guitar's skip-ahead rule from section 5. Each queued input runs its own update (`Engine<PadNoteGroup>.UpdateInputs`, 0x1C54280), so a chord's presses are handled one at a time.

**The pad window does not shrink.** The pad's window class returns its full 90 ms early and 70 ms late sizes whatever the neighbouring notes are (`BaseTimingWindow.UpdateTimingWindow`, 0x4C9E320, with the pad's `DefaultTimingWindow`). Only song speed scales it.

**A press that hits nothing is an overhit.** `UpdateHitLogic` then calls `BaseSustainHitLogic<PadNoteGroup>.Overstrum` (0x3FD2760). It breaks every live sustain, resets the streak, switches off the current note's Stage Power phrase, takes health (`HealthBar.LoseHealthOverhit`), adds 1 to the overstrum count (`EngineStats` +0x50), marks the current section as having an overhit (`SectionStats.Overhit`) and raises the overhit event. Three cases cost nothing:
- The current note is the chart's first note.
- Every note is done and no sustain is ringing.
- The button was already held before this press and a live sustain uses its lane (`UpdateHitLogic`, 0x4CA4640, tests the held masks at +0xEC and +0xE8 before it calls `Overstrum`).

Whether a pad overhit also makes the next hit Okay, as the drum overhit does, was not looked for.

### Scoring, streak and phrases per lane press

The pad calls `HitNote` once per lane press, with a mask made from the one pressed lane (`_currentHitLane`, +0xF4; read in `UpdateHitLogic`, 0x4CA4640). So everything `HitNote` does happens once per lane, not once per chord:

- **Score.** `GamepadHitLogic.GetScoreForNote` (0x4CA37E0) pays the base 50 plus the colour bonus of the lane hit. It has no lane-count factor, and it runs per press, so a three-lane chord pays three separate 50s, each at the multiplier of its own moment.
- **Streak.** `GetStreakForNoteHit` (0x4CA3AE0) gives 1 per press, so a three-lane chord adds 3, and the multiplier can step up in the middle of a chord.
- **Stage Power phrases.** Each press in a phrase credits the phrase once. One missed lane switches the phrase off (`MissNote` calls `DisablePhrase`).
- **Misses.** A missed note counts one miss per lane left unhit (`BaseHitLogic.MissNote`, 0x3F8AA50), resets the streak and switches off its phrase.
- **Judgements.** `GetNoteCounts` (0x4CA36C0) returns the total lanes and 5 times that, and each hit adds (grade + 1) times the lanes hit. So a Judgements score counts 5 per lane, as on drums.

*Worked example (defaults, no modifiers).* A three-lane chord comes after 8 notes of streak. The first press makes the streak 9 and pays 50 × 1 = 50. The second makes it 10, the multiplier 2, and pays 100. The third makes it 11 and pays 100. The chord paid 250.

**Solos.** A pad solo pays 100 for each `HitNote` call that hits a solo note, paid once at the end with no multiplier, as on drums (`SoloPhrase.AddHit`, 0x4C99510; `FinishSolo`, 0x3F83110). Misses and overhits take nothing off it. It is paid when the solo's last note is hit or missed (`TryFinishSolo`, 0x3F9B430). With one lane per call, as read above, that is 100 per lane.

### Sustains on the pad

**Each held lane is its own live sustain.** When a press hits a note with sustains, `StartSustain` (0x3FD6F80) starts one live sustain for each lane that both the press and a sustain share. A chord is hit one lane at a time, so each lane press starts its own. A lane keeps its sustain while its button is held (`GamepadHitLogic.IsSustainHoldable`, 0x4CA3DE0).

**Every live sustain is paid on its own** (`BaseSustainHitLogic<PadNoteGroup>.UpdateSustains`, 0x3FDABB0). Each update adds up the running points of the sustains still held. A sustain that ends, bursts or drops is banked. Its points are `Math.Ceiling(multiplier × ticks held ÷ (resolution ÷ 25) + base)` (`CalculateSustainTotalScore`, 0x3FC9930), so a quarter note held pays 25 at 1x. Nothing in that path depends on the chord's size: a sustain on three lanes pays 75 per quarter note at 1x. The burst point is a sixteenth note before the end, and a released sustain gets 20 ms of grace (`SUSTAIN_DROP_LENIENCY_LENGTH`, set in 0x3FDDE90), the same numbers section 4 gives.

**A multi-lane sustain pays more than the star thresholds count.** The pad's base score adds 50 per lane for notes, which matches play. But it adds each sustain only once, at 25 per quarter note rounded up (`TrackExtensions.CalculateBaseScore<PadNoteGroup, PadSustain>`, 0x1265F20), because the pad's `HasFretLeniency` is false and the per-lane branch is skipped. Play pays that sustain once per lane. So a two-lane sustain pays twice what the base score counted, and the star thresholds are set from the smaller number. Whether any pad chart has a multi-lane sustain was not counted.

### Stage Power on the pad

The pad's Stage Power button works like the guitar's ([section 1](README.md#1-star-power-stage-power)). The pad has no activation note and no whammy gain. `PadFactory.CreateStarPowerProvider` (0x4CAA0C0) makes no provider in Practice or in Judgements mode, so the pad has no Stage Power there, like the drums.

## Vocals

Vocals score sung time, not notes ([section 4](README.md#4-scoring)). This section says how the engine decides that singing is correct, how a phrase is rated, and the exact Stage Power rule. The track's file layout is in [section 2](README.md#the-chart).

A pitch here is held in tenths of a semitone (the code's `MidiTenths`): 10 × the MIDI note number, so one unit is 10 cents. Times are microseconds (µs).

### What the engine receives

**One number per input.** Each input carries a pitch in tenths, or -1 for silence; a Stage Power button press arrives in the same slot as the value 3 (`VocalsHitLogic.UpdateInputState`, 0x4C7DC80). A pitch turns "singing" on and stores the pitch. A -1 turns it off and clears the pitch. Any value other than 3 and -1 is taken as a pitch, so there is no separate percussion input. Bots and remote players are skipped: `UpdateHitLogic` (0x4C7D530) returns at once for them.

**Notes are built from the note line.** Each "voice on" point is paired with the point after it. The note runs from the first point to the second, and its pitch is a straight line between their two pitches, rounded to a tenth (`VocalsEngineTrack.Create`, 0x4C74EB0; `VocalEngineNote.GetInterpolatedPitch`, 0x4C73370). A note whose lower pitch is 0 is a talkie (spoken), and one whose lower pitch is 1 is a clappie, a percussion note (`get_IsTalkie` 0x4C735D0, `get_IsClappie` 0x4C73500).

**Unpitched Only (65,536)** rewrites every note that is not a clappie to the talkie pitch 0 (`VocalsEngineTrack.Create`), so every sung note passes the pitch test.

### Is the pitch correct?

**The sung pitch must be a singable note and close enough to the chart.** Rounded to a MIDI note, it must be from 36 to 84, or it fails (`VocalsDifficultySetting.IsPitchCloseEnough`, 0x4C747F0; `SpecialPitches.IsValidSingingNote`, 0x4C49D80). Then `|charted − sung|` must be within a tolerance set by the difficulty:

| Difficulty | Tolerance (tenths) | Cents |
|---|---|---|
| Beginner | 60 | 600 |
| Easy | 60 | 600 |
| Medium | 40 | 400 |
| Hard | 20 | 200 |
| Expert | 10 | 100 |
| Expert+ | 10 | 100 |

The Beginner row is read from `QuickplaySettings..cctor` (0x4C70930). The other rows rest on the constant names in dump.cs, because the constructor's decompile stops after the first setting, so they are **unverified**. The settings are picked by difficulty, 0 Beginner to 5 Expert+ (`VocalScoringConstants.GetVocalDifficultySetting`, 0x4C743F0). So Expert+ has its own, tighter settings, although vocals have only one chart.

**The song's tuning moves the chart first.** The tuning in cents is multiplied by 0.1 and added to the charted pitch, then rounded to a whole tenth, halves away from zero. A song tuned −50 cents asks for notes 5 tenths lower.

**Octave does not matter.** If the sung pitch is more than the tolerance above the chart, the engine moves it down 12 semitones as often as needed; if below, it moves it up. Then it measures. The Octave Enforcement modifier (524,288) turns this off (`VocalsHitLogic.IsPitchCloseEnoughForDifficultyChosen`, 0x4C7A0D0). A separate octave shift, used for the pitch the screen shows, changes only after the same shift has been needed for more than 500 ms (`FindCandidates`, 0x4C77F00; `GetOctaveAdjustedSungPitch`, 0x4C791B0). It is not what the pitch test compares.

**Talkies, clappies and Karaoke skip the test.** A talkie or clappie counts as correct for any sound at all. In Karaoke mode (`GameplayType` 3) the test always passes.

### The timing window

The window is one size per difficulty, the same before the note's start and after its end (`VocalsFactory.CreateTimingWindow`, 0x4C75E50). It opens at the note's start minus the size and closes at the note's end plus the size (`BaseTimingWindow..ctor` 0x4C9E410, `IsNoteInWindow` 0x4C9E1E0, `IsNoteMissed` 0x4C9E2A0). The vocals window does not shrink for close notes; its size is the full value times a scale that starts at 1.0. Section 5 left the sizes open. They are:

| Difficulty | Each side | In µs |
|---|---|---|
| Beginner | 0.6 s | 600,000 |
| Easy | 0.5 s | 500,000 |
| Medium | 0.45 s | 449,999 |
| Hard | 0.4 s | 400,000 |
| Expert | 0.35 s | 349,999 |
| Expert+ | 0.3 s | 300,000 |

The µs values are cut to a whole microsecond: `Microseconds.FromSeconds` (0x4C3EA50) truncates, and the constants are floats, so 0.45 and 0.35 land one microsecond short. The Beginner row is read; the other rows are **unverified**, for the reason the pitch table gives.

### Rating a phrase

**A phrase is rated when it ends, from the share of its sung time that was correct.** While the player sings correctly, the engine stores stretches of time. At the end, the correct time, capped at the phrase's sung-note time, is divided by that sung-note time (`PhraseScoreInformation.GetPlayerPhrasePercentage`, 0x4C6D280).

**The game has a rests penalty, but it appears never to apply.** The machine code at the end of that method gives `final = max(0, correctShare − min(restsToNotesRatio, 1.0) × restsFraction)`, where `restsFraction` is the time sung during rests, minus an allowance, divided by the phrase's rest time. But nothing was found that ever adds to the time sung during rests: the method meant to update it is empty (`PhraseScoreInformation.UpdateOversinging`, its bytes a bare return), and every store found writes zero. So in this build singing during rests appears to cost nothing, and the final percentage is the correct share (**inferred**). The allowances are 2.5 s for Beginner (read) and, by the constant names, 2 s Easy, 1.5 s Medium, 1.25 s Hard and 1 s Expert and Expert+ (**unverified**).

For the same reason, the rule that oversinging inside a phrase resets the streak never fires (**inferred**). It exists: when the player sings with no note in the window, the engine raises an "oversinging" event and, the first time a phrase is marked oversung, calls `ResetStreak` (`SelectFromCandidates`, 0x4C7B8B0). Nothing in the vocals engine sets that mark.

**The ratings** (`VocalsDifficultySetting.GetPhraseJudgementFor`, 0x4C74710): at or above Perfect gives Perfect, at or above Great gives Great, at or above Good gives Good, at or above Okay gives Okay, and below Okay is a miss.

| Difficulty | Okay | Good | Great | Perfect |
|---|---|---|---|---|
| Beginner | 35% | 40% | 45% | 50% |
| Easy | 45% | 50% | 55% | 60% |
| Medium | 55% | 60% | 65% | 70% |
| Hard | 65% | 70% | 75% | 80% |
| Expert | 75% | 80% | 85% | 90% |
| Expert+ | 80% | 85% | 90% | 95% |

The Beginner row is read from the constructor. The other rows rest on the constant names (`VOCAL_PERCENTAGE_CORRECT_FOR_*`) and are **unverified**.

### What a phrase hit and miss do

`EndPhrase` (0x4C779B0) rates the phrase, banks its points, then calls `MissPhrase` for a miss and `HitPhrase` for anything else.

- **Points are kept either way.** The phrase's pending points are committed before the hit-or-miss split (`CommitPendingScore`, 0x4C77560), so a missed phrase keeps what was sung in it.
- **Streak.** A hit adds 1 to the streak, through the run modifiers' streak hook (`HitPhrase` 0x4C79590, `IncreasePhraseStreak` 0x4C79C10). The vocal engine steps the multiplier every 1 streak instead of every 10 (`VocalsFactory.CreateEngineConfig`, 0x4C75AE0). So vocals reach 4x after 3 phrase hits.
- **Stage Power.** If the phrase's last note lies in a Stage Power phrase, `StarPowerProvider.CompletePhraseHit` (0x4CAC9D0) adds the usual 2 measures. It takes no rating, so an Okay pays the same as a Perfect.
- **Crowd energy.** A hit sends the phrase gain and a miss sends minus the phrase loss (`MissPhrase`, 0x4C7A370), through `HealthBar.SendSharedSingersHealthChange`. `Band.OnSingerCrowdEnergyUpdated` (0x4C53B20) divides the change by the number of singers, truncating, and gives each singer's health that share. A share of 0 does nothing. So a gain of 5 shared by two singers gives each 2.

Crowd energy per phrase:

| Difficulty | Gain on hit | Gain on hit during Stage Power | Loss on miss |
|---|---|---|---|
| Beginner | 10 | 25 | 5 |
| Easy | 10 | 20 | 8 |
| Medium | 10 | 15 | 10 |
| Hard | 5 | 15 | 15 |
| Expert | 5 | 10 | 15 |
| Expert+ | 5 | 10 | 15 |

The Beginner row is read; the others rest on the constant names (**unverified**). `HitPhrase` sends the plain gain. Whether anything sends the Stage Power column is **unverified**: its getter shares an address with unrelated getters, so a search by name cannot rule a reader out.

### Scoring details

Section 4 gives the rule of 400 points per second sung. The details:

- **Rounding.** A stretch pays `(µs ÷ 1,000,000) × 400 × multiplier`, in doubles (`TrackExtensions.CalculateScore`, 0x4C4CB90). The phrase's stretches are summed and rounded to a whole number, halves away from zero (`PhraseScoreInformation.CalculatePendingScore`, 0x4C6BAB0).
- **The multiplier of each moment.** When the multiplier changes, the engine closes the stretch and starts a new one (`BankSingingTime`, 0x4C6B930). In Judgements mode the multiplier is fixed at 1.0 (`SingingNote`, 0x4C7C570).
- **Clappies pay 200 each** (`PhraseScoreInformation.CalculateClappieScore`, 0x4C6BAA0). Any voiced sound in the window hits one.
- **The base score** for star thresholds is 200 per clappie plus the sung-note time in seconds × 400, rounded, summed over the phrases (`VocalEngineLyricPhrase.CalculatePhraseBaseScore`, 0x4C725E0; `VocalsHitLogic.CalculateBaseScore`, 0x4C76FE0).
- **Accuracy** on the results is `(Perfect + Great × 0.9 + Good × 0.8 + Okay × 0.7) ÷ (all rated phrases, misses included)`, rounded to two decimals (`VocalScoringConstants.GetAccuracyPercentage`, 0x4C742B0; the weights are floats read from the file).

**A phrase of only clappies is rated by hits.** Its rating is clappies hit ÷ clappies, through the same thresholds, and a zero is raised to Okay, so it is never a miss (`GetJudgementResultForPhrase`, 0x4C6C310). `HitPhrase` then returns at once for it: no streak, no Stage Power and no crowd energy.

**AutoClap (262,144)** hits every clappie for the player as time passes it (`VocalsHitLogic.AutoClap`, 0x4C76DF0).

*Worked example (Expert, no modifiers; the Expert 75% and 85% thresholds are **unverified**, as the table says).* A phrase has 4.0 s of sung notes. Okay needs 75% of that, 3.0 s of correct singing. A player sings correctly for 3.5 s at a steady 2x. The stretch pays round(3.5 × 400 × 2) = 2,800. 3.5 ÷ 4.0 is 87.5%, so the phrase is rated Great. The streak rises by 1, and the next phrase is sung at 3x. The phrase adds round(4.0 × 400) = 1,600 to the base score.

### The Stage Power rule in full

[Section 1](README.md#1-star-power-stage-power) gives the outline. Each update outside Karaoke, `VocalsHitLogic.UpdateHitLogic` (0x4C7D530) does this:

1. It clears the provider's "button held" flag.
2. It runs a request clock only while a power window is active and the player is singing, or the Stage Power button is down, or the AutoStagePower modifier (131,072) is on. Otherwise the clock resets.
3. The clock also needs the meter to allow a deploy (`CanActivate`: at least half a bar, Stage Power off) and no request already waiting. Otherwise it resets.
4. With AutoStagePower or the button, the request is made at once. Otherwise the player must sing without a break for 550 ms (`STAR_POWER_REQUEST_SINGING_TIME`, 550,000 µs, set in 0x4C7E550). One update with no pitch resets the clock.
5. When the power window has ended and a request is waiting, the engine sets "button held", which deploys Stage Power.

**"Singing" means any voiced sound, right or wrong.** The test reads the singing flag, which any pitch sets. So humming a wrong note for 550 ms inside a window makes a request.

**Stage Power phrases come from their own list.** `VocalsEngineTrack.Create` builds them from the chart's power-phrase spans (`VocalsTrack.PowerPhrases`, +0x38), not from the phrase type byte. It does this only when Stage Power is on for the track and the No Score modifier is off.

**Karaoke** has no request clock. After a hit on a Stage Power phrase, if Stage Power can start, the request is raised at once (`HitPhrase`, 0x4C79590).

**The Karaoke settings** are one fixed set, whatever the difficulty (`KarokeSettings..cctor`, 0x4C694E0, all read): window 0.5 s each side; ratings Okay 45%, Good 45%, Great 55%, Perfect 60%; crowd energy gain 10, Stage Power gain 25, loss 10; rests allowance 1.5 s. Its pitch tolerance of 90 tenths is never used, because Karaoke skips the pitch test. Because Okay and Good are both 45%, a Karaoke phrase at 45% or more is Good, and Okay never happens.

**Constants nothing seems to read.** dump.cs lists `REQUIRED_JUDGEMENT_FOR_STAGE_POWER_GAIN = 3` (Great), `STAGE_POWER_ACTIVATION_ENERGY = 0.2` and `ROUND_PHRASE_SCORE_UP_TO_NEAREST = 100`, and a `RoundFinalPercentage` method with no caller found. `HitPhrase` never compares the rating, so the "Great is needed" constant does not match what the game does. A compiler can inline a constant, so "nothing reads them" is **inferred**.

### Lyrics on screen

**A lyric goes into a phrase, not onto a note.** `AssemblePhrases` (0x4C76410) puts each lyric into the first phrase whose end is not before the lyric's time. A lyric past the last phrase logs "Lyric found beyond end of phrase markings". Nothing ties a lyric to a note for scoring.

**Joining syllables** (`VocalEngineLyricPhrase.AddLyric`, 0x4C71AE0). An empty lyric is ignored, and a lyric that is exactly `+` is skipped. A space goes before each new lyric unless the previous one ended in `-` or `=`. When a lyric ends in `-` or `=`, its `-` characters are deleted (`Replace("-", "")`) before the clean-up below.

**The character clean-up** (`VocalsEngineTrack.ReinterpretSpecialCharacters`, 0x4C759C0), read from the machine code: `_` becomes an apostrophe, `^` is deleted, `=` becomes a hyphen, and `§` becomes a tie-mark picture (`<sprite name="Undertie">`). So a lyric ending in `-` joins the next syllable with no hyphen, and one ending in `=` joins it and shows a hyphen.

### Key signatures

A key-signature entry is a start time, an end time (both µs) and a key byte (`KeySignatureChange..ctor`, 0x4C3D360). The byte is 0 to 11 for C major to B major and 12 to 23 for C minor to B minor; the root is the value mod 12 and `IsMinor` is "above 11" (0x4C3D370). `IsNoteInTonicTriad` (0x4C3D4A0) is true for the root, the third and the fifth. Only the vocal stave drawing calls these (`RebirthClient.VocalStaveLines`), so the key changes no score or judging (**inferred** from that search). The scale intervals sit in data the decompile does not show, so that they are the usual major and natural-minor steps is **unverified**.

## Drums

The main page already holds the drum rules that change a path: the overhit and Stage Power in [section 1](README.md#1-star-power-stage-power), the squeeze timing in [its subsection](README.md#exactly-when-stage-power-starts-and-ends-on-drums), fills in [section 3](README.md#3-activations-drum-fills), scoring and solos in [section 4](README.md#4-scoring), and matching and rolls in [section 5](README.md#5-the-hit-window). This section adds the rest: how a hit reaches the engine, what the extra chart lists do, and what accent and ghost notes do.

A drum lane number is 0 kick, 1 snare (the input calls it RedPad), 2 yellow pad, 3 blue pad, 4 green pad, 5 yellow cymbal, 6 blue cymbal and 7 green cymbal (`DrumLane` and `DrumsAction`, dump.cs).

### From a pad hit to the engine

**Drums have 8 inputs, all hits.** `DrumsAction` holds the eight lanes above and nothing else. There is no hi-hat pedal input, no Stage Power button and no velocity input.

**A hit becomes one timed press.** Each pad handler calls `PlayerInputs.HandleGameplayDrum` (0x49A6600) with its lane. A press is queued only when the control newly goes down; a release sends nothing. So a held pad sends one press, not a stream. The press is stamped with the input callback's time.

**Velocity is ignored.** `DrumsHitLogic.UpdateInputState` (0x4CA3330) acts on any non-zero value and never reads the value again. A soft MIDI hit, a hard one and a keyboard key all count the same. Nothing grades velocity or detects accents and ghosts from input.

**Lefty Flip remaps the lanes before the engine.** `FourLaneDrumsController.QueueInput` (0x4BEA800) reads the profile's `LeftyFlip` and, when it is on, changes the lane:

| Pad pressed | Lane the engine gets |
|---|---|
| Kick | Kick |
| Snare | Green pad |
| Yellow pad | Blue pad |
| Blue pad | Yellow pad |
| Green pad | Snare |
| Yellow cymbal | Blue cymbal |
| Blue cymbal | Yellow cymbal |
| Green cymbal | Green cymbal |

The chart's notes are not mirrored. So Lefty Flip is not only a drawing option on drums (the main page's [Lefty Flip and Colour Shuffle](README.md#lefty-flip-and-colour-shuffle) says the same): it maps a physical pad to a different lane. It changes no path, because the drawn highway is mirrored to match (the drawing code was not read, so that part is **unverified**).

**Four-lane drums fold cymbal presses at input too.** In the same method, when the profile's instrument is `FourLaneDrums`, a cymbal press (5, 6 or 7) becomes its pad (2, 3 or 4). Pro drums keep cymbals. Lefty Flip runs first and the fold second. This is the input side of the chart fold in section 2.

**When a press is dropped.** `QueueInput` first lifts a too-early time (`Engine.ClampInputTime`, 0x1C470C0): if the engine's current time is at or past its furthest update time, an input older than the current time is given the current time. Then, for a bot, it queues nothing. Otherwise it drops an input older than the furthest update time ("Input during rewind. Ignoring") and queues the rest. **inferred** from those two reads: in a normal run every input is lifted to at least the current time, so nothing is dropped. The drop fires only when the engine runs behind its furthest time, which is a rewind, as when Practice jumps back.

**MIDI.** A MIDI kit is an input device from the third-party "Minis" package. The game's own MIDI code only pairs a device (`InputManager.MidiInputListener`, 0x497E820; `Profile.PairedMidiDevice`) and picks a control scheme (`SetPlayerMidiScheme`, 0x4980F70). A paired kit's hits arrive as the same eight inputs. Which MIDI note maps to which pad is in the game's input assets, not in code (**unverified**: not unpacked).

### The chart lists the main page does not detail

**The flags list.** Section 2 says a last list sets flags on Expert notes. It is an int32 count, then for each entry a time step and a flags byte (`FourLaneDrumTrack.LoadFromDat`, 0x4C5AE10). For each entry the loader walks forward through the Expert notes to the first note at or after the running time, stores the byte as that note's flags, and steps past it. The byte replaces what was there. Two entries at one time flag two different notes. Only Expert notes are touched. The bits are `PlusKickOnly` 1, `NonPlusKickOnly` 2 and `Flam` 4 (`DrumFlags`).

**The three animation lists.** After the eight phrase lists come three lists for the stage drummer, each an int32 count, then a time step and a payload per entry:

| List | Payload | What it drives |
|---|---|---|
| Body animations | a `DrummerBodyAnimationType` byte and a float speed | which body clip the drummer plays |
| Leg animations | a `DrummerLegMode` byte (Off 0, Auto 1, ForceLeft 2, ForceRight 3, PlayLeft 4, PlayRight 5, CloseLeft 6, OpenLeft 7) | what the legs do |
| Hi-hat animations | a `DrummerHihatMode` byte (Close 0, Open 1, Chick 2, Splash 3) | what the hi-hat foot does |

They change no score, phrase, fill or path. `DrumTrack.Create` (0x4C9F020) builds the engine's drum track without them. They are not part of the chart hash (`FourLaneDrumTrack.ComputeHashes`, 0x4C5A7A0, hashes the phrase lists and the notes only). But they do count for emptiness: a drum track with only animation entries is not empty (`FourLaneDrumTrack.IsEmpty`, 0x4C5AC10).

The venue's drummer reads them (`ChartDrummerAnimationController`, 0x4C24FC0). It always reads the Expert notes for the drummer's kicks and hi-hats, whatever difficulty the player picked. In Auto leg mode, an ordinary kick goes to the right foot and a kick flagged Expert+ only goes to the left (`ProcessKicks`, 0x4C16D40).

### Accent and ghost notes

**They change only how a note is drawn.** The note's dynamics byte holds an accent bit and a ghost bit per colour (`DrumDynamicsMask`): bits 0 to 3 accent the snare, yellow, blue and green, and bits 4 to 7 ghost them. A cymbal shares its pad colour's bits, the kick has none, and accent wins when both are set (`DrumNoteGroup.GetDynamics`, 0x4C9ECB0). No `DrumsHitLogic` method reads dynamics. So accent and ghost change no score, streak, health, grade, multiplier or phrase credit. Only the drawing code (`GetLaneStyle`, 0x4C9ED80) uses them.

**The results never count them on drums.** `DrumsHitLogic.AddNoteStatEvents` (0x4CA13A0) builds each lane's statistics record with a dynamics value of 0. The results screen counts ghost and accent notes from that field, so its ghost and accent counters stay 0 on drums, whatever the chart holds.

**The flam statistic is unreliable.** The same method marks a record as a flam by comparing a lane mask with a colour code, two different numberings. It can be true for the wrong lane (the blue pad's mask 8 equals yellow's colour 8). This is **inferred** from comparing the two codes, and it feeds one statistic only.

### Modifiers the drum track tests

`DrumTrack.Create` (0x4C9F020) tests four modifiers. Brain Drain and Xtra Xtra empty the Stage Power phrase list, and No Kicks is in [No Kicks](README.md#no-kicks). The other two:

- **No Dynamics (32,768)** writes every note's dynamics byte as 0, which only changes the drawing.
- **Improper Phrasing (8)** counts up to three notes after a phrase, that lie in no phrase, into the phrase before them. The phrase's total grows by their lane count. That those extra lanes must then be hit for the phrase to pay is **unverified**.

The quickplay drum menu offers only No Kicks (`NoteModifierSets..cctor`, 0x4C6AD00, read from the binary), so a quickplay player cannot turn these two on. Whether a tour sets them was not looked for.

**AutoStagePower appears to do nothing on drums (inferred from a search).** The only code found that tests its bit is the vocals Stage Power rule. A search of the decompile found no drum reader, and the menu does not offer it. A test in a method the decompile does not show would be missed.

### What changes the streak gain on a drum hit

`DrumsHitLogic.GetStreakForNoteHit` (0x4CA1A50) starts at 1 and passes the value through every active run modifier in turn (`RunActorNoteStatFunction`, 0x15F8780), in the order: the single actor, then Inspirations, Consumables and Crowd Desires. Three modifiers change it:

| Modifier | What it does to the gain |
|---|---|
| Double Time (`InspireDoubleTime`, 0x4CBD530) | adds 1 on every hit |
| Hyperdrive (`InspireHyperdrive`, 0x4CBEED0) | adds 1 while Stage Power is on |
| Strike Bowler (`InspireStrikeBowler`, 0x4CC1450) | on every 10th hit in a row, adds 5 and restarts the count |

These bodies are shared with the guitar and pad, so the rule is the same on every instrument. With Double Time and Strike Bowler, a hit gains 2, and every 10th Strike Bowler hit gains 7. Section 4's modifier table does not list Strike Bowler.

### The rest of the drum hit logic

Section 5 cites the main drum methods. The others, and the details section 5 leaves out:

- **`UpdateHitLogic` (0x4CA3080)** walks the notes in order. A note past its window is missed, and one miss ends the walk. A note not yet in its window, or no press, also ends it. A note the press matches is hit. After the walk, a press that hit nothing is an overhit, **even when the walk ended on a miss**.
- **`CanNoteBeHit` (0x4CA15C0)** is true when the pressed lane is still unhit in the note, or is the note's flam lane.
- **`UpdateBotState` (0x4CA2F40)** presses the highest-numbered lane of the next note, or its flam lane, once the note's time comes.
- **`PostHitLogic` (0x4CA2A50)** clears the press, then runs the shared base method (0x3F55C60), which calls each run modifier's time-update hook. No drum-only rule lives there.
- **`RunInstrumentActorNoteHit` (0x4CA2A90) and `RunInstrumentActorNoteMiss` (0x4CA2C50)** run the run modifiers' hooks on each hit and each miss.
- **The roll helpers** `IsCurrentTimeInTremoloLane` (0x4CA2230), `IsNoteInTremoloLane` (0x4CA22C0) and `IsMaskInTremoloLaneAtTime` (0x4CA2270) wrap `TryGetTremoloLaneAtTime`. The mask forms are true only when the whole mask lies inside the roll's lanes.
- **`IsCymbal` (0x4CA2260)** is true for lanes 5, 6 and 7. **`GetBitIndex` (0x4CA1630)** returns the lowest set bit's index, or -1.

**The drum controller** (`FourLaneDrumsController`) builds the track and the engine (`Initialize` 0x4BE9AB0, `CreateEngine` 0x4BE9710). It does nothing of its own on a miss or an overhit: those handlers share an empty body. It also holds a second "validation" engine and track that no decompiled method creates; where they come from is **unknown**.

## Still open

These are what the check files leave open for the four areas.

**Guitar and bass**
- What the fret-position and active-instrument lists are for, and whether anything reads them.
- The chord, HOPO, tap, "starts while a sustain rings" and "more than one sustain entry" chart counts were not recounted.
- What the second number from `GetNoteCounts` is used for.
- The five unnamed helpers in the sustain and miss paths (`FUN_18054D660`, `FUN_18054D780`, `FUN_18054D980`, `FUN_18054DB20`, `FUN_18054DF40`) have no decompiled body, so the burst test they make and the exact pay arithmetic in that path are unread there.
- Whether the chart's own sustain flag byte is read by a raw offset somewhere.
- That the player sees the second five-fret track labelled "bass".

**Gamepad**
- What the Note Shuffle seed is made from.
- The colour-bonus arithmetic for pad lanes.
- How many pad charts have a sustain on more than one lane, which decides whether the star thresholds are ever too low.
- Whether a pad overhit makes the next hit Okay.
- The pad bot, pad run modifiers and the highway colours were not read.

**Vocals**
- The pitch, window, rating, allowance and crowd-energy rows other than Beginner rest on constant names, not on read code.
- The scale intervals behind `IsNoteInKey`.
- The value of the Stage Power multiplier term on vocals.
- Whether anything sends the "gain during Stage Power" crowd energy.
- What applies the Judgements-mode constants 0.25, 0.5, 0.75 and 1.0.
- Whether a Karaoke miss costs crowd energy: one line seen in passing suggests it does not, but it was not traced.
- Harmonies, the display classes and the octave candidates were not read.

**Drums**
- Which MIDI note maps to which pad.
- Whether a tour or campaign sets No Dynamics, Improper Phrasing or AutoStagePower on drums.
- Whether `ProcessKicks` is the only visual reader of a drum flag.
- Where the controller's validation engine is created.
- Why the chart hash and the emptiness test handle four difficulty slots, and how Expert+ maps onto them.
- What the tour bookkeeping in the shared `PostHitLogic` does.
