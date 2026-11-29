// How a tool file of ch_host.exe, the Clone Hero worker, adds its tools.
//
// Each tool file (kit_tools.cpp, menu_tools.cpp and the rest) holds one
// ToolFile at namespace scope. main.cpp runs every ToolFile's function once,
// before it serves, so the tool list is fixed for the worker's life. A file
// that holds something a reload must not drop (a run, a backup, an agent, the
// kit, a recorder, a watch) also adds an open-items reader: ch_open_items
// joins what every reader says, and ch_mcp's ch_reload refuses while any line
// comes back (Safety rule S2).
//
// Example, at namespace scope in a tool file:
//
//     const ch_host::ToolFile kFile("kit_tools", [](ch_host::Registry& r) {
//         r.add_tool({"ch_kit_status", "...", schema, nullptr, handler});
//         r.add_open_items([] { return kit_open_lines(); });
//     });

#pragma once

#include <functional>
#include <string>
#include <vector>

#include "mcp_server.h"

namespace ch_host {

// What one open-items reader says: one line per thing it holds open, none
// when it holds nothing.
using OpenItemsReader = std::function<std::vector<std::string>()>;

// What a ToolFile's function adds to.
class Registry {
public:
    explicit Registry(mcp::Server& server) : server_(server) {}

    // Throws as mcp::Server::add_tool does.
    void add_tool(mcp::Tool tool);
    void add_open_items(OpenItemsReader reader);

    // Every reader's lines, in the order the readers were added.
    std::vector<std::string> open_items() const;

private:
    mcp::Server& server_;
    std::vector<OpenItemsReader> readers_;
};

// One tool file's tools. `name` is the file's name, for the worker's log.
struct ToolFile {
    using Add = void (*)(Registry&);
    ToolFile(const char* name, Add add);

    const char* name;
    Add add;
};

// Every ToolFile linked into the exe, in no set order.
const std::vector<const ToolFile*>& tool_files();

}  // namespace ch_host
