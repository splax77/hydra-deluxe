# Stage Tour: data and saves

This page covers two things the game keeps on disk. The first is the song data: the chart tracks the [README](README.md) does not decode, the song catalogue (the manifest) and how the song list is built from it. The second is the save file, `progression.bin`: best scores, experience points (XP), levels, quests, rewards and achievements. It ends with the results screen and the leaderboard screens, which read and write those records.

Where the song files are, how they are decrypted, the compiled chart layout and the vocals track are in [section 2 of the README](README.md#2-song-data-charts-and-audio). This page does not repeat them.

Every claim comes from the game's decompiled code in `C:\Users\Patrick\Downloads\StageTour-decomp`, as the README's [Where this comes from](README.md#where-this-comes-from) says. Two waves of scouts read it on 2026-12-13, and a fresh checker tried to disprove each scout's claims against the code. Their files are `findings\pass5-chart-format-check.md`, `findings\pass6-chart-format-check.md`, `findings\pass5-progression-check.md` and `findings\pass6-progression-check.md`. Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`). A claim marked **inferred** follows from code that was read but was not itself read line by line. A claim marked **unverified** is a scout's reading that no checker confirmed. A claim marked **unknown** was looked for and not settled.

Counts over the shipped songs come from the checkers' own runs over the decrypted manifest in the work folder. No song text, chart or lyric is copied here.

## 1. Reading the song file

### The reading helpers

Every compiled track is read with one small reader, `CompiledReader`. It holds a byte pointer, a length and a position. `ReadInt32` and `ReadFloat` take 4 bytes, and `ReadInt64` takes 8 (`CompiledReader.ReadInt32` 0x4C57850, `ReadInt64` 0x4C578F0, `ReadFloat` 0x4C577B0). Reading past the end throws.

A string is a 7-bit length and then that many UTF-8 bytes (`CompiledReader.ReadString`, 0x4C57990). A "7-bit" number is the variable-length integer the README describes: 7 bits of value per byte. `ReadString` does not check the length against the bytes left in the buffer.

`Read7BitEncodedInt` (0x4C575E0) reads at most 5 bytes. Bytes 1 to 4 carry 7 bits each. The 5th byte must be below 0x10, or the reader throws "LEB value exceeds max allowed". The result is a 32-bit signed number. Every time difference is widened from that number before it is added to a running time in microseconds.

**Phrase lists.** The README says a phrase is stored as a start, measured from the previous phrase's end, and a length. The code confirms it (`CompiledConstants.LoadPhraseList`, pair form, 0x4C57430). An int32 count comes first. Each phrase is then a gap and a length, both 7-bit. The phrase starts at the running time plus the gap and ends at its start plus its length. The running time then moves to that end. Every list starts its running time at 0. A second form (0x4C57300) holds plain times: an int32 count, then one difference per time, each added to the running time.

### The song file's header

The README gives the song file's magic, version and three sections. The header reader adds three rules (`SongFile.ReadHeader`, 0x4C48CA0). A wrong magic throws "Magic incorrect". A wrong version throws "Invalid version". A section counts as empty when its position is below 0 or its length is below 1 (`SongFileSection.get_IsEmpty`, 0x4C48C80). So the file is 8 bytes of magic and version, then 48 bytes of section table (three position and length pairs, each an int64), then the sections.

### How a song is loaded for play

A `SongNode` holds one song: its id, the package stream, and where the chart and audio blobs sit (`SongNode..ctor`, 0x4ADDC90). `SongManager.GetSongNode` (0x4ABD300) looks a node up by id and throws `KeyNotFoundException` when the id is not there.

The game decrypts the chart again every time it loads it. `SongNode.LoadChart` (0x4ADD170) calls `LoadSongDatFile` (0x4ADD8A0), which runs `AssetLoading.DecryptFresh` with the package magic 0x63705453 and version 0x18E488D (26,101,901). It then parses the chart (the static `SongNode.LoadChart`, 0x4ADCF00). That step reads the song file header, cuts out the chart-data section and calls `Chart.LoadCompiled` with no instrument filter. Last, it frees the decrypted bytes (`AssetLoading.FreeAsset`). An empty section returns nothing. A failed parse logs "Chart for <id> failed to load".

`SongNode.PreloadData` (0x4ADDB30) decrypts the song file on a background thread, loads the album art from it as a texture, and frees the bytes. So the album art is the only thing the game keeps from a decrypted song file. The chart is never held. `SongNode.LoadAudioFile` (0x4ADCC80) opens the audio as a stream (`AssetLoading.InitReencryptionStream`) and does not decrypt it all at once.

## 2. The tracks the README does not decode

The README lists the ten tracks of a compiled chart and decodes the note tracks and the vocals. This section decodes the beat lines, the sections, the venue track and the lip sync file. None of them was found to touch scoring or Stage Power.

### Beat lines

The beat track is the list of lines drawn across the highway (`Chart.LoadBeatTrack_Compiled`, 0x4C38380). It is an int32 count, then for each line a 7-bit time difference in microseconds and one byte for the type. The running time starts at 0. The type is `BeatlineType`: 0 Measure, 1 Strong, 2 Weak. Any other value throws.

Every line goes into the `AllBeats` list of `BeatMap`, sorted by time. A Measure line is also added to the `Measure` list and to the `Strong` list. A Strong line goes into the `Strong` list only. A Weak line is in `AllBeats` only. So the `Strong` list holds every measure line and every strong beat. The code that turns a time into a beat or measure number works over these lists (`BeatMap.TimeToBeats` 0x4C368E0, `TimeToMeasures` 0x4C36A90); it was not read line by line.

### Sections

The section track holds the song's named parts, such as a verse or a chorus (`Chart.LoadSectionsTrack_Compiled`, 0x4C393C0). It is an int32 count, then for each section a 7-bit time difference in microseconds and a string. The running time starts at 0. The sections go into a time-sorted list of (time, name). What the game does with the names was not read.

### The venue track

The venue track is scenery and camera direction (`VenueTrack.LoadFromDat`, 0x4C4E250). It holds eight lists, read in the order below. Each list is an int32 count, then each event as a 7-bit time difference and a payload. The difference is from the previous event in the same list, and every list starts at 0.

| # | List | Payload |
|---|---|---|
| 1 | Camera cuts (`CameraCuts`) | a text list |
| 2 | Lighting (`Lighting`) | a text list |
| 3 | Venue triggers (`VenueTriggers`) | a text list |
| 4 | Performer priorities (`PerformerPriorities`) | one byte, `PerformerKindFlag` |
| 5 | Performer avoidances (`PerformerAvoidances`) | one byte, `PerformerKindFlag` |
| 6 | Spotlights (`Spotlights`) | one byte, `PerformerLocationFlag` |
| 7 | Sing-alongs (`SingAlongs`) | one byte, `PerformerLocationFlag` |
| 8 | Moods (`Moods`) | one byte, `Mood` |

A text list is an int32 count and then that many strings (`VenueTrack.<LoadFromDat>g__LoadTextList`, 0x4C4EB10). A count of 0 gives no list at all. In lists 2 and 3 an event with no list is not stored. In list 1 the event is stored whatever its text list holds.

The flag values are these. `PerformerKindFlag`: Guitarist 1, Bassist 2, Drummer 4, Vocalist 8, All 15. `PerformerLocationFlag`: StageFront 1, StageLeft 2, StageRight 4, StageRear 8. `Mood`: Light 0, Excited 1, Neutral 2, Powerful 3, Serious 4, Heavy 5. No list holds a note or a phrase, so the venue track has no effect on scoring or Stage Power (**inferred**).

### Lip sync

The song file's third section is a small file of its own, which moves the singer's mouth (`LipSyncData.LoadCompiled`, 0x4C3D7A0). It starts with the magic int32 0x706C5453 ("STlp") and the version int32 0x18DD169 (26,071,401, the same as the song file's). Then comes an int32 count. Each entry is a 7-bit time difference in microseconds (from the previous entry, starting at 0), one byte for the viseme and one byte for the weight. A viseme is a mouth shape.

A viseme byte of 0xFF means no viseme. Any other value is a `Viseme`: Aaa 0, Eh 1, Ahh 2, Ohh 3, Uuu 4, Iee 5, Rrr 6, Www 7, Sss 8, Fff 9, Tth 10, Mbp 11, Ssh 12, Schwa 13, Gk 14, Lntd 15. The weight is the byte divided by 255.0 (a float constant read from the binary at RVA 0x6104D28). A wrong magic or version logs an error and returns nothing.

The game loads this section with `SongNode.LoadLipSync` (static, 0x4ADD4D0). It returns nothing, with a warning, when the section fails to load.

## 3. When a song ends: chart end time and audio length

The README's "What ends the song" says a run ends when the song player reaches the audio's length plus 2 seconds, and that how `SongAudio.Length` is set was not read. It is now read.

**The audio length comes from the manifest, not from the audio or the chart.** `BankSongAudio.Load` (0x4A0F1A0) takes the song's manifest entry. It passes the low 32 bits of the manifest's `Song.SongLength` (milliseconds) as the length argument of the `SongAudio` constructor (0x4A1DE00). The constructor stores that number as `LengthMS`. It stores `Length` as `LengthMS` divided by the double 1000.0 (read from the binary at RVA 0x62D2E88). So the length in seconds is the manifest's song length in milliseconds divided by 1,000. `SongInfo.SongLengthSeconds` (0x4C49130) does the same division on the full 64-bit value; the results screen calls it. In the 128 shipped songs, `SongLength` runs from 26,333 to 490,820 ms.

**The chart's own end time does not end the run, but other code reads it.** `Chart.GetEndTime` (0x4C37F90) returns the chart header's end time when it is not zero. When it is zero, it takes the latest note time over guitar, bass, drums, both gamepad tracks and vocals, stores it, and returns that. `Chart.GetNoteEndTime` (0x4C38170) is that latest-note time. Three callers outside the chart code read `GetEndTime`. The performance server start-up (`GameplayManager.<StartPerformanceServer>d__253`) works out twice the end time divided by the song speed as a time span. The vocal note display and the drummer animation controller also call it. Practice mode (`PracticeManager`, `PracticeSectionSelect`) calls `GetNoteEndTime`. None of these ends the run. What the performance server does with its span was not read.
