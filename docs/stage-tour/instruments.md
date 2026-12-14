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

**The chart's sustain flag has no effect.** Each sustain entry has a flag, `HasFretLeniency` (byte +2 of `GuitarSustain`), which the loader sets for overlapping notes. But `StartSustain` (0x3FD7B30) builds every live sustain with the flag set to true, whatever the chart says. No code in the decompile was found to read the chart's own byte by name; a read by raw offset in an unread method is not ruled out.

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

The note and phrase totals were checked. The chord, HOPO, tap and "starts while a sustain rings" rows come from the scout's script; the checker read the script but did not recount them, so those rows are **unverified**.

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
