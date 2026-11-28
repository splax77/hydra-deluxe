// hydra_gen_section_names, run as a real process on the repo's own section-name
// list, must write the checked-in src/parse/section_names_table.cpp byte for
// byte. A difference means the tool and the table have drifted apart: either
// the tool changed what it writes, or someone edited the table by hand.
#include "doctest.h"

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "core/winstr.h"
#include "hydra_mcp/win_process.h"
#include "source_tree.h"
#include "temp_util.h"

#ifndef HYDRA_GEN_SECTION_NAMES_EXE
#error "HYDRA_GEN_SECTION_NAMES_EXE must be defined (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;

namespace {

// git keeps the table with LF endings, and .gitattributes ("* text=auto") lets
// a checkout on Windows write CRLF instead. The checked-in bytes are git's, so
// the copy on disk is read back with each CRLF made LF again.
std::string as_git_stores_it(const std::string& on_disk) {
    std::string text;
    text.reserve(on_disk.size());
    for (std::size_t i = 0; i < on_disk.size(); ++i) {
        if (on_disk[i] == '\r' && i + 1 < on_disk.size() && on_disk[i + 1] == '\n') continue;
        text += on_disk[i];
    }
    return text;
}

// The first line where a and b differ, counted from 1, with both sides.
std::string first_difference(const std::string& a, const std::string& b) {
    std::size_t line = 1, start = 0;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
        if (a[i] != b[i]) break;
        if (a[i] == '\n') {
            ++line;
            start = i + 1;
        }
    }
    const auto line_of = [start](const std::string& s) {
        if (start >= s.size()) return std::string("(end of text)");
        return s.substr(start, s.find('\n', start) - start);
    };
    return "line " + std::to_string(line) + ": tool wrote \"" + line_of(a) +
           "\", the table has \"" + line_of(b) + "\"";
}

}  // namespace

TEST_CASE("gen_section_names: the tool writes the checked-in table from the real list") {
    const fs::path tsv = sourcetree::root() / "data" / "clone-hero-1.1.0.6142-section-names.tsv";
    const fs::path table = sourcetree::root() / "src" / "parse" / "section_names_table.cpp";
    const std::string scratch = testtemp::temp_path("gen_section_names", ".cpp");

    const hydra_mcp::Captured run = hydra_mcp::run_capture(
        {fs::u8path(HYDRA_GEN_SECTION_NAMES_EXE).wstring(), tsv.wstring(),
         fs::u8path(scratch).wstring()},
        60'000);
    REQUIRE_MESSAGE(run.started, "could not start " << HYDRA_GEN_SECTION_NAMES_EXE << ": "
                                                    << run.start_error);
    REQUIRE_FALSE(run.timed_out);
    INFO("stderr: " << run.err);
    REQUIRE(run.exit_code == 0);

    const std::string written = hydra::read_file_text(scratch);
    std::error_code ec;
    fs::remove(hydra::os_path(scratch), ec);

    // The tool writes LF alone, as git stores the table.
    CHECK(written.find('\r') == std::string::npos);

    const std::string expected = as_git_stores_it(hydra::read_file_text(hydra_mcp::path_utf8(table)));
    REQUIRE(!expected.empty());
    INFO(first_difference(written, expected));
    CHECK(written == expected);
}
