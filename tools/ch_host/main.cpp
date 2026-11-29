// ch_host.exe, the Clone Hero worker. ch_mcp.exe (front.cpp) starts it as its
// child and forwards every tool call to it over MCP on stdio.
//
// main.cpp holds no tool of the game. It runs every ToolFile linked into the
// exe (tools.h), adds ch_open_items, which the front's ch_reload asks before
// it swaps workers, and serves. The tool files are H1's, H2's and P1's.

#include <exception>
#include <string>
#include <vector>

#include "mcp_server.h"
#include "tools.h"

namespace ch_host {

namespace {

std::vector<const ToolFile*>& linked_files() {
    static std::vector<const ToolFile*> files;
    return files;
}

// ch_open_items' words for "nothing is open". front.cpp reads the same
// words; any other reply counts as something open, so a changed word refuses
// a reload instead of letting one through.
constexpr const char* kNothingOpen = "nothing open";

}  // namespace

void Registry::add_tool(mcp::Tool tool) { server_.add_tool(std::move(tool)); }

void Registry::add_open_items(OpenItemsReader reader) { readers_.push_back(std::move(reader)); }

std::vector<std::string> Registry::open_items() const {
    std::vector<std::string> lines;
    for (const OpenItemsReader& reader : readers_)
        for (std::string& line : reader()) lines.push_back(std::move(line));
    return lines;
}

ToolFile::ToolFile(const char* file_name, Add file_add) : name(file_name), add(file_add) {
    linked_files().push_back(this);
}

const std::vector<const ToolFile*>& tool_files() { return linked_files(); }

}  // namespace ch_host

int main() {
    mcp::Server server({"ch",
                        "1",
                        "Drive Clone Hero as text. See docs/agents/clone-hero-mcp.md."});
    ch_host::Registry registry(server);
    try {
        for (const ch_host::ToolFile* file : ch_host::tool_files()) {
            file->add(registry);
            server.log(std::string("tools added from ") + file->name);
        }
        server.add_tool(
            {"ch_open_items",
             "What the worker holds open, one line each: a run and its backup, an agent, the kit, the "
             "machine recorder, a play session, a watch or a trace. With none of them it says \"nothing "
             "open\". ch_stop closes them all.",
             nlohmann::json{{"type", "object"}, {"properties", nlohmann::json::object()}},
             nullptr,
             [&registry](const nlohmann::json&) {
                 const std::vector<std::string> lines = registry.open_items();
                 if (lines.empty()) return mcp::ToolResult::ok(ch_host::kNothingOpen);
                 std::string text;
                 for (const std::string& line : lines) text += (text.empty() ? "" : "\n") + line;
                 return mcp::ToolResult::ok(text);
             }});
    } catch (const std::exception& e) {
        server.log(std::string("the worker could not add its tools: ") + e.what());
        return 1;
    }
    return server.run_stdio();
}
