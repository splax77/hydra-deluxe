// The disassembly of a method the Clone Hero pages quote equals the listing
// checked in under docs/clone-hero/code/, line for line. The input is the
// real GameAssembly.dll of build 6142 and that build's kept dump; a case
// whose input is not on this machine says so and fails.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <filesystem>
#include <string>

#include "core/winstr.h"
#include "disasm.h"

namespace fs = std::filesystem;
using namespace ch_facts;

namespace {

const std::string kDll6142 = R"(C:\Clone Hero\1.1 june\Clone Hero\GameAssembly.dll)";
const std::string kDumps6142 = R"(C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps\6142)";

void require_on_disk(const std::string& path) {
    INFO("not on this machine: " << path);
    REQUIRE(hydra::file_exists_utf8(path));
}

// The listing file's lines, and the RVA its name ends with.
std::vector<std::string> listing(const std::string& name, uint64_t* rva) {
    fs::path p = fs::path(HYDRA_SOURCE_DIR) / "docs" / "clone-hero" / "code" / "6142" / name;
    std::string stem = p.stem().u8string();
    *rva = parse_hex(stem.substr(stem.rfind('_') + 1));
    return split_lines(universal_newlines(read_file(p.u8string())));
}

}  // namespace

TEST_CASE("the listing of the add-points method equals add_points_20F5F70.asm") {
    require_on_disk(kDll6142);
    require_on_disk((fs::path(kDumps6142) / "script.json").u8string());
    uint64_t rva = 0;
    std::vector<std::string> want = listing("add_points_20F5F70.asm", &rva);
    Image image(kDll6142, kDumps6142);
    std::vector<std::string> got = image.lines(rva);
    REQUIRE(got.size() == want.size());
    for (size_t i = 0; i < want.size(); ++i) {
        INFO("line " << i + 1);
        CHECK(got[i] == want[i]);
    }
}

TEST_CASE("a listing starts on the method's first byte and stops at its padding") {
    // The dump's own method addresses are the independent measure: a method
    // the dump names lists from its address, stays inside it, and ends at the
    // int3 padding before the next named method.
    require_on_disk(kDll6142);
    require_on_disk((fs::path(kDumps6142) / "script.json").u8string());
    Image image(kDll6142, kDumps6142);
    uint64_t rva = 0x20DEEC0;  // the drum-lanes play method the drum-lanes audit read
    auto it = image.names().find(rva);
    REQUIRE(it != image.names().end());
    auto next = std::next(it);
    REQUIRE(next != image.names().end());
    std::vector<std::string> lines = image.lines(rva, next->first - rva);
    REQUIRE(!lines.empty());
    uint64_t previous = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        uint64_t addr = parse_hex(lines[i].substr(0, lines[i].find(':')));
        if (i == 0) CHECK(addr == rva);
        else CHECK(addr > previous);
        CHECK(addr < next->first);
        previous = addr;
    }
    std::string last = lines.back().substr(lines.back().find(':') + 2);
    CHECK(starts_with(last, "int3"));
}

TEST_CASE("a float prints as Python's repr prints it") {
    // The listings decode constants with Python's repr, so the C++ port
    // prints the shortest digits that read back, in Python's layout.
    CHECK(py_float_repr(1.0) == "1.0");
    CHECK(py_float_repr(0.5) == "0.5");
    CHECK(py_float_repr(1e-05) == "1e-05");
    CHECK(py_float_repr(1e16) == "1e+16");
    CHECK(py_float_repr(static_cast<double>(0.1f)) == "0.10000000149011612");
    CHECK(py_float_repr(-0.0) == "-0.0");
}
