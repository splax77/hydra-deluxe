// The play tools of ch_host.exe: ch_play_chart, ch_run_chart, ch_play_status
// and ch_play_stop.
//
// A play hands the kit agent one `play` message (play_message.h builds it)
// and turns each event the agent sends back into a press log row. The agent
// fires every press on the game's frames; nothing here times a press. The
// press_schedule.ts contract block names every message and event field.
//
// Ported from ch_play_chart, ch_run_chart, ch_play_status, ch_play_stop and
// _play_body in tools/ch_mcp/game_tools.py (removed; git show b205e16ed:tools/ch_mcp/game_tools.py), play_in_game and
// collect_frame_clock in tools/ch_probe/experiments/play_chart.py (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py), and
// GamePlayer in tools/ch_mcp/kit_tools.py (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py). The "keys" route is not ported:
// capability 6 is dead (the CH1 plan, "The tools").

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "agent_stamp.h"
#include "core/winstr.h"
#include "game_memory.h"
#include "kit_session.h"
#include "kit_tools.h"
#include "launch.h"
#include "menu_tools.h"
#include "play_message.h"
#include "play_tools.h"
#include "read_tools.h"
#include "run_state.h"
#include "sp_watch.h"
#include "text.h"
#include "tools.h"
#include "trace_tools.h"
#include "waits.h"

namespace ch_host {

namespace {

using nlohmann::json;

// ---- the words of the kit agent's contract (kit.ts) and the press log ------

const char* const kRouteKit = "kit";
const char* const kPlayAlreadyRunning = "a play session is already running; call ch_play_stop first";
const char* const kHeldGameRefused =
    "refused: this game was launched with its song held at the first frame (ch_start's hold), which only "
    "ch_run_chart releases; use ch_run_chart, or ch_start with hold=False; nothing started";
const char* const kNoRouteNoKit = "refused: no route given and the kit is not set up; call ch_kit_setup first";

// The press log's send column words (play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) SENT, DECLINED, SKIP_FILL).
const char* const kSent = "sent";
const char* const kDeclined = "declined";
const char* const kSkipFill = "skip_fill";

// The kit agent's event kinds and stop reasons (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) EVENT_ and
// STOP_REASON_ words, which kit.ts sends).
const char* const kEventSkipped = "skipped";
const char* const kEventSent = "sent";
const char* const kEventPastBand = "past_band";
const char* const kEventStop = "stop";
const char* const kEventError = "agent_error";
const char* const kStopJumpedBack = "jumped_back";
const std::set<std::string> kStopWords = {"done", "past_end", "stopped", "cap", "frozen"};

// The fields a sent event and a past_band event must hold (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
// PRESS_EVENT_FIELDS and PAST_BAND_EVENT_FIELDS).
const std::vector<const char*> kSentFields = {"seq",          "index",       "clock_ms_at_press", "down_frame",
                                              "up_frame",     "down_ms",     "up_ms",             "score_before",
                                              "score_after",  "frame_gap_ms", "step_ms",          "predicted_judge_ms",
                                              "judged_ms"};
const std::vector<const char*> kPastBandFields = {"seq", "index", "band", "clock_ms"};

// The frame clock message's type and the layout of its binary data. The
// layout words are kit.ts's FRAME_CLOCK_LAYOUT; a message naming another
// layout is refused, never guessed at.
const char* const kFrameClockType = "frame_clock";
const char* const kPlayEventsType = "play_events";
const char* const kFrameClockLayout = "clock_ms f64le[count], then frame i32le[count]";

// ---- one play --------------------------------------------------------------

struct FrameClockMessage {
    json payload;
    std::vector<std::uint8_t> data;
};

struct Play {
    std::string score_json;
    std::size_t chord_count = 0;
    std::string log_path;
    std::string frame_clock_path;

    std::atomic<bool> stop_asked{false};
    std::atomic<bool> running{false};
    Waker waker;

    mutable std::mutex m;
    std::deque<json> events;
    std::deque<FrameClockMessage> frame_clocks;
    std::vector<json> rows;
    std::string stop_word;  // empty while running
    std::string message;
    std::string error;
    std::string log_note;
    std::string frame_clock_note;
    std::string pad_line;
    int sent = 0, declined = 0, skip_fill = 0, skipped = 0, jumped_back = 0;
    std::optional<int> threshold;

    // ch_run_chart's traces: where their rows go (empty for none), the miss
    // trace's block (miss_trace.json) and what became of each once the play
    // ended (empty until then).
    std::string miss_path;
    std::string hit_path;
    json miss_block;
    std::string miss_note;
    std::string hit_note;
    // Woken at each press row and when the play thread ends, for
    // ch_run_chart's wait for the first press.
    Waker pressed;
    // Set, and `pressed` woken, once the kit agent replied to the play
    // message, which it does once it holds the whole schedule (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
    // GamePlayer.play_replied): a held song may be released then.
    std::atomic<bool> play_replied{false};
};

std::mutex g_mutex;
std::shared_ptr<Play> g_play;

bool running(const std::shared_ptr<Play>& p) { return p && p->running.load(); }

std::string plural(std::size_t n, const char* one, const char* many) {
    return std::to_string(n) + " " + (n == 1 ? one : many);
}

// A number as the Python's csv module wrote it: a JSON number as the agent
// sent it, a text as it is, nothing for null.
std::string csv_value(const json& v) {
    std::string s;
    if (v.is_null()) return s;
    s = v.is_string() ? v.get<std::string>() : v.dump();
    if (s.find_first_of(",\"\r\n") == std::string::npos) return s;
    std::string q = "\"";
    for (char c : s) q += (c == '"') ? std::string("\"\"") : std::string(1, c);
    return q + "\"";
}

void append_row(const std::string& path, const json& row) {
    std::ofstream out(hydra::os_path(path), std::ios::binary | std::ios::app);
    const std::vector<std::string>& cols = press_log_columns();
    for (std::size_t k = 0; k < cols.size(); ++k)
        out << (k ? "," : "") << (row.contains(cols[k]) ? csv_value(row[cols[k]]) : std::string());
    out << "\r\n";
    if (!out) throw std::runtime_error("could not write " + path);
}

// The press log's line (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _press_log_line).
std::string press_log_line(const Play& p) {
    if (!p.log_note.empty()) return p.log_note;
    return "press log: " + p.log_path;
}

// The schedule's own `declined` of each chord, by its index. A chord with no
// `declined` is refused, as load_schedule refuses a missing key (D318 item 2).
std::map<int, bool> declined_of(const json& schedule, const std::string& path) {
    std::map<int, bool> out;
    for (const json& c : schedule.at("chords")) {
        if (!c.contains("declined") || !c["declined"].is_boolean())
            throw PlayRefused(path + ": a chord has no `declined`; make the file again with hydra_replay schedule");
        out[c.at("index").get<int>()] = c["declined"].get<bool>();
    }
    return out;
}

// What the send column says for `press` (play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) send_word).
std::string send_word(const PlanPress& press, const std::map<int, bool>& declined) {
    if (press.rule == kSkipFill) return kSkipFill;
    auto it = declined.find(press.chord);
    return (it != declined.end() && it->second) ? kDeclined : kSent;
}

// The agent_note of a press the agent sent a past_band event for
// (play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) past_band_note).
std::string past_band_note(const json& ev) {
    const json& band = ev.at("band");
    const std::string front = band.at("from_strict").get<bool>() ? "(" : "[";
    return ev.at("kind").get<std::string>() + " band " + front + value_text(band.at("from_ms")) + ", " +
           value_text(band.at("to_ms")) + "] read " + value_text(ev.at("clock_ms"));
}

// A frame clock value as the Python wrote it: a whole double as a whole
// number, as JSON would have given it.
std::string clock_text(double d) {
    // repr of a double is the shortest text that reads back the same, with
    // ".0" after a whole one; the Python wrote a whole one bare.
    std::string s = ch_facts::py_float_repr(d);
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    return s;
}

// The rows of one frame clock message (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) frame_clock_rows).
// Throws std::runtime_error naming what is wrong.
std::vector<std::pair<std::int32_t, double>> frame_clock_rows(const FrameClockMessage& msg) {
    const json& p = msg.payload;
    if (p.contains("error") && !p["error"].is_null())
        throw std::runtime_error("the kit agent sent no frame clock log: " + p["error"].dump());
    if (p.value("layout", json()) != json(kFrameClockLayout))
        throw std::runtime_error("the frame clock log's layout is " + p.value("layout", json()).dump() + ", not " +
                                 json(kFrameClockLayout).dump());
    if (!p.contains("count") || !p["count"].is_number_integer() || p["count"].get<long long>() < 0)
        throw std::runtime_error("the frame clock log's count is not a whole number of 0 or more: " +
                                 p.value("count", json()).dump());
    const std::size_t count = p["count"].get<std::size_t>();
    const std::size_t want = count * (sizeof(double) + sizeof(std::int32_t));
    if (msg.data.size() != want)
        throw std::runtime_error("the frame clock log says " + std::to_string(count) + " frames, which is " +
                                 std::to_string(want) + " bytes, but came with " + std::to_string(msg.data.size()));
    std::vector<std::pair<std::int32_t, double>> rows(count);
    for (std::size_t k = 0; k < count; ++k) {
        double clock = 0;
        std::int32_t frame = 0;
        std::memcpy(&clock, msg.data.data() + k * sizeof(double), sizeof(double));
        std::memcpy(&frame, msg.data.data() + count * sizeof(double) + k * sizeof(std::int32_t), sizeof(std::int32_t));
        rows[k] = {frame, clock};
    }
    return rows;
}

// Everything a play needs before its thread starts.
struct PlayPlan {
    json schedule;
    json facts;  // kit_facts.json
    std::vector<PlanPress> plan;
    std::map<int, bool> declined;
    PlayLimits limits;
    json message;
    Cap play_reply_cap;  // the play message's reply comes once the agent has the whole schedule
    // Whether the play thread runs the pad read first; ch_run_chart runs it
    // as its own part before the play.
    bool read_pads = true;
    // What the reply says about the schedule before any press (play_message.h's
    // plan_lines): its declined, squeeze and order lines.
    std::vector<std::string> plan_lines;
};

// The live engine's address and the game's dynamics threshold, read raw from
// the game (game_memory.h). The engine is searched fresh for every play
// (read_tools.h's find_engine_fresh, capped by ENGINE_SEARCH_CAP_S), over the
// normal-mode pattern only, as the Python's live_in_game searched at the
// start of each play (play_chart.find_normal_engine): a song restart makes a
// new engine object, and the auto-player does not play a precision-mode one.
// ch_run_chart passes the engine its watch found instead, so the watch and the play share one search. The threshold is read
// only when a press holds a ghost gem, as play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) with_axes read it;
// otherwise it stays unset.
struct GameInputs {
    std::uint64_t engine = 0;
    std::optional<int> threshold;
};

GameInputs game_inputs(const std::vector<PlanPress>& plan, std::optional<std::uint64_t> engine) {
    GameInputs in;
    try {
        in.engine = engine ? *engine : find_engine_fresh(cap("ENGINE_SEARCH_CAP_S"), true);
        if (holds_ghost(plan)) {
            const std::optional<AttachFacts> f = attach_facts();
            if (!f) throw GameMemoryError("no build read yet; call ch_attach first");
            GameMemory memory(run_state::kProcessName, FieldOffsets::load(f->facts_table, f->build));
            memory.use_engine(in.engine);
            in.threshold = static_cast<int>(memory.dyn_threshold());
        }
    } catch (const GameMemoryError& e) {
        throw PlayRefused(std::string("refused: the engine search or the dynamics threshold read failed, so "
                                      "nothing started: ") + e.what());
    }
    return in;
}

// The pad read before the play (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _pad_read): which pad path
// the song's drums player is on. The block is kit_facts.json's SLOT53, the
// same block the play message carries (pad_read.json's, without its about
// text). Returns what the read found, for the line after "pad read: ok, ",
// or throws PlayRefused with why.
std::string pad_read() {
    const json block = kit_fact(read_json(kit_facts_path()), "SLOT53");
    const Cap press = cap("KIT_PRESS_CAP_S");
    // The agent waits up to KIT_PRESS_CAP_S for the next GameManager.Update,
    // and the reply gets that again (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) watch_cap_s).
    const Cap reply{"KIT_PRESS_CAP_S twice", press.seconds * 2};
    json r;
    try {
        r = kit_request({{"type", "pad_read"}, {"block", block}, {"cap_s", press.seconds}}, reply);
    } catch (const std::exception& e) {
        throw PlayRefused(std::string("pad read failed, so no play was sent: the kit agent did not read the pad "
                                      "path: ") + e.what());
    }
    for (const char* key : {"pad_path_byte", "timed_list"})
        if (!r.contains(key) || r[key].is_null())
            throw PlayRefused(std::string("pad read failed, so no play was sent: the kit agent's pad_read reply "
                                          "holds no ") + key + ": " + r.dump());
    const json& byte = r["pad_path_byte"];
    if (!byte.is_number_integer() || byte.get<int>() < 0 || byte.get<int>() > 0xFF)
        throw PlayRefused("pad read failed, so no play was sent: the kit agent's pad_path_byte is not a byte: " +
                          byte.dump());
    std::uint64_t timed = 0;
    try {
        timed = std::stoull(r["timed_list"].is_string() ? r["timed_list"].get<std::string>() : r["timed_list"].dump(),
                            nullptr, 16);
    } catch (const std::exception&) {
        throw PlayRefused("pad read failed, so no play was sent: the kit agent's timed_list is not a pointer: " +
                          r["timed_list"].dump());
    }
    auto text_of = [](const json& v) { return v.is_string() ? v.get<std::string>() : v.dump(); };
    const std::string byte_at = text_of(block.at("pad_path_byte").at("offset"));
    const std::string list_at = text_of(block.at("timed_list").at("offset"));
    const int b = byte.get<int>();
    const std::string path_words =
        b != 0 ? "byte +" + byte_at + " is " + std::to_string(b) + ", set: slot 53 reads the pads with GetButton (IN-118)"
               : "byte +" + byte_at + " is 0, clear: slot 53 reads the pads with GetButtonDown (IN-118)";
    std::ostringstream hex;
    hex << std::hex << timed;
    const std::string timed_words = timed == 0 ? "the timed list at +" + list_at + " is null (IN-115)"
                                               : "the timed list at +" + list_at + " is not null, 0x" + hex.str() +
                                                     " (IN-115)";
    return "player " + text_of(r.value("player_class", json())) + " at 0x" +
           (r.contains("player") && r["player"].is_string() ? r["player"].get<std::string>() : std::string()) + "; " +
           path_words + "; " + timed_words;
}

void post_stop_play() {
    try {
        kit_request({{"type", "stop_play"}}, cap("KIT_PRESS_CAP_S"));
    } catch (const std::exception&) {
        // The stop is said in the run's message already.
    }
}

// The play loop (play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) play_in_game). Returns the number of the
// agent's plays that ended in a stop event, which is how many frame clock
// logs it owes.
int play_events(Play& p, const PlayPlan& pp) {
    std::map<int, const PlanPress*> by_seq;
    for (const PlanPress& press : pp.plan) by_seq[press.seq] = &press;
    std::set<int> reported;
    std::map<int, json> past_band;
    std::vector<int> past_chords;
    std::optional<long long> last_score;
    std::optional<std::chrono::steady_clock::time_point> stopping_since;
    int plays_ended = 0;
    const Cap event_wait = cap("KIT_EVENT_WAIT_S");
    const Cap press_cap = cap("KIT_PRESS_CAP_S");

    auto end = [&](const std::string& word, const std::string& message) {
        std::lock_guard lock(p.m);
        p.stop_word = word;
        p.message = message;
    };
    auto fail = [&](const std::string& message) {
        post_stop_play();
        end("reply", message);
        return plays_ended;
    };
    auto start = [&] {
        kit_request(pp.message, pp.play_reply_cap);
        p.play_replied.store(true);
        p.pressed.wake();
    };

    start();
    {
        // A frame clock log queued now is an earlier run's, late past its cap.
        std::lock_guard lock(p.m);
        p.frame_clocks.clear();
    }
    while (true) {
        std::optional<json> event;
        wait_capped(event_wait, [&] {
            std::lock_guard lock(p.m);
            return !p.events.empty();
        }, &p.waker);
        {
            std::lock_guard lock(p.m);
            if (!p.events.empty()) {
                event = std::move(p.events.front());
                p.events.pop_front();
            }
        }
        if (!event) {
            if (!kit_ready()) {
                end("lost", "lost the kit agent's session");
                return plays_ended;
            }
            if (!stopping_since && p.stop_asked.load()) {
                stopping_since = std::chrono::steady_clock::now();
                post_stop_play();
            } else if (stopping_since &&
                       std::chrono::steady_clock::now() - *stopping_since > press_cap.duration()) {
                end("stopped", "asked to stop; the agent sent no stop within " + ch_facts::py_float_repr(press_cap.seconds) +
                                   " s (KIT_PRESS_CAP_S)");
                return plays_ended;
            }
            continue;
        }
        const json& ev = *event;
        const std::string kind = ev.is_object() && ev.contains("kind") && ev["kind"].is_string()
                                     ? ev["kind"].get<std::string>()
                                     : std::string();
        if (kind == kEventSkipped) {
            std::set<int> chords;
            for (const json& s : ev.value("seqs", json::array())) {
                auto it = s.is_number_integer() ? by_seq.find(s.get<int>()) : by_seq.end();
                if (it == by_seq.end()) return fail("the kit agent skipped seq " + s.dump() + ", which no entry holds");
                chords.insert(it->second->chord);
                reported.insert(s.get<int>());
            }
            std::lock_guard lock(p.m);
            p.skipped = static_cast<int>(chords.size());
            continue;
        }
        if (kind == kEventStop) {
            const std::string reason = ev.value("reason", json()).is_string() ? ev["reason"].get<std::string>() : "";
            ++plays_ended;
            if (reason == kStopJumpedBack) {
                start();
                reported.clear();
                past_band.clear();
                past_chords.clear();
                last_score.reset();
                std::lock_guard lock(p.m);
                ++p.jumped_back;
                p.sent = p.declined = p.skip_fill = p.skipped = 0;
                continue;
            }
            if (!kStopWords.count(reason))
                return fail("the kit agent stopped for a reason this run does not know: " + ev.value("reason", json()).dump());
            std::string word = reason;
            std::vector<std::string> notes;
            if (word == "done") {
                std::string lost;
                for (const auto& [seq, press] : by_seq)
                    if (!reported.count(seq)) lost += (lost.empty() ? "" : ", ") + std::to_string(seq);
                if (!lost.empty()) return fail("the kit agent ended with no report for seqs [" + lost + "]");
            } else {
                notes.push_back("the kit agent stopped: " + reason);
            }
            const json cause = ev.value("cause", json());
            const json lift_error = ev.value("lift_error", json());
            const bool has_cause = !cause.is_null() && cause != json("");
            const bool has_lift = !lift_error.is_null() && lift_error != json("");
            if (has_cause) notes.push_back("cause: " + (cause.is_string() ? cause.get<std::string>() : cause.dump()));
            if (has_lift)
                notes.push_back("the agent could not lift its pads, so one may still be down: " +
                                (lift_error.is_string() ? lift_error.get<std::string>() : lift_error.dump()));
            if ((has_cause || has_lift) && word == "done") word = "reply";
            if (!past_chords.empty()) {
                std::string list;
                for (int c : past_chords) list += (list.empty() ? "" : ", ") + std::to_string(c);
                notes.push_back(std::string(kEventPastBand) + " on chords " + list +
                                ": each went down on a read past its band's back edge");
            }
            std::string message;
            for (const std::string& n : notes) message += (message.empty() ? "" : "; ") + n;
            end(word, message);
            return plays_ended;
        }
        if (kind == kEventError) return fail("the kit agent reported an error: " + ev.value("error", json()).dump());
        if (kind != kEventSent && kind != kEventPastBand)
            return fail("the kit agent sent an event this run does not know: " + ev.dump());
        std::string lacking;
        for (const char* f : kind == kEventSent ? kSentFields : kPastBandFields)
            if (!ev.contains(f)) lacking += (lacking.empty() ? "" : ", ") + std::string(f);
        if (!lacking.empty()) return fail("the kit agent's " + kind + " event lacks " + lacking + ": " + ev.dump());
        const json& seq_v = ev["seq"];
        auto it = seq_v.is_number_integer() ? by_seq.find(seq_v.get<int>()) : by_seq.end();
        if (it == by_seq.end()) return fail("the kit agent reported seq " + seq_v.dump() + ", which no entry holds");
        const int seq = it->first;
        const PlanPress& part = *it->second;
        if (kind == kEventPastBand) {
            if (reported.count(seq) || past_band.count(seq))
                return fail("the kit agent sent a " + kind + " event for seq " + std::to_string(seq) +
                            ", which it already reported: " + ev.dump());
            past_band[seq] = ev;
            continue;
        }
        reported.insert(seq);
        const std::string send = send_word(part, pp.declined);
        std::optional<json> late;
        if (auto pb = past_band.find(seq); pb != past_band.end()) {
            late = pb->second;
            past_band.erase(pb);
        }
        json row = {{"index", part.chord},
                    {"chart_ms", part.chord_ms},
                    {"clock_ms_at_press", ev["clock_ms_at_press"]},
                    {"score_before", ev["score_before"]},
                    // A press the agent's stop lifted before its score read has none.
                    {"score_after", ev["score_after"].is_null() ? ev["score_before"] : ev["score_after"]},
                    {"send", send},
                    {"agent_note", late ? past_band_note(*late) : std::string()}};
        if (!ev["frame_gap_ms"].is_null()) row["frame_gap_ms"] = ev["frame_gap_ms"];
        for (const char* key : {"step_ms", "predicted_judge_ms", "judged_ms", "down_frame", "up_frame", "down_ms", "up_ms"})
            if (!ev[key].is_null()) row[key] = ev[key];
        if (ev["down_ms"].is_number()) row["wall_s_at_read"] = ev["down_ms"].get<double>() / 1000.0;
        if (ev["up_ms"].is_number()) row["wall_s_at_reply"] = ev["up_ms"].get<double>() / 1000.0;
        if (late) {
            row["past_band"] = {{"band", (*late)["band"]}, {"clock_ms", (*late)["clock_ms"]}};
            if (std::find(past_chords.begin(), past_chords.end(), part.chord) == past_chords.end())
                past_chords.push_back(part.chord);
        }
        std::lock_guard lock(p.m);
        if (part.follows.is_null()) {
            // The first row of a message, as play_chords counts it.
            row["scored_between"] = last_score ? ev["score_before"].get<long long>() - *last_score : 0;
            if (send == kSkipFill) ++p.skip_fill;
            else if (send == kDeclined) ++p.declined;
            else ++p.sent;
        }
        if (row["score_after"].is_number_integer()) last_score = row["score_after"].get<long long>();
        p.rows.push_back(row);
        if (!p.log_path.empty() && p.log_note.empty()) {
            try {
                append_row(p.log_path, row);
            } catch (const std::exception& e) {
                p.log_note = std::string("press log not written to ") + p.log_path + ": " + e.what();
            }
        }
        p.pressed.wake();
    }
}

// The frame clock logs the agent owes after its stop events
// (play_chart.py's (removed; git show b205e16ed:tools/ch_probe/experiments/play_chart.py) collect_frame_clock and game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)
// _end_frame_clock_log). Returns the status line.
std::string end_frame_clock_log(Play& p, int plays) {
    if (plays == 0)
        return "frame clock log missing, not written to " + p.frame_clock_path +
               ": the kit agent's play sent no stop event, so no log followed it";
    const Cap wait = cap("FRAME_CLOCK_WAIT_S");
    const WaitResult w = wait_capped(wait, [&] {
        std::lock_guard lock(p.m);
        return p.frame_clocks.size() >= static_cast<std::size_t>(plays);
    }, &p.waker);
    std::vector<std::pair<std::int32_t, double>> rows;
    std::lock_guard lock(p.m);
    for (int k = 0; k < plays; ++k) {
        const std::string which = "play " + std::to_string(k + 1) + " of " + std::to_string(plays);
        if (p.frame_clocks.empty())
            return "frame clock log missing, not written to " + p.frame_clock_path + ": the frame clock log of " +
                   which + " did not come; " + w.cap_line();
        try {
            for (const auto& r : frame_clock_rows(p.frame_clocks.front())) rows.push_back(r);
        } catch (const std::exception& e) {
            return "frame clock log missing, not written to " + p.frame_clock_path + ": the frame clock log of " +
                   which + ": " + e.what();
        }
        p.frame_clocks.pop_front();
    }
    try {
        write_csv_header(p.frame_clock_path, frame_clock_columns());
        std::ofstream out(hydra::os_path(p.frame_clock_path), std::ios::binary | std::ios::app);
        for (const auto& [frame, clock] : rows) out << frame << "," << clock_text(clock) << "\r\n";
        if (!out) throw std::runtime_error("could not write " + p.frame_clock_path);
    } catch (const std::exception& e) {
        return "frame clock log not written to " + p.frame_clock_path + ": " + e.what();
    }
    return "frame clock log: " + p.frame_clock_path + " (" + plural(rows.size(), "frame", "frames") + ")";
}

// ---- ch_run_chart's traces on the kit agent ---------------------------------
// The message words are kit.ts's miss and hit trace contract (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py)
// MISS_TRACE_ and HIT_TRACE_ types).

const char* const kMissTraceStart = "miss_trace_start";
const char* const kMissTraceCount = "miss_trace_count";
const char* const kMissTraceStop = "miss_trace_stop";
const char* const kHitTraceStart = "hit_trace_start";
const char* const kHitTraceCount = "hit_trace_count";
const char* const kHitTraceStop = "hit_trace_stop";

// The keys of miss_trace.json the hit trace's note block carries
// (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) _NOTE_BLOCK_KEYS): the note's class and fields have their
// one home in miss_trace.json.
const std::vector<const char*> kNoteBlockKeys = {"note_image", "note_class", "note_fields"};

// Whether a reply value counts as set, the way Python's truth test read it.
bool truthy(const json& v) {
    if (v.is_null()) return false;
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number()) return v.get<double>() != 0;
    if (v.is_string()) return !v.get<std::string>().empty();
    return !v.empty();
}

std::string ch_mcp_file(const char* name) {
    return (std::filesystem::u8path(CH_AGENT_DIR).parent_path() / name).u8string();
}

// Take the miss trace's hook out and write its rows (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)
// _end_miss_trace). A trace the agent could not hand back writes no file.
std::string end_miss_trace(const Play& p) {
    json reply;
    try {
        reply = kit_request({{"type", kMissTraceStop}}, cap("KIT_PRESS_CAP_S"));
    } catch (const std::exception& e) {
        return "miss trace missing, not written to " + p.miss_path + ": " + e.what();
    }
    return miss_trace_end(reply, p.miss_block, p.miss_path);
}

std::string end_hit_trace(const Play& p) {
    json reply;
    try {
        reply = kit_request({{"type", kHitTraceStop}}, cap("HIT_TRACE_STOP_CAP_S"));
    } catch (const std::exception& e) {
        return "hit trace missing, not written to " + p.hit_path + ": " + e.what();
    }
    return hit_trace_end(reply, p.hit_path);
}

// The miss trace's line once the first press is in: what became of it when
// the play has ended, else how many calls the agent has seen so far
// (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _miss_line).
std::string miss_line(const Play& p) {
    {
        std::lock_guard lock(p.m);
        if (!p.miss_note.empty()) return p.miss_note;
    }
    json reply;
    try {
        reply = kit_request({{"type", kMissTraceCount}}, cap("KIT_PRESS_CAP_S"));
    } catch (const std::exception& e) {
        return std::string("miss trace: count unread (") + e.what() + "); rows go to " + p.miss_path +
               " when the play ends";
    }
    if (!truthy(reply.value("hooked", json())))
        return "miss trace: no hook in; nothing will be written to " + p.miss_path;
    return "miss trace: " + value_text(reply.value("count", json())) + " calls so far; rows go to " + p.miss_path +
           " when the play ends";
}

std::string hit_line(const Play& p) {
    {
        std::lock_guard lock(p.m);
        if (!p.hit_note.empty()) return p.hit_note;
    }
    json reply;
    try {
        reply = kit_request({{"type", kHitTraceCount}}, cap("KIT_PRESS_CAP_S"));
    } catch (const std::exception& e) {
        return std::string("hit trace: count unread (") + e.what() + "); rows go to " + p.hit_path +
               " when the play ends";
    }
    if (!truthy(reply.value("hooked", json())))
        return "hit trace: no hooks in; nothing will be written to " + p.hit_path;
    const json counts = reply.value("counts", json::object());
    std::string said;
    for ([[maybe_unused]] const auto& [kind, fields] : trace::hit_trace_fields())
        said += (said.empty() ? "" : ", ") + value_text(counts.is_object() ? counts.value(kind, json()) : json()) +
                " " + kind;
    return "hit trace: " + said + " so far; rows go to " + p.hit_path + " when the play ends";
}

// The play thread (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _play_body on the kit route).
void build_message(PlayPlan& pp, std::optional<std::uint64_t> engine);

void play_body(std::shared_ptr<Play> p, std::shared_ptr<PlayPlan> pp) {
    int plays = 0;
    try {
        kit_listen([p](const json& payload, const std::vector<std::uint8_t>* data) {
            {
                std::lock_guard lock(p->m);
                const std::string type = payload.value("type", json()).is_string() ? payload["type"].get<std::string>() : "";
                if (type == kFrameClockType) {
                    p->frame_clocks.push_back({payload, data ? *data : std::vector<std::uint8_t>()});
                } else if (type == kPlayEventsType) {
                    for (const json& e : payload.value("events", json::array())) p->events.push_back(e);
                    if (payload.contains("error") && !payload["error"].is_null() && payload["error"] != json(""))
                        p->events.push_back({{"kind", kEventError}, {"error", payload["error"]}});
                } else if (payload.contains("kind")) {
                    p->events.push_back(payload);
                }
            }
            p->waker.wake();
        });
        // ch_play_chart leaves the engine search to this thread, as the
        // Python's _engine_then_pad_read did: the engine first, then the pad
        // read. ch_run_chart built the message on the engine its watch found.
        if (pp->message.is_null()) build_message(*pp, std::nullopt);
        if (pp->read_pads) {
            const std::string line = "pad read: ok, " + pad_read();
            std::lock_guard lock(p->m);
            p->pad_line = line;
        }
        plays = play_events(*p, *pp);
    } catch (const std::exception& e) {
        std::lock_guard lock(p->m);
        p->error = e.what();
    }
    // The traces end whatever ended the play, as the Python's finally did.
    if (!p->miss_path.empty()) {
        const std::string note = end_miss_trace(*p);
        std::lock_guard lock(p->m);
        p->miss_note = note;
    }
    if (!p->hit_path.empty()) {
        const std::string note = end_hit_trace(*p);
        std::lock_guard lock(p->m);
        p->hit_note = note;
    }
    const std::string frames = p->frame_clock_path.empty() ? std::string() : end_frame_clock_log(*p, plays);
    try {
        kit_listen({});
    } catch (const std::exception&) {
        // The kit is already gone; nothing listens.
    }
    {
        std::lock_guard lock(p->m);
        p->frame_clock_note = frames;
        if (p->log_note.empty() && !p->log_path.empty())
            p->log_note = "press log: " + p->log_path + " (" + plural(p->rows.size(), "row", "rows") + ")";
    }
    p->running.store(false);
    p->pressed.wake();
}

// The first press's line (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) first_press_line); `rows` holds at
// least one.
std::string first_press_line(const std::vector<json>& rows) {
    return "first press chord index " + value_text(rows.front()["index"]) + " at " +
           value_text(rows.front()["chart_ms"]) + " ms";
}

// Which chords the run dropped (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) dropped_line): a row saying
// "dropped" in the send column, each chord once, in the order the rows hold
// them; a chord whose first row is not dropped says it holds a later group
// only.
std::string dropped_line(const std::vector<json>& rows) {
    std::map<int, std::string> first_send;
    std::vector<int> dropped;
    for (const json& r : rows) {
        const int index = r["index"].get<int>();
        const std::string send = r.value("send", std::string());
        first_send.emplace(index, send);
        if (send == "dropped" && std::find(dropped.begin(), dropped.end(), index) == dropped.end())
            dropped.push_back(index);
    }
    std::string items;
    for (int index : dropped)
        items += (items.empty() ? "" : ", ") + std::to_string(index) +
                 (first_send[index] == "dropped" ? "" : " (later group only)");
    return items.empty() ? "dropped: none" : "dropped: chords " + items;
}

// A number as Python's `:g` wrote it.
std::string g_number(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

// A count of seconds as Python's `:.0f` wrote it.
std::string fixed_seconds(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.0f", v);
    return buf;
}

// Who the points scored between presses go to (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py)
// scored_between_lines): each amount to the latest declined chord before it
// not yet credited, or "unexplained" when none waits. One line, none when no
// row carries a non-zero amount.
std::vector<std::string> scored_between_lines(const std::vector<json>& rows) {
    std::vector<int> pending;
    std::set<int> declined;
    std::string items;
    for (const json& row : rows) {
        const int index = row["index"].get<int>();
        if (row.contains("scored_between") && row["scored_between"].is_number() &&
            row["scored_between"].get<double>() != 0) {
            const std::string amount = g_number(row["scored_between"].get<double>());
            items += (items.empty() ? "" : ", ");
            if (!pending.empty()) {
                items += "chord " + std::to_string(pending.back()) + " granted " + amount + " before chord " +
                         std::to_string(index);
                pending.pop_back();
            } else {
                items += amount + " unexplained before chord " + std::to_string(index);
            }
        }
        if (row.value("send", std::string()) == kDeclined && declined.insert(index).second) pending.push_back(index);
    }
    if (items.empty()) return {};
    return {"scored between presses: " + items};
}

// ch_play_status's lines (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _play_lines).
std::vector<std::string> play_lines(const Play& p) {
    // The miss and hit lines ask the kit agent, so they are made outside the
    // lock.
    std::string miss, hit;
    if (!p.miss_path.empty()) miss = miss_line(p);
    if (!p.hit_path.empty()) hit = hit_line(p);
    std::lock_guard lock(p.m);
    std::vector<std::string> lines;
    if (!p.log_path.empty()) lines.push_back(press_log_line(p));
    if (!p.pad_line.empty()) lines.push_back(p.pad_line);
    if (!p.frame_clock_note.empty()) lines.push_back(p.frame_clock_note);
    if (!p.miss_path.empty()) lines.push_back(miss);
    if (!p.hit_path.empty()) lines.push_back(hit);
    lines.push_back("play session: " + std::to_string(p.chord_count) + " chords from " + p.score_json);
    if (p.running.load()) {
        lines.push_back("running: " + std::to_string(p.rows.size()) + " presses so far");
    } else {
        lines.push_back("ended: " + (!p.error.empty() ? "failed: " + p.error : p.stop_word));
        if (p.error.empty()) {
            if (p.threshold) lines.push_back("dynamics threshold: " + std::to_string(*p.threshold));
            if (!p.message.empty()) lines.push_back(p.message);
            // After a jump back the counts are the new play's and the rows
            // keep all.
            const bool jumped = p.jumped_back > 0;
            std::size_t presses_sent = 0;
            std::set<int> chords_sent_set;
            for (const json& r : p.rows)
                if (r.value("send", std::string()) == kSent) {
                    ++presses_sent;
                    chords_sent_set.insert(r["index"].get<int>());
                }
            const std::size_t chords_sent = chords_sent_set.size();
            const std::size_t sent_n = static_cast<std::size_t>(p.sent);
            const std::string chords = plural(chords_sent, "chord", "chords");
            std::string sent;
            if (jumped || (chords_sent == sent_n && sent_n == presses_sent)) {
                sent = "sent " + std::to_string(p.sent);
            } else if (presses_sent == sent_n) {
                sent = "sent " + std::to_string(p.sent) + " presses for " + chords;
            } else {
                sent = "sent " + plural(sent_n, "message", "messages") + " (" +
                       plural(presses_sent, "press", "presses") + ") for " + chords;
            }
            if (p.declined) sent += ", declined " + std::to_string(p.declined);
            if (p.skip_fill) sent += ", wrong-pad presses for skipped fills " + std::to_string(p.skip_fill);
            lines.push_back(sent);
            lines.push_back(dropped_line(p.rows));
            if (jumped)
                lines.push_back("the song clock jumped back during the run: the counts above cover the part after "
                                "the jump; the rows below keep all " + std::to_string(p.rows.size()) + " presses");
        }
    }
    for (std::string& l : scored_between_lines(p.rows)) lines.push_back(std::move(l));
    if (p.rows.empty()) {
        lines.push_back("first press: none, no chord was pressed");
    } else {
        lines.push_back(first_press_line(p.rows));
        // The kit press's columns show only when the rows carry them.
        std::vector<std::string> columns;
        for (const std::string& c : press_log_columns())
            for (const json& r : p.rows)
                if (r.contains(c)) {
                    columns.push_back(c);
                    break;
                }
        std::string header;
        for (const std::string& c : columns) header += (header.empty() ? "" : ", ") + c;
        lines.push_back("rows, newest first (" + header + "):");
        for (auto it = p.rows.rbegin(); it != p.rows.rend(); ++it) {
            std::string line = " ";
            for (std::size_t k = 0; k < columns.size(); ++k)
                line += (k ? ", " : " ") + (it->contains(columns[k]) ? value_text((*it)[columns[k]]) : std::string());
            lines.push_back(line);
        }
    }
    return lines;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += (out.empty() ? "" : "\n") + l;
    return out;
}

std::optional<std::string> text_arg(const json& args, const char* key) {
    if (args.contains(key) && args[key].is_string()) return args[key].get<std::string>();
    return std::nullopt;
}

// The game's song speed for the speed refusal: the speed the open run's
// launch set (run_state.h's song_speed), else the game's default,
// GAME_DEFAULT_SONG_SPEED, as the Python's started_song_speed gave it.
int game_song_speed(const json& facts) {
    if (const std::optional<long long> set = run_state::song_speed()) return static_cast<int>(*set);
    return kit_fact(facts, "GAME_DEFAULT_SONG_SPEED").get<int>();
}

// The checks on the schedule and the presses, before anything starts. Throws
// PlayRefused.
std::shared_ptr<PlayPlan> read_plan(const std::string& schedule_path, int path_index) {
    auto pp = std::make_shared<PlayPlan>();
    pp->schedule = read_json(schedule_path);
    if (auto r = path_refusal(pp->schedule, schedule_path, path_index)) throw PlayRefused(*r);
    pp->facts = read_json(kit_facts_path());
    if (auto r = speed_refusal(pp->schedule, schedule_path, game_song_speed(pp->facts))) throw PlayRefused(*r);
    pp->plan = press_plan(pp->schedule, schedule_path);
    pp->declined = declined_of(pp->schedule, schedule_path);
    pp->limits = read_play_limits(run_limits_path(), pp->schedule);
    pp->play_reply_cap = Cap{"the run's cap (song_length_ms + RUN_CAP_EXTRA_S)", pp->limits.cap_ms / 1000.0};
    pp->plan_lines = ch_host::plan_lines(pp->schedule, pp->plan, schedule_path);
    return pp;
}

// ch_play_chart with no song_folder, as the Python's ran it: the run's song
// end is not taken from the schedule, so the cap is run_state::cap_for_end's
// for no song length (RUN_CAP_S), in the reply and the play message alike.
void use_cap_for_no_song(PlayPlan& pp) {
    const double cap_s = run_state::cap_for_end(std::nullopt, run_limits_path());
    pp.limits.cap_ms = cap_s * 1000.0;
    pp.play_reply_cap = Cap{"the run's cap with no song folder (RUN_CAP_S)", cap_s};
}

// The play message, on the kit's bindings and `engine` (none searches for
// it). Throws PlayRefused.
void build_message(PlayPlan& pp, std::optional<std::uint64_t> engine) {
    std::vector<Binding> bindings;
    for (const KitBinding& b : kit_bindings()) bindings.push_back({b.element_id, b.action_id});
    const GameInputs game = game_inputs(pp.plan, engine);
    const json entries = play_entries(pp.plan, pp.facts, bindings, game.threshold);
    pp.message = play_message(entries, pp.facts, bindings, game.engine, pp.limits);
}

std::string session_file(const std::string& name) {
    const std::optional<std::string> dir = run_state::session_dir();
    if (!dir) throw PlayRefused("refused: no run is open, so there is no session folder for the logs; nothing started");
    return hydra::join_folder(*dir, name);
}

// One play at a time: ch_play_chart and ch_run_chart both take it, as both
// ran under the Python server's one lock, so two plays never start together.
// It is taken before g_mutex.
std::mutex g_run_mutex;

mcp::ToolResult play_chart(const json& args) {
    std::lock_guard run_lock(g_run_mutex);
    std::lock_guard lock(g_mutex);
    if (running(g_play)) return mcp::ToolResult::ok(kPlayAlreadyRunning);
    const auto score_json = text_arg(args, "score_json");
    const auto schedule_json = text_arg(args, "schedule_json");
    if (!score_json || !schedule_json) return mcp::ToolResult::ok("refused: give score_json and schedule_json");
    const auto route = text_arg(args, "route");
    if (!route && !kit_ready()) return mcp::ToolResult::ok(kNoRouteNoKit);
    if (route && *route != kRouteKit)
        return mcp::ToolResult::ok("unknown route \"" + *route + "\"; routes: " + kRouteKit);
    if (!kit_ready())
        return mcp::ToolResult::ok("route kit: the kit is not set up; call ch_kit_setup first");
    if (run_state::song_held() && run_state::human_launch()) return mcp::ToolResult::ok(kHeldGameRefused);
    const int path_index = args.contains("path_index") && args["path_index"].is_number_integer()
                               ? args["path_index"].get<int>()
                               : 0;
    std::vector<std::string> lines;
    std::shared_ptr<PlayPlan> pp;
    auto p = std::make_shared<Play>();
    try {
        pp = read_plan(*schedule_json, path_index);
        // With a song folder the cap is the schedule's song end's (read_plan's,
        // through run_state::cap_for_end); with none it is the cap for no song end.
        if (!text_arg(args, "song_folder")) use_cap_for_no_song(*pp);
        for (const std::string& l : run_state::ensure_backup()) lines.push_back(l);
        if (const auto log = text_arg(args, "log")) {
            // Whether the path as given is absolute: os_path would make a long
            // relative one full first, so the given text is asked directly.
            p->log_path = std::filesystem::path(hydra::utf8_to_wide(*log)).is_absolute() ? *log : session_file(*log);
            write_csv_header(p->log_path, press_log_columns());
        }
        // ch_play_chart writes no frame clock log, as the Python's did not;
        // ch_run_chart is the run that keeps one.
    } catch (const std::exception& e) {
        return mcp::ToolResult::ok(refusal_line(e.what()));
    }
    p->score_json = *score_json;
    std::set<int> chords;
    for (const PlanPress& press : pp->plan) chords.insert(press.chord);
    p->chord_count = chords.size();
    p->running.store(true);
    g_play = p;
    std::thread(play_body, p, pp).detach();
    lines.push_back("play session started: " + std::to_string(p->chord_count) + " chords from " + *score_json);
    lines.push_back("route: kit (presses through the virtual kit inside the game; the pad read runs once the "
                    "song's engine is found, before the first press)");
    lines.push_back("run cap: " + g_number(pp->play_reply_cap.seconds) + " s");
    for (const std::string& l : pp->plan_lines) lines.push_back(l);
    // The engine search runs on the play's thread (play_body), as the
    // Python's did, so the call returns before the song starts.
    lines.push_back("waiting for a moving clock (cap " + fixed_seconds(cap("ENGINE_SEARCH_CAP_S").seconds) +
                    " s): start the song from the game's menu; a song launched with a bot is played by the bot, "
                    "not by keys");
    return mcp::ToolResult::ok(joined(lines));
}

// How long a part of ch_run_chart took (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _seconds_since).
std::string seconds_since(std::chrono::steady_clock::time_point began) {
    std::ostringstream s;
    s.setf(std::ios::fixed);
    s.precision(2);
    s << std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() << " s";
    return s.str();
}

// ch_run_chart's reply when `part` failed (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _run_stopped): the
// parts that passed, the line naming it, its own reply, then the clean-up's.
mcp::ToolResult run_stopped(std::vector<std::string> lines, const std::string& part,
                            std::chrono::steady_clock::time_point began, const std::string& text,
                            const std::optional<std::string>& teardown = std::nullopt) {
    lines.push_back(part + ": FAILED after " + seconds_since(began) + "; the run stopped at " + part);
    lines.push_back(text);
    if (teardown) lines.push_back(*teardown);
    return mcp::ToolResult::ok(joined(lines));
}

// The clean-up after a part past the watch failed: the kit's teardown, which
// takes the traces out with the kit, then the Star Power watch's stop, so a
// second ch_run_chart is not refused for a watch still running.
std::string kit_and_watch_down() { return kit::teardown() + "\n" + sp::watch_stop(); }

std::string hex_address(std::uint64_t address) {
    std::ostringstream s;
    s << "0x" << std::hex << address;
    return s.str();
}

// ---- a held song (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) _held_engine, _let_go, _release_after_play) ----

// The hold part of the open human launch's status (launch.h's hold_state).
// Throws LaunchFailed when no human launch is open, and as hold_state throws.
std::optional<json> open_hold_state(const Cap& c) {
    std::optional<json> hold;
    if (!run_state::with_human_launch([&](HumanLaunch& l) { hold = hold_state(l, c); }))
        throw LaunchFailed("no human launch is open");
    return hold;
}

std::string hold_word(const std::optional<json>& hold) {
    return hold && hold->contains("state") && (*hold)["state"].is_string() ? (*hold)["state"].get<std::string>()
                                                                           : std::string();
}

// The engine's address through the pointer path (kit.ts's engineByPath), read
// on the next GameManager.Update return. The agent waits at most
// KIT_PRESS_CAP_S for that Update, and the reply gets that again
// (kit_tools.py's (removed; git show b205e16ed:tools/ch_mcp/kit_tools.py) watch_cap_s), as for the pad read. Throws as kit_request
// does, and std::runtime_error when the reply holds no address.
std::uint64_t engine_by_path() {
    const Cap press = cap("KIT_PRESS_CAP_S");
    const json r =
        kit_request({{"type", "engine_by_path"}, {"cap_s", press.seconds}}, Cap{"KIT_PRESS_CAP_S twice", press.seconds * 2});
    try {
        return std::stoull(r.at("engine").get<std::string>(), nullptr, 16);
    } catch (const std::exception&) {
        throw std::runtime_error("the kit agent's engine_by_path reply holds no address: " + r.dump());
    }
}

// Why the engine address a held run read by the pointer path may not be
// played on, or nullopt (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) check_held_engine). It must be one of
// the objects the engine search's own scan (GameMemory::scan_for_engine) finds
// holding the normal-mode window pattern (GameMemory::normal_pattern), on the
// game opened read-only, and it must hold a hit window
// (GameMemory::holds_a_window), as the search's live engine must. The
// build-drift check (GameMemory::verify_targets) runs before the scan, as
// the Python's did. Throws GameMemoryError when the game cannot be opened or
// read, no build has been read yet, or the check finds the build moved.
std::optional<std::string> held_engine_refusal(std::uint64_t address) {
    const std::optional<AttachFacts> f = attach_facts();
    if (!f) throw GameMemoryError("no build read yet; call ch_attach first");
    GameMemory memory(run_state::kProcessName, FieldOffsets::load(f->facts_table, f->build));
    memory.verify_targets();  // the build-drift check, before the scan reads by its RVAs
    const std::vector<std::uint64_t> hits = memory.scan_for_engine(memory.normal_pattern());
    if (std::find(hits.begin(), hits.end(), address) == hits.end())
        return "the engine by path, " + hex_address(address) + ", is not among the " + std::to_string(hits.size()) +
               " objects holding the normal-mode window pattern (GameMemory::scan_for_engine)";
    if (!memory.holds_a_window(address))
        return "the engine by path, " + hex_address(address) +
               ", holds no hit window, so it is an empty or freed object (GameMemory::holds_a_window)";
    return std::nullopt;
}

// A held run's engine: wait for the hold to say held (asked every
// LAUNCH_POLL_S, within ENGINE_SEARCH_CAP_S, the wait a song gets to start),
// then engine_by_path, then held_engine_refusal on it. Returns the address
// and its line, or nullopt and why.
std::pair<std::optional<std::uint64_t>, std::string> held_engine() {
    const Cap poll = cap("LAUNCH_POLL_S");
    const Cap read = cap("READ_CAP_S");
    const Cap search = cap("ENGINE_SEARCH_CAP_S");
    const Cap status_cap{poll.name + " + " + read.name, poll.seconds + read.seconds};
    const auto began = std::chrono::steady_clock::now();
    std::optional<json> hold;
    while (true) {
        try {
            hold = open_hold_state(status_cap);
        } catch (const std::exception& e) {
            return {std::nullopt, std::string("the launch agent's status failed: ") + e.what()};
        }
        const std::string state = hold_word(hold);
        if (state == kHoldHeld) break;
        if (state != kHoldArmed) return {std::nullopt, hold ? hold_line(*hold) : std::string("no hold")};
        if (std::chrono::steady_clock::now() - began >= search.duration())
            return {std::nullopt, "the song was not held within " + ch_facts::py_float_repr(search.seconds) + " s (" + search.name +
                                      "); " + hold_line(*hold)};
        wait_capped(poll, [] { return false; });
    }
    std::uint64_t address = 0;
    try {
        address = engine_by_path();
    } catch (const std::exception& e) {
        return {std::nullopt, std::string("the kit agent's engine_by_path failed: ") + e.what()};
    }
    std::optional<std::string> refusal;
    try {
        refusal = held_engine_refusal(address);
    } catch (const GameMemoryError& e) {
        return {std::nullopt, std::string("checking the engine by path failed: ") + e.what()};
    }
    if (refusal) return {std::nullopt, *refusal};
    return {address, "engine " + hex_address(address) + "; " + hold_line(*hold)};
}

// Release a held song and wait for the launch agent to say released, within
// STALL_S: the play's frozen stop ends a play whose clock stands still longer
// than that, so a later release would come too late. Returns whether it was
// released and the line saying what became of it.
std::pair<bool, std::string> let_go() {
    const Cap read = cap("READ_CAP_S");
    json reply;
    try {
        if (!run_state::with_human_launch([&](HumanLaunch& l) { reply = request_release(l, read); }))
            return {false, "release: FAILED, the request failed: no human launch is open"};
    } catch (const std::exception& e) {
        return {false, std::string("release: FAILED, the request failed: ") + e.what()};
    }
    if (!truthy(reply.value("released", json())))
        return {false, "release: REFUSED, the launch agent says: " + value_text(reply.value("reason", json()))};
    if (truthy(reply.value("cancelled", json()))) {
        // The song never reached its first frame, so nothing was held and
        // nothing needs releasing; the agent will not hold it later.
        const json h = reply.contains("hold") && reply["hold"].is_object() ? reply["hold"] : json::object();
        return {true, "release: done, the hold was cancelled before the song was ready; " + hold_line(h)};
    }
    const Cap stall = cap("STALL_S");
    const Cap poll = cap("LAUNCH_POLL_S");
    const auto began = std::chrono::steady_clock::now();
    while (true) {
        std::optional<json> hold;
        try {
            hold = open_hold_state(read);
        } catch (const std::exception& e) {
            return {false, std::string("release: FAILED, the status failed: ") + e.what()};
        }
        const std::string state = hold_word(hold);
        if (state == kHoldReleased) return {true, "release: done; " + hold_line(*hold)};
        if (state != kHoldHeld && state != kHoldReleasing)
            return {false, "release: FAILED; " + (hold ? hold_line(*hold) : std::string("no hold"))};
        if (std::chrono::steady_clock::now() - began >= stall.duration())
            return {false, "release: MISSED, not released within " + ch_facts::py_float_repr(stall.seconds) + " s (" + stall.name +
                               "); " + hold_line(*hold)};
        wait_capped(poll, [] { return false; });
    }
}

// Wait for the kit agent's reply to the play message, which comes once it
// holds the whole schedule, then release the hold at once (let_go). Returns
// nullopt when released, or the text that stops the run: a play that ended
// before its reply, or a release that was refused or missed. `play_cap`, the
// play reply's own cap, bounds the wait.
std::optional<std::string> release_after_play(Play& p, const Cap& play_cap) {
    const Cap poll = cap("LAUNCH_POLL_S");
    const auto began = std::chrono::steady_clock::now();
    while (!p.play_replied.load()) {
        if (!p.running.load() || std::chrono::steady_clock::now() - began >= play_cap.duration()) {
            std::vector<std::string> said = {
                "the play ended before the kit agent replied to it; the song was not released by the play"};
            for (std::string& l : play_lines(p)) said.push_back(std::move(l));
            said.push_back(let_go().second);
            return joined(said);
        }
        wait_capped(poll, [&] { return p.play_replied.load() || !p.running.load(); }, &p.pressed);
    }
    auto [released, line] = let_go();
    if (released) return std::nullopt;
    return line;
}

// The first run number whose files are not in the session folder yet, so a
// worker started again in the same session never writes over a kept run.
int next_run_number(const std::string& folder) {
    for (int n = 1;; ++n) {
        const std::string tail = std::to_string(n);
        bool used = false;
        for (const char* name : {"builds-", "press-", "frame_clock-", "misses-", "hits-"}) {
            const std::string ext = std::string(name) == "builds-" ? ".json" : ".csv";
            std::error_code ec;
            if (std::filesystem::exists(hydra::os_path(hydra::join_folder(folder, name + tail + ext)), ec)) used = true;
        }
        if (!used) return n;
    }
}

mcp::ToolResult run_chart(const json& args) {
    std::lock_guard run_lock(g_run_mutex);
    if (play_running()) return mcp::ToolResult::ok(kPlayAlreadyRunning);
    const auto song_folder = text_arg(args, "song_folder");
    const auto score_json = text_arg(args, "score_json");
    const auto schedule_json = text_arg(args, "schedule_json");
    if (!song_folder || !score_json || !schedule_json)
        return mcp::ToolResult::ok("refused: give song_folder, score_json and schedule_json");
    const auto kit_player = text_arg(args, "kit_player");
    const int path_index = args.contains("path_index") && args["path_index"].is_number_integer()
                               ? args["path_index"].get<int>()
                               : 0;
    const bool hit_trace = args.contains("hit_trace") && args["hit_trace"].is_boolean() && args["hit_trace"].get<bool>();
    if (args.contains("probes_json") && !args["probes_json"].is_null())
        return mcp::ToolResult::ok("refused: probes_json is ch_edge_probe's probes file, and ch_edge_probe is not "
                                   "part of the C++ host: the user dropped it from the port (answer 6 of the CH1 "
                                   "plan, \"Drop both\"); nothing started");
    std::shared_ptr<PlayPlan> pp;
    std::string chart_folder;
    std::optional<long long> song_end_ms;
    auto p = std::make_shared<Play>();
    std::string builds_path;
    try {
        pp = read_plan(*schedule_json, path_index);
        pp->read_pads = false;
        chart_folder = schedule_chart_folder(pp->schedule, *schedule_json);
        if (!menu::same_folder(*song_folder, chart_folder))
            return mcp::ToolResult::ok("refused: song_folder " + *song_folder +
                                       " is not the folder of the schedule's chart, " + chart_folder +
                                       "; nothing started");
        // read_plan refused a schedule with no numeric song_length_ms.
        song_end_ms = std::llround(pp->schedule["song_length_ms"].get<double>());
        const std::optional<std::string> dir = run_state::session_dir();
        if (!dir) throw PlayRefused("refused: no run is open, so there is no session folder for the logs; nothing started");
        const std::string n = std::to_string(next_run_number(*dir));
        builds_path = hydra::join_folder(*dir, "builds-" + n + ".json");
        p->log_path = hydra::join_folder(*dir, "press-" + n + ".csv");
        p->frame_clock_path = hydra::join_folder(*dir, "frame_clock-" + n + ".csv");
        p->miss_path = hydra::join_folder(*dir, "misses-" + n + ".csv");
        if (hit_trace) p->hit_path = hydra::join_folder(*dir, "hits-" + n + ".csv");
    } catch (const std::exception& e) {
        return mcp::ToolResult::ok(refusal_line(e.what()));
    }
    try {
        // The launch agent is in the record, first, only for a game the host
        // launched for a human player (game_tools.py's (removed; git show b205e16ed:tools/ch_mcp/game_tools.py) run_agent_paths).
        std::vector<std::string> agents = {state_agent_path(), kit::kit_agent_path()};
        if (run_state::human_launch()) agents.insert(agents.begin(), run_state::launch_agent_path());
        const json record = builds_record(agents, pp->schedule);
        std::ofstream out(hydra::os_path(builds_path), std::ios::binary | std::ios::trunc);
        out << record.dump(2, ' ', true) << "\n";
        if (!out) throw std::runtime_error("could not write " + builds_path);
    } catch (const std::exception& e) {
        return mcp::ToolResult::ok("refused: could not write the run's builds record " + builds_path + ": " +
                                   e.what() + "; nothing started");
    }
    std::vector<std::string> lines;
    const double cap_s = pp->play_reply_cap.seconds;

    auto began = std::chrono::steady_clock::now();
    const std::string attached = attach();
    if (!state_attached()) return run_stopped(lines, "attach", began, attached);
    lines.push_back("attach: ok, " + seconds_since(began));

    began = std::chrono::steady_clock::now();
    std::optional<std::string> loaded;
    try {
        loaded = menu::loaded_folder(state_read(cap("READ_CAP_S")));
    } catch (const StateUnread& e) {
        return run_stopped(lines, "song check", began, std::string("no read came back: ") + e.what() + "; nothing pressed");
    }
    if (!menu::same_folder(loaded, chart_folder))
        return run_stopped(lines, "song check", began,
                           "the game has the song folder " + (loaded ? json(*loaded).dump() : std::string("null")) +
                               " loaded, not the schedule's chart folder " + chart_folder + "; nothing pressed");
    lines.push_back("song check: ok, " + seconds_since(began) + ", " + *loaded + " is loaded");

    began = std::chrono::steady_clock::now();
    const kit::RunSetup setup = kit::setup_for_run(kit_player);
    if (!setup.built) return run_stopped(lines, "kit setup", began, setup.text);
    lines.push_back("kit setup: ok, " + seconds_since(began));

    // A held song's clock stands still, so the moving-clock search cannot
    // find its engine: the kit agent reads it by the pointer path instead,
    // and the play below releases the hold. From here to the release, every
    // stop asks for the release too, so no exit leaves the song held.
    const bool held = run_state::song_held() && run_state::human_launch();
    auto stopped = [&](const std::string& part, std::chrono::steady_clock::time_point at, std::string text,
                       const std::optional<std::string>& teardown) {
        if (held) text += "\n" + let_go().second;
        return run_stopped(lines, part, at, text, teardown);
    };
    try {
    // The run's search is the play's, over normal-mode engines only
    // (game_tools.find_run_engine): the watch shares its engine with the play,
    // and the auto-player does not play a precision-mode one.
    sp::EngineSearch search = [] {
        try {
            return find_engine_fresh(cap("ENGINE_SEARCH_CAP_S"), true);
        } catch (const EngineSearchTimeout& e) {
            throw EngineSearchTimeout(std::string(e.what()) +
                                      " (ch_run_chart searched normal-mode engines only, as ch_play_chart does; "
                                      "a precision-mode engine is not found here)");
        }
    };
    if (held) {
        began = std::chrono::steady_clock::now();
        const auto [found, text] = held_engine();
        if (!found) return stopped("engine by path", began, text, kit::teardown());
        lines.push_back("engine by path: ok, " + seconds_since(began) + ", " + text);
        const std::uint64_t at = *found;
        search = [at] { return at; };
    }

    began = std::chrono::steady_clock::now();
    const sp::RunWatch watch = sp::watch_for_run(cap_s, search, song_end_ms);
    if (!watch.engine) return stopped("watch", began, watch.text, kit::teardown());
    const std::uint64_t engine = *watch.engine;
    lines.push_back("watch: ok, " + seconds_since(began) + ", engine " + hex_address(engine) + ", " + watch.text);
    if (auto said = run_state::tell_recorder("engine " + hex_address(engine))) lines.push_back(*said);
    lines.push_back(run_state::recorder_samples_line());

    began = std::chrono::steady_clock::now();
    try {
        const std::string pad = pad_read();
        std::lock_guard lock(p->m);
        p->pad_line = "pad read: ok, " + pad;
        lines.push_back("pad read: ok, " + seconds_since(began) + ", " + pad);
    } catch (const std::exception& e) {
        return stopped("pad read", began, e.what(), kit_and_watch_down());
    }

    began = std::chrono::steady_clock::now();
    try {
        build_message(*pp, engine);
    } catch (const std::exception& e) {
        return stopped("play", began, refusal_line(e.what()), kit_and_watch_down());
    }
    // The play message's clock address is the traces' too: one sum of the
    // engine and OFF_SONG_CLOCK.
    const std::uint64_t clock_addr = pp->message.at("clock_addr").get<std::uint64_t>();

    began = std::chrono::steady_clock::now();
    {
        std::string why;
        try {
            p->miss_block = read_json(ch_mcp_file("miss_trace.json"));
            const TraceStarted s = miss_trace_started(
                kit_request(miss_trace_start_message(p->miss_block, engine, clock_addr), cap("KIT_PRESS_CAP_S")));
            if (s.hooked) {
                lines.push_back("miss trace: ok, " + seconds_since(began) + ", " + s.text);
            } else {
                why = s.text + "; its hook is out";
                try {
                    kit_request({{"type", kMissTraceStop}}, cap("KIT_PRESS_CAP_S"));
                } catch (const std::exception& e) {
                    why = s.text + "; its hook may still be in until the kit's teardown: " + e.what();
                }
            }
        } catch (const std::exception& e) {
            why = std::string("the kit agent did not hook the miss handler: ") + e.what();
        }
        if (!why.empty()) return stopped("miss trace", began, why, kit_and_watch_down());
    }

    if (hit_trace) {
        began = std::chrono::steady_clock::now();
        std::string why;
        try {
            const json block = read_json(ch_mcp_file("hit_trace.json"));
            const TraceStarted s = hit_trace_started(kit_request(
                hit_trace_start_message(block, p->miss_block, engine, clock_addr), cap("KIT_PRESS_CAP_S")));
            if (s.hooked) {
                lines.push_back("hit trace: ok, " + seconds_since(began) + ", " + s.text);
            } else {
                why = s.text + "; its hooks are out";
                try {
                    kit_request({{"type", kHitTraceStop}}, cap("KIT_PRESS_CAP_S"));
                } catch (const std::exception& e) {
                    why = s.text + "; its hooks may still be in until the kit's teardown: " + e.what();
                }
            }
        } catch (const std::exception& e) {
            why = std::string("the kit agent did not start the hit trace: ") + e.what();
        }
        // The kit's teardown takes the miss trace out with it.
        if (!why.empty()) return stopped("hit trace", began, why, kit_and_watch_down());
    }

    began = std::chrono::steady_clock::now();
    try {
        write_csv_header(p->log_path, press_log_columns());
    } catch (const std::exception& e) {
        p->log_note = std::string("press log not written to ") + p->log_path + ": " + e.what();
    }
    p->score_json = *score_json;
    std::set<int> chords;
    for (const PlanPress& press : pp->plan) chords.insert(press.chord);
    p->chord_count = chords.size();
    p->running.store(true);
    {
        std::lock_guard lock(g_mutex);
        g_play = p;
    }
    std::thread(play_body, p, pp).detach();
    if (held) {
        if (auto why = release_after_play(*p, pp->play_reply_cap)) {
            p->stop_asked.store(true);
            p->waker.wake();
            wait_capped(cap("READ_CAP_S"), [&] { return !p->running.load(); }, &p->pressed);
            // The release was asked already, so the stop asks for none.
            return run_stopped(lines, "release", began, *why, kit_and_watch_down());
        }
        lines.push_back("release: ok, " + seconds_since(began) + " after the play started");
    }
    } catch (...) {
        if (held) let_go();
        throw;
    }
    const WaitResult first = wait_capped(pp->play_reply_cap, [&] {
        std::lock_guard lock(p->m);
        return !p->rows.empty() || !p->running.load();
    }, &p->pressed);
    bool no_rows = false;
    {
        std::lock_guard lock(p->m);
        no_rows = p->rows.empty();
    }
    if (no_rows) {
        p->stop_asked.store(true);
        p->waker.wake();
        wait_capped(cap("READ_CAP_S"), [&] { return !p->running.load(); }, &p->pressed);
        std::vector<std::string> said = play_lines(*p);
        if (first.capped())
            said.insert(said.begin(), "no press inside the run cap of " + ch_facts::py_float_repr(cap_s) +
                                          " s; the call stopped the run");
        return run_stopped(lines, "play", began, joined(said), kit_and_watch_down());
    }
    json first_row;
    {
        std::lock_guard lock(p->m);
        first_row = p->rows.front();
    }
    lines.push_back("play: ok, " + seconds_since(began) + " to the first press, " + std::to_string(p->chord_count) +
                    " chords from " + *score_json + ", run cap " + g_number(cap_s) + " s");
    for (const std::string& l : pp->plan_lines) lines.push_back(l);
    lines.push_back("builds record: " + builds_path);
    {
        std::lock_guard lock(p->m);
        lines.push_back(press_log_line(*p));
    }
    lines.push_back(miss_line(*p));
    if (!p->hit_path.empty()) lines.push_back(hit_line(*p));
    lines.push_back(first_press_line({first_row}));
    return mcp::ToolResult::ok(joined(lines));
}

std::vector<std::string> stop_lines() {
    std::shared_ptr<Play> p;
    {
        std::lock_guard lock(g_mutex);
        p = g_play;
    }
    if (!p) return {"no play session has run"};
    if (!running(p)) {
        std::vector<std::string> lines = {"no play session is running"};
        for (const std::string& l : play_lines(*p)) lines.push_back(l);
        return lines;
    }
    p->stop_asked.store(true);
    p->waker.wake();
    std::vector<std::string> lines = play_lines(*p);
    lines.push_back("stopped");
    return lines;
}

const json kObject = {{"type", "object"}};

const ch_host::ToolFile kFile("play_tools", [](ch_host::Registry& r) {
    r.add_tool({"ch_play_chart",
                "Start the auto-player on the virtual kit on `schedule_json`, the hydra_replay schedule of one path "
                "of the chart whose score JSON is `score_json`. `log` is where the press log goes (a relative path "
                "goes in the session folder). `route` may only be \"kit\". A schedule made from another path than "
                "`path_index`, or at another song speed than the game's, is refused. With `song_folder` the run "
                "cap is the schedule's song end plus RUN_CAP_EXTRA_S; with none it is RUN_CAP_S. The call returns "
                "at once and the engine search runs after it: start the song from the game's menu.",
                {{"type", "object"},
                 {"properties",
                  {{"score_json", {{"type", "string"}}},
                   {"schedule_json", {{"type", "string"}}},
                   {"log", {{"type", "string"}}},
                   {"song_folder", {{"type", "string"}}},
                   {"route", {{"type", "string"}}},
                   {"path_index", {{"type", "integer"}}}}},
                 {"required", {"score_json", "schedule_json"}}},
                nullptr,
                play_chart});
    r.add_tool({"ch_run_chart",
                "Start a run in one call: attach, the song check, kit setup, the Star Power watch and the play.",
                {{"type", "object"},
                 {"properties",
                  {{"song_folder", {{"type", "string"}}},
                   {"score_json", {{"type", "string"}}},
                   {"schedule_json", {{"type", "string"}}},
                   {"kit_player", {{"type", "string"}}},
                   {"path_index", {{"type", "integer"}}},
                   {"probes_json", {{"type", "string"}}},
                   {"hit_trace", {{"type", "boolean"}}}}},
                 {"required", {"song_folder", "score_json", "schedule_json"}}},
                nullptr,
                run_chart});
    r.add_tool({"ch_play_status",
                "The press log's path, the play session's counts, its stop reason when it ended, and every press "
                "row, newest first.",
                kObject, nullptr, [](const json&) {
                    std::shared_ptr<Play> p;
                    {
                        std::lock_guard lock(g_mutex);
                        p = g_play;
                    }
                    if (!p) return mcp::ToolResult::ok("no play session has run");
                    return mcp::ToolResult::ok(joined(play_lines(*p)));
                }});
    r.add_tool({"ch_play_stop", "Tell the play session to stop at its next clock read, then show the result so far.",
                kObject, nullptr, [](const json&) { return mcp::ToolResult::ok(joined(stop_lines())); }});
    r.add_open_items([]() -> std::vector<std::string> {
        std::lock_guard lock(g_mutex);
        if (running(g_play)) return {"a play session is running; call ch_play_stop"};
        return {};
    });
    run_state::add_stop_hook("play", [] {
        std::shared_ptr<Play> p;
        {
            std::lock_guard lock(g_mutex);
            p = g_play;
        }
        if (!running(p)) return std::vector<std::string>{};
        return stop_lines();
    });
});

}  // namespace

bool play_running() {
    std::lock_guard lock(g_mutex);
    return running(g_play);
}

std::string schedule_chart_folder(const json& schedule, const std::string& schedule_path) {
    const json chart = schedule.is_object() ? schedule.value("chart", json()) : json();
    if (!chart.is_string() || chart.get<std::string>().empty())
        throw PlayRefused("refused: " + schedule_path +
                          " names no chart, so the song it is for is unknown; make it again with hydra_replay "
                          "schedule; nothing started");
    const std::string text = chart.get<std::string>();
    // Read as given: os_path would make a relative path full first.
    const std::filesystem::path path = std::filesystem::u8path(text);
    if (!path.is_absolute())
        throw PlayRefused("refused: " + schedule_path + " names its chart by the relative path " + text +
                          ", so the song folder it is for is unknown; make it again with an absolute --chart; "
                          "nothing started");
    return path.parent_path().u8string();
}

json miss_trace_start_message(const json& block, std::uint64_t engine_addr, std::uint64_t clock_addr) {
    return {{"type", kMissTraceStart}, {"block", block}, {"engine_addr", engine_addr}, {"clock_addr", clock_addr}};
}

json hit_trace_start_message(const json& block, const json& miss_block, std::uint64_t engine_addr,
                             std::uint64_t clock_addr) {
    json note = json::object();
    for (const char* key : kNoteBlockKeys) note[key] = miss_block.at(key);
    return {{"type", kHitTraceStart}, {"block", block}, {"note", note}, {"engine_addr", engine_addr},
            {"clock_addr", clock_addr}};
}

TraceStarted miss_trace_started(const json& reply) {
    const json columns = reply.value("columns", json());
    const json want = trace::miss_row_fields();
    if (columns != want)
        return {false, "the kit agent's miss trace columns are " + columns.dump() + ", not " + want.dump()};
    return {true, "handler hooked at " + value_text(reply.value("hooked", json()))};
}

TraceStarted hit_trace_started(const json& reply) {
    const json columns = reply.value("columns", json());
    json want = json::object();
    for (const auto& [kind, fields] : trace::hit_trace_fields()) want[kind] = fields;
    if (columns != want)
        return {false, "the kit agent's hit trace columns are " + columns.dump() + ", not " + want.dump()};
    const json hooked = reply.value("hooked", json::object());
    std::string text;
    for ([[maybe_unused]] const auto& [kind, fields] : trace::hit_trace_fields())
        text += (text.empty() ? "" : ", ") + kind + " at " +
                value_text(hooked.is_object() ? hooked.value(kind, json()) : json());
    return {true, "hooked " + text};
}

std::string miss_trace_end(const json& reply, const json& block, const std::string& path) {
    if (!truthy(reply.value("stopped", json())))
        return "miss trace missing, not written to " + path +
               ": the kit agent had no trace in (a kit teardown takes it out with the kit)";
    std::vector<std::vector<std::string>> rows;
    try {
        rows = trace::miss_csv_rows(reply, block);
        trace::write_csv(path, trace::miss_csv_columns(), rows);
    } catch (const std::exception& e) {
        return "miss trace not written to " + path + ": " + e.what();
    }
    // Every outcome's count, a zero too, in miss_outcomes' order, as the
    // Python's _end_miss_trace printed them.
    const std::vector<std::string>& columns = trace::miss_csv_columns();
    const std::size_t at =
        static_cast<std::size_t>(std::find(columns.begin(), columns.end(), "outcome") - columns.begin());
    std::string counted;
    for (const std::string& word : trace::miss_outcomes()) {
        const auto n = std::count_if(rows.begin(), rows.end(), [&](const auto& row) { return row.at(at) == word; });
        counted += (counted.empty() ? "" : ", ") + std::to_string(n) + " " + word;
    }
    std::string extra;
    if (truthy(reply.value("other_engine", json())))
        extra += "; " + value_text(reply["other_engine"]) + " calls on another engine left out";
    if (truthy(reply.value("errors", json())))
        extra += "; " + value_text(reply["errors"]) + " reads failed, the first: " +
                 value_text(reply.value("first_error", json()));
    return "miss trace: " + path + " (" + plural(rows.size(), "call", "calls") + ": " + counted + extra + ")";
}

std::string hit_trace_end(const json& reply, const std::string& path) {
    if (!truthy(reply.value("stopped", json())))
        return "hit trace missing, not written to " + path +
               ": the kit agent had no trace in (a kit teardown takes it out with the kit)";
    std::vector<std::vector<std::string>> rows;
    std::string counts;
    try {
        rows = trace::hit_csv_rows(reply);
        for ([[maybe_unused]] const auto& [kind, fields] : trace::hit_trace_fields())
            counts += (counts.empty() ? "" : ", ") + std::to_string(reply.at("kinds").at(kind).value("rows", json::array()).size()) +
                      " " + kind;
        trace::write_csv(path, trace::hit_csv_columns(), rows);
    } catch (const std::exception& e) {
        return "hit trace not written to " + path + ": " + e.what();
    }
    std::string extra;
    if (truthy(reply.value("other_engine", json())))
        extra += "; " + value_text(reply["other_engine"]) + " calls on another engine left out";
    if (truthy(reply.value("null_note", json())))
        extra += "; " + value_text(reply["null_note"]) + " hits with no note left out";
    if (truthy(reply.value("errors", json())))
        extra += "; " + value_text(reply["errors"]) + " reads failed, the first: " +
                 value_text(reply.value("first_error", json()));
    return "hit trace: " + path + " (" + plural(rows.size(), "row", "rows") + ": " + counts + extra + ")";
}

}  // namespace ch_host
