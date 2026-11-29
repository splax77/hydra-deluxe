// Tests of the kit tools' messages and lines (kit_tools.h), on kit_facts.json
// and on kit replies kept from real runs under testdata/ch_runs, and of the
// Frida session on kept replies through the real frida-core (ch_test_child.h).
// No case stands in for the game or for Frida.

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ch_test_child.h"
#include "kit_session.h"
#include "kit_tools.h"
#include "play_message.h"
#include "play_tools.h"

using namespace ch_test;
namespace kit = ch_host::kit;

namespace {

json kit_facts() { return ch_host::read_json(CH_KIT_FACTS_JSON); }

const json& elements(const json& facts) { return ch_host::kit_fact(facts, "KIT_ELEMENTS"); }

std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

// The payload of the first kept message in testdata/ch_runs/<run>/<name>
// that holds `key`.
json kept_payload_with(const char* run, const char* name, const std::string& key) {
    for (const json& p : payloads_of(recorded(run, name)))
        if (p.is_object() && p.contains(key)) return p;
    FAIL((std::string("no kept payload in ") + run + "/" + name + " holds " + key));
    return nullptr;
}

json without_id(json payload) {
    payload.erase("id");
    return payload;
}

// The raw text lines of a file, as written.
std::vector<std::string> raw_lines(const std::string& path) {
    const std::string text = hydra::read_file_text(path);
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) out.push_back(line);
        at = end + 1;
    }
    return out;
}

}  // namespace

// ---- ch_kit_press -----------------------------------------------------------------

TEST_CASE("item_names is every KIT_ELEMENTS name, and each one parses as itself") {
    const json facts = kit_facts();
    const std::vector<std::string> names = kit::item_names(facts);
    CHECK(names.size() == elements(facts).size());
    for (const std::string& name : names) {
        INFO(name);
        CHECK(elements(facts).contains(name));
        CHECK(kit::parse_items(json("kit:" + name), facts) == std::vector<std::string>{name});
    }
}

TEST_CASE("press_items says a press was not sent when the item is unknown or the kit is not set up") {
    const kit::PressResult unknown = kit::press_items(json{{"items", "no such pad"}});
    CHECK_FALSE(unknown.sent);
    CHECK(unknown.text.find("no such pad") != std::string::npos);
    // The test process sets no kit up, so a known item is refused before
    // anything is sent.
    const std::string known = kit::item_names(kit_facts()).front();
    const kit::PressResult not_set_up = kit::press_items(json{{"items", json::array({"kit:" + known})}});
    CHECK_FALSE(not_set_up.sent);
    CHECK(not_set_up.text == "the kit is not set up; call ch_kit_setup first");
}

TEST_CASE("parse_items takes each kit_facts name with or without kit:, in any case, once") {
    const json facts = kit_facts();
    std::vector<std::string> all;
    for (const auto& [name, _] : elements(facts).items()) {
        INFO(name);
        CHECK(kit::parse_items(json(" kit:" + upper(name) + " ," + name), facts) == std::vector<std::string>{name});
        all.push_back(name);
    }
    // A list keeps the caller's order.
    std::vector<std::string> reversed(all.rbegin(), all.rend());
    CHECK(kit::parse_items(json(reversed), facts) == reversed);
}

TEST_CASE("parse_items refuses an unknown item and an empty list, naming every kit item") {
    const json facts = kit_facts();
    for (const json& items : {json("green,enter"), json(" , ")}) {
        INFO(items.dump());
        try {
            kit::parse_items(items, facts);
            FAIL(("parse_items took " + items.dump()));
        } catch (const kit::KitRefused& e) {
            const std::string text = e.what();
            for (const auto& [name, _] : elements(facts).items()) CHECK(text.find(name) != std::string::npos);
            if (items == json("green,enter")) CHECK(text.find("\"enter\"") != std::string::npos);
        }
    }
}

TEST_CASE("a press writes Start and Select at their strength and every other element at the press's value") {
    const json facts = kit_facts();
    std::vector<std::string> names;
    for (const auto& [name, _] : elements(facts).items()) names.push_back(name);
    const double plain = ch_host::pad_axis(facts, "none", std::nullopt);
    for (const std::optional<double> value : {std::optional<double>(), std::optional<double>(0.25)}) {
        const json m = kit::press_message(names, facts, 2, false, false, {}, value, 1);
        REQUIRE(m.at("elements").size() == names.size());
        CHECK_FALSE(m.contains("read"));
        for (std::size_t i = 0; i < names.size(); ++i) {
            const json& e = elements(facts).at(names[i]);
            const json& sent = m.at("elements")[i];
            INFO(names[i]);
            CHECK(sent.at("id") == e.at("id"));
            if (e.at("strength").is_number())
                CHECK(sent.at("value").get<double>() == e.at("strength").get<double>());
            else
                CHECK(sent.at("value").get<double>() == value.value_or(plain));
        }
    }
    const json read = kit::press_message({"green"}, facts, 2, false, false, {"Green"}, std::nullopt, 1);
    CHECK(read.at("read") == json::array({"Green"}));
}

TEST_CASE("every kept press reply holds the press log's columns, and the lines read its frames") {
    const json facts = kit_facts();
    const std::vector<json> replies = payloads_of(recorded("ls-e-run1", "kit-1-press-replies.jsonl"));
    REQUIRE_FALSE(replies.empty());
    for (const json& reply : replies) {
        INFO(reply.dump());
        CHECK_FALSE(kit::reply_gap(reply, 1).has_value());
        const std::vector<std::string> lines = kit::press_lines({"green"}, facts, 2, reply, false, std::nullopt);
        REQUIRE_FALSE(lines.empty());
        // Every frame and time the reply holds was read: none prints as unknown.
        CHECK(lines[0].find('?') == std::string::npos);
        CHECK(lines[0].find("down at frame " + reply.at("down_frame").dump()) != std::string::npos);
        // The press asked for no read, so no read-back line follows.
        CHECK(lines.size() == 1);
    }
    // A reply that lacks a column names it.
    json short_reply = replies.front();
    short_reply.erase("up_ms");
    const std::optional<std::string> gap = kit::reply_gap(short_reply, 1);
    REQUIRE(gap.has_value());
    CHECK(gap->find("up_ms") != std::string::npos);
}

TEST_CASE("a kept two-group press reply passes for two groups and not for three") {
    const json reply = kept_payload_with("ls-p3-run1", "kit-1-line-6-two-group-reply.jsonl", "groups");
    const std::size_t groups = reply.at("groups").size();
    CHECK_FALSE(kit::reply_gap(reply, static_cast<int>(groups)).has_value());
    const std::optional<std::string> more = kit::reply_gap(reply, static_cast<int>(groups) + 1);
    REQUIRE(more.has_value());
    CHECK(more->find("for the " + std::to_string(groups + 1) + " groups") != std::string::npos);
}

// ---- ch_kit_status ------------------------------------------------------------------

TEST_CASE("the status lines give every player of the kept status reply, and its kit") {
    const json facts = kit_facts();
    const json reply = kept_payload_with("2026-11-06-ls-d2b-run1", "kit-2.jsonl", "kit_exists");
    const std::vector<std::string> lines = kit::status_lines(reply, reply, 1, facts);
    const auto players = std::count_if(lines.begin(), lines.end(),
                                       [](const std::string& l) { return l.rfind("player ", 0) == 0; });
    CHECK(static_cast<std::size_t>(players) == reply.at("players").size());
    // The kept reply's kit_exists may be null (no kit was made yet); only
    // true names a controller.
    const bool has_kit = reply.at("kit_exists") == json(true);
    const auto kit_line = std::find_if(lines.begin(), lines.end(),
                                       [](const std::string& l) { return l.rfind("kit: ", 0) == 0; });
    REQUIRE(kit_line != lines.end());
    CHECK((kit_line->rfind("kit: controller ", 0) == 0) == has_kit);
    // The same reply twice counts no frames, so the rate is 0, not unknown.
    CHECK(std::find(lines.begin(), lines.end(), "frame rate: not known (no two frame counts)") == lines.end());
}

// ch_kit_status's "not attached (<why>)" line reads held_gone_reason. A real
// session on the child copy of this exe, on kept launch statuses, is held as
// the kit agent and then detached; the reason given is the session's own.
// What the game itself drops a kit agent for needs the running game.
TEST_CASE("a held kit agent says why it is gone once it is not alive, and nothing while it is") {
    REQUIRE_FALSE(ch_host::kit_owner::held());
    CHECK_FALSE(ch_host::kit_owner::held_gone_reason().has_value());
    std::vector<json> statuses;
    for (const json& p : payloads_of(recorded("ls-d0-run1", "launch-20261031-141438.jsonl")))
        statuses.push_back(without_id(p));
    REQUIRE_FALSE(statuses.empty());
    Child child;
    const std::string dir = case_folder("held_gone_reason");
    const std::string agent = built_agent(dir, "kit", reply_module(statuses));
    Lines out;
    auto session = std::make_unique<ch_host::LiveSession>(live_options(agent, join_folder(dir, "out.jsonl"), child, out));
    session->start(kRunCap);
    ch_host::LiveSession* held = session.get();
    ch_host::kit_owner::hold(std::move(session));
    // Whatever the checks below do, the held agent is let go, so no later
    // case finds a kit agent held.
    struct Release {
        ~Release() {
            if (auto a = ch_host::kit_owner::release()) a->detach();
        }
    } release;
    CHECK_FALSE(ch_host::kit_owner::held_gone_reason().has_value());
    held->detach();
    REQUIRE_FALSE(held->alive());
    const std::optional<std::string> why = held->gone_reason();
    REQUIRE(why.has_value());
    CHECK(ch_host::kit_owner::held_gone_reason() == why);
    CHECK(ch_host::kit_owner::held());
}

// ---- ch_kit_frame_probe -------------------------------------------------------------

TEST_CASE("the kept frame probe reply is judged on its own rows") {
    const json facts = kit_facts();
    const json reply = json::parse(hydra::read_file_text(kept_file("ls-g1-run1", "frame_probe-1-first-12-rows.json")));
    const std::vector<std::string> lines = kit::frame_probe_lines(reply, 0x1000, "saved", "update", facts);
    REQUIRE_FALSE(lines.empty());
    // The kept reply predates the three marks, so the pass line fails on them.
    CHECK(lines.back().rfind("FAIL against the frame probe's pass line: ", 0) == 0);
    CHECK(lines.back().find("mark order (no marks)") != std::string::npos);

    // The read-back frame the report names is the first row at or after the
    // down frame whose read of the probe's action is true.
    const std::string action = kit::frame_probe_action(facts);
    const std::string prefix = action + " read-back: first read pressed on frame ";
    const auto line = std::find_if(lines.begin(), lines.end(),
                                   [&](const std::string& l) { return l.rfind(prefix, 0) == 0; });
    REQUIRE(line != lines.end());
    const long long named = std::stoll(line->substr(prefix.size()));
    const long long down = reply.at("down_frame").get<long long>();
    REQUIRE(reply.at("read") == json::array({action}));
    for (const json& row : reply.at("frames")) {
        const long long f = row.at("frame").get<long long>();
        if (f < down) continue;
        if (f == named) {
            CHECK(row.at("read")[0] == json(true));
            break;
        }
        CHECK(row.at("read")[0] != json(true));
    }
}

TEST_CASE("a saved frame probe goes to a new file each time and reads back whole") {
    const json reply = json::parse(hydra::read_file_text(kept_file("ls-g1-run1", "frame_probe-1-first-12-rows.json")));
    const std::string dir = case_folder("frame_probe_save");
    const std::string first = kit::save_frame_probe(reply, dir);
    const std::string second = kit::save_frame_probe(reply, dir);
    const std::string said = "rows saved to ";
    REQUIRE(first.rfind(said, 0) == 0);
    REQUIRE(second.rfind(said, 0) == 0);
    CHECK(first != second);
    for (const std::string& l : {first, second}) CHECK(json::parse(hydra::read_file_text(l.substr(said.size()))) == reply);
}

// ---- the Frida session on kept replies ----------------------------------------------

// LaunchStatusRepliesTest: every status the launch agent sent in run
// ls-d0-run1 comes back from the real session whole.
TEST_CASE("every kept launch status comes back whole") {
    std::vector<json> statuses;
    for (const json& p : payloads_of(recorded("ls-d0-run1", "launch-20261031-141438.jsonl")))
        statuses.push_back(without_id(p));
    REQUIRE(statuses.size() > 1);
    Child child;
    const std::string dir = case_folder("launch_statuses");
    const std::string agent = built_agent(dir, "launch", reply_module(statuses));
    Lines out;
    ch_host::LiveSession s(live_options(agent, join_folder(dir, "out.jsonl"), child, out));
    CHECK(s.start(kRunCap) == statuses[0]);
    for (std::size_t i = 1; i < statuses.size(); ++i) {
        INFO("status ", i + 1);
        CHECK(s.read(kRunCap) == statuses[i]);
    }
    s.detach();
}

// Every reply the host saves is the agent's reply byte for byte. The agent
// answers with a kept press reply in the key order the game's agent sent it,
// then sends, as a second message, the exact text Frida's send() makes of
// that reply (JSON.stringify of {type: 'send', payload}); the saved line must
// be that text.
TEST_CASE("the saved line of a reply is the agent's message byte for byte") {
    const std::vector<std::string> kept = raw_lines(kept_file("ls-e-run1", "kit-1-press-replies.jsonl"));
    REQUIRE_FALSE(kept.empty());
    nlohmann::ordered_json reply = nlohmann::ordered_json::parse(kept.front()).at("payload");
    reply.erase("id");
    const std::string module =
        "const reply = " + reply.dump() + ";\n"
        "function onMessage(m) {\n"
        "  recv(onMessage);\n"
        "  const r = Object.assign({}, reply);\n"
        "  r.id = m.id;\n"
        "  send(r);\n"
        "  send({ sent_text: JSON.stringify({ type: 'send', payload: r }) });\n"
        "}\n"
        "recv(onMessage);\n";
    Child child;
    const std::string dir = case_folder("byte_for_byte");
    const std::string agent = built_agent(dir, "kit", module);
    const std::string log = join_folder(dir, "out.jsonl");
    Lines out;
    ch_host::LiveSession s(live_options(agent, log, child, out));
    std::mutex m;
    std::optional<std::string> sent_text;
    Waker heard;
    s.listen([&](const json& p, const std::vector<std::uint8_t>*) {
        {
            std::lock_guard<std::mutex> lock(m);
            if (p.contains("sent_text")) sent_text = p.at("sent_text").get<std::string>();
        }
        heard.wake();
    });
    s.start(kRunCap);
    const WaitResult w = wait_capped(kRunCap, [&] {
        std::lock_guard<std::mutex> lock(m);
        return sent_text.has_value();
    }, &heard);
    REQUIRE_MESSAGE(!w.capped(), w.cap_line());
    s.detach();
    const std::vector<std::string> saved = raw_lines(log);
    REQUIRE(saved.size() == 2);
    std::lock_guard<std::mutex> lock(m);
    CHECK(saved[0] == *sent_text);
    // A line written again from the parsed reply would differ: the parser
    // sorts the keys, and the agent's order is not sorted.
    CHECK(json::parse(saved[0]).dump() != saved[0]);
}

TEST_CASE("ch_kit_teardown with no kit agent attached tears nothing down and says so") {
    // This test process attaches no kit agent and runs no play, so the
    // teardown has nothing to take away. Its refusal while a play runs needs
    // a running play on a live kit, which only the game can give.
    REQUIRE_FALSE(ch_host::play_running());
    CHECK(kit::teardown() == "no kit agent attached; nothing to tear down");
}

// ---- the one held kit agent ----------------------------------------------------------

TEST_CASE("the kit owner readies a held agent on a checked setup reply and gives it back") {
    // The setup reply is a kept one; its bindings are what kit_bindings reads
    // back, and the agent is the real session on a real child.
    const json setup = without_id(kept_payload_with("ls-e-run1", "kit-1-setup.jsonl", "maps"));
    std::vector<std::pair<int, int>> expected;  // element id, action id
    for (const json& m : setup.at("maps"))
        for (const json& b : m.at("bindings"))
            expected.emplace_back(b.at("element_id").get<int>(), b.at("action_id").get<int>());
    REQUIRE_FALSE(expected.empty());

    Child child;
    const std::string dir = case_folder("kit_owner");
    const std::string agent = built_agent(dir, "kit", reply_module({json::object(), json{{"pong", true}}}));
    Lines out;
    auto session =
        std::make_unique<ch_host::LiveSession>(live_options(agent, join_folder(dir, "out.jsonl"), child, out));
    session->start(kRunCap);

    REQUIRE_FALSE(ch_host::kit_owner::held());
    ch_host::kit_owner::hold(std::move(session));
    CHECK(ch_host::kit_owner::held());
    // Held is not ready: nothing but the setup and the teardown may send.
    CHECK_FALSE(ch_host::kit_ready());
    CHECK(ch_host::kit_bindings().empty());
    CHECK_THROWS_AS(ch_host::kit_request(json{{"type", "ping"}}, kRunCap), ch_host::KitNotReady);

    ch_host::kit_owner::mark_ready(setup);
    CHECK(ch_host::kit_ready());
    const std::vector<ch_host::KitBinding> bindings = ch_host::kit_bindings();
    REQUIRE(bindings.size() == expected.size());
    for (std::size_t i = 0; i < bindings.size(); ++i) {
        CHECK(bindings[i].element_id == expected[i].first);
        CHECK(bindings[i].action_id == expected[i].second);
    }
    const auto by_action = ch_host::kit_binding_for_action(expected.front().second);
    REQUIRE(by_action.has_value());
    CHECK(by_action->action_id == expected.front().second);
    CHECK(ch_host::kit_request(json{{"type", "ping"}}, kRunCap) == json{{"pong", true}});

    std::unique_ptr<ch_host::LiveSession> given_back = ch_host::kit_owner::release();
    REQUIRE(given_back != nullptr);
    CHECK_FALSE(ch_host::kit_owner::held());
    CHECK_FALSE(ch_host::kit_ready());
    CHECK(ch_host::kit_bindings().empty());
    CHECK_THROWS_AS(ch_host::kit_request(json{{"type", "ping"}}, kRunCap), ch_host::KitNotReady);
    CHECK(ch_host::kit_owner::release() == nullptr);
    given_back->detach();
}
