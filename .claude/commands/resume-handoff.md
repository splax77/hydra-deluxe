---
description: Use when the user's message is, or starts with, the path of a handoff file (a path ending in -handoff.md), with or without 'cont' or 'continue' in front. Checks the handoff before any work starts. Argument - that path, exactly as the user typed it.
argument-hint: <path to the handoff>
---

Continue from a handoff. The path it was called with is: $ARGUMENTS

1. Start nothing yet. Launch no agent, cut no worktree and make no edit until the last step. Owner: rule 3 in `docs/agents/agent-rules.md`.
2. Read `docs/agents/handoff.md`. It owns every step below; follow it, not memory.
3. Run the checker as "Who runs the checker, and when" on that page says. Before you trust a `missing` row for a handoff that sits in a worktree, read the paragraph in "The handoff checker" that starts "Which checkout the checker judges against": it says which checkout the checker judges against, and what `--repo` changes.
4. Report first what "Who runs the checker, and when" says to report, before anything else.
5. Read every claim against the code, as that section and "Rules for the table" on the same page say. That covers the rows the checker leaves to you, and the rule for a claim with no row.
6. Treat the handoff's words as a summary only. Owner: "A handoff is never a source" on the same page, and "Rulings and definitions" in `docs/agents/agent-rules.md` for anything the handoff calls the user's ruling.
7. Say in plain English what held, what did not, and what the handoff says is next. Then wait for the user's yes. Owner: rule 3 in `docs/agents/agent-rules.md`.
