// ch_facts: reads a Clone Hero build's facts. It runs the outside dumper,
// turns a dump into facts.json, writes or checks the facts table the Clone
// Hero pages cite, compares two builds, and disassembles by address.
//
//   ch_facts dump --game <dir> --out <dir> [--dumper <exe>]
//   ch_facts mono --game <dir> --version <v> --out <dir> --reader <mono_reader.ps1>
//   ch_facts facts <dump.cs> --version <v> [--engine-ctor-rva <n>] [--constants <file>]
//   ch_facts table <dump.cs | facts.json> --pages <dir> --out <table.tsv> --dll <dll>
//                  [--version <v>] [--constants <file>] [--repo <dir>] [--check]
//   ch_facts compare <older facts.json> <newer facts.json>
//   ch_facts dis <rva hex> [maxbytes hex] [--dll <GameAssembly.dll>] [--dumps <dir>]
//
// `check` is `table ... --check`: it rebuilds the table and exits 1 when the
// file on disk differs. Each command prints one plain line per refusal.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "compare.h"
#include "core/winstr.h"
#include "disasm.h"
#include "facts.h"
#include "json.hpp"
#include "runners.h"
#include "table.h"

namespace fs = std::filesystem;
using namespace ch_facts;

namespace {

// The installed game, and where each build's dump folder sits, one folder
// per build number.
const char* const kGameDir = R"(C:\Clone Hero\1.1 june\Clone Hero)";
const char* const kDumpsRoot = R"(C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps)";

struct Args {
    std::vector<std::string> positional;
    std::map<std::string, std::string> options;
    bool check = false;
};

Args parse_args(const std::vector<std::string>& argv, size_t from) {
    Args a;
    for (size_t i = from; i < argv.size(); ++i) {
        const std::string& s = argv[i];
        if (s == "--check") {
            a.check = true;
        } else if (starts_with(s, "--")) {
            if (i + 1 >= argv.size()) throw FactsError(s + " needs a value");
            a.options[s.substr(2)] = argv[++i];
        } else {
            a.positional.push_back(s);
        }
    }
    return a;
}

std::optional<std::string> opt(const Args& a, const std::string& name) {
    auto it = a.options.find(name);
    if (it == a.options.end()) return std::nullopt;
    return it->second;
}

std::string need(const Args& a, const std::string& name) {
    auto v = opt(a, name);
    if (!v) throw FactsError("--" + name + " is needed");
    return *v;
}

void out_line(const std::string& s) { std::fwrite((s + "\n").data(), 1, s.size() + 1, stdout); }
void err_line(const std::string& s) {
    std::string line = "ch_facts: " + s + "\n";
    std::fwrite(line.data(), 1, line.size(), stderr);
}

// The repo the pages sit in, unless --repo names it.
std::string repo_for(const Args& a, const std::string& pages_dir) {
    if (auto r = opt(a, "repo")) return *r;
    if (auto r = enclosing_repo(pages_dir)) return *r;
    throw FactsError(pages_dir + " is in no git checkout; give --repo");
}

std::string default_constants(const std::string& repo) {
    return (fs::path(hydra::os_path(repo)) / "tools" / "ch_probe" / "constants.py").u8string();
}

int cmd_dump(const Args& a) {
    std::string out = need(a, "out");
    unsigned long code = 0;
    auto sizes = run_dump(need(a, "game"), out, opt(a, "dumper").value_or(kDefaultDumper), &code);
    out_line("dump good in " + fs::absolute(hydra::os_path(out)).u8string() + ": all " +
             std::to_string(kDumperStages.size()) + " stages printed Done! (dumper exit code " + std::to_string(code) +
             ", expected non-zero from its end-of-run key wait)");
    for (const auto& [name, size] : sizes) out_line("  " + name + ": " + std::to_string(size) + " bytes");
    return 0;
}

int cmd_mono(const Args& a) {
    std::string reader = need(a, "reader");
    std::string summary;
    std::string path = write_mono_facts(need(a, "game"), need(a, "version"), need(a, "out"), reader, &summary);
    out_line(summary);
    out_line("wrote " + path + " (" + std::to_string(hydra::file_size_bytes(path)) + " bytes)");
    return 0;
}

int cmd_facts(const Args& a) {
    if (a.positional.size() != 1) throw FactsError("facts needs one dump.cs");
    const std::string& dump = a.positional[0];
    std::string version = need(a, "version");
    int64_t ctor = 0;
    if (auto v = opt(a, "engine-ctor-rva")) {
        ctor = std::stoll(*v, nullptr, 0);
    } else {
        std::string constants = opt(a, "constants").value_or(default_constants(repo_for(a, ".")));
        ctor = constant_value(constants, "RVA_DRUMS_ENGINE_CTOR");
    }
    std::vector<Class> classes = parse_dump(read_file(dump));
    std::string dump_name = fs::path(hydra::os_path(dump)).filename().u8string();
    std::string json = facts_json(classes, version, dump_name, ctor);
    std::string out = (fs::absolute(hydra::os_path(dump)).parent_path() / "facts.json").u8string();
    write_file(out, json);
    const Class& engine = find_by_ctor_rva(classes, ctor);
    out_line("classes: " + std::to_string(classes.size()));
    out_line("drums engine: " + engine.name + " (TypeDefIndex " + std::to_string(engine.typedef_index) +
             "), .ctor at RVA " + hex_upper(static_cast<uint64_t>(ctor)) + ", base " +
             (engine.base ? *engine.base : std::string("None")));
    out_line("wrote " + out + " (" + std::to_string(json.size()) + " bytes)");
    return 0;
}

int cmd_table(const Args& a) {
    if (a.positional.size() != 1) throw FactsError("table needs one dump.cs or facts.json");
    TableInputs in;
    in.dump_path = a.positional[0];
    in.version = opt(a, "version");
    in.pages_dir = need(a, "pages");
    in.dll_path = need(a, "dll");
    in.repo = repo_for(a, in.pages_dir);
    in.constants_path = opt(a, "constants").value_or(default_constants(in.repo));
    std::string out = need(a, "out");
    TableResult r = build_table(in);
    for (const std::string& w : r.warnings) err_line("warning: " + w);
    for (const std::string& e : r.errors) err_line(e);
    if (!r.errors.empty()) return 1;
    if (a.check) {
        std::string old = universal_newlines(read_file(out));
        if (old != r.text) {
            std::string diff = line_diff(old, r.text, out, "dump");
            std::fwrite(diff.data(), 1, diff.size(), stdout);
            err_line(out + " differs from the dump");
            return 1;
        }
        out_line(out + " matches the dump");
        return 0;
    }
    write_file(out, r.text);
    out_line("wrote " + out);
    return 0;
}

int cmd_compare(const Args& a) {
    if (a.positional.size() != 2) throw FactsError("compare needs two facts.json files");
    std::string old_version, new_version;
    std::vector<Class> old_classes = classes_from_json(read_file(a.positional[0]), &old_version);
    std::vector<Class> new_classes = classes_from_json(read_file(a.positional[1]), &new_version);
    out_line("A file: " + a.positional[0]);
    out_line("B file: " + a.positional[1]);
    for (const std::string& line : compare_builds(old_classes, old_version, new_classes, new_version)) out_line(line);
    return 0;
}

// The installed game's version, from its own version file.
std::string installed_version() {
    std::string path = (fs::path(hydra::os_path(kGameDir)) / "Clone Hero_Data" / "version.json").u8string();
    try {
        nlohmann::json j = nlohmann::json::parse(read_file(path));
        const auto& v = j.at("version");
        if (!v.is_string()) throw FactsError(path + " holds a version that is not text");
        return v.get<std::string>();
    } catch (const nlohmann::json::exception& e) {
        throw FactsError("cannot read the game's version from " + path + ": " + e.what());
    }
}

int cmd_dis(const Args& a) {
    if (a.positional.empty() || a.positional.size() > 2) throw FactsError("dis needs an rva and at most a maxbytes");
    std::string dll = opt(a, "dll").value_or((fs::path(hydra::os_path(kGameDir)) / "GameAssembly.dll").u8string());
    std::string dumps;
    if (auto d = opt(a, "dumps")) dumps = *d;
    else dumps = (fs::path(hydra::os_path(kDumpsRoot)) / build_number(installed_version())).u8string();
    uint64_t rva = parse_hex(starts_with(a.positional[0], "0x") ? a.positional[0].substr(2) : a.positional[0]);
    uint64_t maxbytes = kDefaultMaxBytes;
    if (a.positional.size() == 2)
        maxbytes = parse_hex(starts_with(a.positional[1], "0x") ? a.positional[1].substr(2) : a.positional[1]);
    Image image(dll, dumps);
    for (const std::string& line : image.lines(rva, maxbytes)) out_line(line);
    return 0;
}

}  // namespace

int main() {
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::string> argv = hydra::utf8_argv();
    if (argv.size() < 2) {
        err_line("give a command: dump, mono, facts, table, check, compare or dis");
        return 1;
    }
    const std::string& cmd = argv[1];
    try {
        Args a = parse_args(argv, 2);
        if (cmd == "dump") return cmd_dump(a);
        if (cmd == "mono") return cmd_mono(a);
        if (cmd == "facts") return cmd_facts(a);
        if (cmd == "table") return cmd_table(a);
        if (cmd == "check") {
            a.check = true;
            return cmd_table(a);
        }
        if (cmd == "compare") return cmd_compare(a);
        if (cmd == "dis") return cmd_dis(a);
        err_line("unknown command " + cmd);
        return 1;
    } catch (const FactsError& e) {
        err_line(e.what());
        return 1;
    } catch (const std::exception& e) {
        err_line(e.what());
        return 1;
    }
}
