// ch_host.exe, the Clone Hero worker. ch_mcp.exe (front.cpp) starts it as its
// child and forwards every tool call to it over MCP on stdio.
//
// main.cpp holds no tool of the game. It runs every ToolFile linked into the
// exe (tools.h), adds ch_open_items, which the front's ch_reload asks before
// it swaps workers, and serves. The tool files are H1's, H2's and P1's.
//
// Given a command first (play-message or dry-run, play_message.h, or
// write-stamp, agent_stamp.h), it runs that command instead and never serves.

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "agent_stamp.h"
#include "core/winstr.h"
#include "mcp_server.h"
#include "play_message.h"
#include "tools.h"

namespace ch_host {

namespace {

// ch_open_items' words for "nothing is open". front.cpp reads the same
// words; any other reply counts as something open, so a changed word refuses
// a reload instead of letting one through.
constexpr const char* kNothingOpen = "nothing open";

// `ch_host write-stamp <agent .js>`: writes the build stamp beside a just-built
// agent (write_stamp). The agent build scripts in tools/ch_mcp/agent/package.json
// run it after each frida-compile. Prints the stamp's path and exits 0, or
// prints a refusal line and exits 2, as play-message does.
int write_stamp_command(const std::vector<std::string>& args) {
    try {
        if (args.size() != 1) throw StampError("give one argument, the built agent .js to stamp");
        const std::string path = write_stamp(args[0]);
        std::printf("build stamp: %s\n", path.c_str());
        return 0;
    } catch (const std::exception& e) {
        std::printf("%s\n", refusal_line(std::string("build stamp not written: ") + e.what()).c_str());
        return 2;
    }
}

}  // namespace

}  // namespace ch_host

int main() {
    const std::vector<std::string> argv = hydra::utf8_argv();
    if (argv.size() >= 2 && (argv[1] == "play-message" || argv[1] == "dry-run")) {
        const std::vector<std::string> rest(argv.begin() + 2, argv.end());
        return argv[1] == "play-message" ? ch_host::play_message_command(rest) : ch_host::dry_run_command(rest);
    }
    if (argv.size() >= 2 && argv[1] == "write-stamp")
        return ch_host::write_stamp_command(std::vector<std::string>(argv.begin() + 2, argv.end()));

    // The worker's instructions name each of its tools. The front (front.cpp)
    // adds its own sentence for ch_reload and ch_call.
    mcp::Server server(
        {"ch", "1",
         "Drive Clone Hero as text, with nobody at the keyboard and the game window"
         " never brought to the front. ch_start checks the machine is quiet (about 6 s,"
         " and it can refuse), starts a machine recorder beside the run, backs up the"
         " Rewired registry key, sets settings.ini's pause_on_focus_lost line for the"
         " run, then launches the game minimized (with a song folder"
         " the bot plays it, or with human=True a human player on the virtual kit;"
         " with none the game opens at its menu); ch_stop closes it"
         " and puts the key back. No file in the game's folders is backed up or"
         " restored: settings.ini keeps the run's line (ch_start with frame_multiplier"
         " sets simulated_frame_multiplier the same way), and scorestats.json and the"
         " game's other saves stay as the game left them. ch_status shows the run, its"
         " backup and the machine recorder, and ch_open_items says what the worker holds"
         " open. ch_attach, ch_state, ch_snapshot and ch_menu read the game through"
         " Frida, and ch_detach lets go of it; ch_trace_start, ch_notes and ch_trace_stop"
         " trace each note the player hits, and ch_method_watch_start and"
         " ch_method_watch_stop list the calls of the methods start_candidates.json names."
         " Every press and every menu step goes through the virtual kit inside"
         " the game. ch_kit_setup builds the kit after ch_attach and switches Rewired's"
         " keyboard and mouse off for the run, so the user's own keys and mouse reach"
         " no player. ch_kit_press presses the kit's pads, kick, Start and Select, ch_open_song"
         " walks the menus to a song with it (the route for a day human=True breaks),"
         " ch_play_chart plays a chart on it, ch_play_status and ch_play_stop follow and"
         " end that play, ch_run_chart does the attach, the setup, the Star Power watch"
         " and the play in one call, ch_kit_status and ch_kit_watch read the kit,"
         " ch_kit_frame_probe presses one pad while the kit logs each frame and reports"
         " it, and ch_kit_teardown takes the kit away and switches the keyboard and mouse"
         " back (ch_stop does too). ch_sp reads Star Power; ch_sp_watch_start,"
         " ch_sp_watch_status and ch_sp_watch_stop log it through a song, ch_sp_between"
         " reads that log between two times, and ch_sp_compare runs hydra_replay"
         " ch-sp-compare on it. ch_install_chart copies one chart into the probe song"
         " folder. ch_wait_stats waits for the game's new stats and copies"
         " scorestats.json, ch_stats prints a copy, and ch_compare runs hydra_replay"
         " ch-compare on a copy and a score JSON."
         " See docs/agents/clone-hero-mcp.md."});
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
