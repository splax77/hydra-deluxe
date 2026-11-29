// `ch_host dry-run`: the kit agent's press scheduler (press_schedule.ts) on a
// kept run, with no game. It builds the run's play message (kept_run_message,
// play_message.h), steps PressSchedule once per row of the kept frame clock
// log, at the clock and frame number the run logged, starting at the log's
// first row and playing the log's steps again when the scheduler outlasts it
// (the driver below says how), and names every press with the read it went
// down on. A failure names the slots the scheduler still holds open. It works
// out no window or band: the scheduler picks every read. It replaces
// tools/ch_mcp/agent/frame_dry_run.py's frame clock route.
//
// Plain Node runs press_schedule.ts (Node erases its type annotations); no
// compile step and no package is needed.

#include <windows.h>

#include <cstdio>
#include <fstream>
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
// frame the last one reached, as frame_dry_run.py's driver does. The wall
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
const lines = readFileSync(c.frames, "utf8").split(/\r?\n/).filter((l) => l.length !== 0);
const header = lines[0].split(",");
const fi = header.indexOf("frame");
const ci = header.indexOf("clock_ms");
if (fi < 0 || ci < 0) {
    throw new Error(`${c.frames} has no frame or clock_ms column`);
}
// One pass of the log: each row's clock and frame, relative to its first.
const relClock = new Float64Array(lines.length - 1);
const relFrame = new Float64Array(lines.length - 1);
let clock0 = null, frame0 = null;
for (let k = 1; k < lines.length; k++) {
    const cells = lines[k].split(",");
    const clock = Number(cells[ci]), frame = Number(cells[fi]);
    if (!Number.isFinite(clock) || !Number.isInteger(frame)) {
        throw new Error(`${c.frames} line ${k + 1} is not a frame and a clock: ${lines[k]}`);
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
        throw new Error(`${c.frames} line ${k + 1} does not move the clock and the frame forward`);
    }
}
if (relClock.length < 2) {
    throw new Error(`${c.frames} holds fewer than two frames, so no step`);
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
                             elements: entry.elements.map((el) => el.id) });
        } else {
            throw new Error(`the scheduler sent an event of kind ${JSON.stringify(e.kind)}, which its contract does not name`);
        }
    }
    // The scheduler stops itself at its cap (stopFor); a frame past it with
    // no stop is a fault in the scheduler, not a long run.
    if (sched.stopReason === null && rel >= c.play.cap_ms) {
        fail(`frame ${frame} (step ${t.frames}, pass ${loop + 1} of ${c.frames}) is past the play's cap_ms `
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

}  // namespace

int dry_run_command(const std::vector<std::string>& args) {
    try {
        const auto frames = arg_of(args, "--frames");
        const auto out = arg_of(args, "--out");
        if (!frames || !out) throw PlayRefused("give --frames <frame clock csv> and --out <folder>");
        // The cap is read before anything starts, so a missing one refuses
        // the run instead of letting Node run without one (Safety rule S13).
        Cap node_cap;
        try {
            node_cap = cap("DRY_RUN_NODE_CAP_S");
        } catch (const std::runtime_error& e) {
            throw PlayRefused(std::string(e.what()) + ", so a dry run has no cap; nothing started");
        }
        const json play = kept_run_message(args, KeptStrengths::plain);
        const std::string in_path = hydra::join_folder(*out, "dry_run_input.json");
        const std::string tally_path = hydra::join_folder(*out, "dry_run.json");
        {
            std::ofstream f(hydra::os_path(in_path), std::ios::binary | std::ios::trunc);
            f << json{{"play", play}, {"frames", *frames}}.dump();
            if (!f) throw PlayRefused("could not write " + in_path);
        }
        std::remove(tally_path.c_str());
        std::string driver = kDriver;
        driver = replaced(driver, "%URL%", json(file_url(CH_PRESS_SCHEDULE_TS)).dump());
        driver = replaced(driver, "%IN%", json(in_path).dump());
        driver = replaced(driver, "%OUT%", json(tally_path).dump());

        void* process = hydra::app::start_child_process(
            node_exe(), {L"--input-type=module", L"-e", hydra::utf8_to_wide(driver)});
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

        const json t = read_json(tally_path);
        if (t.contains("error")) throw PlayRefused("the dry run failed in press_schedule.ts: " + t["error"].get<std::string>());
        for (const json& n : t["presses"]) {
            std::string band = "none";
            if (!n["band"].is_null())
                band = std::string(n["band"]["from_strict"].get<bool>() ? "(" : "[") + ms_text(n["band"]["from_ms"]) +
                       ", " + ms_text(n["band"]["to_ms"]) + "]";
            std::printf("seq %d chord %d: down on the read at %s ms (reads before %s, after %s), aim %s ms, band %s ms\n",
                        n["seq"].get<int>(), n["index"].get<int>(), ms_text(n["judged_ms"]).c_str(),
                        ms_text(n["read_before_ms"]).c_str(), ms_text(n["read_after_ms"]).c_str(),
                        ms_text(n["at_ms"]).c_str(), band.c_str());
        }
        std::printf("dry run: %d entries, %d sent, %d skipped, %zu past their band, stop %s, %d frames "
                    "(rows in the log: %d; passes over it: %d); tally in %s\n",
                    t["entries"].get<int>(), t["sent"].get<int>(), t["skipped"].get<int>(), t["past_band_seqs"].size(),
                    t["stop"].dump().c_str(), t["frames"].get<int>(), t["log_frames"].get<int>(),
                    t["loops"].get<int>() + 1, tally_path.c_str());
        return 0;
    } catch (const std::exception& e) {
        std::printf("%s\n", refusal_line(e.what()).c_str());
        return 2;
    }
}

}  // namespace ch_host
