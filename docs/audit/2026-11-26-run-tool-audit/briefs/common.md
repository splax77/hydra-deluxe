# Run-tool audit: what every brief carries

Every finder, verifier and closure-checker brief in this audit starts with `docs/agents/brief-preamble.md`, then this page, then its own lines: task id, session id, family or batch, ref, and the exact ids it takes. The plan is `docs/superpowers/plans/2026-11-26-run-tool-audit.md`.

You are read-only. You build nothing, run no test that needs a build, start no game and run nothing over the user's song library. A whole-library run needs the user's `allow library run` in chat. Write a status line every 5 minutes, as the preamble says.

## The exits are not yours

A finding leaves by one of four exits: fixed, a question to the user, covered by a ruling, or not a problem. Only the main session picks one. You report what the code does.

"On purpose", "by design", "deliberately" and "kept" are claims, not evidence. So is "it is the tool's own job". Report what each side answers and leave the judgment out.

## Tables and splits

For each candidate, give every home, and a table of inputs and answers with the edges in: an empty list, exactly 0, a value right on a window edge, a missing optional. Every row where two homes give different answers is a split, and each split is its own line in your report.

Search by the question a rule answers, not by a name or a formula. Read C++, Python and TypeScript alike. A search that finds nothing proves nothing on its own; say where you looked.

Write down anything you see outside your job, with file and line. Side notes are findings too.

## Before you call two values a split

The user's ruling, `docs/agents/rulings/code-and-engine.md` line 12: "there should never be two different answers for where star power ends. ever. the 3ms rule is for whether a backend is included in the optimal score or uncounted. it's an arbitrary number chosen by dragondelgar and i am fine with keeping it so our scores use the same methodology as delgar's hydra"

The Star Power end is one point everywhere. The 3 ms backend leeway only decides whether a backend row is counted. A sizing scout read the leeway as a second end, and that candidate was withdrawn.

So before you call two values a split, find what question each one answers. Take it from the code's own comments and from its history (`git blame` or `git log -L` on the lines), not from the value. Quote the comment or name the commit for each side. Two numbers that differ are not a split until both are shown to answer the same question.

## Reading an engine value is not asking the engine

A file that reads a field or a stored value from the engine and then decides something from it is answering that question itself. For every engine value the file reads, write the question the file uses it to answer. Then search `src/core` and `src/app` for a function that answers that question directly. If one exists and the file does not call it, that is a candidate, even when the file's answer agrees today. "It uses the engine's data" is never on its own a sign the file is right.

## One value used for many

When the file takes a value from one instance (one squeeze, one step, one chord, one activation) and uses it for others, check whether the engine gives each instance its own value. If it does, that is a candidate: the file answers "what is this one's value" with another one's.

## The two refs

`main` is pinned at f70b623ac (re-pinned from 89328b718 because `src/core/pad_order.h` landed in between; see `log.md`). Read it with `git show f70b623ac:<path>` and `git grep <pattern> f70b623ac -- <paths>`, never from the working tree, which moves. The branch is pinned at a1f07c97cc596ffb232a152bdd90465234e348c4. The branch's own change is `git diff main...a1f07c97` with three dots. Ignore a two-dot diff: it shows main's later commits as undone. Mark every candidate with its ref.

## Where the user's words can be

The decision log (`docs/audit/2026-10-03-fix-decisions.md`), the question files, the plans, the files under `docs/agents/rulings/` (only `## Confirmed` lines) and the session cards in `docs/sessions/`. A card keeps the user's typed words and the label they chose, not the full question text. The plan's "What finders must read first" lists what to read before you report.

The sizing scouts' list, `docs/audit/2026-11-26-run-tool-audit/scout-candidates.md`, is another agent's summary. Check every line of it against the code before you repeat it.
