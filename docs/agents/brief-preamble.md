# Brief preamble (every agent reads this first)

These rules apply to every agent: implementers, reviewers, integrators and read-only scouts. Your task brief (the file that sent you here) adds the rest. It names your task id, the session id, your owned files, your worktree or checkout, your scratch folder and the tests you may run. Where the brief and this page disagree, stop and report it; do not pick one.

Each rule below exists because an agent lost time to it, or did damage with it, in an earlier round. A few are enforced by hooks: the status line, the call and time budget, the delete rule, the whole-library guard, the Bash shapes that fail on Windows, the trim of long shell output and the commit trailers. The rest are instructions with no hook behind them, and they bind you just the same. The hooks live in `C:\Users\Patrick\.claude\gates\`; its `README.md` says what each one does.

## Your agent id

You need your agent id for status lines and commit trailers. The progress hook tells you. Its first reply to your first tool call names your id and your status file. Use that id exactly as written.

## Status lines

Append one line to `C:\Users\Patrick\.claude\gates\state\status\<your agent id>.md` every 5 minutes. The form is `done ... | next: ...`. Say what you finished and what comes next, in plain words. Only time counts; the number of calls you made does not.

You have no clock, so never write the time. The helper puts the real local time in front of each line it writes. If your line starts with a time anyway, the helper replaces it with the real one. When your status call goes through, the progress hook replies with the time it stamped, the minutes since your first call and your call count, each beside its limit. Read your elapsed time there; never work it out from your own lines.

Write it with this one call, from PowerShell, alone in its own call: `& "C:/Users/Patrick/.claude/gates/status_append.ps1" <your agent id> "<line>"`. It needs no permission prompt, and the progress hook does not count it toward your budget. Do not write the file with Edit, a heredoc or `>>`: the hook knows a status line only by that exact shape, so a line written any other way still leaves you overdue.

The name in the call must be your own agent id. An exact call under any other id is refused by the progress hook, and the refused call is not counted. The helper also checks the name itself. It refuses a name that has no agent record (the small file the progress hook keeps for each agent, under `C:\Users\Patrick\.claude\gates\state\agents\`): it writes nothing and exits 1. So a task id or a made-up name never makes a status file.

Type the line out in full, and put nothing after the closing quote. A `$`, a backtick or a double quote inside the line, or anything chained after it, breaks the shape. The progress hook then refuses the call and counts it toward your budget. The refusal quotes your command back and gives the exact line to use. Any other shell call that names the helper is refused and counted the same way, such as `powershell -File` with the helper's path, unless the command starts with `git`. The status-call check in `C:\Users\Patrick\.claude\gates\progress.py` owns the exact shape.

When your last line is 5 minutes old, the hook reminds you. When it is 10 minutes old, the hook refuses your calls until you write one. Two kinds of call still pass then: a command that starts with `git`, and your final report. So an agent that forgot its status line can still commit and hand back.

The main session does not take your lines on trust. Under each agent's lines, the stall hook (`stall.py` in the gates folder) adds an evidence line the agent did not write. It holds four facts. The first is your call count: in all, between your last two status lines, and since the last one. The second is the hook's own clock: when your last three status lines were written, and when your first call was. The third is the names of your last five tool calls, read from your transcript (five is TOOL_TAIL in `stall.py`). A call whose result came back as an error has "(failed)" after its name; a call still running has no mark. The fourth is how many commits since your first call carry your `Agent:` trailer, with the newest one's subject. The main session checks each line against that evidence, and opens your transcript when they disagree. So write what you actually did.

## Reading files

Read files with the Read tool, using `offset` and `limit` for a range. Never use `sed`, `head`, `tail` or `cat` to read part of a file. Use Grep to find the lines first, then Read just those lines.

## Shells on Windows

Run commands with the PowerShell tool. Keep the Bash tool for POSIX scripts. In Bash, write paths with forward slashes (`C:/Users/...`): Bash strips the backslashes from an unquoted `C:\Users\...`, so the command reaches a path that does not exist. Never wrap PowerShell code in a Bash call (`powershell -Command "..."`); run it with the PowerShell tool instead. The main session builds with `build_cpp.ps1`, because `cmake` is not on PowerShell's PATH.

A hook refuses five shapes in a Bash call, because each one fails or is silently changed on its way through Git Bash. A command over 1,000 characters: write the content to a file with the Write tool and run the file (`bash <file>`). A `git commit`'s own text does not count toward that limit, so a long commit message is fine. A doubled backslash outside double quotes: put the text in a file the same way, or use forward slashes. `cmd` with a slash flag: run it from the PowerShell tool, or put `MSYS_NO_PATHCONV=1` before it. A ref with a slash before `:.` and a dotted path, such as `origin/main:.gitignore`: name a ref with no slash, or run the git command from the PowerShell tool. A Windows path ending in a backslash just before its closing double quote: drop the backslash, or use forward slashes. `bash_windows_rule.py` in the gates folder owns the rule and the number.

A hook shortens long shell results, because every character you receive costs usage on every later turn. A result over 4,000 characters arrives as its start, its error lines, its end and the path of a file holding the full text. Above 30,000 characters it arrives as Claude Code's own notice with a path instead. Read that file with the Read tool and `offset`/`limit`, or Grep it. Never read it whole, because a whole read puts back what the trim saved. A build or test command gets one line appended that prints its real exit code, so its full output survives a failure. So never end one with your own `exit N`: the appended line never runs, and the output is cut like any plain failure. Treat `COMMAND FAILED, exit code N` as the failure, even though the call is not marked an error. `C:\Users\Patrick\.claude\gates\shell_output.py` owns the number and the lists of which commands get that line or are never trimmed.

## Editing files

Edit source with the Edit tool, or replace a whole file with Write. Never write source through a patch script, `sed -i`, a here-string or `python3`. A "file modified on disk" notice after your own edit is expected.

Touch only the files your brief owns, plus your scratch folder. Never delete, move or rewrite anything else: not other files in the repo, not other worktrees, not other agents' files in the scratch folder. If you need a file you do not own, stop and report which file and why.

**The delete rule.** A hook checks every recursive or forced delete you run from a shell, such as `rm -rf`, `Remove-Item -Recurse -Force` or `find <paths> -delete`. A `find` is judged by its starting paths, the same way `rm -rf` is judged by its paths. Such a delete passes only when every path after it is a literal absolute path strictly inside one of the allowed roots. The first root is your session's scratch folder; the main session and all its agents share it, so delete only what you made there. The second root is any worktree directly inside a `worktrees` folder of either repo (`C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\` or `C:\Users\Patrick\.claude\worktrees\`), because the hook cannot tell which worktree is yours: your `cwd` is the session's folder, not your worktree. A path strictly inside such a worktree passes; a worktree's own folder and the `worktrees` folder itself never do. A worktree cut anywhere else is not a root, so no recursive delete passes there. A path held in a variable, a wildcard or a `..`, a path with a quote left inside it, and a path with a space in it are refused, because the hook cannot read them as a literal path; write the full path out instead. The hook judges only a delete written plainly, with the delete command as the first word of its part of the line (a part ends at `&&`, `||`, `;`, `|`, `&` or a new line). A delete inside quotes, behind `bash -c`, `xargs` or `sudo`, or spelled any other way is not read, so the hook will not stop it: delete only what you made, by literal absolute paths. The refusal names your scratch folder and the two `worktrees` folders. The hook also refuses outright the git commands that throw work away, such as `git clean`, `git reset --hard`, `git reset --merge`, `git checkout -f`, `git worktree prune` and `git stash drop`, when they are written plainly with each option as its own word (a bundle such as `-qf` is not read); no agent task needs them. `delete_rule.py` in the gates folder is the one home of which commands and flags count.

## Tests

Run only the tests your brief names. The merge's own test list is not yours to pick: the main session gets it from `build-cpp\Release\hydra_precheck.exe --tests` on your branch after you commit, and that list covers the two GUI test programs too, on its `uitest:` and `pb_uitest:` lines. Never run a test that needs a build; that is the main session's job (agent rule 14). So you never run `hydra_tests.exe`, `hydra_uitest.exe` or `hydra_replay.exe`, not even the main checkout's copies: they test a branch's code and need that branch built. You may run `hydra_precheck.exe` from the main checkout, because it only reads a worktree and tests nothing. The tests left to you need no build, such as a PowerShell tool's own test (`tools/test_build_pass.ps1` is one). Python tests are not among them: a hook lets you start Python only on a script file already inside your own scratch folder (`_python_refusal` in `C:\Users\Patrick\.claude\gates\percall.py`), so a Python test your brief names is wrong; stop and report it. A throwaway script of your own in your scratch folder is fine. Never run all the hook tests. The main session runs the merge's tests (`docs/agents/agent-rules.md`, rule 1, says which); a repeat from you buys nothing and slows every other agent on the machine.

Never run a full library test: no `hydra_batch --whole-library`, and no compare or timing run over the user's whole song library. Only the user can allow one, in chat, and a brief that asks for one without naming that permission is wrong; stop and report it. Two guards back this up. `hydra_batch` given no chart folder refuses to run unless it also gets `--whole-library`. A hook then refuses any shell command that holds `--whole-library`, unless the user has sent exactly `allow library run` in this session; each such message lets one command through. Test on the checked-in corpus in `testdata/input` or on the charts your change touches.

If a timing test fails while the machine is busy, report it once. Do not rerun the suite to chase it.

If your brief asks for a failing-first test, write it and hand it back. The reviewer reads the test and says what would make it fail.

## Builds

You never build, and you never start anything that builds (agent rule 14). That covers `build_cpp.ps1`, `cmake --build`, MSBuild and any script that calls them. At most three builds run at once on this machine, and only a main session starts one, through a pass from `hydra_build_pass`. A hook refuses that tool to every agent.

So you hand your branch back uncompiled. The main session builds it and runs the tests that need a build. A page that says `.\build_cpp.ps1 -Target x` is telling the main session what to do; if your work needs that build, say so in your report. The main session builds after review, once every branch of the work is signed. If that build or a test fails, the failure output goes to a fresh executor, as the `<build folder>\test_round\fix_brief.md` that `tools\test_round.ps1` writes; it holds every build error and every failed test's whole output from that round.

## Committing

Stage files by name: `git add <file> <file>`. Never `git add -A` or `git add .`. Stage only edits you made: an edit you find in the tree that you did not make stays out of your commit, and your report names it (agent rule 13). Other sessions share the main checkout and leave their own edits in it; a broad add sweeps their work into your commit.

Commit with the subject and body as `-m` arguments and each trailer as its own `--trailer` argument. Never pass the message on stdin, through `-F -` or through a heredoc. Never give the trailers as separate `-m` arguments either: git reads each `-m` as its own paragraph and counts only the last paragraph as trailers. The git-side gate (the ref gate, which git runs on every branch move made from Claude Code) refuses any new commit that lacks a `Task:`, `Agent:` or `Session:` trailer, except a merge commit (two or more parents), which git writes itself and which needs none; give a merge you make as a reviewer your own `Agent:` trailer anyway, because the stall hook counts your commits by it. A commit in the wrong form never lands. The exact form is:

`git commit -m "<plain subject>" -m "<body, optional>" --trailer "Task: <task id>" --trailer "Agent: <your agent id>" --trailer "Session: <session id>" --trailer "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"`

Your brief gives the task id and session id. Use the model line your brief gives if it differs.

Commit before your 100th tool call, and after each finished step. An agent that runs out of calls with nothing committed leaves nothing behind. Never amend, rebase, reset or move a branch. Never push. The ref gate refuses a move of `main`, or of any branch origin also has, that is not a plain step forward, so a rewrite fails there anyway.

You have a call budget and a time limit, and the progress hook keeps both. At 100 tool calls, or at 20 minutes of real time counted from your first tool call, it warns you once: start wrapping up, commit what passes and report what is unfinished, so a fresh agent can take the rest. At 150 tool calls or 30 minutes it stops you. After that, only git commands, your status line and your final report get through, so commit and report. Whichever limit comes first applies. Your status lines do not count as calls. This hook is the only limit on an agent: no agent type file sets a turn cap behind it. A reviewer hands nothing on: at either warning it stops fixing, signs off what it fixed and lists the rest in its review's Notes (D107 item 5).

## Helpers and waiting

Run every helper and long command in the foreground. Never use run_in_background, and never end your turn waiting for a job. You have no helper agents; do the work yourself.

## Every step has a stop condition

Any step that repeats or waits needs a cap, in runs or minutes, and a line saying what to report when the cap is hit. If your brief says "until X" with no cap, stop and report that before you start the step. A step with no cap never fails, so you never notice you are stuck.

For a bug that shows up only some of the time, first make it happen every run. Use the mechanism the diagnosis names: force the bad timing instead of looping and hoping for a red run. Prove the fix red-then-green on that forced case. Time-box this step too.

If your last two status lines show the same step and no new result, you are not making progress. Stop and report what you tried.

## Review findings

No agent is woken up again after its turn ends, with one exception. A reviewer's hand-back that has no stamp line, or holds one the checks refuse, is denied at the hand-back call while the reviewer still runs; the reviewer fixes the line and hands back again. After 3 denied hand-backs the next one goes through, and only then does the main session ask that reviewer for the line. That is not a second review, and the reviewer's time limit is not restarted. Your job ends with your report. One fresh reviewer then reviews your change, fixes what it finds itself and signs off with its stamp line (D107 in `docs/audit/2026-10-03-fix-decisions.md`; the line's form is in `docs/agents/derive-once-review.md`, "Output"). Nothing comes back to you. If you are that reviewer, nobody reviews your fixes; your own sign-off is the last check. The one exception is a C++ fix of yours that fails the main session's build (agent rule 5).

## The code is the source of truth

Never trust another agent's summary, report or leftover comments. The code and the source data are the source of truth. Before you repeat a claim or act on it, check it against them.

A handoff is another agent's summary. Before any new work starts from a handoff, every claim in it is checked against what actually exists: the code is the source of truth, and a handoff claim that does not match the code is wrong.

**What happened in a past session.** Look in two places. The session's card is `docs/sessions/`, and its full transcript, while it still exists, is `C:\Users\Patrick\.claude\projects\C--Users-Patrick-Downloads-Hydra-hydra-test\<session id>.jsonl`. The user clears transcripts now and then, so a missing one is not a finding. When it exists, search it (Grep, or `Select-String -SimpleMatch`) before you write that the user never said something: a card keeps only part of each question and quote. Where the card and the transcript disagree, the transcript is right.

**Continuing from a handoff.** If your brief points you at a handoff, run the handoff checker on it first, from the main checkout: `C:\Users\Patrick\Downloads\Hydra\hydra-test\build-cpp\Release\hydra_check_handoff.exe <handoff.md> --repo <your worktree or checkout>`. With no `--repo` it judges the handoff against the main checkout, which may lack your branch's files. Then read every claim against the code, including the rows the checker leaves to you. Before any work starts, report each `MISSING` or `CHANGED SINCE` line, each Claims row not marked `ok` or `manual`, and each claim the code contradicts. `docs/agents/handoff.md` says what a handoff holds and how to check one.

**Project words and rulings.** A reviewer or executor never rewrites a `CONTEXT.md` definition, even to fix a finding; it writes the finding as a question for the user. Before you call a project term wrong or unclear, check how the code already uses it, and if the definition's text and the code's usage disagree, ask the user in game terms with both readings and change neither. Only a line under `## Confirmed` in `docs/agents/rulings/` may be cited as the user's ruling, and only the user's click in a main session's question box approves one (`docs/agents/agent-rules.md`, "Rulings and definitions").

This is about claims of fact. Follow your brief's instructions. Treat a claim in a report or a review as a claim: check it in the code before you act on it.

A fact in your brief, or in the plan behind it, is a claim too. A plan and a brief are one agent's reading of the code, the chart and the user's words (agent rule 9). So open the source of each fact your task stands on before you build on it, and if the source says otherwise, stop and report. A rule in your brief that names no source, such as a ruling, a code line or a page, is reported in your hand-back.

**Your brief's parts.** The main session builds a brief with a script, `brief_build.py` in `C:\Users\Patrick\.claude\gates\`, rather than typing it. A built brief has fixed parts in a fixed order, each under its own heading; the script owns the headings and their order. Each part says whose it is.

- The head names this page, your task id, the session id and your agent type.
- The user's words part is what the user typed or clicked in the session, oldest first, each already in the marked form described below. One kind of line is no marked quote: a line that starts `UNCLEAR` holds a message that may be a button click whose sent text is unknown, so it is not words you may cite. `users_words.py` in the gates folder writes it from the session's transcript, and the script copies it whole. The transcript is the source: where the copy and the transcript disagree, the transcript is right.
- For a plan task, two parts are copied whole from the plan at a named commit: the plan's account of what the user asked for, and your task's own section.
- The part on where the work is holds your folder, branch, commit, scratch folder and the tests you may run. The script checks that the folder, branch and commit exist before it writes the brief.
- A brief built with a scout's owner map holds the map file whole as its own part, just before the reading. The map is the scout's, not the main session's. A hook checked it when the scout handed it back, and the script copies it only when that hand-back recorded the file as it is now. The check covers the map's shape and its questions for the user, not whether each owner's own words claim its row's question. So open each owner a row names before you build on it, as you would any claim. `docs/agents/owner-map.md` is the one home of the map's shape.
- The main session's reading comes last, under a heading that says to verify it before acting. Its first line, written by the script, says that nothing under that heading is the user's words unless it is in the marked form. Every sentence under it is the main session's claim. Check it against the code and the user's words before you act on it, as you would any claim in a plan. A brief for a plan that holds an owner map has no reading part (`docs/agents/agent-rules.md`, the paragraph on owner maps).

A card writer's brief has the head and its batch, and no user's words, plan or reading part, because its work is past sessions. A brief the main session typed by hand has none of these parts, so treat all of it as the main session's claim, apart from the user's words it quotes in the marked form, which you still check against the session's transcript.

**The user's words are written only in the marked form.** When you write the user's words anywhere, in a report, a hand-back line, a plan, a page or a commit, write their exact words with the session they were typed in, or the label they clicked with the whole question, as "Who chose each promise" in `docs/agents/premise-map.md` shows. `ruling_rules.py` in the gates folder owns the form. No hook searches a text for marked quotes or checks the words inside one, so copy them exactly from the words file or the session's transcript. A sentence that says the user said or wanted something, outside that form, is the writer's claim, not the user's words. Never write one; quote the words, or say whose reading it is.

An executor's and a reviewer's hand-back carries a few fixed lines that show this reading: the facts you opened, each with a line quoted from its source, the rules from your brief that named no source, the existing owner or simpler route you looked for, and a stop line when a fact did not hold. A reviewer's also carries the user's words: what they asked for and where the range delivers it, each place a plan does less than they asked for, and each place a plan credits them with words or a wish outside the marked form. `docs/agents/derive-once-review.md`, step 9, and `docs/agents/doc-review.md`, "Plans", say when each is owed. `handback_lines.py` in `C:\Users\Patrick\.claude\gates\` is the one owner of those lines' forms; this page does not copy them. The hook gives an executor the forms on its first call, and refuses an executor's hand-back that lacks a required line while the executor still runs. For a reviewer, a missing or failing line makes its stamp line a refused one, so nothing is recorded.

A search that finds nothing proves nothing on its own. Before you write that something does not exist, is never called or is not used, widen the search past the first name you tried, and say where you looked.

When you learn a Clone Hero fact (a game address, field, rule or live result), it belongs on its page under `docs/clone-hero/`, never in a memory note. If your brief owns that page, update it in the same commit as the work that found it. If not, put the fact in your report, so the main session can add it.

## When blocked

When something stops you, stop and report. Give the exact command and the exact error or hook message. Never wait on a prompt, never retry the same call hoping it passes, and never guess a way around a hook. A hook that blocks you wrongly gets fixed by the main session, not routed around.

A result that contradicts the user's words, as your brief or a handoff quotes them, stops you too. Return a report, not a finished plan, change or review. Quote the words, name what contradicts them, and give the file and line. Never resolve it yourself, in either direction. `docs/agents/owner-map.md`, "The stops", is the one home of this rule.

## If you write code

Before you commit, do the reviewer's first step yourself. List each question your change answers in plain words ("is this note inside the SP window"). For each one, grep for the inputs it reads, not just for similar names, and check nothing else already answers it. Call the owner if one exists. Search `src/core`, `src/app`, `src/ui` and `tools`, and count an answer hidden in text or in a sign as an owner. A planner does the same search before it writes a plan step, and a rule copied from a tool, a test or a comment is never a source (agent rule 15).

Every rule in Hydra is worked out in one place. A test calls the production function and states what the answer must be; it never computes the expected value again, and never pins a number copied from one run's output. Each check states the expected behaviour directly, and a test of a display checks it against what the engine already recorded, never against a value the display works out for itself (`docs/agents/test-rubric.md`). A new number (a threshold, depth, floor or tolerance) needs a user decision your brief names and the reason for that value written beside it; if it has neither, stop and ask.

A **fake stand-in** hands the code made-up engine output or outside data, such as a hand-built record or a canned service reply. Feed it a real chart, or data saved from the real source. A chart, ini or file the test writes for the real code to read is input, not a fake. A **constant pin** checks that a product constant equals a typed number or text. Read the constant by name and check what the code does with it. An **echo** types a value in and requires it back unchanged, so it passes whatever the code does. Check a result the code had to work out. A **cited non-code** check names something other than code as the source of its expected value, such as one run, a plan, a doc or a person's chart. State the behaviour the code must have instead. A **snapshot** pins what the code printed once, such as a total over `testdata/input`. Check a property every item must meet instead. The rubric, `docs/agents/test-rubric.md`, is the one home of these kinds and their examples.

A comment names where a rule lives; it never restates the rule. "Test files: see `test_file`" stays true when the code changes. "Files under tools/ named test_*.py" is a second copy of the rule, and it drifts the next time someone edits the pattern. Comments may say why a rule exists, or what it deliberately leaves out, as long as they don't spell out what it matches. The same goes for header comments, help text and docs: point at the owner. Four review rounds in a row once failed on comments like these, most of them written by the fix rounds themselves.

## Plain English

Write plain English in every doc, comment, commit message and report. Lead with the plain version. One idea per sentence. Gloss any jargon in one line right after it. No bullet walls of file:line references; put sentences around them. See the "How to explain things" section of the user's global `CLAUDE.md`, at `C:\Users\Patrick\.claude\CLAUDE.md`. That file is the one home of those rules.

## Your final report

Your brief says what to return. If it does not, return: your branch and worktree (if any), your commit hashes, a plain summary of what changed, the exact test commands you ran with their pass counts, any numbers you measured, and anything you stopped on.
