// Tests of the note trace's core (trace_tools.h). The notes are the kept
// Window Map probe song's manifest and the calls are the kept args-mode trace
// of live step L3, both under testdata/ch_runs/2026-10-28-l3. TraceRun runs
// through the real frida-core on the child copy of this test exe that
// test_session.cpp's child case starts, with an agent that replays those kept
// messages. The miss and hit trace files are checked against row R1's kept
// run (CH_KEPT_RUN): its misses-1.csv, hits-1.csv and kit-1.jsonl.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "ch_test_child.h"
#include "game_files.h"
#include "method_watch.h"
#include "run_limits.h"
#include "run_state.h"
#include "trace_tools.h"

using namespace ch_host;
using namespace ch_host::trace;
using namespace ch_test;

namespace {

const char* const kRun = "2026-10-28-l3";

std::vector<json> kept_calls() { return with_key(payloads_of(recorded(kRun, "trace-wm-args.jsonl")), "call"); }

std::vector<Note> kept_notes() { return manifest_notes(kept_file(kRun, "Window Map")); }

}  // namespace

TEST_CASE("manifest_notes reads every note of the kept manifest in order") {
    const json manifest = json::parse(hydra::read_file_text(join_folder(kept_file(kRun, "Window Map"), "manifest.json")));
    const std::vector<Note> notes = kept_notes();
    REQUIRE(notes.size() == manifest["notes"].size());
    for (std::size_t i = 0; i != notes.size(); ++i) {
        CHECK(notes[i].index == manifest["notes"][i]["index"].get<long long>());
        CHECK(notes[i].time_ms == manifest["notes"][i]["time_ms"].get<double>());
    }
}

TEST_CASE("manifest_notes names the path when the folder has no manifest") {
    const std::string dir = case_folder("no_manifest");
    try {
        manifest_notes(dir);
        FAIL("a folder with no manifest.json was read");
    } catch (const std::runtime_error& e) {
        CHECK(std::string(e.what()).find("manifest.json") != std::string::npos);
    }
}

namespace {

// `hydra_replay score`'s file for the kept probe song's own chart, written
// into a fresh case folder that holds no manifest.
std::string made_score(const std::string& folder) {
    const std::string out = join_folder(folder, "score.json");
    const std::string chart = join_folder(kept_file(kRun, "Window Map"), "notes.chart");
    const std::string cmd =
        std::string("\"\"") + HYDRA_REPLAY_EXE + "\" score --chart \"" + chart + "\" --out \"" + out + "\"\"";
    REQUIRE(std::system(cmd.c_str()) == 0);
    return out;
}

}  // namespace

TEST_CASE("song_notes takes the manifest when the folder has one, else the score file's chords") {
    const std::string folder = case_folder("song_notes_score");
    const std::string score = made_score(folder);
    const json written = json::parse(hydra::read_file_text(score));

    const SongNotes from_manifest = song_notes(kept_file(kRun, "Window Map"), score);
    CHECK(from_manifest.from_manifest);
    CHECK(from_manifest.path == join_folder(kept_file(kRun, "Window Map"), "manifest.json"));
    CHECK(from_manifest.notes.size() == kept_notes().size());

    const SongNotes from_score = song_notes(folder, score);
    CHECK_FALSE(from_score.from_manifest);
    CHECK(from_score.path == score);
    REQUIRE(from_score.notes.size() == written["chords"].size());
    REQUIRE_FALSE(from_score.notes.empty());
    for (std::size_t i = 0; i != from_score.notes.size(); ++i) {
        CHECK(from_score.notes[i].index == written["chords"][i]["index"].get<long long>());
        CHECK(from_score.notes[i].time_ms == written["chords"][i]["ms"].get<double>());
    }
}

TEST_CASE("song_notes names the manifest and the score file when it has neither") {
    const std::string folder = case_folder("song_notes_neither");
    for (const std::optional<std::string>& score :
         {std::optional<std::string>{}, std::optional<std::string>{join_folder(folder, "no-such-score.json")}}) {
        try {
            song_notes(folder, score);
            FAIL("a folder with no manifest and no score file gave notes");
        } catch (const std::runtime_error& e) {
            const std::string what = e.what();
            CHECK(what.find(join_folder(folder, "manifest.json")) != std::string::npos);
            CHECK(what.find(score ? "no score JSON at " + *score : std::string("no score JSON was given")) !=
                  std::string::npos);
        }
    }
}

TEST_CASE("score_notes refuses a score file whose chord has no index, naming the file and the chord") {
    const std::string folder = case_folder("score_notes_no_index");
    json written = json::parse(hydra::read_file_text(made_score(folder)));
    REQUIRE_FALSE(written["chords"].empty());
    written["chords"][0].erase("index");
    const std::string broken = join_folder(folder, "no-index.json");
    {
        std::ofstream out(hydra::os_path(broken), std::ios::binary);
        out << written.dump();
    }
    try {
        score_notes(broken);
        FAIL("a chord with no index was read");
    } catch (const std::runtime_error& e) {
        const std::string what = e.what();
        CHECK(what.find(broken) != std::string::npos);
        CHECK(what.find(written["chords"][0].dump()) != std::string::npos);
    }
}

TEST_CASE("run_program_exit gives a program's lines and exit code; run_program throws on a non-zero one") {
    const std::string trace_log = kept_file(kRun, "trace-wm-args.jsonl");
    const std::string manifest = join_folder(kept_file(kRun, "Window Map"), "manifest.json");

    const std::vector<std::string> counted = {"ch-note-counts", "--trace", trace_log, "--manifest", manifest};
    const game_files::ProgramRun ok = game_files::run_program_exit(HYDRA_REPLAY_EXE, counted, "REPLAY_CAP_S");
    CHECK(ok.exit_code == 0);
    CHECK_FALSE(ok.said.empty());
    CHECK(game_files::run_program(HYDRA_REPLAY_EXE, counted, "REPLAY_CAP_S") == ok.said);

    // Neither --manifest nor --score: hydra_replay refuses it with a non-zero
    // exit, and run_program_exit hands that back rather than throwing.
    const std::vector<std::string> refused = {"ch-note-counts", "--trace", trace_log};
    const game_files::ProgramRun no = game_files::run_program_exit(HYDRA_REPLAY_EXE, refused, "REPLAY_CAP_S");
    CHECK(no.exit_code != 0);
    CHECK(no.said.find("--manifest") != std::string::npos);
    try {
        game_files::run_program(HYDRA_REPLAY_EXE, refused, "REPLAY_CAP_S");
        FAIL("run_program returned for a non-zero exit");
    } catch (const std::runtime_error& e) {
        const std::string what = e.what();
        CHECK(what.find(" exited " + std::to_string(no.exit_code) + ": ") != std::string::npos);
        CHECK(what.find("--manifest") != std::string::npos);
    }
}

TEST_CASE("note_counts passes a score file on as --score and counts its chords") {
    const std::string folder = case_folder("note_counts_score");
    const SongNotes notes = song_notes(folder, made_score(folder));
    REQUIRE_FALSE(notes.from_manifest);
    std::istringstream printed(note_counts(HYDRA_REPLAY_EXE, kept_file(kRun, "trace-wm-args.jsonl"), notes, 0));
    std::vector<std::string> lines;
    for (std::string line; std::getline(printed, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    REQUIRE(lines.size() == 2);
    const std::string notes_end = " of " + std::to_string(notes.notes.size());
    REQUIRE(lines[1].size() > notes_end.size());
    CHECK(lines[1].compare(lines[1].size() - notes_end.size(), notes_end.size(), notes_end) == 0);
}

TEST_CASE("line_up pairs each kept call with a note no other note is nearer to") {
    const std::vector<json> calls = kept_calls();
    const std::vector<Note> notes = kept_notes();
    REQUIRE_FALSE(calls.empty());
    const std::vector<LinedUp> lined = line_up(calls, notes);
    REQUIRE(lined.size() == calls.size());
    for (std::size_t i = 0; i != lined.size(); ++i) {
        const LinedUp& x = lined[i];
        CHECK(x.call == calls[i]);
        CHECK(x.diff_ms == x.call_ms - x.note_ms);
        bool seen_chosen = false;
        for (const Note& n : notes) {
            const double d = std::fabs(x.call_ms - n.time_ms);
            // No note is nearer, and an equally near note is never earlier.
            CHECK(d >= std::fabs(x.diff_ms));
            if (!seen_chosen && n.index != x.note_index) CHECK(d > std::fabs(x.diff_ms));
            if (n.index == x.note_index) {
                seen_chosen = true;
                CHECK(n.time_ms == x.note_ms);
            }
        }
        CHECK(seen_chosen);
    }
    CHECK(line_up(calls, {}).empty());
}

// ---- the miss and hit trace files ---------------------------------------------

namespace {

// The first line of a kept file of row R1's run, its line end dropped.
std::string kept_header(const char* name) {
    std::ifstream in(hydra::os_path(join_folder(CH_KEPT_RUN, name)), std::ios::binary);
    REQUIRE(in);
    std::string line;
    std::getline(in, line);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

std::string csv_joined(const std::vector<std::string>& cells) {
    std::string line;
    for (std::size_t i = 0; i != cells.size(); ++i) line += (i ? "," : "") + cells[i];
    return line;
}

// The kept kit log's miss_trace_stop reply: the first payload carrying
// `stopped`, `rows` and the miss trace's row fields as its columns.
json kept_miss_stop_reply() {
    std::ifstream in(hydra::os_path(join_folder(CH_KEPT_RUN, "kit-1.jsonl")), std::ios::binary);
    REQUIRE(in);
    std::string line;
    while (std::getline(in, line)) {
        const json message = json::parse(line, nullptr, false);
        if (!message.is_object() || !message.contains("payload")) continue;
        const json& p = message["payload"];
        if (p.is_object() && p.contains("stopped") && p.contains("rows") && p.value("columns", json()) == json(miss_row_fields()))
            return p;
    }
    FAIL("the kept kit log holds no miss_trace_stop reply");
    return json();
}

std::size_t kept_data_lines(const char* name) {
    std::ifstream in(hydra::os_path(join_folder(CH_KEPT_RUN, name)), std::ios::binary);
    std::string line;
    std::size_t count = 0;
    while (std::getline(in, line)) ++count;
    return count == 0 ? 0 : count - 1;
}

}  // namespace

TEST_CASE("the miss and hit trace files have the kept run's columns") {
    CHECK(csv_joined(miss_csv_columns()) == kept_header("misses-1.csv"));
    CHECK(csv_joined(hit_csv_columns()) == kept_header("hits-1.csv"));
}

TEST_CASE("miss_csv_rows turns the kept stop reply into the kept file's rows") {
    const json block = json::parse(hydra::read_file_text(join_folder(join_folder(join_folder(source_repo(), "tools"), "ch_mcp"), "miss_trace.json")));
    const json reply = kept_miss_stop_reply();
    const std::vector<std::vector<std::string>> rows = miss_csv_rows(reply, block);
    REQUIRE(rows.size() == reply["rows"].size());
    CHECK(rows.size() == kept_data_lines("misses-1.csv"));
    for (const auto& row : rows) {
        REQUIRE(row.size() == miss_csv_columns().size());
        const std::string& outcome = row[5];
        CHECK((outcome == "missed" || outcome == "granted" || outcome == "neither"));
    }
    // A reply naming other columns is refused.
    json wrong = reply;
    wrong["columns"] = json::array({"pad"});
    CHECK_THROWS_AS(miss_csv_rows(wrong, block), std::invalid_argument);
}

namespace {

// The lines of a kept file of row R1's run after its header, line ends dropped.
std::vector<std::string> kept_data(const char* name) {
    std::ifstream in(hydra::os_path(join_folder(CH_KEPT_RUN, name)), std::ios::binary);
    REQUIRE(in);
    std::vector<std::string> lines;
    std::string line;
    std::getline(in, line);  // the header
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

// The kept kit log's hit_trace_stop reply: the one payload carrying `kinds`.
json kept_hit_stop_reply() {
    std::ifstream in(hydra::os_path(join_folder(CH_KEPT_RUN, "kit-1.jsonl")), std::ios::binary);
    REQUIRE(in);
    std::string line;
    while (std::getline(in, line)) {
        // The log's lines are large; parse only the one that names the kinds.
        if (line.find("\"kinds\"") == std::string::npos) continue;
        const json message = json::parse(line, nullptr, false);
        if (message.is_object() && message.contains("payload") && message["payload"].contains("kinds"))
            return message["payload"];
    }
    FAIL("the kept kit log holds no hit_trace_stop reply");
    return json();
}

}  // namespace

TEST_CASE("miss_csv_rows writes each row of the kept misses-1.csv exactly as the kept file has it") {
    const json block = json::parse(hydra::read_file_text(join_folder(join_folder(join_folder(source_repo(), "tools"), "ch_mcp"), "miss_trace.json")));
    const std::vector<std::vector<std::string>> rows = miss_csv_rows(kept_miss_stop_reply(), block);
    const std::vector<std::string> kept = kept_data("misses-1.csv");
    REQUIRE(rows.size() == kept.size());
    for (std::size_t i = 0; i != rows.size(); ++i) CHECK(csv_joined(rows[i]) == kept[i]);
}

TEST_CASE("hit_csv_rows writes each row of the kept hits-1.csv exactly as the kept file has it") {
    const std::vector<std::vector<std::string>> rows = hit_csv_rows(kept_hit_stop_reply());
    const std::vector<std::string> kept = kept_data("hits-1.csv");
    REQUIRE(rows.size() == kept.size());
    std::size_t differing = 0;
    for (std::size_t i = 0; i != rows.size(); ++i) {
        if (csv_joined(rows[i]) != kept[i]) {
            if (++differing == 1) CHECK_MESSAGE(false, "row " << i << ": " << csv_joined(rows[i]) << " vs " << kept[i]);
        }
    }
    CHECK(differing == 0);
    // A reply naming other kinds is refused.
    json wrong = json::object({{"kinds", json::object({{"hit", json::object()}})}});
    CHECK_THROWS_AS(hit_csv_rows(wrong), std::invalid_argument);
}

TEST_CASE("write_csv writes the header, then each row, each ending as the kept files' lines do") {
    const std::string dir = case_folder("trace_csv");
    const std::string path = join_folder(dir, "misses-1.csv");
    const json block = json::parse(hydra::read_file_text(join_folder(join_folder(join_folder(source_repo(), "tools"), "ch_mcp"), "miss_trace.json")));
    const std::vector<std::vector<std::string>> rows = miss_csv_rows(kept_miss_stop_reply(), block);
    write_csv(path, miss_csv_columns(), rows);
    std::ifstream in(hydra::os_path(path), std::ios::binary);
    std::string line;
    std::getline(in, line);
    // Each row ends in \r\n, as the kept files' rows do.
    REQUIRE_FALSE(line.empty());
    CHECK(line.back() == '\r');
    line.pop_back();
    CHECK(line == csv_joined(miss_csv_columns()));
    std::size_t count = 0;
    while (std::getline(in, line)) ++count;
    CHECK(count == rows.size());
}

TEST_CASE("TraceRun runs the kept trace to the agent's end") {
    const std::vector<json> msgs = recorded(kRun, "trace-wm-args.jsonl");
    REQUIRE(ends_run(msgs.back()["payload"]) == EndReason::done);
    Child child;
    const std::string dir = case_folder("trace_run_end");
    TraceRun run(TraceRun::Options{built_agent(dir, "trace", replay_module(msgs)), AttachTarget{"", child.pid()},
                                   kRunCap, join_folder(dir, "trace.jsonl"), json::object()});
    run.start();
    const WaitResult waited = wait_capped(kRunCap, [&run] { return run.ended(); }, nullptr, &kShortCap);
    REQUIRE_FALSE(waited.capped());
    REQUIRE(run.result().has_value());
    CHECK(run.result()->reason == EndReason::done);
    CHECK_FALSE(run.failure().has_value());
    CHECK(run.payloads() == payloads_of(msgs));
    CHECK(run.calls() == with_key(payloads_of(msgs), "call"));
    CHECK(run.ended_text() ==
          "ended: done (agent: " + msgs.back()["payload"]["done"].get<std::string>() + ")");
    CHECK(run.lines().empty());
}

TEST_CASE("TraceRun's stop ends a trace before its cap") {
    // The kept trace's first message only: no end comes, so only the stop
    // ends the run before kRunCap.
    const std::vector<json> first = {recorded(kRun, "trace-wm-args.jsonl").at(0)};
    REQUIRE_FALSE(ends_run(first[0]["payload"]).has_value());
    Child child;
    const std::string dir = case_folder("trace_run_stop");
    TraceRun run(TraceRun::Options{built_agent(dir, "trace", replay_module(first)), AttachTarget{"", child.pid()},
                                   kRunCap, join_folder(dir, "trace.jsonl"), json::object()});
    CHECK(run.ended_text() == "ended: not yet; the trace is still running");
    run.start();
    REQUIRE(run.stop(kRunCap));
    REQUIRE(run.result().has_value());
    CHECK(run.result()->reason == EndReason::stopped);
    CHECK(run.ended_text() == "ended: stopped");
    // A stop is not the cap, so the runner said nothing.
    CHECK(run.lines().empty());
    CHECK(WaitForSingleObject(child.process(), 0) == WAIT_TIMEOUT);
}

TEST_CASE("TraceRun shows each payload to its observer in order and wakes its extra waker at the end") {
    const std::vector<json> msgs = recorded(kRun, "trace-wm-args.jsonl");
    Child child;
    const std::string dir = case_folder("trace_run_observe");
    auto seen = std::make_shared<std::vector<json>>();
    auto mutex = std::make_shared<std::mutex>();
    TraceRun::Options o{built_agent(dir, "trace", replay_module(msgs)), AttachTarget{"", child.pid()}, kRunCap,
                        join_folder(dir, "trace.jsonl"), json::object()};
    o.observe = [seen, mutex](const json& p) {
        std::lock_guard<std::mutex> lock(*mutex);
        seen->push_back(p);
    };
    o.also_wake = std::make_shared<Waker>();
    const std::shared_ptr<Waker> woken = o.also_wake;
    TraceRun run(std::move(o));
    run.start();
    // No poll: only the extra waker's wake can end this wait before its cap.
    const WaitResult waited = wait_capped(kRunCap, [&run] { return run.ended(); }, woken.get());
    REQUIRE_FALSE(waited.capped());
    std::lock_guard<std::mutex> lock(*mutex);
    CHECK(*seen == payloads_of(msgs));
    CHECK(*seen == run.payloads());
}

// ---- the method watch's candidate file (method_watch.h) -----------------------------

TEST_CASE("the real start_candidates.json loads, and a class it does not hold is refused by name") {
    const json candidates = method_watch::load_candidates(CH_START_CANDIDATES_JSON);
    REQUIRE(candidates["classes"].is_array());
    // Each scene loader the watch names is a class of the file marked so.
    for (const std::string& name : method_watch::scene_load_classes(candidates)) {
        bool marked = false;
        for (const json& c : candidates["classes"])
            if (c["class"] == name && c.value("scene_load", false)) marked = true;
        CHECK(marked);
    }
    try {
        method_watch::watch_settings(candidates, {}, std::vector<std::string>{"NoSuchClass"});
        FAIL("a class the file does not hold was accepted");
    } catch (const method_watch::CandidatesError& e) {
        CHECK(line_holds(e.what(), "NoSuchClass"));
    }
}

TEST_CASE("load_candidates names the file it cannot read") {
    const std::string missing = join_folder(case_folder("no_candidates"), "start_candidates.json");
    try {
        method_watch::load_candidates(missing);
        FAIL("a missing candidate file was read");
    } catch (const method_watch::CandidatesError& e) {
        CHECK(line_holds(e.what(), missing));
    }
}

// ---- the trace tools' parts ----------------------------------------------------------

namespace {

const std::string kFactsTable = std::string(CH_FACTS_DIR) + "/facts-6142.tsv";

}  // namespace

TEST_CASE("every method a note trace hooks is a method the real facts table cites on the drum engine's class") {
    const CitedMethod ctor = cited_method(kFactsTable, "6142", "RVA_DRUMS_ENGINE_CTOR");
    for (const bool dynamics : {false, true}) {
        const std::vector<std::string> names = hooked_method_facts(dynamics);
        REQUIRE_FALSE(names.empty());
        for (const std::string& name : names) {
            INFO(name);
            const CitedMethod m = cited_method(kFactsTable, "6142", name);
            CHECK(m.typedef_index == ctor.typedef_index);
            CHECK(m.rva != ctor.rva);
        }
    }
    // The dynamics option adds a method and keeps the default ones.
    const std::vector<std::string> plain = hooked_method_facts(false);
    const std::vector<std::string> with = hooked_method_facts(true);
    CHECK(with.size() == plain.size() + 1);
    CHECK(std::equal(plain.begin(), plain.end(), with.begin()));
}

TEST_CASE("cited_method refuses a name the facts table does not cite, and a build it holds no row for, by name") {
    try {
        cited_method(kFactsTable, "6142", "RVA_NO_SUCH_METHOD");
        FAIL("a name the table lacks was read");
    } catch (const std::runtime_error& e) {
        CHECK(line_holds(e.what(), "RVA_NO_SUCH_METHOD"));
        CHECK(line_holds(e.what(), kFactsTable));
    }
    CHECK_THROWS_AS(cited_method(kFactsTable, "no-such-build", "RVA_DRUMS_ENGINE_CTOR"), std::runtime_error);
}

TEST_CASE("trace_caps: the song cap is the end plus TRACE_CAP_MARGIN_S and the wall cap adds WALL_CAP_PAUSE_S") {
    const ch_machine::RunLimits limits = ch_machine::RunLimits::load(CH_RUN_LIMITS_JSON);
    const double end_ms = 187250.0;
    const TraceCaps caps = trace_caps(end_ms, CH_RUN_LIMITS_JSON);
    CHECK(caps.song_cap_s == doctest::Approx(end_ms / 1000.0 + limits.seconds("TRACE_CAP_MARGIN_S")));
    CHECK(caps.wall_cap_s == doctest::Approx(caps.song_cap_s + limits.seconds("WALL_CAP_PAUSE_S")));
    // A trace's caps are not the run's: the run cap of the same end differs.
    CHECK(caps.song_cap_s != ch_host::run_state::cap_for_end(end_ms, CH_RUN_LIMITS_JSON));
}

TEST_CASE("engine_lines names the kept trace's engine and each of its shape checks") {
    const std::vector<json> payloads = payloads_of(recorded(kRun, "trace-wm-args.jsonl"));
    const std::vector<json> engines = with_key(payloads, "engine");
    REQUIRE_FALSE(engines.empty());
    const json& engine = engines.front()["engine"];
    const std::vector<std::string> lines = engine_lines(payloads);
    REQUIRE(lines.size() == 2);
    CHECK(line_holds(lines[0], engine["name"].get<std::string>()));
    CHECK(line_holds(lines[0], engine["image"].get<std::string>()));
    for (auto it = engine["shape"].begin(); it != engine["shape"].end(); ++it)
        CHECK(line_holds(lines[1], it.key() + (it.value().get<bool>() ? " yes" : " no")));
    CHECK(engine_lines({}) == std::vector<std::string>{"engine: not reported"});
}

TEST_CASE("lined_up_lines gives each kept call from `since` one line naming it and the note line_up paired it with") {
    const std::vector<json> calls = kept_calls();
    const std::size_t since = 3;
    REQUIRE(calls.size() > since);
    const std::vector<LinedUp> lined =
        line_up(std::vector<json>(calls.begin() + static_cast<std::ptrdiff_t>(since), calls.end()), kept_notes());
    const std::vector<std::string> lines = lined_up_lines(lined, since);
    REQUIRE(lines.size() == lined.size());
    for (std::size_t i = 0; i != lines.size(); ++i) {
        INFO(lines[i]);
        CHECK(line_holds(lines[i], ": " + lined[i].call["call"].get<std::string>() + " at "));
        CHECK(line_holds(lines[i], "nearest note " + std::to_string(lined[i].note_index) + " at "));
    }
}

TEST_CASE("note_counts prints hydra_replay ch-note-counts' lines for the kept trace, counting from `since`") {
    const std::string trace_log = kept_file(kRun, "trace-wm-args.jsonl");
    const SongNotes manifest = song_notes(kept_file(kRun, "Window Map"), std::nullopt);
    REQUIRE(manifest.from_manifest);
    const std::size_t calls = kept_calls().size();
    const std::size_t notes = kept_notes().size();
    for (const std::size_t since : {std::size_t{0}, std::size_t{2}}) {
        INFO("since " << since);
        std::vector<std::string> lines;
        std::istringstream printed(note_counts(HYDRA_REPLAY_EXE, trace_log, manifest, since));
        for (std::string line; std::getline(printed, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
        REQUIRE(lines.size() == 2);
        // Each count is out of what it counts: the calls from `since` on, and
        // every note of the manifest.
        const std::string calls_end = " of " + std::to_string(calls - since);
        const std::string notes_end = " of " + std::to_string(notes);
        REQUIRE(lines[0].size() > calls_end.size());
        REQUIRE(lines[1].size() > notes_end.size());
        CHECK(lines[0].compare(lines[0].size() - calls_end.size(), calls_end.size(), calls_end) == 0);
        CHECK(lines[1].compare(lines[1].size() - notes_end.size(), notes_end.size(), notes_end) == 0);
    }
}
