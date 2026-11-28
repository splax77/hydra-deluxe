# Plan: audit the run tool for rules it writes itself

Date: 2026-11-26. Task id: RTA-PLAN. Planner session: 75aa6e2a. This plan changes no code. It waits for your yes before anything starts (agent rule 3).

## The plain version

The run tool is the set of programs that play a Hydra path in Clone Hero and judge the result. You said it "keeps piling up more and more hand written rules instead of using what hydra already has", and asked "why is the schedule file inventing its own rules instead of using what hydra already knows?" (both taken from the session titled "Run tool input speed", which has no card yet; P17 is unchecked until T0 writes the card).

This audit reads the whole run tool and lists every rule it works out for itself. For each rule it asks one thing: does Hydra's engine already hold this answer, or should the answer live in the engine? It fixes nothing. Each finding ends as a fix to plan, a question to you, a ruling of yours that already covers it, or a one-sentence reason it is not a problem.

Four sizing scouts already read the tool. Their list is copied to `docs/audit/2026-11-26-run-tool-audit/scout-candidates.md`. It holds 33 candidate lines (ids C01 to C33), 3 side notes (N1 to N3) and 1 withdrawn line (W1). That is a count of the file's bullets; several lines name more than one function. They are candidates, not findings. W1 was already wrong and is withdrawn. Nothing in that list is treated as true until a verifier finds it in the code (agent rule 9).

## What the audit reads

You asked for the whole run tool. This section lists what the audit reads. "Out of scope" near the end lists what it leaves out. Those leave-outs are my choice, not your words, so Question 1 puts them to you before the audit starts.

The press schedule is `tools/replay_schedule.cpp` and `tools/replay_schedule.h`, driven from `tools/replay.cpp`. The player is `tools/ch_probe/experiments/play_chart.py` and what it imports (P20): `live.py` and `overlay_logs.py` in the same folder, and `engine.py`, `constants.py`, `engine_finder.py`, `process.py` and `input_driver.py` in `tools/ch_probe/`. The kit agent's frame picker is `tools/ch_mcp/agent/press_schedule.ts`, with the kit tools beside it: `tools/ch_mcp/kit_tools.py`, `bot_run.py` and `game_tools.py`. The compare tools that judge a run are `tools/ch_mcp/compare_scorestats.py`, `tools/ch_mcp/sp_tools.py` and `tools/ch_probe/experiments/sp_compare.py`. The engine code these should call is in `src/core` and `src/app`; finders read it as the reference, to find each question's owner.

## Which version of the code the finders read

Finders read two versions, and every candidate says which one it is from.

The first is `main`, pinned at 89328b718 (the commit this plan's branch was cut from). That is the code you run today.

The second is commit `a1f07c97cc596ffb232a152bdd90465234e348c4`, the tip of the unmerged branch `claude/schedule-refusal-fixes`. The scouts report that many of the newest rules are there, including new engine code in `src/core/squeeze_rating.cpp` (P15). An audit of main alone would miss the rules you were reacting to. An audit of the branch alone would miss what ships today.

The branch's own change is `git diff main...a1f07c97` with three dots. A two-dot diff also shows main's later commits as if the branch had undone them, so finders are told to ignore it. A candidate found only on the branch is marked "B". It cannot leave as "fixed" by a commit on main, because the code is not on main.

The audit does not change the branch. The live 5000% run (`docs/superpowers/plans/2026-11-25-ch-speed-run.md`, P14) and its schedule fixes are separate work and carry on by their own plans.

## Does this plan need an Owner map?

No. An Owner map is the table a scout writes before a plan that changes what Hydra decides or shows (P4). This plan changes nothing: it reads code and writes documents. The fix plans that come after your answers will change the tool and maybe the engine, so each of them starts from its own Owner map, written by a fresh scout. The audit's verified tables are input to those scouts, never a substitute for them.

## The kinds of finding

The audit looks for six kinds. The first four are the scouts' kinds; the last two come from their side notes and from the branch.

- **K1, a copy.** The tool works out an answer the engine already has, and gets the same answer.
- **K2, a split.** Two places answer one question differently. The places may be the tool and the engine, two tool languages, or two functions inside the engine.
- **K3, a number nobody chose.** A threshold, cap, gap or tolerance with no ruling of yours behind it.
- **K4, a game fact the engine lacks.** The tool holds a fact about Clone Hero that Hydra's engine has no owner for. The finding says where the fact should live: its block on a `docs/clone-hero/` page, and the core code that should own it.
- **K5, a second owner inside the engine.** New core code that answers a question another core function already answers.
- **K6, a pointer to nothing.** A doc line or comment that names an owner the code no longer has.

"It is the tool's own job" is not a kind. It is a claim that a rule is not a problem, so it needs the exit 4 sentence below, and a fresh agent has to agree with it.

## The four exits

Every finding leaves by exactly one exit, and only the main session picks it (P1).

1. **Fixed.** A commit removed the problem. This audit changes no code, so it expects to use this exit only for things another branch has already fixed.
2. **A question to you.** The default for every split, and for anything whose fix changes a schedule file, a refusal, a pass line, a score or a count.
3. **Covered by a ruling.** Your exact words, with file and line, naming both sides.
4. **Not a problem.** One sentence saying what each side answers, which a fresh agent agrees with. "On purpose", "by design", "deliberately" and "kept" are claims, not evidence.

## The families of questions

Finders split the work by the question a rule answers, never by folder or language (P1). Each finder reads C++, Python and TypeScript alike, because one question often has a home in each. The scouts' own list shows the band edge rule in all three.

The scouts used four families. I keep three and split one, which makes five.

- **F1, where Star Power ends and how a read end moves later presses.** Kept as the scouts had it. It holds the end's position, the anchor's shift, the equal-room split and the conversion of a live read.
- **F2, when a press may be judged.** Kept. It holds the hit window, each press's band, same-pad order, and every refusal or move of a press.
- **F3, what each chord pays and how things are numbered.** The first half of the scouts' third family: pay, multiplier, overage, and activation numbers.
- **F4, whether a run matched Hydra.** The second half: the compare tools' pass lines, tolerances and time windows. I split it from F3 because "what does this pay" is an engine question, and "did the run pass" already has rulings of its own in D319 (Q6 and Q7). Keeping them together would let a judging tolerance be filed as a pay rule.
- **F5, what the player and the frame picker decide while the game runs.** Kept. It holds which frame a press goes into, when a press is dropped, order inside a frame, stall and cap timers, and the pad maps.

## Two rules every finder brief carries, from the withdrawn candidate

One scout candidate was wrong, and the mistake must not be repeated. It called the 3 ms backend leeway a second Star Power end. It is not. Your ruling (P5): "there should never be two different answers for where star power ends. ever. the 3ms rule is for whether a backend is included in the optimal score or uncounted." The Star Power end is one point everywhere. The leeway only decides whether a backend row is counted.

So every finder and verifier brief says two things. First, that ruling, quoted in full with its file and line. Second: before you call two values a split, find what question each one answers from the code's own comments and from its history (`git log -L` or `git blame` on the lines), not from the value. Two numbers that differ are not a split until both are shown to answer the same question.

## What finders must read first

The 2026-10-03 audit skipped a plan and reported decided things as undecided (P1). So every brief lists this reading, and a finder checks its candidates against it before reporting.

The decisions are in `docs/audit/2026-10-03-fix-decisions.md`: D318 to D339 (lines 1830 to 1968), D341 to D343 (the kit agent times presses on the game's frames, and the Python press loop leaves the kit route), D344 (the early-fill window is the hit window) and D353 (one owner hands out a squeeze's multiplier side). Finders also grep the log for the tool's file names, because older records such as D275 and D308 name them. D319 item 3 (Q8) rules one frame of lateness everywhere. D320 item 1 (Q9) rules that a squeeze's need is split equally. D322 item 1 (Q16) rules the far-press refusal follows TM-50 (P9, P10). Finders read each for what its text names, not for its topic.

The rulings are every file under `docs/agents/rulings/`, `## Confirmed` lines only. The ADRs are under `docs/adr/`; by their titles 0011, 0013, 0014, 0021 and 0023 touch this area, and I have not opened them, so finders open them rather than trust the titles. ADR 0030 is about the GUI live channel, not the run tool, so it is not on the list.

The plans are `docs/plans/2026-11-25-squeeze-same-pad-order.md` (merged to main at d2701c0ad after this plan was cut; its T3 waits for this audit's outcome on the schedule branch, and it leaves `far_press_refusal`'s range test, `same_pad_floor`, `chain_judge_times` and `pay_changes` to this audit), `docs/superpowers/plans/2026-11-08-replay-press-schedule.md` (its line 29 quotes your words that all Star Power planning goes to Hydra; the card for session 6341c618 holds part of them, P13), `docs/superpowers/plans/2026-11-25-ch-speed-run.md`, `docs/superpowers/plans/2026-11-08-player-audit.md`, `docs/superpowers/plans/2026-11-08-player-audit-fixes.md`, `docs/superpowers/plans/2026-11-08-player-freak-fixes.md`, `docs/superpowers/plans/2026-11-12-player-stall-fixes.md`, and four removed plans: `docs/superpowers/plans/2026-11-12-in-game-press-timing.md` (removed; `git show b971b235:docs/superpowers/plans/2026-11-12-in-game-press-timing.md`), which built the kit agent's frame picker (D339, D342), `docs/superpowers/plans/2026-11-24-one-multiplier.md` (removed; `git show 014838d30:docs/superpowers/plans/2026-11-24-one-multiplier.md`), which D353 cites, `docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md` (removed; `git show 48401572:docs/superpowers/plans/2026-11-13-schedule-reads-hydra-ratios.md`) and `docs/superpowers/plans/2026-10-28-overlay-spike.md` (removed; `git show 6804353f:docs/superpowers/plans/2026-10-28-overlay-spike.md`), whose "Task S" two compare constants cite.

The earlier audit is `docs/audit/2026-11-08-player-audit/`: `ledger.md`, `exits.md`, `questions.md` and its reports. A rule that audit closed is not reopened by topic; a finder that sees it again reports it with that audit's row id.

The Clone Hero pages are `docs/clone-hero/README.md`, `03-timing.md`, `05-star-power.md`, `06-scoring.md` and `07-internals.md`. A block labelled "Hydra assumes it, never checked" or "Unknown" is not a source.

The session cards are in `docs/sessions/`. From the index, these touch the run tool: `2026-10-30-61cee421` (the one-end ruling), `2026-11-08-6341c618`, `2026-11-08-274bd9dd`, `2026-11-08-0963d03d`, `2026-11-08-33b364db`, `2026-11-09-b37f362d`, `2026-11-12-a09f66ea`, `2026-11-13-375e58cd`, `2026-11-13-f7baa4ed`, `2026-11-13-bed936f0`, `2026-11-22-97245ab7`, `2026-11-22-7ff4eef0`, `2026-11-22-b76a5e05`, `2026-11-22-1390758e`, `2026-11-22-6ad668f7`, `2026-11-23-79f5f652`, `2026-11-23-46353d99`, `2026-11-24-50c7b344` and `2026-11-24-37ebf0d9`. The player audit's own session, 31e4f22f, is found by grepping the index for its id. Sessions aa0ce9ac and 75aa6e2a have no card in the index today (my grep of `docs/sessions/index.md` for both ids found nothing); T0 covers that.

## Caps for every agent

Every agent has the same hook budget: a warning at 100 tool calls or 20 minutes, a stop at 150 calls or 30 minutes (P3). No agent here builds, runs a test that needs a build, starts Clone Hero or runs anything over your song library (agent rules 8 and 14). Every brief starts with `docs/agents/brief-preamble.md` and carries the rules in `docs/audit/2026-11-26-run-tool-audit/briefs/common.md`.

## The tasks

### T0: set up

The main session does this itself. It cuts a worktree pinned at a1f07c97 for the finders to read, because the branch's own worktree can move. It writes both pinned hashes at the top of `docs/audit/2026-11-26-run-tool-audit/log.md`. It also records there the branch's `git diff --shortstat main...a1f07c97` (whole, and restricted to `tools` and `src`) and the non-blank line count of each file in T9's sketch, which settles P15 and P19. It lists the probe scripts nothing in scope imports or calls (see "Out of scope"). For P17 it writes the missing session card, or finds one, so the briefs quote you from a file. For P16 it writes the calibration answer key in its scratchpad, never in the repo, from the diffs of the commits P16 lists, and checks the key holds at least one problem of kinds K1 to K3.

Acceptance: `git -C <pinned worktree> rev-parse HEAD` prints a1f07c97cc596ffb232a152bdd90465234e348c4, and `log.md` holds that hash and 89328b718. `log.md` has one line each for P15, P16, P17 and P19 saying what was read. If any of these does not hold, the main session stops and tells you before T1.

### T1: calibrate

One read-only scout on Sonnet gets one file with known problems and the brief in `docs/audit/2026-11-26-run-tool-audit/briefs/calibrate.md`. The file is `tools/replay_schedule.cpp` as it stood at 93754cc1add0c83cdd725c5ead49e77f00f0d3e0, the parent of 7efbe2860, the first of the 13 commits P16 lists. Later commits on main removed problems from it (P16), and the answer key is the list of what those commits removed. The brief names only the parent's hash, so it never points at the later commit. It does not describe the problems, even as an example, and tells the agent not to open this plan, the audit folder, the removed plans or any commit after that one.

Acceptance: the agent's report names every item on the key. If it misses one, the main session stops and reports the miss to you, fixes the brief and runs it once more. The cap is two runs. A second miss stops the audit and goes to you.

### T2: find

Ten read-only scouts on Sonnet, two per family: one reads `main`, one reads the branch's own change. They run in waves of three or four at once (agent rule 6). Each reports candidates only. For each candidate it gives every home, the question that home answers in the code's own words, and a table of inputs and answers with the edges in: an empty list, exactly 0, a value right on a window edge, a missing optional. A finder does not grade its candidates and does not pick exits. It writes side notes with file and line. A finder that runs out of budget lists the homes it did not reach.

Acceptance: `docs/audit/2026-11-26-run-tool-audit/reports/` holds ten reports, one per family and ref. Each candidate has a ref, a kind and a table. Every scout line in `scout-candidates.md` (W1, C01 to C33, N1 to N3) appears in some report as found, not found, or not reached; the main session checks this by id, and a line with no mention is a failure of this task.

### T3: second wave

At most one more finder per family, so at most five. Each gets the exact homes and scout lines the first wave marked "not reached", by name, never "whatever is left" (P1).

Acceptance and stop rule: after T3 there are no more finding rounds. Anything still unread goes on the open list in `log.md` with its file, and reaches you in T7 as "not audited". This stop can always be met, because it counts rounds, not findings.

### T4: verify

Fresh read-only scouts on Sonnet, about eight candidates each, so the count is the candidate count divided by eight, rounded up. No verifier gets a candidate from a family it scouted; fresh agents make that true. A candidate survives only if the verifier finds every home it relies on. For a disagreement it names the input where the homes differ. It marks each claim "by reading" or "proven by" a named run. It lists every split in its tables as its own line. It runs the two withdrawn-candidate checks above on every K2 and K5.

A claim only a live game can settle stays open. It goes on the open list with the run that would settle it. It never becomes "by reading".

Acceptance: every candidate and side note from T2 and T3 has a verdict line in a verifier report. The count of verdict lines equals the count of candidates plus side notes; a mismatch stops T5.

### T5: ledger and exits

The main session writes `ledger.md`, one row per finding and one per split inside a finding, and picks each row's exit in `exits.md` with its evidence. A closure needs a ruling that names both values. With no such ruling the finding becomes a question, however long the list gets.

Acceptance: every ledger row has exactly one exit and its evidence. A script or a grep counts rows with no exit and prints zero.

### T6: check every closure

Fresh read-only scouts on Sonnet check every row that left by exit 1, 3 or 4, about ten closures each. No checker found or verified the row it checks. Each returns PASS, REOPEN or GONE. Before writing "no ruling found", a checker searches the session cards as well as the decision log. Then the main session greps every exit 3 quote in its cited file, with `docs/audit/2026-10-29-audit-of-audits/briefs/checkquotes.py` (removed; `git show 24e2e2541:docs/audit/2026-10-29-audit-of-audits/briefs/checkquotes.py`) or by hand. A quote that is not there turns PASS into REOPEN, with no exceptions. One checking round only; a REOPEN becomes a question and is not rechecked.

Acceptance: every closure has a verdict, and every exit 3 quote was found by the grep. The grep's output is kept in `log.md`.

### T7: ask you

Each question follows "Ask the user" on `docs/agents/audit-method.md`. Splits go alone or in small groups; five or fewer per message is the main session's own number for "small", not yours.

Each question names both sides with their real values and quotes the code's actual test. It gives one example from each end and one from the gap. It says where each side came from, by commit, and that nobody chose it; it gives a split no purpose nobody wrote down. The main session rereads the code on the day the question goes out.

Each question lists what you will see (agent rule 11). For this tool that is rarely a Hydra screen. It is a line of the schedule file, a refusal message, a compare tool's pass line, or a number on a screen that reads the same engine value. The "before" text comes from running the main checkout's tools on a chart in `testdata/input`; the main session runs them, not an agent. The "after" text is shown only where an existing engine owner already returns the value. Where nothing returns it yet, the question says so in one line and does not offer a hand-worked figure. A question that changes nothing you see says that in one line.

Game facts the engine lacks (K4) go out as their own kind of question, apart from splits. Each says what the fact is, how it is known (the Clone Hero block and its label), where the tool holds it today, and where it should live: the block on its page, and a core owner the tool then calls. A K4 fact whose block is "Unknown" or unproven is not asked as a rule; it goes on the open list with the run or code read that would prove it.

No question offers a rule this audit made up. A question asks which existing side becomes the one rule, or whether a named engine owner replaces a tool rule. If neither side has an engine owner, the question says so and asks you for the rule in game terms, without proposing a new number.

Acceptance: every exit 2 row points at a question, and every question has an answer or sits on the open list as unanswered. A batch answer covers only what each question's text says.

### T8: record

Each answer becomes a D-record in `docs/audit/2026-10-03-fix-decisions.md`. A record for a split names both sides and quotes the question's text. A ruling is filed under `docs/agents/rulings/` only by your "File it" click. `exits.md` gets each row's final exit and evidence, not a status word.

Acceptance: every answered question has a D-record that names both sides; the main session greps each record for both values.

### T9: the fix plan (a sketch only, not approved by this plan)

The fixes are planned after your answers. This is only their likely shape at the size the scouts suggest. On main, the schedule (`replay_schedule.cpp` and `.h`), `replay.cpp`, `play_chart.py`, `press_schedule.ts` and `sp_compare.py` hold 5,380 non-blank lines between them (the main session's `git show main:<file> | Measure-Object -Line`, which skips blank lines; P19). The branch's `tools` and `src` change adds 1,056 lines and removes 164 (P15). Both figures are sizes for a sketch; T0 re-measures them.

There would be about one fix plan per family, each built from an Owner map a fresh scout writes. The likely order is engine first: where the engine lacks an owner, or has two, that is settled in core before any tool is touched (agent rule 15). Then the schedule calls the owners. Then the Python player and the TypeScript picker stop re-deriving and read what the schedule file already carries. The compare tools come last, since they judge the rest. Executors run on Opus, one worktree each, with no two owning the same file; `tools/replay_schedule.cpp` and `play_chart.py` are each touched by several families, so those fixes queue per file. Each merge gets one fresh reviewer (D107). Each fix updates its ledger row in the same merge.

A step that moves or converts a quantity the engine owns is never a "live part" of the player. Sending a press and reading a value are live parts. Deciding how far a read moves a later press is not. Family F1's fix plan will have to hold to that.

## The live steps

None. This audit starts no game and makes no live run.

## Out of scope

Three of these leave out part of the run tool you asked about. They are marked "Question 1", and your answer to it (below) settles each. The rest narrow nothing you asked for.

- **Fixing anything.** The audit only reads. Fixes are T9's later plans.
- **The live 5000% run and its schedule fixes.** They are separate work. The audit reads the branch and does not change or block it.
- **The bot route plan** on branch `claude/bot-route-plan`. It is a plan, not code, so there is nothing to read.
- **Whether the engine's own answers are right.** The engine is the reference here. Two engine functions that answer one question (K5) are in scope; whether the one answer is correct for the game is not.
- **Completeness rounds.** The audit stops after T3's one second wave, by the stop rule there.
- **The launch and menu tools** (`ch_start`, `ch_open_song`, `ch_install_chart`, the machine recorder). They start the game; they do not place, send or judge a press. The frame picker and kit tools named above are in. Question 1.
- **Probe scripts under `tools/ch_probe/experiments/` that nothing in scope imports or calls.** T0 lists them by an import search and writes the list in `log.md`. `edge_probe.py` (it sends presses at a lead the caller picks), `sp_watch.py`, `score_compare.py` and `stall_harness.py` are called from in-scope tools, so they are read. D322 item 3 and D324 item 1 cover only the four old probe scripts, which are already gone, so no ruling covers the rest. Question 1.
- **The tool's tests.** Finders read them only as evidence of what a home answers. Grading them by the test rubric is a different audit. Question 1.

## Questions

1. **Does the audit leave out the launch and menu tools, the probe scripts nothing in scope calls, and the tool's tests?** You asked for the whole run tool. The plan reads the press schedule, the player, the kit agent's frame picker, the kit tools and the compare tools. Leaving out those three narrows that, and the plan does not settle it. Options: (a) leave the three out, as written; (b) put any of them in, and name which. If (b), the families in this plan take their homes too, and T2's scouts read more. What you will see changes in no case, because the audit only reads. The plan has no other question; it needs your yes to start, with this answer.

   Your answer, 2026-11-26, typed in chat: "launch tools are out of scope for this audit. unused scripts are dead weight and should be deleted. tests can be addressed if needed, for now leave the mout." So the launch and menu tools and the tests stay out. The unused probe scripts are not audited; they are deleted as separate work, on their own branch with its own review, from a list the main session shows you first. T0 no longer lists them; it checks the deletion has merged or is still pending, and writes which in `log.md`.

## Promise map

| Promise | Plan section | Task | The check that proves it |
|---|---|---|---|
| The whole run tool is read; nothing is narrowed quietly | What the audit reads, Out of scope | T2, T3 | Question 1 puts the three leave-outs to you; every scout line is marked found, not found or not reached; unread homes are listed for you in T7 |
| Nothing starts before T0's pins and checks hold | T0 | T0 | Acceptance lines of T0; a failure stops the main session before T1 and tells you |
| A second-wave finder gets exact ids | T3 | T3 | Each T3 brief lists the homes and scout ids by name |
| A closure the checker reopens becomes a question and is not rechecked | T6 | T6, T7 | Each REOPEN row in `exits.md` points at a question |
| Finders read both pinned versions and say which | Which version | T0, T2 | `rev-parse` prints the pinned hash; every candidate carries a ref |
| The audit does not change the branch or the live run's work | Which version | T0 | The audit's commits touch only `docs/`; `git diff --stat` of the audit branch shows no file outside it |
| The calibration brief does not describe the known problems | T1 | T1 | The answer key is in the scratchpad only; the reviewer reads `briefs/calibrate.md` and finds no problem named |
| A calibration miss stops the audit and goes to you; two runs at most | T1 | T1 | `log.md` records each run and its misses |
| Finders split by question, and each reads all three languages | The families | T2 | Ten reports, named by family and ref, none by folder |
| A finder does not grade or pick exits | T2 | T2, T5 | Reports hold tables only; exits appear only in `exits.md` |
| Every brief carries the one-end ruling and the same-question test | Two rules | T2, T4 | `briefs/common.md` holds both; each brief links it |
| The finding rounds stop after one second wave | T3 | T3 | `reports/` holds at most fifteen finder reports |
| Every candidate and side note is verified by a fresh agent | T4 | T4 | Verdict lines equal candidates plus side notes |
| Every split in a table is its own line | T4 | T4, T5 | One ledger row per split |
| A claim that needs a live run stays open | T4 | T4 | Open list in `log.md` names the run |
| Every finding has exactly one exit with evidence | T5 | T5 | Count of rows with no exit is zero |
| No closure without a ruling naming both sides | T5 | T6 | Checker verdicts; the quote grep |
| Every closure is checked by an agent that did not find or verify it | T6 | T6 | Each closure has a verdict from a fresh agent id |
| Questions show before and after from a real chart, and invent no rule | T7 | T7 | Each question has a "You will see" part; the main session rereads the code that day |
| K4 game facts are asked as their own kind, with where they should live | T7 | T7 | Each K4 question names a Clone Hero block and a core home |
| Each answer becomes a D-record naming both sides | T8 | T8 | Grep of each record for both values |
| No agent builds, tests with a build, starts the game or runs the library | Caps | T1 to T6 | `briefs/common.md` says so; the hooks refuse builds and library runs |

## Premise map

| Premise | Kind | Source | Status |
|---|---|---|---|
| P1: An audit has nine stages and four exits, finders split by question, a second-wave agent gets exact ids, and a stop rule must be one that can be met | code | `docs/agents/audit-method.md:19-28`, `docs/agents/audit-method.md:32-114`, `docs/agents/audit-method.md:127` | checked 2026-11-26, read the whole page |
| P2: Read-only scouts run on Sonnet or Haiku and code executors on Opus | code | `docs/agents/agent-rules.md:8` | checked 2026-11-26 |
| P3: An agent is warned at 100 calls or 20 minutes and stopped at 150 calls or 30 minutes | code | `docs/agents/agent-rules.md:13`, `docs/agents/brief-preamble.md:73` | checked 2026-11-26 |
| P4: Only a plan that changes what Hydra decides or shows needs an Owner map; a docs-only plan needs none | code | `docs/agents/owner-map.md:11-13` | checked 2026-11-26 |
| P5: You ruled that Star Power ends at one point and the 3 ms rule only decides counted or uncounted backends | ruling | `docs/agents/rulings/code-and-engine.md:12` | checked 2026-11-26, read the Confirmed line |
| P6: On main the schedule asks the engine's transfer_side for a squeeze's moving side, and beside it holds its own equal-room formula | code | `tools/replay_schedule.cpp:91-122` | checked 2026-11-26 |
| P7: On main the schedule has its own far-press refusal for same-pad notes | code | `tools/replay_schedule.cpp:320-361` | checked 2026-11-26 |
| P8: The Clone Hero page's hit-window block TM-27 records an open split with Hydra's fixed window, pointing at question Q-32 | data | `TM-27` on `docs/clone-hero/03-timing.md` | checked 2026-11-26, read lines 353 to 361 |
| P9: D320 item 1 rules an equal split of a squeeze's need, and D322 item 1 rules the far-press refusal follows TM-50 | code | `docs/audit/2026-10-03-fix-decisions.md:1845`, `docs/audit/2026-10-03-fix-decisions.md:1858` | checked 2026-11-26 |
| P10: D319 item 3 rules one frame of lateness everywhere | code | `docs/audit/2026-10-03-fix-decisions.md:1841` | checked 2026-11-26 |
| P11: The player audit calibrated on one file at a pinned commit | code | `docs/audit/2026-11-08-player-audit/reports/S1-calibrate.md:1-3` | checked 2026-11-26 |
| P12: The player audit closed "the player still plans Star Power itself" by a ruling that names both sides | code | `docs/audit/2026-11-08-player-audit/exits.md:9` | checked 2026-11-26 |
| P13: You said "the whole point of this plan is to hand off all the starpower planning to hydra which already knows what to do" (15:32 UTC, session 6341c618, about the press-schedule plan). The plan's line 29 quotes a longer version, which only that plan holds, so it is a pointer and not your ruling | ruling | `docs/sessions/2026-11-08-6341c618.md:29` | checked 2026-11-26 by the review, read the card line |
| P14: The 5000% run has its own plan, from session aa0ce9ac | code | `docs/superpowers/plans/2026-11-25-ch-speed-run.md:1-3` | checked 2026-11-26 |
| P15: The branch at a1f07c97 adds new rules to the schedule and the player and new code in the core squeeze rating file (`end_at_lead_ms`, line 174 of `src/core/squeeze_rating.h` there). Its three-dot diff from main (merge base fb3d4936) is 14 files, +1,805/-265; restricted to `tools` and `src` it is 8 files, +1,056/-164, which is the scout file's figure. The main session and this review each ran `git diff --shortstat main...a1f07c97` and got these numbers, but a git command is not a place the Premise map can cite | unchecked | `docs/audit/2026-11-26-run-tool-audit/scout-candidates.md` (reports the figure; read) | T0 records the shortstat in `log.md` |
| P16: The schedule file at 93754cc1a (the parent of 7efbe2860) holds problems that later commits on main removed. `git log 7efbe2860~1..main -- tools/replay_schedule.cpp` lists 13 commits, among them 9e9ffd33c "drop the seven fixed ms constants", 28ce77dda "asks the multiplier owner for a squeeze's scale and press" and 2672203f0 "reads each squeeze's direction from the anchor's end". That the commits exist is checked by the main session and by this review; that they removed problems, and that the key holds enough of this audit's kinds, is not | unchecked | `docs/audit/2026-11-26-run-tool-audit/briefs/calibrate.md` (the brief the key belongs to; read) | T0 writes the key and checks it |
| P17: Your two sentences about the run tool, quoted at the top, are your exact words. Both are said to be in the transcript of the session titled "Run tool input speed" (created 2026-11-26 02:03 UTC), found by the app's transcript search; the second is followed by "yes add it". That session has no card yet, and no card for aa0ce9ac or 75aa6e2a is in the index. The reviewer cannot open the transcript | unchecked | `docs/sessions/index.md` (searched for aa0ce9ac and 75aa6e2a; found neither) | T0 writes or finds the card so briefs cite a file |
| P18: The scouts' list holds 33 candidates (C01 to C33), 3 side notes (N1 to N3) and 1 withdrawn line (W1), none verified | code | `docs/audit/2026-11-26-run-tool-audit/scout-candidates.md:1-64` | checked 2026-11-26, counted by the review |
| P19: On main the schedule `.cpp` and `.h`, `replay.cpp`, `play_chart.py`, `press_schedule.ts` and `sp_compare.py` hold 1,054, 285, 841, 1,489, 1,005 and 706 non-blank lines, 5,380 in all (the review recounted each with `git show 89328b718:<file>`, a command the Premise map cannot cite) | unchecked | `docs/audit/2026-11-26-run-tool-audit/scout-candidates.md` (its Sizes section holds the five figures but not replay.cpp's) | T0 records the counts in `log.md` |
| P20: The player imports `live` and `overlay_logs` from `tools/ch_probe/experiments`, and `constants`, `engine_finder`, `engine`, `process` and `input_driver` from `tools/ch_probe` | code | `tools/ch_probe/experiments/play_chart.py:62-69` | checked 2026-11-26 by the review |
