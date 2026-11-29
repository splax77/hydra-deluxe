// hydra_fcvideo's text reader as a reader of numbers (tools/fcvideo/ocr.h).
// No program is started. The saved texts under testdata/fcvideo are what
// winocr.ps1 printed for real crops (that folder's README.md says how they
// were made), so the parser is tested on the reader's own output. Each layout
// folder found there is tested, so a new layout is tested by adding its
// folder. The script's failure lines are read out of winocr.ps1 itself.

#include "doctest.h"

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

#include "../tools/fcvideo/endscreen.h"
#include "../tools/fcvideo/ocr.h"
#include "source_tree.h"
#include "temp_util.h"
#include "testdata_dirs.h"

#include "core/strutil.h"
#include "core/winstr.h"

namespace {

namespace fs = std::filesystem;

constexpr const char* kSavedTextEnd = ".ocr.txt";

// One saved text of the corpus: what the crop's file name says it shows, and
// what winocr.ps1 printed for it.
struct SavedText {
    std::string file;  // layout/name, for messages
    std::string kind;  // score, disc or other: the name before its "_"
    std::string name_number;  // the digits after the "_"
    std::string output;
};

std::vector<SavedText> saved_texts() {
    std::vector<SavedText> out;
    const std::string root = corpus::testdata_root() + "/fcvideo";
    std::error_code ec;
    if (!fs::is_directory(hydra::os_path(root), ec)) return out;
    for (const fs::directory_entry& layout : fs::directory_iterator(hydra::os_path(root))) {
        if (!layout.is_directory()) continue;
        for (const fs::directory_entry& f : fs::directory_iterator(hydra::os_path(layout.path().u8string()))) {
            const std::string name = f.path().filename().u8string();
            const std::string_view end = kSavedTextEnd;
            if (!hydra::ends_with(name, end) || name.size() == end.size()) continue;
            const std::string stem = name.substr(0, name.size() - end.size());
            const size_t us = stem.find('_');
            if (us == std::string::npos) continue;
            SavedText t;
            t.file = layout.path().filename().u8string() + "/" + name;
            t.kind = stem.substr(0, us);
            t.name_number = stem.substr(us + 1);
            t.output = hydra::read_file_text(f.path().u8string());
            out.push_back(std::move(t));
        }
    }
    return out;
}

bool names_a_number(const SavedText& t) { return t.kind == "score" || t.kind == "disc"; }

// Every digit of `text`, in order, and nothing else.
std::string digits_of(const std::string& text) {
    std::string d;
    for (char c : text)
        if (c >= '0' && c <= '9') d += c;
    return d;
}

// Whether a letter sits between the first and the last digit of `text`.
bool letter_among_digits(const std::string& text) {
    const size_t first = text.find_first_of("0123456789");
    const size_t last = text.find_last_of("0123456789");
    if (first == std::string::npos) return false;
    for (size_t i = first; i < last; ++i)
        if (std::isalpha(static_cast<unsigned char>(text[i]))) return true;
    return false;
}

std::string script_text() {
    return hydra::read_file_text((sourcetree::root() / "tools/fcvideo/winocr.ps1").u8string());
}

// The failure codes winocr.ps1 prints, read from the script: every code it
// hands to Write-Failure.
std::vector<std::string> script_failure_codes() {
    const std::string script = script_text();
    const std::regex call(R"(Write-Failure\s+'([A-Z_]+)')");
    std::vector<std::string> codes;
    for (std::sregex_iterator it(script.begin(), script.end(), call), stop; it != stop; ++it)
        codes.push_back((*it)[1]);
    return codes;
}

// A many-pictures output holding `blocks`, each wrapped in the batch marks.
std::string batch_output(const std::vector<std::string>& blocks) {
    std::string out;
    for (const std::string& b : blocks) {
        out += std::string(fcvideo::kBeginPicture) + "\n" + b;
        if (!b.empty() && b.back() != '\n') out += "\n";
        out += std::string(fcvideo::kEndPicture) + "\n";
    }
    return out;
}

// The corpus reads that gave a number, each with its saved text.
std::vector<std::pair<SavedText, fcvideo::OcrRead>> reads_with_numbers() {
    std::vector<std::pair<SavedText, fcvideo::OcrRead>> out;
    for (const SavedText& t : saved_texts()) {
        fcvideo::OcrRead r = fcvideo::parse_ocr_read(t.output, 0);
        if (r.number) out.emplace_back(t, std::move(r));
    }
    return out;
}

}  // namespace

TEST_CASE("the corpus holds saved texts to test the parser on") {
    // Without this the cases below could pass by reading nothing.
    const std::vector<SavedText> texts = saved_texts();
    CHECK(!texts.empty());
    int numbered = 0;
    for (const SavedText& t : texts)
        if (names_a_number(t)) ++numbered;
    CHECK(numbered > 0);
}

TEST_CASE("a number read from a saved text is made of exactly the text's own digits") {
    // So the parser never turns a letter or a mark into a digit, and never
    // drops one. When the number differs from the crop's name, the reader
    // itself saw a wrong digit; one saved text cannot tell that from a right
    // one, and the guard is that two sizes must agree (agree_across_sizes).
    for (const SavedText& t : saved_texts()) {
        CAPTURE(t.file);
        const fcvideo::OcrRead r = fcvideo::parse_ocr_read(t.output, 0);
        if (!r.number) {
            CHECK(!r.unread_reason.empty());
            continue;
        }
        CHECK(std::to_string(*r.number) == digits_of(r.raw_text));
    }
}

TEST_CASE("a saved text whose digits are its crop's number reads as that number") {
    // This covers texts that hold the number plus other characters, such as a
    // separator read as a period or a space beside the separator.
    int met = 0;
    for (const SavedText& t : saved_texts()) {
        if (!names_a_number(t)) continue;
        CAPTURE(t.file);
        const fcvideo::OcrRead r = fcvideo::parse_ocr_read(t.output, 0);
        if (!r.text_read || digits_of(r.raw_text) != t.name_number || letter_among_digits(r.raw_text)) continue;
        ++met;
        REQUIRE(r.number.has_value());
        CHECK(std::to_string(*r.number) == t.name_number);
    }
    CHECK(met > 0);
}

TEST_CASE("the parser keeps the reader's whole text beside the number") {
    for (const SavedText& t : saved_texts()) {
        CAPTURE(t.file);
        const fcvideo::EndScreen e = fcvideo::parse_winocr_output("", t.output, 0);
        const fcvideo::OcrRead r = fcvideo::parse_ocr_read(t.output, 0);
        CHECK(r.text_read == e.read);
        CHECK(r.raw_text == e.text);
    }
}

TEST_CASE("a crop of something that is not a number reads as unread") {
    int others = 0;
    for (const SavedText& t : saved_texts()) {
        if (t.kind != "other") continue;
        ++others;
        CAPTURE(t.file);
        const fcvideo::OcrRead r = fcvideo::parse_ocr_read(t.output, 0);
        CHECK(!r.number.has_value());
        CHECK(!r.unread_reason.empty());
    }
    CHECK(others > 0);
}

TEST_CASE("each failure line winocr.ps1 prints gives unread with that line as the reason") {
    const std::vector<std::string> codes = script_failure_codes();
    REQUIRE(!codes.empty());
    for (const std::string& code : codes) {
        CAPTURE(code);
        {
            // One picture: the script exits non-zero.
            const fcvideo::OcrRead r = fcvideo::parse_ocr_read(code + "\n", 1);
            CHECK(!r.number.has_value());
            CHECK(r.unread_reason.find(code) != std::string::npos);
        }
        {
            // Many pictures: the failure sits inside each picture's block.
            const std::vector<fcvideo::OcrRead> reads =
                fcvideo::parse_ocr_batch(batch_output({code, code}), 0, {"a.png"}, {2, 4});
            REQUIRE(reads.size() == 2);
            for (const fcvideo::OcrRead& r : reads) {
                CHECK(!r.number.has_value());
                CHECK(r.unread_reason.find(code) != std::string::npos);
            }
            const fcvideo::OcrNumber n = fcvideo::agree_across_sizes("a.png", reads);
            CHECK(!n.number.has_value());
            CHECK(n.unread_reason.find(code) != std::string::npos);
        }
        {
            // Many pictures: the script stops before any block.
            const std::vector<fcvideo::OcrRead> reads = fcvideo::parse_ocr_batch(code + "\n", 1, {"a.png"}, {2, 4});
            REQUIRE(reads.size() == 2);
            for (const fcvideo::OcrRead& r : reads) {
                CHECK(!r.number.has_value());
                CHECK(r.unread_reason.find(code) != std::string::npos);
            }
        }
    }
}

TEST_CASE("the many-pictures marks are the ones winocr.ps1 prints") {
    const std::string script = script_text();
    CHECK(script.find("\"" + std::string(fcvideo::kBeginPicture) + "\"") != std::string::npos);
    CHECK(script.find("\"" + std::string(fcvideo::kEndPicture) + "\"") != std::string::npos);
}

TEST_CASE("a picture's number is believed only when two of its sizes agree") {
    const auto numbered = reads_with_numbers();
    REQUIRE(numbered.size() >= 2);
    const fcvideo::OcrRead& a = numbered[0].second;
    const fcvideo::OcrRead* b = nullptr;
    for (const auto& entry : numbered)
        if (*entry.second.number != *a.number) b = &entry.second;
    REQUIRE(b != nullptr);

    SUBCASE("one size alone is not believed") {
        const fcvideo::OcrNumber n = fcvideo::agree_across_sizes("p.png", {a});
        CHECK(!n.number.has_value());
        CHECK(!n.unread_reason.empty());
    }
    SUBCASE("two sizes that disagree are not believed") {
        const fcvideo::OcrNumber n = fcvideo::agree_across_sizes("p.png", {a, *b});
        CHECK(!n.number.has_value());
        CHECK(n.unread_reason.find(std::to_string(*a.number)) != std::string::npos);
        CHECK(n.unread_reason.find(std::to_string(*b->number)) != std::string::npos);
    }
    SUBCASE("two sizes that agree are believed, and a third that does not is outvoted") {
        const fcvideo::OcrNumber n = fcvideo::agree_across_sizes("p.png", {a, *b, a});
        REQUIRE(n.number.has_value());
        CHECK(*n.number == *a.number);
        CHECK(n.reads.size() == 3);
    }
    SUBCASE("two numbers that each have two sizes are not believed") {
        const fcvideo::OcrNumber n = fcvideo::agree_across_sizes("p.png", {a, *b, a, *b});
        CHECK(!n.number.has_value());
    }
}

TEST_CASE("a many-pictures output is matched to its pictures in order") {
    const auto numbered = reads_with_numbers();
    REQUIRE(numbered.size() >= 2);
    const SavedText& first = numbered[0].first;
    const SavedText* other = nullptr;
    for (const auto& entry : numbered)
        if (*entry.second.number != *numbered[0].second.number) other = &entry.first;
    REQUIRE(other != nullptr);
    const std::vector<std::string> images = {"one.png", "two.png"};
    const std::vector<double> scales = {2, 4};

    SUBCASE("every block present") {
        const std::vector<fcvideo::OcrRead> reads = fcvideo::parse_ocr_batch(
            batch_output({first.output, first.output, first.output, other->output}), 0, images, scales);
        REQUIRE(reads.size() == 4);
        CHECK(reads[0].image == "one.png");
        CHECK(reads[1].scale == 4);
        CHECK(reads[3].image == "two.png");
        const fcvideo::OcrNumber one = fcvideo::agree_across_sizes("one.png", {reads[0], reads[1]});
        REQUIRE(one.number.has_value());
        CHECK(*one.number == *numbered[0].second.number);
        const fcvideo::OcrNumber two = fcvideo::agree_across_sizes("two.png", {reads[2], reads[3]});
        CHECK(!two.number.has_value());
    }
    SUBCASE("the script stopped early: the reads it never printed are unread") {
        const std::vector<fcvideo::OcrRead> reads =
            fcvideo::parse_ocr_batch(batch_output({first.output}), 1, images, scales);
        REQUIRE(reads.size() == 4);
        CHECK(reads[0].number.has_value());
        for (size_t i = 1; i < reads.size(); ++i) {
            CHECK(!reads[i].number.has_value());
            CHECK(!reads[i].unread_reason.empty());
        }
    }
    SUBCASE("more blocks than were asked for: none is matched") {
        const std::vector<fcvideo::OcrRead> reads = fcvideo::parse_ocr_batch(
            batch_output({first.output, first.output, first.output, first.output, first.output}), 0, images, scales);
        REQUIRE(reads.size() == 4);
        for (const fcvideo::OcrRead& r : reads) CHECK(!r.number.has_value());
    }
}

TEST_CASE("a text reader that cannot run makes every picture unread, and starts nothing") {
    const testtemp::ScopedFile list("fcvideo_ocr_list", ".txt");
    const std::string missing_script = testtemp::temp_path("fcvideo_ocr_no_script", ".ps1");
    const std::vector<std::string> images = {"one.png", "two.png"};

    SUBCASE("the script is missing") {
        const fcvideo::OcrBatch b = fcvideo::read_numbers(missing_script, list, images, {2, 4});
        REQUIRE(b.numbers.size() == images.size());
        for (const fcvideo::OcrNumber& n : b.numbers) {
            CHECK(!n.number.has_value());
            CHECK(n.unread_reason.find(missing_script) != std::string::npos);
        }
    }
    SUBCASE("fewer sizes than must agree") {
        const fcvideo::OcrBatch b = fcvideo::read_numbers(missing_script, list, images, {4});
        REQUIRE(b.numbers.size() == images.size());
        for (const fcvideo::OcrNumber& n : b.numbers) CHECK(!n.number.has_value());
    }
    SUBCASE("one size asked for twice") {
        const fcvideo::OcrBatch b = fcvideo::read_numbers(missing_script, list, images, {4, 4});
        REQUIRE(b.numbers.size() == images.size());
        for (const fcvideo::OcrNumber& n : b.numbers) CHECK(!n.number.has_value());
    }
}
