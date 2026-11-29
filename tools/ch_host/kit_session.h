// The one place a tool file of ch_host.exe reaches the live kit agent.
//
// The kit agent (kit.js) is the Frida agent ch_kit_setup loads into the game.
// It builds the virtual drum kit, presses its elements and answers reads. Only
// this file holds it. kit_tools.cpp starts and stops it; every other tool file
// (the menu driver, the play tools) posts messages to it and reads its replies
// through the functions below, never through a LiveSession of its own.
//
// One request runs at a time. A second caller waits for the first reply, so
// two tools never interleave their messages on the one agent.

#pragma once

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"

#include "session.h"
#include "waits.h"

namespace ch_host {

// One binding the kit's setup reply read back from the game's drum map: the
// kit element it binds and the game action it fires. The names are the
// game's own, as the setup reply writes them.
struct KitBinding {
    int element_id = 0;
    int element_type = 0;  // the reply's element_type: 0 an axis, 1 a button
    int action_id = 0;
    std::string action_name;
};

// Thrown by a kit request when no checked kit is there to take it. The text
// is the tool's reply line, such as "the kit is not set up; call
// ch_kit_setup first".
class KitNotReady : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// True once ch_kit_setup's reply passed every check (the kit id, the map and
// every binding), and until the kit is torn down or its agent detaches.
bool kit_ready();

// Posts `message` (a text `type`, no `id`) to the kit agent and returns its
// reply, id removed, waiting at most `cap`. The reply is the agent's own,
// key for key. Throws KitNotReady when kit_ready() is false, and ReadFailed
// as LiveSession::request does.
nlohmann::json kit_request(const nlohmann::json& message, const Cap& cap);

// Hands every payload the kit agent sends with no `id` (the play events, the
// watch's seen lines) to `listener`; an empty listener stops it. Throws
// KitNotReady as kit_request does.
void kit_listen(Listener listener);

// The bindings the last checked setup reply read back, in the reply's order.
// Empty when the kit is not ready.
std::vector<KitBinding> kit_bindings();

// The last setup reply whole, as the agent sent it; nullopt before a setup
// answered.
std::optional<nlohmann::json> kit_setup_reply();

// The element the checked setup binds to game action `action_id`, or nullopt
// when no binding fires it.
std::optional<KitBinding> kit_binding_for_action(int action_id);

// For kit_tools.cpp only: the setup and the teardown own the agent's life.
namespace kit_owner {

// Holds the started agent, not yet checked: kit_ready() stays false.
void hold(std::unique_ptr<LiveSession> agent);

// Marks the held agent's setup reply as checked: kit_ready() turns true and
// kit_bindings() gives the reply's bindings.
void mark_ready(const nlohmann::json& setup_reply);

// Posts `message` to the held agent whether or not it is ready, for the
// setup and the teardown themselves. Throws KitNotReady when none is held.
nlohmann::json owner_request(const nlohmann::json& message, const Cap& cap);

// Hands the held agent back and forgets it, so the caller tears it down and
// detaches it; nullptr when none is held. kit_ready() is false after.
std::unique_ptr<LiveSession> release();

// Whether an agent is held, ready or not.
bool held();

// Why the held agent is gone (its LiveSession::gone_reason) once it is no
// longer alive. Nullopt when none is held or the held one is alive; a dead one
// with no reason recorded gives "None", as the Python printed its None.
std::optional<std::string> held_gone_reason();

// One line while an agent is held (ch_open_items reads it), none otherwise.
std::vector<std::string> open_lines();

}  // namespace kit_owner

}  // namespace ch_host
