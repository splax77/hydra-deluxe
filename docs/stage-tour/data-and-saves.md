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

The game has one formula for a rating, `RadarFinalization.Finalize` (0x4C3FF90). It takes five of the six numbers: Density, Peak and the part's three own categories. Each one is first squashed by `Normalize` (0x4C402A0). A value of 15 or less is kept. A larger value x becomes 15 + √((x − 15) ÷ 5). `Finalize` writes each squashed value back into the number it was given, so the category numbers stored beside a rating are the squashed ones. It then counts its inputs: two always, plus one for each of the last three that is above 0. The rating is √((a² + b² + c² + d² + e²) ÷ count) over the five squashed values, worked in doubles and returned as a float. A rating of 16 or more writes the log line "Exceeds 15 intensity by significant margin". The constants 15, 5, 15 and 16 were read from the binary (RVA 0x6106FD8, 0x61188C8, 0x6118878 and 0x62D2E68). So the scale runs from about 0 to 15, with a soft ceiling above it.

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

Every entry that does not match is an Expert entry. Those ratings are rounded to one decimal, and their category numbers move in half steps. Of 762 vocal numbers, 688 are multiples of 0.5. These look like numbers set by a person or another tool, not by this formula (**inferred**: it is only a pattern in the values, and no code was found that sets them). The shipped Expert drums ratings run from 0.536 to 15.67. For a tool that reads the manifest, drums are the only part where the game's formula is a safe check.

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

For lead guitar Expert, the shipped songs fall into these groups: 1 song in group 1, 4 in 3, 8 in 4, 38 in 5, 17 in 6, 10 in 7, 8 in 8, 10 in 9, 12 in 10, 6 in 11 and 1 in 13. 13 songs have no Expert guitar entry and would be "N/A".

### Filters

The song list's filters are tick boxes. `SongEntry.SatisfiesFilters` (0x4C47DF0) answers one question: does this song pass the ticked boxes. Each song has a filter of each kind, linked to a `FilterGroup` that counts how many of its filters are ticked. There are eleven kinds (`SongFilterType`): Artist 0, Genre 1, Year 2, SongLength 3, FiveFretGuitar 4, FiveFretRhythm 5, Drums 6, FourLanePad 7, FiveLanePad 8, Vocals 9 and Harmony 10. A song has a list of genre filters and one filter of every other kind.

The test has two stages.
1. **Genre.** The game walks the song's genre filters. If one is ticked, the stage passes. If one is not ticked and its group has nothing ticked, the stage also passes. If one is not ticked but its group has another genre ticked, the game tries the song's next genre. A song that runs out of genres without a pass fails. So a song with no genres fails.
2. **Every other kind, in order:** artist, year, length, five-fret guitar, five-fret rhythm, drums, four-lane pad, five-lane pad, vocals, harmony. If the song's filter of that kind is ticked, or nothing in its group is ticked, the test goes on. If it is not ticked and something else in the group is, the song fails.

In plain words: inside one kind, a song needs any one of its matching boxes ticked. Across kinds, a song must pass every kind that has a box ticked.

### Categories

`CategoryList`, `SongCategory` and `SubCategory` hold a category name, a group name, a search name, a song list and sub-categories. The only place in the decompile that makes one is `CategoryList`'s own static constructor, which makes an empty list. The other two constructors have no caller by name. So nothing in the game's own code builds a filled category list (**inferred**: a search by name can miss a call made through shared code).
