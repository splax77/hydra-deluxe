// `ch_host dry-run`: the kit agent's press scheduler (press_schedule.ts) on a
// kept run, with no game. It builds the run's play message (kept_run_message,
// play_message.h) and steps PressSchedule over each frame list it is given:
// the kept frame clock log (--frames), at the clock and frame number the run
// logged, starting at the log's first row and playing the log's steps again
// when the scheduler outlasts it (the driver below says how), and an even
// clock step (--even-step-ms) from start_clock_ms. For each list it names
// every press with its pads, the read it went down on, its band and window,
// then every gem the run did not press as the schedule asks (named_lines),
// and it exits 1 when it names one. It exits 0 when it names none, and 2 when
// it refuses (the Python exited 1 for a refusal too; 2 keeps a refusal apart
// from a run that named a gem). A failure names the slots the scheduler
// still holds open. It works out no window or band: the scheduler picks every
// read. It replaces tools/ch_mcp/agent/frame_dry_run.py (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py).
//
// Plain Node runs press_schedule.ts (Node erases its type annotations); no
// compile step and no package is needed.

#include <windows.h>

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/launch_program.h"
#include "core/winstr.h"
#include "game_files.h"
#include "play_message.h"
#include "waits.h"

namespace ch_host {

namespace {

using nlohmann::json;

// The driver. It reads {"play", "frames"} from the input file, steps one
// PressSchedule frame by frame until it stops, and writes the tally, or
// {"error", "open"}, to the output file. %IN%, %OUT% and %URL% are JSON texts.
//
// When the scheduler is still running at the log's last row, the log's steps
// are played again from the top, each pass carrying on from the clock and
// frame the last one reached, as frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py) driver does. The wall
// follows the clock, so a press that went up near the log's end still waits
// out the score delay before it is reported, as in a live run whose wall
// goes on after the song's last frame.
const char* const kDriver = R"JS(
import { readFileSync, writeFileSync } from "node:fs";
const outPath = %OUT%;
let sched = null;
// Every slot the scheduler has not reported, from its own state.
const openSlots = () => sched === null ? [] : [...sched.slots.values()]
    .filter((s) => s.state !== "done")
    .sort((a, b) => a.entry.seq - b.entry.seq)
    .map((s) => ({ seq: s.entry.seq, index: s.entry.index, state: s.state, after_seq: s.entry.after_seq,
                   at_ms: s.entry.at_ms ?? null, band: s.entry.band ?? null, down_frame: s.downFrame,
                   judged_ms: s.judgedMs, up_frame: s.upFrame, up_wall_ms: s.upMs }));
const bandText = (b) => b === null ? "none"
    : `${b.from_strict ? "(" : "["}${b.from_ms}, ${b.to_ms}]`;
const slotText = (s) => `seq ${s.seq} (chord ${s.index}, ${s.state}, band ${bandText(s.band)} ms`
    + (s.after_seq === null ? "" : `, after seq ${s.after_seq}`)
    + (s.down_frame === null ? "" : `, down on frame ${s.down_frame} at ${s.judged_ms} ms`)
    + (s.up_frame === null ? "" : `, up on frame ${s.up_frame} at wall ${s.up_wall_ms} ms`) + ")";
// What the scheduler still holds open, for a failure: how many, the first and
// the last, and where every one is written.
const openText = (open) => open.length === 0 ? "no slot is still open"
    : `${open.length} slots still open, first ${slotText(open[0])}`
      + (open.length > 1 ? `, last ${slotText(open[open.length - 1])}` : "")
      + `; every open slot is in ${outPath}`;
const fail = (text) => { const e = new Error(text); e.open = true; throw e; };
try {
const { PressSchedule } = await import(%URL%);
const c = JSON.parse(readFileSync(%IN%, "utf8"));
// One pass of the frame list: each frame's clock and frame number, relative
// to its first. A CSV starts where the run's first row did; an even step
// starts at start_clock_ms, on frame 0.
let relClock, relFrame, clock0 = c.start_clock_ms, frame0 = 0;
if (c.frames.kind === "csv") {
const lines = readFileSync(c.frames.path, "utf8").split(/\r?\n/).filter((l) => l.length !== 0);
const header = lines[0].split(",");
const fi = header.indexOf("frame");
const ci = header.indexOf("clock_ms");
if (fi < 0 || ci < 0) {
    throw new Error(`${c.frames.path} has no frame or clock_ms column`);
}
relClock = new Float64Array(lines.length - 1);
relFrame = new Float64Array(lines.length - 1);
clock0 = null;
frame0 = null;
for (let k = 1; k < lines.length; k++) {
    const cells = lines[k].split(",");
    const clock = Number(cells[ci]), frame = Number(cells[fi]);
    if (!Number.isFinite(clock) || !Number.isInteger(frame)) {
        throw new Error(`${c.frames.path} line ${k + 1} is not a frame and a clock: ${lines[k]}`);
    }
    if (clock0 === null) { clock0 = clock; frame0 = frame; }
    relClock[k - 1] = clock - clock0;
    relFrame[k - 1] = frame - frame0;
    // The wall follows the clock, so a row that does not move it forward
    // would hold the wall still or turn it back. The one still clock let
    // through is the log's first one, held while the song waits for its
    // release, which the scheduler reads as no stall (clockMoved).
    const held = k > 1 && relClock[k - 2] === 0 && relClock[k - 1] === 0;
    if (k > 1 && !((relClock[k - 1] > relClock[k - 2] || held) && relFrame[k - 1] > relFrame[k - 2])) {
        throw new Error(`${c.frames.path} line ${k + 1} does not move the clock and the frame forward`);
    }
}
if (relClock.length < 2) {
    throw new Error(`${c.frames.path} holds fewer than two frames, so no step`);
}
} else {
    if (!(c.frames.step_ms > 0)) {
        throw new Error(`an even step must be above 0: ${c.frames.step_ms}`);
    }
    relClock = Float64Array.of(0, c.frames.step_ms);
    relFrame = Float64Array.of(0, 1);
}
const period = relClock.length - 1;
const span = relClock[period], frameSpan = relFrame[period];
sched = new PressSchedule(c.play, () => 0);
const t = { entries: sched.slots.size, first_clock_ms: clock0, log_frames: relClock.length, frames: 0, loops: 0,
            sent: 0, skipped: 0, skipped_seqs: [], past_band_seqs: [], stop: null, presses: [] };
const readClocks = [];
const entryOf = new Map(c.play.entries.map((e) => [e.seq, e]));
for (let k = 0; sched.stopReason === null; k++) {
    const loop = Math.floor(k / period), j = k % period;
    const rel = loop * span + relClock[j];
    const frame = frame0 + loop * frameSpan + relFrame[j];
    const clock = clock0 + rel;
    readClocks.push(clock);
    const s = sched.step(frame, clock, rel);
    t.frames += 1;
    t.loops = loop;
    for (const e of s.events) {
        if (e.kind === "skipped") {
            t.skipped += e.count;
            t.skipped_seqs.push(...e.seqs);
        } else if (e.kind === "past_band") {
            t.past_band_seqs.push(e.seq);
        } else if (e.kind === "stop") {
            t.stop = e.reason;
        } else if (e.kind === "sent") {
            t.sent += 1;
            const entry = entryOf.get(e.seq);
            t.presses.push({ seq: e.seq, index: e.index, at_ms: entry.at_ms, judged_ms: e.judged_ms,
                             down_frame: e.down_frame, band: entry.band ?? null,
                             window: entry.window_from_ms === undefined || entry.window_from_ms === null ? null
                                 : { from_ms: entry.window_from_ms, to_ms: entry.window_to_ms },
                             elements: entry.elements.map((el) => el.id) });
        } else {
            throw new Error(`the scheduler sent an event of kind ${JSON.stringify(e.kind)}, which its contract does not name`);
        }
    }
    // The scheduler stops itself at its cap (stopFor); a frame past it with
    // no stop is a fault in the scheduler, not a long run.
    if (sched.stopReason === null && rel >= c.play.cap_ms) {
        fail(`frame ${frame} (step ${t.frames}, pass ${loop + 1} of ${c.frames.kind === "csv" ? c.frames.path : "the even step"}) is past the play's cap_ms `
             + `${c.play.cap_ms} and the scheduler did not stop; ${openText(openSlots())}`);
    }
}
if (t.sent + t.skipped !== t.entries) {
    fail(`the scheduler stopped (${t.stop}) after ${t.frames} frames having reported ${t.sent + t.skipped} `
         + `of ${t.entries} entries; ${openText(openSlots())}`);
}
for (const n of t.presses) {
    let lo = 0, hi = readClocks.length - 1;
    while (lo < hi) {
        const mid = Math.ceil((lo + hi) / 2);
        if (readClocks[mid] <= n.judged_ms) { lo = mid; } else { hi = mid - 1; }
    }
    if (readClocks[lo] !== n.judged_ms) {
        throw new Error(`seq ${n.seq}'s clock ${n.judged_ms} is not a read the dry run played`);
    }
    n.read_before_ms = lo > 0 ? readClocks[lo - 1] : null;
    n.read_after_ms = lo + 1 < readClocks.length ? readClocks[lo + 1] : null;
}
writeFileSync(outPath, JSON.stringify(t));
} catch (err) {
    const out = { error: String(err && err.open ? err.message : err && err.stack ? err.stack : err) };
    if (err && err.open) { out.open = openSlots(); }
    writeFileSync(outPath, JSON.stringify(out));
}
)JS";

std::string replaced(std::string text, const std::string& mark, const std::string& with) {
    for (std::size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + with.size()))
        text.replace(at, mark.size(), with);
    return text;
}

std::optional<std::string> arg_of(const std::vector<std::string>& args, const char* flag) {
    for (std::size_t k = 0; k + 1 < args.size(); ++k)
        if (args[k] == flag) return args[k + 1];
    return std::nullopt;
}

std::wstring node_exe() {
    wchar_t buf[MAX_PATH];
    const DWORD n = SearchPathW(nullptr, L"node.exe", nullptr, MAX_PATH, buf, nullptr);
    if (n == 0 || n >= MAX_PATH) throw PlayRefused("node is not on PATH, so press_schedule.ts cannot run");
    return buf;
}

// A file URL for `path`, as Node's import takes it.
std::string file_url(std::string path) {
    for (char& c : path)
        if (c == '\\') c = '/';
    return "file:///" + path;
}

std::string ms_text(const json& v) {
    if (v.is_null()) return "none";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.3f", v.get<double>());
    return buf;
}

// A band as frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py) _band_text wrote it.
std::string band_text(const json& band) {
    if (band.is_null()) return "none";
    return std::string(band.at("from_strict").get<bool>() ? "(" : "[") + ms_text(band.at("from_ms")) + ", " +
           ms_text(band.at("to_ms")) + "]";
}

// The pads of `element_ids` by their KIT_ELEMENTS names in kit_facts.json,
// joined by "+" (frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py) _pads).
std::string pads_text(const json& facts, const std::vector<int>& element_ids) {
    const json& elements = kit_fact(facts, "KIT_ELEMENTS");
    std::string out;
    for (std::size_t k = 0; k < element_ids.size(); ++k) {
        std::string name = "element " + std::to_string(element_ids[k]);
        for (const auto& [pad, element] : elements.items())
            if (element.at("id").get<int>() == element_ids[k]) {
                name = pad;
                break;
            }
        out += (k ? "+" : "") + name;
    }
    return out;
}

std::vector<int> ids_of(const json& list) {
    std::vector<int> ids;
    for (const json& v : list) ids.push_back(v.is_object() ? v.at("id").get<int>() : v.get<int>());
    return ids;
}

// One line per press sent, in the order the scheduler reported them: its seq,
// chord, pads, aim and the clock of the read it went down on, its band and
// window as the play message carries them, and the reads either side of that
// read (frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py) press_lines).
std::vector<std::string> press_lines(const json& t, const json& facts) {
    std::vector<std::string> lines;
    for (const json& n : t.at("presses")) {
        const json& window = n.at("window");
        const std::string window_text =
            window.is_null() ? std::string("none")
                             : "[" + ms_text(window.at("from_ms")) + ", " + ms_text(window.at("to_ms")) + "]";
        lines.push_back("  seq " + n.at("seq").dump() + ", chord " + n.at("index").dump() + ", " +
                        pads_text(facts, ids_of(n.at("elements"))) + ": aim " + ms_text(n.at("at_ms")) +
                        " ms, read " + ms_text(n.at("judged_ms")) + " ms; band " + band_text(n.at("band")) +
                        ", window " + window_text + "; reads " + ms_text(n.at("read_before_ms")) + ", " +
                        ms_text(n.at("judged_ms")) + " (down on this one), " + ms_text(n.at("read_after_ms")) + " ms");
    }
    return lines;
}

// Whether a read at `clock_ms` lies in `band` as the schedule wrote it: to_ms
// is inside, from_ms is inside unless from_strict (the band contract in
// press_schedule.ts's header).
bool inside(const json& band, double clock_ms) {
    const double from = band.at("from_ms").get<double>();
    const bool after_front = band.at("from_strict").get<bool>() ? clock_ms > from : clock_ms >= from;
    return after_front && clock_ms <= band.at("to_ms").get<double>();
}

// One line per gem the run did not press as the schedule asks, each with its
// seq, chord, pads, read clock and band: a read outside the band the schedule
// wrote, a gem never pressed, a gem read before or on the read of the
// activating gem of an activation that pays it, and a gem read before or on
// the read of the gem before it on one of its pads, in chart order. The
// activating gem is the press of the activation's chord that follows no other
// group. Empty when the run pressed every gem as asked (frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py)
// named_lines).
std::vector<std::string> named_lines(const json& t, const json& play, const json& schedule, const json& facts) {
    std::map<int, const json*> entries;
    for (const json& e : play.at("entries")) entries[e.at("seq").get<int>()] = &e;
    std::map<int, double> read;
    for (const json& n : t.at("presses")) read[n.at("seq").get<int>()] = n.at("judged_ms").get<double>();
    // Each activation's chord, and each chord's paying activations, from the
    // schedule file as written.
    std::map<int, int> act_chord;
    std::map<int, const json*> act_entry;
    for (const json& a : schedule.at("activations")) {
        act_chord[a.at("index").get<int>()] = a.at("chord").get<int>();
        act_entry[a.at("index").get<int>()] = &a;
    }
    // The number the schedule wrote for an activation (replay_schedule.cpp
    // writes it from app::activation_number); read only when a line names one.
    auto act_number_text = [&](int act) {
        const json& a = *act_entry.at(act);
        if (!a.contains("number") || !a.at("number").is_number_integer())
            throw PlayRefused("activation " + a.at("index").dump() +
                              " of the schedule has no whole `number`; make the schedule again with hydra_replay schedule");
        return a.at("number").dump();
    };
    std::map<int, std::set<int>> paid_by;
    for (const json& c : schedule.at("chords")) {
        std::set<int>& acts = paid_by[c.at("index").get<int>()];
        for (const json& p : c.at("paid_by")) acts.insert(p.at("activation").get<int>());
    }
    std::map<int, int> head_of_chord;
    for (const json& e : play.at("entries"))
        if (e.at("after_seq").is_null()) head_of_chord[e.at("index").get<int>()] = e.at("seq").get<int>();

    auto read_text = [&](int seq) { return read.count(seq) ? ms_text(read[seq]) : std::string("none"); };
    std::vector<std::string> out;
    auto name = [&](int seq, const std::string& why) {
        const json& e = *entries.at(seq);
        out.push_back("  NAMED seq " + std::to_string(seq) + ", chord " + e.at("index").dump() + ", " +
                      pads_text(facts, ids_of(e.at("elements"))) + ": read " + read_text(seq) + " ms, band " +
                      band_text(e.contains("band") ? e.at("band") : json()) + "; " + why);
    };

    for (const auto& [seq, raw] : entries) {
        const json& e = *raw;
        if (!read.count(seq)) {
            name(seq, "never pressed");
            continue;
        }
        if (e.contains("band") && !e.at("band").is_null() && !inside(e.at("band"), read[seq]))
            name(seq, "read outside its band");
        const auto acts = paid_by.find(e.at("index").get<int>());
        if (acts == paid_by.end()) continue;
        for (int act : acts->second) {
            const auto head = head_of_chord.find(act_chord.at(act));
            if (head == head_of_chord.end() || head->second == seq || !read.count(head->second)) continue;
            if (read[seq] <= read[head->second])
                name(seq, "read before or with the activating gem of activation " + act_number_text(act) +
                              " (seq " + std::to_string(head->second) + ", read " + ms_text(read[head->second]) +
                              " ms)");
        }
    }
    // Each pad's gems, the pads in the order the entries first name them.
    std::vector<std::pair<int, std::vector<const json*>>> on_element;
    for (const json& e : play.at("entries"))
        for (int id : ids_of(e.at("elements"))) {
            auto at = std::find_if(on_element.begin(), on_element.end(), [&](const auto& p) { return p.first == id; });
            if (at == on_element.end()) {
                on_element.push_back({id, {}});
                at = on_element.end() - 1;
            }
            at->second.push_back(&e);
        }
    for (auto& [id, gems] : on_element) {
        std::stable_sort(gems.begin(), gems.end(), [](const json* a, const json* b) {
            return std::make_pair(a->at("index").get<int>(), a->at("seq").get<int>()) <
                   std::make_pair(b->at("index").get<int>(), b->at("seq").get<int>());
        });
        const json* before = nullptr;
        for (const json* e : gems) {
            const int seq = e->at("seq").get<int>();
            if (!read.count(seq)) continue;
            if (before) {
                const int before_seq = before->at("seq").get<int>();
                if (read[seq] <= read[before_seq])
                    name(seq, "read before or with chord " + before->at("index").dump() + " on its pad (seq " +
                                  std::to_string(before_seq) + ", read " + ms_text(read[before_seq]) + " ms)");
            }
            before = e;
        }
    }
    return out;
}

// The first frame's clock for an even step: two start leads before the
// earliest time any entry gives, its aim or its band's front edge
// (frame_dry_run.py's (removed; git show b205e16ed:tools/ch_mcp/agent/frame_dry_run.py) start_clock_ms).
double start_clock_ms(const json& play) {
    std::optional<double> earliest;
    for (const json& e : play.at("entries")) {
        std::vector<json> times{e.value("at_ms", json())};
        if (e.contains("band") && e.at("band").is_object()) times.push_back(e.at("band").value("from_ms", json()));
        for (const json& v : times)
            if (v.is_number() && (!earliest || v.get<double>() < *earliest)) earliest = v.get<double>();
    }
    if (!earliest) throw PlayRefused("no entry of the play message gives an aim or a band, so an even step has no start");
    return *earliest - 2 * play.at("start_lead_ms").get<double>();
}

// A step in ms as Python's str() of a float wrote it: the shortest text that
// reads back the same, with ".0" on a whole number.
std::string float_text(double v) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof buf, v);
    std::string s(buf, r.ptr);
    if (s.find_first_of(".e") == std::string::npos) s += ".0";
    return s;
}

// Plays `play` over one frame list, `frames` the driver's {"kind", ...}, and
// returns the driver's tally. `tag` names the list's files in `out`.
json run_list(const json& play, const json& frames, const std::string& out, const std::string& tag,
              const Cap& node_cap) {
    const std::string in_path = hydra::join_folder(out, "dry_run_input" + tag + ".json");
    const std::string tally_path = hydra::join_folder(out, "dry_run" + tag + ".json");
    {
        std::ofstream f(hydra::os_path(in_path), std::ios::binary | std::ios::trunc);
        f << json{{"play", play}, {"frames", frames}, {"start_clock_ms", start_clock_ms(play)}}.dump();
        if (!f) throw PlayRefused("could not write " + in_path);
    }
    std::remove(tally_path.c_str());
    std::string driver = kDriver;
    driver = replaced(driver, "%URL%", json(file_url(CH_PRESS_SCHEDULE_TS)).dump());
    driver = replaced(driver, "%IN%", json(in_path).dump());
    driver = replaced(driver, "%OUT%", json(tally_path).dump());

    void* process = hydra::app::start_child_process(node_exe(), {L"--input-type=module", L"-e", hydra::wide_argument(driver)});
    WaitResult waited;
    try {
        waited = game_files::wait_for_exit(process, node_cap);
    } catch (...) {
        TerminateProcess(static_cast<HANDLE>(process), 1);
        CloseHandle(static_cast<HANDLE>(process));
        throw;
    }
    if (waited.capped()) TerminateProcess(static_cast<HANDLE>(process), 1);
    CloseHandle(static_cast<HANDLE>(process));
    if (waited.capped()) throw PlayRefused(waited.cap_line() + "; the dry run was stopped");

    json t = read_json(tally_path);
    if (t.contains("error")) throw PlayRefused("the dry run failed in press_schedule.ts: " + t["error"].get<std::string>());
    t["tally_path"] = tally_path;
    return t;
}

}  // namespace

int dry_run_command(const std::vector<std::string>& args) {
    try {
        const auto frames = arg_of(args, "--frames");
        const auto even_step = arg_of(args, "--even-step-ms");
        const auto out = arg_of(args, "--out");
        const auto schedule_path = arg_of(args, "--schedule");
        if ((!frames && !even_step) || !out || !schedule_path)
            throw PlayRefused("give --schedule <json>, --out <folder>, and --frames <frame clock csv>, "
                              "--even-step-ms <ms> or both");
        std::optional<double> step_ms;
        if (even_step) {
            try {
                std::size_t used = 0;
                step_ms = std::stod(*even_step, &used);
                if (used != even_step->size()) throw std::invalid_argument("trailing text");
            } catch (const std::exception&) {
                throw PlayRefused("--even-step-ms " + *even_step + " is not a number");
            }
        }
        // The cap is read before anything starts, so a missing one refuses
        // the run instead of letting Node run without one (Safety rule S13).
        Cap node_cap;
        try {
            node_cap = cap("DRY_RUN_NODE_CAP_S");
        } catch (const std::runtime_error& e) {
            throw PlayRefused(std::string(e.what()) + ", so a dry run has no cap; nothing started");
        }
        const json play = kept_run_message(args, KeptStrengths::plain);
        const json schedule = read_json(*schedule_path);
        const json facts = read_json(kit_facts_path());
        std::printf("%s: %zu presses, cap %s ms\n",
                    std::filesystem::path(hydra::win32_path(*schedule_path)).filename().u8string().c_str(),
                    play.at("entries").size(), play.at("cap_ms").dump().c_str());

        struct List {
            std::string title;
            json tally;
        };
        std::vector<List> lists;
        if (frames) {
            json t = run_list(play, {{"kind", "csv"}, {"path", *frames}}, *out, "", node_cap);
            lists.push_back({"recorded steps of " + *frames + " (played again " + t.at("loops").dump() + " times)", t});
        }
        if (step_ms)
            lists.push_back({"even " + float_text(*step_ms) + " ms steps",
                             run_list(play, {{"kind", "even"}, {"step_ms", *step_ms}}, *out, "_even", node_cap)});

        bool any_named = false;
        for (const List& l : lists) {
            const json& t = l.tally;
            std::printf("%s: %d frames from clock %s ms, stop %s; %d presses: sent %d, skipped %d, %zu past their "
                        "band; tally in %s; each press sent is listed below\n",
                        l.title.c_str(), t["frames"].get<int>(), t["first_clock_ms"].dump().c_str(),
                        t["stop"].dump().c_str(), t["entries"].get<int>(), t["sent"].get<int>(),
                        t["skipped"].get<int>(), t["past_band_seqs"].size(),
                        t["tally_path"].get<std::string>().c_str());
            for (const std::string& line : press_lines(t, facts)) std::printf("%s\n", line.c_str());
            const std::vector<std::string> named = named_lines(t, play, schedule, facts);
            std::printf("%s: %zu gems named\n", l.title.c_str(), named.size());
            for (const std::string& line : named) std::printf("%s\n", line.c_str());
            any_named = any_named || !named.empty();
        }
        return any_named ? 1 : 0;
    } catch (const std::exception& e) {
        std::printf("%s\n", refusal_line(e.what()).c_str());
        return 2;
    }
}

}  // namespace ch_host
