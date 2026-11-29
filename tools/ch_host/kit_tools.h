// The kit tools of ch_host.exe (kit_tools.cpp): the messages they send the
// kit agent and the lines they make of its replies. Port of
// tools/ch_mcp/kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)'s KitTools. The tools themselves register through
// kit_tools.cpp's ToolFile; this header is for the tests, which call the
// functions below on kept replies of real runs.
//
// `facts` is a parsed kit_facts.json (play_message.h's read_json and
// kit_fact). Every number a function sends or waits on is read by name from
// run_limits.json or kit_facts.json; none is typed here.

#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"

namespace ch_host::kit {

// ---- setup and teardown -----------------------------------------------------------

std::vector<std::string> placeholder_tags(const nlohmann::json& facts);
nlohmann::json setup_message(const nlohmann::json& facts, const std::string& player);
nlohmann::json teardown_message(const nlohmann::json& facts);

std::optional<std::string> devices_problem(const nlohmann::json& reply, const nlohmann::json& facts);
std::string placeholder_ids(const nlohmann::json& reply);
std::optional<std::string> kit_id_problem(const nlohmann::json& reply, const nlohmann::json& facts);
std::vector<std::string> map_problems(const nlohmann::json& maps, const nlohmann::json& facts);
std::vector<std::string> binding_problems(const nlohmann::json& maps, const nlohmann::json& facts);
std::vector<std::string> setup_lines(const nlohmann::json& reply, const nlohmann::json& facts);

// What ch_kit_setup decides from one setup reply: its lines, and whether the
// kit is ready. A setup that is not ready is torn down at once (S8).
struct SetupVerdict {
    std::vector<std::string> lines;
    bool ready = false;
};

SetupVerdict check_setup(const nlohmann::json& reply, const nlohmann::json& facts);

// The message ch_kit_setup sends next after `reply`: the teardown when the
// setup is refused, none when the kit is ready.
std::optional<nlohmann::json> next_after_setup(const nlohmann::json& reply, const nlohmann::json& facts);

std::vector<std::string> teardown_reply_lines(const nlohmann::json& reply);

// The lines of an agent error reply's `fault`, none when it holds none.
std::vector<std::string> fault_lines(const std::optional<nlohmann::json>& reply);

// ---- ch_kit_press -----------------------------------------------------------------

// A kit request refused before anything was sent; the text says why.
class KitRefused : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The names the kit can press: KIT_ELEMENTS's keys in kit_facts.json.
std::vector<std::string> item_names(const nlohmann::json& facts);

// `items` (a comma list as text, or a list of texts) as KIT_ELEMENTS names,
// in order, each once; a name may carry the kit: prefix. Throws KitRefused
// naming an unknown item, or when none is given.
std::vector<std::string> parse_items(const nlohmann::json& items, const nlohmann::json& facts);

// `read` (null, a comma list as text, or a list of texts) as game action
// names, each once, in order. Throws KitRefused for an entry that is not text.
std::vector<std::string> parse_actions(const nlohmann::json& read);

// The press message for the KIT_ELEMENTS `names`, held `hold_frames` frames.
// `value` is the axis value of the pads and the kick; nullopt presses them
// as plain gems (play_message.h's pad_axis). An element with a strength is
// written at it whatever `value` says. `read` goes in only when it names
// some actions. `press_cap_s` is the cap the agent is told (KIT_PRESS_CAP_S).
nlohmann::json press_message(const std::vector<std::string>& names, const nlohmann::json& facts, int hold_frames,
                             bool rewrite, bool on_main, const std::vector<std::string>& read,
                             std::optional<double> value, double press_cap_s);

// What a press reply lacks, as words that follow "the kit's reply to the
// press", or nullopt when it holds the press log's kit columns (and, for a
// press of more than one group, a `groups` entry per group holding them).
std::optional<std::string> reply_gap(const nlohmann::json& reply, int groups);

// A press reply's read-back, one line per change; none when the press asked
// for no read.
std::vector<std::string> seen_lines(const nlohmann::json& reply);

// ch_kit_press's lines for a reply reply_gap passed. `show_flags` is true
// when the caller gave rewrite or on_main.
std::vector<std::string> press_lines(const std::vector<std::string>& names, const nlohmann::json& facts,
                                     int hold_frames, const nlohmann::json& reply, bool show_flags,
                                     std::optional<double> value);

// What one kit press did: whether it went out, and its reply text (the press
// lines, or the refusal or failure).
struct PressResult {
    bool sent = false;
    std::string text;
};

// The press ch_kit_press makes, for the menu driver (menu_tools.cpp) as well:
// `args` holds ch_kit_press's arguments (`items`, and optionally
// `hold_frames`, `rewrite`, `on_main`, `read` and `value`). It takes the kit
// tools' lock itself, so a caller never holds it. Refused, with nothing
// sent, while the kit is not set up or a play session runs.
PressResult press_items(const nlohmann::json& args);

// The words the kit tools refuse with while a play session runs.
extern const char* const kPlayRunning;

// ---- the kit for another tool (ch_run_chart) ----------------------------------------

// The built kit agent ch_kit_setup loads, for a run's builds record.
std::string kit_agent_path();

// What setup_for_run did: whether this call built the kit, and ch_kit_setup's
// reply. A kit already set up is refused and left as it is, so `built` is
// false then; a setup that failed has torn its own kit down.
struct RunSetup {
    bool built = false;
    std::string text;
};

// ch_kit_setup for ch_run_chart, on `player` (none means KIT_PLAYER), ported
// from KitTools.setup_for_run in tools/ch_mcp/kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py). It takes the kit
// tools' lock itself. The play's cap is not taken here: the play message's
// own cap goes with that message (play_tools.cpp's PlayPlan).
RunSetup setup_for_run(const std::optional<std::string>& player);

// ch_kit_teardown whole: refused while a play session runs (play_tools.h's
// play_running), else the teardown's lines and the kit agent's detach. It
// takes the kit tools' lock itself.
std::string teardown();

// ---- ch_kit_watch and ch_kit_status -----------------------------------------------

// The watch message for `seconds`, with the cap the agent gives up at:
// `seconds` plus `press_cap_s` (KIT_PRESS_CAP_S).
nlohmann::json watch_message(double seconds, double press_cap_s);

// The watch reply as lines. Only a reply that sampled at least one tick on at
// least one reader and counted no true read says no key reached a player.
std::vector<std::string> watch_lines(const nlohmann::json& reply);

// ch_kit_status's lines from two status replies `seconds` apart.
std::vector<std::string> status_lines(const nlohmann::json& first, const nlohmann::json& second, double seconds,
                                      const nlohmann::json& facts);

// ---- ch_kit_frame_probe -----------------------------------------------------------

// The game action the probe's pad (kit_tools.cpp's kFrameProbeItem) is bound
// to in KIT_BINDINGS: the action the probe reads back each frame.
std::string frame_probe_action(const nlohmann::json& facts);

// The words a frame probe may write its press at.
const std::vector<std::string>& frame_probe_write_ats();

nlohmann::json frame_probe_message(double seconds, unsigned long long clock_addr, const std::string& write_at,
                                   const nlohmann::json& facts, int hold_frames, double press_cap_s);

// The probe reply judged against its pass line: the report's lines, ending
// with one PASS or FAIL line. `saved_line` says where the reply was saved.
std::vector<std::string> frame_probe_lines(const nlohmann::json& reply, unsigned long long clock_addr,
                                           const std::string& saved_line, const std::string& write_at,
                                           const nlohmann::json& facts);

// Saves `reply` whole to a new frame_probe-<n>.json in `folder` and returns
// the line that says where it went, or why it was not saved.
std::string save_frame_probe(const nlohmann::json& reply, const std::string& folder);

}  // namespace ch_host::kit
