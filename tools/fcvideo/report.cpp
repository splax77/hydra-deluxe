#include "report.h"

#include <cstdio>
#include <stdexcept>
#include <vector>

#include "core/winstr.h"

namespace fcvideo {

namespace {

using nlohmann::ordered_json;

// One value as text, exactly as the JSON holds it: a string without its
// quotes, anything else as the JSON writes it.
std::string as_text(const ordered_json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_null()) return "null";
    return v.dump();
}

// A cell of a Markdown table: its value with any '|' escaped and line breaks
// turned into <br>, so one value stays in one cell.
std::string cell(const std::string& s) {
    std::string out;
    for (char ch : s) {
        if (ch == '|') out += "\\|";
        else if (ch == '\n') out += "<br>";
        else if (ch != '\r') out += ch;
    }
    return out;
}

bool is_list_of_objects(const ordered_json& v) {
    if (!v.is_array() || v.empty()) return false;
    for (const ordered_json& e : v)
        if (!e.is_object()) return false;
    return true;
}

void render_table(std::string& out, const ordered_json& rows) {
    std::vector<std::string> cols;
    for (const ordered_json& row : rows)
        for (auto it = row.begin(); it != row.end(); ++it) {
            bool seen = false;
            for (const std::string& c : cols) seen = seen || c == it.key();
            if (!seen) cols.push_back(it.key());
        }
    out += "|";
    for (const std::string& c : cols) out += " " + cell(c) + " |";
    out += "\n|";
    for (size_t i = 0; i < cols.size(); ++i) out += "---|";
    out += "\n";
    for (const ordered_json& row : rows) {
        out += "|";
        for (const std::string& c : cols) {
            auto it = row.find(c);
            out += " " + (it == row.end() ? std::string() : cell(as_text(*it))) + " |";
        }
        out += "\n";
    }
    out += "\n";
}

void render_object(std::string& out, const ordered_json& obj, int depth) {
    // Plain values first, as lines; then the sections and tables, each under
    // its key's heading. Within each group the JSON's own order is kept.
    bool wrote_line = false;
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        const ordered_json& v = it.value();
        if (v.is_object() || is_list_of_objects(v)) continue;
        if (v.is_array()) {
            std::string joined;
            for (const ordered_json& e : v) {
                if (!joined.empty()) joined += ", ";
                joined += e.is_array() || e.is_object() ? e.dump() : as_text(e);
            }
            out += "- " + it.key() + ": " + joined + "\n";
        } else {
            out += "- " + it.key() + ": " + as_text(v) + "\n";
        }
        wrote_line = true;
    }
    if (wrote_line) out += "\n";
    const std::string hashes(static_cast<size_t>(depth < 6 ? depth : 6), '#');
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        const ordered_json& v = it.value();
        if (v.is_object()) {
            out += hashes + " " + it.key() + "\n\n";
            render_object(out, v, depth + 1);
        } else if (is_list_of_objects(v)) {
            out += hashes + " " + it.key() + "\n\n";
            render_table(out, v);
        }
    }
}

}  // namespace

std::string render_report(const std::string& title, const ordered_json& check) {
    std::string out = "# " + title + "\n\n";
    if (check.is_object()) {
        render_object(out, check, 2);
    } else if (is_list_of_objects(check)) {
        render_table(out, check);
    } else {
        out += as_text(check) + "\n";
    }
    return out;
}

void write_report(const std::string& json_path, const std::string& md_path, const std::string& title) {
    std::string text;
    try {
        text = hydra::read_file_text(json_path);
    } catch (const std::exception& e) {
        throw std::runtime_error("could not read " + json_path + ": " + e.what());
    }
    ordered_json check = ordered_json::parse(text, nullptr, false);
    if (check.is_discarded()) throw std::runtime_error("not valid JSON: " + json_path);
    std::string md = render_report(title, check);
    std::FILE* f = hydra::fopen_utf8(md_path, L"wb");
    if (!f) throw std::runtime_error("could not write " + md_path);
    bool ok = std::fwrite(md.data(), 1, md.size(), f) == md.size();
    ok = std::fclose(f) == 0 && ok;
    if (!ok) throw std::runtime_error("could not write " + md_path);
}

}  // namespace fcvideo
