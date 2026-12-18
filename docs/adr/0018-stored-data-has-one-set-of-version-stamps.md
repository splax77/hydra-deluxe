# Stored data has one set of version stamps, and none is the app version

> **Superseded in part by [ADR 0026](0026-the-store-keeps-summaries-the-engine-gives-details.md),
> 2026-10-07.** Four stamps are gone with the data they stamped: the path
> format stamp, the two dynamics stamps (counting and blob layout) and the
> song length stamp. A row's Ready check now reads its results stamp and its
> `rules_fp` column. `kResultsStamp` stays (the scan's stamp, `kChartMetaStamp`, was removed later: a library row is read as its scan wrote it), and the rule
> below about when to bump `kResultsStamp` stands. The removed stamps' names
> below are left unformatted, since the code no longer has them.
> `src/store/stored_versions.h` is the list of what is left. Where the text
> below says the results stamp covers what "the path format" doesn't, only the
> rules fingerprint is left beside it. The store's SQL check
> (`row_readable_sql`) reads the results stamp alone.

Every row Hydra saves was computed by some build. Before a build shows a
row, it asks: would I have computed the same thing? Until 1.8.4 that
question was answered four different ways, in three files.

Saved results were stamped with the app version from CMakeLists.txt, so
every release made the whole library Stale, even one that changed no
analysis. 1.8.3 added only the Stars tab, and 18,755 results from 1.8.2
still went Stale on upgrade. The path layout had two numbers (one for the
structure blob, one for the nodes) that a comment said to bump together by
hand. Dynamics counts had their own counting number in
`dynamics_breakdown.h`, and their own layout byte in `dynamics_breakdown.cpp`.
Each was compared in its own place, with its own code.

## The decision

`src/store/stored_versions.h` holds every stamp on stored, computed data,
each with a note saying what change bumps it. Each stamp is a `StampRule`:
the stamp this build writes, and the list of stamps it reads as current.
`StampRule::is_current` is the only place a stored stamp is compared. The
store's SQL version of the results check is built from the same lists.

- `kResultsStamp`: the analysis version. It changes only when analysis
  output changes in a way the path format and the rules fingerprint don't
  catch: the engine, the scoring, the chart readers, or what a record holds.
  When it changes it is set to the version of the release that ships the
  change, and changes that ship together share one bump.
- kPathFormatStamp, gone since ADR 0026: one number for the structure blob
  and the nodes it pointed at. A node was only ever read through its
  structure, so one number covered both.
- kDynamicsCountStamp and kDynamicsBlobStamp, gone since ADR 0026: how notes
  were counted, and the count blob's layout.

Dynamics kept its own counting stamp instead of sharing the results stamp.
A counting change then cost only a background recount, not a re-analysis
of the whole library (user decision 2026-09-27). The two kinds of data also
failed differently, on purpose. A stale result reads Stale and asks the user
to re-analyze. A stale count read as missing and was recounted in
milliseconds.

## Consequences

A release that changes only the UI, the reports or the tools keeps every
saved row. Users re-analyze only when the numbers could differ.

The cost is a rule someone has to remember. A change to the engine, the
scoring, the chart readers or what a record holds that leaves the path
format and the rules alone must bump `kResultsStamp`, or old results keep
reading Ready when they are wrong. The chart readers were left off this list
at first; a reader that now reads a chart differently changes the result
just as surely as the engine does (audit finding 344, user decision D23,
2026-10-03). Check it at every release: if anything under `src/search`, the
scoring in `src/core`, the readers in `src/parse` or the record contents
changed since the last bump, bump it and shrink its `accepted` list to the
new stamp alone. The app version used to force that bump on every release.

## Amendment, 2026-10: the first bump

The SP-end history (ADR 0021) changed both stored values and the layout.
`kResultsStamp` is now "2.1.0" alone, the release that ships it. Every
release from 1.8.4 to 2.0.0 stamped "1.8.2", so no saved result already
carries "2.1.0". kPathFormatStamp is now 7. Every saved result reads Stale
once. Step 2's chart-reader changes (D19 to D31) ship in the same release
and share that bump (D33).

## Note, 2026-10-15: stored failures did not move the stamp

D249 lets a record hold a stored failure (ADR 0031's note of the same date).
`kResultsStamp` stayed where it was: the engine's output did not change, and
an existing record only gained two NULL columns, which changes nothing it
holds.

## Note, 2026-10-31: a figure this build can refill is not a bump

D302 changed what the `hardest_ms` column holds, and `kResultsStamp` stayed
where it was. The decision above says a change to what a record holds bumps
the stamp. The user's ruling narrows that: the stamp is for a change in the
analysis, and a summary figure this build can fill back in from the saved path
is not a bump. `hardest_ms` is the example. The store saves the engine's own
figure (`engine_hardest_ms`), `shown_timing` applies the needs-timing rule
when a screen shows it, and `app::fill_saved_hardest` refills old rows once by
replaying their saved paths. `src/store/stored_versions.h` owns the wording of
the rule.
