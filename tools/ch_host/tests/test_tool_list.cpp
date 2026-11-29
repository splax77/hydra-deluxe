// The C++ Clone Hero server keeps the Python server's tool list (task TL1 of
// the CH1 plan, docs/plans/2026-11-28-clone-hero-in-cpp.md).
//
// The C++ list is the real tools/list reply of ch_mcp.exe run with the real
// ch_host.exe as its worker, as Claude Code starts them, so the worker's tool
// files and the front's own two tools are both read from the code that serves
// them. No case starts Clone Hero.
//
// The Python list is testdata/ch_runs/tool-lists/python-tools-list.json, saved
// by the main session from the running Python server. Its "about" line says
// which tools it leaves out and the user's answer that drops them.

// ch_test_child.h brings windows.h and the shared limit().
#include "ch_test_child.h"

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "doctest.h"
#include "json.hpp"
#include "waits.h"

using nlohmann::json;

namespace {

// One tool's parameter names and required parameters.
struct Params {
    std::set<std::string> names;
    std::set<std::string> required;
};

std::string comma_list(const std::set<std::string>& items) {
    std::string text;
    for (const std::string& item : items) text += (text.empty() ? "" : ", ") + item;
    return text.empty() ? "none" : text;
}

std::set<std::string> minus(const std::set<std::string>& a, const std::set<std::string>& b) {
    std::set<std::string> out;
    for (const std::string& item : a)
        if (!b.count(item)) out.insert(item);
    return out;
}

// Every message ch_mcp.exe wrote for initialize, then tools/list, with its
// input closed after them, so it answers both and exits. Its whole output is
// read to its end on a thread, so a long reply never fills the pipe.
std::vector<json> front_replies() {
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE in_read = nullptr, in_write = nullptr, out_read = nullptr, out_write = nullptr;
    REQUIRE(CreatePipe(&in_read, &in_write, &sa, 0));
    REQUIRE(CreatePipe(&out_read, &out_write, &sa, 0));
    SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    HANDLE err = nullptr;
    const HANDLE self = GetCurrentProcess();
    DuplicateHandle(self, GetStdHandle(STD_ERROR_HANDLE), self, &err, 0, TRUE, DUPLICATE_SAME_ACCESS);
    hydra::app::ChildStdio stdio{in_read, out_write, err};
    const HANDLE process = static_cast<HANDLE>(hydra::app::start_child_process(
        hydra::win32_path(std::string(CH_MCP_EXE)), {L"--", hydra::win32_path(std::string(CH_HOST_EXE))}, &stdio));
    CloseHandle(in_read);
    CloseHandle(out_write);
    if (err) CloseHandle(err);

    auto output = std::make_shared<std::string>();
    std::thread reader([out_read, output] {
        char chunk[65536];
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(out_read, chunk, static_cast<DWORD>(sizeof chunk), &got, nullptr) || got == 0) break;
            output->append(chunk, got);
        }
        CloseHandle(out_read);
    });

    const std::vector<json> requests = {
        json{{"jsonrpc", "2.0"},
             {"id", 1},
             {"method", "initialize"},
             {"params",
              {{"protocolVersion", "2025-06-18"},
               {"capabilities", json::object()},
               {"clientInfo", {{"name", "test_tool_list"}, {"version", "1"}}}}}},
        json{{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}},
        json{{"jsonrpc", "2.0"}, {"id", 2}, {"method", "tools/list"}, {"params", json::object()}},
    };
    for (const json& message : requests) {
        const std::string line = message.dump() + "\n";
        DWORD wrote = 0;
        CHECK(WriteFile(in_write, line.data(), static_cast<DWORD>(line.size()), &wrote, nullptr));
    }
    CloseHandle(in_write);

    // The front's own exit gives its worker FRONT_EXIT_CAP_S.
    const ch_host::Cap cap = ch_test::limit("FRONT_EXIT_CAP_S");
    const ch_host::Cap poll = ch_test::limit("FRONT_POLL_S");
    const auto exited = [process] { return WaitForSingleObject(process, 0) == WAIT_OBJECT_0; };
    const ch_host::WaitResult r = ch_host::wait_capped(cap, exited, nullptr, &poll);
    if (r.capped()) TerminateProcess(process, 1);
    reader.join();
    CloseHandle(process);
    REQUIRE_MESSAGE(!r.capped(), r.cap_line());

    std::vector<json> replies;
    size_t start = 0;
    for (size_t end = output->find('\n'); end != std::string::npos; end = output->find('\n', start)) {
        std::string line = output->substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) replies.push_back(json::parse(line));
    }
    return replies;
}

// The C++ server's tools, read from the front's tools/list reply.
std::map<std::string, Params> cpp_tools(json* schemas) {
    json list;
    for (const json& reply : front_replies())
        if (reply.contains("id") && reply["id"] == 2) list = reply;
    REQUIRE_MESSAGE(list.contains("result"), "ch_mcp gave no tools/list result: ", list.dump());
    std::map<std::string, Params> tools;
    for (const json& tool : list.at("result").at("tools")) {
        const std::string name = tool.at("name").get<std::string>();
        const json schema = tool.value("inputSchema", json::object());
        const json properties = schema.value("properties", json::object());
        const json required = schema.value("required", json::array());
        Params p;
        for (const auto& [param, _] : properties.items()) p.names.insert(param);
        for (const json& r : required) p.required.insert(r.get<std::string>());
        tools[name] = p;
        (*schemas)[name] = schema;
    }
    return tools;
}

// The Python server's tools, from the saved list.
std::map<std::string, Params> python_tools() {
    const std::filesystem::path path =
        std::filesystem::u8path(CH_RUNS_DIR) / "tool-lists" / "python-tools-list.json";
    const json doc = json::parse(hydra::read_file_text(path.u8string()));
    std::map<std::string, Params> tools;
    for (const auto& [name, tool] : doc.at("tools").items()) {
        Params p;
        for (const json& param : tool.at("params")) p.names.insert(param.get<std::string>());
        for (const json& r : tool.at("required")) p.required.insert(r.get<std::string>());
        tools[name] = p;
    }
    return tools;
}

// The one allowance: Python parameters the C++ server drops by the user's
// answer. Answer 5 of the CH1 plan ("The user's answers that bind this plan",
// docs/plans/2026-11-28-clone-hero-in-cpp.md) is "Drop them": "The Star
// Power report drops its meter lines." In the Python ch_sp_compare,
// resolution and sp_bar_ticks fed only the sp_max line, and width only chose
// the amount and maximum columns that the phrase-rise and sp_max lines read
// (sp_compare._compare_into in tools/ch_probe/experiments/sp_compare.py (removed; git show b205e16ed:tools/ch_probe/experiments/sp_compare.py)).
const std::map<std::string, std::set<std::string>>& dropped_by_answer() {
    static const std::map<std::string, std::set<std::string>> dropped = {
        {"ch_sp_compare", {"resolution", "width", "sp_bar_ticks"}},
    };
    return dropped;
}

}  // namespace

TEST_CASE("TL1: the C++ server lists the Python server's tools, each with the same parameters") {
    json schemas = json::object();
    const std::map<std::string, Params> cpp = cpp_tools(&schemas);
    const std::map<std::string, Params> python = python_tools();
    REQUIRE_FALSE(python.empty());

    std::set<std::string> cpp_names, python_names;
    for (const auto& [name, _] : cpp) cpp_names.insert(name);
    for (const auto& [name, _] : python) python_names.insert(name);
    CHECK_MESSAGE(minus(python_names, cpp_names).empty(),
                  "tools the Python server lists and the C++ one does not: ", comma_list(minus(python_names, cpp_names)));
    CHECK_MESSAGE(minus(cpp_names, python_names).empty(),
                  "tools the C++ server lists and the Python one does not: ", comma_list(minus(cpp_names, python_names)));

    // Plain names, not structured bindings: INFO captures them in a lambda,
    // which C++17 does not allow for a binding.
    for (const auto& entry : python) {
        const std::string& name = entry.first;
        Params py = entry.second;
        const auto found = cpp.find(name);
        if (found == cpp.end()) continue;
        const Params& c = found->second;
        INFO("tool ", name);
        const auto dropped = dropped_by_answer().find(name);
        if (dropped != dropped_by_answer().end()) {
            // Each dropped name is one the Python server takes, so the
            // allowance never outlives the parameter it names.
            CHECK_MESSAGE(minus(dropped->second, py.names).empty(), "dropped parameters the Python server does not take: ",
                          comma_list(minus(dropped->second, py.names)));
            py.names = minus(py.names, dropped->second);
            py.required = minus(py.required, dropped->second);
        }
        CHECK_MESSAGE(minus(py.names, c.names).empty(),
                      "parameters only the Python server takes: ", comma_list(minus(py.names, c.names)));
        CHECK_MESSAGE(minus(c.names, py.names).empty(),
                      "parameters only the C++ server takes: ", comma_list(minus(c.names, py.names)));
        CHECK_MESSAGE(minus(py.required, c.required).empty(),
                      "required only by the Python server: ", comma_list(minus(py.required, c.required)));
        CHECK_MESSAGE(minus(c.required, py.required).empty(),
                      "required only by the C++ server: ", comma_list(minus(c.required, py.required)));
    }
}

TEST_CASE("TL1: every C++ tool that takes a folder takes exactly one, as one path (S14)") {
    // S14 is docs/agents/clone-hero-mcp.md's "Nothing runs over the user's
    // song library" line, which names the song folder and the chart folder.
    json schemas = json::object();
    (void)cpp_tools(&schemas);
    REQUIRE_FALSE(schemas.empty());
    int folder_tools = 0;
    for (auto it = schemas.cbegin(); it != schemas.cend(); ++it) {
        const std::string name = it.key();
        const json& schema = it.value();
        const json properties = schema.value("properties", json::object());
        std::vector<std::string> folders;
        for (const auto& [param, _] : properties.items())
            if (param.find("folder") != std::string::npos) folders.push_back(param);
        if (folders.empty()) continue;
        ++folder_tools;
        INFO("tool ", name);
        CHECK(folders.size() == 1);
        for (const std::string& param : folders) {
            INFO("parameter ", param);
            CHECK(properties.at(param).value("type", std::string()) == "string");
        }
    }
    CHECK(folder_tools > 0);
}
