# Hydra Deluxe User Guide

This guide walks through Hydra Deluxe's screen in the order you meet it: the version bar and the toolbar, the analysis settings, the library and its search, the song panel with its four tabs, analyzing the whole library, the reports, and last the Path Builder, a second program.

It covers Hydra Deluxe only. The public Hydra by DragonDelgar has a different screen; see [how the two differ](differences-from-public-hydra.md). For what the path notation and squeezes mean, see the [public Hydra wiki](https://github.com/DragonDelgar/hydra/wiki).

## The main screen

Hydra Deluxe has one main screen. The version bar runs along the top of the window, with the toolbar under it, and the library fills the rest. The `Analysis settings` button, at the toolbar's left end, opens the settings panel in a column down the left edge of the window.

![The toolbar, the library and Burnout open in the song panel on its Paths tab](images/main-screen.png)

*The main screen with the 98 charts of Hydra Deluxe's test library loaded, and Burnout open on its Paths tab. The chips above the table count the charts in each state.*

Click a song and the song panel opens beside the library. Drag the library's right edge to give either side more room. Hydra Deluxe remembers the width.

When something happens that you should know about, a message appears under the toolbar. A plain notice fades by itself. A problem stays, in orange, until you dismiss it with its `X`.

### The first start after updating

The first start after any update, from the app or by running the installer yourself, shows `Updated to Hydra Deluxe <version>.` in the version bar once, with an `OK` button. The check for a newer release still runs behind it. When you click `OK`, the bar shows what that check found.

Your library and results live in a file called `hydra.db`, next to the program. A new version sometimes stores its results in a new layout. When it does, the first start after updating converts the file. This happens once.

A quick update shows nothing: the window opens and the library appears. If it takes a moment, a box in the middle of the window says:

> Updating your library file for this version of Hydra
>
> This happens once. Your charts and results are kept.

Under that, `Updating the results table...` comes with a bar that counts the results converted, like `12,345 / 38,009`. Then `Reading your charts...` and `Reading your results...` show while Hydra Deluxe reads your library, each with a bar that counts your charts. When the box goes away, your library is there as before. A result made by an older version reads `Stale` when the new version analyzes charts differently. Click the song or run a batch to refresh it.

On any start, if opening your library takes longer than usual, for example while a drive wakes from sleep, the window shows `Opening your library...` while the library file opens. Then `Reading your charts...` and `Reading your results...` follow, each with a bar that counts your charts, until the library appears.

You can close the window during the update. Hydra Deluxe stops and leaves `hydra.db` exactly as it was. The next start runs the update again from the beginning.

If the update fails, a message box shows this sentence, with the error from Windows or the database under it:

> Hydra couldn't update its library file (hydra.db) for this version. Your charts and results were not changed. Check that no other copy of Hydra or hydra_batch is running and that the disk isn't full, then start Hydra again.

Hydra Deluxe closes when you dismiss the box. Nothing in `hydra.db` has changed. Close any other copy of Hydra Deluxe or `hydra_batch`, free some disk space if the drive is full, and start Hydra Deluxe again.

A library file from a version older than 2.2.0 is too old to convert. Hydra Deluxe renames it to `hydra.db.pre-2.2.0`, replacing an earlier file of that name, and starts a fresh library. A box says:

> This library file is from a Hydra version older than 2.2.0, so Hydra set it aside as hydra.db.pre-2.2.0 and started a fresh library.

When you close the box, Hydra Deluxe scans your song folders, which it keeps in `hydra_settings.ini`, next to the program. Your songs come back as `Not analyzed`. If a song folder can't be read, no scan starts, the list stays empty, and the line under the toolbar says `Your library needs a scan, but <folder> cannot be read. Click Scan library when it is back.` This version doesn't read the old results in `hydra.db.pre-2.2.0`, so delete that file yourself if you don't want it.

If the old file can't be renamed, a message box says so, with the reason from Windows in the middle of the sentence, and Hydra Deluxe closes when you dismiss it:

> This library file is from a Hydra version older than 2.2.0, and Hydra could not set it aside: <reason>. Close any program using hydra.db and start Hydra again.

`hydra_batch` and `hydra_fillcompare` never rename the file. Given one older than 2.2.0, they stop and say that opening it in Hydra sets it aside and starts a fresh library.

### The version bar

The version bar is the strip across the top of the window, above the toolbar. It is always there. On the left, `Hydra Deluxe <version>` names the version you run, in larger text. It is only text: clicking it does nothing.

After the name, a dot and a sentence say whether a newer version is out. The dot is green when you are up to date and amber when a newer release is known. In every other state it is grey. When nothing is in progress, the sentence is one of these:

- `Up to date`, with a green dot, when the latest release on GitHub is no newer than the version you run.
- `Checking for updates...` while the check that runs at each start is under way.
- `Hydra Deluxe <version> is available.`, with an amber dot, when a newer release is out. See [When a new version is out](#when-a-new-version-is-out).
- `Hydra couldn't check for updates when it started.`, with the reason dimmed after it, when the check failed.
- `Only the installed copy of Hydra Deluxe checks for updates.`, dimmed, in a copy of `Hydra.exe` the installer didn't put in place, such as one you copied to another folder. That copy never checks.

While an update downloads or installs, the bar shows that step instead, with its buttons.

### Toolbar

The toolbar starts with the `Analysis settings` button, at its left end. After it come `Manage folders... (N)`, `Scan library`, `Analyze library...` and `Compare with dmleaderboards...`. `Open path report` sits at the right edge whenever your library has songs and neither `hydra_settings.ini` nor `hydra_rules.ini` has an error.

`Analysis settings: ...` shows the settings your analyses run under, and opens the panel where you change them. See [Analysis settings](#analysis-settings).

`Manage folders... (N)` opens the `Song folders` window, where you choose which folders Hydra Deluxe reads. N is how many folders you have. Click `Add folder...` and pick your Clone Hero song folder, or any folder of charts. Hydra Deluxe finds every chart in its subfolders too. Each folder in the list has a red `X` that removes it, after you confirm. `Close` closes the window. After you add or remove a folder, and while at least one folder is left, a `Scan now` button appears beside `Close`. It closes the window and starts a scan, because a changed list only takes effect when you scan.

Removing a folder takes its songs out of the list at the next scan, and that scan also deletes the saved results of the songs it took out. If you add the folder back later, its songs come back as `Not analyzed`.

Hydra Deluxe reads `notes.mid` or `notes.chart` folders with a `song.ini`, `.sng` archives, and the `.srb` bundles that Clone Hero's built-in setlist ships with. Adding the game's own `Clone Hero_Data\StreamingAssets\songs` folder brings in the default songs too.

`Scan library` reads your folders and updates the song list. A song needs a valid ini file to show up. A song that fails is skipped. Re-scans are fast, because a chart whose file size and timestamp haven't changed is not read again.

Hydra Deluxe also starts this scan by itself every time you open it, so songs you added, removed or edited while it was closed are picked up. Songs stay in the list as they were until the next scan, even if you changed their files. If you add, remove or edit songs while Hydra Deluxe is open, click `Scan library`.

A scan runs in the background, and you can keep browsing and open songs while it does. A strip under the toolbar shows its progress with a bar, the time so far and an estimate of the time left. The list changes once, when the scan ends. To stop a scan part-way, click `Cancel` in the strip. The old library stays as it was, and the next scan starts when you click `Scan library` or open Hydra Deluxe again.

When a scan ends with no problems, the strip goes away, and the line under the toolbar says `Done: N songs found.` for a moment. When there were problems, a strip stays with that sentence and a list headed `N problems during the scan:`. After you cancel, the strip says `Scan cancelled. The library was left unchanged.` Click its `X` to close either one.

A scan deletes the saved results of songs it no longer finds, and that includes the scan at every open. If a scan runs while some songs are moved out of your folders, they read `Not analyzed` when you put them back and scan again.

If one of your song folders can't be read, nothing is scanned, and your songs and results stay as they were. The line under the toolbar says `<folder> cannot be read, so nothing was scanned. Click Scan library when it is back.` When you open a library that an older version scanned, it says `Your library needs a scan, but <folder> cannot be read. Click Scan library when it is back.` A song folder that is still there but empty can be read, so its songs leave the list and their saved results are deleted.

`Analyze library...` analyzes many songs at once, in the background. While a search or a chip other than `All` narrows the list, the button reads `Analyze shown (N)...` and analyzes only the N songs the table shows. A filter Hydra Deluxe can't read narrows nothing, so with only `stars:9` typed and the `All` chip on, the button still reads `Analyze library...`. See [Analyzing the whole library](#analyzing-the-whole-library).

`Compare with dmleaderboards...` compares a player's leaderboard scores with your stored results at SP cap 4, Clone Hero's rule, whatever your `SP cap` setting says. It works only under Expert, with `1.0 rules` off and Note Shuffle off. With any other settings the button is greyed out, and hovering it says which setting is in the way. See [Reports](#reports).

`Open path report` opens the path report in its own window. When the report has to be built, Hydra Deluxe first analyzes every song that has no current result. The button appears whenever your library has songs and neither `hydra_settings.ini` nor `hydra_rules.ini` has an error, and it stays while a report is open or building. While a report builds, it reads `Building path report...`. You can still click it, and the window shows that the report is building. See [Reports](#reports).

While a batch runs, `Scan library` and `Analyze library...` are greyed out, and hovering them says `A batch is running.` While a scan runs, both are greyed out too, and hovering them says `A scan is running.` The `Start analyzing` button in the `Analyze library` window and the `Analyze` button in the path report window are also greyed out until the scan ends. `Scan library` is also greyed out when you have no folders, and while `hydra_settings.ini` has an error. `Analyze library...` is also greyed out when there is nothing to analyze, and while `hydra_settings.ini` or `hydra_rules.ini` has an error.

#### When a new version is out

Hydra Deluxe checks for a newer release each time it starts and tells you in the version bar. Click `Update` to download and install it; nothing is installed until you do.

The check asks GitHub for the latest release. Only the copy the installer put in its folder checks, so a copy of `Hydra.exe` you moved somewhere else never does. When the release is newer than the version you run, the version bar reads `Hydra Deluxe <version> is available.` with an amber dot and three buttons: `Update`, `Skip this version` and `Later`. Hover over the sentence to read the release's notes.

`Update` downloads the installer. The bar shows `Downloading Hydra Deluxe <version>...` with the megabytes received so far, a bar and a `Cancel` button. `Cancel` stops the download and brings the three buttons back. When the download finishes, the bar reads `Checking the download...` while Hydra Deluxe checks the file against the release's signature, then `Starting the installer...`.

Windows then asks for permission to run the installer. If you say yes, Hydra Deluxe closes while the installer runs and opens again when it finishes. If you say no, Hydra Deluxe keeps running unchanged, and the bar reads `The installer didn't start, so Hydra wasn't updated.` with the three buttons back, so `Update` tries again. The same sentence appears when Windows can't start the installer, with Windows' reason dimmed under it.

`Later` puts away `Skip this version` and `Later` until you next start Hydra Deluxe. The bar keeps the amber dot, `Hydra Deluxe <version> is available.` and its `Update` button, so you can still update in this run. The next start offers the release again with all three buttons.

`Skip this version` stops the offer for that version. While it is the latest release, every start shows `Hydra Deluxe <version> is available.` with the amber dot and `Skipped.` dimmed after it, and no buttons. A newer release is offered as usual. To install a skipped release anyway, download its installer from GitHub and run it.

If the download doesn't pass the check, Hydra Deluxe deletes it and doesn't install it. The bar says:

> Hydra couldn't verify the update it downloaded, so it was not installed. Try again later, or download the release from GitHub yourself.

When the check at start-up fails, for example with no internet connection, the bar reads `Hydra couldn't check for updates when it started.` with the reason dimmed after it, and no buttons. The next start tries again. When the trouble is the connection, the reason names GitHub, for example `Hydra couldn't reach GitHub. Check your internet connection and try again.`, `GitHub didn't answer in time. Try again later.`, `GitHub sent a reply Hydra couldn't read. Try again later.` or `GitHub returned an error (HTTP <code>). Try again later.`

A problem after you click `Update` shows in the bar too, with the reason dimmed under it. A failed update has a `Later` button that puts the line away, and an `Update` button that tries again.

When the latest release is no newer than the version you run, the bar reads `Up to date` with a green dot.

## Analysis settings

The `Analysis settings` button sits at the left end of the toolbar. Click it to open the settings panel, which holds every setting that shapes an analysis. The panel opens as a column down the left edge of the window, straight under the button, and the button stretches to the column's width. The column pushes the library and the song panel to the right, so it covers nothing, but both get narrower while it is open. Click the button again to fold the column away.

![The settings column with every setting at its default](images/analysis-settings.png)

*The settings column with every setting at its default. `Reset to defaults` sits at the bottom.*

The button's label names only the settings you have changed from their defaults, joined with ` · `, for example `Analysis settings: Hard · Note Shuffle`. With every setting at its default it reads `Analysis settings: defaults`. When the toolbar has no room for the whole label, or the open column is narrower than the label, the label is cut short; hover over the button to read all of it.

The panel has three groups. A change applies the moment you make it, and there is no Apply button. The column stays open while you change settings, open songs and use the rest of the window. Only a click on the button folds it. `Escape` doesn't fold it: with a song open, `Escape` closes the song and leaves the column open. In an open list, such as `Difficulty`, `Escape` closes only the list.

While the column is open, the line under the toolbar and the scan and batch strips sit to its right, above the library. `Hide library` gives the song panel all the room to the right of the column. Hydra Deluxe remembers whether you left the column open, and opens it again at the next start if you did.

| Group | Setting | Default |
|---|---|---|
| `Chart` | `Difficulty` | Expert |
| `Chart` | `Pro Drums` | on |
| `Chart` | `2x Bass` | on |
| `Chart` | `Note Shuffle` | off |
| `Clone Hero rules` | `SP cap` | 4 bars |
| `Clone Hero rules` | `1.0 rules` | off |
| `Clone Hero rules` | `Early fill window` | 60 ms<!-- default: Settings::early_fill_window_ms --> |
| `Clone Hero rules` | `Song speed` | 100%<!-- default: kNormalSpeedPercent --> |
| `Paths kept` | `Score range` | 4<!-- default: kDefaultDepthValue --> scores |
| `Paths kept` | `Path limit` | on<!-- default: Settings::mslimit_enabled -->, 10 ms<!-- default: Settings::mslimit_value --> |
| `Paths kept` | `Safe paths` | on<!-- default: Settings::safe_paths --> |

At the bottom of the panel, `Reset to defaults` puts every setting in the panel back to its default in one click, so the button reads `Analysis settings: defaults` again. It leaves your song folders and everything outside the panel alone. Hover over it to see what it will undo, for example `Resets: Pro Drums off · SP cap 5 bars`. It is greyed out when the settings are already the defaults.

Each setting applies to every song, not only the one you have open. A result is saved together with the settings it ran under. Change a setting and the library shows the results for the new settings; a combination you haven't analyzed yet shows its songs as `Not analyzed`. Change it back and the old results come back, with no batch to run. A song open in the panel is analyzed again under the new settings, the same as clicking it.

While a batch runs, the settings are locked. The button's label ends in ` (locked)`. The panel still opens, but its controls and `Reset to defaults` are greyed out and it says `Stop the batch to change these.` Opening a song never locks them. Changing a setting while the song is still analyzing starts it again under the new settings.

### What each setting does

`Difficulty` picks the difficulty to analyze and preview: Expert, Hard, Medium or Easy.

`Pro Drums` analyzes with cymbals and toms as separate notes, the way Clone Hero scores Pro Drums.

`2x Bass` includes the chart's 2x kicks, like Clone Hero's Double Kick modifier. It works at every difficulty. Each difficulty has its own 2x kicks, though few charts have any below Expert. For example, say you have a song open with 2x Bass on and want to see it with 1x bass. Uncheck `2x Bass` and the song is analyzed again without its 2x kicks. Check it again and the 2x result comes back.

`Note Shuffle` scores the chart the way Clone Hero's Note Shuffle modifier rearranges it: Clone Hero 1.0's with `1.0 rules` on, and Clone Hero 1.1's with it off. The game moves notes between pads, and the move is the same every time for a given chart and drum setting. Clone Hero 1.0's shuffle can leave two notes on one pad, or a note on no pad at all. You hit two notes on one pad with two presses. A note on no pad can't be hit: it scores nothing, it ends your streak once the rest of its chord is paid, and a Star Power phrase that holds one gives no Star Power. So each Difficulty, Pro Drums and 2x Bass choice gets its own shuffled result, kept beside the unshuffled one. The Paths, Preview, Stars and Dynamics tabs and batches all use the shuffled chart while it's on. If Clone Hero would freeze trying to shuffle a chart, that chart shows no path, and a sentence saying so takes its place. The leaderboard comparison is off while Note Shuffle is on, because leaderboard scores don't say whether it was used.

`SP cap` is the most bars of Star Power the meter can hold during the analysis. 4 is Clone Hero's rule and the default. Leave it at 4 for paths you mean to play. Any other number is a what-if: its scores can't be reached in the game. At 1 bar no path can activate Star Power, and the Paths tab says so. Results are kept per cap, so a 4-bar result and a 16-bar result for the same song sit side by side. The leaderboard comparison always reads the 4-bar results, whatever this setting says.

`1.0 rules` follows Clone Hero 1.0's rules instead of 1.1's, for drum fills, disco sections, flams and Note Shuffle. Its tooltip reads `Follow Clone Hero 1.0's rules instead of Clone Hero 1.1's for when drum fills spawn, where disco sections swap red and yellow, which pads a flam becomes and how Note Shuffle rearranges a chart. Tick this only for runs played on Clone Hero 1.0.` A flam is a marker in a MIDI chart that turns one drum note into two. On a flammed blue tom, 1.1 keeps the blue tom and adds a green tom, while 1.0 makes it a yellow tom plus a green tom. This applies with Note Shuffle on or off. A disco section is a stretch of a drum chart where Pro Drums swaps red and yellow, marked by text events in the chart. 1.0 reads those markers by its own rule, so a section can start or end at a different marker than under 1.1. A fill only appears if your Star Power was ready in time. Clone Hero 1.1 wants it ready 4 beats before the fill. 1.0 wanted it about one fill-length before, so short fills were looser and long fills stricter. On a chart with no fills of its own, 1.0 also places the fills by its own rule, so they can sit on other measure lines than under 1.1. Leave it off for current Clone Hero, and check it to price a run played on 1.0. Results are kept per rule, so a song can hold a 1.1 result and a 1.0 result side by side. The leaderboard comparison needs it off. Everywhere else, Hydra Deluxe names the two rules `Clone Hero 1.0` and `Clone Hero 1.1`, or `CH 1.0` and `CH 1.1` in narrow columns.

`Early fill window` sets how far from a fill's deadline your Star Power may come ready and still count as an early fill (the `E` in a path). Ready up to this many ms after the deadline, you can still summon the fill by hitting early; later than that, the fill never spawns, so no path activates there. Ready less than this many ms before the deadline, the activation is marked `E`. One number sets both sides. It starts at 60 ms and goes from 0 to 85 ms, the timing step. At 0 no activation is an early fill. Results are kept per window, so a 60 ms result and an 85 ms result for the same song sit side by side.

`Song speed` analyzes the chart at the song speed you set in Clone Hero, as a percent. 100% is the chart's own speed and the default, and the box takes 10% to 5000%, the game's own limits. Clone Hero plays every note sooner or later by the speed, but each note's hit window stays the same size in real time. Hydra Deluxe follows the same rule. Every squeeze and timing figure, every time on the Paths tab, the Preview and the Path Builder, and the song's length are in played time at that speed, so at 200% a squeeze needs half the milliseconds it needs at 100%, and the song is half as long. The timing bands don't move: the `Rating` words and the report's timing tiers stay in steps of 85 ms at every speed, so a faster speed can make a squeeze easier. The `Early fill window`, the `Path limit` and the backend leeway count played milliseconds too. Star Power lasts the same number of beats at every speed, and so does Clone Hero 1.1's 4-beat fill deadline; only how long they take in real time changes. The game builds the `Dynamic Hit Window:` row from the real-time gaps between notes, so the row's windows narrow at faster speeds. The Preview plays the song at this speed, with the audio time-stretched so its pitch stays the same. Results are kept per speed, so a 100% result and a 150% result for the same song sit side by side. The leaderboard comparison always reads the 100% results, whatever this setting says.

`Score range` sets how many extra paths below optimal to keep, and its dropdown picks the unit. `scores` keeps the next few distinct scores under optimal. `points` keeps every path within that many points of optimal. These paths are a little worse, but handy when the optimal path is awkward to play. More paths make the analysis slower.

`Path limit`, when checked, keeps extra paths only when every squeeze and required early fill on them is within this many milliseconds. That keeps alternates you can realistically hit. A path that ties the best score is kept even when its timing is over the limit, and its figure shows in orange; below the best score, a path over the limit is dropped. Lower or negative values demand more slack. The limit compares raw milliseconds: for a squeeze, the gap at the SP end; for an early fill, the gap at the fill deadline. It does not account for frontend timing scaling (see the Paths tab), so a kept path can be a bit harder than its number suggests where an activation has a scale line (the Paths tab shows it when `Effective figures` is on).

`Safe paths`, when checked, drops every path that holds a squeeze or early fill whose `Dynamic Hit Window:` row reads short (see the Paths tab). It drops the best path too, so the paths you see are the best ones whose every row reads `safe`. It is separate from the `Path limit`: neither setting reads the other, and a path that ties the best score gets no exception here. It is on by default. The Path Builder follows it too, for the windows you pin as well as the ones it picks for you. When a window you pin reads short, the Path Builder refuses it and says why. To pin it anyway, uncheck `Safe paths`. Results are kept per setting, so a result with Safe paths on and one with it off sit side by side.

## Searching the library

The library lists every song from the latest scan, one row per song. Click a song to open it. Its columns are `Title`, `Artist`, `Album`, `Charter`, `Folder` and `Best path`. The album comes from the chart's song.ini, or from the file itself for a `.sng` or `.srb` chart. A song whose chart names no album shows an empty `Album` cell.

Click a column heading to sort by it. Right-click the heading row to hide or show a column; every column but `Title` can be hidden. Hydra Deluxe remembers which columns are hidden and the sort. While the song panel is open, the `Album`, `Charter` and `Folder` columns hide to save room, and they come back when you close it. The columns always stay in this order.

Song names show without Clone Hero's colour and style tags, here and in the report windows. A name that is nothing but tags reads `(unknown)`.

Columns that never cut their text, such as numbers, are as wide as their widest entry. The text columns split the room that is left in fixed shares, so their widths never follow their text. An entry longer than its column ends in `…`; hover over it to read all of it. No column gets narrower than its heading. When the window is too narrow even for the headings, the table scrolls sideways. Every table in Hydra Deluxe sizes its columns this way. You can drag a column's edge to resize it. In the Library, the width holds until a scan reloads the list or you change the search.

The `Best path` cell shows the song's state under the current analysis settings:

| The cell shows | It means |
|---|---|
| `Not analyzed` | There is no result yet. |
| A score and a path, like `378,315  3- 1 2` | The optimal path. |
| `Stale` | The result is out of date. Either another version of the app made it, or it was made under different rules in `hydra_rules.ini`. Click the song or run a batch to refresh it. If the cause was a rules edit, switching the rules back brings the result back. |
| Nothing | The song was analyzed, but the analysis kept no path. Its panel says `No paths found.` |
| `Can't analyze` (dim) | Hydra Deluxe tried, and something in the chart file itself stops the analysis, like `No Expert Pro Drums notes in this chart.` |

Hover a `Not analyzed` or `Stale` cell for the same explanation. Hovering a `Can't analyze` cell shows the reason, with a line of details under it when there are any.

Hydra Deluxe remembers four kinds of failure, because each comes from the chart file and happens again on every try: the chart has no notes for your difficulty and drum type, a timing line Hydra Deluxe refuses, a chart Clone Hero freezes on with Note Shuffle on, and a file Hydra Deluxe can't read or that is damaged. A failure is saved with the settings it happened under, like a result. Hydra Deluxe tries the song again on its own once its file changes, for example after you download it again, because a changed file counts as a new chart. Any other failure, such as a song file that was moved, isn't remembered, so the song stays `Not analyzed`. Clicking a `Can't analyze` song still analyzes it, and its panel shows the same reason.

The chips above the table filter by state: `All`, `Not analyzed`, `Stale`, `Analyzed` and `Can't analyze`, each with its count, like `Can't analyze (N)`. A chip with a count of 0 is greyed out.

### The search box

Type in the search box, which reads `Search song, artist, album, charter, or folder` while it's empty, to narrow the list. `Ctrl+F` jumps to it. `Escape` or its `X` clears it. The heading above shows how many songs match, like `Library 5 of 98 charts`. The text that matched is highlighted in gold. When no song matches, the list says `Nothing matches.`

![The search box holding squeeze<=20, with the Search tips list open under it](images/search-tips.png)

*A search for `squeeze<=20` keeps 87 of the 98 test charts. The `Search tips` list under the box shows every filter.*

The line under the box reads `Type any words, or narrow it down.` Click `Search tips`, the link after it, to see every filter, one per line: an example to type, then what it does. `Escape` or a click outside closes the list and leaves your search as it was.

Searching ignores case and accents, so `ALLISTER` finds Allister and `beyonce` finds Beyoncé. Colour and style tags in song names are ignored too. The examples below come from Hydra Deluxe's test library.

| You type | What it matches | Example |
|---|---|---|
| words | songs whose title, artist, album, charter or folder contain every word, in any order | `day green` finds Burnout by Green Day |
| `"quoted text"` | that exact phrase | `"dance gavin dance"` finds the band's 2 songs |
| `artist:` | the word or phrase in the artist only | `artist:rush` finds YYZ |
| `album:` | the album only | `album:mothership` finds Dance Gavin Dance's 2 songs from Mothership |
| `charter:` | the charter only | `charter:onyxite` finds 8 songs |
| `folder:` | the folder only | `folder:"tier 4"` finds the 5 songs in Tier 4 |
| `title:` | the title only | `title:everlong` finds Everlong |
| `stars:N` | songs whose best path earns exactly N stars (0 to 7, or 0 to 5 in Stage Tour) | `stars:7` finds Burnout once it is analyzed |
| `stars:gold` | songs whose best path earns gold stars | works in Stage Tour only, since Clone Hero has no gold stars |
| `squeeze<=N` | songs whose best path's hardest squeeze or required early fill is N ms or less | `squeeze<=200` keeps Burnout (163.0 ms); `squeeze<=20` drops it |
| `squeeze<N` | songs whose best path's hardest squeeze or required early fill is less than N ms | `squeeze<200` keeps Burnout (163.0 ms); `squeeze<163` drops it |
| `squeeze>N` | songs whose best path's hardest squeeze or required early fill is more than N ms | `squeeze>20` keeps Burnout (163.0 ms); `squeeze>163` drops it |
| `squeeze>=N` | songs whose best path's hardest squeeze or required early fill is N ms or more | `squeeze>=163` keeps Burnout (163.0 ms); `squeeze>=200` drops it |

You can mix them: `charter:hoph2o stars:7`. A song at exactly N ms matches `squeeze<=N` and `squeeze>=N`, and drops out of `squeeze<N` and `squeeze>N`. A low and a high squeeze filter together give a range: `squeeze>=10 squeeze<=200` keeps Burnout. A path that needs no timing passes any `squeeze<=` or `squeeze<` limit and never matches `squeeze>` or `squeeze>=`, since it has nothing to squeeze.

`stars:` and the squeeze filters only look at current results. A song that is `Not analyzed`, `Stale` or `Can't analyze` never matches them. A filter Hydra Deluxe can't read, like `stars:9` or `squeeze=20`, shows a short note under the search box and is left out of the search.

While the `Album` column is hidden, every row is two lines tall and shows the song's album under the artist, whether you search or not. So with the song panel open you still see each song's album. A song with no album leaves that line empty. If you also hide `Artist`, the album has nowhere to go and is not shown.

While the song panel is open and the `Folder` column is hidden, every row shows the song's folder under the title, whether you search or not. Text your search matched is highlighted in gold, on the title and on the line under it.

## The song panel

Click a song to open its panel beside the library. Opening a song analyzes it under the current settings and shows its paths. The top shows the title, the artist and the charter. The `<` and `>` buttons step to the previous and next song in the list. The `X` button, or `Escape`, closes the panel.

`Hide library`, left of `<`, gives the song panel the whole window. It then reads `Show library`, which puts the library back at the width you left it. `<` and `>` still step through the list while it's hidden. Closing the panel always brings the library back. Hydra Deluxe remembers the choice, so the next song opens the same way, even after a restart.

`Open in Path Builder`, left of `Hide library`, opens the song in the [Path Builder](#path-builder).

Below the header is the headline: the best score, its path, and one line like `Optimal path · 7 stars`. In Stage Tour, a path that turns all five stars gold reads `Optimal path · gold stars`. When the chart has 2x kicks, that line also says how many there are and what share of the chart's kick notes they make up, like `Optimal path · 7 stars · 37 2x kicks (8%)` for Acid Romance. The count is the same with 2x Bass on or off. A chart with no 2x kicks shows no such part. Under it are four tabs: `Paths`, `Preview`, `Dynamics` and `Stars`.

Most songs take a few milliseconds to analyze, so the paths appear at once. A song that takes longer than 0.15 seconds shows `Analyzing chart...` with a progress bar and a `Cancel` button. Cancelling shows `Analysis cancelled.` with a `Try again` button, and nothing is saved for that song. Closing the panel or clicking another song cancels it the same way.

When the analysis finishes, the song's result is saved to the library if it was missing, `Stale` or different. So the library row and the panel always show the same numbers.

If the analysis fails, the panel says why in orange, with the error itself dimmed under it, and a `Continue` button. `Continue` clears the panel. A song the analysis kept no path for shows `No paths found.`

If the song's file has moved or been deleted since the last scan, the panel says `Song file not found.` and offers a `Rescan library` button. Its library row and result stay until the next scan, which deletes them if the song is still gone. If the chart was edited since the last scan, opening it reads the edited file, and the library row follows.

## Paths tab

The Paths tab lists the paths the analysis kept on the left. Click a path to show its activations on the right.

![The Paths tab for Burnout with activation 1 open](images/paths-tab.png)

*Burnout's optimal path with activation 1 open. Its squeeze sentence says to hit the `[ Y ]` (yellow) note more than 163.0 ms late, so it lands after Star Power ends.*

The list is grouped by score. Each score is a fold that shows the score and how many paths share it, like `378,315  1 path` on Burnout; click it to hide or show those paths. `Optimal` comes first. When several paths tie for the top score, all of them are optimal, because playing any of them earns the same score. Then come the extra paths under a heading like `Within 2 scores`.

Last comes `Best all-0 path`: the best path that activates at the first chance every time, with no skips. An early fill it lets pass reads `E1` and still counts as no skip: if you don't get that fill, the next one is your first chance anyway. Every squeeze and early fill on it is 0 ms or easier. It also shows how far it falls below optimal. This heading appears only when the all-0 path isn't already in the list above it, and it can hold several paths that tie.

Each path shows its own hardest timing right after it, like `3- 1 2   163.0 ms` under the `378,315` fold: the hardest squeeze or required early fill that path needs. It turns orange past the difficult limit. A path that needs no timing shows nothing there.

### The activations

The right side starts with a summary, like `Activations 3 · no SP left over`. Under it, a timeline runs from the first measure to the end of the song, with a gold mark for each activation. Hover the timeline to read which activation a mark is. A mark is outlined when its row has a timing badge, in orange when any of its badges is orange.

The timeline runs to the end of the song, worked out the way Clone Hero works it out, from the chart's own files. The song usually ends at its stated length: the `song_length` line in song.ini, the same key in a .sng, or the length stored in a .srb. When the chart also has an end event (`[end]` in a .mid, `end` or `[end]` in a .chart), the song ends at whichever of the two comes first. A stated length that ends before the chart's last note ends is wrong, so Hydra Deluxe ignores it, the same as when the chart states no length. Then the song ends at the end event, or, with no end event, where the last note of any instrument and difficulty ends (a sustain counts to its end). An end event less than one beat after that last note doesn't count, as in Clone Hero. Like the game, Hydra Deluxe adds one second after the end. Hydra Deluxe never opens the audio to find the length, so a chart with no audio still gets a timeline. Clone Hero measures the audio where Hydra Deluxe reads the stated length, so when a stated length is wrong but still runs past the last note, your song can end at a different time in the game. A song with a long outro ends its last mark well before the right edge. A chart with no length at all, meaning no stated length, no end event and no notes, shows no marks.

Each activation is one row. It shows the activation's number, its notation, its measure (like `m32.1.0`), the bars of SP banked when you activate (like `1 bar` or `2 bars`), and a badge for each of its timings, like `squeeze out 163.0 ms` or `early fill 20.0 ms`; a row with an early fill and a squeeze shows both, the fill first. When the right side is too narrow for a row's badges to fit beside its bars, the badges move under the row's measure, still inside the row. If they don't fit on one line there, they wrap onto more lines. Click a row to open it, or use `Expand all` and `Collapse all`. Every row starts closed.

The `Effective figures` checkbox, just left of `Expand all` and `Collapse all`, shows or hides every effective figure in the list. Those are the `Effective:` line, the `Frontend timing scales` lines, the `(eff. ...)` figure in a squeeze sentence or a `Rating`, and the note that appears when you hover a `Timing` cell in `Backend timings`. With the checkbox on, they show in gray. It starts off each time Hydra Deluxe starts, and the choice isn't kept between runs. While Hydra Deluxe runs, it keeps your choice from path to path and from song to song.

An activation that skips fills keeps its early fill badge, because that timing decides whether the first fill shows up. An early fill with time to spare still gets a badge, with a figure below 0: `early fill -56.2 ms` means your Star Power is ready 56.2 ms before the fill's deadline, so the fill shows up however you hit the activation. This holds while that margin is under the `Early fill window` setting, 60 ms<!-- default: Settings::early_fill_window_ms --> by default, the same fills that carry the `E` in the notation; with the window or more to spare the row has no early fill badge. That badge is never orange, and it never counts as a path's hardest timing. A squeeze that happens on its own still gets one too, with a figure below 0: `squeeze in -315.8 ms` means the phrase's last note already lands 315.8 ms before Star Power ends.

An open row shows these, in order:

1. The chord you activate on. On a multi-note chord, do a frontend squeeze: hit the activation note first, so the other notes score with the Star Power multiplier.
2. `Show in Preview >`, which jumps the Preview tab to this activation.
3. The early fill timing, when the activation has one (the `E` notation), in its own box, like `Early fill: 0.0 ms (required)`. A positive number means you must hit that many ms early to make the fill show up. A negative number is slack, so the fill shows up with room to spare.
4. A plain sentence for each squeeze, each in its own box: which note to hit early or late, by how much, and what it's worth. Notes are named the way the Dynamics tab names them, like `Green tom` or `Yellow cymbal`.
5. `Backend timings`, a fold that is already open when you open the row: the notes near the end of Star Power. If you close it, it stays closed until you pick another path.

Every squeeze in, squeeze out and early fill box adds, at its bottom, a `Dynamic Hit Window:` row under a thin divider. It shows Clone Hero's own hit window for each note that timing involves. The game sizes each note's window from how close the notes before and after it are, from 48.15 ms a side when both are close to 85.72 ms when both are far. A squeeze row names two notes. Each reads `frontend` or `backend`, then its window side, then its chord, written the way the `Backend timings` table writes chords. `frontend` is the note whose hit moves the Star Power end: your activation note, or the note that filled the meter when the SP cap cut the end short. `backend` is the squeezed note at the Star Power end. The frontend comes first, on a squeeze in and a squeeze out alike. The words don't say whether you hit a note early or late; the squeeze sentence above the row says that. An early fill row names one note, the one that makes your Star Power ready, as its window side and chord with no word before them. When a squeeze's frontend timing scale (see "Frontend timing scale and overfill" below) isn't x1.00 for the way you hit its frontend note (early or late), and `Effective figures` is on, the box adds a gray line under the row, `Effective: frontend` and a figure in ms: the frontend note's window side times that scale, which is how far a hit at the edge of that window moves the Star Power end.

A tag directly under each of these badges, on the activation's line, says how much room those windows leave. The tag shows when you open the row. A yellow tag like `5.4 ms safe` means the game's windows cover the timing with that much to spare. An orange tag like `65.9 ms short` means they fall that far short, so no hits inside Clone Hero's windows reach that timing, even though Hydra Deluxe still lists it. Room of exactly 0.0 ms reads `safe`. On Burnout's optimal path, activation 1's squeeze out reads `Dynamic Hit Window:  frontend 84.5 ms [K   G]   backend 84.3 ms [  Y  ]` with `5.4 ms safe`: you hit Kick and Green early and Yellow late. On Tapped Out's optimal path, activation 4's squeeze out reads `Dynamic Hit Window:  frontend 77.9 ms [K   G]   backend 72.0 ms [ R B ]` with `65.9 ms short`. The tag leaves out the few ms between your hit and the game frame that judges it, so a small `safe` figure is a thin margin.

The row shows on every one of these badges, also on a squeeze whose badge figure is below 0, on an early fill with time to spare and on an optional early fill (one the path works without). A timing with room to spare already shows a large `safe` figure. On Get Ur Freak On (Eric Moore)'s optimal path, activation 2's squeeze in has the badge `squeeze in -84.3 ms`, and its sentence says to hit the note "no more than 84.3 ms late". Its row reads `frontend 73.8 ms` for the note that moves the Star Power end and `backend 53.6 ms` for the squeezed note, with `211.6 ms safe`. On Tapped Out's optimal path, activation 4's optional early fill reads `Dynamic Hit Window:  85.7 ms [K  B ]` with `85.7 ms safe`. The row is for reading only. The squeeze badges, the `Rating` words and the report's timing tiers all stay on the fixed 85 ms timing step, and the early fill badges stay on the `Early fill window` setting.

### Backend timings

A backend squeeze means hitting the note at the SP end early, so it lands inside Star Power. In the `Backend timings` table, `Timing` is how far each note sits from the SP end, in ms. A negative figure is before the end, and the note at `0.0 ms` is exactly where SP ends. `Points` is the Star Power score the note adds on this path, and 0 for a note the path doesn't count. If the last activation's SP runs past the end of the chart, the table lists the notes before that end, so every timing is negative.

The `Rating` beside each note says how much timing that note needs from you, in the same bands as the path report's timing tiers. The bands are steps of 85 ms, a fixed number that is not a setting. A note needing up to 2.0 ms reads `Normal`, up to 42.5 ms `Hard`, up to 85 ms `Extreme`, up to 127.5 ms `Insane`, up to 170 ms `Insane+`, and past that `Beyond`. Each edge belongs to the band below it, so exactly 85 ms is `Extreme`.

Which timing a note needs depends on the row. A note the path counts without a squeeze needs nothing, so it reads `Normal`. A note too late to count needs you to hit it early by its `Timing`, and is tagged `(uncounted)`, like `Hard (uncounted)`. The note the path squeezes out is rated on how far it sits from the SP end, on either side. Inside Star Power, it needs the late hit its badge shows. Past the SP end, it reads like any other note that far past the end: nothing within the backend leeway, otherwise the early hit by its `Timing` that would pull it back into Star Power. It also gets `(uncounted)` once it is past the backend leeway (below), so a squeezed-out note 50 ms past the end reads `Extreme (uncounted) <-- squeezed out`. When a row has an effective figure, the rating follows that figure whether or not `Effective figures` shows it as `(eff. ...)`, because it is the timing you need after the frontend timing scale (below). A note that needs nothing still reads `Normal` whatever its scale.

On Burnout's optimal path, activation 1's squeezed-out yellow note sits 163.0 ms inside Star Power, and its rating reads `Insane+ <-- squeezed out (-260)`, in orange. With `Effective figures` on, it reads `Insane+ (eff. 163.5 ms) <-- squeezed out (-260)`, with the `(eff. 163.5 ms)` in gray and the rest still orange. You need about 163.5 ms late, between one and a half and two steps of 85 ms. The `(-260)` is how many points the squeeze-out costs. The badges and the path report stay on the raw timing, so that row's badge reads `squeeze out 163 ms`. So when a frontend timing scale applies, a row's rating can fall in a different band from the report's tier for the same squeeze.

A backend note just past the SP end still counts when it lands less than the backend leeway after it, 3 ms<!-- default: Rules::backend_leeway_ms --> by default (`backend_leeway_ms` in `hydra_rules.ini`). So a note 2.5 ms after the end reads `Normal`, and one 20 ms after it reads `Hard (uncounted)`.

### Frontend timing scale and overfill

Star Power length is measured in measures, not milliseconds: one bar of SP lasts two measures. If the SP end falls where measures last a different time than at the activation (a tempo or time signature change), frontend timing only partly carries to the SP end. Hitting the activation 50 ms late might move the SP end only 25 ms.

Whenever a scale the row uses isn't x1.00 and `Effective figures` is on, the opened row shows it in gray, early first: `Frontend timing scales x0.99 (early) / x4.45 (late) at the SP end.` Late and early hits can scale differently when the activation or the SP end sits right on a change. A note inside SP uses the early side, and a note past the SP end uses the late side. A squeeze in at exactly 0.0 ms uses the late side, the same side its safe tag uses. The row names only the sides its backend rows and squeezes use. A side that is x1.00 is left out, and when no side is left, there's no line. If a SqIn moved the SP end and its scale differs, that earlier end gets its own line, above the SP end's: `Frontend timing scales x1.004 (early) at the SqIn's SP end.`

Sometimes a phrase collected during Star Power would push the meter past the SP cap, so the cap cuts the SP end short. A phrase that only brings the meter exactly to the cap doesn't count. When the cap cuts the end short, the note that filled the meter is the one whose timing moves the SP end, instead of the activation. The scale line and the eff. figures are measured from that note. The row shows an overfill warning, like `SP overfilled at m40.1.0`, when that matters: when the row lists a squeeze, or a backend note the path squeezes out or doesn't count.

### Below the activations

Under the activation rows are two folds, `Multiplier squeeze` and `Score breakdown`. Click a fold's arrow or name to open or close it. Both start open. If you close one, it stays closed for every path and song you open after that, until you open it again or close Hydra Deluxe.

`Multiplier squeeze` lists the multiplier squeezes in the song. When the combo multiplier goes up on a multi-note chord, hitting the more valuable notes (cymbals, dynamics) a little later scores them on the higher multiplier. This is why two FCs of the same song can differ by 15<!-- default: kCymbalBonusPoints --> points. `2x` means it happens as the multiplier reaches 2x (10<!-- default: to_multiplier:x2 --> notes in), and so on. Beside the name are the points the squeezes add, like `+15`, with the count first when there are several, like `3 · +45`. A song with none shows `Multiplier squeeze · none` in gray, with no arrow, because there's nothing to open.

`Score breakdown` shows the score this path should get, in the same categories as Clone Hero's results screen. It includes multiplier, frontend and backend squeezes. `Notes`, `Accent Notes` and `Ghost Notes` together make the `Base score` on the Stars tab. The accent and ghost lines hold only the extra 50<!-- default: kNoteBasePoints --> points each of those notes adds, and a cymbal's extra points stay in `Notes`. A backend note that lands after the SP end still counts under Star Power only when it lands less than a small leeway after it, 3 ms<!-- default: Rules::backend_leeway_ms --> by default (`backend_leeway_ms` in `hydra_rules.ini`).

`Copy path` copies the selected path's notation. `Ctrl+C` does the same and flashes `Copied!`.

`Hide backend rows beyond` hides backend rows more than this many ms from the SP end. It starts off<!-- default: Settings::backendlimit_enabled -->, with 50 ms<!-- default: Settings::backendlimit_value --> in the box. A note the path squeezes out always shows. When it hides rows, the `Backend timings` line still counts every note and adds how many are hidden on each side of the SP end, like `8 notes near the SP end · 8 hidden: 4 before, 4 after`. The fold says the same with the limit, like `All 8 hidden: 4 before the SP end and 4 after, beyond 50 ms.` This only changes the display. It is not an analysis setting, so changing it never re-analyzes anything.

## Preview tab

The Preview plays the chart as a 3D note highway, in time with the song's audio. It draws the chosen path on the highway: the Star Power windows as a teal floor, and the fills a player following the path would see.

![The Preview tab for Burnout, stopped at its first activation](images/preview-tab.png)

*The Preview stopped at Burnout's first activation. The next activation box shows `3- (163.0 ms)`, and the SP meter runs up the right edge.*

Where Star Power runs out, the railings change colour. Both railings are teal while Star Power is running and grey everywhere else, so the point where they turn grey is exactly where SP stops. The teal floor ends at the same point. The railings sit outside the lanes, so a note just before the end never covers them. A solo doesn't change the railings.

Where the chart marks a drum roll or trill, the highway lights a lane under it, in the pad's colour. With Note Shuffle off, Hydra Deluxe picks the pads the way Clone Hero does, from the first notes under the lane. A roll lights one pad's lane, and a trill lights up to two, the pads it moves between. When a roll's first chord holds a crash and a drum, the drum's lane lights, not the crash's. With Note Shuffle on, Hydra Deluxe lights every pad the lane's notes land on instead, so one shuffled roll can light up to four pads. Clone Hero still lights only the pad or pads it picks from the first notes. A lane shows on the same difficulties as in Clone Hero. Clone Hero drops a lane whose first note comes late, but nobody has read how late, so Hydra Deluxe draws every lane. In Clone Hero a lane also makes its notes easier to hit. Hydra Deluxe only draws the lanes: its scores and timings don't include that help.

### Choosing what to watch

`Showing` picks which path to draw. It lists the same paths as the Paths tab, in the same order. The all-0 path reads like `0 0 0 0  (Best all-0 path)`.

`< Act` and `Act >` jump to the previous and next activation. `Show in Preview >` on the Paths tab lands here too. A jump lands on the activation chord with it already hit: the gem shows struck, and the score box counts it.

The transport buttons are `-5s`, `< 10 ms`, `Play`/`Pause`, `10 ms >` and `+5s`, with a volume slider beside them. Each has a key:

| Key | Does |
|---|---|
| `Space` | play and pause |
| `Left` and `Right` arrows | jump 5 seconds |
| `,` (comma) and `.` (period) | step 10 ms and pause |
| `[` and `]` | jump to the previous and next activation |

The same keys are drawn as keycaps in a bar under the highway, in the buttons' order. Each button's tooltip names its key too.

The scrubber under the highway shows where you are. Its gold marks are the path's activations, in the same gold as the next-activation box. The scrubber measures position against the song's length, like the Paths timeline, so an activation sits at the same spot on both. The scrubber ends at the song's end, and so does playback: audio that runs past the end doesn't play. A chart with no length shows no gold marks, and nothing stops playback.<!-- owners: PreviewController::playback_end_ms (the one end), app::song_length_ms (the song's length) --> The beat lines stop at the song's end too, so none is drawn past where playback stops. A chart with no length draws them two measures past its last note.

### When the settings or the chart change

The Preview follows the Analysis settings. Change the difficulty, Pro Drums, 2x Bass or Note Shuffle and that mode's notes appear in place. The song keeps playing, or stays paused, at the same spot. If the chart has no notes for that mode, the Preview pauses where it is and says so, like `No Hard Pro Drums notes in this chart.` Switch back and the notes return at that spot.

If the chart file changed since it was analyzed, the Preview draws no path and shows `This chart changed since it was analyzed. Click the song again to see its path.`

### The boxes on the highway

The time box, at the top left, shows the measure you're at and the measure where playback ends, the tempo and time signature, and the practice section when the chart has them. Playback ends at the song's end, the same point the scrubber ends at, and the clock beside the scrubber counts to it.

A position reads like `m27.2.450`: measure 27, beat 2, and 450 ticks into that beat. A tick is the chart's own smallest step of time, and the chart's resolution sets how many ticks make a quarter note. The beat number counts the beat lines on the highway, so a beat is a quarter note in 4/4 and an eighth note in 6/8 or 7/8. The Paths tab writes positions the same way.

The score box, under it, shows the running score in large type, then a row of stars (seven in Clone Hero, five in Stage Tour), then the multiplier and combo, like `x4 · combo 212`. The stars you have earned so far are filled in white. A last line says which star comes next and how many points it still needs, like `star 3 in 595`. In Clone Hero that line goes away once you have all seven. In Stage Tour, with five stars earned, it counts down to gold, like `gold stars in 4,880`. When you reach that score, all five stars turn gold together and the line goes away. Stars count your score without the solo bonus, as Clone Hero does, so a solo's bonus raises the score but never the stars. The box appears once the song is analyzed. It reads `Score unavailable` when the path can't be replayed to its stored score, with the reason under it.

The SP meter, at the right edge, is a gauge of banked Star Power, one line per bar, with the bars shown under it. It rises one bar at each phrase you collect and drains through each activation, reaching empty where the path's SP ends. When a squeeze-out ends SP early, on the squeezed note, the gauge stops there and drops what is left. It holds as many bars as the result's SP cap. Before the song is analyzed, it uses the SP cap from the Analysis settings, the one the next analysis will run at. A chart with no Star Power still shows the meter, empty, and the drain box.

The drain box, at the top right beside the meter, shows how long one bar of SP lasts at the current tempo, like `1 bar / 2.5 s`. While SP is running on the path it reads `SP drain` and `empties in` the time left, in teal like the floor. Otherwise it reads `SP drain (if activated)` and `full meter`: how long a full meter would last at the current tempo.

The next activation box, at the top right under the drain box, starts with the next activation's number, like `Next: activation 2 of 3`. Under that is the activation in path notation with its timings, like `5+ (100.0 ms)`, and then where it is and its chord. After the last activation the box goes away. `Copy path` includes the same text for each activation.

The solo box appears right of the highway, a little below the middle, once you hit a solo's first note. It shows how much of the solo you have hit so far, like `85%`, and under that the notes, like `102 / 120 notes`. The percent is worked out the way Clone Hero works it out, so it can read one below the exact share. Hitting the solo's last note ends the solo. The box then shows `Perfect Solo!` for 1.5 seconds, then the solo bonus of 100 points per note, like `+12,000`, for 1.5 seconds, and then goes away. The path hits every note, so a solo always ends in `Perfect Solo!`. If a new solo starts while the box still shows the last one's result, the new solo takes over. The box works before the song is analyzed too.

### Other things the Preview can show

With no song selected, the tab says `Select a song to preview.` While a chart loads, it shows `Loading preview:` and the current step over a progress bar. If the chart can't be loaded, it shows `Preview failed:` and the reason in orange, with the error itself dimmed under it.

If Hydra Deluxe can't use your audio device, the Preview still draws and plays the chart, without sound. An orange line says `Hydra couldn't use your audio device; the preview is muted.`, and hovering it shows the device's own message.

When Hydra Deluxe finds no audio for a chart, the Preview plays it without sound, and an orange line says `Hydra found no audio for this chart, so the preview is silent.`

On a computer where Hydra Deluxe can't get a graphics device to draw with, the tab shows only `Preview is unavailable (no render device).`

## Dynamics tab

This tab counts the chart's ghost and accent notes. Ghosts and accents are the soft and hard hits that score double in Clone Hero.

![The Dynamics tab for Acid Romance](images/dynamics-tab.png)

*The Dynamics tab for Acid Romance, which has 5 ghosts and 12 accents. The `Chart` box reads `Dynamics enabled: yes`.*

The `Pads` table shows, for each pad (and each cymbal separately under Pro Drums), how many notes are ghosts, accents and normal hits. `Kicks` does the same for kicks, with 2x kicks on their own row and a line saying how many kick notes are 2x, like `2x kicks: 37 of 455 kick notes (8%)`. Percentages round to the nearest whole number. `Totals` adds them up. The `Chart` box repeats the 2x kicks line and says under it whether they are counted: `counted (2x Bass on)` or `not counted (2x Bass off)`. When 2x Bass is off, the 2x kick row reads `2x kick (not counted)` and stays greyed out, the Kicks line ends with `not counted (2x Bass off)`, and both All kicks and the totals leave the 2x kicks out. With `1.0 rules` and Note Shuffle on, a chart whose shuffle leaves notes on no pad gets one more row at the bottom of the `Pads` table, `No pad`, which counts those notes, and `Totals` counts them too. A chart without such notes shows no `No pad` row.

The `Chart` box says whether the chart has dynamics turned on. A MIDI chart has to opt in with a tag. Without that tag Clone Hero ignores the velocity markings and plays every note as a normal hit. Hydra Deluxe reads the chart the same way, so the tab shows no ghost or accent counts. It says `This chart has no ghost or accent notes.`, and the Chart box says `Dynamics enabled: no (markings ignored by Clone Hero)`. When the tag only comes partway through the chart, the markings before it are ignored too, and the Chart box says how many there were.

Counts are worked out when you open the song, together with its paths. Nothing is saved, so they always match the chart file as it is now.

## Stars tab

This tab shows the score you need for each star. A star counts once your score, without the solo bonus, reaches its cutoff.

![The Stars tab for Burnout, with its solo bonus column](images/stars-tab.png)

*The Stars tab for Burnout. The chart has a solo bonus of 11,800, so the table has a `With full solo bonus` column.*

Above the table, `Base score` is every note hit once at 1x, with no Star Power. When the chart has a solo, `Solo bonus` is its full solo bonus. Hydra leaves the solo bonus out when it counts stars. Whether Clone Hero does the same has not been checked in the game.

In Clone Hero the table has one row for each of stars 1 to 7. In Stage Tour it has one for each of stars 1 to 5, then a `Gold` row: the score that turns all five stars gold.

| Column | What it shows |
|---|---|
| `Stars` | the star, or `Gold` |
| `Average Multiplier` | the average multiplier a path needs for that star; the cutoff is the base score times this factor. Stage Tour's factors are 0.5, 1.0, 1.75, 2.5, 3.4 and, for gold, 4.2. Clone Hero's are 0.1<!-- default: kStarMultipliers[1] -->, 0.5<!-- default: kStarMultipliers[2] -->, 1.0<!-- default: kStarMultipliers[3] -->, 2.0<!-- default: kStarMultipliers[4] -->, 2.8<!-- default: kStarMultipliers[5] -->, 3.6<!-- default: kStarMultipliers[6] --> and 4.4<!-- default: kStarMultipliers[7] --> |
| `Cutoff` | the score that earns the star. Hydra rounds it up to a whole point; how Clone Hero rounds it has not been checked in the game. |
| `With full solo bonus` | the cutoff plus the whole solo bonus: what the results screen shows at that cutoff if you also collect every solo bonus. This column shows only when the chart has a solo. |

## Analyzing the whole library

`Analyze library...` analyzes the songs in your library in one background run, called a batch. While a search or a chip other than `All` narrows the list, the button reads `Analyze shown (N)...` and analyzes only the N songs the table shows.

First a window titled `Analyze library` asks you to confirm. It says how many songs it will analyze and lists the settings it will use: `Difficulty`, `SP cap`, `Fills`, `Early fill window`, `Song speed`, `Score range`, `Path limit` and `Safe paths`. To change those, cancel and edit the Analysis settings. Click `Start analyzing` to begin, or `Cancel`.

A batch skips songs that already have a current result under these settings. A `Stale` result isn't current, so a batch runs those songs again with the box unchecked. To analyze the songs with a current result again too, check `Also re-analyze charts that already have a result`. When every song already has a current result and the box is off, the window says `Every chart here already has a result.` and `Start analyzing` stays greyed out.

A `Can't analyze` song counts as one with a result, because its saved failure is its result. A batch skips it and counts it as skipped. When some of the songs in the batch can't be analyzed, the `Analyze library` window adds a dim line: `N of these can't be analyzed. Check the box to try them again.` Checking `Also re-analyze charts that already have a result` tries them again along with the rest.

The batch analyzes one song on each thread your CPU has, so a CPU with 16 threads works on 16 songs at once. Task Manager lists your threads as logical processors. You can keep browsing and open songs while it runs. A strip under the toolbar shows its progress: how many songs are done, the song being analyzed, the time so far and an estimate of the time left, like `about 1:30 left`. The estimate appears once the batch has done twice as many songs as it analyzes at once. That is 32 songs on a CPU with 16 threads, and 16 songs on one with 8. A batch with fewer songs than that shows no estimate. An open song's panel already shows the engine's result, so the batch only updates its library row.

`Pause` holds the batch, and `Resume` carries on. `Stop` ends it and keeps every result finished so far. The Analysis settings stay locked until the batch ends.

When the batch ends, the strip changes to a summary: how many songs were analyzed, failed and skipped, and how long it took. Songs that failed are listed under `N charts failed`, each with the reason. A finished batch then builds the [path report](#the-path-report). A stopped batch keeps its results but builds no report, because a report of part of the library would read as the whole of it.

Once the report is built, the summary strip offers these:

| Control | What it does |
| --- | --- |
| `Open report` | Opens the path report window. The strip's second line reads `The path report is ready.` The report stays in memory when you close its window, so the line and the button stay, and the button opens the same report again at once. |
| `Open automatically` | Opens the path report as soon as it's built. It covers only the path report. The strip is the only place to change it. It hides while a report builds and after a build fails. |
| `X` | Dismisses the strip. |

If the database holds no results at all once a batch ends, as when every song in your first batch fails, the strip says `The path report could not be built.` and `Nothing is analyzed yet. Click a song or run a batch to analyze it.`

## Reports

### Report windows

Hydra Deluxe has two reports: the path report and the dmleaderboards comparison. Each one opens in its own window. It's a real Windows window with its own taskbar button, so you can drag it to another monitor and keep it open while you use the rest of Hydra Deluxe. You minimize, restore and bring it to the front on its own, like any other window. Both windows can be open at once.

The first time a report window opens, it covers the main window, at the same size and place. After that it opens where you last left it, and maximized if you left it maximized, on the monitor it was on. While the main window is maximized, a report window opens maximized too. If the monitor a report was on is no longer connected, the window opens over the main window again, or maximized on the main window's monitor if it was maximized. A report window always fits on its monitor, its frame included. The placement is saved in `hydra_ui.ini`, next to the program.

The main window's place is saved in `hydra_ui.ini` too. Hydra Deluxe reopens where you closed it, at the same size, and maximized if you left it maximized. If that spot is on no monitor now, because a monitor was unplugged or moved, it opens at its default place and size.

Both report windows have the same layout. From top to bottom:

| Part | What it shows |
| --- | --- |
| Out-of-date strip | Only when the report is out of date (below). |
| Header | `Hydra` and the report's name, a line saying what the report covers, `Built HH:MM` (when it was built), `Refresh`, which builds it again, and `Close`, which closes the window like its `X`. `Close` is there whatever the report is doing, including while it builds or after it fails. |
| Tiles | Numbers that sum up the rows that pass the filters. They change as you filter. |
| Controls | A search box, a dropdown and, on the right, a count line saying how many rows pass. The path report also has `Optimal paths only`. |
| Table | One row per path or score. Hover a column heading to see what the column means. |
| Footer | A dim note under the table. |

Click a column heading to sort by it, and click it again to flip the order. Shift+click another heading to add a second sort. Empty values always sink to the bottom. Text columns sort the way the Library does, apart from the path report's `Timing` column. To hide or show a column, right-click a column heading and pick it from the menu. The row number column always stays. Columns are sized the way the Library's are, and number cells start at the left like the text. A width you drag holds until the report is built again or you change the search.

When no row passes the filters, the window says `Nothing matches.` `Clear filters` then empties the search and sets the dropdown back to its first entry.

The window never changes its rows behind your back. After a batch, a report built before it shows a strip: `Your library changed since this report was built (a batch finished at HH:MM).` Opening a song that saves a new result shows the same strip with no time: `Your library changed since this report was built.` So does a scan that finds a song added, removed, renamed or with a changed chart file. A scan that finds the same songs shows no strip. Changing a setting the report depends on shows `The settings changed since this report was built.` Each report's section below lists the settings that count for it. The old rows stay readable under the strip. `Refresh` builds the report again and clears the strip.

`Tab` moves through the controls and the table. The `Up` and `Down` arrows move the row selection, and each move selects the song, like a click. `Escape` or `Ctrl+W` closes the window, and so do its `X` and `Close`. While you're typing in the search box, `Escape` doesn't close the window: the first press empties the box, as in the Library's search. Closing the path report window only hides it, so opening it again shows the same report at once. The comparison fetches the player's scores again when you pick the player again.

### The path report

The path report is one table of paths, squeeze timings and scores for the songs in your library, under your current Analysis settings: the difficulty, Pro Drums, 2x Bass, Note Shuffle, SP cap, `1.0 rules`, early fill window, song speed, score range, path limit and Safe paths. Each chart shows its top 5 paths. A song that can't be analyzed has no rows, and neither has a song with no result. Lines above the table count both.

![The path report over the 98 test charts, sorted by Score](images/path-report.png)

*The path report on the 98 test charts, sorted by `Score` with the highest first. `Optimal paths only` is checked, so it lists each chart's optimal paths.*

When you open the report and it needs building, Hydra Deluxe first analyzes every song with no current result under your settings, `Stale` ones included. This is an ordinary batch: the strip under the toolbar shows it, with `Pause` and `Stop`, and the Analysis settings stay locked while it runs. The window's first line reads `Analyzing n of N charts` over a progress bar, with the same counts as the strip. Its `Cancel` button stops the batch the way `Stop` does. A stopped batch builds no report, so the window then shows `Report cancelled.` with `Try again`. If a batch you started yourself was already running, the window shows that batch instead, and `Cancel` leaves it running. When more than 500 songs need analyzing, the report window asks first. Its first line reads `Analyze N charts that have no result yet?`, with `Cancel` and `Analyze` buttons. `Analyze` starts the batch. `Cancel` skips the analysis, and the report builds from the results already saved. At 500 or fewer, the analysis starts at once. When every song already has a result, the report builds straight away.

A finished batch builds the report too. `Open path report` on the toolbar opens it. Hydra Deluxe keeps the report in memory, not in a file. So the first time you open it after starting Hydra Deluxe, it builds a fresh one. Closing the window only hides it. The report stays in memory, and opening the window again shows it at once, with your search, timing choice, `Optimal paths only` and sort as you left them. `Refresh` and a batch's new report start those over. If a build is still running when you close the window, it keeps going, and its report is there when you open the window again. A report that was cancelled or failed still shows that when you reopen the window, with `Try again`. Closing the window during the analysis doesn't stop the batch; use `Cancel` or the strip's `Stop` for that. A report a batch builds while the window is closed waits for you to open it.

Once the analysis is done, the report builds. While it builds, the line under the header reads `Building the report from your library...`, with a `Cancel` button and grey placeholder rows. While `hydra_settings.ini` or `hydra_rules.ini` has an error, analysis is off. A window with no report to show then says so instead of building. Cancelling shows `Report cancelled.` with `Try again`. If the build fails, the window says `The path report could not be built.`, with the reason and `Try again`.

The window is titled `Path report — Hydra`, and its header reads `Hydra Path Index`. The line under it reads like `N charts — top 5 paths per chart — SP cap 4 bars`, and ends in `— Clone Hero 1.0 fills` when `1.0 rules` is on. A chart you have more than one copy of in your library shows its paths once, but each copy counts in that line and in the `Charts shown` tile.

A line above the table counts the songs that can't be analyzed. When they all have no notes for your difficulty and drum type, the line says so, like `59 charts have no Expert Pro Drums notes`. Otherwise it reads `N charts can't be analyzed`. `Show list` opens the list under the line, and `Hide list` closes it again. The list gives each song's title and artist, under a heading that gives the reason. There is one heading for each reason. A second line, `N charts have no result under these settings`, shows only when some songs have no result. Those songs were left unanalyzed, for example because you clicked `Cancel` when the report asked to analyze them, or they failed for a reason Hydra Deluxe doesn't remember, such as a song file that was moved. The batch strip's `N charts failed` list gives each reason of the second kind.

The five tiles sum up the paths that pass the filters:

| Tile | What it counts |
| --- | --- |
| `Charts shown` | The charts those paths belong to, out of every chart in your library. On a library of 19,512 songs where 59 have no Expert Pro Drums notes and the rest have results, it reads `19,453 of 19,512` with no filters on. The first number follows the filters. |
| `Paths shown` | The paths themselves. |
| `Hardest ms` | The hardest squeeze or required early fill any of those paths needs. |
| `Past N ms` | The paths in the `Beyond N ms` timing tier, the hardest one. |
| `Highest skip` | The most fills any one activation on those paths passes over. |

The controls are a search box, a timing dropdown and `Optimal paths only`. On the right, a count line says how many paths pass, like `120 of 4,512 paths`.

The timing dropdown starts at `All timing tiers`. Each other entry shows only the paths in one timing tier. A path's tier comes from its `Hardest ms`, measured in steps of 85 ms:

| Entry | Paths it shows |
| --- | --- |
| `Normal`, `Hard`, `Extreme`, `Insane`, `Insane+` | Paths whose hardest timing falls in that band, from easiest to hardest. `Normal` takes timings up to 2.0 ms. |
| `Beyond N ms` | Paths whose hardest timing is past N ms, more than two of those steps. N is 170. |
| `No timing needed` | Paths that need no squeeze and no required early fill. |

`Optimal paths only` starts checked. It keeps just the optimal paths among each chart's 5 paths shown. When paths tie for the top score, it keeps every one of them, because each is optimal. `Clear filters` leaves it as it is.

The search box ignores case and accents. Every word you type must appear somewhere in the song, artist, charter or path the row shows, and the words can match different fields. Quotes and the Library's field prefixes, like `artist:`, are ordinary words here.

The table has one row per path and starts sorted by score, highest first. Its columns:

| Column | What it shows |
| --- | --- |
| `Song`, `Artist`, `Charter` | The chart's song, artist and charter. |
| `Path` | The path in path notation: one entry per activation, with its skip count and squeeze symbols. |
| `Score` | The total score the path reaches. |
| `Acts` | Activations: how many times the path uses Star Power. |
| `Max skip` | The most fills any one activation passes over before activating. |
| `Hardest ms` | The hardest squeeze or required early fill the path needs, in ms: the gap at the SP end, or at the fill deadline. It leaves out the frontend timing scale. A dash means it needs none. |
| `Timing` | The path's timing tier, the bands the timing dropdown lists. It sorts in the dropdown's order, from `Normal` to `No timing needed`. |
| `Early fill (ms)` | The hardest early fill on the path (written `E0` in the path): how many ms early you must hit to summon the fill. Negative means slack. A dash means the path has none. |
| `Average Multiplier` | The score without solo bonuses divided by the base score (every note at 1x). |
| `SqIn` | SP phrase notes squeezed into an active SP window (`+` in the path). |
| `SqOut` | SP phrase notes squeezed out of an active SP window (`-` in the path). |
| `Note count` | Notes in the chart. |

Click a row to select that song in Hydra Deluxe, the same as clicking it in the library. The report holds only results made under your current settings, so the Paths tab shows the same paths as the row.

When every song either can't be analyzed or has no result, the window shows the lines above the table and `Nothing to show`.

A report built before any song has a result under the current settings, while other results exist, says `The path report could not be built.` and names the settings it looked under, like `Nothing is analyzed under these settings (Expert Pro Drums, 2x Bass, SP cap 8, Clone Hero 1.1 fills). Analyze with these settings, or change them.` When nothing is analyzed at all, it says `Nothing is analyzed yet. Click a song or run a batch to analyze it.`

The path report depends on every Analysis setting: the difficulty, Pro Drums, 2x Bass, Note Shuffle, SP cap, `1.0 rules`, early fill window, song speed, score range, path limit and Safe paths. Changing one marks the report out of date. `Refresh` then analyzes the songs that have no result under the new settings before it lists them. When more than 500 songs need it, the window asks first, the same way: `Analyze` runs the batch, and `Cancel` builds the report from the results already saved. Under settings you have never analyzed, that is every song in your library.

### Old report files

Older versions saved the reports as web pages, `hydra_paths.html` and `hydra_dmcompare.html`, in your **Documents\Hydra** folder. Hydra Deluxe no longer reads or writes them. It leaves any old ones where they are, because deleting your files needs your say. Delete them yourself if you don't want them.

### Compare with dmleaderboards

`Compare with dmleaderboards...` compares a [dmleaderboards.com](https://dmleaderboards.com) player's posted scores with your stored optimals. Pick a player from the searchable list in the `Compare dmleaderboards user` box; Hydra Deluxe remembers the last pick. Picking a player closes the box and opens the comparison in its own window, titled `dmleaderboards: <player> — Hydra`. Hydra Deluxe fetches the player's scores and matches them to your analyzed songs by chart hash.

The comparison needs Expert, `1.0 rules` off and Note Shuffle off. The leaderboard only holds Expert scores played under Clone Hero's rules, and its scores don't say whether Note Shuffle was on. Any `SP cap` and `Song speed` setting works, because the comparison always uses SP cap 4, Clone Hero's rule, and 100% speed. Only songs analyzed at SP cap 4 and 100% under the rest of the current settings can match. For a full comparison, click `Reset to defaults` in the Analysis settings and analyze your library first. The comparison's footer says the same for charts with no current result: `Reset to defaults, analyze them, then compare again.`

The first request after a while can take tens of seconds, because the leaderboard's server has to wake up. While the scores load, the window says `Fetching scores and building the report...` and `The leaderboard server can take a moment to wake up.`, over a moving bar. The server gives no count, so the bar only shows that work is happening. `Cancel` closes the window and reopens the player list.

The comparison window has the same layout, keyboard and placement as the path report window (see [Report windows](#report-windows)). Its header reads `Hydra vs dmleaderboards`. The line under it reads like `<player> — N scores — SP cap 4, Clone Hero's rule`: the player's name, their total number of scores and the cap the comparison uses. Next to `Refresh`, which fetches the player's scores again and rebuilds the comparison, the header has `Compare another player...`, which reopens the box. There is one comparison window, so comparing another player replaces what it shows. Closing the window doesn't keep the comparison: to see it again, pick the player again, which fetches the scores again.

Every row gets one status. The status dropdown shows one status at a time, or `All charts`. These are its entries:

| Status | Which scores get it |
| --- | --- |
| `Under optimal` | Scores played at 100% speed that are below Hydra Deluxe's optimal for the chart. |
| `At optimal` | Scores played at 100% speed that equal it. |
| `Above optimal` | Scores played at 100% speed that are higher than it. |
| `No current result (in your library)` | Scores for a chart in your library that has no current result for this mode at SP cap 4. |
| `No paths (analyzed, none kept)` | Scores for a chart that was analyzed, but whose analysis kept no path. |
| `Not in your library` | Scores for a chart the last scan didn't find, at any speed. |
| `Other speed` | Scores played at a speed other than 100%, for a chart in your library. |

A score played at another speed is `Other speed` whenever its chart is in your library, whatever else is true of it. The comparison reads Hydra Deluxe's optimal at 100% speed, whatever the `Song speed` setting says. So `Other speed` rows show Hydra Deluxe's numbers when it has them, but aren't compared with its optimal.

Rows above optimal are expected, not errors. Hydra Deluxe's optimal leaves out several score backends on purpose. Many leaderboard scores were also set on older Clone Hero versions, whose fill rules allowed totals that are impossible now.

The tiles count only the rows that pass the filters:

| Tile | What it shows |
| --- | --- |
| `Scores shown` | Every row that passes, whatever its status. |
| `Under optimal`, `At optimal`, `Above optimal` | The rows with each of those statuses. |
| `No current result` | The `No current result (in your library)` rows. |
| `Not in your library` | The `Not in your library` rows. |
| `Other speed` | The `Other speed` rows. |
| `Points left on table` | The points left on the `Under optimal` rows, added up. |

`No paths (analyzed, none kept)` rows have no tile of their own, but `Scores shown` counts them.

The search box matches the song, artist and charter. The table starts sorted by points left, most first. Its columns:

| Column | What it shows |
| --- | --- |
| `Song`, `Artist`, `Charter` | The chart's song, artist and charter. |
| `Actual` | The score the player posted. |
| `Hydra opt` | The optimal score Hydra Deluxe found for the chart at SP cap 4, the Clone Hero rule. |
| `Points left` | `Hydra opt` minus `Actual`. A score above optimal reads how far over it is, as `+N over`. |
| `Timing required` | The hardest squeeze or required early fill Hydra Deluxe's optimal path needs, in ms: the same figure as the path report's `Hardest ms` for that path. It shows at any speed. A dash means the path needs none, or Hydra Deluxe has no result for the chart. |
| `FC` | A check mark for a full combo: every note hit. |
| `Percent` | The percent of notes the player hit. |
| `Speed` | The playback speed the score was set at. 100% is normal speed. |
| `Rank` | The score's rank on this chart's leaderboard. |
| `Posted` | The date the score was posted. |
| `Status` | The row's status, written in lowercase in the table (`under optimal`, `no current result`, `not in library`). The dropdown spells out the same statuses, as in the table above. |

Clicking a row selects its song, as in the path report. A `Not in your library` row has no song to select, so clicking it does nothing, the `Up` and `Down` arrows pass over it, and hovering it says `Not in your library`.

The comparison goes out of date the same way the path report does, with the same strips. A batch marks it, and so does opening a song that saves a new result. So does a scan that changes your song list. So does a change to the difficulty, Pro Drums, 2x Bass, Note Shuffle, `1.0 rules`, the early fill window, the score range, the path limit or Safe paths, because those decide which of your results it compared against.

## Path Builder

The Path Builder is a second program that comes with Hydra Deluxe. You open a chart, build your own Star Power path by clicking fills, and see what each choice costs against the best path. It answers what Hydra Deluxe's own paths don't: what your path is worth, and where it loses points.

It has no library. It opens one chart at a time and keeps no results after you close it, unless you save your path to a file.

### Opening a chart in the Path Builder

To open the song you have open in Hydra Deluxe, click `Open in Path Builder` at the top of the song panel, left of `Hide library`. If `HydraPathBuilder.exe` isn't in Hydra Deluxe's folder, the button is greyed and its tooltip reads "HydraPathBuilder.exe isn't in Hydra's folder, so the Path Builder can't open. Reinstall Hydra to restore it."

To start the Path Builder on its own, use the `Hydra Deluxe Path Builder` shortcut in the Start Menu, or run `HydraPathBuilder.exe` from the folder Hydra Deluxe is installed in. To open a chart, use `File` > `Open...` (`Ctrl+O`), drag the chart file onto the window, or give the chart file on the command line. It reads the same `.mid`, `.chart`, `.sng` and `.srb` charts as Hydra Deluxe.

Each open reads your settings from `hydra_settings.ini`, so the chart opens under the Analysis settings you last set in Hydra Deluxe: the difficulty, Pro Drums, 2x Bass, Note Shuffle, `SP cap`, `1.0 rules`, `Path limit` and the rest. The line under the song's title names the chart mode. To use other settings, change them in Hydra Deluxe and open the chart again. The Path Builder never writes to that file: the volume slider starts at the Preview tab's volume, and a change to it lasts until you close the Path Builder.

Each open also reads `hydra_rules.ini`, so the Path Builder uses the same [scoring rules](#scoring-rules-hydra_rulesini) as Hydra Deluxe. If either file has an error, the song doesn't open, and the top of the window shows the error. A song that's already open stays open. Fix the file and open the chart again. When both files have an error, you see the one in `hydra_settings.ini` first.

A chart with no Star Power phrases still opens and plays. It says `This chart has no Star Power phrases, so there is no path to build.` and shows no timeline.

### The scores and buttons

Three scores sit beside the song's title. Hover a figure to read what it means.

| Score | What it is |
|---|---|
| `Your score` | what your activations so far score |
| `Best you can still reach` | keeping your activations and playing the rest perfectly |
| `Best possible` | the best path Hydra Deluxe finds for this chart |

On Burnout, with nothing built, they read `313,635`, `378,315` and `378,315`. Activate at m20 and they read `327,135`, `378,175` and `378,315`. `Best you can still reach` dropped by 140, so that activation's cost is `−140`. Every cost in the Path Builder means the same thing: the points a choice takes off the best you could still reach. A choice that loses nothing reads `best`. Costs are measured against the best path whatever your `Path limit` is.

`Undo` takes back your last change (`Ctrl+Z`), and `Edit` > `Redo` puts it back (`Ctrl+Y`). `Start over` clears your path. `Finish the rest for me` keeps your activations and lets Hydra Deluxe choose the best rest of the path. `Show Hydra's best path` adds a `Hydra's best` row to the timeline and draws that path faintly on the highway.

If Hydra Deluxe can't make the path you asked for, an orange line under the menu says why, and your path stays as it was.

### The timeline

The timeline shows 3 minutes of the song at a time. A song shorter than 3 minutes fills the whole width. From the top, its rows are the time axis, `Section`, `Star Power saved`, `Hydra's best` when you tick it, and `Your activations`.

`Star Power saved` graphs the phrases you have saved through the song. Each star marks the start of a Star Power phrase. The dashed line is the 2<!-- default: kSpActivationBars --> phrases you need to activate, and after your last activation the stretches at or above it are shaded. Hover the row's name to see these marks with their words.

`Your activations` shows your activations as numbered bands, each starting at the fill it was made from, and every fill as a dot. Hover the row's name to see what each look of a fill means:

| Fill | Meaning |
|---|---|
| Green, with `best` under it | `Best place to activate` |
| Yellow | `Costs under 1% of the best score` (the `Best possible` score) |
| Red | `Costs more` |
| Blue | `Your activation` |
| Hollow ring | `Can't activate here (hover to see why)` |
| Small grey dot | `Before your last activation` |

Costs arrive one fill at a time after each change to your path, earliest fill first. Until its cost arrives, a fill you can activate at has no cost colour.

Hover a fill to read its card. The pointer picks the nearest fill anywhere along the row, so you don't have to land on the dot. On Burnout with nothing built, the card for m20 reads `m20 · 0:25.123`, then `Phrases saved` 2, `Best finish here` 378,175 and `Cost` −140, then `Best choice now is m32 (378,315).` and `Hydra would end it at m24.`

A fill you can't activate at gets a card saying why, like `You have 1 phrase saved here. You need 2 to activate.` You build left to right, so a fill before your last activation says `This is before your last activation. You build left to right; Undo or Remove goes back a step.`

### Moving through the song

Hovering never moves the song. It shows the card and the highlight, and nothing else changes. Only `Play` or `Space` starts sound.

Click the time axis or the `Section`, `Star Power saved` or `Hydra's best` row to move the song there. Hold and drag along them to move through the song, with the highway following. A drag stops at the edge of the timeline, and the timeline doesn't scroll under it. If the song is playing, a press holds it quiet until you let go, then it plays on from there.

The `Your activations` row is for building, so a press there never drags. A click picks the nearest fill:

| You click | What happens |
|---|---|
| A fill you can activate at | Makes the activation there, then pauses with the highway on the fill |
| A fill you can't activate at | Pauses with the highway on the fill and makes no activation |
| A fill you already activated at | Opens that activation in the `Your activations` panel, then pauses with the highway on the fill |

A click on a fill on the highway does the same. A click on a numbered band opens its activation in the panel and moves the song there.

To see another part of the song, use the `Scroll (or mouse wheel)` row under the timeline. Drag its thumb, click beside the thumb or press ◀ or ▶ to move by what the timeline shows, 3 minutes on a long song. A notch of the mouse wheel over the rows moves a third of that. The readout shows what you're looking at, like `0:00 – 2:10 of 2:10` on Burnout.

While the song plays, the timeline follows it. When the playhead passes three quarters of the way across, the timeline turns the page and puts the playhead a quarter of the way in. If you scroll by hand while it plays, the timeline stops following until you press `Play` again.

Under the timeline sits the same panel as the [Preview tab](#preview-tab), with the same buttons, keys and boxes, and it draws your path.

### Where to activate next

`Where to activate next` lists every fill you can activate at after your last activation, cheapest first. A row shows the fill's measure and clock, the phrases saved there, where Hydra Deluxe would end the activation, any timing it needs and the cost. On Burnout with nothing built, m32 reads `0:40.945 · 3 phrases · ends m38 · squeeze out 163.0 ms` and `best`. A row still waiting for its cost reads `...` and sits below the rows that have one.

Hover a row to light its fill on the timeline. Click a row to activate there: the timeline scrolls to the fill if it's out of view, and the song pauses on it.

When no fill is left, the list says `No fill after your last activation can be activated. Your path is finished.`

### The `Your activations` panel

The `Your activations` panel lists your activations in order. Each row shows where the activation starts and where its Star Power ends, the phrases it spends, its timings in the same words as the Paths tab's badges, and its cost, like `m70 → m78` `3 phrases · squeeze in 0.0 ms` `best` on Smash Mouth's "I'm A Believer".

Click a row to open it, and the song moves to that activation. When an activation can end in more than one place, its open row lists them under `End it at:`, one line each with its cost, and the one you kept is marked. On that same activation the lines read `ends m78 · squeeze in 0.0 ms` with `best` and `ends m76 · squeeze out 0.0 ms` with `−2,680`. Click a line to change where your last activation ends. An earlier activation shows its lines too, greyed and not clickable, because you build left to right.

The open row also has a button: `Remove` on your last activation, and `Remove this and later ones` on an earlier one.

An activation that needs tighter timing than your `Path limit` keeps its cost and gets a violet note in its open row. On White Washed at the default 10 ms<!-- default: Settings::mslimit_value --> limit, one activation of the best path reads `needs 130.4 ms, your limit is 10 ms`.

### Saving and copying a path

`Edit` > `Copy` (`Ctrl+C`) copies your path as the same text Hydra Deluxe's `Copy path` writes. `Edit` > `Paste` (`Ctrl+V`) makes a copied path yours. It reads that text and the short form, like `3- 1 2`. `File` > `Save path...` writes your path to a `.json` file, and `File` > `Open path...` reads one back. `Undo` takes back a paste or an opened file. A path that doesn't fit the chart is refused: an orange line says why, and your path stays as it was.

## Scoring rules (`hydra_rules.ini`)

A few scoring rules are judgment calls, not facts read from Clone Hero. Some start from the public Hydra's rules, such as the backend leeway's 3 ms default, which is DragonDelgar's number. Others are Hydra Deluxe's own, such as how many tied paths to keep. You can change them in `hydra_rules.ini`, a plain text file next to Hydra.exe. The app, the Path Builder and every command line tool read the same file.

The file is optional. A missing file, or a missing line, means the default below. Each line is `key = value`. A `#` starts a comment, either on a line of its own or after a value on the same line. There are no `[section]` headers.

```ini
# Hydra Deluxe's defaults
backend_leeway_ms = 3.0
sqout_rule = first_note
max_tied_paths = 4
fill_max_distance_beats = 0.5
fill_land_slop_beats = 0.03125
```

What each line does:

| Key | Default | Allowed values | What it sets |
| --- | --- | --- | --- |
| `backend_leeway_ms` | 3.0 ms<!-- default: Rules::backend_leeway_ms --> | 0 or more | A backend note that lands less than this far past the Star Power end still counts in the score. Exactly this far past it does not. |
| `sqout_rule` | `first_note` | `first_note` or `whole_chord` | What a squeeze-out costs. `first_note` removes the Star Power doubling from one note of the chord (the lowest-value one). `whole_chord` removes it from every note in the chord. |
| `max_tied_paths` | `4` | A whole number, 1 or more | How many paths Hydra Deluxe keeps at one score. It's one count per score, whichever side of the Path limit each path falls on, and paths inside the limit come first. More paths means longer lists and slower analysis. |
| `fill_max_distance_beats` | `0.5` | 0 or more | For charts with no authored fills, under Clone Hero 1.1's rule: how far from a measure line a note can sit and still get a fill. Hydra Deluxe adds one tick to this, as Clone Hero does. Under Clone Hero 1.0's rule the distance is a fixed 0.25 seconds, and this line has no effect. |
| `fill_land_slop_beats` | `0.03125` (a 32nd of a beat) | 0 or more | How close after a fill's end a note must be for the fill to land on it. Hydra Deluxe adds one tick to this, as Clone Hero does, so even `0` lets a note one tick late take the fill. It applies only to fills written in the chart. |

Older files may still have `auto_cap_ladder`, `auto_budget_s`, `fill_length_measures` or `fill_cooldown_measures` lines. Hydra Deluxe reads and ignores them, so those files keep working.

A value Hydra Deluxe can't read, a key it doesn't know, or a line with no `=` is an error. The error names the key, or quotes the line. The command line tools print the error and stop with exit code 2. The app still opens and shows the error, but analysis stays off until you fix the file and restart Hydra Deluxe. Hydra Deluxe never analyzes on the defaults behind your back.

`hydra_settings.ini`, the file next to Hydra.exe that holds your song folders and settings, follows the same rules. A value Hydra Deluxe can't read, a key it doesn't know, or a line with no `=` is an error there too. A whole number outside its range is not an error: it loads at the nearest end of the range, so `sp_cap=0` loads as an SP cap of 1. Older files may still have a `hit_window_ms` line. The timing step is now always 85 ms, and the `Early fill window` setting has its own `early_fill_window_ms` line, so Hydra Deluxe skips that line and leaves it out the next time it saves the file. When the file has an error, the command line tools that read it print the error and stop with exit code 2. The app still opens, on its default settings, and shows two orange lines under the toolbar, like these. The second line starts with the path of your own file, which sits next to Hydra.exe. The example shows the default install folder:

```
hydra_settings.ini has an error, so Hydra is running on its default settings and saving nothing until the file is fixed and Hydra is restarted.
C:\Program Files\Hydra\hydra_settings.ini: sp_cap = "abc" is not a whole number
```

Until you fix the file and restart Hydra Deluxe, analysis and scans stay off and nothing you change is saved, so your file stays as it was. The song panel shows the first line too, and a path report window with no report to show shows both.

Every result remembers the rules it was made with. After you change the file, results made under the old rules show `Stale` until you click the song or run a batch. Switching the rules back brings those results back.

## For power users: command line tools

You never need these; everything they do is in the app. Two console programs sit next to Hydra.exe and share its settings and library. `hydra_batch` analyzes the library, and `hydra_fillcompare` compares Clone Hero 1.0 and 1.1 fill results. The path report lives only in the app. A `hydra_batch --whole-library` run saves its scan as your library, the way `Scan library` does, so it refuses the same way: if one of your song folders can't be read, it prints `<folder> cannot be read, so nothing was scanned. Click Scan library when it is back.` and stops with exit code 2 before it scans or analyzes anything. The [developer page](development.md#command-line-tools) lists their flags.
