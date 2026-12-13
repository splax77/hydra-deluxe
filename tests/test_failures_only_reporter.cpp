// Two test cases for checking hydra_tests' default reporter (the failures-only
// reporter in tests/test_main.cpp) by hand after a build. Every normal run
// skips both. Run them by name:
//
//     build-cpp\Release\hydra_tests.exe "-tc=reporter check*" --no-skip
//
// One passes and one fails on purpose, so that run fails. Its output should
// hold the failing case's note, its failed check with the logged context, and
// its name in the list at the end, and nothing from the passing case.
#include "doctest.h"

TEST_CASE("reporter check: passes, so its note stays hidden" * doctest::skip()) {
    MESSAGE("reporter check: the passing case's note, which a plain run hides");
    CHECK(1 + 1 == 2);
}

TEST_CASE("reporter check: fails on purpose, so its note shows" * doctest::skip()) {
    MESSAGE("reporter check: the failing case's note, which a plain run prints");
    INFO("reporter check: the context logged with the failed check");
    CHECK(1 + 1 == 3);
}
