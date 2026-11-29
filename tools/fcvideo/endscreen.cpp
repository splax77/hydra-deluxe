#include "endscreen.h"

#include <sstream>
#include <string_view>
#include <stdexcept>

#include "core/strutil.h"
#include "core/winstr.h"
#include "ocr.h"  // run_winocr, powershell_path_arg

namespace fcvideo {

namespace {

std::string trim_line_end(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

}  // namespace

std::vector<std::string> split_output_lines(const std::string& output) {
    std::vector<std::string> lines;
    std::istringstream in(output);
    std::string line;
    while (std::getline(in, line)) lines.push_back(trim_line_end(line));
    return lines;
}

std::string join_output_words(const std::vector<std::string>& lines) {
    std::string said;
    for (const std::string& l : lines) {
        if (l.empty()) continue;
        if (!said.empty()) said += " ";
        said += l;
    }
    return said;
}

EndScreen parse_winocr_output(const std::string& image, const std::string& output, unsigned long exit_code) {
    EndScreen e;
    e.image = image;
    const std::vector<std::string> lines = split_output_lines(output);
    if (exit_code != 0) {
        const std::string said = join_output_words(lines);
        e.unread_reason = "winocr.ps1 exited " + std::to_string(exit_code) + (said.empty() ? "" : ": " + said);
        return e;
    }
    enum class Part { Head, Text, Lines } part = Part::Head;
    std::string text;
    for (const std::string& l : lines) {
        if (part == Part::Head) {
            constexpr std::string_view kEngineSource = "OCR engine source: ";
            if (hydra::starts_with(l, kEngineSource)) e.ocr_engine = l.substr(kEngineSource.size());
            else if (l == "FullText:") part = Part::Text;
        } else if (part == Part::Text) {
            if (l == "---LINES---") {
                part = Part::Lines;
                continue;
            }
            if (!text.empty()) text += "\n";
            text += l;
        } else {
            if (l.empty()) continue;
            EndScreenLine row;
            size_t close = l.find("] ");
            if (l.front() == '[' && close != std::string::npos) {
                std::string pos = l.substr(1, close - 1);
                size_t comma = pos.find(',');
                if (comma != std::string::npos) {
                    row.x = hydra::parse_finite_number(pos.substr(0, comma));
                    row.y = hydra::parse_finite_number(pos.substr(comma + 1));
                }
                row.text = l.substr(close + 2);
            } else {
                row.text = l;
            }
            e.lines.push_back(std::move(row));
        }
    }
    if (part != Part::Lines) {
        e.unread_reason = "winocr.ps1 printed no ---LINES--- block";
        e.ocr_engine.clear();
        return e;
    }
    e.text = text;
    e.read = true;
    return e;
}

EndScreen read_end_screen(const std::string& script, const std::string& image) {
    if (!hydra::file_exists_utf8(script)) throw std::runtime_error("winocr.ps1 not found: " + script);
    if (!hydra::file_exists_utf8(image)) throw std::runtime_error("end-screen frame not found: " + image);
    const std::wstring image_arg = powershell_path_arg(image);
    if (image_arg.empty()) throw std::runtime_error("path too long for PowerShell: " + image);
    const hydra::app::ProgramOutput c = run_winocr(script, L"-Path " + image_arg);
    return parse_winocr_output(image, c.out, c.exit_code);
}

nlohmann::ordered_json end_screen_json(const EndScreen& e) {
    using nlohmann::ordered_json;
    const ordered_json unread = "unread";
    ordered_json j;
    j["image"] = e.image;
    if (!e.read) {
        j["status"] = "unread";
        j["unread_reason"] = e.unread_reason;
        j["ocr_engine"] = unread;
        j["text"] = unread;
        j["lines"] = unread;
        return j;
    }
    j["status"] = "read";
    j["ocr_engine"] = e.ocr_engine.empty() ? unread : ordered_json(e.ocr_engine);
    j["text"] = e.text;
    ordered_json rows = ordered_json::array();
    for (const EndScreenLine& l : e.lines) {
        ordered_json r;
        r["x"] = l.x ? ordered_json(*l.x) : unread;
        r["y"] = l.y ? ordered_json(*l.y) : unread;
        r["text"] = l.text;
        rows.push_back(std::move(r));
    }
    j["lines"] = std::move(rows);
    return j;
}

}  // namespace fcvideo
