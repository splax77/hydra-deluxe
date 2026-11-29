// Windows' own text recogniser as a reader of numbers (owner-map row T3, the
// tool's, read raw; rule R4 of docs/plans/2026-11-28-fcvideo-working.md).
// winocr.ps1 reads a picture; this file starts it, turns what it printed into
// a number or "unread, because", and believes a number only when the sizes it
// was read at agree. It says nothing about what the number means: which box
// it came from, and whether it is right, are the caller's.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "app/launch_program.h"

namespace fcvideo {

// The marks of winocr.ps1's many-pictures output, which wrap one read's
// block. winocr.ps1 prints them; this file is the one reader of them.
inline constexpr std::string_view kBeginPicture = "BEGIN_PICTURE";
inline constexpr std::string_view kEndPicture = "END_PICTURE";

// What the text reader made of one picture at one size. `raw_text` is the
// whole text as the reader returned it, kept even when it holds characters
// that are not part of the number. `number` is empty when the read gave none,
// and `unread_reason` then says why.
struct OcrRead {
    std::string image;  // the picture, UTF-8
    double scale = 1;   // the size it was read at, as a multiple of its own
    bool text_read = false;  // the reader returned a text block at all
    std::string raw_text;
    std::optional<int64_t> number;
    std::string unread_reason;
};

// The number spelled by `text`: its one run of digits and separators, with
// the separators left out. Characters outside the run are not part of the
// number. Empty, with the reason, when the text holds no digit, two separate
// runs of digits, or more digits than an int64 holds.
struct SpelledNumber {
    std::optional<int64_t> number;
    std::string unread_reason;
};
SpelledNumber spell_number(std::string_view text);

// One picture's read from what winocr.ps1 printed for it with -Path, and the
// script's exit code. A script that exited non-zero, printed its own failure
// line or printed no text block gives no number, with the script's own words
// as the reason. parse_winocr_output (endscreen.h) splits the printed layout.
OcrRead parse_ocr_read(const std::string& output, unsigned long exit_code);

// Every read of a -ListPath run, from what winocr.ps1 printed and its exit
// code. `images` and `scales` are what the run was asked for; the reads come
// back picture by picture, each picture at each scale in order, so the
// result always holds images.size() * scales.size() reads. A read the
// output holds no block for (the script stopped early) gives no number, with
// the exit code and the script's last words as the reason.
std::vector<OcrRead> parse_ocr_batch(const std::string& output, unsigned long exit_code,
                                     const std::vector<std::string>& images, const std::vector<double>& scales);

// How many of a picture's sizes must give the same number before it is
// believed: README line 327, "When two of the sizes it tries agree, the
// number it gives is used".
inline constexpr int kSizesThatMustAgree = 2;

// One picture's number after its sizes were compared. `reads` holds every
// size's read, so the raw texts stay with the answer.
struct OcrNumber {
    std::string image;
    std::optional<int64_t> number;
    std::string unread_reason;
    std::vector<OcrRead> reads;
};

// Believes the number that at least kSizesThatMustAgree of `reads` gave
// (rule R4). No number, with each size's answer in the reason, when no number
// has that many, or when two different numbers each have that many. `reads`
// are one picture's.
OcrNumber agree_across_sizes(const std::string& image, std::vector<OcrRead> reads);

// The form winocr.ps1 is given a path in: its short form (shell_path), in a
// PowerShell single-quoted string. Empty when the path is too long for one.
std::wstring powershell_path_arg(const std::string& utf8_path);

// Starts `script` (winocr.ps1) with Windows PowerShell, `params` being the
// PowerShell text after the script's name, and returns what it printed, its
// error merged in. Throws std::runtime_error when the script file is missing,
// its path is too long for PowerShell, or PowerShell cannot start.
hydra::app::ProgramOutput run_winocr(const std::string& script, const std::wstring& params);

// Reads each of `images` at each of `scales` in one start of `script`, and
// gives one OcrNumber per image, in order. `list_file` is where the list of
// pictures is written for the script; the caller picks a scratch path. It
// never throws for a failure of the reader: a script that cannot be started
// or a list that cannot be written makes every image unread with that reason.
// The time the whole run took goes in `seconds`.
struct OcrBatch {
    std::vector<OcrNumber> numbers;
    double seconds = 0;
};
OcrBatch read_numbers(const std::string& script, const std::string& list_file,
                      const std::vector<std::string>& images, const std::vector<double>& scales);

}  // namespace fcvideo
