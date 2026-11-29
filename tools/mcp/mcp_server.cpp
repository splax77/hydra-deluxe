// The MCP protocol over stdio; see mcp_server.h for what it does and does not
// hold.
//
// Every message shape here was read from the Python mcp package that serves
// tools/ch_mcp (installed under
// site-packages/mcp and site-packages/mcp_types). Each comment names the file
// and line, so a later reader can check a shape against its source.

#include "mcp_server.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <fcntl.h>
#include <io.h>
#include <share.h>

namespace mcp {

namespace {

using nlohmann::json;

// JSON-RPC error codes: mcp_types/jsonrpc.py:100 and :103.
constexpr int kMethodNotFound = -32601;
constexpr int kInvalidParams = -32602;

json error_reply(const json& id, int code, std::string message, json data) {
    return json{{"jsonrpc", "2.0"},
                {"id", id},
                {"error", {{"code", code}, {"message", std::move(message)}, {"data", std::move(data)}}}};
}

// A params object the mcp package's validation refuses is answered with
// INVALID_PARAMS, the message below and empty data
// (mcp/shared/jsonrpc_dispatcher.py:104-105).
json invalid_params(const json& id) {
    return error_reply(id, kInvalidParams, "Invalid request parameters", "");
}

json result_reply(const json& id, json result) {
    return json{{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}};
}

bool is_string_field(const json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string();
}

// One message as one line. Text a handler built that is not valid UTF-8 is
// replaced, not thrown, so a bad byte costs a character and not the reply.
std::string to_line(const json& message) {
    return message.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
}

}  // namespace

ToolResult ToolResult::ok(std::string text) {
    ToolResult result;
    result.text = std::move(text);
    return result;
}

ToolResult ToolResult::error(std::string text) {
    ToolResult result;
    result.text = std::move(text);
    result.is_error = true;
    return result;
}

Server::Server(ServerInfo info) : info_(std::move(info)) {}

void Server::add_tool(Tool tool) {
    if (tool.name.empty()) throw std::invalid_argument("mcp: a tool needs a name");
    if (find_tool(tool.name) != nullptr) throw std::invalid_argument("mcp: tool " + tool.name + " is registered twice");
    if (!tool.input_schema.is_object())
        throw std::invalid_argument("mcp: tool " + tool.name + " has an input schema that is not an object");
    if (!tool.handler) throw std::invalid_argument("mcp: tool " + tool.name + " has no handler");
    tools_.push_back(std::move(tool));
}

const Tool* Server::find_tool(std::string_view name) const {
    for (const Tool& tool : tools_)
        if (tool.name == name) return &tool;
    return nullptr;
}

void Server::log(std::string_view line) const {
    const std::string text = info_.name + ": " + std::string(line) + "\n";
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fflush(stderr);
}

// The initialize result (mcp/server/runner.py:428-444). The version is the
// client's when the handshake knows it, else the newest
// (mcp/server/runner.py:421-426, with the list from
// mcp_types/version.py:33-38 and :53). Only the tools capability is declared,
// with listChanged false, because the tool list never changes after
// run_stdio() starts (mcp/server/lowlevel/server.py:616-618).
json Server::initialize_result(const json& params) const {
    const std::string asked = params.at("protocolVersion").get<std::string>();
    std::string version(kHandshakeVersions.back());
    for (const std::string_view known : kHandshakeVersions)
        if (asked == known) version = asked;
    json result = {{"protocolVersion", version},
                   {"capabilities", {{"tools", {{"listChanged", false}}}}},
                   {"serverInfo", {{"name", info_.name}, {"version", info_.version}}}};
    if (!info_.instructions.empty()) result["instructions"] = info_.instructions;
    return result;
}

// The tools/list result: every tool, in one page with no nextCursor
// (tools/ch_mcp/front.py:233-235 (removed; git show b205e16ed:tools/ch_mcp/front.py) reads the same shape from its worker).
json Server::tools_list_result() const {
    json tools = json::array();
    for (const Tool& tool : tools_) {
        json entry = {{"name", tool.name}, {"description", tool.description}, {"inputSchema", tool.input_schema}};
        if (!tool.output_schema.is_null()) entry["outputSchema"] = tool.output_schema;
        tools.push_back(std::move(entry));
    }
    return json{{"tools", std::move(tools)}};
}

// The tools/call result. A failed call is still a result, with isError true
// and its words as text (mcp/server/mcpserver/server.py:456). An unknown tool
// is a failed call that names it (mcp/server/mcpserver/tools/tool_manager.py:85).
// A handler that throws becomes a failed call that names the tool
// (mcp/server/mcpserver/tools/base.py:156 and :210).
json Server::tools_call_result(const json& params) const {
    const std::string name = params.at("name").get<std::string>();
    ToolResult result;
    if (const Tool* tool = find_tool(name); tool == nullptr) {
        result = ToolResult::error("Unknown tool: " + name);
    } else {
        const auto args = params.find("arguments");
        const json arguments = (args == params.end() || args->is_null()) ? json::object() : *args;
        try {
            result = tool->handler(arguments);
        } catch (const std::exception& e) {
            result = ToolResult::error("Error executing tool " + name + ": " + e.what());
        } catch (...) {
            result = ToolResult::error("Error executing tool " + name);
        }
    }
    json reply = {{"content", json::array({{{"type", "text"}, {"text", result.text}}})},
                  {"isError", result.is_error}};
    if (!result.structured.is_null()) reply["structuredContent"] = result.structured;
    return reply;
}

// The order of checks follows mcp/server/runner.py:193-217: an unknown method
// is METHOD_NOT_FOUND whatever the handshake state; initialize answers at
// once; any other method waits for the handshake, except ping
// (mcp/server/runner.py:92). The handshake counts as done once initialize
// has been answered or notifications/initialized has arrived
// (mcp/server/connection.py:333-337).
std::optional<json> Server::reply_to(const json& message) {
    if (!message.is_object()) {
        log("dropped a message that is not a JSON object");
        return std::nullopt;
    }
    const auto method_it = message.find("method");
    if (method_it == message.end()) return std::nullopt;  // a response; this server asks nothing
    if (!method_it->is_string()) {
        log("dropped a message whose method is not a string");
        return std::nullopt;
    }
    const std::string method = method_it->get<std::string>();
    const auto id_it = message.find("id");
    if (id_it == message.end()) {
        // A notification gets no reply. Only notifications/initialized changes
        // anything (mcp/server/runner.py:263-267); the rest are dropped.
        if (method == "notifications/initialized") initialized_ = true;
        return std::nullopt;
    }
    const json& id = *id_it;
    const auto params_it = message.find("params");
    const json params = (params_it == message.end() || params_it->is_null()) ? json::object() : *params_it;

    const bool known = method == "initialize" || method == "ping" || method == "tools/list" || method == "tools/call";
    if (!known) return error_reply(id, kMethodNotFound, "Method not found", method);
    if (!params.is_object()) return invalid_params(id);

    if (method == "initialize") {
        // The fields InitializeRequestParams requires
        // (mcp_types/_types.py:515-524, with Implementation at :269-272).
        const auto caps = params.find("capabilities");
        const auto client = params.find("clientInfo");
        if (!is_string_field(params, "protocolVersion") || caps == params.end() || !caps->is_object() ||
            client == params.end() || !client->is_object() || !is_string_field(*client, "name") ||
            !is_string_field(*client, "version"))
            return invalid_params(id);
        json result = initialize_result(params);
        log("the client offered protocol " + params.at("protocolVersion").get<std::string>() +
            "; this connection runs " + result.at("protocolVersion").get<std::string>());
        initialized_ = true;
        return result_reply(id, std::move(result));
    }
    if (method == "ping") return result_reply(id, json::object());
    if (!initialized_) return invalid_params(id);  // mcp/server/runner.py:211-213
    if (method == "tools/list") return result_reply(id, tools_list_result());

    // tools/call: name is a string, arguments an object or absent
    // (mcp_types/_types.py:1449-1451).
    const auto args = params.find("arguments");
    if (!is_string_field(params, "name") || (args != params.end() && !args->is_null() && !args->is_object()))
        return invalid_params(id);
    return result_reply(id, tools_call_result(params));
}

namespace {

// The protocol's own copies of stdin and stdout, taken before the process's
// standard handles are pointed elsewhere (the same diversion
// mcp/server/stdio.py:165-179 makes).
struct Wire {
    HANDLE in = INVALID_HANDLE_VALUE;
    HANDLE out = INVALID_HANDLE_VALUE;
};

bool duplicate(HANDLE source, HANDLE* copy) {
    const HANDLE self = GetCurrentProcess();
    return source != nullptr && source != INVALID_HANDLE_VALUE &&
           DuplicateHandle(self, source, self, copy, 0, FALSE, DUPLICATE_SAME_ACCESS) != 0;
}

// Point the process's stdout at stderr and its stdin at the null device, for
// the CRT's file descriptors and for the Win32 standard handles both. Returns
// what could not be moved, empty when all of it moved.
std::string divert_standard_handles() {
    std::string failed;
    std::fflush(stdout);
    if (_dup2(_fileno(stderr), _fileno(stdout)) != 0) failed += " stdout's descriptor;";
    if (SetStdHandle(STD_OUTPUT_HANDLE, GetStdHandle(STD_ERROR_HANDLE)) == 0) failed += " stdout's handle;";
    int null_fd = -1;
    if (_sopen_s(&null_fd, "NUL", _O_RDONLY | _O_BINARY, _SH_DENYNO, 0) != 0) null_fd = -1;
    if (null_fd < 0 || _dup2(null_fd, _fileno(stdin)) != 0) failed += " stdin's descriptor;";
    if (null_fd >= 0) _close(null_fd);
    // The Win32 handle follows the descriptor, which now reads the null device.
    const intptr_t null_in = _get_osfhandle(_fileno(stdin));
    if (null_in == -1 || SetStdHandle(STD_INPUT_HANDLE, reinterpret_cast<HANDLE>(null_in)) == 0)
        failed += " stdin's handle;";
    return failed;
}

class LineWriter {
public:
    explicit LineWriter(HANDLE out) : out_(out) {}

    // One whole line under the lock, so replies from several threads never
    // interleave. A closed pipe is reported once and then ignored: the read
    // side sees the client go and ends the run.
    void write(const std::string& line, const Server& server) {
        std::lock_guard<std::mutex> hold(lock_);
        if (broken_) return;
        size_t done = 0;
        while (done < line.size()) {
            const size_t left = line.size() - done;
            // WriteFile takes a DWORD count, so a longer line goes in pieces.
            const DWORD chunk = static_cast<DWORD>(std::min<size_t>(left, std::numeric_limits<DWORD>::max()));
            DWORD wrote = 0;
            if (WriteFile(out_, line.data() + done, chunk, &wrote, nullptr) == 0 || wrote == 0) {
                broken_ = true;
                server.log("stdout closed (Windows error " + std::to_string(GetLastError()) +
                           "); no further replies are written");
                return;
            }
            done += wrote;
        }
    }

private:
    HANDLE out_;
    std::mutex lock_;
    bool broken_ = false;
};

// One tools/call thread, and whether it has finished, so finished ones are
// joined as the run goes and not only at its end.
struct Call {
    std::thread thread;
    std::shared_ptr<std::atomic<bool>> finished;
};

void join_finished(std::vector<Call>& calls) {
    for (auto it = calls.begin(); it != calls.end();) {
        if (it->finished->load()) {
            it->thread.join();
            it = calls.erase(it);
        } else {
            ++it;
        }
    }
}

bool is_tools_call_request(const nlohmann::json& message) {
    if (!message.is_object() || !message.contains("id")) return false;
    const auto method = message.find("method");
    return method != message.end() && method->is_string() && *method == "tools/call";
}

}  // namespace

int Server::run_stdio() {
    Wire wire;
    if (!duplicate(GetStdHandle(STD_INPUT_HANDLE), &wire.in) ||
        !duplicate(GetStdHandle(STD_OUTPUT_HANDLE), &wire.out)) {
        log("could not take over stdin and stdout (Windows error " + std::to_string(GetLastError()) +
            "); not serving");
        return 1;
    }
    if (const std::string failed = divert_standard_handles(); !failed.empty())
        log("could not divert" + failed + " stray output there may reach the protocol channel");

    LineWriter writer(wire.out);
    std::vector<Call> calls;

    const auto handle = [&](std::string line) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) return;
        json message = json::parse(line, nullptr, false);
        if (message.is_discarded()) {
            // mcp/server/stdio.py:188-192 passes a line that fails to parse on
            // as an error, and the dispatcher drops it with a log line
            // (mcp/shared/jsonrpc_dispatcher.py:555-558); no reply is sent.
            log("dropped a line that is not JSON: " + line.substr(0, 200));
            return;
        }
        if (is_tools_call_request(message)) {
            // On its own thread, as mcp/server/mcpserver/utilities/func_metadata.py:164
            // runs a tool, so a long call holds up no other message.
            join_finished(calls);
            auto finished = std::make_shared<std::atomic<bool>>(false);
            std::thread thread([this, &writer, finished, message = std::move(message)] {
                if (const auto reply = reply_to(message)) writer.write(to_line(*reply), *this);
                finished->store(true);
            });
            calls.push_back(Call{std::move(thread), std::move(finished)});
            return;
        }
        if (const auto reply = reply_to(message)) writer.write(to_line(*reply), *this);
    };

    std::string pending;
    char buffer[65536];
    for (;;) {
        DWORD got = 0;
        if (ReadFile(wire.in, buffer, static_cast<DWORD>(sizeof(buffer)), &got, nullptr) == 0 || got == 0) break;
        pending.append(buffer, got);
        size_t start = 0;
        for (size_t end = pending.find('\n'); end != std::string::npos; end = pending.find('\n', start)) {
            handle(pending.substr(start, end - start));
            start = end + 1;
        }
        pending.erase(0, start);
    }
    if (!pending.empty()) handle(std::move(pending));

    for (Call& call : calls) call.thread.join();
    CloseHandle(wire.in);
    CloseHandle(wire.out);
    return 0;
}

}  // namespace mcp
