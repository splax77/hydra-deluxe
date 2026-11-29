#include "kit_session.h"

#include <mutex>

namespace ch_host {

namespace {

// The words the Python's kit tools replied with when no kit was there
// (kit_tools.py NOT_SET_UP).
constexpr const char* kNotSetUp = "the kit is not set up; call ch_kit_setup first";

struct Held {
    std::mutex request_lock;  // one request at a time on the agent
    std::mutex state_lock;    // guards the fields below
    std::unique_ptr<LiveSession> agent;
    std::optional<nlohmann::json> setup_reply;
    std::vector<KitBinding> bindings;
    bool checked = false;
};

Held& held() {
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
    Held& h = held();
    std::lock_guard<std::mutex> g(h.state_lock);
    if (!h.agent || !h.checked || !h.agent->alive()) throw KitNotReady(kNotSetUp);
    return *h.agent;
}

}  // namespace

bool kit_ready() {
    Held& h = held();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.agent && h.checked && h.agent->alive();
}

nlohmann::json kit_request(const nlohmann::json& message, const Cap& cap) {
    Held& h = held();
    std::lock_guard<std::mutex> one(h.request_lock);
    return ready_agent().request(message, cap);
}

void kit_listen(Listener listener) { ready_agent().listen(std::move(listener)); }

std::vector<KitBinding> kit_bindings() {
    Held& h = held();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.checked ? h.bindings : std::vector<KitBinding>{};
}

std::optional<nlohmann::json> kit_setup_reply() {
    Held& h = held();
    std::lock_guard<std::mutex> g(h.state_lock);
    return h.setup_reply;
}

std::optional<KitBinding> kit_binding_for_action(int action_id) {
    for (const auto& b : kit_bindings())
        if (b.action_id == action_id) return b;
    return std::nullopt;
}

namespace kit_owner {

void take(std::unique_ptr<LiveSession> agent, const nlohmann::json& setup_reply, bool checked) {
    Held& h = held();
    std::lock_guard<std::mutex> g(h.state_lock);
    h.agent = std::move(agent);
    h.setup_reply = setup_reply;
    h.bindings = bindings_of(setup_reply);
    h.checked = checked;
}

std::vector<std::string> teardown_lines(const nlohmann::json& message, const Cap& cap) {
    Held& h = held();
    std::lock_guard<std::mutex> one(h.request_lock);
    std::unique_ptr<LiveSession> agent;
    {
        std::lock_guard<std::mutex> g(h.state_lock);
        agent = std::move(h.agent);
        h.checked = false;
        h.bindings.clear();
    }
    if (!agent) return {kNotSetUp};
    std::vector<std::string> lines;
    try {
        nlohmann::json reply = agent->request(message, cap);
        lines.push_back("teardown: " + reply.dump());
    } catch (const std::exception& e) {
        lines.push_back(std::string("teardown failed: ") + e.what());
    }
    lines.push_back(agent->detach());
    return lines;
}

std::vector<std::string> open_lines() {
    Held& h = held();
    std::lock_guard<std::mutex> g(h.state_lock);
    if (!h.agent) return {};
    return {h.checked ? "the kit agent is attached and set up" : "the kit agent is attached, not yet checked"};
}

}  // namespace kit_owner

}  // namespace ch_host
