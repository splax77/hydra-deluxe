# The legacy fill deadline is a CLI-only mode, split by database file

**Superseded 2026-09-29 by the user's decision: the rule is now part of a
result's key, and the GUI has a "1.0 rules" setting.** See the note at the
end. The rest of this page is the original decision, kept for its reasoning.

A drum fill only appears in-game if your Star Power meter filled up in time.
Clone Hero 1.1 sets that deadline a flat 4 beats before the fill starts. Clone
Hero 1.0 set it about one fill-length earlier, clamped to between 250 ms and 10
seconds.

Hydra scores by the 1.1 rule everywhere. The 1.0 rule exists too, but only as a
command-line mode: `hydra_batch --legacy-fills`. The GUI has no switch for it,
and the setting is not saved anywhere.

The rule is deliberately **not** part of a record's identity. Records are keyed
by chart, chart mode, SP cap, and lens (ADR-0003, ADR-0009). The fill rule is
not in that key. So a legacy run must be given its own database file with
`--db`, and `hydra_batch` refuses to run `--legacy-fills` against the database
the app itself reads.

Each database carries a stamp of the rule that filled it. `hydra_batch`
refuses (exit code 2) a run whose rule disagrees with that stamp, so one file
never mixes the two, and `--reindex` never changes it. A file with results but
no stamp was written before stamping existed, by the 1.1 rule, and counts as
1.1.

`hydra_fillcompare --old <ch10.db> --new <ch11.db>` joins two such files by
chart hash and reports where the two rules disagree.

## Why not put the rule in the key

That is the obvious alternative, and it is what ADR-0003 did for the SP cap. We
turned it down for three reasons.

The key change is not free. It means a schema migration, a new column on every
result row, and every lookup in the app having to say which rule it wants. The
SP cap earned that because it is a real user setting people switch between. The
1.0 rule is a historical curiosity — you run it once to answer a question, look
at the report, and move on.

Nobody wants to see 1.0 numbers in the app. If legacy rows lived in the main
database they would need to be filtered out of the library table, the report,
the leaderboard comparison, and the path view. Every one of those is a place to
get it wrong. A separate file gets it right by construction: the app opens one
file and that file has no legacy rows in it.

The 1.0 rule is off the bit-for-bit scoring surface. It calls
`MsIndex::ms_at_tick_f`, which `core/timing.h` marks as display-layer only
because it interpolates between ticks in floating point. Stored 1.1 records are
promised to be reproducible byte for byte; 1.0 records make no such promise. We
did not want two grades of trustworthiness sharing one table.

## The guard

`hydra_batch --legacy-fills` with no `--db` — or a `--db` that resolves to the
same file as the default — prints an error and exits 2. Paths are compared after
resolving `.`, `..` and relative prefixes, and case-insensitively, because
Windows paths are.

This matters because a poisoned database is silent. A legacy row and a normal
row look identical once stored. If one slipped into the app's database, the
library would show a wrong score with nothing marking it as wrong, and the only
fix would be re-analyzing the chart.

## The stamp

Every `hydra_batch` run writes `engine_mode` into the database's `meta` table:
`"ch10"` or `"ch11"`. It is a label on the file, not on any row, and nothing
reads it to make a decision.

`hydra_fillcompare` checks it and prints a warning if a file's stamp disagrees
with the side it was passed on. It only warns. A file with no stamp is fine and
says nothing — that is just a database written before this existed, and the
normal rule is the right assumption.

Note, 2026-10-15 (D115): the label and both of its checks are gone. Each
record's profile carries its own fill rule, so on 2026-10-14 (task A1-6c)
`hydra_batch` stopped writing the label and refusing a file stamped with the
other rule, and `hydra_fillcompare` stopped warning about it. The warning
existed until then. Converting a 2.2.0 to 2.7.0 file deletes the old label row,
and nothing reads it. See the note of 2026-10-15 at the end.

## What this costs

The two runs cannot share work. Analyzing a library twice takes twice as long,
and the two databases hold two full copies of the paths.

A user can still put legacy results in the wrong file by naming one explicitly
(`--db` at some path, then later reusing that path for a normal run). The stamp
turns that into a warning rather than a silent wrong answer, which is the most a
file-level split can do.

## Note, 2026-09-29: the rule joins the key

The user asked for a GUI switch. Of the two ways to give it one, they chose
the key over a second database file: the song list lives in the database too,
so a second file would have started empty and needed its own scan.

What changed:

- `store::Lens` gained `legacy_fills`, and the `results` table a
  `legacy_fills` column inside its UNIQUE constraint (schema 3). Every lookup
  already passes a Lens, so the library, the Paths tab, the path report and
  the leaderboard comparison each find only the rule the settings name. The
  worry above, that legacy rows would need filtering out everywhere, is
  answered by construction, the same way the SP cap's was (ADR-0003).
- The schema 3 rebuild files a file's older rows under 1.1, unless hydra_batch
  stamped the file `ch10`; then under 1.0. So a `--legacy-fills` database
  from before still reads as 1.0.
- The store's row-preparing function refuses a key that names the other rule
  (2026-10-15, D115: that function is now `prepare_record`, and the key is
  now a profile). `HydraRecord` carries
  the rule in memory (`legacy_fills`), not in its stored bytes; the store's
  record loader set it from the key. Since ADR 0026 no record is stored or
  loaded, and the pather sets it from the run's settings.
- The app's setting is `legacy_fills` in hydra_settings.ini, a checkbox
  beside the SP cap. "Compare with dmleaderboards" is disabled while it is on.
- `hydra_fillcompare` reads 1.0 results from `--old` and 1.1 results from
  `--new`, so both may name one file. Swapped files now find nothing to
  compare instead of a page with the sides mislabelled.
- `hydra_report` follows the app's setting, except on a file stamped `ch10`,
  which it reports under 1.0 as before.

What stayed: `hydra_batch` goes by `--legacy-fills` alone, never by the app's
setting, and still refuses to write `hydra.db` or a file stamped with the
other rule. Those guards are no longer needed for correctness. They were kept
because the request was for the GUI only.

The byte-for-byte point above still holds: 1.0 results interpolate between
ticks in floating point. They now share a table with 1.1 results, but never a
key, so no lookup can mix the two.

## Note, 2026-10-07: no stored paths

ADR 0026 stopped storing paths, so `hydra_batch --reindex`, named above, is
gone. The stamp on the file and the guards are unchanged.

## Note, 2026-10-08: no hydra_report

`hydra_report`, named in the 2026-09-29 note, is gone (D103 item 5). The path
report is now a Hydra window, built under the app's own settings, its 1.0
rules setting included (ADR 0027). Nothing reports on a file stamped `ch10`
any more except `hydra_fillcompare`. The guards and the stamp are unchanged.

## Note, 2026-10-15: one --db for hydra_fillcompare

The fill rule is part of each record's profile, so one database holds a chart's
1.0 record beside its 1.1 record. `hydra_fillcompare` now takes one `--db`, and
the app's own database when none is given, as `hydra_batch` does. It reads
both rules' records from that one file. `--old` and `--new`, named above, are
refused with a sentence that names `--db`. A chart with a record under one
rule only still gets a row, labelled by that rule.

## Note, 2026-10-15: one file holds both rules, and the file label is retired

The guard and the label described above are gone (D115, task A1-6c,
2026-10-14). The fill rule is part of every record's profile
(`store::Lens::legacy_fills`), so a 1.0 record and a 1.1 record of one chart
never share a key and one file safely holds both.
`hydra_batch --legacy-fills` may write into the app's own hydra.db, beside the 1.1 records
(user decision, 2026-10-14). The `engine_mode` label is no longer written or
read, and converting a 2.2.0 to 2.7.0 file deletes its row. A flag becomes a
rule only through `fill_rule_for`, and `legacy_fills_for` reads it back
(src/core/fill_rule.h).

## Note, 2026-10-15: generated fills follow Clone Hero's generator

D115 read Clone Hero 1.1.0.6142's own code for generated fills and the fill
deadline, and the user chose to follow it (2026-10-11 and 2026-10-12). The
game rules this note listed now live in docs/clone-hero/04-fills.md: the
deadline in FL-19 and FL-20, the generator in FL-13 to FL-17, and the grid
restart in FL-26. What Hydra did with them:

- The deadline. Hydra's rule already said this; the "not verified" note on
  it is gone.
- Generated fills under 1.1 follow the game's generator. Hydra used to start
  a generated fill half a measure before its chord, so its deadline was half
  a measure too early and it refused fills the game shows.
- `MeasureIndex` is the game's grid, and the measure lines, the generated
  fills and the position text read it.
- Hydra counts Star Power's length continuously across a time signature
  change, so a part measure before a mid-measure change counts as its share
  of the old measure (`MeasureCount`). Whether the game's drain does the same
  is docs/clone-hero/05-star-power.md (SP-15). The user chose an exact
  whole-number walk, in both modes.
- Clone Hero 1.0 mode keeps the generator Hydra had before, exactly: the old
  chord choice and the half-measure length (user decision, 2026-10-14). The
  rules file's `fill_length_measures` key is retired, read and ignored.
  `Song::check_activations` is the one place that picks the generator from the
  run's `FillDeadlineRule`.

Hydra's 60 ms allowance on the deadline stays. Scores moved, so the results
stamp went to 2.8.0 (ADR 0018) and every saved result read Stale after the
update. On `testdata/input` (115 charts), the 1.1 score check found two
charts that changed: one gained 1920 points where two SP phrase ends sat on
the new deadlines, and one had its 40 fills moved onto the restarted grid. In
1.0 mode no best score, best path or fill chord changed.

## Note, 2026-11-21: generated fills in 1.0 mode follow Clone Hero 1.0's generator

The 1.0 build's own fill code has been read (docs/clone-hero/04-fills.md,
FL-35 to FL-42), and the user chose "Match the old game" (session
63088e3d). So the last item of the 2026-10-15 note no longer holds: 1.0 mode
does not keep the generator Hydra had before. `Song::place_fills_ch10` takes
the game's steps (FL-36), on the game's measure lines (FL-40), and the 1.0
deadline measures its lead to a 64th note past the chord, as the game does
(FL-42). Both generators step a fixed 4 lines after a fill, so the rules
file's `fill_cooldown_measures` key is retired, read and ignored, like
`fill_length_measures`. The results stamp went to `3.2.0+ch10fills`, so every
saved result, 1.1 ones included, reads Stale once after the update.

## Note, 2026-12-14: the setting also picks the disco-marker rule

The same choice now also picks which Clone Hero version's rule the chart
reader follows for disco markers (docs/clone-hero/02-note-list.md, NL-18 to
NL-21, NL-83 and NL-84), so the setting's label is "1.0 rules"
(`app::kLegacyFillsName` in src/app/config.h). `hydra_batch --legacy-fills`
keeps its name.
