# How Hydra Deluxe differs from the public Hydra

The public Hydra is DragonDelgar's, at [DragonDelgar/hydra](https://github.com/DragonDelgar/hydra). It is a Python app. Its latest release is v1.3.1, from August 7, 2026.

Hydra Deluxe started from that v1.3.1 and has been developed on its own since, from 1.4.1 up to 3.5.1. Up to 1.9.7 it was also called Hydra. Since 2.0.0 it is Hydra Deluxe, so the two are easy to tell apart. Nothing flows between the two automatically. The public version has kept changing too (see [What the public version has](#what-the-public-version-has-that-this-one-doesnt)).

Both do the same job. They read Clone Hero drum charts and find the Star Power paths that give the best score. The path notation is the same, and the mechanics pages on the [public wiki](https://github.com/DragonDelgar/hydra/wiki) (squeezes, early fills, the optimal checklist) apply to both.

![The Hydra Deluxe toolbar, the library and Burnout open in the song panel on its Paths tab](images/main-screen.png)

*Hydra Deluxe with the 98 charts of its test library loaded, and Burnout open on its Paths tab beside the library.*

## At a glance

| | Public Hydra 1.3.1 | Hydra Deluxe 3.5.1 |
|---|---|---|
| Written in | Python | C++, a native Windows app |
| Install | Unzip anywhere, run `Hydra.exe` | Installer into `C:\Program Files\Hydra` |
| Where results live | `records.json` | `hydra.db`, a SQLite database |
| Re-analyzing a song | Replaces the old result | Keeps one result per settings combination |
| Chart files | `.mid`, `.chart`, `.sng` | Also `.srb`, Clone Hero's built-in setlist |
| Library | Paged table, search by title or artist | One scrolling, sortable table with search filters |
| Song details | A separate window | A panel beside the library, with four tabs |
| Watching a path play | Not available | 3D note highway with the song's audio |
| SP cap | Always 4 bars | A setting; 4 is the default |
| Note Shuffle | Not available | A setting; off by default |
| Ghost and accent kicks | Scored as normal kicks | Scored double, like the pads |
| Timing step | 70 ms | 85 ms |
| Squeeze-in/out search window | 140 ms | 500 ms |
| Early fill window | 70 ms | A setting, 60 ms by default, from 0 to 85 ms, the same on both sides: up to that many ms early to summon a fill, and less than that to spare still shows `E` |
| Rules you can change | None | `hydra_rules.ini` |
| Analyzing many songs | `hydra_runfolder.py` script | In-app batch, plus `hydra_batch` |
| Reports | JSON from the runfolder script | Path report and leaderboard comparison windows in the app |

The sections below explain each difference.

## Under the hood

**Hydra Deluxe is written in C++.** The whole app was ported from Python to C++ in 1.4.1, and the Python code was then deleted. The port was checked against the Python version chart by chart before the switch. On the test charts, one analysis at the 4-bar cap takes under a tenth of a second.

**Results live in a database.** Hydra Deluxe saves them in `hydra.db` instead of a JSON file. Saving one result doesn't rewrite every other result, so a big library stays fast.

**Every result remembers its settings.** A result is saved together with the settings it ran under: difficulty, Pro Drums, 2x Bass, Note Shuffle, SP cap, the `1.0 rules` setting, the early fill window, song speed, score range, path limit and Safe paths. It also remembers the rules in `hydra_rules.ini` it ran under. Change a setting and the library shows the results for the new one. Change it back and the old results return without analyzing again. The public version keeps one result per chart mode and replaces it when you re-analyze.

**Results know when they're out of date.** Each result carries a stamp of the analysis that made it. When an update changes the analysis, older results show as `Stale` so you know to re-analyze. A release that only changes the screen keeps your library as it is.

## What you see

**The library is one table you scroll and sort by any column.** The search box takes quoted phrases and ignores accents and colour tags. It also takes filters: `artist:`, `album:`, `charter:`, `folder:`, `title:`, `stars:7` (`stars:gold` in Stage Tour), `squeeze<=20` and `squeeze>20`. The `Search tips` link under the box lists every filter with an example. Chips above the table filter by state, with a count on each: `All`, `Not analyzed`, `Stale`, `Analyzed` and `Can't analyze`.

**One button holds the analysis settings.** The toolbar's `Analysis settings` button names the settings you've changed from their defaults, or reads `defaults`. Click it to open a column down the left edge of the window with every analysis setting, and click it again to fold the column away. A change applies as you make it. `Reset to defaults` puts them all back in one click and leaves your song folders alone.

**The song panel opens beside the library**, instead of in its own window. `<` and `>` step through the list without closing it. `Hide library` gives the song the whole window.

**The Paths tab shows each path's hardest timing right beside it.** Each activation is one line on a timeline across the song. Each squeeze is a plain sentence saying which note to hit early or late, by how much, and what it's worth. The tab also flags two things the public version doesn't. The first is when a tempo or time-signature change makes an early or late activation move the SP end by more than the hit itself. The second is when a phrase fills the meter to the cap, so a different note controls where SP ends.

![The Paths tab for Burnout with activation 1 open](images/paths-tab.png)

*Burnout's optimal path with activation 1 open. Its squeeze sentence says to hit the `[ Y ]` (yellow) note more than 163.0 ms late, so it lands after Star Power ends.*

**Best all-0 path** is the best path that activates at the first chance every time, with no skips. An early fill it lets pass (an E1) doesn't count as a skip. Every squeeze and early fill on it is 0 ms or easier.

**The Preview tab is new.** It plays the chart as a 3D note highway in time with the song's audio, including the audio inside `.srb` bundles. It draws the chosen path on the highway: the Star Power windows, the fills you'd see, a running score, an SP meter and an SP drain timer. During a solo, a solo box like Clone Hero's shows how much of it you have hit. Under the score, a row of stars fills in white as you earn them, and a line says how many points the next star needs. The row has seven stars in Clone Hero. In Stage Tour it has five, and they all turn gold together when you reach gold stars. A box on the highway shows the next activation in path notation with its timings, like `5+ (100.0 ms)`. The highway itself is a port of Onyx's drum previewer.

![The Preview tab for Burnout, stopped at its first activation](images/preview-tab.png)

*The Preview stopped at Burnout's first activation. The box on the highway shows `3- (163.0 ms)`, and the SP meter runs up the right edge.*

**The Dynamics tab is new.** It counts ghost and accent notes per pad and for kicks. It also says whether the chart has dynamics turned on, since Clone Hero ignores them in a MIDI chart that doesn't opt in.

**The Stars tab is new.** It shows the exact score each star needs on that chart (1 to 7 in Clone Hero, 1 to 5 and then gold in Stage Tour), and what the full solo bonus adds on top.

**You analyze the whole library in the app.** A batch runs in the background on every thread your CPU has, with Pause and Stop, and you can keep browsing while it runs. When it finishes it builds a sortable path report of every song's paths, shown in its own Hydra window. Opening the path report first analyzes any song that has no result yet, and the report counts every song it can't show.

**Compare with dmleaderboards is new.** It fetches a player's posted scores from dmleaderboards.com and lines them up against your optimals.

## Numbers that can differ

The two versions can give different optimal scores for the same chart. There are three reasons.

**Ghost and accent kicks score double.** Clone Hero scores a ghost or accent kick double, the same as on the pads. Public Hydra 1.3.1 scored every kick as a normal hit, so its optimal was too low on charts with kick dynamics. Onyxite's "Won't Get Fooled Again (O)" is the chart that proved it.

**Squeeze-ins and squeeze-outs can sit further from the SP end.** This version looks for them up to 500 ms from the SP end. The public version stops at 140 ms, so it can miss a squeeze that a strong player can hit.

**Chart rules match Clone Hero's code.** In 2.x this version read Clone Hero 1.1's own code and matched how it reads a chart. Below Expert, disco flip and 2x kicks now follow the difficulty you play, not Expert's markers. A Star Power phrase pays on the notes Clone Hero pays at its two edges. An authored fill lands one tick later, and each fill is placed on its own, so a fill the next one used to hide now counts. A one-bracket dynamics tag no longer turns dynamics on. A 2x kick and a normal kick on the same tick become one 2x kick, as in Clone Hero, so with 2x Bass off that tick has no kick. A note marked both ghost and accent plays as an accent. That changes only which line of the score breakdown its points land in, since ghosts and accents score the same. Star Power's length counts measures the way Clone Hero does, so a measure cut short by a time signature change counts as its share of a measure. On a chart with no fills written in it, each fill Hydra Deluxe places starts on the measure line, where Clone Hero's own generator puts it. The `1.0 rules` setting places fills with Clone Hero 1.0's own generator and reads disco markers the way Clone Hero 1.0 does.

This version's parser started as a port of public Hydra 1.x, checked chart by chart. Public Hydra's disco and 2x kick rules were checked only in its 1.2.0 source, which still reads charts the old way. Whether a newer public version changed that was not checked. The biggest effect is on Hard, Medium and Easy with Pro Drums, where about 640 charts each score differently, mostly higher. Disco markers are read the way Clone Hero 1.1 reads them, so a `drums0dnoflip` marker inside a disco section leaves the flip on, as it does in the game. With `1.0 rules` on, they are read the way Clone Hero 1.0 reads them, and the same marker ends the section.

The timing step is a fixed 85 ms per side. It is not a setting, and it is not Clone Hero's hit window, which the game works out per note. It sets the `Rating` word on each backend row in the Paths tab, the squeeze budget in the tooltip of a backend row that shows an `eff.` figure, and the path report's timing tiers. None of those steers the path search. The timing step is also the most the `Early fill window` setting allows.

The early fill window is the `Early fill window` setting in `Analysis settings`. It starts at 60 ms and goes from 0 to 85 ms. One number sets both of its sides. The first side steers the path search. When your Star Power comes ready after a fill's deadline, you can still summon the fill by hitting the activation early, by up to the window. The search keeps every activation that needs the window or less and drops the rest. The second side only marks paths. When Star Power comes ready before the deadline with less than the window to spare, the activation still shows `E` and an `early fill` badge with a figure below 0. Nothing on it needs timing. At 0 ms no activation is an early fill.

## Things only this version can do

**Try a different SP cap.** Clone Hero's meter holds 4 bars. This version lets you set another number to see what the cap costs a chart. Scores at any cap other than 4 can't be reached in the game.

**Score Clone Hero's Note Shuffle.** The `Note Shuffle` setting, off by default, scores the chart the way the game's Note Shuffle modifier rearranges it: Clone Hero 1.1's way, or 1.0's with `1.0 rules` on. The game's rearrangement is the same every time for a given chart and drum setting, so Hydra Deluxe can work it out. The Paths, Preview, Stars and Dynamics tabs and batches all follow the setting. Shuffled results are saved beside the normal ones, so turning it off brings your normal results straight back. `Compare with dmleaderboards...` is greyed out while it's on, because dmleaderboards scores don't say whether Note Shuffle was on. A chart that Clone Hero freezes on with Note Shuffle on gets no path, and Hydra Deluxe says so.

**Change the judgment calls.** A few rules are judgment calls, not facts read from Clone Hero, and `hydra_rules.ini` lets you change them. How many tied paths to keep is Hydra Deluxe's own choice: the public version doesn't cap them. Two others start from the public Hydra's rules. The backend leeway's 3 ms default is DragonDelgar's number, kept so both versions use the same rule. What a squeeze-out costs starts at the public version's rule, where only one note of the chord loses its Star Power doubling, and `hydra_rules.ini` lets you change it. The [user guide](UserGuide.md#scoring-rules-hydra_rulesini) lists every key.

**Score by Clone Hero 1.0's fill rule.** Clone Hero 1.1 changed when a drum fill appears. The `1.0 rules` setting analyzes under the old 1.0 rule, and keeps those results beside the 1.1 ones. It also follows 1.0 for flams and for Note Shuffle: a flammed blue tom becomes a yellow tom plus a green tom, and Note Shuffle moves the notes the way 1.0 does. `hydra_batch --legacy-fills` does the same from the command line, and `hydra_fillcompare` shows every chart where the two rules disagree. It's for pricing runs recorded on 1.0.

## What the public version has that this one doesn't

**The runfolder script.** Public Hydra's `hydra_runfolder.py` analyzes a folder and writes JSON, and its newer code also writes CSV. This version has `hydra_batch` and the in-app path report instead. It has no JSON or CSV export.

**A portable zip.** Public releases are a zip you can run from anywhere. This version's releases are an installer only.

**Changes made after v1.3.1.** The public version's main branch has kept moving since the split. It added dynamic kicks and handling for Star Power that ends after the song's final note. This version made its own fixes for both (1.7.9 and 1.7.3). The two sets of fixes were written separately, and nobody has checked that they give the same numbers.

**DragonDelgar's wiki and community.** Public Hydra has DragonDelgar's wiki, which explains the notation and the mechanics, and the community around it. Hydra Deluxe has no wiki of its own. Its code and releases are public at [splax77/hydra-deluxe](https://github.com/splax77/hydra-deluxe), and its own docs are the [User Guide](UserGuide.md) and this page.

## Moving from the public version

This version doesn't read `records.json`, so your old results don't carry over. Add your song folders, scan, and analyze again. `Analyze library...` does the whole library in one go.

## Release history since the split

| Version | What it added |
|---|---|
| 1.4.1 | The C++ port, a SQLite database, batch analysis and the path report |
| 1.5.0 | The installer, the 85 ms timing step, timing-scale warnings on squeezes |
| 1.6.0 | The Preview, and the SP cap as a setting |
| 1.7.0 | One saved result per settings combination, and the Preview follows the chosen path |
| 1.7.3 | Backends for a last activation that runs past the end of the chart |
| 1.7.6 | The Clone Hero 1.0 fill rule (command line only), and the Preview's SP meter |
| 1.7.7 | The exact SP end saved with each result |
| 1.7.9 | Ghost and accent kicks, the overfill warning, the 60 ms early fill window, `.srb` audio |
| 1.7.10 | The Dynamics tab |
| 1.8.0 | `hydra_rules.ini`, and a running score and step controls in the Preview |
| 1.8.1 | Charts with three- or four-pad chords |
| 1.8.2 | The SP drain box, and much faster analysis and saving |
| 1.8.3 | The Stars tab |
| 1.8.4 | Results stay current across releases that don't change the analysis |
| 1.9.0 | The redesigned screen: song panel, sortable library, search filters, timeline |
| 1.9.1 to 1.9.6 | Polish: early-fill badges, clearer squeeze tips, every timing scale shown |
| 1.9.7 | The `1.0 fills` setting in the app |
| 2.0.0 | The new name, Hydra Deluxe |
| 2.1.0 | Clone Hero's own rules for disco flip, 2x kick and phrase ends; squeeze scales from the true SP end; the SP end mark in the Preview |
| 2.2.0 | `hydra.db` saves only each analysis's summary, so it is much smaller, and opening a song runs the analysis again for its paths; faster analysis and lower memory use |
| 2.3.0 | The Paths tab groups paths into one fold per score again; the best all-0 path may let an early fill pass (E1) |
| 2.4.0 | Clone Hero 1.1's Note Shuffle; the reports open in Hydra windows; one Analysis settings button; a 2x kick and a normal kick on one tick merge as in Clone Hero; .sng and .srb charts use Clone Hero's song id |
| 2.5.0 | The Preview counts stars and shows the next activation's path notation; table columns fit their usual text first, then grow; report windows reopen maximized on their own monitor; a sound device that won't start shows the muted-preview warning; damaged .srb and .mid files are refused cleanly |
| 2.6.0 | The Preview draws drum lanes (rolls and trills) on the pads Clone Hero lights; reworded tooltips, and the `(?)` markers wrap their text |
| 2.7.0 | The Preview's text boxes share one look, and its scrubber ends where playback ends; clearer words in the dmleaderboards comparison; .sng and .srb names trimmed like folder charts' |
| 2.8.0 | Star Power length, measure lines and generated fills follow Clone Hero's measure grid; early fills reach 85 ms; the path report covers the whole library and builds from saved paths; a `Can't analyze` status and chip |
| 2.9.0 | The Preview shows a solo box like Clone Hero's; its step buttons move 10 ms; its SP meter shows on every song |
| 2.9.1 | The Paths tab says how many backend rows `Hide backend rows beyond` hides; a MIDI drum track loads under either name Clone Hero accepts, `PART DRUMS` or `PART DRUM`, in any mix of upper and lower case |
| 2.9.2 | A MIDI chart never reads drums from its first track, and takes practice sections only from the first `EVENTS` track, as in Clone Hero; the right side of the Paths tab opens with every activation row and fold closed, and the `Backend timings` table has no lead-in paragraph |
| 2.9.3 | An activation row on the Paths tab opens with its `Backend timings` table showing; `Multiplier squeeze` and `Score breakdown` start open again |
| 2.9.4 | With Note Shuffle on, a drum lane in the Preview lights every pad its shuffled notes land on |
| 2.10.0 | A song ends where Clone Hero ends it: at the chart's end event when it comes before the stated length, plus one second; the Paths timeline, the Preview's scrubber, its clock and playback all stop there |
| 2.10.1 | The Preview lights the lanes for the half measure before a generated fill's chord again; a chart with a note far into the song no longer hangs fill placement, and a MIDI file cut off in a track header is read safely |
| 2.10.2 | Song names saved in an older text format, such as `Szamár Madár` or `Pokémon Theme`, show their accented letters after the next scan |
| 2.11.0 | Hydra Deluxe checks GitHub once a day for a newer release and installs it when you click `Update`, after checking its signature; an activation row on the Paths tab shows every timing badge it has |
| 2.11.1 | A character Hydra Deluxe's own fonts lack, such as a Korean or Cyrillic letter in a song name, draws from a Windows font instead of as `?` |
| 2.12.0 | Hydra Deluxe checks for a newer release each time it starts and shows the version, and whether a newer one is out, in a bar at the top of the window |
| 2.12.1 | An activation row on the Paths tab names only the frontend timing scales its backend rows and squeezes use |
| 2.13.0 | The library has an `Album` column, an `album:` search and the `squeeze>` and `squeeze>=` filters; Clone Hero 1.0 mode counts measures the way the rest of the app does when it places generated fills, so every saved result reads `Stale` |
| 2.13.1 | With a song open, every library row shows its album under the artist, with or without a search |
| 2.13.2 | Hydra Deluxe starts a scan by itself when it opens a library an older version scanned, so what the new version reads from your charts shows without a click on `Scan library` |
| 2.14.0 | The song header and the Dynamics tab show how many 2x kicks a chart has, in gold; with `2x Bass` off, the Dynamics tab says in orange that they are not counted |
| 3.0.0 | The Path Builder, a second program, lets you build your own path and shows what each activation costs; the Paths tab shows Clone Hero's own hit window on every squeeze and early fill; some drum charts read the way Clone Hero reads them, so every saved result reads `Stale` |
| 3.0.1 | The Paths tab's `Dynamic Hit Window:` row names each note `frontend` or `backend` with its chord, matches the squeeze sentence above it, and its tag reads `safe` instead of `spare` |
| 3.0.2 | On a squeeze, the `Dynamic Hit Window:` row names the activation note `frontend` and the SP-end note `backend`, for a squeeze in and a squeeze out alike; an early fill row shows its note with no word |
| 3.1.0 | The Preview marks the SP end with its railings: they are teal while Star Power runs and grey everywhere else, and the teal floor is brighter; the magenta line across the lanes and the two triangles are gone |
| 3.1.1 | On a path that squeezes, the Preview draws Star Power where the squeeze happens: a squeeze-out ends it as the squeezed note crosses the strikeline, and a squeeze-in refills the SP gauge on the squeezed note; the Path Builder names the squeezed-out note's measure as the end |
| 3.1.2 | An `Early fill window` setting, 60 ms by default and from 0 to 85 ms, the same on both sides of a fill's deadline, so every saved result reads `Stale`; each squeeze box in the Paths tab says one sentence; a library analysis no longer slows down on each save |
| 3.2.0 | `1.0 fills` places generated fills and times their deadline as Clone Hero 1.0 does, so every saved result reads `Stale`; the activation note ranks any cymbal above any tom, as Clone Hero does; a squeezed-out note past the SP end reads like any other note there |
| 3.3.0 | A `Song speed` setting, 100% by default, times a chart at the speed you play it, and the Preview plays at that speed; a `Safe paths` setting, off by default, keeps only paths whose every `Dynamic Hit Window:` row reads `safe`; both reports export to Excel; the dmleaderboards comparison shows `Timing required` in place of `% of opt` |
| 3.4.0 | An `Effective figures` checkbox on the Paths tab, off at each start, hides every effective figure in the Activations list and shows them in gray when on; a squeeze box can add an `Effective:` line with the frontend note's scaled window; a squeeze in at exactly 0.0 ms reads the late side of its scale, as its tag does |
| 3.5.0 | A late squeeze in is paid the Star Power points of the same-pad notes before it, as Clone Hero hits them in chart order, so every saved result reads `Stale`; a squeeze reads `short` when its split presses leave a nearby same-pad note impossible to hit, with a warning line in its box, and `Safe paths` follows that; the Preview brings its sound back by itself when the audio device stops |
| 3.5.1 | While the song panel is open, every library row shows the song's folder under its title, search or not, and the `charted by` line is gone; a new library search keeps the open song where it sat, or brings it into view |

Each release's full notes are on the [releases page](https://github.com/splax77/hydra-deluxe/releases).
