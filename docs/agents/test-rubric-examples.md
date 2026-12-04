# Test rubric: examples

These are real tests from this repo, judged by the questions in `docs/agents/test-rubric.md`. "Q3" means question 3 on that page. Every quoted line was copied from the file at the commit that last changed this page; line numbers are from that commit and will drift. Where a neighbouring line was not read again for this page, the example says so.

Eighteen bad examples follow. The first five are the ones earlier audits missed: the test's own account of what should happen is the fault. Read those first. B15 to B18 show the four kinds of bad test the 2026-11-14 test audit named, and they quote an older commit, as their section says. Then comes G1, the page's one good example: it reads the combo multiplier's steps from Hydra by name and checks what the code does with them.

## Bad examples: the framing is the bug

B1 to B4 quote their tests as they stood at commit 003d76a3. The Preview fix those four asked for has since landed. The Preview's own refill-tick function is gone, the gauge refills at the squeeze-in step's stored tick, and the quoted lines were rewritten from the engine's record.

### B1. A display test that pins the display's own rule

"sp meter curve: a late squeeze-in refills at the old SP end", `tests/test_sp_meter_curve.cpp` lines 420 to 422:

```cpp
    CHECK(sp_meter_bars_at(c, 7000.0 - 1e-6) == doctest::Approx(0.0));
    CHECK(sp_meter_bars_at(c, 7000.0) == doctest::Approx(1.0));   // the refill, at the old end
    CHECK(sp_meter_bars_at(c, 7250.0) == doctest::Approx(0.875)); // the late phrase
```

It fails Q2, Q3 and Q6. The claim (Q1) is that the gauge refills at the old SP end, a quarter measure before the phrase the player squeezes in. A refill-tick function on the activation, in `src/core/model.cpp`, worked that moment out, and the only caller in `src/` was the Preview (`src/app/preview_view.cpp` line 428). The search never asked for it. So it was a game rule that only a display used.

Q3 shows what that costs. On Pitch Dark (`testdata/input/test_pitch_dark_ratio`), the engine's record for the first activation has its squeeze-in step on chord 243, at tick 128520. That function handed the gauge tick 128400 instead, the end in force before that step. The gauge refilled at a moment the record never named. The test typed that moment in milliseconds, so it held the gauge to the wrong place.

The rewrite takes the expected side from the record. For each step in the activation's `sp_end_steps`, the gauge changes at the tick that step names, and it changes nowhere else. No millisecond and no bar reading is typed. The values 7000 ms and 0.875 do not survive. This rewrite failed on the code of its day, because the gauge still asked the refill-tick function, so it was written together with the Preview fix, not before it. The finding against that function was reported on its own line (derive-once, kind A), and the test rewrite did not close it; removing the function did.

### B2. The same rule pinned as a raw number, twice more

"SP end history: a late squeeze-in is a SqIn step on its phrase", `tests/test_sp_end.cpp` lines 484 to 485:

```cpp
    // The bar arrives at the old end: the player hits the phrase early.
    CHECK(act.refill_tick(1) == 13440);
```

"refill_tick: a late squeeze-in's bar arrives at the old end", `tests/test_model.cpp` line 1183:

```cpp
    CHECK(a.refill_tick(2) == 15360);  // past the end in force: the old end
```

They fail Q4 first: a reader cannot tell what 13440 is. The answer is in a comment above `make_late_sqin_song`, in `tests/record_fixtures.h`. They fail Q2 and Q3 for the reason in B1, and Q10 because three tests pin one rule.

An earlier version of this page judged line 485 and proposed naming the number: "old_end" in place of 13440. That keeps the wrong claim and makes it easier to read. Naming a value is never a fix for a claim nobody checked.

The rewrite removes both lines. Line 483 of the first test already checks what the engine recorded: the squeeze-in step sits on the phrase's own chord. That check has its own Q4 fault, raw ticks, and is rewritten with the step's chord named as the fixture's third phrase.

### B3. A check that cannot fail, under a comment that says it guards something

"SP end history: every corpus activation is consistent", `tests/test_sp_end.cpp` lines 788 to 790:

```cpp
                    // SP never runs dry inside a window: every step takes
                    // effect at or before the end in force.
                    CHECK(act.refill_tick(k) <= prev.end_tick);
```

It fails Q8. For a squeeze-in step, the refill-tick function returned the smaller of the step's tick and `prev.end_tick`. So for the one case the comment is about, the line compares a value with something it was already cut down to. It cannot go red there. An earlier version of this page listed this line among the test's sound properties.

The rewrite states the behaviour on the record's own fields. For every step that is not a squeeze-in, the step's tick is at or before the end in force. For a squeeze-in step, the squeeze the record lists for it is the one that carries the gap, and the check says so by comparing the step with that squeeze.

### B4. A gauge test that never asks the record where the squeeze-out is

"sp meter curve: a squeezed-out bar arrives at the deact node" (since renamed "...on the squeezed chord"), `tests/test_sp_meter_curve.cpp` lines 445 to 449 as this record was written:

```cpp
    // Straight through the squeezed-out phrase (6750 ms): no step there.
    CHECK(sp_meter_bars_at(c, 6750.0 - 1e-6) == doctest::Approx(0.125));
    CHECK(sp_meter_bars_at(c, 6750.0) == doctest::Approx(0.125));
    CHECK(sp_meter_bars_at(c, 7000.0 - 1e-6) == doctest::Approx(0.0));
    CHECK(sp_meter_bars_at(c, 7000.0) == doctest::Approx(1.0));   // its bar, as SP ends
```

It fails Q3 and Q6. The claim is that the gauge shows nothing at the squeezed-out chord, drains to the end of the window, and gains the bar there. The engine names the squeeze-out chord: the activation's `sqout_tick`, and the `squeezes` entry in the schedule output. On Blight (Hail The Sun, from the user's library) the record's squeeze-out is chord 228 at tick 64800, and the SP end is tick 65280 with no chord between. The gauge draws Star Power ending at 65280 and marks nothing on chord 228. The test requires exactly that: "no step there".

The rewrite takes the squeeze-out from the record: where the activation has a `sqout_tick`, the gauge marks the squeeze-out on that chord. No millisecond is typed, and "no step there" does not survive. Like B1's, this rewrite fails on today's code and is written together with the Preview fix. What the gauge reads after that chord is for the Preview fix to decide, not for this page.

### B5. The engine-side twin, typed as raw ticks

"Bank: a squeezed-out bar arrives at the deact node" (since renamed "...on the squeezed chord"; the test reads the chord from the record), `tests/test_sp_end.cpp` lines 817 to 819 as this record was written:

```cpp
    // The phrase at 12960 was hit late, just after SP ended at 13440: its bar
    // arrives there. Then the phrase at 14400.
    CHECK((path.activations[1].bank_rise_ticks == std::vector<int64_t>{13440, 14400}));
```

It fails Q4: the check holds two raw ticks and the comment holds the rule. Q2 is not settled. The search stamps `bank_rise_ticks` (`src/search/engine.cpp` line 2015), so the field is the engine's. But the readers found in `src/` are the Preview and `Activation::sp_ready_tick`, and nothing found uses it to choose or score a path. Whether "the later of the previous deact node and that phrase" is a game fact or a drawing rule stamped by the search was open here. It is settled now: the search stamps the squeezed chord for early and late squeeze-outs alike (SP-35 on `docs/clone-hero/05-star-power.md`), and `Path::bank_arrivals` returns the stored list unchanged.

This is a different rule from B1's. An earlier version of this page called the two "one rule stated twice" and asked the user what Clone Hero does. They had different owners (the refill-tick function, now removed, and `bank_rise_ticks`), and B1's was not a Clone Hero question at all.

The verdict is investigate, on Q2 only. If the rule holds, the check is rewritten as the rule on named inputs: the first arrival is the first window's end, and the second is the fixture's fourth phrase.

## Bad examples: the check is the fault

### B6. A snapshot total over the corpus

"corpus: squeeze-ins at exactly 0 and what they change", `tests/test_engine_sweeps.cpp` line 656, the first of a run of pinned totals:

```cpp
    CHECK(charts == 98);
```

It fails Q4 and Q5. The number is how many charts sat in `testdata/input` that day, and the totals after it are what the code printed over them. Deleting any of them hides "any change at all" (Q8), the mark of a snapshot.

The rewrite keeps the test's one property (every saved row shows the timing the engine worked out) and drops the totals. For the case the totals watched, it builds one small chart with a squeeze-in at exactly 0 and checks that chart's saved row shows 0.

### B7. A GUI count of corpus charts

`tests/ui/uitest_library.cpp` line 493:

```cpp
    IM_CHECK_EQ(shown(), (size_t)98);
```

It fails Q5 and Q6. The promise is that the library shows every chart the scan found. 98 is a snapshot. The rewrite takes the charts from the scan the test just ran. It checks the rows by name, one row for each scanned chart and no other row, because a count alone passes with the wrong rows (Q9). Each place that shows a count is then checked against the size of that same scan. The number is never typed.

### B8. A loop floor

"SP end history: every corpus activation is consistent", `tests/test_sp_end.cpp` line 799. The same line ends "Bank: every corpus path banks in order" at line 836.

```cpp
    CHECK(acts > 1000);  // a floor the user approved (D43)
```

It fails Q5 and Q9. The comment cites an approval. It does not say what the check is for, where 1000 comes from, or why the test needs it. The real worry is that the loop checked nothing, or skipped charts. The rewrite checks that directly: no chart skipped (B9), and the loop ran at least once.

### B9. A silent skip

"Bank: every corpus path banks in order", `tests/test_sp_end.cpp` lines 831 to 832:

```cpp
        const Song& song = corpus::song(chart, cfg.reading(), cfg.rules);
        if (song.is_empty()) continue;
```

It fails Q9. A chart that loads with no notes is passed over without a word. If a parser bug emptied every chart, the loop would check nothing. The rewrite counts the skips and requires zero, or names each chart that may be skipped and fails on any other.

### B10. A stored value checked against the function that made it

"stored transfer scales match the display-layer recomputation", `tests/test_engine_sweeps.cpp` line 428:

```cpp
            auto scales = frontend_transfer_scales(act, song.timing());
```

It fails Q9. The test calls `frontend_transfer_scales` and compares the result with the scale stored on the activation. The engine stamps the stored scale through that same function: `src/search/engine.cpp` line 2099 is its only caller in `src/` and `tools/`. So the test proves only that the value was stored and read back. The test's name says a display recomputes the scale, and no display calls the function, so the name is wrong too (Q1).

The record calls it a wiring check and names the test that checks `frontend_transfer_scales` against a hand-built tempo change. With none, the verdict is rewrite.

### B11. An expected value made by production code

"SP past the last note: backends measured from the tracked SP end", `tests/test_sp_end.cpp` line 112, the second half of a check that starts on line 111:

```cpp
          doctest::Approx(offset_from_sp_end(tick_ms(song, 5280), end_ms)).epsilon(1e-9));
```

It fails Q5. The expected value comes out of Hydra: `tick_ms` (`tests/record_fixtures.h` line 616) and `offset_from_sp_end`. A bug in either moves both sides together. The rewrite states the distance from the chart's own grid: the note sits a named fraction of a measure before the end, so the offset is that fraction of the fixture's measure length, negative.

### B12. A snapshot on one chart, chosen by file order

"graph: a deactivation edge's rows are a range of the graph's rows", `tests/test_sp_end.cpp` lines 844 to 847:

```cpp
    const Song& song = corpus::song(corpus::first_chart_with_notes(), ChartReading{});
    const ScoreGraph graph(song, 4);
    const size_t all = graph.all_backends().size();
    CHECK(all == 622);
```

It fails Q4, Q5 and Q9. The comment above the test says "The three numbers are pinned from one run". And 622 belongs to whichever chart sorts first. The same comment states the rule: "one row per chart timestamp". The rewrite checks that against the song the test loaded, item by item: every row sits on one of the song's timestamps, and every timestamp has exactly one row. Comparing the two counts would be a stand-in (Q9).

### B13. A raw result whose meaning lives in a comment

"Skipped fills: under the 1.1 rule a fill exactly at the reach edge is stored", `tests/test_fills_and_skips.cpp` lines 108 to 112:

```cpp
    // The deadline (7200 ms, checked above) plus the 85 ms hit window, pinned
    // as a number so a changed window fails here instead of moving the edge.
    const int64_t edge = 7285;
    CHECK((passed_over(edge) == std::vector<int64_t>{9600}));
    CHECK(passed_over(edge + 1).empty());
```

The test builds a chart at 125 BPM with 480 ticks a beat, so one tick is one millisecond. Fill A starts at tick 9120 and ends at 9600. Clone Hero's 1.1 deadline is four beats before a fill's start (FL-19 in `docs/clone-hero/04-fills.md`): 9120 minus 1920 is 7200. Hydra keeps a fill offered until Star Power comes ready up to 85 ms after that deadline (FL-23, Hydra's own reach, which the game does not have). So 7285 is "the fill's start, minus four beats, plus Hydra's 85 ms reach". None of that is in the check. It fails question 4: cover the comments and nobody can tell what 7285 is. The comment's reason for typing it ("so a changed window fails here") is real, but reading Hydra's own value by name does the same job without a typed copy.

The rewrite names the inputs and reads the two rule values from Hydra's code by name: a name "fill_a_start", `deadline = fill_a_start - 4 * beat` with the four beats read from where Hydra holds them, and `reach = deadline + <Hydra's reach, read by name>`. Where Hydra holds either value only as an unnamed literal, it is named in production first, and the test never types 4 or 85. The pages FL-19 and FL-23 are not a reason to type them. Then `passed_over(reach)` holds fill A, written as fill A's named end and not as 9600, and `passed_over(reach + 1)` is empty. This page has not done Q2 and Q3 for the reach rule (who uses it, and what the engine recorded on a real chart). So this is a sketch of the checks only, and the test stays off the good list until both are answered.

### B14. A near miss: typed rule values, plus one number nobody can explain and one line that guards nothing

"timing: to_multiplier thresholds", `tests/test_timing.cpp` lines 72 to 82. This is the closest any existing test came, so it is quoted whole:

```cpp
TEST_CASE("timing: to_multiplier thresholds") {
    using hydra::to_multiplier;
    CHECK(to_multiplier(0) == 1);
    CHECK(to_multiplier(9) == 1);
    CHECK(to_multiplier(10) == 2);
    CHECK(to_multiplier(19) == 2);
    CHECK(to_multiplier(20) == 3);
    CHECK(to_multiplier(29) == 3);
    CHECK(to_multiplier(30) == 4);
    CHECK(to_multiplier(1000) == 4);
}
```

Its claim is right (Q1 to Q3, as in G1's record below). It still fails four questions.

It fails Q5 on line 81. Nothing says why 1000. The line is there to show the multiplier stops at x4, and 1000 is just a big number somebody picked. It fails Q8 on line 74: every small change to `to_multiplier` in `src/core/timing.cpp` that turns `to_multiplier(0) == 1` red also turns line 75 red, so line 74 guards nothing of its own. It fails Q4 on lines 75, 77 and 79: 9, 19 and 29 are each "one below a step", but the line does not say so. Typing 10, 20 and 30 is also a constant pin: `to_multiplier` in `src/core/timing.cpp` holds them as unnamed literals, so the fix starts in production (name them), and the test reads the names. It fails Q7: the commit that added it, 3b699581, is a bulk checkpoint that names no failure.

The verdict is rewrite. G1 is the rewrite: it reads the three steps by name.

## Bad examples: the four kinds the audit named

The 2026-11-14 test audit judged the tests as they stood at commit c10c7f54, and its records give their line numbers from that commit. B15 to B18 quote their tests from that commit, opened with `git show c10c7f54:<file>`. The audit's records were removed from the tree after it closed; each example names the record it comes from, which `git show b2287e56:docs/audit/2026-11-14-test-audit/<record>` still opens. Each example also says what the test looks like on today's tree.

### B15. An echo

"user_messages: the no-notes message is already plain and passes through", `tests/test_user_messages.cpp` lines 120 to 124 at c10c7f54:

```cpp
TEST_CASE("user_messages: the no-notes message is already plain and passes through") {
    const std::string msg = "No Expert Pro Drums notes in this chart.";
    CHECK(plain_error(hydra::ChartFileError(hydra::ErrorKind::AlreadyPlain, msg)) == msg);
    // The typed error the loaders throw passes through the same way.
    CHECK(plain_error(hydra::NoNotesError(hydra::Difficulty::Expert, true)) == msg);
```

It fails Q8 as an echo (the audit's `git show b2287e56:docs/audit/2026-11-14-test-audit/cross-findings.md`, section X11, line 147). Line 122 types a sentence into the error and requires `plain_error` to hand the same sentence back. For that kind of error, `plain_error` in `src/app/user_messages.cpp` (line 181 at c10c7f54) returns the error's own text. So the line states nothing the code works out; it shows only that a typed string came back. Line 124 already does the real job: it runs the error the chart loaders really throw through `plain_error`. The rewrite drops line 122 and keeps line 124.

The test is unchanged on today's tree, at lines 129 to 133.

### B16. A constant pin

"is_scaled: within a thousandth of 1 is no scale (D256)", `tests/test_squeeze_rating.cpp` lines 480 to 482 at c10c7f54:

```cpp
    // The scale line's digit cap follows the tolerance.
    CHECK(kScaleIdentityTolerance == 1e-3);
    CHECK(kScaleIdentityDigits == 3);
```

It fails Q5 as a constant pin (`git show b2287e56:docs/audit/2026-11-14-test-audit/counts/T5-KR5.md` line 122). Lines 463 to 479 of the same test check the behaviour: `is_scaled` calls a multiplier no scale when it sits less than a thousandth from 1, and scaled at a thousandth or beyond. Lines 481 and 482 read the two constants by name from `src/core/squeeze_rating.h` (lines 119 and 134 at c10c7f54) and then type their values again. If the tolerance were changed on purpose, line 481 would go red with no bug, and so would the typed edges above it, such as 1.0009, which spell out the same thousandth. The comment says the digit cap follows the tolerance, but line 482 does not check that; it checks only that the cap is 3. For a constant, the behaviour is what the code does with it. Here that is: the closest scaled value, rounded to the cap's number of decimals, never prints as 1.

On today's tree the test is "is_scaled: less than the tolerance from 1 is no scale", at lines 533 to 577. It reads the tolerance by name and builds its edges from it, and it types neither constant's value. It finds the closest scaled value on each side of 1, and checks that rounding it to `kScaleIdentityDigits` decimals never gives 1 while one decimal fewer does.

### B17. Cited non-code

"test_flush_fill_last_note_is_six_seconds_after_the_case_fill", `tools/ch_probe/tests/test_early_fill_walk.py` (removed; `git show b205e16ed:tools/ch_probe/tests/test_early_fill_walk.py`) at c10c7f54. The file's header, lines 1 to 4:

```python
"""Tests for the Early Fill Walk probe song's layout. Pure text and data: no
game, no ffmpeg and no hydra_replay. The layout's plan is "Which chart" and
"T1" in docs/superpowers/plans/2026-11-12-early-fill-live-check.md; the
numbers pinned here are that plan's."""
```

The plan the header names is docs/superpowers/plans/2026-11-12-early-fill-live-check.md (removed; `git show bac43e1d1:docs/superpowers/plans/2026-11-12-early-fill-live-check.md`).

The test, lines 121 to 125:

```python
    def test_flush_fill_last_note_is_six_seconds_after_the_case_fill(self):
        case_lasts = [start + length for start, length in self.fills[0::2]]
        flush_lasts = [start + length for start, length in self.fills[1::2]]
        for case_last, flush_last in zip(case_lasts, flush_lasts):
            self.assertEqual(flush_last - case_last, 6000)
```

It fails Q5 as cited non-code, and as a constant pin too (`git show b2287e56:docs/audit/2026-11-14-test-audit/counts/T5-IR5.md` line 106). The header says every number pinned in the file is the plan's. So 6000 names a plan as its source, not the code that writes the chart. The code that makes the chart is the generator in `tools/ch_probe/probe_songs.py` (removed; `git show b205e16ed:tools/ch_probe/probe_songs.py`), and it already held the gap by name at that commit: `EFW_FLUSH_AFTER_MS = 6000` (line 105). The test types the number again instead of reading it, and says it came from the plan. An intended change to the generator's gap makes this line red with no bug in the layout. The rewrite reads the gap by that name and checks that the written chart keeps it.

On today's tree the test is renamed "test_flush_fill_last_note_comes_the_flush_gap_after_the_case_fill" and reads the gap as `P.EFW_FLUSH_AFTER_MS`. The header now says every expected number is read from the generator's own layout table. This page has not judged today's version.

### B18. A fake stand-in

"test_a_process_first_seen_gains_nothing", `tools/ch_mcp/tests/test_machine_recorder.py` (removed; `git show b205e16ed:tools/ch_mcp/tests/test_machine_recorder.py`) at c10c7f54. The made-up processes, lines 123 to 129:

```python
TWO_PROCESSES = [
    {"pid": 7, "parent": 3, "name": "game.exe", "user": 100_000, "kernel": 50_000, "read": 11,
     "write": 22, "faults": 33,
     "threads": [(71, 10_000, 20_000, 5, 2, 0), (72, 30_000, 40_000, 6, 5, 6)]},
    {"pid": 8, "parent": 7, "name": "other.exe", "user": 1, "kernel": 2, "read": 3, "write": 4,
     "faults": 5, "threads": [(81, 1, 2, 3, 1, 0)]},
]
```

The helper that turns them into a table, lines 53 to 57:

```python
def fake_table(processes, base=0):
    """Table bytes built from the literal layout above, for the tests of the gains,
    the files and the loop. Each process is a dict of pid, parent, name, user,
    kernel, read, write, faults and threads; each thread is (tid, kernel, user,
    switches, state, wait_reason). No test of the parser's offsets reads it."""
```

The test, lines 323 to 327:

```python
    def test_a_process_first_seen_gains_nothing(self):
        current = M.parse_table(fake_table(TWO_PROCESSES)).processes
        gains = M.deltas({}, current)
        self.assertEqual(gains[7][:4], (0, 0, 0, 0))
        self.assertEqual(gains[7].threads[71], M.ThreadGain(0, 0.0))
```

It fails Q9 as a fake stand-in for outside data (`git show b2287e56:docs/audit/2026-11-14-test-audit/counts/T5-IR6.md` line 34). In real use the process table comes from Windows: `tools/ch_mcp/machine_recorder.py` (removed; `git show b205e16ed:tools/ch_mcp/machine_recorder.py`) asks `NtQuerySystemInformation` for it (lines 62 and 454 at c10c7f54). Here the test types two processes nobody ran, with made-up times and counts, and writes them into bytes in the layout the test file itself declares. So the recorder's sums are checked on a table Windows never wrote. The audit's counter re-read this mark after the user chose that input a test builds is fine, and kept it, as a stand-in for outside data. The same file already held a table Windows really wrote, which its `CapturedTable` tests read. The rewrite runs the same check on that table.

On today's tree the test reads `self.captured()` instead, which loads that saved table, and checks every process in it. This page has not judged today's version.

## A good example

### G1. The combo multiplier steps up by one at each named step combo and stops at the third

This test is in `tests/test_timing.cpp`, lines 88 to 109 at commit 60e6aa078. That commit named the three step combos in production and rewrote the test to read them. Nobody had built it when this record was written; the main session builds the phase and runs it. Its name has no commas, because doctest's `-tc` filter splits on them.

It has a history. An earlier G1 was written for this page in commit e7de1c7c6. It typed 10, 20 and 30 and cited SC-05 in `docs/clone-hero/06-scoring.md` as the reason, which the user's rulings forbid: "tests should not be pinned to typed constants. they should be pinned to the behavior of the code." and "tests exist to verify the behavior of the code. a test citing something that isn't code is always wrong". Commit b5ff8909f then replaced it with a test that walked the combo up and noted where the multiplier changed. That walk typed nothing, but it checked a rule nobody wrote down: that the steps are evenly spaced. Commit 60e6aa078 replaced the walk with the test below.

```cpp
TEST_CASE("timing: the combo multiplier steps up by one at each named step combo and stops at the third") {
    using hydra::kX2StartCombo;
    using hydra::kX3StartCombo;
    using hydra::kX4StartCombo;
    using hydra::to_multiplier;

    // A note hit with no combo pays its plain value: a factor of one.
    const int plain = 1;
    CHECK(to_multiplier(0) == plain);

    // Each multiplier holds up to the combo before the next step, and each
    // step adds one.
    CHECK(to_multiplier(kX2StartCombo - 1) == plain);
    CHECK(to_multiplier(kX2StartCombo) == plain + 1);
    CHECK(to_multiplier(kX3StartCombo - 1) == plain + 1);
    CHECK(to_multiplier(kX3StartCombo) == plain + 2);
    CHECK(to_multiplier(kX4StartCombo - 1) == plain + 2);
    CHECK(to_multiplier(kX4StartCombo) == plain + 3);

    // The third step is the top, however long the combo runs.
    CHECK(to_multiplier((std::numeric_limits<int>::max)()) == plain + 3);
}
```

The three step combos are read by name from `src/core/timing.h` (lines 33 to 35), where `to_multiplier` reads them too. Every other number is the test's own working: `- 1` is the combo before a step, and `+ 1` to `+ 3` count the steps passed. The `1` is the plain factor, the multiplier that leaves a note's value as it is. The last line's input is the longest combo an `int` can hold, so no big number is picked.

The record, in the rubric's own shape:

```
timing: the combo multiplier steps up by one at each named step combo
            and stops at the third (tests/test_timing.cpp:88-109)
Read:       the test above, all of it; kX2StartCombo, kX3StartCombo and
            kX4StartCombo (src/core/timing.h:30-35); to_multiplier
            (src/core/timing.cpp:12-17); multiplier_step and
            crosses_multiplier_step (:19-27); category_scores
            (src/core/scoring.cpp:47 and 58); MultSqueeze::applies' call
            (src/core/model.cpp:389); grep to_multiplier in src/, tools/
            and tests/; SC-05 (docs/clone-hero/06-scoring.md:53-61); the
            hydra_replay schedule output (command removed) for Pitch Dark (testdata/input/
            test_pitch_dark_ratio), captured by the main session for the
            earlier G1; the commits that added this test and the two
            before it (e7de1c7c6, b5ff8909f, 60e6aa078).
1 Claim:    The note that brings the combo to the first step combo is the
            first that pays double, the second step's the first that pays
            triple, the third step's the first that pays four times, and
            no combo pays more than four times.
2 Owner:    to_multiplier works it out. The engine owns it: category_scores
            calls it for every note it scores (scoring.cpp:58), and
            multiplier_step calls it for category_scores (:47) and, through
            crosses_multiplier_step, for the multiplier squeeze
            (model.cpp:389). No file under src/app, src/ui or tools calls
            it.
3 Real chart: Engine, Pitch Dark, per-note multiplier in the schedule
            output, every note hit from the start: note 9 (chord 4, tick
            72240) x1; note 10 (chord 5, tick 72480) x2; note 19 (chord
            12, tick 74160) x2; note 20 (chord 13, tick 74400) x3; note 29
            (chord 18, tick 75840) x3; note 30 (chord 19, tick 76000) x4;
            note 31 (chord 20) x4. No Star Power pays these chords.
            Claim: x2 from the first step combo (10), x3 from the second
            (20), x4 from the third (30). They agree. The output was
            captured before 60e6aa078; that commit gave the values names
            and changed none, so to_multiplier returns what it did.
4 Direct:   Eight checks. The first reads "a combo of 0 pays the plain
            factor". Six read "at this step combo, or the one before it,
            this many steps have been passed". The last reads "the longest
            combo is still three steps up". With the comments covered, the
            names still say what each line checks.
5 Reason:   Holds. The step combos are game rule values read from Hydra
            by name, and the test checks what to_multiplier does with
            them. "- 1" and "+ 1" to "+ 3" are the test's working, on the
            line. The 1 is the plain factor, written once under a name
            that says so. numeric_limits<int>::max() is the test's own
            input, and its name says what it is. No page is cited; SC-05
            is cited only by the comment above the names in production.
6 Display:  Not a display test. Question 2's callers are all in src/core;
            nothing a person reads calls to_multiplier directly.
7 Failure:  A step that sits one combo early or late, or a missing top.
            Every chord near a step would be scored at the wrong
            multiplier, and a multiplier squeeze would be offered on the
            wrong chord. Still possible: to_multiplier is three
            hand-written comparisons. None of the three commits names a
            failure, so this one is named here (reasoned).
8 Deleted:  Each a change to to_multiplier; all reasoned. The earlier G1's
            step check failed with the second bug below planted and built,
            on a line that checked the same thing with a typed 10; this
            text has not been run red.
            (0) == plain:            a combo of 0 sent to its own branch
                                     that returns 0, as if no note had
                                     been hit.
            (kX2StartCombo - 1):     "combo < kX2StartCombo" typed as
                                     "combo < kX2StartCombo - 1".
            (kX2StartCombo):         "combo < kX2StartCombo" typed as
                                     "combo <= kX2StartCombo".
            (kX3StartCombo - 1):     the same off-by-one on the second step.
            (kX3StartCombo):         "<" typed as "<=" on the second step.
            (kX4StartCombo - 1):     the same off-by-one on the third step.
            (kX4StartCombo):         "<" typed as "<=" on the third step.
            (max) == plain + 3:      the body replaced by SC-05's formula,
                                     1 + combo / kX2StartCombo, without its
                                     cap. The six lines above all still
                                     pass on that.
            Each line can fail, and no other line catches its bug.
9 Stand-in: None. The risk is a wrong multiplier at a step, and each line
            asks for the multiplier at a step. It leans on no chart, file
            order, timing or other test. A failure prints the line, and
            the line names the step.
10 Same rule: No other test states where the steps sit. tests/test_model.cpp
            :617 tests multiplier_step, a different question: what a
            chord's first and last notes pay. tests/test_stars.cpp (lines
            47, 51, 61-63, 134 and 229-236), tests/test_replay.cpp (lines
            1672, 1718 and 1881) and tests/test_scoring.cpp:23 call
            to_multiplier for a value or search for a step, and do not
            state where the steps sit.
11 Real:    Yes. Pitch Dark reaches all three steps in its first 20
            chords. A combo as long as the last line's input cannot
            happen; the line says why it is used (no combo, however long).
Verdict:    Keep.
```

## The display test that comes with the Preview fix

This page was rewritten because of a display, the Preview's gauge, so it should hold a good display test. It cannot hold one today. A good display test checks the gauge against the engine's record, and the gauge disagrees with the record today (B1 and B4). A test that is right would fail, and a test that passes would be wrong.

Here is the test to write in the same change as the Preview fix. It takes every chart in `testdata/input` and skips none. At each chord it asks the engine's record what happens there: did Star Power pay this chord, is it the squeezed chord, does Star Power end or refill here. Then it requires the display to draw exactly that at that chord, and nothing of the kind at any other chord. It types no number but zero. A failure names the chart and the chord. Today it would fail on Pitch Dark, where the gauge refills one note before the squeezed snare, and on Blight, where Star Power is drawn running past the squeezed-out chord. When it is written and passes, it gets its own record here and becomes G2.

## What was removed from this page, and why

An earlier version held three more examples. One judged `refill_tick(1) == 13440` as only a naming fault; it is now B2. One called the squeeze-in and squeeze-out rules a single rule; they are now B1 and B5. A third, a 4000 BPM fixture offered as a rule "no page states", was dropped because its claim was not checked against the engine's record. A hand-worked scoring example was dropped as a good example for the same reason: its checks hold raw results and its rule sits in a comment. The six good examples of the version after that were dropped too: each broke a question (7285 is now B13). The version after that had no good example at all; G1 was written to fill that gap. Its first text typed the step values from a Clone Hero page, which the user's rulings on typed constants and cited non-code rule out, so G1 now holds the rewrite that reads them by name.
