#include "kit_session.h"

#include <mutex>

namespace ch_host {

namespace {

// The words the Python's kit tools replied with when no kit was there
// (kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) NOT_SET_UP).
constexpr const char* kNotSetUp = "the kit is not set up; call ch_kit_setup first";

struct Held {
    std::mutex request_lock;  // one request at a time on the agent
    std::mutex state_lock;    // guards the fields below
    std::unique_ptr<LiveSession> agent;
    std::optional<nlohmann::json> setup_reply;
    std::vector<KitBinding> bindings;
    bool checked = false;
};

Held& held_store() {
    static Held h;
    return h;
}

std::vector<KitBinding> bindings_of(const nlohmann::json& reply) {
    std::vector<KitBinding> out;
    if (!reply.contains("maps") || !reply["maps"].is_array()) return out;
    for (const auto& m : reply["maps"]) {
        if (!m.contains("bindings") || !m["bindings"].is_array()) continue;
        for (const auto& b : m["bindings"]) {
            KitBinding k;
            k.element_id = b.value("element_id", 0);
            k.element_type = b.value("element_type", 0);
            k.action_id = b.value("action_id", 0);
            k.action_name = b.value("action_name", std::string());
            out.push_back(std::move(k));
        }
    }
    return out;
}

LiveSession& ready_agent() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    if (!h.agent || !h.checked || !h.agent->alive()) throw KitNotReady(kNotSetUp);
    return *h.agent;
}

}  // namespace

bool kit_ready() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.agent && h.checked && h.agent->alive();
}

nlohmann::json kit_request(const nlohmann::json& message, const Cap& cap) {
    Held& h = held_store();
    std::lock_guard<std::mutex> one(h.request_lock);
    return ready_agent().request(message, cap);
}

void kit_listen(Listener listener) { ready_agent().listen(std::move(listener)); }

std::vector<KitBinding> kit_bindings() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.checked ? h.bindings : std::vector<KitBinding>{};
}

std::optional<nlohmann::json> kit_setup_reply() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.setup_reply;
}

std::optional<KitBinding> kit_binding_for_action(int action_id) {
    for (const auto& b : kit_bindings())
        if (b.action_id == action_id) return b;
    return std::nullopt;
}

namespace kit_owner {

void hold(std::unique_ptr<LiveSession> agent) {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    h.agent = std::move(agent);
    h.setup_reply.reset();
    h.bindings.clear();
    h.checked = false;
}

void mark_ready(const nlohmann::json& setup_reply) {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    h.setup_reply = setup_reply;
    h.bindings = bindings_of(setup_reply);
    h.checked = h.agent != nullptr;
}

nlohmann::json owner_request(const nlohmann::json& message, const Cap& cap) {
    Held& h = held_store();
    std::lock_guard<std::mutex> one(h.request_lock);
    LiveSession* agent = nullptr;
    {
        std::lock_guard<std::mutex> g(h.state_lock);
        agent = h.agent.get();
    }
    if (agent == nullptr) throw KitNotReady(kNotSetUp);
    return agent->request(message, cap);
}

std::unique_ptr<LiveSession> release() {
    Held& h = held_store();
    std::lock_guard<std::mutex> one(h.request_lock);
    std::lock_guard<std::mutex> g(h.state_lock);
    h.checked = false;
    h.bindings.clear();
    return std::move(h.agent);
}

bool held() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.agent != nullptr;
}

std::optional<std::string> held_gone_reason() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    if (!h.agent || h.agent->alive()) return std::nullopt;
    return h.agent->gone_reason().value_or("None");
}

std::vector<std::string> open_lines() {
    Held& h = held_store();
    std::lock_guard<std::mutex> g(h.state_lock);
    if (!h.agent) return {};
    return {h.checked ? "the kit agent is attached and set up" : "the kit agent is attached, not yet checked"};
}

}  // namespace kit_owner

}  // namespace ch_host
