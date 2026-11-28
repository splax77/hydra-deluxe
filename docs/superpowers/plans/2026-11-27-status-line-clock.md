# Plan: give agents the real clock in their status lines

## Why this plan exists

Agents have no clock. Nothing in their context tells them the time. The brief preamble still tells them to type the time into each status line themselves, so they make one up. On 2026-11-27, in session 39b8f4a1, scouts wrote "10:05" and "12:00" at about 21:30. A Fable planner wrote 20:52, 20:57 and 21:05 while its transcript ran 20:51 to 20:57. It then said "I hit the time limit" after 6 of its 20 minutes and handed back half a plan.

The rule to type the time came from commit ee0aab9b8 (2026-10-25, session b8d57825). The status-call shape bans `$`, so `$(Get-Date)` stopped working, and that session told agents to type the time instead. The user's choice of "Fixed shape (Recommended)" in that session answered a question about the delete rule. There is no record that the user approved typed times.

The hooks already know the real time. The progress hook keeps each agent's first call time. It just never tells the agent how long it has run until the 20-minute note.

## What changes

The helper stamps the time itself. `status_append.ps1` puts the real local time (`HH:mm`) in front of every line it writes. The agent types only `done ... | next: ...`. If an old-style line still starts with a typed time, such as `10:46 done x | next: y`, the helper drops that typed time and writes its own. The call still works and the file never holds a made-up time.

The progress hook's helper line drops `HH:MM`. Every reply that hands out the call (first call, the 5-minute reminder, the 10-minute refusal, a wrong-id refusal) shows `"done ... | next: ..."`. The status-call shape check needs no change: it already takes a line with no time in it, and it still takes one that starts with digits.

A status call now gets a reply with the real time. When an agent writes its own status line, the progress hook answers with the time and its budget, for example: "Status line stamped 20:57. You have run 6 minutes since your first call at 20:51. The wrap-up note comes at 20 minutes and calls are refused at 30. Calls so far: 42; the wrap-up note comes at 100 and calls are refused at 150." The numbers come from the hook's own constants, never typed into the text. The first-call note says the same limits, and says the helper stamps the time.

The hook records when each status line was written. Beside the call count it already keeps for each status line (`status_calls`), the record gains `status_times`, the hook's clock at each status call.

The stall hook's EVIDENCE line shows those times. It adds a part such as `status lines at 20:51, 20:57 (hook clock), first call 20:51`. It shows the last three. An older record with no `status_times` says "not recorded". So the main session can set the agent's own words beside the real clock.

The docs that teach the call change to match. In Hydra: the "Status lines" section of `docs/agents/brief-preamble.md` (the form, the "Write the time yourself" paragraph, and the paragraph on the stall hook's evidence line, which now holds a fourth fact: when the status lines were written), and the one-line status rule in `docs/agents/derive-once-review.md` and `docs/agents/doc-review.md`. In the hooks repo: `gates/blind-preamble.md`, the status step in `tools/session_cards/writer-brief.md`, `gates/README.md` (the `status_append.ps1` entry, the progress hook's status paragraph that lists `status_calls`, and the stall hook's evidence line) and `model-postures.md` (its line on what the EVIDENCE line holds). Each says the helper stamps the time and the agent types only what it did and what comes next, or lists the new fact. The preamble keeps the ban on `$`, backticks and double quotes, because the shape still bars them. Old audit ledgers that quote the old rule are history and stay as they are.

## How it is built

The hooks change goes in a worktree of `~\.claude` on branch `status-clock`, at `C:\Users\Patrick\.claude\worktrees\status-clock`. One executor on Opus writes it: the helper, `progress.py`, `stall.py`, their tests and the four hooks-repo docs. The Hydra doc edits go on this branch, `status-clock`, in `C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\status-clock`, and this plan file is removed in that same branch before it merges. One fresh reviewer on Sonnet reads both branches, fixes what it finds and stamps both. No Hydra build is needed: nothing in Hydra's code changes.

The tests run are only the ones for the changed files: `gates/tests/test_progress.py`, `gates/tests/test_stall.py` and `gates/tests/test_status_append.ps1`. No test reads these docs: `gates/tests/test_docs_numbers.py` was deleted in hooks commit 9fb9c8d ("Hooks drop every test that checks documentation"), and only a stale `.pyc` of it remains, so it is not run. `common.py`, `gates/lib`, `settings.fragment.json` and the test harness are not touched, so the whole suite does not run, and `sync_settings.py` is not needed.

The new tests check four things. A status line written with no time gets the real time in front. A line that starts with a typed time keeps working and gets the real time in place of the typed one. A status call's reply carries the elapsed minutes and the limits, read from the constants. The EVIDENCE line shows the recorded times and says "not recorded" for an old record.

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: The preamble tells agents to type the time themselves. | code | `docs/agents/brief-preamble.md:19` `Write the time yourself` | checked 2026-11-27 |
| P2: The helper writes the agent's line as given, with no time of its own unless the line is empty. | code | `C:/Users/Patrick/.claude/gates/status_append.ps1:39` `if (-not $line) { $line = (Get-Date).ToString('HH:mm') + ' (no message)' }` | checked 2026-11-27, line 72 is the only write |
| P3: The status-call shape bars `$`, backticks and double quotes in the line but needs no time in it. | code | `C:/Users/Patrick/.claude/gates/progress.py:26-27` `_STATUS_CALL = re.compile(`, whose line class bars the double quote, the dollar sign, the backtick and line breaks | checked 2026-11-27 |
| P4: The helper line every reply hands out starts with `HH:MM`. | code | `C:/Users/Patrick/.claude/gates/progress.py:63` `"HH:MM done ...` | checked 2026-11-27 |
| P5: The record keeps the first call time, and a status call records only the call count. | code | `C:/Users/Patrick/.claude/gates/progress.py:79-80` `record = {"first": now, "last": now, "calls": 0,` and `C:/Users/Patrick/.claude/gates/progress.py:90` `record.setdefault("status_calls", []).append(record["calls"])` | checked 2026-11-27 |
| P6: An own status call gets no reply unless the record lock had a problem. | code | `C:/Users/Patrick/.claude/gates/progress.py:119` `return common.context("PreToolUse", problem) if problem else None` | checked 2026-11-27 |
| P7: The budget numbers live in one place in progress.py. | code | `C:/Users/Patrick/.claude/gates/progress.py:14-15` `CALL_WARN, CALL_STOP = 100, 150` | checked 2026-11-27 |
| P8: The EVIDENCE line holds calls, tools, commits and parked state, and no times of status lines. | code | `C:/Users/Patrick/.claude/gates/stall.py:256-257` `return "EVIDENCE %s`, followed by the calls, tools and commits facts | checked 2026-11-27 |
| P9: No hook reads a time out of a status line's text; only stall.py reads the status file, line by line. | code | `C:/Users/Patrick/.claude/gates/stall.py:264-265` `with open(common.status_path(aid, root), encoding="utf-8-sig") as f:` | checked 2026-11-27, grep for status_path across gates finds only common.py, progress.py and stall.py |
| P10: The typed-time rule came from session b8d57825 as a workaround for the `$` ban. | code | `docs/sessions/2026-10-25-b8d57825.md:17` `the new agent preamble tells agents to type the time, such as 10:46` | checked 2026-11-27 |
| P11: Two more hooks-repo docs teach the typed time. | code | `C:/Users/Patrick/.claude/gates/blind-preamble.md:15` `Type the time yourself, such as` and `C:/Users/Patrick/.claude/tools/session_cards/writer-brief.md:100` `HH:MM done <n> of <m> cards` | checked 2026-11-27 |
| P12: Two more Hydra docs give the `HH:MM` form. | code | `docs/agents/derive-once-review.md:9` `every 5 minutes, form` and `docs/agents/doc-review.md:9` `every 5 minutes, form` | checked 2026-11-27 |

| P13: No test reads the docs this change edits. | code | `git -C C:/Users/Patrick/.claude log --diff-filter=D -- gates/tests/test_docs_numbers.py` lists 9fb9c8d `Hooks drop every test that checks documentation`; `C:/Users/Patrick/.claude/gates/tests` holds no `test_docs_numbers.py`; `C:/Users/Patrick/.claude/gates/tests/test_blind.py:25` only quotes a status call and does not read `blind-preamble.md` | checked 2026-11-27 |
| P14: Three more places describe what the helper writes or what the EVIDENCE line holds. | code | `C:/Users/Patrick/.claude/gates/README.md:87` `status_append.ps1` appends an agent's status line`, `C:/Users/Patrick/.claude/gates/README.md:150` `adds the agent's call count at that moment to its record's `status_calls``, `C:/Users/Patrick/.claude/model-postures.md:11` `puts an EVIDENCE line under it with the agent's call counts`, and `docs/agents/brief-preamble.md:23` `It holds three facts` | checked 2026-11-27 |

## Questions

None. Dropping a typed time in favour of the real one follows from the task: a guessed time is never what the file should hold.
