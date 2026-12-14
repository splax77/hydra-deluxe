# Stage Tour: data and saves

This page covers two things the game keeps on disk. The first is the song data: the chart tracks the [README](README.md) does not decode, the song catalogue (the manifest) and how the song list is built from it. The second is the save file, `progression.bin`: best scores, experience points (XP), levels, quests, rewards and achievements. It ends with the results screen and the leaderboard screens, which read and write those records.

Where the song files are, how they are decrypted, the compiled chart layout and the vocals track are in [section 2 of the README](README.md#2-song-data-charts-and-audio). This page does not repeat them.

Every claim comes from the game's decompiled code in `C:\Users\Patrick\Downloads\StageTour-decomp`, as the README's [Where this comes from](README.md#where-this-comes-from) says. Two waves of scouts read it on 2026-12-13, and a fresh checker tried to disprove each scout's claims against the code. Their files are `findings\pass5-chart-format-check.md`, `findings\pass6-chart-format-check.md`, `findings\pass5-progression-check.md` and `findings\pass6-progression-check.md`. Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`). A claim marked **inferred** follows from code that was read, but the code does not show it directly. A claim marked **unverified** was not checked, or no checker could confirm it. A claim marked **unknown** was looked for and not settled.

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

## 4. The manifest

The manifest is the song catalogue: one JSON file that lists every song's name, chart details and difficulty ratings. The README's [Metadata](README.md#metadata) says it is JSON keyed by song id. This section gives the rest.

### Top level

The decrypted manifest has three top-level keys: `Source`, `Songs` and `Genres` (`SongContainer.LoadManifest`, 0x4C40BA0). In this build `Source` is `Base`, and `Base` is the only `SourceManifest` value. The loader remembers which sources it has loaded and skips a manifest whose source it has already seen, with a debug log. A missing `Songs` throws "Songs file to load is not a valid JSON file". A missing `Source` is only logged, and the source then counts as 0.

`Songs` is an object keyed by song id. A song must have `Song`, `Chart` and `Difficulty` blocks. A missing one throws "<id> missing <scope> scope". `Credits` is optional, and a song without it gets an empty credits block. Each block is read into a struct, and a `SongEntry` holds them (the full constructor is `SongEntry..ctor` 0x4C48170; a shorter one at 0x4C48380 takes no id and no credits).

**The work folder's saved manifest is missing its first 16 bytes.** The file `decrypted\manifest.json` starts with 16 bytes of non-text and then continues `Base",`. Putting back `{`, a line break, two spaces and `"Source": "` makes the whole file parse as JSON. A tool must not parse that copy as it is. This is about the work folder's file, not the game. Why the block was lost is **unknown**.

### The settings block

Every song entry also has a settings block, but the manifest does not hold one. The loader copies the default into every entry (`LoadManifest`, 0x4C40BA0, two places just before the `SongEntry` constructor). The default is made by `SettingsInfo..cctor` (0x4C40440): `HopoThreshold` = −1, `SustainCutoff` = −1 and `SustainGap` = 0.065. The three values were read from the binary (RVA 0x62D37D0, 0x62D37D8 and 0x62D37B8), and 0.065 also matches the dump's constant `DEFAULT_SUSTAIN_GAP`. What −1 means to the code that reads those two fields was not read.

### The song block

The song block is `SongInfo`. Its fields are `Name`, `Artist` (an array), `Album`, `Genre` (an array), `SubGenre`, `Year`, `AlbumTrack`, `SongLength` (int64, milliseconds), `BPM` (a float array), `Cover` (optional true or false), `CoverArtist`, `OriginalArtist`, `AlbumOrganizer` and `VocalGender` (optional byte: None 0, Male 1, Female 2, Other 3, Mixed 4). The struct also has a `Source` field that is not read from the file. Name, artist and album are each a `StringGroup`, which keeps the original text, a search form, a sort form and a character group (`StringGroup..ctor`, 0x4C4A550).

In the shipped manifest Name, Artist, Album, Genre, Year, AlbumTrack, SongLength and BPM are in all 128 songs. Cover and VocalGender are in 127. No song has SubGenre, CoverArtist, OriginalArtist or AlbumOrganizer.

**A song holds one or two BPM values.** `JsonBPMArrayConverter.Read` (0x4C3C0C0) reads `BPM`. A JSON number becomes a one-item array. A JSON array of numbers becomes an array, but a third number throws "More than two BPMs provided" and a non-number throws "Mixed data values in BPM array". A JSON null gives no array, and any other value throws. In the shipped manifest 116 songs have one value and 12 have two. Whether a menu shows the BPM was not traced.

### The chart block

The chart block is `ChartInfo`. Its fields are `Author` (an array), `PreviewStart`, `PreviewEnd` (optional), `AudioStart` (optional), `LoadingPhrase`, `FileSize`, `ChartHash` and `AudioHash` (text in the file, bytes in the struct) and `Hidden` (optional true or false). The preview times are milliseconds: `ChartInfo.get_PreviewStartSeconds` (0x4C37360) divides `PreviewStart` by 1000.0.

Every shipped song has Author, ChartHash, AudioHash, FileSize and PreviewStart. 127 have AudioStart and PreviewEnd. 33 have Hidden, all true. None has LoadingPhrase.

**Which songs are hidden.** A song is hidden when its chart block has `Hidden` set to true (`LoadManifest`). Any other song goes in the visible list. `SongContainer.LoadSongs` (0x4C423E0) then builds the song container from both lists (`SongContainer..ctor`, 0x4C47510). The visible songs become the container's song list, which is what its count, its numbered look-up, its enumerator and `RandomSong` use (0xA4DA90, 0xA4DA60, 0x4C47D40). Both lists go into the look-up by id (`Item[id]`, 0x4C47CD0). So a hidden song is not counted or listed, but its id still finds it. The 33 hidden entries are `calibration_track` and 32 tutorial songs, whose ids start `tut_`. They are the same 33 that have an empty vocals track.

### The difficulty block

The difficulty block is `DifficultyInfo`. It holds `Band` (a float) and one entry per part. `LeadGuitar`, `RhythmGuitar`, `Drums`, `ProDrums`, `FourLanePad` and `FiveLanePad` each hold four optional ratings named Expert, Hard, Medium and Easy. `Vocals` and `Harmony` hold one optional rating each. There is no Beginner or Expert+ rating.

Each rating is a set of six floats. Guitar has Rating, Density, Peak, Strumming, Tapping and Chording. Drums has Rating, Density, Peak, Beat, Fills and Kicks. Vocals has Rating, Density, Peak, Pitch, Breath and Talkie. Gamepad has Rating, Density, Peak, Sustains, Chords and Rhythms. The peak positions are in the struct but are not stored in the file.

In the shipped manifest `Band` is 0 for all 128 songs, and no song has a `Harmony` key. `Drums` has all four difficulties in all 128 songs. `calibration_track` is the only song with no `Vocals` entry, and the only one whose two pad parts are empty; the other 127 have an Expert entry in each pad part.

### How a rating is worked out

The game has one formula for a rating, `RadarFinalization.Finalize` (0x4C3FF90). It takes five of the six numbers: Density, Peak and the part's three own categories. Each one is first squashed by `Normalize` (0x4C402A0). A value of 15 or less is kept. A larger value x becomes 15 + √((x − 15) ÷ 5). `Finalize` writes each squashed value back into the number it was given, so where this formula made a rating, the category numbers stored beside it are the squashed ones. This was read for drums only. It then counts its inputs: two always, plus one for each of the last three that is above 0. The rating is √((a² + b² + c² + d² + e²) ÷ count) over the five squashed values, worked in doubles and returned as a float. A rating of 16 or more writes the log line "Exceeds 15 intensity by significant margin". The constants 15, 5, 15 and 16 were read from the binary (RVA 0x6106FD8, 0x61188C8, 0x6118878 and 0x62D2E68). So the scale runs from about 0 to 15, with a soft ceiling above it.

Which parts the game can rate itself:
- **Drums.** `DrumsIntensityRadar.Process` (0x4C58AF0) ends with `Finalize(Density, Peak, Kicks, Beat, Fills)`.
- **Guitar.** `GuitarIntensityRadar.Process` (0x4C5CB60) ends with `Finalize(Density, Peak, Strumming, Tapping, Chording)`.
- **Vocals.** `VocalsIntensityRadar.Process` (0x3D87960) is shared code that only returns zeros. So the game's own vocal step makes no rating (**inferred**).
- **Gamepad.** `PadIntensityRadar` has no `Process` method in the dump. Nothing in the game builds it.

**Only the shipped drums ratings match this formula exactly.** A checker ran the formula over every shipped entry whose five inputs are all 15 or less, so the squash changes nothing:

| Part | Entries tested | Rating equals the formula (within 0.001) |
|---|---|---|
| Drums | 506 | 506 |
| Pro drums | 509 | 414 |
| Lead guitar | 454 | 359 |
| Rhythm guitar | 464 | 370 |
| Four-lane pad | 127 | 34 |
| Five-lane pad | 127 | 33 |
| Vocals (one per song) | 127 | 32 |

Every guitar, pro drums and pad entry that does not match is an Expert entry. Those ratings are rounded to one decimal, and their category numbers move in half steps. Of 762 vocal numbers, 688 are multiples of 0.5. These look like numbers set by a person or another tool, not by this formula (**inferred**: it is only a pattern in the values, and no code was found that sets them). The shipped Expert drums ratings run from 0.536 to 15.67. For a tool that reads the manifest, drums are the only part where the game's formula is a safe check.

Three Expert Density or Peak numbers out of 974 (lead guitar, rhythm guitar, drums and pro drums) are above 15. A stored value above 15 fits the squash, which maps anything above 15 to 15 plus a small amount.

**What the song list reads as a part's difficulty.** `SongEntry.get_Item(Instrument)` (0x4C48690) returns one number per instrument: the Expert entry's `Rating`, or no value when the part has no Expert entry. The instrument ids are FiveFretGuitar 0, FiveFretRhythm 2, FourLaneDrums 20, ProDrums 21, FourLanePad 30, FiveLanePad 31, Vocals 50, Harmony 51 and Band 255. For Band it returns the `Band` number. Any other id throws "Unhandled instrument". Four-lane drums (20) reads the `Drums` group, and pro drums (21) reads `ProDrums`. The lower difficulties' ratings are stored, but this getter does not read them. That the Expert slot is the one read was confirmed for lead guitar from the offsets; the other parts' offsets were read but not each mapped.

### The credits block

The credits block is `CreditsInfo`: optional text arrays named AlbumCoverArtist, Arranger, Composer, CourtesyOf, Engineer, Masterer, Mixer, Performer, Producer, Publisher, Writer, Licenses and Links. In the shipped manifest every song has a credits block, but only Publisher and Writer appear, in 95 songs. The other 33 have an empty block.

### Genres

The manifest's `Genres` maps a genre name to a list of sub-genres. The shipped manifest has 36 genre names. None starts with a lower-case letter. "Test1" and "Test2" hold three sub-genres each; the others hold none.

**When the manifest has `Genres`.** For each genre name the loader finds or makes its list in the container's own genre map (`LoadManifest`, 0x4C40BA0, after the song loop). It then adds each sub-genre to that list only when two things are true: the sub-genre is not itself a top-level genre name, and the list does not hold it yet. So a sub-genre that is also a top-level genre never appears under another genre.

**When it does not.** The loader warns "Missing 'Genres' scope" and runs `SongContainer.TryAddGenres` (0x4C46B00) over every visible song. This runs after the song loop, so hidden songs are left out. For each of a song's genres, `TryAddGenres` upper-cases the first letter when it is lower case. A genre counts as known when it equals a genre name or sits in one's sub-genre list. An unknown genre is added to the map, but the decompile does not print what it adds. The key is the cleaned-up genre (**inferred**), and the value is **unknown**. In the shipped manifest every song genre is already known, so this add never happens.

### The song's content rating

`SongEntry` has a `Rating` property with a getter and a setter (`set_Rating`, 0x4C48BC0). It is not a difficulty. Its type is `SongRating`, whose values are Unspecified 0, FamilyFriendly 1, SupervisionRecommended 2, Mature 3 and NoRating 4 (`dump.cs`). A search of the whole decompile finds no call to either. So nothing in the game's code sets or reads it, unless it is reached through a path a name search misses.

## 5. The song list: sorting, grouping and filters

### Sorting

After loading, seven sorts run at the same time (`SongContainer.SortEntries`, 0x4C465C0, which also builds the container; the same code is inside `LoadSongs`). They sort by title (`SortByTitle` 0x4C45570), artist and album (0x4C432B0), album (0x4C42B20), genre (0x4C44150), year (0x4C45D80), length (0x4C44D40) and instrument (0x4C44C10). Each fills the grouped lists one menu view uses.

**By length.** `SortByLength` puts each song in a group by its `SongLength` in milliseconds. The cuts are 120,000, 300,000, 600,000, 900,000 and 1,200,000 ms. The groups are named "00:00 - 02:00", "02:00 - 05:00", "05:00 - 10:00", "10:00 - 15:00", "15:00 - 20:00" and "20:00+". A song exactly at a cut goes to the higher group, so a song of exactly 120,000 ms is in "02:00 - 05:00". Over all 128 shipped songs, hidden ones included, the groups hold 33, 85 and 10 songs, and none is 10 minutes or longer. That the menu list holds only the 95 visible songs is **unverified**.

**By title.** `SortByTitle` picks a header from the title's character group (`CharacterGroup`: Empty 0, AsciiSymbol 1, AsciiNumber 2, AsciiLetter 3, NonAscii 4). Groups 0 and 1 share one symbol header. Group 2 gets "0-9". Groups 3 and 4 get the first character of the title's sort form, made upper case. Whether the shared symbol header is "_" or "#" is **unknown**; the game's string list holds both.

**By instrument.** `SortByInstruments` runs one step per instrument, in parallel (`<SortByInstruments>b__0`, 0x4C4D440). The step returns at once for four-lane drums (20) and Band (255), so those two get no groups. For each of the other seven, the song's Expert rating (from `get_Item` above) is rounded down to a whole number, and the song goes into the group named by that number. The rounding is an unnamed routine at RVA 0x952410. Its machine code rounds down, with a fast path and a fallback that do the same job. That the number rounded down is the Expert rating is **inferred**, because the call's argument is not printed. A group key of 0x7FFFFFFF is named "N/A". How a song with no rating reaches that key is **unknown**.

Inside a group, songs are placed by a binary search with `InstrumentComparer` (`Compare`, 0x4C3BEF0). The comparer holds the group's whole-number key. It compares the other song's rating with that key: above the key gives −1, below gives +1. Only when the rating equals the key, or there is none, does it order by title, first artist, album and id. What order that gives inside a group was not worked out.

The drums filter is filled from the **pro drums** (21) groups. The full map is: instrument 0 to the guitar filter, 2 to the rhythm filter, 21 to the drums filter, 30 and 31 to the two pad filters, 50 to vocals and 51 to harmony.

For lead guitar Expert, the shipped songs fall into these groups: 1 song in group 1, 4 in 3, 8 in 4, 38 in 5, 17 in 6, 10 in 7, 8 in 8, 10 in 9, 12 in 10, 6 in 11 and 1 in 13. 13 songs have no Expert guitar entry. They would be "N/A" if a song with no rating gets that key, which was not traced (see above).

### Filters

The song list's filters are tick boxes. `SongEntry.SatisfiesFilters` (0x4C47DF0) answers one question: does this song pass the ticked boxes. Each song has a filter of each kind, linked to a `FilterGroup` that counts how many of its filters are ticked. There are eleven kinds (`SongFilterType`): Artist 0, Genre 1, Year 2, SongLength 3, FiveFretGuitar 4, FiveFretRhythm 5, Drums 6, FourLanePad 7, FiveLanePad 8, Vocals 9 and Harmony 10. A song has a list of genre filters and one filter of every other kind.

The test has two stages.
1. **Genre.** The game walks the song's genre filters. If one is ticked, the stage passes. If one is not ticked and its group has nothing ticked, the stage also passes. If one is not ticked but its group has another genre ticked, the game tries the song's next genre. A song that runs out of genres without a pass fails. So a song with no genres fails.
2. **Every other kind, in order:** artist, year, length, five-fret guitar, five-fret rhythm, drums, four-lane pad, five-lane pad, vocals, harmony. If the song's filter of that kind is ticked, or nothing in its group is ticked, the test goes on. If it is not ticked and something else in the group is, the song fails.

In plain words: inside one kind, a song needs any one of its matching boxes ticked. Across kinds, a song must pass every kind that has a box ticked.

### Categories

`CategoryList`, `SongCategory` and `SubCategory` hold a category name, a group name, a search name, a song list and sub-categories. The only place in the decompile that makes one is `CategoryList`'s own static constructor, which makes an empty list. The other two constructors have no caller by name. So nothing in the game's own code builds a filled category list (**inferred**: a search by name can miss a call made through shared code).

## 6. The results screen

After a run, the results screen shows one panel per player, built from that player's result record, `PlayerResultStats` (`ResultsPanelMenu.Initialize`, 0x4B35A60). The README's [What Hydra's numbers can be checked against](README.md#what-hydras-numbers-can-be-checked-against) lists what that record holds. This section says what the panel does with it.

**Page 1** shows these:
- **Score.** The `Score` field, printed as a localized number. In the normal mode it is the committed score plus the pending score. In Judgements mode it is the judgement score (`PlayerResultStats..ctor`, 0x4C6EC50).
- **Accuracy.** The `Accuracy` field, printed as a percentage and cut off, not rounded (`Localize.Percent<TruncateFloat>`).
- **Full combo.** An icon picked from the `FullCombo` field.
- **Stars.** The `Stars` field, rounded to a whole number by a helper whose name the decompile does not show, and shown only in the normal mode.
- **Letter.** The letter grade, shown only in Judgements mode.
- **Difficulty.** The difficulty name, hidden in Karaoke.
- **Song speed.** A song speed line, switched on only when the speed is not 1.0. The test compares the gap from 1.0 with a small tolerance; that it is Unity's `Mathf.Approximately` is **inferred** from its constants.
- **No Score.** If the player's modifier flags include `NoteModifier.NoScore` (bit 20), the panel's content is hidden and the panel has one page.

**The other pages.** Page 2 has rows for notes hit, notes missed, overhits, best streak, average multiplier and Stage Power phrases. Page 3 has per-colour hit rows and kick hits, and it is hidden for vocals and harmony. A last page lists practice sections. These row names come from the panel's field list in the dump, and the page switching is in `UpdateShownPage` (0x4B37950). Each row's text was not read. How the "out of" totals on these rows are built is **unverified**.

**The score earned while Stage Power was off is not shown here.** No code in `ResultsPanelMenu` reads that field. This is a search of one class, so another screen may still show it.

### Which accuracy the screen shows

**In the normal mode, accuracy is notes hit over notes in the chart.** The record takes it from the engine's `GetAccuracy`. For drums, guitar and pads that is `BaseHitLogic.GetAccuracy` (0x3F52840): notes hit divided by the hit logic's note count, or 0 when the count is 0. Only vocals work it out another way (`VocalsHitLogic.GetAccuracy`, 0x4C789C0).

**In Judgements mode, accuracy is the judgement score over its maximum.** The record asks the engine for `GetJudgementScore`, which returns two 32-bit halves. The low half is the score. Accuracy is the low half divided by the high half. If the high half is 0, accuracy stays 0.

**The letter grades that same field.** `PlayerResultStats.get_JudgementsLetter` (0x4C70370) reads only `Accuracy`. Its eight cut-offs were read from the binary and are the ones the README's [Judgements mode](README.md#judgements-mode) lists, giving D up to Perfect (`LetterGrade` 0 to 8).

## 7. When a run is saved

The save file is `leveling/progression.bin` in the save folder the README names. After each run the results screen calls `ProgressionTracker.UpdateSongStats` (0x4B12D80) with the song, the run's `ResultStats` and the game type (`Results.<StartAsync>d__24.MoveNext`, 0x4B41650). That is the only caller in the decompile. It then calls `CosmeticsManager.ApplyResultStats` with the same song and stats.

**A run carries a save allowance.** `ResultStats.SaveAllowance` has three values: Allowed 0, PartiallyDisabled 1 and CompletelyDisabled 2. The game types are Quickplay 0, Practice 1, Campaign 2 and Karaoke 3. `UpdateSongStats` does this:
1. **CompletelyDisabled: nothing is written.** It returns at once.
2. **Allowed, and not Karaoke: the song's best scores are updated** (section 8). So Quickplay, Practice and Campaign runs all update the song bests.
3. **Allowed or PartiallyDisabled, any game type: practice bests, XP and quests are updated** for every player. The file is then saved if the XP was not 0, a best changed, or a quest goal was finished.

**What sets the allowance.** It starts at Allowed. Two things change it, both in `RebirthCommon.Engine.Band`.
- `Band.DisableSaves` (0x4C53A90) sets it to CompletelyDisabled. `GameplayManager.OnPlayerRemoved` (0x4BBB4D0) always calls it when a player leaves the song partway. `GameplayManager.<OnPlayerAdded>d__195.MoveNext` (0x4BDBD80) calls it when a player joins partway, in a branch that also fails the new player at once. That branch runs only when a byte of `GameplayManager` is 0, and what that byte is was not worked out. The log lines are "Cancelled performance tracking due to player leaving mid song" and "...joining mid song".
- `Band.OnPlayerFail` (0x4C53AA0) adds 1 to the band's count of failing players. When that count equals the number of players and the allowance is still Allowed, it sets PartiallyDisabled. `Band.OnPlayerRecovered` (0x4C53B10) takes 1 off the count but never puts the allowance back.

**A failed run never reaches the song bests.** There are two ways. When every player has failed at once, the allowance becomes PartiallyDisabled, so step 2 is skipped. And `BestSongStats.Update` (0x4B00100) skips any player whose `Failed` flag is set, in both modes. `Failed` is read from the engine's health bar when the record is built. One player failing in a band that otherwise finishes skips only that player, and also stops the band best from changing.

**A failed run still adds XP and practice bests**, because PartiallyDisabled passes step 3.

## 8. Best scores

**Bests are kept per song id, then per instrument, difficulty and modifier set. Song speed is not part of the key** (`BestSongStats.Update`, 0x4B00100). Normal mode and Judgements mode keep separate bests: the update takes the first branch when the run's `BandMode` is Standard (0) and the second otherwise.

A player's normal-mode best is a `BestQuickplayStats` record. Its update rule is in `BestQuickplayStats.Update` (0x4AFF240), and `BestSongStats.Update` repeats the same rule inline:

| Field | What a new run does to it |
|---|---|
| High score (64-bit) | Replaced only when the new score is strictly higher. |
| Accuracy at the high score | Copied with the high score. |
| Stars | Copied with the high score. |
| Best accuracy | Replaced whenever the new accuracy is strictly higher, whatever the score. |
| Full combo | Turned on once, never off. |

So different runs can supply different fields. The high score, its accuracy and its stars come from the highest-scoring run. The best accuracy comes from the most accurate run. The full-combo mark is on if any run was a full combo.

The Judgements best is a `BestJudgementStats` record: the score, an accuracy and the full-combo mark (`BestJudgementStats.Update`, 0x4AFE450). It follows the same three rules: score only when higher, accuracy only when higher, full combo only turns on.

**Modifiers are part of the key only when the "Enable modifiers" setting is on.** `BestSongStats.Update` reads that setting (`SettingsContainer.EnableModifiers`). If it is on and the player's modifier flags are not 0, the best is stored under those flags, and the band best is not updated. In every other case the key is 0. Which modifiers a drummer can pick is not checked on this page.

**The band best.** `BestSongStats` also keeps one band best: band score, accuracy, stars and full combo. It changes only when no player failed, no player had a modifier key, and every player had a different instrument. It follows the same rules as a player's best.

**The stars achievement.** After a song's bests change, `UpdateSongStats` adds up, over every saved song that has a normal-mode record, the band stars cut to a whole number per song. It sets the `QuickplayStar` achievement to that total.

### Practice bests

**Practice bests are kept per song id, instrument, difficulty and section number. Modifiers and the `Failed` flag play no part** (`BestPracticeStats.Update`, 0x4AFE6A0). It runs once per player from `UpdateSongStats`, whenever the allowance is Allowed or PartiallyDisabled, for any game type.
1. If the saved list of section names is a different length from the run's sections, the names are replaced and every saved instrument entry is cleared. Only the count is compared.
2. If a section's saved note total differs from the run's, the saved section record is overwritten whole.
3. Otherwise, if the saved total is not 0: more hits replace the hits and the speed. Equal hits and a strictly higher speed replace only the speed. The full-combo mark turns on when the run had one and never turns off, even on a run with fewer hits.

A saved section's accuracy is best hits over total notes (`GetAccuracy`, 0x4B0F620), or 0 when the total is 0. A second method, `UpdateSectionStats` (0x4B12BC0), has no caller in the decompile.

## 9. The save file's byte layout

`progression.bin` holds every best, the XP, the quests and the daily bonus. All integers are little-endian. A string is a 7-bit length of its UTF-8 bytes, then the bytes (`StreamExtensions.Write`, 0x4C654F0). A true-or-false value is one byte. An instrument or difficulty key is one byte, and a modifier set is an int64. The layout comes from `ProgressionInfo.Save` (0x4B10720) and the `Write` methods. A checker parsed a real 5,399-byte save file (the one from the work machine) with it, to its last byte.

| Part | Holds |
|---|---|
| Header | int32 version 26,090,401 (`ProgressionInfo.VERSION`, 0x18E1BA1) |
| XP | uint32 total XP, uint32 last-seen total XP, uint32 character tokens, uint32 instrument tokens |
| Songs | int32 count. Each: song id string, then a song record |
| Practice | int32 count. Each: song id string, then a practice record |
| Quests | int32 count. Each: quest id string, int32 index, one byte reward collected, then a goal progress record |
| Daily bonus | int64 last daily bonus (a .NET `DateTime` in its binary form), uint32 day count, then 10 reward id strings |
| Last write | int64 time of saving, in the same form |

**A song record** (`BestSongStats`):
1. One byte: has normal-mode bests.
2. If 1: the band record, then an int32 count of instruments. Each instrument: a byte, then an int32 count of difficulties. Each difficulty: a byte, then an int32 count of modifier sets. Each set: the int64 flags, then a normal-mode record.
3. One byte: has Judgements bests.
4. If 1: the same nesting with Judgements records.

A normal-mode record is 21 bytes: int64 score, float accuracy at the high score, float best accuracy, float stars, one byte full combo (`BestQuickplayStats.Write`, 0x4AFF290). A Judgements record is 13 bytes: int64 score, float accuracy, one byte full combo (`BestJudgementStats.Write`, 0x4AFE490). Two more lists in `BestSongStats` are caches rebuilt on load and are not saved.

**A practice record** (`BestPracticeStats.Write`, 0x4AFEA00):
1. An int32 count of section names, then the names.
2. An int32 count of instruments. Each instrument: an int32 count of difficulties. Each difficulty: one section record per section, then one byte for the difficulty. After an instrument's last difficulty: one byte for the instrument. So these key bytes come after the data they name.
3. A section record is 13 bytes: int32 total notes, float speed, int32 best hits, one byte full combo (`PracticeSectionStats.Write`, 0x4B0F6C0).

**A goal progress record** is a double for the progress so far, then the saved goal: the target stat as text, a byte for the aggregation, a byte for the filter count (the game throws at 256 or more), each filter as target text, a comparison byte and a double, then the goal's own comparison byte and double.

**What is not saved.** The level and the XP needed for the next level are not stored. `ProgressionInfo.Load` (0x4B0F800) works them out again from the total XP (section 10). A file whose version is not 26,090,401 makes `Load` return false; it then only resets the daily bonus date and the last write time. `Load` also lowers the last-seen XP to the total XP if it is higher. A saved quest whose id the game does not know is skipped. A daily reward id that is not found is replaced from the daily reward pool.

## 10. Levels and XP

### Levels

**Each level needs more XP than the last.** `XpHelper.GetInnerXpToReachLevel(level)` (0x4B18100) is trunc(500 + 500 × F(level)), where trunc cuts toward zero. The 500 is a double read from the binary (RVA 0x62D36E8). F is a routine at RVA 0x957140 that the decompile does not name. Its code holds the constants 1/ln 10 and log10 2, so F is the base-10 logarithm (**inferred**). The same routine serves `GetTotalXpToReachLevel` (0x4B182A0), `GetLevelFromTotalXp` (0x4B18180) and `Load`.

A save starts at level 0 with a threshold of 500. Worked from the formula, not read from the game:

| Level | XP for that level | Total XP to reach it |
|---|---|---|
| 1 | 500 | 500 |
| 2 | 650 | 1,150 |
| 3 | 738 | 1,888 |
| 4 | 801 | 2,689 |
| 5 | 849 | 3,538 |

Levels 10 and 100 cost exactly 1,000 and 1,500 only if the routine returns exactly 1.0 and 2.0 for them, which is **unverified**. The checked save file holds a total of 3,081 XP, which this table makes level 4.

**Adding XP.** `ProgressionTracker.AddXp` (0x4B118F0) adds to the total, then loops while the total is at or past the next threshold. Each pass raises the level by 1, fires `OnLevelChanged`, grants the level's reward, sets the `Centenarian` achievement to the new level, queues the reward for the level-up screen, and raises the threshold by the next level's XP. The reward depends on the new level L:

| New level | Reward |
|---|---|
| L ÷ 5 leaves 0 | One cosmetic from the big pool (`CosmeticsManager.RewardFromBigPool`), or 2 character tokens if none is left. |
| L ÷ 5 leaves 1 | 3 instrument tokens. |
| L ÷ 5 leaves 2 or 3 | One cosmetic from the small pool (`RewardFromSmallPool`), or 3 instrument tokens if none is left. |
| L ÷ 5 leaves 4 | 2 character tokens. |

### The XP a run adds

`UpdateSongStats` adds XP once per run, after it has gone through every player. The amount is passed in a register, so a checker read it from the machine code around 0x4B135E4. The step runs for any game type, Karaoke too, and does not test `Failed`.

**Each player adds one term**, chosen by instrument.

For every instrument except vocals and harmony, the term is notes hit × accuracy × d, times 1.25 more on a full combo. Notes hit is the record's total hit count. d depends on difficulty: Beginner and Easy 0.375, Medium 0.3125, Hard 0.275, Expert and Expert+ 0.25.

For vocals and harmony, v depends on difficulty: Beginner and Easy 0.5, Medium 0.75, Hard 0.9, Expert and Expert+ 1.0. On a full combo the term is total notes × v × 12.5, and accuracy is not used. Otherwise it is (5 × Perfect + 3.75 × Great + 2.5 × Good + 1.25 × Okay) × accuracy × v, using the record's counts of each grade.

**The band size scales the sum.** One player keeps it whole. Two players multiply it by 0.6, three by 0.45, and any other count by 0.4.

**The result is rounded and added.** The rounding routine at RVA 0x2D60 sends an exact half to the even whole number; its other branches were not read. The result goes to `AddXp`. Nothing here uses the song's length, the stars, the score or the song speed.

Worked example, with made-up inputs: one guitarist on Expert hits 1,000 notes at 0.90 accuracy without a full combo. The term is 1,000 × 0.90 × 0.25 = 225, and one player keeps it whole, so the run adds 225 XP. With a full combo it is 281.25, which rounds to 281.

### The XP a tour song adds

Tour songs have their own formula, `ProgressionTracker.AddTourSongXp` (0x4B11480). Its only caller is `Tour.FinishSong` (0x4A33570). Every constant is a double read from the binary.
1. Minutes = seconds played ÷ 60 (RVA 0x6112E30).
2. XP = minutes rounded to a whole number, halves away from zero (`Math.Round` mode 1), × 40 (RVA 0x62D2FB8).
3. Doubled if the song was passed.
4. × 1.5 for a final boss (RVA 0x62D2E70). Otherwise × 1.25 for a boss (RVA 0x62D36C0).
5. Plus 400 if the song was passed and it was the final boss (RVA 0x62D36E0).
6. The 0x2D60 rounding turns it into a whole number, `AddXp` adds it, and the file is saved.

Worked example: a passed, ordinary tour song of 200 seconds. 200 ÷ 60 = 3.33, which rounds to 3. 3 × 40 = 120, doubled to 240 XP. Whether a tour song also passes through `UpdateSongStats` is **unknown**.

## 11. Goals, quests, rewards, daily bonus and achievements

### Goals

**A goal is a target over runs' results.** A `Goal` holds a target stat, an aggregation, filters, a comparison and a value. The comparisons are Equal 0, NotEqual 1, LessThan 2, GreaterThan 3, LessThanOrEqual 4 and GreaterThanOrEqual 5. The aggregations are Additive 0, Averaged 1, RankedHighest 2 and RankedLowest 3.

**How a goal reads a run** (`GoalProgress.UpdateProgressWithResult`, 0x4A042D0). A goal that is not valid throws. A filter whose target is band score (0) or band accuracy (1) is checked against the band's number, and if one fails the run changes nothing. A filter whose target is band full combo (2) throws "Unreachable". Then, if the goal's own target is one of those three band stats, every player must pass all filters and the band value counts once. Otherwise each player who passes all filters adds one value. How `Goal.DoesPassAllFilters` and the stat look-up work is **unverified**.

**How a value is added in** (`GoalProgress.ProcessNewValue`, 0x4A04030). Additive adds the value to the progress. RankedHighest takes the value when it is strictly higher. RankedLowest takes it when it is strictly lower. Averaged throws "Unreachable". Progress starts at 0 (`GoalProgress..ctor`, 0x4A046C0), so a RankedLowest goal can only improve to a value below 0. Whether a shipped quest has one is in the game's assets, not its code.

**When a goal is done.** Progress over the goal's value is at least 1.0 (`get_IsCompleted`, 0x4A04700). `GoalComparisonHelper.CompareWith` was not read.

### Quests

**A quest is a chain of goals with one reward.** Its state is Collected once the reward is taken, Complete once every goal is done, and Incomplete before that (`QuestProgress.GetState`, 0x4B14300). `UpdateSongStats` calls `QuestProgress.Update` (0x4B14380) for every quest after each run:
1. A quest with every goal done changes nothing.
2. The run is fed to the current goal. If that goal is not done, nothing counts as changed, so partial progress is saved only when something else changed.
3. If it is done, the next goal becomes current. Progress carries over when the next goal has the same target, the same aggregation and matching filters; otherwise it starts at 0. If the next goal is already done too, the loop goes on, so one run can finish several goals.

`QuestProgress.Collect` (0x4B14170) does nothing if the reward was taken or the goals are not all done. Otherwise it fires `Quest.OnCompletion`, gives the reward, marks it taken and saves.

The checked save file holds one quest, with the id `Test`: one goal of green notes hit, Additive, at least 1, with 100 progress and the reward not taken. Its daily reward list holds the ids `XpRewardTest1` and `XpRewardTest2`.

### Rewards

The amounts live in the game's assets, so only the code's defaults are known.
- `XpReward.Give` (0x4B18370) calls `AddXp` with its amount (default 500).
- `CharacterTokenReward.Give` (0x4B01D30) adds its token count to the character tokens (default 1).
- `InstrumentTokenReward.Give` (0x4B04110) adds its token count to the instrument tokens (default 1).
- `MultiReward.Give` (0x4B082F0) adds instrument tokens, then character tokens, then XP through the same level-up loop as `AddXp`. If a level was gained it also calls `CosmeticsManager.UpdateLevelCosmetics` and `CosmeticsManager.Save`.

### Daily bonus

The save keeps a ten-entry daily reward queue and a day count (`DAILY_QUEUE_LENGTH` is 10). `ProgressionTracker.GetDailyBonus` hands out the next reward, and `DailyBonusConfig` holds special days and a reward pool. Beyond the save and load of the queue, these were read by name only.

### Achievements

There are 50 achievements, `AchievementType` 1 (`SoundcheckComplete`) to 50 (`StageSlayer`). They come in three kinds: counted, checkbox and song-tracking.

**A counted achievement** (`CountedAchievement.set_Progression`, 0x4A4F9A0) stops changing once it reaches its requirement. Until then a lower value is ignored unless the achievement allows decreasing, and a decrease never goes below 0. When the value reaches the requirement, `Achievement.OnCompletion` fires. Whenever the stored value is at or above the requirement, the code also passes the achievement id to the platform integration. Whether any achievement allows decreasing is **unverified**, so whether `QuickplayStar` can fall is **unverified** too.

Two triggers were read: each level-up sets `Centenarian` to the new level, and a changed song best sets `QuickplayStar` to the band star total (section 8). What sets the other 48 is **unknown**.

## 12. How the save file is written and loaded

**Saving** (`FileHelper.SaveFile`) takes a lock and writes the whole file to `<path>.tmp`. Then `ReplaceWithBackup` (0x49AF100) puts it in place. If the real file exists, `File.Replace(temp, path, path + ".bak", true)` swaps it in and keeps the old file as `<path>.bak`. If not, the temp file is moved into place. The decompile tests whether the file exists twice in a row, so this two-way split is **inferred**. In the checked save folder there are `progression.bin` and `progression.bin.bak`, both 5,399 bytes.

**Loading** (`FileHelper.LoadSingleFile`, 0x49AE9F0) opens the file read-only and calls the object's `Load`. It reports Loaded (0), Missing (1) when there is no file, or Rejected (2) when `Load` returned false, for example on a wrong version. A fourth value, Unreadable (3), exists, but how it arises is **unverified**.

**Recovery** (`FileHelper.TryLoadFile`, 0x49AFA70). When the first load fails, a Missing file tries `.tmp` and then `.bak`. A Rejected or Unreadable file tries `.bak` and then `.tmp`. Each is tried only if it exists. A recovered file logs "Recovered {path} from {recoveryPath}" and counts as loaded. If nothing recovers and some attempt was Unreadable, it logs "Failed to load {path} ... or recover it from a temporary or backup file". Otherwise it fails without a log.

## 13. Leaderboards and the player stats menu

**The game reads four server boards:** Score 0, ModifiedScore 1, Judgement 2 and ModifiedJudgement 3 (`RebirthApiManager.ELeaderboardMode`). `Leaderboard.GetLeaderboardMode` (0x4B46E30) and `TopTenLeaderboard.GetLeaderboardMode` (0x4B25070) pick one the same way. Standard mode gives 0 or 1, Judgements mode gives 2 or 3, and a "show modifiers" switch picks between each pair.

**That switch is the viewer's choice, not a mark on a run.** `Leaderboard.Initialize` (0x4B470E0) turns it on when the screen is opened for a song speed other than 100%, and `ToggleShowModifiers` flips it. So these methods choose which board the screen reads. They do not decide which board a run is sent to. No code in this area sends a run, so that is **unknown**.

**The player stats menu shows made-up numbers.** Its left side (`<RefreshLeft>d__12.MoveNext`, 0x4B59D70) waits one second, then makes 8 tiles. Each says "Notes Hit", a random number from `Random.Range(1000, 5000000)` and "Top 1%". Its right side (`<RefreshRight>d__13.MoveNext`, 0x4B5B0D0) waits 1.5 seconds, then makes 5 rows, each "Song by Artist" with a random score from `Random.Range(500000, 3000000)`. Neither reads any stats. So no number on this menu is the player's own. Whether any path in the game opens the menu is **unknown**.

## Still open

These are the points the check files leave open for this page.

**Song data.**
- **How the beat, section, venue and lip sync tracks are used in play.** Their layouts are read; what the game does with them is not. The time-to-beat code (`BeatMap.TimeToBeats`, `TimeToMeasures`) was not read line by line.
- **The chart end time's other uses.** What the performance server does with twice the chart end time over the song speed.
- **The settings default.** What −1 means for `HopoThreshold` and `SustainCutoff` to the code that reads them.
- **Genres.** What `TryAddGenres` adds for an unknown genre: the key is inferred and the value is unknown.
- **The song list.** Whether the shared symbol header is "_" or "#". How a song with no rating reaches the "N/A" group. What order `InstrumentComparer` gives inside a group. Whether the length view lists only the 95 visible songs. Whether a menu shows the BPM or the Expert rating. Whether the game builds categories through a path a name search misses.
- **Ratings.** What made the shipped Expert ratings for guitar, pro drums and the pads, and every vocal rating, since the game's own code does not.
- **The work folder's manifest.** Why the saved copy lost its first 16 bytes.
- **Not reached.** `SongManager.LoadRoutine`, `SongEntryExtensions`, the other sorts' bodies and `VisemeWeightSet` were not read in the second wave.

**Results and saves.**
- **The results screen's "out of" rows.** How they are built, and the text of each row.
- **The join-mid-song guard.** Which `GameplayManager` byte decides whether a player who joins partway disables saving.
- **Rounding.** The name of the helper that rounds stars on the results screen. The branches of the XP rounding routine at 0x2D60 other than an exact half.
- **Levels.** Whether the logarithm routine returns exactly 1.0 and 2.0 for 10 and 100, so whether levels 10 and 100 cost exactly 1,000 and 1,500 XP.
- **Tour songs.** Whether a tour song gets both the normal-run XP and the tour XP.
- **Goals.** `Goal.DoesPassAllFilters`, the stat look-up `ResultStatsAggregator.GetFromStatsAsDouble`, `GoalFilter`, `GoalComparisonHelper.CompareWith` and `GoalComparer` were not read.
- **Achievements.** What sets 48 of the 50 achievements. Whether any achievement allows decreasing.
- **Daily bonus.** `GetDailyBonus` and `DailyBonusConfig` bodies.
- **Load errors.** How a load comes back Unreadable.
- **Drum modifiers.** Which modifiers a drummer can pick, which decides when a best gets a modifier key.
- **Leaderboards.** Which board a run is sent to, and whether the server re-scores it. No code in this area sends a run.
- **Other screens.** The tour results screen, the level-up screen, the account level view, `Results.ApplyFinalResultStats` and `Results.ExitAsync` were not read. Whether any path opens the player stats menu.
