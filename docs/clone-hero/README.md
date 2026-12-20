# The Clone Hero reference

This folder is the one home of what the project knows about how Clone Hero works.
It describes build 1.1 (v1.1.0.6142) unless a page says otherwise; the fills page also covers 1.0 (v1.0.0.4045). That 1.0 install, `C:\Clone Hero\1.0 old`, carries two version strings: `v1.0.0.4045-master` in its `globalgamemanagers` file and `v1.0.0.4080-final` in its `resources.assets` file, which is the one its results screen shows. Both name the same files, the ones the `code/4045/` listings were made from.
Last write-back: 2026-12-20.

This page is the index. It says what each page holds and how the pages are kept honest. It states no rule of the game; the rules live on the area pages.

## When to read it

Read `docs/clone-hero/README.md` before any Clone Hero question, and before any plan, test or probe that touches the game.

## What the reference is

Each area page holds the game's rules for one part of the game, one rule per block. A block has a stable id, so a card, a test or another page can point at it. Every block says how we know the rule, where the game's code for it lives, which part of Hydra owns the same question, and whether a ruling covers any difference between the two.

Where Hydra and the game differ and no ruling covers it, the block points at the questions page. Where only a run of the real game can settle a rule, the block's id is on the live-checks page.

## The four labels

Every block carries exactly one of these four labels, and the evidence the label asks for.

- **Proven in the game's code:** the function and address, and the annotated file.
- **Proven in a live run:** the run, its date and its result file. A public video, cited by its title and YouTube id, counts as the result file.
- **Hydra assumes it, never checked:** the Hydra code that holds the assumption.
- **Unknown.** The block's evidence line says where we looked. A claim nobody checked is Unknown, never a fact.

## What a block may cite

A block's `Evidence:` and `Found:` lines cite only permanent records. Those are files in the repo (a listing under `code/`, a file under `docs/audit/` or `tools/`, Hydra's code, the decision log, an ADR, a session card under `docs/sessions/`), the game's own files and dumps, Ghidra's decompile of the game (`ghidra_decompile_all.txt`, which `code/README.md` describes), and run results under `hydra-data`. A video is cited by its title and YouTube id, not a path. A block never cites an agent's working notes, such as a claim table an agent kept while it worked, or any file in a scratch folder, such as a session's temporary folder. Those are gone once the session ends, so a reader cannot follow the pointer.

A session's transcript is not a source either, condensed or not. The user ruled that transcripts "arent kept long term. they shouldnt be expected as a reference". A session card is cited as `docs/sessions/<date>-<id8>.md`. When a fact came from a session but its card does not hold it, the block says the session's own record is not kept, and words the fact no more firmly than that allows.

When the only record of a fact sat in such a place, open the file it pointed at and cite that instead. If that file is not in the repo, or does not show the rule, the block is Unknown and its evidence line says where we looked. When a file a block names was never kept, the block says so ("the listing was not kept") and does not give its old path.

A `Found:` line gives the date and the session that found the rule, such as `2026-10-30, session b02ab3e6 (the reference build)`. It names an agent only by its session, never by a role in a plan's wave.

## The pages

- `01-reading-a-chart.md` [CR]: finding and reading a chart file, the song id, tracks, song.ini keys, sections, solos and the song end.
- `02-note-list.md` [NL]: how the game turns chart notes into the note list it scores.
- `03-timing.md` [TM]: Offset and delay, the song clock, the hit window, calibration and playback speed.
- `04-fills.md` [FL]: written fills, generated fills in 1.1 and 1.0, and their deadlines.
- `05-star-power.md` [SP]: phrases, the meter, activation, drain and the Star Power end.
- `06-scoring.md` [SC]: note values, multiplier, accents and ghosts, solo bonus, stars and the score breakdown.
- `07-internals.md` [IN]: the game's classes and fields, the per-note hooks, the bot and the two builds' naming.
- `questions.md`: every open split between the game and Hydra that has no ruling yet.
- `live-checks.md`: the rows only a live run can settle.
- `code/README.md`: the index of every annotated listing, and the facts tables.

## How many blocks each page holds

These counts were taken from the pages on 2026-11-25, by counting their `###` headings and `Label:` lines with `docs/audit/2026-11-08-clone-hero-unknowns/main/recount_labels.py` (removed; `git show 24e2e2541:docs/audit/2026-11-08-clone-hero-unknowns/main/recount_labels.py`), after the song-speed write-back of that day added TM-56, TM-57, FL-47, SP-51 and IN-97 and relabelled TM-43, and the 1.0 song-speed read of the same day added FL-48, FL-49 and FL-50. The song-speed code reads of 2026-11-25 added TM-58 to TM-63. The pause read of 2026-11-26 added TM-64, TM-65, IN-98 and IN-99, the results screenshot read of the same day added SC-40, the resume wait read added TM-66 to TM-68, the GameManager getter read added IN-100, and the player-slot and pause-menu read added IN-101 and IN-102, and the pause menu Update read added IN-103, and the miss handler read added IN-104, and the held 5000% run's clock log added TM-69, and the big rock ending, lane and hit window reads of 2026-11-26 (session 052a4239) added CR-59, NL-78, NL-79, TM-70 to TM-72, FL-51 to FL-53 and IN-105 to IN-107. The open-blocks code read of 2026-11-26 (session 246b2b4c) relabelled the 78 blocks that were Unknown or Hydra assumes it, never checked, and added CR-55 to CR-58, NL-80 to NL-82, TM-73, FL-54, SP-52, SP-53, SC-41, SC-42 and IN-108 to IN-112, and the drums input read of 2026-11-26 (session 7903d0ec) added IN-113, and the frame-tied press code read of 2026-11-26 (session 9da321d5) added IN-114 to IN-119, and the Star Power crediting read of 2026-11-27 (session 1facfd36) added SP-54, SP-55, IN-120 and IN-121, and the guitar hit window read of 2026-12-08 (session 6ffe6366) added TM-74 to TM-77, and the skipped-fill dynamics read of 2026-12-11 (session 0a6e5b4f) added SC-43, and the break countdown read of 2026-12-16 (session 7da1a307) added IN-123 to IN-127. Those rows were counted the same way. On 2026-12-18 the table was recounted by counting each page's `###` block headings and `Label:` lines with awk, after the 1.0 disco reads of 2026-12-14 (session 2a1bdb5f) added NL-83 and NL-84 and the 1.0 Note Shuffle read of 2026-12-18 (session e6604113) added NL-85 to NL-89, and the read of Unity's generator of 2026-12-19 (same session) added NL-90, and the 1.0 reads of the note order, the generator's period and the .sng format, the same day, added NL-91 to NL-93, and the 1.0 run of The Hockey Theme, the same day, added NL-94, and the 1.0 reads of the shuffle's copy, the drums hit and the flam step, the same day, added NL-95 to NL-97, and the 1.0 reads of the lanes, the drum hit window and the fill pick, the same day, added NL-98, TM-78 and FL-55; rows 02 to 04 were recounted the same way after them. On 2026-12-19 the 1.0 reads of what a missed note does (session e6604113) added SP-56, SP-57, SC-44 and SC-45, and the 1.0 reads of a drum note's length and the fifth-pad rewrite, the same day, added NL-99 and NL-100; every row was recounted the same way after them. On 2026-12-20 the song folder reads (session 3be0cc46) added CR-60 to CR-65 and IN-128, and rows 01 and 07 and the total were recounted the same way. The recount_labels_output.txt beside the script holds its 2026-11-11 output.

| Page | Blocks | Proven in the game's code | Proven in a live run | Hydra assumes it, never checked | Unknown |
|---|---|---|---|---|---|
| 01 reading a chart | 65 | 54 | 4 | 0 | 7 |
| 02 note list | 100 | 80 | 7 | 2 | 11 |
| 03 timing | 78 | 60 | 11 | 2 | 5 |
| 04 fills | 55 | 45 | 3 | 4 | 3 |
| 05 Star Power | 57 | 41 | 7 | 4 | 5 |
| 06 scoring | 45 | 28 | 14 | 1 | 2 |
| 07 internals | 128 | 94 | 20 | 0 | 14 |
| All pages | 528 | 402 | 66 | 13 | 47 |

Eighteen of page 4's blocks, eighteen of page 2's (NL-83 to NL-100), two of page 5's (SP-56 and SP-57), two of page 6's (SC-44 and SC-45), one of page 3's (TM-78) and one of page 1's (CR-59) describe build 1.0. The questions page holds 29 open questions and 4 recorded differences, and the live-checks page holds 68 checks covering 73 rows.

## Names in obfuscated code

The game scrambles most of its class, field and method names. Where a page or listing note names such a member, the name is our own, chosen from what the code does; `code/names-6142.tsv` and `code/names-4045.tsv` map each one to the dump's name, so you can find it in a listing.

## Row ids

A block's id is its page's prefix, a dash and two or more digits, such as `TM-04` or `IN-100`. The seven prefixes are CR, NL, TM, FL, SP, SC and IN, in page order. A question's id is `Q-` and two digits.

An id is never reused. A block that turns out wrong is corrected or relabelled under its own id, and a new rule takes the next free number on its page. A question that gets settled loses its heading but keeps its id retired, so an old card that names it still means one thing.

## The write-back rule

A session or agent that learns a Clone Hero fact (a game address, a field, a rule or a live result) updates its page here in the same commit as the work that found it, never in a memory note. An agent whose brief does not own that page puts the fact in its report, and the main session adds it. When a session ends with a fact that never reached its page, its session card (under `docs/sessions/`) says so with a `write-back:` line in its open threads naming the page, and the card carries the `clone-hero` tag. The rule is stated in `CLAUDE.md` and in `docs/agents/brief-preamble.md`; each page's "Last write-back" line gives the date it last took one.

## How the pages are checked

A page's writer and its reviewer hold it to four things.

Every backticked Hydra name, such as a function, a constant or a file's underscored name, must exist in Hydra's code or under `tools/`.

Every game fact must have a row in the facts table for its build: `code/facts-6142.tsv` for 1.1 and `code/facts-4045.tsv` for 1.0. A game fact is a backticked address, a class and member name joined by a dot, or a member or offset of a class known only by its index number. Every method address and field offset named in `tools/ch_host/kit_facts.json` (removed; `git show bac43e1d1:tools/ch_host/kit_facts.json`) also needed a row in the 1.1 table; `kit_constants` in `tools/ch_facts/table.cpp` (removed; `git show bac43e1d1:tools/ch_facts/table.cpp`) said which of its entries counted. The tables are no longer generated, so these rows are no longer checked.

Every block on an area page must have its seven lines in order, with one of the four labels. Every listing path a block cites must exist, and every listing under `code/6142/` must have its `.md` explanation beside it.

Every `Q-nn` that a block's `Ruling:` line names must be a heading on the questions page, and every heading there must be named by some block.

The facts tables came from the game's dumps, which live outside the repo. The tool `ch_facts table` wrote them (`tools/ch_facts/main.cpp`, removed; `git show bac43e1d1:tools/ch_facts/main.cpp`), reading the pages to see which facts they cite. That tool is removed, so the tables are no longer generated or checked; the copies on disk stay as last written. Each table's header carries the MD5 of the game file it was read from, so a table made from a different copy of the game shows.

## What stays unchecked

Enum values and _TypeInfo addresses are not checked. A page cites them by name and says "not checked" in its evidence line.

The hex values of the game's read-only constants are not checked either. A page writes such a constant only by its name. The four half-gap clamps the tools read lived in `ENGINE_HALF_GAP_CLAMPS` in `tools/ch_host/kit_facts.json` (removed; `git show bac43e1d1:tools/ch_host/kit_facts.json`). The names of the others come from tools/ch_probe/constants.py (removed; `git show b205e16ed:tools/ch_probe/constants.py`), and no tool reads them now.

A real address cited under the wrong rule still has its row in the facts table, because the table proves only that the fact exists in the game. Catching that is the reviewer's job and the annotated listing's, since the listing shows the instructions that decide the rule.

The 1.0 facts are checked by name only, because the 1.0 dump holds no addresses.

## Page rules

This section is the home of the rules a page is written to. A page's reviewer holds the pages to them. The removed `ch_facts table` checked them too (`tools/ch_facts/table.cpp`, removed; `git show bac43e1d1:tools/ch_facts/table.cpp`). They were set in the plan that built this reference, and were copied here, mostly word for word, when that plan left the repo.

### The page template

Every rule is one block with a stable id, so a card, a test or a pointer can name it. The block is a `###` heading and seven fixed lines, in this order, because a fixed shape is what a reviewer and the card writer can grep for.

```
### SP-07 Star Power ends when the meter reaches zero, checked per frame

Rule: <the rule in plain words, one or two sentences>
Label: <exactly one of: Proven in the game's code | Proven in a live run | Hydra assumes it, never checked | Unknown>
Evidence: <for code: the annotated file under code/ and the lines; for a live run: the run, its date, its result file or public video; for assumed: the Hydra code that holds it; for unknown: where we looked>
Game code (6142): <Class.member or #<TypeDefIndex>.member>, RVA `0x20F6800`, `code/6142/sp_update_20F6800.asm` lines 41 to 58; or "not found: looked in ..."
Hydra: <owner function or constant, file:line, e.g. `activation_initial_end_times` in src/search/graph.h; or "no owner: <where we looked>">
Ruling: <D-number or ADR with the user's quoted words, or "open split: see questions page Q-nn", or "none needed: same rule">
Found: <date>, session <id>
```

The `Found:` line names sessions only, as "What a block may cite" says. A fact put together from several sessions names each of them.

Game names are written as the dump writes them, Class.member, never `Class::member` or `method()`, because a span with `::` or `()` reads as a Hydra name. An obfuscated class is written `#<TypeDefIndex>.member`, or `#<TypeDefIndex>+0x<offset>` when only the offset is known. An RVA is always backticked `0x` plus at least five hex digits. A `.rdata` constant is written by its name in the removed kit_facts.json (`git show bac43e1d1:tools/ch_host/kit_facts.json`), or in the removed constants.py for one no tool reads now, never as hex. A 1.0 fact writes `Game code (4045): Class.Method, code/4045/<file>.cs lines ...` with no RVA. Hydra names are the ones the C++ or Python code holds: write `kLegacyFillsFlag`, not `legacy_fills`, and never a name that lives only in a `.js` agent file.

Each page opens with three lines: what the page covers, which build it describes, and the date of the last write-back. Then the rule blocks, grouped under `##` headings. Each page ends with "Rows waiting on a live run" (ids only, pointing at the live-checks page) and "Open splits" (ids only, pointing at the questions page).

### Game facts and their forms

Each game fact has one home. Method addresses and field offsets that the tools used lived in `tools/ch_host/kit_facts.json` (removed; `git show bac43e1d1:tools/ch_host/kit_facts.json`); everything else lives in the game's dumps, outside the repo. A page's copy of a fact was checked against the facts table for its build, which holds only the facts the pages cite. The tables are no longer generated.

What each kind of fact looks like on a page, and how it was checked. A page writes each one in backticks; the examples sit in a code block here so they are not read as facts this page cites.

```
GameManager.songTime    a method or field of a readable class, checked by name
#8255.sp_amount         a member of an obfuscated class (TypeDefIndex, then the member), checked by index and name
#8255+0x68              a field known only by its offset, checked by index and offset
0x20F6800               an RVA, checked by address
RVA_CONST_NORMAL_BACK   a .rdata constant, by its name in `ENGINE_HALF_GAP_CLAMPS` in `tools/ch_host/kit_facts.json` (removed; `git show bac43e1d1:tools/ch_host/kit_facts.json`); the hex is never written on a page
```

Of the `RVA_*` names in `tools/ch_host/kit_facts.json` (removed; `git show bac43e1d1:tools/ch_host/kit_facts.json`), the `RVA_CONST_*` data addresses in the DLL's `.rdata` section (read-only constants) sat inside `ENGINE_HALF_GAP_CLAMPS`, not at the top level, so no dump line names them. Every top-level `RVA_*` name there was a method, and every method address and `OFF_*` offset there needed a row in the 6142 table.

The facts tables are `code/facts-6142.tsv` and `code/facts-4045.tsv`. One row per fact: build, kind (method, field, class, enum), TypeDefIndex, class name (blank when obfuscated), member, RVA (blank for 4045, whose dump has no addresses), field offset. The removed `ch_facts table` added one more column, `cited`, the span as the page writes it, which is how a page span found its row (`tools/ch_facts/table.h`, removed; `git show bac43e1d1:tools/ch_facts/table.h`). The header carries the build's version string and the MD5 of `GameAssembly.dll` computed from the file on disk when the table is written (not copied from a log).

A span is looked up in one build's table. A file under `code/<build>/` takes that build for every span in it. Otherwise a span in a block takes the build its block's `Game code (<build>)` line names. A span outside any block, or in a block with no such line, takes the build of the nearest heading above it that names one, such as page 4's "Build 1.0.0.4045" heading, and 1.1 when no heading does. The tool's `span_builds` owns the exact pick.

What stays unchecked, and why, is in "What stays unchecked" above.
