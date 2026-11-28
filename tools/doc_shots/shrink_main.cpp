// Re-saves the doc pictures smaller, with no loss, and holds them to the size
// limits.
//
// Usage: hydra_doc_shrink <images folder> [--below <file>=<y> ...]
//
// It is the last part of the doc-picture step, after the headless runner has
// saved the pictures; docs/agents/doc-screenshots.md explains the step. A --below
// crop keeps only the rows from y down, for a full-frame shot whose top band
// must not show; shots.txt and doc_shots.ps1 say which shot and which row.
// png_shrink.h does the re-save and the crop. This file reads the command
// line, checks it against the folder, writes the new files and prints one
// `size:` line per picture and a `total:` line. It exits 1 when a file or the
// folder is over its limit, and also when an input check fails, in which case
// it writes nothing. It links nothing of Hydra's but hydra_platform, for the
// UTF-8 command line and file calls, and knows nothing of the game.

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "png_shrink.h"

namespace {

// The user's limits for doc pictures, one file and the whole folder (D300 in
// docs/audit/2026-10-03-fix-decisions.md).
constexpr std::uint64_t kMaxFileBytes = 500 * 1024;
constexpr std::uint64_t kMaxFolderBytes = 4 * 1024 * 1024;

constexpr int kExitFailed = 1;  // over a limit, or an input check failed
constexpr int kExitUsage = 2;   // the command line itself is malformed

void say_error(const std::string& text) {
    std::fprintf(stderr, "shrink: %s\n", text.c_str());
}

int usage(const std::string& why) {
    say_error(why);
    std::fprintf(stderr, "usage: hydra_doc_shrink <images folder> [--below <file>=<y> ...]\n");
    return kExitUsage;
}

// One --below value, <file>=<y> with y a row number written in digits.
// Empty when it is not of that form.
std::optional<std::pair<std::string, int>> parse_below(const std::string& item) {
    const std::size_t eq = item.find('=');
    if (eq == std::string::npos || eq == 0) return std::nullopt;
    const std::string digits = item.substr(eq + 1);
    if (digits.empty() ||
        !std::all_of(digits.begin(), digits.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        return std::nullopt;
    }
    int y = 0;
    const char* first = digits.data();
    const char* last = digits.data() + digits.size();
    const auto [end, ec] = std::from_chars(first, last, y);
    if (ec != std::errc() || end != last) return std::nullopt;
    return std::make_pair(item.substr(0, eq), y);
}

// Whether a folder entry is a PNG by its file extension, in any letter case.
// A name that is only the extension has no name before it, so it is not
// taken for a picture.
bool is_png_name(const std::string& name) {
    static const std::string ext = ".png";
    if (name.size() <= ext.size()) return false;
    for (std::size_t i = 0; i < ext.size(); ++i) {
        char c = name[name.size() - ext.size() + i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (c != ext[i]) return false;
    }
    return true;
}

// Why shrink_png refused a picture, in words for the run's output.
std::string refusal(const std::string& name, const doc_shots::ShrinkResult& r,
                    std::optional<int> keep_from_row) {
    using doc_shots::ShrinkError;
    const std::string because = r.detail.empty() ? std::string() : " (" + r.detail + ")";
    switch (r.error) {
        case ShrinkError::none:
            break;
        case ShrinkError::not_a_png:
            return name + " could not be read as a PNG" + because;
        case ShrinkError::sixteen_bit:
            return name + " has 16 bits per channel, which an 8-bit re-save would lose";
        case ShrinkError::crop_outside:
            return "--below " + name + "=" + std::to_string(keep_from_row.value_or(0)) +
                   " is outside its " + std::to_string(r.source_height) + " rows";
        case ShrinkError::too_large:
            return name + " is too large for the PNG writer";
        case ShrinkError::encode_failed:
            return name + " could not be encoded again";
        case ShrinkError::pixels_changed:
            return name + " did not decode to the same pixels after the re-save, so it was left" +
                   " as it is" + because;
    }
    return name + " failed for a reason this tool does not name";
}

// Writes the new file beside the old one, then moves it over the old one, so a
// failed write never leaves a half-written picture. Empty on success.
std::string replace_file(const std::string& path, const std::vector<unsigned char>& bytes) {
    const std::string temp = path + ".shrink-tmp";
    std::FILE* f = hydra::fopen_utf8(temp, L"wb");
    if (f == nullptr) return "could not open " + temp + " to write";
    const std::size_t wrote = std::fwrite(bytes.data(), 1, bytes.size(), f);
    const bool closed = std::fclose(f) == 0;
    std::error_code ec;
    if (wrote != bytes.size() || !closed) {
        std::filesystem::remove(hydra::os_path(temp), ec);
        return "could not write " + temp;
    }
    std::filesystem::rename(hydra::os_path(temp), hydra::os_path(path), ec);
    if (ec) {
        std::error_code ignored;
        std::filesystem::remove(hydra::os_path(temp), ignored);
        return "could not replace " + path + ": " + ec.message();
    }
    return {};
}

double kilobytes(std::uint64_t bytes) { return static_cast<double>(bytes) / 1024.0; }

struct Picture {
    std::string name;
    std::string path;
    doc_shots::ShrinkResult result;
};

int run() {
    const std::vector<std::string> args = hydra::utf8_argv();

    std::optional<std::string> folder;
    std::map<std::string, int> below;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        std::string value;
        if (arg == "--below") {
            if (i + 1 >= args.size()) return usage("--below needs <file>=<y>");
            value = args[++i];
        } else if (arg.rfind("--below=", 0) == 0) {
            value = arg.substr(std::string("--below=").size());
        } else if (!arg.empty() && arg[0] == '-') {
            return usage("unknown option " + arg);
        } else {
            if (folder) return usage("one images folder, got a second: " + arg);
            folder = arg;
            continue;
        }
        const auto parsed = parse_below(value);
        if (!parsed) {
            say_error("--below needs <file>=<y>, got '" + value + "'");
            return kExitFailed;
        }
        if (!below.emplace(parsed->first, parsed->second).second) {
            say_error("--below names " + parsed->first + " twice");
            return kExitFailed;
        }
    }
    if (!folder) return usage("no images folder given");
    if (!hydra::is_directory_utf8(*folder)) {
        say_error(*folder + " is not a folder");
        return kExitFailed;
    }

    std::vector<Picture> pictures;
    for (const hydra::DirEntry& e : hydra::list_dir(*folder)) {
        if (e.is_dir || !is_png_name(e.name)) continue;
        Picture p;
        p.name = e.name;
        p.path = hydra::join_folder(*folder, e.name);
        pictures.push_back(std::move(p));
    }
    if (pictures.empty()) {
        say_error("no PNG files in " + *folder);
        return kExitFailed;
    }
    std::sort(pictures.begin(), pictures.end(),
              [](const Picture& a, const Picture& b) { return a.name < b.name; });

    std::vector<std::string> unknown;
    for (const auto& entry : below) {
        const std::string& name = entry.first;
        const bool there = std::any_of(pictures.begin(), pictures.end(),
                                       [&](const Picture& p) { return p.name == name; });
        if (!there) unknown.push_back(name);
    }
    if (!unknown.empty()) {
        std::string list;
        for (const std::string& name : unknown) list += (list.empty() ? "" : ", ") + name;
        say_error("--below names files that are not there: " + list);
        return kExitFailed;
    }

    // Every picture is re-saved in memory first, so a picture that fails stops
    // the run before any file is written.
    for (Picture& p : pictures) {
        std::vector<std::uint8_t> bytes;
        try {
            bytes = hydra::read_file_bytes(p.path);
        } catch (const std::exception& ex) {
            say_error("could not read " + p.path + ": " + ex.what());
            return kExitFailed;
        }
        const auto it = below.find(p.name);
        const std::optional<int> keep_from_row =
            it != below.end() ? std::optional<int>(it->second) : std::nullopt;
        p.result = doc_shots::shrink_png(bytes.data(), bytes.size(), keep_from_row);
        if (!p.result.ok()) {
            say_error(refusal(p.name, p.result, keep_from_row));
            return kExitFailed;
        }
    }

    bool failed = false;
    std::uint64_t total = 0;
    for (const Picture& p : pictures) {
        const std::string error = replace_file(p.path, p.result.png);
        if (!error.empty()) {
            say_error(error);
            return kExitFailed;
        }
        std::uint64_t size = 0;
        try {
            size = hydra::file_size_bytes(p.path);
        } catch (const std::exception& ex) {
            say_error("could not read the size of " + p.path + ": " + ex.what());
            return kExitFailed;
        }
        total += size;
        const bool over = size > kMaxFileBytes;
        failed = failed || over;
        const std::string note =
            over ? "  OVER the " + std::to_string(kMaxFileBytes / 1024) + " KB limit" : "";
        std::printf("size: %s %dx%d %.0f KB%s\n", p.name.c_str(), p.result.width,
                    p.result.height, kilobytes(size), note.c_str());
    }

    const bool over = total > kMaxFolderBytes;
    failed = failed || over;
    const std::string note =
        over ? "  OVER the " + std::to_string(kMaxFolderBytes / (1024 * 1024)) + " MB limit" : "";
    std::printf("total: %zu files %.0f KB%s\n", pictures.size(), kilobytes(total), note.c_str());
    std::fflush(stdout);
    return failed ? kExitFailed : 0;
}

}  // namespace

int main() {
    try {
        return run();
    } catch (const std::exception& ex) {
        say_error(ex.what());
        return kExitFailed;
    }
}
