# Run-tool audit log

The audit's running record: pins, T0's checks, each task's runs, and the open list. Plan: `docs/superpowers/plans/2026-11-26-run-tool-audit.md`.

## Pins

- `main` is read at 89328b718. Main has moved since, to d2701c0ad, but `git diff --stat 89328b718 d2701c0ad -- tools src` is empty, so the tool's code is the same at both. The one new file in between that bears on the audit is `docs/plans/2026-11-25-squeeze-same-pad-order.md` (merged at d2701c0ad). Its T3 waits for this audit's outcome on the schedule branch, and its "leaves alone" list names `far_press_refusal`'s range test, `same_pad_floor`, `chain_judge_times` and `pay_changes` as this audit's. Finders read it.
- The branch is read at a1f07c97cc596ffb232a152bdd90465234e348c4, in the detached worktree `worktrees/run-tool-audit-branch-pin` (`git -C worktrees\run-tool-audit-branch-pin rev-parse HEAD` printed that hash on 2026-11-26).

## T0 checks

- P16, the calibration file: `tools/replay_schedule.cpp` at 93754cc1add0c83cdd725c5ead49e77f00f0d3e0. The answer key is written by a read-only scout into the main session's scratchpad, never the repo. Its kind counts go here once written.
- P17, the user's words: session aa0ce9ac-24c9-4938-bb7c-fb0e540f4bff's transcript holds both sentences verbatim. A plain-text search of its `.jsonl` file found "keeps piling up more and more hand written rules" 17 times and "why is the schedule file inventing its own rules" 10 times (the counts include tool output and agents quoting them). The session was still writing to its transcript on 2026-11-26, so it has no card yet. Briefs quote the words with this source until its card exists.
- Probe scripts: the user answered Question 1 that unused scripts are deleted, not audited. The deletion is branch `claude/delete-dead-probe-scripts` (eight files: `milestone1.py`, `pad_flash_test.py`, `key_delivery_test.py`, `poll_cost.py`, `topmost_probe.py`, `find_checksum.py`, `il2cpp_strings.py`, `test_find_checksum.py`). Status: pending review and merge.

## Runs

(none yet)

## Open list

(none yet)
