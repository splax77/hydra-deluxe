"""Tests for py_mutate.py, run on the real tools/ folder and the real hooks folder.

    py -I -m unittest discover -s tools/mutate -p test_py_mutate.py

Every check is a property the rewrite must hold on real files; no snippet,
fixture or count is typed here.
"""

import ast
import json
import keyword
import os
import shutil
import sys
import tempfile
import token
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import find  # noqa: E402
import py_mutate as pm  # noqa: E402

TOOLS = os.path.dirname(HERE)
GATES = os.path.expanduser("~/.claude/gates")
FOLDERS = [TOOLS] + ([GATES] if os.path.isdir(GATES) else [])


def _py_mtimes(folder):
    out = {}
    for root, dirs, names in os.walk(folder):
        dirs[:] = [d for d in dirs if d != "__pycache__"]
        for n in names:
            if n.endswith(".py"):
                p = os.path.join(root, n)
                out[p] = os.stat(p).st_mtime_ns
    return out


class KindsComeFromFind(unittest.TestCase):
    def test_every_find_token_has_an_ast_class_and_a_python_spelling(self):
        # A new kind or token in find.py's KINDS fails here until py_mutate
        # says where Python holds it and how Python spells it.
        # Newer Pythons list `!` as a token only for f-string conversions.
        python_text = (set(keyword.kwlist) | set(token.EXACT_TOKEN_TYPES) | {""}) - {"!"}
        self.assertEqual(set(pm.AST_TOKEN), set(find.KINDS))
        for kind, row in find.KINDS.items():
            self.assertEqual(sorted(pm.AST_TOKEN[kind].values()), sorted(row["swap"]), kind)
            for was, now in row["swap"].items():
                with self.subTest(kind=kind, token=was):
                    self.assertIn(pm.spell(was), python_text)
                    self.assertIn(pm.spell(now), python_text)


class RewriteOnRealFolders(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="py_mutate_test_")
        cls.before = {f: _py_mtimes(f) for f in FOLDERS}
        cls.runs = {}
        for i, folder in enumerate(FOLDERS):
            copy = os.path.join(cls.tmp, "copy%d" % i)
            cls.runs[folder] = (copy,) + pm.copy_and_rewrite(folder, copy)
        cls.after = {f: _py_mtimes(f) for f in FOLDERS}

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_some_bugs_are_planted(self):
        for folder, (_, mutants, _) in self.runs.items():
            self.assertTrue(mutants, folder)

    def test_off_side_gives_back_the_original_ast(self):
        for folder, (copy, mutants, skipped) in self.runs.items():
            unparsed = {s["file"] for s in skipped if s["reason"] in pm.FILE_SKIP_REASONS.values()}
            for root, dirs, names in os.walk(copy):
                for n in names:
                    if not n.endswith(".py"):
                        continue
                    rel = os.path.relpath(os.path.join(root, n), copy).replace("\\", "/")
                    if rel in unparsed:
                        continue
                    with self.subTest(file=rel):
                        original = pm._read(os.path.join(folder, rel))
                        rewritten = pm._read(os.path.join(root, n))
                        self.assertTrue(pm.same_ast(pm.unwrap(rewritten), ast.parse(original)))

    def test_on_side_is_exactly_the_one_edit(self):
        for folder, (copy, mutants, _) in self.runs.items():
            texts = {}
            for m in mutants:
                if m["file"] not in texts:
                    texts[m["file"]] = (pm._read(os.path.join(folder, m["file"])),
                                        pm._read(os.path.join(copy, m["file"])))
                original, rewritten = texts[m["file"]]
                with self.subTest(file=m["file"], number=m["number"]):
                    swap = find.KINDS[m["kind"]]["swap"]
                    spelled = {pm.spell(t): pm.spell(r) for t, r in swap.items()}
                    self.assertIn(m["was"], spelled)
                    self.assertEqual(spelled[m["was"]], m["now"])
                    self.assertEqual(original[m["at"]:m["at"] + len(m["was"])], m["was"])
                    self.assertTrue(m["lo"] <= m["at"] and m["at"] + len(m["was"]) <= m["hi"])
                    one_edit = original[:m["at"]] + m["now"] + original[m["at"] + len(m["was"]):]
                    self.assertTrue(pm.same_ast(pm.unwrap(rewritten, on=m["number"]), ast.parse(one_edit)))
                    self.assertFalse(pm.same_ast(ast.parse(one_edit), ast.parse(original)))

    def test_skips_carry_a_reason_from_the_tables(self):
        reasons = set(pm.SKIP_REASONS.values()) | set(pm.FILE_SKIP_REASONS.values())
        for _, (_, _, skipped) in self.runs.items():
            for s in skipped:
                self.assertIn(s["reason"], reasons)

    def test_numbers_are_unique_and_the_same_on_a_second_rewrite(self):
        for folder, (_, mutants, skipped) in self.runs.items():
            numbers = [m["number"] for m in mutants]
            self.assertEqual(numbers, list(range(1, len(numbers) + 1)))
            again = pm.copy_and_rewrite(folder, os.path.join(self.tmp, "again%d" % FOLDERS.index(folder)))
            self.assertEqual(json.dumps(again[0]), json.dumps(mutants))
            self.assertEqual(json.dumps(again[1]), json.dumps(skipped))

    def test_real_folders_are_never_written(self):
        self.assertEqual(self.before, self.after)
        for folder in FOLDERS:
            self.assertEqual(self.before[folder], _py_mtimes(folder))
        with self.assertRaises(SystemExit):
            pm.copy_and_rewrite(TOOLS, os.path.join(TOOLS, "mutate", "never_here"))
        self.assertFalse(os.path.exists(os.path.join(TOOLS, "mutate", "never_here")))


def _first_test_with_target(folder):
    """The first test file in name order whose target module sits beside it.

    Chosen by name order so nobody picks it (the plan's LS5 rule).
    """
    for n in sorted(os.listdir(folder)):
        if pm.is_test_file(n) and n.endswith(".py"):
            target = n[len("test_"):] if n.startswith("test_") else None
            if target and os.path.isfile(os.path.join(folder, target)):
                return n, target
    return None


class MappingAndOneBugOnARealModule(unittest.TestCase):
    def test_map_then_the_first_reached_bug(self):
        pick = _first_test_with_target(TOOLS)
        if pick is None:
            self.skipTest("no test file in tools/ has its target beside it")
        test_file, target = pick
        tmp = tempfile.mkdtemp(prefix="py_mutate_run_")
        self.addCleanup(shutil.rmtree, tmp, True)
        copy = os.path.join(tmp, "copy")
        mutants, _ = pm.copy_and_rewrite(TOOLS, copy, [target])
        lines, _, timed_out, _ = pm.run_child(copy, os.path.join(tmp, "map.jsonl"), 0, [test_file[:-3]])
        self.assertFalse(timed_out)
        tests, reach, edge, red = pm.build_map(lines)
        self.assertTrue(tests)
        numbers = {m["number"] for m in mutants}
        reached = set().union(*reach.values(), *edge.values())
        self.assertTrue(reached, "the target's own test file reached none of its switches")
        self.assertLessEqual(reached, numbers)
        os.makedirs(os.path.join(tmp, "bugs"))
        n = min(reached)
        load = next(x["seconds"] for x in lines if x["test"] == "before any test")
        bug = pm.run_bug(tmp, copy, n, tests, reach, edge, red, load)
        self.assertEqual(bug["number"], n)
        self.assertEqual(bug["modules"], [test_file[:-3]])
        with open(os.path.join(tmp, "bugs", "%d.jsonl" % n), encoding="utf-8") as f:
            ran = [json.loads(x) for x in f]
        statuses = {x["test"]: x["status"] for x in ran if "status" in x}
        self.assertEqual(set(statuses), {x["test"] for x in tests})
        for c in bug["caught_by"]:
            self.assertIn(statuses[c["test"]], ("failed", "error"))
            self.assertIn(n, reach[c["test"]] | set().union(*edge.values()))
        self.assertEqual(bug["red_not_reaching"], [])


# A real module whose test imports it through the package root (`from
# tools.ch_probe.experiments import watch_window`), and whose
# `if __name__ == "__main__"` guard, flipped, runs main() as the module loads.
PACKAGE_ROOT_MODULE = "ch_probe/experiments/watch_window.py"
PACKAGE_ROOT_TESTS = "ch_probe.tests.test_watch_window"


@unittest.skipUnless(os.path.isfile(os.path.join(TOOLS, PACKAGE_ROOT_MODULE)), "no " + PACKAGE_ROOT_MODULE)
class WholeRunOnATestThatImportsThroughToolsDot(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="py_mutate_pkg_")
        cls.run_dir = os.path.join(cls.tmp, "run")
        with open(os.devnull, "w") as quiet:
            old, sys.stdout = sys.stdout, quiet
            try:
                cls.code = pm.main(["--target", TOOLS, "--out", cls.run_dir, "--mutate", PACKAGE_ROOT_MODULE,
                                    "--tests", PACKAGE_ROOT_TESTS])
            finally:
                sys.stdout = old
        with open(os.path.join(cls.run_dir, "map.jsonl"), encoding="utf-8") as f:
            cls.tests, cls.reach, cls.edge, cls.red = pm.build_map([json.loads(x) for x in f if x.strip()])
        with open(os.path.join(cls.run_dir, "mutants.json"), encoding="utf-8") as f:
            cls.mutants = json.load(f)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_the_tests_load_and_pass_with_no_bug(self):
        self.assertTrue(self.tests)
        self.assertEqual({x["module"] for x in self.tests}, {PACKAGE_ROOT_TESTS})
        self.assertEqual(self.red, [])

    def test_the_copy_sits_under_the_targets_own_name(self):
        copy = pm.copy_dir_for(self.run_dir, TOOLS)
        self.assertEqual(os.path.basename(copy), os.path.basename(TOOLS))
        self.assertTrue(os.path.isfile(os.path.join(copy, PACKAGE_ROOT_MODULE)))

    def test_a_bug_that_kills_the_load_is_a_result_and_the_run_finishes(self):
        self.assertEqual(self.code, 0)
        self.assertTrue(os.path.isfile(os.path.join(self.run_dir, "summary.txt")))
        source = pm._read(os.path.join(TOOLS, PACKAGE_ROOT_MODULE)).splitlines()
        guard = [m for m in self.mutants if "__main__" in source[m["line"] - 1] and m["was"] == "=="]
        self.assertEqual(len(guard), 1)
        with open(os.path.join(self.run_dir, "bugs.json"), encoding="utf-8") as f:
            bugs = {b["number"]: b for b in json.load(f)}
        bug = bugs[guard[0]["number"]]
        # bug_result's own verdict for a run with no result file.
        owner = pm._runner.bug_result(bug["number"], pm.bug_map(self.tests, self.reach, self.edge, self.red),
                                      bug["modules"], None, bug["exit_code"], 0.0, False)
        self.assertEqual((bug["state"], bug["why"]), (owner["state"], owner["why"]))
        self.assertEqual(bug["state"], "incomplete")
        self.assertNotEqual(bug["exit_code"], 0)
        self.assertEqual(bug["caught_by"], [])
        with open(os.path.join(self.run_dir, "summary.txt"), encoding="utf-8") as f:
            line = [x for x in f if x.startswith("  #%d " % bug["number"])]
        self.assertEqual(len(line), 1)
        self.assertIn("incomplete, not counted", line[0])


def _quiet_main(argv):
    with open(os.devnull, "w") as quiet:
        old, sys.stdout = sys.stdout, quiet
        try:
            return pm.main(argv)
        finally:
            sys.stdout = old


def _links_left(run_dir):
    home = os.path.join(run_dir, "copy")
    return [n for n in os.listdir(home) if pm._is_dir_link(os.path.join(home, n))]


# A target whose test finds files beside the target from its own __file__,
# reads them, and tries to write through them.
SIBLING_TEST = '''
import os, unittest
import mod
HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "..", "data")
with open(os.path.join(DATA, "in.txt"), encoding="utf-8") as f:
    LOADED = f.read()

class Siblings(unittest.TestCase):
    def test_reads_the_sibling_folder(self):
        self.assertEqual(LOADED, "real data")
        self.assertTrue(mod.big(2))

    def test_a_write_through_the_sibling_folder_is_refused(self):
        with self.assertRaises(PermissionError):
            with open(os.path.join(DATA, "out.txt"), "w") as f:
                f.write("x")
        with self.assertRaises(PermissionError):
            os.remove(os.path.join(DATA, "in.txt"))
        with self.assertRaises(PermissionError):
            with open(os.path.join(os.path.realpath(DATA), "out.txt"), "w") as f:
                f.write("x")

    def test_a_sibling_file_is_a_copy(self):
        top = os.path.join(HERE, "..", "top.txt")
        with open(top, encoding="utf-8") as f:
            self.assertEqual(f.read(), "real top")
        with open(top, "w", encoding="utf-8") as f:
            f.write("changed in the run")
'''


class SiblingsOfTheTargetAreReachableReadOnly(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="py_mutate_sib_")
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.repo = os.path.join(self.tmp, "repo")
        os.makedirs(os.path.join(self.repo, "tools"))
        os.makedirs(os.path.join(self.repo, "data"))
        pm._write(os.path.join(self.repo, "data", "in.txt"), "real data")
        pm._write(os.path.join(self.repo, "top.txt"), "real top")
        pm._write(os.path.join(self.repo, "tools", "mod.py"), "def big(x):\n    return x > 1\n")
        pm._write(os.path.join(self.repo, "tools", "test_mod.py"), SIBLING_TEST)
        self.run_dir = os.path.join(self.tmp, "run")

    def test_a_test_reading_testdata_beside_the_target_loads_and_passes(self):
        code = _quiet_main(["--target", os.path.join(self.repo, "tools"), "--out", self.run_dir,
                            "--tests", "test_mod"])
        self.assertEqual(code, 0)
        with open(os.path.join(self.run_dir, "map.jsonl"), encoding="utf-8") as f:
            tests, reach, _, red = pm.build_map([json.loads(x) for x in f if x.strip()])
        self.assertEqual(len(tests), 3)
        self.assertEqual(red, [])
        self.assertTrue(set().union(*reach.values()), "the test reached none of mod.py's switches")
        self.assertEqual(sorted(os.listdir(os.path.join(self.repo, "data"))), ["in.txt"])
        self.assertEqual(pm._read(os.path.join(self.repo, "data", "in.txt")), "real data")
        self.assertEqual(pm._read(os.path.join(self.repo, "top.txt")), "real top")
        self.assertEqual(_links_left(self.run_dir), [])

    def test_a_dead_mapping_run_names_its_last_error_and_leaves_no_link(self):
        pm._write(os.path.join(self.repo, "tools", "test_boom.py"),
                  "raise RuntimeError('planted load failure')\n")
        with self.assertRaises(SystemExit) as caught:
            _quiet_main(["--target", os.path.join(self.repo, "tools"), "--out", self.run_dir,
                         "--tests", "test_boom"])
        self.assertIn("RuntimeError: planted load failure", str(caught.exception))
        self.assertEqual(_links_left(self.run_dir), [])


# A real test module that reads testdata/ch_runs from its own __file__ as it loads.
TESTDATA_MODULE = "ch_mcp/compare_scorestats.py"
TESTDATA_TESTS = "ch_mcp.tests.test_compare_scorestats"


@unittest.skipUnless(os.path.isfile(os.path.join(TOOLS, TESTDATA_MODULE)), "no " + TESTDATA_MODULE)
class RealTestThatReadsTestdata(unittest.TestCase):
    def test_its_mapping_run_loads_and_passes_with_no_bug(self):
        tmp = tempfile.mkdtemp(prefix="py_mutate_td_")
        self.addCleanup(shutil.rmtree, tmp, True)
        run_dir = os.path.join(tmp, "run")
        code = _quiet_main(["--target", TOOLS, "--out", run_dir, "--mutate", TESTDATA_MODULE,
                            "--tests", TESTDATA_TESTS, "--map-only"])
        self.assertEqual(code, 0)
        with open(os.path.join(run_dir, "map.jsonl"), encoding="utf-8") as f:
            tests, _, _, red = pm.build_map([json.loads(x) for x in f if x.strip()])
        self.assertTrue(tests)
        self.assertEqual(red, [])
        self.assertEqual(_links_left(run_dir), [])


def _absolute_path_imports(folder):
    """Test files that put a literal absolute path on sys.path or load a module from one."""
    found = []
    for root, dirs, names in os.walk(folder):
        dirs[:] = [d for d in dirs if d != "__pycache__"]
        for n in sorted(names):
            if not (n.endswith(".py") and pm.is_test_file(n)):
                continue
            path = os.path.join(root, n)
            try:
                tree = ast.parse(pm._read(path))
            except (SyntaxError, UnicodeDecodeError):
                continue
            for node in ast.walk(tree):
                if not isinstance(node, ast.Call):
                    continue
                f = node.func
                name = f.attr if isinstance(f, ast.Attribute) else getattr(f, "id", "")
                if name not in ("insert", "append", "spec_from_file_location"):
                    continue
                if any(isinstance(a, ast.Constant) and isinstance(a.value, str) and os.path.isabs(a.value)
                       for a in node.args):
                    found.append(os.path.relpath(path, folder))
                    break
    return found


class AbsolutePathImportsReachNoBug(unittest.TestCase):
    def test_a_test_that_imports_the_real_folder_reaches_no_bug(self):
        for folder in FOLDERS:
            cases = _absolute_path_imports(folder)
            if not cases:
                continue
            rel = cases[0]
            tmp = tempfile.mkdtemp(prefix="py_mutate_abs_")
            self.addCleanup(shutil.rmtree, tmp, True)
            copy = os.path.join(tmp, "copy")
            pm.copy_and_rewrite(folder, copy)
            module = rel[:-3].replace("\\", ".").replace("/", ".")
            lines, _, _, _ = pm.run_child(copy, os.path.join(tmp, "map.jsonl"), 0, [module])
            tests, reach, _, _ = pm.build_map(lines)
            for t in tests:
                self.assertEqual(reach[t["test"]], set(), t["test"])
            return
        self.skipTest("none found: no test file in %s puts a literal absolute path on sys.path"
                      % " or ".join(FOLDERS))


if __name__ == "__main__":
    unittest.main()
