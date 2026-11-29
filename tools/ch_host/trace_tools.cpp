// The clock run's summary and the note trace's core. See trace_tools.h; the
// Python it replaces is summarize_clock in tools/ch_mcp/frida_attach.py and
// tools/ch_mcp/trace_hits.py.
//
// run_agent (session.h) collects a run's payloads. A clock sample is a
// payload carrying `songTime`; agent/clock.ts owns its shape. A trace call is
// a payload carrying `call`; agent/trace.ts owns its shape.

#include "trace_tools.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/winstr.h"
#include "csv_text.h"
#include "read_tools.h"
#include "waits.h"

namespace ch_host::trace {

using nlohmann::json;

namespace {

bool is_sample(const json& payload) { return payload.is_object() && payload.contains("songTime"); }

// A song time as the summary prints it: the number as the agent sent it.
std::string time_text(const json& value) { return value.dump(); }

// Whether a later sample's songTime is before an earlier one's. A value that
// is not a number compares as Python's would not; the agent always sends a
// number.
bool before(const json& later, const json& earlier) {
    return later.is_number() && earlier.is_number() && later.get<double>() < earlier.get<double>();
}

}  // namespace

// The clock run's summary lines: how many samples, the first and last
// `songTime`, how many times `songTime` went backwards (a song restart that
// keeps the same GameManager shows up as one), whether `isSongOver` went true,
// and the error if one came.
std::vector<std::string> summarize_clock(const RunResult& result) {
    std::vector<const json*> samples;
    for (const json& payload : result.payloads) {
        if (is_sample(payload)) samples.push_back(&payload);
    }
    std::vector<std::string> lines;
    lines.push_back("ended: " + end_reason_text(result.reason));
    lines.push_back("samples: " + std::to_string(samples.size()));
    if (!samples.empty()) {
        lines.push_back("songTime: first " + time_text(samples.front()->at("songTime")) + ", last " +
                        time_text(samples.back()->at("songTime")));
    } else {
        lines.push_back("songTime: no samples");
    }
    int backwards = 0;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        if (before(samples[i]->at("songTime"), samples[i - 1]->at("songTime"))) ++backwards;
    }
    lines.push_back("songTime went backwards: " + std::to_string(backwards) + " times");
    bool went_over = false;
    for (const json* sample : samples) {
        auto over = sample->find("isSongOver");
        if (over != sample->end() && over->is_boolean() && over->get<bool>()) went_over = true;
    }
    lines.push_back(std::string("isSongOver went true: ") + (went_over ? "yes" : "no"));
    if (result.error) lines.push_back("error: " + *result.error);
    return lines;
}

// ---- the note trace ------------------------------------------------------------

namespace {

// The agent sends songTime in seconds, the game's unit; the notes are in ms.
constexpr double kMsPerS = 1000.0;

double call_ms_of(const json& call) { return call.at("songTime").get<double>() * kMsPerS; }

}  // namespace

std::vector<Note> manifest_notes(const std::string& song_folder) {
    const std::string path = hydra::join_folder(song_folder, "manifest.json");
    std::string text;
    try {
        text = hydra::read_file_text(path);
    } catch (const std::exception& e) {
        throw std::runtime_error("cannot read " + path + ": " + e.what());
    }
    const json manifest = json::parse(text, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("notes") || !manifest["notes"].is_array())
        throw std::runtime_error(path + " holds no `notes` list");
    std::vector<Note> notes;
    for (const json& n : manifest["notes"]) {
        if (!n.is_object() || !n.contains("index") || !n.contains("time_ms") || !n["index"].is_number_integer() ||
            !n["time_ms"].is_number())
            throw std::runtime_error(path + " has a note without a whole `index` and a numeric `time_ms`: " + n.dump());
        notes.push_back(Note{n["index"].get<long long>(), n["time_ms"].get<double>()});
    }
    return notes;
}

std::vector<json> with_key(const std::vector<json>& payloads, const std::string& key) {
    std::vector<json> found;
    for (const json& p : payloads) {
        if (p.is_object() && p.contains(key)) found.push_back(p);
    }
    return found;
}

std::vector<LinedUp> line_up(const std::vector<json>& calls, const std::vector<Note>& notes) {
    std::vector<LinedUp> out;
    if (notes.empty()) return out;
    for (const json& call : calls) {
        const double call_ms = call_ms_of(call);
        // The first nearest note in the notes' order, as Python's min() picks.
        const Note* best = &notes.front();
        for (const Note& n : notes) {
            if (std::fabs(call_ms - n.time_ms) < std::fabs(call_ms - best->time_ms)) best = &n;
        }
        out.push_back(LinedUp{call, call_ms, best->index, best->time_ms, call_ms - best->time_ms});
    }
    return out;
}

int count_within(const std::vector<LinedUp>& lined, double limit_ms) {
    int count = 0;
    for (const LinedUp& x : lined) {
        if (std::fabs(x.diff_ms) <= limit_ms) ++count;
    }
    return count;
}

int notes_without_call(const std::vector<json>& calls, const std::vector<Note>& notes, double limit_ms) {
    std::vector<double> call_ms;
    for (const json& call : calls) call_ms.push_back(call_ms_of(call));
    int count = 0;
    for (const Note& n : notes) {
        bool close_by = false;
        for (double t : call_ms) {
            if (std::fabs(t - n.time_ms) <= limit_ms) {
                close_by = true;
                break;
            }
        }
        if (!close_by) ++count;
    }
    return count;
}

std::string ended_line(const RunResult& result) {
    const std::vector<json> done = with_key(result.payloads, "done");
    const std::string said = done.empty() ? "" : " (agent: " + value_text(done.back()["done"]) + ")";
    return "ended: " + end_reason_text(result.reason) + said;
}

// ---- the miss and hit trace files -------------------------------------------------

namespace {

// The outcome words of a miss trace row (kit_tools.py's MISS_OUTCOME_*).
// Neither bit set once the handler returned is the drum hit's early return
// (IN-104), or a state that could not be read.
const char* const kMissed = "missed";
const char* const kGranted = "granted";
const char* const kNeither = "neither";

// The hit trace CSV's first column: which of the agent's row kinds the row is.
const char* const kHitKindColumn = "kind";

std::uint64_t hex_of(const json& text) { return std::stoull(text.get<std::string>(), nullptr, 16); }

// An integer as Python's f"0x{v:X}" writes it.
std::string hex_text(const json& value) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(value.get<long long>()));
    return buf;
}

// A value as Python's csv module writes it: None as an empty cell, anything
// else as its text.
std::string cell_text(const json& value) { return value.is_null() ? "" : value_text(value); }

std::string miss_outcome(const json& state_after, const json& block) {
    if (state_after.is_null()) return kNeither;
    const std::uint64_t state = static_cast<std::uint64_t>(state_after.get<long long>());
    if (state & hex_of(block.at("state_missed"))) return kMissed;
    if (state & hex_of(block.at("state_hit"))) return kGranted;
    return kNeither;
}

std::string list_text(const std::vector<std::string>& items) { return json(items).dump(); }

}  // namespace

const std::vector<std::string>& miss_row_fields() {
    static const std::vector<std::string> fields = {"note_time_s",    "pad",  "flags", "state_at_entry", "state_after",
                                                    "engine_clock_s", "frame"};
    return fields;
}

const std::vector<std::string>& miss_csv_columns() {
    // The agent's fields, then what miss_csv_rows works out from them with
    // miss_trace.json's words.
    static const std::vector<std::string> columns = {"note_time_ms", "pad",         "pad_word",
                                                     "flags",        "cymbal",      "outcome",
                                                     "state_at_entry", "state_after", "engine_clock_ms",
                                                     "frame"};
    return columns;
}

std::vector<std::vector<std::string>> miss_csv_rows(const json& reply, const json& block) {
    std::vector<std::string> columns;
    if (reply.contains("columns") && reply["columns"].is_array()) columns = reply["columns"].get<std::vector<std::string>>();
    if (columns != miss_row_fields())
        throw std::invalid_argument("the miss trace's columns are " + list_text(columns) + ", not " +
                                    list_text(miss_row_fields()));
    std::vector<std::pair<std::uint64_t, std::string>> pads;
    const json& pad_words = block.at("pads");
    for (auto it = pad_words.begin(); it != pad_words.end(); ++it)
        pads.emplace_back(hex_of(json(it.key())), it.value().get<std::string>());
    std::sort(pads.begin(), pads.end());
    const std::uint64_t cymbal = hex_of(block.at("cymbal_mask"));
    std::vector<std::vector<std::string>> out;
    const json rows = reply.value("rows", json::array());
    for (const json& row : rows) {
        if (!row.is_array() || row.size() != miss_row_fields().size())
            throw std::invalid_argument("a miss trace row holds " + std::to_string(row.is_array() ? row.size() : 0) +
                                        " values, not " + std::to_string(miss_row_fields().size()) + ": " +
                                        row.dump());
        // In miss_row_fields()'s order.
        const json& note_time_s = row[0];
        const json& pad = row[1];
        const json& flags = row[2];
        const json& state_at_entry = row[3];
        const json& state_after = row[4];
        const json& engine_clock_s = row[5];
        const json& frame = row[6];
        const std::uint64_t pad_bits = static_cast<std::uint64_t>(pad.get<long long>());
        std::string pad_names;
        for (const auto& [bit, name] : pads) {
            if (!(pad_bits & bit)) continue;
            if (!pad_names.empty()) pad_names += " + ";
            pad_names += name;
        }
        out.push_back({value_text(json(note_time_s.get<double>() * kMsPerS)), pad_names, hex_text(pad),
                       hex_text(flags), (pad_bits & cymbal) ? "1" : "0", miss_outcome(state_after, block),
                       hex_text(state_at_entry), state_after.is_null() ? "" : hex_text(state_after),
                       value_text(json(engine_clock_s.get<double>() * kMsPerS)), cell_text(frame)});
    }
    return out;
}

const std::vector<std::pair<std::string, std::vector<std::string>>>& hit_trace_fields() {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> fields = {
        {"hit", {"note_time_s", "pad", "flags", "state_at_entry", "engine_pads", "engine_clock_s", "frame"}},
        {"overhit", {"pads", "engine_clock_s", "frame"}},
        {"combo_break", {"streak_before", "engine_clock_s", "frame"}},
        {"activation", {"meter", "engine_clock_s", "frame"}},
    };
    return fields;
}

std::vector<std::string> hit_csv_columns() {
    std::vector<std::string> columns = {kHitKindColumn};
    for (const auto& [kind, fields] : hit_trace_fields()) {
        for (const std::string& f : fields) {
            if (std::find(columns.begin(), columns.end(), f) == columns.end()) columns.push_back(f);
        }
    }
    return columns;
}

std::vector<std::vector<std::string>> hit_csv_rows(const json& reply) {
    const json kinds = reply.value("kinds", json::object());
    std::vector<std::string> got;
    std::vector<std::string> want;
    if (kinds.is_object()) {
        for (auto it = kinds.begin(); it != kinds.end(); ++it) got.push_back(it.key());
    }
    for (const auto& kind_fields : hit_trace_fields()) want.push_back(kind_fields.first);
    std::sort(got.begin(), got.end());
    std::sort(want.begin(), want.end());
    if (got != want)
        throw std::invalid_argument("the hit trace's kinds are " + list_text(got) + ", not " + list_text(want));
    const std::vector<std::string> columns = hit_csv_columns();
    std::vector<std::vector<std::string>> out;
    for (const auto& [kind, fields] : hit_trace_fields()) {
        const json& part = kinds[kind];
        std::vector<std::string> named;
        if (part.contains("columns") && part["columns"].is_array()) named = part["columns"].get<std::vector<std::string>>();
        if (named != fields)
            throw std::invalid_argument("the hit trace's " + kind + " columns are " + list_text(named) + ", not " +
                                        list_text(fields));
        for (const json& row : part.value("rows", json::array())) {
            if (!row.is_array() || row.size() != fields.size())
                throw std::invalid_argument("a hit trace " + kind + " row holds " +
                                            std::to_string(row.is_array() ? row.size() : 0) + " values, not " +
                                            std::to_string(fields.size()) + ": " + row.dump());
            std::vector<std::string> cells(columns.size());
            cells[0] = kind;
            for (std::size_t i = 0; i != fields.size(); ++i) {
                const auto at = std::find(columns.begin(), columns.end(), fields[i]);
                cells[static_cast<std::size_t>(at - columns.begin())] = cell_text(row[i]);
            }
            out.push_back(std::move(cells));
        }
    }
    return out;
}

void write_csv(const std::string& path, const std::vector<std::string>& columns,
               const std::vector<std::vector<std::string>>& rows) {
    // Text mode, so each row ends in \r\n as the Python's csv module wrote it.
    std::FILE* f = hydra::fopen_utf8(path, L"w");
    if (f == nullptr) throw std::runtime_error("cannot open " + path + " for writing");
    ch_machine::write_csv_row(f, columns);
    for (const auto& row : rows) ch_machine::write_csv_row(f, row);
    if (std::fclose(f) != 0) throw std::runtime_error("writing " + path + " failed");
}

// ---- TraceRun --------------------------------------------------------------------

struct TraceRun::State {
    Options options;
    RunStop stop;
    mutable std::mutex mutex;
    std::vector<json> payloads;
    std::vector<std::string> lines;
    std::optional<RunResult> result;
    std::optional<std::string> failure;
    bool done = false;
    Waker finished;  // woken when the thread has set `done`
    std::thread thread;
};

TraceRun::TraceRun(Options options) : state_(std::make_shared<State>()) { state_->options = std::move(options); }

TraceRun::~TraceRun() {
    // A thread still running finishes on its own: it holds the state, and
    // the stop below ends its wait at once.
    state_->stop.stop();
    if (state_->thread.joinable()) state_->thread.detach();
}

void TraceRun::start() {
    if (state_->thread.joinable()) throw std::logic_error("this TraceRun has already started");
    std::shared_ptr<State> s = state_;
    s->thread = std::thread([s] {
        const OnPayload on_payload = [s](const json& payload) {
            {
                std::lock_guard<std::mutex> lock(s->mutex);
                s->payloads.push_back(payload);
            }
            return ends_run(payload);
        };
        const OutLine out = [s](const std::string& line) {
            std::lock_guard<std::mutex> lock(s->mutex);
            s->lines.push_back(line);
        };
        std::optional<RunResult> result;
        std::optional<std::string> failure;
        try {
            result = run_agent(s->options.agent_path, s->options.target, s->options.cap, on_payload,
                               s->options.log_path, s->options.settings, out, &s->stop);
        } catch (const std::exception& e) {
            failure = e.what();
        }
        {
            std::lock_guard<std::mutex> lock(s->mutex);
            s->result = std::move(result);
            s->failure = std::move(failure);
            s->done = true;
        }
        s->finished.wake();
    });
}

bool TraceRun::stop(const Cap& cap) {
    state_->stop.stop();
    wait_capped(cap, [this] { return ended(); }, &state_->finished);
    if (ended() && state_->thread.joinable()) state_->thread.join();
    return ended();
}

bool TraceRun::ended() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->done;
}

std::vector<json> TraceRun::payloads() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->payloads;
}

std::vector<json> TraceRun::calls() const { return with_key(payloads(), "call"); }

std::optional<RunResult> TraceRun::result() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->result;
}

std::optional<std::string> TraceRun::failure() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->failure;
}

std::string TraceRun::ended_text() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (!state_->done) return "ended: not yet; the trace is still running";
    if (state_->failure) return "ended: failed (" + *state_->failure + ")";
    return ended_line(*state_->result);
}

std::vector<std::string> TraceRun::lines() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->lines;
}

}  // namespace ch_host::trace
