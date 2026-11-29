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
#include <filesystem>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "agent_stamp.h"
#include "core/winstr.h"
#include "csv_text.h"
#include "game_files.h"
#include "game_memory.h"
#include "read_tools.h"
#include "run_state.h"
#include "table.h"
#include "tools.h"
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

std::vector<Note> score_notes(const std::string& score_json) {
    std::string text;
    try {
        text = hydra::read_file_text(score_json);
    } catch (const std::exception& e) {
        throw std::runtime_error("cannot read " + score_json + ": " + e.what());
    }
    const json score = json::parse(text, nullptr, false);
    if (!score.is_object() || !score.contains("chords") || !score["chords"].is_array())
        throw std::runtime_error(score_json + " holds no `chords` list");
    std::vector<Note> notes;
    for (const json& c : score["chords"]) {
        if (!c.is_object() || !c.contains("index") || !c.contains("ms") || !c["index"].is_number_integer() ||
            !c["ms"].is_number())
            throw std::runtime_error(score_json + " has a chord without a whole `index` and a numeric `ms`: " +
                                     c.dump());
        notes.push_back(Note{c["index"].get<long long>(), c["ms"].get<double>()});
    }
    return notes;
}

SongNotes song_notes(const std::string& song_folder, const std::optional<std::string>& score_json) {
    const auto is_file = [](const std::string& p) {
        std::error_code ec;
        return std::filesystem::is_regular_file(hydra::os_path(std::filesystem::u8path(p)), ec);
    };
    const std::string manifest = hydra::join_folder(song_folder, "manifest.json");
    if (is_file(manifest)) return SongNotes{manifest, true, manifest_notes(song_folder)};
    if (score_json && is_file(*score_json)) return SongNotes{*score_json, false, score_notes(*score_json)};
    const std::string score = score_json ? "no score JSON at " + *score_json : std::string("no score JSON was given");
    throw std::runtime_error("no notes to line the calls up with: no manifest at " + manifest + ", and " + score);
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

std::string ended_line(const RunResult& result) {
    const std::vector<json> done = with_key(result.payloads, "done");
    const std::string said = done.empty() ? "" : " (agent: " + value_text(done.back()["done"]) + ")";
    return "ended: " + end_reason_text(result.reason) + said;
}

// ---- the miss and hit trace files -------------------------------------------------

namespace {

// The outcome words of a miss trace row; trace_tools.h's miss_outcomes lists
// them.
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

const std::vector<std::string>& miss_outcomes() {
    static const std::vector<std::string> words = {kMissed, kGranted, kNeither};
    return words;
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
            if (s->options.observe) s->options.observe(payload);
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
        if (s->options.also_wake) s->options.also_wake->wake();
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

// ---- the trace tools' parts ------------------------------------------------------

namespace {

// A number as Python's f"{v:g}" writes it.
std::string g_text(double v) {
    std::ostringstream s;
    s << v;
    return s.str();
}

// An address as Python's f"0x{v:X}" writes it.
std::string rva_hex(std::int64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(v));
    return buf;
}

// A manifest time as Python printed the manifest's number: a whole number
// without a fraction.
std::string ms_text(double v) {
    if (std::floor(v) != v) return value_text(json(v));
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.0f", v);
    return buf;
}

std::string fixed1(double v, bool sign) {
    char buf[64];
    std::snprintf(buf, sizeof buf, sign ? "%+.1f" : "%.1f", v);
    return buf;
}

}  // namespace

CitedMethod cited_method(const std::string& table_path, const std::string& build, const std::string& name) {
    const ch_facts::FactsTable table = ch_facts::read_table(table_path);
    std::vector<CitedMethod> found;
    for (const ch_facts::TableRow& row : table.rows) {
        if (row.build != build || row.kind != "method" || row.cited != name) continue;
        try {
            found.push_back(CitedMethod{std::stoll(row.typedef_index), std::stoll(row.rva, nullptr, 0)});
        } catch (const std::exception&) {
            throw std::runtime_error("the facts table " + table_path + " has a method row for " + name +
                                     " whose type index or RVA is not a number");
        }
    }
    if (found.size() != 1)
        throw std::runtime_error("the facts table " + table_path + " cites " + std::to_string(found.size()) +
                                 " method rows for " + name + " in build " + build + ", not one");
    return found.front();
}

std::vector<std::string> hooked_method_facts(bool with_dynamics) {
    std::vector<std::string> names = {"RVA_NOTE_SCORE_ADD"};
    if (with_dynamics) names.push_back("RVA_NOTE_DYNAMICS");
    return names;
}

TraceCaps trace_caps(double end_ms, const std::string& run_limits) {
    return TraceCaps{run_state::cap_for_end(end_ms, run_limits, {"TRACE_CAP_MARGIN_S"}),
                     run_state::cap_for_end(end_ms, run_limits, {"TRACE_CAP_MARGIN_S", "WALL_CAP_PAUSE_S"})};
}

std::vector<std::string> method_names_by_rva(const ch_facts::Class& engine, const std::vector<std::int64_t>& rvas) {
    std::vector<std::string> names;
    for (const std::int64_t rva : rvas) {
        std::vector<const ch_facts::Method*> found;
        for (const ch_facts::Method& m : engine.methods)
            if (m.rva && *m.rva == rva) found.push_back(&m);
        if (found.size() != 1)
            throw std::runtime_error("rva " + rva_hex(rva) + " matched " + std::to_string(found.size()) +
                                     " methods of " + engine.name);
        names.push_back(found.front()->name);
    }
    return names;
}

std::vector<std::string> engine_lines(const std::vector<json>& payloads) {
    const std::vector<json> found = with_key(payloads, "engine");
    if (found.empty()) return {"engine: not reported"};
    const json& e = found.front()["engine"];
    std::string shape;
    for (auto it = e.at("shape").begin(); it != e.at("shape").end(); ++it)
        shape += (shape.empty() ? "" : ", ") + it.key() + " " + (it.value().get<bool>() ? "yes" : "no");
    return {"engine: " + value_text(e.at("name")) + " in " + value_text(e.at("image")) + ", base " +
                value_text(e.at("parent")),
            "shape: " + shape};
}

std::vector<std::string> lined_up_lines(const std::vector<LinedUp>& lined, std::size_t since) {
    std::vector<std::string> lines;
    for (std::size_t i = 0; i != lined.size(); ++i) {
        const LinedUp& x = lined[i];
        lines.push_back("call " + std::to_string(since + i) + ": " + value_text(x.call.at("call")) + " at " +
                        fixed1(x.call_ms, false) + " ms; nearest note " + std::to_string(x.note_index) + " at " +
                        ms_text(x.note_ms) + " ms, diff " + fixed1(x.diff_ms, true) + " ms");
    }
    return lines;
}

std::string note_counts(const std::string& replay_exe, const std::string& trace_log, const SongNotes& notes,
                        std::size_t since) {
    std::string out = game_files::run_program(replay_exe,
                                              {"ch-note-counts", "--trace", trace_log,
                                               notes.from_manifest ? "--manifest" : "--score", notes.path, "--since",
                                               std::to_string(since)},
                                              "REPLAY_CAP_S");
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

// ---- the tools ------------------------------------------------------------------------

namespace {

constexpr const char* kAgentFile = "trace.js";
// trace_hits.py's MODE_ARGS: trace.ts sends each call with its arguments.
constexpr const char* kModeArgs = "args";
const char* const kNoTraceStarted = "no trace started";
const char* const kTraceRunning = "a trace is already running; call ch_trace_stop first";
const char* const kNoGameManager =
    "no live GameManager: start the song (pause it if you like), then call ch_trace_start";

// One trace: its run, the notes it lines its calls up with and its log.
struct Trace {
    std::unique_ptr<TraceRun> run;
    SongNotes notes;
    std::string log_path;
};

std::mutex g_lock;  // the tools' lock: one call at a time, as the Python's
std::unique_ptr<Trace> g_trace;
int g_count = 0;

bool running() { return g_trace && !g_trace->run->ended(); }

std::string joined(const std::vector<std::string>& lines, const char* between = "\n") {
    std::string out;
    for (const std::string& l : lines) out += (out.empty() ? "" : between) + l;
    return out;
}

std::vector<std::string> stop_lines(Trace& t) {
    const Cap read = cap("READ_CAP_S");
    if (!t.run->ended() && !t.run->stop(read))
        return {"the trace thread was still running after " + g_text(read.seconds) +
                " s (READ_CAP_S); it ends with the server"};
    std::vector<std::string> lines = {t.run->ended_text(), "calls: " + std::to_string(t.run->calls().size())};
    for (std::string& l : t.run->lines()) lines.push_back(std::move(l));
    return lines;
}

std::string trace_start(const json& args) {
    std::unique_lock lock(g_lock);
    if (running()) return kTraceRunning;
    if (!args.contains("song_folder") || !args["song_folder"].is_string())
        return std::string("give song_folder, the song's folder; ") + kNoTraceStarted;
    const std::string song_folder = args["song_folder"].get<std::string>();
    std::optional<std::string> score_json;
    if (args.contains("score_json") && !args["score_json"].is_null()) {
        if (!args["score_json"].is_string()) return std::string("score_json must be a path; ") + kNoTraceStarted;
        score_json = args["score_json"].get<std::string>();
    }
    bool with_dynamics = false;
    if (args.contains("with_dynamics") && !args["with_dynamics"].is_null()) {
        if (!args["with_dynamics"].is_boolean()) return "with_dynamics must be true or false";
        with_dynamics = args["with_dynamics"].get<bool>();
    }
    const std::optional<AttachFacts> facts = attach_facts();
    if (!state_attached() || !facts) return std::string(kNotAttached) + "\n" + kNoTraceStarted;

    std::string engine_class;
    std::int64_t ctor_rva = 0;
    std::vector<std::int64_t> rvas;
    std::vector<std::string> methods;
    std::uint64_t round_start = 0;
    try {
        ctor_rva = cited_method(facts->facts_table, facts->build, "RVA_DRUMS_ENGINE_CTOR").rva;
        for (const std::string& name : hooked_method_facts(with_dynamics))
            rvas.push_back(cited_method(facts->facts_table, facts->build, name).rva);
        const ch_facts::Loaded loaded = ch_facts::load_classes(ch_facts::facts_file(facts->version), facts->version);
        const ch_facts::Class& engine = ch_facts::find_by_ctor_rva(loaded.classes, ctor_rva);
        engine_class = engine.name;
        methods = method_names_by_rva(engine, rvas);
        round_start = FieldOffsets::load(facts->facts_table, facts->build).at("OFF_ROUND_START");
    } catch (const std::exception& e) {
        return std::string(e.what()) + "\n" + kNoTraceStarted;
    }

    json snapshot;
    try {
        snapshot = state_read(cap("READ_CAP_S"));
    } catch (const StateUnread& e) {
        return std::string(e.what()) + "\n" + kNoTraceStarted;
    }
    if (!snapshot.value("found", false)) return kNoGameManager;
    SongNotes notes;
    try {
        notes = song_notes(song_folder, score_json);
    } catch (const std::exception& e) {
        return std::string(e.what()) + "; " + kNoTraceStarted;
    }
    if (notes.notes.empty()) return "no notes in " + notes.path + "; " + kNoTraceStarted;

    // Hydra's song end comes from one hydra_replay run, outside the lock, so
    // the other tools still answer while it runs.
    lock.unlock();
    std::optional<long long> end_ms;
    std::string end_failure;
    try {
        end_ms = game_files::song_limits(song_folder).song_length_ms;
    } catch (const std::exception& e) {
        end_failure = e.what();
    }
    lock.lock();
    if (!end_failure.empty()) return end_failure + "; " + kNoTraceStarted;
    if (!end_ms)
        return "Hydra finds no song end for " + song_folder + ", so there is no song end to cap the trace at; " +
               kNoTraceStarted;
    // Another call may have started a trace while hydra_replay ran.
    if (running()) return kTraceRunning;

    TraceCaps caps;
    try {
        caps = trace_caps(static_cast<double>(*end_ms), run_limits_path());
    } catch (const std::exception& e) {
        return std::string(e.what()) + "\n" + kNoTraceStarted;
    }
    const std::optional<std::string> folder = run_state::session_dir();
    if (!folder)
        return "refused: no run is open, so there is no session folder for the trace's log; start the game with "
               "ch_start";
    const std::string agent_path = (std::filesystem::u8path(CH_AGENT_DIR) / kAgentFile).u8string();
    if (const std::optional<std::string> refusal = check_agent(agent_path)) return *refusal;

    std::vector<std::string> lines;
    // The hooks are the first touch of the game this call makes, so the
    // backup comes after every refusal above and just before them.
    try {
        for (std::string& l : run_state::ensure_backup()) lines.push_back(std::move(l));
    } catch (const std::exception& e) {
        return std::string(e.what()) + "\n" + kNoTraceStarted;
    }
    ++g_count;
    auto t = std::make_unique<Trace>();
    t->notes = notes;
    t->log_path = hydra::join_folder(*folder, "trace-" + std::to_string(g_count) + ".jsonl");
    TraceRun::Options o;
    o.agent_path = agent_path;
    if (auto pid = run_state::pid()) o.target.pid = static_cast<std::uint32_t>(*pid);
    else o.target.process_name = run_state::kProcessName;
    o.cap = Cap{"the trace's wall cap (Hydra's song end plus TRACE_CAP_MARGIN_S and WALL_CAP_PAUSE_S)",
                caps.wall_cap_s};
    o.log_path = t->log_path;
    o.settings = {{"song_cap_s", caps.song_cap_s},  {"mode", kModeArgs},
                  {"engine_class", engine_class},    {"engine_ctor_rva", ctor_rva},
                  {"round_start_offset", round_start}, {"methods", methods}};
    t->run = std::make_unique<TraceRun>(std::move(o));
    t->run->start();
    g_trace = std::move(t);

    lines.push_back("trace started; log: " + g_trace->log_path);
    lines.push_back("engine class: " + engine_class + ", constructor RVA " + rva_hex(ctor_rva) +
                    "; trace.ts checks its shape and ch_notes shows the result");
    std::string hooked;
    for (std::size_t i = 0; i != methods.size(); ++i)
        hooked += (i ? ", " : "") + methods[i] + " (" + rva_hex(rvas[i]) + ")";
    lines.push_back("hooked methods: " + hooked);
    lines.push_back("notes: " + std::to_string(notes.notes.size()) + " from " + notes.path);
    lines.push_back("song cap: " + g_text(caps.song_cap_s) + " s of song played; wall cap: " +
                    g_text(caps.wall_cap_s) + " s");
    return joined(lines);
}

std::string notes_now(const json& args) {
    std::lock_guard lock(g_lock);
    if (!g_trace) return "no trace has run; call ch_trace_start";
    long long since_arg = 0;
    if (args.contains("since") && !args["since"].is_null()) {
        if (!args["since"].is_number_integer()) return "since must be a whole number";
        since_arg = args["since"].get<long long>();
    }
    const std::size_t since = static_cast<std::size_t>(std::max(0LL, since_arg));
    const std::vector<json> calls = g_trace->run->calls();
    const std::size_t first = std::min(since, calls.size());
    const std::vector<LinedUp> lined =
        line_up(std::vector<json>(calls.begin() + static_cast<std::ptrdiff_t>(first), calls.end()), g_trace->notes.notes);
    std::vector<std::string> lines = engine_lines(g_trace->run->payloads());
    for (std::string& l : lined_up_lines(lined, since)) lines.push_back(std::move(l));
    const std::string replay = hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), game_files::kReplayExe);
    try {
        lines.push_back(note_counts(replay, g_trace->log_path, g_trace->notes, since));
    } catch (const std::exception& e) {
        lines.push_back(std::string("note counts failed: ") + e.what());
    }
    lines.push_back(g_trace->run->ended_text());
    for (std::string& l : g_trace->run->lines()) lines.push_back(std::move(l));
    lines.push_back("next: ch_notes(since=" + std::to_string(since + lined.size()) + ")");
    return joined(lines);
}

std::string trace_stop() {
    std::lock_guard lock(g_lock);
    if (!g_trace) return "no trace has run";
    return joined(stop_lines(*g_trace));
}

json schema(json properties, json required = json::array()) {
    json s = {{"type", "object"}, {"properties", std::move(properties)}};
    if (!required.empty()) s["required"] = std::move(required);
    return s;
}

const ch_host::ToolFile kFile("trace_tools", [](ch_host::Registry& r) {
    r.add_tool({"ch_trace_start",
                "Hook the engine method that runs once per hit note (and the dynamics one with with_dynamics=true) "
                "in a background trace, after one state read shows a live GameManager. The song folder's "
                "manifest.json gives the notes, else the hydra_replay score file score_json. Both caps start from "
                "Hydra's song end for the folder's chart, so a folder with no chart, or one hydra_replay finds no "
                "end for, starts no trace. Needs ch_attach first.",
                schema({{"song_folder", {{"type", "string"}}},
                        {"score_json", {{"type", "string"}}},
                        {"with_dynamics", {{"type", "boolean"}}}},
                       json::array({"song_folder"})),
                nullptr, [](const json& args) { return mcp::ToolResult::ok(trace_start(args)); }});
    r.add_tool({"ch_notes",
                "The trace's calls from index `since` on, each next to its nearest note, then hydra_replay "
                "ch-note-counts' lines for the trace's log, printed unchanged.",
                schema({{"since", {{"type", "integer"}}}}), nullptr,
                [](const json& args) { return mcp::ToolResult::ok(notes_now(args)); }});
    r.add_tool({"ch_trace_stop",
                "Stop the trace, waiting at most READ_CAP_S for it to detach, and show how it ended and how many "
                "calls it saw.",
                schema(json::object()), nullptr, [](const json&) { return mcp::ToolResult::ok(trace_stop()); }});
    r.add_open_items([] {
        std::lock_guard lock(g_lock);
        std::vector<std::string> lines;
        if (running()) lines.push_back("trace: running");
        return lines;
    });
    // ch_stop ends a running trace before it closes the game.
    run_state::add_stop_hook("trace", [] {
        std::lock_guard lock(g_lock);
        if (!running()) return std::vector<std::string>{};
        return std::vector<std::string>{"trace: " + joined(stop_lines(*g_trace), "; ")};
    });
});

}  // namespace

}  // namespace ch_host::trace
