// See tools.h. Both ch_host and ch_host_tests link this file, so a tool file's
// ToolFile builds and links in either.

#include "tools.h"

#include <utility>

namespace ch_host {

namespace {

std::vector<const ToolFile*>& linked_files() {
    static std::vector<const ToolFile*> files;
    return files;
}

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
