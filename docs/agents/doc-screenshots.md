# Doc screenshots

The pictures in `docs/images/` show Hydra Deluxe in the User Guide and on the differences page. One command takes all of them again:

```
pwsh -NoProfile -File tools\doc_shots.ps1
```

## What the command does

It runs the headless GUI test runner, `hydra_uitest`, on the shot list `tools/doc_shots/shots.txt`, and saves the pictures straight into `docs/images/`. The runner reads the checked-in test charts in `testdata/input`, with a scratch settings file and an empty database of its own ([ui-testing.md](ui-testing.md) says what the scratch settings hold). It never reads your song library or your settings, and the script passes it no library or settings file.

The runner draws at the size of a maximized Hydra window on the computer that runs it, read from that computer's screen when the runner starts ([ui-testing.md](ui-testing.md) names the code that reads it). So the whole-frame pictures come out the size Hydra fills on that screen, and pictures taken on another computer can come out another size.

The shot list scans and analyzes the test charts once, then opens each screen and takes its picture. Before each picture it checks that the thing the caption talks about is on screen, with `expect-text` and `rect` lines. A missing element stops the run with `!! failed at line N`, so a wrong picture is never saved. Every wait in the list is capped by its `timeout` line.

Most pictures are cropped to one window or widget, with the `screenshot <file> | <ref>` form ([ui-testing.md](ui-testing.md) has the verb table). The main screen picture is the whole frame minus the version bar at the top, because the version bar names the build. The shot list marks that with a `rect` line directly before a `screenshot` line that has no ref; the script then keeps only the part of the frame below that rectangle. The comment at the top of `tools/doc_shots/shots.txt` says the same.

Last, the script runs `build-cpp\Release\hydra_doc_shrink.exe`. It does the crop above, then saves every PNG again with no loss; `tools/doc_shots/png_shrink.h` says how. That keeps every pixel and only makes the file smaller. It prints one `size:` line per file and a `total:` line. No file size or folder size fails it.

The script runs `hydra_uitest`, so the main session runs it, never an agent (agent rule 14). It stops with a message when the runner or `hydra_doc_shrink` is not built. The main session then runs `.\build_cpp.ps1 -Target hydra_uitest` (or `-Target hydra_doc_shrink`) the way `docs/development.md`, "Building under Claude Code", says.

## When to run it

Run it before each release, so the pictures match the app that ships. Also run it after any change to a label or a layout that one of the pictures shows. Then open every changed picture and check it still shows what its caption says, and that no hover tooltip or version text crept in. Commit the changed pictures on a branch and get them reviewed like any other change.

The runner's scratch settings are not all defaults (they keep a smaller score range, for one). The first lines of `tools/doc_shots/shots.txt` open the settings column (`//Hydra/##settingscolumn`) with the settings button, click `Reset to defaults`, fold the column with a second click on the button, then check that the button reads `Analysis settings: defaults`, so every picture shows default settings. The column's open state is saved in `hydra_ui.ini`, and the run's reset saves it folded, so nothing needs closing before the first click; the list's first line checks that. The runner itself stays as it is.

## The one list of pictures

`tools/doc_shots/shots.txt` is the one list of the pictures. To add a picture, add its steps and its `screenshot` line there, run the command, and link the new file from the page. To drop one, delete its lines and its file. Nothing else in `docs/images/` should exist: every file there is a picture the shot list takes.
