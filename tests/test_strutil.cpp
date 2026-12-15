// Tests for core/strutil, Hydra's small string helpers.

#include "doctest.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "core/little_endian.h"
#include "core/strutil.h"

using namespace hydra;

// core/little_endian.h is the one reader of a little-endian number from bytes.
TEST_CASE("little_endian: reads 16, 32 and 64 bits, low byte first, top bit set") {
    // Each read starts one byte in, past a 0xAA the reader must not touch.
    const uint8_t b16[] = {0xAA, 0x34, 0x92};
    const uint8_t b32[] = {0xAA, 0x78, 0x56, 0x34, 0x92};
    const uint8_t b64[] = {0xAA, 0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0xF1};
    CHECK(core::read_le_u16(b16 + 1) == 0x9234u);
    CHECK(core::read_le_u32(b32 + 1) == 0x92345678u);
    CHECK(core::read_le_u64(b64 + 1) == 0xF123456789ABCDEFull);
}

TEST_CASE("strutil: to_lower_ascii lowers A-Z and leaves every other byte") {
    CHECK(to_lower_ascii("Notes.MID") == "notes.mid");
    CHECK(to_lower_ascii("AbCdEF0123") == "abcdef0123");
    // UTF-8 bytes pass through untouched: "ÉTÉ" becomes "ÉtÉ".
    CHECK(to_lower_ascii("\xC3\x89T\xC3\x89") == "\xC3\x89t\xC3\x89");
    CHECK(to_lower_ascii("") == "");
}

TEST_CASE("strutil: trim strips ASCII whitespace from both ends only") {
    CHECK(trim("  key = value \r\n") == "key = value");
    CHECK(trim("\t\v\fx y\f\v\t") == "x y");
    CHECK(trim(" \t\r\n") == "");
    CHECK(trim("") == "");
    CHECK(trim("inner  space") == "inner  space");
}

TEST_CASE("strutil: trim_view trims like trim and points into the input") {
    for (const char* s : {"  key = value \r\n", "\t\v\fx y\f\v\t", " \t\r\n", "",
                          "inner  space", "x", " x "}) {
        CHECK(std::string(trim_view(s)) == trim(s));
    }
    // A view, not a copy: it lies inside the original text.
    const std::string text = "  [Song]\r\n";
    const std::string_view v = trim_view(text);
    CHECK(std::string(v) == "[Song]");
    CHECK(static_cast<const void*>(v.data()) == static_cast<const void*>(text.data() + 2));
    CHECK(trim_view("   ").empty());
}

// is_ascii_space owns the whitespace set; trim_view must strip exactly that
// set, no byte more and none fewer.
TEST_CASE("strutil: trim_view strips exactly the bytes is_ascii_space names") {
    // Where a non-empty view starts inside the text it was cut from.
    const auto offset = [](std::string_view v, const std::string& text) {
        return v.data() - text.data();
    };
    for (int i = 0; i < 256; ++i) {
        const char c = static_cast<char>(i);
        CAPTURE(i);
        const std::string one(1, c);
        const std::string_view v = trim_view(one);
        if (is_ascii_space(c)) {
            CHECK(v.empty());
        } else {
            REQUIRE(v.size() == 1);
            CHECK(static_cast<const void*>(v.data()) == static_cast<const void*>(one.data()));
        }
        // The same byte inside a word is never touched, and on both sides of
        // one it is stripped exactly when it is a space.
        const std::string inner = std::string("a") + c + "b";
        CHECK(std::string(trim_view(inner)) == inner);
        const std::string around = std::string(1, c) + "x" + c;
        CHECK(std::string(trim_view(around)) == (is_ascii_space(c) ? std::string("x") : around));
    }
    CHECK(trim_view("").empty());
    CHECK(trim_view(" \t\r\n\v\f \t").empty());

    const std::string front = " \t\vkey";
    CHECK(std::string(trim_view(front)) == "key");
    CHECK(offset(trim_view(front), front) == 3);

    const std::string back = "key\f\r\n";
    CHECK(std::string(trim_view(back)) == "key");
    CHECK(offset(trim_view(back), back) == 0);

    const std::string both = "\n  a = b \t";
    CHECK(std::string(trim_view(both)) == "a = b");
    CHECK(offset(trim_view(both), both) == 3);

    const std::string middle = "a \t\r\n\v\f b";
    CHECK(std::string(trim_view(middle)) == middle);
    CHECK(offset(trim_view(middle), middle) == 0);
}

TEST_CASE("strutil: ends_with is exact and ends_with_ci ignores ASCII case") {
    CHECK(ends_with("song.mid", ".mid"));
    CHECK(ends_with(".mid", ".mid"));
    CHECK_FALSE(ends_with("song.MID", ".mid"));
    CHECK_FALSE(ends_with("mid", ".mid"));
    CHECK(ends_with_ci("SONG.Mid", ".mid"));
    CHECK(ends_with_ci("track.OPUS", ".opus"));
    CHECK_FALSE(ends_with_ci("track.opus.bak", ".opus"));
    CHECK_FALSE(ends_with_ci("s", ".sng"));
    CHECK(ends_with_ci("x", ""));
}

TEST_CASE("strutil: the INI line splitter trims, cuts at #, splits at the first =") {
    const std::optional<IniPair> abc = split_ini_line("  a = b = c # x ");
    REQUIRE(abc.has_value());
    CHECK(abc->key == "a");
    CHECK(abc->value == "b = c");
    // The text after the first =, with any # kept, for a key whose value is
    // free text such as a folder path.
    CHECK(abc->whole_value == "b = c # x");
    CHECK_FALSE(split_ini_line("# only").has_value());
    CHECK_FALSE(split_ini_line("no equals").has_value());
    CHECK_FALSE(split_ini_line("   ").has_value());
    // A # before the = makes the whole line a comment.
    CHECK_FALSE(split_ini_line("#k=v").has_value());
    const std::optional<IniPair> empty = split_ini_line("k=");
    REQUIRE(empty.has_value());
    CHECK(empty->key == "k");
    CHECK(empty->value == "");
    // What is left of a line once the comment is cut: a reader that refuses
    // a "="-less line tells it from a blank or comment-only one by this.
    CHECK(std::string(ini_line_text("  no equals # x")) == "no equals");
    CHECK(std::string(ini_line_text("  # only")) == "");
}

TEST_CASE("strutil: parse_bool takes 0 and 1 only") {
    CHECK(parse_bool("1") == std::optional<bool>(true));
    CHECK(parse_bool("0") == std::optional<bool>(false));
    for (const char* text : {"true", "yes", "", " 1"}) {
        CAPTURE(text);
        CHECK_FALSE(parse_bool(text).has_value());
    }
}

TEST_CASE("strutil: starts_with is exact and starts_with_ci ignores ASCII case") {
    CHECK(starts_with("song.mid", "song"));
    CHECK_FALSE(starts_with("song", "song.mid"));
    CHECK_FALSE(starts_with("SONG.mid", "song"));
    // The library query's own field prefix.
    CHECK(starts_with_ci("ARTIST:x", "artist:"));
    CHECK_FALSE(starts_with_ci("art", "artist:"));
}

TEST_CASE("strutil: equals_ci matches a mixed-case pair and nothing of another length") {
    CHECK(equals_ci("Expert", "EXPERT"));
    CHECK_FALSE(equals_ci("Expert", "Expert "));
    CHECK(equals_ci("", ""));
}

TEST_CASE("strutil: is_ascii_space names the six whitespace bytes") {
    for (char c : {' ', '\t', '\r', '\n', '\v', '\f'}) {
        CAPTURE(static_cast<int>(c));
        CHECK(is_ascii_space(c));
    }
    CHECK_FALSE(is_ascii_space('a'));
    CHECK_FALSE(is_ascii_space('0'));
    CHECK_FALSE(is_ascii_space(static_cast<char>(0x80)));
    CHECK(lower_ascii('Q') == 'q');
    CHECK(lower_ascii(static_cast<char>(0xC3)) == static_cast<char>(0xC3));
}

TEST_CASE("strutil: relative_slash_path strips the root and its separator and flips backslashes") {
    CHECK(relative_slash_path("C:\\in\\a\\notes.mid", "C:\\in") == "a/notes.mid");
    // A root that already ends in a separator strips just itself.
    CHECK(relative_slash_path("C:\\in\\a\\notes.mid", "C:\\in\\") == "a/notes.mid");
    // A root that stops partway through a name is not the path's folder, so
    // the path comes back whole.
    CHECK(relative_slash_path("C:/input/x", "C:/in") == "C:/input/x");
    CHECK(relative_slash_path("C:\\in\\a", "") == "C:/in/a");
    // Only a longer path is stripped.
    CHECK(relative_slash_path("C:\\in", "C:\\in") == "C:/in");
}

TEST_CASE("hex_lower writes two lowercase digits per byte") {
    const uint8_t bytes[] = {0x00, 0x0a, 0xff, 0x7e};
    CHECK(hex_lower(bytes, sizeof(bytes)) == "000aff7e");
    CHECK(hex_lower(bytes, 0).empty());
}

TEST_CASE("strutil: append_name joins names with a comma and a space") {
    std::string line;
    append_name(line, "Charter A");
    CHECK(line == "Charter A");
    append_name(line, "Charter Z");
    CHECK(line == "Charter A, Charter Z");
    // An empty name leaves the line empty, so the next name starts it.
    std::string blank;
    append_name(blank, "");
    append_name(blank, "Charter B");
    CHECK(blank == "Charter B");
}
