// The facts table ch_facts writes from each kept dump equals the checked-in
// table for that build, byte for byte. The inputs are the real dumps under
// hydra-data, the real game DLLs and this checkout's pages; a case whose
// input is not on this machine says so and fails, so a missing dump is never
// a pass.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <filesystem>
#include <string>

#include "core/winstr.h"
#include "tests/test_support.h"
#include "table.h"

namespace fs = std::filesystem;
using namespace ch_facts;
using ch_facts_tests::require_on_disk;

namespace {

// The kept dumps, one folder per build number, and the installed copies of
// each build's game DLL.
const std::string kDumpsRoot = R"(C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps)";
const std::string kDll6142 = R"(C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll)";
const std::string kDll4045 = R"(C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll)";

std::string source_repo() { return HYDRA_SOURCE_DIR; }
std::string pages() { return (fs::path(source_repo()) / "docs" / "clone-hero").u8string(); }
std::string checked_in(const std::string& build) {
    return (fs::path(pages()) / "code" / ("facts-" + build + ".tsv")).u8string();
}


TableResult table_for(const std::string& dump, const std::optional<std::string>& version, const std::string& dll) {
    require_on_disk(dump);
    require_on_disk(dll);
    TableInputs in;
    in.dump_path = dump;
    in.version = version;
    in.pages_dir = pages();
    in.dll_path = dll;
    in.repo = source_repo();
    in.kit_facts_path = (fs::path(source_repo()) / "tools" / "ch_host" / "kit_facts.json").u8string();
    return build_table(in);
}

void check_equal(const TableResult& r, const std::string& build) {
    // INFO lasts only to the end of its scope, so the errors are joined here
    // and logged in the scope of the CHECK that reports them.
    std::string errors;
    for (const std::string& e : r.errors) errors += e + "\n";
    INFO(errors);
    CHECK(r.errors.empty());
    std::string want = universal_newlines(read_file(checked_in(build)));
    std::string diff = line_diff(want, r.text, checked_in(build), "ch_facts");
    INFO(diff);
    CHECK(r.text == want);
}

}  // namespace

TEST_CASE("the 6142 table from the kept dump.cs equals facts-6142.tsv") {
    // The version is the one the checked-in table's header carries; build
    // 6142's dump.cs does not hold its own.
    std::string dump = (fs::path(kDumpsRoot) / "6142" / "dump.cs").u8string();
    check_equal(table_for(dump, std::string("1.1.0.6142-final"), kDll6142), "6142");
}

TEST_CASE("the 4045 table from the kept facts.json equals facts-4045.tsv") {
    // A Mono build has no dump.cs; its facts.json carries its own version.
    std::string dump = (fs::path(kDumpsRoot) / "4045" / "facts.json").u8string();
    check_equal(table_for(dump, std::nullopt, kDll4045), "4045");
}

TEST_CASE("a version string's build number is its fourth dotted number") {
    CHECK(build_number("1.1.0.6142-final") == "6142");
    CHECK(build_number("v1.0.0.4045-master") == "4045");
    CHECK_THROWS_AS(build_number("1.1.0"), FactsError);
}
