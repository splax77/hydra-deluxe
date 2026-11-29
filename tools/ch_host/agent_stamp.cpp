// The agent build stamp. See agent_stamp.h for what it is and why.

#include "agent_stamp.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>

#include "core/strutil.h"
#include "core/winstr.h"

#pragma comment(lib, "bcrypt.lib")

namespace ch_host {

namespace {

namespace fs = std::filesystem;

// The stamp's version: a reader refuses a stamp of any other.
constexpr int kStampFormat = 1;
// The folder the refusal tells the user to build in, as the user types it.
constexpr const char* kAgentFolderText = "tools/ch_mcp/agent";
constexpr const char* kPackageJson = "package.json";
// frida-compile's bundle: a header of asset sizes and names, then the
// assets. The magic is U+1F4E6 and a newline; the separator is a newline,
// U+2704 and a newline.
const std::string kBundleMagic = "\xF0\x9F\x93\xA6\n";
const std::string kBundleSeparator = "\n\xE2\x9C\x84\n";
constexpr const char* kNodeModules = "node_modules";
// Files in the agent folder that decide what the compile produces without
// being imported: the package versions and the compiler settings.
constexpr const char* kBuildInputs[] = {"package.json", "package-lock.json", "tsconfig.json"};
// What builds_record writes when the schedule holds no build stamp.
constexpr const char* kNoReplayBuild =
    "not in the schedule: it has no hydra_replay_build field, so the hydra_replay that wrote "
    "it is unknown";

std::string path_utf8(const fs::path& p) { return hydra::wide_to_utf8(p.wstring()); }

// The folder that holds `js_path`, made absolute as Python's
// os.path.dirname(os.path.abspath(...)) does.
fs::path folder_of(const std::string& js_path) {
    return fs::absolute(hydra::os_path(js_path)).parent_path();
}

// `rel` read against `folder`, with `..` and `.` folded, as os.path.normpath
// does.
fs::path resolve(const fs::path& folder, const std::string& rel) {
    return (folder / hydra::os_path(rel)).lexically_normal();
}

std::string base_name(const std::string& path) {
    return path_utf8(hydra::os_path(path).filename());
}

bool is_file(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(hydra::os_path(p), ec);
}

// The SHA-256 of a file's bytes, as 64 lowercase hex digits.
// src/app/update_verify.cpp holds the same hash for the update file, behind
// the tool wall; see the report of task NP-CH1-H0b.
std::string sha256_bytes_hex(const std::vector<std::uint8_t>& bytes) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0)))
        throw StampError("BCryptOpenAlgorithmProvider(SHA256) failed");
    std::uint8_t digest[32] = {};
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0));
    if (ok && !bytes.empty()) {
        ok = BCRYPT_SUCCESS(BCryptHashData(hash, const_cast<PUCHAR>(bytes.data()),
                                           static_cast<ULONG>(bytes.size()), 0));
    }
    if (ok) ok = BCRYPT_SUCCESS(BCryptFinishHash(hash, digest, sizeof(digest), 0));
    if (hash != nullptr) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) throw StampError("hashing with SHA-256 failed");
    return hydra::hex_lower(digest, sizeof(digest));
}

std::string sha256_file(const fs::path& path) {
    return sha256_bytes_hex(hydra::read_file_bytes(path_utf8(path)));
}

std::string sha256_text(const std::string& text) {
    return sha256_bytes_hex(std::vector<std::uint8_t>(text.begin(), text.end()));
}

bool all_digits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// The assets of a frida-compile bundle by name (`/kit.js`, `/kit.js.map`),
// read by the sizes its header gives.
std::map<std::string, std::string> bundle_assets(const std::string& js_path) {
    std::string data;
    try {
        data = hydra::read_file_text(js_path);
    } catch (const std::exception& e) {
        throw StampError(js_path + ": cannot read the bundle (" + e.what() + ")");
    }
    if (data.compare(0, kBundleMagic.size(), kBundleMagic) != 0)
        throw StampError(js_path + ": not a frida-compile bundle (no bundle header)");
    const std::string sep_tail = kBundleSeparator.substr(1);
    const std::size_t header_end = data.find(sep_tail, kBundleMagic.size());
    if (header_end == std::string::npos) throw StampError(js_path + ": the bundle header never ends");

    std::vector<std::pair<std::string, std::size_t>> entries;
    std::istringstream header(data.substr(kBundleMagic.size(), header_end - kBundleMagic.size()));
    for (std::string line; std::getline(header, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t space = line.find(' ');
        const std::string size = line.substr(0, space);
        const std::string name = space == std::string::npos ? "" : line.substr(space + 1);
        if (!all_digits(size) || name.empty())
            throw StampError(js_path + ": bad bundle header line '" + line + "'");
        entries.emplace_back(name, static_cast<std::size_t>(std::stoull(size)));
    }
    std::size_t at = header_end + kBundleSeparator.size() - 1;
    std::map<std::string, std::string> assets;
    for (std::size_t i = 0; i != entries.size(); ++i) {
        const auto& [name, size] = entries[i];
        if (i > 0) {
            if (data.compare(at, kBundleSeparator.size(), kBundleSeparator) != 0)
                throw StampError(js_path + ": no separator before bundle asset " + name);
            at += kBundleSeparator.size();
        }
        if (at > data.size() || data.size() - at < size)
            throw StampError(js_path + ": bundle asset " + name + " is cut short");
        assets[name] = data.substr(at, size);
        at += size;
    }
    return assets;
}

// Why `js_path` may not load, or nullopt when its stamp matches.
std::optional<std::string> stale_reason(const std::string& js_path) {
    if (!is_file(hydra::os_path(js_path))) return js_path + " not found";
    nlohmann::json stamp;
    try {
        stamp = read_stamp(js_path);
    } catch (const StampError& e) {
        return std::string(e.what());
    }
    const auto js_sha = stamp.find("js_sha256");
    if (js_sha == stamp.end() || !js_sha->is_string() ||
        js_sha->get<std::string>() != sha256_file(hydra::os_path(js_path)))
        return js_path + " is not the file its build stamp was written for";
    const fs::path folder = folder_of(js_path);
    // nlohmann's object keeps its keys sorted, as Python's sorted() does.
    for (const auto& [source, digest] : stamp["sources"].items()) {
        const fs::path path = resolve(folder, source);
        if (!is_file(path)) return js_path + " is stale: " + source + ", which it was built from, is gone";
        if (!digest.is_string() || sha256_file(path) != digest.get<std::string>())
            return js_path + " is stale: " + source + " changed since it was built";
    }
    return std::nullopt;
}

}  // namespace

std::string stamp_path(const std::string& js_path) {
    // os.path.splitext: the extension is the last dot in the file name, when
    // the name does not start with it.
    const std::size_t slash = js_path.find_last_of("/\\");
    const std::size_t name_at = slash == std::string::npos ? 0 : slash + 1;
    std::size_t dot = js_path.find_last_of('.');
    if (dot == std::string::npos || dot < name_at) return js_path + ".stamp.json";
    std::size_t first_real = name_at;
    while (first_real < js_path.size() && js_path[first_real] == '.') ++first_real;
    if (dot < first_real) return js_path + ".stamp.json";
    return js_path.substr(0, dot) + ".stamp.json";
}

std::string build_command(const std::string& js_path) {
    const fs::path package = folder_of(js_path) / kPackageJson;
    const std::string package_text = path_utf8(package);
    nlohmann::json scripts;
    try {
        const nlohmann::json doc = nlohmann::json::parse(hydra::read_file_text(package_text));
        scripts = doc.is_object() ? doc.value("scripts", nlohmann::json::object()) : nlohmann::json();
    } catch (const std::exception& e) {
        throw StampError(package_text + ": cannot read the build scripts (" + e.what() + ")");
    }
    if (!scripts.is_object())
        throw StampError(package_text + ": cannot read the build scripts (scripts is not an object)");
    const std::string name = base_name(js_path);
    const std::regex out_flag(R"(-o\s+(\S+))");
    // Python walks the scripts in the file's order; nlohmann's object is
    // sorted by name. Only one script writes a given file, so the order picks
    // nothing.
    for (const auto& [script, text] : scripts.items()) {
        if (!text.is_string()) continue;
        const std::string body = text.get<std::string>();
        std::smatch m;
        if (std::regex_search(body, m, out_flag) && m[1].str() == name) return "npm run " + script;
    }
    throw StampError(package_text + ": no build script writes " + name);
}

std::string bundle_module(const std::string& js_path) {
    const std::string name = "/" + base_name(js_path);
    const auto assets = bundle_assets(js_path);
    const auto it = assets.find(name);
    if (it == assets.end()) throw StampError(js_path + ": the bundle holds no " + name);
    return it->second;
}

std::vector<std::string> sources_of(const std::string& js_path) {
    const std::string name = "/" + base_name(js_path) + ".map";
    const auto assets = bundle_assets(js_path);
    const auto it = assets.find(name);
    if (it == assets.end())
        throw StampError(js_path + ": the bundle holds no source map " + name +
                         ", so the files the compile read are unknown");
    const nlohmann::json source_map = nlohmann::json::parse(it->second, nullptr, false);
    if (source_map.is_discarded() || !source_map.is_object())
        throw StampError(js_path + ": its source map is not JSON");
    const auto root = source_map.find("sourceRoot");
    if (root != source_map.end() && root->is_string() && !root->get<std::string>().empty())
        throw StampError(js_path + ": its source map has a sourceRoot ('" + root->get<std::string>() +
                         "'), which this reader does not resolve");
    std::vector<std::string> sources;
    const auto listed = source_map.find("sources");
    if (listed != source_map.end() && listed->is_array()) {
        for (const auto& s : *listed) {
            if (!s.is_string()) continue;
            std::string text = s.get<std::string>();
            std::string slashed = text;
            std::replace(slashed.begin(), slashed.end(), '\\', '/');
            bool in_packages = false;
            std::istringstream parts(slashed);
            for (std::string part; std::getline(parts, part, '/');)
                if (part == kNodeModules) in_packages = true;
            if (!in_packages) sources.push_back(text);
        }
    }
    if (sources.empty()) throw StampError(js_path + ": its source map names no local source");
    return sources;
}

nlohmann::json make_stamp(const std::string& js_path) {
    const fs::path folder = folder_of(js_path);
    nlohmann::json hashes = nlohmann::json::object();
    for (const char* name : kBuildInputs) {
        const fs::path p = folder / name;
        if (is_file(p)) hashes[name] = sha256_file(p);
    }
    for (const std::string& source : sources_of(js_path)) {
        const fs::path path = resolve(folder, source);
        if (!is_file(path)) throw StampError(js_path + ": its source map names " + source + ", which is not there");
        hashes[source] = sha256_file(path);
    }
    return {{"format", kStampFormat},
            {"js", base_name(js_path)},
            {"js_sha256", sha256_file(hydra::os_path(js_path))},
            {"sources", hashes}};
}

std::string write_stamp(const std::string& js_path) {
    const nlohmann::json stamp = make_stamp(js_path);
    const std::string path = stamp_path(js_path);
    // Two-space indent, keys sorted, non-ASCII escaped and one closing
    // newline: the text build_stamp.py writes with json.dump(indent=2,
    // sort_keys=True).
    std::ofstream f(hydra::os_path(path), std::ios::binary | std::ios::trunc);
    f << stamp.dump(2, ' ', true) << "\n";
    f.close();
    if (!f) throw StampError(path + ": cannot write the build stamp");
    return path;
}

nlohmann::json read_stamp(const std::string& js_path) {
    const std::string path = stamp_path(js_path);
    if (!is_file(hydra::os_path(path)))
        throw StampError(js_path + " has no build stamp (" + base_name(path) + ")");
    nlohmann::json stamp;
    try {
        stamp = nlohmann::json::parse(hydra::read_file_text(path));
    } catch (const std::exception& e) {
        throw StampError(path + ": cannot read the build stamp (" + e.what() + ")");
    }
    const bool format_ok = stamp.is_object() && stamp.contains("format") &&
                           stamp["format"].is_number_integer() && stamp["format"].get<int>() == kStampFormat;
    if (!format_ok || !stamp.contains("sources") || !stamp["sources"].is_object())
        throw StampError(path + ": not a format " + std::to_string(kStampFormat) + " build stamp");
    return stamp;
}

std::optional<std::string> check_agent(const std::string& js_path) {
    const std::optional<std::string> reason = stale_reason(js_path);
    if (!reason) return std::nullopt;
    try {
        const std::string command = build_command(js_path);
        return *reason + "; run " + command + " in " + kAgentFolderText + " first";
    } catch (const StampError& e) {
        return *reason + "; and its build command is unknown: " + e.what();
    }
}

std::string stamp_digest(const nlohmann::json& stamp) {
    // Compact, keys sorted, non-ASCII escaped: json.dumps(sort_keys=True,
    // separators=(",", ":")), so a digest matches the one Python wrote.
    return sha256_text(stamp.dump(-1, ' ', true));
}

nlohmann::json builds_record(const std::vector<std::string>& agent_paths, const nlohmann::json& schedule) {
    nlohmann::json agents = nlohmann::json::array();
    for (const std::string& path : agent_paths) {
        nlohmann::json entry = {{"file", base_name(path)}};
        try {
            const nlohmann::json stamp = read_stamp(path);
            entry["stamp"] = stamp;
            entry["digest"] = stamp_digest(stamp);
        } catch (const StampError& e) {
            entry["stamp"] = nullptr;
            entry["why_no_stamp"] = e.what();
        }
        const std::optional<std::string> stale = stale_reason(path);
        entry["fresh"] = !stale.has_value();
        if (stale) entry["stale"] = *stale;
        agents.push_back(entry);
    }
    std::string build = kNoReplayBuild;
    if (schedule.is_object()) {
        const auto it = schedule.find("hydra_replay_build");
        if (it != schedule.end() && it->is_string() && !it->get<std::string>().empty())
            build = it->get<std::string>();
    }
    return {{"agents", agents}, {"hydra_replay_build", build}};
}

}  // namespace ch_host
