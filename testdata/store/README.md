# Real old databases

This folder holds databases written by real Hydra releases. Four are too old to convert; the fifth, `v2.12.1_library.db`, still opens and has its own section at the end.

## Too-old fixtures

These four files are databases written by real Hydra releases, all from before 2.2.0. Hydra no longer converts a file that old (user, 2026-10-14). The store tests use them to prove that every pre-2.2.0 generation is told apart from a file this build can convert: `classify_library_file` (`src/store/library_file.h`) reads each one as too old, the command-line tools refuse it and leave it untouched, and the app sets it aside and starts a fresh library. `tests/test_store_open.cpp` checks all three on a copy of each file. Nothing here was written by hand: each file is what an old `hydra_batch` wrote, shrunk with SQLite's `VACUUM INTO`.

A file from 2.2.0 to 2.7.0, the generation that still converts, is not here. The tests build one from `tests/old_layout_fixture.h` instead.

The files are read-only fixtures. A test copies one to a temp path before it opens it. Today's store opens a file in WAL mode (write-ahead logging: SQLite keeps new writes in a side file named `-wal`, with an index file named `-shm`), so opening the checked-in file directly would write those two files beside it and change it.

## The four files

| File | Release | Commit | Bytes |
|---|---|---|---|
| `v1.8.4-schema2.db` | `v1.8.4` | `031d21874d687f13097df84a57de077eb02866cb` | 73,728 |
| `v1.8.4-schema2-legacy-fills.db` | `v1.8.4`, run with `--legacy-fills` | `031d21874d687f13097df84a57de077eb02866cb` | 73,728 |
| `v2.0.0-schema3.db` | `v2.0.0` | `5be59569a880696dec1b3f1c6d89660349e75dc4` | 73,728 |
| `v2.1.0-schema4.db` | `v2.1.0` | `bc5828247beb284187e7c48b7d9774cf18c4505c` | 77,824 |

The set is 299,008 bytes, under the 1 MB cap, and each file is under the 256 KB cap. The commit is `git rev-parse <tag>^{commit}`. Each file was made on 2026-10-10.

## The three charts

All three come from the checked-in corpus. Each was copied with its `song.ini` into its own song folder inside one charts folder, and every run read that same folder.

| Chart file | Corpus path (under `testdata/input/common/`) | hyhash |
|---|---|---|
| `.chart` | `IB24/T2/Stone Temple Pilots - Trippin on a Hole in a Paper Heart/notes.chart` | `0b647b1570475f18d463466f2c4d72a7` |
| `.mid` | `Summer Blast _25 Setlist/Tier 2/Dance Gavin Dance - Young Robot/notes.mid` | `0d4fd734fe5f2bf6ff1fdbc4ff55be8f` |
| `.mid` | `Summer Blast _25 Setlist/Tier 2/Thornhill - Limbo/notes.mid` | `bef0759746740f9c1045f64e9a5a2938` |

The plan asked for one `.sng` chart. The corpus holds no `.sng` file, so the set is one `.chart` and two `.mid` instead.

They are the shortest real songs of each kind in the corpus. Every release analysed all three: each run printed "Analyzed 3, skipped 0 already stored, 0 failed". Limbo and Young Robot have no Star Power activations, so their best path has none ("(No activations.)" in the batch output). They are still full result rows with a structure blob.

## How they were made

Each old release's `hydra_batch` was built from its tag, in its own detached checkout of that tag. Their `Release` folders hold no settings file and no `hydra_rules.ini`, so every run used each release's default settings and rules. Every run printed the same settings: chart mode "Expert Pro Drums, 2x Bass", depth "scores 4", SP cap 4 bars, timing cap 10 ms, squeeze window 500 ms. The fill rule was Clone Hero 1.1, or "Clone Hero 1.0 (legacy)" for the `--legacy-fills` run.

All three tags take `--db` and `--legacy-fills` (checked with `git show <tag>:src/cli/batch.cpp`). Each command ran from the release's own `build-cpp\Release` folder, into a fresh database:

```
v1.8.4:         .\hydra_batch.exe --db C:\Users\Patrick\Downloads\Hydra\tf-old\db\v1.8.4.db C:\Users\Patrick\Downloads\Hydra\tf-old\charts
v1.8.4 legacy:  .\hydra_batch.exe --legacy-fills --db C:\Users\Patrick\Downloads\Hydra\tf-old\db\v1.8.4-legacy-fills.db C:\Users\Patrick\Downloads\Hydra\tf-old\charts
v2.0.0:         .\hydra_batch.exe --db C:\Users\Patrick\Downloads\Hydra\tf-old\db\v2.0.0.db C:\Users\Patrick\Downloads\Hydra\tf-old\charts
v2.1.0:         .\hydra_batch.exe --db C:\Users\Patrick\Downloads\Hydra\tf-old\db\v2.1.0.db C:\Users\Patrick\Downloads\Hydra\tf-old\charts
```

Then each database was folded and shrunk into this folder with Python's sqlite3 (`py`):

```
py -I -c "import sqlite3,sys; sqlite3.connect(sys.argv[1]).execute('VACUUM INTO ?', (sys.argv[2],))" <old db> testdata\store\<file>.db
```

`VACUUM INTO` keeps `user_version`. The written file is in rollback-journal mode (`PRAGMA journal_mode` reads `delete`), not WAL.

To regenerate, build the tag, make the charts folder from the three corpus paths above, and run the same commands. Compare by the facts below, not by file hash. Two things can differ on a fresh run: the order the batch's workers finish in decides which chart gets which `result_id` (the four files here already disagree on it), and SQLite's page layout can move.

## Facts the tests pin

Every number below was read from the checked-in file (a copy of it, so nothing wrote beside it) on 2026-10-10.

### Schema and stamps

| | v1.8.4-schema2 | v1.8.4-schema2-legacy-fills | v2.0.0-schema3 | v2.1.0-schema4 |
|---|---|---|---|---|
| `PRAGMA user_version` | 2 | 2 | 3 | **0** |
| `legacy_fills` column | absent | absent | present | present |
| `rules_fp` column | absent | absent | absent | present |
| `stars` column | absent | absent | present | present |
| `structure` column | present | present | present | present |
| results rows | 3 | 3 | 3 | 3 |
| sorted `result_id`s | 1, 2, 3 | 1, 2, 3 | 1, 2, 3 | 1, 2, 3 |
| `hyversion` on every row | `1.8.2` | `1.8.2` | `1.8.2` | `2.1.0+allzero` |
| `chartmode` on every row | Expert Pro Drums, 2x Bass | same | same | same |
| `sp_cap` on every row | 4 | 4 | 4 | 4 |
| `meta` rows | `engine_mode = ch11` | `engine_mode = ch10` | `auto_results_deleted = 1`, `engine_mode = ch11` | `auto_results_deleted = 1`, `engine_mode = ch11` |
| `legacy_fills` per row | (no column) | (no column) | 0, 0, 0 | 0, 0, 0 |
| `charts` rows | 0 | 0 | 0 | 0 |
| detail tables and indexes | 5 | 5 | 5 | 5 |

The v2.1.0 file says `user_version` 0, not 4. That is what the real release writes: commit `87a588d5` ("Store SQL says each thing once"), which is in v2.1.0, stopped setting `user_version` at all, and the file was created fresh by that build. A test that tells schema 4 apart should check for the `rules_fp` column, not `user_version`.

The schema 2 files have no `legacy_fills` column. Today's open keeps none of any file's rows: each file is set aside whole or refused.

The `charts` table exists in all four files but holds no rows. `hydra_batch` never fills it; the app's library scan does. The song names live in `songmeta` instead, one of the detail tables.

### Results rows by chart

`result_id` is not the same chart in every file. Pin rows by `hyhash`, or use the map below.

| File | result_id 1 | result_id 2 | result_id 3 |
|---|---|---|---|
| v1.8.4-schema2 | Limbo | Trippin | Young Robot |
| v1.8.4-schema2-legacy-fills | Limbo | Young Robot | Trippin |
| v2.0.0-schema3 | Limbo | Trippin | Young Robot |
| v2.1.0-schema4 | Limbo | Young Robot | Trippin |

The stored summary numbers per chart:

| Chart | score | actcount | notecount | pathcount | structure bytes |
|---|---|---|---|---|---|
| Limbo (`bef07597…`) | 315,350 | 0 | 1,375 | 1 | 128 |
| Young Robot (`0d4fd734…`) | 245,800 | 0 | 1,088 | 1 | 115 |
| Trippin (`0b647b15…`), Clone Hero 1.1 fills | 377,735 | 3 | 1,257 | 5 | 495 |
| Trippin (`0b647b15…`), legacy-fills file only | 379,655 | 4 | 1,257 | 5 | 419 |

Every row stores `ms_enabled` 1, `ms_value` 10, `depth_mode` 0 and `depth_value` 4.

### Rules fingerprint

An old row's rules fingerprint sits inside its `structure` blob, at bytes 5 to 12. These are the bytes there.

Every row of every file holds the same 8 bytes, because every run used the default rules:

- bytes in file order: `f24c606966e9d270`
- the same bytes read as a little-endian 64-bit number: `0x70d2e96669604cf2`

The v2.1.0 file's `rules_fp` column already holds exactly those 8 bytes on all three rows.

The first 4 bytes of the blob (the path format) are `06000000` in the three older files and `07000000` in the v2.1.0 file.

### Detail tables

Each file holds all five of the detail layout's tables and indexes, not only v2.1.0. Which tables mark a file as too old is decided in `classify_library_file` alone. Their row counts are the same in every file:

| Table | rows |
|---|---|
| `paths` | 7 |
| `path_refs` | 7 |
| `songmeta` | 3 |
| `dynamics` | 3 |

`path_refs_by_node` is an index, so it has no rows of its own.

### Song names in `songmeta`

| hyhash | `ref_name` | `ref_artist` | `ref_charter` |
|---|---|---|---|
| `0b647b1570475f18d463466f2c4d72a7` | Trippin' on a Hole in a Paper Heart | Stone Temple Pilots | Advanst |
| `0d4fd734fe5f2bf6ff1fdbc4ff55be8f` | Young Robot | Dance Gavin Dance | Boo |
| `bef0759746740f9c1045f64e9a5a2938` | Limbo | Thornhill | Benimaru |

All four files hold these same three rows.

## v2.12.1_library.db

This file is what the v2.12.1 release's `hydra_batch` wrote. Its `charts` table has no `album` column and its records carry an older results stamp, so opening it in this build is the upgrade a v2.12.1 user's first launch makes. `tests/test_store_open.cpp` ("a library file v2.12.1 wrote opens, gains the album column, and keeps its records") opens a copy of it the way the app does and checks that the file gains the column, keeps every record, and reads those records as Stale. Its `profiles` table also predates the early-fill window column, so the same open rebuilds that table to hold it. "The v2.12.1 file's profiles table is rebuilt with the early-fill window, keeping every row", in the same test file, checks that the profile row keeps its id and every other column, is filed under the default window (`Lens::efill_window_ms` in `src/store/record_store.h`), and still holds all three records.

| File | Release | Commit | Bytes |
|---|---|---|---|
| `v2.12.1_library.db` | `v2.12.1` | `f7f64cb18cd4f70cd2ff7458cc2f25971e70a5ed` | 40,960 |

It was made on 2026-10-25, from the same three corpus charts as the files above (see "The three charts"). Each song folder was copied whole into one charts folder.

### How it was made

`hydra_batch` was built from tag `v2.12.1` in its own detached checkout. Its `Release` folder held no `hydra_settings.ini`, no `hydra_rules.ini` and no `hydra.db`, so the run used the release's default settings and rules. The tag takes `--db` (checked with `git show v2.12.1:src/cli/batch.cpp`). The command ran from that `build-cpp\Release` folder:

```
.\hydra_batch.exe --db <scratch>\db\v2.12.1.db <scratch>\charts
```

It printed chart mode "Expert Pro Drums, 2x Bass", score range "4 scores", SP cap 4 bars, path limit 10 ms, squeeze window 500 ms and fills "Clone Hero 1.1", then "3 analyzed · 0 failed · 0 skipped". The database was shrunk into this folder with the same `VACUUM INTO` line as above. The written file is in rollback-journal mode and `user_version` reads 0.

To regenerate, compare by the facts below, not by file hash.

### Facts the test pins

Read from a copy of the checked-in file on 2026-10-25.

The file holds one profile: chart mode "Expert Pro Drums, 2x Bass", `sp_cap` 4, `ms_enabled` 1, `ms_value` 10, `depth_mode` 0, `depth_value` 4, `legacy_fills` 0, and results stamp (`hyversion`) `2.8.0+efill85`. It has no early-fill window column. Today's stamp is `kResultsStamp` in `src/store/stored_versions.h`, which is why the records read Stale.

It holds 3 records and 7 `record_paths` rows:

| Chart | song_id | pathcount | stars | notecount | best path | best score | best actcount |
|---|---|---|---|---|---|---|---|
| Trippin | `0b647b1570475f18d463466f2c4d72a7` | 5 | 7 | 1,257 | `0 0 E2 E0` | 379,655 | 4 |
| Young Robot | `0d4fd734fe5f2bf6ff1fdbc4ff55be8f` | 1 | 6 | 1,088 | `(No activations.)` | 245,800 | 0 |
| Limbo | `bef0759746740f9c1045f64e9a5a2938` | 1 | 6 | 1,375 | `(No activations.)` | 315,350 | 0 |

The `charts` table and the `meta` table are empty. `hydra_batch` given folder arguments leaves the library alone, so it never writes a `charts` row. The file still has the `charts` table, without an `album` column, which is what makes `classify_library_file` read it as `LacksAlbumColumn`.

## v3.6.4_library.db

This file is what the 3.6.4 code's `hydra_batch` wrote. Its `charts` table has that release's ten columns and none of the scan's `song.ini` columns (`five_lane_drums`, `pro_drums`, `ini_path`). So opening it in a build that has them is the upgrade a 3.6.4 user's first launch makes. Test A4 of the speed-fix plan seeds one `charts` row into a copy of it by SQL and checks that the open adds the three columns and keeps the row.

| File | Code | Commit | Bytes |
|---|---|---|---|
| `v3.6.4_library.db` | main after the 3.6.4 release | `4ab11d9aa` | 77,824 |

It was made on 2026-12-14 from the 98 charts in `testdata\input`. `hydra_batch` was built from `4ab11d9aa` in its own detached checkout. It was copied, with its two `mimalloc` files, into an empty folder that held no `hydra_settings.ini`, no `hydra_rules.ini` and no `hydra.db`, so the run used the default settings and rules. The command ran from that folder:

```
hydra_batch.exe --db <worktree>\testdata\store\v3.6.4_library.db <repo>\testdata\input
```

It printed `98 analyzed · 0 failed · 0 skipped`. The `charts` and `meta` tables are empty, because `hydra_batch` given folder arguments leaves the library alone. The file holds one `profiles` row, 98 `records` rows and 374 `record_paths` rows.
