// The merge-test picker's GUI lines (tools/precheck/test_pick.h, GuiPick) on
// fixture repos: a key in one GUI test function, a key in a helper, a range
// no GUI test names, and the three cases that run every test of a runner.
// The fixtures are text the real picker reads; they need not compile.
#include "doctest.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"
#include "precheck/git_text.h"
#include "precheck/range.h"
#include "precheck/test_pick.h"
#include "precheck_fixture.h"
#include "temp_util.h"

namespace fs = std::filesystem;
using namespace precheck;
using namespace precheck_fixture;

namespace {

// A fixture repo whose main branch holds `base`; pick() commits the tip on
// top and picks for that one commit.
struct GuiRepo {
    std::string dir;
    GuiRepo(const std::string& name, const std::map<std::string, std::string>& base)
        : dir(testtemp::temp_dir(name)) {
        testtemp::remove_dir(dir);
        fs::create_directories(hydra::os_path(dir));
        fixture_git(dir, {"init", "-q", "-b", "main"});
        commit_texts(dir, base, "base");
    }
    ~GuiRepo() { testtemp::remove_dir(dir); }

    TestPick pick(const std::map<std::string, std::string>& tip) const {
        commit_texts(dir, tip, "tip");
        Repo repo(dir);
        return pick_tests(repo, resolve_range(repo, "HEAD", false, ""), {});
    }
};

// The label of the runner whose tests sit in `folder`.
std::string label_of(const std::string& folder) {
    for (const GuiRunner& r : kGuiRunners)
        if (folder == r.folder) return r.label;
    FAIL("no GUI runner for " << folder);
    return "";
}

const std::string kUi = "tests/ui/";
const std::string kPb = "tests/pb_ui/";

GuiPick gui_of(const TestPick& p, const std::string& folder) {
    const std::string label = label_of(folder);
    for (const GuiPick& g : p.gui)
        if (g.label == label) return g;
    FAIL("no GUI pick for " << label);
    return {};
}

std::vector<std::string> gui_names(const GuiPick& g) {
    std::vector<std::string> out;
    for (const GuiTest& t : g.tests) out.push_back(t.name);
    return out;
}

std::vector<std::string> gui_reasons(const GuiPick& g, const std::string& name) {
    for (const GuiTest& t : g.tests)
        if (t.name == name) return t.reasons;
    return {};
}

// The line pick_lines prints for the runner of `folder`.
std::string runner_line(const TestPick& p, const std::string& folder) {
    const std::string start = label_of(folder) + ":";
    for (const std::string& l : pick_lines(p))
        if (hydra::starts_with(l, start)) return l;
    return "";
}

// Checks the runner of `folder` runs every test: the pick says why, names
// no test of its own, and its line is --all, never a narrower list.
void check_all(const TestPick& p, const std::string& folder) {
    const GuiPick g = gui_of(p, folder);
    CHECK_FALSE(g.all.empty());
    CHECK(g.tests.empty());
    CHECK(runner_line(p, folder) == label_of(folder) + ": --all");
}

// Checks the runner of `folder` runs nothing.
void check_none(const TestPick& p, const std::string& folder) {
    const GuiPick g = gui_of(p, folder);
    CHECK(g.all.empty());
    CHECK(g.tests.empty());
    CHECK(runner_line(p, folder) == label_of(folder) + ": (none)");
}

const std::string kPanelH =
    "void draw_panel();\n"
    "void draw_other();\n"
    "void draw_alone();\n";
const std::string kPanelCpp =
    "#include \"ui/panel.h\"\n"
    "void draw_panel() { int x = 1; }\n"
    "void draw_other() { int y = 1; }\n"
    "void draw_alone() { int z = 1; }\n"
    "void render_alone() { draw_alone(); }\n";

// Hydra's runner: test "one" names draw_panel itself; "two" and "four"
// reach draw_other through the helper open_panel, "four" through a second
// helper; "three" names nothing.
const std::string kUiTests =
    "#include \"ui/panel.h\"\n"
    "void open_panel(int ctx);\n"
    "namespace {\n"
    "void open_twice(int ctx) { open_panel(ctx); }\n"
    "void test_one(int ctx) { draw_panel(); }\n"
    "void test_two(int ctx) { open_panel(ctx); }\n"
    "void test_three(int ctx) { int q = 3; }\n"
    "void test_four(int ctx) { open_twice(ctx); }\n"
    "}\n"
    "void register_a() {\n"
    "    static const Entry kTests[] = {\n"
    "        {\"one\", test_one},\n"
    "        {\"two\", test_two},\n"
    "        {\"three\", test_three},\n"
    "        {\"four\", test_four},\n"
    "    };\n"
    "}\n";
const std::string kUiHarness =
    "#include \"ui/panel.h\"\n"
    "void open_panel(int ctx) { draw_other(); }\n";

// The Path Builder's runner: "pb-one" names draw_panel, "pb-two" nothing.
const std::string kPbTests =
    "#include \"ui/panel.h\"\n"
    "void test_pb_one(int h) { draw_panel(); }\n"
    "void test_pb_two(int h) { int r = 2; }\n"
    "void register_pb(int h) {\n"
    "    uitest::register_test(h, \"pb-one\", test_pb_one);\n"
    "    uitest::register_test(h, \"pb-two\", test_pb_two);\n"
    "}\n";

const std::string kCmake =
    "add_library(hydra_uitest_engine STATIC\n"
    "    tests/ui/uitest_engine.cpp\n"
    ")\n";

std::map<std::string, std::string> gui_base() {
    return {{"CMakeLists.txt", kCmake},
            {"src/ui/panel.h", kPanelH},
            {"src/ui/panel.cpp", kPanelCpp},
            {"tests/ui/uitest_engine.cpp", "void register_test(int e, const char* name, void (*fn)(int)) {}\n"},
            {"tests/ui/uitest_harness.cpp", kUiHarness},
            {"tests/ui/uitest_a.cpp", kUiTests},
            {"tests/pb_ui/pbtest_harness.h", "struct Harness {};\n"},
            {"tests/pb_ui/pbtest_a.cpp", kPbTests}};
}

// src/ui/panel.cpp with the body of `fn` changed.
std::string panel_changing(const std::string& fn) {
    const std::string head = "void " + fn + "() { int ";
    std::string tip = kPanelCpp;
    const size_t at = tip.find(head);
    REQUIRE(at != std::string::npos);
    const size_t one = tip.find("= 1;", at);
    tip.replace(one, 4, "= 2;");
    return tip;
}

}  // namespace

TEST_CASE("precheck pick gui: a key in one GUI test function picks that test and no other") {
    GuiRepo fx("precheck_pick_gui_one", gui_base());
    const TestPick p = fx.pick({{"src/ui/panel.cpp", panel_changing("draw_panel")}});
    REQUIRE_FALSE(p.whole_suite);
    REQUIRE(p.gui.size() == 2);

    const GuiPick ui = gui_of(p, kUi);
    CHECK(ui.all.empty());
    CHECK(gui_names(ui) == std::vector<std::string>{"one"});
    CHECK(gui_reasons(ui, "one") == std::vector<std::string>{"draw_panel"});
    CHECK(runner_line(p, kUi) == label_of(kUi) + ": --test one");

    const GuiPick pb = gui_of(p, kPb);
    CHECK(pb.all.empty());
    CHECK(gui_names(pb) == std::vector<std::string>{"pb-one"});
    CHECK(runner_line(p, kPb) == label_of(kPb) + ": --test pb-one");

    // Each picked test has its own why line, naming the key.
    const std::vector<std::string> lines = pick_lines(p);
    const std::string why = "why: " + label_of(kUi) + " one  draw_panel";
    CHECK(std::find(lines.begin(), lines.end(), why) != lines.end());
    // The tests line's why line stays last.
    CHECK(lines.back() == "why: no changed code names a test");
}

TEST_CASE("precheck pick gui: a key in a helper picks every test that reaches the helper") {
    GuiRepo fx("precheck_pick_gui_helper", gui_base());
    const TestPick p = fx.pick({{"src/ui/panel.cpp", panel_changing("draw_other")}});
    REQUIRE_FALSE(p.whole_suite);

    // "two" calls open_panel; "four" calls open_twice, which calls it.
    const GuiPick ui = gui_of(p, kUi);
    CHECK(ui.all.empty());
    CHECK(gui_names(ui) == std::vector<std::string>{"four", "two"});
    CHECK(gui_reasons(ui, "two") == std::vector<std::string>{"draw_other via open_panel"});
    CHECK(gui_reasons(ui, "four") == std::vector<std::string>{"draw_other via open_panel"});
    CHECK(runner_line(p, kUi) == label_of(kUi) + ": --test four --test two");
    check_none(p, kPb);
}

TEST_CASE("precheck pick gui: a screen function no GUI test names, nor its callers, picks no GUI test") {
    GuiRepo fx("precheck_pick_gui_none", gui_base());
    const TestPick p = fx.pick({{"src/ui/panel.cpp", panel_changing("draw_alone")}});
    REQUIRE_FALSE(p.whole_suite);
    // The caller walk found render_alone, and no GUI test names it either.
    bool caller = false;
    for (const CallerKey& k : p.callers) caller = caller || k.key == "render_alone";
    CHECK(caller);
    check_none(p, kUi);
    check_none(p, kPb);
}

TEST_CASE("precheck pick gui: the whole hydra_tests suite running runs every GUI test") {
    GuiRepo fx("precheck_pick_gui_shared", gui_base());
    const TestPick p = fx.pick({{"CMakeLists.txt", kCmake + "# one more line\n"}});
    REQUIRE(p.whole_suite);
    check_all(p, kUi);
    check_all(p, kPb);
}

TEST_CASE("precheck pick gui: a runner's own file runs every test of that runner only") {
    SUBCASE("a file in Hydra's runner folder that registers no test") {
        GuiRepo fx("precheck_pick_gui_own_ui", gui_base());
        const TestPick p = fx.pick({{"tests/ui/uitest_harness.cpp", kUiHarness + "int more;\n"}});
        REQUIRE_FALSE(p.whole_suite);
        check_all(p, kUi);
        check_none(p, kPb);
    }
    SUBCASE("a file in the Path Builder runner's folder that registers no test") {
        GuiRepo fx("precheck_pick_gui_own_pb", gui_base());
        const TestPick p = fx.pick({{"tests/pb_ui/pbtest_harness.h", "struct Harness { int more; };\n"}});
        REQUIRE_FALSE(p.whole_suite);
        check_all(p, kPb);
        check_none(p, kUi);
    }
    SUBCASE("a file of the engine library both runners link") {
        GuiRepo fx("precheck_pick_gui_own_engine", gui_base());
        const TestPick p = fx.pick(
            {{"tests/ui/uitest_engine.cpp", "void register_test(int e, const char* name, void (*fn)(int)) { e = 1; }\n"}});
        REQUIRE_FALSE(p.whole_suite);
        check_all(p, kUi);
        check_all(p, kPb);
    }
}

TEST_CASE("precheck pick gui: what the picker cannot read runs every test of that runner") {
    SUBCASE("a registration whose name is no string") {
        std::map<std::string, std::string> base = gui_base();
        base["tests/pb_ui/pbtest_b.cpp"] =
            "void test_b(int h) { int s = 1; }\n"
            "void register_b(int h) { uitest::register_test(h, kName, test_b); }\n";
        GuiRepo fx("precheck_pick_gui_unread", base);
        const TestPick p = fx.pick({{"src/ui/panel.cpp", panel_changing("draw_panel")}});
        REQUIRE_FALSE(p.whole_suite);
        check_all(p, kPb);
        CHECK(gui_names(gui_of(p, kUi)) == std::vector<std::string>{"one"});
    }
    SUBCASE("a key named outside every function") {
        std::map<std::string, std::string> base = gui_base();
        base["tests/ui/uitest_c.cpp"] =
            "#include \"ui/panel.h\"\n"
            "using ::draw_panel;\n"
            "void test_c(int ctx) { int s = 1; }\n"
            "void register_c() { static const Entry k[] = {{\"c-one\", test_c}}; }\n";
        GuiRepo fx("precheck_pick_gui_unplaced", base);
        const TestPick p = fx.pick({{"src/ui/panel.cpp", panel_changing("draw_panel")}});
        REQUIRE_FALSE(p.whole_suite);
        check_all(p, kUi);
        CHECK(gui_names(gui_of(p, kPb)) == std::vector<std::string>{"pb-one"});
    }
}

TEST_CASE("precheck pick gui: no engine library list to read runs every test of both runners") {
    std::map<std::string, std::string> base = gui_base();
    base["CMakeLists.txt"] = "# no GUI engine library here\n";
    GuiRepo fx("precheck_pick_gui_no_engine", base);
    const TestPick p = fx.pick({{"src/ui/panel.cpp", panel_changing("draw_panel")}});
    REQUIRE_FALSE(p.whole_suite);
    check_all(p, kUi);
    check_all(p, kPb);
}

TEST_CASE("precheck pick gui: a changed GUI test file picks the tests whose functions it changes") {
    SUBCASE("a line inside one test's function") {
        GuiRepo fx("precheck_pick_gui_changed_fn", gui_base());
        std::string tip = kUiTests;
        tip.replace(tip.find("int q = 3;"), 10, "int q = 4;");
        const TestPick p = fx.pick({{"tests/ui/uitest_a.cpp", tip}});
        REQUIRE_FALSE(p.whole_suite);
        CHECK(gui_names(gui_of(p, kUi)) == std::vector<std::string>{"three"});
        check_none(p, kPb);
    }
    SUBCASE("a changed helper picks the tests that reach it") {
        GuiRepo fx("precheck_pick_gui_changed_helper", gui_base());
        std::string tip = kUiTests;
        tip.replace(tip.find("{ open_panel(ctx); }"), 20, "{ open_panel(ctx); open_panel(ctx); }");
        const TestPick p = fx.pick({{"tests/ui/uitest_a.cpp", tip}});
        CHECK(gui_names(gui_of(p, kUi)) == std::vector<std::string>{"four"});
    }
    SUBCASE("a line outside every function picks every test the file registers") {
        // A using line declares no name, so it sits in no function. (A
        // changed #include line would not do: changed_names reads it as part
        // of the declaration below it.)
        GuiRepo fx("precheck_pick_gui_changed_top", gui_base());
        const std::string tip = hydra::replace_all(kUiTests, "void open_panel(int ctx);\n",
                                                   "using ::draw_other;\nvoid open_panel(int ctx);\n");
        const TestPick p = fx.pick({{"tests/ui/uitest_a.cpp", tip}});
        CHECK(gui_of(p, kUi).all.empty());
        CHECK(gui_names(gui_of(p, kUi)) == std::vector<std::string>{"four", "one", "three", "two"});
    }
}
