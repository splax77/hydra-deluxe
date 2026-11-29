#include "runners.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <set>
#include <thread>

#include "app/launch_program.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "facts.h"
#include "json.hpp"
#include "table.h"

namespace ch_facts {

namespace fs = std::filesystem;

const char* const kDefaultDumper = R"(C:\Users\Patrick\Downloads\Il2CppDumper-net7-v6.7.46\Il2CppDumper.exe)";

const std::vector<std::string> kDumperStages = {"Dumping...", "Generate struct...", "Generate dummy dll..."};

namespace {

const std::string kDoneLine = "Done!";

// The cap on one dumper run: question 5, "The caps", of the feasibility-tests
// plan (removed; read it with git show
// 444631e6:docs/superpowers/plans/2026-10-28-ch-mcp-feasibility-tests.md)
// recommends 10 minutes for the Il2CppDumper run. The user chose "Go with
// recs" for "The other seven questions" of that plan; the card
// docs/sessions/2026-10-29-6a549de0.md has the answer but does not list which
// seven.
const DWORD kDumperCapMs = 600 * 1000;

// The time cap for one Mono reader run. It is the Python tool's READER_CAP_S
// (tools/ch_mcp/mono_facts.py (removed; git show b205e16ed:tools/ch_mcp/mono_facts.py)), which no rule or ruling sourced. The user
// chose to carry the Python's unsourced numbers over unchanged ("Carry them
// as-is (Recommended)", 2026-11-28, session 80ccda02).
const DWORD kReaderCapMs = 300 * 1000;

// The files a good run must leave; the first three are the ones the plan
// requires, and il2cpp.h is reported with them.
const char* const kRequiredFiles[] = {"dump.cs", "script.json", "stringliteral.json"};
const char* const kReportedFiles[] = {"dump.cs", "il2cpp.h", "script.json", "stringliteral.json"};

// The 1.0 files that hold the code 1.1 ships as CloneHero.dll, StrikeCore.dll,
// CHNet.Core.dll and CHNet.Server.dll, plus Unity's firstpass assembly.
const char* const kGameAssemblies[] = {"Assembly-CSharp.dll", "Assembly-CSharp-firstpass.dll", "StrikeCore.dll",
                                       "CHNet.Core.dll", "CHNet.Server.dll"};

struct Pipe {
    HANDLE read = nullptr;
    HANDLE write = nullptr;
    Pipe() {
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
        if (!CreatePipe(&read, &write, &sa, 0)) throw FactsError("cannot make a pipe for the child program");
        SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    }
    ~Pipe() {
        if (read) CloseHandle(read);
        if (write) CloseHandle(write);
    }
    void close_write() {
        if (write) CloseHandle(write);
        write = nullptr;
    }
};

void read_to_end(HANDLE h, std::string* out) {
    char buf[1 << 14];
    DWORD n = 0;
    while (ReadFile(h, buf, sizeof buf, &n, nullptr) && n > 0) out->append(buf, n);
}

struct CappedRun {
    bool timed_out = false;
    unsigned long exit_code = 0;
    std::string out;
    std::string err;
};

// Starts `exe`, reads its output and error to their ends, and waits at most
// `cap_ms` for it to exit. A run the cap ends is killed, as the old tool's
// subprocess timeout killed it.
CappedRun run_capped(const std::wstring& exe, const std::vector<std::wstring>& args, DWORD cap_ms) {
    Pipe in, out, err;
    in.close_write();  // the program's input is a pipe already closed
    hydra::app::ChildStdio stdio{in.read, out.write, err.write};
    // in.read must be inheritable for the child; make it so.
    SetHandleInformation(in.read, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    HANDLE process = static_cast<HANDLE>(hydra::app::start_child_process(exe, args, &stdio));
    out.close_write();
    err.close_write();
    CappedRun run;
    std::thread out_reader(read_to_end, out.read, &run.out);
    std::thread err_reader(read_to_end, err.read, &run.err);
    if (WaitForSingleObject(process, cap_ms) == WAIT_TIMEOUT) {
        run.timed_out = true;
        TerminateProcess(process, 1);
        WaitForSingleObject(process, INFINITE);
    }
    DWORD code = 0;
    GetExitCodeProcess(process, &code);
    run.exit_code = code;
    CloseHandle(process);
    out_reader.join();
    err_reader.join();
    return run;
}

// The stages that never printed their "Done!" line, in run order.
std::vector<std::string> missing_stages(const std::string& stdout_text) {
    std::set<std::string> done;
    std::optional<std::string> current;
    for (const std::string& raw : split_lines(universal_newlines(stdout_text))) {
        std::string line(strip(raw));
        if (std::find(kDumperStages.begin(), kDumperStages.end(), line) != kDumperStages.end()) current = line;
        else if (line == kDoneLine && current) {
            done.insert(*current);
            current.reset();
        }
    }
    std::vector<std::string> out;
    for (const std::string& s : kDumperStages)
        if (!done.count(s)) out.push_back(s);
    return out;
}

std::string file_in(const std::string& dir, const std::string& name) {
    return (fs::path(hydra::os_path(dir)) / name).u8string();
}

// The Managed folders of this game install: one for each *_Data folder that
// holds a folder named Managed. The name is matched with letter case ignored,
// as Windows matches file names.
std::vector<std::string> game_managed_folders(const std::string& game_dir) {
    std::vector<std::string> out;
    for (const hydra::DirEntry& data : hydra::list_dir(game_dir)) {
        if (!data.is_dir || !ends_with(data.name, "_Data")) continue;
        for (const hydra::DirEntry& e : hydra::list_dir(file_in(game_dir, data.name)))
            if (e.is_dir && hydra::to_lower_ascii(e.name) == "managed") {
                out.push_back((fs::path(hydra::os_path(game_dir)) / data.name / "Managed").u8string());
                break;
            }
    }
    return out;
}

using ojson = nlohmann::ordered_json;

// One reader type in the facts.json class shape. dump.cs prints no base for a
// struct, an enum, an interface or a class that derives straight from
// System.Object, so neither does this.
ojson mono_class(const nlohmann::json& raw, Class* parsed) {
    std::string base_full = raw.at("base_full").is_string() ? raw.at("base_full").get<std::string>() : "";
    std::string kind = raw.at("is_interface").get<bool>() ? "interface"
                       : base_full == "System.Enum"       ? "enum"
                       : base_full == "System.ValueType"  ? "struct"
                                                          : "class";
    ojson j = ojson::object();
    std::string name = raw.at("name").get<std::string>();
    j["name"] = name;
    j["namespace"] = raw.at("namespace");
    j["kind"] = kind;
    j["typedef_index"] = raw.at("row");
    j["readable"] = is_readable(name);
    bool has_base = kind == "class" && base_full != "System.Object";
    j["base"] = has_base ? ojson(raw.at("base")) : ojson(nullptr);
    j["interfaces"] = raw.at("interfaces");
    ojson fields = ojson::array();
    parsed->name = name;
    parsed->typedef_index = raw.at("row").get<int64_t>();
    parsed->kind = kind;
    if (has_base && raw.at("base").is_string()) parsed->base = raw.at("base").get<std::string>();
    for (const auto& f : raw.at("fields")) {
        if (f.at("literal").get<bool>()) continue;
        ojson jf = ojson::object();
        jf["name"] = f.at("name");
        jf["type"] = f.at("type");
        jf["offset"] = nullptr;
        jf["static"] = f.at("static");
        parsed->fields.push_back({f.at("name").get<std::string>(), f.at("type").get<std::string>(),
                                  f.at("static").get<bool>(), std::nullopt});
        fields.push_back(jf);
    }
    j["fields"] = fields;
    ojson methods = ojson::array();
    for (const auto& m : raw.at("methods")) {
        ojson jm = ojson::object();
        jm["name"] = m.at("name");
        jm["return"] = m.at("return");
        jm["params"] = m.at("params");
        jm["static"] = m.at("static");
        jm["rva"] = nullptr;
        methods.push_back(jm);
        Method pm;
        pm.name = m.at("name").get<std::string>();
        parsed->methods.push_back(pm);
    }
    j["methods"] = methods;
    return j;
}

}  // namespace

std::vector<std::string> judge_dump(const std::string& stdout_text, const std::string& out_dir) {
    std::vector<std::string> problems;
    size_t done_count = 0;
    for (const std::string& line : split_lines(universal_newlines(stdout_text)))
        if (strip(line) == kDoneLine) ++done_count;
    if (done_count < kDumperStages.size())
        problems.push_back("Il2CppDumper printed " + std::to_string(done_count) + " of " +
                           std::to_string(kDumperStages.size()) + " " + kDoneLine + " lines");
    for (const std::string& stage : missing_stages(stdout_text))
        problems.push_back("stage " + py_repr(stage) + " never printed " + kDoneLine);
    for (const char* name : kRequiredFiles)
        if (!hydra::file_exists_utf8(file_in(out_dir, name))) problems.push_back(std::string(name) + " is missing from " + out_dir);
    return problems;
}

std::map<std::string, uint64_t> run_dump(const std::string& game_dir, const std::string& out_dir,
                                         const std::string& dumper, unsigned long* exit_code) {
    if (auto repo = enclosing_repo(out_dir))
        throw FactsError("output folder " + out_dir + " is inside the git checkout " + *repo +
                         "; the dump is too big for a repo");
    std::string dll = file_in(game_dir, "GameAssembly.dll");
    if (!hydra::file_exists_utf8(dll)) throw FactsError("no GameAssembly.dll in " + game_dir);
    std::vector<std::string> metas;
    for (const hydra::DirEntry& e : hydra::list_dir(game_dir)) {
        if (!e.is_dir || !ends_with(e.name, "_Data")) continue;
        std::string meta = (fs::path(hydra::os_path(game_dir)) / e.name / "il2cpp_data" / "Metadata" /
                            "global-metadata.dat").u8string();
        if (hydra::file_exists_utf8(meta)) metas.push_back(meta);
    }
    if (metas.size() != 1)
        throw FactsError("expected one *_Data\\il2cpp_data\\Metadata\\global-metadata.dat in " + game_dir + ", found " +
                         std::to_string(metas.size()));
    std::error_code ec;
    fs::create_directories(hydra::os_path(out_dir), ec);
    // The dumper is built for .NET 7; this lets a newer runtime run it.
    SetEnvironmentVariableW(L"DOTNET_ROLL_FORWARD", L"Major");
    CappedRun run = run_capped(hydra::win32_path(dumper),
                               {hydra::win32_path(dll), hydra::win32_path(metas[0]), hydra::win32_path(out_dir)},
                               kDumperCapMs);
    if (run.timed_out)
        throw FactsError("Il2CppDumper did not finish in " + std::to_string(kDumperCapMs / 1000) +
                         " s; output folder left as is");
    std::vector<std::string> problems = judge_dump(run.out, out_dir);
    if (!problems.empty())
        throw FactsError("Il2CppDumper run failed (exit code " + std::to_string(run.exit_code) + "):\n  " +
                         join(problems, "\n  ") + "\n--- stdout ---\n" + run.out + "\n--- stderr ---\n" + run.err);
    std::map<std::string, uint64_t> sizes;
    for (const char* name : kReportedFiles) {
        std::string p = file_in(out_dir, name);
        if (hydra::file_exists_utf8(p)) sizes[name] = hydra::file_size_bytes(p);
    }
    *exit_code = run.exit_code;
    return sizes;
}

std::string write_mono_facts(const std::string& game_dir, const std::string& version, const std::string& out_dir,
                             const std::string& reader_script, std::string* summary) {
    const std::vector<std::string> managed = game_managed_folders(game_dir);
    if (managed.size() != 1)
        throw FactsError(game_dir + ": expected one *_Data\\Managed folder, found " + std::to_string(managed.size()));
    std::vector<std::wstring> args = {L"-NoProfile", L"-NonInteractive", L"-File", hydra::win32_path(reader_script),
                                      L"-Out"};
    std::vector<std::string> missing;
    std::vector<std::wstring> paths;
    for (const char* name : kGameAssemblies) {
        std::string p = file_in(managed[0], name);
        if (!hydra::file_exists_utf8(p)) missing.push_back(name);
        paths.push_back(hydra::win32_path(p));
    }
    if (!missing.empty()) throw FactsError(managed[0] + ": missing " + join(missing, ", "));
    wchar_t pwsh[MAX_PATH];
    if (!SearchPathW(nullptr, L"pwsh.exe", nullptr, MAX_PATH, pwsh, nullptr))
        throw FactsError("pwsh (PowerShell 7) is not on PATH; mono_reader.ps1 needs it");
    std::error_code ec;
    fs::create_directories(hydra::os_path(out_dir), ec);
    std::string reader_out = file_in(out_dir, "reader.json");
    args.push_back(hydra::win32_path(reader_out));
    args.insert(args.end(), paths.begin(), paths.end());
    CappedRun run = run_capped(pwsh, args, kReaderCapMs);
    if (run.timed_out) throw FactsError("mono_reader.ps1 did not finish in " + std::to_string(kReaderCapMs / 1000) + " s");
    if (run.exit_code != 0 || !hydra::file_exists_utf8(reader_out))
        throw FactsError("mono_reader.ps1 failed (exit " + std::to_string(run.exit_code) + "): " +
                         std::string(strip(run.err.empty() ? run.out : run.err)));
    nlohmann::json reader = nlohmann::json::parse(read_file(reader_out));
    fs::remove(hydra::os_path(reader_out), ec);
    ojson classes = ojson::array();
    std::vector<Class> parsed;
    std::vector<std::string> files;
    for (const auto& a : reader.at("assemblies")) {
        files.push_back(a.at("file").get<std::string>());
        for (const auto& t : a.at("types")) {
            Class c;
            classes.push_back(mono_class(t, &c));
            parsed.push_back(std::move(c));
        }
    }
    ojson signatures = ojson::object();
    for (const char* name : {"GameManager", "ScoreManager", "DrumsPlayer"}) {
        const Class& c = find_by_name(parsed, name);
        size_t i = static_cast<size_t>(&c - parsed.data());
        const ojson& jc = classes[i];
        ojson s = ojson::object();
        s["name"] = jc["name"];
        s["typedef_index"] = jc["typedef_index"];
        s["base"] = jc["base"];
        ojson readable = ojson::array();
        for (const auto& f : jc["fields"])
            if (is_readable(f["name"].get<std::string>())) readable.push_back(f);
        s["readable_fields"] = readable;
        s["field_count"] = jc["fields"].size();
        s["method_count"] = jc["methods"].size();
        signatures[name] = s;
    }
    ojson facts = ojson::object();
    facts["game_version"] = version;
    facts["dump_file"] = join(files, ", ");
    facts["classes"] = classes;
    facts["signatures"] = signatures;
    std::string out_path = file_in(out_dir, "facts.json");
    write_file(out_path, facts.dump());
    const Class& gm = find_by_name(parsed, "GameManager");
    size_t readable_fields = 0;
    for (const Field& f : gm.fields)
        if (is_readable(f.name)) ++readable_fields;
    *summary = "classes: " + std::to_string(parsed.size()) + "\nGameManager: " + std::to_string(gm.fields.size()) +
               " fields, " + std::to_string(readable_fields) + " readable";
    return out_path;
}

}  // namespace ch_facts
