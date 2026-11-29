#include "ocr.h"

#include "win_include.h"

#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <system_error>

#include "core/strutil.h"
#include "core/winstr.h"
#include "endscreen.h"

namespace fcvideo {

namespace {

// The marks a score's thousands separator comes back as from the text reader:
// both a comma and a period, in the saved texts of testdata/fcvideo. A mark
// not listed splits the digits into two runs, so it gives unread, never a
// different number.
constexpr std::string_view kSeparators = ",.";

// The most digits a number may have: as many as an int64 always holds.
constexpr int kMaxDigits = std::numeric_limits<int64_t>::digits10;

// The two head lines winocr.ps1 prints inside each many-pictures block, before
// the read itself. They name the picture and size for a person reading the
// output; the reads are matched to the request by order.
constexpr std::string_view kPictureLine = "Picture: ";
constexpr std::string_view kScaleLine = "Scale: ";

bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_separator(char c) { return kSeparators.find(c) != std::string_view::npos; }
bool is_blank(char c) { return c == ' ' || c == '\t'; }

// Whether the blanks starting at `i` lead straight to a separator mark. The
// reader can set a space beside the mark (a saved text in testdata/fcvideo
// reads "37 ,270"), so such a space is part of the separator; a space with no
// mark beside it still ends the run, so two numbers side by side never join.
bool separator_follows_blanks(std::string_view text, size_t i) {
    while (i < text.size() && is_blank(text[i])) ++i;
    return i < text.size() && is_separator(text[i]);
}

std::string trim_line_end(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

std::vector<std::string> split_lines(const std::string& output) {
    std::vector<std::string> lines;
    std::istringstream in(output);
    std::string line;
    while (std::getline(in, line)) lines.push_back(trim_line_end(line));
    return lines;
}

std::string join_words(const std::vector<std::string>& lines) {
    std::string said;
    for (const std::string& l : lines) {
        if (hydra::trim_view(l).empty()) continue;
        if (!said.empty()) said += " ";
        said += l;
    }
    return said;
}

// A scale as PowerShell reads a number: the shortest form that gives it back.
std::string scale_text(double scale) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof buf, scale);
    return std::string(buf, r.ptr);
}

// Windows PowerShell, which carries the Windows Runtime types winocr.ps1
// loads; PowerShell 7 does not.
std::wstring windows_powershell() {
    wchar_t sys[MAX_PATH];
    UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) throw std::runtime_error("could not find the Windows system folder");
    return std::wstring(sys, n) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
}

// A string inside a PowerShell single-quoted string: each quote doubled.
std::wstring ps_single_quoted(const std::wstring& s) {
    std::wstring out = L"'";
    for (wchar_t ch : s) {
        out += ch;
        if (ch == L'\'') out += L'\'';
    }
    return out + L"'";
}

OcrNumber unread_number(const std::string& image, const std::string& reason) {
    OcrNumber n;
    n.image = image;
    n.unread_reason = reason;
    return n;
}

}  // namespace

SpelledNumber spell_number(std::string_view text) {
    SpelledNumber out;
    if (hydra::trim_view(text).empty()) {
        out.unread_reason = "the text reader returned no text";
        return out;
    }
    std::string digits;
    bool in_run = false;
    bool run_ended = false;
    bool after_separator = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (is_digit(c)) {
            if (run_ended) {
                out.unread_reason = "two separate runs of digits in \"" + std::string(text) + "\"";
                return out;
            }
            in_run = true;
            after_separator = false;
            digits += c;
        } else if (in_run && is_separator(c)) {
            after_separator = true;
        } else if (in_run && is_blank(c) && (after_separator || separator_follows_blanks(text, i))) {
            continue;
        } else if (in_run) {
            in_run = false;
            run_ended = true;
        }
    }
    if (digits.empty()) {
        out.unread_reason = "no digit in \"" + std::string(text) + "\"";
        return out;
    }
    if (static_cast<int>(digits.size()) > kMaxDigits) {
        out.unread_reason = "more digits than a number here holds in \"" + std::string(text) + "\"";
        return out;
    }
    int64_t value = 0;
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (parsed.ec != std::errc()) {
        out.unread_reason = "the digits of \"" + std::string(text) + "\" do not make a number";
        return out;
    }
    out.number = value;
    return out;
}

OcrRead parse_ocr_read(const std::string& output, unsigned long exit_code) {
    OcrRead r;
    const EndScreen e = parse_winocr_output("", output, exit_code);
    if (!e.read) {
        // With exit code 0 the script's own failure line is the reason (a
        // many-pictures block that failed); parse_winocr_output's own reason
        // carries it already when the script exited non-zero.
        const std::string said = join_words(split_lines(output));
        r.unread_reason = exit_code != 0 || said.empty() ? e.unread_reason : "winocr.ps1 said: " + said;
        return r;
    }
    r.text_read = true;
    r.raw_text = e.text;
    SpelledNumber s = spell_number(e.text);
    r.number = s.number;
    r.unread_reason = std::move(s.unread_reason);
    return r;
}

std::vector<OcrRead> parse_ocr_batch(const std::string& output, unsigned long exit_code,
                                     const std::vector<std::string>& images, const std::vector<double>& scales) {
    const std::vector<std::string> lines = split_lines(output);
    std::vector<std::string> blocks;
    std::vector<std::string> outside;  // the script's words outside any finished block
    std::optional<std::vector<std::string>> open;
    for (const std::string& l : lines) {
        if (l == kBeginPicture) {
            if (open) outside.insert(outside.end(), open->begin(), open->end());
            open.emplace();
        } else if (l == kEndPicture && open) {
            std::string text;
            size_t head = 0;
            for (const std::string& b : *open) {
                if (head < 2 && (hydra::starts_with(b, kPictureLine) || hydra::starts_with(b, kScaleLine))) {
                    ++head;
                    continue;
                }
                head = 2;
                text += b;
                text += "\n";
            }
            blocks.push_back(std::move(text));
            open.reset();
        } else if (open) {
            open->push_back(l);
        } else {
            outside.push_back(l);
        }
    }
    if (open) outside.insert(outside.end(), open->begin(), open->end());

    const size_t wanted = images.size() * scales.size();
    std::vector<OcrRead> reads;
    reads.reserve(wanted);
    const std::string said = join_words(outside);
    for (size_t i = 0; i < wanted; ++i) {
        OcrRead r;
        if (blocks.size() > wanted) {
            r.unread_reason = "winocr.ps1 printed " + std::to_string(blocks.size()) + " reads for " +
                              std::to_string(wanted) + " asked for, so none can be matched to its picture";
        } else if (i < blocks.size()) {
            r = parse_ocr_read(blocks[i], 0);
        } else {
            r.unread_reason = "winocr.ps1 exited " + std::to_string(exit_code) + " before this read" +
                              (said.empty() ? "" : ": " + said);
        }
        r.image = images[i / scales.size()];
        r.scale = scales[i % scales.size()];
        reads.push_back(std::move(r));
    }
    return reads;
}

OcrNumber agree_across_sizes(const std::string& image, std::vector<OcrRead> reads) {
    OcrNumber out;
    out.image = image;
    std::map<int64_t, int> votes;
    for (const OcrRead& r : reads)
        if (r.number) ++votes[*r.number];
    std::vector<int64_t> believed;
    for (const auto& [number, count] : votes)
        if (count >= kSizesThatMustAgree) believed.push_back(number);
    if (believed.size() == 1) {
        out.number = believed.front();
    } else {
        std::string said;
        for (const OcrRead& r : reads) {
            if (!said.empty()) said += "; ";
            said += "x" + scale_text(r.scale) + ": " +
                    (r.number ? std::to_string(*r.number) : "unread (" + r.unread_reason + ")");
        }
        out.unread_reason = std::string(believed.empty() ? "no number was given by " : "two numbers were each given by ") +
                            std::to_string(kSizesThatMustAgree) + " sizes; " + (said.empty() ? "no size was read" : said);
    }
    out.reads = std::move(reads);
    return out;
}

std::wstring powershell_path_arg(const std::string& utf8_path) {
    const std::wstring shell = hydra::shell_path(hydra::win32_path(utf8_path));
    if (shell.empty()) return {};
    return ps_single_quoted(shell);
}

hydra::app::ProgramOutput run_winocr(const std::string& script, const std::wstring& params) {
    if (!hydra::file_exists_utf8(script)) throw std::runtime_error("winocr.ps1 not found: " + script);
    // PowerShell takes a path as the shell does, so a long one goes in its
    // short form (powershell_path_arg).
    const std::wstring script_arg = powershell_path_arg(script);
    if (script_arg.empty()) throw std::runtime_error("path too long for PowerShell: " + script);
    // The script prints through Write-Host; the output encoding is set to UTF-8
    // first so a line with a non-ASCII letter comes through whole.
    const std::wstring command =
        L"[Console]::OutputEncoding = [Text.Encoding]::UTF8; & " + script_arg + L" " + params + L"; exit $LASTEXITCODE";
    // The script's error text and its printed lines come back as one stream, so
    // a failing script's own words reach the reason.
    return hydra::app::run_program(
        windows_powershell(), {L"-NoProfile", L"-NonInteractive", L"-ExecutionPolicy", L"Bypass", L"-Command", command},
        true);
}

OcrBatch read_numbers(const std::string& script, const std::string& list_file,
                      const std::vector<std::string>& images, const std::vector<double>& scales) {
    const auto start = std::chrono::steady_clock::now();
    OcrBatch batch;
    auto finish = [&]() {
        batch.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        return batch;
    };
    auto all_unread = [&](const std::string& reason) {
        batch.numbers.clear();
        for (const std::string& image : images) batch.numbers.push_back(unread_number(image, reason));
        return finish();
    };

    if (images.empty()) return finish();
    if (static_cast<int>(scales.size()) < kSizesThatMustAgree)
        return all_unread("the text reader was asked for " + std::to_string(scales.size()) +
                          " sizes; a number is believed only when " + std::to_string(kSizesThatMustAgree) +
                          " agree");
    std::string scale_list;
    for (size_t i = 0; i < scales.size(); ++i) {
        if (!std::isfinite(scales[i]) || scales[i] <= 0)
            return all_unread("the text reader was asked for size x" + scale_text(scales[i]) +
                              "; a size must be a positive multiple");
        for (size_t j = 0; j < i; ++j)
            if (scales[j] == scales[i])
                return all_unread("the text reader was asked for size x" + scale_text(scales[i]) +
                                  " twice, so two reads of it would agree by repeating each other");
        if (!scale_list.empty()) scale_list += ",";
        scale_list += scale_text(scales[i]);
    }

    // A picture whose path PowerShell cannot take stays out of the list and is
    // unread on its own.
    std::vector<std::string> listed;
    std::string list_text;
    std::map<size_t, std::string> left_out;
    for (size_t i = 0; i < images.size(); ++i) {
        const std::wstring shell = hydra::shell_path(hydra::win32_path(images[i]));
        if (shell.empty()) {
            left_out[i] = "path too long for PowerShell: " + images[i];
            continue;
        }
        listed.push_back(images[i]);
        list_text += hydra::wide_to_utf8(shell) + "\n";
    }

    std::vector<OcrRead> reads;
    if (!listed.empty()) {
        std::FILE* f = hydra::fopen_utf8(list_file, L"wb");
        if (!f) return all_unread("could not write the text reader's list of pictures " + list_file);
        bool ok = std::fwrite(list_text.data(), 1, list_text.size(), f) == list_text.size();
        ok = std::fclose(f) == 0 && ok;
        if (!ok) return all_unread("could not write the text reader's list of pictures " + list_file);
        const std::wstring list_arg = powershell_path_arg(list_file);
        if (list_arg.empty()) return all_unread("path too long for PowerShell: " + list_file);
        hydra::app::ProgramOutput c;
        try {
            // scale_text writes only ASCII digits, signs and points, so each
            // byte widens as it is.
            c = run_winocr(script, L"-ListPath " + list_arg + L" -Scales " +
                                       std::wstring(scale_list.begin(), scale_list.end()));
        } catch (const std::exception& e) {
            return all_unread(std::string("the text reader could not start: ") + e.what());
        }
        reads = parse_ocr_batch(c.out, c.exit_code, listed, scales);
    }

    size_t next = 0;
    for (size_t i = 0; i < images.size(); ++i) {
        const auto out = left_out.find(i);
        if (out != left_out.end()) {
            batch.numbers.push_back(unread_number(images[i], out->second));
            continue;
        }
        std::vector<OcrRead> mine(reads.begin() + static_cast<std::ptrdiff_t>(next * scales.size()),
                                  reads.begin() + static_cast<std::ptrdiff_t>((next + 1) * scales.size()));
        ++next;
        batch.numbers.push_back(agree_across_sizes(images[i], std::move(mine)));
    }
    return finish();
}

}  // namespace fcvideo
