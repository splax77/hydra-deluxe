// An MCP server over stdio: the protocol and nothing else.
//
// A program registers its tools (name, description, input schema, handler)
// and calls run_stdio(). The library answers initialize, ping, tools/list and
// tools/call, accepts notifications/initialized, and writes one JSON-RPC 2.0
// message per line on stdout. It holds no tool and no rule of its own, and it
// links nothing of Hydra's: what a tool does, and what its text says, belong
// to the program that registers it.
//
// The message shapes follow the Python mcp package that serves Hydra's MCP
// servers today; mcp_server.cpp names the file and line each one was read
// from.

#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace mcp {

// What a tool call hands back. text becomes one text content block.
// is_error marks a failed call; the text then says what failed. structured,
// when not null, is sent as structuredContent beside the text.
struct ToolResult {
    std::string text;
    bool is_error = false;
    nlohmann::json structured;

    static ToolResult ok(std::string text);
    static ToolResult error(std::string text);
};

// A tool's handler gets the call's arguments object ({} when the call sent
// none). The library does not check the arguments against the schema; the
// handler reads and checks its own. A handler may run on any thread, and
// several may run at once, so a handler guards whatever state it shares. A
// handler that throws turns into a failed call whose text names the tool and
// the exception's message.
using ToolHandler = std::function<ToolResult(const nlohmann::json& arguments)>;

struct Tool {
    std::string name;
    std::string description;
    nlohmann::json input_schema;   // a JSON Schema object; sent as inputSchema
    nlohmann::json output_schema;  // sent as outputSchema when not null
    ToolHandler handler;
};

// What initialize reports about the server.
struct ServerInfo {
    std::string name;
    std::string version;
    std::string instructions;  // left out of the reply when empty
};

class Server {
public:
    explicit Server(ServerInfo info);

    // Register a tool. Throws std::invalid_argument for an empty or repeated
    // name, an input schema that is not an object, or a missing handler.
    // Register every tool before run_stdio(); the list is fixed from then on.
    void add_tool(Tool tool);

    // The reply to one parsed message, or nothing for a notification, a
    // response, or a message that is not JSON-RPC. tools/call runs its
    // handler here, on the calling thread.
    std::optional<nlohmann::json> reply_to(const nlohmann::json& message);

    // Serve on the process's stdin and stdout until stdin closes, then wait
    // for every tool call still running and return 0. While it serves, the
    // process's own stdout points at stderr and its stdin at the null device,
    // so stray prints and child processes that inherit them never reach the
    // protocol channel. Each tools/call runs on its own thread, so a long call
    // holds up no other message; it does hold up the return after stdin
    // closes, until its handler finishes. Returns 1, with a line on
    // stderr, if the standard handles cannot be taken over.
    int run_stdio();

    // One line on stderr, prefixed with the server's name; it reaches Claude
    // Code's MCP log.
    void log(std::string_view line) const;

private:
    nlohmann::json initialize_result(const nlohmann::json& params) const;
    nlohmann::json tools_list_result() const;
    nlohmann::json tools_call_result(const nlohmann::json& params) const;

    const Tool* find_tool(std::string_view name) const;

    ServerInfo info_;
    std::vector<Tool> tools_;  // in registration order, as tools/list sends them
    std::atomic<bool> initialized_{false};
};

// The protocol versions the initialize handshake can agree on, oldest first.
// A client that asks for one of them gets it; any other request gets the
// last. mcp_server.cpp names where the list was read.
inline constexpr std::array<std::string_view, 4> kHandshakeVersions = {
    "2024-11-05", "2025-03-26", "2025-06-18", "2025-11-25"};

}  // namespace mcp
