// Tests of the doc-picture shrink step (tools/doc_shots): the re-save core in
// png_shrink.h, called directly, and the hydra_doc_shrink exe, run as a child
// process on a scratch copy of the checked-in pictures in docs/images.
//
// Every input is a real repo file: the pictures in docs/images, and one
// testdata/input chart for a file that is not a PNG. The checked-in pictures
// are only ever read; every run works on copies in a temp folder.
//
// Pixels are compared through hydra_image's decoder (src/image/decode.h), a
// separate stb_image build from the one inside png_shrink.cpp, so a picture is
// judged by a reader the tool does not own.
#include "doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "image/decode.h"
#include "png_shrink.h"
#include "precheck/git_text.h"
#include "temp_util.h"

#ifndef HYDRA_DOC_SHRINK_EXE
#error "HYDRA_DOC_SHRINK_EXE must be defined (see CMakeLists.txt)"
#endif
#ifndef HYDRA_SOURCE_DIR
#error "HYDRA_SOURCE_DIR must be defined (see CMakeLists.txt)"
#endif
#ifndef HYDRA_INPUT_DIR
#error "HYDRA_INPUT_DIR must be defined (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;

namespace {

// The user's limits for doc pictures: 500 KB per file and 4 MB for the
// folder, lossless (D300 in docs/audit/2026-10-03-fix-decisions.md). The test
// states the user's requirement here; the tool's own copy is in
// tools/doc_shots/shrink_main.cpp.
constexpr std::uint64_t kUserFileLimit = 500 * 1024;
constexpr std::uint64_t kUserFolderLimit = 4 * 1024 * 1024;

std::string images_dir() { return std::string(HYDRA_SOURCE_DIR) + "/docs/images"; }

// The checked-in pictures, by file name, sorted. Every one of them is a
// picture the doc step takes (docs/agents/doc-screenshots.md).
std::vector<std::string> real_picture_names() {
    std::vector<std::string> names;
    for (const hydra::DirEntry& e : hydra::list_dir(images_dir())) {
        if (e.is_dir) continue;
        const std::string& name = e.name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".png") names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::uint8_t> bytes_of(const std::string& path) { return hydra::read_file_bytes(path); }

// A fresh scratch folder holding a copy of every checked-in picture under
// its own name. Returns the folder.
std::string fresh_copy(const std::string& tag) {
    const std::string dir = testtemp::temp_dir("doc_shrink_" + tag);
    testtemp::remove_dir(dir);
    fs::create_directories(hydra::os_path(dir));
    for (const std::string& name : real_picture_names()) {
        fs::copy_file(hydra::os_path(images_dir() + "/" + name), hydra::os_path(dir + "/" + name));
    }
    return dir;
}

// Every file in a folder, by name, with its bytes.
std::map<std::string, std::vector<std::uint8_t>> folder_bytes(const std::string& dir) {
    std::map<std::string, std::vector<std::uint8_t>> out;
    for (const hydra::DirEntry& e : hydra::list_dir(dir)) {
        if (!e.is_dir) out[e.name] = bytes_of(dir + "/" + e.name);
    }
    return out;
}

// One exe run: its exit code, its stdout lines and its stderr.
struct ShrinkRun {
    int code = -1;
    std::vector<std::string> lines;
    std::string err;
};

ShrinkRun run_shrink(std::vector<std::string> args) {
    args.insert(args.begin(), HYDRA_DOC_SHRINK_EXE);
    precheck::ChildProcess child(args);
    std::istringstream text(child.read_all());
    ShrinkRun run;
    for (std::string line; std::getline(text, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        run.lines.push_back(line);
    }
    run.code = child.wait(run.err);
    return run;
}

// The exe's `size:` line for one picture, or nothing.
std::optional<std::string> size_line(const ShrinkRun& run, const std::string& name) {
    for (const std::string& l : run.lines)
        if (l.rfind("size: " + name + " ", 0) == 0) return l;
    return std::nullopt;
}

std::optional<std::string> total_line(const ShrinkRun& run) {
    for (const std::string& l : run.lines)
        if (l.rfind("total: ", 0) == 0) return l;
    return std::nullopt;
}

// The pixels of a decoded picture's rows from `from_row` down.
std::vector<std::uint8_t> rows_from(const hydra::image::DecodedImage& img, int from_row) {
    const std::size_t pitch = static_cast<std::size_t>(img.width) * 4;
    const std::size_t skip = pitch * static_cast<std::size_t>(from_row);
    return std::vector<std::uint8_t>(img.rgba.begin() + static_cast<std::ptrdiff_t>(skip),
                                     img.rgba.end());
}

// The first chart in the corpus, sorted by path: a real file that is not a PNG.
std::string first_corpus_chart() {
    std::vector<fs::path> charts;
    for (const auto& e : fs::recursive_directory_iterator(hydra::os_path(HYDRA_INPUT_DIR)))
        if (e.is_regular_file() && e.path().filename() == "notes.chart") charts.push_back(e.path());
    REQUIRE_FALSE(charts.empty());
    std::sort(charts.begin(), charts.end());
    return hydra::wide_to_utf8(charts.front().wstring());
}

}  // namespace

TEST_CASE("doc_shrink: shrink_png keeps every pixel of every checked-in picture") {
    const std::vector<std::string> names = real_picture_names();
    REQUIRE_FALSE(names.empty());
    for (const std::string& name : names) {
        INFO(name);
        const std::vector<std::uint8_t> in = bytes_of(images_dir() + "/" + name);
        const hydra::image::DecodedImage before = hydra::image::decode_image(in);
        REQUIRE_FALSE(before.empty());

        const doc_shots::ShrinkResult r = doc_shots::shrink_png(in.data(), in.size(), std::nullopt);
        REQUIRE(r.ok());
        CHECK(r.width == before.width);
        CHECK(r.height == before.height);
        CHECK(r.source_height == before.height);

        const hydra::image::DecodedImage after = hydra::image::decode_image(r.png);
        REQUIRE_FALSE(after.empty());
        CHECK(after.width == before.width);
        CHECK(after.height == before.height);
        CHECK(after.rgba == before.rgba);
    }
}

TEST_CASE("doc_shrink: shrink_png keeps exactly the rows from the cut row down") {
    const std::string name = "main-screen.png";
    const std::vector<std::uint8_t> in = bytes_of(images_dir() + "/" + name);
    const hydra::image::DecodedImage before = hydra::image::decode_image(in);
    REQUIRE(before.height > 2);

    // The first row after the top, the middle and the last row: a cut keeps
    // that row and everything below it.
    for (const int row : {1, before.height / 2, before.height - 1}) {
        INFO("row " << row);
        const doc_shots::ShrinkResult r = doc_shots::shrink_png(in.data(), in.size(), row);
        REQUIRE(r.ok());
        CHECK(r.width == before.width);
        CHECK(r.height == before.height - row);
        CHECK(r.source_height == before.height);
        const hydra::image::DecodedImage after = hydra::image::decode_image(r.png);
        REQUIRE_FALSE(after.empty());
        CHECK(after.width == before.width);
        CHECK(after.height == before.height - row);
        CHECK(after.rgba == rows_from(before, row));
    }

    // A cut at row 0 keeps the whole picture.
    const doc_shots::ShrinkResult whole = doc_shots::shrink_png(in.data(), in.size(), 0);
    REQUIRE(whole.ok());
    CHECK(hydra::image::decode_image(whole.png).rgba == before.rgba);
}

TEST_CASE("doc_shrink: shrink_png refuses a cut row outside the picture") {
    const std::vector<std::uint8_t> in = bytes_of(images_dir() + "/main-screen.png");
    const hydra::image::DecodedImage before = hydra::image::decode_image(in);
    REQUIRE_FALSE(before.empty());
    for (const int row : {-1, before.height, before.height + 1}) {
        INFO("row " << row);
        const doc_shots::ShrinkResult r = doc_shots::shrink_png(in.data(), in.size(), row);
        CHECK(r.error == doc_shots::ShrinkError::crop_outside);
        CHECK(r.source_height == before.height);
        CHECK(r.png.empty());
    }
}

TEST_CASE("doc_shrink: shrink_png refuses a file that is not a PNG") {
    const std::vector<std::uint8_t> chart = bytes_of(first_corpus_chart());
    REQUIRE_FALSE(chart.empty());
    const doc_shots::ShrinkResult r = doc_shots::shrink_png(chart.data(), chart.size(), std::nullopt);
    CHECK(r.error == doc_shots::ShrinkError::not_a_png);
    CHECK(r.png.empty());

    const doc_shots::ShrinkResult none = doc_shots::shrink_png(nullptr, 0, std::nullopt);
    CHECK(none.error == doc_shots::ShrinkError::not_a_png);
}

TEST_CASE("doc_shrink: the exe re-saves the checked-in pictures in place, within the user's limits") {
    const std::string dir = fresh_copy("real");
    const std::vector<std::string> names = real_picture_names();
    std::map<std::string, hydra::image::DecodedImage> before;
    for (const std::string& name : names) before[name] = hydra::image::decode_image(bytes_of(dir + "/" + name));

    const ShrinkRun run = run_shrink({dir});
    INFO("stderr: " << run.err);
    CHECK(run.code == 0);

    std::uint64_t total = 0;
    for (const std::string& name : names) {
        INFO(name);
        const std::string path = dir + "/" + name;
        const std::uint64_t size = hydra::file_size_bytes(path);
        total += size;
        CHECK(size <= kUserFileLimit);
        const auto line = size_line(run, name);
        REQUIRE(line.has_value());
        CHECK(line->find("OVER") == std::string::npos);

        const hydra::image::DecodedImage after = hydra::image::decode_image(bytes_of(path));
        CHECK(after.width == before[name].width);
        CHECK(after.height == before[name].height);
        CHECK(after.rgba == before[name].rgba);
    }
    CHECK(total <= kUserFolderLimit);
    const auto tot = total_line(run);
    REQUIRE(tot.has_value());
    CHECK(tot->rfind("total: " + std::to_string(names.size()) + " files ", 0) == 0);
    CHECK(tot->find("OVER") == std::string::npos);

    testtemp::remove_dir(dir);
}

TEST_CASE("doc_shrink: the exe's --below keeps the rows from y down of that picture only") {
    const std::string dir = fresh_copy("below");
    const std::string name = "main-screen.png";
    const hydra::image::DecodedImage before = hydra::image::decode_image(bytes_of(dir + "/" + name));
    REQUIRE(before.height > 2);
    const int row = before.height / 3;

    std::map<std::string, hydra::image::DecodedImage> others;
    for (const std::string& n : real_picture_names())
        if (n != name) others[n] = hydra::image::decode_image(bytes_of(dir + "/" + n));

    const ShrinkRun run = run_shrink({dir, "--below", name + "=" + std::to_string(row)});
    INFO("stderr: " << run.err);
    CHECK(run.code == 0);

    const hydra::image::DecodedImage after = hydra::image::decode_image(bytes_of(dir + "/" + name));
    CHECK(after.width == before.width);
    CHECK(after.height == before.height - row);
    CHECK(after.rgba == rows_from(before, row));
    const auto line = size_line(run, name);
    REQUIRE(line.has_value());
    CHECK(line->find(" " + std::to_string(before.width) + "x" + std::to_string(before.height - row) + " ") !=
          std::string::npos);

    // The other pictures are not cut.
    for (const auto& [n, img] : others) {
        INFO(n);
        const hydra::image::DecodedImage now = hydra::image::decode_image(bytes_of(dir + "/" + n));
        CHECK(now.height == img.height);
        CHECK(now.rgba == img.rgba);
    }
    testtemp::remove_dir(dir);
}

TEST_CASE("doc_shrink: the exe fails a folder over the user's folder limit") {
    // Enough copies of the re-saved pictures to pass the folder limit, while
    // each file stays the size it was.
    const std::string dir = fresh_copy("folder_limit");
    const ShrinkRun first = run_shrink({dir});
    INFO("first stderr: " << first.err);
    REQUIRE(first.code == 0);

    std::uint64_t set_bytes = 0;
    const std::vector<std::string> names = real_picture_names();
    for (const std::string& name : names) set_bytes += hydra::file_size_bytes(dir + "/" + name);
    REQUIRE(set_bytes > 0);
    const std::uint64_t sets = kUserFolderLimit / set_bytes + 1;
    for (std::uint64_t k = 1; k < sets; ++k) {
        for (const std::string& name : names) {
            fs::copy_file(hydra::os_path(dir + "/" + name),
                          hydra::os_path(dir + "/copy" + std::to_string(k) + "-" + name));
        }
    }

    const ShrinkRun run = run_shrink({dir});
    INFO("stderr: " << run.err);
    CHECK(run.code == 1);
    const auto tot = total_line(run);
    REQUIRE(tot.has_value());
    CHECK(tot->rfind("total: " + std::to_string(names.size() * sets) + " files ", 0) == 0);
    CHECK(tot->find("OVER") != std::string::npos);
    for (const std::string& name : names) {
        INFO(name);
        const auto line = size_line(run, name);
        REQUIRE(line.has_value());
        CHECK(line->find("OVER") == std::string::npos);
    }
    testtemp::remove_dir(dir);
}

TEST_CASE("doc_shrink: the exe fails a bad input and writes nothing") {
    const std::string dir = fresh_copy("bad_input");
    const hydra::image::DecodedImage main_screen =
        hydra::image::decode_image(bytes_of(dir + "/main-screen.png"));
    REQUIRE_FALSE(main_screen.empty());
    const auto untouched = folder_bytes(dir);

    struct Case {
        const char* what;
        std::vector<std::string> args;
        int code;
    };
    const std::vector<Case> cases = {
        {"--below with no row", {dir, "--below", "main-screen.png"}, 1},
        {"--below with a row that is not digits", {dir, "--below", "main-screen.png=ten"}, 1},
        {"--below with no file", {dir, "--below", "=5"}, 1},
        {"--below naming a file that is not there", {dir, "--below", "nothere.png=5"}, 1},
        {"--below naming one file twice", {dir, "--below", "main-screen.png=5", "--below", "main-screen.png=6"}, 1},
        {"--below past the last row",
         {dir, "--below", "main-screen.png=" + std::to_string(main_screen.height)}, 1},
        {"--below with nothing after it", {dir, "--below"}, 2},
        {"an option the tool does not have", {dir, "--quality=9"}, 2},
        {"two folders", {dir, dir}, 2},
        {"no folder", {}, 2},
    };
    for (const Case& c : cases) {
        INFO(c.what);
        const ShrinkRun run = run_shrink(c.args);
        CHECK(run.code == c.code);
        CHECK_FALSE(run.err.empty());
        CHECK_FALSE(total_line(run).has_value());
        CHECK(folder_bytes(dir) == untouched);
    }
    testtemp::remove_dir(dir);
}

TEST_CASE("doc_shrink: the exe fails when one picture is not a PNG, and writes none of them") {
    const std::string dir = fresh_copy("not_png");
    fs::copy_file(hydra::os_path(first_corpus_chart()), hydra::os_path(dir + "/notes.png"));
    const auto untouched = folder_bytes(dir);

    const ShrinkRun run = run_shrink({dir});
    CHECK(run.code == 1);
    CHECK(run.err.find("notes.png") != std::string::npos);
    CHECK_FALSE(total_line(run).has_value());
    CHECK(folder_bytes(dir) == untouched);
    testtemp::remove_dir(dir);
}

TEST_CASE("doc_shrink: the exe fails a folder with no PNG in it, and one that is missing") {
    const std::string empty = testtemp::temp_dir("doc_shrink_empty");
    testtemp::remove_dir(empty);
    fs::create_directories(hydra::os_path(empty));
    // A real file that is not a picture, so the folder is not bare.
    fs::copy_file(hydra::os_path(first_corpus_chart()), hydra::os_path(empty + "/notes.chart"));

    const ShrinkRun run = run_shrink({empty});
    CHECK(run.code == 1);
    CHECK_FALSE(run.err.empty());
    CHECK_FALSE(total_line(run).has_value());

    const std::string missing = empty + "/not_made";
    const ShrinkRun gone = run_shrink({missing});
    CHECK(gone.code == 1);
    CHECK_FALSE(total_line(gone).has_value());
    testtemp::remove_dir(empty);
}
