// The play tools of ch_host.exe: ch_play_chart, ch_run_chart, ch_play_status
// and ch_play_stop.
//
// A play hands the kit agent one `play` message (play_message.h builds it)
// and turns each event the agent sends back into a press log row. The agent
// fires every press on the game's frames; nothing here times a press. The
// press_schedule.ts contract block names every message and event field.
//
// Ported from ch_play_chart, ch_run_chart, ch_play_status, ch_play_stop and
// _play_body in tools/ch_mcp/game_tools.py, play_in_game and
// collect_frame_clock in tools/ch_probe/experiments/play_chart.py, and
// GamePlayer in tools/ch_mcp/kit_tools.py. The "keys" route is not ported:
// capability 6 is dead (the CH1 plan, "The tools").

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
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

#include "core/winstr.h"
#include "game_memory.h"
#include "kit_session.h"
#include "play_message.h"
#include "play_tools.h"
#include "read_tools.h"
#include "run_state.h"
#include "tools.h"
#include "waits.h"

namespace ch_host {

namespace {

using nlohmann::json;

// ---- the words of the kit agent's contract (kit.ts) and the press log ------

const char* const kRouteKit = "kit";
const char* const kPlayAlreadyRunning = "a play session is already running; call ch_play_stop first";
const char* const kNoRouteNoKit = "refused: no route given and the kit is not set up; call ch_kit_setup first";

// The press log's send column words (play_chart.py's SENT, DECLINED, SKIP_FILL).
const char* const kSent = "sent";
const char* const kDeclined = "declined";
const char* const kSkipFill = "skip_fill";

// The kit agent's event kinds and stop reasons (kit_tools.py's EVENT_ and
// STOP_REASON_ words, which kit.ts sends).
const char* const kEventSkipped = "skipped";
const char* const kEventSent = "sent";
const char* const kEventPastBand = "past_band";
const char* const kEventStop = "stop";
const char* const kEventError = "agent_error";
const char* const kStopJumpedBack = "jumped_back";
const std::set<std::string> kStopWords = {"done", "past_end", "stopped", "cap", "frozen"};

// The fields a sent event and a past_band event must hold (kit_tools.py's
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

// The press log's line (game_tools.py's _press_log_line).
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

// What the send column says for `press` (play_chart.py's send_word).
std::string send_word(const PlanPress& press, const std::map<int, bool>& declined) {
    if (press.rule == kSkipFill) return kSkipFill;
    auto it = declined.find(press.chord);
    return (it != declined.end() && it->second) ? kDeclined : kSent;
}

// The agent_note of a press the agent sent a past_band event for
// (play_chart.py's past_band_note).
std::string past_band_note(const json& ev) {
    const json& band = ev.at("band");
    const std::string front = band.at("from_strict").get<bool>() ? "(" : "[";
    return ev.at("kind").get<std::string>() + " band " + front + band.at("from_ms").dump() + ", " +
           band.at("to_ms").dump() + "] read " + ev.at("clock_ms").dump();
}

// A frame clock value as the Python wrote it: a whole double as a whole
// number, as JSON would have given it.
std::string clock_text(double d) {
    // json's text of a double is the shortest one that reads back the same,
    // with ".0" after a whole one; the Python wrote a whole one bare.
    std::string s = json(d).dump();
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    return s;
}

// The rows of one frame clock message (kit_tools.py's frame_clock_rows).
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
    std::vector<PlanPress> plan;
    std::map<int, bool> declined;
    json message;
    Cap play_reply_cap;  // the play message's reply comes once the agent has the whole schedule
};

// The live engine's address and the game's dynamics threshold, read raw from
// the game (game_memory.h). The engine is searched fresh for every play
// (read_tools.h's find_engine_fresh, capped by ENGINE_SEARCH_CAP_S), as the
// Python's live_in_game searched at the start of each play: a song restart
// makes a new engine object. The threshold is read only when a press holds a
// ghost gem, as play_chart.py's with_axes read it; otherwise it stays unset.
struct GameInputs {
    std::uint64_t engine = 0;
    std::optional<int> threshold;
};

bool holds_ghost(const std::vector<PlanPress>& plan) {
    for (const PlanPress& press : plan)
        for (const std::string& d : press.dynamics)
            if (d == "ghost") return true;
    return false;
}

// `engine` is the address to read from when the caller found it already
// (ch_run_chart's watch); without it the engine search runs here.
GameInputs game_inputs(const std::vector<PlanPress>& plan, std::optional<std::uint64_t> engine = std::nullopt) {
    GameInputs in;
    try {
        in.engine = engine ? *engine : find_engine_fresh(cap("ENGINE_SEARCH_CAP_S"));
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

// The pad read before the play (game_tools.py's _pad_read): which pad path
// the song's drums player is on. The block is kit_facts.json's SLOT53, the
// same block the play message carries (pad_read.json's, without its about
// text). Returns the line for the status, or throws PlayRefused with why.
std::string pad_read() {
    const json block = kit_fact(read_json(kit_facts_path()), "SLOT53");
    const Cap press = cap("KIT_PRESS_CAP_S");
    // The agent waits up to KIT_PRESS_CAP_S for the next GameManager.Update,
    // and the reply gets that again (kit_tools.py's watch_cap_s).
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
    return "pad read: ok, player " + text_of(r.value("player_class", json())) + " at 0x" +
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

// The play loop (play_chart.py's play_in_game). Returns the number of the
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
    auto start = [&] { kit_request(pp.message, pp.play_reply_cap); };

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
                end("stopped", "asked to stop; the agent sent no stop within " + json(press_cap.seconds).dump() +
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
    }
}

// The frame clock logs the agent owes after its stop events
// (play_chart.py's collect_frame_clock and game_tools.py's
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

// The play thread (game_tools.py's _play_body on the kit route).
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
        {
            const std::string line = pad_read();
            std::lock_guard lock(p->m);
            p->pad_line = line;
        }
        plays = play_events(*p, *pp);
    } catch (const std::exception& e) {
        std::lock_guard lock(p->m);
        p->error = e.what();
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
}

// ch_play_status's lines (game_tools.py's _play_lines, the parts this port
// carries; the report of NP-CH1-P1b lists the rest).
std::vector<std::string> play_lines(const Play& p) {
    std::lock_guard lock(p.m);
    std::vector<std::string> lines;
    if (!p.log_path.empty()) lines.push_back(press_log_line(p));
    if (!p.pad_line.empty()) lines.push_back(p.pad_line);
    if (!p.frame_clock_note.empty()) lines.push_back(p.frame_clock_note);
    lines.push_back("play session: " + std::to_string(p.chord_count) + " chords from " + p.score_json);
    if (p.running.load()) {
        lines.push_back("running: " + std::to_string(p.rows.size()) + " presses so far");
    } else {
        lines.push_back("ended: " + (!p.error.empty() ? "error: " + p.error : p.stop_word));
        if (p.threshold) lines.push_back("dynamics threshold: " + std::to_string(*p.threshold));
        if (!p.message.empty()) lines.push_back(p.message);
        std::string sent = "sent " + std::to_string(p.sent);
        if (p.declined) sent += ", declined " + std::to_string(p.declined);
        if (p.skip_fill) sent += ", wrong-pad presses for skipped fills " + std::to_string(p.skip_fill);
        lines.push_back(sent);
        if (p.jumped_back > 0)
            lines.push_back("the song clock jumped back during the run: the counts above cover the part after the "
                            "jump; the rows below keep all " + std::to_string(p.rows.size()) + " presses");
    }
    if (p.rows.empty()) {
        lines.push_back("first press: none, no chord was pressed");
    } else {
        std::string header;
        for (const std::string& c : press_log_columns()) header += (header.empty() ? "" : ",") + c;
        lines.push_back(header);
        for (auto it = p.rows.rbegin(); it != p.rows.rend(); ++it) {
            std::string line;
            for (std::size_t k = 0; k < press_log_columns().size(); ++k) {
                const std::string& c = press_log_columns()[k];
                line += (k ? "," : "") + (it->contains(c) ? csv_value((*it)[c]) : std::string());
            }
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

// The game's song speed for the speed refusal. See the report of task
// NP-CH1-P1b: run_state.h holds no song speed, so a run the host started is
// refused here rather than assumed to be at the game's default; a game the
// host did not start is at the game's default, GAME_DEFAULT_SONG_SPEED.
int game_song_speed(const json& facts) {
    if (run_state::launched())
        throw PlayRefused("refused: run_state.h records no song speed for the open run, so the speed the "
                          "schedule must match is unknown; nothing started");
    return kit_fact(facts, "GAME_DEFAULT_SONG_SPEED").get<int>();
}

// The checks and the message, before anything starts. Throws PlayRefused.
std::shared_ptr<PlayPlan> plan_play(const std::string& schedule_path, int path_index,
                                    std::optional<std::uint64_t> engine = std::nullopt) {
    const json schedule = read_json(schedule_path);
    if (auto r = path_refusal(schedule, schedule_path, path_index)) throw PlayRefused(*r);
    const json facts = read_json(kit_facts_path());
    if (auto r = speed_refusal(schedule, schedule_path, game_song_speed(facts))) throw PlayRefused(*r);
    auto pp = std::make_shared<PlayPlan>();
    pp->plan = press_plan(schedule, schedule_path);
    pp->declined = declined_of(schedule, schedule_path);
    const PlayLimits limits = read_play_limits(run_limits_path(), schedule);
    pp->play_reply_cap = Cap{"the run's cap (song_length_ms + RUN_CAP_EXTRA_S)", limits.cap_ms / 1000.0};
    std::vector<Binding> bindings;
    for (const KitBinding& b : kit_bindings()) bindings.push_back({b.element_id, b.action_id});
    const GameInputs game = game_inputs(pp->plan, engine);
    const json entries = play_entries(pp->plan, facts, bindings, game.threshold);
    pp->message = play_message(entries, facts, bindings, game.engine, limits);
    return pp;
}

std::string session_file(const std::string& name) {
    const std::optional<std::string> dir = run_state::session_dir();
    if (!dir) throw PlayRefused("refused: no run is open, so there is no session folder for the logs; nothing started");
    return hydra::join_folder(*dir, name);
}

mcp::ToolResult play_chart(const json& args) {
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
    const int path_index = args.contains("path_index") && args["path_index"].is_number_integer()
                               ? args["path_index"].get<int>()
                               : 0;
    std::vector<std::string> lines;
    std::shared_ptr<PlayPlan> pp;
    auto p = std::make_shared<Play>();
    try {
        pp = plan_play(*schedule_json, path_index);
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
    lines.push_back("route: kit (presses through the virtual kit inside the game; the pad read runs before the "
                    "first press)");
    lines.push_back("run cap: " + json(pp->play_reply_cap.seconds).dump() + " s");
    return mcp::ToolResult::ok(joined(lines));
}

mcp::ToolResult run_chart(const json&) {
    // See the report of task NP-CH1-P1b: the attach, the song check, the kit
    // setup for a run, the Star Power watch and the miss and hit traces have
    // no C++ function a play tool can call yet.
    return mcp::ToolResult::ok(
        "refused: ch_run_chart is not wired yet: the attach, the song check, the kit setup, the Star Power watch "
        "and the miss and hit traces have no C++ function this tool can call; nothing started");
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
                "`path_index`, or at another song speed than the game's, is refused.",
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

}  // namespace ch_host
