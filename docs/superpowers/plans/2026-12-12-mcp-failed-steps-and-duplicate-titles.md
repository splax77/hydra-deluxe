# The GUI helper: failed steps reported as failures, and songs that share a title

## What the user asked for

The user typed no words about this work. Another session started it, after a live sound check on 2026-12-12 failed twice before it passed. The user's last words in that session, before this one started, were about other work ("Yes, merge", session 14c20574-b5eb-4b15-ba89-6318dbfc4043). So every choice this plan makes is put to the user as a question below, and nothing starts before the user's yes.

The task this session was given names two problems in the `hydra` MCP server (`tools/hydra_mcp/main.cpp`), the helper Claude uses to drive Hydra's window.

## Problem 1: a failed step comes back as a success

When Hydra cannot do a command, its live mode says so: the reply line carries `"ok":false` (P3). The helper reads that flag (P4). But the wrapper that turns every tool's text into an MCP result marks every reply as a success (P1). Only a missing or wrong argument becomes an MCP error (P2). So a failed click reaches Claude Code with `isError: false`. A script that checks that flag carries on past the failure, which is what happened on 2026-12-12.

The fix: each tool body hands the wrapper its text and whether the step it was asked for happened. The wrapper marks the result `isError: true` when it did not, and keeps the text exactly as it is now. Which replies count as "did not happen" is question 1. The proposal is:

- A Hydra reply with `ok: false`, for every tool that relays one (P5). That covers `hydra_wait_idle` and `hydra_wait_text` when they run out of time, because Hydra refuses those the same way (P6).
- A `hydra_wait_idle` or `hydra_wait_text` with its own `timeout` whose `timeout` line Hydra refused (P7).
- A `hydra_run` that stopped at a failed line (P8).
- A command tool whose Hydra has died, or that has no session to send to (P9). The step did not run.
- A `hydra_start` that started nothing: an unknown mode, a refused worktree, an exe not built, a refused snapshot, or a Hydra that died before its hello line (P10).
- A `hydra_audio_level` that measured nothing: no session, a headless session, a Hydra that has exited, or a capture Windows refused (P11).

Two tools stay as they are. `hydra_stop` always ends the session, so it has no failed step. `hydra_build_pass` is left alone because the build hooks read its reply, and changing what it reports belongs with them.

An error result carries no `structuredContent`, the same as an argument error today (P2).

## Problem 2: opening a song whose title several rows share

`hydra_open_song("YYZ")` failed on 2026-12-12. The user's library has five rows titled exactly "YYZ". The reply showed the click aimed at one "YYZ" row, but that row moved up from y 323 to y 235 while the mouse travelled, so the mouse ended over another row (P12). That is four rows of 22 pixels.

Reading the code points at two ways the row can move. Neither is shown by a run yet (P12 is `unchecked`); E1's first test settles the first.

The first: the open types the title into the search box and then waits for any shown row whose title equals it (P13). The failure log shows the whole title typed in one step, `KeyCharsReplaceEnter('YYZ')` (P12). But Hydra applies typed search only when 0.15 seconds have passed since the last apply (P14). Until then the list still shows the earlier search's rows, and the wait can end on a "YYZ" row of that stale list. When the search applies, rows above the chosen one drop out and it moves up. The duplicates matter because the click then goes by label, `**/YYZ` (P15), which any of the five rows answers to.

The second: when a song is already open and the search changes, the library list holds that song's row in place or scrolls it into view, which moves every other row (P23). The 2026-12-12 log does not say whether a song was open. The fix below covers it only if the open waits for the frame after the search applied; E1 checks that with a song already open.

The fix has two parts, and neither is a choice:

1. The open waits until the applied search is the typed text and no edit is pending (`app.search` and `app.library_ui.search_pending`, P22), then lets one more frame draw, before it picks a row (P14).
2. It clicks the chosen row by the row's own ID path, not its label. Every row is drawn under an ID made from its index in the library's rows (P16), and one test already builds that path by hand (P17). That builder moves into one harness function that both use, so there is one owner of the path.

Which row to open, and what the reply says, is question 2. The proposal: open the first row, in the library's order on screen, whose title equals the given title. When more than one row matched, the reply's first line names the row it opened and how many matched, such as `opened row 1 of 5 titled "YYZ": Rush, charted by <charter>, <chart folder>`. With one match the reply stays what it is now. The tool's description and `docs/agents/ui-testing.md` say this too.

## Questions

1. Should every reply in the Problem 1 list come back with `isError: true` (Hydra's `ok: false`, a wait that ran out, a stopped `hydra_run`, a dead Hydra or no session, a `hydra_start` that started nothing, a `hydra_audio_level` that measured nothing), with `hydra_stop` and `hydra_build_pass` unchanged?
2. When several rows share the title, should `hydra_open_song` open the first one in the library's order on screen and name it in the reply's first line, with its row number, the number of matches, its artist, charter and chart folder?

## The tasks

### E1: the fix and its tests

One executor on Opus, in its own worktree cut from main. It owns `tools/hydra_mcp/main.cpp`, `tests/test_hydra_mcp.cpp`, `tests/ui/uitest_harness.cpp`, `tests/ui/uitest_harness.h`, `tests/ui/uitest_commands.cpp`, `tests/ui/uitest_engine.h` if the open hook's type lives there, `tests/ui/uitest_live.cpp` and `docs/agents/ui-testing.md`.

It writes the tests first, so each one fails on main:

- In `tests/test_hydra_mcp.cpp`: a `hydra_click` on a label nothing carries comes back with `isError: true` and exactly the text Hydra sent for that line, read off a `RawLive` pipe as the existing open test does (P18). A `hydra_wait_text` with a short `timeout` for text that never shows comes back with `isError: true`. A `hydra_run` that stops comes back with `isError: true`. The tests whose replies become errors under question 1 (P19) change to expect it; a successful call still has `isError: false`.
- In `tests/ui/uitest_live.cpp`, two tests on a library of one chart copied into two folders, beside another chart, the way `test_library_twin_rows` builds one (P20).
  - The stale-list test types another search with the `type` command and runs `open` on the shared title at once, so the new search is still pending (P14). It asserts only that, when `open` returns, `app.search` equals the title and the opened row is the first twin in view order. It must fail on main by those two checks, not by the reply text, which is new.
  - The reply test: the `open` command on the shared title opens the first of the two rows in view order, and the reply names row 1 of 2.
  - Both run once with no song open and once with a song already open (P23).

Then the fix as Problems 1 and 2 describe. It updates the tool table and "The protocol" in `docs/agents/ui-testing.md`, and the `hydra_open_song` description in `main.cpp`. It runs no test that needs a build (agent rule 14).

Stop: if the stale-list test passes on main with no song open and with one open, the cause in Problem 2 is wrong. The executor stops and reports what the test showed, instead of writing the fix. (The main session runs it, since it needs a build; the executor only reads it.)

### R1: one review

One fresh reviewer on Sonnet reads E1's branch, fixes what it finds, commits and signs off (D107). It says what would make each new test fail.

### B1: one build

After the review, the main session builds E1's branch once (P21), with targets `hydra_mcp`, `hydra_uitest` and `hydra_tests`, and runs the tests `hydra_precheck` lists for the change. Then it asks the user before merging into main. Nothing is pushed.

The plan has no Blind list: the main session wrote it with no planner, for a small task another session handed over.

## Promise map

| Promise | Plan line | Chosen by | Task | The check that proves it |
|---|---|---|---|---|
| The replies in the Problem 1 list come back with `isError: true` and unchanged text | Problem 1 | question 1 | E1 | the new `tests/test_hydra_mcp.cpp` tests |
| `hydra_stop` and `hydra_build_pass` keep `isError: false` | Problem 1 | question 1 | E1 | the existing `hydra_stop` test still passes |
| Several matching rows: the first in view order opens, and the reply names it | Problem 2 | question 2 | E1 | the new `tests/ui/uitest_live.cpp` test |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: the tool wrapper marks every body's text as a success | code | `tools/hydra_mcp/main.cpp:1347-1348` `mcp::ToolResult r = mcp::ToolResult::ok(text);` | checked 2026-12-12 |
| P2: only a bad argument becomes an MCP error, with no structured result | code | `tools/hydra_mcp/main.cpp:1351-1352` `return mcp::ToolResult::error(e.message);` | checked 2026-12-12 |
| P3: Hydra's live reply to a failed command carries ok false | code | `tests/ui/live_protocol.h:72-76` `return reply_line(false, text, timeout);` | checked 2026-12-12 |
| P4: the helper reads the ok flag of each reply | code | `tools/hydra_mcp/main.cpp:1199` `const bool ok = msg.contains("ok")` | checked 2026-12-12 |
| P5: the single-command tools drop that flag and return only the text | code | `tools/hydra_mcp/main.cpp:892-893` `return cap_reply(std::get<2>(reply) + std::get<1>(reply));` | checked 2026-12-12 |
| P6: Hydra refuses a wait-idle or wait-text that runs out of time | code | `tests/ui/uitest_commands.cpp:354-362` `return refuse(message("\"%s\" did not appear within %g s", rest.c_str(), timeout));` | checked 2026-12-12 |
| P7: a one-call timeout sends a timeout line first and returns its reply when Hydra refuses it | code | `tools/hydra_mcp/main.cpp:907-912` `return cap_reply(prefix + std::get<1>(reply));` | checked 2026-12-12 |
| P8: hydra_run stops at the first failed line | code | `tools/hydra_mcp/main.cpp:933-936` `out.push_back("stopped at line " + std::to_string(i + 1) + " of " +` | checked 2026-12-12 |
| P9: a dead Hydra or no session reaches the command tools as a HydraGone report | code | `tools/hydra_mcp/main.cpp:1164-1169` `if (ever_started_) throw HydraGone{kNoSession};` | checked 2026-12-12 |
| P10: hydra_start returns text on each way it starts nothing | code | `tools/hydra_mcp/main.cpp:769-787` `notes.push_back("refused: " + e.message);` and `tools/hydra_mcp/main.cpp:841-846` `session_.reset();` | checked 2026-12-12 |
| P11: hydra_audio_level returns text on each way it measures nothing | code | `tools/hydra_mcp/main.cpp:953-965` `if (s.mode == "headless") return "audio level: headless sessions are muted";` | checked 2026-12-12 |
| P12: on 2026-12-12 the open typed the whole title in one step and the YYZ row moved from y 323 to y 235 during the click; what moved it (a late search apply or a held row, P23) is not shown | unchecked | `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\14c20574-b5eb-4b15-ba89-6318dbfc4043.jsonl` `KeyCharsReplaceEnter('YYZ')` holds the reply; the cause is read from the code, not shown | E1 |
| P22: the applied search text is `AppState::search`, and an edit not yet applied is `library_ui.search_pending` | code | `src/ui/app_state.cpp:301-304` `library.set_query(search);` and `src/ui/app_state.h:129` `bool search_pending = false;` | checked 2026-12-12 |
| P23: when the search changes and a song is open, the list holds that song's row in place or scrolls it into view | code | `src/ui/list_scroll.cpp:56-58` `return was_on_screen ? KeepRow::InPlace : KeepRow::IntoView;` | checked 2026-12-12 |
| P13: the open picks the first shown row whose title equals the given one, as soon as one shows | code | `tests/ui/uitest_harness.cpp:615-620` `if (h.app->library_row_at(i).title == title) { idx = i; return true; }` | checked 2026-12-12 |
| P14: typed search applies at most every kSearchThrottleSeconds, 0.15 s | code | `src/ui/library_table.cpp:231-235` `app.set_search(buf);` and `src/ui/app_state.h:547` `static constexpr double kSearchThrottleSeconds = 0.15;` | checked 2026-12-12 |
| P15: the open clicks the row by its title label | code | `tests/ui/uitest_harness.cpp:593` `ctx->ItemClick(("**/" + escape_ref(title)).c_str());` | checked 2026-12-12 |
| P16: each row is drawn under a PushID of its index in the library's rows, its label the title cell | code | `src/ui/library_table.cpp:537-540` `ImGui::PushID(static_cast<int>(index));` | checked 2026-12-12 |
| P17: a live test builds the row's own ID path by hand | code | `tests/ui/uitest_live.cpp:451-452` `const std::string click = "click //" + library_window + "/##librarytable/$$" +` | checked 2026-12-12 |
| P18: the helper's tests compare a tool's text with Hydra's raw reply | code | `tests/test_hydra_mcp.cpp:292` `CHECK(mcp.call("hydra_open_song", {{"title", kSong}}) == raw_open["text"].get<std::string>());` | checked 2026-12-12 |
| P19: existing tests read a no-session reply through the call that requires isError false | code | `tests/test_hydra_mcp.cpp:124` `REQUIRE_MESSAGE(!result.value("isError", false), result.dump());` and `tests/test_hydra_mcp.cpp:453` `CHECK(mcp.call("hydra_audio_level", {{"seconds", 1}}) == "no session; call hydra_start");` | checked 2026-12-12 |
| P20: a GUI test already builds a library of one chart in two folders | code | `tests/ui/uitest_library.cpp:98-103` `fs::copy(twin, songs / "b", fs::copy_options::recursive);` | checked 2026-12-12 |
| P21: the main session builds once, after review | code | `CLAUDE.md:78` `It builds once, after review` | checked 2026-12-12 |
