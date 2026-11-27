---
description: Use when the user asks why a CI run or GitHub Actions job failed, is still failing, or is slow. Reads the failing run before answering. Argument - a run id or URL if the user gave one, otherwise nothing.
argument-hint: [run id or URL]
---

Find out why a CI run failed before saying anything about it. The run the user named, if any, is: $ARGUMENTS

1. The answer is a why-answer. Read "Why questions get root causes" in `C:/Users/Patrick/.claude/CLAUDE.md` and give its four parts in its order. That section also owns what to say about a part you could not reach.
2. Find the run. "GitHub CLI" in `docs/agents/this-machine.md` says how `gh` is set up and which repo it reads. With no run named, list the recent failed runs with `gh run list --status failure`, adding `--workflow` or `--branch` to narrow it.
3. Read the log of each failed step with `gh run view <id> --log-failed`. Save it to a file in your scratch folder and read that file with Read or Grep, the way the preamble's paragraph on long shell results says (`docs/agents/brief-preamble.md`, "Shells on Windows"), so no filter cuts it short. The user's words for this step: "what do the logs tell you?" (card `docs/sessions/2026-11-23-9f73e293.md`).
4. For part 2 of the why-answer, get the commit the failing run built and the commit of the last passing run of the same workflow. The first is the `headSha` field of `gh run view <id> --json headSha,jobs`. The second comes from `gh run list --json headSha,conclusion,databaseId` with `--workflow` and `--branch` set to the failing run's. Those two commits bound the `git log` range to read. The `jobs` field also gives each job's and step's start and end time, for a failure that is a time limit.
5. Search the session cards for the error text and the tag `ci`, as "Past sessions" in the Hydra `CLAUDE.md` says. Read `docs/development.md` and `.github/workflows/ci.yml` for what the failing job is meant to do. A card is a pointer, not proof (agent rule 9 in `docs/agents/agent-rules.md`).
6. For a failure that does not happen every run, follow the "How to apply" list in the memory note `a-failure-is-a-bug-until-reproduced.md`. It is a session's working note, not the user's ruling.
7. Report every failed job in the run, each with its cause or with the parts of step 1 you did not reach. Say a failure with no cause first; never leave it for the user to find. The user's words: "why do you think it's acceptable to report a failure without investigating" (card `docs/sessions/2026-11-21-5bdf9eef.md`).
8. Never offer a rerun for a failure whose cause is not known. The user's words: "how is a rerun going to help if you dont know why its failing?" (card `docs/sessions/2026-11-23-9f73e293.md`).
9. A fix is new work, and it waits for the user's yes (agent rule 3). Agent rule 10 still holds after any push.
