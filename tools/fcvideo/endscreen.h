// Reading the game's end-of-song screen off one saved frame of the video
// (owner-map row V-O22, which the tool owns and reads raw). Windows' own text
// recogniser reads the frame through winocr.ps1, and every line it returns is
// written down as read, with where it sits. Nothing here says which line is
// the score, the version or a stat: that needs a rule about the screen's
// layout, and no owner row holds one yet.

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace fcvideo {

// One line the recogniser returned: its text, and the left edge and top of
// its first word in the frame's pixels. A position the script could not read
// is empty.
struct EndScreenLine {
    std::optional<double> x;
    std::optional<double> y;
    std::string text;
};

// What the end screen said. `read` is false when the recogniser gave nothing
// back, and `unread_reason` then carries the script's own words or the exit
// code; the other fields stay empty.
struct EndScreen {
    std::string image;  // the frame that was read, UTF-8
    bool read = false;
    std::string unread_reason;
    std::string ocr_engine;  // which language profile the recogniser used
    std::string text;        // the whole text, as the recogniser joined it
    std::vector<EndScreenLine> lines;
};

// Splits winocr.ps1's printed output into an EndScreen. `exit_code` is the
// script's. The layout parsed is the script's own (FullText:, ---LINES---,
// "[x,y] text"), so this is the one place that knows it.
EndScreen parse_winocr_output(const std::string& image, const std::string& output, unsigned long exit_code);

// winocr.ps1's printed output as lines, each without its line end. The one
// splitter of it; ocr.h's batch reader uses it too.
std::vector<std::string> split_output_lines(const std::string& output);

// The non-empty lines joined by single spaces: the script's own words, as a
// reason.
std::string join_output_words(const std::vector<std::string>& lines);

// Runs winocr.ps1 (`script`, beside the exe) on `image` with Windows
// PowerShell and parses what it printed. A script that cannot be started
// throws std::runtime_error naming the file; a script that starts and fails
// gives an EndScreen with read false.
EndScreen read_end_screen(const std::string& script, const std::string& image);

// The readings file's end-screen block: every field as read, and the word
// "unread" in place of any field that was not.
nlohmann::ordered_json end_screen_json(const EndScreen& e);

}  // namespace fcvideo
